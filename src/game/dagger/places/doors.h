#ifndef DF_DOORS_H
#define DF_DOORS_H

#include "game/dagger/formats/rdb.h"

/*
 * What can be used in a Daggerfall place, and what moves: the engine's
 * Usable and Mover lists (engine/scene/interact.h), built from the
 * blocks as Daggerfall Unity reads them. Read docs/interact.md.
 *
 * - A dungeon's hinged doors (models whose list letters are DOR, DDR,
 *   NEW or CAV, but not the red brick 72100) swing a quarter turn in
 *   1.5 s, locked by their starting lock; a house's (its door list) the
 *   same, unlocked.
 * - A dungeon's action records: models that slide or turn when used, or
 *   when the one before them in the chain starts. Text, spells, traps
 *   and the like relay the chain and do nothing more yet.
 * - Passages, the faces of a model painted with a door: a building's
 *   (archive 74) from the street into it and from inside back out; a
 *   dungeon's way in (56, the ruins' 331) from outside; its way out (95)
 *   from inside.
 * - People: the people lists of a town and of a house.
 */

/* Usable.what of a passage: where it leads. */
enum {
    DOOR_NONE,
    /* From the street into building tag & 0xff of block tag >> 8. */
    DOOR_ENTER,
    /* From inside a building back to the street. */
    DOOR_LEAVE,
    /* From outside into the place's dungeon. */
    DOOR_DUNGEON,
    /* From the dungeon out to the place. */
    DOOR_EXIT
};

/* Usable.what of a USE_OTHER: a shop's shelf (DaggerfallInterior's furniture by its model's number). */
#define OTHER_SHELF 1
/* A house's chest, cupboard or drawer (DaggerfallInterior's houseContainerObjectGroupIndices); tag is its key's thing (keep.h). */
#define OTHER_CONTAINER 2
/* A dungeon model whose action sets one of the quests' 64 global states (RDB action 31; tag is the state's number, the action's axis byte): used by hand, it is the game's to say. */
#define OTHER_GLOBAL 3
/*
 * A building's ladder (click_interior_model, ladder_climb): the prop model 41409 (block model 414, variant 9) in an interior. Used by hand within DOOR_REACH it teleports the player between the
 * interior's two editor markers (TEXTURE.199 record 21, the ladder's bottom, and 22, its top), to whichever is farther from the player in height; facing and sound unchanged. An interior has no
 * floors of its own: the markers are in the same block.
 */
#define OTHER_LADDER 5
#define LADDER_MODEL 41409u
#define LADDER_BOTTOM_MARKER 21
#define LADDER_TOP_MARKER 22
/* A town's notice board (click_show_building_info: model 417, variant 39, id NOTICE_BOARD_MODEL): used by hand, the game shows the region's news. */
#define OTHER_NOTICE 4
#define NOTICE_BOARD_MODEL 41739u

/* What the place is, so which passages it has. */
enum {
    PLACE_DUNGEON,
    PLACE_TOWN,
    PLACE_INSIDE
};

/* Daggerfall Unity's reach: a door or a lever 128 units (3.2 m), a person 256. */
#define DOOR_REACH 128.0f
#define TALK_REACH 256.0f
/* The use box of a person in a building, a circle round their feet. */
#define PEOPLE_RADIUS 24.0f

typedef struct DoorBuild {
    /* In: the place's models (written as they move), what the file said of each, its block. */
    Instance *inst;
    const ModelAct *act;
    const df_u8 *block;
    int ninst;
    const Flat *flat;
    int nflat;
    /* A dungeon's editor markers and their blocks: a teleport's target may be one. 0 for none. */
    const Marker *mark;
    const df_u8 *mark_block;
    int nmark;
    int place;
    /*
     * The place's key (docs/interact.md, State that outlives a load):
     * each mover's Mover.key is this and its thing, (its block << 24)
     * and its record's offset in the block's file (an RMB model, which
     * has none: 0x800000 and its index). 0 keys nothing.
     */
    df_u32 keep_place;
    /* Out, with room for cap of each. */
    Usable *use;
    int nuse;
    int use_cap;
    Mover *mover;
    int nmover;
    int mover_cap;
} DoorBuild;

/*
 * Fill b->use and b->mover from the place, after its flats are final
 * (they are used by index). Returns 1; 0 when out of memory for the
 * work list. The movers' start poses are taken (mover_init).
 */
int doors_build(DoorBuild *b);

/*
 * Where to stand to come out of passage u: d units out from its face
 * along its normal, eye above its foot, facing out. yaw as Camera.yaw.
 */
void doors_landing(const Usable *u, float d, float eye,
                   float *x, float *y, float *z, float *yaw);

/* An entity with ENT_USABLE as the Usable a game's handler knows (kind, what, tag and label from Entity.use; the box round the feet): the person a use ray took. */
struct Entity;
void doors_entity_usable(const struct Entity *e, Usable *out);

#endif
