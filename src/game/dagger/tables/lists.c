#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/core/log.h"

/* See lists.h and docs/extending.md, 2. */

#define LIST_ID_MASK 0xffffff00u

static const RecField g_list_fields[] = {
    REC_FIELD("id", REC_UINT, ListRow, id),
    REC_FIELD("name", REC_TEXT, ListRow, name),
    REC_FIELD("part", REC_UINT, ListRow, part),
    REC_FIELD("count", REC_UINT, ListRow, count),
    REC_ARRAY("value", REC_INT, ListRow, value)
};
const RecSchema list_schema = { "LIST", "list", g_list_fields, 5, (df_u16)sizeof(ListRow), 0 };

static RecTable g_table;
/* The registered arrays, and each one's values as it was registered: FALL.EXE's. */
static const ListDef *g_list[LISTS_MOST];
static df_u8 *g_classic[LISTS_MOST];
static int g_lists;

RecTable *list_table(void)
{
    if (!g_table.schema) { rec_table_init(&g_table, &list_schema, 128); }
    return &g_table;
}

df_u32 list_id(const char *name)
{
    df_u32 id = setting_id(name) & LIST_ID_MASK;

    return id ? id : LIST_PARTS_MOST;
}

static int count_of(const ListDef *d) { return (int)(d->bytes / d->size); }
static int parts_of(const ListDef *d) { return (count_of(d) + LIST_PART - 1) / LIST_PART; }

void lists_register(const ListDef *defs, int n)
{
    int i, k;

    for (i = 0; i < n; i++) {
        for (k = 0; k < g_lists && g_list[k] != &defs[i]; k++) { }
        if (k < g_lists) { continue; }
        if (g_lists == LISTS_MOST || parts_of(&defs[i]) > LIST_PARTS_MOST || (defs[i].size != 1 && defs[i].size != 2 && defs[i].size != 4)) {
            log_print(LOG_WARN, "data: list %s could not be registered", defs[i].name);
            continue;
        }
        g_classic[g_lists] = (df_u8 *)mem_keep(defs[i].bytes);
        if (!g_classic[g_lists]) { continue; }
        mem_copy(g_classic[g_lists], defs[i].data, defs[i].bytes);
        g_list[g_lists++] = &defs[i];
    }
}

int lists_count(void) { return g_lists; }
const char *lists_name(int i) { return i >= 0 && i < g_lists ? g_list[i]->name : ""; }

/* An array of the same name registered before i (a data header two files include): the first is the one written. */
static int earlier(int i)
{
    int k;

    for (k = 0; k < i; k++) { if (df_eq(g_list[k]->name, g_list[i]->name)) { return 1; } }
    return 0;
}

int lists_clash(void)
{
    int i, k;

    for (i = 0; i < g_lists; i++) {
        for (k = 0; k < i; k++) {
            if (list_id(g_list[i]->name) == list_id(g_list[k]->name) && !df_eq(g_list[i]->name, g_list[k]->name)) { return 1; }
        }
    }
    return 0;
}

int lists_rows_expected(void)
{
    int i, n = 0;

    for (i = 0; i < g_lists; i++) { if (!earlier(i)) { n += parts_of(g_list[i]); } }
    return n;
}

static df_i32 number_at(const ListDef *d, const df_u8 *data, int i)
{
    const df_u8 *p = data + (df_u32)i * d->size;

    if (d->size == 1) { return d->is_signed ? (df_i32)(signed char)p[0] : (df_i32)p[0]; }
    if (d->size == 2) { df_i16 v; mem_copy(&v, p, 2); return d->is_signed ? (df_i32)v : (df_i32)(df_u16)v; }
    { df_i32 v; mem_copy(&v, p, 4); return v; }
}

static void number_put(const ListDef *d, int i, df_i32 v)
{
    df_u8 *p = (df_u8 *)d->data + (df_u32)i * d->size;

    if (d->size == 1) { p[0] = (df_u8)v; }
    else if (d->size == 2) { df_i16 w = (df_i16)v; mem_copy(p, &w, 2); }
    else { mem_copy(p, &v, 4); }
}

/* Rows are written a batch a chunk: a chunk's header and field list are over a hundred bytes, which a chunk a row would repeat for every row. */
#define LIST_BATCH 8
#define TEXT_BATCH 32

int lists_put(RecPut put, void *ctx)
{
    static ListRow rows[LIST_BATCH];
    ListRow *row;
    int i, p, k, n, held = 0;

    for (i = 0; i < g_lists; i++) {
        const ListDef *d = g_list[i];

        if (earlier(i)) { continue; }
        n = count_of(d);
        for (p = 0; p < parts_of(d); p++) {
            row = &rows[held++];
            mem_zero(row, sizeof(*row));
            row->id = list_id(d->name) + (df_u32)p; df_copy(row->name, d->name, NUMBER_LIST_NAME);
            row->part = (df_u16)p; row->count = (df_u16)n;
            for (k = 0; k < LIST_PART && p * LIST_PART + k < n; k++) { row->value[k] = number_at(d, g_classic[i], p * LIST_PART + k); }
            if (held == LIST_BATCH) { if (!rec_put_rows(put, ctx, &list_schema, rows, held, 0, 0)) { return 0; } held = 0; }
        }
    }
    return !held || rec_put_rows(put, ctx, &list_schema, rows, held, 0, 0);
}

int lists_bind(void)
{
    const ListRow *row;
    int i, p, k, n, changed = 0;

    for (i = 0; i < g_lists; i++) {
        const ListDef *d = g_list[i];

        mem_copy(d->data, g_classic[i], d->bytes);
        n = count_of(d);
        for (p = 0; p < parts_of(d); p++) {
            row = (const ListRow *)rec_row(list_table(), (df_i32)(list_id(d->name) + (df_u32)p));
            if (!row) { continue; }
            for (k = 0; k < LIST_PART && p * LIST_PART + k < n; k++) {
                number_put(d, p * LIST_PART + k, row->value[k]);
                changed += number_at(d, (const df_u8 *)d->data, p * LIST_PART + k) != number_at(d, g_classic[i], p * LIST_PART + k);
            }
        }
    }
    return changed;
}

/* ---- Texts (lists.h) ---- */

#define TEXT_ID_MASK 0x7ffff000u
/* The most arrays of strings the game registers. */
#define TEXTS_MOST 96

static const RecField g_text_fields[] = {
    REC_FIELD("id", REC_UINT, TextRow, id),
    REC_FIELD("name", REC_TEXT, TextRow, name),
    REC_FIELD("place", REC_UINT, TextRow, place),
    REC_FIELD("value", REC_TEXT, TextRow, value)
};
const RecSchema text_schema = { "TXTS", "text", g_text_fields, 4, (df_u16)sizeof(TextRow), 0 };

static RecTable g_texts_table;
static const TextDef *g_text[TEXTS_MOST];
/* Each registered array's pointers as they were registered: FALL.EXE's words. */
static const char **g_text_classic[TEXTS_MOST];
static int g_ntext;

RecTable *text_table(void)
{
    if (!g_texts_table.schema) { rec_table_init(&g_texts_table, &text_schema, 256); }
    return &g_texts_table;
}

df_u32 text_id(const char *name)
{
    df_u32 id = setting_id(name) & TEXT_ID_MASK;

    return id ? id : TEXT_PLACES;
}

void texts_register(const TextDef *defs, int n)
{
    int i, k;

    for (i = 0; i < n; i++) {
        for (k = 0; k < g_ntext && g_text[k] != &defs[i]; k++) { }
        if (k < g_ntext) { continue; }
        if (g_ntext == TEXTS_MOST || defs[i].count > TEXT_PLACES) { log_print(LOG_WARN, "data: text %s could not be registered", defs[i].name); continue; }
        g_text_classic[g_ntext] = (const char **)mem_keep((df_u32)defs[i].count * (df_u32)sizeof(const char *));
        if (!g_text_classic[g_ntext]) { continue; }
        mem_copy(g_text_classic[g_ntext], defs[i].data, (df_u32)defs[i].count * (df_u32)sizeof(const char *));
        g_text[g_ntext++] = &defs[i];
    }
}

int texts_count(void) { return g_ntext; }

static int text_earlier(int i)
{
    int k;

    for (k = 0; k < i; k++) { if (df_eq(g_text[k]->name, g_text[i]->name)) { return 1; } }
    return 0;
}

int texts_rows_expected(void)
{
    int i, k, n = 0;

    for (i = 0; i < g_ntext; i++) {
        if (text_earlier(i)) { continue; }
        for (k = 0; k < g_text[i]->count; k++) { n += g_text_classic[i][k] != 0; }
    }
    return n;
}

int texts_put(RecPut put, void *ctx)
{
    static TextRow rows[TEXT_BATCH];
    TextRow *row;
    int i, k, held = 0;

    for (i = 0; i < g_ntext; i++) {
        if (text_earlier(i)) { continue; }
        for (k = 0; k < g_text[i]->count; k++) {
            if (!g_text_classic[i][k]) { continue; }
            row = &rows[held++];
            mem_zero(row, sizeof(*row));
            row->id = text_id(g_text[i]->name) + (df_u32)k; df_copy(row->name, g_text[i]->name, NUMBER_LIST_NAME);
            row->place = (df_u16)k; df_copy(row->value, g_text_classic[i][k], TEXT_VALUE);
            if (held == TEXT_BATCH) { if (!rec_put_rows(put, ctx, &text_schema, rows, held, 0, 0)) { return 0; } held = 0; }
        }
    }
    return !held || rec_put_rows(put, ctx, &text_schema, rows, held, 0, 0);
}

void texts_bind(void)
{
    const TextRow *row;
    int i, k;

    for (i = 0; i < g_ntext; i++) {
        for (k = 0; k < g_text[i]->count; k++) {
            row = (const TextRow *)rec_row(text_table(), (df_i32)(text_id(g_text[i]->name) + (df_u32)k));
            /* The row's own bytes: they stay where they are until the next merge or edit, which binds again. */
            g_text[i]->data[k] = row ? row->value : g_text_classic[i][k];
        }
    }
}
