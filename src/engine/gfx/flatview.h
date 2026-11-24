#ifndef ENG_FLATVIEW_H
#define ENG_FLATVIEW_H

#include "engine/gfx/camera.h"
#include "engine/scene/scene.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/*
 * A flat's card in view space (docs/sprites.md): draw_flat's corners,
 * here so hostcheck works out the same numbers the frame draws.
 *
 * Every flat of a frame faces the camera the same way, so its up axis in
 * view space is worked out once a frame (flat_view_up), not for each
 * flat. Its right axis is the view's own x. A flat's four corners are
 * then its centre, turned to the view once, plus and minus half its
 * width along x and half its height along that up axis
 * (flat_view_corners). Upright (the lean off) the up axis is world up,
 * so the card is a vertical wall facing the camera's yaw: its bottom
 * edge is at the flat's foot, its depth where it stands, at any pitch.
 */

/* The up axis of every flat this frame, in view space (flat_facing turned by the camera). */
static void flat_view_up(const Camera *cam, const Basis *basis, float up[3])
{
    float ux, uy, uz;
    float z1;

    flat_facing(cam->pitch, basis->fx, basis->fz, &ux, &uy, &uz);
    z1 = ux * basis->fx + uz * basis->fz;
    up[0] = ux * basis->rx + uz * basis->rz;
    up[1] = uy * basis->cp - z1 * basis->sp;
    up[2] = uy * basis->sp + z1 * basis->cp;
}

/*
 * A flat's corners in view space, from its centre there (cx, cy, cz),
 * half its width hx and half its height hy: 0 top-left, 1 top-right,
 * 2 bottom-right, 3 bottom-left, each x, y, z.
 */
static void flat_view_corners(const float up[3], float cx, float cy, float cz, float hx, float hy,
                              float out[4][3])
{
    float ux, uy, uz;

    ux = up[0] * hy;
    uy = up[1] * hy;
    uz = up[2] * hy;
    out[0][0] = cx - hx + ux;
    out[0][1] = cy + uy;
    out[0][2] = cz + uz;
    out[1][0] = cx + hx + ux;
    out[1][1] = cy + uy;
    out[1][2] = cz + uz;
    out[2][0] = cx + hx - ux;
    out[2][1] = cy - uy;
    out[2][2] = cz - uz;
    out[3][0] = cx - hx - ux;
    out[3][1] = cy - uy;
    out[3][2] = cz - uz;
}

#pragma GCC diagnostic pop

#endif
