#ifndef ENG_WORLD_H
#define ENG_WORLD_H

#include "engine/assets/level.h"
#include "engine/core/mem.h"
#include "engine/gfx/camera.h"
#include "engine/scene/stream.h"
#include "engine/world/land.h"
#include "engine/world/picpool.h"

/*
 * A world streamed round the camera (docs/world.md): the land a chunk
 * at a time (land.h), its ground near and far, its flora, and whatever
 * the game puts on a chunk of its own (a town, a camp), over the
 * engine's stream (stream.h) and a picture pool (picpool.h). One world
 * at a time, on the current heap.
 *
 * What the game gives (WorldSource): the land's rules (its height, its
 * materials, its tiles' marching table), the picture key of a land tile
 * in a chunk (a climate's set, a season's), the flats that reach a chunk,
 * which plant stands on a tile, and the game's own part of a chunk, in
 * steps, after the engine's. What the engine does: a chunk's land, its
 * near ground (the tiles) and its far ground (one picture baked from the
 * tiles), its flora placed by rank under a cap, the pictures held and
 * read a piece a step, the origin moved, the lamps' pools cut (light.h's
 * stream), pictures past their RAM cap freed.
 *
 * A chunk's steps (each a call, under the frame's budget): its land; its
 * near ground, holding its tile pictures; its pictures read a piece a
 * step; its far ground baked; its flora planned and its pictures read;
 * the flora placed; then the game's steps. The engine's models of a chunk
 * are its near ground and its far ground, first in the slot; the game's
 * come after them, with the rest (StreamOut).
 */

/* A chunk's flora at most, and the flats that reach a chunk at most. */
#define WORLD_FLORA 192
#define WORLD_FLATS 9
/* The engine's own share of a chunk's slot: one near and one far ground model. */
#define WORLD_GROUND_MODELS 2
/* A far chunk's ground picture: texels a side, each tile this many a side. */
#define WORLD_FAR_SIDE 128
#define WORLD_FAR_TILE (WORLD_FAR_SIDE / LAND_TILES)
/* A world's pictures a chunk holds at most (its tiles and its flora). */
#define WORLD_CHUNK_PICS 256

/* What the game's part of a chunk is given (WorldSource.fill). */
typedef struct WorldChunk {
    int cx;
    int cz;
    /* The chunk's land and the flats that reach it. */
    const LandChunk *land;
    const LandFlat *flats;
    int nflats;
    /* The chunk's own heap: what the game allocates for it here goes with it. */
    MemHeap *heap;
    /* The game's: its state for the chunk (handed to drop) and its step, 0 on the first call. */
    void *data;
    int step;
} WorldChunk;

typedef struct WorldSource {
    LandRules land;
    /* The picture key of land tile record (0..LAND_RECORDS-1) in chunk (cx, cz): a wall of the pool. Required. */
    df_u32 (*tile_key)(void *user, int cx, int cz, int record);
    /* The flats that reach chunk (cx, cz), at most cap. May be 0: no flats. */
    int (*flats)(void *user, int cx, int cz, LandFlat *out, int cap);
    /*
     * The plant on world tile (tx, tz), a tile byte tile of the land, its
     * ground at y and slope (rise over run): 1 and its picture key (a
     * sprite of the pool) when one may stand, its rank 0..255 in *rank (the
     * lowest stand when a chunk has more than its cap; Flat.thin). May be 0:
     * no flora.
     */
    int (*plant)(void *user, int tx, int tz, int tile, float y, float slope, df_u32 *key, int *rank);
    /* The game's part of a chunk, in steps: 1 when it is done. May be 0. */
    int (*fill)(void *user, StreamOut *out, WorldChunk *chunk);
    /* The chunk goes: the game's data, before the chunk's heap does. May be 0. */
    void (*drop)(void *user, WorldChunk *chunk);
    /* The origin moved: what the game keeps in local units moves by -dx, -dz. May be 0. */
    void (*shift)(void *user, float dx, float dz);
    /* A chunk is in the scene (loaded 1) or went (0): slot is its stream slot. May be 0. */
    void (*changed)(void *user, int slot, int loaded);
    /*
     * world_restart: every chunk has been dropped and the pool is about to
     * give back each slot nothing holds. Let go of every slot number kept
     * without holding it (a cache of meshes chunks share, painted with
     * slots), or picpool_hold what must keep its number. May be 0.
     */
    void (*restart)(void *user);
    void *user;
    /* What the game's part may add to a chunk's slot, besides the engine's ground and flora. */
    StreamCaps caps;
    /* Flora: at most flora_max a chunk (WORLD_FLORA if 0 or more), drawn within flora_sight units (0: any). */
    int flora_max;
    float flora_sight;
    /* None within flora_clear units of a flat, on ground steeper than flora_steep (rise over run; 0: any), or under the shore (LandRules.shore_y). */
    float flora_clear;
    float flora_steep;
} WorldSource;

/*
 * Open the world round world point (wx, wz) (units east and north of the
 * world's corner, both at least 0), radius chunks (1..STREAM_RADIUS_MAX),
 * filling level for gfx_prepare and gfx_frame (level->palette is the
 * game's, set before: the far ground is baked through it). The point's
 * place in the local frame comes back in *x, *z (its height:
 * world_ground). 0 when out of memory.
 */
int world_open(const WorldSource *src, const PicSource *pics, Level *level, double wx, double wz, int radius, float *x, float *z);
void world_close(void);
int world_active(void);
/* Once a frame, before gfx_frame: load and drop chunks round cam, within budget_ms; the lamps' pools; pictures past their RAM cap. */
void world_update(Camera *cam, float budget_ms);
/* Until every chunk within the radius is in: before a first frame, under a loading screen. */
void world_fill(Camera *cam);
/* Every chunk again (the season turned: the game's tile_key answers otherwise now), the whole radius before it returns. */
void world_reload(Camera *cam);
/*
 * 1 when the pictures' slots are nearly all taken and a restart would win
 * enough back; world_restart does it (hold the frame first): every chunk
 * dropped, the game's restart, the slots nothing holds given back, the
 * radius read again.
 */
int world_crowded(void);
void world_restart(Camera *cam);

/* The land's world y at a world point, its flats eased in. Needs the world open. */
float world_ground(double wx, double wz);
/* The land's tile byte under a world point, its height in *ground: -1 when its chunk is not loaded. */
int world_tile(double wx, double wz, float *ground);
/* A loaded chunk's land and the game's data for it; 0 when it is not loaded. */
const LandChunk *world_land(int cx, int cz);
void *world_chunk_data(int cx, int cz);
/* The chunks loaded, the flora standing in them, the pictures the world holds. */
void world_stats(int *chunks, int *flora, int *pictures);

#endif
