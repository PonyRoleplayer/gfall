/*
 * Pony98's host test (docs/pony98.md): the blank game's plain opened
 * and filled with no card (host_card.c), a second of walking, and the
 * camera kept on the ground. Its own program: make pony98-check runs it.
 */
#include "check_util.h"

#include "engine/core/mem.h"
#include "engine/scene/stream.h"
#include "engine/world/world.h"
#include "game/pony98/places/plain.h"
#include "game/pony98/play/game.h"

#include <stdio.h>
#include <string.h>

/* A second of frames at this rate, walking forward. */
#define FRAMES 30
#define FRAME_DT (1.0f / FRAMES)
#define BUDGET_MS 50.0f

int main(void)
{
    static Level level;
    Camera cam;
    Input in;
    double wx0, wz0, wx1, wz1;
    int chunks, flora, pictures, k, ok;
    const Palette *pal;

    mem_init();
    pal = plain_palette();
    check_expect(pal->g[PLAIN_GRASS_FIRST + PLAIN_RAMP / 2] > pal->r[PLAIN_GRASS_FIRST + PLAIN_RAMP / 2]
                 && pal->b[PLAIN_WATER_FIRST + PLAIN_RAMP / 2] > pal->r[PLAIN_WATER_FIRST + PLAIN_RAMP / 2],
                 "pony98: the palette's grass is green and its water blue");
    check_expect(pony_open(&level, &cam) && level.palette == pal && level.streamed, "pony98: the plain opens");
    pony_fill(&cam);
    world_stats(&chunks, &flora, &pictures);
    check_expect(chunks == (2 * PONY_RADIUS + 1) * (2 * PONY_RADIUS + 1) && flora == 0 && pictures > 0, "pony98: the radius is in, with its ground pictures and no flora");
    stream_world(cam.x, cam.z, &wx0, &wz0);
    check_expect(check_near((float)(wx0 - PONY_START_X), 0.0f, 0.5f) && check_near((float)(wz0 - PONY_START_Z), 0.0f, 0.5f), "pony98: the camera starts where the game says");
    check_expect(check_near(cam.y, plain_height(PONY_START_X, PONY_START_Z) + PONY_EYE, 0.5f), "pony98: the eye over the land at the start");
    memset(&in, 0, sizeof(in));
    in.move_f = 1;
    for (k = 0, ok = 1; k < FRAMES; k++) {
        float ground;

        pony_frame(&cam, &in, FRAME_DT, BUDGET_MS);
        stream_world(cam.x, cam.z, &wx1, &wz1);
        ok &= world_tile(wx1, wz1, &ground) >= 0 && check_near(cam.y, ground + PONY_EYE, 0.01f);
    }
    stream_world(cam.x, cam.z, &wx1, &wz1);
    check_expect(ok, "pony98: the eye follows the drawn ground as it walks");
    /* Yaw 0 looks north (camera_basis): a second forward is a second's walk north. */
    check_expect(check_near((float)(wz1 - wz0), PONY_WALK_SPEED, 1.0f) && check_near((float)(wx1 - wx0), 0.0f, 0.5f), "pony98: a second's walk north");
    memset(&in, 0, sizeof(in));
    in.look_dx = 100;
    pony_frame(&cam, &in, FRAME_DT, BUDGET_MS);
    check_expect(check_near(cam.yaw, 100.0f * PONY_LOOK_RADIANS, 0.0001f), "pony98: the mouse turns the view");
    pony_close();
    check_expect(!world_active(), "pony98: closed");
    if (check_failed()) {
        fprintf(stderr, "pony98 host check failed\n");
        return 1;
    }
    printf("pony98: the plain, the walk and the look ok\n");
    return 0;
}
