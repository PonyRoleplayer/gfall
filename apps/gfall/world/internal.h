#ifndef GFALL_APP_WORLD_INTERNAL_H
#define GFALL_APP_WORLD_INTERNAL_H

/*
 * What the files of apps/gfall/world share: the place that is open (world.c owns it) and the calls between its parts. Nothing outside this folder includes this; the app's own interface
 * is ../seam.h and world.h.
 */
#include "engine/assets/level.h"
#include "engine/assets/texture.h"
#include "engine/gfx/camera.h"
#include "engine/scene/entity.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/rdb.h"
#include "game/dagger/places/world.h"

/* The side of a dungeon block in the place's units (an RDB tile; DUNSTREAM_BLOCK as a whole number). */
#define TILE 2048
/* The kinds a place prepares art for beyond its placed creatures: its random encounters, quest foes, souls and summons. */
#define ENCOUNTER_ART 20
/* The most action sheets a creature kind has: attack, hurt, cast and shoot in five views, and the corpse. */
#define HOLD_ACTION_SHEETS 21
/* The treasure pictures' TEXTURE archive: a heap's, a dropped pile's. */
#define HOLD_PILE_ARCHIVE RDB_TREASURE_ARCHIVE

/* world.c: the place loaded whole (0 in the streamed world), whether a place is open, its location record and its level. */
extern World *hold_world;
extern int hold_open;
extern Dungeon hold_data;
extern Level hold_level;

/* art.c: creature pictures. */
int hold_art_open(int images_max);
void hold_creature_art(Image **images, df_u8 *cutout, int *slots);
int hold_encounter_art(Image **images, df_u8 *cutout, int *slots);
int hold_magic_art(Image **images, df_u8 *cutout, int *slots);
/* One step of reading action sheets for the creatures within radius of the camera; 0 when none of them lacks a sheet. */
int hold_action_art_step(const Camera *cam, float radius);
int hold_art_placed(void);
void hold_art_adopt(void);
void hold_art_images(void);
void hold_art_close(void);
/* The prepared art of a kind that may be spawned in a place loaded whole: 1 with its walk sheet there. */
int hold_spawn_art(int kind, int archive, Entity *out, int *rate);
/* The streamed world's: a creature's pose slots held until it is retired; a soul's or a summon's kept for the place. */
int hold_streamed_foe_art(int kind, int archive, Entity *entity, int *rate);
void hold_streamed_foe_release(const Entity *entity);
/* A walking encounter's pictures read a part a frame, and let go (art.c; encounter.h, encounter_coming). */
int hold_streamed_foe_art_parts(int kind, int archive);
void hold_streamed_foe_art_parts_end(void);
int hold_streamed_soul_art(int kind, Entity *entity, int *rate);

/* piles.c: treasures, corpses and dropped piles of a place loaded whole. */
int hold_treasures(void);
void hold_dropped_piles(void);
void hold_piles_stale(void);
void hold_piles_close(void);

/* arrows.c: the arrows in flight. */
void hold_arrow_model(Image **images, df_u8 *cutout, int *slots);
void hold_arrow_model_stream(void);
void hold_arrows(void);
void hold_arrows_close(void);

/* summon.c: the climate under the camera for an outdoor encounter, and whether it stands in a settlement. */
int hold_outdoor_site(const Camera *camera, int *settlement);
int hold_outdoor_graveyard(const Camera *camera, int *region, int *index);

#endif
