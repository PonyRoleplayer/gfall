#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/itemdata.h"
#include "engine/core/mem.h"
#include "engine/core/log.h"

/* See itemdefs.h and docs/extending.md, 2. */

static const RecField g_template_fields[] = {
    REC_FIELD("id", REC_UINT, TemplateRow, id),
    REC_FIELD("name", REC_TEXT, TemplateRow, name),
    REC_FIELD("weight", REC_INT, TemplateRow, weight),
    REC_FIELD("condition", REC_INT, TemplateRow, condition),
    REC_FIELD("value", REC_INT, TemplateRow, value),
    REC_FIELD("variants", REC_INT, TemplateRow, variants),
    REC_FIELD("draw_order", REC_INT, TemplateRow, draw_order),
    REC_FIELD("flags", REC_INT, TemplateRow, flags),
    REC_FIELD("dropped_image", REC_INT, TemplateRow, dropped_image),
    REC_FIELD("inventory_image", REC_INT, TemplateRow, inventory_image),
    REC_FIELD("rarity", REC_INT, TemplateRow, rarity),
    REC_FIELD("capacity", REC_INT, TemplateRow, capacity)
};
const RecSchema template_schema = {
    "TMPL", "template", g_template_fields, (int)(sizeof(g_template_fields) / sizeof(g_template_fields[0])),
    (df_u16)sizeof(TemplateRow), 0
};
static const RecField g_group_fields[] = {
    REC_FIELD("id", REC_UINT, GroupRow, id),
    REC_FIELD("template", REC_UINT, GroupRow, template_id),
    REC_FIELD("slot", REC_INT, GroupRow, slot)
};
/* A new place is of a thing not worn until its row says where. */
static const GroupRow g_group_default = { 0, 0, ITEM_SLOT_NONE };
const RecSchema item_group_schema = {
    "IGRP", "itemgroup", g_group_fields, (int)(sizeof(g_group_fields) / sizeof(g_group_fields[0])),
    (df_u16)sizeof(GroupRow), &g_group_default
};

static RecTable g_templates, g_item_groups;

RecTable *template_table(void)
{
    if (!g_templates.schema) { rec_table_init(&g_templates, &template_schema, ITEM_TEMPLATES_BASE + 32); }
    return &g_templates;
}

RecTable *item_group_table(void)
{
    if (!g_item_groups.schema) { rec_table_init(&g_item_groups, &item_group_schema, 512); }
    return &g_item_groups;
}

/* A classic group list's end (itemdata.h, generated). */
#define GROUP_LIST_END 65535
/* The item groups whose places carry a clothing slot: men's and women's clothing. */
#define GROUP_MENS 6
#define GROUP_WOMENS 12

int templates_classic(TemplateRow *out, int cap)
{
    int i;

    for (i = 0; i < ITEM_TEMPLATES_BASE && i < cap; i++) {
        const ItemDef *d = &g_template[i];

        mem_zero(&out[i], sizeof(out[i]));
        out[i].id = (df_u16)i;
        df_copy(out[i].name, d->name, ITEM_NAME);
        out[i].weight = d->weight; out[i].condition = d->condition; out[i].value = d->value; out[i].variants = d->variants;
        out[i].draw_order = d->draw_order; out[i].flags = d->flags; out[i].dropped_image = d->dropped_image; out[i].inventory_image = d->inventory_image;
        out[i].rarity = g_rarity[i]; out[i].capacity = g_capacity[i];
    }
    return i;
}

static int classic_slot(int group, int index);

int item_groups_classic(GroupRow *out, int cap)
{
    int g, k, n = 0;

    for (g = 0; g < ITEM_GROUPS; g++) {
        for (k = 0; g_groups[g][k] != GROUP_LIST_END && n < cap; k++) {
            mem_zero(&out[n], sizeof(out[n]));
            out[n].id = (df_u16)ITEM_GROUP_ID(g, k);
            out[n].template_id = g_groups[g][k];
            out[n].slot = (df_i16)classic_slot(g, k);
            n++;
        }
    }
    return n;
}

/*
 * What the lookups read, filled by templates_bind: each template with its rarity and capacity and whether it is there; each group's places (a template's number) with their
 * slot bytes, and how many places from 0 are filled.
 */
typedef struct BoundTemplate { ItemDef def; int rarity, capacity; int used; } BoundTemplate;
static BoundTemplate g_bound[ITEM_TEMPLATES_MOST];
static df_u16 g_place[ITEM_GROUPS][ITEM_GROUP_KINDS_MOST];
static df_i16 g_place_slot[ITEM_GROUPS][ITEM_GROUP_KINDS_MOST];
static df_u8 g_place_used[ITEM_GROUPS][ITEM_GROUP_KINDS_MOST];
static int g_kinds[ITEM_GROUPS];
static int g_is_bound;

static void bind_template(const TemplateRow *row)
{
    BoundTemplate *b;

    if (row->id >= ITEM_TEMPLATES_MOST) { log_print(LOG_WARN, "data: item template %d is past the most the game holds, skipped", (int)row->id); return; }
    b = &g_bound[row->id];
    df_copy(b->def.name, row->name, ITEM_NAME);
    b->def.weight = row->weight; b->def.condition = row->condition; b->def.value = row->value; b->def.variants = row->variants;
    b->def.draw_order = row->draw_order; b->def.flags = row->flags; b->def.dropped_image = row->dropped_image; b->def.inventory_image = row->inventory_image;
    b->rarity = row->rarity; b->capacity = row->capacity; b->used = 1;
}

static void bind_place(const GroupRow *row)
{
    int group = row->id / ITEM_GROUP_STRIDE, index = row->id % ITEM_GROUP_STRIDE;

    if (group >= ITEM_GROUPS || index >= ITEM_GROUP_KINDS_MOST) { log_print(LOG_WARN, "data: item group place %d is no place of the game's groups, skipped", (int)row->id); return; }
    if (row->template_id >= ITEM_TEMPLATES_MOST || !g_bound[row->template_id].used) {
        log_print(LOG_WARN, "data: item group place %d lists template %d, which no file has, skipped", (int)row->id, (int)row->template_id);
        return;
    }
    g_place[group][index] = row->template_id; g_place_slot[group][index] = row->slot; g_place_used[group][index] = 1;
}

void templates_bind(void)
{
    static TemplateRow classic_rows[ITEM_TEMPLATES_BASE];
    static GroupRow classic_places[ITEM_PLACES_CLASSIC_MOST];
    const RecTable *templates = template_table(), *groups = item_group_table();
    int i, g, n;

    mem_zero(g_bound, sizeof(g_bound)); mem_zero(g_place_used, sizeof(g_place_used)); mem_zero(g_kinds, sizeof(g_kinds));
    if (templates->count && groups->count) {
        for (i = 0; i < templates->count; i++) { bind_template((const TemplateRow *)(templates->rows + (df_u32)i * templates->schema->row_size)); }
        for (i = 0; i < groups->count; i++) { bind_place((const GroupRow *)(groups->rows + (df_u32)i * groups->schema->row_size)); }
    } else {
        n = templates_classic(classic_rows, ITEM_TEMPLATES_BASE);
        for (i = 0; i < n; i++) { bind_template(&classic_rows[i]); }
        n = item_groups_classic(classic_places, ITEM_PLACES_CLASSIC_MOST);
        for (i = 0; i < n; i++) { bind_place(&classic_places[i]); }
    }
    /* A group's kinds: its places from 0 up to the first one missing. A place past a gap is never reached, and is said. */
    for (g = 0; g < ITEM_GROUPS; g++) {
        for (n = 0; n < ITEM_GROUP_KINDS_MOST && g_place_used[g][n]; n++) { }
        g_kinds[g] = n;
        for (i = n; i < ITEM_GROUP_KINDS_MOST; i++) {
            if (g_place_used[g][i]) { log_print(LOG_WARN, "data: item group %d has place %d but not place %d: the places after the gap are not used", g, i, n); break; }
        }
    }
    g_is_bound = 1;
}

/* The lookups bind FALL.EXE's own rows the first time, should nothing have bound yet (a test that reads an item before any MAIN.DAT). */
static void bound(void) { if (!g_is_bound) { templates_bind(); } }

static int placed(int group, int index)
{
    bound();
    return group >= 0 && group < ITEM_GROUPS && index >= 0 && index < g_kinds[group];
}

const ItemDef *item_def(int group, int index)
{
    return placed(group, index) ? &g_bound[g_place[group][index]].def : 0;
}

int item_rarity(int group, int index)
{
    return placed(group, index) ? g_bound[g_place[group][index]].rarity : 0;
}

int template_index(int group, int index)
{
    return placed(group, index) ? g_place[group][index] : -1;
}

int item_capacity(int group, int index)
{
    return placed(group, index) ? g_bound[g_place[group][index]].capacity : 0;
}

int item_kinds(int group)
{
    bound();
    return group >= 0 && group < ITEM_GROUPS ? g_kinds[group] : 0;
}

int template_place(int template_id, int *group, int *index)
{
    int g, k;

    bound();
    for (g = 0; g < ITEM_GROUPS; g++) {
        for (k = 0; k < g_kinds[g]; k++) {
            if ((int)g_place[g][k] == template_id) { *group = g; *index = k; return 1; }
        }
    }
    return 0;
}

/* FALL.EXE's rule for a classic place's slot (equip.c): armour and jewellery by their index, a weapon in the hand, a gem in its own, clothing by the two slot tables. */
static int classic_slot(int group, int index)
{
    static const int armor[] = {18,20,23,15,13,12,26,21,21,21,21};
    static const int jewel[] = {0,6,4,2,8,0,2,-1};
    int slot;
    if (group == 2) { return armor[index]; }
    if (group == 3) { return index < 18 ? 19 : ITEM_SLOT_NONE; }
    if (group == 14) { return 10; }
    if (group == 25) { return jewel[index]; }
    if (group != GROUP_MENS && group != GROUP_WOMENS) { return ITEM_SLOT_NONE; }
    slot = group == GROUP_MENS ? g_male_slot[index] : g_female_slot[index];
    if (slot == 13) { return 14; }
    if (slot == 22) { return 24; }
    return slot == 12 || slot == 17 || slot == 26 ? slot : ITEM_SLOT_NONE;
}

int item_slot(int group, int index)
{
    return placed(group, index) ? g_place_slot[group][index] : ITEM_SLOT_NONE;
}

int body_shape(int race) { return race >= 0 && race < 8 ? g_shape[race] : 2; }
int start_spell(int klass, int index)
{
    return klass >= 0 && klass < 7 && index >= 0 && index < 6 ? g_start_spell[klass * 6 + index] : 255;
}
int loot_group(int category) { return category >= 0 && category < 15 ? g_loot_group[category] : -1; }
const df_u16 *item_loot_list(int index) { return index >= 0 && index < 21 ? g_loot[index] : 0; }
int material_share(int index) { return index >= 0 && index < 10 ? g_share[index] : 0; }
int material_value(int index) { return index >= 0 && index < 10 ? g_value[index] : 1; }
int material_weight(int index) { return index >= 0 && index < 10 ? g_weight[index] : 4; }
int material_condition(int index) { return index >= 0 && index < 10 ? g_condition[index] : 4; }
const char *material_name(int index)
{
    static const char *name[] = {"Iron", "Steel", "Silver", "Elven", "Dwarven", "Mithril", "Adamantium", "Ebony", "Orcish", "Daedric"};
    return index >= 0 && index < 10 ? name[index] : "";
}
int book_id(int index) { return index >= 0 && index < book_count() ? g_book[index] : -1; }
int book_count(void) { return sizeof(g_book) / sizeof(g_book[0]); }
int book_rarity(int index) { return index >= 0 && index < book_count() ? g_book_rarity[index] : 0; }
int group_tab(int group) { return group >= 0 && group < 29 ? g_group_tab[group] : -1; }
int weapon_sound(int index) { return index >= 0 && index < 19 ? g_weapon_sound[index] : 0; }
int weapon_damage(int index, int maximum)
{
    return index >= 0 && index < 19 ? (maximum ? g_damage_max[index] : g_damage_min[index]) : 0;
}
const char *condition_name(int condition, int maximum)
{
    int percent, i;
    percent = maximum ? condition*100/maximum : 0;
    for (i = 0; i < 7 && percent > g_condition_threshold[i]; i++) { }
    return g_condition_name[i];
}
int effect_text(int group, int subtype)
{
    if (group < 0 || group >= 51) { return -1; }
    return 1200 + g_effect_text[group] + (group != 29 && subtype >= 0 && subtype < 12 ? subtype : 0);
}
const char *effect_subtype(int group, int subtype)
{
    const char *name;
    name = group >= 0 && group < 51 && subtype >= 0 && subtype < 12 ? g_effect_subtype[group][subtype] : 0;
    return name ? name : "";
}

int weapon_proficiency(int index) { return index >= 0 && index < 19 ? g_proficiency[index] : 0; }
const char *effect_name(int group) { return group >= 0 && group < 51 ? g_effect_name[group] : ""; }

int dungeon_loot_kind(int type) { return type >= 0 && type < 19 ? g_dungeon_loot[type]-1 : 0; }

int armor_base(int type) { return type >= 0 && type < 3 ? g_armor_base[type] : 0; }
int armor_slot(int part) { return part >= 0 && part < 7 ? g_armor_slot[part] : -1; }
int material_hit(int material) { return material >= 0 && material < 10 ? g_material_hit[material] : 0; }
int shield_covers(int index, int part)
{
    int i;
    if (index < 7 || index > 10 || part < 0 || part >= 7) { return 0; }
    for (i = 0; i < 4; i++) { if (g_shield_part[(index-7)*4+i] == part) { return 1; } }
    return 0;
}

int item_ink(int color, int index)
{
    int first;
    if (color > 0 && color < 16) {
        first = g_dye_ranges[color*2];
        if (index >= first && index < first+16) { return g_dye_ranges[color*2+1]+index-first; }
    } else if (color >= 16 && color < 26 && index >= 112 && index < 128) {
        return g_dye_metal[(color-16)*16+index-112];
    }
    return index;
}
int clothing_dye(int special, int roll)
{
    return special ? g_sash_dye[roll & 3] : g_pants_dye[roll & 3];
}
int clothing_next(int group, int index, int record)
{
    const df_u8 *style;
    int first, kind;
    if (record < 0 || record >= 111) { return record; }
    style = group == 12 ? g_female_style : g_male_style;
    kind = style[record];
    if (!kind) { return record; }
    if (record+1 < 111 && style[record+1] == kind) { return record+1; }
    first = clothing_first(group,record);
    if ((group == 6 && (index == 13 || index == 14)) || (group == 12 && (index == 9 || index == 10))) { first++; }
    return first < 111 ? first : record;
}
int clothing_first(int group, int record)
{
    const df_u8 *style;
    if (record < 0 || record >= 111) { return record; }
    style = group == 12 ? g_female_style : g_male_style;
    while (record > 0 && style[record-1] == style[record]) { record--; }
    return record;
}
