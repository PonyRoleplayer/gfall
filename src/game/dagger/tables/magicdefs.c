#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/magicdefs.h"
#include "game/dagger/tables/magicdata.h"
#include "game/dagger/tables/combatdefs.h"
int effect_flags(int group, int sub) { return group >= 0 && group < 51 ? g_effect_flags[group][sub >= 0 && sub < 12 ? sub : 0] : 0; }
int effect_school(int group) { return group >= 0 && group < 51 ? g_school_skill[g_school[group]] : 0; }
int effect_formula(int group) { return group >= 0 && group < 51 ? g_formula[group] : 0; }
const df_i16 *effect_costs(int group, int sub)
{
    return group >= 0 && group < 51 ? g_cost[g_cost_index[group][sub >= 0 && sub < 12 ? sub : 0]] : 0;
}
int target_factor(int target) { return target >= 0 && target < 5 ? g_target_factor[target] : 0; }
int element_bit(int element) { return element >= 0 && element < 5 ? g_element_bit[element] : 0; }
df_u32 resist_flag(int element) { return element >= 0 && element < 5 ? g_resist_flag[element] : 0; }
int cast_sound(int element) { return element >= 0 && element < 5 ? g_cast_sound[element] : 0; }
int impact_sound(int element) { return element >= 0 && element < 5 ? g_impact_sound[element] : 0; }
const DiseaseDef *disease_def(int id) { return id >= 0 && id < 17 ? &g_disease[id] : 0; }
const df_i16 *poison_def(int id) { return id >= 128 && id < 140 ? g_poison[id-128] : 0; }
const df_u8 *creature_spells(int kind, int level)
{
    if (kind >= 128 && kind <= 146 && (foe_flags(kind) & 2)) {
        level /= 3; if (level > 6) { level = 6; } if (level < 0) { level = 0; }
        return g_class_spells[level];
    }
    return kind >= 0 && kind < 43 ? g_creature_spells[kind] : 0;
}
int dispel_kind(int kind, int category)
{
    int i;
    if (category < 0 || category > 1) { return 0; }
    for (i = category*7; i < category*7+7; i++) { if (g_undead_daedra[i] == kind) { return 1; } }
    return 0;
}
int creature_ignores_illusion(int kind) { return dispel_kind(kind,0) || dispel_kind(kind,1); }
const df_u8 *creature_diseases(int kind) { return kind == 3 ? g_bat_disease : kind == 19 ? g_mummy_disease : g_plague_disease; }
/* The spell maker's tables (spells.c): the targets an effect allows, its elemental level (the original reads 255 for an empty slot, past the 51 entries: the bytes that follow), the name of a subtype. */
int effect_target_class(int group) { return group >= 0 && group < 51 ? g_target_class[group] : 2; }
int effect_element_level(int group) { return group >= 0 && group < 256 ? g_element_level[group] : 0; }
const char *effect_sub_name(int group, int sub) { return group >= 0 && group < 51 && sub >= 0 && sub < 12 ? g_effect_sub_name[group][sub] : 0; }

/* ---- The diseases' definitions as records (magicdefs.h) ---- */
#include "game/dagger/tables/maindat.h"
#include "engine/core/mem.h"
static const RecField g_disease_def_fields[] = {
    REC_FIELD("id", REC_INT, DiseaseDef, id),
    REC_ARRAY("stat", REC_INT, DiseaseDef, stat),
    REC_FIELD("minimum", REC_INT, DiseaseDef, minimum),
    REC_FIELD("maximum", REC_INT, DiseaseDef, maximum),
    REC_FIELD("days", REC_INT, DiseaseDef, days),
    REC_FIELD("stage", REC_INT, DiseaseDef, stage)
};
static const RecSchema g_disease_def_schema = { "DISD", "diseasedef", g_disease_def_fields, 6, (df_u16)sizeof(DiseaseDef), 0 };
static RecTable g_disease_def_table;
static DiseaseDef g_disease_classic[DISEASE_DEFS];
static int g_disease_kept;

static RecTable *disease_def_table(void)
{
    if (!g_disease_def_table.schema) { rec_table_init(&g_disease_def_table, &g_disease_def_schema, DISEASE_DEFS + 3); }
    return &g_disease_def_table;
}

/* A row's id is the disease's place in the table (the struct's own id field is FALL.EXE's number for it, written as the record's id). */
static int disease_defs_put(RecPut put, void *ctx)
{
    static DiseaseDef rows[DISEASE_DEFS];
    int i;

    for (i = 0; i < DISEASE_DEFS; i++) { rows[i] = g_disease_classic[i]; rows[i].id = i; }
    return rec_put_rows(put, ctx, &g_disease_def_schema, rows, DISEASE_DEFS, 0, 0);
}

static void disease_defs_bind(void)
{
    const RecTable *t = disease_def_table();
    int i, id;

    mem_copy(g_disease, g_disease_classic, sizeof(g_disease_classic));
    for (i = 0; i < t->count; i++) {
        const DiseaseDef *row = (const DiseaseDef *)(t->rows + (df_u32)i * t->schema->row_size);

        if (row->id < 0 || row->id >= DISEASE_DEFS) { continue; }
        /* The row's numbers, under the table's own id for that place. */
        id = g_disease_classic[row->id].id;
        g_disease[row->id] = *row;
        g_disease[row->id].id = id;
    }
}

void disease_defs_register(void)
{
    if (!g_disease_kept) { mem_copy(g_disease_classic, g_disease, sizeof(g_disease_classic)); g_disease_kept = 1; }
    maindat_register(disease_def_table, disease_defs_put, disease_defs_bind);
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "magic_effect_flags", g_effect_flags, 1, 0, (df_u32)sizeof(g_effect_flags) },
    { "magic_cost_index", g_cost_index, 1, 0, (df_u32)sizeof(g_cost_index) },
    { "magic_cost", g_cost, 2, 1, (df_u32)sizeof(g_cost) },
    { "magic_poison", g_poison, 2, 1, (df_u32)sizeof(g_poison) },
    { "magic_school", g_school, 1, 0, (df_u32)sizeof(g_school) },
    { "magic_formula", g_formula, 1, 0, (df_u32)sizeof(g_formula) },
    { "magic_school_skill", g_school_skill, 1, 0, (df_u32)sizeof(g_school_skill) },
    { "magic_target_factor", g_target_factor, 2, 1, (df_u32)sizeof(g_target_factor) },
    { "magic_cast_sound", g_cast_sound, 2, 1, (df_u32)sizeof(g_cast_sound) },
    { "magic_impact_sound", g_impact_sound, 2, 1, (df_u32)sizeof(g_impact_sound) },
    { "magic_element_bit", g_element_bit, 1, 0, (df_u32)sizeof(g_element_bit) },
    { "magic_resist_flag", g_resist_flag, 4, 0, (df_u32)sizeof(g_resist_flag) },
    { "magic_bat_disease", g_bat_disease, 1, 0, (df_u32)sizeof(g_bat_disease) },
    { "magic_mummy_disease", g_mummy_disease, 1, 0, (df_u32)sizeof(g_mummy_disease) },
    { "magic_plague_disease", g_plague_disease, 1, 0, (df_u32)sizeof(g_plague_disease) },
    { "magic_spells1", g_spells1, 1, 0, (df_u32)sizeof(g_spells1) },
    { "magic_spells18", g_spells18, 1, 0, (df_u32)sizeof(g_spells18) },
    { "magic_spells21", g_spells21, 1, 0, (df_u32)sizeof(g_spells21) },
    { "magic_spells23", g_spells23, 1, 0, (df_u32)sizeof(g_spells23) },
    { "magic_spells25", g_spells25, 1, 0, (df_u32)sizeof(g_spells25) },
    { "magic_spells26", g_spells26, 1, 0, (df_u32)sizeof(g_spells26) },
    { "magic_spells27", g_spells27, 1, 0, (df_u32)sizeof(g_spells27) },
    { "magic_spells28", g_spells28, 1, 0, (df_u32)sizeof(g_spells28) },
    { "magic_spells29", g_spells29, 1, 0, (df_u32)sizeof(g_spells29) },
    { "magic_spells30", g_spells30, 1, 0, (df_u32)sizeof(g_spells30) },
    { "magic_spells31", g_spells31, 1, 0, (df_u32)sizeof(g_spells31) },
    { "magic_spells32", g_spells32, 1, 0, (df_u32)sizeof(g_spells32) },
    { "magic_spells33", g_spells33, 1, 0, (df_u32)sizeof(g_spells33) },
    { "magic_class_spells0", g_class_spells0, 1, 0, (df_u32)sizeof(g_class_spells0) },
    { "magic_class_spells1", g_class_spells1, 1, 0, (df_u32)sizeof(g_class_spells1) },
    { "magic_class_spells2", g_class_spells2, 1, 0, (df_u32)sizeof(g_class_spells2) },
    { "magic_class_spells3", g_class_spells3, 1, 0, (df_u32)sizeof(g_class_spells3) },
    { "magic_class_spells4", g_class_spells4, 1, 0, (df_u32)sizeof(g_class_spells4) },
    { "magic_class_spells5", g_class_spells5, 1, 0, (df_u32)sizeof(g_class_spells5) },
    { "magic_class_spells6", g_class_spells6, 1, 0, (df_u32)sizeof(g_class_spells6) },
    { "magic_target_class", g_target_class, 1, 0, (df_u32)sizeof(g_target_class) },
    { "magic_element_level", g_element_level, 1, 0, (df_u32)sizeof(g_element_level) },
    { "magic_undead_daedra", g_undead_daedra, 1, 0, (df_u32)sizeof(g_undead_daedra) }
};
void lists_of_magicdefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }

/* This file's tables of words as texts (tables/lists.h; docs/extending.md, 2): each array of strings below is cooked into MAIN.DAT's TXTS table and pointed at the merged rows. */
static const TextDef g_texts_here[] = {
    { "magic_effect_sub_name", (const char **)g_effect_sub_name, (int)(sizeof(g_effect_sub_name) / sizeof(const char *)) }
};
void texts_of_magicdefs(void) { texts_register(g_texts_here, (int)(sizeof(g_texts_here) / sizeof(g_texts_here[0]))); }
