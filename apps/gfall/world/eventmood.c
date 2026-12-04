#include "game/dagger/play/outdoors.h"
#include "game/dagger/play/moonsky.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/travel/worldstate.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/places/people.h"
#include "game/dagger/tables/sounds.h"
#include "engine/sound/ambience.h"
#include "engine/scene/daylight.h"
#include "engine/scene/weather.h"
#include "engine/scene/clock.h"
#include "engine/core/mem.h"

#include "world.h"

/*
 * The outdoors beyond the hour (play/outdoors.h), each world frame after the map pixel moved. It gathers what the rules ask (the town of
 * the pixel underfoot and its region's events, the haunting, the pixel's climate and the weather, the eclipse, the moons) and hands the
 * engine only what changed:
 *   - one tint (daylight_set_tint), every part multiplied together (outdoors_tint). A town's events keep their ease: TINT_EASE_SECONDS real
 *     seconds across the town's edge or a door, TINT_STAGE_MINUTES game minutes when a stage changes them in the same town; anything else the
 *     clock or the weather moved eases over OUTDOORS_EASE_MINUTES (docs/game-events-ambience.md 5; docs/game-additions.md 3, 32, 54, 79);
 *   - one forced fog: the witches' (the region events) or the morning mist (66). The weather held before is kept (weather_forced, and the kind
 *     the odds had rolled) and given back when the fog's reason ends: the player leaves the town or goes in, the burning ends, eight o'clock
 *     comes. The mist waits on anything else that holds the weather (a Daedra's storm, a quest's); the witches' fog does not;
 *   - the song: the haunted nights' (EVENT_SONG_HAUNTED) while the ghost walks, else the town's events' (sounds_set_event_song); whether the fog
 *     is the event's own (sounds_set_event_fog); the engine asks for the song again (ambience_song_again);
 *   - an eclipse beginning sets the street running (people_scare).
 * The town's parts are none in the wilds, indoors and in a dungeon, and the events' with the switch off; the moons, the eclipse and the sand
 * are kept wherever the player is, since the tint only shows outdoors. What it costs a frame: a map lookup, a few events looked at, the moons'
 * places (cached by the minute) and a few multiplies.
 */

/* What was handed on last. -2 before the first frame, so the first hands everything on. */
static int g_song = -2, g_event_fog = -2;
static int g_tint_kind = -2, g_tint_percent, g_town_fog, g_region = -2;
static DaylightTint g_tint;
static int g_tint_set;
/* The forced fog: whether ours is held, and the weather before it (weather_forced: -1 for the odds; the kind they had rolled). */
static int g_fog_held, g_kept_forced = -1, g_kept_kind;
/* The eclipse's darkness last frame: a rise from none sets the street running. */
static float g_eclipse;

static int same_tint(const DaylightTint *a, const DaylightTint *b)
{
    int l, c;

    if (a->fog_own != b->fog_own) { return 0; }
    for (c = 0; c < 3; c++) {
        if (a->fog_day[c] != b->fog_day[c] || a->fog_night[c] != b->fog_night[c]) { return 0; }
        for (l = 0; l < DAYLIGHT_LAYERS; l++) {
            if (a->day[l][c] != b->day[l][c] || a->night[l][c] != b->night[l][c]) { return 0; }
        }
    }
    return 1;
}

static void follow_song(int song, int event_fog)
{
    if (song == g_song && event_fog == g_event_fog) { return; }
    g_song = song; g_event_fog = event_fog;
    sounds_set_event_song(song);
    sounds_set_event_fog(event_fog);
    ambience_song_again();
}

/* The forced fog: held while want, the weather before it given back after. */
static void follow_fog(int want, int witches)
{
    Weather w;

    if (want == g_fog_held) { return; }
    /* The mist yields to anything else holding the weather; the witches' fog takes it and gives it back. */
    if (want && !witches && weather_forced() >= 0) { return; }
    weather_state(&w);
    if (want) {
        g_kept_forced = weather_forced();
        g_kept_kind = w.kind;
        weather_force(WEATHER_FOG);
    } else if (weather_forced() != WEATHER_FOG) {
        /* Something else took the weather while ours was held (a Daedra's storm): it is theirs now, nothing to give back. */
    } else if (g_kept_forced >= 0) {
        weather_force(g_kept_forced);
    } else {
        /* Back toward what the odds had rolled, then to the odds. */
        weather_force(g_kept_kind);
        weather_force(-1);
    }
    g_fog_held = want;
}

/*
 * A save and a load. The fog held is no weather of the world's: a save notes the kind the odds had rolled under it (or the kind held before it), and a load lets it go
 * before the loaded game's weather is set. Without the forgetting, the next frame gave the loaded game the last game's weather back (the fog's end restored what was kept
 * before it), and a save made in the fog was loaded with the fog as the odds' own, outlasting the mist or the burning (docs/fixed-bugs.md).
 */
int gfall_event_mood_weather(int kind)
{
    /* Ours only while the fog is ours: one something else took since (the console's weather) is theirs, saved as it is, as follow_fog leaves it. */
    if (!g_fog_held || weather_forced() != WEATHER_FOG) { return kind; }
    return g_kept_forced >= 0 ? g_kept_forced : g_kept_kind;
}

void gfall_event_mood_forget(void)
{
    if (g_fog_held && weather_forced() == WEATHER_FOG) { weather_force(-1); }
    g_fog_held = 0;
    g_kept_forced = -1;
}

static void follow_tint(const OutdoorLook *look, int region)
{
    DaylightTint tint;
    int same_town = region >= 0 && region == g_region;
    int town_moved = look->town.tint != g_tint_kind || look->town.tint_percent != g_tint_percent || look->town.fog != g_town_fog;
    float ease;
    int unit;

    if (!outdoors_tint(look, &tint)) { daylight_tint_none(&tint); }
    if (!g_tint_set || !same_tint(&tint, &g_tint)) {
        if (town_moved || region != g_region) {
            /* A stage moving in the town the player stands in eases over the game's hour; crossing an edge or a door, over a few seconds. */
            ease = same_town ? TINT_STAGE_MINUTES : TINT_EASE_SECONDS;
            unit = same_town ? DAYLIGHT_EASE_MINUTES : DAYLIGHT_EASE_SECONDS;
        } else {
            ease = OUTDOORS_EASE_MINUTES;
            unit = DAYLIGHT_EASE_MINUTES;
        }
        daylight_set_tint(&tint, ease, unit);
        g_tint = tint; g_tint_set = 1;
    }
    g_tint_kind = look->town.tint; g_tint_percent = look->town.tint_percent; g_town_fog = look->town.fog; g_region = region;
}

void gfall_event_mood_step(void)
{
    const WorldState *where = world_where();
    unsigned long minutes = game_state()->minutes;
    OutdoorLook look;
    Weather w;
    float lit, masser;
    int region = -1, index = -1, outdoors = where->where.kind == WHERE_WORLD, climate, rolled, mist;

    mem_zero(&look, sizeof(look));
    look.town.song = EVENT_SONG_NONE;
    if (events_town_underfoot(&region, &index)) {
        if (events_on()) { events_town_ambience(region, &look.town); }
        look.haunted = outdoors_haunted(region, index, minutes);
    } else {
        region = index = -1;
    }
    weather_state(&w);
    climate = travel_climate(where->px, where->py);
    look.sandy = outdoors_sandy(climate, w.kind);
    look.eclipse = outdoors_eclipse(minutes);
    lit = moonsky_light(minutes, &masser);
    look.moonlit = outdoors_moonlight(minutes, lit, masser, look.moon);
    /* The mist asks what the odds rolled, not the fog it forced itself. */
    rolled = g_fog_held ? g_kept_kind : w.kind;
    mist = outdoors && outdoors_misty(minutes, climate, clock_season(), rolled == WEATHER_SUNNY || rolled == WEATHER_CLOUDY);
    /* The tint first: it reads the town's fog last handed on to know whether the town changed. */
    follow_tint(&look, region);
    follow_fog(look.town.fog || mist, look.town.fog);
    follow_song(look.haunted ? EVENT_SONG_HAUNTED : look.town.song, look.town.fog);
    /* An eclipse beginning, out of doors: the street runs for shelter. */
    if (look.eclipse > 0.0f && g_eclipse <= 0.0f && outdoors) {
        const Body *body = move_body();

        people_scare(body->feet[0], body->feet[2], ECLIPSE_SCARE_RADIUS, ECLIPSE_SCARE_SECONDS);
    }
    g_eclipse = look.eclipse;
}
