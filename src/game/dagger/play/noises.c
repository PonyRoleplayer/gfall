#include "game/dagger/play/noises.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/travel/worldstate.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/places/world.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/tables/buildingtypes.h"
#include "engine/scene/scene.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"

/* See noises.h. */

static const float g_every[NOISE_KINDS] = {
    NOISE_GRAVEYARD_EVERY, NOISE_GRAVEYARD_EVERY, NOISE_WATER_EVERY, NOISE_BUBBLES_EVERY, NOISE_BELLS_EVERY, NOISE_WHINNY_EVERY, NOISE_BEAST_EVERY,
    NOISE_EVENT_BELLS_EVERY, NOISE_EVENT_CREEPY_CALL_EVERY, NOISE_EVENT_SPOOKY_EVERY, NOISE_EVENT_DRUMS_EVERY, NOISE_EVENT_FANFARE_EVERY, NOISE_EVENT_CROWS_EVERY
};
static const int g_sound_of[NOISE_KINDS] = {
    NOISE_ID_CREEPY_BIRD, NOISE_ID_DISTANT_HOWL, NOISE_ID_WATER_GENTLE, NOISE_ID_WATER_BUBBLES, NOISE_ID_BELLS, NOISE_ID_HORSE_WHINNY, NOISE_ID_BEAST_MOVE,
    NOISE_ID_BELLS, NOISE_ID_CREEPY_BIRD, NOISE_ID_SPOOKY_MID, NOISE_ID_DRUMS, NOISE_ID_FANFARE, NOISE_ID_CREEPY_LAUGHS
};
static const float g_volume[NOISE_KINDS] = {
    SOUND_VOLUME_FULL, SOUND_VOLUME_FULL, SOUND_VOLUME_FULL, SOUND_VOLUME_FULL, SOUND_VOLUME_FULL, SOUND_VOLUME_FULL, SOUND_VOLUME_FULL,
    NOISE_EVENT_BELLS_VOLUME, NOISE_EVENT_DISTANT_VOLUME, NOISE_EVENT_DISTANT_VOLUME, NOISE_EVENT_DISTANT_VOLUME, NOISE_EVENT_FANFARE_VOLUME, NOISE_EVENT_CROWS_VOLUME
};

/* Seconds until each kind is due, drawn when g_armed is clear. */
static float g_wait[NOISE_KINDS];
static int g_armed;

/* The noises' own draws (draw_private): not the game's stream, which the rules' rolls and the seeded places take from; a noise must not move what a blow or a shelf draws. */
static df_u32 g_draw = 1u;
static int noise_range(int least, int most)
{
    return draw_private(&g_draw, least, most);
}

/* The next wait of a kind: its average, half to half again. */
static float next_wait(int kind)
{
    return g_every[kind] * (float)noise_range(NOISE_WAIT_LEAST, NOISE_WAIT_MOST) / (float)PERCENT;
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
    default: return 0;
    }
}

int noise_sound(int kind) { return kind >= 0 && kind < NOISE_KINDS ? g_sound_of[kind] : 0; }
float noise_volume(int kind) { return kind >= 0 && kind < NOISE_KINDS ? g_volume[kind] : 0.0f; }

int noise_clop(int mount, float speed, float top)
{
    if (mount == MOUNT_FOOT || speed <= NOISE_CLOP_STILL) { return 0; }
    if (mount == MOUNT_CART) { return NOISE_ID_HORSE_AND_CART; }
    return speed * (float)PERCENT > top * (float)NOISE_CLOP_FAST ? NOISE_ID_HORSE_CLOP_FAST : NOISE_ID_HORSE_CLOP;
}

void noises_reset(void)
{
    g_armed = 0;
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
    if (where->kind == WHERE_WORLD && where->located) {
        move_camera(&cam);
        place->graveyard = travel_pixel(&cam, &px, &py) && worldmap_location_type(px, py) == WORLDMAP_GRAVEYARD;
        if (events_on() && events_town_underfoot(&region, 0)) { events_town_ambience(region, &place->town); }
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
    sound_at_volume(id, body->feet[0] + far * df_sin(bearing), body->feet[1] + body->eye_now, body->feet[2] + far * df_cos(bearing), g_volume[kind]);
}

void noises_frame(float dt)
{
    NoisePlace place;
    int kind, gathered = 0;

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
