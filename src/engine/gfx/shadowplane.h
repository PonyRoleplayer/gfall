#ifndef ENG_SHADOWPLANE_H
#define ENG_SHADOWPLANE_H

#include "engine/core/df.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/*
 * The plane a blob shadow lies on (docs/sprites.md, Blob shadows): drawflat.c's fit, here so hostcheck works out the same tilt the frame
 * draws.
 *
 * The floor is asked at an entity's feet and a disc's radius r either way along x and along z. Along each axis the two halves are taken
 * apart: a half's rise is its sample's height less the feet's over r, and a half counts when its sample found a floor and its rise is no
 * steeper than SHADOW_SLOPE_MOST. Both count: the disc is tilted to their mean (the plane through the two samples, a ramp or a hillside).
 * One counts: to that one alone (beside a wall, whose side has no floor within reach; at a ledge, whose side drops away; on a step's edge).
 * Neither: level at the feet' height (a stair's middle, where both halves climb a riser, or a corner). So a disc is drawn wherever the feet
 * have a floor, never left out for its sides: the part that reaches into a wall or under the next step is hidden by the depth test, and
 * the part over a drop floats a step's height at most. Measured over Daggerfall's Privateer's Hold before (2026-12-04, the branch `dagger`), a third of
 * the floor beside walls and on stairs had none, and a creature walking there had its disc come and go.
 */

/* The floor's rise a unit across, past which a half of the disc would lie on a cliff or a riser, not a slope (about 35 degrees). */
#define SHADOW_SLOPE_MOST 0.7f

/*
 * One axis: the feet's floor at y, the samples r below and above along the axis (lo_ok, lo; hi_ok, hi: found and height). The rise a unit
 * along the axis the disc is tilted to, within SHADOW_SLOPE_MOST either way.
 */
static float shadow_rise(float y, int lo_ok, float lo, int hi_ok, float hi, float r)
{
    float down = lo_ok ? (y - lo) / r : 0.0f, up = hi_ok ? (hi - y) / r : 0.0f;

    lo_ok = lo_ok && df_absf(down) <= SHADOW_SLOPE_MOST;
    hi_ok = hi_ok && df_absf(up) <= SHADOW_SLOPE_MOST;
    if (lo_ok && hi_ok) { return (down + up) * 0.5f; }
    if (hi_ok) { return up; }
    if (lo_ok) { return down; }
    return 0.0f;
}

#pragma GCC diagnostic pop

#endif
