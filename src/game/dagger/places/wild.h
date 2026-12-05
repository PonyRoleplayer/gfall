#ifndef DF_WILD_H
#define DF_WILD_H

#include "engine/assets/level.h"
#include "engine/gfx/camera.h"

/*
 * Daggerfall's world, streamed round the camera (docs/streaming.md),
 * flat. Every chunk (an RMB block's square, 4096 units) is its map
 * pixel's ground: the climate's grass, the sea's water off the coast;
 * and, in a location's pixel, the block whose corner falls in it: its
 * ground, buildings, flats, lamps, sounds and doors. Far chunks draw a
 * few quads of baked ground instead. The sky and the weather's odds are
 * the camera's pixel's climate's. One stream at a time, on the current
 * heap.
 */

/*
 * Open the stream on map pixel (px, py), radius chunks round the
 * camera's (engine/scene/stream.h), and fill level for gfx_prepare and
 * gfx_frame. The camera's start: the pixel's middle, at eye height. 0
 * when the world map or the pictures do not read.
 */
int wild_open(int px, int py, int radius, Level *level, float *x, float *y, float *z);
/* The same, the camera's start at world point (wx, wz), in units east and north (a door's step). */
int wild_open_at(double wx, double wz, int radius, Level *level, float *x, float *y, float *z);
void wild_close(void);
/*
 * Updates until every chunk within the radius is in and its lamps cut:
 * before a first frame, under "Loading...", so the walk does not start
 * with seconds of loading a few milliseconds a frame.
 */
void wild_fill(Camera *cam);
/*
 * The town whose pixel holds world point (wx, wz): its region and index
 * in the list, and its own frame's origin in world units (the corner
 * of its block 0, 0: exterior_load_at's frame). 0 for the wilderness.
 */
int wild_location_at(double wx, double wz, int *region, int *index, double *ox, double *oz);
/* Once a frame, before gfx_frame: load and drop chunks round cam, within budget_ms. */
void wild_update(Camera *cam, float budget_ms);
/*
 * 1 when the calendar's season is no longer the stream's: the pictures
 * change. wild_reseason loads the chunks again in the new season's, the
 * whole radius before it returns (a hitch: hold the frame first).
 */
int wild_season_turned(void);
void wild_reseason(Camera *cam);
/*
 * 1 when the meshes read for the session (every climate's variant of
 * every model met) have passed their RAM cap (WRES_MESH_RAM, 10 MB), or
 * the pictures' slots are nearly all taken and a restart would win
 * enough back (wres_crowded, WRES_SLOTS_SPARE). wild_restart drops
 * every chunk and every mesh, gives back every picture's slot nothing
 * holds (wres_reclaim), and loads the whole radius again, its meshes
 * with it: hold the frame first.
 */
int wild_crowded(void);
void wild_restart(Camera *cam);
/* The ground's y at world point (wx, wz): the land, or a town's level. Needs the stream open. */
float wild_ground(double wx, double wz);
/*
 * The town whose pixel holds world point (wx, wz): its rectangle in
 * world units, its blocks, its climate, its type (WORLDMAP_TOWN_CITY
 * ..., worldmap.h). 0 for none.
 */
int wild_town(double wx, double wz, double *x0, double *z0, double *x1, double *z1,
              int *blocks, int *climate, int *type);
/*
 * How good the ground is to walk at world point (wx, wz) of a town, as
 * its block's chunk has it (docs/entities.md): 0 (not walkable: a
 * building, a prop, water, outside a town, or a chunk not loaded) to 15
 * (a road). Cells are 64 units on the town's block grid.
 */
int wild_nav(double wx, double wz);
/* 1 where world point (wx, wz) of a town's blocks has its automap clear, nothing standing there (a building, a prop), outside the walls too (Chunk.clear); 0 elsewhere and on a block
 * still to be read. */
int wild_clear(double wx, double wz);
/*
 * Whether a creature may be put at scene point (x, z) (SpawnSpot.allow): within a town's blocks only where its automap is clear and its ground is no water, as FALL.EXE's
 * spawn_point_town takes only a spot pedestrian_spawn_spot_ok passes (text.c: ground_tile_at not 0, town_map_area_clear), outside the walls too (where townspeople do not walk,
 * wild_nav 0); nowhere on a block still to be read; anywhere outside a town's blocks. Inside a building's shell the land is a floor, out of sight, and creatures were put there,
 * where they could neither see the player nor get out.
 */
int wild_walkable(float x, float z);
/*
 * The ground tile under world point (wx, wz): its record in the ground's
 * TEXTURE archive, 0..63, as FALL.EXE's ground_tile_at gives it (the tile
 * byte's low six bits; region.c 132). WILD_TILE_WATER is water: the sea, a
 * lake, a town's pond or canal. A town block's own tiles where the chunk
 * is one's, else the land's. ground gets the land's world y there (a
 * town's level on a town). -1 when the chunk is not loaded. Cheap: the
 * stream's slots looked through once and one bilinear height; the walk
 * asks once a frame at most.
 */
#define WILD_TILE_WATER 0
int wild_tile(double wx, double wz, float *ground);
/* The map pixel under the camera. */
void wild_here(const Camera *cam, int *px, int *py);

/*
 * 1 where a point of a town's blocks lies outside its walls: the ground tile there is none of the city's (a tile past the archive's records, the wilderness's, which only a walled city's
 * outer blocks carry). People neither appear nor walk there (wild_nav is 0 on it). 0 elsewhere, and where the block is not loaded.
 */
int wild_outside(double wx, double wz);

/*
 * The building a streamed town's model is part of, as FALL.EXE's
 * click_town_scenery takes a model's parent: its block, the block's
 * number in its location's record (TownBuilding.block), and its record,
 * the block's building record (TownBuilding.record, ModelAct.record). 1
 * when model, a scene index (a use ray's hit, InteractHit.model), is part
 * of a building; 0 for the ground, a block's own props and walls, or no
 * stream. The region and town are where the hit is (travel_town_here).
 *
 * The chunk's fill marks each building model (StreamOut.model_tags,
 * stream_model_tag): WILD_TAG_BUILDING, the block shifted by
 * WILD_TAG_BLOCK_SHIFT, the record under it, each at most WILD_TAG_FIELD.
 */
#define WILD_TAG_BUILDING 0x10000u
#define WILD_TAG_BLOCK_SHIFT 8
#define WILD_TAG_FIELD 0xff
int wild_model_building(int model, int *block, int *record);
/*
 * The nearest temple of the stream's loaded town blocks to the world point wx, wz (stream_world's), within reach: its world point in
 * *bx, *bz and 1; 0 when no loaded block within reach has one. The town's hours are rung from it (docs/game-additions.md 65). A walk of
 * the stream's slots: asked once a game hour, never a frame.
 */
int wild_bell_near(double wx, double wz, double reach, double *bx, double *bz);
/* The same for the witches' burning stake a loaded block placed (props.c), which the street stops to watch (docs/game-additions.md 72). */
int wild_pyre_near(double wx, double wz, double reach, double *bx, double *bz);

/*
 * What a town shows of its region's events (docs/game-events.md 7.1): the flags live in the game, the street and the blocks here, which may not include the game, so the game installs a hook
 * (wild_set_mood) that answers for a town by its region and index. A zeroed mood, and 0 back, for an ordinary day, no hook or the switch off: every caller then does exactly what it did.
 */
/*
 * The prop sets (docs/game-events.md 7.3): ARENA2's flats a town's blocks place under its mood, where each belongs (places/props.c). The famine's carts carry sacks; the witch's stake
 * burns, then stands in ash: each its own set.
 */
enum {
    PROPS_PLAGUE_DEAD, PROPS_PLAGUE_HEAPS, PROPS_PLAGUE_FIRES, PROPS_PLAGUE_ASH, PROPS_CARTS, PROPS_FAMINE_CARTS, PROPS_PENS,
    PROPS_GRAVES, PROPS_CROSSES, PROPS_STAKE, PROPS_STAKE_ASH, PROPS_GATE_HEADS, PROPS_STOCKS, PROPS_TEMPLE_CROSSES, PROPS_SETS
};
typedef struct TownMood {
    unsigned char people_percent;  /* of the town's usual day count (people.c's most); 0 is the usual */
    unsigned char armed_percent;   /* of the walkers drawn, how many are armed: the watch or the armoured folk (0: FALL.EXE's 1 guard in 32, no more) */
    unsigned char watch_of_armed;  /* of the armed, how many in 100 are the watch; the rest the armoured folk and the riders */
    unsigned char armoured;        /* 1: the town's three looks of class folk are the two in plate and one of its own (7.2) */
    unsigned char festive;         /* 1: the count may pass the usual, up to PEOPLE_MAX */
    /* How many of each prop set (PROPS_*), the game's count for the event's stage: per block (the street), per outer block (outside the walls), per gate (two heads and a cage where it
     * has an arch), once for the town (the square, the temple). */
    unsigned char props[PROPS_SETS];
    df_u32 seed;                   /* the props' places: from the location and the events' start days */
    short temple_faction;          /* the persecuted temple's faction, 0 for none */
} TownMood;
typedef int (*TownMoodFn)(int region, int index, TownMood *out);
void wild_set_mood(TownMoodFn fn);
/* The town's mood through the hook; 0 (and a zeroed mood) for an ordinary day. */
int wild_mood(int region, int index, TownMood *out);
/* The game's day changed a region's events: the street reads the mood again now (wild_mood_serial moves; people.c compares it). */
void wild_mood_changed(void);
unsigned wild_mood_serial(void);

#endif
