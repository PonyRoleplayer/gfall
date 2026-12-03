#include "game/dagger/play/outdoors.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/formats/climate.h"
#include "engine/scene/clock.h"
#include "engine/scene/weather.h"
#include "engine/core/df.h"

/* See outdoors.h. */

int outdoors_haunted(int region, int index, unsigned long minutes)
{
    int minute = (int)(minutes % MINUTES_PER_DAY), r, i;
    const df_u8 *global = quest_globals();

    /* Op 31's day is HAUNT_DAY_FIRST..HAUNT_DAY_LAST, both included: the haunting has the rest. */
    if (minute >= HAUNT_DAY_FIRST && minute <= HAUNT_DAY_LAST) { return 0; }
    if ((global && global[HAUNT_LAID_GLOBAL]) || !quest_place_of(HAUNT_QUEST, HAUNT_PLACE, &r, &i)) { return 0; }
    return r == region && i == index;
}

int outdoors_sandy(int climate, int weather)
{
    return (climate == CLIMATE_DESERT || climate == CLIMATE_DESERT2) && (weather == WEATHER_OVERCAST || weather == WEATHER_FOG);
}

float outdoors_eclipse(unsigned long minutes)
{
    static const int days[ECLIPSE_COUNT] = ECLIPSE_DAYS;
    int day = (int)((minutes / MINUTES_PER_DAY) % DAYS_PER_YEAR), minute = (int)(minutes % MINUTES_PER_DAY), k, off;

    for (k = 0; k < ECLIPSE_COUNT && days[k] != day; k++) { }
    if (k == ECLIPSE_COUNT) { return 0.0f; }
    off = minute - ECLIPSE_NOON;
    if (off < 0) { off = -off; }
    /* Dark for the middle ECLIPSE_DARK_MINUTES, fading over ECLIPSE_FADE_MINUTES either side. */
    off -= ECLIPSE_DARK_MINUTES / 2;
    if (off <= 0) { return 1.0f; }
    if (off >= ECLIPSE_FADE_MINUTES) { return 0.0f; }
    return 1.0f - (float)off / (float)ECLIPSE_FADE_MINUTES;
}

int outdoors_unburnt(unsigned long minutes)
{
    return outdoors_eclipse(minutes) * (float)PERCENT >= (float)ECLIPSE_UNBURNT;
}

int outdoors_moonlight(unsigned long minutes, float lit, float masser, float *rgb)
{
    int minute = (int)(minutes % MINUTES_PER_DAY), step;
    float scale, lean;

    if (minute > MOONLIGHT_UNTIL && minute < MOONLIGHT_FROM) { return 0; }
    if (lit < 0.0f) { lit = 0.0f; }
    if (lit > 1.0f) { lit = 1.0f; }
    if (masser < 0.0f) { masser = 0.0f; }
    if (masser > 1.0f) { masser = 1.0f; }
    /* Cut to steps, so the tint is set again only when the light has moved a step. */
    step = df_iround(lit * (float)MOONLIGHT_STEPS);
    scale = MOONLIGHT_DARKEST + (MOONLIGHT_BRIGHTEST - MOONLIGHT_DARKEST) * (float)step / (float)MOONLIGHT_STEPS;
    lean = MOONLIGHT_RED_LEAN * (float)df_iround(masser * (float)MOONLIGHT_STEPS) / (float)MOONLIGHT_STEPS * (float)step / (float)MOONLIGHT_STEPS;
    rgb[0] = scale;
    rgb[1] = rgb[2] = scale * (1.0f - lean);
    return 1;
}

int outdoors_mist_climate(int climate)
{
    return climate == CLIMATE_WOODLANDS || climate == CLIMATE_HAUNTED || climate == CLIMATE_SWAMP || climate == CLIMATE_RAINFOREST || climate == CLIMATE_MOUNTAIN_WOODS;
}

int outdoors_misty(unsigned long minutes, int climate, int season, int fair)
{
    int minute = (int)(minutes % MINUTES_PER_DAY);
    int chance = season == CLOCK_SPRING || season == CLOCK_FALL ? MIST_CHANCE_TURNING : MIST_CHANCE;

    if (minute < MIST_FROM || minute >= MIST_UNTIL || !fair || !outdoors_mist_climate(climate)) { return 0; }
    return (int)(seed_mix(game_state()->world_seed, (df_u32)(minutes / MINUTES_PER_DAY)) % (df_u32)PERCENT) < chance;
}

/* Multiply one layer's day or night colour by rgb. */
static void times(float *layer, const float *rgb)
{
    int c;

    for (c = 0; c < 3; c++) { layer[c] *= rgb[c]; }
}

int outdoors_tint(const OutdoorLook *look, DaylightTint *out)
{
    static const float haunt_land[3] = HAUNT_TINT_LAND, haunt_sky[3] = HAUNT_TINT_SKY;
    static const float sand_land[3] = SAND_TINT_LAND, sand_sky[3] = SAND_TINT_SKY;
    static const float dark_land[3] = ECLIPSE_TINT_LAND, dark_sky[3] = ECLIPSE_TINT_SKY;
    static const df_u8 sand_day[3] = SAND_FOG_DAY, sand_night[3] = SAND_FOG_NIGHT;
    DaylightTint town;
    int any = 0, c;

    daylight_tint_none(out);
    /* The town's events first: their fog's own colour (the pyre) wins over the sand's. */
    if (events_town_tint(&look->town, &town)) { *out = town; any = 1; }
    if (look->haunted) {
        times(out->night[DAYLIGHT_LAND], haunt_land);
        times(out->night[DAYLIGHT_SKY], haunt_sky);
        times(out->night[DAYLIGHT_FOG], haunt_sky);
        any = 1;
    }
    if (look->sandy) {
        times(out->day[DAYLIGHT_LAND], sand_land); times(out->night[DAYLIGHT_LAND], sand_land);
        times(out->day[DAYLIGHT_SKY], sand_sky); times(out->night[DAYLIGHT_SKY], sand_sky);
        if (!out->fog_own) {
            out->fog_own = 1;
            for (c = 0; c < 3; c++) { out->fog_day[c] = sand_day[c]; out->fog_night[c] = sand_night[c]; }
        }
        any = 1;
    }
    if (look->eclipse > 0.0f) {
        float land[3], sky[3];

        /* Darkness d takes a channel from 1 toward its dusk colour: 1 - d (1 - colour). The night's values are untouched: an eclipse is a noon's. */
        for (c = 0; c < 3; c++) {
            land[c] = 1.0f - look->eclipse * (1.0f - dark_land[c]);
            sky[c] = 1.0f - look->eclipse * (1.0f - dark_sky[c]);
        }
        times(out->day[DAYLIGHT_LAND], land);
        times(out->day[DAYLIGHT_SKY], sky);
        times(out->day[DAYLIGHT_FOG], sky);
        any = 1;
    }
    if (look->moonlit) { times(out->night[DAYLIGHT_LAND], look->moon); any = 1; }
    return any;
}
