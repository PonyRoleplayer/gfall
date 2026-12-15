#ifndef ENG_LAND_H
#define ENG_LAND_H

#include "engine/assets/mesh.h"
#include "engine/scene/stream.h"

/*
 * The land of a streamed world: its height, its ground tiles and its
 * meshes, a chunk at a time (docs/world.md, The land). The game says
 * how high the land stands at a point (LandRules.height); the engine
 * lays it out over the stream's chunks so any two chunks agree where
 * they meet.
 *
 * A chunk (STREAM_CHUNK, 4096 units a side) is a grid of LAND_CELLS x
 * LAND_CELLS cells, heights at their corners, bilinear inside a cell; and
 * LAND_TILES x LAND_TILES ground tiles, each a byte: the record of its
 * picture in the land's tile set (LAND_RECORD), turned (LAND_TURN) and
 * flipped (LAND_FLIP). A tile's picture is LAND_TILE_TEXELS across, and
 * repeats.
 *
 * Tiles come from materials at the tile corners. The game may give the
 * material (LandRules.material); else the engine's rule names four by
 * height and noise: water at or under the sea, shore along it and in
 * patches, grass, and rock on a few high patches. The four corners make
 * a tile: their mean material is its ring, their low bits its shape, and
 * a marching table of the game's (land_march) picks the transition
 * record, turned and flipped to the shape. With no table, a tile is the
 * record of its ring: one picture a material, no transitions.
 *
 * Flats are level rectangles (a town, a camp): the land is their level
 * on them and eases back to the natural land over LandRules.blend units.
 *
 * Plain C, no Glide: hostcheck runs it. Load time only, not a frame.
 */

#define LAND_CELL 1024
#define LAND_CELLS 4
#define LAND_TILES 16
#define LAND_TILE 256
/* A chunk's side: the stream's (checked in land.c). */
#define LAND_CHUNK (LAND_CELLS * LAND_CELL)
/* A tile picture's texels across one tile. */
#define LAND_TILE_TEXELS 64
/* A tile byte. */
#define LAND_RECORD 0x3f
#define LAND_TURN 0x40
#define LAND_FLIP 0x80
#define LAND_RECORDS 64
/* The marching table: 16 shapes a ring, 4 rings. */
#define LAND_SHAPES 16
#define LAND_RINGS 4
#define LAND_MARCH (LAND_SHAPES * LAND_RINGS)
/* A flat eases back to the land over this many units unless the rules say. */
#define LAND_BLEND 4096.0

/* The default rule's materials, low land to high. */
enum {
    LAND_WATER,
    LAND_SHORE,
    LAND_GRASS,
    LAND_ROCK,
    LAND_MATERIALS
};

/* A level rectangle in world units, x east, z north, at world y. */
typedef struct LandFlat {
    double x0, z0, x1, z1;
    float y;
} LandFlat;

typedef struct LandRules {
    /* The natural land's world y at a world point, no flat in it. Required. */
    float (*height)(void *user, double wx, double wz);
    /* The material at world tile corner (tx, tz), the land there standing at world y. 0: the engine's rule (land_material). */
    int (*material)(void *user, int tx, int tz, float y);
    /* Corner materials to a tile byte, LAND_MARCH entries (land_march). 0: each tile its ring's record. */
    const df_u8 *march;
    /* The engine's rule: water at or under sea_y; shore up to shore_y, its line ragged by shore_ragged either way. */
    float sea_y;
    float shore_y;
    float shore_ragged;
    /* A flat eases back over this many units; 0 is LAND_BLEND. */
    double blend;
    void *user;
} LandRules;

typedef struct LandChunk {
    int cx;
    int cz;
    /* World y at the grid, [z][x], z north from the chunk's south edge, LAND_CELL apart. */
    float y[LAND_CELLS + 1][LAND_CELLS + 1];
    /* tiles[row * LAND_TILES + col], row 0 the north edge. */
    df_u8 tiles[LAND_TILES * LAND_TILES];
    /* Bit z * LAND_CELLS + x: the cell lies under a flat, whose own ground the game draws there. */
    unsigned int covered;
} LandChunk;

/* Tools for a game's height and material: a hash, gradient noise 0..1 about 0.5, Catmull-Rom over a grid. */
df_u32 land_hash(int x, int z, df_u32 seed);
float land_noise(double x, double z, df_u32 seed);
/* Catmull-Rom at a world point over a grid whose samples sit at (i + off) * step, read by sample. */
float land_bicubic(double wx, double wz, double step, double off, float (*sample)(void *user, int gx, int gz), void *user);

/* The engine's material rule. */
int land_material(const LandRules *r, int tx, int tz, float y);
/*
 * A marching table from a tile set's records: for each ring, the solid
 * records it runs from and to, the first of its three transition records
 * (an edge, an inner corner, an outer corner, in that order in the set),
 * its saddle record, and whether its transitions are drawn the other way
 * round (the higher material outside).
 */
typedef struct LandRing {
    int start;
    int end;
    int shape;
    int saddle;
    int reverse;
} LandRing;
void land_march(df_u8 table[LAND_MARCH], const LandRing rings[LAND_RINGS]);

/* The land's world y at a world point, the flats eased in. */
float land_y(const LandRules *r, double wx, double wz, const LandFlat *flat, int nflat);
/* A flat's level: the mean of the natural land over its rectangle, 9 x 9 points. */
float land_level(const LandRules *r, double x0, double z0, double x1, double z1);
/* Chunk (cx, cz)'s heights and tiles, the flats that reach it eased in. */
void land_chunk(LandChunk *t, const LandRules *r, int cx, int cz, const LandFlat *flat, int nflat);
/* World y at a point of the chunk, its own frame (0..LAND_CHUNK), bilinear in its cell. */
float land_height_in(const LandChunk *t, float lx, float lz);
/* How steep the chunk is at a point: rise over run, the larger of the two axes'. */
float land_slope_in(const LandChunk *t, float lx, float lz);
/* The tile byte under a point of the chunk's frame. */
int land_tile_in(const LandChunk *t, float lx, float lz);

/*
 * The near ground: the cells not under a flat as quads of their tiles,
 * as few as the tiles allow, each corner bilinear in its cell so no edge
 * cracks against a neighbour; triangles grouped by picture. slot_of
 * gives a tile record's picture slot (-1: not drawn). On the current
 * heap; 0 when every cell is a flat's.
 */
Mesh *land_near_mesh(const LandChunk *t, int (*slot_of)(int record, void *user), void *user);
/*
 * The far ground: 2 x 2 quads under one picture of the chunk (slot, side
 * texels across the chunk), and a skirt hung under each edge, so a
 * finer neighbour's edge never shows a gap. 0 when every cell is a flat's.
 */
Mesh *land_far_mesh(const LandChunk *t, int slot, int side);

#endif
