#ifndef DAGGER_PLACES_WORLD_INTERNAL_H
#define DAGGER_PLACES_WORLD_INTERNAL_H

/*
 * What world.c, worldpics.c, worldblocks.c, worldfoes.c and worldlights.c share: the World itself, its limits, and the calls between the five. Names that begin with wld_ are this
 * family's own; the place's interface is world.h.
 */
#include "game/dagger/places/world.h"
#include "game/dagger/formats/bind.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/places/town.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/formats/rmb.h"
#include "game/dagger/formats/skyfile.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/tables/swaps.h"
#include "game/dagger/tables/forecast.h"
#include "game/dagger/formats/texture.h"
#include "engine/scene/light.h"
#include "engine/assets/loader.h"
#include "engine/assets/vfs.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/core/prof.h"
#include "engine/scene/ent.h"
#include "engine/scene/interact.h"
#include "engine/scene/walker.h"
#include "engine/gfx/texcache.h"
#include "engine/scene/clock.h"

#define PAL_NAME "ART_PAL.COL"
#define TILE 2048
#define RMB_TILE 4096
/* Family + 2 is the ground archive: 002, 102, 302, 402. */
#define TEX_SET_GROUND 2
#define START_RECORD 10
#define ENTER_RECORD 8
#define MAX_IMAGES 512
/* TEXTURE.210: the flats that give light, flames among them. */
#define LIGHT_FLATS 210
#define MAX_FILES 96
/* Buildings plus one ground patch per 512-unit square. 8192 is the cap. */
#define MAX_MODELS 8192
#define MAX_FLATS 8192
#define MAX_LIGHTS 8192
#define MAX_EMITTERS 2048
/* Doors, passages, levers and people; and what moves. */
#define MAX_USABLES 2048
#define MAX_MOVERS 1024
/* Editor marker 8 in a house: where a visitor stands on coming in. */
#define ENTER_RECORD 8
/* Interiors have no light records: each light flat is one, as outdoors (add_lamps). */
/* A dungeon's creature markers that place one; the hold has 4. */
#define MAX_FOES 1024
/* The player's level the random markers draw for: no player yet. */
#define FOE_LEVEL 1
/*
 * EnemyBasics' frame rates: walking 6 a second, flying 10, standing 4.
 * A creature with no standing pictures stands in its walking ones.
 */
#define FOE_MOVE_RATE 6
#define FOE_FLY_RATE 10
#define FOE_IDLE_RATE 4
/*
 * DFU's AlignControllerToGround: a ray from 0.2 m above the marker, 3 m
 * down (8 and 120 units), and the body's feet where it meets a floor.
 */
#define FOE_RAY_UP 8.0f
#define FOE_RAY_LEN 120.0f

struct World {
    Instance *inst;
    /* Beside inst: what the file said of each model, and the block it came from. */
    ModelAct *act;
    df_u8 *blk;
    Bound *bounds;
    Span *spans;
    int ninst;
    int nspans;
    int ntris;
    Flat *flat;
    int nflat;
    Light *light;
    int nlight;
    int neditor;
    Image *images[MAX_IMAGES];
    df_u16 key_file[MAX_IMAGES];
    df_u16 key_image[MAX_IMAGES];
    /* 1 for an animated record's sheet of frames: built padded, not padded again. */
    df_u8 sheet[MAX_IMAGES];
    /* cutout: a sprite uses it, so it uploads with alpha. wall: a model face does. */
    df_u8 cutout[MAX_IMAGES];
    df_u8 wall[MAX_IMAGES];
    /* A town's window pictures, lit at night (swap_window). */
    df_u8 glass[MAX_IMAGES];
    int nglass;
    int nimages;
    int files[MAX_FILES];
    int nfiles;
    Palette pal;
    float minx, miny, minz;
    float maxx, maxy, maxz;
    float start_x, start_y, start_z;
    float start_yaw, start_pitch;
    int have_start;
    float fall_x, fall_y, fall_z;
    int have_fall;
    /* Climate family, and the five archives for keys 119, 120, 122, 123, 124. */
    /* Its pictures' table: a dungeon's remap, or a town's climate family (tex.family). */
    SwapDungeon tex;
    /* An RMB place: under the sky, lit by the hour, its lamps the lights. */
    int outdoor;
    Sky sky;
    /* Its music and ambience, and the flats that make a sound (docs/sound.md). */
    Soundscape scape;
    Emitter *emit;
    int nemit;
    /* PLACE_*: a dungeon, a town, the inside of one of a town's buildings. */
    int place;
    /* The season it was built in (CLOCK_*): a town's pictures and sky are that season's. */
    int season;
    /* Flats stand on their file point (RMB, outside or in), not about it (RDB). */
    int base_flats;
    /* What can be used and what moves (docs/interact.md). */
    Usable *use;
    int nuse;
    Mover *mover;
    int nmover;
    /* Inside: the editor markers, the access restriction points, and what the building is. */
    Marker *mark;
    int nmark;
    RmbRestriction *restriction;
    int nrestriction;
    int building;
    int faction;
    /*
     * A dungeon's creatures: where each marker stands and its kind, as
     * the blocks are read; then, once their pictures are in the table,
     * an entity each (docs/entities.md).
     */
    struct Foe *foe;
    int nfoe;
    /*
     * A dungeon's water (docs/water.md): each block's level (world y),
     * read from its start marker as the blocks come; then the wet parts
     * of each block as rectangles.
     */
    float block_water[DUN_MAX_BLOCKS];
    df_u8 block_wet[DUN_MAX_BLOCKS];
    int block_gx[DUN_MAX_BLOCKS];
    int block_gz[DUN_MAX_BLOCKS];
    /* Each block's special flag (enemy_block_special): a castle's palace block when not 0. */
    df_u8 block_special[DUN_MAX_BLOCKS];
    /* How many blocks those arrays hold: the dungeon record's. */
    int block_count;
    /* The dungeon's noises as the soundscape was made, kept while they are silenced (world_set_noises). */
    int noises;
    Water *water;
    int nwater;
    /* A dungeon's editor markers, every block's, and their blocks: teleports' targets. */
    Marker *dmark;
    df_u8 *dmark_blk;
    int ndmark;
    /* A building's people (RMB people records, a game's too): static usable entities, a range the registry draws, solves and uses (docs/entities.md, The registry); made as the pictures are placed. */
#define PEOPLE_MAX 48
    Entity pers[PEOPLE_MAX];
    int npers;
    /* The building being built (RMB block and record), -1 for neither: what the hooks are told. */
    int in_block, in_record, in_region, in_index;
    Entity *ent;
    df_i16 *ent_kind;
    df_u8 *ent_passive;
    /* FOE_*: its pictures still to read, read and drawn, or one did not read. */
    df_u8 *ent_state;
    int nent;
    /* Its key's place word (keep_place): 0 keeps nothing. */
    df_u32 keep_place;
};

enum {
    FOE_PENDING,
    FOE_READY,
    FOE_FAILED,
    /* Dead when the place was left (keep.c): never read, never drawn. */
    FOE_DEAD
};

typedef struct Foe {
    float x, y, z;
    /* Its key's thing: (its block << 24) | its marker's offset in the block's file. */
    df_u32 thing;
    df_i16 kind;
    df_u8 female;
    df_u8 passive;
} Foe;

/* world.c. */
void wld_why(const char *text);
void wld_why_tex(int file, int image);

/* worldpics.c. */
int wld_find_slot(const World *world, df_u16 file, df_u16 image);
int wld_add_file(World *world, int file);
int wld_flat_extent(int pixels, int scale);
Image *wld_load_frame(int file, int image, int frame);
int wld_place_image(World *world, int file, int image, int cutout, int *slot_out);
int wld_build_tex_table(World *world, const Dungeon *hold);
int wld_make_sheet(World *world, int slot, int file, int image);
int wld_paint(World *world);
void wld_finish_images(World *world);
void wld_mark_glass(World *world);

/* worldblocks.c. */
void wld_shift_block(Block *block, int gx, int gz, int tile);
int wld_append_block(World *world, Block *block, int index);
void wld_note_start(World *world, const Block *block);
void wld_note_fall(World *world, const Block *block);
int wld_note_marks(World *world, const Block *block, int b);
void wld_measure(World *world);
int wld_add_doors(World *world);
void wld_note_inside_start(World *world);

/* worldfoes.c. */
int wld_note_foes(World *world, const Block *block, int b);
int wld_foe_floor(const World *world, float x, float y, float z, float *floor_y);
int wld_add_foes(World *world);
void wld_run_entity_hooks(World *world);

/* worldlights.c. */
int wld_add_water(World *world, int nblocks);
void wld_flame_lights(World *world);
void wld_add_emitters(World *world);
void wld_add_lamps(World *world);

#endif
