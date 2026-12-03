#ifndef ENG_DAYLIGHT_H
#define ENG_DAYLIGHT_H

#include "engine/core/df.h"

/*
 * Outdoor light by the hour. Read docs/daylight.md before editing.
 *
 * One key light, the sun by day and the moon by night, and an ambient.
 * A face takes ambient + key * max(0, n . k) as one colour, through
 * Glide's constant colour register: no colour per vertex, so a lit
 * town costs the triangles it always did. Plain C with no Glide, so
 * hostcheck runs it.
 *
 * World axes: +x east, +y up, +z north. Yaw 0 looks north.
 */

typedef struct Daylight {
    /* Unit vector toward the key light. */
    float kx, ky, kz;
    /* Key light and ambient, 0..1 per channel. */
    float kr, kg, kb;
    float ar, ag, ab;
    /* Street lamps: 0 by day, 1 at night, between at dusk and dawn. */
    float lamps;
    /* 1 while the key is the sun. */
    int sun;
} Daylight;

/* The light at a minute of the day, 0..1440. */
void daylight_at(float minute, Daylight *out);

/*
 * The colour of a face at angle f to the key, f = max(0, n . k) cut to
 * DAYLIGHT_STEPS + 1 steps: table[i] is ambient + key * i / STEPS as
 * 0xRRGGBB. draw.c fills it once a frame and drawmodel.c looks faces up in it.
 */
#define DAYLIGHT_STEPS 32
void daylight_table(const Daylight *dl, df_u32 *table);

/*
 * A sprite's colour. Flats turn to face the camera, so they all share
 * one normal: fx, fz is the horizontal way the camera looks. A flat the
 * sun is behind is not black: half the key comes round it.
 */
df_u32 daylight_sprite(const Daylight *dl, float fx, float fz);

/*
 * A game's tint on the outdoor light (docs/daylight.md, A game's tint).
 * The game decides every number; the engine applies and eases them. A
 * tint is a multiplier per channel, 1, 1, 1 none, on three layers, each
 * with a day and a night value blended by Daylight.lamps (0 day, 1 night):
 *   DAYLIGHT_LAND  the faces' and the sprites' key and ambient;
 *   DAYLIGHT_SKY   the painted sky, through the card's constant colour;
 *   DAYLIGHT_FOG   the horizon's colour, which the clear and the fog take.
 * fog_own gives the fog a colour of its own instead (fog_day, fog_night,
 * 0..255). Never tinted: the flames, lamps, lit windows, the moons, spell
 * light, lightning and the HUD. Only lit outdoor frames take it.
 */
enum { DAYLIGHT_LAND, DAYLIGHT_SKY, DAYLIGHT_FOG, DAYLIGHT_LAYERS };
/*
 * The land's multiplier may brighten as well as darken, up to this (a
 * moonlit night, docs/daylight.md); the face table and the sprites'
 * colour clamp each channel as ever. The sky's and the fog's stay at
 * most 1: the card's constant colour and the horizon's bytes cannot
 * pass white.
 */
#define DAYLIGHT_TINT_LAND_MOST 2.0f
typedef struct DaylightTint {
    float day[DAYLIGHT_LAYERS][3];
    float night[DAYLIGHT_LAYERS][3];
    int fog_own;
    df_u8 fog_day[3];
    df_u8 fog_night[3];
} DaylightTint;
/* What an ease is counted in: real seconds (a town's edge, a door), or game minutes, which a rest passes. */
enum { DAYLIGHT_EASE_SECONDS, DAYLIGHT_EASE_MINUTES };
/* Every layer 1, 1, 1 and no fog of its own: none, a start for the game to fill. */
void daylight_tint_none(DaylightTint *out);
/*
 * The tint to reach: from the one shown now, over ease in unit (0 or
 * less: at once). 0 is none, eased away the same. A change while one
 * eases starts from where that one had got to, so nothing jumps.
 */
void daylight_set_tint(const DaylightTint *tint, float ease, int unit);
/* 1 while a tint is shown or easing; 0 when none is, and every call below leaves the light as it was. */
int daylight_tinted(void);
/* Once a frame, before the light: the ease moved on by secs, or to the clock's day and minute. */
void daylight_tint_step(float secs, int day, float minute);
/* The land's tint by dl->lamps on dl's key and ambient, before the table (daylight_table) and the sprites (daylight_sprite). */
void daylight_tint_light(Daylight *dl);
/* The sky's constant colour at lamps, 0xRRGGBB: 0xffffff (the plain texture path) when it is none. */
df_u32 daylight_tint_sky(float lamps);
/*
 * The horizon's colour *r, *g, *b (0..255) made the fog's at lamps: times
 * the fog's tint, or the fog's own colour. sky (0..1) is how much the sky
 * shows over the fog: as much as it shows, the fog takes the sky's tint
 * instead, so the bottom of the sky and a fogged house meet with no seam.
 */
void daylight_tint_fog(float lamps, float sky, int *r, int *g, int *b);

/* Switch. Off draws outdoor places full bright, as before. Default on. */
void daylight_set_on(int on);
int daylight_on(void);

#endif
