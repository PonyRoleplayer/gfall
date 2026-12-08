#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/traveldefs.h"
#include "game/dagger/tables/traveldata.h"
#include "game/dagger/formats/climate.h"
int climate_category(int climate)
{
    return climate >= CLIMATE_OCEAN && climate <= CLIMATE_HAUNTED ? g_climate_category[climate - CLIMATE_OCEAN] : 0;
}
int travel_terrain(int climate)
{
    int category;
    category = climate_category(climate);
    return category < 6 ? g_travel_terrain[category] : 0;
}
int region_building_faction(int region)
{
    return region >= 0 && region < (int)(sizeof(g_region_building_faction) / sizeof(g_region_building_faction[0])) ? g_region_building_faction[region] : 0;
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "travel_travel_terrain", g_travel_terrain, 4, 1, (df_u32)sizeof(g_travel_terrain) },
    { "travel_climate_category", g_climate_category, 4, 1, (df_u32)sizeof(g_climate_category) },
    { "travel_region_building_faction", g_region_building_faction, 4, 1, (df_u32)sizeof(g_region_building_faction) }
};
void lists_of_traveldefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
