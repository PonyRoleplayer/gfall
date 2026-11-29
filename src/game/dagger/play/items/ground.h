#ifndef GFALL_GROUND_H
#define GFALL_GROUND_H
#include "game/dagger/play/state.h"
#include "engine/scene/scene.h"
/* Dropped items outside use a map pixel plus a small position within it.
 * Neither their keys nor their saved coordinates depend on the stream origin. */
/* A dropped pile's container is keyed with this bit in its thing key (and, outdoors, in its place key): what tells it from a place's own treasure and corpses. */
#define GROUND_KEY_BIT 0x80000000u
/* The pile at a point, made with a loot table's roll if it is new (a killed guard's things); -1 is the empty pile of a drop. */
df_u32 ground_pile(float x, float y, float z, int table);
df_u32 ground_container(float x, float y, float z);
int ground_position(const ObjectInfo *container, float *x, float *y, float *z);
/* The place's pile sprites: slots[n] is the picture slot of treasure_icon(n) (dunstream.h), TREASURE_ICONS of them, -1 for one the place could not take (slots[0] stands in). */
void ground_open(const Scene *scene, const int *slots);
/* Which of the TREASURE_ICONS pictures a pile shows: the one drawn when it was made and kept on it (dropped_image, as FALL.EXE keeps a pile's image; a save keeps it), the first for a
 * pile made before piles had one. */
int ground_picture(const ObjectInfo *container);
void ground_close(void);
void ground_frame(const Camera *camera);
df_u32 ground_aim(float x, float y, float z, float dx, float dy, float dz, float reach);
#endif
