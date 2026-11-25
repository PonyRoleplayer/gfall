#ifndef ENG_SKYBODY_H
#define ENG_SKYBODY_H

#include "engine/core/df.h"
#include "engine/gfx/sky.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/*
 * A body on the sky (sky_set_body, docs/daylight.md): its quad and its
 * picture's room, here so hostcheck works out the numbers sky.c keeps
 * and the sky pass draws.
 *
 * The quad faces the eye a unit out along the body's direction d (yaw
 * as the camera's, pitch up from the horizon). Its right axis is level,
 * at right angles to the yaw, and its up axis is at right angles to both,
 * so the picture stands upright on the horizon at any height. Half its
 * width out along the right axis is tan(width / 2), and half its height
 * likewise: the quad subtends the body's angles exactly. The sky pass
 * scales the corners by its own radius and adds the camera's position.
 */

/* Corners a unit out: 0 top-left, 1 top-right, 2 bottom-right, 3 bottom-left, each x, y, z. */
static void sky_body_corners(const SkyBody *b, float out[4][3])
{
    float sy, cy, sp, cp;
    float d[3], r[3], u[3];
    float w, h, hw, hh;
    int k;

    sy = df_sin(b->yaw);
    cy = df_cos(b->yaw);
    sp = df_sin(b->pitch);
    cp = df_cos(b->pitch);
    d[0] = sy * cp;
    d[1] = sp;
    d[2] = cy * cp;
    /* At yaw 0 the camera's right is world +X: the right axis at yaw a is (cos a, 0, -sin a). */
    r[0] = cy;
    r[1] = 0.0f;
    r[2] = -sy;
    /* d x r turned to point up: (-sin a sin p, cos p, -cos a sin p). */
    u[0] = -sy * sp;
    u[1] = cp;
    u[2] = -cy * sp;
    w = b->width < SKY_BODY_ARC_MAX ? b->width : SKY_BODY_ARC_MAX;
    h = b->height < SKY_BODY_ARC_MAX ? b->height : SKY_BODY_ARC_MAX;
    w = w > 0.0f ? w : 0.0f;
    h = h > 0.0f ? h : 0.0f;
    hw = df_sin(w * 0.5f) / df_cos(w * 0.5f);
    hh = df_sin(h * 0.5f) / df_cos(h * 0.5f);
    for (k = 0; k < 3; k++) {
        out[0][k] = d[k] - hw * r[k] + hh * u[k];
        out[1][k] = d[k] + hw * r[k] + hh * u[k];
        out[2][k] = d[k] + hw * r[k] - hh * u[k];
        out[3][k] = d[k] - hw * r[k] - hh * u[k];
    }
}

/*
 * The picture into its room: w by h indices at the top-left of a
 * SKY_BODY_SIDE square, index 0 (clear) round it, so the clamped edge
 * and the filter read clear past the picture. 0 for a size that does not fit.
 */
static int sky_body_pad(const df_u8 *pixels, int w, int h, df_u8 *out)
{
    int x;
    int y;

    if (!pixels || !out || w < 1 || h < 1 || w > SKY_BODY_SIDE || h > SKY_BODY_SIDE) {
        return 0;
    }
    for (y = 0; y < SKY_BODY_SIDE; y++) {
        for (x = 0; x < SKY_BODY_SIDE; x++) {
            out[y * SKY_BODY_SIDE + x] = x < w && y < h ? pixels[y * w + x] : 0;
        }
    }
    return 1;
}

#pragma GCC diagnostic pop

#endif
