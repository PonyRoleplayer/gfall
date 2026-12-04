#ifndef GFALL_APP_BUILDINGS_H
#define GFALL_APP_BUILDINGS_H

#include "game/dagger/places/town.h"
#include "game/dagger/play/travel/worldstate.h"
#include "engine/scene/interact.h"

unsigned gfall_building_id(const TownBuilding *building);
void gfall_building_name(const TownBuilding *building, int region, int index, char *out, int cap);
/* The town building the player stands in: its sign's name in name (%cpn) and its faction (%fon, macro_fon_building_faction). 0, name empty and faction 0, outside one. */
int gfall_building_here(char *name, int cap, int *faction);
/* The local god (%god) and the god of the player's temple (%gdd), for the TEXT.RSC macros of talk, halls and quests. "" when there is none. */
const char *gfall_local_god(void);
const char *gfall_temple_god(void);
/* The region's ruler's title (%t), as the holiday announcement and the texts of quests, halls and talk say it. */
const char *gfall_region_ruler_title(int region);
void gfall_building_visit(const PlaceWhere *where);
/* A click on a wall of a town's building (activate_set_wall): its name on the HUD and on the town map, and, for a shop shut for the hour, when it opens (click_show_building_info). */
void gfall_building_wall(float x, float y, float z, int model);
void gfall_building_note(const TownBuilding *building, int region, int index, int from_directions);
int gfall_building_map_name(const TownBuilding *building, int region, int index, char *out, int cap);
void gfall_building_announce(const PlaceWhere *where);
/* arrival_room_messages: for each tavern of the town where a room is still rented, "You have a room at <tavern> for <n> hours.". */
void gfall_building_room_lines(const PlaceWhere *where);
/* The player has come into a building (building_enter): the access grant, 5 or 255 for their own house. */
void gfall_building_entered(const PlaceWhere *where, int restoring);
/* A session begins (a new game or a load): the town the doors' memory belongs to is told from where the game stands, so the first building entered does not empty a loaded memory. */
void gfall_building_session(int restoring);
/* Check the restriction at the player's feet against their access. */
void gfall_building_frame(void);
/* Give up the access grant and clear the music override before the place closes. */
void gfall_building_left(void);
/* Whether a building of that type and faction, by its key, is open now (hours, a house by day, a hall by the player's ranks). */
int gfall_building_open_at(int type, int faction, df_u32 key);
const char *gfall_building_passage(const Usable *door);
int gfall_building_bash(const Usable *door);
void gfall_building_install(void);

#endif
