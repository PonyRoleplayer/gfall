#ifndef GFALL_TRAVELDEFS_H
#define GFALL_TRAVELDEFS_H
/* travel_pixel_time's terrain term from the verified executable. */
int travel_terrain(int climate);
/* climate_category (region.c 62): a climate id 223..232 as FALL.EXE's six categories (climate_categories); 0 for any other. */
int climate_category(int climate);
#endif
