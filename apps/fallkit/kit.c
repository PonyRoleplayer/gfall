#include "kit.h"
#include "kitref.h"
#include "kitpic.h"
#include "../datfall/view.h"
#include "../datfall/books.h"

#include "engine/assets/recfile.h"
#include "engine/assets/vfs.h"
#include "engine/core/mem.h"
#include "engine/platform/fs.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/names.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/gamelists.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* See kit.h and docs/fallkit.md. */

/* The data folder and the files in it, as the game names them beside itself. */
#define DATA_DIR "DATA"
#define MAIN_NAME "MAIN.DAT"
#define ORDER_NAME "DATA\\LOADORDR.TXT"
#define ORDER_TEMP "DATA\\LOADORDR.TMP"
#define PICTURE_DIR "DATA\\TEXTURES"
/* The chunk a plugin keeps its picture archive's number in (docs/fallkit.md, 13): a table of the plugin's own, which the game keeps and never reads (maindat_extra). */
#define PICTURE_TAG "KITP"
#define PICTURE_TABLE "kitpictures"
/* TEXTURE numbers the game's texture cache opens: texture.c's FILE_CACHE. A plugin's archive is under it. */
#define TEXTURE_FILES 512
/* The lowest number the kit gives a plugin's archive: TEXTURE.000 and .001 are the solid colours, never files (texture.c). */
#define TEXTURE_FIRST_FREE 2
/* A file's name, the stem's room and ".DAT". */
#define DAT_SUFFIX ".DAT"
/* The longest file the kit reads into the list of data files. */
#define FILE_MOST (64u * 1024u * 1024u)

/* ---------------------------------------------------------------- state */

typedef struct KitFile {
    char name[KIT_FILE_NAME];
    df_u8 *bytes;
    df_u32 size;
    int loaded;
    DatFile *dat;
} KitFile;

typedef struct KField {
    char name[REC_NAME];
    int type, size, count;
    /* The field's index in the book's kind, -1 when only the active plugin carries it. */
    int book;
} KField;

typedef struct Kind {
    char tag[5];
    char table[REC_NAME];
    /* The kind's index in the base book, -1 when only the active plugin has the table. */
    int book;
    KField field[REC_FIELDS];
    int nfield;
    /* The game's schema of this tag, for a new row's defaults, or 0. */
    const RecSchema *schema;
    /* The base's ids, sorted, with their rows in the book. */
    df_i32 *base_id;
    int *base_row;
    int nbase;
    /* Every record: the base's and the new ones, sorted. */
    df_i32 *id;
    int nid;
} Kind;

typedef struct Change {
    int kind;
    df_i32 id;
    int field;
    df_u8 value[KIT_VALUE];
} Change;

typedef struct NewRec {
    int kind;
    df_i32 id;
} NewRec;

enum { UNDO_FIELD = 0, UNDO_RECORD };
typedef struct Undo {
    int step;
    int what;
    int kind;
    df_i32 id;
    int field;
    int had_before, had_after;
    df_u8 before[KIT_VALUE];
    df_u8 after[KIT_VALUE];
} Undo;

static char g_folder[KIT_PATH];
static char g_error[256];
static char g_refusal[160];
static int g_open;
static int g_cooked;
static MemHeap *g_heap;
static KitFile g_file[KIT_FILES];
static int g_nfile;
static int g_active = -1;
static Books *g_base;
static DatFile *g_book;
static Kind g_kind[KIT_KINDS];
static int g_nkind;
static Change *g_change;
static int g_nchange, g_capchange;
static NewRec *g_new;
static int g_nnew, g_capnew;
static Undo *g_undo;
static int g_nundo, g_capundo, g_done;
static int g_step, g_depth, g_step_open;
static int g_dirty;

/* The plugin's pictures: its archive's number, how many records are on disk, the ones added since. */
#define PICTURES_MOST IMAGE_ARCHIVE_STRIDE
static int g_pic_archive = -1;
static int g_pic_disk;
static KitPicture g_pic_new[PICTURES_MOST];
static int g_pic_nnew;

/* ---------------------------------------------------------------- small helpers */

static int fold(int c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }

static int same_fold(const char *a, const char *b)
{
    int i;

    for (i = 0; a[i] || b[i]; i++) {
        if (fold((unsigned char)a[i]) != fold((unsigned char)b[i])) { return 0; }
    }
    return 1;
}

static void say(char *dst, int cap, const char *text) { df_copy(dst, text, cap); }

static void *grow(void *p, int *cap, int need, size_t each)
{
    int n;
    void *q;

    if (need <= *cap) { return p; }
    n = *cap ? *cap * 2 : 64;
    while (n < need) { n *= 2; }
    q = realloc(p, (size_t)n * each);
    if (!q) { return 0; }
    *cap = n;
    return q;
}

static int ends_dat(const char *name)
{
    int n = (int)strlen(name);

    return n > 4 && same_fold(name + n - 4, DAT_SUFFIX);
}

/* A plugin's file name from a name with or without ".DAT", upper case as the game's files are written. */
static void plugin_file(const char *name, char *dst, int cap)
{
    int i, k = 0;

    for (i = 0; name[i] && name[i] != '.' && k < cap - 5; i++) { dst[k++] = (char)fold((unsigned char)name[i]); }
    dst[k] = 0;
    strcat(dst, DAT_SUFFIX);
}

int kit_plugin_name_ok(const char *name)
{
    int i;

    if (!name) { return 0; }
    for (i = 0; name[i] && name[i] != '.'; i++) {
        int c = (unsigned char)name[i];

        if (i >= KIT_PLUGIN_STEM) { return 0; }
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) { return 0; }
    }
    if (i == 0) { return 0; }
    if (name[i] == '.' && !same_fold(name + i, DAT_SUFFIX)) { return 0; }
    {
        char file[KIT_FILE_NAME];

        plugin_file(name, file, (int)sizeof(file));
        if (same_fold(file, MAIN_NAME)) { return 0; }
    }
    return 1;
}

/* ---------------------------------------------------------------- values as bytes */

static int value_bytes(const KField *f) { return f->type == REC_TEXT ? f->size : f->size * f->count; }

static void put_elem(df_u8 *p, int type, int size, df_i32 iv, float fv)
{
    if (type == REC_FLOAT) { memcpy(p, &fv, 4); return; }
    if (size == 1) { p[0] = (df_u8)iv; }
    else if (size == 2) { p[0] = (df_u8)iv; p[1] = (df_u8)(iv >> 8); }
    else { p[0] = (df_u8)iv; p[1] = (df_u8)(iv >> 8); p[2] = (df_u8)(iv >> 16); p[3] = (df_u8)(iv >> 24); }
}

static void get_elem(const df_u8 *p, int type, int size, df_i32 *iv, float *fv)
{
    *iv = 0; *fv = 0.0f;
    if (type == REC_FLOAT) { memcpy(fv, p, 4); *iv = (df_i32)*fv; return; }
    if (size == 1) { *iv = type == REC_INT ? (df_i32)(signed char)p[0] : (df_i32)p[0]; }
    else if (size == 2) {
        unsigned v = (unsigned)p[0] | ((unsigned)p[1] << 8);
        *iv = type == REC_INT ? (df_i32)(short)v : (df_i32)v;
    } else {
        *iv = (df_i32)((df_u32)p[0] | ((df_u32)p[1] << 8) | ((df_u32)p[2] << 16) | ((df_u32)p[3] << 24));
    }
    *fv = (float)*iv;
}

static void elem_text(const df_u8 *value, const KField *f, int e, char *dst, int cap)
{
    df_i32 iv;
    float fv;
    char buf[64];

    if (f->type == REC_TEXT) {
        int n = f->size < cap - 1 ? f->size : cap - 1, i;

        for (i = 0; i < n && value[i]; i++) { dst[i] = (char)value[i]; }
        dst[i] = 0;
        return;
    }
    get_elem(value + e * f->size, f->type, f->size, &iv, &fv);
    if (f->type == REC_FLOAT) { sprintf(buf, "%.6g", (double)fv); }
    else if (f->type == REC_UINT && f->size == 4) { sprintf(buf, "%lu", (unsigned long)(df_u32)iv); }
    else { sprintf(buf, "%ld", (long)iv); }
    say(dst, cap, buf);
}

/* One element's text into its bytes; 0 with g_refusal set when it is no number of the field's kind or out of its range. */
static int elem_parse(const char *s, int n, const KField *f, df_u8 *p)
{
    char buf[64];
    char *end;
    int i = 0, k = 0;

    while (i < n && (s[i] == ' ' || s[i] == '\t')) { i++; }
    while (n > i && (s[n - 1] == ' ' || s[n - 1] == '\t')) { n--; }
    if (n - i <= 0 || n - i >= (int)sizeof(buf)) { say(g_refusal, (int)sizeof(g_refusal), "No number given."); return 0; }
    for (; i < n; i++) { buf[k++] = s[i]; }
    buf[k] = 0;
    if (f->type == REC_FLOAT) {
        double d = strtod(buf, &end);

        if (*end) { sprintf(g_refusal, "\"%s\" is not a number.", buf); return 0; }
        put_elem(p, REC_FLOAT, 4, 0, (float)d);
        return 1;
    } else {
        long v;
        long least, most;

        v = strtol(buf, &end, 10);
        if (*end || end == buf) { sprintf(g_refusal, "\"%s\" is not a whole number.", buf); return 0; }
        if (f->type == REC_UINT) { least = 0; most = f->size == 1 ? 255L : f->size == 2 ? 65535L : 2147483647L; }
        else { least = f->size == 1 ? -128L : f->size == 2 ? -32768L : -2147483647L - 1; most = f->size == 1 ? 127L : f->size == 2 ? 32767L : 2147483647L; }
        if (v < least || v > most) { sprintf(g_refusal, "%s takes %ld to %ld.", f->name, least, most); return 0; }
        put_elem(p, f->type, f->size, (df_i32)v, 0.0f);
        return 1;
    }
}

/* ---------------------------------------------------------------- kinds and records */

static Kind *kind_at(int k) { return k >= 0 && k < g_nkind ? &g_kind[k] : 0; }

static int base_row(const Kind *kd, df_i32 id)
{
    int lo = 0, hi = kd->nbase - 1;

    while (lo <= hi) {
        int mid = (lo + hi) / 2;

        if (kd->base_id[mid] == id) { return kd->base_row[mid]; }
        if (kd->base_id[mid] < id) { lo = mid + 1; } else { hi = mid - 1; }
    }
    return -1;
}

static int new_index(int k, df_i32 id)
{
    int i;

    for (i = 0; i < g_nnew; i++) {
        if (g_new[i].kind == k && g_new[i].id == id) { return i; }
    }
    return -1;
}

static int change_index(int k, df_i32 id, int f)
{
    int i;

    for (i = 0; i < g_nchange; i++) {
        if (g_change[i].kind == k && g_change[i].id == id && g_change[i].field == f) { return i; }
    }
    return -1;
}

static int cmp_id(const void *a, const void *b)
{
    df_i32 x = *(const df_i32 *)a, y = *(const df_i32 *)b;

    return x < y ? -1 : x > y;
}

static void rebuild_ids(int k)
{
    Kind *kd = kind_at(k);
    int i, n;

    if (!kd) { return; }
    free(kd->id);
    kd->id = (df_i32 *)malloc(sizeof(df_i32) * (size_t)(kd->nbase + g_nnew + 1));
    if (!kd->id) { kd->nid = 0; return; }
    n = 0;
    for (i = 0; i < kd->nbase; i++) { kd->id[n++] = kd->base_id[i]; }
    for (i = 0; i < g_nnew; i++) {
        if (g_new[i].kind == k && base_row(kd, g_new[i].id) < 0) { kd->id[n++] = g_new[i].id; }
    }
    qsort(kd->id, (size_t)n, sizeof(df_i32), cmp_id);
    kd->nid = n;
}

int kit_kinds(void) { return g_nkind; }
const char *kit_kind_tag(int k) { Kind *kd = kind_at(k); return kd ? kd->tag : ""; }
const char *kit_kind_table(int k) { Kind *kd = kind_at(k); return kd ? kd->table : ""; }

int kit_kind_of(const char *tag)
{
    int k;

    for (k = 0; tag && k < g_nkind; k++) {
        if (df_eq(g_kind[k].tag, tag)) { return k; }
    }
    return -1;
}

int kit_fields(int k) { Kind *kd = kind_at(k); return kd ? kd->nfield : 0; }
const char *kit_field_name(int k, int f) { Kind *kd = kind_at(k); return kd && f >= 0 && f < kd->nfield ? kd->field[f].name : ""; }

int kit_field(int k, int f, int *type, int *size, int *count)
{
    Kind *kd = kind_at(k);

    if (!kd || f < 0 || f >= kd->nfield) { return 0; }
    *type = kd->field[f].type; *size = kd->field[f].size; *count = kd->field[f].type == REC_TEXT ? 1 : kd->field[f].count;
    return 1;
}

int kit_field_of(int k, const char *name)
{
    Kind *kd = kind_at(k);
    int f;

    for (f = 0; kd && name && f < kd->nfield; f++) {
        if (df_eq(kd->field[f].name, name)) { return f; }
    }
    return -1;
}

int kit_records(int k) { Kind *kd = kind_at(k); return kd ? kd->nid : 0; }
df_i32 kit_record_id(int k, int i) { Kind *kd = kind_at(k); return kd && i >= 0 && i < kd->nid ? kd->id[i] : -1; }

int kit_record_index(int k, df_i32 id)
{
    Kind *kd = kind_at(k);
    int lo = 0, hi;

    if (!kd) { return -1; }
    hi = kd->nid - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;

        if (kd->id[mid] == id) { return mid; }
        if (kd->id[mid] < id) { lo = mid + 1; } else { hi = mid - 1; }
    }
    return -1;
}

int kit_record_state(int k, df_i32 id)
{
    Kind *kd = kind_at(k);
    int i;

    if (!kd) { return KIT_REC_NONE; }
    if (new_index(k, id) >= 0) { return KIT_REC_NEW; }
    if (base_row(kd, id) < 0) { return KIT_REC_NONE; }
    for (i = 0; i < g_nchange; i++) {
        if (g_change[i].kind == k && g_change[i].id == id) { return KIT_REC_CHANGED; }
    }
    return KIT_REC_BASE;
}

/* ---------------------------------------------------------------- reading values */

/* The value the game's schema gives a new row for this field (RecSchema.defaults, by name), else zeros. */
static void default_value(const Kind *kd, int f, df_u8 *out)
{
    const KField *kf = &kd->field[f];
    int i;

    memset(out, 0, KIT_VALUE);
    if (!kd->schema || !kd->schema->defaults) { return; }
    for (i = 0; i < kd->schema->nfield; i++) {
        const RecField *rf = &kd->schema->field[i];

        if (df_eq(rf->name, kf->name) && rf->type == kf->type && rf->size == kf->size) {
            int n = value_bytes(kf);

            memcpy(out, (const df_u8 *)kd->schema->defaults + rf->offset, (size_t)(n < KIT_VALUE ? n : KIT_VALUE));
            return;
        }
    }
}

/* The base's value: 1 when the base has the row and the field. */
static int base_value(const Kind *kd, df_i32 id, int f, df_u8 *out)
{
    const KField *kf = &kd->field[f];
    int row, e;

    memset(out, 0, KIT_VALUE);
    if (kd->book < 0 || kf->book < 0) { return 0; }
    row = base_row(kd, id);
    if (row < 0) { return 0; }
    if (kf->type == REC_TEXT) {
        char text[KIT_VALUE];

        dat_value(g_book, kd->book, row, kf->book, 0, text, (int)sizeof(text));
        strncpy((char *)out, text, (size_t)(kf->size - 1));
        return 1;
    }
    for (e = 0; e < kf->count; e++) {
        df_i32 iv;
        float fv;

        dat_number(g_book, kd->book, row, kf->book, e, &iv, &fv);
        put_elem(out + e * kf->size, kf->type, kf->size, iv, fv);
    }
    return 1;
}

static void value_of(int k, df_i32 id, int f, df_u8 *out)
{
    const Kind *kd = &g_kind[k];
    int c = change_index(k, id, f);

    if (c >= 0) { memcpy(out, g_change[c].value, KIT_VALUE); return; }
    if (!base_value(kd, id, f, out)) { default_value(kd, f, out); }
}

static int valid(int k, df_i32 id, int f)
{
    Kind *kd = kind_at(k);

    return kd && f >= 0 && f < kd->nfield && kit_record_index(k, id) >= 0;
}

int kit_get(int k, df_i32 id, int f, int elem, char *dst, int cap)
{
    df_u8 v[KIT_VALUE];
    const KField *kf;

    if (cap > 0) { dst[0] = 0; }
    if (!valid(k, id, f)) { return 0; }
    kf = &g_kind[k].field[f];
    if (elem < 0 || elem >= (kf->type == REC_TEXT ? 1 : kf->count)) { return 0; }
    if (f == 0) { sprintf((char *)v, "%ld", (long)id); say(dst, cap, (const char *)v); return 1; }
    value_of(k, id, f, v);
    elem_text(v, kf, elem, dst, cap);
    return 1;
}

static void join(const df_u8 *v, const KField *kf, char *dst, int cap)
{
    int e, n = 0;
    char one[64];

    dst[0] = 0;
    if (kf->type == REC_TEXT) { elem_text(v, kf, 0, dst, cap); return; }
    for (e = 0; e < kf->count; e++) {
        int len;

        elem_text(v, kf, e, one, (int)sizeof(one));
        len = (int)strlen(one);
        if (n + len + 3 >= cap) { break; }
        if (e) { dst[n++] = ','; dst[n++] = ' '; }
        memcpy(dst + n, one, (size_t)len);
        n += len;
        dst[n] = 0;
    }
}

int kit_get_text(int k, df_i32 id, int f, char *dst, int cap)
{
    df_u8 v[KIT_VALUE];

    if (cap > 0) { dst[0] = 0; }
    if (!valid(k, id, f)) { return 0; }
    if (f == 0) { return kit_get(k, id, 0, 0, dst, cap); }
    value_of(k, id, f, v);
    join(v, &g_kind[k].field[f], dst, cap);
    return 1;
}

int kit_get_int(int k, df_i32 id, int f, int elem, df_i32 *out)
{
    df_u8 v[KIT_VALUE];
    const KField *kf;
    float fv;

    *out = 0;
    if (!valid(k, id, f)) { return 0; }
    if (f == 0) { *out = id; return 1; }
    kf = &g_kind[k].field[f];
    if (kf->type == REC_TEXT || elem < 0 || elem >= kf->count) { return 0; }
    value_of(k, id, f, v);
    get_elem(v + elem * kf->size, kf->type, kf->size, out, &fv);
    return 1;
}

int kit_base_text(int k, df_i32 id, int f, char *dst, int cap)
{
    df_u8 v[KIT_VALUE];
    Kind *kd = kind_at(k);

    if (cap > 0) { dst[0] = 0; }
    if (!kd || f < 0 || f >= kd->nfield) { return 0; }
    if (!base_value(kd, id, f, v)) { return 0; }
    join(v, &kd->field[f], dst, cap);
    return 1;
}

int kit_field_changed(int k, df_i32 id, int f) { return change_index(k, id, f) >= 0; }

/* ---------------------------------------------------------------- changing, with undo */

static int apply_field(int k, df_i32 id, int f, int had, const df_u8 *value)
{
    int c = change_index(k, id, f);

    if (!had) {
        if (c >= 0) { g_change[c] = g_change[--g_nchange]; }
        return 1;
    }
    if (c < 0) {
        Change *p = (Change *)grow(g_change, &g_capchange, g_nchange + 1, sizeof(Change));

        if (!p) { return 0; }
        g_change = p;
        c = g_nchange++;
        g_change[c].kind = k; g_change[c].id = id; g_change[c].field = f;
    }
    memcpy(g_change[c].value, value, KIT_VALUE);
    return 1;
}

static int apply_record(int k, df_i32 id, int exists)
{
    int i = new_index(k, id);

    if (!exists) {
        if (i >= 0) { g_new[i] = g_new[--g_nnew]; }
    } else if (i < 0) {
        NewRec *p = (NewRec *)grow(g_new, &g_capnew, g_nnew + 1, sizeof(NewRec));

        if (!p) { return 0; }
        g_new = p;
        g_new[g_nnew].kind = k; g_new[g_nnew].id = id; g_nnew++;
    }
    rebuild_ids(k);
    return 1;
}

static Undo *undo_push(void)
{
    Undo *p;

    g_nundo = g_done;
    p = (Undo *)grow(g_undo, &g_capundo, g_nundo + 1, sizeof(Undo));
    if (!p) { return 0; }
    g_undo = p;
    if (!g_depth || !g_step_open) { g_step++; g_step_open = g_depth > 0; }
    p = &g_undo[g_nundo++];
    memset(p, 0, sizeof(*p));
    p->step = g_step;
    g_done = g_nundo;
    return p;
}

/* Field f of the record takes value (0: the active plugin no longer sets it), as one entry of the step. */
static int put_field(int k, df_i32 id, int f, const df_u8 *value)
{
    int c = change_index(k, id, f);
    Undo *u;

    if ((c < 0 && !value) || (c >= 0 && value && !memcmp(g_change[c].value, value, KIT_VALUE))) { return 1; }
    u = undo_push();
    if (!u) { return 0; }
    u->what = UNDO_FIELD; u->kind = k; u->id = id; u->field = f;
    u->had_before = c >= 0;
    if (c >= 0) { memcpy(u->before, g_change[c].value, KIT_VALUE); }
    u->had_after = value != 0;
    if (value) { memcpy(u->after, value, KIT_VALUE); }
    g_dirty++;
    return apply_field(k, id, f, value != 0, value);
}

static int put_record(int k, df_i32 id, int exists)
{
    Undo *u;

    if ((new_index(k, id) >= 0) == (exists != 0)) { return 1; }
    u = undo_push();
    if (!u) { return 0; }
    u->what = UNDO_RECORD; u->kind = k; u->id = id;
    u->had_before = !exists; u->had_after = exists;
    g_dirty++;
    return apply_record(k, id, exists);
}

void kit_step_begin(void) { if (!g_depth++) { g_step_open = 0; } }
void kit_step_end(void) { if (g_depth > 0 && !--g_depth) { g_step_open = 0; } }

int kit_can_undo(void) { return g_done > 0; }
int kit_can_redo(void) { return g_done < g_nundo; }

int kit_undo(void)
{
    int step;

    if (!g_done) { return 0; }
    step = g_undo[g_done - 1].step;
    while (g_done > 0 && g_undo[g_done - 1].step == step) {
        Undo *u = &g_undo[--g_done];

        if (u->what == UNDO_FIELD) { apply_field(u->kind, u->id, u->field, u->had_before, u->before); }
        else { apply_record(u->kind, u->id, u->had_before); }
    }
    g_dirty++;
    return 1;
}

int kit_redo(void)
{
    int step;

    if (g_done >= g_nundo) { return 0; }
    step = g_undo[g_done].step;
    while (g_done < g_nundo && g_undo[g_done].step == step) {
        Undo *u = &g_undo[g_done++];

        if (u->what == UNDO_FIELD) { apply_field(u->kind, u->id, u->field, u->had_after, u->after); }
        else { apply_record(u->kind, u->id, u->had_after); }
    }
    g_dirty++;
    return 1;
}

const char *kit_refusal(void) { return g_refusal; }

/* A setting's limits (docs/fallkit.md, 11): a GSET row's value or real held to what settings.def allows. 1 when within. */
static int setting_allows(int k, df_i32 id, int f, const df_u8 *v)
{
    char name[SETTING_NAME];
    int s, nf = kit_field_of(k, "name");
    df_i32 iv;
    float fv;

    if (!df_eq(g_kind[k].tag, "GSET") || nf < 0) { return 1; }
    kit_get_text(k, id, nf, name, (int)sizeof(name));
    s = settings_find(name);
    if (s < 0) { return 1; }
    get_elem(v, g_kind[k].field[f].type, g_kind[k].field[f].size, &iv, &fv);
    if (df_eq(g_kind[k].field[f].name, "value") && !settings_is_float(s) && (iv < settings_least(s) || iv > settings_most(s))) {
        sprintf(g_refusal, "%s takes %d to %d.", name, settings_least(s), settings_most(s));
        return 0;
    }
    if (df_eq(g_kind[k].field[f].name, "real") && settings_is_float(s) && (fv < settings_least_real(s) || fv > settings_most_real(s))) {
        sprintf(g_refusal, "%s takes %g to %g.", name, (double)settings_least_real(s), (double)settings_most_real(s));
        return 0;
    }
    return 1;
}

/* The record's field takes v: dropped when it equals the base's for a record the base has. */
static int store(int k, df_i32 id, int f, const df_u8 *v)
{
    df_u8 base[KIT_VALUE];

    if (new_index(k, id) < 0 && base_value(&g_kind[k], id, f, base) && !memcmp(base, v, KIT_VALUE)) { return put_field(k, id, f, 0); }
    return put_field(k, id, f, v);
}

static int may_edit(int k, df_i32 id, int f)
{
    g_refusal[0] = 0;
    if (g_active < 0) { say(g_refusal, (int)sizeof(g_refusal), "No active plugin: choose one in Data Files."); return 0; }
    if (!valid(k, id, f)) { say(g_refusal, (int)sizeof(g_refusal), "No such record or field."); return 0; }
    if (f == 0) { say(g_refusal, (int)sizeof(g_refusal), "A record's id is what it is: duplicate it for another."); return 0; }
    return 1;
}

int kit_set(int k, df_i32 id, int f, int elem, const char *text)
{
    df_u8 v[KIT_VALUE];
    const KField *kf;

    if (!may_edit(k, id, f)) { return 0; }
    kf = &g_kind[k].field[f];
    value_of(k, id, f, v);
    if (kf->type == REC_TEXT) {
        int n = (int)strlen(text);

        if (n >= kf->size) { sprintf(g_refusal, "%s holds %d characters at most.", kf->name, kf->size - 1); return 0; }
        memset(v, 0, KIT_VALUE);
        memcpy(v, text, (size_t)n);
    } else {
        if (elem < 0 || elem >= kf->count) { say(g_refusal, (int)sizeof(g_refusal), "No such element."); return 0; }
        if (!elem_parse(text, (int)strlen(text), kf, v + elem * kf->size)) { return 0; }
    }
    if (!setting_allows(k, id, f, v)) { return 0; }
    return store(k, id, f, v);
}

int kit_set_text(int k, df_i32 id, int f, const char *text)
{
    df_u8 v[KIT_VALUE];
    const KField *kf;
    int start, end, e, n;

    if (!may_edit(k, id, f)) { return 0; }
    kf = &g_kind[k].field[f];
    if (kf->type == REC_TEXT) { return kit_set(k, id, f, 0, text); }
    value_of(k, id, f, v);
    n = (int)strlen(text);
    for (start = 0, e = 0; start <= n; start = end + 1, e++) {
        for (end = start; end < n && text[end] != ','; end++) { }
        if (e >= kf->count) { sprintf(g_refusal, "%s holds %d values.", kf->name, kf->count); return 0; }
        if (!elem_parse(text + start, end - start, kf, v + e * kf->size)) { return 0; }
    }
    if (!setting_allows(k, id, f, v)) { return 0; }
    return store(k, id, f, v);
}

int kit_set_int(int k, df_i32 id, int f, int elem, df_i32 v)
{
    char text[32];

    sprintf(text, "%ld", (long)v);
    return kit_set(k, id, f, elem, text);
}

void kit_revert_field(int k, df_i32 id, int f)
{
    df_u8 v[KIT_VALUE];

    if (!valid(k, id, f) || f == 0) { return; }
    if (new_index(k, id) >= 0) { default_value(&g_kind[k], f, v); put_field(k, id, f, v); }
    else { put_field(k, id, f, 0); }
}

void kit_revert_record(int k, df_i32 id)
{
    int f;

    kit_step_begin();
    for (f = 1; f < kit_fields(k); f++) { kit_revert_field(k, id, f); }
    kit_step_end();
}

/* ---------------------------------------------------------------- ids */

/* 1 when any file in DATA\ (loaded or not), the base or the plugin has this record. */
static int id_used(int k, df_i32 id)
{
    int i;

    if (kit_record_index(k, id) >= 0) { return 1; }
    for (i = 0; i < g_nfile; i++) {
        int dk, r;

        if (!g_file[i].dat || (dk = dat_find_tag(g_file[i].dat, g_kind[k].tag)) < 0) { continue; }
        for (r = 0; r < dat_rows(g_file[i].dat, dk); r++) {
            df_i32 iv;
            float fv;

            dat_number(g_file[i].dat, dk, r, 0, 0, &iv, &fv);
            if (iv == id) { return 1; }
        }
    }
    return 0;
}

df_i32 kit_next_id(int k)
{
    const KitTable *t;
    Kind *kd = kind_at(k);
    df_i32 id, top = -1;
    int i;

    if (!kd) { return -1; }
    t = kitref_table(kd->tag);
    if (t && t->fixed) { return -1; }
    if (df_eq(kd->tag, "IGRP")) { return -1; }
    if (df_eq(kd->tag, "TMPL")) {
        for (id = ITEM_TEMPLATES_BASE; id < ITEM_TEMPLATES_MOST; id++) {
            if (!id_used(k, id)) { return id; }
        }
        return -1;
    }
    for (i = 0; i < kd->nid; i++) { if (kd->id[i] > top) { top = kd->id[i]; } }
    for (id = top + 1; id_used(k, id); id++) { }
    return id;
}

df_i32 kit_new_record(int k, df_i32 from, df_i32 id)
{
    Kind *kd = kind_at(k);
    df_u8 v[KIT_VALUE];
    int f;

    g_refusal[0] = 0;
    if (!kd) { return -1; }
    if (g_active < 0) { say(g_refusal, (int)sizeof(g_refusal), "No active plugin: choose one in Data Files."); return -1; }
    if (kitref_table(kd->tag) && kitref_table(kd->tag)->fixed) { say(g_refusal, (int)sizeof(g_refusal), "This table's rows are the game's code: none can be added."); return -1; }
    if (from >= 0 && kit_record_index(k, from) < 0) { say(g_refusal, (int)sizeof(g_refusal), "No record to copy."); return -1; }
    if (id < 0 && df_eq(kd->tag, "NAME") && from >= 0) {
        /* A name piece goes at the next free place of the set it was copied from (names.c reads a set from 0 up). */
        df_i32 set = from - from % NAME_PER_SET;

        for (id = set; id < set + NAME_PER_SET && id_used(k, id); id++) { }
        if (id == set + NAME_PER_SET) { say(g_refusal, (int)sizeof(g_refusal), "That set of names is full."); return -1; }
    }
    if (id < 0) { id = kit_next_id(k); }
    if (id < 0) { say(g_refusal, (int)sizeof(g_refusal), df_eq(kd->tag, "IGRP") ? "List a template in a group instead." : "No free id in this table."); return -1; }
    if (kit_record_index(k, id) >= 0) { sprintf(g_refusal, "Id %ld is taken.", (long)id); return -1; }
    kit_step_begin();
    put_record(k, id, 1);
    for (f = 1; f < kd->nfield; f++) {
        if (from >= 0) { value_of(k, from, f, v); } else { default_value(kd, f, v); }
        put_field(k, id, f, v);
    }
    kit_step_end();
    return id;
}

int kit_remove_record(int k, df_i32 id)
{
    int f;

    if (new_index(k, id) < 0) { say(g_refusal, (int)sizeof(g_refusal), "Only a record new in the active plugin can be removed."); return 0; }
    kit_step_begin();
    for (f = 1; f < kit_fields(k); f++) { put_field(k, id, f, 0); }
    put_record(k, id, 0);
    kit_step_end();
    return 1;
}

int kit_group_next(int group)
{
    int k = kit_kind_of("IGRP"), place;

    if (k < 0) { return -1; }
    for (place = 0; place < ITEM_GROUP_KINDS_MOST; place++) {
        if (kit_record_index(k, ITEM_GROUP_ID(group, place)) < 0) { return place; }
    }
    return -1;
}

df_i32 kit_list_in_group(df_i32 t, int group, int slot, int stats_from)
{
    int k = kit_kind_of("IGRP"), place = kit_group_next(group), ws = kit_kind_of("WPNS");
    df_i32 id;

    if (k < 0 || place < 0) { say(g_refusal, (int)sizeof(g_refusal), "That group has no free place."); return -1; }
    id = ITEM_GROUP_ID(group, place);
    kit_step_begin();
    if (kit_new_record(k, -1, id) < 0) { kit_step_end(); return -1; }
    kit_set_int(k, id, kit_field_of(k, "template"), 0, t);
    kit_set_int(k, id, kit_field_of(k, "slot"), 0, slot);
    if (group == ITEM_GROUP_WEAPON && ws >= 0 && kit_record_index(ws, place) < 0) {
        kit_new_record(ws, stats_from >= 0 && kit_record_index(ws, stats_from) >= 0 ? stats_from : -1, place);
    }
    kit_step_end();
    return id;
}

/* ---------------------------------------------------------------- labels and provenance */

/* The row of id in file i's table tag, -1 for none; *dk its kind there. */
static int file_row(int i, const char *tag, df_i32 id, int *dk)
{
    int r;

    if (!g_file[i].dat || (*dk = dat_find_tag(g_file[i].dat, tag)) < 0) { return -1; }
    for (r = 0; r < dat_rows(g_file[i].dat, *dk); r++) {
        df_i32 iv;
        float fv;

        dat_number(g_file[i].dat, *dk, r, 0, 0, &iv, &fv);
        if (iv == id) { return r; }
    }
    return -1;
}

static void label_of(const char *tag, df_i32 id, char *dst, int cap)
{
    int k = kit_kind_of(tag);

    dst[0] = 0;
    if (k >= 0 && kit_record_index(k, id) >= 0) { kit_record_label(k, id, dst, cap); }
}

void kit_record_label(int k, df_i32 id, char *dst, int cap)
{
    Kind *kd = kind_at(k);
    const KitTable *t;
    char a[KIT_TEXT], b[KIT_TEXT];
    df_i32 v;

    if (cap > 0) { dst[0] = 0; }
    if (!kd || kit_record_index(k, id) < 0) { return; }
    t = kitref_table(kd->tag);
    if (df_eq(kd->tag, "IGRP")) {
        int group = (int)(id / ITEM_GROUP_STRIDE), place = (int)(id % ITEM_GROUP_STRIDE);

        kit_get_int(k, id, kit_field_of(k, "template"), 0, &v);
        label_of("TMPL", v, a, (int)sizeof(a));
        sprintf(b, "%s %d: %s", kitref_name_of(KIT_NAMES_GROUP, group), place, a);
        say(dst, cap, b);
        return;
    }
    if (df_eq(kd->tag, "WPNS")) {
        int ig = kit_kind_of("IGRP");

        if (ig >= 0 && kit_get_int(ig, ITEM_GROUP_ID(ITEM_GROUP_WEAPON, id), kit_field_of(ig, "template"), 0, &v)) { label_of("TMPL", v, dst, cap); }
        return;
    }
    if (df_eq(kd->tag, "WEAP") || df_eq(kd->tag, "ARMR")) { label_of("ITEM", id, dst, cap); return; }
    if (df_eq(kd->tag, "DISD")) { label_of("DISE", id, dst, cap); return; }
    if (df_eq(kd->tag, "LIST") || df_eq(kd->tag, "TXTS")) {
        kit_get_text(k, id, kit_field_of(k, "name"), a, (int)sizeof(a));
        kit_get_text(k, id, kit_field_of(k, df_eq(kd->tag, "LIST") ? "part" : "place"), b, 32);
        strcat(a, df_eq(kd->tag, "LIST") ? " part " : " ");
        strcat(a, b);
        say(dst, cap, a);
        return;
    }
    if (t && t->label) { kit_get_text(k, id, kit_field_of(k, t->label), dst, cap); return; }
    if (!t) {
        int f;

        for (f = 1; f < kd->nfield; f++) {
            if (kd->field[f].type == REC_TEXT) { kit_get_text(k, id, f, dst, cap); return; }
        }
    }
}

/* The load order's files in the order the game merges them, MAIN.DAT first, the active plugin where it stands (last when it is not yet in the order). */
static int merge_order(int *out)
{
    int i, n = 0, active_in = 0;

    for (i = 0; i < g_nfile; i++) {
        if (g_file[i].loaded) { out[n++] = i; if (i == g_active) { active_in = 1; } }
    }
    if (g_active >= 0 && !active_in) { out[n++] = g_active; }
    return n;
}

void kit_record_from(int k, df_i32 id, char *dst, int cap)
{
    int order[KIT_FILES], n, i, dk;
    Kind *kd = kind_at(k);

    if (cap > 0) { dst[0] = 0; }
    if (!kd) { return; }
    if (kit_record_state(k, id) == KIT_REC_NEW || kit_record_state(k, id) == KIT_REC_CHANGED) { say(dst, cap, g_file[g_active].name); return; }
    n = merge_order(order);
    for (i = n - 1; i > 0; i--) {
        if (order[i] != g_active && file_row(order[i], kd->tag, id, &dk) >= 0) { say(dst, cap, g_file[order[i]].name); return; }
    }
    if (base_row(kd, id) >= 0) { say(dst, cap, g_file[0].name); }
}

int kit_sources(int k, df_i32 id, int f, KitSource *out, int cap)
{
    int order[KIT_FILES], n, i, got = 0;
    Kind *kd = kind_at(k);

    if (!kd || f < 0 || f >= kd->nfield) { return 0; }
    n = merge_order(order);
    for (i = 0; i < n && got < cap; i++) {
        int file = order[i], dk, row, df;

        if (file == g_active) {
            if (change_index(k, id, f) >= 0) { out[got].file = file; kit_get_text(k, id, f, out[got].value, (int)sizeof(out[got].value)); got++; }
            continue;
        }
        row = file_row(file, kd->tag, id, &dk);
        if (row < 0) { continue; }
        for (df = 0; df < dat_fields(g_file[file].dat, dk); df++) {
            char name[REC_NAME];
            int type, size, count;

            dat_field(g_file[file].dat, dk, df, name, (int)sizeof(name), &type, &size, &count);
            if (df_eq(name, kd->field[f].name)) {
                out[got].file = file;
                dat_values(g_file[file].dat, dk, row, df, out[got].value, (int)sizeof(out[got].value));
                got++;
                break;
            }
        }
    }
    return got;
}

int kit_overridden(int k, df_i32 id, int f, char *by, int cap)
{
    KitSource src[KIT_FILES];
    int n, i, seen = 0;

    if (cap > 0) { by[0] = 0; }
    if (g_active < 0 || change_index(k, id, f) < 0) { return 0; }
    n = kit_sources(k, id, f, src, KIT_FILES);
    for (i = 0; i < n; i++) {
        if (src[i].file == g_active) { seen = 1; }
        else if (seen) { say(by, cap, g_file[src[i].file].name); }
    }
    return by[0] != 0;
}

/* ---------------------------------------------------------------- use info */

int kit_uses(int k, df_i32 id, KitUse *out, int cap)
{
    Kind *kd = kind_at(k);
    int r, got = 0;

    if (!kd) { return 0; }
    for (r = 0; r < kitref_refs(); r++) {
        const char *from, *field, *to;
        int fk, ff, i;

        kitref_ref_at(r, &from, &field, &to);
        if (!df_eq(to, kd->tag) || (fk = kit_kind_of(from)) < 0) { continue; }
        if (df_eq(field, "id")) {
            if (kit_record_index(fk, id) >= 0 && got < cap) { out[got].kind = fk; out[got].id = id; out[got].field = 0; got++; }
            continue;
        }
        if ((ff = kit_field_of(fk, field)) < 0) { continue; }
        for (i = 0; i < kit_records(fk) && got < cap; i++) {
            df_i32 rid = kit_record_id(fk, i), v;
            int e, type, size, count;

            kit_field(fk, ff, &type, &size, &count);
            for (e = 0; e < count; e++) {
                if (kit_get_int(fk, rid, ff, e, &v) && v == id) { out[got].kind = fk; out[got].id = rid; out[got].field = ff; got++; break; }
            }
        }
    }
    /* A weapon place's stats row (WPNS by the place in the weapons group). */
    if (df_eq(kd->tag, "IGRP") && id / ITEM_GROUP_STRIDE == ITEM_GROUP_WEAPON) {
        int ws = kit_kind_of("WPNS");

        if (ws >= 0 && kit_record_index(ws, id % ITEM_GROUP_STRIDE) >= 0 && got < cap) {
            out[got].kind = ws; out[got].id = id % ITEM_GROUP_STRIDE; out[got].field = 0; got++;
        }
    }
    return got;
}

/* ---------------------------------------------------------------- conflicts */

int kit_conflicts(KitConflict *out, int cap)
{
    int order[KIT_FILES], n, i, got = 0, k;

    n = merge_order(order);
    for (k = 0; k < g_nkind; k++) {
        Kind *kd = &g_kind[k];
        int r;

        for (r = 0; r < kd->nid && got < cap; r++) {
            df_i32 id = kd->id[r];
            int f;

            for (f = 1; f < kd->nfield && got < cap; f++) {
                int files = 0, winner = -1;

                for (i = 1; i < n; i++) {
                    int file = order[i], dk, row, df;

                    if (file == g_active) {
                        if (change_index(k, id, f) >= 0) { files++; winner = file; }
                        continue;
                    }
                    row = file_row(file, kd->tag, id, &dk);
                    if (row < 0) { continue; }
                    for (df = 1; df < dat_fields(g_file[file].dat, dk); df++) {
                        char name[REC_NAME];
                        int type, size, count;

                        dat_field(g_file[file].dat, dk, df, name, (int)sizeof(name), &type, &size, &count);
                        if (df_eq(name, kd->field[f].name)) { files++; winner = file; break; }
                    }
                }
                if (files >= 2) { out[got].kind = k; out[got].id = id; out[got].field = f; out[got].files = files; out[got].winner = winner; got++; }
            }
        }
    }
    return got;
}

/* ---------------------------------------------------------------- the plugin's bytes */

typedef struct Out { df_u8 *p; df_u32 n, cap; int full; } Out;

static int out_put(void *ctx, const void *src, df_u32 n)
{
    Out *o = (Out *)ctx;

    if (o->n + n > o->cap) { o->full = 1; return 0; }
    memcpy(o->p + o->n, src, n);
    o->n += n;
    return 1;
}

#define MASK_WORDS ((REC_FIELDS + 31) / 32)
typedef struct RecMask { df_i32 id; df_u32 m[MASK_WORDS]; int done; } RecMask;

/* The plugin's records of kind k with the fields each sets. How many; *out malloc'd. */
static int plugin_masks(int k, RecMask **out)
{
    int i, n = 0, cap = 0;
    RecMask *m = 0;

    for (i = 0; i < g_nchange + g_nnew; i++) {
        df_i32 id;
        int j, f = -1;

        if (i < g_nchange) { if (g_change[i].kind != k) { continue; } id = g_change[i].id; f = g_change[i].field; }
        else { if (g_new[i - g_nchange].kind != k) { continue; } id = g_new[i - g_nchange].id; }
        for (j = 0; j < n && m[j].id != id; j++) { }
        if (j == n) {
            RecMask *p = (RecMask *)grow(m, &cap, n + 1, sizeof(RecMask));

            if (!p) { free(m); *out = 0; return 0; }
            m = p;
            memset(&m[n], 0, sizeof(m[n]));
            m[n].id = id;
            n++;
        }
        if (f > 0) { m[j].m[f / 32] |= 1u << (f % 32); }
    }
    *out = m;
    return n;
}

int kit_plugin_records(int k)
{
    int kk, total = 0;

    for (kk = 0; kk < g_nkind; kk++) {
        RecMask *m;
        int n;

        if (k >= 0 && kk != k) { continue; }
        n = plugin_masks(kk, &m);
        free(m);
        total += n;
    }
    return total;
}

static int align_to(int at, int size) { int a = size >= 4 ? 4 : size == 2 ? 2 : 1; return (at + a - 1) / a * a; }

/* One chunk: the records of kind k whose mask is m's, the id and those fields. */
static int put_group(Out *o, int k, RecMask *recs, int n, int first)
{
    Kind *kd = &g_kind[k];
    RecField fields[REC_FIELDS];
    int index[REC_FIELDS];
    RecSchema schema;
    int nf = 0, at, f, r, rows = 0, row_size;
    df_u8 *buf;
    int ok;

    for (f = 0; f < kd->nfield; f++) {
        if (f == 0 || (recs[first].m[f / 32] & (1u << (f % 32)))) {
            at = nf ? align_to((int)fields[nf - 1].offset + value_bytes(&kd->field[index[nf - 1]]), kd->field[f].type == REC_TEXT ? 1 : kd->field[f].size) : 0;
            fields[nf].name = kd->field[f].name;
            fields[nf].type = (df_u8)kd->field[f].type;
            fields[nf].size = (df_u8)kd->field[f].size;
            fields[nf].count = (df_u16)(kd->field[f].type == REC_TEXT ? 1 : kd->field[f].count);
            fields[nf].offset = (df_u16)at;
            index[nf++] = f;
        }
    }
    row_size = align_to((int)fields[nf - 1].offset + value_bytes(&kd->field[index[nf - 1]]), 4);
    for (r = first; r < n; r++) {
        if (!recs[r].done && !memcmp(recs[r].m, recs[first].m, sizeof(recs[first].m))) { rows++; }
    }
    buf = (df_u8 *)calloc((size_t)rows, (size_t)row_size);
    if (!buf) { return 0; }
    rows = 0;
    for (r = first; r < n; r++) {
        int i;

        if (recs[r].done || memcmp(recs[r].m, recs[first].m, sizeof(recs[first].m))) { continue; }
        recs[r].done = 1;
        put_elem(buf + rows * row_size, kd->field[0].type, kd->field[0].size, recs[r].id, 0.0f);
        for (i = 1; i < nf; i++) {
            df_u8 v[KIT_VALUE];

            value_of(k, recs[r].id, index[i], v);
            memcpy(buf + rows * row_size + fields[i].offset, v, (size_t)value_bytes(&kd->field[index[i]]));
        }
        rows++;
    }
    schema.tag = kd->tag; schema.table = kd->table; schema.field = fields; schema.nfield = nf;
    schema.row_size = (df_u16)row_size; schema.defaults = 0;
    ok = rec_put_rows(out_put, o, &schema, buf, rows, 0, 0);
    free(buf);
    return ok;
}

typedef struct PicRow { df_u16 id; df_u16 records; } PicRow;
static const RecField g_pic_fields[] = {
    REC_FIELD("id", REC_UINT, PicRow, id),
    REC_FIELD("records", REC_UINT, PicRow, records)
};
static const RecSchema g_pic_schema = { PICTURE_TAG, PICTURE_TABLE, g_pic_fields, 2, (df_u16)sizeof(PicRow), 0 };

df_u32 kit_plugin_bytes(df_u8 *dst, df_u32 cap)
{
    Out o;
    RecHead head[2];
    int k;

    if (g_active < 0) { return 0; }
    o.p = dst; o.n = 0; o.cap = cap; o.full = 0;
    memset(head, 0, sizeof(head));
    head[0].role = REC_HEAD_SELF; df_copy(head[0].name, g_file[g_active].name, REC_NAME);
    head[1].id = 1; head[1].role = REC_HEAD_NEEDS; df_copy(head[1].name, MAIN_NAME, REC_NAME);
    if (!rec_put_begin(out_put, &o) || !rec_put_rows(out_put, &o, &rec_head_schema, head, 2, 0, 0)) { return 0; }
    for (k = 0; k < g_nkind; k++) {
        RecMask *m;
        int n = plugin_masks(k, &m), r;

        for (r = 0; r < n; r++) {
            if (!m[r].done && !put_group(&o, k, m, n, r)) { free(m); return 0; }
        }
        free(m);
    }
    if (g_pic_archive >= 0 && g_pic_disk + g_pic_nnew > 0) {
        PicRow row;

        row.id = (df_u16)g_pic_archive; row.records = (df_u16)(g_pic_disk + g_pic_nnew);
        if (!rec_put_rows(out_put, &o, &g_pic_schema, &row, 1, 0, 0)) { return 0; }
    }
    return o.full ? 0 : o.n;
}

/* ---------------------------------------------------------------- dfrec text */

typedef struct Text { char *p; df_u32 n, cap; int full; } Text;

static void text_add(Text *t, const char *s)
{
    df_u32 n = (df_u32)strlen(s);

    if (t->n + n + 1 > t->cap) { t->full = 1; return; }
    memcpy(t->p + t->n, s, n);
    t->n += n;
    t->p[t->n] = 0;
}

static const char *type_word(int type) { return type == REC_INT ? "int" : type == REC_UINT ? "uint" : type == REC_FLOAT ? "float" : "text"; }

df_u32 kit_plugin_text(char *dst, df_u32 cap)
{
    Text t;
    int k;
    char line[KIT_TEXT + 64], value[KIT_TEXT];

    if (g_active < 0 || cap < 1) { return 0; }
    t.p = dst; t.n = 0; t.cap = cap; t.full = 0;
    dst[0] = 0;
    sprintf(line, "# %s, written by FALLKIT (docs/fallkit.md). Build it with: dfrec build this.txt %s\nneeds = " MAIN_NAME "\n", g_file[g_active].name,
            g_file[g_active].name);
    text_add(&t, line);
    for (k = 0; k < g_nkind; k++) {
        Kind *kd = &g_kind[k];
        RecMask *m;
        int n = plugin_masks(k, &m), r, f;

        if (n && !kd->schema) {
            /* A table the game does not know: declared for dfrec (docs/data.md, a mod's own table). */
            sprintf(line, "\n[table %s %s]\n", kd->tag, kd->table);
            text_add(&t, line);
            for (f = 0; f < kd->nfield; f++) {
                if (kd->field[f].type == REC_TEXT) { sprintf(line, "field = %s text %d\n", kd->field[f].name, kd->field[f].size); }
                else if (kd->field[f].count > 1) { sprintf(line, "field = %s %s%d %d\n", kd->field[f].name, type_word(kd->field[f].type), kd->field[f].size * 8, kd->field[f].count); }
                else { sprintf(line, "field = %s %s%d\n", kd->field[f].name, type_word(kd->field[f].type), kd->field[f].size * 8); }
                text_add(&t, line);
            }
        }
        for (r = 0; r < n; r++) {
            sprintf(line, "\n[%s %ld]\n", kd->table, (long)m[r].id);
            text_add(&t, line);
            for (f = 1; f < kd->nfield; f++) {
                if (!(m[r].m[f / 32] & (1u << (f % 32)))) { continue; }
                kit_get_text(k, m[r].id, f, value, (int)sizeof(value));
                sprintf(line, "%s = %s\n", kd->field[f].name, value);
                text_add(&t, line);
            }
        }
        free(m);
    }
    return t.full ? 0 : t.n;
}

/* ---------------------------------------------------------------- pictures */

static int other_plugin_owns(int archive)
{
    int i;

    for (i = 0; i < g_nfile; i++) {
        int dk, r;

        if (i == g_active || !g_file[i].dat || (dk = dat_find_tag(g_file[i].dat, PICTURE_TAG)) < 0) { continue; }
        for (r = 0; r < dat_rows(g_file[i].dat, dk); r++) {
            df_i32 iv;
            float fv;

            dat_number(g_file[i].dat, dk, r, 0, 0, &iv, &fv);
            if (iv == archive) { return 1; }
        }
    }
    return 0;
}

static int arena_has(int archive)
{
    char name[32];
    VfsFile *f;

    texture_filename(archive, name, (int)sizeof(name));
    f = vfs_open(name);
    if (!f) { return 0; }
    vfs_close(f);
    return 1;
}

int kit_picture_archive(void)
{
    int a;

    if (g_active < 0) { return -1; }
    if (g_pic_archive >= 0) { return g_pic_archive; }
    for (a = TEXTURE_FILES - 1; a >= TEXTURE_FIRST_FREE; a--) {
        if (!arena_has(a) && !texture_mod(a) && !other_plugin_owns(a)) { g_pic_archive = a; g_pic_disk = 0; return a; }
    }
    return -1;
}

int kit_picture_records(void) { return g_pic_disk + g_pic_nnew; }
int kit_picture_archive_peek(void) { return g_active >= 0 ? g_pic_archive : -1; }

df_i32 kit_picture_add(const df_u8 *index, int w, int h)
{
    int a = kit_picture_archive();
    KitPicture *p;

    g_refusal[0] = 0;
    if (a < 0) { say(g_refusal, (int)sizeof(g_refusal), g_active < 0 ? "No active plugin." : "No free TEXTURE number."); return -1; }
    if (w < 1 || h < 1 || w > KITPIC_SIDE || h > KITPIC_SIDE) { sprintf(g_refusal, "A picture is at most %d x %d.", KITPIC_SIDE, KITPIC_SIDE); return -1; }
    if (g_pic_disk + g_pic_nnew >= PICTURES_MOST) { sprintf(g_refusal, "An archive holds %d item pictures at most.", PICTURES_MOST); return -1; }
    p = &g_pic_new[g_pic_nnew];
    p->index = (df_u8 *)malloc((size_t)(w * h));
    if (!p->index) { return -1; }
    memcpy(p->index, index, (size_t)(w * h));
    p->w = w; p->h = h;
    g_pic_nnew++;
    g_dirty++;
    return (df_i32)a * IMAGE_ARCHIVE_STRIDE + g_pic_disk + g_pic_nnew - 1;
}

int kit_picture_pending(df_i32 number, const df_u8 **index, int *w, int *h)
{
    int r;

    if (g_pic_archive < 0 || number / IMAGE_ARCHIVE_STRIDE != g_pic_archive) { return 0; }
    r = (int)(number % IMAGE_ARCHIVE_STRIDE) - g_pic_disk;
    if (r < 0 || r >= g_pic_nnew) { return 0; }
    *index = g_pic_new[r].index; *w = g_pic_new[r].w; *h = g_pic_new[r].h;
    return 1;
}

static void pictures_forget(void)
{
    int i;

    for (i = 0; i < g_pic_nnew; i++) { kitpic_free(&g_pic_new[i]); }
    g_pic_nnew = 0;
    g_pic_archive = -1;
    g_pic_disk = 0;
}

/* ---------------------------------------------------------------- writing files */

static int write_file(const char *temp, const char *name, const df_u8 *bytes, df_u32 n)
{
    if (!fs_create(temp)) { sprintf(g_error, "%s could not be created.", temp); return 0; }
    if (n && !fs_append(bytes, n)) { fs_abort(); sprintf(g_error, "%s could not be written (disk full?).", temp); return 0; }
    if (!fs_finish()) { fs_delete(temp); sprintf(g_error, "%s could not be written (disk full?).", temp); return 0; }
    if (!fs_move(temp, name)) { fs_delete(temp); sprintf(g_error, "%s could not take the place of %s.", temp, name); return 0; }
    return 1;
}

static int write_pictures(void)
{
    KitPicture pics[PICTURES_MOST];
    char name[48], temp[48], stem[24];
    df_u8 *old, *bytes;
    df_u32 n = 0, size;
    int count = 0, i, ok;

    if (g_pic_archive < 0 || !g_pic_nnew) { return 1; }
    texture_filename(g_pic_archive, stem, (int)sizeof(stem));
    sprintf(name, PICTURE_DIR "\\%s", stem);
    sprintf(temp, PICTURE_DIR "\\FALLKIT.TMP");
    old = fs_read_beside(name, &n);
    if (old) { count = kitpic_archive_read(old, n, pics, PICTURES_MOST); }
    if (old && count != g_pic_disk) {
        for (i = 0; i < count; i++) { kitpic_free(&pics[i]); }
        sprintf(g_error, "%s is not the archive this plugin wrote.", name);
        return 0;
    }
    for (i = 0; i < g_pic_nnew && count < PICTURES_MOST; i++) { pics[count++] = g_pic_new[i]; }
    bytes = kitpic_archive_bytes(pics, count, g_file[g_active].name, &size);
    for (i = 0; i < g_pic_disk; i++) { kitpic_free(&pics[i]); }
    if (!bytes) { sprintf(g_error, "The pictures could not be made into %s.", name); return 0; }
    ok = fs_make_dirs(PICTURE_DIR) && write_file(temp, name, bytes, size);
    free(bytes);
    if (!ok) { return 0; }
    for (i = 0; i < g_pic_nnew; i++) { kitpic_free(&g_pic_new[i]); }
    g_pic_disk = count;
    g_pic_nnew = 0;
    texture_mods_scan();
    texture_forget(g_pic_archive);
    return 1;
}

static int order_names(char names[][BOOKS_NAME], int cap)
{
    df_u32 n = 0;
    df_u8 *text = fs_read_beside(ORDER_NAME, &n);

    return books_order(text, text ? n : 0, names, cap);
}

static int write_order(const char *const *names, int n)
{
    char *text;
    size_t size = 128 + (size_t)n * (KIT_FILE_NAME + 2);
    int i, ok;

    text = (char *)malloc(size);
    if (!text) { return 0; }
    strcpy(text, "# The mods GFALL loads after MAIN.DAT, in order. Written by FALLKIT.\r\n");
    for (i = 0; i < n; i++) { strcat(text, names[i]); strcat(text, "\r\n"); }
    ok = fs_make_dir(DATA_DIR) && write_file(ORDER_TEMP, ORDER_NAME, (const df_u8 *)text, (df_u32)strlen(text));
    free(text);
    return ok;
}

int kit_save(void)
{
    char name[48], temp[48], back[48], stem[KIT_FILE_NAME];
    df_u8 *bytes = 0, *old;
    df_u32 cap = 1u << 20, n = 0, oldn = 0;
    char order[KIT_FILES][BOOKS_NAME];
    int norder, i, listed = 0;

    g_error[0] = 0;
    if (g_active < 0) { say(g_error, (int)sizeof(g_error), "No active plugin to save."); return 0; }
    for (;;) {
        df_u8 *p = (df_u8 *)realloc(bytes, cap);

        if (!p) { free(bytes); say(g_error, (int)sizeof(g_error), "No memory for the plugin."); return 0; }
        bytes = p;
        n = kit_plugin_bytes(bytes, cap);
        if (n || cap >= FILE_MOST) { break; }
        cap *= 2;
    }
    if (!n) { free(bytes); say(g_error, (int)sizeof(g_error), "The plugin could not be made."); return 0; }
    df_copy(stem, g_file[g_active].name, (int)sizeof(stem));
    stem[strlen(stem) - 4] = 0;
    sprintf(name, DATA_DIR "\\%s" DAT_SUFFIX, stem);
    sprintf(temp, DATA_DIR "\\%s.TMP", stem);
    sprintf(back, DATA_DIR "\\%s.BAK", stem);
    if (!fs_make_dir(DATA_DIR)) { free(bytes); sprintf(g_error, "%s could not be made.", DATA_DIR); return 0; }
    old = fs_read_beside(name, &oldn);
    if (old && !write_file(temp, back, old, oldn)) { free(bytes); return 0; }
    if (!write_pictures() || !write_file(temp, name, bytes, n)) { free(bytes); return 0; }
    /* The plugin is now this file. */
    free(g_file[g_active].bytes);
    g_file[g_active].bytes = bytes;
    g_file[g_active].size = n;
    if (g_file[g_active].dat) { dat_close(g_file[g_active].dat); }
    g_file[g_active].dat = dat_open(bytes, n);
    norder = order_names(order, KIT_FILES);
    for (i = 0; i < norder; i++) { if (same_fold(order[i], g_file[g_active].name)) { listed = 1; } }
    if (!listed && norder < KIT_FILES) {
        const char *names[KIT_FILES];

        for (i = 0; i < norder; i++) { names[i] = order[i]; }
        names[norder] = g_file[g_active].name;
        if (!write_order(names, norder + 1)) { return 0; }
    }
    g_file[g_active].loaded = 1;
    g_dirty = 0;
    return 1;
}

int kit_dirty(void) { return g_dirty != 0; }

/* ---------------------------------------------------------------- check */

/* A record's name in a message is cut to this many characters. */
#define ISSUE_LABEL 64

static void issue(KitIssue *out, int cap, int *got, int level, int k, df_i32 id, const char *text)
{
    if (*got >= cap) { return; }
    out[*got].level = level; out[*got].kind = k; out[*got].id = id;
    say(out[*got].text, (int)sizeof(out[*got].text), text);
    (*got)++;
}

/* 1 when the picture number names a picture the game can open, or one added and not saved. */
static int picture_there(df_i32 number)
{
    const df_u8 *ix;
    int w, h;

    if (kit_picture_pending(number, &ix, &w, &h)) { return 1; }
    return texture_size((int)(number / IMAGE_ARCHIVE_STRIDE), (int)(number % IMAGE_ARCHIVE_STRIDE), &w, &h);
}

int kit_check(KitIssue *out, int cap)
{
    int got = 0, k, pass;
    /* A label is cut to ISSUE_LABEL characters in a message; the message to KitIssue's text. */
    char text[KIT_TEXT], label[ISSUE_LABEL];

    if (g_active < 0) { return 0; }
    for (pass = 0; pass < 2; pass++) {
        for (k = 0; k < g_nkind; k++) {
            Kind *kd = &g_kind[k];
            const KitTable *t = kitref_table(kd->tag);
            RecMask *m;
            int n = plugin_masks(k, &m), r, f;

            for (r = 0; r < n; r++) {
                df_i32 id = m[r].id, v;
                int fresh = new_index(k, id) >= 0;

                kit_record_label(k, id, label, (int)sizeof(label));
                if (pass == 0) {
                    if (df_eq(kd->tag, "IGRP")) {
                        int tk = kit_kind_of("TMPL"), place = (int)(id % ITEM_GROUP_STRIDE), p;

                        if (kit_get_int(k, id, kit_field_of(k, "template"), 0, &v) && (tk < 0 || kit_record_index(tk, v) < 0)) {
                            sprintf(text, "Item group place %ld names template %ld, which no loaded file has.", (long)id, (long)v);
                            issue(out, cap, &got, KIT_ISSUE_ERROR, k, id, text);
                        }
                        if (place >= ITEM_GROUP_KINDS_MOST) {
                            sprintf(text, "Item group place %d is past the %d a group holds.", place, ITEM_GROUP_KINDS_MOST);
                            issue(out, cap, &got, KIT_ISSUE_ERROR, k, id, text);
                        }
                        for (p = 0; fresh && p < place; p++) {
                            if (kit_record_index(k, id - place + p) < 0) {
                                sprintf(text, "%s: place %d of its group is missing, so the game never rolls this one.", label, p);
                                issue(out, cap, &got, KIT_ISSUE_ERROR, k, id, text);
                                break;
                            }
                        }
                    }
                    if (df_eq(kd->tag, "TMPL")) {
                        if (id >= ITEM_TEMPLATES_MOST) {
                            sprintf(text, "Template %ld is past the %d the game holds.", (long)id, ITEM_TEMPLATES_MOST);
                            issue(out, cap, &got, KIT_ISSUE_ERROR, k, id, text);
                        }
                        for (f = 1; f < kd->nfield; f++) {
                            KitSays s;

                            kitref_field(kd->tag, kd->field[f].name, &s);
                            if (s.says == KIT_SAYS_PICTURE && kit_get_int(k, id, f, 0, &v) && v && !picture_there(v)) {
                                sprintf(text, "%s: %s %ld is record %ld of TEXTURE.%03ld, which is not there.", label, kd->field[f].name, (long)v,
                                        (long)(v % IMAGE_ARCHIVE_STRIDE), (long)(v / IMAGE_ARCHIVE_STRIDE));
                                issue(out, cap, &got, KIT_ISSUE_ERROR, k, id, text);
                            }
                        }
                    }
                } else {
                    char by[KIT_FILE_NAME];
                    int i, other = 0;

                    if (fresh && t && !t->grows) {
                        sprintf(text, "%s %ld is new, but the game reads only its own rows of %s.", kd->table, (long)id, t->title);
                        issue(out, cap, &got, KIT_ISSUE_WARNING, k, id, text);
                    }
                    for (i = 0; fresh && i < g_nfile && !other; i++) {
                        int dk;

                        if (i != g_active && file_row(i, kd->tag, id, &dk) >= 0) {
                            sprintf(text, "%.15s %ld is new here, but %.15s has a record of that id too.", kd->table, (long)id, g_file[i].name);
                            issue(out, cap, &got, KIT_ISSUE_WARNING, k, id, text);
                            other = 1;
                        }
                    }
                    for (f = 1; f < kd->nfield; f++) {
                        if ((m[r].m[f / 32] & (1u << (f % 32))) && kit_overridden(k, id, f, by, (int)sizeof(by))) {
                            sprintf(text, "%s %ld: %s is set by %s too, later in the load order, which wins.", kd->table, (long)id, kd->field[f].name, by);
                            issue(out, cap, &got, KIT_ISSUE_WARNING, k, id, text);
                        }
                    }
                    if (fresh && df_eq(kd->tag, "TMPL")) {
                        KitUse use[4];

                        if (!kit_uses(k, id, use, 4)) {
                            sprintf(text, "%s (template %ld) is in no item group, so nothing will ever make one.", label, (long)id);
                            issue(out, cap, &got, KIT_ISSUE_WARNING, k, id, text);
                        }
                    }
                    if (fresh && df_eq(kd->tag, "IGRP") && id / ITEM_GROUP_STRIDE == ITEM_GROUP_WEAPON) {
                        int ws = kit_kind_of("WPNS");

                        if (ws < 0 || kit_record_index(ws, id % ITEM_GROUP_STRIDE) < 0) {
                            sprintf(text, "%s has no weapon stats row: it strikes for no damage.", label);
                            issue(out, cap, &got, KIT_ISSUE_WARNING, k, id, text);
                        }
                    }
                }
            }
            free(m);
        }
    }
    return got;
}

/* ---------------------------------------------------------------- opening */

typedef struct Buf { df_u8 *p; df_u32 n, cap; } Buf;

static int put_buf(void *ctx, const void *src, df_u32 n)
{
    Buf *b = (Buf *)ctx;

    if (b->n + n > b->cap) {
        df_u32 cap = b->cap ? b->cap : 65536u;
        df_u8 *p;

        while (cap < b->n + n) { cap *= 2; }
        p = (df_u8 *)realloc(b->p, cap);
        if (!p) { return 0; }
        b->p = p; b->cap = cap;
    }
    memcpy(b->p + b->n, src, n);
    b->n += n;
    return 1;
}

typedef struct Listing { char names[KIT_FILES][KIT_FILE_NAME]; int n; } Listing;

static void list_dat(const char *name, int is_dir, void *ctx)
{
    Listing *l = (Listing *)ctx;

    if (is_dir || !ends_dat(name) || same_fold(name, MAIN_NAME) || strlen(name) >= KIT_FILE_NAME || l->n >= KIT_FILES) { return; }
    df_copy(l->names[l->n++], name, KIT_FILE_NAME);
}

static int cmp_name(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

static df_u8 *copy_bytes(const df_u8 *src, df_u32 n)
{
    df_u8 *p = (df_u8 *)malloc(n ? n : 1);

    if (p && n) { memcpy(p, src, n); }
    return p;
}

static void state_free(void)
{
    int i;

    for (i = 0; i < g_nfile; i++) {
        free(g_file[i].bytes);
        if (g_file[i].dat) { dat_close(g_file[i].dat); }
    }
    memset(g_file, 0, sizeof(g_file));
    g_nfile = 0;
    g_active = -1;
    if (g_base) { books_close(g_base); g_base = 0; }
    g_book = 0;
    for (i = 0; i < g_nkind; i++) { free(g_kind[i].base_id); free(g_kind[i].base_row); free(g_kind[i].id); }
    memset(g_kind, 0, sizeof(g_kind));
    g_nkind = 0;
    free(g_change); g_change = 0; g_nchange = g_capchange = 0;
    free(g_new); g_new = 0; g_nnew = g_capnew = 0;
    free(g_undo); g_undo = 0; g_nundo = g_capundo = g_done = 0;
    g_step = g_depth = g_step_open = 0;
    g_dirty = 0;
    pictures_forget();
    if (g_heap) { mem_heap_delete(g_heap); g_heap = 0; }
}

/* A kind for a table of a file: its fields added to the kind of its tag, made when new. */
static int kind_take(DatFile *f, int dk, int is_book)
{
    char tag[8], table[32];
    Kind *kd;
    int k, df, t;

    dat_kind(f, dk, tag, (int)sizeof(tag), table, (int)sizeof(table));
    if (df_eq(tag, "HEAD") || df_eq(tag, PICTURE_TAG) || dat_damaged(f, dk)) { return -1; }
    k = kit_kind_of(tag);
    if (k < 0) {
        if (g_nkind >= KIT_KINDS) { return -1; }
        k = g_nkind++;
        kd = &g_kind[k];
        df_copy(kd->tag, tag, (int)sizeof(kd->tag));
        df_copy(kd->table, table[0] ? table : tag, (int)sizeof(kd->table));
        kd->book = is_book ? dk : -1;
        for (t = 0; t < maindat_table_count(); t++) {
            RecTable *rt = maindat_table(t);

            if (rt && rt->schema && df_eq(rt->schema->tag, tag)) {
                kd->schema = rt->schema;
                if (!table[0]) { df_copy(kd->table, rt->schema->table, (int)sizeof(kd->table)); }
            }
        }
    }
    kd = &g_kind[k];
    for (df = 0; df < dat_fields(f, dk); df++) {
        char name[REC_NAME];
        int type, size, count, i;

        dat_field(f, dk, df, name, (int)sizeof(name), &type, &size, &count);
        for (i = 0; i < kd->nfield && !df_eq(kd->field[i].name, name); i++) { }
        if (i == kd->nfield) {
            if (kd->nfield >= REC_FIELDS) { continue; }
            df_copy(kd->field[i].name, name, REC_NAME);
            kd->field[i].type = type; kd->field[i].size = size; kd->field[i].count = count < 1 ? 1 : count;
            kd->field[i].book = -1;
            if (value_bytes(&kd->field[i]) > KIT_VALUE) { continue; }
            kd->nfield++;
        }
        if (is_book) { kd->field[i].book = df; }
    }
    return k;
}

typedef struct IdRow { df_i32 id; int row; } IdRow;
static int cmp_idrow(const void *a, const void *b) { return cmp_id(&((const IdRow *)a)->id, &((const IdRow *)b)->id); }

static void base_index(int k)
{
    Kind *kd = &g_kind[k];
    IdRow *pairs;
    int n, r;

    if (kd->book < 0) { return; }
    n = dat_rows(g_book, kd->book);
    pairs = (IdRow *)malloc(sizeof(IdRow) * (size_t)(n + 1));
    kd->base_id = (df_i32 *)malloc(sizeof(df_i32) * (size_t)(n + 1));
    kd->base_row = (int *)malloc(sizeof(int) * (size_t)(n + 1));
    if (!pairs || !kd->base_id || !kd->base_row) { free(pairs); return; }
    for (r = 0; r < n; r++) {
        float fv;

        dat_number(g_book, kd->book, r, 0, 0, &pairs[r].id, &fv);
        pairs[r].row = r;
    }
    qsort(pairs, (size_t)n, sizeof(IdRow), cmp_idrow);
    for (r = 0; r < n; r++) { kd->base_id[r] = pairs[r].id; kd->base_row[r] = pairs[r].row; }
    kd->nbase = n;
    free(pairs);
}

/* The active plugin's rows as changes over the base, with no undo: what the plugin already holds. */
static void active_take(void)
{
    DatFile *f = g_file[g_active].dat;
    int dk;

    if (!f || !dat_ok(f)) { return; }
    for (dk = 0; dk < dat_kinds(f); dk++) {
        char tag[8], table[32];
        int k, r, df;

        dat_kind(f, dk, tag, (int)sizeof(tag), table, (int)sizeof(table));
        if (df_eq(tag, PICTURE_TAG)) {
            df_i32 iv;
            float fv;

            if (dat_rows(f, dk) > 0) {
                dat_number(f, dk, 0, 0, 0, &iv, &fv); g_pic_archive = (int)iv;
                dat_number(f, dk, 0, 1, 0, &iv, &fv); g_pic_disk = (int)iv;
            }
            continue;
        }
        k = kit_kind_of(tag);
        if (k < 0) { continue; }
        for (r = 0; r < dat_rows(f, dk); r++) {
            df_i32 id;
            float fv;

            dat_number(f, dk, r, 0, 0, &id, &fv);
            if (base_row(&g_kind[k], id) < 0) { apply_record(k, id, 1); }
            for (df = 1; df < dat_fields(f, dk); df++) {
                char name[REC_NAME];
                int type, size, count, kf, e;
                df_u8 v[KIT_VALUE];

                dat_field(f, dk, df, name, (int)sizeof(name), &type, &size, &count);
                if ((kf = kit_field_of(k, name)) < 0) { continue; }
                value_of(k, id, kf, v);
                if (g_kind[k].field[kf].type == REC_TEXT) {
                    char text[KIT_VALUE];

                    dat_value(f, dk, r, df, 0, text, (int)sizeof(text));
                    memset(v, 0, KIT_VALUE);
                    strncpy((char *)v, text, (size_t)(g_kind[k].field[kf].size - 1));
                } else {
                    for (e = 0; e < count && e < g_kind[k].field[kf].count; e++) {
                        df_i32 iv;
                        float ffv;

                        dat_number(f, dk, r, df, e, &iv, &ffv);
                        put_elem(v + e * g_kind[k].field[kf].size, g_kind[k].field[kf].type, g_kind[k].field[kf].size, iv, ffv);
                    }
                }
                apply_field(k, id, kf, 1, v);
            }
        }
    }
}

static int load(const char *active)
{
    Buf cooked;
    const df_u8 *bytes[BOOKS_MAX];
    df_u32 sizes[BOOKS_MAX];
    const char *names[BOOKS_MAX];
    char order[KIT_FILES][BOOKS_NAME];
    char want[KIT_FILE_NAME];
    Listing listing;
    MemHeap *prev;
    df_u8 *main_bytes;
    df_u32 main_n = 0;
    int norder, i, j, nbase, k;

    state_free();
    g_heap = mem_heap_new();
    if (!g_heap) { say(g_error, (int)sizeof(g_error), "No memory."); return 0; }
    prev = mem_heap_use(g_heap);
    want[0] = 0;
    if (active && active[0]) { plugin_file(active, want, (int)sizeof(want)); }

    /* MAIN.DAT, or one cooked in memory as the game would (docs/fallkit.md, 4). */
    main_bytes = fs_read_beside(DATA_DIR "\\" MAIN_NAME, &main_n);
    g_cooked = 0;
    memset(&cooked, 0, sizeof(cooked));
    if (!main_bytes || maindat_stale(main_bytes, main_n)) {
        if (!maindat_import(put_buf, &cooked)) {
            free(cooked.p);
            mem_heap_use(prev);
            say(g_error, (int)sizeof(g_error), "MAIN.DAT could not be cooked from this ARENA2.");
            return 0;
        }
        g_cooked = 1;
    }
    df_copy(g_file[0].name, MAIN_NAME, KIT_FILE_NAME);
    g_file[0].bytes = g_cooked ? cooked.p : copy_bytes(main_bytes, main_n);
    g_file[0].size = g_cooked ? cooked.n : main_n;
    g_file[0].loaded = 1;
    g_nfile = 1;

    /* The load order, then every other .DAT in DATA\, then a new active plugin. */
    norder = order_names(order, KIT_FILES - 1);
    memset(&listing, 0, sizeof(listing));
    fs_list(DATA_DIR, list_dat, &listing);
    qsort(listing.names, (size_t)listing.n, KIT_FILE_NAME, cmp_name);
    for (i = 0; i < norder + listing.n && g_nfile < KIT_FILES; i++) {
        const char *name = i < norder ? order[i] : listing.names[i - norder];
        char path[64];
        df_u8 *b;
        df_u32 n = 0;

        for (j = 1; j < g_nfile && !same_fold(g_file[j].name, name); j++) { }
        if (j < g_nfile) { continue; }
        df_copy(g_file[g_nfile].name, name, KIT_FILE_NAME);
        sprintf(path, DATA_DIR "\\%s", name);
        b = fs_read_beside(path, &n);
        if (b && n <= FILE_MOST) { g_file[g_nfile].bytes = copy_bytes(b, n); g_file[g_nfile].size = n; }
        g_file[g_nfile].loaded = i < norder;
        g_nfile++;
    }
    g_active = -1;
    if (want[0]) {
        for (j = 1; j < g_nfile && !same_fold(g_file[j].name, want); j++) { }
        if (j == g_nfile && g_nfile < KIT_FILES) { df_copy(g_file[g_nfile].name, want, KIT_FILE_NAME); g_nfile++; }
        if (j < g_nfile) { g_active = j; }
    }
    mem_heap_use(prev);
    for (i = 0; i < g_nfile; i++) { g_file[i].dat = g_file[i].bytes ? dat_open(g_file[i].bytes, g_file[i].size) : 0; }

    /* The base: every loaded file but the active plugin. */
    for (i = 0, nbase = 0; i < g_nfile && nbase < BOOKS_MAX; i++) {
        if (!g_file[i].loaded || i == g_active) { continue; }
        names[nbase] = g_file[i].name; bytes[nbase] = g_file[i].bytes; sizes[nbase] = g_file[i].size; nbase++;
    }
    g_base = books_open(names, bytes, sizes, nbase);
    if (!g_base) { say(g_error, (int)sizeof(g_error), "The data files could not be merged."); return 0; }
    g_book = books_merged(g_base);
    for (i = 0; i < dat_kinds(g_book); i++) { kind_take(g_book, i, 1); }
    if (g_active >= 0 && g_file[g_active].dat && dat_ok(g_file[g_active].dat)) {
        for (i = 0; i < dat_kinds(g_file[g_active].dat); i++) { kind_take(g_file[g_active].dat, i, 0); }
    }
    for (k = 0; k < g_nkind; k++) { base_index(k); }
    if (g_active >= 0) { active_take(); }
    for (k = 0; k < g_nkind; k++) { rebuild_ids(k); }
    g_open = 1;
    return 1;
}

int kit_open(const char *folder)
{
    static int started;
    char arena[KIT_PATH + 16];

    g_error[0] = 0;
    if (!started) {
        mem_init();
        /* The tables the game registers before it reads or cooks MAIN.DAT (apps/gfall/boot.c): lists, texts, creature and disease rules. */
        game_lists_register();
        started = 1;
    }
    kit_close();
    if (!folder || !folder[0] || strlen(folder) >= KIT_PATH) { say(g_error, (int)sizeof(g_error), "No folder given."); return 0; }
    df_copy(g_folder, folder, KIT_PATH);
    sprintf(arena, "%s/ARENA2", folder);
    vfs_mount(arena);
    {
        VfsFile *pal = vfs_open(KITPIC_PALETTE);

        if (!pal) { sprintf(g_error, "%s has no ARENA2 with Daggerfall's files in it.", folder); return 0; }
        vfs_close(pal);
    }
    texture_cache_clear();
    texture_cache_limit(8u * 1024u * 1024u);
    texture_mods_scan();
    kitpic_palette_load();
    return load("");
}

void kit_close(void)
{
    state_free();
    kitpic_palette_forget();
    g_open = 0;
}

const char *kit_error(void) { return g_error; }
const char *kit_folder(void) { return g_folder; }
int kit_cooked(void) { return g_cooked; }

int kit_files(void) { return g_nfile; }
const char *kit_file_name(int i) { return i >= 0 && i < g_nfile ? g_file[i].name : ""; }
df_u32 kit_file_size(int i) { return i >= 0 && i < g_nfile ? g_file[i].size : 0; }
int kit_file_loaded(int i) { return i >= 0 && i < g_nfile && g_file[i].loaded; }
int kit_file_ok(int i) { return i >= 0 && i < g_nfile && g_file[i].dat && dat_ok(g_file[i].dat); }

int kit_file_records(int i)
{
    int dk, n = 0;

    if (!kit_file_ok(i)) { return 0; }
    for (dk = 0; dk < dat_kinds(g_file[i].dat); dk++) {
        char tag[8], table[32];

        dat_kind(g_file[i].dat, dk, tag, (int)sizeof(tag), table, (int)sizeof(table));
        if (!df_eq(tag, "HEAD") && !df_eq(tag, PICTURE_TAG)) { n += dat_rows(g_file[i].dat, dk); }
    }
    return n;
}
int kit_active(void) { return g_active; }
const char *kit_active_name(void) { return g_active >= 0 ? g_file[g_active].name : ""; }

int kit_set_files(const char *const *names, int n, const char *active)
{
    char order[KIT_FILES][BOOKS_NAME];
    int norder, i, same;

    if (!g_open) { return 0; }
    if (active && active[0] && !kit_plugin_name_ok(active)) { sprintf(g_error, "\"%s\" is not a plugin name: up to eight letters or digits.", active); return 0; }
    norder = order_names(order, KIT_FILES);
    same = norder == n;
    for (i = 0; same && i < n; i++) { same = same_fold(order[i], names[i]); }
    if (!same && !write_order(names, n)) { return 0; }
    return load(active);
}

int kit_set_active(const char *name)
{
    if (!g_open) { return 0; }
    if (name && name[0] && !kit_plugin_name_ok(name)) { sprintf(g_error, "\"%s\" is not a plugin name: up to eight letters or digits.", name); return 0; }
    return load(name);
}
