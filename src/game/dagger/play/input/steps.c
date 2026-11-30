#include "game/dagger/play/input/steps.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/travel/worldstate.h"
#include "engine/scene/scene.h"
#include "engine/scene/weather.h"

/* See steps.h. */

/* footstep_sound_ids (0x187670): a pair a kind, in STEP_* order. */
static const unsigned char g_step_sound[STEP_KINDS][2] = {
    { 53, 74 }, { 57, 77 }, { 54, 75 }, { 55, 76 }, { 56, 78 }, { 90, 90 }
};

/* Where the last step sounded (the body's feet, in the place's frame), whether one has, and which of the pair is next. */
static float g_step_x, g_step_z;
static int g_step_have, g_step_second;

int footstep_kind(int where, int surface, int depth, int snowing, int wading)
{
    int kind;

    if (where == WHERE_WORLD) {
        kind = snowing ? STEP_SNOW : STEP_LAND;
    } else if (where == WHERE_INSIDE) {
        kind = STEP_WOOD;
    } else {
        /* The floor's own kind; a byte past the five is stone (click.c 1263). */
        kind = surface >= STEP_STONE && surface <= STEP_SHALLOW ? surface : STEP_STONE;
        if (depth == WATER_FEET) { kind = STEP_SHALLOW; }
        if (depth == WATER_WAIST) { kind = STEP_SPLASH; }
        if (depth == WATER_HEAD) { return -1; }
    }
    if (wading) { kind = STEP_SPLASH; }
    return kind;
}

int footstep_sound(int kind, int second)
{
    return kind >= 0 && kind < STEP_KINDS ? g_step_sound[kind][second ? 1 : 0] : 0;
}

void footsteps_reset(void)
{
    g_step_have = 0;
}

void footsteps_frame(void)
{
    const Body *body = move_body();
    Weather weather;
    float dx, dz;
    int kind, depth;

    if (!g_step_have) {
        g_step_x = body->feet[0]; g_step_z = body->feet[2];
        g_step_have = 1;
        return;
    }
    depth = move_water_depth();
    /* On the ground, or a swimmer at the surface (who has no ground under them and still splashes). */
    if (!body->grounded && depth != WATER_WAIST) { return; }
    dx = body->feet[0]-g_step_x; dz = body->feet[2]-g_step_z;
    if (dx*dx+dz*dz <= FOOTSTEP_STRIDE*FOOTSTEP_STRIDE) { return; }
    g_step_x = body->feet[0]; g_step_z = body->feet[2];
    if (dx*dx+dz*dz > FOOTSTEP_JUMP*FOOTSTEP_JUMP) { return; }
    weather_state(&weather);
    kind = footstep_kind(world_where()->where.kind, body->surface, depth, weather.kind == WEATHER_SNOW, move_wading());
    if (kind < 0 || move_mounted()) { return; }
    play_sound(footstep_sound(kind, g_step_second));
    g_step_second = !g_step_second;
}
