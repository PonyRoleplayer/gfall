#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/core/log.h"

/* See settings.h and docs/extending.md. */

/* FNV-1a's 32-bit basis and prime; the id keeps the low 31 bits (a record's id is a signed 32-bit number in places). */
#define SETTING_FNV_BASIS 2166136261u
#define SETTING_FNV_PRIME 16777619u
#define SETTING_ID_MASK 0x7fffffffu

typedef struct SettingDef {
    /* The C name, upper case, as settings.def spells it. */
    const char *name;
    df_u8 kind;
    /* An integer setting's default and limits, exact; a float setting's. The other three are 0. */
    df_i32 def, least, most;
    float real, real_least, real_most;
    const char *note;
} SettingDef;

static const SettingDef g_def[GS_COUNT + 1] = {
#define GS_INT(name, def, least, most, note) { #name, REC_INT, (def), (least), (most), 0.0f, 0.0f, 0.0f, note },
#define GS_FLOAT(name, def, least, most, note) { #name, REC_FLOAT, 0, 0, 0, (def), (least), (most), note },
#include "game/dagger/tables/settings.def"
#undef GS_INT
#undef GS_FLOAT
    { "", 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, "" }
};

/* The values the rules read: the defaults until settings_bind. An integer setting's float slot and a float setting's integer slot are 0 and never read. */
int gs_int[GS_COUNT] = {
#define GS_INT(name, def, least, most, note) (def),
#define GS_FLOAT(name, def, least, most, note) 0,
#include "game/dagger/tables/settings.def"
#undef GS_INT
#undef GS_FLOAT
};
float gs_float[GS_COUNT] = {
#define GS_INT(name, def, least, most, note) 0.0f,
#define GS_FLOAT(name, def, least, most, note) (def),
#include "game/dagger/tables/settings.def"
#undef GS_INT
#undef GS_FLOAT
};

static const RecField g_setting_fields[] = {
    REC_FIELD("id", REC_UINT, RuleSetting, id),
    REC_FIELD("name", REC_TEXT, RuleSetting, name),
    REC_FIELD("kind", REC_UINT, RuleSetting, kind),
    REC_FIELD("value", REC_INT, RuleSetting, value),
    REC_FIELD("real", REC_FLOAT, RuleSetting, real),
    REC_FIELD("note", REC_TEXT, RuleSetting, note)
};
const RecSchema setting_schema = {
    "GSET", "setting", g_setting_fields, (int)(sizeof(g_setting_fields) / sizeof(g_setting_fields[0])),
    (df_u16)sizeof(RuleSetting), 0
};

static RecTable g_settings;
/* Each setting's name in lower case, made once. */
static char g_lower[GS_COUNT + 1][SETTING_NAME];
static int g_lowered;

RecTable *setting_table(void)
{
    if (!g_settings.schema) {
        rec_table_init(&g_settings, &setting_schema, GS_COUNT + 16);
    }
    return &g_settings;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

df_u32 setting_id(const char *name)
{
    df_u32 h = SETTING_FNV_BASIS;

    while (*name) { h = (h ^ (df_u8)lower(*name++)) * SETTING_FNV_PRIME; }
    h &= SETTING_ID_MASK;
    return h ? h : 1;
}

const char *settings_name(int i)
{
    int k, c;

    if (!g_lowered) {
        for (k = 0; k < GS_COUNT; k++) {
            for (c = 0; c < SETTING_NAME - 1 && g_def[k].name[c]; c++) { g_lower[k][c] = lower(g_def[k].name[c]); }
            g_lower[k][c] = 0;
        }
        g_lowered = 1;
    }
    return i >= 0 && i < GS_COUNT ? g_lower[i] : "";
}

int settings_is_float(int i) { return i >= 0 && i < GS_COUNT && g_def[i].kind == REC_FLOAT; }
int settings_default(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].def : 0; }
float settings_default_real(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].real : 0.0f; }
int settings_least(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].least : 0; }
int settings_most(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].most : 0; }
float settings_least_real(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].real_least : 0.0f; }
float settings_most_real(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].real_most : 0.0f; }
const char *settings_note(int i) { return i >= 0 && i < GS_COUNT ? g_def[i].note : ""; }

int settings_rows(RuleSetting *out, int cap)
{
    int i;

    for (i = 0; i < GS_COUNT && i < cap; i++) {
        mem_zero(&out[i], sizeof(out[i]));
        df_copy(out[i].name, settings_name(i), SETTING_NAME);
        out[i].id = setting_id(out[i].name);
        out[i].kind = g_def[i].kind;
        out[i].real = g_def[i].real; out[i].value = g_def[i].def;
        df_copy(out[i].note, g_def[i].note, SETTING_NOTE);
    }
    return i;
}

void settings_defaults(void)
{
    int i;

    for (i = 0; i < GS_COUNT; i++) { gs_int[i] = g_def[i].def; gs_float[i] = g_def[i].real; }
}

/* The setting of this name in upper case, -1 for none. */
static int def_named(const char *name, int n)
{
    int i, k;

    for (i = 0; i < GS_COUNT; i++) {
        for (k = 0; k < n && g_def[i].name[k] == name[k]; k++) { }
        if (k == n && !g_def[i].name[k]) { return i; }
    }
    return -1;
}

int settings_find(const char *name)
{
    df_u32 id = setting_id(name);
    int i;

    for (i = 0; i < GS_COUNT; i++) { if (setting_id(settings_name(i)) == id) { return i; } }
    return -1;
}

int settings_set(int i, float value)
{
    if (i < 0 || i >= GS_COUNT) { return 0; }
    if (g_def[i].kind == REC_FLOAT) {
        gs_float[i] = value < g_def[i].real_least ? g_def[i].real_least : value > g_def[i].real_most ? g_def[i].real_most : value;
    } else {
        df_i32 v = df_iround(value);

        gs_int[i] = v < g_def[i].least ? g_def[i].least : v > g_def[i].most ? g_def[i].most : v;
    }
    return 1;
}

int settings_changed(int i)
{
    return i >= 0 && i < GS_COUNT && (g_def[i].kind == REC_FLOAT ? gs_float[i] != g_def[i].real : gs_int[i] != g_def[i].def);
}

int settings_write_changed(RecPut put, void *ctx)
{
    static RuleSetting rows[GS_COUNT];
    static const int ints[2] = { 0, 3 }, reals[2] = { 0, 4 };
    int i, n, pass, any = 0;

    /* The integer ones in one chunk of id and value, the float ones in one of id and real: each record carries the field a mod would set and no other. */
    for (pass = 0; pass < 2; pass++) {
        for (i = 0, n = 0; i < GS_COUNT; i++) {
            if (!settings_changed(i) || (g_def[i].kind == REC_FLOAT) != pass) { continue; }
            mem_zero(&rows[n], sizeof(rows[n]));
            rows[n].id = setting_id(settings_name(i)); rows[n].value = gs_int[i]; rows[n].real = gs_float[i];
            n++;
        }
        if (n && !rec_put_rows(put, ctx, &setting_schema, rows, n, pass ? reals : ints, 2)) { return -1; }
        any += n;
    }
    return any;
}

/* The length of "_MIN", the ending of the low end of a range's pair. */
#define SETTING_PAIR_END 4

int settings_bind(void)
{
    const RuleSetting *row;
    int i, k, n, changed = 0;

    settings_defaults();
    for (i = 0; i < GS_COUNT; i++) {
        row = (const RuleSetting *)rec_row(setting_table(), (df_i32)setting_id(settings_name(i)));
        if (!row) { continue; }
        if (g_def[i].kind == REC_FLOAT ? (row->real < g_def[i].real_least || row->real > g_def[i].real_most) : (row->value < g_def[i].least || row->value > g_def[i].most)) {
            log_print(LOG_WARN, "data: setting %s is outside its limits, held to them", settings_name(i));
        }
        settings_set(i, g_def[i].kind == REC_FLOAT ? row->real : (float)row->value);
        /* An integer past a float's 24 bits is set exactly, not through the float. */
        if (g_def[i].kind != REC_FLOAT) { gs_int[i] = row->value < g_def[i].least ? g_def[i].least : row->value > g_def[i].most ? g_def[i].most : row->value; }
        changed += settings_changed(i);
    }
    /* A range's two ends, NAME_MIN and NAME_MAX: a mod that puts the low end over the high one would have a roll of nothing (and a division by it). Both go back to their defaults. */
    for (i = 0; i < GS_COUNT; i++) {
        for (n = 0; g_def[i].name[n]; n++) { }
        if (n <= SETTING_PAIR_END || g_def[i].name[n - 4] != '_' || g_def[i].name[n - 3] != 'M' || g_def[i].name[n - 2] != 'I' || g_def[i].name[n - 1] != 'N') { continue; }
        {
            char high[SETTING_NAME];

            if (n >= SETTING_NAME) { continue; }
            for (k = 0; k < n; k++) { high[k] = g_def[i].name[k]; }
            high[n - 2] = 'A'; high[n - 1] = 'X'; high[n] = 0;
            k = def_named(high, n);
        }
        if (k < 0 || g_def[k].kind != g_def[i].kind) { continue; }
        if (g_def[i].kind == REC_FLOAT ? gs_float[i] > gs_float[k] : gs_int[i] > gs_int[k]) {
            log_print(LOG_WARN, "data: settings %s and its _max are the wrong way round, both back at their defaults", settings_name(i));
            gs_int[i] = g_def[i].def; gs_float[i] = g_def[i].real; gs_int[k] = g_def[k].def; gs_float[k] = g_def[k].real;
        }
    }
    return changed;
}
