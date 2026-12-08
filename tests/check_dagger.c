/*
 * Daggerfall content tests. Privateer's Hold: the placed blocks, the
 * start marker, a torch sprite, and the fly frame. Does not open Glide.
 */

#include "check_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine/assets/vfs.h"
#include "game/dagger/formats/vid.h"
#include "game/dagger/formats/flc.h"
#include "game/dagger/places/town.h"
#include "game/dagger/formats/rmb.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/formats/biog.h"
#include "engine/core/mem.h"
#include "game/dagger/formats/arch3d.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/skyfile.h"
#include "game/dagger/formats/climate.h"
/* The region and the towns the class folk's draw is tried over. */
#define PEOPLE_TEST_REGION 17
#define PEOPLE_TEST_TOWNS 12
/* The scare the fleeing test gives the street: its radius, its seconds, and the frames watched (a frame's time each) before the people are measured again. */
#define FLEE_TEST_RADIUS 2048.0f
#define FLEE_TEST_SECONDS 6.0f
#define FLEE_TEST_DT 0.1f
#define FLEE_TEST_STEPS 40
#include "game/dagger/tables/forecast.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/magicdefs.h"
#include "game/dagger/tables/tables.h"
#include "game/dagger/play/gamelists.h"
#include "game/dagger/tables/calendar.h"
#include "engine/scene/weather.h"
#include "engine/scene/clock.h"
#include "engine/scene/collide.h"
#include "engine/scene/light.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/places/people.h"
#include "engine/scene/entity.h"
#include "engine/scene/walker.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/places/terrain.h"
#include "game/dagger/places/wres.h"
#include "engine/scene/stream.h"
#include "engine/scene/keep.h"
#include "engine/scene/automap.h"
#include "game/dagger/places/dunstream.h"
#include "engine/scene/ent.h"
#include "game/dagger/places/entbuild.h"
#include "engine/scene/interact.h"
#include "engine/gfx/draw.h"
#include "engine/gfx/mip.h"
#include "game/dagger/tables/swaps.h"
#include "engine/scene/body.h"
#include "game/dagger/formats/hmi.h"
#include "game/dagger/formats/sndfile.h"
#include "game/dagger/tables/sounds.h"
#include "engine/assets/loader.h"
#include "engine/sound/ambience.h"
#include "engine/sound/mixer.h"
#include "engine/sound/music.h"
#include "engine/sound/sound.h"
#include "game/dagger/tables/moons.h"
#include "engine/scene/daylight.h"

static int write_ppm(const Image *img, const Palette *pal, const char *path)
{
    FILE *f;
    int y;
    int x;

    f = fopen(path, "wb");
    if (!f) {
        return 0;
    }
    fprintf(f, "P6\n%d %d\n255\n", img->width, img->height);
    for (y = 0; y < img->height; y++) {
        for (x = 0; x < img->width; x++) {
            df_u8 index;
            df_u8 rgb[3];

            index = img->index[y * img->width + x];
            rgb[0] = pal->r[index];
            rgb[1] = pal->g[index];
            rgb[2] = pal->b[index];
            if (fwrite(rgb, 1, 3, f) != 3) {
                fclose(f);
                return 0;
            }
        }
    }
    fclose(f);
    return 1;
}

static int unique_indices(const Image *img)
{
    df_u8 seen[256];
    int n;
    int i;
    int count;

    for (i = 0; i < 256; i++) {
        seen[i] = 0;
    }
    n = img->width * img->height;
    for (i = 0; i < n; i++) {
        seen[img->index[i]] = 1;
    }
    count = 0;
    for (i = 0; i < 256; i++) {
        count += seen[i];
    }
    return count;
}

/* The camera's axes, which the player's walking (check_play.c) and the compass turn by. */
static void check_fly(void)
{
    Camera cam;
    Basis basis;

    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    camera_basis(&cam, &basis);
    check_expect(check_near(basis.fx, 0.0f, 0.02f) && check_near(basis.fz, 1.0f, 0.02f),
           "yaw 0 forward is not +Z");
    check_expect(check_near(basis.rx, 1.0f, 0.02f) && check_near(basis.rz, 0.0f, 0.02f),
           "yaw 0 right is not +X");
}

/* A growing buffer for a .DAT made in memory. */
typedef struct MemDat {
    df_u8 *bytes;
    df_u32 n;
    df_u32 cap;
} MemDat;

static int put_mem(void *ctx, const void *src, df_u32 n)
{
    MemDat *m;

    m = (MemDat *)ctx;
    if (m->n + n > m->cap) {
        df_u32 cap;
        df_u8 *b;

        cap = (m->cap ? m->cap * 2 : 4096) + n;
        b = (df_u8 *)realloc(m->bytes, cap);
        if (!b) {
            return 0;
        }
        m->bytes = b;
        m->cap = cap;
    }
    memcpy(m->bytes + m->n, src, n);
    m->n += n;
    return 1;
}

/* A mod's HEAD: its name, and what it needs before it (0 for nothing). */
static void mod_head(MemDat *m, const char *self, const char *needs)
{
    RecHead h[2];

    memset(h, 0, sizeof(h));
    h[0].role = REC_HEAD_SELF;
    df_copy(h[0].name, self, REC_NAME);
    h[1].id = 1;
    h[1].role = REC_HEAD_NEEDS;
    df_copy(h[1].name, needs ? needs : "", REC_NAME);
    rec_put_begin(put_mem, m);
    rec_put_rows(put_mem, m, &rec_head_schema, h, needs ? 2 : 1, 0, 0);
}

/* A schema's field index by name, for a mod that carries some fields. */
static int field_of(const RecSchema *s, const char *name)
{
    int i;

    for (i = 0; i < s->nfield; i++) {
        if (strcmp(s->field[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static MemDat g_main;

/*
 * MAIN.DAT (docs/data.md): cooked in memory from classic's tables, not
 * stale for this ARENA2, and its records the numbers the code held.
 * Then a load order of mods over it: a new kind, a field of the rat
 * alone, a later file winning, a file whose need is missing. The
 * tables are left as MAIN.DAT alone for the checks after it.
 */
static void check_data(void)
{
    const EnemyKind *rat;
    const EnemyKind *goblin;
    const Encounter *human;
    static const df_u16 human_kinds[ENCOUNTER_LEN] = {
        144, 136, 0, 4, 141, 133, 3, 129, 8, 145, 144, 136, 143, 24, 141, 23, 129, 21, 144, 28
    };
    WeatherLook before;
    WeatherLook after;
    MemDat mod;
    MemDat later;
    MemDat orphan;
    EnemyKind rows[2];
    WeatherKindLook look;
    int fields[6];
    int ok;
    int i;

    check_expect(maindat_import(put_mem, &g_main), "MAIN.DAT was not cooked");
    check_expect(!maindat_stale(g_main.bytes, g_main.n), "a MAIN.DAT just cooked is stale");
    maindat_reset();
    check_expect(maindat_merge(g_main.bytes, g_main.n, MAINDAT_NAME), "MAIN.DAT did not merge");
    weather_look(WEATHER_FOG, &before);
    maindat_apply();
    weather_look(WEATHER_FOG, &after);
    check_expect(enemy_table()->count == 62 && encounter_table()->count == 20
                     && weather_odds_table()->count == 40 && weather_look_table()->count == WEATHER_KINDS,
                 "MAIN.DAT does not hold 62 kinds, 20 encounter tables, 40 odds and 7 looks");
    check_expect(memcmp(&before, &after, sizeof(before)) == 0, "MAIN.DAT's fog is not the engine's own");
    /* The calendar: twelve months, seven weekdays, and the engine's own Tamriel byte for byte. */
    {
        Calendar cooked;
        Calendar tamriel;

        memset(&tamriel, 0, sizeof(tamriel));
        clock_calendar_default(&tamriel);
        check_expect(cal_month_table()->count == 12 && cal_weekday_table()->count == 7
                         && calendar_from_records(&cooked) && memcmp(&cooked, &tamriel, sizeof(cooked)) == 0,
                     "MAIN.DAT's calendar is not the engine's Tamriel");
    }
    rat = enemy_kind(ENEMY_RAT);
    check_expect(rat && strcmp(rat->name, "Rat") == 0 && rat->male == 255 && rat->has_idle
                     && rat->behaviour == ENEMY_GENERAL && rat->health_min == 9 && rat->health_max == 16
                     && rat->damage_max[0] == 4 && rat->armor == 6 && rat->move_sound == 115,
                 "the rat is not EnemyBasics' rat");
    human = (const Encounter *)rec_row(encounter_table(), DUN_TYPE_HUMAN_STRONGHOLD);
    ok = human && human->count == 20;
    for (i = 0; ok && i < ENCOUNTER_LEN; i++) {
        ok = human->kind[i] == human_kinds[i];
    }
    check_expect(ok, "the human stronghold's encounter table is not classic's");
    human = (const Encounter *)rec_row(encounter_table(), DUN_TYPE_CEMETERY);
    check_expect(human && human->count == 11, "the cemetery's table does not use eleven kinds");

    /* Stale: another importer's version, or another size of MONSTER.BSA. */
    {
        RecChunk c;
        df_u32 pos;
        df_u8 *copy;

        copy = (df_u8 *)malloc(g_main.n);
        memcpy(copy, g_main.bytes, g_main.n);
        pos = 0;
        rec_next(copy, g_main.n, &pos, &c);
        /* HEAD's rows: id 2, role 1, size 4, name 16; the first row's size is the version. */
        ((df_u8 *)c.data)[12 + 4 * 24 + 3] ^= 1u;
        check_expect(maindat_stale(copy, g_main.n), "a MAIN.DAT of another importer version is not stale");
        memcpy(copy, g_main.bytes, g_main.n);
        ((df_u8 *)c.data)[12 + 4 * 24 + 23 + 3] ^= 1u;
        check_expect(maindat_stale(copy, g_main.n), "a MAIN.DAT of another MONSTER.BSA is not stale");
        free(copy);
    }

    /*
     * Damaged though current: cut in half, or a chunk's field broken, it
     * does not merge whole (maindat_start cooks it again, then tells the
     * person to delete it).
     */
    check_expect(maindat_whole(), "MAIN.DAT just merged is not whole");
    /* Every field's name fits a chunk's 16 bytes with its terminator, or it is cut and never matches. */
    {
        int k;
        int f;
        int short_names;

        short_names = 1;
        for (k = 0; k < maindat_table_count(); k++) {
            const RecSchema *s;

            s = maindat_table(k)->schema;
            for (f = 0; f < s->nfield; f++) {
                if (strlen(s->field[f].name) >= REC_NAME) {
                    printf("data: %s's field %s is too long\n", s->tag, s->field[f].name);
                    short_names = 0;
                }
            }
        }
        check_expect(short_names, "a table's field name is too long for a chunk");
    }
    {
        RecChunk c;
        df_u32 pos;
        df_u8 *copy;

        maindat_reset();
        maindat_merge(g_main.bytes, g_main.n / 2, MAINDAT_NAME);
        check_expect(!maindat_whole(), "half a MAIN.DAT merges whole");
        copy = (df_u8 *)malloc(g_main.n);
        memcpy(copy, g_main.bytes, g_main.n);
        pos = 0;
        rec_next(copy, g_main.n, &pos, &c);
        rec_next(copy, g_main.n, &pos, &c);
        /* ENEM's first field's offset, past its row. */
        ((df_u8 *)c.data)[12 + 20] = 0xff;
        maindat_reset();
        maindat_merge(copy, g_main.n, MAINDAT_NAME);
        check_expect(!maindat_whole(), "a MAIN.DAT with a damaged chunk merges whole");
        free(copy);
        maindat_reset();
        maindat_merge(g_main.bytes, g_main.n, MAINDAT_NAME);
    }

    /* A mod: a goblin, kind 200, said in part; the rat's least health alone. */
    memset(&mod, 0, sizeof(mod));
    memset(rows, 0, sizeof(rows));
    rows[0].id = 200;
    df_copy(rows[0].name, "Goblin", 24);
    rows[0].male = 255;
    rows[0].female = 255;
    rows[0].health_min = 10;
    rows[0].health_max = 20;
    fields[0] = 0;
    fields[1] = field_of(&enemy_schema, "name");
    fields[2] = field_of(&enemy_schema, "male");
    fields[3] = field_of(&enemy_schema, "female");
    fields[4] = field_of(&enemy_schema, "health_min");
    fields[5] = field_of(&enemy_schema, "health_max");
    mod_head(&mod, "GOBLINS.DAT", MAINDAT_NAME);
    rec_put_rows(put_mem, &mod, &enemy_schema, rows, 1, fields, 6);
    rows[1].id = ENEMY_RAT;
    rows[1].health_min = 30;
    rec_put_rows(put_mem, &mod, &enemy_schema, &rows[1], 1, fields, 1);
    rec_put_rows(put_mem, &mod, &enemy_schema, &rows[1], 1, (fields[1] = fields[4], fields), 2);
    /* A calendar mod: Midyear renamed, nothing else of it. */
    {
        CalMonth month;

        memset(&month, 0, sizeof(month));
        month.id = 5;
        df_copy(month.name, "High Summer", CLOCK_NAME);
        fields[1] = field_of(&cal_month_schema, "name");
        rec_put_rows(put_mem, &mod, &cal_month_schema, &month, 1, fields, 2);
    }
    /* A look: the fog thicker, and nothing else of it. */
    memset(&look, 0, sizeof(look));
    look.id = WEATHER_FOG;
    look.fog = 300.0f;
    fields[1] = field_of(&weather_look_schema, "fog");
    rec_put_rows(put_mem, &mod, &weather_look_schema, &look, 1, fields, 2);
    check_expect(maindat_merge(mod.bytes, mod.n, "GOBLINS.DAT"), "a mod needing MAIN.DAT did not merge after it");
    maindat_apply();
    goblin = enemy_kind(200);
    rat = enemy_kind(ENEMY_RAT);
    weather_look(WEATHER_FOG, &after);
    check_expect(goblin && strcmp(goblin->name, "Goblin") == 0 && goblin->health_max == 20
                     && goblin->move_sound == -1 && goblin->level == 1 && enemy_archive(200, 0) == 255,
                 "a mod's new kind is not its fields over the defaults");
    check_expect(rat && rat->health_min == 30 && rat->health_max == 16 && strcmp(rat->name, "Rat") == 0,
                 "a mod's rat changed more than its least health");
    check_expect(after.fog == 300.0f && after.cloud == before.cloud && after.view == before.view,
                 "a mod's fog did not reach the engine alone");
    check_expect(strcmp(clock_month_name(5), "High Summer") == 0 && clock_month_days(5) == 30
                     && clock_months() == 12,
                 "a mod's month name did not reach the clock alone");

    /* A later file wins the field both set; one needing a file not merged is skipped. */
    memset(&later, 0, sizeof(later));
    mod_head(&later, "LATER.DAT", "GOBLINS.DAT");
    rows[1].health_min = 40;
    fields[1] = field_of(&enemy_schema, "health_min");
    rec_put_rows(put_mem, &later, &enemy_schema, &rows[1], 1, fields, 2);
    memset(&orphan, 0, sizeof(orphan));
    mod_head(&orphan, "ORPHAN.DAT", "NOPE.DAT");
    rows[1].health_min = 99;
    rec_put_rows(put_mem, &orphan, &enemy_schema, &rows[1], 1, fields, 2);
    check_expect(maindat_merge(later.bytes, later.n, "LATER.DAT") && enemy_kind(ENEMY_RAT)->health_min == 40,
                 "the later file does not win the rat's health");
    check_expect(!maindat_merge(orphan.bytes, orphan.n, "ORPHAN.DAT") && enemy_kind(ENEMY_RAT)->health_min == 40,
                 "a file whose need is missing was merged");
    printf("data: MAIN.DAT %u bytes, %d kinds, a mod's kind 200 and the rat's health over it\n",
           g_main.n, 62);
    free(mod.bytes);
    free(later.bytes);
    free(orphan.bytes);

    /* MAIN.DAT alone again, its looks back on the engine. */
    maindat_reset();
    maindat_merge(g_main.bytes, g_main.n, MAINDAT_NAME);
    maindat_apply();
}

/*
 * The extension system (docs/extending.md): the rules' numbers as settings, FALL.EXE's item templates and groups as records, and a mod's own table. A mod over MAIN.DAT changes
 * one setting (read by the #define's old name), sets one out of its limits (held), adds a template and lists it in men's clothing (found by item_def, counted by item_kinds,
 * worn in its slot), lists a template no file has (not listed), and brings a table of its own; a later file changes one field of that table. MAIN.DAT alone after.
 */
/* The mod's numbers: its dye chance; a chance past a hundred; its template, weight, value and picture (a free archive of ARENA2, record 0); the slot its clothing wears in. */
#define EXT_DYE_CHANCE 10
#define EXT_CHANCE_TOO_BIG 500
#define EXT_TEMPLATE ITEM_TEMPLATES_BASE
#define EXT_WEIGHT 2
#define EXT_VALUE 45
#define EXT_PICTURE (499 * IMAGE_ARCHIVE_STRIDE)
#define EXT_SLOT 17
#define EXT_MISSING_TEMPLATE (ITEM_TEMPLATES_BASE + 7)
/* The mod's weapon numbers, its worth for steel (metal 1) and its chance in a loot list. */
#define EXT_DAMAGE_MIN 3
#define EXT_DAMAGE_MAX 17
#define EXT_STEEL 1
#define EXT_STEEL_VALUE 5
#define EXT_LOOT_CHANCE 77
/* What the mod adds to the first body shape's number, and fewer lists than the game registers. */
#define EXT_SHAPE_MORE 1
#define EXT_LISTS_LEAST 100
#define EXT_TEXTS_LEAST 30
/* What the mod adds to the rat's hit point bonus and to the second disease's days. */
#define EXT_RAT_BONUS 5
#define EXT_DISEASE_DAYS 2
/* The mod's own table: a tag no table of the program has, two records. */
typedef struct ExtNote { df_u32 id; char words[32]; df_i16 weight[3]; float share; } ExtNote;
#define EXT_NOTE_WEIGHT 7
#define EXT_NOTE_WEIGHT_LATER 9
static void check_extension(void)
{
    static const RecField note_fields[] = {
        REC_FIELD("id", REC_UINT, ExtNote, id),
        REC_FIELD("words", REC_TEXT, ExtNote, words),
        REC_ARRAY("weight", REC_INT, ExtNote, weight),
        REC_FIELD("share", REC_FLOAT, ExtNote, share)
    };
    static const RecSchema note_schema = { "NOTE", "note", note_fields, 4, (df_u16)sizeof(ExtNote), 0 };
    MemDat mod, later;
    RuleSetting setting[2];
    TemplateRow tmpl;
    GroupRow place[2];
    ExtNote note[2];
    const ItemDef *def;
    RecTable *extra;
    char words[32];
    df_i32 number;
    int fields[4], i, k, mens, gems, same, unique, weapons, steel_weight, loot_second, shape, shape_of_second, rat_bonus, rat_level, disease_days;

    /* The game's tables of numbers are registered and MAIN.DAT cooked again with them in it, as the game's start does (tables/lists.h). */
    game_lists_register();
    g_main.n = 0;
    check_expect(maindat_import(put_mem, &g_main), "lists: MAIN.DAT was not cooked with the lists registered");
    maindat_reset();
    maindat_merge(g_main.bytes, g_main.n, MAINDAT_NAME);
    maindat_apply();
    shape = body_shape(0);
    check_expect(texts_count() > EXT_TEXTS_LEAST && text_table()->count == texts_rows_expected() && foe_def(0) && strcmp(foe_def(0)->name, "Rat") == 0 &&
                 maindat_find("foedef") && maindat_find("foedef")->count == FOE_DEFS && maindat_find("diseasedef") && maindat_find("diseasedef")->count == DISEASE_DEFS,
                 "tables: the game's words, creature and disease definitions are not all in MAIN.DAT");
    rat_bonus = foe_def(0)->hp_bonus; rat_level = foe_def(0)->level; disease_days = disease_def(1)->days;
    check_expect(lists_count() > EXT_LISTS_LEAST && !lists_clash() && list_table()->count == lists_rows_expected() && maindat_whole() && lists_bind() == 0,
                 "lists: the game's tables of numbers are not all in MAIN.DAT as FALL.EXE has them, or two names clash");
    /* MAIN.DAT's settings are the program's defaults, a row each, and no two names hash alike. */
    same = setting_table()->count == GS_COUNT; unique = 1;
    for (i = 0; i < GS_COUNT; i++) {
        const RuleSetting *row = (const RuleSetting *)rec_row(setting_table(), (df_i32)setting_id(settings_name(i)));

        same = same && row && strcmp(row->name, settings_name(i)) == 0 &&
               (settings_is_float(i) ? row->real == settings_default_real(i) && gs_float[i] == row->real : row->value == settings_default(i) && gs_int[i] == row->value);
        for (k = 0; k < i; k++) { unique = unique && setting_id(settings_name(i)) != setting_id(settings_name(k)); }
    }
    check_expect(same, "settings: MAIN.DAT's rows are not the program's settings at their defaults");
    check_expect(unique, "settings: two settings' names hash to one id");
    check_expect(setting_id("dye_keep_chance") == setting_id("DYE_KEEP_CHANCE"), "settings: a name's id depends on its case");
    /* FALL.EXE's templates and groups came through the records unchanged. */
    mens = item_kinds(ITEM_GROUP_MENS_CLOTHING); gems = item_kinds(ITEM_GROUP_GEM); shape_of_second = body_shape(1);
    def = item_def(ITEM_GROUP_GEM, 0);
    check_expect(template_table()->count == ITEM_TEMPLATES_BASE && def && strcmp(def->name, "Ruby") == 0 && template_index(ITEM_GROUP_GEM, 0) == 0 &&
                 item_def(ITEM_GROUP_MENS_CLOTHING, mens) == 0 && mens > 0 && item_slot(ITEM_GROUP_WEAPON, 0) >= 0 && item_slot(ITEM_GROUP_GEM, 0) >= 0,
                 "templates: FALL.EXE's item templates and groups are not what the records give");

    memset(&mod, 0, sizeof(mod));
    mod_head(&mod, "FINERY.DAT", MAINDAT_NAME);
    /* Two settings, by their names' ids, their values alone. */
    memset(setting, 0, sizeof(setting));
    setting[0].id = setting_id("dye_keep_chance"); setting[0].value = EXT_DYE_CHANCE;
    setting[1].id = setting_id("armor_leather_chance"); setting[1].value = EXT_CHANCE_TOO_BIG;
    fields[0] = 0; fields[1] = field_of(&setting_schema, "value");
    rec_put_rows(put_mem, &mod, &setting_schema, setting, 2, fields, 2);
    /* A template, whole. */
    memset(&tmpl, 0, sizeof(tmpl));
    tmpl.id = EXT_TEMPLATE; df_copy(tmpl.name, "Brocade doublet", ITEM_NAME);
    tmpl.weight = EXT_WEIGHT; tmpl.value = EXT_VALUE; tmpl.inventory_image = EXT_PICTURE;
    rec_put_rows(put_mem, &mod, &template_schema, &tmpl, 1, 0, 0);
    /* Its place, the next free of men's clothing; and a place of a template nobody brought, the next of the gems. */
    memset(place, 0, sizeof(place));
    place[0].id = (df_u16)ITEM_GROUP_ID(ITEM_GROUP_MENS_CLOTHING, mens); place[0].template_id = EXT_TEMPLATE; place[0].slot = EXT_SLOT;
    place[1].id = (df_u16)ITEM_GROUP_ID(ITEM_GROUP_GEM, gems); place[1].template_id = EXT_MISSING_TEMPLATE; place[1].slot = ITEM_SLOT_NONE;
    rec_put_rows(put_mem, &mod, &item_group_schema, place, 2, 0, 0);
    /* A new weapon's numbers at the next free place of the weapons, steel worth more, and the first loot list's first chance: each record its fields alone. */
    {
        WeaponStatRow weapon;
        MetalRow metal;
        LootTableRow loot;

        weapons = item_kinds(ITEM_GROUP_WEAPON);
        steel_weight = material_weight(EXT_STEEL); loot_second = item_loot_list(0)[1];
        memset(&weapon, 0, sizeof(weapon));
        weapon.id = (df_u16)weapons; weapon.damage_min = EXT_DAMAGE_MIN; weapon.damage_max = EXT_DAMAGE_MAX; weapon.sound = (df_i16)weapon_sound(0); weapon.skill = (df_u16)weapon_proficiency(0);
        rec_put_rows(put_mem, &mod, &weapon_stat_schema, &weapon, 1, 0, 0);
        memset(&metal, 0, sizeof(metal));
        metal.id = EXT_STEEL; metal.value = EXT_STEEL_VALUE;
        fields[0] = 0; fields[1] = field_of(&metal_schema, "value");
        rec_put_rows(put_mem, &mod, &metal_schema, &metal, 1, fields, 2);
        memset(&loot, 0, sizeof(loot));
        loot.id = 0; loot.chance[0] = EXT_LOOT_CHANCE;
        for (i = 1; i < LOOT_COLUMNS; i++) { loot.chance[i] = item_loot_list(0)[i]; }
        rec_put_rows(put_mem, &mod, &loot_list_schema, &loot, 1, 0, 0);
    }
    /* A list: the first body shape's number (tables/itemdata.h's g_shape, "item_shape"), its first value alone. */
    {
        ListRow list;

        memset(&list, 0, sizeof(list));
        list.id = list_id("item_shape"); list.value[0] = shape + EXT_SHAPE_MORE;
        for (i = 1; i < LIST_PART; i++) { list.value[i] = 0; }
        fields[0] = 0; fields[1] = field_of(&list_schema, "value");
        /* The whole row's values are carried, so the rest are written as FALL.EXE has them. */
        for (i = 1; i < PLAYER_RACES; i++) { list.value[i] = body_shape(i); }
        rec_put_rows(put_mem, &mod, &list_schema, &list, 1, fields, 2);
    }
    /* The rat's hit point bonus alone, the first condition's name, the second disease's days alone: through a .DAT built as dfrec builds one, by the tables' own schemas. */
    {
        TextRow text;
        RecTable *foes = maindat_find("foedef"), *diseases = maindat_find("diseasedef");
        static df_u8 row[512];

        memset(&text, 0, sizeof(text));
        text.id = text_id("item_condition_name"); df_copy(text.value, "Ruined", TEXT_VALUE);
        fields[0] = 0; fields[1] = field_of(&text_schema, "value");
        rec_put_rows(put_mem, &mod, &text_schema, &text, 1, fields, 2);
        memset(row, 0, sizeof(row));
        memcpy(row, rec_row(foes, 0), foes->schema->row_size);
        ((df_i32 *)(row + foes->schema->field[field_of(foes->schema, "hp_bonus")].offset))[0] = rat_bonus + EXT_RAT_BONUS;
        fields[1] = field_of(foes->schema, "hp_bonus");
        rec_put_rows(put_mem, &mod, foes->schema, row, 1, fields, 2);
        memset(row, 0, sizeof(row));
        memcpy(row, rec_row(diseases, 1), diseases->schema->row_size);
        ((df_i32 *)(row + diseases->schema->field[field_of(diseases->schema, "days")].offset))[0] = disease_days + EXT_DISEASE_DAYS;
        fields[1] = field_of(diseases->schema, "days");
        rec_put_rows(put_mem, &mod, diseases->schema, row, 1, fields, 2);
    }
    /* A table of its own. */
    memset(note, 0, sizeof(note));
    note[0].id = 1; df_copy(note[0].words, "Hello", (int)sizeof(note[0].words)); note[0].weight[1] = EXT_NOTE_WEIGHT; note[0].share = 0.5f;
    note[1].id = 2; df_copy(note[1].words, "World", (int)sizeof(note[1].words));
    rec_put_rows(put_mem, &mod, &note_schema, note, 2, 0, 0);
    check_expect(maindat_merge(mod.bytes, mod.n, "FINERY.DAT"), "extension: the mod did not merge");
    maindat_apply();

    check_expect(DYE_KEEP_CHANCE == EXT_DYE_CHANCE && GSI(DYE_KEEP_CHANCE) == EXT_DYE_CHANCE, "settings: a mod's value is not what the rule's name reads");
    check_expect(ARMOR_LEATHER_CHANCE == 100, "settings: a mod's value past a setting's limit was not held to it");
    check_expect(ARMOR_CHAIN_CHANCE == settings_default(GS_ARMOR_CHAIN_CHANCE) && GSI(FOE_GIVE_UP) == settings_default(GS_FOE_GIVE_UP), "settings: a mod changed a setting it did not name");
    def = item_def(ITEM_GROUP_MENS_CLOTHING, mens);
    check_expect(item_kinds(ITEM_GROUP_MENS_CLOTHING) == mens + 1 && def && strcmp(def->name, "Brocade doublet") == 0 && def->weight == EXT_WEIGHT && def->value == EXT_VALUE &&
                 def->inventory_image == EXT_PICTURE && template_index(ITEM_GROUP_MENS_CLOTHING, mens) == EXT_TEMPLATE &&
                 item_slot(ITEM_GROUP_MENS_CLOTHING, mens) == EXT_SLOT && template_place(EXT_TEMPLATE, &i, &k) && i == ITEM_GROUP_MENS_CLOTHING && k == mens,
                 "templates: a mod's template is not listed in its group as its rows say");
    check_expect(item_kinds(ITEM_GROUP_GEM) == gems && strcmp(item_def(ITEM_GROUP_GEM, 0)->name, "Ruby") == 0, "templates: a place of a template no file has was listed, or the base changed");
    check_expect(weapon_damage(weapons, 0) == EXT_DAMAGE_MIN && weapon_damage(weapons, 1) == EXT_DAMAGE_MAX && weapon_sound(weapons) == weapon_sound(0) &&
                 weapon_proficiency(weapons) == weapon_proficiency(0) && weapon_damage(weapons + 1, 1) == 0 && weapon_damage(0, 1) > 0,
                 "weapon numbers: a mod's new weapon does not strike by its record, or one with no record strikes");
    check_expect(material_value(EXT_STEEL) == EXT_STEEL_VALUE && material_weight(EXT_STEEL) == steel_weight && strcmp(material_name(EXT_STEEL), "Steel") == 0 &&
                 strcmp(material_name(0), "Iron") == 0, "metals: a mod's value for steel changed more than that, or did not reach the lookup");
    check_expect(item_loot_list(0)[0] == EXT_LOOT_CHANCE && item_loot_list(0)[1] == loot_second, "loot lists: a mod's chance did not reach the list");
    check_expect(body_shape(0) == shape + EXT_SHAPE_MORE && body_shape(1) == shape_of_second, "lists: a mod's number did not reach the array the code reads, or changed its neighbours");
    check_expect(foe_def(0)->hp_bonus == rat_bonus + EXT_RAT_BONUS && foe_def(0)->level == rat_level && strcmp(foe_def(0)->name, "Rat") == 0 &&
                 disease_def(1)->days == disease_days + EXT_DISEASE_DAYS && strcmp(condition_name(0, 100), "Ruined") == 0 && strcmp(condition_name(100, 100), "Ruined") != 0,
                 "tables: a mod's creature, disease and word did not reach what the code reads, or changed more than they said");
    extra = maindat_extra("NOTE");
    check_expect(extra && extra->count == 2 && maindat_extra_count() == 1 && maindat_find("NOTE") == extra, "extra tables: a mod's own table was not kept");
    check_expect(extra_text(extra, 1, "words", words, (int)sizeof(words)) && strcmp(words, "Hello") == 0 && extra_int(extra, 1, "weight", 1, &number) && number == EXT_NOTE_WEIGHT &&
                 extra_int(extra, 1, "weight", 0, &number) && number == 0 && extra_text(extra, 2, "words", words, (int)sizeof(words)) && strcmp(words, "World") == 0 &&
                 !extra_int(extra, 3, "weight", 0, &number) && !extra_int(extra, 1, "words", 0, &number) && !extra_int(extra, 1, "weight", 3, &number),
                 "extra tables: a record's fields are not read by their names");

    /* A later file changes one field of one record of that table. */
    memset(&later, 0, sizeof(later));
    mod_head(&later, "LATER.DAT", "FINERY.DAT");
    note[0].weight[1] = EXT_NOTE_WEIGHT_LATER;
    fields[0] = 0; fields[1] = field_of(&note_schema, "weight");
    rec_put_rows(put_mem, &later, &note_schema, note, 1, fields, 2);
    check_expect(maindat_merge(later.bytes, later.n, "LATER.DAT") && extra->count == 2 && extra_int(extra, 1, "weight", 1, &number) && number == EXT_NOTE_WEIGHT_LATER &&
                 extra_text(extra, 1, "words", words, (int)sizeof(words)) && strcmp(words, "Hello") == 0,
                 "extra tables: a later file's one field did not change that field alone");
    printf("extension: MAIN.DAT with the game's lists, texts and definitions is %u bytes: %d lists in %d rows, %d strings\n", g_main.n, lists_count(), lists_rows_expected(), texts_rows_expected());
    printf("extension: %d settings, %d templates and a mod's, %d places in men's clothing, a mod's own table of %d records\n", GS_COUNT, template_table()->count - 1,
           item_kinds(ITEM_GROUP_MENS_CLOTHING), extra ? extra->count : 0);
    free(mod.bytes); free(later.bytes);

    /* MAIN.DAT alone again: the defaults, FALL.EXE's groups, and no table of a mod's. */
    maindat_reset();
    maindat_merge(g_main.bytes, g_main.n, MAINDAT_NAME);
    maindat_apply();
    check_expect(DYE_KEEP_CHANCE == settings_default(GS_DYE_KEEP_CHANCE) && ARMOR_LEATHER_CHANCE == settings_default(GS_ARMOR_LEATHER_CHANCE) &&
                 item_kinds(ITEM_GROUP_MENS_CLOTHING) == mens && !maindat_extra("NOTE") && maindat_extra_count() == 0 &&
                 material_value(EXT_STEEL) != EXT_STEEL_VALUE && weapon_damage(weapons, 1) == 0 && item_loot_list(0)[0] != EXT_LOOT_CHANCE && body_shape(0) == shape &&
                 foe_def(0)->hp_bonus == rat_bonus && disease_def(1)->days == disease_days && strcmp(condition_name(0, 100), "Ruined") != 0,
                 "extension: MAIN.DAT alone did not put the settings, the groups and the tables back");
}

/*
 * A creature marker's rules (enemies.c), on markers made up: a fixed
 * one's kind and gender, the invalid kind, a fish out of water and in
 * it, a random one above and below the surface, and the hold's draws.
 */
static void check_enemy_rules(void)
{
    Marker mk;
    int female;
    int passive;
    int kind;
    int i;
    int low;

    mem_zero(&mk, sizeof(mk));
    mk.record = ENEMY_FIXED_MARKER;
    mk.y = -500.0f;
    /* A mage, garbage in the high byte, the file saying a woman, passive. */
    mk.id = 0x5a00u | 128u;
    mk.flags = 1;
    mk.action = 99;
    kind = enemy_at(&mk, ENEMY_DRY, &female, &passive);
    check_expect(kind == 128 && female && passive && enemy_archive(kind, female) == 485,
                 "a fixed marker's mage, a woman, passive, is not read so");
    mk.id = 99;
    check_expect(enemy_at(&mk, ENEMY_DRY, &female, &passive) == -1, "a fixed marker of kind 99 places one");
    mk.id = 39;
    check_expect(enemy_at(&mk, ENEMY_DRY, &female, &passive) == -1, "a horse, which has no pictures, is placed");
    /* A slaughterfish: none in a dry block, nor 30 above the water; one at the surface. */
    mk.id = ENEMY_SLAUGHTERFISH;
    mk.flags = 0;
    mk.action = 0;
    kind = enemy_at(&mk, ENEMY_DRY, &female, &passive);
    check_expect(kind == -1, "a slaughterfish is placed in a dry block");
    check_expect(enemy_at(&mk, 530, &female, &passive) == -1, "a slaughterfish is placed 30 above the water");
    check_expect(enemy_at(&mk, 500, &female, &passive) == ENEMY_SLAUGHTERFISH,
                 "a slaughterfish at the water's surface is not placed");
    /*
     * Random markers in a crypt, a level-1 player: a dry one draws from
     * the crypt's first six, one under the water from the underwater
     * table's first six.
     */
    enemy_set_seeder(0);
    enemy_dungeon(1234, DUN_TYPE_CRYPT, 1);
    mk.record = ENEMY_RANDOM_MARKER;
    low = 1;
    for (i = 1; i < 256; i++) {
        int dry;
        int wet;

        mk.flags = (df_u16)i;
        dry = enemy_at(&mk, ENEMY_DRY, &female, &passive);
        wet = enemy_at(&mk, 400, &female, &passive);
        low = low && (dry == 0 || dry == 15 || dry == 3)
            && (wet == ENEMY_SLAUGHTERFISH || wet == 15 || wet == ENEMY_DREUGH);
    }
    check_expect(low, "a level-1 crypt's random markers draw past the tables' first six");
    check_expect(enemy_has_idle(ENEMY_RAT) && !enemy_has_idle(3) && enemy_flies(3)
                 && enemy_spectral(ENEMY_GHOST) && !enemy_flies(ENEMY_GHOST)
                 && enemy_archive(146, 1) == 399 && enemy_archive(40, 0) == 295,
                 "the kinds' table is not EnemyBasics'");
}

/*
 * The hold's creatures (a human stronghold): 42 where its markers are,
 * each with its five walking views, standing ones when its kind has
 * them, standing on a floor (a flyer where its marker is), and drawn.
 */
static void check_hold_creatures(const World *world, const Dungeon *hold)
{
    int count[ENEMY_KINDS];
    int i;
    int ok_views;
    int ok_floor;
    int floats;
    int drawn;

    check_expect(hold->dungeon_type == DUN_TYPE_HUMAN_STRONGHOLD,
                 "the hold is not a human stronghold in MAPTABLE");
    for (i = 0; i < ENEMY_KINDS; i++) {
        count[i] = 0;
    }
    ok_views = 1;
    ok_floor = 1;
    floats = 0;
    drawn = 0;
    {
        /* FALL.EXE marks two kinds' pictures translucent, the Ghost's and the Wraith's (func_00078566.c 109): of the classic kinds those two and no other. */
        int seen = 0;

        for (i = 0; i < ENEMY_KINDS; i++) { if (enemy_translucent(i)) { seen++; } }
        check_expect(enemy_translucent(ENEMY_GHOST) && enemy_translucent(ENEMY_WRAITH) && seen == 2, "the see-through kinds are not the ghost and the wraith alone");
    }
    for (i = 0; i < world_entity_count(world); i++) {
        const Entity *e;
        Flat fl;
        int kind;
        int passive;
        int k;

        e = world_entity(world, i);
        kind = world_entity_kind(world, i, &passive);
        check_expect(world_entity_archive(world,i) == enemy_archive(kind,0) ||
                     world_entity_archive(world,i) == enemy_archive(kind,1),
                     "a creature exposes the exact selected male or female walking archive");
        if (kind < 0 || kind >= ENEMY_KINDS) {
            ok_views = 0;
            continue;
        }
        count[kind]++;
        for (k = 0; k < ENTITY_VIEWS; k++) {
            ok_views = ok_views && e->pose[ENTITY_WALK].slot[k] != 0xffff && world_image_cutout(world, e->pose[ENTITY_WALK].slot[k])
                && e->pose[ENTITY_WALK].w[k] > 0 && e->pose[ENTITY_WALK].h[k] > 0;
            ok_views = ok_views && (enemy_has_idle(kind) ? e->pose[ENTITY_IDLE].slot[k] != 0xffff : e->pose[ENTITY_IDLE].slot[0] == 0xffff);
        }
        ok_views = ok_views && e->live && !e->moving;
        /* See-through is the ghost's and the wraith's alone (enemy_translucent): no other creature of a place is built with the flag, and those two always are. */
        check_expect(((e->flags & ENT_TRANSLUCENT) != 0) == (enemy_translucent(kind) != 0), "a creature of the place is see-through and should not be, or the other way round");
        if (enemy_flies(kind) || enemy_spectral(kind)) {
            floats++;
        } else {
            /* A floor just under its feet. */
            float o[3];
            float d[3];
            float t;
            int m;
            int under;

            o[0] = e->x;
            o[1] = e->y + 4.0f;
            o[2] = e->z;
            d[0] = 0.0f;
            d[1] = -1.0f;
            d[2] = 0.0f;
            under = 0;
            for (m = 0; m < world_model_count(world) && !under; m++) {
                under = instance_ray(world_instance(world, m), o, d, 8.0f, &t);
            }
            ok_floor = ok_floor && under;
        }
        drawn += entity_flat(e, e->x + 200.0f, e->z, &fl) && fl.y > e->y;
    }
    printf("hold creatures: %d (rats %d, imps %d, bats %d, bears %d, orcs %d, skeletons %d, "
           "rogues %d, thieves %d, archers %d), %d flying, %d drawn\n",
           world_entity_count(world), count[0], count[1], count[3], count[4], count[7], count[15],
           count[136], count[138], count[141], floats, drawn);
    check_expect(world_entity_count(world) == 42, "the hold does not have its 42 creatures");
    /* The draws are seeded by the location: the same every load. */
    check_expect(count[0] == 14 && count[3] == 6 && count[141] == 6 && floats == 9,
                 "the hold's creatures are not its draws (14 rats, 6 bats, 6 archers, 9 flying)");
    check_expect(ok_views, "a creature lacks a view, or its standing pictures are not its kind's");
    check_expect(ok_floor, "a creature that walks does not stand on a floor");
    check_expect(drawn == world_entity_count(world), "a creature is not drawn on its feet");
}

static void check_view(const World *world)
{
    int i;
    int found_floor;
    int found_wall;
    float floor_y;
    float floor_x;
    float floor_z;
    float wall_x0, wall_y0, wall_z0;
    float wall_x1, wall_y1, wall_z1;
    int wall_axis;
    Camera cam;
    Basis basis;
    float vx, vy, vz, sx0, sy0, sx1, sy1, oow, ooz;
    float minx, miny, minz, maxx, maxy, maxz;

    found_floor = 0;
    found_wall = 0;
    floor_y = 0.0f;
    floor_x = 0.0f;
    floor_z = 0.0f;
    wall_axis = 0;
    wall_x0 = wall_y0 = wall_z0 = 0.0f;
    wall_x1 = wall_y1 = wall_z1 = 0.0f;

    for (i = 0; i < world_model_count(world) && (!found_floor || !found_wall); i++) {
        const Instance *in;
        int t;

        in = world_instance(world, i);
        for (t = 0; t < in->mesh->ntris && (!found_floor || !found_wall); t++) {
            const Tri *tri;
            float x[3], y[3], z[3];
            int k;
            float yspan, xspan, zspan;

            tri = &in->mesh->tris[t];
            for (k = 0; k < 3; k++) {
                instance_point(in, tri->x[k], tri->y[k], tri->z[k], &x[k], &y[k], &z[k]);
            }
            yspan = df_absf(y[0] - y[1]) + df_absf(y[1] - y[2]);
            xspan = df_absf(x[0] - x[1]) + df_absf(x[1] - x[2]);
            zspan = df_absf(z[0] - z[1]) + df_absf(z[1] - z[2]);
            if (!found_floor && yspan < 0.05f && xspan > 2.0f && zspan > 2.0f) {
                found_floor = 1;
                floor_y = y[0];
                floor_x = (x[0] + x[1] + x[2]) / 3.0f;
                floor_z = (z[0] + z[1] + z[2]) / 3.0f;
            }
            if (!found_wall && yspan > 2.0f && (xspan < 0.05f || zspan < 0.05f)) {
                int hi;
                int lo;

                hi = 0;
                lo = 0;
                for (k = 1; k < 3; k++) {
                    if (y[k] > y[hi]) {
                        hi = k;
                    }
                    if (y[k] < y[lo]) {
                        lo = k;
                    }
                }
                if (y[hi] - y[lo] > 2.0f) {
                    found_wall = 1;
                    wall_axis = (xspan < 0.05f) ? 0 : 2;
                    wall_x0 = x[lo];
                    wall_y0 = y[lo];
                    wall_z0 = z[lo];
                    wall_x1 = x[hi];
                    wall_y1 = y[hi];
                    wall_z1 = z[hi];
                }
            }
        }
    }
    check_expect(found_floor, "no constant-Y floor");
    check_expect(found_wall, "no upright wall");
    printf("floor y %.2f at %.1f %.1f\n", floor_y, floor_x, floor_z);
    printf("wall axis %s  low y %.2f  high y %.2f\n",
           wall_axis == 0 ? "X" : "Z", wall_y0, wall_y1);

    world_bounds(world, &minx, &miny, &minz, &maxx, &maxy, &maxz);
    printf("bounds %.1f..%.1f  %.1f..%.1f  %.1f..%.1f\n",
           minx, maxx, miny, maxy, minz, maxz);
    check_expect(maxy > miny, "vertical extent is empty");

    camera_set(&cam, floor_x, floor_y, floor_z - 20.0f, 0.0f, 0.0f);
    camera_basis(&cam, &basis);
    camera_view(&cam, &basis, floor_x, floor_y, floor_z + 30.0f, &vx, &vy, &vz);
    check_expect(camera_project(vx, vy, vz, &sx0, &sy0, &oow, &ooz), "level point is behind the camera");
    camera_view(&cam, &basis, floor_x, floor_y + 40.0f, floor_z + 30.0f, &vx, &vy, &vz);
    check_expect(camera_project(vx, vy, vz, &sx1, &sy1, &oow, &ooz), "raised point is behind the camera");
    check_expect(sy1 > sy0 + 5.0f, "higher world Y is not higher on screen");

    if (found_wall) {
        float cx, cy, cz;

        if (wall_axis == 0) {
            cx = wall_x0 - 30.0f;
            cy = (wall_y0 + wall_y1) * 0.5f;
            cz = (wall_z0 + wall_z1) * 0.5f;
            camera_set(&cam, cx, cy, cz, 1.5707963f, 0.0f);
        } else {
            cx = (wall_x0 + wall_x1) * 0.5f;
            cy = (wall_y0 + wall_y1) * 0.5f;
            cz = wall_z0 - 30.0f;
            camera_set(&cam, cx, cy, cz, 0.0f, 0.0f);
        }
        camera_basis(&cam, &basis);
        camera_view(&cam, &basis, wall_x0, wall_y0, wall_z0, &vx, &vy, &vz);
        check_expect(camera_project(vx, vy, vz, &sx0, &sy0, &oow, &ooz), "wall bottom is behind the camera");
        camera_view(&cam, &basis, wall_x1, wall_y1, wall_z1, &vx, &vy, &vz);
        check_expect(camera_project(vx, vy, vz, &sx1, &sy1, &oow, &ooz), "wall top is behind the camera");
        check_expect(sy1 > sy0 + 5.0f, "wall top is not above the wall bottom");
    }

    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    camera_basis(&cam, &basis);
    camera_view(&cam, &basis, 10.0f, 0.0f, 20.0f, &vx, &vy, &vz);
    check_expect(check_near(vx, 10.0f, 0.02f) && check_near(vy, 0.0f, 0.02f) && check_near(vz, 20.0f, 0.02f),
           "yaw 0 did not put +X on the right and +Z in front");
}

static const Flat *find_flat(const World *world, int file, int image)
{
    int i;

    for (i = 0; i < world_flat_count(world); i++) {
        const Flat *fl;

        fl = world_flat(world, i);
        if (fl && (int)fl->file == file && (int)fl->image == image) {
            return fl;
        }
    }
    return 0;
}

/* This ARENA2 tree. MAPDITEM.002 and the other empty region files are four bytes. */
#define LEVEL_COUNT 4232

static DunRef g_region61;
static int g_have_region61;
/* Daggerfall's castle, location 50027: the interior culling case. */
static DunRef g_castle;
static int g_have_castle;
/* Anthor's Web: a dungeon with water in its lower part. */
static DunRef g_wet;
static int g_have_wet;

static void check_levels(void)
{
    DunRef *rows;
    Dungeon from_list;
    Dungeon hold;
    int n;
    int i;
    int found;
    int blocks;

    g_have_region61 = 0;
    g_have_castle = 0;
    rows = (DunRef *)mem_alloc((df_u32)8192 * (df_u32)sizeof(DunRef));
    check_expect(rows != 0, "dungeon list allocation");
    if (!rows) {
        return;
    }
    n = dungeon_list(rows, 8192);
    printf("dungeons %d\n", n);
    check_expect(n == LEVEL_COUNT, "dungeon count");
    found = -1;
    for (i = 0; i < n && i < 8192; i++) {
        if (rows[i].region == 61) {
            g_region61 = rows[i];
            g_have_region61 = 1;
        }
        if (rows[i].region == 17 && df_eq(rows[i].name, "Privateer's Hold")) {
            found = i;
        }
        if (rows[i].location_id == 50027) {
            g_castle = rows[i];
            g_have_castle = 1;
        }
        if (df_eq(rows[i].name, "Anthor's Web")) {
            g_wet = rows[i];
            g_have_wet = 1;
        }
    }
    check_expect(found >= 0 && rows[found].nblocks == 5 && rows[found].location_id == 50050
           && rows[found].outdoor == 0,
           "Privateer's Hold is not region 17 record with 5 blocks");
    if (found < 0) {
        return;
    }
    check_expect(dungeon_load_at(rows[found].region, rows[found].index, &from_list),
           dungeon_error());
    check_expect(dungeon_load(&hold), dungeon_error());
    check_expect(from_list.nblocks == hold.nblocks && from_list.location_id == hold.location_id
           && from_list.climate == hold.climate,
           "listed hold does not match dungeon_load");
    blocks = from_list.nblocks;
    if (hold.nblocks < blocks) {
        blocks = hold.nblocks;
    }
    for (i = 0; i < blocks; i++) {
        check_expect(df_eq(from_list.block[i].name, hold.block[i].name)
               && from_list.block[i].x == hold.block[i].x
               && from_list.block[i].z == hold.block[i].z
               && from_list.block[i].start == hold.block[i].start,
               "hold block list mismatch");
    }
}

/*
 * texture_smooth on a 3 x 2 wall stretched to 4 x 2: black, white,
 * black across. Texel centres land at -0.125, 0.625, 1.375 and 2.125
 * source texels, wrapping, so the ends stay black and the middle two
 * are 5/8 white: nearest the grey entry. Rows do not stretch and are
 * repeated to fill the 4 x 4 square.
 */
static void check_smooth(void)
{
    df_u8 pr[256];
    df_u8 pg[256];
    df_u8 pb[256];
    df_u8 src[6];
    df_u8 pot[16];
    Image img;
    int i;
    int ok;

    for (i = 0; i < 256; i++) {
        pr[i] = 255;
        pg[i] = 0;
        pb[i] = (df_u8)i;
    }
    pr[1] = 0;   pg[1] = 0;   pb[1] = 0;
    pr[2] = 255; pg[2] = 255; pb[2] = 255;
    pr[3] = 128; pg[3] = 128; pb[3] = 128;
    src[0] = 1; src[1] = 2; src[2] = 1;
    src[3] = 1; src[4] = 2; src[5] = 1;
    img.width = 3;
    img.height = 2;
    img.pot_w = 4;
    img.pot_h = 4;
    img.span_w = 4;
    img.span_h = 2;
    img.xscale = 0;
    img.yscale = 0;
    img.index = src;
    img.pot = pot;
    for (i = 0; i < 16; i++) {
        pot[i] = 0;
    }
    texture_smooth(&img, pr, pg, pb);
    ok = 1;
    for (i = 0; i < 16; i++) {
        static const df_u8 want[4] = { 1, 3, 3, 1 };

        ok = ok && pot[i] == want[i & 3];
    }
    check_expect(ok && img.span_w == 4 && img.span_h == 2,
                 "texture_smooth did not blend a stretched wall");
}

/*
 * Model 457 has door-jamb faces 2 units wide. The old loader dropped a
 * real corner from three of them, by angle, and lost 12 square units
 * of each: 3281346 in all. Every corner kept, the faces' triangles add
 * up to the file's polygons, 3281382; and the 34 faces that stopped 2
 * short of a wall closed onto it (Slits, docs/culling.md), 2430 more:
 * 3283812.
 */
static void check_jambs(void)
{
    Bsa *bsa;
    const BsaRec *rec;
    Mesh *mesh;
    double area;
    int t;

    bsa = bsa_open("ARCH3D.BSA");
    rec = bsa ? bsa_find_id(bsa, 457) : 0;
    mesh = rec ? arch3d_load(bsa_read(bsa, rec), rec->size, 457) : 0;
    check_expect(mesh != 0, "model 457 did not load");
    if (!mesh) {
        return;
    }
    area = 0.0;
    for (t = 0; t < mesh->ntris; t++) {
        const Tri *q;
        double ax, ay, az, bx, by, bz, cx, cy, cz;

        q = &mesh->tris[t];
        ax = q->x[1] - q->x[0];
        ay = q->y[1] - q->y[0];
        az = q->z[1] - q->z[0];
        bx = q->x[2] - q->x[0];
        by = q->y[2] - q->y[0];
        bz = q->z[2] - q->z[0];
        cx = ay * bz - az * by;
        cy = az * bx - ax * bz;
        cz = ax * by - ay * bx;
        cx = cx * cx + cy * cy + cz * cz;
        /* x87, as arch3d does: hostcheck links no libm. */
        __asm__ __volatile__("fsqrt" : "=t"(cx) : "0"(cx));
        area += cx * 0.5;
    }
    printf("model 457 faces %d triangles %d area %.0f\n", mesh->nfaces, mesh->ntris, area);
    check_expect(mesh->nfaces == 498 && area > 3283810.0 && area < 3283814.0,
                 "model 457's door jambs are not whole, or its slits did not close");
}

/*
 * The hold's stair, model 61218 (the playtest's slit, 2026-11-27): its
 * treads and risers stopped 2 units short of its side walls at x -64 and
 * 64, a black slit full height on each side. Closed (docs/culling.md,
 * Slits), every one runs wall to wall.
 */
#define STAIR_MODEL 61218
#define STAIR_WALL 64.0f
#define STAIR_FACES 32

static void check_stair_slits(void)
{
    Bsa *bsa;
    const BsaRec *rec;
    Mesh *mesh;
    int closed;
    int treads;
    int whole;
    int f;

    bsa = bsa_open("ARCH3D.BSA");
    rec = bsa ? bsa_find_id(bsa, STAIR_MODEL) : 0;
    closed = arch3d_slit_faces();
    mesh = rec ? arch3d_load(bsa_read(bsa, rec), rec->size, STAIR_MODEL) : 0;
    closed = arch3d_slit_faces() - closed;
    check_expect(mesh != 0, "the hold's stair did not load");
    if (!mesh) {
        return;
    }
    treads = whole = 0;
    for (f = 0; f < mesh->nfaces; f++) {
        const Face *fc = &mesh->faces[f];
        float lo = 1.0e9f, hi = -1.0e9f;
        int t, k;

        /* A tread (facing up) or a riser (facing along z): square to the side walls. */
        if (df_absf(fc->nx) > 0.5f) {
            continue;
        }
        for (t = fc->first; t < fc->first + fc->ntris; t++) {
            for (k = 0; k < 3; k++) {
                lo = mesh->tris[t].x[k] < lo ? mesh->tris[t].x[k] : lo;
                hi = mesh->tris[t].x[k] > hi ? mesh->tris[t].x[k] : hi;
            }
        }
        treads++;
        whole += check_near(lo, -STAIR_WALL, 0.01f) && check_near(hi, STAIR_WALL, 0.01f);
    }
    printf("hold stair: %d faces closed, %d of %d treads and risers wall to wall\n", closed, whole, treads);
    check_expect(closed == STAIR_FACES && whole == STAIR_FACES,
                 "the hold's stair still stops short of its side walls");
}

/*
 * ARCH3D v2.5 counts a point reference in 4-byte steps. Read as an
 * index, model 41500's references ran past its 11 points into the rest
 * of the record. Its farthest point has to be its header radius, 246.
 */
static void check_v25(void)
{
    Bsa *bsa;
    const BsaRec *rec;
    const df_u8 *bytes;
    Mesh *mesh;
    double far2;
    double radius;
    int t;
    int k;

    bsa = bsa_open("ARCH3D.BSA");
    rec = bsa ? bsa_find_id(bsa, 41500) : 0;
    bytes = rec ? bsa_read(bsa, rec) : 0;
    mesh = bytes ? arch3d_load(bytes, rec->size, 41500) : 0;
    check_expect(mesh != 0, "model 41500 did not load");
    if (!mesh) {
        return;
    }
    far2 = 0.0;
    for (t = 0; t < mesh->ntris; t++) {
        for (k = 0; k < 3; k++) {
            double d;

            d = (double)mesh->tris[t].x[k] * mesh->tris[t].x[k]
                + (double)mesh->tris[t].y[k] * mesh->tris[t].y[k]
                + (double)mesh->tris[t].z[k] * mesh->tris[t].z[k];
            if (d > far2) {
                far2 = d;
            }
        }
    }
    radius = (double)df_ri32(bytes + 12) / 256.0;
    printf("model 41500 (v2.5) faces %d farthest^2 %.0f radius^2 %.0f\n",
           mesh->nfaces, far2, radius * radius);
    check_expect(mesh->nfaces == 8 && far2 <= radius * radius * 1.01 && far2 >= radius * radius * 0.98,
                 "v2.5 model 41500 does not reach its header radius");
    check_expect(arch3d_bad_refs() == 0, "an ARCH3D face referred past its point table");
}

/*
 * Flats that stand on the floor under them: their bottom (centre less
 * half the height) within a few units above it. Dungeon flats are placed
 * by their centre and town flats by their base; lifting a dungeon flat
 * as if by its base floated every one half its height up.
 */
static int flats_on_floor(const World *world, int *over_floor)
{
    Level lv;
    int i;
    int on;

    world_as_level(world, &lv);
    on = 0;
    *over_floor = 0;
    if (!collide_use(&lv.scene)) {
        return 0;
    }
    collide_set_shape(1.0f, 1.0f);
    for (i = 0; i < lv.scene.nsprites; i++) {
        const Flat *f;
        float bottom;
        float fy;

        f = &lv.scene.sprites[i];
        bottom = f->y - f->h * 0.5f;
        collide_gather(f->x - 1.0f, bottom - 400.0f, f->z - 1.0f, f->x + 1.0f, bottom + 2.0f, f->z + 1.0f);
        if (!collide_floor(f->x, f->z, bottom + 1.0f, bottom - 400.0f, &fy)) {
            continue;
        }
        (*over_floor)++;
        if (bottom - fy > -1.0f && bottom - fy < 8.0f) {
            on++;
        }
    }
    return on;
}

/*
 * SKY##.DAT and NITE: which file a climate draws, the frame by the
 * hour, and how the halves land on the circle (docs/daylight.md).
 */
static void put_u32(FILE *f, df_u32 v)
{
    fputc((int)(v & 255u), f);
    fputc((int)((v >> 8) & 255u), f);
    fputc((int)((v >> 16) & 255u), f);
    fputc((int)((v >> 24) & 255u), f);
}

/* 16-bit stereo at 11025 Hz, to listen to what a test mixed. */
static void write_wav(const char *path, const df_i16 *buf, int frames)
{
    FILE *f;
    int i;

    f = fopen(path, "wb");
    if (!f) {
        return;
    }
    fwrite("RIFF", 1, 4, f);
    put_u32(f, 36u + (df_u32)frames * 4u);
    fwrite("WAVEfmt ", 1, 8, f);
    put_u32(f, 16);
    put_u32(f, 1u | (2u << 16));
    put_u32(f, 11025);
    put_u32(f, 11025u * 4u);
    put_u32(f, 4u | (16u << 16));
    fwrite("data", 1, 4, f);
    put_u32(f, (df_u32)frames * 4u);
    for (i = 0; i < frames * 2; i++) {
        fputc(buf[i] & 255, f);
        fputc((buf[i] >> 8) & 255, f);
    }
    fclose(f);
}

/*
 * Run a place's sound for secs at 20 frames a second from cam, mixing
 * into out (frames of 11025 Hz), as draw_frame would. strokes: a
 * lightning stroke every this many frames, 0 for none.
 */
static int run_sound(const Level *level, const Camera *cam, float night, int strokes,
                     float secs, df_i16 *out, int cap)
{
    Weather w;
    int frames;
    int k;
    int n;

    frames = 0;
    n = df_iround(secs * 20.0f);
    for (k = 0; k < n; k++) {
        int per;

        weather_state(&w);
        ambience_frame(level, cam, &w, night, strokes > 0 && k % strokes == 1, 0.05f);
        per = 551 + (k % 20 == 0 ? 5 : 0);
        if (frames + per > cap) {
            break;
        }
        mix_clear(out + frames * 2, per);
        sound_mix(out + frames * 2, per);
        frames += per;
    }
    return frames;
}

static double rms_of(const df_i16 *buf, int frames)
{
    double e;
    int i;

    e = 0.0;
    for (i = 0; i < frames * 2; i++) {
        e += (double)buf[i] * buf[i];
    }
    if (frames <= 0) {
        return 0.0;
    }
    e /= frames * 2.0;
    {
        /* Newton's square root: the host build links no libm. */
        double r;
        int k;

        r = e > 1.0 ? e : 1.0;
        for (k = 0; k < 60; k++) {
            r = 0.5 * (r + e / r);
        }
        return r;
    }
}

/* DAGGER.SND and MIDI.BSA as the game reads them (docs/sound.md). */
static void check_sound_files(void)
{
    const SoundClip *rain;
    int i;
    int ok;
    int most_events;
    int most_notes;
    int stolen_any;
    static df_u32 words[(MUSIC_EVENTS + MUSIC_EVENTS / 8 + 64) * 3];

    printf("sound clips %d\n", sndfile_count());
    check_expect(sndfile_count() == 459, "DAGGER.SND does not have 459 records");
    rain = sndfile_clip(SND_RAIN);
    check_expect(rain && rain->frames == 31346 && rain->rate == 11025 && rain->data[0] == -3,
                 "the rain clip (389) is not 31346 signed samples at 11025 Hz");
    check_expect(sndfile_clip(SND_RAIN) == rain, "a clip loaded twice");
    check_expect(sndfile_by_id(385) == SND_RAIN && sndfile_clip(5) == 0,
                 "record id 385 is not position 389, or the empty record at 5 gave a clip");
    printf("songs %d\n", hmi_count());
    check_expect(hmi_count() == 131, "MIDI.BSA does not have 131 songs");
    /* The sneaking songs of a trespass: the seven of the General MIDI list are songs of MIDI.BSA, and the pick wraps. */
    {
        int k, ok = 1;
        Song sneak;

        for (k = 0; k < 8; k++) { ok &= hmi_load(sounds_sneak((unsigned)k), 0, &sneak) != 0; }
        check_expect(ok && df_eq(sounds_sneak(7), sounds_sneak(0)) && !df_eq(sounds_sneak(0), sounds_sneak(1)), "sounds: a sneaking song is not in MIDI.BSA, or the pick does not wrap");
    }
    /*
     * The songs FALL.EXE picks by the place (sound-and-music.md 2.3, 2.4): a temple's by its god, the knightly orders' halls, the nine dungeons with a song of their own, a palace
     * block's; and a dungeon's fifteen noises. The names are the General MIDI ones or the FM ones by the device; each is a song of MIDI.BSA.
     */
    {
        static const struct { int faction; const char *gm, *fm; } temple[] = {
            { 82, "GGOOD.HMI", "FGOOD.HMI" }, { 21, "GGOOD.HMI", "FGOOD.HMI" }, { 88, "GGOOD.HMI", "FGOOD.HMI" }, { 98, "GGOOD.HMI", "FGOOD.HMI" },
            { 84, "GBAD.HMI", "FBAD.HMI" }, { 27, "GBAD.HMI", "FBAD.HMI" }, { 106, "GBAD.HMI", "FBAD.HMI" },
            { 92, "GNEUT.HMI", "FNEUT.HMI" }, { 36, "GNEUT.HMI", "FNEUT.HMI" }, { 35, "GNEUT.HMI", "FNEUT.HMI" },
            /* A knightly order's hall (the Knights of the Flame), and a faction in neither list (the Fighters Guild): 17. */
            { 410, "17.HMI", "17FM.HMI" }, { 41, "17.HMI", "17FM.HMI" }
        };
        static const struct { int outside; const char *gm, *fm; } own[] = {
            { 50002, "D1.HMI", "D1FM.HMI" }, { 50024, "D6.HMI", "D6FM.HMI" }, { 50026, "D7.HMI", "D7FM.HMI" }, { 50028, "D9.HMI", "D9FM.HMI" }, { 50032, "D10.HMI", "D10FM.HMI" }
        };
        Soundscape sc;
        Song song;
        int k, fm = music_kind() == MUSIC_FM, good = 1;

        for (k = 0; k < (int)(sizeof(temple)/sizeof(temple[0])); k++) {
            sounds_house(&sc, 14, temple[k].faction, 1);
            good &= df_eq(sc.song(&sc, 0, 0), fm ? temple[k].fm : temple[k].gm) && hmi_load(temple[k].gm, 0, &song) && hmi_load(temple[k].fm, 0, &song);
        }
        check_expect(good, "sounds: a temple's song is not its god's, or a knightly order's hall does not play 17");
        good = 1;
        for (k = 0; k < (int)(sizeof(own)/sizeof(own[0])); k++) {
            sounds_dungeon(&sc, 7, own[k].outside);
            good &= df_eq(sc.song(&sc, 0, 0), fm ? own[k].fm : own[k].gm) && df_eq(sc.song(&sc, 4, 1), sc.song(&sc, 0, 0)) && hmi_load(own[k].gm, 0, &song) && hmi_load(own[k].fm, 0, &song);
        }
        check_expect(good, "sounds: a dungeon with a song of its own does not play it");
        /* Privateer's Hold lies under 50049: no song of its own, one of the dungeons' list, and the fifteen noises. */
        sounds_dungeon(&sc, 7, 50049);
        check_expect(sc.song(&sc, 0, 0) && hmi_load(sc.song(&sc, 0, 0), 0, &song) && !df_eq(sc.song(&sc, 0, 0), fm ? "D7FM.HMI" : "D7.HMI"), "sounds: an ordinary dungeon has no song, or a special dungeon's");
        check_expect(sc.naround == 15 && sc.detail == 0, "sounds: a dungeon does not have FALL.EXE's fifteen noises");
        check_expect(df_eq(sounds_palace(), fm ? "FPALAC.HMI" : "GPALAC.HMI") && hmi_load("GPALAC.HMI", 0, &song) && hmi_load("FPALAC.HMI", 0, &song), "sounds: the palace block's song is not gpalac");
    }
    ok = 1;
    most_events = 0;
    most_notes = 0;
    stolen_any = 0;
    for (i = 0; i < hmi_count(); i++) {
        Song song;
        int n;
        int stolen;
        int peak;

        mem_zero(&song, sizeof(song));
        if (!hmi_load(hmi_name(i), 0, &song) || song.division != 480 || song.length == 0) {
            printf("song %s did not read\n", hmi_name(i));
            ok = 0;
            continue;
        }
        n = music_render(&song, words, (int)(sizeof(words) / 4), MUSIC_VOICES_MAX, 100, &stolen, &peak);
        if (n == 0) {
            ok = 0;
        }
        /* No song waits long after its music before it loops (SUNNYDAY's stray tail). */
        {
            df_u32 note;
            int k;

            note = 0;
            for (k = 0; k < song.count; k++) {
                if ((song.events[k].msg & 0xf0u) == 0x80u && song.events[k].tick > note) {
                    note = song.events[k].tick;
                }
            }
            if (song.length > note + 960u) {
                printf("song %s ends %u ticks after its last note\n", hmi_name(i),
                       (unsigned int)(song.length - note));
                ok = 0;
            }
            if (df_eq(hmi_name(i), "SUNNYDAY.HMI")) {
                printf("song SUNNYDAY.HMI %.1f s\n", (double)song.length / 120.0);
                check_expect(song.length / 120u >= 55u && song.length / 120u <= 58u,
                             "SUNNYDAY.HMI is not about 57 seconds");
            }
        }
        most_events = song.count > most_events ? song.count : most_events;
        most_notes = peak > most_notes ? peak : most_notes;
        stolen_any += stolen;
        if (df_eq(hmi_name(i), "D1.HMI")) {
            printf("song D1.HMI %d events, %.1f s, %d notes at most\n", song.count,
                   (double)song.length / 120.0, peak);
            check_expect(song.length / 120u >= 222u && song.length / 120u <= 226u,
                         "D1.HMI is not about 224 seconds");
        }
    }
    printf("songs: most events %d, most notes at once %d, cut by 32 voices %d\n",
           most_events, most_notes, stolen_any);
    check_expect(ok, "a song of MIDI.BSA did not read or render");
    check_expect(most_notes <= 32 && stolen_any == 0 && most_events < MUSIC_EVENTS,
                 "a Daggerfall song needs more than 32 voices or MUSIC_EVENTS");
    {
        Song fm;

        mem_zero(&fm, sizeof(fm));
        check_expect(hmi_load("D1FM.HMI", 1, &fm) && fm.count > 0, "the FM tracks of D1FM.HMI did not read");
    }
}

/* The hold: torches loop their fire, the dungeon's noises come now and then. */
static void check_sound_hold(const World *world)
{
    static df_i16 buf[11025 * 6 * 2];
    const Soundscape *sc;
    const Emitter *torch;
    Level hl;
    Camera cam;
    int heard;
    int loops;
    int frames;
    int k;
    const char *name;

    world_as_level(world, &hl);
    sc = world_soundscape(world);
    printf("hold emitters %d\n", world_emitter_count(world));
    check_expect(world_emitter_count(world) > 10 && hl.scene.nemitters == world_emitter_count(world)
                 && hl.sound == sc, "the hold's torches make no sound");
    /* FALL.EXE's fifteen (ambient_dungeon_sounds): Daggerfall Unity's list had fourteen. */
    check_expect(sc && sc->kind == SCAPE_DUNGEON && sc->naround == 15 && !sc->rain,
                 "the hold's soundscape is not the dungeon's fifteen noises");
    name = sc ? sc->song(sc, -1, 0) : 0;
    {
        Song song;

        mem_zero(&song, sizeof(song));
        check_expect(name && loader_call("song", name, 0, 0, &song), "the hold's song does not load");
    }
    torch = world_emitter_at(world, 0);
    for (k = 0; k < world_emitter_count(world); k++) {
        if (world_emitter_at(world, k)->every == 0.0f) {
            torch = world_emitter_at(world, k);
            break;
        }
    }
    camera_set(&cam, torch->x + 60.0f, torch->y, torch->z, 0.0f, 0.0f);
    sound_set_mix_rate(11025);
    sound_set_on(1);
    music_stop();
    frames = run_sound(&hl, &cam, 0.0f, 0, 5.0f, buf, 11025 * 6);
    ambience_stats(&heard, &loops);
    printf("hold sound: song %s, %d heard, %d loops, %d voices, rms %.0f\n",
           music_name(), heard, loops, sound_busy(), rms_of(buf, frames));
    check_expect(loops >= 1 && rms_of(buf, frames) > 50.0, "beside a torch the fire is silent");
    check_expect(df_eq(music_name(), name), "the hold's song did not start");
    {
        const Emitter *list;
        int playing;

        playing = 0;
        for (k = 0; k < ambience_emitters(&list); k++) {
            playing += ambience_emitter_playing(k);
        }
        check_expect(ambience_emitters(&list) == world_emitter_count(world) && list == hl.scene.emitters
                     && playing == loops && torch->label && df_eq(torch->label, "fire"),
                     "sndlist and sndview do not see the hold's emitters, or the playing torch");
    }
    write_wav("build/snd0.wav", buf, frames);
    camera_set(&cam, torch->x + 5000.0f, torch->y, torch->z, 0.0f, 0.0f);
    run_sound(&hl, &cam, 0.0f, 0, 0.5f, buf, 11025 * 6);
    ambience_stats(&heard, &loops);
    check_expect(loops == 0, "a torch out of reach still holds a voice");
    sound_stop_all();
    music_stop();
}

/* A farm: songs for every weather, the rain and thunder of a storm. */
/* How many of world's usables are of kind and, when what >= 0, lead there. */
static int count_use(const World *world, int kind, int what)
{
    int n;
    int i;

    n = 0;
    for (i = 0; i < world_usable_count(world); i++) {
        const Usable *u;

        u = world_usable(world, i);
        if (u->kind == kind && (what < 0 || u->what == what)) {
            n++;
        }
    }
    return n;
}

/*
 * Stand d units in front of usable i, facing it, and use what the eye
 * meets. The index used, or -1.
 */
static int use_from_front(const Level *level, const World *world, int i, float d)
{
    const Usable *u;
    Camera cam;
    UseHit hit;
    float x, y, z;
    float nx, nz;

    u = world_usable(world, i);
    if (u->model >= 0) {
        Bound b;
        const Instance *in;

        in = world_instance(world, u->model);
        if (!instance_world_box(in, &b)) {
            return -1;
        }
        x = b.cx;
        y = b.cy;
        z = b.cz;
        /* A door model is thin along its own Z or X: face it across the thin side. */
        if (b.ex < b.ez) {
            nx = 1.0f;
            nz = 0.0f;
        } else {
            nx = 0.0f;
            nz = 1.0f;
        }
    } else {
        x = u->cx;
        y = u->cy;
        z = u->cz;
        nx = u->nx;
        nz = u->nz;
    }
    camera_set(&cam, x + nx * d, y, z + nz * d, df_atan2(-nx, -nz), 0.0f);
    if (!interact_aim(&level->scene, &cam, &hit)) {
        camera_set(&cam, x - nx * d, y, z - nz * d, df_atan2(nx, nz), 0.0f);
        if (!interact_aim(&level->scene, &cam, &hit)) {
            return -1;
        }
    }
    interact_use(&level->scene, hit.usable);
    return hit.usable;
}

/*
 * The hold's doors and its lever: what moves, what is locked, the way
 * out, and a door that swings a quarter turn when used.
 */
static void check_doors_hold(const World *world)
{
    Level level;
    int doors, actions, locked, exits;
    int door;
    int lever;
    int i;

    world_as_level(world, &level);
    {
        const ModelAct *raw;
        int block;
        raw = world_model_action(world,0,&block);
        check_expect(raw && block >= 0 && block < 5 &&
                     !world_model_action(world,-1,0) && !world_model_action(world,world_model_count(world),0),
                     "the place exposes original action metadata with bounded model/block lookup");
    }
    doors = count_use(world, USE_MOVER, -1);
    actions = 0;
    locked = 0;
    for (i = 0; i < world_mover_count(world); i++) {
        const Mover *m;

        m = world_mover(world, i);
        actions += !m->door;
        locked += m->lock > 0;
    }
    exits = count_use(world, USE_PASSAGE, DOOR_EXIT);
    printf("hold doors: %d to use, %d movers (%d not doors, %d locked), %d ways out\n",
           doors, world_mover_count(world), actions, locked, exits);
    check_expect(world_place(world) == PLACE_DUNGEON, "the hold is not a dungeon");
    check_expect(exits >= 1, "the hold has no way out");
    /* A door that is not locked, used from in front: it swings a quarter turn. */
    door = -1;
    lever = -1;
    for (i = 0; i < world_usable_count(world); i++) {
        const Usable *u;
        const Mover *m;

        u = world_usable(world, i);
        if (u->kind != USE_MOVER) {
            continue;
        }
        m = world_mover(world, u->mover);
        if (m->door && !m->lock && door < 0) {
            door = i;
        }
        if (!m->door && m->next >= 0 && lever < 0) {
            lever = i;
        }
    }
    check_expect(door >= 0, "the hold has no unlocked door to use");
    if (door >= 0) {
        const Usable *u;
        const Mover *m;
        float m0[9];
        int used;
        int k;

        u = world_usable(world, door);
        m = world_mover(world, u->mover);
        for (k = 0; k < 9; k++) {
            m0[k] = m->inst->m[k];
        }
        used = use_from_front(&level, world, door, 64.0f);
        check_expect(used == door, "a door in front of the eye was not the one used");
        mover_step(&level.scene, 0.75f);
        check_expect(m->state == MOVER_FORWARD && m->t > 0.4f && m->t < 0.6f,
                     "a used door is not half open after 0.75 s");
        mover_step(&level.scene, 1.0f);
        /* A quarter turn back about its up: its local X now points where its local Z did. */
        printf("hold door %d: state %d, x axis %.2f %.2f %.2f was %.2f %.2f %.2f\n", door,
               m->state, m->inst->m[0], m->inst->m[3], m->inst->m[6], m0[0], m0[3], m0[6]);
        check_expect(m->state == MOVER_END
                     && check_near(m->inst->m[0], m0[2], 0.01f)
                     && check_near(m->inst->m[6], m0[8], 0.01f),
                     "a used door did not swing a quarter turn");
        interact_use(&level.scene, door);
        mover_step(&level.scene, 2.0f);
        check_expect(m->state == MOVER_START && check_near(m->inst->m[0], m0[0], 0.001f),
                     "a door used again did not shut");
    }
    /* The lever: it starts the chain after it, which moves together. */
    check_expect(lever >= 0, "the hold has no chained action");
    if (lever >= 0) {
        const Usable *u;
        const Mover *m;
        const Mover *n;

        u = world_usable(world, lever);
        m = world_mover(world, u->mover);
        n = world_mover(world, m->next);
        interact_use(&level.scene, lever);
        printf("hold action %d: next %d moving %d, %.2f s, turn %.2f %.2f %.2f\n", lever,
               m->next, n->state == MOVER_FORWARD, n->secs, n->rx, n->ry, n->rz);
        check_expect(n->state == MOVER_FORWARD, "a used action did not start the next in its chain");
        check_expect(!interact_use(&level.scene, lever), "a chain started again while it moved");
        mover_step(&level.scene, 10.0f);
        check_expect(n->state == MOVER_END, "a chained action did not finish");
        /* And back, so the tests after see the hold as it was built. */
        interact_use(&level.scene, lever);
        mover_step(&level.scene, 10.0f);
        check_expect(n->state == MOVER_START, "a chained action used again did not go back");
    }
    /* The way out: a face of the exit model, a door's size, upright, and used from in front. */
    i = world_passage(world, DOOR_EXIT, 0.0f, 0.0f, 0.0f);
    if (i >= 0) {
        const Usable *u;

        u = world_usable(world, i);
        printf("hold exit: at %.0f %.0f %.0f facing %.2f %.2f, %.0f by %.0f\n",
               u->cx, u->cy, u->cz, u->nx, u->nz, u->hw * 2.0f, u->hh * 2.0f);
        check_expect(u->hw * 2.0f > 40.0f && u->hw * 2.0f < 200.0f
                     && u->hh * 2.0f > 60.0f && u->hh * 2.0f < 200.0f,
                     "the hold's way out is not a door's size");
        check_expect(use_from_front(&level, world, i, 48.0f) == i,
                     "the hold's way out was not used from in front of it");
    }
}

/*
 * Stand where a passage lets one out (doors_landing, d out, at eye
 * height), turn round and use what the eye meets. Its index, or -1.
 */
static int turn_and_use(const World *world, const Usable *u, float d)
{
    Level level;
    Camera cam;
    UseHit hit;
    float x, y, z, yaw;

    world_as_level(world, &level);
    doors_landing(u, d, 68.4f, &x, &y, &z, &yaw);
    camera_set(&cam, x, y, z, yaw + DF_TAU * 0.5f, 0.0f);
    if (!interact_aim(&level.scene, &cam, &hit)) {
        return -1;
    }
    return hit.usable;
}

/*
 * A town's doors: its buildings' doors lead in, and the inside of the
 * first, loaded where the building stands, has a way out by that door.
 */
static void check_doors_town(const World *town, const Dungeon *ext)
{
    const Usable *in_door;
    World *inside;
    int enter;
    int people;
    int leave;
    int k;
    float ix, iy, iz;

    enter = count_use(town, USE_PASSAGE, DOOR_ENTER);
    people = count_use(town, USE_TALK, -1);
    printf("farm doors: %d into buildings, %d people, %d ways down\n",
           enter, people, count_use(town, USE_PASSAGE, DOOR_DUNGEON));
    check_expect(world_place(town) == PLACE_TOWN && enter >= 1, "a farm has no door into a building");
    k = world_passage(town, DOOR_ENTER, 0.0f, 0.0f, 0.0f);
    if (k < 0) {
        return;
    }
    in_door = world_usable(town, k);
    ix = in_door->cx;
    iy = in_door->cy;
    iz = in_door->cz;
    printf("farm door %d: building %d of block %d, at %.0f %.0f %.0f facing %.2f %.2f, %.0f by %.0f\n",
           k, in_door->tag & 0xff, in_door->tag >> 8, ix, iy, iz, in_door->nx, in_door->nz,
           in_door->hw * 2.0f, in_door->hh * 2.0f);
    check_expect(in_door->hw * 2.0f > 20.0f && in_door->hw * 2.0f < 200.0f
                 && in_door->hh * 2.0f > 40.0f && in_door->hh * 2.0f < 200.0f,
                 "a farm's door is not a door's size");
    inside = world_load_inside(ext, in_door->tag >> 8, in_door->tag & 0xff);
    if (!inside) {
        fprintf(stderr, "fail: %s\n", world_error());
    }
    check_expect(inside != 0, "a farm building's inside did not load");
    if (!inside) {
        return;
    }
    leave = world_passage(inside, DOOR_LEAVE, ix, iy, iz);
    {
        int fac;
        int bld;
        float sx, sy, sz, syaw, spitch;

        bld = world_building(inside, &fac);
        world_start(inside, &sx, &sy, &sz, &syaw, &spitch);
        printf("farm inside: building type %d faction %d, %d models, %d to use (%d doors, %d out), "
               "start %.0f %.0f %.0f, song %s\n",
               bld, fac, world_model_count(inside), world_usable_count(inside),
               count_use(inside, USE_MOVER, -1), count_use(inside, USE_PASSAGE, DOOR_LEAVE),
               sx, sy, sz, world_soundscape(inside)->song(world_soundscape(inside), 0, 0));
    }
    check_expect(world_place(inside) == PLACE_INSIDE && !world_outdoor(inside) && !world_sky(inside),
                 "a building's inside is under the sky");
    {
        Level il;
        int lit;
        int through;

        /*
         * A house's lamps light their own storey, not the ones above and
         * below through the floors. Each reaches its own radius now (its
         * flat's light, docs/lighting.md), short of the next floor: no
         * more with the walls let through than without, and still some.
         */
        world_as_level(inside, &il);
        light_set_shadow(0);
        through = light_build(&il.scene);
        light_set_shadow(1);
        lit = light_build(&il.scene);
        printf("farm inside: %d lights, %d decals, %d through floors and walls\n",
               il.scene.nlights, lit, through);
        check_expect(lit > 0 && lit <= through, "a house's lamps still light through its floors, or light nothing");
    }
    check_expect(leave >= 0, "a building's inside has no way out");
    if (leave >= 0) {
        const Usable *out;
        float dx, dz;

        out = world_usable(inside, leave);
        dx = out->cx - ix;
        dz = out->cz - iz;
        printf("farm way out: at %.0f %.0f %.0f facing %.2f %.2f, %.0f from the street's door\n",
               out->cx, out->cy, out->cz, out->nx, out->nz, df_sqrt(dx * dx + dz * dz));
        /* The same door seen from the other side: close by, facing the other way. */
        check_expect(dx * dx + dz * dz < 64.0f * 64.0f, "a building's way out is not by its door");
        check_expect(out->nx * in_door->nx + out->nz * in_door->nz < -0.7f,
                     "a building's way out does not face in");
        /* Landed in by it as LEVELFALL lands, turned round, the eye meets it. */
        check_expect(turn_and_use(inside, out, 32.0f) == leave,
                     "turned round on coming in, the way out is not what is used");
    }
    check_expect(turn_and_use(town, in_door, 48.0f) == k,
                 "turned round on coming out, the street's door is not what is used");
}

/* 1 when world loaded pictures of TEXTURE.file. */
static int uses_file(const World *world, int file)
{
    int k;

    for (k = 0; k < world_texture_file_count(world); k++) {
        if (world_texture_file(world, k) == file) {
            return 1;
        }
    }
    return 0;
}

/*
 * A building's inside lit by each lamp's own light (docs/lighting.md, A
 * building's inside): the Knights of the Dragon's hall in Daggerfall
 * (region 17, place 1231, block 46, record 15).
 * - Its turquoise lamp (TEXTURE.210 record 8) has no light in its file
 *   (dark in FALL.EXE), takes the default, and casts blue-green, its pool
 *   tinted so, at full strength: the default is the city's typical lamp,
 *   which is drawn at full (LAMP_INTENSITY_SHOWN in world.c).
 * - Its brazier and its torch (records 0 and 17) cast warm.
 * - Its chandelier (record 9) reaches the radius its file gives, 128.
 */
#define KNIGHTS_REGION 17
#define KNIGHTS_PLACE 1231
#define KNIGHTS_BLOCK 46
#define KNIGHTS_RECORD 15
#define KNIGHTS_LAMP_FILE 210
#define KNIGHTS_TURQUOISE 8
#define KNIGHTS_CHANDELIER 9
#define KNIGHTS_BRAZIER 0
#define KNIGHTS_TORCH 17
#define KNIGHTS_CHANDELIER_RADIUS 128.0f
/* A lamp's light stands a quarter of its height above its middle; any within this is its own. */
#define KNIGHTS_LAMP_NEAR 48.0f
/*
 * A colour is blue-green when its blue and green are each this many times
 * its red, and warm when its blue is under this share of its red (the
 * dungeon torch's 1.0, 0.8, 0.55 is 0.55): pools that read as such on
 * Daggerfall's warm walls (LAMP_SATURATION in world.c).
 */
#define TEAL_LEAD 1.8f
#define WARM_BLUE 0.65f
/* A channel at full: a pool drawn at full strength has its colour's brightest channel there. */
#define CHANNEL_FULL 255u

static int nearest_light(const Level *lv, const Flat *fl)
{
    int k;
    int best;
    float best_d2;

    best = -1;
    best_d2 = KNIGHTS_LAMP_NEAR * KNIGHTS_LAMP_NEAR;
    for (k = 0; k < lv->scene.nlights; k++) {
        const Light *li = &lv->scene.lights[k];
        float dx = li->x - fl->x, dy = li->y - fl->y, dz = li->z - fl->z;
        float d2 = dx * dx + dy * dy + dz * dz;

        if (d2 < best_d2) {
            best_d2 = d2;
            best = k;
        }
    }
    return best;
}

/*
 * The playtest's slope (2026-11-27): in the hold's cave passage, mesh
 * 67027's face rises from x 1216, y 512 to x 1024, y 1024 between z -192
 * and -64, 69 degrees from level. FALL.EXE walks up it (docs/collision.md,
 * Slopes); a body from its foot walking -x goes well up it.
 */
#define HOLD_SLOPE_X 1240.0f
#define HOLD_SLOPE_FLOOR 512.0f
#define HOLD_SLOPE_Z (-128.0f)
#define HOLD_SLOPE_PACE 4.0f
#define HOLD_SLOPE_FRAMES 60
#define HOLD_SLOPE_DT (1.0f / 30.0f)
#define HOLD_SLOPE_CLIMB 100.0f
/*
 * The hold's 42 creatures, every picture read: 7.6 MB, their squares
 * alone. It was 10.7 when each sheet kept its later frames and its first
 * frame's own square, and each picture its raw pixels (texture_sheet,
 * texture_drop_raw; docs/memory.md, What a place gives back).
 */
#define HOLD_MB 1048576u
#define HOLD_CREATURES_MB 9u

static void check_hold_slope(World *world)
{
    Level lv;
    Body body;
    int f;

    world_as_level(world, &lv);
    body_init(&body, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&body, HOLD_SLOPE_X, HOLD_SLOPE_FLOOR, HOLD_SLOPE_Z);
    for (f = 0; f < HOLD_SLOPE_FRAMES; f++) {
        body_step(&body, &lv.scene, -HOLD_SLOPE_PACE, 0.0f, HOLD_SLOPE_DT);
    }
    printf("hold slope: walked from y %.0f to %.0f, x %.0f\n", (double)HOLD_SLOPE_FLOOR, (double)body.feet[1],
           (double)body.feet[0]);
    check_expect(body.feet[1] > HOLD_SLOPE_FLOOR + HOLD_SLOPE_CLIMB,
                 "a body could not walk up the hold's 69-degree cave slope");
}

static void check_lamp_colours(void)
{
    Dungeon town;
    World *w;
    Level lv;
    int teal, warm, chandelier;
    int warm_ok;
    df_u32 warm_rgb[2];
    int i;

    w = exterior_load_at(KNIGHTS_REGION, KNIGHTS_PLACE, &town)
        ? world_load_inside(&town, KNIGHTS_BLOCK, KNIGHTS_RECORD) : 0;
    check_expect(w != 0, "the Knights of the Dragon's hall did not load");
    if (!w) {
        return;
    }
    world_as_level(w, &lv);
    teal = -1;
    chandelier = -1;
    warm = 0;
    warm_ok = 1;
    for (i = 0; i < lv.scene.nsprites; i++) {
        const Flat *fl = &lv.scene.sprites[i];
        int k;

        if (fl->file != KNIGHTS_LAMP_FILE) {
            continue;
        }
        k = nearest_light(&lv, fl);
        if (fl->image == KNIGHTS_TURQUOISE) {
            teal = k;
        } else if (fl->image == KNIGHTS_CHANDELIER) {
            chandelier = k;
        } else if (fl->image == KNIGHTS_BRAZIER || fl->image == KNIGHTS_TORCH) {
            df_u32 c = k >= 0 ? lv.scene.lights[k].rgb : 0;

            if (warm < 2) {
                warm_rgb[warm] = c;
            }
            warm++;
            warm_ok = warm_ok && k >= 0 && (float)(c & 255u) < WARM_BLUE * (float)((c >> 16) & 255u);
        }
    }
    check_expect(teal >= 0, "the turquoise lamp, with no light in its file, gave none");
    check_expect(warm == 2 && warm_ok, "the brazier's and the torch's lights are not warm orange");
    check_expect(chandelier >= 0
                 && check_near(lv.scene.lights[chandelier].radius * (float)LIGHT_RANGE_DEFAULT, KNIGHTS_CHANDELIER_RADIUS, 1.0f),
                 "the chandelier does not reach the radius its file gives");
    if (teal >= 0) {
        df_u32 c = lv.scene.lights[teal].rgb;
        const Decal *d;
        int n;

        check_expect((float)(c & 255u) >= TEAL_LEAD * (float)((c >> 16) & 255u)
                     && (float)((c >> 8) & 255u) >= TEAL_LEAD * (float)((c >> 16) & 255u),
                     "the turquoise lamp's light is not blue-green");
        check_expect((c & 255u) == CHANNEL_FULL || ((c >> 8) & 255u) == CHANNEL_FULL,
                     "the turquoise lamp, at the typical lamp's intensity, is not drawn at full strength");
        light_build(&lv.scene);
        n = light_decals(teal, &d);
        check_expect(n > 0 && light_tint(teal) == c, "the turquoise lamp's pool was not cut, or not tinted its colour");
        printf("knights' hall: %d lights; the turquoise lamp's %06x, %d decals; brazier and torch %06x %06x; the chandelier reaches %.0f\n",
               lv.scene.nlights, (unsigned)c, n, (unsigned)(warm > 0 ? warm_rgb[0] : 0), (unsigned)(warm > 1 ? warm_rgb[1] : 0),
               (double)(lv.scene.lights[chandelier >= 0 ? chandelier : teal].radius * (float)LIGHT_RANGE_DEFAULT));
        light_build(0);
    }
}

/*
 * The glass index (docs/daylight.md, Windows): by day the level palette's
 * glass entry is the glass's colour, so only a window's glass may keep
 * index MIP_GLASS; an opaque picture with none has its 255s turned to the
 * same black at index 0 (texture_no_glass). stray: opaque pictures with no
 * glass that keep it; glassy: window pictures that have it.
 */
static void glass_index_count(const Level *lv, int *stray, int *glassy)
{
    int i;

    *stray = 0;
    *glassy = 0;
    for (i = 0; i < lv->nimages; i++) {
        const Image *img = lv->images[i];
        df_u32 n;
        df_u32 k;
        int has;

        if (!img || !img->pot || (lv->cutout && lv->cutout[i])) {
            continue;
        }
        n = (df_u32)img->pot_w * (df_u32)img->pot_h;
        has = 0;
        for (k = 0; k < n && !has; k++) {
            has = img->pot[k] == MIP_GLASS;
        }
        if (lv->glass && lv->glass[i]) {
            *glassy += has;
        } else {
            *stray += has;
        }
    }
}

/*
 * The seasons: the farm (woodland family) in summer is drawn on ground
 * 302 and the manor set 338; in winter on 303 and 339, their snowy sets,
 * and its window still marked. Back to summer after.
 */
static void check_seasons(const Dungeon *ext)
{
    World *w;
    int s;

    for (s = 0; s < 2; s++) {
        clock_set_season(s ? CLOCK_WINTER : CLOCK_SUMMER);
        w = world_load_dungeon(ext);
        check_expect(w != 0, "the farm did not load in a season");
        if (!w) {
            continue;
        }
        printf("farm in %s: ground %d, manor set %d, %d windows\n", clock_season_name(world_season(w)),
               uses_file(w, 303) ? 303 : (uses_file(w, 302) ? 302 : -1),
               uses_file(w, 339) ? 339 : (uses_file(w, 338) ? 338 : -1), world_glass_count(w));
        check_expect(world_season(w) == (s ? CLOCK_WINTER : CLOCK_SUMMER), "the farm was not built in the clock's season");
        check_expect(s ? (uses_file(w, 303) && uses_file(w, 339) && !uses_file(w, 302) && !uses_file(w, 338))
                       : (uses_file(w, 302) && uses_file(w, 338) && !uses_file(w, 303) && !uses_file(w, 339)),
                     "a farm's ground and walls are not its season's");
        check_expect(world_glass_count(w) >= 1, "a farm's window is not marked to light at night");
        {
            Level lv;
            int stray, glassy;

            world_as_level(w, &lv);
            glass_index_count(&lv, &stray, &glassy);
            check_expect(stray == 0 && glassy >= 1,
                         "a farm's picture with no glass keeps the glass index, or its window lost its glass");
        }
    }
    clock_set_season(CLOCK_SUMMER);
}

/* 1 when a model of the scene stands under (x, z): its box holds the point across the ground. */
static int ground_under(const Scene *sc, float x, float z)
{
    int i;

    for (i = 0; i < sc->nmodels; i++) {
        const Bound *b;

        if (!sc->models[i].mesh) {
            continue;
        }
        b = &sc->bounds[i];
        if (b->ex >= 0.0f && x >= b->cx - b->ex && x <= b->cx + b->ex
            && z >= b->cz - b->ez && z <= b->cz + b->ez) {
            return 1;
        }
    }
    return 0;
}

/*
 * The engine's two ray tests after their quick rejects (a segment's box against a span's and a model's before the slabs, a triangle's corners against the
 * segment's box before the exact test; docs/culling.md, Rays): the answers must be what they were. The line test against a gather and a ray through what was
 * gathered, as the creatures' sight was asked before it took the line test; the wall cast, which asks only the spans its ray enters, against every model
 * asked in turn. From the hold's start to every model within reach, and round the start in a ring at three pitches.
 */
#define RAY_CHECK_REACH 2500.0f
#define RAY_CHECK_STRETCH 384.0f
#define RAY_CHECK_SHORT 1.0f
#define RAY_CHECK_RING 48
#define RAY_CHECK_CAST 1500.0f
/* The rays start this far over the start's floor, about a creature's chest, and the ring is cast level and this much of a unit up and down. */
#define RAY_CHECK_EYE 40.0f
#define RAY_CHECK_TILT 0.5f

/* 1 when a gathered triangle lies on the line before it is RAY_CHECK_SHORT from its end: a gather every RAY_CHECK_STRETCH, since one box the line's length overflows the set. */
static int gathered_blocked(const Scene *scene, const float *from, const float *to)
{
    float dir[3], a[3], b[3], length, start, stretch, at;
    int k;

    length = 0.0f;
    for (k = 0; k < 3; k++) { dir[k] = to[k] - from[k]; length += dir[k] * dir[k]; }
    length = df_sqrt(length);
    if (length <= RAY_CHECK_SHORT || !collide_use(scene)) { return 0; }
    for (k = 0; k < 3; k++) { dir[k] /= length; }
    collide_quiet(1);
    for (start = 0.0f; start < length; start += RAY_CHECK_STRETCH) {
        stretch = length - start < RAY_CHECK_STRETCH ? length - start : RAY_CHECK_STRETCH;
        for (k = 0; k < 3; k++) { a[k] = from[k] + dir[k] * start; b[k] = a[k] + dir[k] * stretch; }
        collide_gather((a[0] < b[0] ? a[0] : b[0]) - 1.0f, (a[1] < b[1] ? a[1] : b[1]) - 1.0f, (a[2] < b[2] ? a[2] : b[2]) - 1.0f,
                       (a[0] > b[0] ? a[0] : b[0]) + 1.0f, (a[1] > b[1] ? a[1] : b[1]) + 1.0f, (a[2] > b[2] ? a[2] : b[2]) + 1.0f);
        if (collide_ray(a, dir, stretch, &at)) { collide_quiet(0); return start + at < length - RAY_CHECK_SHORT; }
    }
    collide_quiet(0);
    return 0;
}

static void check_hold_rays(const Scene *scene, float sx, float sy, float sz)
{
    float from[3];
    int lines, same, seen, casts, cast_same, cast_hits, wall_same;
    int i, ring, tilt;

    from[0] = sx; from[1] = sy + RAY_CHECK_EYE; from[2] = sz;
    lines = same = seen = 0;
    for (i = 0; i < scene->nmodels && scene->bounds; i++) {
        float to[3], dx, dz;
        int blocked;

        if (!scene->models[i].mesh) { continue; }
        dx = scene->bounds[i].cx - from[0]; dz = scene->bounds[i].cz - from[2];
        if (dx * dx + dz * dz > RAY_CHECK_REACH * RAY_CHECK_REACH) { continue; }
        /* A little off the box's middle, by the model's number, so the lines are not all aimed at a wall's own plane. */
        to[0] = scene->bounds[i].cx + (float)(i % 7) * 9.0f - 27.0f;
        to[1] = scene->bounds[i].cy + (float)(i % 5) * 6.0f;
        to[2] = scene->bounds[i].cz + (float)(i % 11) * 5.0f - 25.0f;
        blocked = scene_line_blocked(scene, from, to, RAY_CHECK_SHORT);
        lines++;
        same += blocked == gathered_blocked(scene, from, to);
        seen += !blocked;
    }
    casts = cast_same = cast_hits = wall_same = 0;
    for (tilt = -1; tilt <= 1; tilt++) {
        for (ring = 0; ring < RAY_CHECK_RING; ring++) {
            UseHit hit;
            float d[3], yaw, len, at;
            int best;

            yaw = (float)ring * (DF_TAU / (float)RAY_CHECK_RING);
            d[1] = (float)tilt * RAY_CHECK_TILT;
            d[0] = df_sin(yaw) * df_sqrt(1.0f - d[1] * d[1]);
            d[2] = df_cos(yaw) * df_sqrt(1.0f - d[1] * d[1]);
            /* Every model in turn, the nearest hit kept: what the cast did before it asked the spans first. */
            best = -1; len = RAY_CHECK_CAST;
            for (i = 0; i < scene_solid_models(scene); i++) {
                if (scene->models[i].mesh && instance_ray(&scene->models[i], from, d, len, &at)) { len = at; best = i; }
            }
            interact_cast(scene, from[0], from[1], from[2], d[0], d[1], d[2], RAY_CHECK_CAST, &hit);
            casts++;
            cast_hits += best >= 0;
            cast_same += (hit.model >= 0) == (best >= 0) && (best < 0 || check_near(hit.wall, len, 0.01f));
            /* The wall alone (interact_wall) is the cast's wall, model and distance. */
            {
                float wall;

                wall_same += interact_wall(scene, from[0], from[1], from[2], d[0], d[1], d[2], RAY_CHECK_CAST, &wall) == hit.model
                    && wall == hit.wall;
            }
        }
    }
    printf("hold rays: %d lines, %d as a gather answers (%d clear); %d wall casts, %d as every model asked in turn (%d hit)\n",
           lines, same, seen, casts, cast_same, cast_hits);
    check_expect(lines > 100 && same == lines && seen > 0 && seen < lines, "the line test does not answer as a gather and a ray do");
    check_expect(cast_hits > casts / 2 && cast_same == casts, "the wall cast through the spans is not the nearest wall of every model");
    check_expect(wall_same == casts, "the wall ray alone is not the use key's cast's wall");
}

/*
 * The area of every decal the built lights carry, in world units squared:
 * what the card fills, blended, when all of it is on the glass. A lamp's
 * core (Decal.variant from LIGHT_VARIANTS up) apart, in *core.
 */
static double decal_area(double *core)
{
    double pool;
    int i;

    pool = 0.0;
    *core = 0.0;
    for (i = 0; i < light_count(); i++) {
        const Decal *d;
        const float *c;
        int n;
        int k;

        n = light_decals(i, &d);
        c = light_corners_of(i);
        for (k = 0; c && k < n; k++) {
            const float *p0;
            double a;
            int q;

            p0 = &c[d[k].first * LIGHT_CORNER];
            a = 0.0;
            for (q = 1; q + 1 < d[k].n; q++) {
                const float *p1;
                const float *p2;
                double ux, uy, uz, vx, vy, vz, x, y, z;

                p1 = &c[(d[k].first + q) * LIGHT_CORNER];
                p2 = &c[(d[k].first + q + 1) * LIGHT_CORNER];
                ux = p1[0] - p0[0]; uy = p1[1] - p0[1]; uz = p1[2] - p0[2];
                vx = p2[0] - p0[0]; vy = p2[1] - p0[1]; vz = p2[2] - p0[2];
                x = uy * vz - uz * vy; y = uz * vx - ux * vz; z = ux * vy - uy * vx;
                a += 0.5 * (double)df_sqrt((float)(x * x + y * y + z * z));
            }
            if (d[k].variant >= 8) {
                *core += a;
            } else {
                pool += a;
            }
        }
    }
    return pool;
}

/*
 * Every lit light's decals lie within its reach of it: so a rebase moved
 * them with the lights. Returns how many lights have decals; *far is set
 * when one does not.
 */
static int stream_pools(int *far)
{
    int lit;
    int i;

    lit = 0;
    *far = 0;
    for (i = 0; i < light_count(); i++) {
        const Decal *d;
        const Light *li;
        float reach;
        int n;
        int k;

        n = light_decals(i, &d);
        if (n < 1) {
            continue;
        }
        lit++;
        li = light_at(i);
        reach = light_reach(i) * 1.42f + 2.0f;
        for (k = 0; k < n; k++) {
            const float *c;

            c = &light_corners_of(i)[d[k].first * LIGHT_CORNER];
            if (df_absf(c[0] - li->x) > reach || df_absf(c[2] - li->z) > reach
                || df_absf(d[k].cx - li->x) > reach || df_absf(d[k].cz - li->z) > reach
                || df_absf(d[k].nx * c[0] + d[k].ny * c[1] + d[k].nz * c[2] + d[k].d) > 1.0f) {
                *far = 1;
            }
        }
    }
    return lit;
}

/* Run stream frames until nothing within the radius is waiting, nor a light to cut (at most a few hundred). */
static void settle(Camera *cam)
{
    int waiting;
    int filling;
    int k;

    for (k = 0; k < 400; k++) {
        wild_update(cam, 50.0f);
        /* As LEVELFALL's frame: the people come and go, and let their clothes go out of town. */
        people_update(cam, 0.05f);
        stream_stats(0, &waiting, &filling, 0);
        if (!waiting && !filling && !light_stream_pending()) {
            return;
        }
    }
}

/*
 * The land (terrain.c): two chunks side by side agree on their shared
 * edge to the bit; a town's level is the land's at its edge and stays
 * so a blend away; the sea is water at y 0; the tiles are the archive's.
 */
static void check_land(void)
{
    static TerrainChunk a;
    static TerrainChunk b;
    TerrainFlat town;
    int seam;
    int j;
    int k;
    int water;
    int tiles_ok;
    float edge;
    float off;

    check_expect(worldmap_open(), "the world map did not read");
    /* West of Daggerfall, and the chunk east of it. */
    terrain_chunk(&a, 1640, 2280, 0, 0);
    terrain_chunk(&b, 1641, 2280, 0, 0);
    seam = 1;
    for (j = 0; j <= TERRAIN_CELLS; j++) {
        seam = seam && a.y[j][TERRAIN_CELLS] == b.y[j][0];
    }
    terrain_chunk(&b, 1640, 2281, 0, 0);
    for (j = 0; j <= TERRAIN_CELLS; j++) {
        seam = seam && a.y[TERRAIN_CELLS][j] == b.y[0][j];
    }
    check_expect(seam, "two chunks' land does not meet on their edge");
    /* A town of one block at the middle of the chunk area: flat on it, the land's a blend away. */
    town.x0 = 1640.0 * 4096 + 1024;
    town.z0 = 2280.0 * 4096 + 1024;
    town.x1 = town.x0 + 2048;
    town.z1 = town.z0 + 2048;
    town.s = terrain_level(town.x0, town.z0, town.x1, town.z1);
    edge = terrain_y(terrain_scaled(town.x0, town.z0 + 1000.0, &town, 1));
    off = terrain_y(terrain_scaled(town.x0 - TERRAIN_BLEND - 1.0, town.z0, &town, 1))
        - terrain_y(terrain_natural(town.x0 - TERRAIN_BLEND - 1.0, town.z0));
    check_expect(edge == terrain_y(town.s) && off == 0.0f,
                 "a town is not flat at its level, or its blend reaches past TERRAIN_BLEND");
    terrain_chunk(&a, 1640, 2280, &town, 1);
    check_expect(a.covered == (1u << 5 | 1u << 6 | 1u << 9 | 1u << 10)
                 && a.y[1][1] == terrain_y(town.s) && a.y[3][3] == terrain_y(town.s),
                 "a chunk under a town does not leave its cells to it, flat at its level");
    /* The sea at the map's corner: water at y 0, all of it. */
    terrain_chunk(&a, 2, 2, 0, 0);
    water = 1;
    for (k = 0; k < 256; k++) {
        water = water && a.tiles[k] == TERRAIN_WATER;
    }
    check_expect(water && a.y[2][2] == 0.0f, "the sea is not water at y 0");
    /* Every tile is a record the ground archives have (0..55), turned and flipped as RMB tiles are. */
    tiles_ok = 1;
    for (j = 0; j < 64; j++) {
        terrain_chunk(&a, 1600 + j * 3, 2250 + j, 0, 0);
        for (k = 0; k < 256; k++) {
            tiles_ok = tiles_ok && (a.tiles[k] & 0x3f) < 56;
        }
    }
    check_expect(tiles_ok, "a land tile is past the ground archive's 56 records");
}

/*
 * The stream's pictures (wres): held ones stay, released ones go the
 * least recently released first when trimmed, come back when held
 * again, and a game-made picture's slot is reused once forgotten.
 */
/* An archive past every TEXTURE file: a picture registered in wres and never read. */
#define TEST_NO_ARCHIVE 1000

static void check_wres(const Palette *pal)
{
    Level wl;
    Image *made;
    int a;
    int b;
    int c;
    int d;
    int e;
    int in_ram;
    int held;
    df_u32 ram;
    df_u32 before;

    mem_zero(&wl, sizeof(wl));
    check_expect(pal && wres_begin(pal, &wl), "wres did not begin");
    a = wres_slot(302, 2, WRES_WALL);
    b = wres_slot(302, 3, WRES_WALL);
    c = wres_slot(210, 0, WRES_SPRITE);
    check_expect(a >= 0 && b >= 0 && c >= 0 && a != b && wres_slot(302, 2, WRES_WALL) == a
                 && wres_slot(302, 2, WRES_SPRITE) != a && wl.nimages >= 4,
                 "a picture's slot is not its archive, record and use");
    check_expect(!wres_image(a) && wres_acquire(a) && wres_acquire(b) && wres_acquire(c)
                 && wres_image(a) && wres_image(c) && wl.images[a] == wres_image(a)
                 && wres_image(c)->pot_w == wres_image(c)->pot_h,
                 "held pictures did not load");
    wres_stats(0, &in_ram, &ram, &held, 0, 0);
    check_expect(in_ram == 3 && held == 3 && ram > 0, "three held pictures are not counted in RAM");
    /* b released first, then a: a trim to nothing frees both, c stays held. */
    wres_release(b);
    wres_release(a);
    before = ram;
    wres_trim(ram - 1);
    wres_stats(0, &in_ram, &ram, &held, 0, 0);
    check_expect(!wres_image(b) && wres_image(a) && ram < before,
                 "the least recently released picture was not the one trimmed");
    wres_trim(0);
    wres_stats(0, &in_ram, &ram, &held, 0, 0);
    check_expect(!wres_image(a) && wres_image(c) && in_ram == 1 && held == 1,
                 "a trim freed a held picture, or kept a released one");
    check_expect(wres_acquire(a) && wres_image(a) && wres_image(a)->width > 0,
                 "a trimmed picture did not come back when held again");
    /* A game-made picture: a slot of its own, the same slot again once forgotten. */
    made = (Image *)mem_alloc(sizeof(Image));
    mem_zero(made, sizeof(Image));
    made->width = made->height = made->pot_w = made->pot_h = made->span_w = made->span_h = 8;
    made->pot = made->index = (df_u8 *)mem_alloc(64);
    d = wres_dynamic(made, 1.0f);
    check_expect(d >= 0 && wl.images[d] == made && d != a && d != b && d != c, "a made picture got no slot");
    wres_forget(d);
    e = wres_dynamic(made, 1.0f);
    check_expect(!wl.images[d] || e == d, "a forgotten slot was not given back");
    check_expect(e == d, "the next made picture did not reuse the forgotten slot");
    wres_forget(e);
    /*
     * In a stream (a cap on the files): a picture is read in parts, its
     * file a piece a call (an 80 KB TEXTURE.386: three), then its pixels,
     * then its chain; it is not drawn until the last.
     */
    texture_cache_clear();
    texture_cache_limit(4u * 1024u * 1024u);
    a = wres_slot(386, 1, WRES_SPRITE);
    wres_hold(a);
    for (d = 0; d < 32 && wres_load(a); d++) {
        if (d == 0) {
            check_expect(!wres_image(a) && !wl.images[a], "a picture is drawn before it is read whole");
        }
    }
    check_expect(d >= 5 && wres_image(a) && wl.images[a] == wres_image(a) && texture_cache_bytes() > 65536u,
                 "a picture was not read in parts: its file in pieces, its pixels, its chain");
    texture_cache_limit(0);
    texture_cache_clear();
    /*
     * A wall of several frames (docs/sprites.md, Walls that move): the
     * forge fire, TEXTURE.087 record 0, 4 frames of 85 ms (the record's
     * +0x16, FALL.EXE's milliseconds). Held, frame 0 reads, then a slot a
     * frame after it, each its own picture of frame 0's size and none a
     * sheet; released and trimmed, they go with it; held again, they come
     * back in the same slots.
     */
    {
        const Image *fire;
        int f, k, first, slots, same_size, differ;

        check_expect(texture_frame_count(87, 0) == 4 && texture_frame_ms(87, 0) == 85 && texture_frame_ms(210, 0) == 71
                     && texture_frame_ms(302, 2) == 0,
                     "a record's frame time is not its header's milliseconds (85 the forge fire, 71 a flame, 0 a still wall)");
        f = wres_slot(87, 0, WRES_WALL);
        check_expect(f >= 0 && wres_acquire(f), "the forge fire did not load");
        fire = wres_image(f);
        first = fire ? fire->wall_first : -1;
        check_expect(fire && fire->wall_frames == 4 && fire->wall_ms == 85 && first > f && wl.nimages >= first + 3,
                     "the forge fire's frames have no slots after it");
        same_size = differ = 0;
        for (k = 1; fire && k < 4; k++) {
            const Image *img = wres_image(first + k - 1);

            same_size += img && img != fire && img->width == fire->width && img->height == fire->height && img->wall_frames == 0 && img->frames <= 1;
            differ += img && memcmp(img->index, fire->index, (size_t)(fire->width * fire->height)) != 0;
        }
        check_expect(same_size == 3 && differ > 0, "the forge fire's frames are not three more pictures of its size, not all its first");
        slots = wl.nimages;
        wres_release(f);
        wres_trim(0);
        check_expect(!wres_image(f) && !wres_image(first) && !wres_image(first + 2), "a released wall's frames stayed when it was trimmed");
        check_expect(wres_acquire(f) && wres_image(f) && wres_image(f)->wall_first == first && wres_image(first + 2) && wl.nimages == slots,
                     "a wall's frames did not come back in their own slots when it was held again");
        /*
         * Slots given back (wres.h): with no chunk and no mesh left, every
         * picture nothing holds frees its slot. The held ones keep their
         * numbers, their pixels and their place in the hash; the released
         * fire gives back its frames with it, and the end of the used
         * slots moves down over them; the next new picture takes the
         * lowest slot given back; the fire held again finds a run for its
         * frames past the used ones.
         */
        {
            const Image *kept;
            int wall, sprite, given, lowest, again;

            wall = wres_slot(302, 2, WRES_WALL);
            sprite = wres_slot(386, 1, WRES_SPRITE);
            kept = wres_image(c);
            /* b, (302, 3), was registered second, after (302, 2), which is held: the lowest to be given back. */
            lowest = b;
            wres_release(f);
            given = wres_reclaim();
            check_expect(given >= 5 && wres_slot(210, 0, WRES_SPRITE) == c && wres_image(c) == kept && wl.images[c] == kept
                         && wres_slot(302, 2, WRES_WALL) == wall && wres_image(wall) && wres_slot(386, 1, WRES_SPRITE) == sprite,
                         "a reclaim moved or freed a held picture, or lost it from the hash");
            check_expect(!wres_image(f) && !wres_picture(f, &d, &e) && !wl.images[first] && wl.nimages <= f,
                         "a reclaim kept a released wall or its frames, or the end of the used slots did not move down");
            again = wres_slot(302, 3, WRES_WALL);
            check_expect(again == lowest && !wres_image(again) && wres_acquire(again) && wres_image(again),
                         "the next picture after a reclaim did not take the lowest slot given back");
            f = wres_slot(87, 0, WRES_WALL);
            check_expect(f >= 0 && wres_acquire(f) && wres_image(f) && wres_image(f)->wall_frames == 4
                         && wres_image(f)->wall_first > f && wres_image(wres_image(f)->wall_first + 2),
                         "a wall of frames held after a reclaim found no run of slots for them");
        }
    }
    /*
     * Crowded: fewer than WRES_SLOTS_SPARE slots free, and at least as
     * many held by nothing, so a restart would win them back. Filled with
     * registrations alone (an archive no file has, never read): crowded
     * the first time the spare is short; not while they are held; given
     * back, not crowded.
     */
    {
        int used, k, n, given;

        check_expect(!wres_crowded(), "a handful of pictures is crowded");
        for (k = 0; !wres_crowded() && wres_slot(TEST_NO_ARCHIVE + k / 256, k % 256, WRES_SPRITE) >= 0; k++) {
        }
        n = k;
        wres_stats(&used, 0, 0, 0, 0, 0);
        check_expect(wres_crowded() && used == WRES_PICTURES - WRES_SLOTS_SPARE + 1,
                     "the slots were not crowded the first time fewer than the spare were free");
        for (k = 0; k < n; k++) {
            wres_hold(wres_slot(TEST_NO_ARCHIVE + k / 256, k % 256, WRES_SPRITE));
        }
        check_expect(!wres_crowded(), "slots held were counted as slots a restart wins back");
        for (k = 0; k < n; k++) {
            wres_release(wres_slot(TEST_NO_ARCHIVE + k / 256, k % 256, WRES_SPRITE));
        }
        check_expect(wres_crowded(), "slots let go were not counted as slots a restart wins back");
        given = wres_reclaim();
        wres_stats(&k, 0, 0, 0, 0, 0);
        check_expect(given == n && !wres_crowded() && k == used - n && wres_image(c),
                     "a reclaim did not give back every slot nothing held, or freed one held");
    }
    wres_end();
}

/*
 * A plane's floor sound kept on its triangles (arch3d.c, PLANE_SURFACE;
 * Tri.surface): models 15007 and 62031 have wood (1), 62013 land (2), and
 * model 457, a hold's door jamb, stone (0) throughout.
 */
static void check_floor_surfaces(void)
{
    static const struct { df_u32 id; int kind; } want[] = { { 15007, 1 }, { 62031, 1 }, { 62013, 2 }, { 457, 0 } };
    Bsa *bsa;
    int i, t, ok = 0;

    bsa = bsa_open("ARCH3D.BSA");
    for (i = 0; bsa && i < (int)(sizeof(want) / sizeof(want[0])); i++) {
        const BsaRec *rec = bsa_find_id(bsa, want[i].id);
        Mesh *mesh = rec ? arch3d_load(bsa_read(bsa, rec), rec->size, want[i].id) : 0;
        int has = 0, other = 0;

        for (t = 0; mesh && t < mesh->ntris; t++) {
            has += mesh->tris[t].surface == want[i].kind;
            other += mesh->tris[t].surface != 0 && mesh->tris[t].surface != want[i].kind;
        }
        ok += mesh && has > 0 && other == 0 && (want[i].kind != 0 || has == mesh->ntris);
    }
    if (bsa) { bsa_close(bsa); }
    check_expect(ok == (int)(sizeof(want) / sizeof(want[0])), "floor sound: a model's planes did not keep their floor's kind");
}

/* A smith's forge, the model whose fire is TEXTURE.087 record 0 (docs/sprites.md, Walls that move). */
#define FORGE_MODEL 41116

/*
 * A wall of several frames in a place loaded whole (worldpics.c): the first of Daggerfall's buildings whose inside has the forge, loaded, has the forge
 * fire's picture with its three other frames in the slots right after it, each a picture of its size.
 */
static void check_forge_inside(void)
{
    static ArchEnt cache[ARCH_CACHE];
    Dungeon town;
    Bsa *blocks, *arch;
    World *w;
    Level lv;
    int b, r, k, found_b = -1, found_r = -1, ncache, fires = 0, frames_ok = 0;

    check_expect(exterior_load_at(KNIGHTS_REGION, KNIGHTS_PLACE, &town), "forge: Daggerfall's record did not read");
    blocks = bsa_open("BLOCKS.BSA");
    arch = bsa_open("ARCH3D.BSA");
    for (b = 0; blocks && arch && b < town.nblocks && found_b < 0; b++) {
        const BsaRec *rec = bsa_find_name(blocks, town.block[b].name);
        int nrec;
        const df_u8 *bytes = rec ? bsa_read_scratch(blocks, rec, BSA_SCRATCH_BLOCK) : 0;

        nrec = bytes ? (int)bytes[0] : 0;
        for (r = 0; r < nrec && found_b < 0; r++) {
            Block *in;

            texture_cache_clear();
            mem_temp_begin();
            ncache = 0;
            bytes = bsa_read_scratch(blocks, rec, BSA_SCRATCH_BLOCK);
            in = bytes ? rmb_load_interior(bytes, rec->size, arch, r, cache, &ncache) : 0;
            for (k = 0; in && k < in->ninst; k++) {
                if (in->act[k].id == FORGE_MODEL) { found_b = b; found_r = r; }
            }
            texture_cache_clear();
            mem_temp_end();
        }
    }
    if (arch) { bsa_close(arch); }
    if (blocks) { bsa_close(blocks); }
    check_expect(found_b >= 0, "forge: no building of Daggerfall has the forge inside");
    if (found_b < 0) { return; }
    texture_cache_clear();
    mem_temp_begin();
    w = world_load_inside(&town, found_b, found_r);
    check_expect(w != 0, "forge: the smithy did not load");
    if (w) {
        world_as_level(w, &lv);
        for (k = 0; k < lv.nimages; k++) {
            const Image *img = lv.images[k];
            int f, ok;

            if (!img || img->wall_frames <= 1) { continue; }
            fires++;
            ok = img->wall_frames == 4 && img->wall_ms == 85 && img->wall_first == k + 1 && img->wall_first + 2 < lv.nimages;
            for (f = 1; ok && f < img->wall_frames; f++) {
                const Image *fr = lv.images[img->wall_first + f - 1];

                ok = fr && fr != img && fr->width == img->width && fr->height == img->height && fr->wall_frames == 0;
            }
            frames_ok += ok;
        }
        printf("forge: block %d record %d, %d walls of several frames\n", found_b, found_r, fires);
    }
    check_expect(fires > 0 && frames_ok == fires, "forge: the smithy's fire has no frames in the slots after it");
    texture_cache_clear();
    mem_temp_end();
}

/*
 * Ground regression, independent of the engine's packed palette and
 * summation: keep the original tile_small loops as the RGB oracle.
 */
static void far_tile_reference(const Image *src, const Palette *pal, df_u8 *rgb)
{
    int bw, bh, x, y;

    bw = src->width / 8;
    bh = src->height / 8;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            int r, g, b, i, j, at;

            r = g = b = 0;
            for (j = 0; j < bh; j++) {
                const df_u8 *row;

                row = src->index + (y * bh + j) * src->width + x * bw;
                for (i = 0; i < bw; i++) {
                    r += pal->r[row[i]];
                    g += pal->g[row[i]];
                    b += pal->b[row[i]];
                }
            }
            at = (y * 8 + x) * 3;
            rgb[at] = (df_u8)(r / (bw * bh));
            rgb[at + 1] = (df_u8)(g / (bw * bh));
            rgb[at + 2] = (df_u8)(b / (bw * bh));
        }
    }
}

/*
 * The first baked 128x128 picture in Daggerfall's radius-2 ring must
 * consist of correct 8x8 woodland ground copies. All these chunks are
 * within its woodland map pixel. Compare actual source textures in
 * scalar/auto first, then every baked tile with a reference copy in
 * one of the four original rotate/flip orientations. No cache clearing
 * or test-only access to wild.c's private persistent tiles is needed.
 */
static void check_far_bake(const Image *baked, const Palette *pal)
{
    df_u8 small[64][64];
    df_u8 valid[64];
    df_u8 ref[8 * 8 * 3];
    df_u8 got[8 * 8 * 3];
    int record, mode, i, n, ok, t, matched;

    check_expect(baked && baked->index && baked->width == 128 && baked->height == 128 && pal,
                 "far-ground regression has no baked picture");
    if (!baked || !baked->index || baked->width != 128 || baked->height != 128 || !pal) {
        return;
    }
    memset(valid, 0, sizeof(valid));
    n = 0;
    ok = 1;
    for (record = 0; record < 64; record++) {
        MemHeap *heap;
        MemHeap *was;
        Image *src;
        int archive;

        archive = swap_climate(302, record, 300, clock_season() == CLOCK_WINTER, texture_record_count);
        if (record >= texture_record_count(archive)) {
            continue;
        }
        heap = mem_heap_new();
        check_expect(heap != 0, "far-ground source scratch heap did not open");
        if (!heap) {
            break;
        }
        was = mem_heap_use(heap);
        src = texture_load(archive, record);
        mem_heap_use(was);
        if (src && src->index && src->width >= 8 && src->height >= 8) {
            far_tile_reference(src, pal, ref);
            for (mode = 0; mode < 2; mode++) {
                mip_set_box_mmx(mode);
                if (!mip_box_rgb(src->index, src->width, src->height, 8, 8, pal->r, pal->g, pal->b, got)
                    || memcmp(got, ref, sizeof(ref)) != 0) {
                    ok = 0;
                }
            }
            for (i = 0; i < 64; i++) {
                small[record][i] = mip_nearest(ref[i * 3], ref[i * 3 + 1], ref[i * 3 + 2]);
            }
            valid[record] = 1;
            n++;
        }
        mem_heap_delete(heap);
    }
    check_expect(n > 0 && ok, "real ground texture scalar/auto RGB differs from the original tile means");
    matched = 0;
    for (t = 0; t < 256; t++) {
        int found;
        int bits;

        found = 0;
        for (record = 0; record < 64 && !found; record++) {
            if (!valid[record]) {
                continue;
            }
            for (bits = 0; bits < 4 && !found; bits++) {
                int x, y, same;

                same = 1;
                for (y = 0; y < 8 && same; y++) {
                    for (x = 0; x < 8 && same; x++) {
                        int sx, sy;

                        switch (bits) {
                        case 0: sx = x; sy = y; break;
                        case 1: sx = 7 - y; sy = x; break;
                        case 2: sx = 7 - x; sy = 7 - y; break;
                        default: sx = y; sy = 7 - x; break;
                        }
                        same = baked->index[((t / 16) * 8 + y) * 128 + (t % 16) * 8 + x]
                             == small[record][sy * 8 + sx];
                    }
                }
                found = same;
            }
        }
        matched += found;
    }
    check_expect(matched == 256, "a streamed far-ground tile is not an original ground mean/orientation");
    mip_set_box_mmx(1);
    printf("far ground: %d real textures, %d/256 baked tiles agree with original averages\n", n, matched);
}

static void check_gate_pavement(void)
{
    Bsa *arch = bsa_open("ARCH3D.BSA");
    df_u32 id;

    check_expect(arch != 0, "city gates: load the model archive");
    if (!arch) { return; }
    for (id = 446; id <= 447; id++) {
        const BsaRec *record = bsa_find_id(arch, id);
        const df_u8 *bytes = record ? bsa_read_scratch(arch, record, BSA_SCRATCH_MODEL) : 0;
        const Mesh *mesh = bytes ? arch3d_load(bytes, record->size, id) : 0;
        int i, pavement, coplanar;

        pavement = coplanar = 0;
        for (i = 0; mesh && i < mesh->ntris; i++) {
            const Tri *t = &mesh->tris[i];

            if (t->y[0] != t->y[1] || t->y[1] != t->y[2]) { continue; }
            pavement += t->y[0] > 0 && t->y[0] <= 2.0f;
            coplanar += t->y[0] == 0;
        }
        check_expect(pavement == 2 && coplanar == 0,
                     "city gates: pavement clears the town ground by a small step");
    }
    bsa_close(arch);
}

static void check_gate_hours(void)
{
    static const int minutes[] = {359, 360, 1079, 1080, 0, 360};
    static const int meshes[] = {447, 446, 446, 447, 447, 446};
    const int pixel = STREAM_CHUNK * WORLDMAP_BLOCKS;
    Level level;
    Camera cam;
    float old_minute = clock_minute();
    float mx, mz, x, y, z, best = 0.0f;
    int px, py, gate = -1, i;

    if (!worldmap_pixel_of(17, 1231, &px, &py) || !town_release_marker(17, 1231, 0, &mx, &mz)) {
        check_expect(0, "city gates: Daggerfall's south gate marker did not load");
        return;
    }
    texture_cache_clear();
    mem_temp_begin();
    clock_set_minute((float)minutes[0]);
    if (wild_open_at((double)px*pixel+mx, (double)(WORLDMAP_H-1-py)*pixel+mz, 1, &level, &x, &y, &z)) {
        camera_set(&cam, x, y, z, 0.0f, 0.0f);
        wild_fill(&cam);
        for (i = 0; i < level.scene.nmodels; i++) {
            const Instance *in = &level.scene.models[i];
            float dx = in->x - cam.x, dz = in->z - cam.z;
            float distance = dx*dx + dz*dz;

            if (in->mesh && (in->mesh->id == 446 || in->mesh->id == 447) && (gate < 0 || distance < best)) {
                gate = i;
                best = distance;
            }
        }
        check_expect(gate >= 0 && best < 1024.0f*1024.0f, "city gates: load the model by Daggerfall's south marker");
        if (gate >= 0) {
            for (i = 0; i < (int)(sizeof(minutes)/sizeof(minutes[0])); i++) {
                const Instance *in = &level.scene.models[gate];
                float from[3], to[3];

                clock_set_minute((float)minutes[i]);
                if (i) { wild_update(&cam, 0.0f); }
                check_expect(in->mesh && (int)in->mesh->id == meshes[i], "city gates: use the right mesh at dawn, dusk and midnight");
                /* The passage runs along the model's local Z, between the pillars at x=-314 and x=67. */
                instance_point(in, -106.0f, 95.0f, -235.0f, &from[0], &from[1], &from[2]);
                instance_point(in, -106.0f, 95.0f, 235.0f, &to[0], &to[1], &to[2]);
                check_expect(scene_line_blocked(&level.scene, from, to, 0.0f) == (meshes[i] == 447),
                             "city gates: the closed leaves should block the passage until reopening");
            }
        }
        wild_close();
    } else { check_expect(0, "city gates: open the stream at night"); }
    mem_temp_end();
    clock_set_minute(old_minute);
}

/*
 * The world map and the stream (docs/streaming.md): Daggerfall's pixel
 * holds Daggerfall; a stream opened there fills its ring, and a walk of
 * 40 chunks east keeps the ground under the camera, moves the origin
 * with it, and keeps the camera's world position exact.
 */
static void check_stream(void)
{
    Level level;
    Camera cam;
    float x, y, z;
    double wx0, wz0, wx, wz;
    int region, index, px, py;
    int loaded, waiting, filling, shifts;
    int step;
    int under;
    int archives_kept;

    check_expect(worldmap_open(), "the world map did not read");
    check_expect(worldmap_locations() == 15251, "the world map does not have 15251 locations");
    /* Location types from MAPTABLE: Daggerfall a city; the hold's outside (109, 158) no settlement. */
    printf("worldmap: Daggerfall type %d, Privateer's Hold's outside type %d\n",
           worldmap_location_type(207, 213), worldmap_location_type(109, 158));
    check_expect(worldmap_location_type(207, 213) == WORLDMAP_TOWN_CITY
                 && worldmap_location_type(109, 158) > WORLDMAP_TOWN_VILLAGE
                 && worldmap_location_type(0, 0) == -1,
                 "Daggerfall is not a city, or the hold's outside is a settlement, or the sea has a location");
    check_expect(worldmap_location(207, 213, &region, &index) && region == 17
                 && worldmap_climate(207, 213) == CLIMATE_WOODLANDS && worldmap_height(207, 213) == 20,
                 "pixel 207 213 is not Daggerfall's, in the woodlands, at height 20");
    check_expect(worldmap_pixel_of(region, index, &px, &py) && px == 207 && py == 213,
                 "Daggerfall's location does not lead back to its pixel");
    check_expect(worldmap_climate(0, 0) == CLIMATE_OCEAN && worldmap_height(0, 0) <= 1,
                 "the map's corner is not sea");
    /* A new place, as LEVELFALL starts one: the files the places before read are let go. */
    texture_cache_clear();
    mem_temp_begin();
    archives_kept = bsa_kept();
    check_expect(wild_open(207, 213, 2, &level, &x, &y, &z), "the wilderness stream did not open");
    camera_set(&cam, x, y, z, 0.0f, 0.0f);
    stream_world(cam.x, cam.z, &wx0, &wz0);
    check_expect(wx0 == 207.0 * 32768.0 + 16384.0 && wz0 == (499.0 - 213.0) * 32768.0 + 16384.0,
                 "the stream did not start in the middle of Daggerfall's pixel");
    /* Frames until the ring is full, as the view's loop would run them. */
    settle(&cam);
    stream_stats(&loaded, &waiting, &filling, &shifts);
    check_expect(loaded == 25 && waiting == 0 && ground_under(&level.scene, cam.x, cam.z),
                 "a radius 2 stream did not fill its 5 x 5 chunks, or there is no ground under the camera");
    /* Collision walks the slots' spans (no grid to build again as chunks come): the floor is found. */
    {
        double gx;
        double gz;
        float g;
        float fy;

        /* Daggerfall stands on its level, the land's mean over the town: the camera's eye over it. */
        stream_world(cam.x, cam.z, &gx, &gz);
        g = wild_ground(gx, gz);
        printf("stream: Daggerfall's level y %.0f, the camera at %.0f\n", g, cam.y);
        check_expect(g > 1000.0f && cam.y > g + 60.0f && cam.y < g + 80.0f,
                     "the stream did not start the camera at eye height over Daggerfall's level");
        fy = -1000.0f;
        check_expect(collide_use(&level.scene)
                     && collide_gather(cam.x - 32.0f, g - 200.0f, cam.z - 32.0f, cam.x + 32.0f, g + 200.0f,
                                       cam.z + 32.0f) > 0
                     && collide_floor(cam.x, cam.z, g + 200.0f, g - 200.0f, &fy)
                     && fy > g - 1.0f && fy < g + 1.0f,
                     "collision found no floor under the camera in the stream");
    }
    /* Daggerfall's own trees and rocks (FLAT_SCENERY): in its chunks, of the woodlands' nature archive, read and drawn as flora (within the flora's sight, thinned by rank). */
    {
        const Scene *sc = &level.scene;
        int s, k, scen = 0, as_flora = 0;

        for (s = 0; sc->sprite_spans && s < sc->nspans; s++) {
            for (k = sc->spans[s].sfirst; k < sc->spans[s].sfirst + sc->spans[s].scount; k++) {
                const Flat *fl = &sc->sprites[k];

                if (fl->tag != FLAT_SCENERY) { continue; }
                scen++;
                as_flora += fl->sight > 0 && fl->slot != 0xffff && fl->w > 0.0f
                    && (fl->file == NATURE_WOODLANDS || fl->file == NATURE_WOODLANDS + NATURE_SNOWY_NEXT);
            }
        }
        printf("stream: Daggerfall's chunks stand %d of their blocks' own trees and rocks\n", scen);
        check_expect(scen > 0 && as_flora == scen, "the stream at Daggerfall has none of its blocks' own trees and rocks, or not as flora");
    }
    /*
     * Daggerfall's streets at noon (docs/entities.md): its people come
     * round the camera, on walking cells, at the town's level, in their
     * pictures, and walk.
     */
    {
        const Scene *sc;
        float before[PEOPLE_MAX][2];
        float was_minute;
        int on_cells;
        int moved;
        int drawn;
        int there;
        int k;

        sc = &level.scene;
        was_minute = clock_minute();
        clock_set_minute(12.0f * 60.0f);
        /*
         * Landed (wild_fill ends with it): the town's whole population out
         * at once, in clothes its block chunks already read, before any
         * frame; not one a tick, their pictures one a frame, after it shows.
         */
        people_fill(&cam);
        {
            int ahead;

            /* Out where the camera looks too, as if walking there all along: nothing was seen yet. */
            ahead = 0;
            for (k = 0; k < sc->nentities; k++) {
                const Entity *e;
                float dx;
                float dz;

                e = &sc->entities[k];
                dx = e->x - cam.x;
                dz = e->z - cam.z;
                ahead += e->live && dx * dx + dz * dz < PEOPLE_POP * PEOPLE_POP
                    && dx * df_sin(cam.yaw) + dz * df_cos(cam.yaw) > 0.0f;
            }
            printf("stream: landed at noon: %d people, %d of them ahead within sight\n", people_count(), ahead);
            check_expect(people_count() == PEOPLE_MAX && people_pictures() >= PEOPLE_SLOTS - 46 && people_pictures() <= PEOPLE_SLOTS && ahead > 10,
                         "landing at noon, Daggerfall's 96 people are not out, ahead too, before the first frame");
            /* Fleeing (ours): the people near a fight run from it, the watch does not, they are farther from it after a few seconds, and they walk again when the time is up. */
            {
                static int ran[PEOPLE_MAX];
                float before = 0.0f, after = 0.0f;
                int scared, k, pi2, n_ran = 0, guard_ran = 0, still_running = 0;

                scared = people_scare(cam.x, cam.z, FLEE_TEST_RADIUS, FLEE_TEST_SECONDS);
                for (pi2 = 0; pi2 < PEOPLE_MAX; pi2++) {
                    const Entity *who = people_at(pi2);

                    ran[pi2] = who && who->live && people_fleeing(who);
                    if (!ran[pi2]) { continue; }
                    guard_ran |= people_is_guard(who);
                }
                for (k = 0; k < FLEE_TEST_STEPS; k++) {
                    if (k == 1) { for (pi2 = 0; pi2 < PEOPLE_MAX; pi2++) { const Entity *who = people_at(pi2); if (ran[pi2] && who && who->live) { before += df_sqrt((who->x - cam.x) * (who->x - cam.x) + (who->z - cam.z) * (who->z - cam.z)); } } }
                    people_update(&cam, FLEE_TEST_DT);
                }
                for (pi2 = 0; pi2 < PEOPLE_MAX; pi2++) {
                    const Entity *who = people_at(pi2);

                    if (ran[pi2] && who && who->live) { after += df_sqrt((who->x - cam.x) * (who->x - cam.x) + (who->z - cam.z) * (who->z - cam.z)); n_ran++; }
                }
                check_expect(scared > 0 && !guard_ran && n_ran > 0 && after > before, "flee: the people near a fight did not run from it, or the watch ran");
                for (k = 0; k < (int)(FLEE_TEST_SECONDS / FLEE_TEST_DT) + 1; k++) { people_update(&cam, FLEE_TEST_DT); }
                for (pi2 = 0; pi2 < PEOPLE_MAX; pi2++) { const Entity *who = people_at(pi2); still_running |= who && who->live && people_fleeing(who); }
                check_expect(!still_running, "flee: someone was still running when the time was up");
            }
            /* A town's own draw of class folk (ours): three looks of seven and two riders of five by the town's number, so its chunk holds as many pictures as before the armoured
             * looks and the other riders were added, the same town always draws the same, and towns differ. */
            {
                static df_u16 mine[PEOPLE_SLOTS], again[PEOPLE_SLOTS], other[PEOPLE_SLOTS];
                int n_mine, n_again, n_other, town, differs = 0;

                n_mine = people_slots(CLIMATE_WOODLANDS, PEOPLE_TOWN(PEOPLE_TEST_REGION, 1), mine, PEOPLE_SLOTS);
                n_again = people_slots(CLIMATE_WOODLANDS, PEOPLE_TOWN(PEOPLE_TEST_REGION, 1), again, PEOPLE_SLOTS);
                for (town = 2; town < PEOPLE_TEST_TOWNS && !differs; town++) {
                    n_other = people_slots(CLIMATE_WOODLANDS, PEOPLE_TOWN(PEOPLE_TEST_REGION, town), other, PEOPLE_SLOTS);
                    differs = n_other == n_mine && memcmp(mine, other, (size_t)n_mine * sizeof(mine[0])) != 0;
                }
                check_expect(n_mine > 0 && n_mine <= PEOPLE_SLOTS && n_again == n_mine && !memcmp(mine, again, (size_t)n_mine * sizeof(mine[0])),
                             "folk: a town's draw of class folk is not the same twice, or holds more pictures than a chunk has room for");
                check_expect(differs, "folk: every town draws the same class folk");
            }
            /* About one in five is a class folk or a rider (never the guards): men and women, each with the class it turns into when struck. */
            {
                int folk = 0, women = 0, men = 0, classed = 0;

                for (k = 0; k < sc->nentities; k++) {
                    const Entity *e = &sc->entities[k];

                    if (!e->live || !people_is_folk(e)) { continue; }
                    folk++;
                    classed += people_folk_class(e) >= 0 && people_folk_class(e) < 18;
                    if (people_archive(e) & 1) { women++; } else { men++; }
                }
                printf("stream: landed at noon: %d class folk (%d women, %d men) of %d\n", folk, women, men, people_count());
                /* Nobody stands outside the walls: no cell there is walkable, so no one appears or walks on it. */
                {
                    int out = 0, seen = 0;
                    double wx, wz;

                    for (k = 0; k < sc->nentities; k++) {
                        const Entity *e = &sc->entities[k];

                        if (!e->live) { continue; }
                        stream_world(e->x, e->z, &wx, &wz);
                        out += wild_outside(wx, wz);
                    }
                    for (wx = -8192.0; wx <= 8192.0; wx += 128.0) {
                        for (wz = -8192.0; wz <= 8192.0; wz += 128.0) {
                            double cx, cz;

                            stream_world(cam.x + (float)wx, cam.z + (float)wz, &cx, &cz);
                            if (wild_outside(cx, cz)) { seen++; check_expect(wild_nav(cx, cz) == 0, "people: a walkable cell outside the walls"); }
                        }
                    }
                    printf("stream: outside the walls: %d people out, %d outside points near the camera\n", out, seen);
                    check_expect(out == 0, "people: someone stands outside the city's walls");
                }
                check_expect(folk >= 6 && folk <= 40 && classed == folk, "people: class folk were not about a fifth of the street, each with a class");
                check_expect(women > 0 && men > 0, "people: the class folk were not both men and women");
            }
        }
        /* Classic cursor activation supplies a pitched ray. A face within
         * two units is selectable; aiming above its head must miss. No
         * population update occurs between these two observations. */
        {
            int picked, female;
            unsigned who;
            Camera look;
            const Entity *person;

            person = 0;
            for (k = 0; k < sc->nentities && !person; k++) {
                if (sc->entities[k].live && entity_height(&sc->entities[k]) > 0) {
                    person = &sc->entities[k];
                }
            }
            picked = 0;
            if (person) {
                camera_set(&look, person->x, person->y + entity_height(person) * 0.5f, person->z - 1, 0, 0);
                picked = people_in_view(&look, 2, &female, &who);
                check_expect(picked, "people: an aimed person at arm's length was not selected");
                look.y = person->y + entity_height(person) + 10;
                check_expect(!people_in_view(&look, 2, &female, &who), "people: a ray above a head started talk");
            }
            check_expect(person != 0, "people: no person to test cursor picking");
        }
        for (k = 0; k < 600; k++) {
            people_update(&cam, 0.05f);
        }
        on_cells = 0;
        drawn = 0;
        there = people_count();
        for (k = 0; k < sc->nentities; k++) {
            const Entity *e;
            double ex;
            double ez;
            Flat fl;

            e = &sc->entities[k];
            before[k][0] = e->x;
            before[k][1] = e->z;
            if (!e->live) {
                continue;
            }
            stream_world(e->x, e->z, &ex, &ez);
            on_cells += wild_nav(ex, ez) > 0 && e->y == wild_ground(ex, ez);
            drawn += entity_flat(e, cam.x + 300.0f, cam.z, &fl) && fl.w > 20.0f && fl.h > 60.0f;
        }
        for (k = 0; k < 100; k++) {
            people_update(&cam, 0.05f);
        }
        moved = 0;
        for (k = 0; k < sc->nentities; k++) {
            moved += sc->entities[k].live && (sc->entities[k].x != before[k][0] || sc->entities[k].z != before[k][1]);
        }
        printf("stream: Daggerfall at noon: %d people (%d pictures read), %d on walking cells at the town's level, "
               "%d drawn, %d walked in 5 s\n",
               there, people_pictures(), on_cells, drawn, moved);
        check_expect(sc->entities && there > 40 && on_cells == there && drawn == there && moved > there / 2,
                     "Daggerfall's streets have no people walking them at noon");
        /* The engine says no: they go (out of sight), and none come, at noon. */
        entity_set_population(0);
        for (k = 0; k < 4; k++) {
            Camera look;

            camera_set(&look, cam.x, cam.y, cam.z, (float)k * (DF_TAU / 4.0f), 0.0f);
            people_update(&look, 0.05f);
        }
        for (k = 0; k < 40; k++) {
            people_update(&cam, 0.05f);
        }
        check_expect(people_count() == 0, "with population off the people stayed, or came again");
        entity_set_population(1);
        for (k = 0; k < 400; k++) {
            people_update(&cam, 0.05f);
        }
        check_expect(people_count() > 40, "with population on again the people did not come back");
        /* At night they go (out of sight), and none come. */
        clock_set_minute(23.0f * 60.0f);
        for (k = 0; k < 4; k++) {
            Camera look;

            /* Turned round, so everyone is behind the camera at least once. */
            camera_set(&look, cam.x, cam.y, cam.z, (float)k * (DF_TAU / 4.0f), 0.0f);
            people_update(&look, 0.05f);
        }
        check_expect(people_count() == 0, "the people stayed in the streets at night");
        clock_set_minute(was_minute);
    }
    /* Beside one of the stream's sounds, it is heard, from its chunk's span among ten thousand slots. */
    {
        static df_i16 sbuf[11025 * 2 * 2];
        Camera ear;
        int heard;
        int loops;
        int frames;
        int k;

        /* A loop (a fire) if there is one: a cat may not mew in two seconds. */
        for (k = 0; k < level.scene.nemitters
                    && (!level.scene.emitters[k].clip || level.scene.emitters[k].every > 0.0f); k++) {
        }
        if (k == level.scene.nemitters) {
            for (k = 0; k < level.scene.nemitters && !level.scene.emitters[k].clip; k++) {
            }
        }
        check_expect(k < level.scene.nemitters && level.scene.nemitters > 2048,
                     "the stream has no sounds, or fewer slots than the ambience ever followed");
        if (k < level.scene.nemitters) {
            const Emitter *e;

            e = &level.scene.emitters[k];
            camera_set(&ear, e->x + 32.0f, e->y, e->z, 0.0f, 0.0f);
            frames = run_sound(&level, &ear, 0.0f, 0, 2.0f, sbuf, 11025 * 2);
            ambience_stats(&heard, &loops);
            printf("stream: beside a %s, %d heard, %d loops, rms %.0f\n", e->label ? e->label : "sound",
                   heard, loops, rms_of(sbuf, frames));
            check_expect(heard > 0 && (e->every > 0.0f || (loops > 0 && rms_of(sbuf, frames) > 50.0)),
                         "beside a sound of the stream nothing is heard");
        }
        sound_stop_all();
    }
    /*
     * The stream's doors are the town's: a door into a house, put in the
     * town's own frame by wild_location_at, is where the whole town loaded
     * on its own has the same door (LEVELFALL goes in by it, and comes back).
     */
    {
        Dungeon tdun;
        World *town;
        int tried;
        int matched;
        int k;

        tried = 0;
        matched = 0;
        town = 0;
        for (k = 0; k < level.scene.nusables && tried < 20; k++) {
            const Usable *u;
            double dwx;
            double dwz;
            double ox;
            double oz;
            int rg;
            int ix;
            int t;

            u = &level.scene.usables[k];
            if (u->reach <= 0.0f || u->kind != USE_PASSAGE || u->what != DOOR_ENTER) {
                continue;
            }
            stream_world(u->cx, u->cz, &dwx, &dwz);
            if (!wild_location_at(dwx, dwz, &rg, &ix, &ox, &oz)) {
                continue;
            }
            if (!town) {
                check_expect(exterior_load_at(rg, ix, &tdun), "Daggerfall's record did not read");
                town = world_load_dungeon(&tdun);
                check_expect(town != 0, "Daggerfall did not load whole");
                if (!town) {
                    break;
                }
            }
            tried++;
            for (t = 0; t < world_usable_count(town); t++) {
                const Usable *w;

                w = world_usable(town, t);
                if (w->what == DOOR_ENTER && w->tag == u->tag
                    && df_absf(w->cx - (float)(dwx - ox)) < 1.0f && df_absf(w->cz - (float)(dwz - oz)) < 1.0f
                    && df_absf(w->cy + wild_ground(dwx, dwz) - u->cy) < 1.0f) {
                    matched++;
                    break;
                }
            }
        }
        printf("stream: %d of %d doors into houses are the town's own\n", matched, tried);
        check_expect(tried == 20 && matched == tried,
                     "the stream's doors are not where the town loaded whole has them");
    }
    /* The middle of Daggerfall: its houses, its flats, its doors, its lamps, its sounds. */
    {
        const Scene *sc;
        int houses;
        int flats;
        int doors;
        int lamps;
        int sounds;
        int k;

        sc = &level.scene;
        houses = flats = doors = lamps = sounds = 0;
        for (k = 0; k < STREAM_SLOTS; k++) {
            int f;
            int n;
            int fa;
            int r;

            stream_slot_models(k, &f, &n, &fa, &r);
            houses += r;
        }
        for (k = 0; k < sc->nsprites; k++) {
            flats += sc->sprites[k].w > 0.0f;
        }
        for (k = 0; k < sc->nusables; k++) {
            doors += sc->usables[k].reach > 0.0f;
        }
        for (k = 0; k < sc->nlights; k++) {
            lamps += sc->lights[k].radius > 0.0f;
        }
        for (k = 0; k < sc->nemitters; k++) {
            sounds += sc->emitters[k].clip != 0;
        }
        {
            int far;
            int lit;

            lit = stream_pools(&far);
            printf("stream: Daggerfall's middle 5 x 5: %d models past the ground, %d flats, %d doors, %d lamps (%d with pools, %d decals), %d sounds\n",
                   houses, flats, doors, lamps, lit, light_decal_total(), sounds);
            {
                double core;
                double pool;

                pool = decal_area(&core);
                printf("stream: the lamps' decal area: pools %.0f units2, cores %.0f (%.1f%% of the pools)\n",
                       pool, core, pool > 0.0 ? core * 100.0 / pool : 0.0);
                check_expect(core > 0.0 && core < pool * 0.2,
                             "the lamps have no core decals, or the cores are not a small part of the pools");
            }
            check_expect(houses > 200 && flats > 100 && doors > 50 && lamps > 10,
                         "the stream's chunks in Daggerfall lack its houses, flats, doors or lamps");
            /*
             * A model knows its building (wild_model_building): every
             * marked one names a building of the town's list by its block
             * and record, as a wall click asks; a slot's ground names none.
             */
            {
                const TownBuilding *list;
                int count;
                int marked;
                int listed;
                int ground;
                int m;

                list = town_buildings(KNIGHTS_REGION, KNIGHTS_PLACE, &count);
                marked = listed = ground = 0;
                for (m = 0; m < sc->nmodels; m++) {
                    int blk, rec, j;

                    if (!sc->models[m].mesh || !wild_model_building(m, &blk, &rec)) {
                        continue;
                    }
                    marked++;
                    for (j = 0; list && j < count; j++) {
                        if (list[j].block == blk && list[j].record == rec) {
                            listed++;
                            break;
                        }
                    }
                }
                for (k = 0; k < STREAM_SLOTS; k++) {
                    int f, n, fa, r;

                    stream_slot_models(k, &f, &n, &fa, &r);
                    if (n > 0) {
                        ground += wild_model_building(f, 0, 0);
                    }
                }
                printf("stream: %d models marked with their building, %d of them in the town's list\n", marked, listed);
                check_expect(marked > 100 && listed == marked && ground == 0 && !wild_model_building(-1, 0, 0),
                             "a streamed town's models do not name their buildings, or name ones not in the town");
            }
            check_expect(lit > lamps / 2 && !far,
                         "the stream's lamps did not lay their pools, or laid them away from the lamp");
            {
                int stray, glassy;

                glass_index_count(&level, &stray, &glassy);
                printf("stream: %d window pictures with glass, %d pictures with no glass keeping its index\n", glassy, stray);
                check_expect(stray == 0 && glassy > 0,
                             "a streamed wall with no glass keeps the glass index, or no window has glass");
            }
            /* Each chunk's far ground covers what its near ground does, in fewer quads. */
            {
                double near_area;
                double far_area;
                int near_n;
                int far_n;
                int towns;
                int sl;

                near_area = far_area = 0.0;
                near_n = far_n = towns = 0;
                for (sl = 0; sl < STREAM_SLOTS; sl++) {
                    int f;
                    int n;
                    int fa;
                    int r;
                    int m;

                    stream_slot_models(sl, &f, &n, &fa, &r);
                    for (m = f; m < f + n + fa; m++) {
                        const Bound *bd;
                        double a;

                        bd = &sc->bounds[m];
                        a = 4.0 * (double)bd->ex * (double)bd->ez;
                        if (m < f + n) {
                            near_area += a;
                            near_n++;
                        } else {
                            far_area += a;
                            far_n++;
                            if (sc->models[m].mesh->tris[0].slot < level.nimages
                                && level.images[sc->models[m].mesh->tris[0].slot]
                                && level.images[sc->models[m].mesh->tris[0].slot]->width == 128) {
                                if (!towns) {
                                    check_far_bake(level.images[sc->models[m].mesh->tris[0].slot], level.palette);
                                    write_ppm(level.images[sc->models[m].mesh->tris[0].slot],
                                              level.palette, "build/far0.ppm");
                                }
                                towns++;
                            }
                        }
                    }
                }
                printf("stream: near ground %d quads %.0f units², far %d quads %.0f units², %d baked\n",
                       near_n, near_area, far_n, far_area, towns);
                check_expect(near_area > 0.0 && far_area == near_area && far_n * 8 < near_n && towns > 10,
                             "the far ground does not cover the near ground's square, or is not fewer quads");
            }
            /* Cut chunk by chunk as they came, the pools are what cutting them all at once gives. */
            {
                int before;

                before = light_decal_total();
                light_build(&level.scene);
                settle(&cam);
                check_expect(light_decal_total() == before,
                             "the lamps cut as their chunks came differ from the lamps cut all at once");
            }
        }
    }
    /* East 40 chunks, out of Daggerfall and on, 512 units a frame. */
    under = 1;
    for (step = 0; step < 40 * 8; step++) {
        cam.x += 512.0f;
        settle(&cam);
        if (under && !ground_under(&level.scene, cam.x, cam.z)) {
            printf("stream: no ground at step %d, local %.0f %.0f\n", step, cam.x, cam.z);
            under = 0;
        }
    }
    {
        int far;

        stream_pools(&far);
        check_expect(!far, "a lamp's pool did not move with the origin");
    }
    stream_stats(&loaded, &waiting, &filling, &shifts);
    stream_world(cam.x, cam.z, &wx, &wz);
    wild_here(&cam, &px, &py);
    printf("stream: 40 chunks east, %d loaded, %d shifts, local x %.0f, world %.0f, pixel %d %d, ground under all the way %d\n",
           loaded, shifts, cam.x, wx, px, py, under);
    {
        int slots;
        int in_ram;
        int held;
        int meshes;
        df_u32 ram;
        df_u32 mesh_ram;

        wres_stats(&slots, &in_ram, &ram, &held, &meshes, &mesh_ram);
        printf("stream: %d picture slots, %d in RAM (%u KB, %d held), %d meshes (%u KB), files %u KB, decals %d\n",
               slots, in_ram, (unsigned int)(ram / 1024u), held, meshes, (unsigned int)(mesh_ram / 1024u),
               (unsigned int)(texture_cache_bytes() / 1024u), light_decal_total());
        check_expect(ram <= WRES_PICTURE_RAM + 2u * 1024u * 1024u && texture_cache_bytes() <= 5u * 1024u * 1024u,
                     "the stream's pictures or files passed their RAM caps");
    }
    check_expect(under, "a walk east lost the ground under the camera");
    /* The 5 x 5 round the camera, and the column behind it kept one ring longer. */
    check_expect(loaded == 30 && waiting == 0 && shifts >= 2
                 && cam.x < (float)(STREAM_CHUNK * (STREAM_REBASE + 1)),
                 "the stream did not keep its ring and the ring behind, or the origin did not follow the camera");
    check_expect(wx == wx0 + 40.0 * STREAM_CHUNK && wz == wz0 && px == 212 && py == 213,
                 "the camera's world position drifted as the origin moved");
    /* The land east of Daggerfall: hills, its tiles, its flora, few triangles. */
    {
        const Scene *sc;
        int near_tris;
        int far_tris;
        int near_max;
        int far_max;
        int chunks;
        int flora;
        int sl;
        float lo;
        float hi;

        sc = &level.scene;
        near_tris = far_tris = near_max = far_max = chunks = flora = 0;
        lo = 1.0e9f;
        hi = -1.0e9f;
        for (sl = 0; sl < STREAM_SLOTS; sl++) {
            int f;
            int n;
            int fa;
            int r;
            int m;
            int nt;
            int ft;

            stream_slot_models(sl, &f, &n, &fa, &r);
            if (n + fa + r < 1) {
                continue;
            }
            chunks++;
            nt = ft = 0;
            for (m = f; m < f + n; m++) {
                nt += sc->models[m].mesh ? sc->models[m].mesh->ntris : 0;
                if (sc->models[m].mesh) {
                    lo = sc->bounds[m].cy - sc->bounds[m].ey < lo ? sc->bounds[m].cy - sc->bounds[m].ey : lo;
                    hi = sc->bounds[m].cy + sc->bounds[m].ey > hi ? sc->bounds[m].cy + sc->bounds[m].ey : hi;
                }
            }
            for (m = f + n; m < f + n + fa; m++) {
                ft += sc->models[m].mesh ? sc->models[m].mesh->ntris : 0;
            }
            near_tris += nt;
            far_tris += ft;
            near_max = nt > near_max ? nt : near_max;
            far_max = ft > far_max ? ft : far_max;
        }
        for (sl = 0; sl < sc->nsprites; sl++) {
            flora += sc->sprites[sl].w > 0.0f && sc->sprites[sl].sight > 0;
        }
        printf("stream: the land east: %d chunks, near %d triangles (at most %d a chunk), far %d (at most %d), "
               "%d flora, ground y %.0f..%.0f\n",
               chunks, near_tris, near_max, far_tris, far_max, flora, lo, hi);
        /* The console's flora switches: off, a share by rank, a nearer sight; no reload. */
        {
            static int vis[4096];
            int counts[5];
            int q;

            for (q = 0; q < 5; q++) {
                int v;
                int k;

                scene_set_flora(q != 3);
                scene_set_flora_density(q == 0 ? SCENE_FLORA_DENSITY : (q == 1 ? 100 : (q == 2 ? 0 : 100)));
                scene_set_flora_sight(q == 4 ? 512 : 0);
                counts[q] = 0;
                /* Round the camera, to the far clip the stream was opened for; no cells from another test. */
                scene_set_limits(8192.0f, 0);
                scene_set_occlude(0);
                for (k = 0; k < 4; k++) {
                    Camera look;
                    int j;

                    camera_set(&look, cam.x, cam.y, cam.z, (float)k * (DF_TAU / 4.0f), -0.3f);
                    v = scene_visible_sprites(sc, &look, vis, 4096);
                    for (j = 0; j < v; j++) {
                        counts[q] += sc->sprites[vis[j]].sight > 0;
                    }
                }
                scene_set_limits(DF_FAR, 1);
                scene_set_occlude(1);
            }
            scene_set_flora(1);
            scene_set_flora_density(SCENE_FLORA_DENSITY);
            scene_set_flora_sight(0);
            printf("stream: flora in view: %d at the default, %d at 100%%, %d at 0%%, %d off, %d within 512\n",
                   counts[0], counts[1], counts[2], counts[3], counts[4]);
            check_expect(counts[1] > counts[0] && counts[0] > 0 && counts[2] == 0 && counts[3] == 0
                         && counts[4] < counts[1],
                         "the flora switches did not hide and show the flora");
        }
        check_expect(chunks == 30 && near_max > 0 && near_max <= 256 && far_max > 0 && far_max <= 24
                     && near_tris < chunks * 160 && flora > chunks * 4 && hi - lo > 100.0f,
                     "the land east of Daggerfall is not hills of few triangles with flora on them");
    }
    /* Into another climate, a jump east: its sky and weather odds come with the camera. */
    {
        int serial;
        int to;

        serial = level.sky_serial;
        for (to = 213; to < WORLDMAP_W && (worldmap_climate(to, 213) == CLIMATE_WOODLANDS
                                           || climate_family(worldmap_climate(to, 213)) < 0); to++) {
        }
        check_expect(to < WORLDMAP_W, "no other climate east of Daggerfall");
        cam.x += (float)((to - 212) * WORLDMAP_BLOCKS * STREAM_CHUNK);
        settle(&cam);
        wild_here(&cam, &px, &py);
        printf("stream: east to pixel %d %d, climate %d, sky %d, sky changes %d\n", px, py,
               worldmap_climate(px, py), level.sky ? level.sky->index : -1, level.sky_serial - serial);
        check_expect(px == to && level.sky_serial > serial && level.sky
                     && level.sky->index == skyfile_index(worldmap_climate(px, py), clock_season()),
                     "the sky did not follow the camera into another climate");
    }
    /* Past the meshes' cap, the stream starts again round the camera: every mesh read again. */
    {
        int meshes0;
        int meshes1;
        df_u32 ram0;
        df_u32 ram1;

        wres_stats(0, 0, 0, 0, &meshes0, &ram0);
        check_expect(!wild_crowded(), "a short walk passed the meshes' cap");
        wild_restart(&cam);
        wres_stats(0, 0, 0, 0, &meshes1, &ram1);
        printf("stream: restarted: meshes %d (%u KB) before, %d (%u KB) after\n",
               meshes0, (unsigned int)(ram0 / 1024u), meshes1, (unsigned int)(ram1 / 1024u));
        check_expect(stream_missing(STREAM_RADIUS_MAX) == 0 && ground_under(&level.scene, cam.x, cam.z)
                     && meshes1 <= meshes0 && ram1 <= ram0,
                     "a restart did not load the radius again with the meshes it needs");
    }
    /* The season turns: the chunks load again in its pictures, the camera's ring at once. */
    {
        int was;
        int winter_ground;
        int k;

        was = clock_season();
        clock_set_season(was == CLOCK_WINTER ? CLOCK_SUMMER : CLOCK_WINTER);
        check_expect(wild_season_turned(), "the stream did not see the season turn");
        wild_reseason(&cam);
        winter_ground = 0;
        for (k = 0; k < level.scene.nmodels; k++) {
            const Instance *in;

            in = &level.scene.models[k];
            if (in->mesh && in->mesh->ntris > 0) {
                int file;
                int record;

                /* The land's tiles are the ground archive's, in winter its snowy one (x03). */
                if (wres_picture((int)in->mesh->tris[0].slot, &file, &record) && file % 100 == 3) {
                    winter_ground++;
                }
            }
        }
        check_expect(!wild_season_turned() && stream_missing(STREAM_RADIUS_MAX) == 0
                     && ground_under(&level.scene, cam.x, cam.z)
                     && (clock_season() == CLOCK_WINTER) == (winter_ground > 0),
                     "the season's turn did not load the whole radius again in its pictures");
        clock_set_season(was);
    }
    /*
     * A run far past the budget (1000 units a frame, a step of filling a
     * frame): the chunk under the camera, and the next within 256 of an
     * edge, is loaded at once whenever the filling has not got there.
     */
    {
        double rx;
        double rz;
        int outran;

        /* From here, and back after: the tests after it start where the walk ended. */
        stream_world(cam.x, cam.z, &rx, &rz);
        outran = stream_outran();
        under = 1;
        for (step = 0; step < 60; step++) {
            cam.x += 1000.0f;
            wild_update(&cam, 0.0f);
            under = under && ground_under(&level.scene, cam.x, cam.z)
                && ground_under(&level.scene, cam.x + 255.0f, cam.z);
        }
        printf("stream: a run of 60000 units, the camera's chunk loaded at once %d times, ground under all the way %d\n",
               stream_outran() - outran, under);
        check_expect(under && stream_outran() > outran, "a run past the stream's filling fell off its edge");
        stream_local(rx, rz, &cam.x, &cam.z);
        settle(&cam);
    }
    /*
     * A run on a slant the filling cannot quite keep up with (180 units
     * a frame, a step of filling a frame; docs/streaming.md, The budget).
     * The loading is aimed a chunk ahead of the camera's motion, so the
     * chunk about to be stepped onto is the one being filled: taken in
     * the rings' loop order, from one corner, the same run loaded the
     * camera's chunk at once, whole, 20 times; aimed, once.
     */
    {
        double rx;
        double rz;
        int outran;

        stream_world(cam.x, cam.z, &rx, &rz);
        outran = stream_outran();
        under = 1;
        for (step = 0; step < 500; step++) {
            cam.x += 150.0f;
            cam.z += 100.0f;
            wild_update(&cam, 0.0f);
            under = under && ground_under(&level.scene, cam.x, cam.z);
        }
        printf("stream: a run of 500 frames on a slant, the camera's chunk loaded at once %d times, ground under all the way %d\n",
               stream_outran() - outran, under);
        check_expect(under, "a run on a slant fell off the stream's edge");
        check_expect(stream_outran() - outran <= 5, "the stream does not load ahead of the camera's motion");
        stream_local(rx, rz, &cam.x, &cam.z);
        settle(&cam);
    }
    /*
     * The pictures' slots all taken (docs/gaps-to-fix.md: a session of
     * hours across climates with no door opened), filled here by hand
     * with pictures nothing holds, as SUPER BUG FIXER's probe did: full,
     * a chunk after had no ground. The stream says it is crowded while
     * slots are still free, which the game asks each frame
     * (travel_must_reload, LEVELFALL alike); its restart gives back every
     * slot nothing holds, a held picture keeps its number and its pixels,
     * and a walk on, asking as the game does, keeps its ground.
     */
    {
        const Image *kept_img;
        int kept;
        int file;
        int record;
        int slots;
        int crowded_free;
        int full;
        int restarts;
        int f;
        int r;
        int k;

        kept = -1;
        for (k = 0; k < level.scene.nmodels && kept < 0; k++) {
            const Mesh *mesh;

            /* A face's picture read from a file (a far chunk's ground is made, and has no record). */
            mesh = level.scene.models[k].mesh;
            if (mesh && mesh->ntris > 0 && mesh->tris[0].slot != SLOT_NONE
                && wres_picture((int)mesh->tris[0].slot, &file, &record)) {
                kept = (int)mesh->tris[0].slot;
            }
        }
        check_expect(kept >= 0 && wres_acquire(kept),
                     "the stream has no picture of its own to hold");
        kept_img = wres_image(kept);
        crowded_free = -1;
        full = 0;
        for (f = 1; f < 512 && !full; f++) {
            for (r = 0; r < 64 && !full; r++) {
                full = wres_slot(f, r, WRES_SPRITE) < 0;
                if (crowded_free < 0 && wild_crowded()) {
                    wres_stats(&slots, 0, 0, 0, 0, 0);
                    crowded_free = WRES_PICTURES - slots;
                }
            }
        }
        printf("stream: the pictures' slots crowded with %d free, full %d\n", crowded_free, full);
        check_expect(full && crowded_free > 0 && crowded_free < WRES_SLOTS_SPARE && wild_crowded(),
                     "the stream did not say it was crowded before its pictures' slots were all taken");
        wild_restart(&cam);
        wres_stats(&slots, 0, 0, 0, 0, 0);
        printf("stream: restarted for the pictures: %d slots in use\n", slots);
        check_expect(!wild_crowded() && slots < WRES_PICTURES - WRES_SLOTS_SPARE
                     && stream_missing(STREAM_RADIUS_MAX) == 0 && ground_under(&level.scene, cam.x, cam.z),
                     "a restart did not give back the slots nothing held, or did not load the radius again");
        check_expect(wres_slot(file, record, WRES_WALL) == kept && wres_image(kept) == kept_img,
                     "a restart moved or freed a picture held through it");
        /* East 16 chunks more, restarting whenever the stream asks, as the game does. */
        under = 1;
        restarts = 0;
        for (step = 0; step < 16 * 8; step++) {
            cam.x += 512.0f;
            settle(&cam);
            if (wild_crowded()) {
                wild_restart(&cam);
                restarts++;
            }
            under = under && ground_under(&level.scene, cam.x, cam.z);
        }
        printf("stream: 16 chunks east after the restart, %d restarts more, ground under all the way %d\n",
               restarts, under);
        check_expect(under && restarts == 0 && stream_missing(STREAM_RADIUS_MAX) == 0,
                     "a walk after the pictures' restart lost the ground under the camera");
        wres_release(kept);
    }
    wild_close();
    /* BLOCKS.BSA, ARCH3D.BSA and MAPS.BSA's keep, held for the session, closed under the temp heap they were opened in, and so given back (bsa_close). */
    check_expect(bsa_kept() == archives_kept, "the stream's archives were closed under another heap than they were opened on, and kept");
    check_wres(level.palette);
    mem_temp_end();
}

static void check_sound_town(const World *town)
{
    static df_i16 buf[11025 * 8 * 2];
    const Soundscape *sc;
    Level tl;
    Camera cam;
    double quiet;
    double storm;
    int frames;
    int kind;
    int ok;

    world_as_level(town, &tl);
    sc = world_soundscape(town);
    {
        int animals;
        int k;

        animals = 0;
        for (k = 0; k < world_emitter_count(town); k++) {
            animals += world_emitter_at(town, k)->every > 0.0f;
        }
        printf("farm emitters %d, animals %d\n", world_emitter_count(town), animals);
    }
    check_expect(sc && sc->kind == SCAPE_TOWN && sc->rain && sc->night && sc->wind
                 && sc->nthunder == 3 && sc->nday == 2,
                 "the farm's soundscape lacks rain, crickets, wind, thunder or birds");
    ok = 1;
    for (kind = 0; sc && kind < WEATHER_KINDS; kind++) {
        int night;
        int index;

        for (night = 0; night < 2; night++) {
            for (index = 0; index < 40; index++) {
                Soundscape probe;
                Song song;
                const char *name;

                probe = *sc;
                probe.index = index;
                name = probe.song(&probe, kind, night);
                mem_zero(&song, sizeof(song));
                if (!name || !hmi_load(name, 0, &song)) {
                    printf("no song for weather %d night %d: %s\n", kind, night, name ? name : "-");
                    ok = 0;
                }
            }
        }
    }
    check_expect(ok, "a playlist names a song MIDI.BSA does not have");
    world_start(town, &cam.x, &cam.y, &cam.z, &cam.yaw, &cam.pitch);
    sound_stop_all();
    weather_set(WEATHER_SUNNY);
    frames = run_sound(&tl, &cam, 0.0f, 0, 1.0f, buf, 11025 * 8);
    quiet = rms_of(buf, frames);
    weather_set(WEATHER_THUNDER);
    frames = run_sound(&tl, &cam, 0.0f, 30, 7.0f, buf, 11025 * 8);
    storm = rms_of(buf, frames);
    printf("farm sound: sunny rms %.0f, storm rms %.0f, song %s\n", quiet, storm, music_name());
    check_expect(storm > quiet + 100.0, "a thunderstorm is not louder than a sunny day");
    write_wav("build/snd1.wav", buf, frames);
    weather_set(WEATHER_SUNNY);
    sound_stop_all();
    music_stop();
}

static void check_moons(void)
{
    float d[3], e[3];
    unsigned long m;
    int up, any_low;

    /* FALL.EXE and the UESP calendar: Masser full on day 1820, Secunda on day 1824; Masser four days ahead. */
    check_expect(moon_phase(MOON_MASSER,1820u) == 0 && moon_phase(MOON_SECUNDA,1824u) == 0, "moons: full on days 1820 (Masser) and 1824 (Secunda)");
    check_expect(moon_phase(MOON_MASSER,0u) == 4 && moon_phase(MOON_SECUNDA,0u) == 0 && moon_phase(MOON_SECUNDA,32u) == 0, "moons: phases at day 0 or the 32-day cycle");
    check_expect(moon_frame(0) == 8 && moon_frame(16) == 24 && moon_frame(24) == 0 && moon_frame(31) == 7, "moons: frame of a phase (full is the art's 8, new its 24)");
    check_expect(moon_file(MOON_SECUNDA)[5] == '0' && moon_file(MOON_MASSER)[5] == '1', "moons: Secunda is MOON00, Masser MOON01");
    /* Two days of it: a unit vector at every minute, up for part of the day and under the land for the rest. */
    up = 0; any_low = 0;
    for (m = 0; m < 2u*(unsigned long)CLOCK_DAY; m += 7u) {
        moon_direction(MOON_MASSER,m,d);
        check_expect(d[0]*d[0]+d[1]*d[1]+d[2]*d[2] > 0.999f && d[0]*d[0]+d[1]*d[1]+d[2]*d[2] < 1.001f, "moons: direction is not a unit vector");
        if (d[1] > 0) { up++; } else { any_low = 1; }
    }
    check_expect(up > 0 && any_low, "moons: Masser never rises or never sets");
    /* Each moon's path lies to its own side of the sun's plane, Masser opposite Secunda. */
    {
        Daylight noon;
        float dn, en;

        daylight_at(720.0f,&noon);
        moon_direction(MOON_MASSER,100u,d); moon_direction(MOON_SECUNDA,100u,e);
        /* Along the plane's normal (east crossed with the noon sun): about 7 degrees, 1000 of 8192. */
        dn = -noon.kz*d[1]+noon.ky*d[2]; en = -noon.kz*e[1]+noon.ky*e[2];
        check_expect(dn < -0.1f && dn > -0.13f && en > 0.1f && en < 0.13f, "moons: Masser and Secunda are not 7 degrees either side of the sun's plane");
    }
    /*
     * Ours: a turn a day, tied to the night. Masser is on the east horizon half its time up before its high minute,
     * climbing; at its high minute it stands highest, the same every day; half its time up after, on the west horizon.
     */
    {
        unsigned long high = (unsigned long)MASSER_HIGH_MINUTE, half_up = (unsigned long)(MASSER_UP_MINUTES*0.5f), day = (unsigned long)CLOCK_DAY;
        float top[3], next[3];

        moon_direction(MOON_MASSER,high-half_up,d); moon_direction(MOON_MASSER,high-half_up+100u,e);
        check_expect(d[0] > 0.9f && d[1] < 0.2f && d[1] > -0.2f && e[1] > d[1], "moons: Masser does not rise in the east (+x), as the sun, half its time up before its high minute");
        moon_direction(MOON_MASSER,high,top); moon_direction(MOON_MASSER,high+half_up,e);
        check_expect(top[1] > 0.75f && top[0] > -0.05f && top[0] < 0.05f && e[0] < -0.9f, "moons: the arc does not run east, high at the high minute, west");
        moon_direction(MOON_MASSER,high-60u,d); moon_direction(MOON_MASSER,high+60u,e);
        check_expect(d[1] < top[1] && e[1] < top[1], "moons: Masser is not highest at its high minute");
        moon_direction(MOON_MASSER,high+7u*day,next);
        check_expect(next[0] == top[0] && next[1] == top[1] && next[2] == top[2], "moons: Masser is not in the same place at the same minute of another day");
        /* By day it passes under the land: at noon Masser is below the horizon. */
        moon_direction(MOON_MASSER,day/2u,d);
        check_expect(d[1] < 0, "moons: Masser is not under the land at noon");
    }
    /* Secunda follows Masser: it stands highest later, by a lag between its least and its most, a whole wave in SECUNDA_LAG_DAYS. */
    {
        unsigned long day = (unsigned long)CLOCK_DAY, wave = SECUNDA_LAG_DAYS*day, n, at, least = wave, most = 0;
        float best;

        for (n = 0; n < SECUNDA_LAG_DAYS*2u; n++) {
            /* The minute of this night Secunda stands highest, as minutes after Masser's. */
            best = -1.0f; at = 0;
            for (m = 0; m < 240u; m++) {
                moon_direction(MOON_SECUNDA,n*day+(unsigned long)MASSER_HIGH_MINUTE+m,d);
                if (d[1] > best) { best = d[1]; at = m; }
            }
            if (at < least) { least = at; }
            if (at > most) { most = at; }
            check_expect(best > 0.9f, "moons: Secunda does not climb higher than Masser's side of the plane allows");
        }
        check_expect(least >= (unsigned long)SECUNDA_LAG_LEAST && most <= (unsigned long)SECUNDA_LAG_MOST+1u && most-least > (unsigned long)(SECUNDA_LAG_MOST-SECUNDA_LAG_LEAST)/2u,
                     "moons: Secunda's lag behind Masser does not wander between its least and its most");
        moon_direction(MOON_SECUNDA,100u,d); moon_direction(MOON_SECUNDA,100u+wave,e);
        check_expect(d[0] == e[0] && d[1] == e[1] && d[2] == e[2], "moons: Secunda is not in the same place a whole wave of its lag later");
        /* No step anywhere in the wave: a minute moves a moon by less than a degree, also across midnight and the wave's end. */
        for (m = 1; m <= wave+day; m++) {
            float step;

            moon_direction(MOON_SECUNDA,m-1u,d); moon_direction(MOON_SECUNDA,m,e);
            step = (d[0]-e[0])*(d[0]-e[0])+(d[1]-e[1])*(d[1]-e[1])+(d[2]-e[2])*(d[2]-e[2]);
            if (step > 0.0003f) { check_expect(0, "moons: Secunda jumps between two minutes"); break; }
        }
    }
    check_expect(moon_sky_open(1,WEATHER_SUNNY) && moon_sky_open(1,WEATHER_CLOUDY) && !moon_sky_open(1,WEATHER_FOG) && !moon_sky_open(1,WEATHER_RAIN) && !moon_sky_open(0,WEATHER_SUNNY), "moons: shown by night under a sunny or cloudy sky only");
}

static void check_skies(void)
{
    static df_u8 morning[SKY_W * SKY_H];
    static df_u8 evening[SKY_W * SKY_H];
    static df_u8 half[512];
    df_u8 rgb[768];
    df_u8 rgb2[768];
    Sky sky;
    VfsFile *f;
    int same;
    int k;

    check_expect(skyfile_index(CLIMATE_WOODLANDS, SEASON_SUMMER) == 18
                 && skyfile_index(CLIMATE_DESERT, SEASON_FALL) == 8
                 && skyfile_index(CLIMATE_MOUNTAIN, SEASON_WINTER) == 3
                 && skyfile_index(CLIMATE_SWAMP, SEASON_SPRING) == 25,
                 "a climate draws the wrong sky file");
    {
        df_u8 odds[WEATHER_KINDS];
        int total;
        int k;

        /* The Chronicles' table: woodlands in winter snow, deserts in summer never rain. */
        forecast_odds(CLIMATE_WOODLANDS, SEASON_WINTER, odds);
        total = 0;
        for (k = 0; k < WEATHER_KINDS; k++) {
            total += odds[k];
        }
        check_expect(total == 100 && odds[WEATHER_SNOW] == 25, "woodland winter odds are not the table's");
        forecast_odds(CLIMATE_DESERT, SEASON_SUMMER, odds);
        check_expect(odds[WEATHER_SUNNY] == 85 && odds[WEATHER_RAIN] == 0 && odds[WEATHER_SNOW] == 0,
                     "the summer desert can rain");
    }
    check_expect(skyfile_frame(360.0f) == 0 && skyfile_frame(720.0f) == 32
                 && skyfile_frame(1079.0f) == 63 && skyfile_frame(480.0f) == 20,
                 "the sky frames do not follow the hour");
    skyfile_open(CLIMATE_WOODLANDS, SEASON_SUMMER, &sky);
    /* Keys are the file times 128 plus the frame; 64 is the night picture. */
    check_expect(sky.pick(&sky, 120.0f, WEATHER_SKY_CLEAR) == 18 * 128 + 64
                 && sky.pick(&sky, 1080.0f, WEATHER_SKY_CLEAR) == 18 * 128 + 64
                 && sky.pick(&sky, 720.0f, WEATHER_SKY_CLEAR) == 18 * 128 + 32 && sky.night == 2,
                 "night is not its own picture");
    check_expect(sky.pick(&sky, 720.0f, WEATHER_SKY_RAIN) == 20 * 128 + 32
                 && sky.pick(&sky, 720.0f, WEATHER_SKY_OVERCAST) == 21 * 128 + 32
                 && sky.pick(&sky, 720.0f, WEATHER_SKY_SNOW) == 22 * 128 + 32
                 && sky.pick(&sky, 120.0f, WEATHER_SKY_RAIN) == 20 * 128,
                 "bad weather does not draw the climate's rain or snow sky, frame 0 at night");
    check_expect(sky.read(&sky, 21 * 128 + 31, morning, rgb), "SKY21.DAT did not read");
    check_expect(sky.read(&sky, 18 * 128 + 20, morning, rgb) && sky.read(&sky, 18 * 128 + 43, evening, rgb2),
                 "SKY18.DAT frame 20 did not read");
    /* Record 1, frame 20, row 100: the eastern half, columns 0..511 in the morning. */
    f = vfs_open("SKY18.DAT");
    check_expect(f && vfs_read_at(f, 32u * 776u + 32u * 16384u + 112640u * 52u + 100u * 512u, half, 512)
                 && vfs_read_at(f, 20u * 776u + 8u, rgb2, 768),
                 "SKY18.DAT is not there");
    if (f) {
        vfs_close(f);
    }
    same = 1;
    for (k = 0; k < 768; k++) {
        same = same && rgb[k] == rgb2[k];
    }
    check_expect(same, "the sky palette is not frame 20's, after its 8-byte header");
    same = 1;
    for (k = 0; k < 512; k++) {
        same = same && morning[100 * SKY_W + k] == half[k]
            && evening[100 * SKY_W + 512 + k] == half[k];
    }
    check_expect(same, "the eastern half is not first in the morning and second in the evening");
    check_expect(sky.read(&sky, 18 * 128 + 64, morning, rgb) && morning[219 * SKY_W] == morning[218 * SKY_W]
                 && morning[10 * SKY_W + 5] == morning[10 * SKY_W + 517],
                 "the night picture does not fill both halves and the last row");
    /*
     * A piece a call (read_part, a frame each as the hour turns): the
     * same picture and palette as read at once, a morning's and an
     * evening's (its halves swapped); a night's in both halves and its
     * last row, under its palette (its stars fall anew each read).
     */
    {
        static const int keys[3] = { 18 * 128 + 20, 18 * 128 + 43, 18 * 128 + 64 };
        int n;
        int r;
        int part;

        for (n = 0; n < 3; n++) {
            same = sky.read(&sky, keys[n], morning, rgb);
            part = 0;
            do {
                r = sky.read_part(&sky, keys[n], part++, evening, rgb2);
            } while (r > 0 && part < 64);
            same = same && r == 0 && part <= 10;
            for (k = 0; same && k < 768; k++) {
                same = rgb[k] == rgb2[k];
            }
            if (n < 2) {
                for (k = 0; same && k < SKY_W * SKY_H; k++) {
                    same = morning[k] == evening[k];
                }
            } else {
                same = same && evening[219 * SKY_W] == evening[218 * SKY_W];
            }
            check_expect(same, "the sky read a piece a call is not the picture read at once");
        }
    }
}

/* Pictures the hold's creatures wear, by slot. */
static df_u8 g_worn[1024];

/*
 * How many lights report decals they do not have. The draw pass trusts
 * light_box and light_decals and walks what they report, so a light
 * halfway through its cut must report nothing yet (docs/lighting.md).
 * hostcheck never draws, so this asks what the draw pass would ask.
 */
static int lights_misreporting(void)
{
    int wrong;
    int i;

    wrong = 0;
    for (i = 0; i < light_count(); i++) {
        const Decal *decals;
        float cx, cy, cz, ex, ey, ez;
        int count;
        int has_box;

        count = light_decals(i, &decals);
        has_box = light_box(i, &cx, &cy, &cz, &ex, &ey, &ez);
        if (count > 0 && (!decals || !light_corners_of(i))) {
            wrong++;
        } else if (has_box && count < 1) {
            wrong++;
        }
    }
    return wrong;
}

/*
 * A streamed dungeon's lights keep their shadows (docs/streaming.md,
 * Dungeons): the hold by block cuts the very decals the hold loaded
 * whole does, rays and all; and with no budget at all, a face a call,
 * the cut goes on across calls and comes out the same. Between those
 * calls the draw pass may run, so every light must be safe to draw then.
 */
static void check_dungeon_lights(void)
{
    Dungeon hold;
    World *whole;
    Level wl;
    Level sl;
    Camera cam;
    float x, y, z, yaw, pitch;
    int want;
    int got;
    int calls;
    int lights;
    int misreported;
    int archives_kept;
    int i;

    keep_clear();
    whole = world_load();
    if (!whole || !dungeon_load(&hold)) {
        check_expect(0, "dungeon lights: the hold did not load");
        return;
    }
    world_as_level(whole, &wl);
    want = light_build(&wl.scene);
    archives_kept = bsa_kept();
    if (!dunstream_open(&hold, &sl, &x, &y, &z, &yaw, &pitch)) {
        check_expect(0, "dungeon lights: the hold's stream did not open");
        return;
    }
    camera_set(&cam, x, y, z, yaw, pitch);
    dunstream_fill(&cam);
    got = light_decal_total();
    /* Again, every light, with no time at all: a face a call. */
    light_build(&sl.scene);
    lights = light_stream_pending();
    calls = 0;
    misreported = 0;
    for (i = 0; i < 2000000 && light_stream_pending() > 0; i++) {
        light_stream_service(0.0f);
        calls++;
        misreported += lights_misreporting();
    }
    printf("dungeon lights: the hold whole %d decals, by block %d, again a face a call %d (%d calls for %d queued)\n",
           want, got, light_decal_total(), calls, lights);
    printf("dungeon lights: %d lights misreported their decals between those calls\n", misreported);
    check_expect(misreported == 0, "dungeon lights: a light halfway through its cut reported decals it does not have");
    check_expect(want > 0 && got == want, "dungeon lights: the hold by block does not cut the whole hold's decals");
    check_expect(light_decal_total() == want && calls > lights,
                 "dungeon lights: cut a face a call, the hold's decals came out otherwise, or not across calls");
    dunstream_close();
    /* The stream's BLOCKS.BSA and ARCH3D.BSA, held while it was open, closed under the heap they were opened in, and so given back. */
    check_expect(bsa_kept() == archives_kept, "dungeon lights: the stream's archives were closed under another heap than they were opened on, and kept");
    keep_clear();
}

/*
 * A sound's line through the streamed hold (docs/sound.md, Through walls):
 * the floor under the eye stops a line going down, the room's own air does
 * not stop a short one going up, and a line shorter than it stops short of
 * is never blocked.
 */
static void check_dungeon_lines(const Scene *scene, const Camera *cam)
{
    float eye[3];
    float below[3];
    float above[3];

    eye[0] = below[0] = above[0] = cam->x;
    eye[1] = cam->y;
    eye[2] = below[2] = above[2] = cam->z;
    below[1] = cam->y - 400.0f;
    above[1] = cam->y + 8.0f;
    check_expect(scene_line_blocked(scene, eye, below, 16.0f), "dungeon lines: a line through the hold's floor was not blocked");
    check_expect(!scene_line_blocked(scene, eye, above, 0.0f), "dungeon lines: a short line in the hold's air was blocked");
    check_expect(!scene_line_blocked(scene, eye, below, 500.0f), "dungeon lines: a line shorter than its stop was blocked");
}

/*
 * The playtest's two reports on the hold's rising platform, mover index
 * lift of the streamed scene: a body stood on it is carried to the top,
 * and once up, it still draws when looked at from below it.
 */
static void check_platform(const Scene *scene, int lift)
{
    static int order[DRAW_VIS_MAX];
    const Mover *m;
    Bound start;
    Body body;
    Camera cam;
    float top;
    int visible;
    int n;
    int i;

    m = &scene->movers[lift];
    if (!instance_world_box(m->inst, &start)) {
        check_expect(0, "dungeon movers: the platform has no box");
        return;
    }
    top = start.cy + start.ey;
    body_init(&body, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    /* A high jump reaches the chair back during descent. Finish the drop
     * along its edge and find the seat, 20 above the platform. */
    body_place(&body, start.cx - start.ex - 50.0f, top - 36.0f, start.cz);
    for (i = 0; i < 3; i++) {
        body_step(&body, scene, 0.0f, 0.0f, 1.0f / 30.0f);
    }
    check_expect(body_jump(&body, 240.0f), "dungeon movers: jump toward the throne starts on the room floor");
    for (i = 0; i < 60 && !body.grounded; i++) {
        body_step(&body, scene, 200.0f / 30.0f, 0.0f, 1.0f / 30.0f);
    }
    check_expect(body.grounded && check_near(body.feet[1], top + 20.0f, 0.1f),
                 "dungeon movers: a high jump lands on the throne seat along its back");

    /* Toward its near edge: the throne stands on the far half of it. */
    body_place(&body, start.cx - start.ex * 0.66f, top, start.cz);
    for (i = 0; i < 5; i++) {
        body_step(&body, scene, 0.0f, 0.0f, 1.0f / 30.0f);
    }
    mover_start(scene, lift);
    for (i = 0; i < 30.0f * m->secs + 10.0f; i++) {
        body_step(&body, scene, 0.0f, 0.0f, 1.0f / 30.0f);
        mover_step(scene, 1.0f / 30.0f);
    }
    printf("dungeon movers: the platform rose from %d to %d, a body on it to %d\n", df_iround(top),
           df_iround(m->inst->y - start.cy + top), df_iround(body.feet[1]));
    check_expect(df_absf(body.feet[1] - (top + m->ty)) < 1.0f, "dungeon movers: a body stood on the hold's platform was not carried up");
    /* Under it, raised, looking up: the box it started in is behind the eye. */
    camera_set(&cam, start.cx, start.cy - start.ey + m->ty - 60.0f, start.cz, 0.0f, 1.4f);
    n = scene_visible_models(scene, &cam, order, DRAW_VIS_MAX);
    visible = 0;
    for (i = 0; i < n; i++) {
        visible |= order[i] == m->model;
    }
    check_expect(visible, "dungeon movers: the raised platform is culled when looked at from below");
}

/*
 * A streamed block's movers (docs/interact.md, Its box): the cull and the
 * collision gather read Scene.bounds, so a model that moves must have its
 * whole sweep there. With only its start pose, a platform that rose was
 * walked through, and looked for by the cull where it had been.
 */
static void check_dungeon_movers(void)
{
    Dungeon hold;
    Level level;
    Camera cam;
    float x, y, z, yaw, pitch;
    float lift_half;
    int checked;
    int short_boxes;
    int lift;
    int i;

    keep_clear();
    if (!dungeon_load(&hold) || !dunstream_open(&hold, &level, &x, &y, &z, &yaw, &pitch)) {
        check_expect(0, "dungeon movers: the hold's stream did not open");
        return;
    }
    camera_set(&cam, x, y, z, yaw, pitch);
    dunstream_fill(&cam);
    checked = 0;
    short_boxes = 0;
    lift = -1;
    lift_half = 0.0f;
    for (i = 0; i < level.scene.nmovers; i++) {
        const Mover *m;
        const Bound *b;
        Bound sweep;

        m = &level.scene.movers[i];
        if (!m->inst || !mover_sweep(m, &sweep)) {
            continue;
        }
        checked++;
        b = &level.scene.bounds[m->model];
        if (df_absf(sweep.cx - b->cx) + sweep.ex > b->ex + 0.5f || df_absf(sweep.cy - b->cy) + sweep.ey > b->ey + 0.5f
            || df_absf(sweep.cz - b->cz) + sweep.ez > b->ez + 0.5f) {
            short_boxes++;
        }
        /* The throne room's platform: the widest thing that goes up. */
        if (m->ty > 0.0f && (lift < 0 || sweep.ex > lift_half)) {
            lift = i;
            lift_half = sweep.ex;
        }
    }
    printf("dungeon movers: %d movers, %d boxes short of their sweep\n", checked, short_boxes);
    check_expect(checked > 0 && short_boxes == 0, "dungeon movers: a streamed mover's box does not hold its whole sweep");
    check_expect(lift >= 0, "dungeon movers: the hold has no platform that rises");
    check_dungeon_lines(&level.scene, &cam);
    if (lift >= 0) {
        check_platform(&level.scene, lift);
    }
    dunstream_close();
    keep_clear();
}

/* The automap's polygons in the hold: how many, and how many corners left the rectangle. */
static int g_hm_polys;
static int g_hm_outside;
static int g_hm_corners;

static void hm_emit(void *ctx, const AutomapCorner *corner, int n, df_u32 rgb)
{
    const AutomapView *v;
    int k;

    (void)rgb;
    v = (const AutomapView *)ctx;
    g_hm_polys++;
    g_hm_corners += n;
    for (k = 0; k < n; k++) {
        if (corner[k].x < v->x0 - 0.01f || corner[k].x > v->x1 + 0.01f || corner[k].y < v->y0 - 0.01f
            || corner[k].y > v->y1 + 0.01f || corner[k].oow <= 0.0f) {
            g_hm_outside++;
        }
    }
}

static int hm_count(const Scene *scene, AutomapView *v)
{
    g_hm_polys = 0;
    g_hm_outside = 0;
    g_hm_corners = 0;
    return automap_polygons(scene, v, hm_emit, v);
}

/*
 * The automap in the streamed hold (docs/automap.md): a look round from
 * the start sees the cave round it; that geometry draws from above and
 * from behind the player, inside classic's map rectangle at 640 x 480;
 * the hold opened again (a new heap, a new scene) knows the same models
 * seen; revealed, the whole hold draws.
 */
/* The load hooks in a streamed dungeon (entbuild.h): a game's add hook puts a person on the hold's quest marker 199.11 of its start block; they stand in the slot as a usable entity, on the floor under it. */
static int g_ds_asked;

static int ds_add_hook(const EntBuild *b, Entity *out, int cap)
{
    float x, y, z;

    if (cap < 1 || b->place != PLACE_DUNGEON || b->block != 0 || !entbuild_marker_nth(QUEST_MARKER_PERSON, 0, &x, &y, &z)) {
        return 0;
    }
    g_ds_asked++;
    return entbuild_person(&out[0], 182, 0, 0x7001, x, y, z) ? 1 : 0;
}

/* Dungeon people (entity plan step 7): Daggerfall's castle (location 50027) is full of residents, RDB flats whose action is 29; loaded whole they are usable static entities with their faction, drawn
 * as people not as flats; the hold has none. */
static void check_dungeon_people(void)
{
    static DunRef list[4400];
    Dungeon castle;
    World *world;
    Level level;
    int n, i, found, people, usable;

    n = dungeon_list(list, 4400);
    found = -1;
    for (i = 0; i < n && i < 4400; i++) {
        if (list[i].location_id == 50027) { found = i; break; }
    }
    if (found < 0 || !dungeon_load_at(list[found].region, list[found].index, &castle)) {
        check_expect(0, "dungeon people: Daggerfall's castle was not found");
        return;
    }
    world = world_load_dungeon(&castle);
    if (!world) {
        check_expect(0, "dungeon people: Daggerfall's castle did not load");
        return;
    }
    world_as_level(world, &level);
    ent_place(&level.scene);
    {
        EntList lists[ENT_LISTS];
        int nl, l, k;

        nl = ent_lists(&level.scene, lists, ENT_LISTS);
        people = 0;
        usable = 0;
        for (l = 0; l < nl; l++) {
            for (k = 0; k < lists[l].n; k++) {
                const Entity *e;

                e = &lists[l].first[k];
                if ((e->flags & ENT_USABLE) && e->use.kind == USE_TALK) {
                    people++;
                    usable += e->live != 0 && e->use.what > 0 && (e->flags & ENT_GHOST) != 0;
                }
            }
        }
    }
    printf("dungeon people: Daggerfall's castle has %d residents as entities\n", people);
    check_expect(world_people_count(world) == people && people >= 10 && usable == people, "dungeon people: Daggerfall's castle's residents are not usable entities with a faction");
    {
        World *hold_world;

        hold_world = world_load();
        check_expect(hold_world && world_people_count(hold_world) == 0, "dungeon people: the hold has someone to talk to");
    }
}

static void check_dunstream_people(void)
{
    Dungeon hold;
    Level level;
    Camera cam;
    float x, y, z, yaw, pitch;
    int i, found, usable;

    keep_clear();
    if (!dungeon_load(&hold)) {
        check_expect(0, "dunstream people: the hold did not load");
        return;
    }
    g_ds_asked = 0;
    entbuild_set_hooks(0, ds_add_hook);
    if (!dunstream_open(&hold, &level, &x, &y, &z, &yaw, &pitch)) {
        entbuild_set_hooks(0, 0);
        check_expect(0, "dunstream people: the hold's stream did not open");
        return;
    }
    camera_set(&cam, x, y, z, yaw, pitch);
    for (i = 0; i < 60; i++) {
        dunstream_fill(&cam);
    }
    ent_place(&level.scene);
    found = 0;
    usable = 0;
    for (i = 0; i < level.scene.nentities; i++) {
        const Entity *e;

        e = &level.scene.entities[i];
        if ((e->flags & ENT_USABLE) && e->use.kind == USE_TALK && e->owner == 0x7001u) {
            usable++;
            found += e->live != 0 && e->x == 645.0f && e->z == 1585.0f;
        }
    }
    dunstream_close();
    entbuild_set_hooks(0, 0);
    check_expect(g_ds_asked >= 1 && usable == 1 && found == 1, "dunstream people: the add hook's person is not in the hold's start block on its quest marker as a live usable entity");
}

static void check_dungeon_automap(void)
{
    static int order[DRAW_VIS_MAX];
    Dungeon hold;
    Level level;
    Camera cam;
    AutomapView v;
    float x, y, z, yaw, pitch;
    int seen;
    int again;
    int top;
    int all;
    int n;
    int i;

    keep_clear();
    automap_clear();
    if (!dungeon_load(&hold) || !dunstream_open(&hold, &level, &x, &y, &z, &yaw, &pitch)) {
        check_expect(0, "dungeon automap: the hold's stream did not open");
        return;
    }
    camera_set(&cam, x, y, z, yaw, pitch);
    dunstream_fill(&cam);
    /* The hold loaded whole numbers the same quest markers (what GFALL, which loads its dungeons whole, asks): 0xFA01 and 0xFA02. */
    {
        World *whole;
        float wx, wy, wz;

        whole = world_load();
        check_expect(whole && world_quest_marker(whole, 0, -1, 0, &wx, &wy, &wz) && wx == 645.0f && wy == 41.0f && wz == 1585.0f && world_quest_marker(whole, 1, -1, 0, &wx, &wy, &wz) &&
                     wx == 1428.0f && !world_quest_marker(whole, 2, -1, 0, &wx, &wy, &wz) && world_quest_marker(whole, -1, 18, 7u, &wx, &wy, &wz) && wx == 1428.0f,
                     "the hold loaded whole: its quest markers are not 0xFA01 and 0xFA02 as the stream numbers them");
    }
    /* The hold's quest sites, the records before its location record: a person marker (0x4000, low word 64001) and an item marker (0x1000, 64002), no building. */
    {
        DunSite site[8];
        int ns;

        ns = dungeon_sites(hold.region, hold.index, site, 8);
        check_expect(ns == 2 && site[0].building == 0xFFFF && site[1].building == 0xFFFF && ((site[0].flags == 0x4000 && site[0].object == 64001 && site[1].flags == 0x1000 && site[1].object == 64002) ||
                                                                          (site[1].flags == 0x4000 && site[1].object == 64001 && site[0].flags == 0x1000 && site[0].object == 64002)),
                     "the hold: its quest sites are not the person marker 64001 and the item marker 64002 (in either order)");
    }
    /* The hold's quest markers as the original numbers them (0xFA01, 0xFA02): the person marker (199.11) in cell 8 and the item marker (199.18) in cell 9, nothing else. */
    {
        float qx, qy, qz, rx, ry, rz;

        check_expect(dunstream_quest_marker(0, -1, 0, &qx, &qy, &qz) && qx == 645.0f && qy == 41.0f && qz == 1585.0f &&
                     dunstream_quest_marker(1, -1, 0, &qx, &qy, &qz) && qx == 1428.0f && qy == 1824.0f && qz == 1699.0f && !dunstream_quest_marker(2, -1, 0, &qx, &qy, &qz),
                     "the hold: quest markers 0 and 1 are not at the original's 0xFA01 and 0xFA02, or there are more");
        check_expect(dunstream_quest_marker(-1, QUEST_MARKER_PERSON, 5u, &qx, &qy, &qz) && qx == 645.0f && dunstream_quest_marker(-1, QUEST_MARKER_ITEM, 9u, &rx, &ry, &rz) && rx == 1428.0f &&
                     dunstream_quest_marker(-1, -1, 3u, &qx, &qy, &qz) && qx == 1428.0f,
                     "the hold: a quest marker picked by its record or by a seed is not the person's or the item's");
        check_expect(dunstream_nearest_marker(QUEST_MARKER_PERSON, 1400.0f, 1700.0f, &qx, &qy, &qz) && qx == 645.0f && qz == 1585.0f &&
                     dunstream_nearest_marker(-1, 1400.0f, 1700.0f, &qx, &qy, &qz) && qx == 1428.0f && qz == 1699.0f &&
                     dunstream_nearest_marker(-1, 600.0f, 1500.0f, &qx, &qy, &qz) && qx == 645.0f && !dunstream_nearest_marker(5, 0.0f, 0.0f, &qx, &qy, &qz),
                     "the hold: the nearest quest marker to a point is not the one nearest it, or one of another record was found");
    }
    automap_set_place(17);
    /* A look round from the start, a quarter turn a frame. */
    for (i = 0; i < 4; i++) {
        camera_set(&cam, x, y, z, yaw + (float)i * DF_TAU / 4.0f, 0.0f);
        n = scene_visible_models(&level.scene, &cam, order, DRAW_VIS_MAX);
        automap_frame(&level.scene, &cam, order, n);
    }
    camera_set(&cam, x, y, z, yaw, pitch);
    seen = automap_count();

    /*
     * Classic's map rectangle, DFU's (1, 1, 318, 169): its corner at x 1,
     * y 1 of 320 x 200, 318 wide and 169 high. At 640 x 480 from the lower
     * left: x 2..638, y 480 - 2.4 * 170 = 72 .. 480 - 2.4 = 477.6.
     */
    mem_zero(&v, sizeof(v));
    v.mode = AUTOMAP_TOP;
    v.x0 = 2.0f;
    v.x1 = 2.0f * (1.0f + 318.0f);
    v.y0 = 480.0f - 2.4f * (1.0f + 169.0f);
    v.y1 = 480.0f - 2.4f;
    v.cx = cam.x;
    v.cz = cam.z;
    v.yaw = cam.yaw;
    v.scale = 0.25f;
    v.bottom = cam.y - 400.0f;
    v.top = cam.y + 200.0f;
    top = hm_count(&level.scene, &v);
    check_expect(seen > 0 && top > 0 && g_hm_outside == 0,
                 "dungeon automap: the start saw nothing, or its floors did not draw inside the map from above");
    v.mode = AUTOMAP_3D;
    v.fov = 75.0f;
    camera_set(&v.cam, cam.x - 500.0f * df_sin(cam.yaw), cam.y + 400.0f, cam.z - 500.0f * df_cos(cam.yaw), cam.yaw, -0.6f);
    check_expect(hm_count(&level.scene, &v) > 0 && g_hm_outside == 0,
                 "dungeon automap: from behind the player nothing drew, or it left the map's rectangle");
    dunstream_close();

    /* Opened again: a new scene on a new heap, the same models seen by their keys. */
    if (!dunstream_open(&hold, &level, &x, &y, &z, &yaw, &pitch)) {
        check_expect(0, "dungeon automap: the hold's stream did not open again");
        return;
    }
    dunstream_fill(&cam);
    again = 0;
    for (i = 0; i < level.scene.nmodels; i++) {
        again += automap_seen(&level.scene, i);
    }
    automap_reveal(&level.scene);
    v.mode = AUTOMAP_TOP;
    v.scale = 0.02f;
    v.bottom = -1.0e6f;
    v.top = 1.0e6f;
    all = hm_count(&level.scene, &v);
    printf("dungeon automap: %d models seen at the start (%d floor polygons from above), %d after the hold reopened; "
           "revealed %d models, %d polygons of %d corners from above\n",
           seen, top, again, automap_count(), all, g_hm_corners);
    check_expect(again == seen, "dungeon automap: the hold opened again forgot which models were seen");
    check_expect(automap_count() > seen && all > top && g_hm_outside == 0,
                 "dungeon automap: revealed, the hold did not draw more than the start did, inside the map");
    dunstream_close();
    automap_clear();
    automap_set_place(0);
    keep_clear();
}


/*
 * bsa_close gives back what bsa_open took (2026-12-04): an open and a close keep nothing, nor does the file's own open and close (the engine's handle, fs.c), on the main heap,
 * on a temp heap and on a heap set with mem_heap_use, for MAPS.BSA, BLOCKS.BSA and ARCH3D.BSA. An archive closed under another heap than its open's is kept, counted, and that other
 * heap is not freed into (on the host its blocks are malloc's: freeing one there trips AddressSanitizer, as it would corrupt a Win32 heap on the 233).
 */
static void check_bsa_close(void)
{
    static const char *const names[] = { "MAPS.BSA", "BLOCKS.BSA", "ARCH3D.BSA" };
    df_u32 m0, t0, m1, t1, m2, t2, file;
    MemHeap *heap, *was;
    Bsa *bsa;
    int i, kept, given;

    given = 1;
    for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) {
        mem_stats(&m0, &t0);
        vfs_close(vfs_open(names[i]));
        mem_stats(&m1, &t1);
        bsa = bsa_open(names[i]);
        check_expect(bsa && bsa_count(bsa) > 0, "bsa: an archive did not open");
        bsa_close(bsa);
        mem_stats(&m2, &t2);
        given = given && m2 == m0;

        mem_temp_begin();
        mem_stats(&m0, &t0);
        vfs_close(vfs_open(names[i]));
        mem_stats(&m1, &t1);
        bsa_close(bsa_open(names[i]));
        mem_stats(&m2, &t2);
        mem_temp_end();
        given = given && t2 == t0;

        heap = mem_heap_new();
        was = mem_heap_use(heap);
        vfs_close(vfs_open(names[i]));
        file = mem_heap_bytes(heap);
        bsa_close(bsa_open(names[i]));
        mem_heap_use(was);
        given = given && file == 0 && mem_heap_bytes(heap) == 0;
        mem_heap_delete(heap);
    }
    check_expect(given, "bsa: an open and a close kept something (the records, the archive, the file's handle), on the main heap, a temp heap or a heap of its own");

    kept = bsa_kept();
    bsa = bsa_open(names[0]);
    heap = mem_heap_new();
    was = mem_heap_use(heap);
    bsa_close(bsa);
    mem_heap_use(was);
    check_expect(bsa && bsa_kept() == kept + 1 && mem_heap_bytes(heap) == 0,
                 "bsa: an archive closed under another heap than its open's was freed into it, or not counted");
    mem_heap_delete(heap);
}

/* The movies: every ANIM####.VID and DAG2.VID decodes to its last frame, with a palette and some sound. */
static df_u32 g_vid_audio, g_vid_audio_chunks;
static void vid_sound(void *ctx, const df_u8 *data, int bytes, int rate) { (void)ctx; (void)data; (void)rate; g_vid_audio += (df_u32)bytes; g_vid_audio_chunks++; }

/* Ports: Daggerfall is one (the byte at 0x2F of its exterior data is 16), a hold's outside is not. PORT_TABLE_ROWS is room for a region's map table. */
#define PORT_TABLE_ROWS 2048
#define PORT_MAPS_FILE "MAPS.BSA"
static void check_ports(void)
{
    int region, index, hold_region, hold_index, spx, spy, k;

    check_expect(worldmap_open(), "ports: the world map did not read");
    /* The ships are two locations of region 31 ("Your Ship", indexes 1 and 2) with a pixel each. */
    for (k = 1; k <= 2; k++) { check_expect(worldmap_pixel_of(31, k, &spx, &spy), "ports: a ship's location of region 31 has no map pixel"); }
    check_expect(worldmap_location(207, 213, &region, &index) && exterior_is_port(region, index), "ports: Daggerfall is not a port");
    check_expect(worldmap_location(109, 158, &hold_region, &hold_index) && !exterior_is_port(hold_region, hold_index), "ports: Privateer's Hold's outside is a port");
    /*
     * A region's map table read for its services (the talk's regional search, a quest's binding) is given back: asked again and again, it kept a region's table each time. An ask
     * keeps no more than opening and closing MAPS.BSA does (nothing since 2026-12-04, check_bsa_close).
     */
    {
        static df_u32 services[PORT_TABLE_ROWS];
        df_u32 m0, t0, m1, t1, m2, t2;
        int rows = 0;

        mem_stats(&m0, &t0);
        bsa_close(bsa_open(PORT_MAPS_FILE));
        mem_stats(&m1, &t1);
        rows = exterior_table(region, 0, services, PORT_TABLE_ROWS);
        mem_stats(&m2, &t2);
        check_expect(rows > 0 && m2 - m1 == m1 - m0 && t2 - t1 == t1 - t0, "ports: a region's map table read for its services was kept, not given back");
    }
    /*
     * The location index's other asks keep nothing either (docs/dungeons.md, What a read keeps): each read its region's whole lists, Daggerfall's 2 MB of MAPPITEM, and
     * kept them in the heap in use, which a place keeps until it closes (a new vampire's crypt search asked 577 MB in one go). Asked here once each, after a first ask
     * that warms anything the process keeps for good.
     */
    {
        static Dungeon dun;
        df_u32 m0, t0, m1, t1;
        int ok, outside, dungeons, k;

        for (k = 0; k < 2; k++) {
            mem_stats(&m0, &t0);
            ok = dungeon_load_at(region, 0, &dun);
            outside = ok ? dungeon_outside(region, dun.exterior_id) : -1;
            dungeons = dungeon_list(0, 0);
            ok = ok && exterior_load_town(region, index, &dun, 0) && exterior_is_port(region, index);
            mem_stats(&m1, &t1);
        }
        printf("index asks: a dungeon of region %d, its outside %d, %d dungeons, Daggerfall's town; main +%d temp +%d\n", region, outside, dungeons, (int)(m1 - m0), (int)(t1 - t0));
        check_expect(ok && outside >= 0 && dungeons > 0 && m1 == m0 && t1 == t0, "ports: the location index kept a region's lists after a dungeon's load, its outside, the dungeon list or a town's");
    }
    /*
     * Every dungeon's kind from its region's lists read once (exterior_numbers, exterior_table, dungeon_ref_kind: a new vampire's crypt search) is the kind its own load
     * gives (dungeon_load_at's climate read), over every region; and the crypts counted the two ways are the same.
     */
    {
        static DunRef refs[LEVEL_COUNT];
        static int numbers[DUN_REGION_LOCATIONS];
        static unsigned char kinds[DUN_REGION_LOCATIONS];
        static Dungeon dun;
        int n, r, i, rows, kinds_n, loads = 0, same = 0, crypts_loaded = 0, crypts_read = 0;

        n = dungeon_list(refs, LEVEL_COUNT);
        for (r = 0; r < DUN_REGIONS; r++) {
            rows = exterior_numbers(r, numbers, DUN_REGION_LOCATIONS);
            kinds_n = exterior_table(r, kinds, 0, DUN_REGION_LOCATIONS);
            for (i = 0; i < n; i++) {
                int kind;

                if (refs[i].region != r) { continue; }
                kind = dungeon_ref_kind(&refs[i], numbers, rows, kinds, kinds_n);
                crypts_read += kind == DUN_TYPE_CRYPT;
                if (!dungeon_load_at(r, refs[i].index, &dun)) { same += kind == DUN_TYPE_NONE; continue; }
                loads++;
                same += kind == dun.dungeon_type;
                crypts_loaded += dun.dungeon_type == DUN_TYPE_CRYPT;
            }
        }
        printf("dungeon kinds: %d dungeons, %d loaded, %d kinds the same read once; %d crypts loaded, %d read\n", n, loads, same, crypts_loaded, crypts_read);
        check_expect(n > 0 && same == n && crypts_loaded == crypts_read, "ports: a dungeon's kind read from its region's lists once is not the kind its load gives");
    }
}

static void check_vid(void)
{
    static const char *names[] = { "ANIM0000.VID", "ANIM0001.VID", "ANIM0002.VID", "ANIM0003.VID", "ANIM0004.VID", "ANIM0005.VID", "ANIM0006.VID", "ANIM0007.VID",
        "ANIM0008.VID", "ANIM0009.VID", "ANIM0010.VID", "ANIM0011.VID", "ANIM0012.VID", "ANIM0013.VID", "ANIM0014.VID", "ANIM0015.VID", "DAG2.VID" };
    int i, frames, palettes, nonzero, ticks;
    df_u32 total_ticks;
    Vid vid;

    for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) {
        char msg[96];

        if (!vid_open(&vid, names[i])) { sprintf(msg, "vid: %s did not open", names[i]); check_expect(0, msg); continue; }
        g_vid_audio = g_vid_audio_chunks = 0;
        vid_set_audio(&vid, vid_sound, 0);
        frames = palettes = ticks = 0; total_ticks = 0; nonzero = 0;
        while (vid_next(&vid)) {
            frames++; palettes += vid.palette_changed; total_ticks += (df_u32)vid.ticks;
            if (frames == vid.frames / 2) { int p; if (i == 0 || i == 12 || i == 16) { char path[48]; FILE *out; sprintf(path, "build/vid%d.ppm", i); out = fopen(path, "wb"); if (out) { int q; fprintf(out, "P6\n%d %d\n255\n", vid.width, vid.height); for (q = 0; q < vid.width * vid.height; q++) { fwrite(vid.palette + vid.frame[q] * 3, 1, 3, out); } fclose(out); } } for (p = 0; p < vid.width * vid.height; p++) { nonzero += vid.frame[p] != 0; } }
        }
        (void)ticks;
        sprintf(msg, "vid: %s decoded %d of %d frames", names[i], frames, vid.frames);
        check_expect(frames == vid.frames, msg);
        sprintf(msg, "vid: %s is %dx%d", names[i], vid.width, vid.height);
        check_expect(vid.width <= 320 && vid.height == 200, msg);
        sprintf(msg, "vid: %s has a blank middle frame", names[i]);
        check_expect(nonzero > 0, msg);
        printf("vid: %s %d frames, %d palettes, %.1f s, %lu bytes of sound in %lu chunks\n", names[i], frames, palettes, (double)total_ticks / VID_TICK_HZ, (unsigned long)g_vid_audio, (unsigned long)g_vid_audio_chunks);
        vid_close(&vid);
    }
    /* The install first, the CD only when the install lacks the movie: a root with no movies and a "disc" that has them. */
    {
        char saved[260];
        Vid cd;

        fs_root(saved, (int)sizeof(saved));
        fs_set_root("build");
        check_expect(!vid_open(&cd, "ANIM0012.VID"), "vid: opened from a root that has no movie and no disc");
        setenv("GFALL_MEDIA", saved, 1);
        check_expect(vid_open(&cd, "ANIM0012.VID") && vid_next(&cd), "vid: the disc did not supply the movie the install lacks");
        vid_close(&cd);
        unsetenv("GFALL_MEDIA");
        fs_set_root(saved);
    }
}

/* The biographies' lasting modifiers (RD, MR, TH, RP, FT): each of the eighteen classes' files has some, and every kind is found. */
static void check_biog_modifiers(void)
{
    static Biog biog;
    int klass, q, a, e, found[6];

    memset(found, 0, sizeof(found));
    for (klass = 0; klass < 18; klass++) {
        if (!biog_load(klass, &biog)) { check_expect(0, "biog: a class's questions did not load"); continue; }
        for (q = 0; q < biog.questions; q++) {
            for (a = 0; a < biog.question[q].answers; a++) {
                for (e = 0; e < biog.question[q].answer[a].effects; e++) {
                    int kind = biog.question[q].answer[a].effect[e].kind;

                    if (kind >= BIOG_RESIST_DISEASE && kind <= BIOG_FATIGUE) { found[kind - BIOG_RESIST_DISEASE]++; }
                    if (kind >= BIOG_RESIST_DISEASE && kind <= BIOG_FATIGUE && biog.question[q].answer[a].effect[e].a == 0) { check_expect(0, "biog: a lasting modifier read as 0"); }
                }
            }
        }
    }
    check_expect(found[0] > 5 && found[1] > 5 && found[2] > 5 && found[3] > 5 && found[4] > 5, "biog: RD, MR, TH, RP or FT was not read from the answers");
}

/* The notice boards stand in the town walls' own block lists (model 417 variant 39 is id NOTICE_BOARD_MODEL): two in each of WALLAA08..11. */
static void check_notice_boards(void)
{
    static df_u32 ids[1024];
    Bsa *blocks;
    int w, k, n, found;

    blocks = bsa_open("BLOCKS.BSA");
    check_expect(blocks != 0, "notice boards: BLOCKS.BSA did not open");
    if (!blocks) { return; }
    for (w = 8; w <= 11; w++) {
        char name[16];
        const BsaRec *rec;
        const df_u8 *bytes;

        sprintf(name, "WALLAA%02d.RMB", w);
        rec = bsa_find_name(blocks, name);
        bytes = rec ? bsa_read_scratch(blocks, rec, BSA_SCRATCH_BLOCK) : 0;
        n = bytes ? rmb_model_ids(bytes, rec->size, ids, 1024) : 0;
        for (found = 0, k = 0; k < n; k++) { found += ids[k] == NOTICE_BOARD_MODEL; }
        check_expect(found == 2, "notice boards: a town wall block does not hold two boards (model 41739)");
    }
    bsa_close(blocks);
}

/*
 * The blocks' own trees and rocks (rmb.c, FLD_SCENERY): over BLOCKS.BSA's 920 RMB blocks the layer holds 14,957 plants, 67 at most in one block
 * (FILLAA06), none in 73; record 0, a 2 x 2 marker 83 times, is left out, and 14 bytes name no record. The fullest block, loaded with a nature archive, has one FLAT_SCENERY flat for each, of that archive, a record from 1 to 28, its base on the
 * ground at a tile's corner; loaded with none, it has none.
 */
static void check_block_scenery(void)
{
    static ArchEnt cache[ARCH_CACHE];
    Bsa *blocks, *arch;
    const BsaRec *most_rec = 0;
    const df_u8 *bytes;
    Block *b;
    int i, n, rmbs = 0, total = 0, most = 0, bare = 0, ncache = 0;
    int tagged, on_grid, lo, hi;

    blocks = bsa_open("BLOCKS.BSA");
    arch = bsa_open("ARCH3D.BSA");
    check_expect(blocks && arch, "block scenery: BLOCKS.BSA or ARCH3D.BSA did not open");
    if (!blocks || !arch) { if (blocks) { bsa_close(blocks); } if (arch) { bsa_close(arch); } return; }
    for (i = 0; i < bsa_count(blocks); i++) {
        const BsaRec *rec = bsa_at(blocks, i);
        size_t len = strlen(rec->name);

        if (len < 4 || strcmp(rec->name + len - 4, ".RMB") != 0) { continue; }
        bytes = bsa_read_scratch(blocks, rec, BSA_SCRATCH_BLOCK);
        n = bytes ? rmb_scenery_count(bytes, rec->size) : 0;
        rmbs++;
        total += n;
        bare += n == 0;
        if (n > most) { most = n; most_rec = rec; }
    }
    printf("block scenery: %d RMB blocks, %d plants, %d at most (%s), %d with none\n", rmbs, total, most, most_rec ? most_rec->name : "-", bare);
    check_expect(rmbs == 920 && total == 14957 && most == 67 && bare == 73, "block scenery: the layer does not hold BLOCKS.BSA's 14,957 plants");
    mem_temp_begin();
    bytes = most_rec ? bsa_read_scratch(blocks, most_rec, BSA_SCRATCH_BLOCK) : 0;
    b = bytes ? rmb_load(bytes, most_rec->size, arch, 0, NATURE_WOODLANDS, cache, &ncache) : 0;
    tagged = on_grid = 0;
    lo = hi = -1;
    for (i = 0; b && i < b->nflat; i++) {
        const Flat *fl = &b->flat[i];
        int gx, gz;

        if (fl->tag != FLAT_SCENERY) { continue; }
        tagged++;
        gx = (int)fl->x / TERRAIN_TILE;
        gz = (int)fl->z / TERRAIN_TILE;
        on_grid += fl->file == NATURE_WOODLANDS && fl->y == 0.0f && (float)(gx * TERRAIN_TILE) == fl->x && (float)(gz * TERRAIN_TILE) == fl->z
            && gx >= 0 && gx < TERRAIN_TILES && gz >= 1 && gz <= TERRAIN_TILES;
        if (lo < 0 || (int)fl->image < lo) { lo = (int)fl->image; }
        if ((int)fl->image > hi) { hi = (int)fl->image; }
    }
    printf("block scenery: %s loaded: %d flats of the scenery, records %d..%d\n", most_rec ? most_rec->name : "-", tagged, lo, hi);
    check_expect(b && tagged == most && on_grid == tagged && lo >= 1 && hi <= 28, "block scenery: the fullest block's plants are not its flats, on the tiles' corners");
    mem_temp_end();
    mem_temp_begin();
    ncache = 0;
    bytes = most_rec ? bsa_read_scratch(blocks, most_rec, BSA_SCRATCH_BLOCK) : 0;
    b = bytes ? rmb_load(bytes, most_rec->size, arch, 0, 0, cache, &ncache) : 0;
    for (tagged = 0, i = 0; b && i < b->nflat; i++) { tagged += b->flat[i].tag == FLAT_SCENERY; }
    check_expect(b && tagged == 0, "block scenery: a block loaded with no nature archive has its plants");
    mem_temp_end();
    bsa_close(arch);
    bsa_close(blocks);
}

/* A creature's body: FALL.EXE's table wins over the ENEMY###.CFG's where they differ (kinds 29 and 39), and every classic kind has one. */
static void check_corpses(void)
{
    int k, bad = 0, f, r;

    for (k = 0; k < 43; k++) {
        int a, c;

        foe_corpse(k, &f, &r);
        bad += !enemy_corpse(k, &a, &c) || a != f || c != r;
    }
    check_expect(bad == 0, "corpses: a classic kind's body is not FALL.EXE's");
    check_expect(enemy_corpse(29, &f, &r) && f == 400 && r == 5 && enemy_corpse(39, &f, &r) && f == 401 && r == 2, "corpses: kinds 29 and 39 do not use FALL.EXE's pictures");
}

/* A ship's arrival is editor marker 8 of its block (player_to_nearest_marker): both of "Your Ship" have one inside the block's 4096 square. */
static void check_ship_marker(void)
{
    int k;

    for (k = 1; k <= 2; k++) {
        float x, z;

        check_expect(town_marker(31, k, SHIP_MARKER, &x, &z) && x >= 0.0f && x <= 4096.0f && z >= 0.0f && z <= 4096.0f, "ship: the marker the player lands on is not in its block");
    }
}

/* The princes' FLICs: each of the 16 opens, plays its first frame, 14 more, and the last, a delta back to the first, leaves the picture the first frame was. */
static void check_flc(void)
{
    static const char *names[] = { "AZURA.FLC", "BOETHIAH.FLC", "CLAVICUS.FLC", "HERMAEUS.FLC", "HIRCINE.FLC", "MALACATH.FLC", "MEHRUNES.FLC", "MEPHALA.FLC",
        "MERIDIA.FLC", "MOLAGBAL.FLC", "NAMIRA.FLC", "NOCTURNA.FLC", "PERYITE.FLC", "SANGUINE.FLC", "SHEOGRTH.FLC", "VAERNIMA.FLC" };
    static df_u8 first[320 * 200];
    int i, frames, differs, moved, lit;
    Flc f;

    for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) {
        char msg[96];
        int p;

        if (!flc_open(&f, names[i])) { sprintf(msg, "flc: %s did not open", names[i]); check_expect(0, msg); continue; }
        check_expect(f.width == 320 && f.height == 200, "flc: not 320 x 200");
        frames = 0; differs = 0; moved = 0; lit = 0;
        while (flc_next(&f)) {
            frames++;
            if (frames == 1) {
                mem_copy(first, f.image, sizeof(first));
                check_expect(f.palette_changed, "flc: the first frame carries no palette");
                for (p = 0; p < 320 * 200; p++) { lit += f.image[p] != 0; }
            } else if (frames == 2) {
                for (p = 0; p < 320 * 200; p++) { moved += f.image[p] != first[p]; }
            }
        }
        for (p = 0; p < 320 * 200; p++) { differs += f.image[p] != first[p]; }
        sprintf(msg, "flc: %s has %d frames (header %d plus the ring frame)", names[i], frames, f.frames);
        check_expect(frames == f.frames + 1, msg);
        sprintf(msg, "flc: %s ends on %d pixels that are not its first frame's", names[i], differs);
        check_expect(differs == 0, msg);
        sprintf(msg, "flc: %s is blank or never moves (lit %d, moved %d)", names[i], lit, moved);
        check_expect(lit > 0 && moved > 0, msg);
        /* The loop: from the second frame on, a round is 14 frames again. */
        flc_rewind(&f);
        frames = 0;
        while (flc_next(&f)) { frames++; }
        sprintf(msg, "flc: %s loops on %d frames", names[i], frames);
        check_expect(frames == f.frames, msg);
        if (i == 0) { FILE *out = fopen("build/flc0.ppm", "wb"); if (out) { int q; fprintf(out, "P6\n320 200\n255\n"); for (q = 0; q < 320 * 200; q++) { fwrite(f.palette + first[q] * 3, 1, 3, out); } fclose(out); } }
        printf("flc: %s %d frames, %d ms each\n", names[i], frames, flc_frame_ms(&f));
        flc_close(&f);
    }
}

int check_dagger(const char *root_in)
{
    World *world;
    int models;
    int tris;
    int images;
    int pix;
    const Image *shot;
    int i;
    int padded;
    int worn;
    df_u32 bytes;

    const char *root;

    root = root_in ? root_in : "daggerfall/DAGGER/ARENA2";
    mem_init();
    vfs_mount(root);
    check_data();
    check_extension();
    check_smooth();
    check_jambs();
    check_stair_slits();
    check_v25();
    check_fly();
    check_levels();
    check_sound_files();
    check_lamp_colours();

    world = world_load();
    if (!world) {
        fprintf(stderr, "fail: %s\n", world_error());
        return 1;
    }
    /*
     * Its creatures are read as they come near (world_creatures_step):
     * none at load, all of them with no camera and no budget.
     */
    {
        int k;
        int live;

        live = 0;
        for (k = 0; k < world_entity_count(world); k++) {
            live += world_entity(world, k)->live;
        }
        check_expect(world_entity_count(world) == 42 && live == 0,
                     "the hold's creatures were read at load, not as they come near");
        {
            df_u32 m0, t0, m1, t1;

            mem_stats(&m0, &t0);
            world_creatures_step(world, 0, 0.0f, 0.0f);
            mem_stats(&m1, &t1);
            printf("hold creatures: %.1f MB read\n", (double)((m1 - m0) + (t1 - t0)) / (double)HOLD_MB);
            check_expect((m1 - m0) + (t1 - t0) < HOLD_CREATURES_MB * HOLD_MB,
                         "the hold's creatures took more memory than their squares need");
        }
        check_hold_slope(world);
    }
    models = world_model_count(world);
    tris = world_triangle_count(world);
    images = world_image_count(world);
    printf("block %s\n", world_block_name());
    printf("models %d\n", models);
    printf("triangles %d\n", tris);
    printf("flats %d\n", world_flat_count(world));
    printf("editor skipped %d\n", world_editor_count(world));
    printf("textures %d\n", images);
    printf("uv failures %d\n", arch3d_uv_failures());
    check_expect(models == 365, "model count");
    /*
     * 9075 before arch3d kept every real corner and welded T-junctions:
     * the extra triangles are the corners of thin jambs it used to drop,
     * and the corners it inserts where faces meet partway along an edge.
     * 9315 before slits closed (docs/culling.md, Slits): a face closed
     * onto a wall meets the wall's edges partway, and weld inserts those.
     */
    check_expect(tris == 9392, "triangle count");
    /* RDB object type 2: 71 lights in the hold's five blocks. See docs/lighting.md. */
    printf("lights %d\n", world_light_count(world));
    check_expect(world_light_count(world) == 71, "light count");
    check_expect(!world_outdoor(world) && !world_sky(world), "the hold has a sky");
    {
        Level level;
        Camera cam;
        Basis basis;
        int order[512];
        int vis;
        int front;
        int faces;
        int mi;
        float x, y, z, yaw, pitch;

        world_as_level(world, &level);
        world_start(world, &x, &y, &z, &yaw, &pitch);
        camera_set(&cam, x, y, z, yaw, pitch);
        vis = scene_visible_models(&level.scene, &cam, order, 512);
        check_expect(vis > 0 && vis < models, "hold cull kept every model");
        /* Occlusion only ever removes from the frustum's list. */
        {
            int frustum;
            int occ_faces;
            int occ_hidden;

            scene_occ_stats(&occ_faces, &occ_hidden);
            scene_set_occlude(0);
            frustum = scene_visible_models(&level.scene, &cam, order, 512);
            scene_set_occlude(1);
            printf("hold visible %d frustum %d occluders %d\n", vis, frustum, occ_faces);
            check_expect(vis <= frustum && frustum - vis == occ_hidden,
                         "hold occlusion added models");
            vis = scene_visible_models(&level.scene, &cam, order, 512);
        }
        camera_basis(&cam, &basis);
        front = 0;
        faces = 0;
        for (mi = 0; mi < models; mi++) {
            const Instance *in;
            int f;

            in = world_instance(world, mi);
            if (!in || !in->mesh || !in->mesh->faces) {
                continue;
            }
            for (f = 0; f < in->mesh->nfaces; f++) {
                const Face *face;
                const Tri *tri;

                face = &in->mesh->faces[f];
                if (face->ntris < 2 || face->first < 0) {
                    continue;
                }
                tri = &in->mesh->tris[face->first];
                faces++;
                if (instance_faces(in, &cam, &basis,
                                   face->nx, face->ny, face->nz,
                                   tri->x[0], tri->y[0], tri->z[0])) {
                    front++;
                }
            }
        }
        check_expect(faces > 0 && front > 0 && front < faces,
                     "hold faces did not split into front and back");
    }
    check_expect(world_flat_count(world) == 130, "flat count");
    check_expect(world_editor_count(world) == 56, "editor marker count");
    check_expect(images > 0, "no textures");
    {
        int nfiles;
        int f;
        int saw_crypt;
        int saw_cave;

        /*
         * Location 50050 is woodlands. Key 122 resolves to TEXTURE.319,
         * and cave set 147 records that exist in 347 move there.
         */
        saw_crypt = 0;
        saw_cave = 0;
        nfiles = world_texture_file_count(world);
        for (f = 0; f < nfiles; f++) {
            int file;

            file = world_texture_file(world, f);
            if (file == 319) {
                saw_crypt = 1;
            }
            if (file == 347) {
                saw_cave = 1;
            }
        }
        check_expect(saw_crypt, "woodland crypt set was not selected");
        check_expect(saw_cave, "woodland cave set was not selected");
    }
    {
        const Flat *torch;
        float sx, sy, sz, syaw, spitch;
        float minx, miny, minz, maxx, maxy, maxz;
        int outside;

        {
            int over;
            int on;

            on = flats_on_floor(world, &over);
            printf("hold flats standing on the floor: %d of %d over one\n", on, over);
            check_expect(over > 100 && on * 3 > over, "the hold's flats do not stand on its floors");
        }
        torch = find_flat(world, 210, 6);
        check_expect(torch && check_near(torch->w, 16.0f, 0.01f) && check_near(torch->h, 94.0f, 0.01f),
               "torch 210/6 is not 16 by 94");
        /* Its four frames in one sheet, the square it had anyway, and they differ. */
        if (torch) {
            const Image *ti;

            ti = world_image(world, torch->slot);
            check_expect(ti && ti->frames == 4 && ti->pot_w == 128 && ti->frame_cols >= 4
                         && ti->frame_dx == 18 && torch->rate == 12
                         && memcmp(ti->pot, ti->pot + ti->frame_dx, 16) != 0,
                         "the torch's frames are not a sheet of four at 12 a second");
        }
        {
            Level hl;
            int k;
            int flick;

            world_as_level(world, &hl);
            flick = 0;
            for (k = 0; k < hl.scene.nlights; k++) {
                flick += hl.scene.lights[k].flicker;
            }
            printf("hold lights flickering: %d of %d\n", flick, hl.scene.nlights);
            {
                int lit;
                int through;

                /*
                 * Through its walls the hold's lights cut 2124 decals (2282 before a
                 * decal stopped where its picture goes black, 2105 while the plain
                 * pictures carried the torch's colour: white, green's sixth bit holds
                 * colour one ring further out); seeing only what they reach, fewer.
                 */
                light_set_shadow(0);
                through = light_build(&hl.scene);
                light_set_shadow(1);
                lit = light_build(&hl.scene);
{
                    int m;
                    int corners;
                    int places;
                    int indexed;

                    /* The hold's models: triangle corners against distinct places (mesh_index). */
                    corners = 0;
                    places = 0;
                    indexed = 0;
                    for (m = 0; m < hl.scene.nmodels; m++) {
                        const Mesh *mesh;

                        mesh = hl.scene.models[m].mesh;
                        if (mesh && mesh->vid) {
                            indexed++;
                            corners += mesh->ntris * 3;
                            places += mesh->nverts;
                        }
                    }
                    printf("hold corners: %d of %d models indexed, %d triangle corners at %d places (%.2f a place)\n",
                           indexed, hl.scene.nmodels, corners, places,
                           places ? (double)corners / (double)places : 0.0);
                    check_expect(indexed > hl.scene.nmodels / 2 && places > 0 && corners > places * 2,
                                 "the hold's meshes are not indexed, or their corners are not shared");
                }
                printf("hold decals: %d, %d through walls\n", lit, through);
                {
                    double core;
                    double pool;

                    pool = decal_area(&core);
                    printf("hold decal area: %.0f units2\n", pool + core);
                }
                /* 2124 before slits closed: one decal fewer cut through a wall where a face now meets it. */
                check_expect(through == 2123 && lit > 1000 && lit < through * 4 / 5,
                             "the hold's lights still reach through its walls");
            }
            check_expect(flick > 20 && flick < hl.scene.nlights, "the hold's flames do not flicker, or all do");
        }
        check_sound_hold(world);
        check_doors_hold(world);
        world_start(world, &sx, &sy, &sz, &syaw, &spitch);
        printf("start %.2f %.2f %.2f yaw %.3f pitch %.3f\n", sx, sy, sz, syaw, spitch);
        {
            Level rays;

            world_as_level(world, &rays);
            check_hold_rays(&rays.scene, sx, sy, sz);
        }
        /* The enter marker, the cave by the campfire at the bottom of the hold; not marker 10, beside the way out. */
        check_expect(check_near(sx, 510.0f, 0.1f) && check_near(sy, 25.0f, 0.1f) &&
               check_near(sz, 1672.0f, 0.1f),
               "start is not the enter marker in S0000999");
        check_expect(check_near(syaw, 0.0f, 0.001f) && check_near(spitch, 0.0f, 0.001f),
               "start look is not level along +Z");
        world_bounds(world, &minx, &miny, &minz, &maxx, &maxy, &maxz);
        check_expect(minx < -2000.0f && maxx > 4000.0f && minz < -2000.0f && maxz > 4000.0f,
               "border blocks are not around the hold");
        outside = 0;
        for (i = 0; i < models; i++) {
            const Instance *in;

            in = world_instance(world, i);
            if (in && (in->x < -1500.0f || in->x > 2500.0f || in->z < -1500.0f || in->z > 2500.0f)) {
                outside++;
            }
        }
        check_expect(outside > 40, "border models were not shifted onto their tiles");
    }

    /*
     * The pictures the hold's creatures wear go to the card by distance
     * (texcache_resident), not in the load's budget: counted apart.
     */
    {
        int e;

        for (i = 0; i < images && i < 1024; i++) {
            g_worn[i] = 0;
        }
        for (e = 0; e < world_entity_count(world); e++) {
            const Entity *ent;
            int k;

            ent = world_entity(world, e);
            for (k = 0; k < ENTITY_VIEWS; k++) {
                if (ent->pose[ENTITY_WALK].slot[k] < 1024) {
                    g_worn[ent->pose[ENTITY_WALK].slot[k]] = 1;
                }
                if (ent->pose[ENTITY_IDLE].slot[k] < 1024) {
                    g_worn[ent->pose[ENTITY_IDLE].slot[k]] = 1;
                }
            }
        }
    }
    shot = 0;
    bytes = 0;
    padded = 0;
    worn = 0;
    for (i = 0; i < images; i++) {
        const Image *img;
        df_u32 n;

        img = world_image(world, i);
        if (g_worn[i]) {
            /* A creature's record: a sprite, padded at its own size, never a wall's. */
            worn += world_image_cutout(world, i) && img->span_w == img->width
                && img->span_h == img->height && img->pot_w == img->pot_h;
            continue;
        }
        check_expect(img->pot_w == img->pot_h && img->pot_w >= 1, "upload is not square");
        check_expect(img->span_w >= 1 && img->span_h >= 1 &&
               img->span_w <= img->pot_w && img->span_h <= img->pot_h,
               "texture span is outside the square");
        /*
         * A wall repeats, so its copies must tile the square. A sprite
         * is its own size in the corner, padded clear: nothing tiles.
         */
        if (world_image_cutout(world, i) && img->span_w == img->width
            && img->span_h == img->height) {
            padded++;
        } else {
            check_expect((img->pot_w % img->span_w) == 0 && (img->pot_h % img->span_h) == 0,
                   "wall texture span does not tile the square");
        }
        if (img->width == 64 && img->height == 32) {
            check_expect(img->pot_w == 64 && img->span_w == 64 && img->span_h == 32,
                   "wall 64x32 was not tiled into 64x64");
        }
        if (img->width == 16 && img->height == 94) {
            check_expect(img->pot_w == 128 && img->span_w == 16 && img->span_h == 94
                         && img->pot[0] == img->index[0] && img->pot[127] == 0
                         && img->pot[127 * 128] == 0,
                   "torch 16x94 was not padded at its own size into 128x128");
        }
        n = (df_u32)img->pot_w * (df_u32)img->pot_h;
        if (world_image_cutout(world, i)) {
            n *= 2;
        }
        bytes += n;
        if (!shot && unique_indices(img) > 1) {
            shot = img;
        }
    }
    printf("tmu bytes %u, sprites padded %d, creatures' pictures %d\n", bytes, padded, worn);
    check_expect(padded == 33, "every sprite in the hold should be padded, none shared with a wall");
    check_expect(worn == 100, "the hold's creatures do not wear 100 padded sprite pictures");
    check_expect(bytes > 0 && bytes < 1500000, "texture bytes do not fit a 2MB TMU");
    check_expect(shot != 0, "no textured image");
    if (shot) {
        pix = unique_indices(shot);
        printf("tex0 %dx%d unique %d pot %dx%d span %dx%d\n",
               shot->width, shot->height, pix, shot->pot_w, shot->pot_h,
               shot->span_w, shot->span_h);
        check_expect(write_ppm(shot, world_palette(world), "build/tex0.ppm"), "ppm write failed");
    }
    check_view(world);
    check_enemy_rules();
    /*
     * Water (docs/water.md): the hold is dry. Anthor's Web is flooded
     * low: its level within the place's height, each rectangle over a
     * model that reaches below it, and the scene says a body under it.
     */
    check_expect(world_water_count(world) == 0, "Privateer's Hold has water");
    {
        Dungeon wd;
        World *wet;

        check_expect(g_have_wet, "Anthor's Web is not in the dungeon list");
        if (g_have_wet && dungeon_load_at(g_wet.region, g_wet.index, &wd)
            && (wet = world_load_dungeon(&wd)) != 0) {
            Level wl;
            float minx, miny, minz, maxx, maxy, maxz;
            int over;
            int k;

            world_bounds(wet, &minx, &miny, &minz, &maxx, &maxy, &maxz);
            world_as_level(wet, &wl);
            over = 0;
            for (k = 0; k < world_water_count(wet); k++) {
                const Water *w;
                int m;

                w = world_water(wet, k);
                for (m = 0; m < wl.scene.nmodels; m++) {
                    const Bound *b;

                    b = &wl.scene.bounds[m];
                    if (b->cy - b->ey < w->y && b->cx + b->ex > w->x0 && b->cx - b->ex < w->x1
                        && b->cz + b->ez > w->z0 && b->cz - b->ez < w->z1) {
                        over++;
                        break;
                    }
                }
            }
            if (world_water_count(wet) > 0) {
                const Water *w0;

                w0 = world_water(wet, 0);
                printf("Anthor's Web water: %d rectangles, level %.0f, the place %.0f..%.0f\n",
                       world_water_count(wet), w0->y, miny, maxy);
                check_expect(w0->y > miny && w0->y < maxy && over == world_water_count(wet)
                             && wl.scene.nwater == world_water_count(wet)
                             && scene_water_body(&wl.scene, (w0->x0 + w0->x1) * 0.5f, w0->y - 10.0f,
                                                 (w0->z0 + w0->z1) * 0.5f) == WATER_HEAD,
                             "Anthor's Web's water is not over its flooded rooms at a level within it");
            } else {
                check_expect(0, "Anthor's Web has no water");
            }
        }
    }
    {
        Dungeon hold;

        check_expect(dungeon_load(&hold), "the hold's record did not read again");
        check_hold_creatures(world, &hold);
    }

    {
        Dungeon one;
        World *other;
        float sx, sy, sz, syaw, spitch;
        float minx, miny, minz, maxx, maxy, maxz;

        check_expect(g_have_region61, "region 61 has no dungeon");
        if (g_have_region61 && dungeon_load_at(g_region61.region, g_region61.index, &one)) {
            printf("other %s blocks %d\n", one.title, one.nblocks);
            other = world_load_dungeon(&one);
            if (!other) {
                fprintf(stderr, "fail: %s\n", world_error());
            }
            check_expect(other && world_model_count(other) > 0, "region 61 did not load");
            if (other) {
                world_start(other, &sx, &sy, &sz, &syaw, &spitch);
                world_bounds(other, &minx, &miny, &minz, &maxx, &maxy, &maxz);
                check_expect(sx >= minx && sx <= maxx && sy >= miny && sy <= maxy
                       && sz >= minz && sz <= maxz,
                       "region 61 start is outside the dungeon");
            }
        } else if (g_have_region61) {
            check_expect(0, dungeon_error());
        }
    }

    /*
     * Inside Daggerfall's castle, facing a closed door down a hall. The
     * frustum keeps 38 models at the default far clip; 4 have a pixel
     * on the glass. Occlusion has to get near that, with walls, floor
     * and the door leaves covering each other's seams.
     */
    {
        Dungeon castle;
        World *inside;

        check_expect(g_have_castle, "Daggerfall castle is not in the dungeon list");
        if (g_have_castle && dungeon_load_at(g_castle.region, g_castle.index, &castle)) {
            inside = world_load_dungeon(&castle);
            check_expect(inside != 0, "Daggerfall castle did not load");
            if (inside) {
                Level level;
                Camera cam;
                int order[2048];
                int vis;
                int frustum;

                world_as_level(inside, &level);
                /*
                 * Its creatures, read as they come near (docs/entities.md):
                 * from its start, those within a block now, the rest later;
                 * a step with a budget reads at least a part of one more.
                 */
                {
                    Camera at;
                    float sx, sy, sz, syaw, spitch;
                    int near_left;
                    int live;
                    int far_live;
                    int k;

                    world_start(inside, &sx, &sy, &sz, &syaw, &spitch);
                    camera_set(&at, sx, sy, sz, syaw, spitch);
                    near_left = world_creatures_step(inside, &at, 2048.0f, 0.0f);
                    live = 0;
                    far_live = 0;
                    for (k = 0; k < world_entity_count(inside); k++) {
                        const Entity *e;
                        float dx;
                        float dz;

                        e = world_entity(inside, k);
                        dx = e->x - sx;
                        dz = e->z - sz;
                        live += e->live;
                        far_live += e->live && dx * dx + dz * dz > 2048.0f * 2048.0f;
                    }
                    printf("castle creatures: %d, %d read near the start, %d left\n",
                           world_entity_count(inside), live,
                           world_creatures_step(inside, &at, 0.0f, 0.001f));
                    check_expect(near_left == 0 && live > 0 && live < world_entity_count(inside) && far_live == 0,
                                 "the castle's creatures near its start were not read alone");
                    world_creatures_step(inside, 0, 0.0f, 0.0f);
                }
                /*
                 * Its teleports (docs/interact.md): a portal door and one
                 * other, each sending to a marker in the castle, a body's
                 * eye above the floor there.
                 */
                {
                    float minx, miny, minz, maxx, maxy, maxz;
                    int tele;
                    int doors;
                    int inside_box;
                    int k;

                    world_bounds(inside, &minx, &miny, &minz, &maxx, &maxy, &maxz);
                    tele = 0;
                    doors = 0;
                    inside_box = 0;
                    for (k = 0; k < world_mover_count(inside); k++) {
                        const Mover *m;

                        m = world_mover(inside, k);
                        if (!m->teleport) {
                            continue;
                        }
                        tele++;
                        doors += m->door;
                        inside_box += m->to_x > minx && m->to_x < maxx && m->to_z > minz && m->to_z < maxz
                            && m->to_y > miny + WALK_EYE * 0.5f && m->to_y < maxy;
                    }
                    printf("castle teleports: %d, %d of them doors, %d to a place in the castle\n",
                           tele, doors, inside_box);
                    check_expect(tele == 2 && doors == 1 && inside_box == 2,
                                 "the castle's portal door and teleport do not send into the castle");
                }
                scene_set_limits(DF_FAR, 1);
                camera_set(&cam, 2002.0f, 1081.0f, 1022.0f,
                           268.0f * (DF_TAU / 360.0f), 2.0f * (DF_TAU / 360.0f));
                scene_set_occlude(0);
                frustum = scene_visible_models(&level.scene, &cam, order, 2048);
                scene_set_occlude(1);
                vis = scene_visible_models(&level.scene, &cam, order, 2048);
                printf("castle door visible %d frustum %d\n", vis, frustum);
                check_expect(frustum > 30 && vis <= 8, "castle door view kept the rooms behind it");
            }
        } else if (g_have_castle) {
            check_expect(0, dungeon_error());
        }
    }

    {
        DunRef *places;
        Dungeon ext;
        World *town;
        int n;
        int i;
        int dagger;
        int farm;
        int hold_out;
        float sx, sy, sz, syaw, spitch;
        float minx, miny, minz, maxx, maxy, maxz;

        places = (DunRef *)mem_alloc((df_u32)16384 * (df_u32)sizeof(DunRef));
        check_expect(places != 0, "outdoor list allocation");
        if (places) {
            n = exterior_list(places, 16384);
            printf("outdoors %d\n", n);
            check_expect(n == 15251, "outdoor count");
            dagger = -1;
            farm = -1;
            hold_out = -1;
            for (i = 0; i < n && i < 16384; i++) {
                if (places[i].region != 17) {
                    continue;
                }
                if (df_eq(places[i].name, "Daggerfall")) {
                    dagger = i;
                }
                if (df_eq(places[i].name, "The Ashwing Farmstead")) {
                    farm = i;
                }
                if (df_eq(places[i].name, "Privateer's Hold")) {
                    hold_out = i;
                }
            }
            check_expect(dagger >= 0 && places[dagger].nblocks == 64 && places[dagger].outdoor,
                   "Daggerfall is not an 8 by 8 outdoor");
            if (dagger >= 0 && exterior_load_at(places[dagger].region, places[dagger].index, &ext)) {
                check_expect(ext.nblocks == 64 && ext.outdoor
                       && df_eq(ext.block[0].name, "WALLAA02.RMB")
                       && ext.block[0].x == 0 && ext.block[0].z == 0,
                       "Daggerfall block 0 is not WALLAA02.RMB");
            } else if (dagger >= 0) {
                check_expect(0, dungeon_error());
            }
            check_expect(farm >= 0 && places[farm].nblocks == 1, "Ashwing Farmstead missing");
            /* The hold's outside: its way down, by the location the dungeon shares. */
            check_expect(hold_out >= 0, "Privateer's Hold has no outside");
            if (hold_out >= 0 && exterior_load_at(places[hold_out].region, places[hold_out].index, &ext)) {
                World *top;

                top = world_load_dungeon(&ext);
                check_expect(top != 0, "Privateer's Hold's outside did not load");
                if (top) {
                    int down;

                    down = world_passage(top, DOOR_DUNGEON, 0.0f, 0.0f, 0.0f);
                    printf("hold outside: location %d, %d blocks, %d ways down",
                           ext.location_id, ext.nblocks, count_use(top, USE_PASSAGE, DOOR_DUNGEON));
                    if (down >= 0) {
                        const Usable *u;

                        u = world_usable(top, down);
                        printf(", at %.0f %.0f %.0f facing %.2f %.2f, %.0f by %.0f",
                               u->cx, u->cy, u->cz, u->nx, u->nz, u->hw * 2.0f, u->hh * 2.0f);
                    }
                    printf("\n");
                    check_expect(down >= 0, "Privateer's Hold's outside has no way down");
                }
                {
                    Dungeon below;

                    /* The way down leads to the dungeon of the same location: the viewer pairs them so. */
                    check_expect(dungeon_load(&below), dungeon_error());
                    printf("hold below: location %d, under %d\n", below.location_id, below.exterior_id);
                    check_expect(below.exterior_id == ext.exterior_id,
                                 "Privateer's Hold's dungeon is not under its outside");
                }
            }
            if (farm >= 0 && exterior_load_at(places[farm].region, places[farm].index, &ext)) {
                printf("outdoor %s blocks %d\n", ext.title, ext.nblocks);
                town = world_load_dungeon(&ext);
                if (!town) {
                    fprintf(stderr, "fail: %s\n", world_error());
                }
                check_expect(town && world_model_count(town) > 0, "outdoor did not load");
                if (town) {
                    Level tl;
                    int glow;
                    int k;

                    world_as_level(town, &tl);
                    glow = 0;
                    for (k = 0; k < world_flat_count(town); k++) {
                        glow += world_flat(town, k)->glow ? 1 : 0;
                    }
                    {
                        int over;
                        int on;

                        on = flats_on_floor(town, &over);
                        check_expect(over > 10 && on * 10 > over * 8, "a farm's flats do not stand on the ground");
                    }
                    check_expect(world_outdoor(town) && tl.sky && tl.scene.outdoor
                                 && world_light_count(town) == glow,
                                 "an outdoor place has no sky, or a lamp flat has no light");
                }
                if (town) {
                    check_sound_town(town);
                    check_doors_town(town, &ext);
                    check_seasons(&ext);
                }
                if (town) {
                    world_start(town, &sx, &sy, &sz, &syaw, &spitch);
                    world_bounds(town, &minx, &miny, &minz, &maxx, &maxy, &maxz);
                    check_expect(sx >= minx && sx <= maxx && sz >= minz && sz <= maxz
                           && sy >= maxy,
                           "outdoor start is not above the place");
                }
            } else if (farm >= 0) {
                check_expect(0, dungeon_error());
            }
        }
    }

    check_skies();
    check_moons();
    check_land();
    check_gate_pavement();
    check_stream();
    check_gate_hours();
    check_dungeon_lights();
    check_dungeon_movers();
    check_dungeon_automap();
    check_dunstream_people();
    check_dungeon_people();
    check_ports();
    check_bsa_close();
    check_vid();
    check_corpses();
    {
        ModelAct act;

        memset(&act, 0, sizeof(act));
        act.trigger = 6u | (3u << 4); act.sound = 108;
        rdb_resolve_act(&act);
        check_expect(act.trigger == (2u | (3u << 4)) && act.sound == 100, "rdb: trigger 6 did not become 2 (lock kept) or sound 108 did not become 100");
        act.trigger = 8u; act.sound = 107; rdb_resolve_act(&act);
        check_expect(act.trigger == 8u && act.sound == 107, "rdb: another trigger or sound was renumbered");
    }
    check_ship_marker();
    check_flc();
    check_notice_boards();
    check_block_scenery();
    check_floor_surfaces();
    check_forge_inside();
    check_biog_modifiers();
    return check_failed() ? 1 : 0;
}
