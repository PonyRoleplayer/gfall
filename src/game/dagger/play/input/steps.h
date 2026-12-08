#ifndef GFALL_STEPS_H
#define GFALL_STEPS_H
#include "game/dagger/tables/settings.h"

/*
 * The player's footsteps: footstep_sounds (src/lifted/click.c 1237..1276), called every frame of play.
 *
 * A step sounds when the player has come more than FOOTSTEP_STRIDE units, on the level, from where the last one
 * sounded, while on the ground; never mounted. Which pair of clips (footstep_sound_ids, 0x187670: six pairs, the
 * two of a pair taken in turn):
 *   - out of doors the land's, or the snow's while it snows (the weather's kind, not the season's ground);
 *   - in a building the wooden floor's;
 *   - in a dungeon the floor's own, a byte of the ARCH3D plane the player stands on (the body's surface, 0..4,
 *     in the order of the kinds below: stone on all but a few wooden and earthen floors); with the feet in its
 *     water and not swimming, the shallow water's; swimming at the surface, the splash; with the head under, none;
 *   - wading in the land's water (move.h, move_wading), the splash, whatever else holds.
 *
 * The numbers are DAGGER.SND's sound numbers, as play_sound takes them.
 */
#define FOOTSTEP_STRIDE 100.0f
/* Ours: a way longer than any frame's walk (a door, a teleport, the stream's origin moved) is a new place to stride from, not a step. */
#define FOOTSTEP_JUMP GSF(FOOTSTEP_JUMP)

enum {
    /* The first five are also a dungeon floor's kinds, in FALL.EXE's order (the plane's byte, click.c 1262). */
    STEP_STONE,     /* 53, 74: a dungeon's floor. */
    STEP_WOOD,      /* 57, 77: a building's floor, a dungeon's wooden one. */
    STEP_LAND,      /* 54, 75: out of doors, a dungeon's earthen floor. */
    STEP_SNOW,      /* 55, 76: out of doors while it snows. */
    STEP_SHALLOW,   /* 56, 78: feet in a dungeon's water. */
    STEP_SPLASH,    /* 90, 90: swimming at the surface, and the land's water. */
    STEP_KINDS
};

/* The pair of a place and a state: where is a WHERE_* kind, surface the floor's kind under the body (a dungeon's; one past the last counts as stone, as in the original), depth the
 * engine's WATER_* at the body, snowing and wading as said. -1 for no sound (the head under water). */
int footstep_kind(int where, int surface, int depth, int snowing, int wading);
/* A kind's clip, its first or its second. */
int footstep_sound(int kind, int second);
/* One frame of play, after the walk: plays a step when one is due. */
void footsteps_frame(void);
/* A place was entered, or the player was put somewhere: the stride starts here. */
void footsteps_reset(void);

#endif
