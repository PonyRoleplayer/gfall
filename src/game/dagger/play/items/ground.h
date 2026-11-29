#ifndef GFALL_GROUND_H
#define GFALL_GROUND_H
#include "game/dagger/play/state.h"
#include "engine/scene/scene.h"
/* Dropped items outside use a map pixel plus a small position within it.
 * Neither their keys nor their saved coordinates depend on the stream origin. */
/* A dropped pile's container is keyed with this bit in its thing key (and, outdoors, in its place key): what tells it from a place's own treasure and corpses. */
#define GROUND_KEY_BIT 0x80000000u
/* A pile's thing key is that bit and a cell's two 15-bit halves, so its next bit is always clear. A creature the game makes has both (an encounter's ENCOUNTER_THING, a quest foe's
 * QUEST_FOE_KEY): its container, the gear it carries, is no pile. The bit alone was the test, and an encounter creature's key had it too: a living creature's gear was drawn as a
 * loot pile where the creature had been made, and could be taken from it. */
#define GROUND_KEY_KIND 0xC0000000u
#define GROUND_PILE_KEY(thing) (((thing) & GROUND_KEY_KIND) == GROUND_KEY_BIT)
/* The pile at a point, made with a loot table's roll if it is new (a killed guard's things); -1 is the empty pile of a drop. */
df_u32 ground_pile(float x, float y, float z, int table);
df_u32 ground_container(float x, float y, float z);
int ground_position(const ObjectInfo *container, float *x, float *y, float *z);
/* The place's pile sprites: slots[n] is the picture slot of treasure_icon(n) (dunstream.h) and w[n] by h[n] its size in world units (the pictures are not square: a pile is drawn at its
 * own picture's size), TREASURE_ICONS of each; a slot of -1 is one the place could not take (the first stands in). */
void ground_open(const Scene *scene, const int *slots, const int *w, const int *h);
/* The pictures a new pile may be given: have[n] not 0 for each of the TREASURE_ICONS. A place loaded whole keeps only some of them on the card (the ones its heaps and piles show and a few
 * small ones) and names them here; 0 is every one, the streamed world's. */
void ground_pictures(const unsigned char *have);
/* Which of the TREASURE_ICONS pictures a pile shows: the one drawn when it was made and kept on it (dropped_image, as FALL.EXE keeps a pile's image; a save keeps it), the first for a
 * pile made before piles had one. */
int ground_picture(const ObjectInfo *container);
void ground_close(void);
void ground_frame(const Camera *camera);
df_u32 ground_aim(float x, float y, float z, float dx, float dy, float dz, float reach);
#endif
