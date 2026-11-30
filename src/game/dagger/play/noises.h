#ifndef GFALL_NOISES_H
#define GFALL_NOISES_H

/*
 * The game's own noises now and then, and the horse's clop: what FALL.EXE rolls every frame in ambient_outdoor_sounds (click.c 1509..1545), player_movement_update
 * (intrface.c 674..677) and player_horse_sounds (intrface.c 680). The decomp's docs/sound-and-music.md, sections 5 and 6, has each with its file line.
 *
 * FALL.EXE gives each a chance in 32768 a frame. Ours turns the chance into time, as the animals' flats have it: a noise is due NOISE_*_EVERY seconds apart on average (the chance at
 * FALL.EXE's 20 frames a second), each wait drawn between NOISE_WAIT_LEAST and NOISE_WAIT_MOST hundredths of that, and whether it may sound is asked only when it is due. Ours too:
 * the noises that are "somewhere about" are placed round the listener, NOISE_NEAR to NOISE_FAR units off at a bearing drawn each time, like the engine's own; FALL.EXE plays them at
 * the player.
 *
 *   - a graveyard's grounds (out of doors in a location of the map's kind 12), day or night: a creepy bird's call, and a distant howl, each on its own clock;
 *   - a dungeon whose block has water: gentle water, at the water's level under the player; and bubbles while the head is under it;
 *   - a bookseller's (building type 5): bells;
 *   - riding out of doors: the horse's whinny;
 *   - in a beast's form, anywhere: the werewolf's move.
 *
 * The clop: while riding and moving, a loop at the listener: the horse's walk, its faster gait once the speed passes NOISE_CLOP_FAST hundredths of the mount's own, or the cart's
 * rattle; it stops when the mount stands (ours: under NOISE_CLOP_STILL units a second; FALL.EXE: at speed 0). noise_clop is the rule; the loop itself is the program's
 * (gfall_mount_sound, apps/gfall/world/transport.c), which also stops it under a pause and the console.
 *
 * The numbers are DAGGER.SND's sound numbers, as play_sound takes them.
 */
#define NOISE_ID_CREEPY_BIRD 16
#define NOISE_ID_DISTANT_HOWL 383
#define NOISE_ID_WATER_GENTLE 302
#define NOISE_ID_WATER_BUBBLES 384
#define NOISE_ID_BELLS 376
#define NOISE_ID_HORSE_WHINNY 367
#define NOISE_ID_BEAST_MOVE 10090
#define NOISE_ID_HORSE_CLOP 365
#define NOISE_ID_HORSE_CLOP_FAST 366
#define NOISE_ID_HORSE_AND_CART 372

/* Seconds between two of a noise, on average: 30, 50, 80 and 100 in 32768 a frame at 20 frames a second. */
#define NOISE_GRAVEYARD_EVERY 55.0f
#define NOISE_WATER_EVERY 33.0f
#define NOISE_BUBBLES_EVERY 16.0f
#define NOISE_BELLS_EVERY 16.0f
#define NOISE_WHINNY_EVERY 20.0f
#define NOISE_BEAST_EVERY 33.0f
#define NOISE_WAIT_LEAST 50
#define NOISE_WAIT_MOST 150
#define NOISE_NEAR 400
#define NOISE_FAR 800
#define NOISE_CLOP_FAST 75
#define NOISE_CLOP_STILL 2.0f

enum {
    NOISE_BIRD, NOISE_HOWL, NOISE_WATER, NOISE_BUBBLES, NOISE_BELLS, NOISE_WHINNY, NOISE_BEAST,
    NOISE_KINDS
};

/* What the frame knows of the player's place, for the rules below (noises_frame gathers it; a test gives its own). */
typedef struct NoisePlace {
    /* Out of doors in a graveyard's grounds; in a dungeon, with water in the block stood in and its level; inside a bookseller's. */
    int graveyard, dungeon_water, bookseller;
    float water_y;
    /* The head under water; riding (MOUNT_*), out of doors; in a beast's form. */
    int head_under, mount, outdoors, beast;
} NoisePlace;

/* 1 when a kind of noise may sound in a place. */
int noise_allowed(int kind, const NoisePlace *place);
/* The clop's sound for a mount (MOUNT_*) moving at speed out of top, 0 for none (on foot, or standing). */
int noise_clop(int mount, float speed, float top);
/* One frame of play, after the walk, dt seconds: the noises that are due. */
void noises_frame(float dt);
/* A session's start (state.c): the clocks start afresh. */
void noises_reset(void);

#endif
