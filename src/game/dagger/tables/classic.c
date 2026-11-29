#include "game/dagger/tables/classic.h"
#include "game/dagger/formats/climate.h"

/*
 * See classic.h and docs/data.md. Classic keeps these tables inside
 * FALL.EXE; Daggerfall Unity carries them in C# (MIT License, Copyright
 * (c) 2009-2023 Daggerfall Workshop, https://github.com/Interkarma/daggerfall-unity):
 * EnemyBasics.Enemies, RandomEncounters.EncounterTables,
 * WeatherTable.json from the Daggerfall Chronicles, p. 47,
 * DaggerfallDateTime's calendar, RaceTemplate, DFCareer and
 * DaggerfallSkills' skills, and ItemTemplates, FormulaHelper, ItemBuilder
 * and WeaponBasics' weapons and materials.
 */

/*
 * This file keeps the world's own tables, the weather's odds and the calendar; the others were split out by subject on 2026-11-29, each with its accessors: classic_enemies.c (the
 * creature kinds and the encounter tables), classic_careers.c (races and skills), classic_items.c (items, weapons, materials, armour and loot), classic_town.c (buildings, crimes,
 * holidays, diseases and guilds), classic_magic.c (the spell effects and the creatures' spells) and classic_quests.c (the quests offered).
 */

/*
 * The Chronicles' odds: six climate groups, four seasons each in
 * SEASON_* order (fall, spring, summer, winter), seven kinds each in the
 * engine's order: sunny, cloudy, overcast, fog, rain, thunder, snow.
 */
enum { G_DESERT, G_MOUNTAINS, G_JUNGLE, G_SWAMP, G_SUBTROPICAL, G_WOODLANDS };

static const df_u8 g_weather[6][4][WEATHER_KINDS] = {
    /* Desert */
    { { 80, 15, 0, 0, 3, 2, 0 }, { 75, 15, 0, 0, 5, 5, 0 },
      { 85, 15, 0, 0, 0, 0, 0 }, { 75, 15, 0, 3, 5, 2, 0 } },
    /* Mountains */
    { { 30, 18, 20, 2, 20, 10, 0 }, { 30, 23, 15, 2, 20, 10, 0 },
      { 45, 25, 15, 0, 10, 5, 0 }, { 18, 20, 25, 2, 0, 0, 35 } },
    /* Jungle (rainforest) */
    { { 20, 20, 20, 0, 25, 15, 0 }, { 20, 15, 10, 3, 37, 15, 0 },
      { 35, 20, 10, 0, 25, 10, 0 }, { 15, 20, 25, 3, 25, 12, 0 } },
    /* Swamp, and the sea */
    { { 15, 15, 15, 20, 20, 15, 0 }, { 10, 10, 20, 20, 25, 15, 0 },
      { 25, 15, 15, 15, 20, 10, 0 }, { 15, 20, 25, 25, 0, 0, 15 } },
    /* Subtropical */
    { { 25, 20, 15, 0, 25, 15, 0 }, { 30, 15, 10, 3, 27, 15, 0 },
      { 40, 15, 10, 0, 20, 15, 0 }, { 20, 20, 20, 5, 25, 10, 0 } },
    /* Woodlands */
    { { 25, 15, 20, 10, 20, 10, 0 }, { 35, 15, 10, 5, 25, 10, 0 },
      { 60, 20, 5, 0, 10, 5, 0 }, { 25, 15, 20, 5, 10, 0, 25 } },
};

static int group(int climate)
{
    switch (climate) {
    case CLIMATE_DESERT:
    case CLIMATE_DESERT2:
        return G_DESERT;
    case CLIMATE_MOUNTAIN:
    case CLIMATE_MOUNTAIN_WOODS:
        return G_MOUNTAINS;
    case CLIMATE_RAINFOREST:
        return G_JUNGLE;
    case CLIMATE_OCEAN:
    case CLIMATE_SWAMP:
        return G_SWAMP;
    case CLIMATE_SUBTROPICAL:
        return G_SUBTROPICAL;
    default:
        return G_WOODLANDS;
    }
}

/* The climate ids WTHR has a record for: every one a map pixel holds. */
static const int g_climates[] = {
    CLIMATE_OCEAN, CLIMATE_DESERT, CLIMATE_DESERT2, CLIMATE_MOUNTAIN, CLIMATE_RAINFOREST,
    CLIMATE_SWAMP, CLIMATE_SUBTROPICAL, CLIMATE_MOUNTAIN_WOODS, CLIMATE_WOODLANDS, CLIMATE_HAUNTED
};

int classic_weather_odds(WeatherOdds *out, int cap)
{
    int n;
    int c;
    int s;
    int k;

    n = 0;
    for (c = 0; c < (int)(sizeof(g_climates) / sizeof(g_climates[0])); c++) {
        for (s = 0; s < 4 && n < cap; s++) {
            out[n].id = (df_u16)forecast_id(g_climates[c], s);
            for (k = 0; k < WEATHER_KINDS; k++) {
                out[n].odds[k] = g_weather[group(g_climates[c])][s][k];
            }
            n++;
        }
    }
    return n;
}

/*
 * DaggerfallDateTime: twelve months of thirty days, their seasons
 * (winter, winter, spring x3, summer x3, fall x3, winter); a week of
 * seven days that starts again each month; a new game on the 1st of
 * Midyear, 3E 405.
 */
static const CalMonth g_months[] = {
    { 0, "Morning Star", 30, CLOCK_WINTER },
    { 1, "Sun's Dawn", 30, CLOCK_WINTER },
    { 2, "First Seed", 30, CLOCK_SPRING },
    { 3, "Rain's Hand", 30, CLOCK_SPRING },
    { 4, "Second Seed", 30, CLOCK_SPRING },
    { 5, "Midyear", 30, CLOCK_SUMMER },
    { 6, "Sun's Height", 30, CLOCK_SUMMER },
    { 7, "Last Seed", 30, CLOCK_SUMMER },
    { 8, "Hearthfire", 30, CLOCK_FALL },
    { 9, "Frostfall", 30, CLOCK_FALL },
    { 10, "Sun's Dusk", 30, CLOCK_FALL },
    { 11, "Evening Star", 30, CLOCK_WINTER }
};

static const CalWeekday g_weekdays[] = {
    { 0, "Sundas" }, { 1, "Morndas" }, { 2, "Tirdas" }, { 3, "Middas" },
    { 4, "Turdas" }, { 5, "Fredas" }, { 6, "Loredas" }
};

static const CalInfo g_calendar = { 0, "3E", 1, 405, 5, 0 };

const CalMonth *classic_months(int *n)
{
    *n = (int)(sizeof(g_months) / sizeof(g_months[0]));
    return g_months;
}

const CalWeekday *classic_weekdays(int *n)
{
    *n = (int)(sizeof(g_weekdays) / sizeof(g_weekdays[0]));
    return g_weekdays;
}

const CalInfo *classic_calendar(void)
{
    return &g_calendar;
}
