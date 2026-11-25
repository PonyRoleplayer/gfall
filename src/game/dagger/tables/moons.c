#include "game/dagger/tables/moons.h"
#include "engine/core/df.h"
#include "engine/scene/weather.h"
#include "engine/scene/daylight.h"

/* The phase cycle in days, and how far Masser's runs ahead of Secunda's (sky_update_moons). */
#define MOON_CYCLE_DAYS 32u
#define MASSER_LEAD_DAYS 4u
/* The art's full disc is frame 8, a full moon is phase 0 by the rules. */
#define MOON_FULL_FRAME 8
/* A moon's turn through the sky in minutes, and the side step of its path from the sun's plane,
 * 1000 of 8192 (sky_orbit_direction: z = 1000, x and y = 8192). */
#define SECUNDA_PERIOD 2500u
#define MASSER_PERIOD 3500u
#define MOON_SIDE 1000.0f
#define MOON_RADIUS 8192.0f
/* The minute the sun stands highest, whose light vector (daylight_at) is the sun's plane's up. */
#define MOON_PLANE_MINUTE 720.0f
#define MOON_TWO_PI 6.28318531f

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

void moon_direction(int moon, unsigned long minute, float out[3])
{
    Daylight noon;
    unsigned long period;
    float a, c, h, side, n, across[3];
    int i;

    period = moon == MOON_MASSER ? MASSER_PERIOD : SECUNDA_PERIOD;
    a = MOON_TWO_PI*(float)(minute % period)/(float)period;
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
