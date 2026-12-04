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
