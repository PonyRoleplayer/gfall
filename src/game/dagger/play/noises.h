#ifndef GFALL_NOISES_H
#define GFALL_NOISES_H

#include "game/dagger/tables/settings.h"
#include "game/dagger/play/people/events.h"
#include "engine/scene/stream.h"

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
 *   - in a beast's form, anywhere: the werewolf's move;
 *   - outdoors in a town of a region with an event (ours, docs/game-events-ambience.md 7, the user's choices), day and night, each somewhere about at a volume of its own: a plague's
 *     bells, the creepy bird's call in a plague or a famine, the low spooky tones (one of two drawn each time) in a plague, a famine or a witch burning, drums in a war declared or ongoing,
 *     a dimmed fanfare after a war won, the crows' laugh, really low, at a witch burning. Off with region_events (events_town_ambience gives none).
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
/* A town in trouble's (7): never played by FALL.EXE but the bird's call (16) and the bells (376) above. The high tones (2, 3) are left out, the user's word: "the tone is not good". */
#define NOISE_ID_SPOOKY_MID 4
#define NOISE_ID_SPOOKY_LOW 5
#define NOISE_ID_CREEPY_LAUGHS 15
#define NOISE_ID_DRUMS 30
#define NOISE_ID_FANFARE 345

/* Seconds between two of a noise, on average: 30, 50, 80 and 100 in 32768 a frame at 20 frames a second. */
#define NOISE_GRAVEYARD_EVERY GSF(NOISE_GRAVEYARD_EVERY)
#define NOISE_WATER_EVERY GSF(NOISE_WATER_EVERY)
#define NOISE_BUBBLES_EVERY GSF(NOISE_BUBBLES_EVERY)
#define NOISE_BELLS_EVERY GSF(NOISE_BELLS_EVERY)
#define NOISE_WHINNY_EVERY GSF(NOISE_WHINNY_EVERY)
#define NOISE_BEAST_EVERY GSF(NOISE_BEAST_EVERY)
/* A town in trouble's, seconds apart on average (7, proposals to tune on the VM). */
#define NOISE_EVENT_BELLS_EVERY GSF(NOISE_EVENT_BELLS_EVERY)
#define NOISE_EVENT_CREEPY_CALL_EVERY GSF(NOISE_EVENT_CREEPY_CALL_EVERY)
#define NOISE_EVENT_SPOOKY_EVERY GSF(NOISE_EVENT_SPOOKY_EVERY)
#define NOISE_EVENT_DRUMS_EVERY GSF(NOISE_EVENT_DRUMS_EVERY)
#define NOISE_EVENT_FANFARE_EVERY GSF(NOISE_EVENT_FANFARE_EVERY)
#define NOISE_EVENT_CROWS_EVERY GSF(NOISE_EVENT_CROWS_EVERY)
/* Their volumes at the source, 0..1 (7, proposals): "in the distance" 0.6 and 0.5, the fanfare "dimmed" 0.35, the crows "really low" 0.25; the distance's fall-off is on top. The
 * other noises play full (SOUND_VOLUME_FULL, play.h). */
#define NOISE_EVENT_BELLS_VOLUME GSF(NOISE_EVENT_BELLS_VOLUME)
#define NOISE_EVENT_DISTANT_VOLUME GSF(NOISE_EVENT_DISTANT_VOLUME)
#define NOISE_EVENT_FANFARE_VOLUME GSF(NOISE_EVENT_FANFARE_VOLUME)
#define NOISE_EVENT_CROWS_VOLUME GSF(NOISE_EVENT_CROWS_VOLUME)
/*
 * Ours, the user's choices of 2026-12-03 (docs/game-additions.md):
 *   - the hours rung (65): outdoors in a town, each game hour the clock passes while the world runs (not one a rest or a journey skips), one peal of the bells (376); not in a
 *     plague, whose bells already toll for the dead. From the nearest temple of the town's loaded blocks, anywhere in the stream (NOISE_HOUR_BELL_SEEK), heard toward it at most
 *     NOISE_FAR off, its volume falling with the distance to NOISE_HOUR_BELL_FAINT of NOISE_HOUR_BELL_VOLUME at NOISE_HOUR_BELL_REACH and staying there beyond. A big city's
 *     temples may all stand in blocks not loaded (Daggerfall's 64 blocks: a temple within the reach of only 9, BUGFIXER's walk of 2026-12-04): then a town that has one (the map's
 *     services, MAP_SERVICE_TEMPLES, asked once a town) is heard faint, somewhere about, as the noises place theirs. So the hour is rung wherever the player stands in such a town;
 *   - howls in the wild (76): out of doors at night, on no location's pixel, in the woods and the mountains (noise_howl_climate), a distant howl (383) on a clock of its own.
 */
#define NOISE_HOUR_BELL_REACH 6144.0
#define NOISE_HOUR_BELL_VOLUME GSF(NOISE_HOUR_BELL_VOLUME)
#define NOISE_HOUR_BELL_FAINT GSF(NOISE_HOUR_BELL_FAINT)
/* How far the temple is looked for among the loaded blocks: the stream's whole span, every slot it can hold (engine/scene/stream.h). */
#define NOISE_HOUR_BELL_SEEK ((double)STREAM_CHUNK * (double)(2 * (STREAM_RADIUS_MAX + STREAM_KEEP) + 1))
#define NOISE_WILD_HOWL_EVERY GSF(NOISE_WILD_HOWL_EVERY)
#define NOISE_WILD_HOWL_VOLUME GSF(NOISE_WILD_HOWL_VOLUME)
#define NOISE_WAIT_LEAST GSI(NOISE_WAIT_LEAST)
#define NOISE_WAIT_MOST 150
#define NOISE_NEAR GSI(NOISE_NEAR)
#define NOISE_FAR GSI(NOISE_FAR)
#define NOISE_CLOP_FAST GSI(NOISE_CLOP_FAST)
#define NOISE_CLOP_STILL GSF(NOISE_CLOP_STILL)

enum {
    NOISE_BIRD, NOISE_HOWL, NOISE_WATER, NOISE_BUBBLES, NOISE_BELLS, NOISE_WHINNY, NOISE_BEAST,
    NOISE_EVENT_BELLS, NOISE_EVENT_CREEPY_CALL, NOISE_EVENT_SPOOKY, NOISE_EVENT_DRUMS, NOISE_EVENT_FANFARE, NOISE_EVENT_CROWS,
    NOISE_WILD_HOWL,
    NOISE_KINDS
};

/* What the frame knows of the player's place, for the rules below (noises_frame gathers it; a test gives its own). */
typedef struct NoisePlace {
    /* Out of doors in a graveyard's grounds; in a dungeon, with water in the block stood in and its level; inside a bookseller's. */
    int graveyard, dungeon_water, bookseller;
    float water_y;
    /* The head under water; riding (MOUNT_*), out of doors; in a beast's form. */
    int head_under, mount, outdoors, beast;
    /* Outdoors in a town: its region's events (events_town_ambience); all clear elsewhere. */
    TownAmbience town;
    /* Out of doors on no location's pixel (the wilds), at night, and the pixel's climate (climate.h; 0 when not out of doors). */
    int wilds, night, climate;
} NoisePlace;

/* 1 when a kind of noise may sound in a place. */
int noise_allowed(int kind, const NoisePlace *place);
/* A kind's sound number (a spooky tone's first of its two) and its volume at the source. */
int noise_sound(int kind);
float noise_volume(int kind);
/* The clop's sound for a mount (MOUNT_*) moving at speed out of top, 0 for none (on foot, or standing). */
int noise_clop(int mount, float speed, float top);
/* 1 for a climate whose wilds howl at night: the woodlands, the haunted woodlands, the mountains and their woods. */
int noise_howl_climate(int climate);
/* 1 when the clock's step from was to now rings the hour: an hour boundary crossed by less than an hour of minutes (the world running, not a rest, a journey or a load). */
int noise_hour_rung(unsigned long was, unsigned long now);
/* Where the hour's peal is heard from, for a listener at the world point (wx, wz) in the town at region, index: none, toward a loaded temple, or faint from somewhere about. */
enum { NOISE_BELL_NONE, NOISE_BELL_TEMPLE, NOISE_BELL_ABOUT };
/* The kind, and for a temple its world point (bx, bz) and the peal's volume; for somewhere about the volume alone. Not the plague's rule: the caller's. */
int noise_hour_bell(double wx, double wz, int region, int index, double *bx, double *bz, float *volume);
/* Where the player is now, as the rules ask it. */
void noises_place(NoisePlace *place);
/* One frame of play, after the walk, dt seconds: the noises that are due. */
void noises_frame(float dt);
/* A session's start (state.c): the clocks start afresh. */
void noises_reset(void);

#endif
