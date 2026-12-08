#ifndef GFALL_INVENTORY_H
#define GFALL_INVENTORY_H

/* Original item records, containers and 27 equipment slots. Item IDs remain
 * stable when moved; a spellbook carries its spell children. See docs/game.md. */
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/state.h"

/*
 * Carrying (object_weight_add, carry_capacity, inv_equip_sound, loot_generate). Gold weighs 1 in GOLD_PER_WEIGHT of its value and is held to GOLD_MAX; a stack of arrows to STACK_MAX; a shield adds
 * (its index - SHIELD_INDEX_BASE) * SHIELD_ARMOR_PER_SIZE of armour, a body's rating is held to ARMOR_RATING_CAP and shown in ARMOR_RATING_DIV ths. Ours: weights are kept in quarters
 * (WEIGHT_UNITS_PER_KG). The sounds of putting an item on: metal armour SOUND_EQUIP_METAL, the other armour SOUND_EQUIP_ARMOR + its type, clothing SOUND_EQUIP_CLOTHES, the rest
 * SOUND_EQUIP_OTHER; picking up gold SOUND_GOLD. Loot is rolled for the categories LOOT_FIRST_CATEGORY .. LOOT_CATEGORIES - 1, those up to LOOT_LEVEL_LAST scaled by level, each succeeding
 * again at half the chance; category LOOT_CLOTHING is clothing; ours: LOOT_FILL_TRIES for a pile that is not empty.
 */
#define GOLD_PER_WEIGHT GSI(GOLD_PER_WEIGHT)
#define GOLD_MAX 100000000
#define STACK_MAX 199
/* The original's record flag 32, held on a shop item until the basket is paid. */
#define ITEM_UNPAID 32
/* The original's record flag 0x200, set on an item once the player has used it: what a quest's op 57 waits for (quest-machine.md 3.x). */
#define ITEM_USED 512
#define SHIELD_INDEX_BASE 6
#define SHIELD_ARMOR_PER_SIZE 5
#define ARMOR_RATING_CAP 200
#define ARMOR_RATING_DIV 5
#define WEIGHT_UNITS_PER_KG 4
#define SOUND_EQUIP_METAL 233
#define SOUND_EQUIP_ARMOR 231
#define SOUND_EQUIP_CLOTHES 234
#define SOUND_EQUIP_OTHER 236
#define SOUND_GOLD 204
#define LOOT_FIRST_CATEGORY 2
#define LOOT_CATEGORIES 15
#define LOOT_LEVEL_LAST 5
#define LOOT_CLOTHING 255
#define LOOT_FILL_TRIES 32
/* A class forbids armour by bit: a shield (index from ARMOR_SHIELD_FIRST) at FORBID_SHIELD_SHIFT + its index, a body piece at FORBID_ARMOR_TYPE_SHIFT + its type. A cuirass-style piece sounds metal when put on: the gauntlets (index 1) and from the helm up, but not the boots (equip sound). */
#define FORBID_SHIELD_SHIFT 2
#define FORBID_ARMOR_TYPE_SHIFT 6

/* The quality of the building the player stands in for the material roll of what is made there (-1 out of doors). */
void items_set_building(int quality);
/* On while an enchanted item is being made, so its material roll is raised (MATERIAL_ENCHANTED_ADD). */
void items_set_enchanted(int on);
df_u32 item_create(df_u32 parent, int group, int index, int material);
void item_name(const ObjectInfo *item, char *out, int capacity);
int item_tab(const ObjectInfo *item);
int item_equipped(df_u32 id);
int item_two_handed(const ObjectInfo *item);
int inventory_equip(df_u32 id);
void inventory_unequip(df_u32 id);
int inventory_transfer(df_u32 id, df_u32 parent);
/*
 * Ours (docs/game.md, Taking part of a stack): FALL.EXE always moves a stack whole (inv_merge_arrows); its only number box is the gold's. item_stacks says an item is a stack that can be
 * cut, a paid-for stack of arrows, the one item that carries a count. inventory_transfer_part moves count of it to parent: a new item of the same kind with that count, the rest left where it
 * was, so weight and value (per unit) stay right on both sides. Into the pack the part joins the carried stack as a whole move does; into a container it joins a stack of its kind there when
 * the two fit under STACK_MAX. A count of the whole stack or more is a whole move. 1 when something moved (inventory_error says why not, or why only part did).
 */
int item_stacks(const ObjectInfo *item);
int inventory_transfer_part(df_u32 id, df_u32 parent, int count);
/* Give ownership of an unpaid shop item and combine any purchased arrows with carried arrows. */
void inventory_claim(df_u32 id);
int inventory_weight(df_u32 parent);
/* The player's pack weight (inventory_weight of the pack), kept between changes to the objects and the gold (object_serial): what a frame asks. */
int inventory_pack_weight(void);
int inventory_capacity(void);
void weight_text(int quarters, char *out, int capacity);
int inventory_armor(int part);
int inventory_rows(df_u32 parent, int tab, df_u32 *ids, int capacity);
/* The pack list excludes worn items; ownership queries above include them. */
/* Returns the total count and fills up to capacity IDs starting at first. */
int inventory_list_range(df_u32 parent, int tab, int first, df_u32 *ids, int capacity);
/* The same list with a test of the caller's: only the items shown() answers 1 for are listed and counted (a sale lists what the shop buys); 0 lists all. */
int inventory_list_where(df_u32 parent, int tab, int first, df_u32 *ids, int capacity, int (*shown)(const ObjectInfo *item));
int inventory_list(df_u32 parent, int tab, df_u32 *ids, int capacity);
void inventory_start_spells(df_u32 book);
df_u32 inventory_book(void);
const char *inventory_error(void);
/* A world container is keyed once, then retains its children even when empty.
 * table is the original 0..20 loot table; -1 makes an empty dropped pile. */
df_u32 loot_container_find(df_u32 place, df_u32 thing);
/* A shut shop's shelf opened as a plain container shows no enchanted item (shelf_open_stock, click.c 414): the lists leave the enchanted things of this container out, so they
 * are neither seen nor taken; 0 shows everything again. */
void inventory_hide_enchanted(df_u32 container);
df_u32 loot_container(df_u32 place, df_u32 thing, float x, float y, float z, int table);
/* Told each time loot_container makes a container afresh, after its table's loot if it has one (a corpse of a kind with no loot has none, and is told too): the game adds what a slain creature
 * carries of its own (the hunter's share, combat/foegear.h), and leaves every other container (a pile, a shop's ledger) alone. */
void loot_set_made(void (*made)(df_u32 place, df_u32 thing, df_u32 container));
int inventory_valid(const GameState *state, const ObjectStore *objects);
#endif
