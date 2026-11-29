#ifndef GFALL_STEPS_H
#define GFALL_STEPS_H

/*
 * The player's footsteps: footstep_sounds (src/lifted/click.c 1237..1276), called every frame of play.
 *
 * A step sounds when the player has come more than FOOTSTEP_STRIDE units, on the level, from where the last one
 * sounded, while on the ground; never mounted. Which pair of clips (footstep_sound_ids, 0x187670: six pairs, the
 * two of a pair taken in turn):
 *   - out of doors the land's, or the snow's while it snows (the weather's kind, not the season's ground);
 *   - in a building the wooden floor's;
 *   - in a dungeon the stone's; with the feet in its water and not swimming, the shallow water's; swimming at
 *     the surface, the splash; with the head under, none;
 *   - wading in the land's water (move.h, move_wading), the splash, whatever else holds.
 *
 * The numbers are DAGGER.SND's sound numbers, as play_sound takes them.
 *
 * Not done: a dungeon floor's own sound. FALL.EXE reads a byte of the ARCH3D plane the player stands on
 * (arch3d_plane +4, 0..4, a pair each: stone, wood, land, snow, shallow water); ours keeps no such byte with a
 * mesh's faces, so every dungeon floor is stone (docs/gaps-to-fix.md, for ENGINE).
 */
#define FOOTSTEP_STRIDE 100.0f
/* Ours: a way longer than any frame's walk (a door, a teleport, the stream's origin moved) is a new place to stride from, not a step. */
#define FOOTSTEP_JUMP 1024.0f

enum {
    STEP_STONE,     /* 53, 74: a dungeon's floor. */
    STEP_WOOD,      /* 57, 77: a building's floor. */
    STEP_LAND,      /* 54, 75: out of doors. */
    STEP_SNOW,      /* 55, 76: out of doors while it snows. */
    STEP_SHALLOW,   /* 56, 78: feet in a dungeon's water. */
    STEP_SPLASH,    /* 90, 90: swimming at the surface, and the land's water. */
    STEP_KINDS
};

/* The pair of a place and a state: where is a WHERE_* kind, depth the engine's WATER_* at the body, snowing and wading as said. -1 for no sound (the head under water). */
int footstep_kind(int where, int depth, int snowing, int wading);
/* A kind's clip, its first or its second. */
int footstep_sound(int kind, int second);
/* One frame of play, after the walk: plays a step when one is due. */
void footsteps_frame(void);
/* A place was entered, or the player was put somewhere: the stride starts here. */
void footsteps_reset(void);

#endif
