#include "game/dagger/tables/settings.h"
#include "game/dagger/tables/moons.h"
#include "engine/core/df.h"
#include "engine/scene/weather.h"
#include "engine/scene/daylight.h"
#include "engine/scene/clock.h"

/* The phase cycle in days, and how far Masser's runs ahead of Secunda's (sky_update_moons). */
#define MOON_CYCLE_DAYS 32u
#define MASSER_LEAD_DAYS 4u
/* The art's full disc is frame 8, a full moon is phase 0 by the rules. */
#define MOON_FULL_FRAME 8
/* The side step of a moon's path from the sun's plane, 1000 of 8192 (sky_orbit_direction: z = 1000, x and y = 8192). */
#define MOON_SIDE 1000.0f
#define MOON_RADIUS GSF(MOON_RADIUS)
/* The minute the sun stands highest, whose light vector (daylight_at) is the sun's plane's up. */
#define MOON_PLANE_MINUTE 720.0f
#define MOON_QUARTER_TURN GSF(MOON_QUARTER_TURN)

const char *moon_file(int moon)
{
    return moon == MOON_MASSER ? "MOON01I0.CFA" : "MOON00I0.CFA";
}

int moon_phase(int moon, unsigned long day)
{
    return (int)((day + (moon == MOON_MASSER ? MASSER_LEAD_DAYS : 0u)) % MOON_CYCLE_DAYS);
}

int moon_frame(int phase)
{
    return (phase + MOON_FULL_FRAME) % MOON_FRAMES;
}

/* Secunda's lag behind Masser at a minute: a triangle between its least and its most, a whole wave in SECUNDA_LAG_DAYS, with no step at any hour. */
static float secunda_lag(unsigned long minute)
{
    unsigned long wave = SECUNDA_LAG_DAYS*(unsigned long)CLOCK_DAY;
    float at = (float)(minute % wave)/(float)wave;
    float rise = at < 0.5f ? at*2.0f : 2.0f-at*2.0f;

    return SECUNDA_LAG_LEAST+(SECUNDA_LAG_MOST-SECUNDA_LAG_LEAST)*rise;
}

/*
 * A moon's angle round its turn at a minute: 0 on the east horizon, a quarter turn at its highest, half on the
 * west horizon, and the half under the land after that. The half above takes MOON_UP_MINUTES, centred on the
 * minute the moon stands highest; the half below takes what is left of the day.
 */
static float moon_turn(int moon, unsigned long minute)
{
    float high = MASSER_HIGH_MINUTE+(moon == MOON_MASSER ? 0.0f : secunda_lag(minute));
    float up = moon == MOON_MASSER ? MASSER_UP_MINUTES : SECUNDA_UP_MINUTES;
    float half_up = up*0.5f, half_under = (CLOCK_DAY-up)*0.5f;
    float since = (float)(minute % (unsigned long)CLOCK_DAY)-high;

    /* Minutes since the moon stood highest, the nearer way round the day. */
    while (since > CLOCK_DAY*0.5f) { since -= CLOCK_DAY; }
    while (since <= -CLOCK_DAY*0.5f) { since += CLOCK_DAY; }
    if (since >= -half_up && since <= half_up) { return MOON_QUARTER_TURN*(1.0f+since/half_up); }
    if (since > 0) { return MOON_QUARTER_TURN*(2.0f+(since-half_up)/half_under); }
    return -MOON_QUARTER_TURN*(-since-half_up)/half_under;
}

void moon_direction(int moon, unsigned long minute, float out[3])
{
    Daylight noon;
    float a, c, h, side, n, across[3];
    int i;

    a = moon_turn(moon,minute);
    /*
     * The sun's plane: east (+x) and the sun's own vector at noon, its highest. A moon runs round it as the sun
     * does, east at the start of its turn, overhead a quarter on, west at half. (FALL.EXE has x = cos, up = sin in
     * its own frame and the moon turns the other way round the sun there; ours follows the sun.) The side step
     * is along the plane's normal, the cross of east and the noon vector.
     */
    daylight_at(MOON_PLANE_MINUTE,&noon);
    across[0] = 0.0f; across[1] = -noon.kz; across[2] = noon.ky;
    side = (moon == MOON_MASSER ? -MOON_SIDE : MOON_SIDE)/MOON_RADIUS;
    c = df_cos(a); h = df_sin(a);
    out[0] = c+side*across[0];
    out[1] = h*noon.ky+side*across[1];
    out[2] = h*noon.kz+side*across[2];
    n = df_sqrt(out[0]*out[0]+out[1]*out[1]+out[2]*out[2]);
    for (i = 0; i < 3; i++) { out[i] /= n; }
}

int moon_sky_open(int night, int weather)
{
    return night && (weather == WEATHER_SUNNY || weather == WEATHER_CLOUDY);
}
