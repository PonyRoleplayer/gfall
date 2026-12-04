#ifndef DF_DRAW_H
#define DF_DRAW_H

#include "engine/core/df.h"
#include "engine/gfx/camera.h"

struct Level;
struct Mesh;
struct Image;
struct ModelPicture;

/* gfx_model_picture and gfx_model_view's work (gfx.h; docs/pictures.md, A model in a screen). */
void draw_model_picture(const struct Image *img, int pic, struct ModelPicture *out);
void draw_model_view(const struct Mesh *mesh, const struct ModelPicture *pics, int npics, int x, int top,
                     int w, int h, float yaw, float distance, float height);

/*
 * Longest visible list one frame draws, for models and for sprites.
 * Past it the rest are not drawn. A count equal to this was cut.
 */
#define DRAW_VIS_MAX 2048

/* Transform, clip to the near plane, project, submit, swap. */

void draw_frame(const Camera *cam, const struct Level *level);

/* Called after the frame, before the buffer swaps. 0 clears it. */
void draw_set_extra(void (*fn)(void));
/* Called after the scene and before the HUD. 0 clears it. */
void draw_set_under(void (*fn)(void));
/*
 * Far clip in world units. Default is DF_FAR. Clamped to DF_FAR_MAX. The
 * fog's range and the cull's limit move with it (gfx_set_far is this).
 */
void draw_set_far(float far);
float draw_far(void);
/*
 * The view's roll (gfx_set_roll), radians, any angle: the frame's basis is
 * rolled by it (camera_roll), so the 3D passes and the cull turn with the
 * camera; the overlay does not (docs/glide.md, The view's roll).
 */
void draw_set_roll(float radians);
float draw_roll(void);
/* 1 drops ARCH3D faces whose normal points away. 0 draws them. */
void draw_set_faces(int on);
int draw_faces(void);
/*
 * 1 (default): a model's corners are turned to the view once each, however
 * many faces share them (docs/glide.md, Corners once a model). 0: every
 * face works out its own, as before; the same picture, to compare.
 */
void draw_set_vert_cache(int on);
int draw_vert_cache(void);
/* Last frame: face corners drawn through the cache, and how many of them had to be worked out. */
void draw_corner_stats(int *asked, int *made);
/* 1 (default): models drawn nearest first, the ground last; 0 in the place's order (docs/culling.md). */
void draw_set_near_first(int on);
int draw_near_first(void);
/* Counts from the last world frame. A frozen console keeps these. */
void draw_stats(int *models, int *sprites, int *kept, int *dropped);
/*
 * Mean and worst world frame in ms over the last whole second of world
 * frames, swap to swap. Returns how many frames that second held, 0
 * before the first second. Console frames are not counted.
 */
int draw_frame_time(float *avg_ms, float *worst_ms);
/*
 * The view the last frame drew: its far clip, and where its fog started
 * and went solid. Under the weather's simulation they are the weather's.
 */
void draw_view(float *far_now, float *fog_near, float *fog_far);
/* Forget what the last level left in draw's caches. gfx_prepare calls it. */
void draw_prepare(void);
/* The eye's light, gfx_eye_light. */
df_u32 draw_eye_light(void);
/*
 * Hold the frame on the glass, dimmed, with text in the middle
 * ("Loading..."), while a place loads with the card open. Swaps it to
 * the front; nothing else is drawn until the next frame.
 */
void draw_hold(const char *text);
/* The next secs of frames fade in from black. 0 cancels a fade. */
void draw_fade_in(float secs);
/*
 * The game's fade to black (gfx_set_fade): 0 none, 1 black, clamped. Held
 * until set again, over places and screens alike; the darker of it and a
 * fade-in is drawn, last, over the HUD and the game's pictures.
 */
void draw_set_fade(float amount);
float draw_fade(void);
/* The render passes at the x87's 24-bit precision: 1 (default), or 0 to compare. */
void draw_set_fpu_single(int on);
int draw_fpu_single(void);
/* Sprites point sampled (1, default: crisp, as Daggerfall drew them) or bilinear (0). */
void draw_set_sprite_point(int on);
int draw_sprite_point(void);
/* Water drawn (1, default: its surface, and the eye under it in its colour) or not (docs/water.md). */
void draw_set_water(int on);
int draw_water(void);
/* See gfx_set_pause. */
void draw_set_pause(int on);
int draw_pause(void);
/* See gfx_set_use_key. */
void draw_set_use_key(int on);
/* See gfx_prime. */
void draw_prime(const struct Level *level, const Camera *cam);
/*
 * Uploads the light falloff pictures when want is set (the place has
 * lights). Call after glide_tex_reset and before the level's pictures.
 * 0 when they did not fit: the place is then drawn unlit.
 */
int draw_light_upload(int want, int outdoor);
/* Lights whose decals passed the cull last frame, and decals drawn. */
void draw_light_stats(int *lights, int *decals);
/*
 * Water that moves (docs/water.md): the surface's ripple picture, DRAW_WATER_TEX a side, made by code and uploaded beside the light
 * falloff (after glide_tex_reset, before the level's pictures); 0 when it did not fit, and the water is drawn flat as before.
 * draw_water_picture fills its 565 texels (a pure function the tests read): three waves of whole periods, so it tiles, between
 * DRAW_WATER_LOW and white. The switch (waterdrift, 1 by default) draws it drifting; 0 is the flat surface.
 */
#define DRAW_WATER_TEX 32
#define DRAW_WATER_LOW 0.82f
int draw_water_upload(void);
void draw_water_picture(df_u16 *pixels);
void draw_set_water_drift(int on);
int draw_water_drift(void);
/*
 * Blob shadows (docs/sprites.md, Blob shadows): a soft dark disc on the floor under each of the nearest DRAW_SHADOWS_MOST entities, drawn
 * before them. The disc is DRAW_SHADOW_TEX a side, made by code (draw_shadow_picture, a pure function: white round a centre darkened by
 * DRAW_SHADOW_DEPTH), uploaded with the light falloff; 0 when it did not fit, and no shadow is drawn. The switch (shadows, 1 by default).
 * draw_shadow_count is how many were drawn last frame.
 */
#define DRAW_SHADOWS_MOST 12
#define DRAW_SHADOW_TEX 16
#define DRAW_SHADOW_DEPTH 0.45f
int draw_shadow_upload(void);
void draw_shadow_picture(df_u16 *pixels);
void draw_set_shadows(int on);
int draw_shadows(void);
int draw_shadow_count(void);

#endif
