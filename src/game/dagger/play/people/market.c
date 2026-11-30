#include "game/dagger/formats/sndfile.h"
#include "game/dagger/play/people/market.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/people/steal.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/shopdefs.h"
#include "game/dagger/tables/buildingtypes.h"

/* See market.h. */


static int g_mode;
static ShopState g_shop;
static df_u32 g_shelves;
static int g_offered;
static int g_refusal;

int market_open(int mode, const ShopState *shop, df_u32 shelves)
{
    if (g_mode || mode < MARKET_BUY || mode > MARKET_REPAIR || !object_at(shelves)) {
        return 0;
    }
    g_mode = mode;
    g_shop = *shop;
    g_shelves = shelves;
    g_offered = 0;
    g_refusal = 0;
    return 1;
}

int market_mode(void)
{
    return g_mode;
}

static int in_pack(const ObjectInfo *item)
{
    return item->parent == game_state()->inventory_id;
}

int market_for_sale(const ObjectInfo *item)
{
    return g_mode == MARKET_BUY && item && (item->parent == g_shelves || (item->flags & ITEM_UNPAID));
}

int market_in_repair(const ObjectInfo *item)
{
    return item && item->type == RECORD_ITEM && (item->flags & ITEM_IN_REPAIR) != 0;
}

int market_repair_days(const ObjectInfo *item)
{
    df_u32 now = game_state()->minutes;
    int days;

    if (!market_in_repair(item) || now >= item->thing_key) { return 0; }
    days = (int)((item->thing_key-now)/(df_u32)REPAIR_DAY);
    return days ? days : 1;
}

int market_repairs_waiting(df_u32 pile)
{
    df_u32 now = game_state()->minutes;
    int i;

    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);

        if (item->id && item->parent == pile && market_in_repair(item) && now < item->thing_key+REPAIR_LOST_MINUTES) { return 1; }
    }
    return 0;
}

/* The condition a thing lacks. */
static int damage_of(const ObjectInfo *item)
{
    return item->max_condition > item->condition ? item->max_condition-item->condition : 0;
}

/* trade_mark_in_repair with trade_schedule_repair: every thing on the pile not yet in repair is, from now, with its due minute (market.h, Repair). */
static void start_repairs(void)
{
    df_u32 now = game_state()->minutes;
    int i, longest = 0, total = 0, waiting = 0;

    /* The pile's time: the longest thing whole and each other its own less REPAIR_SHOP_SAVED, which is every thing's time less one saving for each but one. */
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);
        int full;

        if (!item->id || item->type != RECORD_ITEM || item->parent != g_shelves || market_in_repair(item)) { continue; }
        full = damage_of(item)*REPAIR_DAY/REPAIR_SHOP_DIVISOR+REPAIR_DAY;
        if (full > longest) { longest = full; }
        total += full;
        waiting++;
    }
    if (waiting > 1) { total -= REPAIR_SHOP_SAVED*(waiting-1); }
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);
        ObjectInfo *edit;
        int full, minutes;

        if (!item->id || item->type != RECORD_ITEM || item->parent != g_shelves || market_in_repair(item)) { continue; }
        if (g_shop.type == BUILDING_GUILD_HALL) {
            minutes = damage_of(item)/(g_shop.rank+1)*REPAIR_DAY/REPAIR_GUILD_DIVISOR+REPAIR_DAY;
        } else {
            full = damage_of(item)*REPAIR_DAY/REPAIR_SHOP_DIVISOR+REPAIR_DAY;
            minutes = longest ? (int)((double)full*(double)total/(double)longest) : full;
        }
        edit = object_edit(item->id);
        if (edit) { edit->flags |= ITEM_IN_REPAIR; edit->thing_key = now+(df_u32)minutes; }
    }
}

int market_buys(const ObjectInfo *item)
{
    if (g_mode != MARKET_SELL || !item) {
        return 1;
    }
    if (g_shop.fence) {
        return item_enchanted(item->id);
    }
    return shop_takes_group(g_shop.type, item->group);
}

int market_take(df_u32 id)
{
    const ObjectInfo *item;

    item = object_at(id);
    if (!g_mode || !item || item->type != RECORD_ITEM) {
        return 0;
    }
    g_offered = 0;
    g_refusal = 0;
    if (g_mode == MARKET_BUY) {
        if (item->parent != g_shelves || item->group == ITEM_GROUP_CURRENCY) { return 0; }
        object_edit(id)->flags |= ITEM_UNPAID;
        if (!inventory_transfer(id, game_state()->inventory_id)) {
            object_edit(id)->flags &= ~ITEM_UNPAID;
            return 0;
        }
        return 1;
    }
    /* Selling and repair: from the pack to the counter, never an unpaid thing, never gold. */
    if (!in_pack(item) || (item->flags & ITEM_UNPAID) || item->group == ITEM_GROUP_CURRENCY || !market_buys(item)) {
        return 0;
    }
    /* A thing with nothing to mend is not taken for repair (inven.c 1762: TEXT.RSC 24). */
    if (g_mode == MARKET_REPAIR && !damage_of(item)) { g_refusal = TEXT_REPAIR_NOT_DAMAGED; return 0; }
    return inventory_transfer(id, g_shelves);
}

int market_return(df_u32 id)
{
    const ObjectInfo *item;

    item = object_at(id);
    if (!g_mode || !item || item->type != RECORD_ITEM) {
        return 0;
    }
    g_offered = 0;
    if (g_mode == MARKET_BUY) {
        if (!in_pack(item) || !(item->flags & ITEM_UNPAID)) {
            return 0;
        }
        object_edit(id)->flags &= ~ITEM_UNPAID;
        return inventory_transfer(id, g_shelves);
    }
    if (item->parent != g_shelves) { return 0; }
    if (market_in_repair(item)) {
        ObjectInfo *edit;

        /* inv_click_right_item: a thing in repair is not given back before its due; after, it is whole (market.h, Repair). */
        if (market_repair_days(item) || !inventory_transfer(id, game_state()->inventory_id)) { return 0; }
        edit = object_edit(id);
        if (edit) { edit->condition = edit->max_condition; edit->flags &= ~ITEM_IN_REPAIR; edit->thing_key = 0; }
        return 1;
    }
    return inventory_transfer(id, game_state()->inventory_id);
}

/* Every item in the pack or on the counter, as the original's object_foreach does. */
static int lines(void)
{
    int i, sum;

    sum = 0;
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item;

        item = object_row(i);
        if (!item->id || item->type != RECORD_ITEM) {
            continue;
        }
        if (g_mode == MARKET_BUY) {
            if (in_pack(item) && (item->flags & ITEM_UNPAID)) {
                /* An arrow stack is sold by its count, here the item's count. */
                int stack;

                stack = item->group == ARROW_GROUP && item->index == ARROW_INDEX;
                sum += trade_buy_line(&g_shop, item->value, stack ? item->count : item->condition, item->group, item->index, stack);
            }
        } else if (item->parent == g_shelves && !(item->flags & ITEM_UNPAID) && !market_in_repair(item)) {
            /* A thing already in repair was paid for. */
            sum += g_mode == MARKET_SELL ? item->value : trade_repair_line(item->value, item_enchanted(item->id));
        }
    }
    return sum;
}

Quote market_quote(void)
{
    const CharacterState *c;
    Quote none;
    int sum;

    none.total = none.price = 0;
    if (!g_mode) {
        return none;
    }
    c = character_state();
    sum = lines();
    if (g_mode == MARKET_BUY) {
        return sum > 0 ? trade_buy(&g_shop, c->skill[SKILL_MERCANTILE], c->attribute[ATTR_PER], sum) : none;
    }
    if (g_mode == MARKET_SELL) {
        return sum > 0 ? trade_sell(&g_shop, c->skill[SKILL_MERCANTILE], c->attribute[ATTR_PER], sum) : none;
    }
    return sum > 0 ? trade_repair(&g_shop, c->skill[SKILL_MERCANTILE], c->attribute[ATTR_PER], sum) : none;
}

int market_offer(void)
{
    Quote q;

    q = market_quote();
    if (!g_mode || q.total <= 0) {
        return 0;
    }
    g_offered = 1;
    return trade_offer_text(g_mode, q.total, q.price);
}

static void claim_basket(void)
{
    int i;

    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);

        if (item->id && item->type == RECORD_ITEM && in_pack(item) && (item->flags & ITEM_UNPAID)) {
            inventory_claim(item->id);
        }
    }
}

int market_confirm(int yes)
{
    Quote q;
    df_u32 ledger;
    int i;

    g_refusal = 0;
    if (!g_offered) {
        return 0;
    }
    g_offered = 0;
    if (!yes) {
        return 0;
    }
    q = market_quote();
    if (q.price <= 0) {
        return 0;
    }
    if (g_mode != MARKET_SELL && character_state()->gold < q.price) {
        g_refusal = TEXT_CANNOT_AFFORD;
        return 0;
    }
    if (g_mode == MARKET_SELL) {
        character_state()->gold += q.price;
        /* object_free_children of the counter: what was sold is gone from the player. The shop keeps it, to be bought back (market.h, Kept); with no room for it, it is gone as in the original. */
        ledger = g_shop.place ? loot_container(g_shop.place, SHOP_SOLD_THING, 0.0f, 0.0f, 0.0f, -1) : 0;
        for (i = 0; i < object_span(); i++) {
            const ObjectInfo *item;

            item = object_row(i);
            if (item->id && item->type == RECORD_ITEM && item->parent == g_shelves) {
                if (!ledger || !inventory_transfer(item->id, ledger)) { object_delete(item->id); }
            }
        }
    } else {
        character_state()->gold -= q.price;
        if (g_mode == MARKET_REPAIR) { start_repairs(); }
        if (g_mode == MARKET_BUY) {
            /* The shelf is no longer as its seed made it: it is kept as it is. */
            if (object_edit(g_shelves)) { object_edit(g_shelves)->flags |= BOX_MODIFIED; }
            /* inv_claim_items: what was in the basket is theirs. */
            claim_basket();
        }
    }
    /* trade_settle_offer: a yes is one use of Mercantile; then the coins' sound (SND_COINS). */
    skill_use(SKILL_MERCANTILE);
    play_sound(SND_COINS);
    return q.price;
}

int market_steal(StealState *out)
{
    Quote q;

    g_offered = 0;
    if (g_mode != MARKET_BUY) {
        return -1;
    }
    q = market_quote();
    if (q.price <= 0) {
        return -1;
    }
    if (!steal_shop(q.total, inventory_weight(game_state()->inventory_id), out)) {
        return 0;
    }
    /* A success is inv_claim_items with no coins: what was in the basket is theirs. */
    claim_basket();
    return 1;
}

int market_refusal(void)
{
    return g_refusal;
}

void market_clear(void)
{
    int i;

    if (!g_mode) {
        return;
    }
    g_offered = 0;
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item;

        item = object_row(i);
        if (!item->id || item->type != RECORD_ITEM) {
            continue;
        }
        if (g_mode == MARKET_BUY && in_pack(item) && (item->flags & ITEM_UNPAID)) {
            market_return(item->id);
        } else if (g_mode != MARKET_BUY && item->parent == g_shelves && !market_in_repair(item)) {
            /* What is in repair stays with the shop. */
            inventory_transfer(item->id, game_state()->inventory_id);
        }
    }
}

void market_close(void)
{
    if (!g_mode) {
        return;
    }
    market_clear();
    g_mode = MARKET_NONE;
    g_offered = 0;
}
