#include "edit.h"
#include "engine/assets/recfile.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"

/* See edit.h. */

typedef struct Edit {
    char tag[5];
    char id_text[16];
    df_i32 id;
    /* The id field as the book has it, and the edited field. */
    char id_name[REC_NAME];
    int id_type, id_size;
    char name[REC_NAME];
    int type, size, count;
    df_u8 value[EDIT_BYTES];
    char text[EDIT_TEXT];
} Edit;

static Edit g_edit[EDITS_MAX];
static int g_edits;

int edits_count(void) { return g_edits; }
void edits_clear(void) { g_edits = 0; }

/* A whole number from text, a sign and digits with blanks round it: 0 when it is none. */
static int whole(const char *s, int n, long *out)
{
    long v = 0;
    int i = 0, negative = 0, digits = 0;

    while (i < n && s[i] == ' ') { i++; }
    if (i < n && s[i] == '-') { negative = 1; i++; }
    for (; i < n && s[i] >= '0' && s[i] <= '9'; i++) {
        if (v > 214748364L) { return 0; }
        v = v * 10 + (s[i] - '0'); digits++;
    }
    while (i < n && s[i] == ' ') { i++; }
    if (i != n || !digits) { return 0; }
    *out = negative ? -v : v;
    return 1;
}

/* The same with a point and decimals, for a float field. */
static int real(const char *s, int n, float *out)
{
    float v = 0.0f, place = 0.1f;
    int i = 0, negative = 0, digits = 0;

    while (i < n && s[i] == ' ') { i++; }
    if (i < n && s[i] == '-') { negative = 1; i++; }
    for (; i < n && s[i] >= '0' && s[i] <= '9'; i++) { v = v * 10.0f + (float)(s[i] - '0'); digits++; }
    if (i < n && s[i] == '.') { for (i++; i < n && s[i] >= '0' && s[i] <= '9'; i++) { v += (float)(s[i] - '0') * place; place *= 0.1f; digits++; } }
    while (i < n && s[i] == ' ') { i++; }
    if (i != n || !digits) { return 0; }
    *out = negative ? -v : v;
    return 1;
}

/* One element's text into its bytes: 0 when it is no number of the field's kind or does not fit its size. */
static int element(int type, int size, const char *s, int n, df_u8 *p)
{
    long v;
    float f;

    if (type == REC_FLOAT) {
        if (!real(s, n, &f)) { return 0; }
        mem_copy(p, &f, sizeof(f));
        return 1;
    }
    if (!whole(s, n, &v)) { return 0; }
    if (type == REC_UINT && v < 0) { return 0; }
    if (size == 1) { if (v > (type == REC_INT ? 127 : 255) || v < -128) { return 0; } p[0] = (df_u8)v; }
    else if (size == 2) { df_i16 w = (df_i16)v; if (v > (type == REC_INT ? 32767 : 65535) || v < -32768) { return 0; } mem_copy(p, &w, 2); }
    else { df_i32 w = (df_i32)v; mem_copy(p, &w, 4); }
    return 1;
}

static int length(const char *s) { int n = 0; while (s[n]) { n++; } return n; }

int edits_set(const DatFile *f, int kind, int row, int field, const char *text)
{
    Edit e, *slot;
    char table[32], now[64];
    long id;
    int i, k, n, start, given;

    mem_zero(&e, sizeof(e));
    if (!f || field < 1 || !dat_field(f, kind, 0, e.id_name, REC_NAME, &e.id_type, &e.id_size, &i) ||
        !dat_field(f, kind, field, e.name, REC_NAME, &e.type, &e.size, &e.count)) { return 0; }
    if (e.type == REC_TEXT) { e.count = 1; }
    if (e.size < 1 || e.count < 1 || e.size * e.count > EDIT_BYTES) { return 0; }
    dat_kind(f, kind, e.tag, (int)sizeof(e.tag), table, (int)sizeof(table));
    if (!dat_value(f, kind, row, 0, 0, e.id_text, (int)sizeof(e.id_text)) || !whole(e.id_text, length(e.id_text), &id)) { return 0; }
    e.id = (df_i32)id;
    n = length(text);
    if (e.type == REC_TEXT) {
        if (n >= e.size || n >= EDIT_TEXT) { return 0; }
        for (i = 0; i < n; i++) { e.value[i] = (df_u8)text[i]; e.text[i] = text[i]; }
    } else {
        /* Each element as it is now, then the ones the text gives, from the first. */
        for (i = 0; i < e.count; i++) {
            if (!dat_value(f, kind, row, field, i, now, (int)sizeof(now)) || !element(e.type, e.size, now, length(now), e.value + i * e.size)) { return 0; }
        }
        for (start = 0, given = 0; start <= n; start = k + 1, given++) {
            for (k = start; k < n && text[k] != ','; k++) { }
            if (given >= e.count || !element(e.type, e.size, text + start, k - start, e.value + given * e.size)) { return 0; }
        }
        /* What the grid shows: the given values as typed, the rest as they were. */
        for (i = 0, k = 0, start = 0; i < e.count && k < EDIT_TEXT - 18; i++) {
            const char *part = now;
            int len;

            if (i < given) {
                for (len = 0; start + len < n && text[start + len] != ','; len++) { }
                part = text + start; start += len + 1;
                while (len > 0 && *part == ' ') { part++; len--; }
                while (len > 0 && part[len - 1] == ' ') { len--; }
            } else {
                dat_value(f, kind, row, field, i, now, (int)sizeof(now));
                len = length(now);
            }
            if (i) { e.text[k++] = ','; e.text[k++] = ' '; }
            for (given = given, len = len > 15 ? 15 : len; len > 0; len--) { e.text[k++] = *part++; }
        }
        e.text[k] = 0;
    }
    for (i = 0; i < g_edits; i++) {
        if (df_eq(g_edit[i].tag, e.tag) && g_edit[i].id == e.id && df_eq(g_edit[i].name, e.name)) { break; }
    }
    if (i == EDITS_MAX) { return 0; }
    slot = &g_edit[i];
    if (i == g_edits) { g_edits++; }
    *slot = e;
    return 1;
}

int edits_value(const char *tag, const char *id, const char *field, char *dst, int cap)
{
    int i;

    for (i = 0; i < g_edits; i++) {
        if (df_eq(g_edit[i].tag, tag) && df_eq(g_edit[i].id_text, id) && df_eq(g_edit[i].name, field)) {
            df_copy(dst, g_edit[i].text, cap);
            return 1;
        }
    }
    return 0;
}

typedef struct Out { df_u8 *dst; df_u32 n, cap; int full; } Out;
static int put_out(void *ctx, const void *src, df_u32 n)
{
    Out *o = (Out *)ctx;

    if (o->n + n > o->cap) { o->full = 1; return 0; }
    mem_copy(o->dst + o->n, src, n);
    o->n += n;
    return 1;
}

/* Where an edit's field lies in the row written for it: after the id, on a four-byte boundary. */
#define EDIT_FIELD_AT 4

df_u32 edits_bytes(df_u8 *dst, df_u32 cap, const char *self)
{
    static df_u8 row[EDIT_FIELD_AT + EDIT_BYTES];
    RecHead head[2];
    RecField field[2];
    RecSchema schema;
    Out out;
    int i;

    if (!g_edits) { return 0; }
    out.dst = dst; out.n = 0; out.cap = cap; out.full = 0;
    mem_zero(head, sizeof(head));
    head[0].role = REC_HEAD_SELF; df_copy(head[0].name, self, REC_NAME);
    head[1].id = 1; head[1].role = REC_HEAD_NEEDS; df_copy(head[1].name, "MAIN.DAT", REC_NAME);
    if (!rec_put_begin(put_out, &out) || !rec_put_rows(put_out, &out, &rec_head_schema, head, 2, 0, 0)) { return 0; }
    for (i = 0; i < g_edits; i++) {
        const Edit *e = &g_edit[i];

        mem_zero(row, sizeof(row));
        if (e->id_size == 1) { row[0] = (df_u8)e->id; } else if (e->id_size == 2) { df_u16 w = (df_u16)e->id; mem_copy(row, &w, 2); } else { mem_copy(row, &e->id, 4); }
        mem_copy(row + EDIT_FIELD_AT, e->value, (df_u32)(e->size * e->count));
        field[0].name = e->id_name; field[0].type = (df_u8)e->id_type; field[0].size = (df_u8)e->id_size; field[0].count = 1; field[0].offset = 0;
        field[1].name = e->name; field[1].type = (df_u8)e->type; field[1].size = (df_u8)e->size; field[1].count = (df_u16)e->count; field[1].offset = EDIT_FIELD_AT;
        schema.tag = e->tag; schema.table = e->tag; schema.field = field; schema.nfield = 2;
        schema.row_size = (df_u16)((EDIT_FIELD_AT + e->size * e->count + 3) / 4 * 4); schema.defaults = 0;
        if (!rec_put_rows(put_out, &out, &schema, row, 1, 0, 0)) { return 0; }
    }
    return out.full ? 0 : out.n;
}
