#ifndef DF_MOONS_H
#define DF_MOONS_H
#include "game/dagger/tables/settings.h"

/*
 * Masser and Secunda: which phase each is in on a day, which frame of its
 * picture shows that phase, and where each stands in the sky by the minute.
 * Read docs/daylight.md (The moons).
 *
 * FALL.EXE computes all of this (sky.c: sky_update_moons, sky_orbit_direction)
 * and never draws it; the phases are its own, the drawing is ours, with three
 * deliberate departures: the moons cross the sky the way the sun does (the
 * original's go the other way round), they rise with the night (the
 * original's turn on clocks of their own, below), and Masser is tinted red
 * (the lore; the art is blue-white). Pure functions, no clock and no card.
 */

typedef enum MoonId {
    MOON_SECUNDA,   /* MOON00I0.CFA: 36x28, the small grey-white moon. */
    MOON_MASSER,    /* MOON01I0.CFA: 58x46, the large cracked one. */
    MOON_COUNT
} MoonId;

/* A moon's picture file and its phases' frames: 32 frames, the whole disc in each. */
#define MOON_FRAMES 32
const char *moon_file(int moon);

/*
 * The phase on a game day (days since 1 Morning Star 3E 400, minutes / 1440):
 * 0 full, 16 new, 1..15 waning, 17..31 waxing. Secunda is the day, Masser
 * four days ahead (FALL.EXE sky_update_moons; the UESP calendar agrees).
 */
int moon_phase(int moon, unsigned long day);
/* The phases with names of their own (FALL.EXE sky_update_moons' count): the full disc and the dark one, half the cycle apart. */
#define MOON_PHASE_FULL 0
#define MOON_PHASE_NEW (MOON_FRAMES / 2)
/* The frame of the picture that shows a phase: the art's full disc is frame 8. */
int moon_frame(int phase);

/*
 * A moon's turn through the sky, ours. FALL.EXE turns Secunda in 2500 minutes
 * and Masser in 3500 on clocks of their own, so each is up half the time
 * whether it is day or night, and a night often has neither; it never draws
 * them, and nothing in its rules reads where they stand. Ours are tied to the
 * night, the way the later games have them (Masser on a fixed schedule,
 * Secunda's hours moving a little each day): each moon makes one turn a game
 * day, slowly across the sky (east horizon to west horizon in its UP minutes)
 * and quickly under the land by day, where nobody sees it. Masser's path lies
 * lower (its side of the sun's plane), so it is given longer over it.
 *
 * Masser stands highest at MASSER_HIGH_MINUTE of every day. Secunda follows
 * it, by a lag that goes from SECUNDA_LAG_LEAST to SECUNDA_LAG_MOST minutes
 * and back in SECUNDA_LAG_DAYS days, so two nights are not alike; being the
 * faster, on a night of little lag it overtakes Masser.
 *
 * The numbers are chosen against the painted treeline a moon must clear to be
 * drawn (moonsky.c, MOON_RIDGE): Masser clears it about 18:20 and sinks under
 * it about 03:40, Secunda clears it between 18:40 and 19:40 and sinks between
 * 04:35 and 05:40. Neither is over it at the stroke of dusk or dawn, when the
 * sky's picture changes (it would pop in). check_moon_sky measures all of it.
 */
#define MASSER_UP_MINUTES GSF(MASSER_UP_MINUTES)
#define SECUNDA_UP_MINUTES GSF(SECUNDA_UP_MINUTES)
#define MASSER_HIGH_MINUTE 1380.0f
#define SECUNDA_LAG_LEAST 30.0f
#define SECUNDA_LAG_MOST 110.0f
#define SECUNDA_LAG_DAYS 5u

/*
 * Where a moon stands at a game minute, as a unit vector in the sky's frame:
 * the world's frame (as the sun's light in daylight.c: +x east, +y up, +z north),
 * a little to one side of the sun's plane (Secunda one way, Masser the other,
 * about 7 degrees, FALL.EXE's). up is negative below the horizon. The same
 * minute of two days gives Masser the same place, and Secunda the same place
 * SECUNDA_LAG_DAYS days apart.
 */
void moon_direction(int moon, unsigned long minute, float out[3]);

/*
 * 1 when moons may be drawn: at night, not between DAWN and DUSK, and only under
 * a sunny or cloudy sky (FALL.EXE draws nothing under overcast, fog, rain, thunder
 * or snow: weather above 1). weather is a WEATHER_* kind (the weather's, not the sky picture's).
 */
int moon_sky_open(int night, int weather);

#endif
