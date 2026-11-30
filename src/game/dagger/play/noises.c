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

/* See noises.h. */

static const float g_every[NOISE_KINDS] = {
    NOISE_GRAVEYARD_EVERY, NOISE_GRAVEYARD_EVERY, NOISE_WATER_EVERY, NOISE_BUBBLES_EVERY, NOISE_BELLS_EVERY, NOISE_WHINNY_EVERY, NOISE_BEAST_EVERY
};
static const int g_sound_of[NOISE_KINDS] = {
    NOISE_ID_CREEPY_BIRD, NOISE_ID_DISTANT_HOWL, NOISE_ID_WATER_GENTLE, NOISE_ID_WATER_BUBBLES, NOISE_ID_BELLS, NOISE_ID_HORSE_WHINNY, NOISE_ID_BEAST_MOVE
};

/* Seconds until each kind is due; 0 or less with g_armed clear means not drawn yet. The clop now playing, 0 for none. */
static float g_wait[NOISE_KINDS];
static int g_armed;
static int g_clop;

/*
 * The noises' own draws: not the game's stream, which the rules' rolls and the seeded places take from; a noise must not move what a blow or a shelf draws. A linear congruential
 * generator (Numerical Recipes' constants), its high bits used.
 */
#define NOISE_RAND_MULTIPLIER 1664525u
#define NOISE_RAND_ADD 1013904223u
#define NOISE_RAND_SHIFT 16
static df_u32 g_draw = 1u;
static int noise_range(int least, int most)
{
    g_draw = g_draw * NOISE_RAND_MULTIPLIER + NOISE_RAND_ADD;
    return least + (int)((g_draw >> NOISE_RAND_SHIFT) % (df_u32)(most - least + 1));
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
    default: return 0;
    }
}

int noise_clop(int mount, float speed, float top)
{
    if (mount == MOUNT_FOOT || speed <= 0.0f) { return 0; }
    if (mount == MOUNT_CART) { return NOISE_ID_HORSE_AND_CART; }
    return speed * (float)PERCENT > top * (float)NOISE_CLOP_FAST ? NOISE_ID_HORSE_CLOP_FAST : NOISE_ID_HORSE_CLOP;
}

void noises_reset(void)
{
    g_armed = 0;
    if (g_clop) { sound_loop(0); g_clop = 0; }
}

/* Where the player is, as the rules ask it. Gathered only when a noise is due. */
static void place_now(NoisePlace *place)
{
    const PlaceWhere *where = &world_where()->where;
    const Body *body = move_body();
    Camera cam;
    int px, py, type, faction, quality;
    unsigned key;

    place->graveyard = place->dungeon_water = place->bookseller = 0;
    place->water_y = 0.0f;
    place->outdoors = where->kind == WHERE_WORLD;
    place->mount = move_mounted();
    place->beast = curse_beast();
    place->head_under = move_water_depth() == WATER_HEAD;
    if (where->kind == WHERE_WORLD && where->located) {
        move_camera(&cam);
        place->graveyard = travel_pixel(&cam, &px, &py) && worldmap_location_type(px, py) == WORLDMAP_GRAVEYARD;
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

    if (kind == NOISE_WATER) { sound_at(g_sound_of[kind], body->feet[0], place->water_y, body->feet[2]); return; }
    if (kind == NOISE_BUBBLES || kind == NOISE_WHINNY || kind == NOISE_BEAST) { play_sound(g_sound_of[kind]); return; }
    bearing = (float)noise_range(0, ANGLE_FULL - 1) * (DF_TAU / (float)ANGLE_FULL);
    far = (float)noise_range(NOISE_NEAR, NOISE_FAR);
    sound_at(g_sound_of[kind], body->feet[0] + far * df_sin(bearing), body->feet[1] + body->eye_now, body->feet[2] + far * df_cos(bearing));
}

void noises_frame(float dt)
{
    NoisePlace place;
    int kind, gathered = 0, clop, mount;
    float top;

    if (!g_armed) {
        for (kind = 0; kind < NOISE_KINDS; kind++) { g_wait[kind] = next_wait(kind); }
        g_armed = 1;
    }
    for (kind = 0; kind < NOISE_KINDS; kind++) {
        g_wait[kind] -= dt;
        if (g_wait[kind] > 0.0f) { continue; }
        g_wait[kind] = next_wait(kind);
        if (!gathered) { place_now(&place); gathered = 1; }
        if (noise_allowed(kind, &place)) { sound_noise(kind, &place); }
    }
    /* The clop: the mount's own speed, its top the walk's with the mount's share (move.h). */
    mount = move_mounted();
    top = mount == MOUNT_FOOT ? 0.0f : (float)(ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, 0, 0, 0) + (mount == MOUNT_HORSE ? HORSE_SPEED_ADD : CART_SPEED_ADD));
    clop = noise_clop(mount, move_mount_speed(), top);
    if (clop != g_clop) { sound_loop(clop); g_clop = clop; }
}
