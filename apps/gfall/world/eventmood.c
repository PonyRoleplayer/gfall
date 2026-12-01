#include "game/dagger/play/people/events.h"
#include "game/dagger/tables/sounds.h"
#include "engine/sound/ambience.h"
#include "engine/scene/daylight.h"
#include "engine/scene/weather.h"
#include "engine/core/mem.h"

#include "world.h"

/*
 * A region's events outdoors in its towns (docs/game-events-ambience.md; the user's design of 2026-11-30): following the player, the town of the map pixel underfoot
 * (events_town_underfoot), each world frame, after the pixel moved. What the town's events give (events_town_ambience) is handed on only when it changes:
 *   - the song a fair day gives way to (sounds_set_event_song), and whether the fog is the event's own (sounds_set_event_fog); the engine asks for the song again (ambience_song_again);
 *   - the tint (daylight_set_tint), eased over TINT_EASE_SECONDS real seconds as the player crosses the town's edge or a door, over TINT_STAGE_MINUTES game minutes when a stage
 *     changes it in the same town;
 *   - the witches' fog, forced (weather_force) and the weather held before given back when the player leaves the town, goes in, or the burning ends.
 * None of it in the wilds, indoors or with the switch off. What it costs a frame: a map lookup and a few events looked at.
 */

/* What was handed on last: the song; the tint, its strength and the fog; the town's region they were for (-1 none). -2 before the first frame, so the first hands everything on. */
static int g_song = -2;
static int g_tint = -2, g_tint_percent, g_fog, g_region = -2;
/* The weather forced before the witches' fog (weather_forced: -1 for the odds), given back after it. */
static int g_weather_kept = -1;

static void follow_song(const TownAmbience *am)
{
    if (am->song == g_song) { return; }
    g_song = am->song;
    sounds_set_event_song(am->song);
    ambience_song_again();
}

static void follow_fog(const TownAmbience *am)
{
    if (am->fog == g_fog) { return; }
    g_fog = am->fog;
    sounds_set_event_fog(am->fog);
    if (am->fog) {
        g_weather_kept = weather_forced();
        weather_force(WEATHER_FOG);
    } else {
        weather_force(g_weather_kept);
        g_weather_kept = -1;
    }
    ambience_song_again();
}

static void follow_tint(const TownAmbience *am, int region)
{
    DaylightTint tint;
    int same_town = region >= 0 && region == g_region;

    if (am->tint != g_tint || am->tint_percent != g_tint_percent || am->fog != g_fog) {
        /* A stage moving in the town the player stands in eases over the game's hour; crossing an edge or a door, over a few seconds. */
        daylight_set_tint(events_town_tint(am, &tint) ? &tint : 0, same_town ? TINT_STAGE_MINUTES : TINT_EASE_SECONDS,
                          same_town ? DAYLIGHT_EASE_MINUTES : DAYLIGHT_EASE_SECONDS);
    }
    g_tint = am->tint; g_tint_percent = am->tint_percent; g_region = region;
}

void gfall_event_mood_step(void)
{
    TownAmbience am;
    int region = -1;

    mem_zero(&am, sizeof(am));
    am.song = EVENT_SONG_NONE;
    if (events_on() && events_town_underfoot(&region, 0)) { events_town_ambience(region, &am); }
    else { region = -1; }
    /* The tint first: it reads the fog last handed on to know whether it changed. */
    follow_tint(&am, region);
    follow_fog(&am);
    follow_song(&am);
}
