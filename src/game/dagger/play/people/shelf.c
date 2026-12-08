#include "game/dagger/tables/settings.h"
#include "game/dagger/play/people/shelf.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/shopdefs.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/people/guild.h"

/* See shelf.h. */

/* The furniture that holds stock: model 418, and model 410 when its variant is a container (click.c:968). */
#define MODEL_SHELF 418
#define MODEL_FURNITURE 410
/* The first item is always made; then the chance halves, and rand() % 100 > chance ends it. */
#define SHELF_FIRST_CHANCE 100
/* A book's rarity is (quality + BOOK_RARITY_ADD) / BOOK_RARITY_DIV (equip.c:804). */
#define BOOK_RARITY_ADD GSI(BOOK_RARITY_ADD)
#define BOOK_RARITY_DIV GSI(BOOK_RARITY_DIV)
/* shelf_stock_items (equip.c 360): a kind is stocked when its rarity is no more than the shop's quality and a roll of 1..100 is within
 * (SHELF_RARITY_OVER - rarity) * SHELF_RARITY_STEP * the list's chance for its group / 100. */
#define SHELF_RARITY_OVER GSI(SHELF_RARITY_OVER)
#define SHELF_RARITY_STEP 5
/* shelf_stock_books (equip.c 430): the book class drops one from this class up; item_init_from_template (func_0005DE74.c 50..54) knows BOOK_CLASSES classes, 0..3. */
#define SHELF_BOOK_CLASS_DROP GSI(SHELF_BOOK_CLASS_DROP)
#define BOOK_CLASSES 4

int shelf_model(int model_id, int variant)
{
    if (model_id == MODEL_SHELF) {
        return 1;
    }
    if (model_id != MODEL_FURNITURE) {
        return 0;
    }
    /* furniture_is_container */
    return variant == 3 || variant == 4 || variant == 7 || variant == 8 || variant == 50 || variant == 51 ||
           (variant >= 32 && variant <= 38);
    /* The original passes the variant plus MODEL_FURNITURE * 128 to this list, which stops at 51, so there no model 410 ever stocks; ours stocks its containers (docs/game-later.md). */
}

/* rand_range(0, n - 1) the original's way: the Watcom stream, through the session. */
static int pick(int n)
{
    return random_range(0, n - 1);
}

static int stock(df_u32 container, int variant, int quality, int building_type, int model_index)
{
    int groups[SHOP_GROUPS_MOST];
    int n, group, chance, made;

    n = shop_groups(variant, building_type, groups);
    if (n < 1) {
        return 0;
    }
    group = groups[pick(n)];
    chance = SHELF_FIRST_CHANCE;
    made = 0;
    for (;;) {
        df_u32 id;
        int kinds;

        id = 0;
        if (group == ITEM_GROUP_MENS_CLOTHING || group == ITEM_GROUP_WOMENS_CLOTHING) {
            /* Clothes for the player's sex (the original tests the character's flag bit 0). */
            group = character_state()->female ? ITEM_GROUP_WOMENS_CLOTHING : ITEM_GROUP_MENS_CLOTHING;
        }
        if (group == ITEM_GROUP_BOOK) {
            /* item_make(7, (quality + BOOK_RARITY_ADD) / BOOK_RARITY_DIV): a book of that rarity. */
            id = item_create(container, ITEM_GROUP_BOOK, (quality + BOOK_RARITY_ADD) / BOOK_RARITY_DIV, -1);
        } else if (group != ITEM_GROUP_MAGIC_ITEM && group != ITEM_GROUP_ARTIFACT && group != ITEM_GROUP_MAP) {
            kinds = item_kinds(group);
            if (kinds > 0) {
                id = item_create(container, group, pick(kinds), -1);
            }
        }
        if (id) {
            object_edit(id)->thing_key = (df_u32)model_index + 1u;
            made++;
        }
        chance >>= 1;
        /* rand() % 100 > chance ends it. */
        if (random_range(0, RAND_MAX_WATCOM) % PERCENT > chance) {
            break;
        }
    }
    return made;
}

int shelf_stock(df_u32 container, int variant, int quality, int building_type, int model_index)
{
    return stock(container, variant, quality, building_type, model_index);
}

/* A thing made on a shop's shelf names its shelf, as a container's stock does. */
static int shelved(df_u32 id, int model_index)
{
    if (!id) { return 0; }
    object_edit(id)->thing_key = (df_u32)model_index + 1u;
    return 1;
}

/* shelf_stock_books (equip.c 430): the quality's book class (BOOK_RARITY_ADD, BOOK_RARITY_DIV; one less from SHELF_BOOK_CLASS_DROP up, then one more), and one book more than the class,
 * each made of that class. item_init_from_template takes a class past the last, BOOK_CLASSES - 1, as one drawn among them all. */
static int stock_books(df_u32 container, int quality, int model_index)
{
    int cls, i, made;

    cls = (quality + BOOK_RARITY_ADD) / BOOK_RARITY_DIV;
    if (cls >= SHELF_BOOK_CLASS_DROP) { cls--; }
    cls++;
    made = 0;
    for (i = 0; i <= cls; i++) {
        made += shelved(item_create(container, ITEM_GROUP_BOOK, cls >= BOOK_CLASSES ? pick(BOOK_CLASSES) : cls, -1), model_index);
    }
    return made;
}

int shelf_stock_shop(df_u32 container, int quality, int building_type, int model_index, int shut)
{
    const df_u8 *list = shop_list(building_type);
    int made, group, mod, kinds, index, rarity, chance;

    if (!list) { return 0; }
    made = 0;
    for (; list[0] != SHOP_LIST_END; list += SHOP_LIST_ENTRY) {
        group = list[0]; mod = list[1];
        /* Clothes are the player's sex's, whichever of the two groups the list names: a clothier's list names both, and each is a pass over the same group. */
        if (group == ITEM_GROUP_MENS_CLOTHING || group == ITEM_GROUP_WOMENS_CLOTHING) { group = character_state()->female ? ITEM_GROUP_WOMENS_CLOTHING : ITEM_GROUP_MENS_CLOTHING; }
        /* Furniture and containers are never stocked, whatever the list; nor an enchanted thing while the shop is shut. */
        if (group == ITEM_GROUP_FURNITURE || group == ITEM_GROUP_USELESS) { continue; }
        if (shut && (group == ITEM_GROUP_MAGIC_ITEM || group == ITEM_GROUP_ARTIFACT)) { continue; }
        if (group == ITEM_GROUP_BOOK) { made += stock_books(container, quality, model_index); continue; }
        kinds = item_kinds(group);
        for (index = 0; index < kinds; index++) {
            rarity = item_rarity(group, index);
            chance = (SHELF_RARITY_OVER - rarity) * SHELF_RARITY_STEP * mod / PERCENT;
            if (rarity > quality || random_range(1, PERCENT) > chance) { continue; }
            /* item_make of the magic group is a magic item drawn at random, whichever of its kinds rolled. */
            made += shelved(item_create(container, group, group == ITEM_GROUP_MAGIC_ITEM ? -1 : index, -1), model_index);
        }
    }
    return made;
}

int shelf_use(int building_type)
{
    switch (building_type) {
    case BUILDING_GUILD_HALL: return guild_find_kind(GUILD_MAGES) ? SHELF_USE_BOOKS_READ : SHELF_USE_MEMBERS;
    case BUILDING_TEMPLE: return guild_find_bits(KIND_TEMPLE) ? SHELF_USE_BOOKS_READ : SHELF_USE_MEMBERS;
    case BUILDING_LIBRARY: return SHELF_USE_BOOKS_READ;
    case BUILDING_BOOKSELLER: return SHELF_USE_BOOKS_SOLD;
    case BUILDING_ALCHEMIST: case BUILDING_ARMORER: case BUILDING_BANK: case SHELF_BUILDING_TOWN: case BUILDING_CLOTHING:
    case BUILDING_GEMS: case BUILDING_GENERAL: case BUILDING_PAWN: case BUILDING_WEAPONS:
        return SHELF_USE_STOCK;
    default: return SHELF_USE_NONE;
    }
}

/* The book items in a container, counted, the first `most` ids into books. */
static int books_on(df_u32 container, df_u32 *books, int most)
{
    int i, n;

    for (i = 0, n = 0; i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);

        if (!item->id || item->type != RECORD_ITEM || item->parent != container || item->group != ITEM_GROUP_BOOK) { continue; }
        if (books && n < most) { books[n] = item->id; }
        n++;
    }
    return n;
}

int shelf_books(df_u32 container, int quality, int model_index, df_u32 *books, int most)
{
    int n, count, i;

    if (!object_at(container)) { return 0; }
    n = books_on(container, books, most);
    if (!n) {
        count = quality >> SHELF_BOOKS_SHIFT;
        if (count < 1) { count = 1; }
        for (i = 0; i < count; i++) {
            df_u32 id = item_create(container, ITEM_GROUP_BOOK, quality / SHELF_BOOK_RARITY_DIV, -1);

            if (id) { object_edit(id)->thing_key = (df_u32)model_index + 1u; }
        }
        n = books_on(container, books, most);
    }
    return n < most ? n : most;
}

void shelf_discard(df_u32 container)
{
    int i;

    if (!object_at(container)) {
        return;
    }
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);

        if (item->id && item->type == RECORD_ITEM && item->parent == container) { object_delete(item->id); }
    }
    object_delete(container);
}
