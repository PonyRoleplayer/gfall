#include <stdio.h>
#include <string.h>
#include "check_events.h"
#include "check_util.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/outdoors.h"
#include "game/dagger/play/moonsky.h"
#include "game/dagger/formats/climate.h"
#include "engine/scene/clock.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/config.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/play/combat/combat.h"
#include "engine/scene/weather.h"
#include "engine/core/mem.h"

/*
 * The region events (docs/game-events.md 13.1): the stages' days, the end within EVENTS_DAYS_MOST, the war's battle, a flag given a length, the board's rumour while an event runs, the
 * switch, the chains, a resting event, and the share of region-days with an event over years of rolls (the user's 1 town in 10).
 */

/* How often (6.2): the years of month's rolls the test plays, and the share of region-days with an event it accepts round the user's 1 in 10 (EVENTS_TEST_SHARE_*, in a thousand). */
#define EVENTS_TEST_YEARS 30
#define EVENTS_TEST_SHARE_LEAST 70
#define EVENTS_TEST_SHARE_MOST 135
#define EVENTS_TEST_PERMILLE 1000
/* How close a tint's multiplier must be to its arithmetic (floats). */
#define TINT_TEST_CLOSE 0.001f
/* A day far into a game, the tests' start (any day past the rests works). */
#define EVENTS_TEST_DAY 1000u
/* The plague's lengths whose quarters 6.1 states: 5 days are 1, 3 and 1; 30 are 7, 15 and 8. */
#define EVENTS_TEST_SHORT 5
#define EVENTS_TEST_LONG 30
static const int g_short_stages[3] = { 1, 3, 1 };
static const int g_long_stages[3] = { 7, 15, 8 };
/* Powers that make a rout certain (one side a hundred, the other the floor) and a truce certain (both alike), allies taken away. */
#define EVENTS_TEST_STRONG 100
#define EVENTS_TEST_WEAK 1
#define EVENTS_TEST_EVEN 50

/* The clock moved as the tests of the law move it (the state is the game's, read-only but for them). */
#define STATE_EDIT ((GameState *)game_state())
static void set_day(df_u32 day) { STATE_EDIT->minutes = day * MINUTES_PER_DAY; }

/* One day of the clock at its minute, as politics_minute calls it. */
static void day_step(df_u32 *day)
{
    (*day)++;
    set_day(*day);
    events_day(*day);
}

static void fresh(df_u32 day)
{
    standing_defaults(standing_state());
    politics_defaults(politics_state());
    set_day(day);
    events_start(day);
}

/* A region with a ruler, and a bordering one with a ruler (for a war). */
static int ruled_pair(int *a, int *b)
{
    int r, o;

    for (r = 0; r < REGIONS; r++) {
        if (politics_ruler(r) < 0) { continue; }
        for (o = 0; o < REGIONS; o++) {
            if (o != r && politics_ruler(o) >= 0 && regions_border(r, o)) { *a = r; *b = o; return 1; }
        }
    }
    return 0;
}

/* A plague's stages, day by day: their lengths from its whole. */
static void check_quarters(int region, int total, const int *expect)
{
    df_u32 day = EVENTS_TEST_DAY;
    int stage, last = EVENT_BEGINNING, length = 0, ok = 1, seen = 0, guard;
    char what[96];

    fresh(day);
    check_expect(events_begin(region, EVENT_PLAGUE, -1, total), "events: a plague did not begin");
    for (guard = 0; guard <= EVENTS_DAYS_MOST + 1; guard++) {
        if (!events_running(region, EVENT_PLAGUE, &stage)) { break; }
        if (stage != last) { ok &= length == expect[last]; last = stage; length = 0; seen++; }
        length++;
        day_step(&day);
    }
    ok &= seen == 2 && length == expect[EVENT_END] && guard == total;
    sprintf(what, "events: a plague of %d days is not %d, %d and %d", total, expect[0], expect[1], expect[2]);
    check_expect(ok, what);
    check_expect(!region_flag(region, REGION_PLAGUE_BEGINNING) && !region_flag(region, REGION_PLAGUE_ONGOING) && !region_flag(region, REGION_PLAGUE_ENDING),
                 "events: a plague over left a flag set");
}

/* Every event, drawn its own length, ends within EVENTS_DAYS_MOST days of its start; the persecution's 10..100 is held to 30. */
static void check_ends(int region, int other)
{
    df_u32 day;
    int kind, days, ok = 1, tries;

    for (tries = 0; tries < 20; tries++) {
        for (kind = 0; kind < EVENTS_KINDS; kind++) {
            day = EVENTS_TEST_DAY;
            fresh(day);
            if (!events_begin(region, kind, kind == EVENT_WAR ? other : -1, 0)) { ok = 0; continue; }
            for (days = 0; days <= EVENTS_DAYS_MOST && events_running(region, kind, 0); days++) { day_step(&day); }
            ok &= !events_running(region, kind, 0);
        }
    }
    check_expect(ok, "events: an event did not end within 30 days of its start");
}

/* The war: declared, ongoing, then the battle; a rout is won and lost on the two, a truce clears both and both rest. */
static void check_war(int a, int b)
{
    StandingState *st = standing_state();
    int fa = politics_ruler(a), fb = politics_ruler(b), j, stage;
    df_u32 day = EVENTS_TEST_DAY;

    fresh(day);
    for (j = 0; j < FACTION_LINKS; j++) { st->ally[fa][j] = st->ally[fb][j] = -1; }
    st->power[fa] = EVENTS_TEST_STRONG; st->power[fb] = EVENTS_TEST_WEAK;
    check_expect(events_begin(a, EVENT_WAR, b, 1) && events_war_other(a) == b && events_war_other(b) == a &&
                 region_flag(a, REGION_WAR_BEGINNING) && region_flag(b, REGION_WAR_BEGINNING), "events: a war did not begin on both sides");
    day_step(&day);
    check_expect(events_running(a, EVENT_WAR, &stage) && stage == EVENT_MIDDLE && region_flag(b, REGION_WAR_ONGOING), "events: a war declared did not go on");
    day_step(&day);
    check_expect(region_flag(a, REGION_WAR_WON) && region_flag(b, REGION_WAR_LOST) && events_running(b, EVENT_WAR, &stage) && stage == EVENT_END,
                 "events: a rout did not set won and lost");
    day_step(&day);
    check_expect(!events_running(a, EVENT_WAR, 0) && !region_flag(a, REGION_WAR_WON) && !region_flag(b, REGION_WAR_LOST) &&
                 events_state()->ev[b][EVENT_WAR].stage == EVENT_LOST && events_state()->ev[a][EVENT_WAR].rest_until > day,
                 "events: a war won and lost did not end, rest and remember the loss");
    check_expect(events_chance(b, EVENT_FAMINE) == EVENTS_GATE + EVENTS_CHAIN_WAR_FAMINE, "events: a war lost did not raise the famine's gate by its chain");
    /* A truce: alike, no rout. */
    day = EVENTS_TEST_DAY;
    fresh(day);
    for (j = 0; j < FACTION_LINKS; j++) { st->ally[fa][j] = st->ally[fb][j] = -1; }
    st->power[fa] = st->power[fb] = EVENTS_TEST_EVEN;
    events_begin(a, EVENT_WAR, b, 1);
    day_step(&day); day_step(&day);
    check_expect(!events_running(a, EVENT_WAR, 0) && !events_running(b, EVENT_WAR, 0) && !region_flag(a, REGION_WAR_ONGOING) && !region_flag(b, REGION_WAR_ONGOING) &&
                 events_state()->ev[a][EVENT_WAR].rest_until > day && events_state()->ev[b][EVENT_WAR].rest_until > day,
                 "events: a war with no rout did not end in a truce, both resting");
    check_expect(!events_war_declared(a, b), "events: a war began between regions resting from one");
}

/* The board (9): the event's rumour while it runs, gone the day it clears. A flag with no length is given one; with the switch off nothing moves. */
static void check_board_and_flags(int region)
{
    PoliticsState *po = politics_state();
    char board[RUMOUR_TEXT * 4];
    df_u32 day = EVENTS_TEST_DAY;
    int i, days;

    fresh(day);
    for (i = 0; i < RUMOURS_MOST; i++) { po->rumour[i].used = 0; }
    events_begin(region, EVENT_WITCHES, -1, 2);
    check_expect(politics_board(region, board, sizeof(board)) > 0, "events: witch burnings begun wrote nothing on the board");
    day_step(&day); day_step(&day);
    check_expect(!events_running(region, EVENT_WITCHES, 0) && !politics_board(region, board, sizeof(board)), "events: the board kept an event's rumour after it cleared");
    /* A flag FALL.EXE's rounds set, with no length: the next day gives it one, within the cap. */
    fresh(day);
    region_flag_set(region, REGION_FAMINE_ONGOING);
    check_expect(!events_running(region, EVENT_FAMINE, 0), "events: a flag with no length counted as running before the day gave it one");
    day_step(&day);
    days = events_days_left(region, EVENT_FAMINE);
    check_expect(events_running(region, EVENT_FAMINE, &i) && i == EVENT_MIDDLE && days >= 1 && days <= EVENTS_DAYS_MOST, "events: a flag with no length was not given one");
    /* The switch off: the day's step and the roll do nothing. */
    {
        Config c = *game_config();

        c.flags |= CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
        day_step(&day);
        check_expect(events_state()->ev[region][EVENT_FAMINE].days == days && !events_running(region, EVENT_FAMINE, 0), "events: the day's step ran with the switch off");
        c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    }
}

/* The chains raise exactly their constants (6.3), and a resting event does not start (6.1). */
static void check_chains(int a, int b)
{
    df_u32 day = EVENTS_TEST_DAY;
    int base, k, started;

    fresh(day);
    base = events_chance(a, EVENT_PLAGUE);
    region_flag_set(a, REGION_FAMINE_ONGOING);
    check_expect(events_chance(a, EVENT_PLAGUE) == base + EVENTS_CHAIN_FAMINE_PLAGUE, "events: a famine did not raise the plague's gate by its chain");
    region_flag_clear(a, REGION_FAMINE_ONGOING);
    region_flag_set(b, REGION_PLAGUE_ONGOING);
    check_expect(events_chance(a, EVENT_PLAGUE) == base + EVENTS_CHAIN_SPREAD, "events: a neighbour's plague did not raise the gate by its chain");
    region_flag_clear(b, REGION_PLAGUE_ONGOING);
    base = events_chance(a, EVENT_CRIME);
    region_flag_set(a, REGION_FAMINE_BEGINNING);
    check_expect(events_chance(a, EVENT_CRIME) == base + EVENTS_CHAIN_HUNGER_CRIME, "events: a famine did not raise the crime wave's roll by its chain");
    if (events_chance(a, EVENT_TEMPLE) >= 0) {
        region_flag_clear(a, REGION_FAMINE_BEGINNING);
        base = events_chance(a, EVENT_TEMPLE);
        region_flag_set(a, REGION_PLAGUE_BEGINNING);
        check_expect(events_chance(a, EVENT_TEMPLE) == base + EVENTS_CHAIN_SCAPEGOAT, "events: a plague did not raise the persecution's roll by its chain");
    }
    /* Resting: a region whose six all rest starts none over many months. */
    fresh(day);
    for (k = 0; k < EVENTS_KINDS; k++) { events_state()->ev[a][k].rest_until = day + EVENTS_ROLL_DAYS * EVENTS_TEST_YEARS; }
    started = 0;
    for (k = 0; k < EVENTS_ROLL_DAYS * EVENTS_TEST_YEARS / 2; k++) {
        int kind;

        day_step(&day);
        for (kind = 0; kind < EVENTS_KINDS; kind++) { started |= events_running(a, kind, 0); }
    }
    check_expect(!started, "events: a resting event started");
}

/* The same seed rolls the same events. */
static void check_seeded(void)
{
    static EventsState first;
    static PoliticsState first_politics;
    df_u32 day;
    int pass;

    df_u32 stream = game_state()->random;

    for (pass = 0; pass < 2; pass++) {
        day = EVENTS_TEST_DAY;
        /* The politics' defaults draw from the game's stream: both passes from the same. */
        STATE_EDIT->random = stream;
        fresh(day);
        events_state()->draw = 1u;
        events_state()->last_roll = 0;
        day_step(&day);
        if (!pass) { first = *events_state(); memcpy(first_politics.flags, politics_state()->flags, sizeof(first_politics.flags)); }
    }
    check_expect(!memcmp(&first, events_state(), sizeof(first)) && !memcmp(first_politics.flags, politics_state()->flags, sizeof(first_politics.flags)),
                 "events: the same seed did not roll the same events");
}

/* The mood (7.1, 7.2): each event's numbers, and several at once combined. */
static void check_mood(int a, int b)
{
    TownMood m;
    df_u32 day = EVENTS_TEST_DAY;
    int i;

    fresh(day);
    check_expect(!events_town_mood(a, 0, &m) && !m.people_percent && !m.armed_percent, "events: an ordinary day had a mood");
    /* Two days a stage: the plague below meets the war still ongoing. */
    events_begin(a, EVENT_WAR, b, 2);
    check_expect(events_town_mood(a, 0, &m) && m.armed_percent == MOOD_WAR_BEGIN_ARMED && m.watch_of_armed == MOOD_WATCH_OF_ARMED && m.armoured && m.people_percent == MOOD_PEOPLE_USUAL,
                 "events: a war declared is not 40 armed in 100, half the watch, in plate");
    day_step(&day); day_step(&day);
    check_expect(events_town_mood(a, 0, &m) && m.armed_percent == MOOD_WAR_ARMED && m.armoured, "events: a war ongoing is not the user's 80 armed in 100");
    /* The plague's middle with the war: the fewest people, the most armed, in plate, not festive. */
    events_begin(a, EVENT_PLAGUE, -1, EVENTS_TEST_SHORT);
    day_step(&day);
    check_expect(events_town_mood(a, 0, &m) && m.people_percent == MOOD_PLAGUE_PEOPLE && m.armed_percent == MOOD_WAR_ARMED && m.armoured && !m.festive,
                 "events: a war and a plague at once did not combine to the fewest people and the most armed");
    /* Won alone: festive. */
    fresh(day);
    for (i = 0; i < FACTION_LINKS; i++) { standing_state()->ally[politics_ruler(a)][i] = standing_state()->ally[politics_ruler(b)][i] = -1; }
    standing_state()->power[politics_ruler(a)] = EVENTS_TEST_STRONG; standing_state()->power[politics_ruler(b)] = EVENTS_TEST_WEAK;
    events_begin(a, EVENT_WAR, b, 1);
    day_step(&day); day_step(&day);
    check_expect(events_town_mood(a, 0, &m) && m.festive && m.people_percent == MOOD_WAR_WON_PEOPLE && !m.armed_percent, "events: a war won is not a festive street");
    {
        /* Its outdoors (docs/game-events-ambience.md 3): the regular song and the fanfare; a war lost neither, no drums. */
        TownAmbience am;

        check_expect(events_town_ambience(a, &am) && am.war_won && !am.war && am.song == EVENT_SONG_NONE, "events: a war won is not its fanfare with the regular song");
        check_expect(!events_town_ambience(b, &am) && !am.war_won && !am.war, "events: a war lost has a fanfare, drums or a song");
    }
    check_expect(events_town_mood(b, 0, &m) && !m.festive && m.people_percent == MOOD_WAR_LOST_PEOPLE && m.armed_percent == MOOD_WAR_LOST_ARMED && m.armoured,
                 "events: a war lost is not a thin, armed street");
    fresh(day);
    events_begin(a, EVENT_FAMINE, -1, 0);
    check_expect(events_town_mood(a, 0, &m) && m.people_percent == MOOD_FAMINE_PEOPLE && !m.armed_percent, "events: a famine is not 60 in 100 of the people");
    fresh(day);
    events_begin(a, EVENT_TEMPLE, -1, 0);
    check_expect(events_town_mood(a, 0, &m) && m.people_percent == MOOD_PEOPLE_USUAL && (politics_temple(a) < 0 || m.temple_faction == politics_state()->persecuted[a]),
                 "events: a persecution's street is not the usual, with its temple named");
}

/* Shut shops (8.1): only the shops, about 1 in EVENTS_SHUT_ONE_IN over many keys while the plague is ongoing, none outside its middle. */
#define SHUT_TEST_KEYS 3000
#define SHUT_TEST_PERMILLE_LEAST 280
#define SHUT_TEST_PERMILLE_MOST 390
static void check_shut(int region)
{
    df_u32 day = EVENTS_TEST_DAY, key;
    int shut = 0, others = 0, before = 0;

    fresh(day);
    events_begin(region, EVENT_PLAGUE, -1, EVENTS_TEST_LONG);
    for (key = 1; key <= SHUT_TEST_KEYS; key++) { before += events_building_shut(region, key, BUILDING_GENERAL); }
    day_step(&day);
    while (events_days_left(region, EVENT_PLAGUE) && events_state()->ev[region][EVENT_PLAGUE].stage != EVENT_MIDDLE) { day_step(&day); }
    for (key = 1; key <= SHUT_TEST_KEYS; key++) {
        shut += events_building_shut(region, key, BUILDING_GENERAL);
        others += events_building_shut(region, key, BUILDING_TEMPLE) + events_building_shut(region, key, BUILDING_TAVERN) + events_building_shut(region, key, BUILDING_BANK) +
                  events_building_shut(region, key, BUILDING_GUILD_HALL) + events_building_shut(region, key, BUILDING_HOUSE1);
    }
    check_expect(!before, "events: a shop shut in a plague's first stage");
    check_expect(shut * EVENTS_TEST_PERMILLE >= SHUT_TEST_KEYS * SHUT_TEST_PERMILLE_LEAST && shut * EVENTS_TEST_PERMILLE <= SHUT_TEST_KEYS * SHUT_TEST_PERMILLE_MOST,
                 "events: not about 1 shop in 3 shut while a plague is ongoing");
    check_expect(!others, "events: a temple, a tavern, a bank, a guild hall or a house shut in a plague");
}

/* "Any news" (9): with no faction news the general gossip, said in full (no macro left, none naming no one); with news, the gossip now and then and the news the rest. */
#define GOSSIP_TEST_ASKS 200
static void check_gossip(void)
{
    PoliticsState *po = politics_state();
    char said[RUMOUR_TEXT];
    int i, gossip = 0, news = 0, whole = 1;

    fresh(EVENTS_TEST_DAY);
    for (i = 0; i < RUMOURS_MOST; i++) { po->rumour[i].used = 0; }
    for (i = 0; i < GOSSIP_TEST_ASKS; i++) {
        if (!politics_news(said, (int)sizeof(said))) { whole = 0; continue; }
        whole &= strchr(said, '%') == 0 && said[0] != 0;
    }
    check_expect(whole, "events: with no faction news, any news did not say the general gossip whole");
    po->rumour[0].used = 1; po->rumour[0].flags = NEWSFLAG_FACTION; po->rumour[0].kind = NEWS_ALLIANCE;
    po->rumour[0].expires = game_state()->minutes + RUMOUR_LIFE; df_copy(po->rumour[0].text, "A faction's news.", RUMOUR_TEXT);
    for (i = 0; i < GOSSIP_TEST_ASKS; i++) {
        if (!politics_news(said, (int)sizeof(said))) { continue; }
        if (!strcmp(said, "A faction's news.")) { news++; } else { gossip++; }
    }
    check_expect(gossip > 0 && news > gossip, "events: with faction news, any news did not say mostly the news and now and then the gossip");
}

/* The songs (docs/game-events-ambience.md 3, 4): the event's song on a fair day and in the witches' fog, the weather's otherwise; the town's song by the events' order. */
static int song_is(const char *name, const char *want) { return name && df_eq(name, want); }
static int song_in_sneak(const char *name)
{
    unsigned k;

    /* Every pick until the list comes round to its first again. */
    for (k = 0; k == 0 || sounds_sneak(k) != sounds_sneak(0); k++) { if (song_is(name, sounds_sneak(k))) { return 1; } }
    return 0;
}
static void check_songs(int a, int b)
{
    Soundscape town, dungeon;
    TownAmbience am;
    const char *regular_rain, *regular_night, *regular_overcast;
    df_u32 day = EVENTS_TEST_DAY;

    sounds_scape(&town, SCAPE_TOWN, 0);
    sounds_scape(&dungeon, SCAPE_DUNGEON, 0);
    sounds_set_event_song(EVENT_SONG_NONE);
    regular_rain = town.song(&town, WEATHER_RAIN, 0);
    regular_night = town.song(&town, WEATHER_SUNNY, 1);
    regular_overcast = town.song(&town, WEATHER_FOG, 0);
    sounds_set_event_song(EVENT_SONG_PLAGUE);
    check_expect(song_is(town.song(&town, WEATHER_SUNNY, 0), "GBAD.HMI") && song_is(town.song(&town, WEATHER_CLOUDY, 0), "GBAD.HMI"), "songs: a plague town's fair day is not the dark song");
    check_expect(town.song(&town, WEATHER_RAIN, 0) == regular_rain && town.song(&town, WEATHER_SUNNY, 1) == regular_night && town.song(&town, WEATHER_FOG, 0) == regular_overcast,
                 "songs: a plague took the rain's, the night's or a natural fog's song");
    check_expect(!song_is(dungeon.song(&dungeon, WEATHER_SUNNY, 0), "GBAD.HMI"), "songs: an event's song played in a dungeon");
    sounds_set_event_song(EVENT_SONG_TENSE);
    check_expect(song_in_sneak(town.song(&town, WEATHER_SUNNY, 0)), "songs: a tense town's fair day is not a sneaking song");
    sounds_set_event_song(EVENT_SONG_WITCHES);
    sounds_set_event_fog(1);
    check_expect(song_is(town.song(&town, WEATHER_FOG, 0), "GEERIE.HMI") && song_is(town.song(&town, WEATHER_SUNNY, 0), "GEERIE.HMI"), "songs: a witch burning's fog or fair day is not the eerie song");
    /* The witches' fog over a plague is the event's too: the plague's song, the first by the order. */
    sounds_set_event_song(EVENT_SONG_PLAGUE);
    check_expect(song_is(town.song(&town, WEATHER_FOG, 0), "GBAD.HMI"), "songs: the witches' fog over a plague did not give the plague's song");
    sounds_set_event_fog(0);
    sounds_set_event_song(EVENT_SONG_NONE);
    /* The town's song by the order plague, famine, war, witches; a war won or lost and the others regular. */
    fresh(day);
    check_expect(!events_town_ambience(a, &am) && am.song == EVENT_SONG_NONE, "songs: a town at peace has an event song");
    events_begin(a, EVENT_WITCHES, -1, EVENTS_DAYS_MOST);
    events_town_ambience(a, &am);
    check_expect(am.song == EVENT_SONG_WITCHES, "songs: witches burning do not give the eerie song");
    events_begin(a, EVENT_WAR, b, EVENTS_DAYS_MOST);
    events_town_ambience(a, &am);
    check_expect(am.song == EVENT_SONG_TENSE, "songs: a war does not come before the witches");
    events_begin(a, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    events_town_ambience(a, &am);
    check_expect(am.song == EVENT_SONG_PLAGUE, "songs: a plague does not come first");
    check_expect(am.plague && am.war && am.witches && !am.famine && !am.war_won, "songs: the town's events for its noises are not the plague, the war and the witches");
    {
        /* With the switch off a town in trouble is a regular town. */
        Config c = *game_config();

        c.flags |= CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
        check_expect(!events_town_ambience(a, &am) && !am.plague && am.song == EVENT_SONG_NONE, "songs: a town's events showed outdoors with the switch off");
        c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    }
    fresh(day);
    events_begin(a, EVENT_CRIME, -1, EVENTS_DAYS_MOST);
    events_begin(a, EVENT_TEMPLE, -1, EVENTS_DAYS_MOST);
    check_expect(!events_town_ambience(a, &am), "songs: a crime wave or a persecution changed the song");
}

/* The tint and the fog (docs/game-events-ambience.md 5.2, 5.3, 6): each stage's strength, one tint at a time, the layers' arithmetic, the pyre smoke. */
static int tint_near(float a, float b) { float d = a - b; return d < TINT_TEST_CLOSE && d > -TINT_TEST_CLOSE; }
static void check_tints(int a, int b)
{
    static const float plague[3] = TINT_PLAGUE, plague_night[3] = TINT_PLAGUE_NIGHT;
    static const df_u8 pyre_day[3] = FOG_PYRE_DAY;
    StandingState *st = standing_state();
    TownAmbience am;
    DaylightTint t;
    df_u32 day = EVENTS_TEST_DAY;
    int c, ok, j;

    fresh(day);
    events_town_ambience(a, &am);
    check_expect(am.tint == TOWN_TINT_NONE && !am.fog && !events_town_tint(&am, &t) && t.day[DAYLIGHT_LAND][0] == 1.0f && !t.fog_own, "tints: a town at peace is tinted");
    /* The plague: half at its beginning, full at its worst; the land the colour itself at full, the day's sky half of it, the night's sky and fog the night colour. */
    events_begin(a, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    events_town_ambience(a, &am);
    check_expect(am.tint == TOWN_TINT_PLAGUE && am.tint_percent == TINT_STAGE_HALF, "tints: a plague's beginning is not half its tint");
    while (events_days_left(a, EVENT_PLAGUE) && events_state()->ev[a][EVENT_PLAGUE].stage != EVENT_MIDDLE) { day_step(&day); }
    events_town_ambience(a, &am);
    check_expect(am.tint_percent == TINT_STAGE_FULL && events_town_tint(&am, &t), "tints: a plague at its worst is not its full tint");
    for (c = 0, ok = 1; c < 3; c++) {
        ok &= tint_near(t.day[DAYLIGHT_LAND][c], plague[c]) && tint_near(t.night[DAYLIGHT_LAND][c], plague[c]) && tint_near(t.day[DAYLIGHT_FOG][c], plague[c]);
        ok &= tint_near(t.day[DAYLIGHT_SKY][c], 1.0f - (1.0f - plague[c]) * (float)TINT_SKY_SHARE / (float)PERCENT);
        ok &= tint_near(t.night[DAYLIGHT_SKY][c], plague_night[c]) && tint_near(t.night[DAYLIGHT_FOG][c], plague_night[c]);
    }
    check_expect(ok && !t.fog_own, "tints: a plague's layers are not the colour, the sky's share and the night colour");
    /* With a war too: the plague's tint, one at a time. With witches: the pyre smoke, the plague's tint kept on the land. */
    events_begin(a, EVENT_WAR, b, EVENTS_DAYS_MOST);
    events_begin(a, EVENT_WITCHES, -1, EVENTS_DAYS_MOST);
    events_town_ambience(a, &am);
    events_town_tint(&am, &t);
    check_expect(am.tint == TOWN_TINT_PLAGUE && am.fog && t.fog_own && t.fog_day[0] == pyre_day[0] && t.fog_day[2] == pyre_day[2] && tint_near(t.day[DAYLIGHT_LAND][2], plague[2]),
                 "tints: a plague, a war and witches are not the plague's tint under the pyre smoke");
    /* The war alone: half declared, full ongoing, none won or lost. */
    fresh(day);
    for (j = 0; j < FACTION_LINKS; j++) { st->ally[politics_ruler(a)][j] = st->ally[politics_ruler(b)][j] = -1; }
    st->power[politics_ruler(a)] = EVENTS_TEST_STRONG; st->power[politics_ruler(b)] = EVENTS_TEST_WEAK;
    events_begin(a, EVENT_WAR, b, 1);
    events_town_ambience(a, &am);
    check_expect(am.tint == TOWN_TINT_WAR && am.tint_percent == TINT_STAGE_HALF, "tints: a war declared is not half its tint");
    day_step(&day);
    events_town_ambience(a, &am);
    check_expect(am.tint == TOWN_TINT_WAR && am.tint_percent == TINT_STAGE_FULL, "tints: a war ongoing is not its full tint");
    day_step(&day);
    events_town_ambience(a, &am);
    check_expect(am.tint == TOWN_TINT_NONE, "tints: a war won is tinted");
    events_town_ambience(b, &am);
    check_expect(am.tint == TOWN_TINT_NONE, "tints: a war lost is tinted");
    /* Witches alone: the fog and its smoke, no tint on the land. */
    fresh(day);
    events_begin(a, EVENT_WITCHES, -1, EVENTS_DAYS_MOST);
    events_town_ambience(a, &am);
    check_expect(am.fog && am.tint == TOWN_TINT_NONE && events_town_tint(&am, &t) && t.fog_own && t.day[DAYLIGHT_LAND][1] == 1.0f, "tints: witches alone are not the smoke on an untinted land");
}

/* How often (6.2, 13.1): years of the clock over the regions with a ruler, the politics' rounds among them; the share of region-days with an event, printed, near 1 in 10. */
static void check_share(void)
{
    df_u32 day, end, minute;
    long region_days = 0, troubled = 0;
    int region, kind, ruled[REGIONS], share;
    long per_kind[EVENTS_KINDS];

    standing_defaults(standing_state());
    set_day(EVENTS_TEST_DAY);
    politics_start(game_state()->minutes);
    events_start(EVENTS_TEST_DAY);
    for (region = 0; region < REGIONS; region++) { ruled[region] = politics_ruler(region) >= 0; }
    for (kind = 0; kind < EVENTS_KINDS; kind++) { per_kind[kind] = 0; }
    end = EVENTS_TEST_DAY + EVENTS_TEST_YEARS * DAYS_PER_YEAR;
    for (day = EVENTS_TEST_DAY + 1; day <= end; day++) {
        minute = day * MINUTES_PER_DAY;
        STATE_EDIT->minutes = minute;
        politics_minute(minute);
        for (region = 0; region < REGIONS; region++) {
            int any = 0;

            if (!ruled[region]) { continue; }
            region_days++;
            for (kind = 0; kind < EVENTS_KINDS; kind++) { if (events_running(region, kind, 0)) { any = 1; per_kind[kind]++; } }
            troubled += any;
        }
    }
    share = region_days ? (int)(troubled * EVENTS_TEST_PERMILLE / region_days) : 0;
    printf("events: %d in 1000 region-days with an event over %d years (war %ld, plague %ld, famine %ld, witches %ld, crime %ld, temple %ld region-days)\n",
           share, EVENTS_TEST_YEARS, per_kind[EVENT_WAR], per_kind[EVENT_PLAGUE], per_kind[EVENT_FAMINE], per_kind[EVENT_WITCHES], per_kind[EVENT_CRIME], per_kind[EVENT_TEMPLE]);
    check_expect(share >= EVENTS_TEST_SHARE_LEAST && share <= EVENTS_TEST_SHARE_MOST, "events: the share of towns with an event is not near the user's 1 in 10");
}

/*
 * The outdoors beyond the hour (play/outdoors.h; docs/game-additions.md 3, 32, 54, 66): the rules as functions of the clock, the climate
 * and the weather, and their tints multiplied together.
 */
static void check_outdoors(void)
{
    static const int eclipse_days[ECLIPSE_COUNT] = ECLIPSE_DAYS;
    static const float plague[3] = TINT_PLAGUE;
    static const df_u8 pyre_day[3] = FOG_PYRE_DAY, sand_day[3] = SAND_FOG_DAY;
    unsigned long year = MINUTES_PER_YEAR * 10ul, day = year + (unsigned long)eclipse_days[0] * MINUTES_PER_DAY, other = day + MINUTES_PER_DAY;
    OutdoorLook look;
    DaylightTint t;
    float rgb[3];
    int misty = 0, days, c, ok;

    /* An eclipse: dark at noon and for the minutes round it, fading out, none past the fade or on another day; a vampire unburnt while dark. */
    check_expect(outdoors_eclipse(day + ECLIPSE_NOON) == 1.0f && outdoors_eclipse(day + ECLIPSE_NOON + ECLIPSE_DARK_MINUTES / 2) == 1.0f &&
                 outdoors_eclipse(day + ECLIPSE_NOON - ECLIPSE_DARK_MINUTES / 2) == 1.0f, "outdoors: an eclipse is not dark at its noon");
    check_expect(outdoors_eclipse(day + ECLIPSE_NOON + ECLIPSE_DARK_MINUTES / 2 + ECLIPSE_FADE_MINUTES / 2) > 0.0f &&
                 outdoors_eclipse(day + ECLIPSE_NOON + ECLIPSE_DARK_MINUTES / 2 + ECLIPSE_FADE_MINUTES / 2) < 1.0f, "outdoors: an eclipse does not fade");
    check_expect(outdoors_eclipse(day + ECLIPSE_NOON + ECLIPSE_DARK_MINUTES / 2 + ECLIPSE_FADE_MINUTES) == 0.0f && outdoors_eclipse(other + ECLIPSE_NOON) == 0.0f &&
                 outdoors_eclipse(day + DAWN_MINUTE + 1) == 0.0f, "outdoors: an eclipse outlasts its fade, or darkens another day or the morning");
    check_expect(outdoors_unburnt(day + ECLIPSE_NOON) && !outdoors_unburnt(other + ECLIPSE_NOON), "outdoors: an eclipse does not keep the sun off a vampire, or another day does");
    /* The sand: the desert's overcast and fog, not its clear sky, not the woods' fog. */
    check_expect(outdoors_sandy(CLIMATE_DESERT, WEATHER_FOG) && outdoors_sandy(CLIMATE_DESERT2, WEATHER_OVERCAST) && !outdoors_sandy(CLIMATE_DESERT, WEATHER_SUNNY) &&
                 !outdoors_sandy(CLIMATE_WOODLANDS, WEATHER_FOG), "outdoors: the sand is not the desert's haze alone");
    /* Moonlight: none by day; at night darkest unlit, brightest full and clear, Masser's share leaning red. */
    check_expect(!outdoors_moonlight(year + ECLIPSE_NOON, 1.0f, 0.0f, rgb), "outdoors: moonlight by day");
    check_expect(outdoors_moonlight(year, 0.0f, 0.0f, rgb) && check_near(rgb[0], MOONLIGHT_DARKEST, 0.001f) && check_near(rgb[2], MOONLIGHT_DARKEST, 0.001f),
                 "outdoors: an unlit night is not the darkest");
    check_expect(outdoors_moonlight(year, 1.0f, 0.0f, rgb) && check_near(rgb[0], MOONLIGHT_BRIGHTEST, 0.001f) && check_near(rgb[1], MOONLIGHT_BRIGHTEST, 0.001f),
                 "outdoors: two full clear moons are not the brightest, or Secunda's light leans red");
    check_expect(outdoors_moonlight(year, 1.0f, 1.0f, rgb) && rgb[1] < rgb[0] && rgb[2] < rgb[0], "outdoors: Masser's light does not lean red");
    check_expect(moonsky_light(year + DUSK_MINUTE + MINUTES_PER_HOUR * 6ul, 0) >= 0.0f && moonsky_light(year, 0) <= MOON_LIGHT_MASSER + MOON_LIGHT_SECUNDA,
                 "outdoors: the moons' light is out of its range");
    /* The mist: some fair mornings in the woods in its hours, none out of them, under rain, or in the desert. */
    for (days = 0; days < PERCENT; days++) {
        unsigned long morning = year + (unsigned long)days * MINUTES_PER_DAY + MIST_FROM;

        misty += outdoors_misty(morning, CLIMATE_WOODLANDS, CLOCK_SPRING, 1);
        check_expect(!outdoors_misty(morning - 1u, CLIMATE_WOODLANDS, CLOCK_SPRING, 1) && !outdoors_misty(morning - MIST_FROM + MIST_UNTIL, CLIMATE_WOODLANDS, CLOCK_SPRING, 1) &&
                     !outdoors_misty(morning, CLIMATE_WOODLANDS, CLOCK_SPRING, 0) && !outdoors_misty(morning, CLIMATE_DESERT, CLOCK_SPRING, 1), "outdoors: a mist out of its hours, its weather or its climate");
        if (check_failed()) { break; }
    }
    printf("outdoors: %d misty spring mornings of %d in the woods\n", misty, PERCENT);
    check_expect(misty > 0 && misty < PERCENT / 2, "outdoors: the woods' spring mornings are never or mostly misty");
    /* Composed: a plague's land times the moon at night, the pyre's fog over the sand's, the sand's fog where no pyre. */
    mem_zero(&look, sizeof(look));
    check_expect(!outdoors_tint(&look, &t), "outdoors: nothing tints, yet a tint");
    look.town.tint = TOWN_TINT_PLAGUE; look.town.tint_percent = TINT_STAGE_FULL;
    look.moonlit = 1; look.moon[0] = look.moon[1] = look.moon[2] = MOONLIGHT_BRIGHTEST;
    check_expect(outdoors_tint(&look, &t), "outdoors: a plague under the moon is not tinted");
    for (c = 0, ok = 1; c < 3; c++) { ok &= check_near(t.night[DAYLIGHT_LAND][c], plague[c] * MOONLIGHT_BRIGHTEST, 0.001f) && check_near(t.day[DAYLIGHT_LAND][c], plague[c], 0.001f); }
    check_expect(ok, "outdoors: the plague's land and the moon's are not multiplied, or the moon tints the day");
    look.sandy = 1;
    outdoors_tint(&look, &t);
    check_expect(t.fog_own && t.fog_day[0] == sand_day[0], "outdoors: the sand's fog is not its own colour");
    look.town.fog = 1;
    outdoors_tint(&look, &t);
    check_expect(t.fog_own && t.fog_day[0] == pyre_day[0], "outdoors: the sand's fog won over the pyre's");
    look.town.fog = 0; look.sandy = 0; look.moonlit = 0; look.town.tint = 0;
    look.eclipse = 1.0f;
    outdoors_tint(&look, &t);
    check_expect(t.day[DAYLIGHT_LAND][1] < 1.0f && t.night[DAYLIGHT_LAND][1] == 1.0f, "outdoors: an eclipse does not darken the day alone");
}

void check_events(void)
{
    df_u32 minutes = game_state()->minutes, random = game_state()->random;
    Config on = *game_config(), was = *game_config();
    int a, b;

    on.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS;
    config_set(&on);

    if (!ruled_pair(&a, &b)) { check_expect(0, "events: no two bordering regions with rulers"); config_set(&was); return; }
    check_quarters(a, EVENTS_TEST_SHORT, g_short_stages);
    check_quarters(a, EVENTS_TEST_LONG, g_long_stages);
    check_ends(a, b);
    check_war(a, b);
    check_board_and_flags(a);
    check_chains(a, b);
    check_seeded();
    check_mood(a, b);
    check_shut(a);
    check_gossip();
    check_songs(a, b);
    check_tints(a, b);
    check_outdoors();
    check_share();
    /* What the checks left must not reach the game's: no event, the clock and the stream as they were. */
    standing_defaults(standing_state());
    politics_defaults(politics_state());
    events_start(0);
    STATE_EDIT->minutes = minutes;
    STATE_EDIT->random = random;
    config_set(&was);
}
