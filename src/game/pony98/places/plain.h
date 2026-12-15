#ifndef PONY98_PLAIN_H
#define PONY98_PLAIN_H

#include "engine/assets/level.h"
#include "engine/world/world.h"

/*
 * Pony98's one place: a plain of gentle hills, streamed round the camera
 * by the engine's world (docs/world.md), with nothing on it yet
 * (docs/pony98.md). Everything it shows is made in code: the land's
 * height from noise, a palette of four ramps, and a ground picture for
 * each of the engine's four materials, so the game needs no file.
 *
 * This is where a game's places start: replace the height with a map of
 * its own, give the tiles pictures from its files (formats/), add a
 * marching table, flats for its towns, a plant for its flora, and a fill
 * for what stands on a chunk (WorldSource, world.h).
 */

/* The palette's four ramps, a material each (LAND_WATER ... LAND_ROCK), PLAIN_RAMP entries long from these first indices. Index 0 is black. */
#define PLAIN_RAMP 63
#define PLAIN_WATER_FIRST 1
#define PLAIN_SHORE_FIRST 64
#define PLAIN_GRASS_FIRST 128
#define PLAIN_ROCK_FIRST 192

/* Fill src and pics with the plain's world (its land, its tile keys) and pictures (made in code). */
void plain_sources(WorldSource *src, PicSource *pics);
/* The plain's palette, made once. */
const Palette *plain_palette(void);
/* The plain's natural height at a world point (the land's rule; world_ground adds nothing, there are no flats). */
float plain_height(double wx, double wz);

#endif
