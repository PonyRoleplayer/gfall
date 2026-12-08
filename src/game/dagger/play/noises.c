#include "game/dagger/tables/lists.h"
#include "game/dagger/play/noises.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/travel/worldstate.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/tables/buildingtypes.h"
#include "engine/scene/scene.h"
#include "engine/scene/stream.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"

/* See noises.h. */

/* Each kind's mean wait, as the setting that holds it (tables/settings.def): a mod can change one, so the table names the settings and the wait is read when it is drawn. */
static const int g_every[NOISE_KINDS] = {
    GS_NOISE_GRAVEYARD_EVERY, GS_NOISE_GRAVEYARD_EVERY, GS_NOISE_WATER_EVERY, GS_NOISE_BUBBLES_EVERY, GS_NOISE_BELLS_EVERY, GS_NOISE_WHINNY_EVERY, GS_NOISE_BEAST_EVERY,
    GS_NOISE_EVENT_BELLS_EVERY, GS_NOISE_EVENT_CREEPY_CALL_EVERY, GS_NOISE_EVENT_SPOOKY_EVERY, GS_NOISE_EVENT_DRUMS_EVERY, GS_NOISE_EVENT_FANFARE_EVERY, GS_NOISE_EVENT_CROWS_EVERY,
    GS_NOISE_WILD_HOWL_EVERY
};
static int g_sound_of[NOISE_KINDS] = {
    NOISE_ID_CREEPY_BIRD, NOISE_ID_DISTANT_HOWL, NOISE_ID_WATER_GENTLE, NOISE_ID_WATER_BUBBLES, NOISE_ID_BELLS, NOISE_ID_HORSE_WHINNY, NOISE_ID_BEAST_MOVE,
    NOISE_ID_BELLS, NOISE_ID_CREEPY_BIRD, NOISE_ID_SPOOKY_MID, NOISE_ID_DRUMS, NOISE_ID_FANFARE, NOISE_ID_CREEPY_LAUGHS,
    NOISE_ID_DISTANT_HOWL
};
/* Each kind's volume: the setting that holds it, or NOISE_VOLUME_FULL for one played at the full volume. */
#define NOISE_VOLUME_FULL -1
static const int g_volume[NOISE_KINDS] = {
    NOISE_VOLUME_FULL, NOISE_VOLUME_FULL, NOISE_VOLUME_FULL, NOISE_VOLUME_FULL, NOISE_VOLUME_FULL, NOISE_VOLUME_FULL, NOISE_VOLUME_FULL,
    GS_NOISE_EVENT_BELLS_VOLUME, GS_NOISE_EVENT_DISTANT_VOLUME, GS_NOISE_EVENT_DISTANT_VOLUME, GS_NOISE_EVENT_DISTANT_VOLUME, GS_NOISE_EVENT_FANFARE_VOLUME, GS_NOISE_EVENT_CROWS_VOLUME,
    GS_NOISE_WILD_HOWL_VOLUME
};
static float volume_of(int kind) { return g_volume[kind] == NOISE_VOLUME_FULL ? SOUND_VOLUME_FULL : gs_float[g_volume[kind]]; }

/* Seconds until each kind is due, drawn when g_armed is clear. */
static float g_wait[NOISE_KINDS];
static int g_armed;
/* The clock as the hours' bell last saw it (noise_hour_rung); g_bell_known clear until the first frame of a session. */
static unsigned long g_bell_seen;
static int g_bell_known;
/* The town last asked whether it has a temple (the map's services: one read of MAPS.BSA a town, never a frame), and its answer. */
static int g_temple_region = -1, g_temple_index = -1, g_temple_has;

/* The noises' own draws (draw_private): not the game's stream, which the rules' rolls and the seeded places take from; a noise must not move what a blow or a shelf draws. */
static df_u32 g_draw = 1u;
static int noise_range(int least, int most)
{
    return draw_private(&g_draw, least, most);
}

/* The next wait of a kind: its average, half to half again. */
static float next_wait(int kind)
{
    return gs_float[g_every[kind]] * (float)noise_range(NOISE_WAIT_LEAST, NOISE_WAIT_MOST) / (float)PERCENT;
}

int noise_allowed(int kind, const NoisePlace *place)
{
    switch (kind) {
    case NOISE_BIRD:
    case NOISE_HOWL: return place->graveyard;
    case NOISE_WATER: return place->dungeon_water;
    case NOISE_BUBBLES: return place->head_under;
    case NOISE_BELLS: return place->bookseller;
    case NOISE_WHINNY: return place->mount != MOUNT_FOOT && place->outdoors;
    case NOISE_BEAST: return place->beast;
    case NOISE_EVENT_BELLS: return place->town.plague;
    case NOISE_EVENT_CREEPY_CALL: return place->town.plague || place->town.famine;
    case NOISE_EVENT_SPOOKY: return place->town.plague || place->town.famine || place->town.witches;
    case NOISE_EVENT_DRUMS: return place->town.war;
    case NOISE_EVENT_FANFARE: return place->town.war_won;
    case NOISE_EVENT_CROWS: return place->town.witches;
    case NOISE_WILD_HOWL: return place->wilds && place->night && noise_howl_climate(place->climate);
    default: return 0;
    }
}

int noise_howl_climate(int climate)
{
    return climate == CLIMATE_WOODLANDS || climate == CLIMATE_HAUNTED || climate == CLIMATE_MOUNTAIN || climate == CLIMATE_MOUNTAIN_WOODS;
}

int noise_hour_rung(unsigned long was, unsigned long now)
{
    return now > was && now - was < MINUTES_PER_HOUR && now / MINUTES_PER_HOUR != was / MINUTES_PER_HOUR;
}

int noise_sound(int kind) { return kind >= 0 && kind < NOISE_KINDS ? g_sound_of[kind] : 0; }
float noise_volume(int kind) { return kind >= 0 && kind < NOISE_KINDS ? volume_of(kind) : 0.0f; }

int noise_clop(int mount, float speed, float top)
{
    if (mount == MOUNT_FOOT || speed <= NOISE_CLOP_STILL) { return 0; }
    if (mount == MOUNT_CART) { return NOISE_ID_HORSE_AND_CART; }
    return speed * (float)PERCENT > top * (float)NOISE_CLOP_FAST ? NOISE_ID_HORSE_CLOP_FAST : NOISE_ID_HORSE_CLOP;
}

void noises_reset(void)
{
    g_armed = 0;
    g_bell_known = 0;
}

/* Gathered only when a noise is due. */
void noises_place(NoisePlace *place)
{
    const PlaceWhere *where = &world_where()->where;
    const Body *body = move_body();
    Camera cam;
    int px, py, type, faction, quality, region;
    unsigned key;

    mem_zero(place, sizeof(*place));
    place->outdoors = where->kind == WHERE_WORLD;
    place->mount = move_mounted();
    place->beast = curse_beast();
    place->head_under = move_water_depth() == WATER_HEAD;
    if (where->kind == WHERE_WORLD) {
        int minute = (int)(game_state()->minutes % MINUTES_PER_DAY);

        place->night = !IS_DAYTIME(minute);
        move_camera(&cam);
        if (travel_pixel(&cam, &px, &py)) {
            int lr, li;

            place->climate = travel_climate(px, py);
            place->wilds = !worldmap_location(px, py, &lr, &li);
            place->graveyard = where->located && worldmap_location_type(px, py) == WORLDMAP_GRAVEYARD;
        }
        if (where->located && events_on() && events_town_underfoot(&region, 0)) { events_town_ambience(region, &place->town); }
    } else if (where->kind == WHERE_DUNGEON) {
        place->dungeon_water = world_block_water(travel_whole_world(), body->feet[0], body->feet[2], &place->water_y);
    } else if (where->kind == WHERE_INSIDE) {
        place->bookseller = travel_building(&type, &faction, &quality, &key) && type == BUILDING_BOOKSELLER;
    }
}

/* A noise of a kind, where it belongs: the water under the player, the player's own at the player, the rest somewhere about. */
static void sound_noise(int kind, const NoisePlace *place)
{
    const Body *body = move_body();
    float bearing, far;
    int id = g_sound_of[kind];

    if (kind == NOISE_WATER) { sound_at(id, body->feet[0], place->water_y, body->feet[2]); return; }
    if (kind == NOISE_BUBBLES || kind == NOISE_WHINNY || kind == NOISE_BEAST) { play_sound(id); return; }
    /* The spooky tones: the mid or the low, drawn each time. */
    if (kind == NOISE_EVENT_SPOOKY && noise_range(0, 1)) { id = NOISE_ID_SPOOKY_LOW; }
    bearing = (float)noise_range(0, ANGLE_FULL - 1) * (DF_TAU / (float)ANGLE_FULL);
    far = (float)noise_range(NOISE_NEAR, NOISE_FAR);
    sound_at_volume(id, body->feet[0] + far * df_sin(bearing), body->feet[1] + body->eye_now, body->feet[2] + far * df_cos(bearing), volume_of(kind));
}

/* Whether the town at region, index has a temple: the map's services, read when another town is first asked about. */
static int town_has_temple(int region, int index)
{
    if (region != g_temple_region || index != g_temple_index) {
        g_temple_region = region; g_temple_index = index;
        g_temple_has = (exterior_services(region, index) & MAP_SERVICE_TEMPLES) != 0;
    }
    return g_temple_has;
}

int noise_hour_bell(double wx, double wz, int region, int index, double *bx, double *bz, float *volume)
{
    double dx, dz, d;

    if (wild_bell_near(wx, wz, NOISE_HOUR_BELL_SEEK, bx, bz)) {
        dx = *bx - wx; dz = *bz - wz;
        d = df_sqrt(dx * dx + dz * dz);
        if (d > NOISE_HOUR_BELL_REACH) { d = NOISE_HOUR_BELL_REACH; }
        *volume = NOISE_HOUR_BELL_VOLUME * (1.0f - (1.0f - NOISE_HOUR_BELL_FAINT) * (float)(d / NOISE_HOUR_BELL_REACH));
        return NOISE_BELL_TEMPLE;
    }
    if (region >= 0 && town_has_temple(region, index)) {
        *volume = NOISE_HOUR_BELL_VOLUME * NOISE_HOUR_BELL_FAINT;
        return NOISE_BELL_ABOUT;
    }
    return NOISE_BELL_NONE;
}

/*
 * The hours rung (noises.h): at an hour the world's clock passes, outdoors in a town with no plague, one peal: toward the nearest temple of the town's loaded blocks, or faint
 * from somewhere about when none is loaded and the town has one. A slot walk once a game hour, at most, and a read of the map's table once a town.
 */
static void hour_bell(void)
{
    unsigned long now = game_state()->minutes;
    const Body *body = move_body();
    TownAmbience town;
    double wx, wz, bx, bz, d;
    float lx, lz, far, volume, dx, dz, bearing;
    int region, index;

    if (!g_bell_known) { g_bell_seen = now; g_bell_known = 1; return; }
    if (!noise_hour_rung(g_bell_seen, now)) { g_bell_seen = now; return; }
    g_bell_seen = now;
    if (!events_town_underfoot(&region, &index)) { return; }
    if (events_on()) {
        events_town_ambience(region, &town);
        if (town.plague) { return; }
    }
    stream_world(body->feet[0], body->feet[2], &wx, &wz);
    switch (noise_hour_bell(wx, wz, region, index, &bx, &bz, &volume)) {
    case NOISE_BELL_TEMPLE:
        stream_local(bx, bz, &lx, &lz);
        dx = lx - body->feet[0]; dz = lz - body->feet[2];
        d = df_sqrt(dx * dx + dz * dz);
        /* Toward the temple, never past the noises' far ring: the mixer's fall-off would take a far tower's peal away. */
        far = d > (double)NOISE_FAR ? (float)NOISE_FAR / (float)d : 1.0f;
        sound_at_volume(NOISE_ID_BELLS, body->feet[0] + dx * far, body->feet[1] + body->eye_now, body->feet[2] + dz * far, volume);
        break;
    case NOISE_BELL_ABOUT:
        /* No temple loaded: the peal from somewhere about, at the noises' far ring. */
        bearing = (float)noise_range(0, ANGLE_FULL - 1) * (DF_TAU / (float)ANGLE_FULL);
        sound_at_volume(NOISE_ID_BELLS, body->feet[0] + (float)NOISE_FAR * df_sin(bearing), body->feet[1] + body->eye_now, body->feet[2] + (float)NOISE_FAR * df_cos(bearing), volume);
        break;
    default:
        break;
    }
}

void noises_frame(float dt)
{
    NoisePlace place;
    int kind, gathered = 0;

    hour_bell();

    if (!g_armed) {
        for (kind = 0; kind < NOISE_KINDS; kind++) { g_wait[kind] = next_wait(kind); }
        g_armed = 1;
    }
    for (kind = 0; kind < NOISE_KINDS; kind++) {
        g_wait[kind] -= dt;
        if (g_wait[kind] > 0.0f) { continue; }
        g_wait[kind] = next_wait(kind);
        if (!gathered) { noises_place(&place); gathered = 1; }
        if (noise_allowed(kind, &place)) { sound_noise(kind, &place); }
    }
}

/* This file's own tables of numbers as lists (tables/lists.h; docs/extending.md, 2): cooked into MAIN.DAT's LIST table and written back from the merged rows. */
static const ListDef g_lists_here[] = {
    { "noises_sound_of", g_sound_of, 4, 1, (df_u32)sizeof(g_sound_of) }
};
void lists_of_noises(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
