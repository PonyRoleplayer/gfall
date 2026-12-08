#ifndef GFALL_SHELF_H
#define GFALL_SHELF_H

#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"

/*
 * What a building's furniture holds, and what a shop's shelves sell. Slice 2 of people and law (docs/game-people.md).
 * Two rules of FALL.EXE, for two things. A cupboard, a chest or a set of shelves that is furniture (shelf_stock) is filled when its building is entered:
 * shop_generate_stock (src/lifted/equip.c 755), interior_stock_shelves (src/lifted/engsupp.c), building_load_interior (maplogic.c); its things are taken, not bought.
 * A shop's shelf of goods (shelf_stock_shop) is stocked when it is first opened, from the shop's own list (shelf_open_stock, shelf_stock_items).
 */

/* A shelf is the interior model 418, or 410 when its variant is a container (furniture_is_container). */
int shelf_model(int model_id, int variant);

/*
 * Stock a piece of furniture into container: of a building of building_type, a shelf variant, the building's quality,
 * and the shelf's model number (kept on each item as its owner, thing_key). One group is picked
 * from the type's list; one item is made of it, then more, the chance of another halving from
 * 100 each time (an item, 50% another, 25% a third ...). Clothing is the player's sex's, a book's
 * rarity comes from the quality, and magic items, artifacts and the soul traps wait for their
 * systems. Returns how many items were made.
 */
int shelf_stock(df_u32 container, int variant, int quality, int building_type, int model_index);
/*
 * A shop's shelf, stocked for sale (shelf_open_stock, click.c 506, into shelf_stock_items, equip.c 360): not by the shelf's variant but from the building type's own list
 * (shop_list: the alchemist's gems and ingredients, the armourer's armour and weapons, the gem store's gems and jewellery ...). Every kind of every group of the list is
 * rolled once: it is on the shelf when its rarity is no more than the shop's quality and the roll passes, the rarer the kind and the lower the group's chance the less
 * often. Books are a count by the quality (shelf_stock_books), clothes the player's sex's, furniture and containers never; shut: the shop is, and its shelf then holds
 * nothing enchanted. Returns how many were made. Until 2026-12-01 a shop's shelf was stocked as a cupboard is (shelf_stock): an armourer sold clothes, torches and ore.
 */
int shelf_stock_shop(df_u32 container, int quality, int building_type, int model_index, int shut);

/*
 * What using a shelf does, by its building's type (shelf_open, click.c 358). FALL.EXE's switch:
 *   - a library (10): the shelf's books are listed by title and the one chosen is opened to read, at no price (shelf_open_books, shelf_book_chosen: book_open);
 *   - a guild hall (11) and a temple (14): the same list, for members only: of the Mages Guild (guild_find_membership_by_kind(1)) in a guild hall, whatever guild the
 *     hall is, and of a temple (guild_find_membership_by_bits(128)) in a temple. Anyone else is told SHELF_TEXT_MEMBERS;
 *   - a bookseller (5): the shelf's books are sold (shelf_open_books ends in the buy screen there);
 *   - the alchemist, the armourer, the bank, type 4, the clothier, the gem store, the general store, the pawn shop and the weaponsmith (0, 2, 3, 4, 6, 8, 9, 12, 13):
 *     the shelf's stock is sold (shelf_open_stock);
 *   - any other building (a furniture store, a tavern, a palace, a house): nothing.
 * Ours sold from every shelf until 2026-12-01: a library's books were for sale and could not be read there.
 */
enum { SHELF_USE_NONE, SHELF_USE_STOCK, SHELF_USE_BOOKS_SOLD, SHELF_USE_BOOKS_READ, SHELF_USE_MEMBERS };
int shelf_use(int building_type);
/* FALL.EXE's line for a shelf of a guild hall or a temple the player is no member of (the strings at 0x17622D and 0x176255, the same words). */
#define SHELF_TEXT_MEMBERS "You need to be a member to access this."
/* The building type FALL.EXE's shelf_open lists with the shops and nothing here names (the town's own, "Town" in the BLDG table). */
#define SHELF_BUILDING_TOWN 4
/*
 * The books of a shelf, for the list or the sale (shelf_open_books): the items of the book group in its container, at most `most` ids into books. A shelf with none
 * (a guild hall's that drew ingredients, a bookseller's that drew maps) is given some first: the quality halved (SHELF_BOOKS_SHIFT), at least one, each of rarity
 * quality / SHELF_BOOK_RARITY_DIV (item_make(7, quality / 6)). model_index is the shelf's, kept on each book as the other stock's. Returns how many books.
 */
#define SHELF_BOOKS_SHIFT 1
#define SHELF_BOOK_RARITY_DIV GSI(SHELF_BOOK_RARITY_DIV)
int shelf_books(df_u32 container, int quality, int model_index, df_u32 *books, int most);

/* A shelf's container and every item still on it, gone: what a new visit does to the last one's stock. */
void shelf_discard(df_u32 container);

#endif
