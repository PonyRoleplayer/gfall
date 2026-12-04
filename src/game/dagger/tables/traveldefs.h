#ifndef GFALL_TRAVELDEFS_H
#define GFALL_TRAVELDEFS_H
/* travel_pixel_time's terrain term from the verified executable. */
int travel_terrain(int climate);
/* climate_category (region.c 62): a climate id 223..232 as FALL.EXE's six categories (climate_categories); 0 for any other. */
int climate_category(int climate);
/*
 * rmb_set_building_factions (objlib.c 179): a building whose faction in the map's data is 0 takes its region's (D_00187D30: Dwynnen's 517, "People of Dwynnen";
 * Daggerfall's 518), every type but the palace. 0 for a region with none, or one off the map. The palace's own rule (852 in a port, else 242) is not built.
 */
int region_building_faction(int region);
#endif
