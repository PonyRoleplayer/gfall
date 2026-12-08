#ifndef GFALL_ITEMMAKER_H
#define GFALL_ITEMMAKER_H

/*
 * The item maker's rules (itemmakr.c, func_000576FF, func_00057147, func_00057F8B and func_00058A31 of the decompilation; docs/item-making-math.md there,
 * docs/game-itemmaker.md here for which of the original's bugs are fixed): ten slots of powers and side effects on one item, what each costs in the item's
 * enchantment points and in gold, what an item may be given, and the item made. The screen is stage 2.
 *
 * A slot is a power (kind 0, type 0..14) or a side effect (kind 1, type 0..10, the item's type 15..25). A parameter is a list index (the three spell lists, the
 * labels), a creature id (a soul) or -1 for none. Each slot carries five exclusion pairs {type, parameter} in the item's numbering (powers 0..14, side
 * effects 15..25; parameter 255 for any), and rows 10 and 11 hold a soul's rule-outs of spells (Cast when used, Cast when held).
 */
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/state.h"

typedef struct ItemMaker {
    df_u32 item;
    int kind[10], type[10], param[10], soul[10];
    df_u8 pair[12][5][2];
    /* The slot waiting for its parameter, -1 for none. */
    int pending;
} ItemMaker;

/* TEXT.RSC ids the rules answer with (a negative number is a text: 1650 not enough gold, 1651 too many points, 1652 enchanted, 1653 no item, 1657 and 1658 no free slot, 1659 no points, 1660 enchanted already). */
/* The item maker's numbers (item-making-math.md). A side effect is the type ENCHANT_SIDE_FIRST + its kind; the powers are 0..ITEMMAKER_POWERS - 1 and the sides ITEMMAKER_SIDES. An item has ITEM_ENCHANTMENTS slots; each slot
 * has ITEMMAKER_PAIRS exclusion pairs (PAIR_NONE an empty half) and the table has ITEMMAKER_ROWS rows, the ten slots and the soul's two (ITEMMAKER_SOUL_ROW). The parameters kinds: PARAM_SPELLS_USED..STRIKE the three spell lists,
 * PARAM_SOULS the souls, PARAM_LABELS and up the label tables; at most ITEMMAKER_SOULS_MAX souls are listed. Soul rules use codes SOUL_SPELLS_USED and SOUL_SPELLS_HELD for the soul's spell lists. */
#define ENCHANT_SIDE_FIRST 15
#define ITEMMAKER_POWERS 15
#define ITEMMAKER_SIDES 11
#define ITEM_ENCHANTMENTS 10
#define ITEMMAKER_PAIRS 5
#define PAIR_NONE 255
#define ITEMMAKER_ROWS 12
#define ITEMMAKER_SOUL_ROW 10
#define ITEMMAKER_SOULS_MAX 63
#define PARAM_SPELLS_USED 1
#define PARAM_SPELLS_HELD 2
#define PARAM_SPELLS_STRIKE 3
#define PARAM_SOULS 4
#define PARAM_LABELS 100
#define SOUL_SPELLS_USED 128
#define SOUL_SPELLS_HELD 129
/* Enchant points are scaled by the material's factor, shifted right MATERIAL_SCALE_SHIFT; points are the cost / ITEMMAKER_POINTS_DIV; gold is the cost times ITEMMAKER_GOLD_MUL. The cost code COST_SOUL is a soul's. */
#define MATERIAL_SCALE_SHIFT 2
#define ITEMMAKER_POINTS_DIV GSI(ITEMMAKER_POINTS_DIV)
#define ITEMMAKER_GOLD_MUL GSI(ITEMMAKER_GOLD_MUL)
#define COST_SOUL GSI(COST_SOUL)
#define IM_NO_GOLD 1650
#define IM_NO_POINTS 1651
#define IM_DONE 1652
#define IM_NO_ITEM 1653
#define IM_NO_POWER_SLOT 1657
#define IM_NO_SIDE_SLOT 1658
#define IM_CANNOT 1659
#define IM_ENCHANTED 1660

const ItemMaker *itemmaker_state(void);
void itemmaker_reset(void);
/* The player's captured souls as creature ids, at most 63 (the soul traps; set by the game). */
void itemmaker_set_souls(int (*list)(int *creatures, int cap));

/* An item's enchantment points: its template's, scaled by its material when it rolled one (weapons but arrows, plate armour). 0 for an item that cannot be enchanted. */
int itemmaker_capacity(df_u32 item);
/* The row of an item's enchantments, 0 for an item without. */
const ItemEnchant *itemmaker_row(df_u32 item);
/* itemmaker_pick_item: 0 when the item is taken (the slots are cleared if it is another item), else the text id (1659 no points, 1660 enchanted already). */
int itemmaker_pick(df_u32 item);

int itemmaker_free_slots(void);
/* The powers (side 0, 0..14) or side effects (side 1, 0..10) that can be added now: itemmaker_show_list's rules, and a kind with no parameter left is not offered. */
int itemmaker_kinds(int side, int *kinds, int cap);
/* A kind's parameter kind: 0 none, 1..3 spells, 4 souls, 100 and over labels; the count of what it has; and the label of a parameter. */
int itemmaker_param_kind(int side, int kind);
int itemmaker_param_count(int side, int kind);
const char *itemmaker_name(int side, int kind);
/* The name of a parameter as a slot shows it (spell, label, creature). */
const char *itemmaker_param_name(int side, int kind, int param);

/* itemmaker_add_power_cb / itemmaker_add_side_effect_cb: the kind goes into the first free slot (returned) or a negative text id when there is none. A kind with a parameter
 * waits (pending) for itemmaker_choose. */
int itemmaker_begin(int side, int kind);
/* The parameters the pending slot can take (itemmaker_show_param_list: its pairs, the groups of reputation), as list indexes or, for a soul, creature ids. */
int itemmaker_params(int *params, int cap);
/* The parameter chosen: the pairs are written, and a soul's powers are added. 0, or a negative number when a soul's powers do not fit (the soul stays bound with none). */
int itemmaker_choose(int param);
/* Escape on the parameters: the half-made slot is taken out again. */
void itemmaker_cancel(void);
/* itemmaker_remove_slot: a slot taken out; a soul-granted one only goes with its soul. */
void itemmaker_remove(int slot);

/* The cost of a slot kind and type and parameter, in points (as_points) or as gold is taken (the sum of the powers', times 10); the totals. */
int itemmaker_points_used(void);
int itemmaker_gold(void);
/* itemmaker_enchant: the text id of what came of it (1653 no item, 1651 too many points, 1650 not enough gold, 1652 done, 0 nothing chosen). The gold is paid, the item's
 * enchantments kept, the soul bound consumed through consume(creature), and the maker cleared. */
int itemmaker_enchant(void (*consume)(int creature));

/* enchant_item_value: what an item's powers cost, 0 for an item with none. */
int itemmaker_value(df_u32 item);
/* enchant_powers_text: "Powers unknown." or a line for each enchantment. */
int itemmaker_text(df_u32 item, char *out, int cap);

/* Whether an item holds enchantments: one made at the item maker or a guild's magic item. */
int item_enchanted(df_u32 item);
/* The enchantments of any enchanted item as lines (enchant_powers_text), for the item's second box (TEXT.RSC 1016). */
int item_powers_text(df_u32 item, char *out, int cap);
/* inv_refresh_magic_values: the value of each item made at the item maker is its powers' cost, worked again when the inventory opens. */
void itemmaker_refresh_values(void);

/* The k-th enchantment of any enchanted item, a made one or a guild's: its type (15 and over a side effect) and parameter (the spell id for the first three powers, -1 for none). 0 past the last. */
int item_enchantment(df_u32 item, int k, int *type, int *param);

#endif
