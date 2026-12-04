/*
 * The lights of a place (docs/lighting.md): the switches, a light's
 * flicker, reach and box, the decals' lists, a light's colour, the build
 * that cuts every light's decals (lightcut.c) and lights the sprites and
 * movers, and the colour a sprite, a model or a point takes from the
 * lights near it. The falloff pictures are lightpic.c's, a streamed
 * world's lights lightstream.c's.
 */

#include "engine/scene/light_internal.h"

static int g_on = 1;
static int g_ambient = 112;
int lt_range = LIGHT_RANGE_DEFAULT;
static int g_view;
/* Outdoors, how lit the lamps are: 0..255, from the hour. */
static int g_lamps = 255;

const Scene *lt_scene;
int lt_nlights;
/* Where each light's decals start in lt_decal, while they are being cut and after. */
int *lt_first;
/*
 * Each light's decals that can be drawn now, and nothing else: the draw
 * pass walks this many, so it is written only once they are all stored
 * (light_all, cut_finish). A cut in progress counts by lt_ndecal instead,
 * and may span frames in a stream.
 */
int *lt_count;
/* Each light's box round its decals, six floats. Read only while its lt_count is above 0. */
float *lt_box;
Decal *lt_decal;
int lt_ndecal;
int lt_decal_cap;
float *lt_corner;
int lt_ncorner;
int lt_corner_cap;
/* Per sprite: the lights' sum on it, per channel, 0..255 meaning 0..1. */
df_u8 *lt_sprite_light;
int lt_nsprites;
int lt_sprite_cap;
int lt_light_cap;
/*
 * Per model, 1 + the mover that moves it, 0 for none: a moving model
 * gets no decals, which are cut where it stood, but one colour, from
 * the lights round its box (g_mover_light, three bytes a mover).
 */
df_u16 *lt_moves;
int lt_moves_cap;
static df_u8 *g_mover_light;
int lt_mover_cap;
int lt_nmodels;
int lt_nmovers;
/*
 * The models within reach of the light being cut, which are all that
 * can stand between it and a face it reaches (seen).
 */
int *lt_near;
int lt_nnear;
int lt_near_cap;
int lt_shadow = 1;
/*
 * The heap epoch the buffers above were allocated in. They are reused
 * by a rebuild of the same place (lightrange) only: a new place in
 * LEVELFALL or RENDERFALL is a new temp heap, and the old one, buffers
 * and all, is gone (mem_epoch).
 */
df_u32 lt_epoch;
/* Copied, so a question between places never reads the last one's Scene. */
int lt_outdoor;

void light_set_shadow(int on)
{
    lt_shadow = on ? 1 : 0;
}

int light_shadow(void)
{
    return lt_shadow;
}

void light_set_on(int on)
{
    g_on = on ? 1 : 0;
}

int light_on(void)
{
    return g_on;
}

void light_set_ambient(int level)
{
    if (level < 0) {
        level = 0;
    }
    if (level > 255) {
        level = 255;
    }
    g_ambient = level;
}

int light_ambient(void)
{
    return g_ambient;
}

void light_set_range(int scale)
{
    if (scale < 1) {
        scale = 1;
    }
    if (scale > 8) {
        scale = 8;
    }
    lt_range = scale;
}

int light_range(void)
{
    return lt_range;
}

void light_set_view(int units)
{
    /* A range too small to hold anything is "on": `lightview 1`. */
    if (units > 0 && units < LIGHT_VIEW_SMALL) {
        units = LIGHT_VIEW_ON;
    }
    if (units < 0) {
        units = 0;
    }
    if (units > LIGHT_VIEW_MAX) {
        units = LIGHT_VIEW_MAX;
    }
    g_view = units;
}

int light_view(void)
{
    return g_view;
}

int light_count(void)
{
    return lt_nlights;
}

/* An integer hash to 0..255: Thomas Wang's, cheap and well mixed. */
/*
 * Thomas Wang's 32-bit integer hash: its constant and odd multiplier, the
 * shifts its own. The low byte is the flame's level.
 */
#define FLICKER_WANG_XOR 61u
#define FLICKER_WANG_MUL 0x27d4eb2du
/*
 * Each light's index is spread by Knuth's 16-bit multiplier (2^16 over the
 * golden ratio) before it joins the tick, so neighbours flicker apart. The
 * tick itself is spread by DF_HASH_MIX.
 */
#define FLICKER_INDEX_MIX 40503u

static int flicker_noise(df_u32 n)
{
    n = (n ^ FLICKER_WANG_XOR) ^ (n >> 16);
    n += n << 3;
    n ^= n >> 4;
    n *= FLICKER_WANG_MUL;
    n ^= n >> 15;
    return (int)(n & (df_u32)LIGHT_FLICKER_FULL);
}

/*
 * Value noise: a random level at each tick of LIGHT_FLICKER_RATE, and a
 * smooth step between ticks, so a flame dims and brightens rather than
 * jumping. Each light hashes its own index into the ticks. Once a frame
 * for each lit flame: two hashes and a blend, no float-to-int cast.
 */
int light_flicker(int i, float seconds)
{
    const Light *li;
    float t;
    float f;
    int tick;
    int a;
    int b;
    int level;

    li = light_at(i);
    if (!li || !li->flicker) {
        return LIGHT_FLICKER_FULL;
    }
    t = seconds * LIGHT_FLICKER_RATE;
    tick = df_ifloor(t);
    f = t - (float)tick;
    f = f * f * (3.0f - 2.0f * f);
    a = flicker_noise((df_u32)tick * DF_HASH_MIX + (df_u32)i * FLICKER_INDEX_MIX);
    b = flicker_noise((df_u32)(tick + 1) * DF_HASH_MIX + (df_u32)i * FLICKER_INDEX_MIX);
    level = df_iround((float)a + (float)(b - a) * f);
    return LIGHT_FLICKER_LOW + level * (LIGHT_FLICKER_FULL - LIGHT_FLICKER_LOW) / LIGHT_FLICKER_FULL;
}

int light_active(void)
{
    return g_on && lt_nlights > 0 && (!lt_outdoor || g_lamps > 0);
}

int light_outdoor(void)
{
    return lt_outdoor;
}

void light_set_lamps(int level)
{
    if (level < 0) {
        level = 0;
    }
    if (level > 255) {
        level = 255;
    }
    g_lamps = level;
}

int light_lamps(void)
{
    return g_lamps;
}

const Light *light_at(int i)
{
    if (!lt_scene || i < 0 || i >= lt_nlights) {
        return 0;
    }
    return &lt_scene->lights[i];
}

float light_reach(int i)
{
    const Light *li;

    li = light_at(i);
    return li ? li->radius * (float)lt_range : 0.0f;
}

int light_box(int i, float *cx, float *cy, float *cz, float *ex, float *ey, float *ez)
{
    const float *b;

    if (i < 0 || i >= lt_nlights || !lt_count || lt_count[i] < 1) {
        return 0;
    }
    b = &lt_box[i * 6];
    *cx = (b[0] + b[3]) * 0.5f;
    *cy = (b[1] + b[4]) * 0.5f;
    *cz = (b[2] + b[5]) * 0.5f;
    *ex = (b[3] - b[0]) * 0.5f;
    *ey = (b[4] - b[1]) * 0.5f;
    *ez = (b[5] - b[2]) * 0.5f;
    return 1;
}

int light_decals(int i, const Decal **out)
{
    if (i < 0 || i >= lt_nlights || !lt_count) {
        *out = 0;
        return 0;
    }
    *out = lt_stream ? lt_ldecal[i] : &lt_decal[lt_first[i]];
    return lt_count[i];
}

const float *light_corners(void)
{
    return lt_stream ? 0 : lt_corner;
}

const float *light_corners_of(int i)
{
    if (!lt_stream) {
        return lt_corner;
    }
    return i >= 0 && i < lt_nlights ? lt_lcorner[i] : 0;
}

int lt_stream_decals;

int light_decal_total(void)
{
    return lt_stream ? lt_stream_decals : lt_ndecal;
}

/* A light's colour at its strength, each channel 0..1: its own, or a torch's (Light.rgb 0). */
static void light_colour(const Light *li, float *r, float *g, float *b)
{
    if (!li->rgb) {
        *r = LIGHT_R;
        *g = LIGHT_G;
        *b = LIGHT_B;
        return;
    }
    *r = (float)((li->rgb >> 16) & 255u) * (1.0f / 255.0f);
    *g = (float)((li->rgb >> 8) & 255u) * (1.0f / 255.0f);
    *b = (float)(li->rgb & 255u) * (1.0f / 255.0f);
}

/* light_colour for lightstream.c; the sprites here call the static one. */
void lt_light_colour(const Light *li, float *r, float *g, float *b)
{
    light_colour(li, r, g, b);
}

df_u32 light_tint(int i)
{
    float r, g, b;

    if (!lt_scene || i < 0 || i >= lt_nlights) {
        return 0xffffffu;
    }
    light_colour(&lt_scene->lights[i], &r, &g, &b);
    return ((df_u32)df_iround(r * 255.0f) << 16) | ((df_u32)df_iround(g * 255.0f) << 8) | (df_u32)df_iround(b * 255.0f);
}

/*
 * The walk over a scene's lights, in index order: every one of a place
 * loaded whole; of a stream (Scene.sprite_spans), each done slot's own
 * (Span.lfirst, lcount), not the whole array's empty slots. An empty
 * slot's lights have radius 0 and reach nothing, so the walk finds what
 * the whole array did, in the same order. The walker keeps the span the
 * walk is in (LightWalk), so walks may nest.
 */
static int walk_from(const Scene *scene, LightWalk *w, int span)
{
    for (; span < scene->nspans; span++) {
        const Span *sp;

        sp = &scene->spans[span];
        if (sp->lcount > 0) {
            w->span = span;
            w->end = sp->lfirst + sp->lcount;
            return sp->lfirst;
        }
    }
    return -1;
}

static int scene_light_first(const Scene *scene, LightWalk *w)
{
    w->span = 0;
    w->end = 0;
    if (!scene || scene->nlights < 1) {
        return -1;
    }
    if (scene->sprite_spans && scene->spans) {
        return walk_from(scene, w, 0);
    }
    w->end = scene->nlights;
    return 0;
}

static int scene_light_next(const Scene *scene, LightWalk *w, int i)
{
    if (i + 1 < w->end) {
        return i + 1;
    }
    if (scene->sprite_spans && scene->spans) {
        return walk_from(scene, w, w->span + 1);
    }
    return -1;
}

int light_first(LightWalk *w)
{
    return scene_light_first(lt_scene, w);
}

int light_next(LightWalk *w, int i)
{
    return lt_scene ? scene_light_next(lt_scene, w, i) : -1;
}

/* The lights' sum at a point, per channel, 0..255 meaning 0..1. */
static void light_point(const Scene *scene, float x, float y, float z, df_u8 *out)
{
    LightWalk w;
    float r;
    float g;
    float b;
    int i;

    r = 0.0f;
    g = 0.0f;
    b = 0.0f;
    for (i = scene_light_first(scene, &w); i >= 0; i = scene_light_next(scene, &w, i)) {
        const Light *li;
        float reach, dx, dy, dz, d2, l;

        li = &scene->lights[i];
        reach = li->radius * (float)lt_range;
        dx = x - li->x;
        dy = y - li->y;
        dz = z - li->z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= reach * reach) {
            continue;
        }
        l = falloff(root(d2) / reach, 1.0f);
        {
            float cr, cg, cb;

            light_colour(li, &cr, &cg, &cb);
            r += l * cr;
            g += l * cg;
            b += l * cb;
        }
    }
    out[0] = byte01(r);
    out[1] = byte01(g);
    out[2] = byte01(b);
}

/* Every sprite's light, from every light that reaches it. */
static void light_sprites(const Scene *scene)
{
    int s;

    for (s = 0; s < scene->nsprites; s++) {
        const Flat *fl;

        fl = &scene->sprites[s];
        light_point(scene, fl->x, fl->y, fl->z, &lt_sprite_light[s * 3]);
    }
}

/*
 * Which models move, and each mover's light at its model's box as the
 * place built it. Before the decals, which skip the moving ones.
 */
static int light_movers(const Scene *scene)
{
    int i;

    lt_nmodels = 0;
    lt_nmovers = 0;
    if (!scene->movers || scene->nmovers < 1) {
        return 1;
    }
    if (scene->nmodels > lt_moves_cap) {
        lt_moves = (df_u16 *)mem_alloc((df_u32)scene->nmodels * (df_u32)sizeof(df_u16));
        lt_moves_cap = lt_moves ? scene->nmodels : 0;
    }
    if (scene->nmovers > lt_mover_cap) {
        g_mover_light = (df_u8 *)mem_alloc((df_u32)scene->nmovers * 3u);
        lt_mover_cap = g_mover_light ? scene->nmovers : 0;
    }
    if (!lt_moves || !g_mover_light || lt_moves_cap < scene->nmodels
        || lt_mover_cap < scene->nmovers) {
        return 0;
    }
    for (i = 0; i < scene->nmodels; i++) {
        lt_moves[i] = 0;
    }
    for (i = 0; i < scene->nmovers && i < 65535; i++) {
        const Mover *mv;
        Bound b;
        int m;

        mv = &scene->movers[i];
        m = mv->model;
        g_mover_light[i * 3] = 0;
        g_mover_light[i * 3 + 1] = 0;
        g_mover_light[i * 3 + 2] = 0;
        if (m < 0 || m >= scene->nmodels) {
            continue;
        }
        lt_moves[m] = (df_u16)(i + 1);
        if (instance_world_box(&scene->models[m], &b)) {
            light_point(scene, b.cx, b.cy, b.cz, &g_mover_light[i * 3]);
        }
    }
    lt_nmodels = scene->nmodels;
    lt_nmovers = scene->nmovers;
    return 1;
}

int light_build(const Scene *scene)
{
    int nd;
    int nc;

    if (lt_stream) {
        /* A switch changed (lightrange, lightshadow): every loaded light again, a few a frame. */
        if (scene == lt_scene) {
            lt_stream_rebuild();
            return lt_stream_decals;
        }
        light_stream_end();
    }
    lt_scene = scene;
    lt_outdoor = scene ? scene->outdoor : 0;
    lt_nlights = 0;
    lt_ndecal = 0;
    lt_ncorner = 0;
    lt_nsprites = 0;
    if (lt_epoch != mem_epoch()) {
        /* Allocated on a heap that may be gone: never reuse them. */
        lt_decal_cap = 0;
        lt_corner_cap = 0;
        lt_light_cap = 0;
        lt_sprite_cap = 0;
        lt_moves_cap = 0;
        lt_mover_cap = 0;
        lt_moves = 0;
        g_mover_light = 0;
        lt_near = 0;
        lt_near_cap = 0;
        lt_epoch = mem_epoch();
    }
    lt_nmodels = 0;
    lt_nmovers = 0;
    if (!scene || scene->nlights < 1 || !scene->lights) {
        return 0;
    }
    if (!light_movers(scene)) {
        log_text(LOG_ERROR, "lights: out of memory, the place is unlit");
        return -1;
    }
    if (scene->nmodels > lt_near_cap) {
        lt_near = (int *)mem_alloc((df_u32)scene->nmodels * (df_u32)sizeof(int));
        lt_near_cap = lt_near ? scene->nmodels : 0;
        if (!lt_near) {
            log_text(LOG_ERROR, "lights: out of memory, the place is unlit");
            return -1;
        }
    }
    /*
     * Count, then allocate what this place needs; a rebuild that fits
     * reuses it. The count skips the shadow rays (cut_face): an upper
     * bound, the castle's 7710 for its 5238.
     */
    light_all(scene, 0);
    nd = lt_ndecal;
    nc = lt_ncorner;
    if (nd > lt_decal_cap || scene->nlights > lt_light_cap || nc > lt_corner_cap) {
        lt_decal = (Decal *)mem_alloc((df_u32)(nd > 0 ? nd : 1) * (df_u32)sizeof(Decal));
        lt_corner = (float *)mem_alloc((df_u32)(nc > 0 ? nc : 1) * LIGHT_CORNER * (df_u32)sizeof(float));
        lt_first = (int *)mem_alloc((df_u32)scene->nlights * (df_u32)sizeof(int));
        lt_count = (int *)mem_alloc((df_u32)scene->nlights * (df_u32)sizeof(int));
        lt_box = (float *)mem_alloc((df_u32)scene->nlights * 6u * (df_u32)sizeof(float));
        if (!lt_decal || !lt_corner || !lt_first || !lt_count || !lt_box) {
            lt_decal_cap = 0;
            lt_corner_cap = 0;
            lt_light_cap = 0;
            log_text(LOG_ERROR, "lights: out of memory, the place is unlit");
            return -1;
        }
        lt_decal_cap = nd;
        lt_corner_cap = nc;
        lt_light_cap = scene->nlights;
    }
    if (scene->nsprites > lt_sprite_cap) {
        lt_sprite_light = (df_u8 *)mem_alloc((df_u32)scene->nsprites * 3u);
        if (!lt_sprite_light) {
            lt_sprite_cap = 0;
            log_text(LOG_ERROR, "lights: out of memory, the place is unlit");
            return -1;
        }
        lt_sprite_cap = scene->nsprites;
    }
    lt_nlights = scene->nlights;
    lt_nsprites = scene->nsprites;
    light_all(scene, 1);
    light_sprites(scene);
    log_print(LOG_INFO, "lights: %d, %d decals of %d corners, %u KB",
              lt_nlights, lt_ndecal, lt_ncorner,
              (unsigned int)(((df_u32)lt_ndecal * sizeof(Decal)
                              + (df_u32)lt_ncorner * LIGHT_CORNER * sizeof(float)) / 1024u));
    return lt_ndecal;
}

static df_u32 rgb(int r, int g, int b)
{
    r = r > 255 ? 255 : r;
    g = g > 255 ? 255 : g;
    b = b > 255 ? 255 : b;
    return ((df_u32)r << 16) | ((df_u32)g << 8) | (df_u32)b;
}

df_u32 light_ambient_rgb(void)
{
    if (!light_active() || lt_outdoor) {
        return 0xffffffu;
    }
    return rgb(g_ambient, g_ambient, g_ambient);
}

/* Indoors: the same sum the decals give a wall, ambient times (1 + light), from a point's light l. */
static df_u32 raised(const df_u8 *l)
{
    return rgb(g_ambient * (255 + l[0]) / 255,
               g_ambient * (255 + l[1]) / 255,
               g_ambient * (255 + l[2]) / 255);
}

/*
 * Outdoors: base times (1 + passes * lamp colour * light), what
 * LAMP_PASSES decals give a wall, near enough, from a point's light l.
 * Each product stays under 2^31.
 */
static df_u32 raised_over(const df_u8 *l, df_u32 base)
{
    int r;
    int g;
    int b;

    r = (int)((base >> 16) & 255u);
    g = (int)((base >> 8) & 255u);
    b = (int)(base & 255u);
    return rgb(r + r * (l[0] * g_lamps / 255) * LAMP_PASSES * LAMP_R / (255 * 255),
               g + g * (l[1] * g_lamps / 255) * LAMP_PASSES * LAMP_G / (255 * 255),
               b + b * (l[2] * g_lamps / 255) * LAMP_PASSES * LAMP_B / (255 * 255));
}

df_u32 light_sprite_rgb(int s)
{
    if (!light_active() || s < 0 || s >= lt_nsprites) {
        return 0xffffffu;
    }
    if (lt_scene->sprites[s].glow) {
        return 0xffffffu;
    }
    return raised(&lt_sprite_light[s * 3]);
}

df_u32 light_point_rgb(float x, float y, float z)
{
    df_u8 l[3];

    if (!light_active() || !lt_scene) {
        return 0xffffffu;
    }
    light_point(lt_scene, x, y, z, l);
    return raised(l);
}

df_u32 light_point_over(float x, float y, float z, df_u32 base)
{
    df_u8 l[3];

    if (!lt_scene || !light_active()) {
        return base;
    }
    light_point(lt_scene, x, y, z, l);
    return raised_over(l, base);
}

df_u32 light_ease_rgb(float state[3], df_u32 target, float secs, float span)
{
    float want[3];
    float part;
    int i;

    want[0] = (float)((target >> 16) & 255u);
    want[1] = (float)((target >> 8) & 255u);
    want[2] = (float)(target & 255u);
    part = secs < 0.0f || span <= 0.0f || secs >= span ? 1.0f : secs / span;
    for (i = 0; i < 3; i++) {
        state[i] += (want[i] - state[i]) * part;
    }
    return rgb(df_iround(state[0]), df_iround(state[1]), df_iround(state[2]));
}

df_u32 light_model_rgb(int m, df_u32 base)
{
    const df_u8 *l;
    int i;

    if (!light_active() || lt_outdoor || m < 0 || m >= lt_nmodels || !lt_moves[m]) {
        return base;
    }
    i = (int)lt_moves[m] - 1;
    if (i >= lt_nmovers) {
        return base;
    }
    l = &g_mover_light[i * 3];
    return raised(l);
}

df_u32 light_sprite_over(int s, df_u32 base)
{
    if (s < 0 || s >= lt_nsprites || !lt_scene) {
        return base;
    }
    if (lt_scene->sprites[s].glow) {
        return 0xffffffu;
    }
    if (!light_active()) {
        return base;
    }
    return raised_over(&lt_sprite_light[s * 3], base);
}
