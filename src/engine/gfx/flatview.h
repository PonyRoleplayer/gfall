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
 * Every flat of a frame faces the camera the same way, so its up and right
 * axes in view space are worked out once a frame (flat_view_axes), not for
 * each flat. A flat's four corners are then its centre, turned to the view
 * once, plus and minus half its width along right and half its height
 * along up (flat_view_corners). Upright (the lean off) the up axis is
 * world up, so the card is a vertical wall facing the camera's yaw: its
 * bottom edge is at the flat's foot, its depth where it stands, at any
 * pitch. Right is the view's own x until the view rolls (camera_roll);
 * rolled, both axes turn with it, so a card stays upright in the world
 * and only the picture on the glass turns.
 */
typedef struct FlatAxes {
    /* Up, in view space: x, y, z. */
    float up[3];
    /* Right, in view space: x and y (it has no depth: the card faces the camera's yaw). */
    float right[2];
} FlatAxes;

/* The axes of every flat this frame, in view space (flat_facing turned by the camera and its roll). */
static void flat_view_axes(const Camera *cam, const Basis *basis, FlatAxes *ax)
{
    float ux, uy, uz;
    float z1;

    flat_facing(cam->pitch, basis->fx, basis->fz, &ux, &uy, &uz);
    z1 = ux * basis->fx + uz * basis->fz;
    ax->up[0] = ux * basis->rx + uz * basis->rz;
    ax->up[1] = uy * basis->cp - z1 * basis->sp;
    ax->up[2] = uy * basis->sp + z1 * basis->cp;
    camera_turn(basis, &ax->up[0], &ax->up[1]);
    /* The view's x, (1, 0), turned by the roll. */
    ax->right[0] = basis->cr;
    ax->right[1] = basis->sr;
}

/*
 * A flat's corners in view space, from its centre there (cx, cy, cz),
 * half its width hx and half its height hy: 0 top-left, 1 top-right,
 * 2 bottom-right, 3 bottom-left, each x, y, z.
 */
static void flat_view_corners(const FlatAxes *ax, float cx, float cy, float cz, float hx, float hy,
                              float out[4][3])
{
    float ux, uy, uz;
    float rx, ry;

    ux = ax->up[0] * hy;
    uy = ax->up[1] * hy;
    uz = ax->up[2] * hy;
    rx = ax->right[0] * hx;
    ry = ax->right[1] * hx;
    out[0][0] = cx - rx + ux;
    out[0][1] = cy - ry + uy;
    out[0][2] = cz + uz;
    out[1][0] = cx + rx + ux;
    out[1][1] = cy + ry + uy;
    out[1][2] = cz + uz;
    out[2][0] = cx + rx - ux;
    out[2][1] = cy + ry - uy;
    out[2][2] = cz - uz;
    out[3][0] = cx - rx - ux;
    out[3][1] = cy - ry - uy;
    out[3][2] = cz - uz;
}

#pragma GCC diagnostic pop

#endif
