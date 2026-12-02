#include <stdio.h>
#include "check_shelf.h"
#include "check_util.h"
#include "game/dagger/play/people/shelf.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/tables/shopdefs.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/itemdefs.h"

/* The groups an item belongs to, by what was stocked (ObjectInfo.group). */
static int in_list(int group, const int *list, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        if (list[i] == group || (list[i] == 6 && group == 12) || (list[i] == 12 && group == 6)) {
            return 1;
        }
    }
    return 0;
}

static int count_items(df_u32 container)
{
    df_u32 ids[64];

    return inventory_rows(container, -1, ids, 64);
}

/* A weapon made inside a poor building is of poorer metal than one made out of doors (item_roll_material's building term). */
static void check_building_metal(void)
{
    df_u32 box, id;
    long out, poor;
    int i, saved = character_state()->level;

    character_state()->level = 30;
    box = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    out = poor = 0;
    items_set_building(-1);
    for (i = 0; i < 200 && box; i++) { id = item_create(box, ITEM_GROUP_WEAPON, 7, -1); if (id) { out += object_at(id)->material; object_delete(id); } }
    items_set_building(0);
    for (i = 0; i < 200 && box; i++) { id = item_create(box, ITEM_GROUP_WEAPON, 7, -1); if (id) { poor += object_at(id)->material; object_delete(id); } }
    items_set_building(-1);
    check_expect(poor < out, "a weapon made in a building of quality 0 is not of poorer metal than one made out of doors");
    if (box) { object_delete(box); }
    character_state()->level = saved;
}

/* How many shelves of a shop the stock check fills, and the quality it fills them at. */
#define SHOP_SHELVES 60
#define SHOP_QUALITY 12
/* The most items the check reads off one shelf. */
#define SHOP_SHELF_ITEMS 128

/*
 * A shop's shelves hold its own list's groups and nothing else (shelf_stock_shop): building_type's shelves filled SHOP_SHELVES times, every item's group in the list
 * (shop_takes_group), no kind rarer than the quality, each naming its shelf. Returns how many items of `group` there were (a group below 0 counts them all).
 */
static int shop_shelves(int building_type, int group, int shut)
{
    df_u32 ids[SHOP_SHELF_ITEMS];
    int i, k, n, count = 0;

    for (i = 0; i < SHOP_SHELVES; i++) {
        df_u32 box = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);

        check_expect(box != 0, "shop shelf: no room for a shelf");
        if (!box) { return count; }
        shelf_stock_shop(box, SHOP_QUALITY, building_type, i, shut);
        n = inventory_rows(box, -1, ids, SHOP_SHELF_ITEMS);
        for (k = 0; k < n; k++) {
            const ObjectInfo *it = object_at(ids[k]);
            /* A magic item is a base item of whatever group its maker drew: it is of the list when the list has the magic group. */
            int magic = it && item_enchanted(it->id);
            int listed = it && (magic ? shop_takes_group(building_type, ITEM_GROUP_MAGIC_ITEM) :
                                (shop_takes_group(building_type, it->group) || (it->group == ITEM_GROUP_WOMENS_CLOTHING && shop_takes_group(building_type, ITEM_GROUP_MENS_CLOTHING)) ||
                                 (it->group == ITEM_GROUP_MENS_CLOTHING && shop_takes_group(building_type, ITEM_GROUP_WOMENS_CLOTHING))));

            check_expect(listed, "shop shelf: a shop sells a thing of a group that is not its own");
            check_expect(it && it->thing_key == (df_u32)i + 1u, "shop shelf: an item does not name its shelf");
            if (it && it->group != ITEM_GROUP_BOOK && !magic) {
                check_expect(item_rarity(it->group, it->index) <= SHOP_QUALITY, "shop shelf: a kind rarer than the shop's quality is on its shelf");
            }
            count += it && (group < 0 || (group == ITEM_GROUP_MAGIC_ITEM ? magic : (!magic && it->group == group)));
        }
        shelf_discard(box);
    }
    return count;
}

static void check_shop_stock(void)
{
    int female = character_state()->female;

    random_seed(11);
    character_state()->female = 0;
    /* An armourer: armour and weapons, the armour at four times the weapons' chance; a weaponsmith the other way. */
    check_expect(shop_shelves(BUILDING_ARMORER, ITEM_GROUP_ARMOR, 0) > shop_shelves(BUILDING_ARMORER, ITEM_GROUP_WEAPON, 0), "shop shelf: an armourer does not sell more armour than weapons");
    check_expect(shop_shelves(BUILDING_WEAPONS, ITEM_GROUP_WEAPON, 0) > shop_shelves(BUILDING_WEAPONS, ITEM_GROUP_ARMOR, 0), "shop shelf: a weaponsmith does not sell more weapons than armour");
    /* The others by their lists (the check inside refuses any other group): gems and jewellery, ingredients, clothes, the general store's goods. */
    check_expect(shop_shelves(BUILDING_GEMS, ITEM_GROUP_GEM, 0) > 0 && shop_shelves(BUILDING_GEMS, ITEM_GROUP_JEWELRY, 0) > 0, "shop shelf: a gem store has no gems or no jewellery");
    check_expect(shop_shelves(BUILDING_ALCHEMIST, -1, 0) > 0 && shop_shelves(BUILDING_GENERAL, ITEM_GROUP_CURIO, 0) > 0, "shop shelf: an alchemist or a general store has empty shelves");
    check_expect(shop_shelves(BUILDING_CLOTHING, ITEM_GROUP_MENS_CLOTHING, 0) > 0 && shop_shelves(BUILDING_CLOTHING, ITEM_GROUP_WOMENS_CLOTHING, 0) == 0, "shop shelf: a man's clothier sells no men's clothes, or women's");
    character_state()->female = 1;
    check_expect(shop_shelves(BUILDING_CLOTHING, ITEM_GROUP_WOMENS_CLOTHING, 0) > 0 && shop_shelves(BUILDING_CLOTHING, ITEM_GROUP_MENS_CLOTHING, 0) == 0, "shop shelf: a woman's clothier sells no women's clothes, or men's");
    character_state()->female = female;
    /* A pawn shop's list has the magic group, which has no kinds of its own to roll (FALL.EXE's table for it is empty too: its magic items are the Mages Guild's, shop_stock_magic):
     * none on a shelf, open or shut. A tavern has no list and no stock. */
    check_expect(shop_shelves(BUILDING_PAWN, -1, 0) > 0 && shop_shelves(BUILDING_PAWN, ITEM_GROUP_MAGIC_ITEM, 0) == 0 && shop_shelves(BUILDING_PAWN, ITEM_GROUP_MAGIC_ITEM, 1) == 0,
                 "shop shelf: a pawn shop's shelf is empty, or holds a magic item");
    check_expect(shop_shelves(BUILDING_TAVERN, -1, 0) == 0, "shop shelf: a tavern's shelf has stock");
}

void check_shelf(void)
{
    check_building_metal();
    check_shop_stock();
    int groups[SHOP_GROUPS_MOST];
    df_u32 container, ids[64];
    int n, i, total, stocks, one_group, shelves;

    /* The tables: a general store (type 2) at variant 0 draws from 2, 6, 12; the width grows by variant. */
    n = shop_groups(0, 2, groups);
    check_expect(n == 3 && groups[0] == 2 && groups[1] == 6 && groups[2] == 12, "shelf: a type 2 shop's first list is not armour, men's and women's clothes");
    check_expect(shop_groups(2, 4, groups) == 12 && shop_groups(11, 4, groups) <= 5 && shop_groups(15, 4, groups) <= 11, "shelf: a list is the wrong width for its variant");
    check_expect(shop_groups(0, 21, groups) == 0 && shop_groups(0, -1, groups) == 0, "shelf: a type past 20 has a list");
    check_expect(shelf_model(418, 0) && shelf_model(410, 3) && !shelf_model(410, 5) && !shelf_model(100, 3),
                 "shelf: which models are shelves");

    /* Many shelves of a type 2 shop: every item is of the list's groups, one group a shelf, and more than one item sometimes. */
    random_seed(7);
    character_state()->female = 0;
    total = 0;
    stocks = 0;
    one_group = 1;
    shelves = 200;
    n = shop_groups(0, 2, groups);
    for (i = 0; i < shelves; i++) {
        int made, k, first;

        container = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
        check_expect(container != 0, "shelf: no room for a shop container");
        if (!container) {
            return;
        }
        made = shelf_stock(container, 0, 12, 2, i);
        total += made;
        stocks += made > 1;
        k = inventory_rows(container, -1, ids, 64);
        check_expect(k == made, "shelf: stocked and counted items differ");
        first = k ? object_at(ids[0])->group : -1;
        for (k = 0; k < made; k++) {
            const ObjectInfo *it;

            it = object_at(ids[k]);
            check_expect(it && in_list(it->group, groups, n), "shelf: an item is of a group the shop does not stock");
            check_expect(it && it->thing_key == (df_u32)i + 1u, "shelf: an item does not name its shelf");
            if (it && it->group != first && !((it->group == 6 || it->group == 12) && (first == 6 || first == 12))) {
                one_group = 0;
            }
        }
        for (k = 0; k < made; k++) {
            object_delete(ids[k]);
        }
        object_delete(container);
    }
    check_expect(one_group, "shelf: a shelf held more than one group");
    /* Chance halves from 100: after the first item 50% make a second, then 25%, ...: about 1.7 items a shelf. */
    check_expect(total > shelves && total < shelves * 3 && stocks > shelves / 4 && stocks < shelves * 3 / 4,
                 "shelf: the number of items a shelf is not the halving chance's");
    printf("shelf: %d shelves of a general store held %d items, %d with more than one\n", shelves, total, stocks);
    check_expect(count_items(WORLD_ROOT) >= 0, "shelf: count");

    /* Clothes follow the player's sex. */
    character_state()->female = 1;
    container = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    check_expect(container != 0, "shelf: no room for a shop container");
    for (i = 0; i < 12; i++) {
        shelf_stock(container, 0, 12, 0, i);
    }
    n = inventory_rows(container, -1, ids, 64);
    for (i = 0; i < n && i < 64; i++) {
        check_expect(object_at(ids[i]) && object_at(ids[i])->group == 12, "shelf: a woman's shop stocked men's clothes");
    }
    character_state()->female = 0;
}
