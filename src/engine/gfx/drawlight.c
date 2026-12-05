/*
 * Two passes of translucent polygons over the walls: the light decals
 * (docs/lighting.md) and the water's surface (docs/water.md).
 */

#include "engine/gfx/draw_internal.h"

static void flat_corner(const Camera *cam, const Basis *basis,
                         float wx, float wy, float wz, float u, float v, Vtx *out)
{
    camera_view(cam, basis, wx, wy, wz, &out->x, &out->y, &out->z);
    out->u = u;
    out->v = v;
}

/*
 * The falloff pictures the light decals are drawn with, one handle per
 * height band. Uploaded by gfx_prepare before the level's pictures, so
 * the texture budget sees the room they leave; 0 ready when the place
 * has no lights.
 */
/*
 * [0..LIGHT_VARIANTS) the pools' pictures, a dungeon's or a street lamp's
 * (g_light_lamp); past them, for lamps only, each band's core (0 for a
 * band with none, which no decal names). Indexed by Decal.variant.
 */
static df_u32 g_light_tex[2 * LIGHT_VARIANTS];
static int g_light_ready;
/* 1 when the pictures on the card are the street lamps' (draw_light_upload). */
static int g_light_lamp;
int dr_lights_drawn;
int dr_decals_drawn;
/*
 * A decal is drawn this much nearer the eye than its face, as a factor
 * on its view position: the same pixels, and a depth the test passes
 * on its own face. The W-buffer resolves distance / 4096, so 1/500 is
 * eight steps; the Z-buffer fallback holds it to about 500 units.
 */
#define DECAL_PULL 0.998f

int draw_light_upload(int want, int outdoor)
{
    static df_u16 pixels[LIGHT_TEX * LIGHT_TEX];
    int v;

    g_light_ready = 0;
    g_light_lamp = outdoor ? 1 : 0;
    if (!want) {
        return 1;
    }
    for (v = 0; v < LIGHT_VARIANTS; v++) {
        int ok;

        g_light_tex[LIGHT_VARIANTS + v] = 0;
        if (outdoor) {
            light_texture_lamp(v, pixels);
        } else {
            light_texture(v, pixels);
        }
        ok = glide_upload_565(pixels, LIGHT_TEX, &g_light_tex[v]);
        if (ok && outdoor && light_core(v) > 0.0f) {
            light_texture_core(v, pixels);
            ok = glide_upload_565(pixels, LIGHT_CORE_TEX, &g_light_tex[LIGHT_VARIANTS + v]);
        }
        if (!ok) {
            log_text(LOG_WARN, "lights: no room for the falloff pictures, the place is unlit");
            return 0;
        }
    }
    g_light_ready = 1;
    return 1;
}

void draw_light_stats(int *lights, int *decals)
{
    if (lights) {
        *lights = dr_lights_drawn;
    }
    if (decals) {
        *decals = dr_decals_drawn;
    }
}

/*
 * The light decals of every light the cull lets through: after the
 * models, before the sprites, which take their light as one colour.
 * Each decal is tested on its own: the face side it lights, then its
 * box against the frustum and this frame's cells. In the castle at far
 * 1400 that leaves 10 to 80 a frame of the 100 to 700 a visible light
 * can carry.
 */
/*
 * Outdoors a lamp's decals fade out between these distances from the
 * camera and are not drawn past the second: a pool there is a sliver
 * in the fog, and at far 8192 in Daggerfall 9 of 16 lamps on the glass
 * were past 2500, half the lamp pass's polygons. The fade is the tint,
 * one register a lamp, so a lamp never pops.
 */
#define LAMP_FADE_NEAR 2048.0f
#define LAMP_FADE_FAR 3072.0f

void draw_lights(const Camera *cam, const Basis *basis)
{
    /* World to view, pulled DECAL_PULL toward the eye: the camera's rows, scaled. */
    float pull[9];
    LightWalk walk;
    df_u32 lamp;
    int outdoor;
    int i;
    int r;

    if (!light_active() || !g_light_ready) {
        return;
    }
    outdoor = light_outdoor();
    /* Outdoors the lamps fade in by the hour, flame-coloured. */
    lamp = (df_u32)light_lamps();
    /* The view's rows, its roll in them (camera_rows): the right row has a y part once it rolls. */
    camera_rows(basis, pull);
    for (r = 0; r < 9; r++) {
        pull[r] *= DECAL_PULL;
    }
    glide_decal(1);
    /* A stream's lights by its done slots only, not its thousands of empty ones (light_first). */
    for (i = light_first(&walk); i >= 0; i = light_next(&walk, i)) {
        const Decal *d;
        const float *corners;
        float cx, cy, cz, ex, ey, ez;
        int n;
        int k;
        int ask;
        df_u32 flame;

        /* A light with no decals: a place's light whose pools are not cut yet, or cut away. */
        if (!light_box(i, &cx, &cy, &cz, &ex, &ey, &ez)) {
            continue;
        }
        /*
         * Out of view or behind a wall: before its flame and its colour are
         * worked out. Its box holds every decal's (light_box, the decals'
         * corners), so a decal is asked only about the planes this box
         * crosses: none for a light wholly in view, whose decals then go
         * to the cells alone.
         */
        ask = scene_box_ask(SCENE_PLANES_ALL, cx, cy, cz, ex, ey, ez);
        if (ask < 0) {
            continue;
        }
        /* A flame wavers: its pool dims and brightens on its own (docs/lighting.md). */
        flame = (df_u32)light_flicker(i, dr_anim_time);
        if (outdoor) {
            const Light *li;
            float dx, dy, dz, d2;
            df_u32 l;

            li = light_at(i);
            dx = li->x - cam->x;
            dy = li->y - cam->y;
            dz = li->z - cam->z;
            d2 = dx * dx + dy * dy + dz * dz;
            if (d2 >= LAMP_FADE_FAR * LAMP_FADE_FAR) {
                continue;
            }
            l = lamp;
            if (d2 > LAMP_FADE_NEAR * LAMP_FADE_NEAR) {
                float dist;

                dist = d2;
                __asm__ __volatile__("fsqrt" : "=t"(dist) : "0"(dist));
                l = (df_u32)df_iround((float)lamp * (LAMP_FADE_FAR - dist)
                                      * (1.0f / (LAMP_FADE_FAR - LAMP_FADE_NEAR)));
            }
            l = l * flame / 255u;
            if (l == 0) {
                continue;
            }
            glide_tint(((l * LAMP_R / 255u) << 16) | ((l * LAMP_G / 255u) << 8)
                       | (l * LAMP_B / 255u));
        } else {
            df_u32 c;

            /* Its own colour (a torch's, a blue lamp's) times its flicker: the plain pictures are white. */
            c = light_tint(i);
            glide_tint(((((c >> 16) & 255u) * flame / 255u) << 16) | ((((c >> 8) & 255u) * flame / 255u) << 8)
                       | ((c & 255u) * flame / 255u));
        }
        dr_lights_drawn++;
        n = light_decals(i, &d);
        corners = light_corners_of(i);
        for (k = 0; k < n; k++) {
            const Decal *dc;
            Vtx v[FACE_MAX];
            int q;

            dc = &d[k];
            /*
             * The eye in front of its plane: above 0 is 0 less it below 0,
             * by the sign (0 - x makes a -0 +0), no fcom and fnstsw. A
             * lamp's core has a picture only when the lamps' pictures are
             * the ones up. Both before the box, which costs the most.
             */
            if (!df_negative(0.0f - (dc->nx * cam->x + dc->ny * cam->y + dc->nz * cam->z + dc->d))
                || dc->n > FACE_MAX
                || (dc->variant >= LIGHT_VARIANTS && !g_light_lamp)
                || scene_box_ask(ask, dc->cx, dc->cy, dc->cz, dc->ex, dc->ey, dc->ez) < 0) {
                continue;
            }
            for (q = 0; q < dc->n; q++) {
                const float *c;
                float x, y, z;

                /* The camera off first, so a far town's corner loses no bits; then one matrix. */
                c = &corners[(dc->first + q) * LIGHT_CORNER];
                x = c[0] - cam->x;
                y = c[1] - cam->y;
                z = c[2] - cam->z;
                v[q].x = pull[0] * x + pull[1] * y + pull[2] * z;
                v[q].y = pull[3] * x + pull[4] * y + pull[5] * z;
                v[q].z = pull[6] * x + pull[7] * y + pull[8] * z;
                v[q].u = c[3];
                v[q].v = c[4];
            }
            glide_bind(g_light_tex[dc->variant]);
            dr_emit_poly(v, dc->n, 1.0f, 1.0f, 255.0f, 255.0f, 255.0f);
            dr_decals_drawn++;
        }
    }
    glide_decal(0);
}

/*
 * Water (docs/water.md). 1 (default): its surface drawn, and the eye
 * under it sees through the water's colour, the fog closed in. 0: not
 * drawn, as if dry; the game still knows it is there.
 */
int dr_water = 1;

void draw_set_water(int on)
{
    dr_water = on ? 1 : 0;
}

int draw_water(void)
{
    return dr_water;
}

/* The surface's opacity, and the fog under it: clear to UNDER_NEAR, solid at UNDER_FAR (16 m). */
#define WATER_ALPHA 150
/*
 * Water that moves (docs/water.md): one repeat of the ripple picture every WATER_TILE world units, more where a rectangle is so large it
 * would pass WATER_REPEATS_MOST repeats from its centre (the Voodoo's texture coordinates reach about eight either way); it drifts
 * WATER_DRIFT_U and WATER_DRIFT_V repeats a second of real time, the offset wrapped to one repeat.
 */
#define WATER_TILE 512.0f
#define WATER_REPEATS_MOST 6.0f
#define WATER_DRIFT_U 0.030f
#define WATER_DRIFT_V 0.019f
static df_u32 g_water_tex;
static int g_water_drift = 1;

void draw_set_water_drift(int on) { g_water_drift = on ? 1 : 0; }
int draw_water_drift(void) { return g_water_drift; }

void dr_water_forget(void)
{
    g_water_tex = 0;
}

int draw_water_upload(void)
{
    static df_u16 pixels[DRAW_WATER_TEX * DRAW_WATER_TEX];

    g_water_tex = 0;
    draw_water_picture(pixels);
    return glide_upload_565(pixels, DRAW_WATER_TEX, &g_water_tex);
}

/* Wrapped to one repeat: the drift's offset never grows. */
static float wrap01(float t)
{
    return t - (float)df_ifloor(t);
}

/*
 * Each water rectangle in view as one flat polygon at its level, from
 * above or below, after everything solid and every sprite: under it they
 * show through its colour, over it they draw in front.
 */
void draw_water_pass(const Camera *cam, const Basis *basis, const Scene *scene)
{
    SceneWalk walk;
    int i;

    if (!dr_water || !scene->water || scene->nwater < 1) {
        return;
    }
    /* A stream's water by its done slots only (scene_water_first). */
    for (i = scene_water_first(scene, &walk); i >= 0; i = scene_water_next(scene, &walk, i)) {
        const Water *w;
        Vtx v[4];
        float cx, cz, ex, ez, dx, dz;

        w = &scene->water[i];
        /* An empty one (a stream's empty slot) is inverted. */
        if (w->x1 <= w->x0 || w->z1 <= w->z0) {
            continue;
        }
        cx = (w->x0 + w->x1) * 0.5f;
        cz = (w->z0 + w->z1) * 0.5f;
        ex = (w->x1 - w->x0) * 0.5f;
        ez = (w->z1 - w->z0) * 0.5f;
        /* Its nearest point within the visible far, and its box in the frustum. */
        dx = df_absf(cam->x - cx) - ex;
        dz = df_absf(cam->z - cz) - ez;
        dx = dx > 0.0f ? dx : 0.0f;
        dz = dz > 0.0f ? dz : 0.0f;
        if (dx * dx + dz * dz > dr_limit * dr_limit || !scene_box_visible(cx, w->y, cz, ex, 1.0f, ez)) {
            continue;
        }
        if (g_water_drift && g_water_tex) {
            /* Repeats from the rectangle's centre, so the coordinates stay small, plus the drift. */
            float tile = WATER_TILE, du, dv, ux, vz;

            if (ex > tile * WATER_REPEATS_MOST) { tile = ex / WATER_REPEATS_MOST; }
            if (ez > tile * WATER_REPEATS_MOST) { tile = ez / WATER_REPEATS_MOST; }
            du = wrap01(dr_anim_time * WATER_DRIFT_U);
            dv = wrap01(dr_anim_time * WATER_DRIFT_V);
            ux = ex / tile; vz = ez / tile;
            flat_corner(cam, basis, w->x0, w->y, w->z0, du - ux, dv - vz, &v[0]);
            flat_corner(cam, basis, w->x1, w->y, w->z0, du + ux, dv - vz, &v[1]);
            flat_corner(cam, basis, w->x1, w->y, w->z1, du + ux, dv + vz, &v[2]);
            flat_corner(cam, basis, w->x0, w->y, w->z1, du - ux, dv + vz, &v[3]);
            glide_water_tex(g_water_tex, w->color, WATER_ALPHA);
        } else {
            flat_corner(cam, basis, w->x0, w->y, w->z0, 0.0f, 0.0f, &v[0]);
            flat_corner(cam, basis, w->x1, w->y, w->z0, 0.0f, 0.0f, &v[1]);
            flat_corner(cam, basis, w->x1, w->y, w->z1, 0.0f, 0.0f, &v[2]);
            flat_corner(cam, basis, w->x0, w->y, w->z1, 0.0f, 0.0f, &v[3]);
            glide_water(1, w->color, WATER_ALPHA);
        }
        dr_emit_poly(v, 4, 1.0f, 1.0f, 255.0f, 255.0f, 255.0f);
    }
    glide_water(0, 0, 0);
}
