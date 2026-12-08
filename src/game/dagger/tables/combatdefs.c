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
    /* The creatures' animation scripts, a list a kind: byte code, a frame a few bytes (anim.h). */
    { "combat_anim0", g_anim0, 1, 0, (df_u32)sizeof(g_anim0) },
    { "combat_anim1", g_anim1, 1, 0, (df_u32)sizeof(g_anim1) },
    { "combat_anim2", g_anim2, 1, 0, (df_u32)sizeof(g_anim2) },
    { "combat_anim3", g_anim3, 1, 0, (df_u32)sizeof(g_anim3) },
    { "combat_anim4", g_anim4, 1, 0, (df_u32)sizeof(g_anim4) },
    { "combat_anim5", g_anim5, 1, 0, (df_u32)sizeof(g_anim5) },
    { "combat_anim6", g_anim6, 1, 0, (df_u32)sizeof(g_anim6) },
    { "combat_anim7", g_anim7, 1, 0, (df_u32)sizeof(g_anim7) },
    { "combat_anim8", g_anim8, 1, 0, (df_u32)sizeof(g_anim8) },
    { "combat_anim9", g_anim9, 1, 0, (df_u32)sizeof(g_anim9) },
    { "combat_anim10", g_anim10, 1, 0, (df_u32)sizeof(g_anim10) },
    { "combat_anim11", g_anim11, 1, 0, (df_u32)sizeof(g_anim11) },
    { "combat_anim12", g_anim12, 1, 0, (df_u32)sizeof(g_anim12) },
    { "combat_anim13", g_anim13, 1, 0, (df_u32)sizeof(g_anim13) },
    { "combat_anim14", g_anim14, 1, 0, (df_u32)sizeof(g_anim14) },
    { "combat_anim15", g_anim15, 1, 0, (df_u32)sizeof(g_anim15) },
    { "combat_anim16", g_anim16, 1, 0, (df_u32)sizeof(g_anim16) },
    { "combat_anim17", g_anim17, 1, 0, (df_u32)sizeof(g_anim17) },
    { "combat_anim18", g_anim18, 1, 0, (df_u32)sizeof(g_anim18) },
    { "combat_anim19", g_anim19, 1, 0, (df_u32)sizeof(g_anim19) },
    { "combat_anim20", g_anim20, 1, 0, (df_u32)sizeof(g_anim20) },
    { "combat_anim21", g_anim21, 1, 0, (df_u32)sizeof(g_anim21) },
    { "combat_anim22", g_anim22, 1, 0, (df_u32)sizeof(g_anim22) },
    { "combat_anim23", g_anim23, 1, 0, (df_u32)sizeof(g_anim23) },
    { "combat_anim24", g_anim24, 1, 0, (df_u32)sizeof(g_anim24) },
    { "combat_anim25", g_anim25, 1, 0, (df_u32)sizeof(g_anim25) },
    { "combat_anim26", g_anim26, 1, 0, (df_u32)sizeof(g_anim26) },
    { "combat_anim27", g_anim27, 1, 0, (df_u32)sizeof(g_anim27) },
    { "combat_anim28", g_anim28, 1, 0, (df_u32)sizeof(g_anim28) },
    { "combat_anim29", g_anim29, 1, 0, (df_u32)sizeof(g_anim29) },
    { "combat_anim30", g_anim30, 1, 0, (df_u32)sizeof(g_anim30) },
    { "combat_anim31", g_anim31, 1, 0, (df_u32)sizeof(g_anim31) },
    { "combat_anim32", g_anim32, 1, 0, (df_u32)sizeof(g_anim32) },
    { "combat_anim33", g_anim33, 1, 0, (df_u32)sizeof(g_anim33) },
    { "combat_anim34", g_anim34, 1, 0, (df_u32)sizeof(g_anim34) },
    { "combat_anim35", g_anim35, 1, 0, (df_u32)sizeof(g_anim35) },
    { "combat_anim36", g_anim36, 1, 0, (df_u32)sizeof(g_anim36) },
    { "combat_anim37", g_anim37, 1, 0, (df_u32)sizeof(g_anim37) },
    { "combat_anim38", g_anim38, 1, 0, (df_u32)sizeof(g_anim38) },
    { "combat_anim39", g_anim39, 1, 0, (df_u32)sizeof(g_anim39) },
    { "combat_anim40", g_anim40, 1, 0, (df_u32)sizeof(g_anim40) },
    { "combat_anim41", g_anim41, 1, 0, (df_u32)sizeof(g_anim41) },
    { "combat_anim42", g_anim42, 1, 0, (df_u32)sizeof(g_anim42) },
    { "combat_anim128", g_anim128, 1, 0, (df_u32)sizeof(g_anim128) },
    { "combat_anim129", g_anim129, 1, 0, (df_u32)sizeof(g_anim129) },
    { "combat_anim130", g_anim130, 1, 0, (df_u32)sizeof(g_anim130) },
    { "combat_anim131", g_anim131, 1, 0, (df_u32)sizeof(g_anim131) },
    { "combat_anim132", g_anim132, 1, 0, (df_u32)sizeof(g_anim132) },
    { "combat_anim133", g_anim133, 1, 0, (df_u32)sizeof(g_anim133) },
    { "combat_anim134", g_anim134, 1, 0, (df_u32)sizeof(g_anim134) },
    { "combat_anim135", g_anim135, 1, 0, (df_u32)sizeof(g_anim135) },
    { "combat_anim136", g_anim136, 1, 0, (df_u32)sizeof(g_anim136) },
    { "combat_anim137", g_anim137, 1, 0, (df_u32)sizeof(g_anim137) },
    { "combat_anim138", g_anim138, 1, 0, (df_u32)sizeof(g_anim138) },
    { "combat_anim139", g_anim139, 1, 0, (df_u32)sizeof(g_anim139) },
    { "combat_anim140", g_anim140, 1, 0, (df_u32)sizeof(g_anim140) },
    { "combat_anim141", g_anim141, 1, 0, (df_u32)sizeof(g_anim141) },
    { "combat_anim142", g_anim142, 1, 0, (df_u32)sizeof(g_anim142) },
    { "combat_anim143", g_anim143, 1, 0, (df_u32)sizeof(g_anim143) },
    { "combat_anim144", g_anim144, 1, 0, (df_u32)sizeof(g_anim144) },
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
