#include <stdio.h>
#include <string.h>
#include "check_market.h"
#include "../apps/gfall/seam.h"
#include "engine/core/mem.h"
#include "check_util.h"
#include "game/dagger/play/people/market.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/people/shelf.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/tables/holidaydefs.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/play/magic/magicitem.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/magic/potion.h"
#include "game/dagger/tables/shopdefs.h"
#include "game/dagger/formats/cif.h"
#include "game/dagger/play/ui/canvas.h"
#include "game/dagger/play/ui/screen.h"

static ShopState neutral(void)
{
    ShopState s = {0};

    s.region_adjust = 1000;
    s.quality = 10;
    s.type = 2;
    s.holiday = 0;
    s.half = 0;
    s.scale = 256;
    return s;
}

static int unpaid_count(void);

static void check_market_transport(void)
{
    ShopState shop = neutral();
    df_u32 pack = game_state()->inventory_id;
    df_u32 shelf, horse, cart, ballast, goods;
    int gold = character_state()->gold;
    int full, price;

    character_state()->gold = 5000;
    shop.type = BUILDING_GENERAL;
    shelf = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    horse = item_create(shelf, ITEM_GROUP_TRANSPORT, 1, 0);
    cart = item_create(shelf, ITEM_GROUP_TRANSPORT, 0, 0);
    goods = item_create(shelf, ITEM_GROUP_WEAPON, 0, 0);
    full = inventory_capacity() * WEIGHT_UNITS_PER_KG;
    ballast = item_create(pack, ITEM_GROUP_WEAPON, 0, 0);
    check_expect(horse && cart && goods && ballast, "market: could not stock the transport fixture");
    if (horse && cart && goods && ballast) {
        object_edit(ballast)->weight += full - inventory_weight(pack);
        check_expect(inventory_weight(pack) == full && market_open(MARKET_BUY, &shop, shelf), "market: transport fixture did not open with a full pack");
        check_expect(inventory_weight(shelf) == object_at(goods)->weight, "market: transport counted toward shelf weight");
        check_expect(market_take(horse) && market_take(cart) && unpaid_count() == 2 && inventory_weight(pack) == full,
                     "market: horse or cart could not be selected with a full pack");
        check_expect(!market_take(goods) && object_at(goods)->parent == shelf, "market: ordinary goods bypassed the carry limit");
        price = market_quote().price;
        check_expect(price > 0 && market_offer() && market_confirm(1) == price && character_state()->gold == 5000 - price &&
                     !unpaid_count() && object_at(horse)->parent == pack && object_at(cart)->parent == pack &&
                     inventory_weight(pack) == full - (5000 / GOLD_PER_WEIGHT - (5000 - price) / GOLD_PER_WEIGHT),
                     "market: paid transport did not stay owned and weightless");
        market_close();
    }
    object_delete(horse); object_delete(cart); object_delete(ballast); object_delete(shelf);
    character_state()->gold = gold;
}

static void check_market_arrows(void)
{
    ShopState shop = neutral();
    df_u32 pack = game_state()->inventory_id;
    df_u32 shelf = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    df_u32 owned = item_create(pack, ARROW_GROUP, ARROW_INDEX, 0);
    df_u32 stock = item_create(shelf, ARROW_GROUP, ARROW_INDEX, 0);
    int gold = character_state()->gold;
    int price, before;

    check_expect(owned && stock, "market: could not create the arrow stacks");
    if (owned && stock) {
        character_state()->gold = 500;
        object_edit(owned)->count = 10;
        object_edit(stock)->count = 12;
        check_expect(market_open(MARKET_BUY, &shop, shelf) && market_take(stock) && object_at(stock) &&
                     object_at(stock)->parent == pack && (object_at(stock)->flags & ITEM_UNPAID) && object_at(owned)->count == 10 &&
                     market_quote().total == trade_base_price(&shop, object_at(stock)->value * 12),
                     "market: selecting arrows did not preserve owned and unpaid stacks");
        market_close();
        check_expect(object_at(stock) && object_at(stock)->parent == shelf && object_at(stock)->count == 12,
                     "market: leaving the shop did not return the unpaid arrows intact");
        before = character_state()->gold;
        check_expect(market_open(MARKET_BUY, &shop, shelf) && market_take(stock), "market: could not reselect the arrow stack");
        price = market_quote().price;
        check_expect(price > 0 && market_offer() && market_confirm(1) == price && character_state()->gold == before - price &&
                     !object_at(stock) && object_at(owned)->count == 22 && !unpaid_count(),
                     "market: paying did not add the arrows to the owned stack");
        market_close();
    }
    object_delete(owned); object_delete(stock); object_delete(shelf);
    character_state()->gold = gold;
}

static int unpaid_count(void)
{
    int i, n;

    n = 0;
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *o;

        o = object_row(i);
        n += o->id && o->type == RECORD_ITEM && o->parent == game_state()->inventory_id && (o->flags & ITEM_UNPAID);
    }
    return n;
}

/*
 * What a shop buys (trade_shop_takes_group, inv_list_left_item): the item groups of its building type's stock
 * list and no others; the pack's list while selling shows only those; the Thieves' fence buys enchanted things
 * of any group. Reported from the VM on 2026-11-29: every shop bought everything.
 */
static void check_market_buys(void)
{
    ShopState shop = neutral();
    df_u32 pack = game_state()->inventory_id, counter, sword, plate, book, gem, shirt, herb, charm, ids[8];
    int before, group, n;

    /* The lists themselves, a group each way for every kind of shop a town has. */
    check_expect(shop_takes_group(BUILDING_ARMORER, ITEM_GROUP_ARMOR) && shop_takes_group(BUILDING_ARMORER, ITEM_GROUP_WEAPON) && !shop_takes_group(BUILDING_ARMORER, ITEM_GROUP_BOOK) &&
                 !shop_takes_group(BUILDING_ARMORER, ITEM_GROUP_GEM), "buys: an armourer does not buy armour and weapons alone");
    check_expect(shop_takes_group(BUILDING_WEAPONS, ITEM_GROUP_WEAPON) && shop_takes_group(BUILDING_WEAPONS, ITEM_GROUP_ARMOR) && !shop_takes_group(BUILDING_WEAPONS, ITEM_GROUP_MENS_CLOTHING),
                 "buys: a weaponsmith does not buy weapons and armour alone");
    check_expect(shop_takes_group(BUILDING_BOOKSELLER, ITEM_GROUP_BOOK) && shop_takes_group(BUILDING_BOOKSELLER, ITEM_GROUP_MAP) && !shop_takes_group(BUILDING_BOOKSELLER, ITEM_GROUP_WEAPON),
                 "buys: a bookseller does not buy books and maps alone");
    check_expect(shop_takes_group(BUILDING_CLOTHING, ITEM_GROUP_MENS_CLOTHING) && shop_takes_group(BUILDING_CLOTHING, ITEM_GROUP_WOMENS_CLOTHING) && !shop_takes_group(BUILDING_CLOTHING, ITEM_GROUP_ARMOR),
                 "buys: a clothing store does not buy clothes alone");
    check_expect(shop_takes_group(BUILDING_GEMS, ITEM_GROUP_GEM) && shop_takes_group(BUILDING_GEMS, ITEM_GROUP_JEWELRY) && !shop_takes_group(BUILDING_GEMS, ITEM_GROUP_WEAPON),
                 "buys: a gem store does not buy gems and jewellery alone");
    check_expect(shop_takes_group(BUILDING_FURNITURE, ITEM_GROUP_PAINTING) && !shop_takes_group(BUILDING_FURNITURE, ITEM_GROUP_FURNITURE), "buys: a furniture store does not buy paintings alone");
    check_expect(shop_takes_group(BUILDING_LIBRARY, ITEM_GROUP_BOOK) && !shop_takes_group(BUILDING_LIBRARY, ITEM_GROUP_MAP), "buys: a library does not buy books alone");
    /* An alchemist: gems and every ingredient group, nothing made of them. */
    for (group = ITEM_GROUP_INGREDIENT_FIRST, n = 0; group <= ITEM_GROUP_INGREDIENT_LAST; group++) { n += shop_takes_group(BUILDING_ALCHEMIST, group); }
    check_expect(n == ITEM_GROUP_INGREDIENT_LAST-ITEM_GROUP_INGREDIENT_FIRST+1 && shop_takes_group(BUILDING_ALCHEMIST, ITEM_GROUP_GEM) && !shop_takes_group(BUILDING_ALCHEMIST, ITEM_GROUP_WEAPON) &&
                 !shop_takes_group(BUILDING_ALCHEMIST, ITEM_GROUP_DRUGS), "buys: an alchemist does not buy gems and the eight ingredient groups alone");
    /* A general store: a group of chance 0 in its list (transport, magic items) is still bought; armour and gems are not in it. */
    check_expect(shop_takes_group(BUILDING_GENERAL, ITEM_GROUP_TRANSPORT) && shop_takes_group(BUILDING_GENERAL, ITEM_GROUP_MAGIC_ITEM) && shop_takes_group(BUILDING_GENERAL, ITEM_GROUP_CURIO) &&
                 shop_takes_group(BUILDING_GENERAL, ITEM_GROUP_WEAPON) && !shop_takes_group(BUILDING_GENERAL, ITEM_GROUP_ARMOR) && !shop_takes_group(BUILDING_GENERAL, ITEM_GROUP_GEM),
                 "buys: a general store's list is not the original's");
    /* A pawn shop buys the most, and still no clothes, ingredients, maps or drugs. */
    check_expect(shop_takes_group(BUILDING_PAWN, ITEM_GROUP_ARMOR) && shop_takes_group(BUILDING_PAWN, ITEM_GROUP_WEAPON) && shop_takes_group(BUILDING_PAWN, ITEM_GROUP_MAGIC_ITEM) &&
                 shop_takes_group(BUILDING_PAWN, ITEM_GROUP_BOOK) && shop_takes_group(BUILDING_PAWN, ITEM_GROUP_CURIO) && shop_takes_group(BUILDING_PAWN, ITEM_GROUP_PAINTING) &&
                 shop_takes_group(BUILDING_PAWN, ITEM_GROUP_GEM) && shop_takes_group(BUILDING_PAWN, ITEM_GROUP_JEWELRY) && shop_takes_group(BUILDING_PAWN, ITEM_GROUP_RELIGIOUS),
                 "buys: a pawn shop does not buy its nine groups");
    check_expect(!shop_takes_group(BUILDING_PAWN, ITEM_GROUP_MENS_CLOTHING) && !shop_takes_group(BUILDING_PAWN, ITEM_GROUP_WOMENS_CLOTHING) && !shop_takes_group(BUILDING_PAWN, ITEM_GROUP_INGREDIENT_FIRST) &&
                 !shop_takes_group(BUILDING_PAWN, ITEM_GROUP_MAP) && !shop_takes_group(BUILDING_PAWN, ITEM_GROUP_DRUGS), "buys: a pawn shop buys everything");
    /* No list: a temple, a tavern, a palace, a type past the table, a negative one. */
    check_expect(!shop_takes_group(BUILDING_TEMPLE, ITEM_GROUP_WEAPON) && !shop_takes_group(BUILDING_TAVERN, ITEM_GROUP_WEAPON) && !shop_takes_group(BUILDING_PALACE, ITEM_GROUP_GEM) &&
                 !shop_takes_group(SHOP_TAKES_TYPES, ITEM_GROUP_WEAPON) && !shop_takes_group(-1, ITEM_GROUP_WEAPON), "buys: a building with no list buys something");

    /* The session: at an armourer the pack's list shows the sword and the plate only, and nothing else goes on the counter. */
    sword = item_create(pack, ITEM_GROUP_WEAPON, 0, 0);
    plate = item_create(pack, ITEM_GROUP_ARMOR, 0, 0);
    book = item_create(pack, ITEM_GROUP_BOOK, 0, -1);
    gem = item_create(pack, ITEM_GROUP_GEM, 0, -1);
    shirt = item_create(pack, ITEM_GROUP_MENS_CLOTHING, 3, -1);
    herb = item_create(pack, ITEM_GROUP_INGREDIENT_FIRST, 0, -1);
    charm = magic_item_create(pack, 0);
    counter = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    check_expect(sword && plate && book && gem && shirt && herb && charm && counter && item_enchanted(charm), "buys: could not make the things to sell");
    if (!(sword && plate && book && gem && shirt && herb && charm && counter)) { return; }
    before = inventory_list_where(pack, -1, 0, ids, 0, market_buys);
    check_expect(before == inventory_list_range(pack, -1, 0, ids, 0) && market_buys(object_at(book)), "buys: the pack's list is cut outside a sale");
    shop.type = BUILDING_ARMORER;
    check_expect(market_open(MARKET_SELL, &shop, counter), "buys: the armourer's sale did not open");
    check_expect(market_buys(object_at(sword)) && market_buys(object_at(plate)) && !market_buys(object_at(book)) && !market_buys(object_at(gem)) && !market_buys(object_at(shirt)) &&
                 !market_buys(object_at(herb)), "buys: an armourer's sale lists more than armour and weapons");
    check_expect(!market_take(book) && !market_take(gem) && !market_take(shirt) && !market_take(herb) && object_at(book)->parent == pack && object_at(herb)->parent == pack &&
                 market_quote().total == 0, "buys: a thing the armourer does not buy went on the counter");
    check_expect(market_take(sword) && object_at(sword)->parent == counter && market_quote().total > 0, "buys: the armourer refused a sword");
    market_close();
    check_expect(object_at(sword) && object_at(sword)->parent == pack, "buys: the sword did not come back from the counter");
    /* A bookseller: the book alone. A pawn shop: sword, plate, book and gem, not the shirt or the herb. */
    shop.type = BUILDING_BOOKSELLER;
    check_expect(market_open(MARKET_SELL, &shop, counter) && market_buys(object_at(book)) && !market_buys(object_at(sword)) && !market_take(sword) && market_take(book), "buys: a bookseller does not buy the book alone");
    market_close();
    shop.type = BUILDING_PAWN;
    check_expect(market_open(MARKET_SELL, &shop, counter) && market_buys(object_at(sword)) && market_buys(object_at(plate)) && market_buys(object_at(book)) && market_buys(object_at(gem)) &&
                 !market_buys(object_at(shirt)) && !market_buys(object_at(herb)), "buys: a pawn shop's sale is not sword, plate, book and gem");
    market_close();
    /* Repair and buying are not cut by the list: the armourer's repair takes the book's place in the pack list as before. */
    shop.type = BUILDING_ARMORER;
    check_expect(market_open(MARKET_REPAIR, &shop, counter) && market_buys(object_at(book)), "buys: a repair's list is cut by what the shop buys");
    market_close();
    /* The fence: enchanted things only, of any group, whatever the hall's type. */
    shop.type = BUILDING_GUILD_HALL; shop.fence = 1;
    check_expect(market_open(MARKET_SELL, &shop, counter) && market_buys(object_at(charm)) && !market_buys(object_at(sword)) && !market_buys(object_at(book)) && !market_take(sword) &&
                 market_take(charm) && object_at(charm)->parent == counter, "buys: the fence does not buy enchanted things alone");
    market_close();
    object_purge(sword); object_purge(plate); object_purge(book); object_purge(gem); object_purge(shirt); object_purge(herb); object_purge(charm); object_purge(counter);
}

/*
 * Repair (market.h): a thing paid for stays on the shop's pile, in repair, until its due minute; it is not given back before; once due it comes back whole. Reported from the VM on
 * 2026-11-29: a useless bow was paid for at the Fighters Guild and handed straight back as it was. REPAIR_TEST_PLACE is a building's key for the test's shop.
 */
#define REPAIR_TEST_PLACE 0xC0000999u
static void check_market_repair(void)
{
    ShopState shop = neutral();
    GameState *state = (GameState *)game_state();
    df_u32 pack = state->inventory_id, pile, bow, whole, spare, other, minutes = state->minutes, due;
    int gold = character_state()->gold, price, damage, worn, full_a, full_b;

    character_state()->gold = 5000;
    shop.type = BUILDING_GUILD_HALL; shop.rank = 0; shop.place = REPAIR_TEST_PLACE;
    pile = loot_container(shop.place, SHOP_REPAIR_THING, 0.0f, 0.0f, 0.0f, -1);
    bow = item_create(pack, ITEM_GROUP_WEAPON, 0, 0);
    whole = item_create(pack, ITEM_GROUP_WEAPON, 1, 0);
    spare = item_create(pack, ITEM_GROUP_WEAPON, 2, 0);
    other = item_create(pack, ITEM_GROUP_ARMOR, 0, 0);
    check_expect(pile && bow && whole && spare && other && object_at(bow)->max_condition > 0, "repair: could not make the pile and the things to mend");
    if (!(pile && bow && whole && spare && other)) { character_state()->gold = gold; return; }
    object_edit(bow)->condition = 0;
    damage = object_at(bow)->max_condition;
    object_edit(spare)->condition = object_at(spare)->max_condition/2; worn = object_at(spare)->condition;

    check_expect(market_open(MARKET_REPAIR, &shop, pile), "repair: the guild's repair did not open");
    /* A thing with nothing to mend is refused with the original's line; a useless one goes on the pile, not yet in repair. */
    check_expect(!market_take(whole) && market_refusal() == TEXT_REPAIR_NOT_DAMAGED && object_at(whole)->parent == pack, "repair: a thing in full condition was taken for repair");
    check_expect(market_take(bow) && object_at(bow)->parent == pile && !market_in_repair(object_at(bow)), "repair: the useless thing did not go on the pile");
    price = market_quote().price;
    check_expect(price > 0 && market_offer() && market_confirm(1) == price && character_state()->gold == 5000-price, "repair: the repair was not paid for");
    /* Paid: in repair until a day and the guild's share of the damage from now, on the pile, not to be had back, and not charged again. */
    due = minutes+(df_u32)(damage/(shop.rank+1)*REPAIR_DAY/REPAIR_GUILD_DIVISOR+REPAIR_DAY);
    check_expect(market_in_repair(object_at(bow)) && object_at(bow)->thing_key == due && object_at(bow)->parent == pile && object_at(bow)->condition == 0, "repair: the thing paid for is not in repair until its due minute");
    check_expect(market_repair_days(object_at(bow)) == 1 && !market_return(bow) && object_at(bow)->parent == pile, "repair: a thing in repair was given back before its due, or does not say a day");
    check_expect(market_quote().total == 0, "repair: a thing already in repair is charged again");
    /* A thing put on the pile and not paid for goes back when the screen is left; the one in repair stays with the shop. */
    check_expect(market_take(spare) && object_at(spare)->parent == pile, "repair: a second thing did not go on the pile");
    market_close();
    check_expect(object_at(spare)->parent == pack && object_at(spare)->condition == worn && object_at(bow)->parent == pile && market_in_repair(object_at(bow)), "repair: leaving did not give back the unpaid thing alone");
    check_expect(market_repairs_waiting(pile), "repair: the pile with a thing in repair does not count as waiting (the sweep would take it)");
    /* At its due minute, back at the shop: done, taken back whole. */
    state->minutes = due;
    check_expect(market_open(MARKET_REPAIR, &shop, pile) && market_repair_days(object_at(bow)) == 0 && market_return(bow), "repair: the thing was not given back at its due");
    check_expect(object_at(bow)->parent == pack && object_at(bow)->condition == object_at(bow)->max_condition && !market_in_repair(object_at(bow)), "repair: the thing did not come back whole");
    market_close();
    /* A shop that is no guild's hall, two things at once: each alone a day and its damage's share; together the longer whole and the other less the saving, every thing's time scaled alike. */
    shop.type = BUILDING_ARMORER;
    object_edit(bow)->condition = 0; object_edit(other)->condition = object_at(other)->max_condition/2;
    full_a = object_at(bow)->max_condition*REPAIR_DAY/REPAIR_SHOP_DIVISOR+REPAIR_DAY;
    full_b = (object_at(other)->max_condition-object_at(other)->condition)*REPAIR_DAY/REPAIR_SHOP_DIVISOR+REPAIR_DAY;
    check_expect(market_open(MARKET_REPAIR, &shop, pile) && market_take(bow) && market_take(other) && market_offer() && market_confirm(1) > 0, "repair: the armourer did not take two things");
    {
        int longest = full_a > full_b ? full_a : full_b, total = full_a+full_b-REPAIR_SHOP_SAVED;

        check_expect(object_at(bow)->thing_key == state->minutes+(df_u32)((double)full_a*(double)total/(double)longest) &&
                     object_at(other)->thing_key == state->minutes+(df_u32)((double)full_b*(double)total/(double)longest), "repair: two things at a shop are not due by the pile's shared time");
    }
    market_close();
    /* Long after its due a thing is lost: the pile no longer waits, and the sweep may take it. */
    state->minutes = (object_at(bow)->thing_key > object_at(other)->thing_key ? object_at(bow)->thing_key : object_at(other)->thing_key)+REPAIR_LOST_MINUTES;
    check_expect(!market_repairs_waiting(pile), "repair: a pile waits for things lost long ago");
    state->minutes = minutes;
    object_purge(pile); object_purge(whole); object_purge(spare);
    character_state()->gold = gold;
}

void check_market(void)
{
    ShopState shop;
    df_u32 shelf, a, b, c;
    Quote q;
    int gold, text, paid, merc_uses, bought;

    /* holiday_today: a year is 360 days; day 1 is a holiday for every region, the last five days hold none. */
    check_expect(holiday_today(0, 3) == 1, "holiday: day 1 of the year is the first holiday");
    check_expect(holiday_today(1440u * 355u, 0) == 0 && holiday_today(1440u * 358u, 0) == 0, "holiday: the last five days have none");
    check_expect(holiday_today(518400u, 3) == 1, "holiday: the year does not wrap at 518400 minutes");

    shop = neutral();
    character_state()->gold = 5000;
    shelf = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    a = item_create(shelf, 6, 0, -1);
    b = item_create(shelf, 6, 1, -1);
    c = item_create(shelf, 6, 2, -1);
    check_expect(shelf && a && b && c, "market: no room for a shelf and three things");
    if (!(shelf && a && b && c)) {
        return;
    }
    merc_uses = (int)game_state()->skill_uses[14];

    /* Buying: one thing in the basket is unpaid; the quote is the chain on its value. */
    check_expect(market_open(MARKET_BUY, &shop, shelf) && !market_open(MARKET_SELL, &shop, shelf), "market: a second session opened");
    check_expect(market_quote().total == 0 && market_offer() == 0, "market: an empty basket had a price");
    check_expect(market_take(a) && unpaid_count() == 1 && object_at(a)->parent == game_state()->inventory_id, "market: a shelf item did not go to the pack unpaid");
    q = market_quote();
    check_expect(q.total == trade_base_price(&shop, object_at(a)->value) && q.price > 0, "market: the basket's total is not the base price of its value");
    gold = character_state()->gold;
    text = market_offer();
    check_expect(text >= 260 && text <= 262, "market: the offer text is not 260..262");
    paid = market_confirm(1);
    check_expect(paid == q.price && character_state()->gold == gold - q.price && unpaid_count() == 0 && object_at(a)->parent == game_state()->inventory_id,
                 "market: paying did not take the price and keep the item");
    bought = paid;
    check_expect((object_at(shelf)->flags & BOX_MODIFIED) != 0, "market: a shelf something was bought from was not flagged to be kept");
    check_expect((int)game_state()->skill_uses[14] == merc_uses + 1, "market: a yes was not one use of Mercantile");

    /* A no leaves everything; a basket put back is off the books; an unaffordable one is refused with 454. */
    market_take(b);
    market_offer();
    check_expect(market_confirm(0) == 0 && unpaid_count() == 1, "market: a no changed something");
    check_expect(market_return(b) && unpaid_count() == 0 && object_at(b)->parent == shelf, "market: an unpaid item did not go back to the shelf");
    market_take(c);
    character_state()->gold = 0;
    market_offer();
    check_expect(market_confirm(1) == 0 && market_refusal() == TEXT_CANNOT_AFFORD && character_state()->gold == 0 && unpaid_count() == 1,
                 "market: a purchase with no gold was not refused with 454");
    /* Leaving puts what is unpaid back. */
    market_close();
    check_expect(unpaid_count() == 0 && object_at(c)->parent == shelf && market_mode() == MARKET_NONE, "market: leaving did not return the unpaid");

    /* Selling: a pack item to the counter, paid at the seller's side, gone; no scale; gold goes up. */
    character_state()->gold = 100;
    {
        df_u32 counter;

        counter = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
        /* The fixture's goods are clothes: a clothing store buys them (an armourer would not, check_market_buys). */
        shop.type = BUILDING_CLOTHING;
        check_expect(market_open(MARKET_SELL, &shop, counter), "market: selling did not open");
        check_expect(market_take(a) && object_at(a)->parent == counter, "market: a pack item did not go on the counter");
        q = market_quote();
        check_expect(q.total == trade_base_price(&shop, object_at(a)->value), "market: the counter's total is not the base price");
        text = market_offer();
        check_expect(text >= 263 && text <= 265, "market: the selling offer text is not 263..265");
        paid = market_confirm(1);
        check_expect(paid == q.price && character_state()->gold == 100 + q.price && !object_at(a), "market: selling did not pay and take the item");
        /* Put a thing on the counter and leave: it comes back to the pack. */
        market_take(item_create(game_state()->inventory_id, 6, 3, -1));
        market_close();
        check_expect(market_mode() == MARKET_NONE, "market: it did not close");
        /* A shop with a building's key keeps what it was sold, to be bought back (market.h, Kept). */
        {
            df_u32 sold, ledger, counter2;

            shop.place = 0xC0000777u;
            /* A weapon, sold to the armourer the fixture began as. */
            shop.type = BUILDING_ARMORER;
            sold = item_create(game_state()->inventory_id, 3, 0, 1);
            counter2 = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
            check_expect(sold && counter2 && market_open(MARKET_SELL, &shop, counter2) && market_take(sold) && market_offer() >= 263 && market_confirm(1) > 0, "market: a sale to a keyed shop did not go through");
            ledger = loot_container_find(shop.place, SHOP_SOLD_THING);
            check_expect(ledger && object_at(sold) && object_at(sold)->parent == ledger, "market: what was sold was not kept by the shop");
            market_close();
            shop.place = 0;
        }
        printf("market: bought for %d, sold for %d, refused 454, returned the unpaid\n", bought, q.price);
    }
    check_market_transport();
    check_market_arrows();
    check_market_buys();
    check_market_repair();
}

/* The composed 320 x 200 screen, to look at (build/gfall-<name>.ppm). */
/* Where the offer box's words lie on classic's screen (possessions.c, the PROMPT_OFFER box: lines from y 44, ten apart, centred on x 160). */
#define OFFER_WORDS_X0 70
#define OFFER_WORDS_X1 250
#define OFFER_WORDS_Y0 40
#define OFFER_WORDS_Y1 100

static void shot(const char *name)
{
    const df_u8 *pixels, *palette;
    char path[96];
    FILE *file;
    int i;

    seam_present();
    pixels = seam_screen(&palette);
    snprintf(path, sizeof(path), "build/gfall-%s.ppm", name);
    file = fopen(path, "wb");
    if (!file || !pixels || !palette) {
        if (file) {
            fclose(file);
        }
        return;
    }
    fprintf(file, "P6\n320 200\n255\n");
    for (i = 0; i < 64000; i++) {
        fwrite(palette + pixels[i] * 3, 1, 3, file);
    }
    fclose(file);
}

static void click(int cx, int cy)
{
    PlayIn in;

    mem_zero(&in, sizeof(in));
    in.cx = cx;
    in.cy = cy;
    in.on_picture = 1;
    in.mouse_pressed = 1;
    possessions_frame(&in);
    /* One idle frame after it, as the game runs: it refreshes the cost panel. */
    mem_zero(&in, sizeof(in));
    in.cx = cx;
    in.cy = cy;
    in.on_picture = 1;
    possessions_frame(&in);
}

/* At most this share of the wagon's picture may lie under the coin marks drawn over it: one part in WAGON_COVERED_MOST_DIV. */
#define WAGON_COVERED_MOST_DIV 4
static void check_cart_icon(const ShopState *shop)
{
    static CifSet inventory_art;
    df_u8 pack_cell[4*50*37], shelf_cell[50*37];
    df_u32 shelf = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    df_u32 cart = item_create(shelf, ITEM_GROUP_TRANSPORT, 0, 0);
    df_u32 owned = item_create(game_state()->inventory_id, ITEM_GROUP_TRANSPORT, 0, 0);
    const CifFrame *wagon;
    const df_u8 *pixels;
    int i, w, h, x, y, same_pack = 1, different_shelf = 0, opaque = 0, wrong = 0;

    if (!cart || !owned || !cif_open("INVE16I0.CIF", &inventory_art) || !possessions_open(VIEW_INVENTORY,shelf)) {
        check_expect(0, "cart icon: could not open the shop and original inventory art");
        object_delete(owned);
        shelf_discard(shelf);
        return;
    }
    click(200, 4);
    seam_present();
    pixels = seam_screen(0);
    for (i = 0; i < 4; i++) {
        for (y = 0; y < 37; y++) { memcpy(pack_cell+(i*37+y)*50,pixels+(48+i*38+y)*320+172,50); }
    }
    for (y = 0; y < 37; y++) { memcpy(shelf_cell+y*50,pixels+(48+y)*320+270,50); }
    possessions_close();
    check_expect(possessions_trade(MARKET_BUY,shop,shelf), "cart icon: could not open the buy pane");
    seam_present();
    pixels = seam_screen(0);
    for (y = 0; y < 37; y++) { different_shelf |= memcmp(shelf_cell+y*50,pixels+(48+y)*320+270,50) != 0; }
    check_expect(different_shelf, "cart icon: merchandise should show its coin mark even on the Weapons tab");
    click(200, 4);
    seam_present();
    pixels = seam_screen(0);
    for (i = 0; i < 4; i++) {
        for (y = 0; y < 37; y++) { same_pack &= memcmp(pack_cell+(i*37+y)*50,pixels+(48+i*38+y)*320+172,50) == 0; }
    }
    check_expect(same_pack, "cart icon: shopping should leave the owned items' cells free of coin marks");
    wagon = cif_frame(&inventory_art, 3);
    check_expect(wagon && pixels, "cart icon: the wagon image or shop screen did not load");
    if (wagon && pixels) {
        w = wagon->w; h = wagon->h;
        size_fit(&w, &h, 46, 33);
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                int color = wagon->pixels[(y * wagon->h / h) * wagon->w + x * wagon->w / w];

                if (!color || color == 255) { continue; }
                opaque++;
                wrong += pixels[(50 + (33 - h) / 2 + y) * 320 + 272 + (46 - w) / 2 + x] != color;
            }
        }
        /* The coins of goods not yet paid for lie over the picture since 2026-12-01 (four small marks at the cell's corners): a picture's texels under them are theirs, the rest the wagon's. */
        check_expect(opaque > 0 && wrong * WAGON_COVERED_MOST_DIV < opaque, "cart icon: the shop cell did not draw the wagon CIF frame");
    }
    possessions_close();
    object_delete(owned);
    cif_close(&inventory_art);
    shelf_discard(shelf);
}

/*
 * The shop screen driven by clicks, through the real controller: the original's button column
 * (inv_mode_buttons), Select moving an item, Buy and its offer box, Accept and Reject, Clear, Exit.
 */
/*
 * A recipe still the shop's (ours, market_for_sale): Info says what potion it is for and gives no second box; once paid for, the second box is its ingredients. Reported from the VM on
 * 2026-11-29: a recipe could be read on the shelf, which made buying it pointless. RECIPE_TEST is any recipe's number.
 */
#define RECIPE_TEST 3
static void check_recipe_unbought(void)
{
    ShopState shop = neutral();
    const Possessions *view;
    df_u32 shelf, recipe;
    int gold = character_state()->gold;

    possessions_reset();
    character_state()->gold = 5000;
    shop.type = BUILDING_ALCHEMIST;
    shelf = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    recipe = shelf ? recipe_create(shelf, RECIPE_TEST) : 0;
    check_expect(shelf && recipe && recipe_of(recipe) == RECIPE_TEST, "recipe: could not put a recipe on a shelf");
    if (!shelf || !recipe) { character_state()->gold = gold; return; }
    check_expect(!market_for_sale(object_at(recipe)), "recipe: a thing is for sale with no shop open");
    check_expect(possessions_trade(MARKET_BUY, &shop, shelf), "recipe: the alchemist's shop did not open");
    view = possessions_state();
    /* On the shelf: the first box names the potion, and letting it go shows nothing more. */
    check_expect(market_for_sale(object_at(recipe)), "recipe: a recipe on the shop's shelf is not for sale");
    possessions_item_info(recipe);
    check_expect(strstr(view->notice, "Recipe for Potion of") != 0, "recipe: Info on the shelf does not say what the recipe is for");
    click(160, 100);
    check_expect(!view->notice[0], "recipe: a recipe on the shelf showed its ingredients");
    /* In the basket, unpaid: the same. */
    check_expect(market_take(recipe) && market_for_sale(object_at(recipe)), "recipe: an unpaid recipe in the basket is not for sale");
    possessions_item_info(recipe);
    click(160, 100);
    check_expect(!view->notice[0], "recipe: an unpaid recipe showed its ingredients");
    /* Paid for: the ingredients are the second box. */
    check_expect(market_offer() && market_confirm(1) > 0 && !market_for_sale(object_at(recipe)), "recipe: the recipe could not be bought");
    possessions_item_info(recipe);
    check_expect(strstr(view->notice, "Recipe for Potion of") != 0, "recipe: Info on a bought recipe does not say what it is for");
    click(160, 100);
    check_expect(view->notice[0] != 0, "recipe: a bought recipe does not show its ingredients");
    click(160, 100);
    market_close();
    possessions_reset();
    object_purge(recipe); object_purge(shelf);
    character_state()->gold = gold;
}

void check_market_screen(void)
{
    ShopState shop;
    df_u32 shelf, thing;
    const Possessions *view;
    int gold, count_pack;

    shop = neutral();
    possessions_reset();
    character_state()->gold = 5000;
    shelf = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    check_expect(shelf != 0 && shelf_stock(shelf, 4, 12, 4, 0) >= 0, "screen: a shelf did not stock");
    thing = item_create(shelf, 6, 0, -1);
    check_expect(thing != 0, "screen: no item for the shelf");
    if (!thing) {
        return;
    }
    check_expect(possessions_trade(MARKET_BUY, &shop, shelf), "screen: the shop did not open");
    view = possessions_state();
    check_expect(view->page == VIEW_INVENTORY && view->trade == MARKET_BUY && view->remote == shelf, "screen: the shop is not the inventory over the shelf");
    check_expect(!possessions_trade(MARKET_SELL, &shop, shelf), "screen: a second shop opened over the first");

    /* The tab the thing is listed under (the header's four, 0..3 by x). */
    {
        static const int tab_x[4] = {40, 120, 200, 290};

        click(tab_x[item_tab(object_at(thing))], 4);
    }
    /* Select (the default) moves a shelf item, the first on the right, into the pack unpaid; the cost panel follows. */
    count_pack = inventory_rows(game_state()->inventory_id, -1, 0, 0);
    click(280, 52);
    check_expect(inventory_rows(game_state()->inventory_id, -1, 0, 0) == count_pack + 1 && view->price > 0, "screen: a click on the shelf did not take the item and show a total");

    /* Buy (226..256, 134..147): the offer box; Reject changes nothing; Accept pays. */
    gold = character_state()->gold;
    shot("shop-basket");
    click(240, 140);
    shot("shop-offer");
    check_expect(view->prompt == PROMPT_OFFER && view->offer[0], "screen: Buy did not open the offer box with the shopkeeper's words");
    /*
     * The words on the parchment are in the paper boxes' ink and every letter has its shadow (FALL.EXE's texts all do; these had none and were hard to read, 2026-12-02): an ink pixel whose
     * pixel one down and right is not ink has the shadow there.
     */
    {
        const df_u8 *pixels = seam_screen(0);
        int x, y, inked = 0, bare = 0;

        for (y = OFFER_WORDS_Y0; pixels && y < OFFER_WORDS_Y1; y++) {
            for (x = OFFER_WORDS_X0; x < OFFER_WORDS_X1; x++) {
                if (pixels[y * 320 + x] != CANVAS_INK) { continue; }
                inked++;
                bare += pixels[(y + 1) * 320 + x + 1] != CANVAS_INK && pixels[(y + 1) * 320 + x + 1] != CANVAS_INK_SHADOW;
            }
        }
        check_expect(inked > 0 && bare == 0, "screen: the shopkeeper's words on the parchment are not in the boxes' ink with a shadow");
    }
    check_expect(!strstr(view->offer, "%a"), "screen: the price macro was left in the offer");
    click(203, 125);
    check_expect(view->prompt == 0 && character_state()->gold == gold, "screen: Reject paid or left the box up");
    click(240, 140);
    click(117, 125);
    check_expect(view->prompt == 0 && character_state()->gold < gold, "screen: Accept did not pay");

    /* Clear puts a basket back; Info (226..256, 36..49) switches the action; the Exit button leaves. */
    market_take(item_create(shelf, 6, 1, -1));
    check_expect(market_quote().total > 0, "screen: nothing in the basket to clear");
    click(240, 162);
    check_expect(market_quote().total == 0, "screen: Clear did not empty the basket");
    click(240, 42);
    check_expect(view->action == ITEM_INFO, "screen: the Info button did not switch the action");
    click(240, 64);
    check_expect(view->action == ITEM_EQUIP, "screen: the Select button did not switch the action");
    click(240, 188);
    check_expect(view->page == VIEW_NONE && view->trade == 0 && market_mode() == MARKET_NONE, "screen: Exit did not leave the shop");
    shelf_discard(shelf);
    check_cart_icon(&shop);
    check_recipe_unbought();
}
