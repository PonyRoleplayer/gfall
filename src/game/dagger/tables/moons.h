#ifndef DF_MOONS_H
#define DF_MOONS_H

/*
 * Masser and Secunda: which phase each is in on a day, which frame of its
 * picture shows that phase, and where each stands in the sky by the minute.
 * Read docs/daylight.md (The moons).
 *
 * FALL.EXE computes all of this (sky.c: sky_update_moons, sky_orbit_direction)
 * and never draws it; the numbers are its own, the drawing is ours, with two
 * deliberate departures: the moons cross the sky the way the sun does (the
 * original's go the other way round), and Masser is tinted red (the lore;
 * the art is blue-white). Pure functions, no clock and no card.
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
/* The frame of the picture that shows a phase: the art's full disc is frame 8. */
int moon_frame(int phase);

/*
 * Where a moon stands at a game minute, as a unit vector in the sky's frame:
 * the world's frame (as the sun's light in daylight.c: +x east, +y up, +z north),
 * a little to one side of the sun's plane (Secunda one way, Masser the other,
 * about 7 degrees). up is negative below
 * the horizon. A moon rises and sets on its own clock, 2500 minutes for
 * Secunda and 3500 for Masser (FALL.EXE sky_orbit_direction), not with the night.
 */
void moon_direction(int moon, unsigned long minute, float out[3]);

/*
 * 1 when moons may be drawn: at night, not between DAWN and DUSK, and only under
 * a sunny or cloudy sky (FALL.EXE draws nothing under overcast, fog, rain, thunder
 * or snow: weather above 1). weather is a WEATHER_* kind (the weather's, not the sky picture's).
 */
int moon_sky_open(int night, int weather);

#endif
