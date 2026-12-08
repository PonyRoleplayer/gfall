#ifndef GFALL_ITEMDEFS_H
#define GFALL_ITEMDEFS_H

/* FALL.EXE's item templates, group maps, equipment slots and loot tables.
 * Values are extracted from the byte-perfect image; see tools/gfall-data.py
 * and docs/game.md. No dependency on GFALL's rules. */
#include "engine/core/df.h"
#include "engine/assets/recfile.h"
#include "game/dagger/tables/settings.h"

#define ITEM_NAME 25
typedef struct ItemDef {
    char name[ITEM_NAME];
    int weight, condition, value;
    int variants, draw_order, flags, dropped_image, inventory_image;
} ItemDef;

/*
 * The item templates and the item groups as records (docs/extending.md, 2): FALL.EXE's 288 templates and its 29 group lists are what the first run cooks into MAIN.DAT
 * (tables/itemdata.h, generated from the exe, is the importer's source and nothing else's), a mod adds templates and lists them in groups, and templates_bind copies the merged
 * rows into the arrays item_def, item_kinds, template_index, item_rarity, item_capacity and item_slot read. A lookup in play is an array read, as it was.
 *
 * TMPL (template): a template by its index, 0..287 FALL.EXE's; a mod's from ITEM_TEMPLATES_BASE up. IGRP (itemgroup): the template at a place of a group, id = group *
 * ITEM_GROUP_STRIDE + index, with the equipment slot the thing is worn or held in (what item_slot answers: FALL.EXE's rule by group and its two clothing tables, worked out
 * when the rows are cooked; ITEM_SLOT_NONE, -1, for a thing that is not worn, which is also a new row's default). A group's kinds are its
 * places from 0 up to the first one missing, as classic's lists end at their terminator: a mod lists its template at the next free place. One template may stand in several
 * groups (classic's plants do).
 */
#define ITEM_GROUPS 29
#define ITEM_TEMPLATES_BASE 288
/* The most templates and the most places a group the bound arrays hold; a row past either is refused with a log line. 128 a group keeps an index in a signed byte. */
#define ITEM_TEMPLATES_MOST 512
#define ITEM_GROUP_KINDS_MOST 128
#define ITEM_GROUP_STRIDE 256
/* Room for every place of FALL.EXE's own group lists (some 330), for the importer's rows. */
#define ITEM_PLACES_CLASSIC_MOST 512
#define ITEM_GROUP_ID(group, index) ((group) * ITEM_GROUP_STRIDE + (index))
typedef struct TemplateRow {
    df_u16 id;
    char name[ITEM_NAME];
    df_i32 weight, condition, value, variants, draw_order, flags, dropped_image, inventory_image, rarity, capacity;
} TemplateRow;
#define ITEM_SLOT_NONE -1
typedef struct GroupRow {
    df_u16 id;
    df_u16 template_id;
    df_i16 slot;
} GroupRow;
extern const RecSchema template_schema;
extern const RecSchema item_group_schema;
RecTable *template_table(void);
RecTable *item_group_table(void);
/* FALL.EXE's own rows, for the importer: the 288 templates, and every place of every group. How many. */
int templates_classic(TemplateRow *out, int cap);
int item_groups_classic(GroupRow *out, int cap);
/*
 * The numbers that go with an item's place, as records too (docs/extending.md, 2), so a mod's new weapon strikes and a mod can retune a metal or a loot list:
 *   WPNS (weaponstat): a weapon by its index in ITEM_GROUP_WEAPON: its damage range, its swing's sound and the skill that wields it (a bit of FALL.EXE's proficiency word).
 *   METL (metal): one of the MATERIALS metals by index: its name, its share of the material roll, and its value, weight, condition and to-hit numbers. Ten of them: the
 *     count is the code's (an item's material is one of ten everywhere), the numbers are the table's.
 *   LTBL (loottable): one of FALL.EXE's LOOT_LISTS loot lists by index: its LOOT_COLUMNS chance numbers.
 * Bound with the templates (templates_bind); with no rows merged, FALL.EXE's own.
 */
#define LOOT_LISTS 21
#define LOOT_COLUMNS 15
#define METAL_NAME 16
typedef struct WeaponStatRow { df_u16 id; df_i16 damage_min, damage_max, sound; df_u16 skill; } WeaponStatRow;
typedef struct MetalRow { df_u16 id; char name[METAL_NAME]; df_u16 share, value, weight, condition; df_i16 hit; } MetalRow;
typedef struct LootTableRow { df_u16 id; df_u16 chance[LOOT_COLUMNS]; } LootTableRow;
extern const RecSchema weapon_stat_schema;
extern const RecSchema metal_schema;
extern const RecSchema loot_list_schema;
RecTable *weapon_stat_table(void);
RecTable *metal_table(void);
RecTable *loot_list_table(void);
/* FALL.EXE's own rows, for the importer; how many. */
int weapon_stats_classic(WeaponStatRow *out, int cap);
int metals_classic(MetalRow *out, int cap);
int loot_lists_classic(LootTableRow *out, int cap);

/* After the last merge (maindat_apply): the merged rows into the arrays the lookups read. With no rows merged at all (a program that never read a MAIN.DAT) FALL.EXE's own. */
void templates_bind(void);


/*
 * The item groups of FALL.EXE (an item's group, with its index inside the group), in Daggerfall Unity's ItemGroups order. The eight ingredient groups have the
 * range's two names only: plants 15 and 16, creature parts 17..19, miscellaneous 20 and 22, metals 21.
 * A name is for the groups the game's rules name; the numbers are the data's.
 */
enum {
    ITEM_GROUP_DRUGS = 0,
    ITEM_GROUP_USELESS = 1,
    ITEM_GROUP_ARMOR = 2,
    ITEM_GROUP_WEAPON = 3,
    ITEM_GROUP_MAGIC_ITEM = 4,
    ITEM_GROUP_ARTIFACT = 5,
    ITEM_GROUP_MENS_CLOTHING = 6,
    ITEM_GROUP_BOOK = 7,
    ITEM_GROUP_FURNITURE = 8,
    ITEM_GROUP_CURIO = 9,
    ITEM_GROUP_RELIGIOUS = 10,
    ITEM_GROUP_MAP = 11,
    ITEM_GROUP_WOMENS_CLOTHING = 12,
    ITEM_GROUP_PAINTING = 13,
    ITEM_GROUP_GEM = 14,
    ITEM_GROUP_INGREDIENT_FIRST = 15,
    ITEM_GROUP_INGREDIENT_LAST = 22,
    ITEM_GROUP_TRANSPORT = 23,
    ITEM_GROUP_DEED = 24,
    ITEM_GROUP_JEWELRY = 25,
    ITEM_GROUP_QUEST_ITEM = 26,
    ITEM_GROUP_MISC = 27,
    ITEM_GROUP_CURRENCY = 28
};
/* Indexes in ITEM_GROUP_MISC: the spellbook, a soul trap, a letter of credit. In ITEM_GROUP_WEAPON: the two bows and the arrow. */
enum { MISC_SPELLBOOK = 0, MISC_SOUL_TRAP = 1, MISC_LETTER_OF_CREDIT = 2, MISC_HOUSE_DEED = 6 };
/* The curios' letter (group 9, index 5): a quest's letter, read from the quest that holds it. */
#define CURIO_LETTER 5
/* The curios' bandage (group 9, index 2: template 249), used to bind wounds (ours, docs/game-additions.md 42). */
#define CURIO_BANDAGE 2
/*
 * Ingredients by their row in FALL.EXE's item templates (tables/itemdata.h, the 288; template_place finds the group and index), the ones named for
 * a creature: the parts the hunter's share gives (ours, play/combat/foegear.c, docs/game-additions.md 58).
 */
enum {
    TEMPLATE_WEREWOLF_BLOOD = 33, TEMPLATE_WEREBOAR_TUSK = 34, TEMPLATE_NYMPH_HAIR = 36, TEMPLATE_WRAITH_ESSENCE = 38, TEMPLATE_ECTOPLASM = 39,
    TEMPLATE_SPIDER_VENOM = 41, TEMPLATE_LICH_DUST = 45, TEMPLATE_DRAGON_SCALES = 46, TEMPLATE_GIANT_SCORPION_STINGER = 47,
    TEMPLATE_MUMMY_WRAPPINGS = 49, TEMPLATE_GIANT_BLOOD = 50, TEMPLATE_DAEDRA_HEART = 53, TEMPLATE_BIG_TOOTH = 56, TEMPLATE_SMALL_TOOTH = 58,
    TEMPLATE_ORC_BLOOD = 61
};
enum { WEAPON_SHORT_BOW = 16, WEAPON_LONG_BOW = 17, WEAPON_ARROW = 18 };
enum { MENS_KHAJIIT_SUIT = 15, WOMENS_KHAJIIT_SUIT = 11 };

/*
 * Making an item (item_roll_material, item_roll_armor_type, item_roll_dye, item_init_from_template; equip.c leaves the numbers inline). A material is a roll of 0..MATERIAL_ROLL_MAX, plus
 * (level - MATERIAL_LEVEL_PIVOT) times MATERIAL_LEVEL_LOW_MUL below the pivot or MATERIAL_LEVEL_HIGH_MUL above, held to 0..MATERIAL_ROLL_CLAMP, walked down the MATERIALS-long share table; the
 * item's colour is MATERIAL_COLOR_BASE + the material (ITEM_COLOR_PLAIN with none), its value times MATERIAL_VALUE_MUL times the table's, its weight and condition the table's over MATERIAL_SCALE.
 * A picture is a record of IMAGE_ARCHIVE_STRIDE in its archive; a male armour picture is ARMOR_MALE_OFFSET archives on. Armour is leather under ARMOR_LEATHER_CHANCE, chain under
 * ARMOR_CHAIN_CHANCE, else plate (ARMOR_LEATHER, ARMOR_CHAIN, ARMOR_PLATE; leather weighs half). Clothing is dyed unless a roll of 0..100 is under DYE_KEEP_CHANCE, in colours
 * DYE_COLOR_MIN..MAX; a few styles take their dye from a table (MENS_DYED_FIRST and the next, WOMENS_DYED, MENS_DYED_OTHER) and a few start one picture on (MENS_EXTRA_STYLE and the next,
 * WOMENS_EXTRA_STYLE and the next). A recipe (MISC_RECIPE) is one of RECIPES; an arrow stack holds ARROW_STACK_MIN..ARROW_STACK_ROLL_MAX; a book is worth BOOK_VALUE_MIN and up to
 * BOOK_VALUE_SPREAD - 1 more.
 */
/* From here the rules' numbers are settings (tables/settings.def holds each one's default, FALL.EXE's, and its limits; docs/extending.md, 1): a mod can give another value. */
#define MATERIALS 10
#define MATERIAL_ROLL_MAX GSI(MATERIAL_ROLL_MAX)
#define MATERIAL_LEVEL_PIVOT GSI(MATERIAL_LEVEL_PIVOT)
#define MATERIAL_LEVEL_LOW_MUL GSI(MATERIAL_LEVEL_LOW_MUL)
#define MATERIAL_LEVEL_HIGH_MUL GSI(MATERIAL_LEVEL_HIGH_MUL)
#define MATERIAL_ROLL_CLAMP GSI(MATERIAL_ROLL_CLAMP)
/* Inside any building (player_environment 2, not only a shop) the roll falls by (MATERIAL_QUALITY_PIVOT - the building's quality) times MATERIAL_QUALITY_MUL (item_roll_material, equip.c 235..280):
 * a poor shop sells poorer metal. Plus MATERIAL_ENCHANTED_ADD, to 255, for an item that has an enchantment when its material is rolled. */
#define MATERIAL_QUALITY_PIVOT GSI(MATERIAL_QUALITY_PIVOT)
#define MATERIAL_QUALITY_MUL GSI(MATERIAL_QUALITY_MUL)
#define MATERIAL_ENCHANTED_ADD GSI(MATERIAL_ENCHANTED_ADD)
#define MATERIAL_COLOR_BASE 16
#define MATERIAL_VALUE_MUL GSI(MATERIAL_VALUE_MUL)
#define MATERIAL_SCALE GSI(MATERIAL_SCALE)
#define ITEM_COLOR_PLAIN 18
#define IMAGE_ARCHIVE_STRIDE 128
#define ARMOR_MALE_OFFSET 4
#define ARMOR_LEATHER_CHANCE GSI(ARMOR_LEATHER_CHANCE)
#define ARMOR_CHAIN_CHANCE GSI(ARMOR_CHAIN_CHANCE)
/* The armour pieces' indexes in ITEM_GROUP_ARMOR; from ARMOR_SHIELD_FIRST the shields (buckler, round, kite, tower). */
enum { ARMOR_CUIRASS = 0, ARMOR_GAUNTLETS = 1, ARMOR_GREAVES = 2, ARMOR_LEFT_PAULDRON = 3, ARMOR_RIGHT_PAULDRON = 4, ARMOR_HELM = 5, ARMOR_BOOTS = 6, ARMOR_SHIELD_FIRST = 7 };
#define ARMOR_PIECES 7
#define ARMOR_LEATHER 0
#define ARMOR_CHAIN 1
#define ARMOR_PLATE 2
#define DYE_KEEP_CHANCE GSI(DYE_KEEP_CHANCE)
#define DYE_COLOR_MIN GSI(DYE_COLOR_MIN)
#define DYE_COLOR_MAX GSI(DYE_COLOR_MAX)
#define MENS_DYED_FIRST 10
#define WOMENS_DYED 8
#define MENS_DYED_OTHER 4
#define MENS_EXTRA_STYLE 13
#define WOMENS_EXTRA_STYLE 9
#define MISC_RECIPE 4
#define RECIPES 20
#define ARROW_STACK_MIN GSI(ARROW_STACK_MIN)
#define ARROW_STACK_ROLL_MAX GSI(ARROW_STACK_ROLL_MAX)
#define BOOK_VALUE_MIN GSI(BOOK_VALUE_MIN)
#define BOOK_VALUE_SPREAD GSI(BOOK_VALUE_SPREAD)

const ItemDef *item_def(int group, int index);
/* A template's rarity and capacity (FALL.EXE's +0x28 and +0x1E): 0 for an item that is none. */
int item_rarity(int group, int index);
int item_capacity(int group, int index);
/* The template (FALL.EXE's 288) an item of this group and index is made from, -1 for none. */
int template_index(int group, int index);
int item_kinds(int group);
/* Where a template (an index of FALL.EXE's item templates) is listed: its group and its index in the group; 0 when no group lists it. */
int template_place(int template_id, int *group, int *index);
int item_slot(int group, int index);
int body_shape(int race);
int start_spell(int klass, int index);
int loot_group(int category);
int dungeon_loot_kind(int type);
const df_u16 *item_loot_list(int index);
int material_share(int index);
int material_value(int index);
int material_weight(int index);
int material_condition(int index);
const char *material_name(int index);
int book_id(int index);
int book_count(void);
int book_rarity(int index);
int group_tab(int group);
int weapon_sound(int index);
int weapon_damage(int index, int maximum);
const char *condition_name(int condition, int maximum);
int effect_text(int group, int subtype);
const char *effect_subtype(int group, int subtype);
int weapon_proficiency(int index);
int armor_base(int type);
int armor_slot(int part);
int shield_covers(int index, int part);
int material_hit(int material);
int item_ink(int color, int index);
int clothing_dye(int special, int roll);
int clothing_next(int group, int index, int record);
int clothing_first(int group, int record);
const char *effect_name(int group);
#endif
