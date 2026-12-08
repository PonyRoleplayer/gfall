#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/shopdefs.h"
#include "engine/core/df.h"
#include "game/dagger/tables/shopdata.h"

int shop_groups(int variant, int building_type, int *groups)
{
    const df_u8 *row;
    int width, n;

    if (building_type < 0 || building_type >= SHOP_TYPES) {
        return 0;
    }
    if (variant < 2) {
        row = g_shop_v0[building_type]; width = 3;
    } else if (variant < 4) {
        row = g_shop_v2[building_type]; width = 12;
    } else if (variant < 11) {
        row = g_shop_v4[building_type]; width = 12;
    } else if (variant < 15) {
        row = g_shop_v11[building_type]; width = 5;
    } else {
        row = g_shop_v15[building_type]; width = 11;
    }
    for (n = 0; n < width && row[n]; n++) {
        groups[n] = row[n];
    }
    return n;
}

const df_u8 *shop_list(int building_type)
{
    return building_type >= 0 && building_type < SHOP_TAKES_TYPES ? g_shop_takes[building_type] : 0;
}

int shop_takes_group(int building_type, int group)
{
    const df_u8 *list;
    int i;

    if (building_type < 0 || building_type >= SHOP_TAKES_TYPES) {
        return 0;
    }
    list = g_shop_takes[building_type];
    for (i = 0; list[i] != SHOP_LIST_END; i += SHOP_LIST_ENTRY) {
        if (list[i] == group) {
            return 1;
        }
    }
    return 0;
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "shop_shop_v0", g_shop_v0, 1, 0, (df_u32)sizeof(g_shop_v0) },
    { "shop_shop_v2", g_shop_v2, 1, 0, (df_u32)sizeof(g_shop_v2) },
    { "shop_shop_v4", g_shop_v4, 1, 0, (df_u32)sizeof(g_shop_v4) },
    { "shop_shop_v11", g_shop_v11, 1, 0, (df_u32)sizeof(g_shop_v11) },
    { "shop_shop_v15", g_shop_v15, 1, 0, (df_u32)sizeof(g_shop_v15) },
    { "shop_shop_takes", g_shop_takes, 1, 0, (df_u32)sizeof(g_shop_takes) }
};
void lists_of_shopdefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
