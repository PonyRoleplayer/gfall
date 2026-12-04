/*
 * What draw.c and its parts share: the includes, the clip polygon's
 * corner (Vtx) and a frame's model pass, the view state draw_frame sets
 * and the passes read, and the calls between the parts. Only the draw
 * files include it; draw.h is the interface. Which part holds what is in
 * docs/glide.md, Draw's files.
 */

#ifndef DRAW_INTERNAL_H
#define DRAW_INTERNAL_H

#define WINVER 0x0400
#define _WIN32_WINNT 0x0400
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "engine/gfx/draw.h"
#include "engine/gfx/gfx.h"
#include "engine/assets/level.h"
#include "engine/core/log.h"
#include "engine/core/prof.h"
#include "engine/gfx/glide.h"
#include "engine/ui/console.h"
#include "engine/ui/shot.h"
#include "engine/ui/build.h"
#include "engine/ui/hud.h"
#include "engine/ui/font.h"
#include "engine/ui/pic.h"
#include "engine/gfx/texcache.h"
#include "engine/gfx/texres.h"
#include "engine/gfx/mip.h"
#include "engine/scene/light.h"
#include "engine/scene/entity.h"
#include "engine/scene/clock.h"
#include "engine/scene/daylight.h"
#include "engine/scene/weather.h"
#include "engine/scene/walker.h"
#include "engine/scene/interact.h"
#include "engine/scene/automap.h"
#include "engine/scene/spawn.h"
#include "engine/sound/ambience.h"
#include "engine/sound/sound.h"
#include "engine/gfx/sky.h"
#include "engine/gfx/modelview.h"
#include "engine/gfx/viewvert.h"
#include "engine/gfx/flatview.h"

#define CLIP_MAX GLIDE_POLY_MAX
/* A face of more corners than this is drawn as triangles: 6 planes may add 6. 26 holds ARCH3D's 24. */
#define FACE_MAX (CLIP_MAX - 6)

typedef struct Vtx {
    float x, y, z;
    float u, v;
} Vtx;

/*
 * What every model of a frame is drawn under: the place, the view, the
 * daylight and its key light, the ambient, and the tint last sent (kept
 * here so a run of models with one colour sends it once).
 */
typedef struct ModelPass {
    const Level *level;
    const Camera *cam;
    const Basis *basis;
    const Daylight *dl;
    int lit;
    int noted;
    df_u32 ambient;
    df_u32 tinted;
} ModelPass;

/* What the parts share, under the part that defines it. */

/* draw.c */
extern float dr_limit;
extern int dr_faces;
extern int dr_faces_kept;
extern int dr_faces_drop;
extern float dr_clip_x;
extern float dr_clip_y;
extern float dr_focal;
extern float dr_proj_cx;
extern float dr_proj_cy;
extern ViewClip dr_view_clip;
extern df_u32 dr_shade[DAYLIGHT_STEPS + 1];

/* drawmodel.c */
extern float dr_eye[3];
extern df_u32 dr_eye_rgb;
extern int dr_eye_snap;
extern int dr_eye_world;
extern int dr_corners_asked;
extern int dr_corners_made;
extern int dr_fpu_single;
void dr_emit_poly(const Vtx *view, int n, float inv_w, float inv_h, float cr, float cg, float cb);
void dr_image_scale(const Image *img, int slot, float *inv_w, float *inv_h);
const Image *dr_level_image(const Level *level, int slot);
void draw_windows(const Camera *cam, const Basis *basis, const Level *level,
                  const int *order, int norder, float lamps,
                  float fog_near, float fog_far);
void draw_model(ModelPass *p, const Instance *in, const Bound *b, int index);

/* drawflat.c */
extern float dr_anim_time;
extern int dr_sprite_point;
void dr_flats_face(const Camera *cam, const Basis *basis);
void draw_flat(const Camera *cam, const Basis *basis, const Level *level, const Flat *flat);
int dr_any_entities(const Scene *sc);
void draw_entities(const Camera *cam, const Basis *basis, const Level *level, int noted, df_u32 tint);
/* The see-through entities draw_entities held back, after the water (ENT_TRANSLUCENT, docs/entities.md). */
void draw_entities_blended(const Camera *cam, const Basis *basis, const Level *level);
/* The card was reset (draw_prepare): the ripple's and the shadow disc's handles name nothing now, until they are uploaded again. */
void dr_water_forget(void);
void dr_shadow_forget(void);
/* The blob shadows under the nearest entities (draw.h), before the entities; secs is the real time since the last frame (the floors' cache). */
void draw_entity_shadows(const Camera *cam, const Basis *basis, const Level *level, float secs);

/* drawlight.c */
extern int dr_lights_drawn;
extern int dr_decals_drawn;
extern int dr_water;
void draw_lights(const Camera *cam, const Basis *basis);
void draw_water_pass(const Camera *cam, const Basis *basis, const Scene *scene);

/* drawsky.c */
extern int dr_stroke;
extern int dr_sky_serial;
float dr_flash_tick(float storm, float secs);
void draw_precip(const Camera *cam, const Basis *basis, const Weather *w, float light, float secs);
void dr_weather_light(Daylight *dl, const Weather *w);
void dr_flash_light(Daylight *dl, float flash);
void draw_sky(const Camera *cam, const Basis *basis, int alpha, df_u32 tint);

/* drawdiag.c */
void draw_light_view(const Camera *cam, const Basis *basis);
void draw_sound_voices(const Camera *cam, const Basis *basis);
void draw_sound_view(const Camera *cam, const Basis *basis, const Scene *scene);

/* drawuse.c */
void draw_use_view(const Camera *cam, const Basis *basis, const Scene *scene);
void draw_trigger_view(const Camera *cam, const Basis *basis, const Scene *scene);

/* Helpers every part needs inlined: static, one copy a part. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/* Positive means inside. Near, then far, then the four sides. */
static float plane_side(int plane, const Vtx *v)
{
    switch (plane) {
    case 0:
        return v->z - DF_NEAR;
    case 1:
        return dr_limit - v->z;
    case 2:
        return v->z * dr_clip_x + v->x;
    case 3:
        return v->z * dr_clip_x - v->x;
    case 4:
        return v->z * dr_clip_y + v->y;
    case 5:
        return v->z * dr_clip_y - v->y;
    default:
        return 1.0f;
    }
}

static void lerp_vtx(Vtx *hit, const Vtx *a, const Vtx *b, float t)
{
    hit->x = a->x + (b->x - a->x) * t;
    hit->y = a->y + (b->y - a->y) * t;
    hit->z = a->z + (b->z - a->z) * t;
    hit->u = a->u + (b->u - a->u) * t;
    hit->v = a->v + (b->v - a->v) * t;
}

#pragma GCC diagnostic pop

#endif
