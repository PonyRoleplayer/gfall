#ifndef DAGGER_PLACES_WILD_INTERNAL_H
#define DAGGER_PLACES_WILD_INTERNAL_H

/*
 * What wild.c, wildland.c, wildtown.c and wildflora.c share: a chunk and its limits, the streamed world's state, and the calls between the four. Names that begin with wl_ are this
 * family's own; the streamed world's interface is wild.h.
 */
#include "game/dagger/places/wild.h"
#include "game/dagger/formats/bind.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/tables/forecast.h"
#include "game/dagger/formats/rmb.h"
#include "game/dagger/formats/skyfile.h"
#include "game/dagger/places/people.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/tables/swaps.h"
#include "game/dagger/places/terrain.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/places/wres.h"
#include "engine/assets/loader.h"
#include "engine/assets/vfs.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/core/prof.h"
#include "engine/gfx/mip.h"
#include "engine/scene/clock.h"
#include "engine/scene/stream.h"
#include "engine/scene/light.h"

#define PAL_NAME "ART_PAL.COL"
/* The ground archive's grass (Daggerfall Unity's tile ids: 0 water, 1 dirt, 2 grass, 3 stone). */
#define REC_GRASS 2
/* A ground tile byte's record: its low six bits (the next two turn and flip it). */
#define WILD_TILE_RECORD 0x3f
/* Where an RMB's 16 x 16 ground tiles start (rmb.c's FLD_GROUND), and its 64 x 64 automap. */
#define RMB_GROUND 1739
#define RMB_AUTOMAP 2251
/*
 * A block's automap: WILD_CELLS cells a side, each WILD_CELL_UNITS across, row 0 north; WILD_TILE_CELLS of them a side of one of its TERRAIN_TILES x TERRAIN_TILES ground tiles
 * (WILD_CELL_TILE: the tile a cell lies on, an index into Chunk.tiles).
 */
#define WILD_CELLS 64
#define WILD_CELL_UNITS (STREAM_CHUNK / WILD_CELLS)
#define WILD_TILE_CELLS (WILD_CELLS / TERRAIN_TILES)
#define WILD_CELL_TILE(row, col) (((row) / WILD_TILE_CELLS) * TERRAIN_TILES + (col) / WILD_TILE_CELLS)
/* Chunk.clear: the automap's cells a bit each, WILD_CLEAR_BITS to a byte. */
#define WILD_CLEAR_BITS 8
#define WILD_CLEAR_BYTES (WILD_CELLS * WILD_CELLS / WILD_CLEAR_BITS)
#define WILD_CLEAR_AT(clear, cell) (((clear)[(cell) / WILD_CLEAR_BITS] >> ((cell) % WILD_CLEAR_BITS)) & 1)
#define FAMILIES 4
/* The eye above the ground at the start: the walker's. */
#define START_EYE 68.4f
/* TEXTURE.210, the flats that give light; their lamp's radius outdoors (docs/daylight.md). */
#define LIGHT_FLATS 210
#define LAMP_RADIUS 160.0f
/* Frames a second of an animated flat: flames, and everything else (docs/sprites.md). */
#define FLAME_RATE 12
#define FLAT_RATE 5
/* What one chunk can hold: the largest RMB block (167 models, 74 flats, 8 lamps) and its wilderness. */
#define CAP_MODELS 192
/* A chunk's flats and its flora (FLORA_MAX), together: 121 slots of them, 40 bytes each, about 1.3 MB. */
#define CAP_SPRITES 272
#define CAP_LIGHTS 16
#define CAP_EMITTERS 80
#define CAP_USABLES 128
#define CAP_MOVERS 8
/* Models a block names at most (167 in the largest, ground included). */
#define CHUNK_MESHES 192
/* The town's two authored gate poses, with daylight from 06:00 to 18:00. */
#define GATE_OPEN_MESH 446u
#define GATE_CLOSED_MESH 447u
#define GATE_OPEN_MINUTE (6 * 60)
#define GATE_CLOSE_MINUTE (18 * 60)
/* Towns whose ground eases into one chunk at most: its pixel's and its neighbours'. */
#define CHUNK_FLATS 9
/*
 * Flora (docs/streaming.md, Flora): Daggerfall Unity's rules and chances,
 * one plant a tile at most, FLORA_MAX a chunk, drawn within FLORA_SIGHT of
 * the camera; kept FLORA_CLEAR off a town, off ground steeper than 50
 * degrees, and off the beach. When more than FLORA_MAX would stand, the
 * lowest ranks stand, so a full chunk is thinned evenly, not cut off at a
 * row. The console's floradensity draws its percent of them by rank, all
 * near the camera and fewer toward the sight's edge (scene.c,
 * sprite_in_sight).
 */
#define FLORA_MAX 192
#define FLORA_DENSITY 1.0f
/* Tiles a chunk has: the most plants that could stand on it, one a tile. */
#define FLORA_TILES (TERRAIN_TILES * TERRAIN_TILES)
/* Ranks run 0..255 (Flat.thin). */
#define FLORA_RANKS 256
#define FLORA_SIGHT 3072
#define FLORA_CLEAR 1024.0
#define FLORA_STEEP 1.19f
/* Pictures one chunk holds at most. */
#define CHUNK_PICS 256
/* Locations whose records are kept, the most recently met. */
#define DUN_CACHE 8
/* RAM caps: TEXTURE files kept whole, pictures nothing holds (wres). */
#define FILE_RAM (4u * 1024u * 1024u)

/* What one chunk owns, in its own heap. */
typedef struct Chunk {
    MemHeap *heap;
    df_u16 pics[CHUNK_PICS];
    int npics;
    /*
     * A settlement's block: its townspeople's clothes, held and read with
     * its pictures (people_slots), so the first of its chunks to come in
     * range reads them under the budget, far off. Its location's type.
     */
    df_u16 folk[PEOPLE_SLOTS];
    int nfolk;
    int town_type;
    /* Its location's block: the location, the block's number in its record, where its corner falls. */
    int has_block;
    const Dungeon *dun;
    int block;
    float bx;
    float bz;
    int family;
    Block *blk;
    /* Where the block's models start in the slot. */
    int rest;
    /* The block's 16 x 16 ground tiles, for its far picture. */
    df_u8 tiles[256];
    /* 1 for each of those tiles that is no tile of the city's: the wilderness outside its walls (see block_bytes). */
    df_u8 outside[256];
    /*
     * Where townspeople may walk on the block (docs/entities.md): its
     * 64 x 64 cells of 64 units, row 0 north, each a weight 0..15 (0 not
     * walkable). 0 until the block's bytes are read.
     */
    df_u8 *nav;
    /*
     * The same cells, a bit each (WILD_CLEAR_BYTES): 1 where the automap is clear, nothing standing there, outside the walls too. FALL.EXE's town map
     * (town_map_area_clear), which a creature's spot asks (wild_walkable). 0 until the block's bytes are read.
     */
    df_u8 *clear;
    /* The ARCH3D ids its models use, parsed into the cache one a call; where the steps have got to. */
    df_u32 ids[CHUNK_MESHES];
    int nids;
    int at;
    Mesh *gate[2]; /* Closed, open. Both poses' pictures stay held by this chunk. */
    /* The block's ground baked for the far ground (a dynamic picture), and its slot; -1 for none. */
    int far_slot;
    /* The towns whose ground eases into the chunk, and the chunk's land under them. */
    TerrainFlat flats[CHUNK_FLATS];
    int nflats;
    TerrainChunk land;
    /* The land's tiles' family (its pixel's climate's), and its far picture's slot (-1 none). */
    int land_family;
    int land_slot;
    /* The block's level: its ground and everything on it is raised to this world y. */
    float town_y;
    /* The flora to stand: where (the chunk's frame, its base), and which picture of the nature archive. */
    float flora[FLORA_MAX][3];
    df_u8 flora_rec[FLORA_MAX];
    df_u8 flora_thin[FLORA_MAX];
    int nflora;
    int nature;
    /* Its town's mood as the block is read (docs/game-events.md 7.1): the props it places (props.c); and the persecuted temple's place in the block, when the block has it. */
    TownMood mood;
    int temple_found;
    float temple_x, temple_z;
    /* The block's first temple of any god, where the hours are rung from (docs/game-additions.md 65, wild_bell_near), as its outside is placed in the block. */
    int bell_found;
    float bell_x, bell_z;
    /* The witches' burning stake this block placed (props.c), where the street gathers to watch it (docs/game-additions.md 72, wild_pyre_near). */
    int pyre_found;
    float pyre_x, pyre_z;
} Chunk;

typedef struct DunEnt {
    int region;
    int index;
    int stamp;
    Dungeon dun;
    /* Its level (scaled, terrain_level over its rectangle), worked out the first time it is asked. */
    float level;
    int have_level;
} DunEnt;

/* The four climate families' texture sets, in the order the ground archives are kept. */
extern const int wl_family[FAMILIES];
extern Palette wl_pal;
extern int wl_winter;
extern Bsa *wl_blocks;
extern Bsa *wl_arch;

/* wildland.c. */
int wl_gather_flats(int cx, int cz, TerrainFlat *out);
void wl_hold(Chunk *c, int slot);
int wl_start_chunk(int cx, int cz, StreamOut *out);
void wl_place_near(Chunk *c, StreamOut *out);
void wl_place_far(Chunk *c, StreamOut *out);
int wl_next_tile(Chunk *c);

/* wildtown.c. */
int wl_family_index(int family);
int wl_town_flat(int px, int py, TerrainFlat *f, const Dungeon **dun);
int wl_gate_mesh_id(df_u32 id);
int wl_gates_open(void);
int wl_list_meshes(Chunk *c);
int wl_next_mesh(Chunk *c);
int wl_read_block(Chunk *c, int cx, int cz);
int wl_next_picture(Chunk *c);
void wl_hold_flats(Chunk *c);
void wl_place_rest(Chunk *c, StreamOut *out);
void wl_place_flats(Chunk *c, StreamOut *out);
void wl_place_doors(Chunk *c, StreamOut *out);
/* A location's size in blocks. */
void wl_location_size(const Dungeon *dun, int *w, int *h);
/* One flat placed as the block's own are (its picture read): src in the block's frame, its point its base, or with hang its top (a cage under an arch). 1 when it stood. */
int wl_place_one(Chunk *c, StreamOut *out, const Flat *src, int hang);

/* props.c: the props of the town's events (docs/game-events.md 7.3, 7.4). The pictures of the sets the mood shows held, then the props placed after the block's own flats. */
void wl_props_hold(Chunk *c);
void wl_props_place(Chunk *c, StreamOut *out);

/* wildflora.c. */
/* The climate id of the map pixel chunk cx, cz falls in: its flora's and its block's own trees' (their nature archive). */
int wl_chunk_climate(int cx, int cz);
/* The rank of the plant on world tile tx, tz (Flat.thin): the console's density draws the lowest ranks; even over 0..255. */
df_u8 wl_flora_rank(int tx, int tz);
void wl_plan_flora(Chunk *c, int cx, int cz);
void wl_place_flora(Chunk *c, StreamOut *out);

#endif
