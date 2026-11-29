/*
 * What light.c and its parts share: the torch colour, the lights and
 * decals of the place being lit, and the calls between the parts. Only
 * the light files include it; light.h is the interface. Which part holds
 * what is in docs/lighting.md, The light's files.
 */

#ifndef LIGHT_INTERNAL_H
#define LIGHT_INTERNAL_H

#include "engine/scene/light.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/core/prof.h"
#include "engine/scene/stream.h"

/*
 * See light.h and docs/lighting.md. Everything here runs at load or
 * when a switch changes, never per frame, so C float-to-int casts are
 * allowed; drawlight.c does the per-frame part.
 */

/* Torch colour the falloff pictures carry: warm, red strongest. */
#define LIGHT_R 1.00f
#define LIGHT_G 0.80f
#define LIGHT_B 0.55f
/*
 * The falloff times this, clipped at 1: a brighter core with the same
 * reach. At 1 the pool was too faint against the ambient in a preview.
 */
#define LIGHT_GAIN 1.5f

/* What the parts share, under the part that defines it. */

/* light.c */
extern int lt_range;
extern const Scene *lt_scene;
extern int lt_nlights;
extern int *lt_first;
extern int *lt_count;
extern float *lt_box;
extern Decal *lt_decal;
extern int lt_ndecal;
extern int lt_decal_cap;
extern float *lt_corner;
extern int lt_ncorner;
extern int lt_corner_cap;
extern df_u8 *lt_sprite_light;
extern int lt_nsprites;
extern int lt_sprite_cap;
extern int lt_light_cap;
extern df_u16 *lt_moves;
extern int lt_moves_cap;
extern int lt_mover_cap;
extern int lt_nmodels;
extern int lt_nmovers;
extern int *lt_near;
extern int lt_nnear;
extern int lt_near_cap;
extern int lt_shadow;
extern df_u32 lt_epoch;
extern int lt_outdoor;
extern int lt_stream_decals;
void lt_light_colour(const Light *li, float *r, float *g, float *b);

/* lightcut.c */
void lt_light_faces(const Instance *in, const Light *li, float reach, int fill, int light, int f0, int f1);
void light_all(const Scene *scene, int fill);

/* lightstream.c */
extern int lt_stream;
extern Decal **lt_ldecal;
extern float **lt_lcorner;
void lt_stream_rebuild(void);

/* Helpers every part needs inlined: static, one copy a part. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

static float root(float x)
{
    if (x <= 0.0f) {
        return 0.0f;
    }
    __asm__ __volatile__("fsqrt" : "=t"(x) : "0"(x));
    return x;
}

/*
 * How much light a point gets, 0..1. dr is distance over reach; cosine
 * is the angle to the face's normal, 1 for a sprite. A quadratic
 * falloff to zero at the reach, and a Lambert term softened so a torch
 * on its own wall still lights the wall around it, times LIGHT_GAIN.
 */
static float falloff(float dr, float cosine)
{
    float a;

    if (dr >= 1.0f) {
        return 0.0f;
    }
    a = 1.0f - dr;
    a = LIGHT_GAIN * a * a * (0.35f + 0.65f * cosine);
    return a > 1.0f ? 1.0f : a;
}

static df_u8 byte01(float v)
{
    if (v <= 0.0f) {
        return 0;
    }
    if (v >= 1.0f) {
        return 255;
    }
    return (df_u8)(v * 255.0f + 0.5f);
}

#pragma GCC diagnostic pop

#endif
