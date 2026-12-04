#include "engine/gfx/gfx.h"
#include "engine/ui/console.h"
#include "engine/core/log.h"
#include "engine/core/prof.h"
#include "engine/scene/light.h"
#include "engine/scene/clock.h"
#include "engine/scene/weather.h"
#include "engine/scene/automap.h"
#include "engine/gfx/sky.h"
#include "engine/gfx/draw.h"
#include "engine/gfx/glide.h"
#include "engine/gfx/texcache.h"
#include "engine/gfx/mip.h"
#include "engine/gfx/pace.h"
#include "engine/ui/hud.h"
#include "engine/ui/font.h"
#include "engine/ui/pic.h"
#include "engine/ui/shot.h"
#include "engine/platform/win32.h"

static const char *g_why = "graphics failed";

/* The screen's pictures on the card (pic.c, docs/pictures.md). */
static df_u32 pic_bytes(int side, int wide)
{
    df_u32 bytes;

    if (!glide_texture_bytes(side, wide, 0, &bytes)) {
        return (df_u32)side * (df_u32)side * (wide ? 2u : 1u);
    }
    return bytes;
}

static int pic_upload(const df_u8 *texels, int side, int format, df_u32 addr, df_u32 *handle)
{
    if (format == PIC_FMT_565) {
        return glide_upload_565_at(texels, side, addr, handle);
    }
    return glide_upload_chain(texels, side, format == PIC_FMT_1555, 0, 0, addr, handle);
}

static df_u32 g_pic_tint;
static int g_pic_alpha;
static int g_pic_how;

/*
 * A picture's state: over the frame, point sampled, the tint white so the
 * colour combine passes the texel through as it is (the key must reach
 * the chroma test unchanged). A keyed cutout drops its key's pixels; a
 * 1555 one is alpha-tested as sprites are.
 *
 * Left on after the draw (glide_hold): a settings page is some 1,500
 * draws, a glyph each, and setting and clearing this for every one was
 * tens of thousands of Glide calls a frame. The next draw of the same
 * kind finds it still on and sets nothing; anything else that reaches
 * the card first puts it back (pic_release). docs/pictures.md, Batching.
 */
static void pic_release(void);

static void pic_begin_draw(int how, int alpha)
{
    if (glide_held(pic_release) && how == g_pic_how && alpha == g_pic_alpha) {
        return;
    }
    glide_settle();
    g_pic_tint = glide_tinted();
    g_pic_alpha = alpha;
    g_pic_how = how;
    glide_ui(1);
    glide_tint(0xffffffu);
    if (how == PIC_KEYED) {
        glide_chroma(1, PIC_KEY);
    } else if (how == PIC_ALPHA) {
        glide_sprite_alpha(1);
    }
    if (alpha < 255) {
        glide_opacity(alpha, how == PIC_ALPHA);
    }
}

static void pic_quad(df_u32 handle, float x0, float y0, float x1, float y1,
                     float s0, float t0, float s1, float t1)
{
    DrawVert v[4];
    int i;

    for (i = 0; i < 4; i++) {
        v[i].oow = 1.0f;
        v[i].ooz = 1.0f;
        v[i].r = 255.0f;
        v[i].g = 255.0f;
        v[i].b = 255.0f;
    }
    v[0].x = x0;
    v[0].y = y0;
    v[0].sow = s0;
    v[0].tow = t0;
    v[1].x = x1;
    v[1].y = y0;
    v[1].sow = s1;
    v[1].tow = t0;
    v[2].x = x1;
    v[2].y = y1;
    v[2].sow = s1;
    v[2].tow = t1;
    v[3].x = x0;
    v[3].y = y1;
    v[3].sow = s0;
    v[3].tow = t1;
    glide_pic_quad(handle, v, 4);
}

/* The card back as it was before the pictures: called by the glide files' SETTLE when something else comes. */
static void pic_release(void)
{
    if (g_pic_alpha < 255) {
        glide_opacity(-1, 0);
    }
    if (g_pic_how == PIC_KEYED) {
        glide_chroma(0, 0);
    }
    glide_sprite_alpha(0);
    glide_tint(g_pic_tint);
    glide_ui(0);
}

static void pic_end_draw(void)
{
    glide_hold(pic_release);
}

/* chroma is the card's, set when the room is taken (pictures_prepare). */
static PicOps g_pic_ops = {
    pic_bytes, pic_upload, glide_release,
    pic_begin_draw, glide_pic_palette, pic_quad, pic_end_draw, 0
};

/*
 * The pictures' room, after the fixed pictures and before the place's,
 * so the place's budget sees what is left; every picture goes back in.
 */
static void pictures_prepare(void)
{
    df_u32 bytes;
    df_u32 lo;

    bytes = (df_u32)pic_room() * 1024u;
    g_pic_ops.chroma = glide_chroma_ok();
    if (bytes && glide_tex_take(bytes, &lo)) {
        pic_begin(lo, lo + bytes, &g_pic_ops);
        return;
    }
    if (bytes) {
        log_print(LOG_WARN, "pictures: no %u KB room left on the card", (unsigned)(bytes / 1024u));
    }
    pic_begin(0, 0, &g_pic_ops);
}
/* A level is on the card, and mipmap changed: send it again next frame. */
static int g_prepared;
static int g_reload;
/* The texture detail changed: the next frame applies it to the prepared place. */
static int g_redetail;
/* The prepared level, for a light rebuild. The caller keeps it alive. */
static const Level *g_level;

int gfx_startup(void *hwnd)
{
    if (!glide_open(hwnd)) {
        g_why = glide_error();
        return 0;
    }
    /* The view may have a new width: the focal length follows it, the field of view kept. */
    camera_set_fov(camera_fov());
    /* Alt-Tab hands the monitor to the desktop and back (docs/glide.md, Alt-Tab). */
    win_focus_hook(glide_activate);
    return 1;
}

int gfx_thumbnail(int w, int h, df_u16 *out)
{
    const df_u8 *frame;
    df_u32 start;
    int stride;
    int ok;

    if (!out || w < 1 || h < 1 || w > df_view_w() || h > df_view_h()) {
        return 0;
    }
    /* The whole front buffer across the bus (shot_grab's buffer), then boxes of it. */
    start = prof_now();
    frame = shot_grab(&stride);
    if (!frame) {
        return 0;
    }
    ok = pic_box_565(frame, df_view_w(), df_view_h(), stride, out, w, h);
    /* What it cost, read once per call: the front buffer read is the most of it (docs/pictures.md). */
    if (prof_mhz() > 0) {
        log_print(LOG_INFO, "thumbnail: %dx%d from %dx%d in %u ms", w, h, df_view_w(), df_view_h(),
                  (unsigned int)((prof_now() - start) / ((df_u32)prof_mhz() * 1000u)));
    }
    return ok;
}

void gfx_set_mode(int w, int h)
{
    glide_want_mode(w, h);
}

int gfx_mode_count(void)
{
    return glide_mode_count();
}

int gfx_mode(int i, int *w, int *h)
{
    return glide_mode(i, w, h);
}

void gfx_mode_opened(int *w, int *h)
{
    *w = df_view_w();
    *h = df_view_h();
}

void gfx_shutdown(void)
{
    g_prepared = 0;
    g_level = 0;
    g_reload = 0;
    sky_reset();
    draw_set_extra(0);
    draw_set_under(0);
    pic_end();
    win_focus_hook(0);
    pace_close();
    glide_close();
}

const char *gfx_error(void)
{
    return g_why;
}

/*
 * The last place's load on the card side, in cycles (gfx_load_times):
 * its pictures sent or put on residency, its light decals cut, and the
 * prime before its first frame.
 */
static df_u32 g_load_card;
static df_u32 g_load_lights;
static df_u32 g_load_prime;

int gfx_prepare(const Level *level)
{
    g_load_card = 0;
    g_load_lights = 0;
    g_load_prime = 0;
    /* A new place: its occlusion cells build every frame until they show they do not pay (docs/culling.md). */
    scene_occlude_wake();
    if (level && level->streamed) {
        Weather w;

        /* The fixed pictures, then the rest of the card to the stream's residency. */
        glide_tex_reset();
        draw_prepare();
        weather_state(&w);
        sky_prepare(level->sky, clock_minute(), w.sky);
        draw_light_upload(1, level->scene.outdoor);
        (void)draw_water_upload();
        (void)draw_shadow_upload();
        if (level->palette) {
            font_upload(level->palette->r, level->palette->g, level->palette->b);
        }
        pictures_prepare();
        if (!texcache_stream_begin(level)) {
            g_why = texcache_error();
            return 0;
        }
        g_level = level;
        g_prepared = 1;
        return 1;
    }
    if (level) {
        log_print(LOG_INFO, "level: %d models in %d blocks, %d sprites, %d pictures",
                  level->scene.nmodels, level->scene.nspans,
                  level->scene.nsprites, level->nimages);
    }
    /* Start the card from empty, so a second prepare replaces the first. */
    glide_tex_reset();
    draw_prepare();
    /*
     * The sky and the light falloff first, so the picture budget sees
     * the room left. Without room for them the place draws as before.
     */
    {
        Weather w;

        weather_state(&w);
        sky_prepare(level ? level->sky : 0, clock_minute(), w.sky);
    }
    draw_light_upload(level && level->scene.nlights > 0, level ? level->scene.outdoor : 0);
    /* The water's ripple (2 KB), only where there is water to draw it on. */
    if (level && level->scene.nwater > 0) { (void)draw_water_upload(); }
    /* The entities' shadow disc (512 bytes). */
    if (level) { (void)draw_shadow_upload(); }
    /*
     * The font before the level's pictures too: the budget then sees the
     * exact room, instead of keeping back a guess for it.
     */
    if (level && level->palette) {
        font_upload(level->palette->r, level->palette->g, level->palette->b);
    }
    /*
     * No place: a game's screen before any (a menu). The font in white
     * ink, the pictures' room, and nothing else on the card; gfx_frame
     * with no level draws the screen (docs/pictures.md).
     */
    if (!level) {
        static df_u8 white[256];
        int i;

        for (i = 0; i < 256; i++) {
            white[i] = 255;
        }
        font_upload(white, white, white);
        pictures_prepare();
        g_level = 0;
        g_prepared = 0;
        return 1;
    }
    pictures_prepare();
    g_load_card = prof_now();
    if (!texcache_upload(level)) {
        g_why = texcache_error();
        return 0;
    }
    g_load_lights = prof_now();
    g_load_card = g_load_lights - g_load_card;
    glide_mark();
    light_build(&level->scene);
    g_load_lights = prof_now() - g_load_lights;
    g_level = level;
    g_prepared = 1;
    return 1;
}

void gfx_load_times(df_u32 *card, df_u32 *lights, df_u32 *prime)
{
    *card = g_load_card;
    *lights = g_load_lights;
    *prime = g_load_prime;
}

void gfx_set_light_range(int scale)
{
    light_set_range(scale);
    if (g_prepared && g_level) {
        light_build(&g_level->scene);
    }
}

void gfx_set_light_shadow(int on)
{
    light_set_shadow(on);
    if (g_prepared && g_level) {
        light_build(&g_level->scene);
    }
}

void gfx_hold(const char *text)
{
    draw_hold(text);
}

void gfx_fade_in(float secs)
{
    draw_fade_in(secs);
}

void gfx_set_fade(float amount)
{
    draw_set_fade(amount);
}

void gfx_prime(const Level *level, const Camera *cam)
{
    g_load_prime = prof_now();
    draw_prime(level, cam);
    g_load_prime = prof_now() - g_load_prime;
}

int gfx_paused(void)
{
    return console_open() || draw_pause();
}

df_u32 gfx_eye_light(void)
{
    return draw_eye_light();
}

void gfx_set_pause(int on)
{
    draw_set_pause(on);
}

void gfx_set_roll(float radians)
{
    draw_set_roll(radians);
}

void gfx_set_use_key(int on)
{
    draw_set_use_key(on);
}

float gfx_stream_budget(float fallback_ms)
{
    return prof_spare_ms(glide_vsync(), fallback_ms);
}

void gfx_frame(const Camera *cam, const Level *level)
{
    /* A detail change: a stream's pictures made again where they are, a whole place sent again. */
    if (g_redetail && level) {
        g_redetail = 0;
        if (level->streamed) {
            texcache_redetail();
        } else {
            g_reload = g_prepared;
        }
    }
    /* A streamed world's pictures are the game's to add: a mipmap or texcap change waits for a place. */
    if (g_reload && level && level->streamed) {
        g_reload = 0;
        log_text(LOG_WARN, "textures: a streamed world keeps its card as it is");
    }
    if (g_reload && level) {
        g_reload = 0;
        if (!gfx_prepare(level)) {
            log_print(LOG_ERROR, "the level did not go back on the card: %s",
                      gfx_error());
        }
    }
    draw_frame(cam, level);
}

void gfx_set_mipmap(int on)
{
    on = on ? 1 : 0;
    if (on == glide_mipmap()) {
        return;
    }
    glide_set_mipmap(on);
    g_reload = g_prepared;
}

void gfx_set_texcap(int kb)
{
    if (kb < 0) {
        kb = 0;
    }
    /* Under half a megabyte not even the font and the sky fit. */
    if (kb > 0 && kb < 512) {
        kb = 512;
    }
    if ((df_u32)kb == glide_tex_cap()) {
        return;
    }
    glide_set_tex_cap((df_u32)kb);
    g_reload = g_prepared;
}

/* The mip layer holds the detail (mip_detail_drop); the card hears of it on the next frame. */
void gfx_set_tex_detail(int level)
{
    int was;

    was = mip_wall_detail();
    mip_set_detail(level, mip_sprite_detail());
    if (mip_wall_detail() != was) {
        g_redetail = g_prepared;
    }
}

int gfx_tex_detail(void)
{
    return mip_wall_detail();
}

void gfx_set_fps_counter(int on)
{
    hud_set_counter(on);
}

int gfx_fps_counter(void)
{
    return hud_counter();
}

void gfx_set_fps_limit(int fps)
{
    pace_set_limit(fps);
}

int gfx_fps_limit(void)
{
    return pace_limit();
}

void gfx_set_sprite_detail(int level)
{
    int was;

    was = mip_sprite_detail();
    mip_set_detail(mip_wall_detail(), level);
    if (mip_sprite_detail() != was) {
        g_redetail = g_prepared;
    }
}

int gfx_sprite_detail(void)
{
    return mip_sprite_detail();
}

int gfx_texcap(void)
{
    return (int)glide_tex_cap();
}

int gfx_mipmap(void)
{
    return glide_mipmap();
}

/* One automap polygon to the card, fanned into pieces Glide takes. */
static void automap_emit(void *ctx, const AutomapCorner *corner, int n, df_u32 rgb)
{
    DrawVert v[GLIDE_POLY_MAX];
    float r, g, b;
    int start;

    (void)ctx;
    r = (float)((rgb >> 16) & 0xffu);
    g = (float)((rgb >> 8) & 0xffu);
    b = (float)(rgb & 0xffu);
    /* Corner 0, then up to GLIDE_POLY_MAX - 1 more a piece, each piece sharing its first edge with the last. */
    for (start = 1; start + 1 < n; start += GLIDE_POLY_MAX - 2) {
        int m;
        int k;

        m = 0;
        for (k = -1; k < GLIDE_POLY_MAX - 1 && start + k < n; k++) {
            const AutomapCorner *c;

            c = k < 0 ? &corner[0] : &corner[start + k];
            v[m].x = c->x;
            v[m].y = c->y;
            v[m].oow = c->oow;
            /* For a Z-buffer card, camera_project's depth: 65535 * DF_NEAR / z. */
            v[m].ooz = 65535.0f * DF_NEAR * c->oow;
            v[m].sow = 0.0f;
            v[m].tow = 0.0f;
            v[m].r = r;
            v[m].g = g;
            v[m].b = b;
            m++;
        }
        if (m >= 3) {
            glide_polygon(v, m);
        }
    }
}

void gfx_automap(const Level *level, const AutomapView *view, df_u32 back)
{
    DrawVert q[4];
    int fog;
    int k;

    if (!level || !view) {
        return;
    }
    fog = glide_fog_on();
    glide_fog(0);
    glide_opacity(-1, 0);
    /* The ground: the rectangle's colour, and its depth as far as the card's W goes. */
    glide_flat_reset(1);
    for (k = 0; k < 4; k++) {
        q[k].x = (k == 1 || k == 2) ? view->x1 : view->x0;
        q[k].y = k >= 2 ? view->y1 : view->y0;
        q[k].oow = 1.0f / 60000.0f;
        q[k].ooz = 65535.0f * DF_NEAR / 60000.0f;
        q[k].sow = 0.0f;
        q[k].tow = 0.0f;
        q[k].r = (float)((back >> 16) & 0xffu);
        q[k].g = (float)((back >> 8) & 0xffu);
        q[k].b = (float)(back & 0xffu);
    }
    glide_polygon(q, 4);
    glide_flat_reset(0);
    glide_flat(1);
    automap_polygons(&level->scene, view, automap_emit, 0);
    glide_flat(0);
    glide_fog(fog);
}

void gfx_model_picture(const Image *img, int pic, ModelPicture *out)
{
    draw_model_picture(img, pic, out);
}

void gfx_model_view(const Mesh *mesh, const ModelPicture *pics, int npics, int x, int top, int w, int h,
                    float yaw, float distance, float height)
{
    draw_model_view(mesh, pics, npics, x, top, w, h, yaw, distance, height);
}

void gfx_set_extra(void (*fn)(void))
{
    draw_set_extra(fn);
}

void gfx_set_under(void (*fn)(void))
{
    draw_set_under(fn);
}

void gfx_set_fog(int on)
{
    glide_fog(on);
    scene_set_limits(draw_far(), on);
}

int gfx_fog(void)
{
    return glide_fog_on();
}

void gfx_set_far(float far)
{
    /* The clip, and the fog and the cull's limit with it. */
    draw_set_far(far);
}

float gfx_far(void)
{
    return draw_far();
}
