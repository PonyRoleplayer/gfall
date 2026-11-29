#ifndef GFALL_DOORS_H
#define GFALL_DOORS_H

/* Dungeon picking and bashing; movers and collision remain generic engine
 * facilities. Failed attempts live in the mover's Keep.game bytes.
 * See docs/game.md. */
#include "engine/gfx/camera.h"
#include "engine/scene/scene.h"

/* Pure original probabilities. Picking uses an inclusive 0..100 roll;
 * bashing uses 1..100. A zero chance means the lock cannot be attempted. */
int lock_chance(int skill, int level, int lock);
int bash_chance(int lock);
/* Actions preserve the underlying rating while temporarily unlocking a door. */
int door_lock(Mover *door, int rating);
int door_unlock(Mover *door);
int door_relock(Mover *door);
/* 1 when a door handled this use, including refusal. Other movers return 0. */
int door_use(const Scene *scene, int usable, int mode);
/* Called at the melee hit frame only when no creature was struck. */
int door_strike(const Scene *scene, const Camera *camera);
/* The game's answer to a building's street door being struck (1 when it handled it). */
void door_set_street_bash(int (*fn)(const Usable *u));
/* The game says whether the dungeon is one of the three castles (a door bashed there wakes the sleepers). */
void door_set_castle(int (*fn)(void));
/* Whether the player is inside a building where the inner doors open freely: one that is open at this hour, or their own house. */
void door_set_inside_free(int (*fn)(void));

#endif
