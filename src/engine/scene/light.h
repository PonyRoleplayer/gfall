#ifndef ENG_LIGHT_H
#define ENG_LIGHT_H

#include "engine/scene/scene.h"

/*
 * Point lights on a Voodoo 1. Read docs/lighting.md before editing.
 *
 * The scene is drawn as texture times a dark ambient colour, held in
 * Glide's constant colour, so no triangle carries colour gradients.
 * Then each light that the cull says is visible lays light decals over
 * the faces it reaches: polygons cut from those faces at load, in their
 * planes, textured with a baked falloff and blended dst + dst * src.
 * A decal's edge texel is black, so it leaves the wall exactly as it
 * was; its centre doubles the wall. Sprites take one colour each, from
 * the lights around them. Flats that give light are drawn full bright.
 *
 * Plain C with no Glide, so hostcheck runs it. The decals live on the
 * heap the level was loaded on and die with it.
 */

/* Falloff pictures, one per band of the light's height over the face. */
#define LIGHT_VARIANTS 8
#define LIGHT_TEX 64
/* A street lamp's core picture's side: it spans the hot middle alone. */
#define LIGHT_CORE_TEX 32

/*
 * One cut of one face by one light. corners index light_corners():
 * x, y, z in the world, then u, v across the falloff picture, 0..1.
 * The face is lit on the side where nx * x + ny * y + nz * z + d > 0,
 * and a camera sees the decal only from there.
 */
typedef struct Decal {
    int first;
    int n;
    /*
     * The picture it is drawn with: 0..LIGHT_VARIANTS - 1 the falloff of
     * that height band; LIGHT_VARIANTS and up, outdoors only, the lamp's
     * core of band variant - LIGHT_VARIANTS (light_texture_core).
     */
    int variant;
    float nx, ny, nz, d;
    /* World box around the corners, for the per-frame cull. */
    float cx, cy, cz, ex, ey, ez;
} Decal;

/* Floats per decal corner in light_corners(). */
#define LIGHT_CORNER 5

/*
 * Cuts the decals for every light of the scene, and works out each
 * sprite's light. Returns the decal count, or -1 when the heap ran
 * out (the place is then unlit). A second call replaces the first.
 */
int light_build(const Scene *scene);
/*
 * 1 (default): a light lays no decal on a face it cannot see, past a
 * model in the way (a floor, a wall). 0 lights through them, as before.
 * Read at the next light_build; the console's switch cuts them again.
 */
void light_set_shadow(int on);
int light_shadow(void);
/* Lights of the built scene; 0 outdoors. */
int light_count(void);
/*
 * The built scene's lights a frame walks, in index order:
 *     for (i = light_first(&w); i >= 0; i = light_next(&w, i))
 * Every one of a place loaded whole; a stream's done slots' own
 * (Span.lfirst, lcount), not its empty slots, which light nothing.
 */
typedef struct LightWalk {
    int span;
    int end;
} LightWalk;
int light_first(LightWalk *w);
int light_next(LightWalk *w, int i);
/*
 * How bright light i burns at seconds, 0..LIGHT_FLICKER_FULL: full for a
 * steady light; a flame (Light.flicker) wavers between LIGHT_FLICKER_LOW and
 * full, on its own course, about LIGHT_FLICKER_RATE times a second.
 */
#define LIGHT_FLICKER_FULL 255
#define LIGHT_FLICKER_LOW 179
#define LIGHT_FLICKER_RATE 10.0f
int light_flicker(int i, float seconds);
/* World box around light i's decals. 0 when it lights nothing. */
int light_box(int i, float *cx, float *cy, float *cz, float *ex, float *ey, float *ez);
/* How far light i reaches: its radius times light_range(). */
float light_reach(int i);
const Light *light_at(int i);
/* Light i's decals. Returns how many. */
int light_decals(int i, const Decal **out);
const float *light_corners(void);
/* The corners light i's decals index: light_corners(), or in a stream the light's own. */
const float *light_corners_of(int i);
int light_decal_total(void);

/*
 * 1 when the light decals should be drawn: lights on, and the built
 * scene has lights; outdoors, also the lamps lit (light_set_lamps).
 * RENDERFALL is never lit.
 */
int light_active(void);
/* 1 when the built scene is outdoors: its lights are street lamps. */
int light_outdoor(void);
/*
 * Outdoors, how lit the lamps are, 0..255, set each frame from the
 * hour (docs/daylight.md). 0 by day: no decals. Indoors it is not read.
 */
void light_set_lamps(int level);
int light_lamps(void);

/*
 * The colour sprite s is drawn with, as 0xRRGGBB: the ambient raised
 * by the lights around it, or white for a flat that gives light. White
 * when the scene is not lit.
 */
df_u32 light_sprite_rgb(int s);
/*
 * Indoors, the colour model m is drawn with when a mover moves it: the
 * ambient raised by the lights round where it stood, as a sprite's is,
 * since it has no decals (they are cut where it stood and would stay).
 * base for any other model, outdoors, or when the scene is not lit.
 */
df_u32 light_model_rgb(int m, df_u32 base);
/* The ambient as 0xRRGGBB. White when the scene is not lit, or outdoors. */
df_u32 light_ambient_rgb(void);
/*
 * Outdoors: sprite s in daylight colour base, raised by the lamps
 * around it as far as they are lit. White for a flat that gives light.
 * base when no lamp is lit.
 */
df_u32 light_sprite_over(int s, df_u32 base);
/*
 * Light i's colour at its strength, 0xRRGGBB (Light.rgb, or a torch's
 * when it gives none): the tint of its decal pass indoors, times its
 * flicker. The plain falloff pictures are white, so this is the whole of
 * a pool's colour. White for no such light.
 */
df_u32 light_tint(int i);
/*
 * The colour a sprite standing at x, y, z would be drawn with now: as
 * light_sprite_rgb indoors, and outdoors as light_sprite_over with base
 * the daylight's sprite colour. Worked out on the call, not at load: one
 * walk over every light of the scene, a distance test each and a falloff
 * for those in reach, no shadow test (a light through a wall counts, as
 * for any sprite). For one point a frame, the camera's eye (gfx_eye_light),
 * never one per sprite.
 */
df_u32 light_point_rgb(float x, float y, float z);
df_u32 light_point_over(float x, float y, float z, df_u32 base);
/*
 * A colour eased toward target, state its three channels 0..255 kept by
 * the caller: secs / span of the way there, all of it at span or past it,
 * or when secs is below 0 (a snap: a new place). 0xRRGGBB of the state
 * after. LIGHT_EYE_EASE is the eye's span (gfx_eye_light).
 */
#define LIGHT_EYE_EASE 0.2f
df_u32 light_ease_rgb(float state[3], df_u32 target, float secs, float span);
/*
 * Outdoors a lamp's light is this many layers deep, wall * (1 + x)^2: a
 * layer at most doubles a pixel, and a night street starts dark. Two
 * take the ground under a lamp from moonlight to most of its colour.
 * Not two passes: the lamp's picture holds both layers, and a small core
 * decal the middle one pass cannot reach (light_texture_lamp). Three
 * looked a little brighter, and cost more than it showed.
 */
#define LAMP_PASSES 2
/*
 * And tinted this colour, times how lit the lamps are: an oil flame,
 * redder than the torch colour the falloff pictures carry, so a pool
 * reads warm against the blue night rather than white.
 */
#define LAMP_R 255
#define LAMP_G 200
#define LAMP_B 120

/*
 * A streamed scene (docs/streaming.md, Lights): its arrays are the
 * stream's slots end to end, and the lights are cut a slot at a time.
 * light_stream_begin after stream_open, on the heap the stream's
 * arrays are on; each light's decals are then in a heap of its slot's,
 * freed when the slot's chunk goes. The stream's changed and shift
 * pass on to light_stream_changed and light_stream_shift; the cutting
 * they ask for (the slot's lights, its sprites' light, the lights of
 * its neighbours that reach into it) is queued, and done under a
 * budget by light_stream_service, once a frame. light_build of the
 * same scene cuts every loaded light again (a switch changed); of
 * another, or light_stream_end, stops the stream's lighting.
 */
int light_stream_begin(const Scene *scene);
void light_stream_end(void);
int light_streaming(void);
void light_stream_changed(int slot, int loaded);
void light_stream_shift(float dx, float dz);
void light_stream_service(float budget_ms);
/* Lights and slots waiting to be cut or lit. */
int light_stream_pending(void);
/* The longest single light (or slot of sprites) cut since the last ask, in ms; then forgets it. */
float light_stream_worst(void);

/* LIGHT_TEX x LIGHT_TEX texels of RGB 565, row 0 first: falloff picture v, a dungeon's. */
void light_texture(int variant, df_u16 *out);
/*
 * A street lamp's two pictures of band v (docs/lighting.md, The lamps in
 * one pass): the pool, both its layers in one, LIGHT_TEX a side; and its
 * core, LIGHT_CORE_TEX a side over the middle alone, the square of
 * light_core(v) of the pool's half side. light_core is 0 for a band with
 * no core: nothing to upload, and no decal names it.
 */
void light_texture_lamp(int variant, df_u16 *out);
void light_texture_core(int variant, df_u16 *out);
float light_core(int variant);
/*
 * How far from its middle band v's picture has any colour, as a fraction
 * of its half side (lamp: the lamp's picture, else the dungeon's): a
 * decal is cut to the octagon round that, and a band whose picture is
 * all black, 0, lays none.
 */
float light_lit(int variant, int lamp);

/* Switches. Default on. Off draws every place full bright, as before. */
void light_set_on(int on);
int light_on(void);
/* Ambient brightness, 0..255. Default 112, a little under half. */
void light_set_ambient(int level);
int light_ambient(void);
/*
 * How many times its data radius a light reaches, 1..8. Default 3
 * (LIGHT_RANGE_DEFAULT), as Daggerfall Unity's range. The decals are cut
 * for one value; a change needs light_build again (gfx_set_light_range
 * does that).
 */
#define LIGHT_RANGE_DEFAULT 3
void light_set_range(int scale);
int light_range(void);
/*
 * The debug picture: a square at each light, a ring where it ends, for
 * lights within this many world units of the camera, 0..LIGHT_VIEW_MAX.
 * 0 (default) is off. Drawing every light up to an 8192 far clip filled
 * the glass with rings and could send the card a line it hangs on.
 */
#define LIGHT_VIEW_MAX 2048
/* 1 to LIGHT_VIEW_SMALL - 1 turns it on at LIGHT_VIEW_ON. */
#define LIGHT_VIEW_SMALL 64
#define LIGHT_VIEW_ON 512
void light_set_view(int units);
int light_view(void);

#endif
