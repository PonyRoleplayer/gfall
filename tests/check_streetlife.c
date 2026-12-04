/*
 * The street under the region events and the street's talk (split from check_world.c): a war's walkers and the gang it brings, the props of every set and where they stand, the Plague
 * caught, the arrival line and the thieves held, the talk's stance, the app's talk and the watch's hunt (docs/game-events.md 13.1, docs/game-street-talk.md 13.1,
 * docs/game-street-talk-events.md 10.1). They run in Daggerfall's streets, with check_world.c's camera and its place change.
 */
#include <stdio.h>
#include <string.h>
#include "check_streetlife.h"
#include "check_util.h"
#include "../apps/gfall/seam.h"
#include "../apps/gfall/people/people.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/tables/diseases.h"
#include "game/dagger/play/config.h"
#include "../apps/gfall/world/world.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/places/people.h"
#include "game/dagger/places/wres.h"
#include "game/dagger/play/people/chatter.h"
#include "game/dagger/play/people/talkevents.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/play/noises.h"
#include "engine/scene/daylight.h"
#include "engine/scene/weather.h"
#include "engine/scene/clock.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/play/combat/dungeon_internal.h"
#include "engine/scene/stream.h"
#include "engine/ui/cmd.h"
#include "engine/core/mem.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/outdoors.h"
#include "game/dagger/play/magic/enchant.h"
#include "game/dagger/play/travel/travel.h"

/* check_world.c's camera and place change (check_world_camera, check_world_change). */
#define g_camera (*check_world_camera())
/* host_card.c's count of the shadowed strings drawn. */
extern int g_host_strings;

/* A war's street for every town (docs/game-events.md 7.2): the user's 80 armed in 100, half of them the watch, in plate. */
static int war_mood(int region, int index, TownMood *out)
{
    (void)region; (void)index;
    mem_zero(out, sizeof(*out));
    out->people_percent = MOOD_PEOPLE_USUAL; out->armed_percent = MOOD_WAR_ARMED; out->watch_of_armed = MOOD_WATCH_OF_ARMED; out->armoured = 1;
    return 1;
}
/* Streets filled to count the draws, and the shares accepted (in a thousand) round the user's 80 armed in 100 and the half of them the watch. */
#define MOOD_TEST_FILLS 8
#define MOOD_TEST_PERMILLE 1000
#define MOOD_TEST_ARMED_LEAST 700
#define MOOD_TEST_ARMED_MOST 900
#define MOOD_TEST_WATCH_LEAST 350
#define MOOD_TEST_WATCH_MOST 650
/* The looks in plate (people.c's FOLK_LOOK_PLATE and FOLK_LOOK_SORCERER): their archives, the woman's and the man's. */
static int plate_archive(int archive) { return archive == 477 || archive == 478 || archive == 487 || archive == 488; }
static void street_mood_check(void)
{
    df_u16 slots[PEOPLE_SLOTS];
    int fill, i, people = 0, armed = 0, watch = 0, unarmed_folk = 0, n, plate_held = 0;

    /* The game's stream as it was when the check leaves (seed_stream_end): its blows and summons must not move what the later checks draw (the quest sweep's blank count). */
    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    state_pass_minutes((df_u32)((12*60 + 1440 - (int)(game_state()->minutes % 1440u)) % 1440));
    wild_set_mood(war_mood);
    for (fill = 0; fill < MOOD_TEST_FILLS; fill++) {
        for (i = 0; i < PEOPLE_MAX; i++) {
            Entity *e = people_at(i);

            if (e && (people_is_citizen(e) || people_is_guard(e)) && dungeon_index(e) < 0) { e->live = 0; }
        }
        people_fill(&g_camera);
        for (i = 0; i < PEOPLE_MAX; i++) {
            Entity *e = people_at(i);

            if (!e || dungeon_index(e) >= 0 || !(people_is_citizen(e) || people_is_guard(e))) { continue; }
            people++;
            if (people_is_guard(e)) { armed++; watch++; }
            else if (people_is_rider(e) || plate_archive(people_archive(e))) { armed++; }
            else if (people_is_folk(e)) { unarmed_folk++; }
        }
    }
    check_expect(people > 0 && armed * MOOD_TEST_PERMILLE >= people * MOOD_TEST_ARMED_LEAST && armed * MOOD_TEST_PERMILLE <= people * MOOD_TEST_ARMED_MOST,
                 "street mood: a war's street is not about 80 armed in 100");
    check_expect(armed > 0 && watch * MOOD_TEST_PERMILLE >= armed * MOOD_TEST_WATCH_LEAST && watch * MOOD_TEST_PERMILLE <= armed * MOOD_TEST_WATCH_MOST,
                 "street mood: the watch is not about half of a war's armed");
    check_expect(!unarmed_folk, "street mood: a class folk out of plate walked a war's street");
    /* A chunk built under the war holds the looks in plate among its three. */
    n = people_slots(CLIMATE_WOODLANDS, PEOPLE_TOWN(17, 0), slots, PEOPLE_SLOTS);
    for (i = 0; i < n; i++) {
        int file, record;

        if (wres_picture(slots[i], &file, &record) && plate_archive(file)) { plate_held++; }
    }
    check_expect(plate_held > 0, "street mood: a war's chunk does not hold the looks in plate");
    printf("street mood: %d walkers, %d armed, %d of them the watch\n", people, armed, watch);
    /* At war a blow at a class person brings the whole gang in sight (docs/game-events.md 8.4): a guard and another class person at the player's eye turn too, the assault is noted, the
     * watch comes and the street runs. */
    {
        Camera view, swing;
        StrikeInfo strike;
        Entity *victim = 0, *folk = 0, *guard = 0;
        int fleeing = 0;

        move_camera(&view);
        for (i = 0; i < PEOPLE_MAX; i++) {
            Entity *e = people_at(i);

            if (!e || dungeon_index(e) >= 0) { continue; }
            if (people_is_folk(e) && !people_is_rider(e)) { if (!victim) { victim = e; } else if (!folk) { folk = e; } }
            if (people_is_guard(e) && !guard) { guard = e; }
        }
        check_expect(victim && folk && guard, "street gang: a war's street has no two class folk and a guard to try");
        if (victim && folk && guard) {
            folk->x = view.x + 0.5f * df_sin(view.yaw); folk->y = view.y - 40.0f; folk->z = view.z + 0.5f * df_cos(view.yaw);
            guard->x = view.x - 0.5f * df_sin(view.yaw); guard->y = view.y - 40.0f; guard->z = view.z - 0.5f * df_cos(view.yaw);
            camera_set(&swing, victim->x, victim->y + entity_height(victim) * 0.5f, victim->z - 40, 0, 0);
            strike.item = 0; strike.hand = 0; strike.bow = 0; strike.hit = 1; strike.damage = 5;
            law_state()->crime = 0;
            dungeon_strike(&seam_level()->scene, &swing, &strike);
            for (i = 0; i < PEOPLE_MAX; i++) { fleeing += people_fleeing(people_at(i)); }
            check_expect(dungeon_index(victim) >= 0 && dungeon_index(folk) >= 0 && people_hostile(folk) && dungeon_kind(dungeon_index(guard)) == ENEMY_CITY_WATCH,
                         "street gang: at war the class folk and the guard in sight did not turn with the one struck");
            check_expect(law_state()->crime == CRIME_ASSAULT && dungeon_guards() > 0 && fleeing > 0, "street gang: at war the assault was not noted, the watch did not come or the street did not run");
        }
        guards_dismiss();
        guards_reset();
        law_state()->crime = 0;
    }
    wild_set_mood(events_town_mood);
    seed_stream_end();
}

/* The street's walkers in a fresh fill under a weather: the town's own count, nobody left from before. */
static int street_fill_count(int weather)
{
    int i, n = 0;

    weather_set(weather);
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);

        if (e && (people_is_citizen(e) || people_is_guard(e)) && dungeon_index(e) < 0) { e->live = 0; }
    }
    people_fill(&g_camera);
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);

        if (e && dungeon_index(e) < 0 && (people_is_citizen(e) || people_is_guard(e))) { n++; }
    }
    return n;
}
/*
 * Shelter from the rain (docs/game-additions.md 20, ours): rain, a storm and snow fill the street to about half (the user's note: not
 * empty); a fair sky and an overcast fill it whole. The weather is put back as it was, a held kind held again.
 */
static void street_shelter_check(void)
{
    Weather was;
    int held = weather_forced(), fair, rain, snow, cloud;

    weather_state(&was);
    seed_stream_begin(game_state()->random);
    fair = street_fill_count(WEATHER_SUNNY);
    rain = street_fill_count(WEATHER_RAIN);
    snow = street_fill_count(WEATHER_SNOW);
    cloud = street_fill_count(WEATHER_OVERCAST);
    printf("street shelter: %d walkers in the sun, %d in the rain, %d in the snow, %d overcast\n", fair, rain, snow, cloud);
    check_expect(people_sheltering(WEATHER_RAIN) && people_sheltering(WEATHER_THUNDER) && people_sheltering(WEATHER_SNOW) && !people_sheltering(WEATHER_SUNNY) &&
                 !people_sheltering(WEATHER_FOG), "street shelter: the street shelters from the wrong weathers");
    check_expect(fair > 1 && rain > 0 && rain * 2 <= fair + 1 && rain * 2 >= fair - 2 && snow == rain && cloud == fair,
                 "street shelter: the rain or the snow does not halve the street, or empties it, or the overcast thins it");
    weather_set(was.kind);
    weather_force(held);
    seed_stream_end();
}

/* The props' test: a seed, and room for the flats of the prop pictures a rebuilt Daggerfall stands. */
#define PROPS_TEST_SEED 12345u
#define PROPS_TEST_MOST 4096
/* A walking cell's side (64 units): the stake's fire stands within one of its cross. */
#define WALK_CELL_TEST 64.0f
/* Every prop set at once, for every town (docs/game-events.md 7.3): the street's two a block, the rest one. */
static int props_mood(int region, int index, TownMood *out)
{
    int set;

    (void)region; (void)index;
    mem_zero(out, sizeof(*out));
    for (set = 0; set < PROPS_SETS; set++) { out->props[set] = 1; }
    out->props[PROPS_PLAGUE_DEAD] = out->props[PROPS_CARTS] = 2;
    out->seed = PROPS_TEST_SEED;
    return 1;
}
typedef struct PropSeen { int file, image; float x, z; } PropSeen;
/* The pictures of the props (props.c's sets), and of those that hang from a gate's arch. */
static int prop_picture(int file, int image)
{
    static const int pics[][2] = {
        { 400, 0 }, { 400, 6 }, { 206, 14 }, { 206, 35 }, { 206, 22 }, { 206, 23 }, { 206, 24 }, { 206, 25 }, { 210, 1 }, { 212, 11 }, { 212, 12 }, { 212, 7 }, { 200, 17 },
        { 205, 27 }, { 205, 28 }, { 205, 19 }, { 205, 20 }, { 212, 15 }, { 212, 16 }, { 206, 19 }, { 206, 20 }, { 206, 21 }, { 214, 0 }, { 211, 32 }, { 206, 15 }, { 206, 16 },
        { 206, 7 }, { 206, 9 }, { 206, 2 }, { 206, 17 }, { 206, 18 }, { 206, 26 }, { 211, 34 }, { 211, 18 }
    };
    int i;

    for (i = 0; i < (int)(sizeof(pics) / sizeof(pics[0])); i++) { if (pics[i][0] == file && pics[i][1] == image) { return 1; } }
    return 0;
}
static int hanging_picture(int file, int image) { return (file == 206 && image == 26) || (file == 211 && image == 34); }
/* The flats of prop pictures the streamed scene stands, in world units. */
static int props_seen(PropSeen *out, int cap)
{
    const Scene *sc = &seam_level()->scene;
    int s, k, n = 0;

    for (s = 0; sc->sprite_spans && s < sc->nspans; s++) {
        for (k = sc->spans[s].sfirst; k < sc->spans[s].sfirst + sc->spans[s].scount && n < cap; k++) {
            const Flat *fl = &sc->sprites[k];
            double wx, wz;

            if (!prop_picture(fl->file, fl->image) || fl->w <= 0.0f) { continue; }
            stream_world(fl->x, fl->z, &wx, &wz);
            out[n].file = fl->file; out[n].image = fl->image; out[n].x = (float)wx; out[n].z = (float)wz;
            n++;
        }
    }
    return n;
}
static int seen_in(const PropSeen *list, int n, const PropSeen *one)
{
    int i;

    for (i = 0; i < n; i++) {
        if (list[i].file == one->file && list[i].image == one->image && df_absf(list[i].x - one->x) < 1.0f && df_absf(list[i].z - one->z) < 1.0f) { return 1; }
    }
    return 0;
}
/* The pyre's test: a simulated minute and a half of the street in tenths of a second, and how near a watcher's facing must be to the stake's bearing. */
#define PYRE_TEST_STEP 0.1f
#define PYRE_TEST_FRAMES 900
#define PYRE_TEST_YAW 0.05f
static void street_props_check(void)
{
    static PropSeen before[PROPS_TEST_MOST], first[PROPS_TEST_MOST], again[PROPS_TEST_MOST];
    int nb, nf, na, i, props = 0, misplaced = 0, moved = 0;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    nb = props_seen(before, PROPS_TEST_MOST);
    wild_set_mood(props_mood);
    wild_restart(&g_camera);
    nf = props_seen(first, PROPS_TEST_MOST);
    for (i = 0; i < nf; i++) {
        if (seen_in(before, nb, &first[i])) { continue; }
        props++;
        /* On the town's walkable ground or outside its walls; a cage hangs from a gate's arch. */
        if (!hanging_picture(first[i].file, first[i].image) && !wild_nav(first[i].x, first[i].z) && !wild_outside(first[i].x, first[i].z)) { misplaced++; }
    }
    check_expect(props > 0, "street props: a town under every set's mood stood no props");
    check_expect(!misplaced, "street props: a prop stood off the walkable ground and outside the walls");
    /* The same seed, the same props. */
    wild_restart(&g_camera);
    na = props_seen(again, PROPS_TEST_MOST);
    for (i = 0; i < nf; i++) { moved += !seen_in(again, na, &first[i]); }
    check_expect(na == nf && !moved, "street props: the same seed did not stand the same props in the same places");
    /* An ordinary day again: none. */
    wild_set_mood(events_town_mood);
    wild_restart(&g_camera);
    check_expect(props_seen(again, PROPS_TEST_MOST) == nb, "street props: an ordinary day kept props");
    /* The square of the town's middle block: the stake (its cross with its fire a step off) and the stocks. */
    wild_set_mood(props_mood);
    {
        double wx, wz, x0, z0, x1, z1;
        float lx, lz;
        int blocks, climate, type, w, h, stocks = 0, stake = 0, j;

        stream_world(g_camera.x, g_camera.z, &wx, &wz);
        if (wild_town(wx, wz, &x0, &z0, &x1, &z1, &blocks, &climate, &type)) {
            w = (int)((x1 - x0) / STREAM_CHUNK); h = (int)((z1 - z0) / STREAM_CHUNK);
            stream_local(x0 + ((double)(w / 2) + 0.5) * STREAM_CHUNK, z0 + ((double)(h / 2) + 0.5) * STREAM_CHUNK, &lx, &lz);
            move_place(lx, g_camera.y, lz, 0); move_camera(&g_camera);
            wild_restart(&g_camera);
            na = props_seen(again, PROPS_TEST_MOST);
            for (i = 0; i < na; i++) {
                stocks += again[i].file == 211 && again[i].image == 18;
                if (again[i].file != 211 || again[i].image != 32) { continue; }
                for (j = 0; j < na; j++) {
                    if (again[j].file == 210 && again[j].image == 1 && df_absf(again[j].x - again[i].x) < WALK_CELL_TEST && df_absf(again[j].z - again[i].z) < WALK_CELL_TEST) { stake = 1; }
                }
            }
        }
        check_expect(stocks > 0 && stake, "street props: the middle block's square has no stake with its fire beside it, or no stocks");
        /*
         * The crowd at the pyre (docs/game-additions.md 72, ours): the stream knows where the stake burns; walkers passing it stop, turned to it, never more than the crowd's most,
         * and walk on when their time is up or the fire is gone.
         */
        {
            double px, pz;
            float lpx, lpz;
            int frame, most_seen = 0, facing = 1, k;

            stream_world(g_camera.x, g_camera.z, &wx, &wz);
            check_expect(wild_pyre_near(wx, wz, PYRE_FIND, &px, &pz), "pyre crowd: the stream does not know where the stake burns");
            stream_local(px, pz, &lpx, &lpz);
            people_fill(&g_camera);
            for (frame = 0; frame < PYRE_TEST_FRAMES; frame++) {
                int n;

                people_update(&g_camera, PYRE_TEST_STEP);
                n = people_watching();
                if (n > most_seen) { most_seen = n; }
                for (k = 0; k < PEOPLE_MAX; k++) {
                    const Entity *e = people_at(k);
                    float want;

                    if (!people_watches(k)) { continue; }
                    want = df_atan2(lpx - e->x, lpz - e->z);
                    if (df_absf(e->yaw - want) > PYRE_TEST_YAW && df_absf(df_absf(e->yaw - want) - DF_TAU) > PYRE_TEST_YAW) { facing = 0; }
                }
            }
            printf("pyre crowd: at most %d watching the stake\n", most_seen);
            check_expect(most_seen > 0 && most_seen <= PYRE_WATCHERS_MOST && facing, "pyre crowd: nobody stopped to watch the stake, too many did, or one looked away");
            wild_set_mood(events_town_mood);
            wild_restart(&g_camera);
            for (frame = 0; frame * PYRE_TEST_STEP <= PYRE_LOOK_SECONDS + PYRE_TEST_STEP; frame++) { people_update(&g_camera, PYRE_TEST_STEP); }
            check_expect(people_watching() == 0, "pyre crowd: the crowd kept watching a stake no longer there");
            wild_set_mood(props_mood);
        }
    }
    wild_set_mood(events_town_mood);
    wild_restart(&g_camera);
    printf("street props: %d props over Daggerfall's blocks (%d of the pictures there before), %d misplaced\n", props, nb, misplaced);
    seed_stream_end();
}

/* Catching the Plague (docs/game-events.md 8.2): in Daggerfall's streets while its plague is ongoing, 2 in 100 an hour; hours enough that it comes. */
#define PLAGUE_TEST_HOURS 600
static void street_plague_check(void)
{
    Config c = *game_config(), was = *game_config();
    int region, hour, caught = 0, level = character_state()->level;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    region = world_where()->where.region;
    c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    character_state()->level = AILMENT_PROTECTED_LEVEL + 1;
    events_clear(region);
    events_begin(region, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    while (events_days_left(region, EVENT_PLAGUE) && events_state()->ev[region][EVENT_PLAGUE].stage != EVENT_MIDDLE) { events_day(game_state()->minutes / MINUTES_PER_DAY + 1u); }
    /* Resting (and a journey's map) is no hour in the streets: the world does not run. */
    if (state_mode_push(GAME_REST)) {
        for (hour = 0; hour < PLAGUE_TEST_HOURS && !caught; hour++) { caught = events_hour(); }
        state_mode_pop();
        check_expect(!caught && !ailments_has(-1, DISEASE_PLAGUE), "street plague: the Plague was caught while resting");
    }
    for (hour = 0; hour < PLAGUE_TEST_HOURS && !caught; hour++) { caught = events_hour(); }
    check_expect(caught && ailments_has(-1, DISEASE_PLAGUE), "street plague: hours in a plague town's streets never gave the Plague");
    check_expect(!events_hour(), "street plague: the Plague was caught twice");
    ailments_cure(-1, 0);
    events_clear(region);
    character_state()->level = level;
    config_set(&was);
    seed_stream_end();
}

/* On arrival in a town of a region with an event (docs/game-events.md 9): the board's line said; with a crime wave, the thieves' pictures held (8.3). A visit ends out of the town. */
#define ARRIVAL_TEST_ELSEWHERE "goto Wayrest"
/* The notice and the board's line agree in their first letters (the notice is the line, perhaps cut to the parchment). */
#define ARRIVAL_TEST_PREFIX 16
/* Map pixels the player walks away to be out of the town. */
#define ARRIVAL_TEST_PIXELS 2
static void street_arrival_check(void)
{
    Config c = *game_config(), was = *game_config();
    char board[RUMOUR_TEXT * 4];
    int region;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    region = world_where()->where.region;
    c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    events_clear(region);
    events_begin(region, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    events_begin(region, EVENT_CRIME, -1, EVENTS_DAYS_MOST);
    check_expect(politics_events_board(region, board, (int)sizeof(board)) > 0, "arrival: a plague begun wrote no line on the board");
    cmd_run(ARRIVAL_TEST_ELSEWHERE); check_world_change();
    possessions_close();
    cmd_run("goto Daggerfall"); check_world_change();
    check_expect(possessions_state()->page == VIEW_MESSAGE && !strncmp(possessions_state()->notice, board, ARRIVAL_TEST_PREFIX),
                 "arrival: coming into a plague town did not say the board's line");
    check_expect(gfall_thieves_held() > 0, "arrival: a crime wave's thieves were not held on arrival");
    possessions_close();
    /* The talk follows an event begun in the region (the console's): the street's step works the modifiers out again. */
    gfall_overheard_open();
    gfall_overheard_step(&g_camera, 0.0f);
    check_expect(chatter_mods()->chance_percent == TALK_FACTOR_QUIET, "arrival: the talk did not follow the plague's beginning");
    /* The song follows too (docs/game-events-ambience.md 4): the world's step sets the plague's, and clears it when the plague ends. */
    seam_world_step(&g_camera, 0.0f);
    check_expect(sounds_event_song() == EVENT_SONG_PLAGUE, "arrival: a plague town's song was not the plague's");
    {
        /* And its noises (7): the plague's in its streets. */
        NoisePlace np;

        noises_place(&np);
        check_expect(np.town.plague && noise_allowed(NOISE_EVENT_BELLS, &np), "arrival: a plague town's streets have no bells");
    }
    events_clear(region);
    gfall_overheard_step(&g_camera, 0.0f);
    check_expect(chatter_mods()->chance_percent == MODS_CHANCE_NEUTRAL, "arrival: the talk did not follow the events' end");
    seam_world_step(&g_camera, 0.0f);
    check_expect(sounds_event_song() == EVENT_SONG_NONE, "arrival: the plague's song outlived the plague");
    /* On foot: out of the town's pixel and back into it, an arrival again with its line. */
    events_begin(region, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    politics_events_board(region, board, (int)sizeof(board));
    {
        /* The town's point kept in the world's frame: walking off moves the stream's origin under the body. */
        double wx, wz;
        float x, z, y = g_camera.y;

        stream_world(move_body()->feet[0], move_body()->feet[2], &wx, &wz);
        stream_local(wx + (double)(ARRIVAL_TEST_PIXELS * WORLDMAP_BLOCKS * STREAM_CHUNK), wz, &x, &z);
        move_place(x, y, z, 0); move_camera(&g_camera);
        seam_world_step(&g_camera, 0.0f);
        check_expect(sounds_event_song() == EVENT_SONG_NONE, "arrival: the plague's song played out in the wilds");
        {
            NoisePlace np;

            noises_place(&np);
            check_expect(!np.town.plague && !noise_allowed(NOISE_EVENT_BELLS, &np), "arrival: the plague's bells rang out in the wilds");
        }
        stream_local(wx, wz, &x, &z);
        move_place(x, y, z, 0); move_camera(&g_camera);
        seam_world_step(&g_camera, 0.0f);
        check_expect(possessions_state()->page == VIEW_MESSAGE && !strncmp(possessions_state()->notice, board, ARRIVAL_TEST_PREFIX),
                     "arrival: walking back into a plague town did not say the board's line");
        check_expect(sounds_event_song() == EVENT_SONG_PLAGUE, "arrival: walking back into a plague town did not give its song");
        possessions_close();
    }
    /* With the switch off the town is a regular town again, the event still running. */
    config_set(&was);
    seam_world_step(&g_camera, 0.0f);
    check_expect(sounds_event_song() == EVENT_SONG_NONE, "arrival: the plague's song played with region events off");
    events_clear(region);
    seed_stream_end();
}

/* Every tint's ease finished: a seconds ease past its length; a minutes ease started at the clock, then a day on (the engine counts from its first step). */
static void tint_settle(void)
{
    daylight_tint_step(TINT_EASE_SECONDS + 1.0f, clock_day(), clock_minute());
    daylight_tint_step(0.0f, clock_day() + 1, clock_minute());
}
/* The tint and the witches' fog (docs/game-events-ambience.md 5, 6): given in the town's streets, eased away in the wilds; the fog forced and the weather held before given back. */
static void street_tint_check(void)
{
    /* What the check moves, put back as it found it: the weather the suites hold (an earlier check's), the regions' events, the politics their beginnings and ends touch (the
     * rumours, the rests) and the factions' power a beginning costs (plague_cost). The quest sweep after it draws by them. */
    static EventsState events_was;
    static PoliticsState politics_was;
    static StandingState standing_was;
    Config c = *game_config(), was = *game_config();
    Weather weather_was;
    int region, held = weather_forced();

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    events_was = *events_state(); politics_was = *politics_state(); standing_was = *standing_state(); weather_state(&weather_was);
    region = world_where()->where.region;
    c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    events_clear(region);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    check_expect(!daylight_tinted() && weather_forced() == held, "tint: a town at peace is tinted or fogged");
    /* The console's weather held before the witches: the fog over it, and it back after. */
    weather_force(WEATHER_RAIN);
    events_begin(region, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    events_begin(region, EVENT_WITCHES, -1, EVENTS_DAYS_MOST);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    check_expect(daylight_tinted(), "tint: a plague town's streets are not tinted");
    check_expect(weather_forced() == WEATHER_FOG, "tint: witches burning did not bring the fog");
    {
        /* Out into the wilds (the arrival check's walk): none, and the weather held before. */
        double wx, wz;
        float x, z, y = g_camera.y;

        stream_world(move_body()->feet[0], move_body()->feet[2], &wx, &wz);
        stream_local(wx + (double)(ARRIVAL_TEST_PIXELS * WORLDMAP_BLOCKS * STREAM_CHUNK), wz, &x, &z);
        move_place(x, y, z, 0); move_camera(&g_camera);
        seam_world_step(&g_camera, 0.0f); tint_settle();
        check_expect(!daylight_tinted() && weather_forced() == WEATHER_RAIN, "tint: the wilds kept the tint or the fog, or lost the weather held before");
        stream_local(wx, wz, &x, &z);
        move_place(x, y, z, 0); move_camera(&g_camera);
        seam_world_step(&g_camera, 0.0f); tint_settle();
        check_expect(daylight_tinted() && weather_forced() == WEATHER_FOG, "tint: walking back in did not tint and fog the town again");
        possessions_close();
    }
    /* The burning over: the fog given back, the plague's tint kept. */
    events_clear(region);
    events_begin(region, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    check_expect(daylight_tinted() && weather_forced() == WEATHER_RAIN, "tint: the burning's end did not give the weather back, or took the plague's tint");
    /* The switch off: the plague shows nothing. */
    config_set(&was);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    check_expect(!daylight_tinted(), "tint: a plague town was tinted with region events off");
    /* The weather arrived at its kind again, no blend (the street's count follows it), and held as it was. */
    *events_state() = events_was; *politics_state() = politics_was; *standing_state() = standing_was;
    weather_set(weather_was.kind); weather_force(held);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    seed_stream_end();
}

/*
 * The witches' fog across a save and a load (docs/fixed-bugs.md). A save made under the fog notes the weather the odds had rolled, not the fog; a load of a game saved at peace
 * in the rain, made while this game's fog is held, arrives at its rain and keeps it (the fog's end gave the last game's weather back); and a load of the game saved in the fog
 * forces the fog again and gives the rolled weather back when the burning ends. FOG_SAVE is the slot the check writes.
 */
#define FOG_SAVE 7
static void street_fog_save_check(void)
{
    static EventsState events_was;
    static PoliticsState politics_was;
    static StandingState standing_was;
    Config c = *game_config(), was = *game_config();
    Weather weather_was, w;
    float x, y, z;
    int region, held = weather_forced(), peace, burning;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    events_was = *events_state(); politics_was = *politics_state(); standing_was = *standing_state(); weather_state(&weather_was);
    region = world_where()->where.region;
    c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    /* At peace, in the rain the odds rolled: saved. */
    weather_force(-1); weather_set(WEATHER_RAIN); events_clear(region);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    peace = seam_capture_world() && save_write(FOG_SAVE) && game_state()->weather == WEATHER_RAIN;
    check_expect(peace, "fog saves: the rain at peace was not saved");
    /* The witches burn on a sunny day: the fog held, and a save under it notes the sun. */
    weather_set(WEATHER_SUNNY); events_begin(region, EVENT_WITCHES, -1, EVENTS_DAYS_MOST);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    check_expect(weather_forced() == WEATHER_FOG, "fog saves: the witches' burning did not bring the fog");
    burning = seam_capture_world() && game_state()->weather == WEATHER_SUNNY;
    check_expect(burning, "fog saves: a save under the witches' fog noted the fog, not the weather the odds had rolled");
    /* The game saved at peace loaded while the fog is held: its rain, and no fog held. */
    if (peace && save_read(FOG_SAVE) && seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0)) {
        seam_world_step(&g_camera, 0.0f); tint_settle();
        weather_state(&w);
        check_expect(w.kind == WEATHER_RAIN && weather_forced() < 0, "fog saves: a load made under another game's fog lost its rain, or kept the fog held");
    } else {
        check_expect(0, "fog saves: the game saved at peace did not load");
    }
    /* The burning saved and loaded: the fog again, and the sun after it. */
    weather_set(WEATHER_SUNNY); events_begin(region, EVENT_WITCHES, -1, EVENTS_DAYS_MOST);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    if (seam_capture_world() && save_write(FOG_SAVE) && save_read(FOG_SAVE) && seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0)) {
        seam_world_step(&g_camera, 0.0f); tint_settle();
        check_expect(weather_forced() == WEATHER_FOG, "fog saves: the burning loaded without its fog");
        events_clear(region);
        seam_world_step(&g_camera, 0.0f); tint_settle();
        weather_state(&w);
        check_expect(w.kind == WEATHER_SUNNY && weather_forced() < 0, "fog saves: the burning's end after a load did not give the sun back");
    } else {
        check_expect(0, "fog saves: the game saved in the burning did not load");
    }
    config_set(&was);
    *events_state() = events_was; *politics_state() = politics_was; *standing_state() = standing_was;
    weather_set(weather_was.kind); weather_force(held);
    seam_world_step(&g_camera, 0.0f); tint_settle();
    seed_stream_end();
}

/*
 * Morning mist (docs/game-additions.md 66) through the event mood in Daggerfall's streets: on a fair morning its roll gives a mist, the fog comes; at MIST_UNTIL the weather the odds
 * had rolled comes back and nothing is held. MIST_TEST_DAYS mornings are tried for one with a mist.
 */
#define MIST_TEST_DAYS 400
static void street_mist_check(void)
{
    GameState *state = (GameState *)game_state();
    unsigned long minutes = state->minutes, day, morning = 0;
    Weather weather_was, w;
    int held = weather_forced(), climate, found = 0;

    cmd_run("goto Daggerfall"); check_world_change();
    weather_state(&weather_was);
    climate = travel_climate(world_where()->px, world_where()->py);
    if (!outdoors_mist_climate(climate)) { printf("mist: Daggerfall's climate %d has no mist; not checked\n", climate); return; }
    weather_force(-1); weather_set(WEATHER_SUNNY);
    for (day = minutes / MINUTES_PER_DAY + 1u; day < minutes / MINUTES_PER_DAY + MIST_TEST_DAYS && !found; day++) {
        morning = day * MINUTES_PER_DAY + MIST_FROM;
        state->minutes = morning;
        seam_world_step(&g_camera, 0.0f);
        found = outdoors_misty(morning, climate, clock_season(), 1);
    }
    check_expect(found, "mist: no morning of the tries in Daggerfall's woods had a mist");
    if (found) {
        check_expect(weather_forced() == WEATHER_FOG, "mist: a misty morning in Daggerfall's streets did not bring the fog");
        state->minutes = morning - MIST_FROM + MIST_UNTIL;
        seam_world_step(&g_camera, 0.0f);
        weather_state(&w);
        check_expect(weather_forced() < 0 && w.kind == WEATHER_SUNNY, "mist: eight o'clock did not give the sun back, or kept the fog held");
    }
    state->minutes = minutes;
    weather_set(weather_was.kind); weather_force(held);
    seam_world_step(&g_camera, 0.0f);
}

/*
 * An eclipse in Daggerfall's streets (docs/game-additions.md 32): as the light starts to fail the street runs for shelter (people_scare from the event mood), and at its darkest the
 * sun keeps off a vampire (the enchantments' daylight, under the additions switch). The first eclipse day ahead in the year is gone to and the clock put back after.
 */
static void street_eclipse_check(void)
{
    static const int days[ECLIPSE_COUNT] = ECLIPSE_DAYS;
    GameState *state = (GameState *)game_state();
    unsigned long minutes = state->minutes, year = minutes - minutes % (DAYS_PER_YEAR * MINUTES_PER_DAY), start;
    int i, k, before = 0, after = 0, lit_before, lit_dark;

    cmd_run("goto Daggerfall"); check_world_change();
    people_fill(&g_camera);
    for (k = 0; k < ECLIPSE_COUNT && year + (unsigned long)days[k] * MINUTES_PER_DAY <= minutes; k++) { }
    if (k == ECLIPSE_COUNT) { k = 0; year += DAYS_PER_YEAR * MINUTES_PER_DAY; }
    /* The fade's first minute: none yet the minute before it. */
    start = year + (unsigned long)days[k] * MINUTES_PER_DAY + ECLIPSE_NOON - ECLIPSE_DARK_MINUTES / 2 - ECLIPSE_FADE_MINUTES + 1u;
    state->minutes = start - 1u;
    seam_world_step(&g_camera, 0.0f);
    lit_before = enchant_daylight();
    for (i = 0; i < PEOPLE_MAX; i++) { before += people_fleeing(people_at(i)); }
    state->minutes = start;
    seam_world_step(&g_camera, 0.0f);
    for (i = 0; i < PEOPLE_MAX; i++) { after += people_fleeing(people_at(i)); }
    state->minutes = year + (unsigned long)days[k] * MINUTES_PER_DAY + ECLIPSE_NOON;
    seam_world_step(&g_camera, 0.0f);
    lit_dark = enchant_daylight();
    printf("eclipse: %d running before it, %d as it begins; sun %d before, %d at its darkest\n", before, after, lit_before, lit_dark);
    check_expect(outdoors_eclipse(start) > 0.0f && after > before, "eclipse: the street did not run as the light began to fail");
    check_expect(lit_before && !lit_dark, "eclipse: the sun was off before it, or still on a vampire at its darkest");
    state->minutes = minutes;
    seam_world_step(&g_camera, 0.0f);
}

/* A struck guard's assault does not lower a charge the watch already pursues (docs/game-events.md 8.4). */
static void street_charge_check(void)
{
    Camera swing;
    StrikeInfo strike;
    Entity *guard;
    int slot;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    law_note(CRIME_MURDER);
    guards_summon(1);
    check_expect(law_wanted(), "charge: the watch summoned for a murder did not want the player");
    slot = people_spawn_guard(&g_camera);
    if (slot >= 0) {
        guard = people_at(slot);
        camera_set(&swing, guard->x, guard->y + entity_height(guard) * 0.5f, guard->z - 40, 0, 0);
        strike.item = 0; strike.hand = 0; strike.bow = 0; strike.hit = 1; strike.damage = 5;
        dungeon_strike(&seam_level()->scene, &swing, &strike);
        check_expect(law_state()->crime == CRIME_MURDER, "charge: striking a guard during a murder's chase lowered the charge to an assault");
    }
    guards_dismiss(); guards_reset(); law_state()->crime = 0;
    seed_stream_end();
}

/*
 * The watch after dark (people.c's recycle rule against law.c's summons): at NIGHT_WATCH_HOUR a murder brings a guard, and the guard is still there NIGHT_WATCH_STEPS steps after the
 * player has turned their back on it. The street sends its people home at dusk, whoever is out of sight first, and it used to send the pursuing watch with them.
 */
#define NIGHT_WATCH_HOUR 23
#define NIGHT_WATCH_STEPS 40
#define NIGHT_WATCH_DT 0.05f
static void street_night_watch_check(void)
{
    int i, f, turned = 0;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    state_pass_minutes((df_u32)((NIGHT_WATCH_HOUR*60 + 1440 - (int)(game_state()->minutes % 1440u)) % 1440));
    for (f = 0; f < NIGHT_WATCH_STEPS; f++) { seam_world_step(&g_camera, NIGHT_WATCH_DT); }
    law_note(CRIME_MURDER);
    guards_summon(1);
    check_expect(dungeon_guards() > 0, "night watch: a murder after dark brought no guard");
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);

        /* The player turns their back on the first guard in pursuit. */
        if (e && dungeon_index(e) >= 0 && !turned) { g_camera.yaw = df_atan2(g_camera.x - e->x, g_camera.z - e->z); turned = 1; }
    }
    for (f = 0; f < NIGHT_WATCH_STEPS; f++) { seam_world_step(&g_camera, NIGHT_WATCH_DT); gfall_street_tick(NIGHT_WATCH_DT); }
    check_expect(turned && dungeon_guards() > 0, "night watch: the guard in pursuit was gone once the player's back was turned");
    guards_dismiss(); guards_reset(); law_state()->crime = 0;
    seed_stream_end();
}

/* Talk in the street (docs/game-street-talk.md 4.1, 4.2, 4.4): every pair the street offers is two walkers on foot within TALK_MEET, near the camera, none a rider, held, hostile or
 * running; started, the two stand turned to each other, the walk frame held; they stay put; a scare ends it; ended, both walk. */
#define TALK_TEST_FRAMES 10
/* Pairs set a step apart before the camera, and the frames the app's step is given to start a talk among them (20 s). */
#define OVERHEARD_TEST_PAIRS 4
#define OVERHEARD_TEST_FRAMES 400
#define TALK_TEST_STEP 0.1f
/* A half turn, within a hundredth of a radian: the two face each other. */
#define TALK_TEST_FACING 0.01f
static int g_offers, g_offer_bad;
static int offer_none(int a, int b, void *user)
{
    Entity *ea = people_at(a), *eb = people_at(b);
    float dx = ea->x - eb->x, dz = ea->z - eb->z;

    (void)user;
    g_offers++;
    if (dx * dx + dz * dz > TALK_MEET * TALK_MEET || people_is_rider(ea) || people_is_rider(eb) || dungeon_index(ea) >= 0 || dungeon_index(eb) >= 0 ||
        people_hostile(ea) || people_hostile(eb) || people_fleeing(ea) || people_fleeing(eb)) { g_offer_bad++; }
    return 0;
}
static void street_talk_check(void)
{
    Camera view;
    Entity *ea = 0, *eb = 0, *rider = 0;
    int i, a = -1, b = -1, pa = -1, pb = -1, frame;
    float x, z, turn;

    seed_stream_begin(game_state()->random);
    cmd_run("goto Daggerfall"); check_world_change();
    state_pass_minutes((df_u32)((12*60 + 1440 - (int)(game_state()->minutes % 1440u)) % 1440));
    people_fill(&g_camera);
    move_camera(&view);
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);

        if (!e || !(people_is_citizen(e) || people_is_guard(e)) || dungeon_index(e) >= 0 || people_fleeing(e)) { continue; }
        if (people_is_rider(e)) { if (!rider) { rider = e; } continue; }
        if (a < 0) { a = i; } else if (b < 0) { b = i; }
    }
    check_expect(a >= 0 && b >= 0, "street talk: two walkers are needed");
    if (a < 0 || b < 0) { seed_stream_end(); return; }
    ea = people_at(a); eb = people_at(b);
    /* The two a step apart before the camera; a rider beside them, never to be offered. */
    ea->x = view.x + TALK_MEET * df_sin(view.yaw); ea->z = view.z + TALK_MEET * df_cos(view.yaw);
    eb->x = ea->x + TALK_MEET * 0.5f; eb->z = ea->z;
    if (rider) { rider->x = ea->x - TALK_MEET * 0.5f; rider->z = ea->z; }
    g_offers = g_offer_bad = 0;
    people_pair(&g_camera, offer_none, 0, &pa, &pb);
    check_expect(g_offers > 0 && !g_offer_bad, "street talk: a pair offered was too far apart, or a rider, held, hostile or running");
    check_expect(people_pair(&g_camera, 0, 0, &pa, &pb), "street talk: two walkers a step apart before the camera were no pair");
    check_expect(people_talk_start(a, b) && people_talking(a) == b && people_talking(b) == a, "street talk: a talk did not start");
    turn = df_absf(ea->yaw - eb->yaw);
    while (turn > DF_TAU) { turn -= DF_TAU; }
    check_expect(df_absf(turn - DF_TAU * 0.5f) < TALK_TEST_FACING && ea->moving && eb->moving && ea->hold && eb->hold && ea->frame == TALK_FRAME && eb->frame == TALK_FRAME,
                 "street talk: the two are not turned to each other in their walk pose, its frame held");
    x = ea->x; z = ea->z;
    for (frame = 0; frame < TALK_TEST_FRAMES; frame++) { people_update(&g_camera, TALK_TEST_STEP); }
    check_expect(ea->x == x && ea->z == z && people_talking(a) == b, "street talk: a talker walked off, or the talk ended by itself");
    people_scare(ea->x, ea->z, TALK_MEET, TALK_TEST_STEP * TALK_TEST_FRAMES);
    check_expect(people_talking(a) < 0 && people_talking(b) < 0 && !ea->hold && !eb->hold, "street talk: a scare did not end the talk");
    for (frame = 0; frame < TALK_TEST_FRAMES; frame++) { people_update(&g_camera, TALK_TEST_STEP); }
    if (people_talk_start(a, b)) {
        people_talk_end(a);
        check_expect(people_talking(a) < 0 && people_talking(b) < 0 && !ea->hold && !eb->hold && ea->moving && eb->moving, "street talk: an ended talk did not let both walk on");
    }
    /* The app's side (overheard.c): stepped in the street with pairs a step apart before the camera, a talk starts and says its line; using a talker ends it, the other walks on. */
    {
        ChatterMods mods;
        ChatterTalker ta, tb;
        char line[CHATTER_LINE];
        int slot, speaker, said = 0, pairs = 0, drawn;

        gfall_overheard_open();
        /* The first step works the town's modifiers out (talkevents); the raised chance after it stays while nothing changes. */
        gfall_overheard_step(&g_camera, 0.0f);
        mem_zero(&mods, sizeof(mods)); mods.chance_percent = MODS_CHANCE_MOST; chatter_set_mods(&mods);
        for (i = 0; i < PEOPLE_MAX && pairs < OVERHEARD_TEST_PAIRS * 2; i++) {
            Entity *e = people_at(i);

            if (!e || !people_is_citizen(e) || people_is_rider(e) || dungeon_index(e) >= 0) { continue; }
            e->x = view.x + TALK_MEET * df_sin(view.yaw) + TALK_MEET * 2.0f * (float)(pairs / 2) + (pairs & 1 ? TALK_MEET * 0.5f : 0.0f);
            e->z = view.z + TALK_MEET * df_cos(view.yaw);
            pairs++;
        }
        /* Drawn each frame as GFALL draws it, the engine's HUD corners off (a VM report of 2026-11-30: two stood talking and no line showed). */
        drawn = g_host_strings;
        for (frame = 0; frame < OVERHEARD_TEST_FRAMES && (!said || g_host_strings == drawn); frame++) {
            gfall_overheard_step(&g_camera, TALK_TEST_STEP);
            for (slot = 0; slot < CHATTER_TALKS; slot++) { said |= chatter_line(slot, &speaker, line, (int)sizeof(line)); }
            gfall_overheard_draw();
        }
        check_expect(said && chatter_running() > 0, "overheard: no talk started and said a line in a busy street");
        check_expect(g_host_strings > drawn, "overheard: a talk's line before the camera was never drawn");
        for (slot = 0; slot < CHATTER_TALKS && !chatter_talk(slot, &ta, &tb, 0); slot++) { }
        if (slot < CHATTER_TALKS) {
            gfall_overheard_used(ta.who);
            gfall_overheard_step(&g_camera, TALK_TEST_STEP);
            check_expect(people_talking(ta.pool) < 0 && people_talking(tb.pool) < 0 && !chatter_talk(slot, 0, 0, 0), "overheard: using a talker did not end the talk");
        }
        /* The watch's hunt (docs/game-street-talk-events.md 6.3): a guard's talk ends when it starts; a talk in the player's sight ends while it lasts; over, nothing is dropped. */
        {
            int guard = -1, folk1 = -1, folk2 = -1, k, held;

            for (i = 0; i < PEOPLE_MAX; i++) {
                Entity *e = people_at(i);

                if (!e || dungeon_index(e) >= 0 || people_is_rider(e) || people_fleeing(e) || people_talking(i) >= 0) { continue; }
                if (people_is_guard(e) && guard < 0) { guard = i; }
                else if (people_is_citizen(e) && !people_is_folk(e)) { if (folk1 < 0) { folk1 = i; } else if (folk2 < 0) { folk2 = i; } }
            }
            check_expect(guard >= 0 && folk1 >= 0 && folk2 >= 0, "overheard: a guard and two townspeople are needed for the hunt");
            if (guard >= 0 && folk1 >= 0 && folk2 >= 0) {
                ChatterTalker g, f;
                Entity *e1 = people_at(folk1), *e2 = people_at(folk2);

                gfall_overheard_step(&g_camera, 0.0f);
                people_who(guard, &g.who, &g.female); g.pool = guard;
                people_who(folk1, &f.who, &f.female); f.pool = folk1;
                k = people_talk_start(guard, folk1) ? chatter_begin(&g, &f) : -1;
                law_note(CRIME_ASSAULT);
                guards_summon(1);
                gfall_overheard_step(&g_camera, TALK_TEST_STEP);
                check_expect(k >= 0 && !chatter_talk(k, 0, 0, 0) && people_talking(guard) < 0, "overheard: a guard's talk did not end when the hunt began");
                /* Two in the player's sight, at the eye: chosen after the summons, which made guards of some of the street. */
                folk1 = folk2 = -1;
                for (i = 0; i < PEOPLE_MAX; i++) {
                    Entity *e = people_at(i);

                    if (!e || dungeon_index(e) >= 0 || people_is_rider(e) || people_fleeing(e) || people_talking(i) >= 0 || !people_is_citizen(e) || people_is_folk(e)) { continue; }
                    if (folk1 < 0) { folk1 = i; } else if (folk2 < 0) { folk2 = i; }
                }
                if (folk1 < 0 || folk2 < 0) { check_expect(0, "overheard: no two townspeople left after the summons"); folk1 = folk2 = guard; }
                e1 = people_at(folk1); e2 = people_at(folk2);
                e1->x = view.x + 0.5f * df_sin(view.yaw); e1->y = view.y - 40.0f; e1->z = view.z + 0.5f * df_cos(view.yaw);
                e2->x = e1->x + 0.5f; e2->y = e1->y; e2->z = e1->z;
                people_who(folk1, &ta.who, &ta.female); ta.pool = folk1;
                people_who(folk2, &tb.who, &tb.female); tb.pool = folk2;
                k = people_talk_start(folk1, folk2) ? chatter_begin(&ta, &tb) : -1;
                for (frame = 0; frame < TALK_TEST_FRAMES && k >= 0 && chatter_talk(k, 0, 0, 0); frame++) { gfall_overheard_step(&g_camera, TALK_TEST_STEP); }
                check_expect(k >= 0 && !chatter_talk(k, 0, 0, 0) && people_talking(folk1) < 0, "overheard: a talk in the player's sight went on while the watch hunted");
                /* The hunt over: the same two talk on. */
                guards_dismiss(); guards_reset(); law_state()->crime = 0;
                k = people_talk_start(folk1, folk2) ? chatter_begin(&ta, &tb) : -1;
                for (frame = 0, held = 1; frame < TALK_TEST_FRAMES; frame++) { gfall_overheard_step(&g_camera, TALK_TEST_STEP); held &= chatter_talk(k, 0, 0, 0); }
                check_expect(k >= 0 && held, "overheard: a talk was dropped with the hunt over");
            }
        }
        chatter_reset();
    }
    seed_stream_end();
}

/* The street (the people pool as the original's pedestrians): someone in sight is a witness; a swing's hit kills the person in front, a murder seen, and the watch comes; the court sends it away. */

/*
 * The event mood under a shaken street (docs/game-additions.md 66, the witches' fog of docs/game-events-ambience.md): MOOD_SHAKE_DAYS of Daggerfall's minutes, one a step,
 * with a burning, a plague, the rain or the sun begun or the events cleared now and then (one minute in MOOD_SHAKE_ODDS each, on a stream of the check's own); then,
 * events cleared, MOOD_QUIET_MINUTES of a fair noon: no fog of the mood's is held (it gave every one back), and it held one while the witches burned.
 */
#define MOOD_SHAKE_DAYS 2u
#define MOOD_SHAKE_ODDS 400
#define MOOD_SHAKE_SEED 12345u
#define MOOD_QUIET_DAY 3u
#define MOOD_QUIET_NOON 700u
#define MOOD_QUIET_MINUTES 30u
enum { MOOD_SHAKE_WITCHES, MOOD_SHAKE_CLEAR, MOOD_SHAKE_RAIN, MOOD_SHAKE_SUN, MOOD_SHAKE_PLAGUE };
static void street_mood_shake_check(void)
{
    static EventsState events_was;
    GameState *state = (GameState *)game_state();
    unsigned long minutes = state->minutes, t, start;
    Config c = *game_config(), was = *game_config();
    Weather weather_was;
    int region, held = weather_forced(), fogged = 0;

    cmd_run("goto Daggerfall"); check_world_change();
    events_was = *events_state(); weather_state(&weather_was);
    region = world_where()->where.region;
    c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS; config_set(&c);
    weather_force(-1);
    start = minutes - minutes % MINUTES_PER_DAY + MINUTES_PER_DAY;
    seed_stream_begin(MOOD_SHAKE_SEED);
    for (t = 0; t < MOOD_SHAKE_DAYS * MINUTES_PER_DAY; t++) {
        int roll = random_range(0, MOOD_SHAKE_ODDS - 1);

        state->minutes = start + t;
        if (roll == MOOD_SHAKE_WITCHES) { events_begin(region, EVENT_WITCHES, -1, EVENTS_DAYS_MOST); }
        else if (roll == MOOD_SHAKE_CLEAR) { events_clear(region); }
        else if (roll == MOOD_SHAKE_RAIN) { weather_set(WEATHER_RAIN); }
        else if (roll == MOOD_SHAKE_SUN) { weather_set(WEATHER_SUNNY); }
        else if (roll == MOOD_SHAKE_PLAGUE) { events_begin(region, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST); }
        seam_world_step(&g_camera, 0.0f);
        fogged += weather_forced() == WEATHER_FOG;
    }
    seed_stream_end();
    events_clear(region);
    for (t = 0; t < MOOD_QUIET_MINUTES; t++) { state->minutes = start + MOOD_QUIET_DAY * MINUTES_PER_DAY + MOOD_QUIET_NOON + t; seam_world_step(&g_camera, 0.0f); }
    printf("mood shake: the fog held %d of %u minutes; at a quiet noon the weather held %d\n", fogged, (unsigned)(MOOD_SHAKE_DAYS * MINUTES_PER_DAY), weather_forced());
    check_expect(fogged > 0 && weather_forced() < 0, "mood shake: the witches never fogged the street, or a quiet noon after them still held a fog");
    *events_state() = events_was; config_set(&was);
    state->minutes = minutes;
    weather_set(weather_was.kind); weather_force(held);
    seam_world_step(&g_camera, 0.0f);
}

void check_street_life(void)
{
    street_mood_check();
    street_shelter_check();
    street_props_check();
    street_plague_check();
    street_arrival_check();
    street_tint_check();
    street_charge_check();
    street_night_watch_check();
    street_talk_check();
    street_mist_check();
    street_mood_shake_check();
    street_eclipse_check();
    /* Last: it loads a save, and the street the checks above set up is the loaded game's after it. */
    street_fog_save_check();
}
