#ifndef DF_OUTDOORS_H
#define DF_OUTDOORS_H

#include "game/dagger/tables/settings.h"
#include "engine/scene/daylight.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/character/rest.h"

/*
 * The outdoors beyond the hour: what the light, the fog and the song do for reasons of the game's own, none of them FALL.EXE's. Each is an
 * addition the user chose on 2026-12-03 (docs/game-additions.md, the entry's number with each), and all of them reach the engine through
 * one tint (daylight_set_tint), which this module composes, and one forced fog, which the app keeps (apps/gfall/world/eventmood.c):
 *
 *   - a town's region events (docs/game-events-ambience.md): their tint and the witches' fog, as events_town_tint gives them;
 *   - the haunted nights (79): Daggerfall's streets on the nights its dead king walks, a cold cast at night and the eerie song;
 *   - sand in the Alik'r (54): the desert's overcast and fog a tawny haze, not grey;
 *   - eclipse days (32): four noons a year the light fails to dusk's colours for twenty minutes, the street runs, a vampire walks unburnt;
 *   - moonlight by phase (3): the night's light by how much of the two moons is lit and over the treeline, Masser's share leaning it red;
 *   - morning mist (66): some dawns in the woods and the marshes the land wakes under a fog that is gone by eight.
 *
 * The rules are plain functions of the clock, the place and the weather, so a test asks them directly; outdoors_tint multiplies the tints
 * together (a tint is a multiplier per channel and layer, so they compose by product). Nothing reads a file; a frame's cost is a few
 * multiplies.
 */

/*
 * The haunting (docs/game-ghost.md): the quest S0000977 places its ghosts while it runs, in its place 0 (Daggerfall), at the hours its
 * op 31 calls night: every minute of the day outside HAUNT_DAY_FIRST..HAUNT_DAY_LAST, both included (19:01 to 04:59). It ends when global
 * state 0 is set (S0000015, Lysandus avenged), and the cast and the song end with it: no quest, no haunting.
 */
#define HAUNT_QUEST "S0000977"
#define HAUNT_PLACE 0
#define HAUNT_LAID_GLOBAL 0
#define HAUNT_DAY_FIRST 300
#define HAUNT_DAY_LAST 1140
/* The cold cast, at night only (the day's values are none): the land, and the sky and the fog bluer still so the town reads as haunted in the dark. Ours, to tune on the VM. */
#define HAUNT_TINT_LAND { 0.80f, 0.88f, 1.00f }
#define HAUNT_TINT_SKY { 0.66f, 0.80f, 1.00f }
/* 1 while the haunting walks the town at region, index at minutes (the game's count). */
int outdoors_haunted(int region, int index, unsigned long minutes);

/*
 * Sand in the Alik'r: in the desert climates under an overcast or a fog, the fog is the sand's own colour (fog_own) and the sky and the land
 * take a little of it, so the horizon has no seam. Ours, the colours to tune.
 */
#define SAND_FOG_DAY { 176, 146, 102 }
#define SAND_FOG_NIGHT { 40, 33, 26 }
#define SAND_TINT_SKY { 1.00f, 0.86f, 0.64f }
#define SAND_TINT_LAND { 1.00f, 0.93f, 0.82f }
/* 1 for a climate of sand (climate.h) under a weather that hazes (engine/scene/weather.h). */
int outdoors_sandy(int climate, int weather);

/*
 * Eclipse days, ours (the decomp's docs/moons.md 3 cites the lore's solar eclipses, "several times a year"; FALL.EXE has none). The days of
 * the year (the game's day count modulo DAYS_PER_YEAR) in ECLIPSE_DAYS; on each the light is darkest for ECLIPSE_DARK_MINUTES centred on
 * ECLIPSE_NOON, fading in and out over ECLIPSE_FADE_MINUTES either side. Darkest, the day's land and sky are multiplied to dusk's colours.
 * A vampire's or a sun-hurt class's burning stops while the darkness is at least ECLIPSE_UNBURNT in a hundred; the street runs for
 * shelter as it begins (ECLIPSE_SCARE_SECONDS).
 */
#define ECLIPSE_DAYS { 44, 134, 224, 314 }
#define ECLIPSE_COUNT 4
#define ECLIPSE_NOON 720
#define ECLIPSE_DARK_MINUTES GSI(ECLIPSE_DARK_MINUTES)
#define ECLIPSE_FADE_MINUTES GSI(ECLIPSE_FADE_MINUTES)
#define ECLIPSE_TINT_LAND { 0.42f, 0.36f, 0.44f }
#define ECLIPSE_TINT_SKY { 0.30f, 0.26f, 0.36f }
#define ECLIPSE_UNBURNT 50
#define ECLIPSE_SCARE_SECONDS GSF(ECLIPSE_SCARE_SECONDS)
/* How dark the eclipse is at minutes, 0 (none, or not an eclipse day) to 1. */
float outdoors_eclipse(unsigned long minutes);
/* 1 while an eclipse keeps the sun off a vampire. */
int outdoors_unburnt(unsigned long minutes);

/*
 * Moonlight by phase: the night's land light from MOONLIGHT_DARKEST (both moons new, under the treeline or behind cloud) to
 * MOONLIGHT_BRIGHTEST (both full and clear) times today's rows, by how lit the moons are (moonsky_light), cut to MOONLIGHT_STEPS so the
 * tint changes only when the light does; Masser's share takes up to MOONLIGHT_RED_LEAN off the green and blue. Only from MOONLIGHT_FROM to
 * MOONLIGHT_UNTIL, the hours the lamps are lit by daylight.c's rows and a little more: by day the tint is none.
 */
#define MOONLIGHT_DARKEST GSF(MOONLIGHT_DARKEST)
#define MOONLIGHT_BRIGHTEST GSF(MOONLIGHT_BRIGHTEST)
#define MOONLIGHT_STEPS 16
#define MOONLIGHT_RED_LEAN GSF(MOONLIGHT_RED_LEAN)
#define MOONLIGHT_FROM (DUSK_MINUTE - MINUTES_PER_HOUR)
#define MOONLIGHT_UNTIL (DAWN_MINUTE + MINUTES_PER_HOUR)
/* The night's land multiplier for a lit share 0..1 and Masser's part of it, 0 by day; its red, green and blue into rgb. 0 when none. */
int outdoors_moonlight(unsigned long minutes, float lit, float masser, float *rgb);

/*
 * Morning mist: from MIST_FROM to MIST_UNTIL on a day its roll gives one, in the woods, the haunted woods, the marshes, the rainforest and
 * the mountain woods (outdoors_mist_climate), under a fair sky (sunny or cloudy as rolled). The day's roll is the world seed's mixed with the
 * day (seed_mix), so a reload keeps the morning it had: MIST_CHANCE_TURNING in a hundred in spring and autumn, MIST_CHANCE otherwise.
 */
#define MIST_FROM 300
#define MIST_UNTIL 480
#define MIST_CHANCE_TURNING GSI(MIST_CHANCE_TURNING)
#define MIST_CHANCE GSI(MIST_CHANCE)
int outdoors_mist_climate(int climate);
/* 1 when the morning at minutes (the game's count) is misty in climate, season (CLOCK_*), with the weather rolled (not forced) fair or not. */
int outdoors_misty(unsigned long minutes, int climate, int season, int fair);

/* A change the clock brings (the moons rising, an eclipse's fade, the haunting's hour, the weather turning to sand) eases over this many game minutes; a town's edge or a door keeps the events' TINT_EASE_SECONDS. */
#define OUTDOORS_EASE_MINUTES GSF(OUTDOORS_EASE_MINUTES)
/* How far round the player the street runs when an eclipse begins: the whole street the stream holds. */
#define ECLIPSE_SCARE_RADIUS GSF(ECLIPSE_SCARE_RADIUS)

/* One frame's outdoors as the rules give it: the town's events, the haunting, the sand, the eclipse's darkness, the moonlight. */
typedef struct OutdoorLook {
    TownAmbience town;
    int haunted, sandy;
    float eclipse;
    /* outdoors_moonlight's: whether it shows, and its night land multiplier. */
    int moonlit;
    float moon[3];
} OutdoorLook;
/* The engine's tint for a look, the layers multiplied together and the fog's own colour the witches' pyre's, else the sand's: 0 and none when no part of it tints. */
int outdoors_tint(const OutdoorLook *look, DaylightTint *out);

#endif
