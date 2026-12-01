/*
 * The sky and the weather (docs/daylight.md, docs/weather.md): the
 * dome's tiles and the bodies on it, rain and snow, lightning's flash,
 * and the light the weather takes from the scene.
 */

#include "engine/gfx/draw_internal.h"

/*
 * Rain and snow: WX_N drops in a box round the camera, each at a fixed
 * place in a lattice of boxes that fills the world, so walking through
 * them is parallax, not a pattern stuck to the glass. They fall in real
 * seconds, so a stopped clock still rains. The weather's rain or snow
 * (0..1) says how many are drawn.
 *
 * Rain is a streak, one line on the card; snow a flake, a little square
 * a few pixels across. Both are flat colour, half transparent, with the
 * depth test, so they pass behind walls, and with fog. A screen of
 * scrolling rain pictures is the usual trick, but on a Voodoo 1 every
 * layer of it is a full screen of blended fill, about 7 ms; 300 lines
 * are a few thousand pixels and one setup each.
 */
#define WX_N 320
#define RAIN_W 768.0f
#define RAIN_H 512.0f
#define RAIN_FALL 1100.0f
#define RAIN_WIND_X 90.0f
#define RAIN_WIND_Z 40.0f
/* A streak is where the drop was this long ago. */
#define RAIN_STREAK 0.025f
#define SNOW_W 640.0f
#define SNOW_H 400.0f
#define SNOW_FALL 70.0f
#define SNOW_SWAY 18.0f
#define SNOW_SIZE 1.6f

static float g_wx[WX_N];
static float g_wy[WX_N];
static float g_wz[WX_N];
static float g_wphase[WX_N];
static int g_wx_ready;
static float g_wtime;
static df_u32 g_wseed = 0x9e3779b9u;
/* Lightning: time to the next stroke, and what is left of this one. */
static float g_flash_wait = 6.0f;
static float g_flash_left;
/* 1 on the frame a stroke begins: its thunder follows (docs/sound.md). */
int dr_stroke;

static float wx_rand(void)
{
    g_wseed = g_wseed * 1664525u + 1013904223u;
    return (float)(g_wseed >> 16) * (1.0f / 65536.0f);
}

/* v moved by whole spans to within half a span of c. */
static float wrap_near(float v, float c, float span)
{
    return v - span * (float)df_ifloor((v - c) / span + 0.5f);
}

/* A segment cut to the six planes, from the inside end. 0 when none is left. */
static int clip_segment(Vtx *a, Vtx *b)
{
    int plane;

    for (plane = 0; plane < 6; plane++) {
        float da;
        float db;
        Vtx hit;

        da = plane_side(plane, a);
        db = plane_side(plane, b);
        if (da < 0.0f && db < 0.0f) {
            return 0;
        }
        if (da < 0.0f) {
            lerp_vtx(&hit, b, a, db / (db - da));
            *a = hit;
        } else if (db < 0.0f) {
            lerp_vtx(&hit, a, b, da / (da - db));
            *b = hit;
        }
    }
    return 1;
}

static int wx_vert(DrawVert *dv, const Vtx *v, float r, float g, float b)
{
    if (!camera_project(v->x, v->y, v->z, &dv->x, &dv->y, &dv->oow, &dv->ooz)) {
        return 0;
    }
    dv->sow = 0.0f;
    dv->tow = 0.0f;
    dv->r = r;
    dv->g = g;
    dv->b = b;
    return 1;
}

/* The lightning's light this frame, 0..1, and the next stroke scheduled. */
float dr_flash_tick(float storm, float secs)
{
    float f;

    f = 0.0f;
    dr_stroke = 0;
    if (g_flash_left > 0.0f) {
        /* A stroke flickers: bright, dim, bright, gone. */
        f = g_flash_left > 0.17f ? 1.0f : (g_flash_left > 0.10f ? 0.25f : 0.7f);
        g_flash_left -= secs;
    }
    if (storm < 0.3f) {
        return f;
    }
    g_flash_wait -= secs;
    if (g_flash_wait <= 0.0f) {
        g_flash_left = 0.25f;
        dr_stroke = 1;
        g_flash_wait = (4.0f + 14.0f * wx_rand()) / storm;
    }
    return f;
}

void draw_precip(const Camera *cam, const Basis *basis, const Weather *w,
                 float light, float secs)
{
    int n;
    int i;

    if (w->rain < 0.01f && w->snow < 0.01f) {
        return;
    }
    if (!g_wx_ready) {
        for (i = 0; i < WX_N; i++) {
            g_wx[i] = wx_rand();
            g_wy[i] = wx_rand();
            g_wz[i] = wx_rand();
            g_wphase[i] = wx_rand() * DF_TAU;
        }
        g_wx_ready = 1;
    }
    g_wtime += secs;
    /* Wrapped well before a float loses the fractions of a second. */
    if (g_wtime > 3600.0f) {
        g_wtime -= 3600.0f;
    }
    if (light > 1.0f) {
        light = 1.0f;
    }
    glide_flat(1);
    if (w->rain >= 0.01f) {
        float r, g, b;

        r = 150.0f * light + 30.0f;
        g = 160.0f * light + 30.0f;
        b = 180.0f * light + 35.0f;
        glide_opacity(130, 0);
        n = df_iround(w->rain * (float)WX_N);
        for (i = 0; i < n; i++) {
            Vtx a;
            Vtx e;
            DrawVert da;
            DrawVert de;
            float x, y, z;

            x = wrap_near(g_wx[i] * RAIN_W + RAIN_WIND_X * g_wtime, cam->x, RAIN_W);
            y = wrap_near(g_wy[i] * RAIN_H - RAIN_FALL * g_wtime, cam->y, RAIN_H);
            z = wrap_near(g_wz[i] * RAIN_W + RAIN_WIND_Z * g_wtime, cam->z, RAIN_W);
            camera_view(cam, basis, x, y, z, &a.x, &a.y, &a.z);
            camera_view(cam, basis, x - RAIN_WIND_X * RAIN_STREAK, y + RAIN_FALL * RAIN_STREAK,
                        z - RAIN_WIND_Z * RAIN_STREAK, &e.x, &e.y, &e.z);
            a.u = a.v = e.u = e.v = 0.0f;
            if (!clip_segment(&a, &e) || !wx_vert(&da, &a, r, g, b) || !wx_vert(&de, &e, r, g, b)) {
                continue;
            }
            glide_line(&da, &de);
        }
    }
    if (w->snow >= 0.01f) {
        float c;

        c = 200.0f * light + 50.0f;
        glide_opacity(210, 0);
        n = df_iround(w->snow * (float)WX_N);
        for (i = 0; i < n; i++) {
            DrawVert q[4];
            float x, y, z, vx, vy, vz, sx, sy, oow, ooz, half;
            int k;

            x = g_wx[i] * SNOW_W + SNOW_SWAY * df_sin(g_wtime * 1.3f + g_wphase[i]);
            y = g_wy[i] * SNOW_H - SNOW_FALL * g_wtime;
            z = g_wz[i] * SNOW_W + SNOW_SWAY * df_cos(g_wtime * 0.9f + g_wphase[i]);
            x = wrap_near(x, cam->x, SNOW_W);
            y = wrap_near(y, cam->y, SNOW_H);
            z = wrap_near(z, cam->z, SNOW_W);
            camera_view(cam, basis, x, y, z, &vx, &vy, &vz);
            if (vz < DF_NEAR * 2.0f || vz > dr_limit
                || !camera_project(vx, vy, vz, &sx, &sy, &oow, &ooz)) {
                continue;
            }
            /* Only a flake whose centre is on the glass: every corner stays near it. */
            if (sx < 0.0f || sx > (float)df_view_w() || sy < 0.0f || sy > (float)df_view_h()) {
                continue;
            }
            half = SNOW_SIZE * dr_focal / vz;
            half = half < 0.75f ? 0.75f : (half > 3.0f ? 3.0f : half);
            for (k = 0; k < 4; k++) {
                q[k].x = sx + ((k == 1 || k == 2) ? half : -half);
                q[k].y = sy + (k >= 2 ? -half : half);
                q[k].oow = oow;
                q[k].ooz = ooz;
                q[k].sow = 0.0f;
                q[k].tow = 0.0f;
                q[k].r = c;
                q[k].g = c;
                q[k].b = c + 8.0f;
            }
            glide_polygon(q, 4);
        }
    }
    glide_opacity(-1, 0);
    glide_flat(0);
}

/*
 * Full cloud takes this share of the key light, pulls the ambient this
 * share of the way to its own grey, and dims it by this share.
 */
#define CLOUD_KEY_DIM 0.6f
#define CLOUD_GREY 0.6f
#define CLOUD_AMBIENT_DIM 0.12f
/* A stroke at its brightest adds this much to the ambient, a little bluer. */
#define FLASH_LIFT_RG 0.7f
#define FLASH_LIFT_B 0.75f

/* Clouds dim the key light and flatten the ambient toward its own grey. See docs/weather.md. */
void dr_weather_light(Daylight *dl, const Weather *w)
{
    float c;
    float l;
    float dim;

    c = w->cloud;
    dl->kr *= 1.0f - CLOUD_KEY_DIM * c;
    dl->kg *= 1.0f - CLOUD_KEY_DIM * c;
    dl->kb *= 1.0f - CLOUD_KEY_DIM * c;
    l = (dl->ar + dl->ag + dl->ab) * (1.0f / 3.0f);
    dim = 1.0f - CLOUD_AMBIENT_DIM * c;
    dl->ar = (dl->ar + (l - dl->ar) * CLOUD_GREY * c) * dim;
    dl->ag = (dl->ag + (l - dl->ag) * CLOUD_GREY * c) * dim;
    dl->ab = (dl->ab + (l - dl->ab) * CLOUD_GREY * c) * dim;
}

/*
 * Lightning lifts the ambient for a stroke: after a game's tint
 * (daylight_tint_light), so the flash is white whatever the cast.
 */
void dr_flash_light(Daylight *dl, float flash)
{
    dl->ar += FLASH_LIFT_RG * flash;
    dl->ag += FLASH_LIFT_RG * flash;
    dl->ab += FLASH_LIFT_B * flash;
}

/*
 * The sky, first in the frame: SKY_SEGS flat panels round the camera,
 * each a column of the picture from just below the horizon to its top
 * row, and above them a fan to the zenith with the dome picture
 * (sky_cap) on it. Depth is neither read
 * nor written, so the panels sit only a few units out (SKY_RADIUS, or
 * less with a short far clip) and the world draws over them.
 *
 * A column's v runs straight with height on its panel, the cylinder
 * the original sky pictures are drawn for: a sky row is as tall as it
 * is wide, so 220 rows reach 220 / (1024 / 2 pi) = 1.35 radii up, about
 * 53 degrees. The panel runs past the bottom of the picture and the
 * clamp holds the horizon row below it. 64 polygons, most cut away by
 * the clip at once. Looking level, the
 * sky is about half a screen of fill a frame.
 */
#define SKY_SEGS 32
#define SKY_RADIUS 16.0f
/* The picture's top row: 220 rows of 1024 / 2 pi a radius. */
#define SKY_TOP ((float)SKY_H / SKY_ROWS_PER_RADIUS)
/* The dome's apex, straight above, this many radii up. */
#define SKY_APEX 4.0f
/*
 * Only a little below the horizon. The Voodoo pays a clock for every
 * pixel it draws, hidden or not, and below the horizon the ground
 * covers the sky; past the ground's end the clear is the horizon's
 * colour already. 45 degrees down cost half a screen of fill a frame.
 */
#define SKY_BOTTOM -0.1f
#define SKY_ROWS_PER_RADIUS ((float)SKY_W / DF_TAU)

static float g_sky_sin[SKY_SEGS + 1];
/* The level's sky_serial the card's sky was read for (draw_prepare). */
int dr_sky_serial;
static float g_sky_cos[SKY_SEGS + 1];
static int g_sky_trig;

static void sky_corner(const Camera *cam, const Basis *basis, float r, int seg, float up,
                       float u, Vtx *out)
{
    float v;

    camera_view(cam, basis, cam->x + r * g_sky_sin[seg], cam->y + up * r,
                cam->z + r * g_sky_cos[seg], &out->x, &out->y, &out->z);
    v = (float)SKY_H - up * SKY_ROWS_PER_RADIUS;
    out->u = u;
    out->v = v;
}

/*
 * The bodies a game put on the sky (sky_set_body, docs/daylight.md,
 * Bodies on the sky): a quad each, r out from the eye like the panels,
 * drawn after the dome under the sky's state (no depth, no fog, clamped),
 * as cutouts: a texel is kept past half its alpha, or with any alpha while
 * it fades. Each fades with the sky, its opacity times alpha (the sky's),
 * and is tinted by its own colour. The sky's opacity and white are put back.
 */
static void draw_sky_bodies(const Camera *cam, const Basis *basis, float r, int alpha)
{
    int any;
    int i;

    any = 0;
    for (i = 0; i < SKY_BODIES; i++) {
        float c[4][3];
        Vtx v[4];
        df_u32 tex;
        df_u32 tint;
        int w;
        int h;
        int a;
        int k;

        if (!sky_body(i, &tex, c, &w, &h, &tint, &a)) {
            continue;
        }
        a = a * alpha / 255;
        if (a < 1) {
            continue;
        }
        if (!any) {
            glide_sprite_alpha(1);
            any = 1;
        }
        glide_opacity(a < 255 ? a : -1, 1);
        glide_tint(tint);
        glide_bind(tex);
        for (k = 0; k < 4; k++) {
            camera_view(cam, basis, cam->x + c[k][0] * r, cam->y + c[k][1] * r, cam->z + c[k][2] * r,
                        &v[k].x, &v[k].y, &v[k].z);
        }
        v[0].u = 0.0f;
        v[0].v = 0.0f;
        v[1].u = (float)w;
        v[1].v = 0.0f;
        v[2].u = (float)w;
        v[2].v = (float)h;
        v[3].u = 0.0f;
        v[3].v = (float)h;
        dr_emit_poly(v, 4, 1.0f / (float)SKY_BODY_SIDE, 1.0f / (float)SKY_BODY_SIDE, 255.0f, 255.0f, 255.0f);
    }
    if (any) {
        glide_sprite_alpha(0);
        glide_opacity(alpha < 255 ? alpha : -1, 0);
        glide_tint(0xffffffu);
    }
}

void draw_sky(const Camera *cam, const Basis *basis, int alpha, df_u32 tint)
{
    float r;
    int seg;
    int per_tile;
    const df_u8 *pal;

    if (!g_sky_trig) {
        for (seg = 0; seg <= SKY_SEGS; seg++) {
            g_sky_sin[seg] = df_sin((float)seg * (DF_TAU / (float)SKY_SEGS));
            g_sky_cos[seg] = df_cos((float)seg * (DF_TAU / (float)SKY_SEGS));
        }
        g_sky_trig = 1;
    }
    /* Inside the far clip with room: the apex is SKY_APEX radii out. */
    r = SKY_RADIUS;
    if (r * (SKY_APEX + 1.0f) > dr_limit) {
        r = dr_limit / (SKY_APEX + 1.0f);
    }
    per_tile = SKY_SEGS / SKY_TILES;
    pal = sky_tile_palette(0);
    glide_sky(1, pal, tint);
    for (seg = 0; seg < SKY_SEGS; seg++) {
        Vtx v[4];
        float u0;
        float u1;

        u0 = (float)((seg % per_tile) * (SKY_TILE / per_tile));
        u1 = u0 + (float)(SKY_TILE / per_tile);
        /* A tile of a picture coming in has its own palette (sky_update): sent only when it differs. */
        if (sky_tile_palette(seg / per_tile) != pal) {
            pal = sky_tile_palette(seg / per_tile);
            glide_sky(1, pal, tint);
        }
        glide_bind(sky_tile(seg / per_tile));
        sky_corner(cam, basis, r, seg, SKY_TOP, u0, &v[0]);
        sky_corner(cam, basis, r, seg + 1, SKY_TOP, u1, &v[1]);
        sky_corner(cam, basis, r, seg + 1, SKY_BOTTOM, u1, &v[2]);
        sky_corner(cam, basis, r, seg, SKY_BOTTOM, u0, &v[3]);
        dr_emit_poly(v, 4, 1.0f / (float)SKY_TILE, 1.0f / (float)SKY_TILE, 255.0f, 255.0f, 255.0f);
    }
    /* The dome: row 0 of the cap on the panels' tops, its last row at the apex. */
    glide_bind(sky_cap());
    for (seg = 0; seg < SKY_SEGS; seg++) {
        Vtx v[3];
        float u0;
        float u1;

        u0 = (float)(seg * (SKY_CAP / SKY_SEGS));
        u1 = u0 + (float)(SKY_CAP / SKY_SEGS);
        sky_corner(cam, basis, r, seg, SKY_TOP, u0, &v[0]);
        sky_corner(cam, basis, r, seg + 1, SKY_TOP, u1, &v[1]);
        camera_view(cam, basis, cam->x, cam->y + SKY_APEX * r, cam->z, &v[2].x, &v[2].y, &v[2].z);
        v[0].v = 0.5f;
        v[1].v = 0.5f;
        v[2].u = (u0 + u1) * 0.5f;
        v[2].v = (float)SKY_CAP - 0.5f;
        dr_emit_poly(v, 3, 1.0f / (float)SKY_CAP, 1.0f / (float)SKY_CAP, 255.0f, 255.0f, 255.0f);
    }
    /* The bodies after the dome: each in its own colour, never the game's tint. */
    draw_sky_bodies(cam, basis, r, alpha);
    glide_sky(0, 0, 0xffffffu);
}
