#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/combatdata.h"

int foe_nav_angle(int octant) { return g_nav_angle[octant & 7]; }
int foe_encounter(int table, int index)
{
    return table >= 0 && table < 45 && index >= 0 && index < 20 ? g_encounter[table][index] : 0;
}

const FoeDef *foe_def(int kind) { return ENEMY_IS_CLASSIC(kind) ? &g_foe[kind] : 0; }
const AnimScript *foe_script(int kind)
{
    return foe_type_script(foe_texture_kind(kind));
}

const AnimScript *foe_type_script(int type)
{
    /* Human type 43 selects ASCR0128, 44 ASCR0129, and so on. */
    return type >= 0 && type < 60 ? &g_anim[type] : 0;
}
int foe_type_flags(int type) { return type >= 0 && type < 60 ? g_monster[type][2] : 0; }
/*
 * damage_knockback's weight (object_weight, parse.c 1807; docs combat-world-gaps.md B.2). FALL.EXE's table has 40 real entries and ids 40..42 read past it into pointers (18164, 23, 18183): those
 * three are given real weights here, ours (kind 40's sort is not named, so a middling creature's; a Dreugh and a Lamia are the size of a man or more). A class creature or the watch is a person:
 * 240 for a woman, 350 for a man; the foe does not keep its sex, so 350.
 */
#define WEIGHT_KIND_40 400
#define WEIGHT_DREUGH GSI(WEIGHT_DREUGH)
#define WEIGHT_LAMIA GSI(WEIGHT_LAMIA)
#define WEIGHT_PERSON_MAN GSI(WEIGHT_PERSON_MAN)
int foe_weight(int kind)
{
    if (kind == 40) { return WEIGHT_KIND_40; }
    if (kind == ENEMY_DREUGH) { return WEIGHT_DREUGH; }
    if (kind == ENEMY_LAMIA) { return WEIGHT_LAMIA; }
    return ENEMY_IS_CLASSIC(kind) ? g_weight[kind] : WEIGHT_PERSON_MAN;
}
int foe_language(int kind) { return ENEMY_IS_CLASSIC(kind) ? g_language[kind] : 0; }
int foe_category(int kind) { return ENEMY_IS_CLASSIC(kind) ? g_category[kind] : 0; }
int foe_enchant_category(int kind) { return ENEMY_IS_CLASS(kind) ? FOE_HUMANOID : foe_category(kind); }
int foe_archive(int kind)
{
    return ENEMY_IS_CLASSIC(kind) ? ENEMY_ARCHIVE_CLASSIC + kind : kind == ENEMY_CITY_WATCH ? ENEMY_ARCHIVE_WATCH : ENEMY_ARCHIVE_CLASS + foe_texture_kind(kind);
}
int foe_texture_kind(int kind) { return kind >= ENEMY_FIRST_CLASS && kind <= ENEMY_CITY_WATCH ? g_class_kind[kind-ENEMY_FIRST_CLASS] : kind; }
static int monster_field(int kind, int field)
{
    int index;
    index = foe_texture_kind(kind);
    return index >= 0 && index < 60 ? g_monster[index][field] : 0;
}
int foe_flags(int kind) { return monster_field(kind,2); }
int foe_loot(int kind) { return monster_field(kind,1)-1; }
int foe_hp_bonus(int kind) { return monster_field(kind,0); }
void foe_corpse(int kind, int *file, int *record)
{
    *file = kind >= 0 && kind < 43 ? g_corpse[kind*2] : 380;
    *record = kind >= 0 && kind < 43 ? g_corpse[kind*2+1] : 1;
}
int foe_parries(int kind)
{
    int i;
    for (i = 0; i < 28; i++) { if (g_parry[i] == kind) { return 1; } }
    return 0;
}
int weapon_cif(int index) { return index >= 0 && index < 18 ? g_cif[index] : 10; }
int weapon_skill(int index) { return index >= 0 && index < 18 ? g_weapon_skill[index] : 30; }
int swing_group(int sector) { return g_swing[sector & 15]; }
int swing_hit(int sector) { return g_swing_hit[sector & 15]; }
int swing_damage(int sector) { return g_swing_damage[sector & 15]; }
int swing_sound(int index) { return index >= 0 && index < 18 ? g_swing_sound[index] : 374; }
int struck_part(int roll) { return g_body_part[roll >= 0 && roll < 20 ? roll : 0]; }

/* ---- The creatures' definitions as records (combatdefs.h) ---- */
#include "game/dagger/tables/maindat.h"
#include "engine/core/mem.h"
typedef struct FoeRow { df_u32 id; FoeDef def; } FoeRow;
static const RecField g_foe_fields[] = {
    REC_FIELD("id", REC_UINT, FoeRow, id),
    REC_FIELD("name", REC_TEXT, FoeRow, def.name),
    REC_FIELD("dice", REC_INT, FoeRow, def.dice),
    REC_FIELD("hp_bonus", REC_INT, FoeRow, def.hp_bonus),
    REC_FIELD("armor", REC_INT, FoeRow, def.armor),
    REC_FIELD("loot", REC_INT, FoeRow, def.loot),
    REC_FIELD("metal", REC_INT, FoeRow, def.metal),
    REC_FIELD("flags", REC_INT, FoeRow, def.flags),
    REC_FIELD("level", REC_INT, FoeRow, def.level),
    REC_ARRAY("attribute", REC_INT, FoeRow, def.attribute),
    REC_ARRAY("minimum", REC_INT, FoeRow, def.minimum),
    REC_ARRAY("maximum", REC_INT, FoeRow, def.maximum)
};
static const RecSchema g_foe_schema = { "FOED", "foedef", g_foe_fields, 12, (df_u16)sizeof(FoeRow), 0 };
static RecTable g_foe_table;
static FoeDef g_foe_classic[FOE_DEFS];
static int g_foe_kept;

static RecTable *foe_def_table(void)
{
    if (!g_foe_table.schema) { rec_table_init(&g_foe_table, &g_foe_schema, FOE_DEFS + 5); }
    return &g_foe_table;
}

static int foe_defs_put(RecPut put, void *ctx)
{
    static FoeRow rows[FOE_DEFS];
    int i;

    for (i = 0; i < FOE_DEFS; i++) { rows[i].id = (df_u32)i; rows[i].def = g_foe_classic[i]; }
    return rec_put_rows(put, ctx, &g_foe_schema, rows, FOE_DEFS, 0, 0);
}

static void foe_defs_bind(void)
{
    const RecTable *t = foe_def_table();
    int i;

    mem_copy(g_foe, g_foe_classic, sizeof(g_foe_classic));
    for (i = 0; i < t->count; i++) {
        const FoeRow *row = (const FoeRow *)(t->rows + (df_u32)i * t->schema->row_size);

        if (row->id < FOE_DEFS) { g_foe[row->id] = row->def; }
    }
}

void foe_defs_register(void)
{
    if (!g_foe_kept) { mem_copy(g_foe_classic, g_foe, sizeof(g_foe_classic)); g_foe_kept = 1; }
    maindat_register(foe_def_table, foe_defs_put, foe_defs_bind);
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "combat_nav_angle", g_nav_angle, 4, 1, (df_u32)sizeof(g_nav_angle) },
    { "combat_encounter", g_encounter, 1, 0, (df_u32)sizeof(g_encounter) },
    { "combat_cif", g_cif, 1, 0, (df_u32)sizeof(g_cif) },
    { "combat_swing", g_swing, 1, 0, (df_u32)sizeof(g_swing) },
    { "combat_swing_hit", g_swing_hit, 2, 1, (df_u32)sizeof(g_swing_hit) },
    { "combat_swing_damage", g_swing_damage, 2, 1, (df_u32)sizeof(g_swing_damage) },
    { "combat_weapon_skill", g_weapon_skill, 1, 0, (df_u32)sizeof(g_weapon_skill) },
    { "combat_body_part", g_body_part, 1, 0, (df_u32)sizeof(g_body_part) },
    { "combat_corpse", g_corpse, 2, 0, (df_u32)sizeof(g_corpse) },
    { "combat_swing_sound", g_swing_sound, 2, 1, (df_u32)sizeof(g_swing_sound) },
    { "combat_parry", g_parry, 1, 0, (df_u32)sizeof(g_parry) },
    { "combat_weight", g_weight, 2, 1, (df_u32)sizeof(g_weight) },
    { "combat_class_kind", g_class_kind, 1, 0, (df_u32)sizeof(g_class_kind) },
    { "combat_category", g_category, 1, 0, (df_u32)sizeof(g_category) },
    { "combat_language", g_language, 1, 0, (df_u32)sizeof(g_language) },
    { "combat_monster", g_monster, 2, 0, (df_u32)sizeof(g_monster) }
};
void lists_of_combatdefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
