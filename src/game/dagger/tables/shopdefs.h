#ifndef GFALL_SHOPDEFS_H
#define GFALL_SHOPDEFS_H

#include "engine/core/df.h"

/* Generated tables from FALL.EXE (tools/gfall-data.py); read src/lifted/equip.c shop_generate_stock. */

#define SHOP_TYPES 21
#define SHOP_GROUPS_MOST 12

/*
 * The item groups a shop of building_type stocks a shelf of this variant from, in
 * the original's order, up to its first 0: 3, 12, 12, 5 or 11 entries wide by the
 * variant (0..1, 2..3, 4..10, 11..14, 15 and up). Returns how many; 0 for a type
 * with no list (21 and over, or a row that is empty).
 */
int shop_groups(int variant, int building_type, int *groups);

/*
 * What a shop buys (trade_shop_takes_group, src/lifted/inven_000990F0.c): in the sell screen FALL.EXE lists
 * only the player's things whose item group is in the building type's own stock list (D_00186503[type], set
 * at building_enter, maplogic.c 398; the list a shelf found empty is stocked from, shelf_stock_items,
 * equip.c 360). A list is pairs of an item group and its stock chance, ended by SHOP_LIST_END; a group with
 * a chance of 0 is still bought (a general store's transport and magic items). Building types 0..18 have a
 * pointer; 14..17 (temple, tavern, palace, a house) have none and buy nothing, and 18 (a house) shares the
 * unused type 4's list.
 *
 * The lists, by type: 0 alchemist: gems and the eight ingredient groups; 2 armourer and 13 weaponsmith:
 * armour and weapons; 5 bookseller: books and maps; 6 clothing: both clothing groups; 7 furniture:
 * paintings; 8 gems: gems and jewellery; 9 general: weapons, both clothing groups, books, curios, transport,
 * magic items; 10 library: books; 11 guild hall: magic items, books, the ingredients; 12 pawn: armour,
 * weapons, magic items, books, curios, paintings, gems, jewellery, religious items.
 */
#define SHOP_TAKES_TYPES 19
#define SHOP_LIST_END 255
/* A list's entry is two bytes: the item group, then its stock chance. */
#define SHOP_LIST_ENTRY 2
/* A building type's list: SHOP_LIST_ENTRY bytes an entry (the item group, its stock chance) up to SHOP_LIST_END; 0 for a type past SHOP_TAKES_TYPES. What its shelves are stocked from
 * (shelf_stock_shop) and what it buys. */
const df_u8 *shop_list(int building_type);
/* 1 when a shop of building_type buys things of this item group; 0 for a type with no list. */
int shop_takes_group(int building_type, int group);

#endif
