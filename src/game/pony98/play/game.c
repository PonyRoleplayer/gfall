#include "game/pony98/play/game.h"
#include "game/pony98/places/plain.h"
#include "engine/core/mem.h"
#include "engine/scene/stream.h"
#include "engine/world/world.h"

/* See game.h and docs/pony98.md. */

int pony_open(Level *level, Camera *cam)
{
    WorldSource src;
    PicSource pics;
    float x, z;

    mem_zero(level, sizeof(*level));
    /* The palette before the world opens: the far ground is baked through it. */
    level->palette = plain_palette();
    plain_sources(&src, &pics);
    if (!world_open(&src, &pics, level, PONY_START_X, PONY_START_Z, PONY_RADIUS, &x, &z)) {
        return 0;
    }
    camera_set(cam, x, world_ground(PONY_START_X, PONY_START_Z) + PONY_EYE, z, 0.0f, 0.0f);
    return 1;
}

void pony_fill(Camera *cam)
{
    world_fill(cam);
}

/* The camera's eye at the ground under it: the drawn ground's height where its chunk is in, else the land's own. */
static float ground_under(const Camera *cam)
{
    double wx, wz;
    float y;

    stream_world(cam->x, cam->z, &wx, &wz);
    if (world_tile(wx, wz, &y) < 0) {
        y = world_ground(wx, wz);
    }
    return y;
}

void pony_frame(Camera *cam, const Input *in, float dt, float budget_ms)
{
    Basis b;
    float step = PONY_WALK_SPEED * dt;

    cam->yaw = df_wrap_tau(cam->yaw + (float)in->look_dx * PONY_LOOK_RADIANS);
    cam->pitch -= (float)in->look_dy * PONY_LOOK_RADIANS;
    cam->pitch = cam->pitch > PONY_PITCH_MOST ? PONY_PITCH_MOST : (cam->pitch < -PONY_PITCH_MOST ? -PONY_PITCH_MOST : cam->pitch);
    camera_basis(cam, &b);
    /* Across the ground: the forward and right axes without their height. */
    cam->x += (b.fx * (float)in->move_f + b.rx * (float)in->move_r) * step;
    cam->z += (b.fz * (float)in->move_f + b.rz * (float)in->move_r) * step;
    world_update(cam, budget_ms);
    cam->y = ground_under(cam) + PONY_EYE;
}

void pony_close(void)
{
    world_close();
}
