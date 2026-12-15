#ifndef PONY98_GAME_H
#define PONY98_GAME_H

#include "engine/assets/level.h"
#include "engine/gfx/camera.h"
#include "engine/platform/input.h"

/*
 * Pony98, the blank game (docs/pony98.md): a camera walking the plain
 * (places/plain.c), and nothing else yet. The program (apps/pony98)
 * owns the window and the card; this is the game proper: what it opens,
 * what a frame does, what it closes. Plain C: the host test runs it.
 */

/* Walking: units a second (40 units a metre, the engine's scale), the eye over the ground, the look's radians a pixel, and how far the look may tilt. */
#define PONY_WALK_SPEED 320.0f
#define PONY_EYE 68.0f
#define PONY_LOOK_RADIANS 0.003f
#define PONY_PITCH_MOST 1.4f
/* Where the game starts: a world point east and north of the world's corner, and the stream's radius in chunks. */
#define PONY_START_X (64.0 * 4096.0 + 2048.0)
#define PONY_START_Z (64.0 * 4096.0 + 2048.0)
#define PONY_RADIUS 3
/* A frame's streaming time when the card cannot say (gfx_stream_budget's fallback), in ms. */
#define PONY_STREAM_MS 4.0f

/* Open the plain into level and put the camera on it. Before gfx_prepare. 0 when out of memory. */
int pony_open(Level *level, Camera *cam);
/* Every chunk round the camera in: after gfx_prepare, before the first frame. */
void pony_fill(Camera *cam);
/* A frame: the camera walked and looked by the input, the world loaded round it in budget_ms. */
void pony_frame(Camera *cam, const Input *in, float dt, float budget_ms);
void pony_close(void);

#endif
