#ifndef GFALL_MARKET_H
#define GFALL_MARKET_H

#include "engine/core/df.h"
#include "game/dagger/play/people/trade.h"
#include "game/dagger/play/people/steal.h"
#include "game/dagger/play/state.h"

/*
 * A buying, selling or repairing session at a shop: what moves between the shelves, the
 * counter and the player's pack, what it costs, and what paying does. Slice 2 of people and
 * law (docs/game-people.md). The flow is inventory_frame, inventory_close and the trade
 * helpers in the decomp (src/lifted/inven.c 386..500, 1054..1335); the sums are trade.c's.
 * No drawing and no pointer here: the inventory screen drives it.
 *
 * Buying: an item clicked on the shelves goes into the player's pack, marked unpaid (record
 * flag 32), and the basket is every unpaid item they carry. Paying turns them into theirs;
 * leaving the screen puts what is unpaid back. Selling: an item clicked in the pack goes on
 * the counter; paying clears the counter for gold; leaving puts it back in the pack.
 */

enum { MARKET_NONE, MARKET_BUY, MARKET_SELL, MARKET_REPAIR };

/* The text ids (TEXT.RSC) the box shows after Pay: a refusal for want of gold. */
#define TEXT_CANNOT_AFFORD 454

/* Begin a session. shelves is the shop's container (buying) or the empty counter (selling). 0 when one is open or the mode is not one. */
int market_open(int mode, const ShopState *shop, df_u32 shelves);
int market_mode(void);

/*
 * What the shop will buy (inv_list_left_item, src/lifted/inven.c 984..988): while selling, the list of the
 * player's things shows only these, so nothing else can be put on the counter. A shop buys the item groups
 * of its building type's stock list (shop_takes_group: an armourer armour and weapons, a bookseller books and
 * maps, a pawn shop the most, none everything); the Thieves Guild's fence (ShopState.fence) buys enchanted
 * things only, of any group. 1 for every item when no selling session is open.
 */
int market_buys(const ObjectInfo *item);
/*
 * 1 while a thing is still the shop's in a buying session: on its shelves, or in the basket unpaid. Ours: what such a thing is for sale for is not given away by looking (a recipe's
 * ingredients, possessions' Info); FALL.EXE's inv_item_info (inven.c 911..925) shows a recipe whole to anyone who clicks it, bought or not.
 */
int market_for_sale(const ObjectInfo *item);
/* Buying: move a shelf item into the pack, unpaid. Selling: put a pack item on the counter. 0 when refused (the carry limit, wrong place, a thing the shop does not buy). */
int market_take(df_u32 item);
/* The way back: an unpaid item to the shelves, a counter item to the pack. */
int market_return(df_u32 item);

/* What the basket or the counter comes to. */
Quote market_quote(void);
/* Pay: the offer box's text id, or 0 when there is nothing to pay for. The price stays the same: the box is only a word about it. */
int market_offer(void);
/* The player's answer. Yes: gold changes hands, what was bought is theirs, what was sold is gone, Mercantile is used once, and the price is returned (0 for a refusal; TEXT_CANNOT_AFFORD sets the reason). No: nothing changes. */
int market_confirm(int yes);
/* Why the last answer was refused, a TEXT.RSC id; 0 for none. */
int market_refusal(void);
/* The trade screen's Steal button (trade_steal_button): -1 when there is no basket to take. 0 when seen (the caller leaves: the goods go back on the shelves by market_close); 1 when it worked, the basket theirs unpaid. out gets the original's line. */
int market_steal(StealState *out);
/* trade_clear_button: everything unpaid back on the shelves, everything on the counter back in the pack. */
void market_clear(void);
/* Leave: unpaid items back on the shelves, the counter's back in the pack. */
void market_close(void);

/*
 * Kept (docs/gfall-place-state.md, 4): what the player sells to a shop is not destroyed but put in the shop's own container (SHOP_SOLD_THING under the building's key), and shows on the next shelf opened, so a
 * wrong sale can be bought back; a shelf that something was bought from is flagged BOX_MODIFIED and kept as it is (apps/gfall/people). Both stay until the sweep takes them (place_sweep), three to six days.
 */
#define BOX_MODIFIED 4
#define SHOP_SOLD_THING 0x40000000u

#endif
