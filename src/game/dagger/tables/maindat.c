#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/classic.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/forecast.h"
#include "game/dagger/tables/calendar.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/items.h"
#include "game/dagger/tables/commerce.h"
#include "game/dagger/tables/diseases.h"
#include "game/dagger/tables/guilds.h"
#include "game/dagger/tables/names.h"
#include "game/dagger/tables/quests.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/formats/spells.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/formats/namegen.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/classcfg.h"
#include "engine/assets/vfs.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/platform/fs.h"

/* See maindat.h and docs/data.md. */

/* The files merged, for a later file's needs, and the log. */
#define MERGED_MAX 32

/*
 * ARENA2 files MAIN.DAT is made from: a different size makes it stale.
 * MONSTER.BSA holds the kinds ENEM describes (their attributes, from
 * each monster's ENEMY###.CFG); the class files are CLAS, and a class
 * enemy's attributes; SPELLS.STD is SPEL.
 */
#define SOURCES (2 + CLASSCFG_COUNT)

static void source_name(int i, char *dst)
{
    if (i == 0) {
        df_copy(dst, "MONSTER.BSA", REC_NAME);
    } else if (i == 1) {
        df_copy(dst, "SPELLS.STD", REC_NAME);
    } else {
        classcfg_name(i - 2, dst);
    }
}

/* The most kinds the import fills attributes in for: classic has 62. */
#define KINDS_MAX 96

/*
 * Each kind's attributes from its career file, CLASS##.CFG's layout:
 * a monster (id below 128) its ENEMY###.CFG in MONSTER.BSA, a class
 * enemy (128 + class) its CLASS##.CFG. A kind whose file is missing
 * keeps 50 in each, with a warning.
 */
static void kind_attributes(EnemyKind *kinds, int n)
{
    Bsa *monsters;
    int i;

    monsters = bsa_open("MONSTER.BSA");
    for (i = 0; i < n; i++) {
        char name[REC_NAME];
        const df_u8 *b;
        df_u32 size;
        ClassCfg cfg;
        int a;

        b = 0;
        size = 0;
        if (kinds[i].id < 128) {
            const BsaRec *rec;

            log_format(name, (int)sizeof(name), "ENEMY%03d.CFG", (int)kinds[i].id);
            rec = monsters ? bsa_find_name(monsters, name) : 0;
            if (rec) {
                b = bsa_read(monsters, rec);
                size = rec->size;
            }
        } else {
            classcfg_name(kinds[i].id - 128, name);
            b = vfs_read(name, &size);
        }
        if (!b || !classcfg_read(b, size, &cfg)) {
            log_print(LOG_WARN, "data: %s did not read; kind %d's attributes are 50", name, (int)kinds[i].id);
            for (a = 0; a < 8; a++) {
                kinds[i].attribute[a] = 50;
            }
            continue;
        }
        for (a = 0; a < 8; a++) {
            kinds[i].attribute[a] = (df_u8)(cfg.attribute[a] > 255 ? 255 : cfg.attribute[a]);
        }
    }
    if (monsters) {
        bsa_close(monsters);
    }
}

static char g_merged[MERGED_MAX][REC_NAME];
static int g_nmerged;
static RecTable g_head;
/* How many edits made in the game are remembered (maindat_edit, further down; maindat_reset forgets them). */
static int g_nedit;
/* One record chunk in memory, for an edit made in the game to be merged like a file's (maindat_edit). */
#define EDIT_CHUNK_BYTES 4096
typedef struct MemChunk { df_u8 bytes[EDIT_CHUNK_BYTES]; df_u32 n; } MemChunk;
static int put_chunk(void *ctx, const void *src, df_u32 n)
{
    MemChunk *m = (MemChunk *)ctx;

    if (m->n + n > EDIT_CHUNK_BYTES) { return 0; }
    mem_copy(m->bytes + m->n, src, n);
    m->n += n;
    return 1;
}
/* Chunks refused as damaged since the last reset; the message maindat_start gives a person. */
static int g_damaged;
static const char *g_error = "";

/*
 * The tables a .DAT may carry, in the order the importer writes them: a line a table (docs/data.md, The tables). The last three are the extension system's (docs/extending.md):
 * the settings, and the item templates and groups FALL.EXE keeps as arrays.
 */
static RecTable *(*const g_tables[])(void) = {
    enemy_table, encounter_table, weather_odds_table, weather_look_table, cal_month_table, cal_weekday_table, cal_info_table,
    class_table, race_table, skill_table,
    item_table, weapon_table, material_table, armor_table, loot_table, dungeon_loot_table,
    building_table, crime_table, holiday_table, disease_table, guild_table, name_table, quest_table,
    effect_table, spell_table, foe_spell_table,
    setting_table, template_table, item_group_table, weapon_stat_table, metal_table, loot_list_table, list_table, text_table
};

/* The tables the game registered (maindat.h, maindat_register), after the built-in ones. */
static struct { RecTable *(*table)(void); int (*put)(RecPut put, void *ctx); void (*bind)(void); } g_game_table[GAME_TABLES];
static int g_game_tables;
#define BUILT_IN_TABLES ((int)(sizeof(g_tables) / sizeof(g_tables[0])))

int maindat_register(RecTable *(*table)(void), int (*put)(RecPut put, void *ctx), void (*bind)(void))
{
    int i;

    for (i = 0; i < g_game_tables; i++) { if (g_game_table[i].table == table) { return 1; } }
    if (g_game_tables == GAME_TABLES) { return 0; }
    g_game_table[g_game_tables].table = table; g_game_table[g_game_tables].put = put; g_game_table[g_game_tables].bind = bind;
    g_game_tables++;
    return 1;
}

static RecTable *table_at(int i)
{
    if (i >= 0 && i < BUILT_IN_TABLES) { return g_tables[i](); }
    return i >= BUILT_IN_TABLES && i < maindat_table_count() ? g_game_table[i - BUILT_IN_TABLES].table() : 0;
}

int maindat_table_count(void)
{
    return BUILT_IN_TABLES + g_game_tables;
}

RecTable *maindat_table(int i)
{
    return table_at(i);
}

/* Case folded, as DOS names are. */
static int same_name(const char *a, const char *b)
{
    int i;

    for (i = 0; a[i] && b[i]; i++) {
        int x;
        int y;

        x = a[i] >= 'a' && a[i] <= 'z' ? a[i] - 32 : a[i];
        y = b[i] >= 'a' && b[i] <= 'z' ? b[i] - 32 : b[i];
        if (x != y) {
            return 0;
        }
    }
    return a[i] == b[i];
}

RecTable *maindat_find(const char *tag_or_name)
{
    int i;

    for (i = 0; i < maindat_table_count(); i++) {
        RecTable *t;

        t = table_at(i);
        if (df_eq(tag_or_name, t->schema->tag) || same_name(tag_or_name, t->schema->table)) {
            return t;
        }
    }
    /* A table a mod brought (maindat_extra): by its tag. */
    return maindat_extra(tag_or_name);
}

/*
 * Extra tables (maindat.h; docs/extending.md, 3): a chunk whose tag no table of the program has. The first chunk of a tag gives the table its fields: a schema is made from the
 * chunk's own field list (names kept for the process, each field laid after the last, a number on its own size's boundary), and from then on it is a table like any other:
 * rec_merge adds and changes its rows by id and by field name. A field a later file adds to it is not taken (the merge counts it as not known).
 */
typedef struct ExtraTable {
    RecTable table;
    RecSchema schema;
    RecField field[REC_FIELDS];
    char name[REC_FIELDS][REC_NAME];
    char tag[5];
    int used;
} ExtraTable;
static ExtraTable *g_extra[EXTRA_TABLES];
static int g_nextra;
static df_u32 g_extra_bytes;

RecTable *maindat_extra(const char *tag)
{
    int i;

    for (i = 0; i < g_nextra; i++) {
        if (g_extra[i]->used && df_eq(g_extra[i]->tag, tag)) { return &g_extra[i]->table; }
    }
    return 0;
}

int maindat_extra_count(void)
{
    int i, n = 0;

    for (i = 0; i < g_nextra; i++) { n += g_extra[i]->used; }
    return n;
}

/* The slot of a tag, made from the chunk's fields the first time the tag is seen in the process; 0 when the chunk is no record chunk or there is no room. */
static ExtraTable *extra_for(const RecChunk *c)
{
    ExtraTable *x;
    RecView v;
    int i, offset;

    for (i = 0; i < g_nextra; i++) {
        if (df_eq(g_extra[i]->tag, c->tag)) { g_extra[i]->used = 1; return g_extra[i]; }
    }
    if (g_nextra == EXTRA_TABLES || !rec_view(c, &v) || v.nfield < 1 || v.nfield > REC_FIELDS) { return 0; }
    x = (ExtraTable *)mem_keep(sizeof(*x));
    if (!x) { return 0; }
    mem_zero(x, sizeof(*x));
    offset = 0;
    for (i = 0; i < v.nfield; i++) {
        int type, size, count, align;

        rec_view_field(&v, i, x->name[i], &type, &size, &count);
        if (size < 1 || count < 1) { return 0; }
        if (type == REC_TEXT) { count = 1; }
        align = type == REC_TEXT ? 1 : size;
        offset = (offset + align - 1) / align * align;
        x->field[i].name = x->name[i]; x->field[i].type = (df_u8)type; x->field[i].size = (df_u8)size; x->field[i].count = (df_u16)count;
        x->field[i].offset = (df_u16)offset;
        offset += size * count;
        if (offset > EXTRA_ROW_MOST) { return 0; }
    }
    df_copy(x->tag, c->tag, (int)sizeof(x->tag));
    x->schema.tag = x->tag; x->schema.table = x->tag; x->schema.field = x->field; x->schema.nfield = v.nfield;
    /* Whole rows on a four-byte boundary, as a struct of them would be. */
    x->schema.row_size = (df_u16)((offset + 3) / 4 * 4);
    if (!rec_table_init(&x->table, &x->schema, 16)) { return 0; }
    x->used = 1;
    g_extra[g_nextra++] = x;
    return x;
}

static int extra_merge(const RecChunk *c, RecMerge *st)
{
    ExtraTable *x;
    RecView v;

    if (!rec_view(c, &v)) { return 0; }
    x = extra_for(c);
    if (!x) { return 0; }
    if (g_extra_bytes + (df_u32)v.nrow * x->schema.row_size > EXTRA_BYTES) { return 0; }
    if (!rec_merge(&x->table, c, st)) { return 0; }
    g_extra_bytes += (df_u32)v.nrow * x->schema.row_size;
    return 1;
}

static const RecField *extra_field(const RecTable *t, const char *field)
{
    int i;

    for (i = 0; t && i < t->schema->nfield; i++) {
        if (df_eq(t->schema->field[i].name, field)) { return &t->schema->field[i]; }
    }
    return 0;
}

int extra_int(const RecTable *t, df_i32 id, const char *field, int element, df_i32 *out)
{
    const RecField *f = extra_field(t, field);
    const df_u8 *row = t ? (const df_u8 *)rec_row(t, id) : 0, *p;
    float real;

    if (!f || !row || f->type == REC_TEXT || element < 0 || element >= f->count) { return 0; }
    p = row + f->offset + element * f->size;
    if (f->type == REC_FLOAT) { mem_copy(&real, p, sizeof(real)); *out = df_iround(real); }
    else if (f->size == 1) { *out = f->type == REC_INT ? (df_i32)(signed char)p[0] : (df_i32)p[0]; }
    else if (f->size == 2) { *out = f->type == REC_INT ? (df_i32)df_ri16(p) : (df_i32)df_ru16(p); }
    else { *out = (df_i32)df_ru32(p); }
    return 1;
}

int extra_text(const RecTable *t, df_i32 id, const char *field, char *out, int cap)
{
    const RecField *f = extra_field(t, field);
    const df_u8 *row = t ? (const df_u8 *)rec_row(t, id) : 0;
    int i;

    if (!f || !row || f->type != REC_TEXT || cap < 1) { return 0; }
    for (i = 0; i < cap - 1 && i < f->size && row[f->offset + i]; i++) { out[i] = (char)row[f->offset + i]; }
    out[i] = 0;
    return 1;
}

static df_u32 source_size(const char *name)
{
    VfsFile *f;
    df_u32 n;

    f = vfs_open(name);
    if (!f) {
        return 0;
    }
    n = vfs_size(f);
    vfs_close(f);
    return n;
}

/*
 * The magic tables: the effects from classic's code, the 89 standard spells
 * from SPELLS.STD in ARENA2 (a missing file leaves SPEL empty and says so).
 * A spell of the file that has no effect in the table is left out: it could
 * not be cast.
 */
static int put_magic(RecPut put, void *ctx)
{
    static StdSpell read[STDSPELL_COUNT];
    static MagicSpell spells[STDSPELL_COUNT];
    const MagicEffect *effects;
    const df_u8 *b;
    df_u32 size;
    int count;
    int n;
    int i;
    int k;
    int j;

    effects = classic_effects(&n);
    if (!rec_put_rows(put, ctx, &effect_schema, effects, n, 0, 0)) {
        return 0;
    }
    {
        const FoeSpell *foe_spells;

        /* Two steps: an argument's order of evaluation is not C's to promise. */
        foe_spells = classic_foe_spells(&n);
        if (!rec_put_rows(put, ctx, &foe_spell_schema, foe_spells, n, 0, 0)) {
            return 0;
        }
    }
    b = vfs_read("SPELLS.STD", &size);
    count = b ? stdspell_read(b, size, read, STDSPELL_COUNT) : 0;
    if (!count) {
        log_text(LOG_WARN, "data: SPELLS.STD did not read; there are no standard spells");
        return 1;
    }
    n = 0;
    for (i = 0; i < count; i++) {
        MagicSpell *s;
        int known;

        s = &spells[n];
        mem_zero(s, sizeof(*s));
        known = 1;
        for (k = 0; k < STDSPELL_EFFECTS; k++) {
            s->effect[k] = MAGIC_ID(read[i].group[k], read[i].sub[k]);
            if (read[i].group[k] != MAGIC_EFFECT_NONE && !classic_effect_known(effects, s->effect[k])) {
                known = 0;
            }
            for (j = 0; j < 3; j++) {
                s->duration[3 * k + j] = read[i].duration[k][j];
                s->chance[3 * k + j] = read[i].chance[k][j];
            }
            for (j = 0; j < 5; j++) {
                s->magnitude[5 * k + j] = read[i].magnitude[k][j];
            }
        }
        if (!known) {
            log_print(LOG_WARN, "data: SPELLS.STD's %s has an effect no table has; left out", read[i].name);
            continue;
        }
        s->id = (df_u16)i;
        df_copy(s->name, read[i].name, MAGIC_SPELL_NAME);
        s->icon = read[i].icon;
        s->number = read[i].number;
        s->element = read[i].element;
        s->target = read[i].target;
        s->price = read[i].price;
        n++;
    }
    return rec_put_rows(put, ctx, &spell_schema, spells, n, 0, 0);
}

/* The extension system's tables (docs/extending.md): every setting at its default, FALL.EXE's item templates, and each place of its item groups. */
static int put_extension(RecPut put, void *ctx)
{
    static RuleSetting settings[GS_COUNT];
    static TemplateRow templates[ITEM_TEMPLATES_BASE];
    static GroupRow places[ITEM_PLACES_CLASSIC_MOST];
    int n;

    n = settings_rows(settings, GS_COUNT);
    if (!rec_put_rows(put, ctx, &setting_schema, settings, n, 0, 0)) { return 0; }
    n = templates_classic(templates, ITEM_TEMPLATES_BASE);
    if (!rec_put_rows(put, ctx, &template_schema, templates, n, 0, 0)) { return 0; }
    n = item_groups_classic(places, ITEM_PLACES_CLASSIC_MOST);
    if (!rec_put_rows(put, ctx, &item_group_schema, places, n, 0, 0)) { return 0; }
    {
        static WeaponStatRow weapons[ITEM_GROUP_KINDS_MOST];
        static MetalRow metals[MATERIALS];
        static LootTableRow loots[LOOT_LISTS];

        n = weapon_stats_classic(weapons, ITEM_GROUP_KINDS_MOST);
        if (!rec_put_rows(put, ctx, &weapon_stat_schema, weapons, n, 0, 0)) { return 0; }
        n = metals_classic(metals, MATERIALS);
        if (!rec_put_rows(put, ctx, &metal_schema, metals, n, 0, 0)) { return 0; }
        n = loot_lists_classic(loots, LOOT_LISTS);
        /* Then the game's tables of numbers, as many as were registered (tables/lists.h). */
        if (!rec_put_rows(put, ctx, &loot_list_schema, loots, n, 0, 0) || !lists_put(put, ctx) || !texts_put(put, ctx)) { return 0; }
        /* And the tables the game registered, each by its own writer. */
        for (n = 0; n < g_game_tables; n++) { if (g_game_table[n].put && !g_game_table[n].put(put, ctx)) { return 0; } }
        return 1;
    }
}

int maindat_import(RecPut put, void *ctx)
{
    RecHead head[1 + SOURCES];
    WeatherOdds odds[64];
    WeatherKindLook looks[WEATHER_KINDS];
    const EnemyKind *kinds;
    const Encounter *tables;
    int n;
    int i;

    mem_zero(head, sizeof(head));
    head[0].id = 0;
    head[0].role = REC_HEAD_SELF;
    head[0].size = MAINDAT_VERSION;
    df_copy(head[0].name, MAINDAT_NAME, REC_NAME);
    for (i = 0; i < SOURCES; i++) {
        head[1 + i].id = (df_u16)(1 + i);
        head[1 + i].role = REC_HEAD_SOURCE;
        source_name(i, head[1 + i].name);
        head[1 + i].size = source_size(head[1 + i].name);
    }
    if (!rec_put_begin(put, ctx) || !rec_put_rows(put, ctx, &rec_head_schema, head, 1 + SOURCES, 0, 0)) {
        return 0;
    }
    kinds = classic_enemies(&n);
    {
        static EnemyKind filled[KINDS_MAX];

        if (n > KINDS_MAX) {
            n = KINDS_MAX;
        }
        mem_copy(filled, kinds, (df_u32)n * (df_u32)sizeof(EnemyKind));
        kind_attributes(filled, n);
        if (!rec_put_rows(put, ctx, &enemy_schema, filled, n, 0, 0)) {
            return 0;
        }
    }
    tables = classic_encounters(&n);
    if (!rec_put_rows(put, ctx, &encounter_schema, tables, n, 0, 0)) {
        return 0;
    }
    n = classic_weather_odds(odds, 64);
    if (!rec_put_rows(put, ctx, &weather_odds_schema, odds, n, 0, 0)) {
        return 0;
    }
    /* The looks are the engine's own defaults until a mod changes them. */
    for (i = 0; i < WEATHER_KINDS; i++) {
        WeatherLook l;

        weather_look(i, &l);
        looks[i].id = (df_u16)i;
        looks[i].cloud = l.cloud;
        looks[i].fog = l.fog;
        looks[i].rain = l.rain;
        looks[i].snow = l.snow;
        looks[i].storm = l.storm;
        looks[i].sky = l.sky;
        looks[i].view = l.view;
        looks[i].haze = l.haze;
    }
    if (!rec_put_rows(put, ctx, &weather_look_schema, looks, WEATHER_KINDS, 0, 0)) {
        return 0;
    }
    {
        const CalMonth *months;
        const CalWeekday *days;

        months = classic_months(&n);
        if (!rec_put_rows(put, ctx, &cal_month_schema, months, n, 0, 0)) {
            return 0;
        }
        days = classic_weekdays(&n);
        if (!rec_put_rows(put, ctx, &cal_weekday_schema, days, n, 0, 0)) {
            return 0;
        }
    }
    if (!rec_put_rows(put, ctx, &cal_info_schema, classic_calendar(), 1, 0, 0)) {
        return 0;
    }
    /* The classes from ARENA2's own files; a missing one is left out (a mod may give it). */
    {
        CareerClass classes[CLASSCFG_COUNT];
        const CareerRace *races;
        const CareerSkill *skills;
        char name[REC_NAME];
        int k;

        n = 0;
        for (k = 0; k < CLASSCFG_COUNT; k++) {
            const df_u8 *b;
            df_u32 size;

            classcfg_name(k, name);
            b = vfs_read(name, &size);
            if (b && career_from_cfg(k, b, size, &classes[n])) {
                n++;
            } else {
                log_print(LOG_WARN, "data: %s did not read; no class %d", name, k);
            }
        }
        if (!rec_put_rows(put, ctx, &class_schema, classes, n, 0, 0)) {
            return 0;
        }
        races = classic_races(&n);
        if (!rec_put_rows(put, ctx, &race_schema, races, n, 0, 0)) {
            return 0;
        }
        skills = classic_skills(&n);
        if (!rec_put_rows(put, ctx, &skill_schema, skills, n, 0, 0)) {
            return 0;
        }
    }
    /* The names' pieces from ARENA2's NAMEGEN.DAT (formats/namegen.h); missing, people go nameless. */
    {
        static NamegenPiece read[NAME_BANKS * NAME_SETS * NAME_PER_SET];
        static NamePiece pieces[NAME_BANKS * NAME_SETS * NAME_PER_SET];
        const df_u8 *b;
        df_u32 size;
        int i;

        b = vfs_read("NAMEGEN.DAT", &size);
        n = b ? namegen_read(b, size, read, NAME_BANKS * NAME_SETS * NAME_PER_SET) : 0;
        if (!n) {
            log_text(LOG_WARN, "data: NAMEGEN.DAT did not read; people have no names");
        }
        for (i = 0; i < n; i++) {
            pieces[i].id = (df_u16)(read[i].bank * 512 + read[i].set * NAME_PER_SET + read[i].index);
            pieces[i].bank = (df_u8)read[i].bank;
            pieces[i].set = (df_u8)read[i].set;
            df_copy(pieces[i].text, read[i].text, NAME_TEXT);
        }
        if (n && !rec_put_rows(put, ctx, &name_schema, pieces, n, 0, 0)) {
            return 0;
        }
    }
    {
        const ItemTemplate *items;
        const WeaponTemplate *weapons;
        const ArmorTemplate *armors;
        const LootChance *loots;
        const DungeonLoot *dungeon_loots;
        const Material *materials;

        items = classic_items(&n);
        if (!rec_put_rows(put, ctx, &item_schema, items, n, 0, 0)) {
            return 0;
        }
        weapons = classic_weapons(&n);
        if (!rec_put_rows(put, ctx, &weapon_schema, weapons, n, 0, 0)) {
            return 0;
        }
        armors = classic_armors(&n);
        if (!rec_put_rows(put, ctx, &armor_schema, armors, n, 0, 0)) {
            return 0;
        }
        loots = classic_loots(&n);
        if (!rec_put_rows(put, ctx, &loot_schema, loots, n, 0, 0)) {
            return 0;
        }
        dungeon_loots = classic_dungeon_loots(&n);
        if (!rec_put_rows(put, ctx, &dungeon_loot_schema, dungeon_loots, n, 0, 0)) {
            return 0;
        }
        materials = classic_materials(&n);
        if (!rec_put_rows(put, ctx, &material_schema, materials, n, 0, 0)) {
            return 0;
        }
        {
            const BuildingKind *buildings;
            const CrimeKind *crimes;

            buildings = classic_buildings(&n);
            if (!rec_put_rows(put, ctx, &building_schema, buildings, n, 0, 0)) {
                return 0;
            }
            crimes = classic_crimes(&n);
            if (!rec_put_rows(put, ctx, &crime_schema, crimes, n, 0, 0)) {
                return 0;
            }
            {
                const Holiday *holidays;
                const Disease *diseases;
                const GuildKind *guilds;
                const QuestKind *quests;

                holidays = classic_holidays(&n);
                if (!rec_put_rows(put, ctx, &holiday_schema, holidays, n, 0, 0)) {
                    return 0;
                }
                diseases = classic_diseases(&n);
                if (!rec_put_rows(put, ctx, &disease_schema, diseases, n, 0, 0)) {
                    return 0;
                }
                guilds = classic_guilds(&n);
                if (!rec_put_rows(put, ctx, &guild_schema, guilds, n, 0, 0)) {
                    return 0;
                }
                quests = classic_quests(&n);
                if (!rec_put_rows(put, ctx, &quest_schema, quests, n, 0, 0)) {
                    return 0;
                }
                return put_magic(put, ctx) && put_extension(put, ctx);
            }
        }
    }
}

/* A file's HEAD rows, into g_head. 0 when it has none. */
static int read_head(const df_u8 *bytes, df_u32 n)
{
    RecChunk c;
    df_u32 pos;

    if (!g_head.schema) {
        rec_table_init(&g_head, &rec_head_schema, 8);
    }
    rec_table_clear(&g_head);
    pos = 0;
    while (rec_next(bytes, n, &pos, &c)) {
        if (df_eq(c.tag, rec_head_schema.tag)) {
            return rec_merge(&g_head, &c, 0);
        }
    }
    return 0;
}

static const RecHead *head_row(int i)
{
    return (const RecHead *)(g_head.rows + (df_u32)i * sizeof(RecHead));
}

int maindat_stale(const df_u8 *bytes, df_u32 n)
{
    int self;
    int i;

    if (!rec_is_file(bytes, n) || !read_head(bytes, n)) {
        return 1;
    }
    self = 0;
    for (i = 0; i < g_head.count; i++) {
        const RecHead *h;

        h = head_row(i);
        if (h->role == REC_HEAD_SELF) {
            self = h->size == MAINDAT_VERSION && same_name(h->name, MAINDAT_NAME);
        } else if (h->role == REC_HEAD_SOURCE && h->size != source_size(h->name)) {
            return 1;
        }
    }
    return !self;
}

void maindat_reset(void)
{
    int i;

    for (i = 0; i < maindat_table_count(); i++) {
        rec_table_clear(table_at(i));
    }
    /* A mod's own tables are gone with the files that brought them; the slots stay for the same tags (extra_for). */
    for (i = 0; i < g_nextra; i++) { rec_table_clear(&g_extra[i]->table); g_extra[i]->used = 0; }
    g_extra_bytes = 0;
    g_nedit = 0;
    g_nmerged = 0;
    g_damaged = 0;
}

int maindat_whole(void)
{
    return g_damaged == 0 && enemy_table()->count > 0 && encounter_table()->count > 0
        && weather_odds_table()->count > 0 && weather_look_table()->count > 0
        && cal_month_table()->count > 0 && cal_weekday_table()->count > 0
        && rec_row(cal_info_table(), 0) != 0 && class_table()->count > 0 && race_table()->count > 0
        && skill_table()->count == SKILL_COUNT && item_table()->count > 0 && weapon_table()->count > 0
        && armor_table()->count > 0 && loot_table()->count > 0
        && building_table()->count > 0 && crime_table()->count > 0 && holiday_table()->count > 0
        && disease_table()->count == DISEASE_COUNT && guild_table()->count > 0 && quest_table()->count > 0
        && material_table()->count == MATERIAL_COUNT && effect_table()->count > 0 && spell_table()->count > 0 && foe_spell_table()->count > 0
        && setting_table()->count >= GS_COUNT && template_table()->count >= ITEM_TEMPLATES_BASE && item_group_table()->count > 0
        && weapon_stat_table()->count > 0 && metal_table()->count >= MATERIALS && loot_list_table()->count >= LOOT_LISTS
        && list_table()->count >= lists_rows_expected() && text_table()->count >= texts_rows_expected();
}

const char *maindat_error(void)
{
    return g_error;
}

static int was_merged(const char *name)
{
    int i;

    for (i = 0; i < g_nmerged; i++) {
        if (same_name(g_merged[i], name)) {
            return 1;
        }
    }
    return 0;
}

int maindat_merge(const df_u8 *bytes, df_u32 n, const char *name)
{
    RecChunk c;
    RecMerge st;
    df_u32 pos;
    int unknown;
    int i;

    if (!rec_is_file(bytes, n)) {
        log_print(LOG_WARN, "data: %s is not a record file, skipped", name);
        return 0;
    }
    if (read_head(bytes, n)) {
        for (i = 0; i < g_head.count; i++) {
            const RecHead *h;

            h = head_row(i);
            if (h->role == REC_HEAD_NEEDS && !was_merged(h->name)) {
                log_print(LOG_WARN, "data: %s needs %s before it, skipped", name, h->name);
                return 0;
            }
        }
    }
    mem_zero(&st, sizeof(st));
    unknown = 0;
    pos = 0;
    while (rec_next(bytes, n, &pos, &c)) {
        RecTable *t;

        if (df_eq(c.tag, rec_head_schema.tag)) {
            continue;
        }
        t = maindat_find(c.tag);
        if (!t) {
            /* No table of the program's: a mod's own, kept (extra tables); one that cannot be kept is counted. */
            if (!extra_merge(&c, &st)) { unknown++; }
            continue;
        }
        if (!rec_merge(t, &c, &st)) {
            log_print(LOG_WARN, "data: %s's %s chunk is damaged, skipped", name, c.tag);
            g_damaged++;
        }
    }
    if (g_nmerged < MERGED_MAX) {
        df_copy(g_merged[g_nmerged++], name, REC_NAME);
    }
    log_print(LOG_INFO, "data: %s merged, %d added, %d changed, %d fields not known and %d chunks not kept",
              name, st.added, st.changed, st.skipped, unknown);
    return 1;
}

int maindat_merged(void)
{
    return g_nmerged;
}

const char *maindat_merged_name(int i)
{
    return i >= 0 && i < g_nmerged ? g_merged[i] : "";
}

static void game_tables_bind(void)
{
    int i;

    for (i = 0; i < g_game_tables; i++) { if (g_game_table[i].bind) { g_game_table[i].bind(); } }
}

void maindat_apply(void)
{
    /* The game's own first (docs/extending.md, The order of a start): the settings' values into the arrays the rules read, the item templates and groups into the lookups'. */
    settings_bind();
    templates_bind();
    lists_bind();
    texts_bind();
    game_tables_bind();
    forecast_looks();
    calendar_apply();
}

/* DATA\name beside the exe: MAIN.DAT, LOADORDR.TXT, a mod. */
static void in_data(char *dst, const char *name)
{
    int k;

    df_copy(dst, MAINDAT_DIR "\\", REC_NAME);
    for (k = 0; dst[k]; k++) {
    }
    df_copy(dst + k, name, REC_NAME);
}

static df_u8 *read_beside(const char *name, df_u32 *n)
{
    char path[2 * REC_NAME];

    in_data(path, name);
    return vfs_read_beside(path, n);
}

static int put_file(void *ctx, const void *src, df_u32 n)
{
    (void)ctx;
    return fs_append(src, n);
}

/* The next name in LOADORDR.TXT's text at *pos: one a line, blanks and # lines skipped. */
static int next_name(const df_u8 *text, df_u32 n, df_u32 *pos, char *name)
{
    while (*pos < n) {
        int k;
        df_u32 end;

        end = *pos;
        while (end < n && text[end] != '\n') {
            end++;
        }
        while (*pos < end && (text[*pos] == ' ' || text[*pos] == '\t')) {
            (*pos)++;
        }
        k = 0;
        if (*pos < end && text[*pos] != '#') {
            while (*pos < end && k < REC_NAME - 1 && text[*pos] != '\r' && text[*pos] != ' '
                   && text[*pos] != '\t') {
                name[k++] = (char)text[(*pos)++];
            }
        }
        name[k] = 0;
        *pos = end + 1;
        if (k > 0) {
            return 1;
        }
    }
    return 0;
}

/* Cooks DATA\MAIN.DAT again and reads it back; 0, with g_error said, when it cannot. */
static df_u8 *cook(df_u32 *n)
{
    char path[2 * REC_NAME];
    df_u8 *bytes;

    in_data(path, MAINDAT_NAME);
    if (!fs_make_dir(MAINDAT_DIR) || !fs_create(path) || !maindat_import(put_file, 0)) {
        fs_abort();
        log_text(LOG_ERROR, "data: DATA\\MAIN.DAT could not be written beside the program");
        g_error = "The game could not write DATA\\MAIN.DAT beside itself. "
                  "Run it from a folder it may write to (not a CD), with room on the disk.";
        return 0;
    }
    fs_finish();
    bytes = read_beside(MAINDAT_NAME, n);
    if (!bytes) {
        log_text(LOG_ERROR, "data: MAIN.DAT could not be read back");
        g_error = "The game wrote DATA\\MAIN.DAT but could not read it back. "
                  "Delete DATA\\MAIN.DAT and start the game again.";
    }
    return bytes;
}

/* The edits made in the game (maindat.h, maindat_edit): which field of which record of which table, each once. */
typedef struct Edit { RecTable *table; df_i32 id; int field; } Edit;
static Edit g_edit[EDITS_MOST];

int maindat_edits(void) { return g_nedit; }

/* The text's next number into a field's element e, held to nothing: 0 when it is no number or does not fit the field. *text moves past it and a comma. */
static int edit_number(const RecField *f, df_u8 *row, int e, const char **text)
{
    const char *s = *text;
    float v = 0.0f, place = 0.1f;
    int negative = 0, digits = 0;
    df_i32 whole;
    df_u8 *p = row + f->offset + e * f->size;

    while (*s == ' ') { s++; }
    if (*s == '-') { negative = 1; s++; }
    for (; *s >= '0' && *s <= '9'; s++) { v = v * 10.0f + (float)(*s - '0'); digits++; }
    if (*s == '.') { for (s++; *s >= '0' && *s <= '9'; s++) { v += (float)(*s - '0') * place; place *= 0.1f; digits++; } }
    while (*s == ' ') { s++; }
    if (!digits || (*s && *s != ',')) { return 0; }
    if (*s == ',') { s++; }
    *text = s;
    if (negative) { v = -v; }
    if (f->type == REC_FLOAT) { mem_copy(p, &v, sizeof(v)); return 1; }
    whole = df_iround(v);
    if (f->type == REC_UINT && whole < 0) { return 0; }
    if (f->size == 1) { if (whole > (f->type == REC_INT ? 127 : 255) || whole < -128) { return 0; } p[0] = (df_u8)whole; }
    else if (f->size == 2) { df_i16 w = (df_i16)whole; if (whole > (f->type == REC_INT ? 32767 : 65535) || whole < -32768) { return 0; } mem_copy(p, &w, 2); }
    else { mem_copy(p, &whole, 4); }
    return 1;
}

int maindat_edit(const char *table, df_i32 id, const char *field, const char *value)
{
    static df_u8 row[EXTRA_ROW_MOST * 2];
    RecTable *t = maindat_find(table);
    const RecSchema *sc;
    const RecField *f;
    MemChunk chunk;
    RecChunk c;
    int fields[2], k, e;
    df_u32 pos;

    if (!t || t == setting_table()) { return 0; }
    sc = t->schema;
    for (k = 1; k < sc->nfield && !df_eq(sc->field[k].name, field); k++) { }
    if (k >= sc->nfield || sc->row_size > sizeof(row)) { return 0; }
    f = &sc->field[k];
    for (e = 0; e < g_nedit && !(g_edit[e].table == t && g_edit[e].id == id && g_edit[e].field == k); e++) { }
    if (e == g_nedit && g_nedit == EDITS_MOST) { return 0; }
    /* The record as a mod's would be: its id and the one field, in a chunk of its own, merged like any file's (a new id adds the record over the defaults). */
    mem_zero(row, sizeof(row));
    if (rec_row(t, id)) { mem_copy(row, rec_row(t, id), sc->row_size); }
    {
        const RecField *idf = &sc->field[0];
        df_u8 *p = row + idf->offset;

        if (idf->size == 1) { p[0] = (df_u8)id; } else if (idf->size == 2) { df_u16 w = (df_u16)id; mem_copy(p, &w, 2); } else { mem_copy(p, &id, 4); }
    }
    if (f->type == REC_TEXT) {
        mem_zero(row + f->offset, f->size);
        for (e = 0; e < f->size - 1 && value[e]; e++) { row[f->offset + e] = (df_u8)value[e]; }
    } else {
        const char *s = value;

        for (e = 0; e < f->count && *s; e++) { if (!edit_number(f, row, e, &s)) { return 0; } }
        if (!e || *s) { return 0; }
    }
    fields[0] = 0; fields[1] = k;
    chunk.n = 0;
    if (!rec_put_begin(put_chunk, &chunk) || !rec_put_rows(put_chunk, &chunk, sc, row, 1, fields, 2)) { return 0; }
    pos = 0;
    if (!rec_next(chunk.bytes, chunk.n, &pos, &c) || !rec_merge(t, &c, 0)) { return 0; }
    for (e = 0; e < g_nedit && !(g_edit[e].table == t && g_edit[e].id == id && g_edit[e].field == k); e++) { }
    if (e == g_nedit) { g_edit[g_nedit].table = t; g_edit[g_nedit].id = id; g_edit[g_nedit].field = k; g_nedit++; }
    /* The lookups again, all but the settings (theirs are set live, and a bind would put them back to the tables'). */
    templates_bind();
    lists_bind();
    texts_bind();
    game_tables_bind();
    forecast_looks();
    calendar_apply();
    return 1;
}

int maindat_write_settings(const char *name)
{
    RecHead head[2];
    char file[REC_NAME], path[2 * REC_NAME];
    int i, n, any = 0;

    for (i = 0; name[i]; i++) {
        char c = name[i];

        if (i >= MOD_NAME_MOST || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) { return -1; }
        file[i] = c >= 'a' && c <= 'z' ? (char)(c - 32) : c;
    }
    if (!i) { return -1; }
    df_copy(file + i, ".DAT", REC_NAME - i);
    if (same_name(file, MAINDAT_NAME)) { return -1; }
    for (i = 0; *settings_name(i); i++) { any += settings_changed(i); }
    if (!any && !g_nedit) { return 0; }
    mem_zero(head, sizeof(head));
    head[0].role = REC_HEAD_SELF; df_copy(head[0].name, file, REC_NAME);
    head[1].id = 1; head[1].role = REC_HEAD_NEEDS; df_copy(head[1].name, MAINDAT_NAME, REC_NAME);
    in_data(path, file);
    if (!fs_make_dir(MAINDAT_DIR) || !fs_create(path)) { return -1; }
    n = rec_put_begin(put_file, 0) && rec_put_rows(put_file, 0, &rec_head_schema, head, 2, 0, 0) ? settings_write_changed(put_file, 0) : -1;
    /* Then each record edited in the game: its id and the one field, as the record stands now. */
    for (i = 0; n >= 0 && i < g_nedit; i++) {
        const void *row = rec_row(g_edit[i].table, g_edit[i].id);
        int fields[2];

        fields[0] = 0; fields[1] = g_edit[i].field;
        if (!row || !rec_put_rows(put_file, 0, g_edit[i].table->schema, row, 1, fields, 2)) { n = -1; } else { n++; }
    }
    if (n < 0) { fs_abort(); return -1; }
    return fs_finish() ? n : -1;
}

/* MAIN.DAT alone into empty tables: 1 when it merged whole. */
static int merge_main(const df_u8 *bytes, df_u32 n)
{
    maindat_reset();
    return maindat_merge(bytes, n, MAINDAT_NAME) && maindat_whole();
}

int maindat_start(void)
{
    df_u8 *bytes;
    df_u8 *order;
    df_u32 n;
    df_u32 pos;
    char name[REC_NAME];
    int cooked;

    g_error = "";
    cooked = 0;
    bytes = read_beside(MAINDAT_NAME, &n);
    if (!bytes || maindat_stale(bytes, n)) {
        log_text(LOG_INFO, bytes ? "data: MAIN.DAT is stale, cooking it again" : "data: cooking MAIN.DAT");
        bytes = cook(&n);
        if (!bytes) {
            return 0;
        }
        cooked = 1;
    }
    /* Damaged inside though current (a bad disk, a cut copy): cooked again once before giving up. */
    if (!merge_main(bytes, n) && !cooked) {
        log_text(LOG_WARN, "data: MAIN.DAT is damaged, cooking it again");
        bytes = cook(&n);
        if (!bytes) {
            return 0;
        }
        cooked = 1;
        merge_main(bytes, n);
    }
    if (!maindat_whole()) {
        log_text(LOG_ERROR, "data: MAIN.DAT is damaged even as cooked");
        g_error = "DATA\\MAIN.DAT is damaged. Delete it and start the game again: "
                  "it is made anew from ARENA2. If this comes back, check ARENA2 and the disk.";
        return 0;
    }
    order = read_beside(MAINDAT_ORDER, &n);
    pos = 0;
    while (order && next_name(order, n, &pos, name)) {
        df_u8 *mod;
        df_u32 mn;

        if (same_name(name, MAINDAT_NAME)) {
            continue;
        }
        mod = read_beside(name, &mn);
        if (!mod) {
            log_print(LOG_WARN, "data: %s is in " MAINDAT_ORDER " but not in " MAINDAT_DIR, name);
            continue;
        }
        maindat_merge(mod, mn, name);
    }
    maindat_apply();
    /* The pictures a mod brought (docs/extending.md, 4): the folder is listed once, here. */
    n = (df_u32)texture_mods_scan();
    if (n) { log_print(LOG_INFO, "data: %d picture files in " TEXTURE_MODS_DIR, (int)n); }
    return 1;
}
