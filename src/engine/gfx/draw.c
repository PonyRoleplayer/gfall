/*
 * The frame (docs/glide.md, Draw's files): the far clip, the fog and the
 * clip slopes, the counters and the frame time, the use key and the
 * pause, the fade and the hold, the models' order, and draw_frame, which
 * runs the passes in turn: the models (drawmodel.c), flats and entities
 * (drawflat.c), light decals and water (drawlight.c), the sky and the
 * weather (drawsky.c), and the diagnostic views (drawdiag.c, drawuse.c).
 */

#include "engine/gfx/draw_internal.h"
/* Matches the block loader's placement cap. draw.h exports it for viewers. */
#define VIS_MAX DRAW_VIS_MAX
/* A streamed world's sharper copies a frame, at most: about a millisecond on the PCI bus. */
#define STREAM_UPLOAD_BYTES (64u * 1024u)

/*
 * SST-1 screen coordinates live in about +/-2048. Past that the edge
 * walker wraps and a close wall turns into stripes, or the chip walks
 * a triangle several screens wide. camera_project is
 *   sx = 320 + x * focal / z
 * The clip is the picture plus a few pixels, not a 1600-pixel guard.
 * A wall against the lens used to be submitted with a corner at
 * x = -3242. The visible part is the same. The walker no longer
 * starts thousands of pixels off the glass. The margin follows
 * camera_focal, so a wider field stays inside the SST-1 range.
 */
#define CLIP_MARGIN 16.0f

static void (*g_extra)(void);
static void (*g_under)(void);
static float g_far = DF_FAR;
/*
 * The far clip plane polygons are cut at: g_far, or with fog on the
 * fog table's first solid entry when that is nearer (df_fog_solid),
 * the same distance the scene culls at. Past it the fog paints a pixel
 * the clear colour exactly, so drawing it would only cost fill.
 * Recomputed only when the far clip or fog changes.
 */
float dr_limit = DF_FAR;
static float g_limit_far = -1.0f;
static int g_limit_fog = -1;
int dr_faces = 1;
static int g_vis_models;
static int g_vis_sprites;
int dr_faces_kept;
int dr_faces_drop;

/*
 * Picture slopes, plus CLIP_MARGIN. Divided once per frame. A triangle
 * already inside the picture never divides again.
 */
float dr_clip_x = (320.0f + CLIP_MARGIN) / 417.0f;
float dr_clip_y = (240.0f + CLIP_MARGIN) / 417.0f;
float dr_focal = 417.0f;
/*
 * Where the view's axis meets the screen: the view's centre, set with the
 * slopes (clip_slopes); a model in a screen's rectangle moves it there
 * for its faces (draw_model_view).
 */
float dr_proj_cx = 320.0f;
float dr_proj_cy = 240.0f;
/* The frame's clip values as the corner cache reads them, set with the ones above (clip_slopes). */
ViewClip dr_view_clip;

/*
 * Where the card's fog table goes solid now: the far clip's own
 * (df_fog_far), or nearer when the weather closes it in (fog_apply).
 * The cull (scene_set_fog_far) and the clip below follow it, so a fog
 * or a storm also draws less.
 */
static float g_fog_now = -1.0f;
static float g_fog_near_now = -1.0f;
static float g_limit_fog_now = -1.0f;
/*
 * The far clip this frame: the far setting, or under the weather's
 * simulated view (weather_sim) its own distance with the far setting as
 * the ceiling. See docs/weather.md.
 */
static float g_far_now = DF_FAR;

static void clip_slopes(void)
{
    int fog;

    fog = glide_fog_on();
    if (g_far_now != g_limit_far || fog != g_limit_fog || g_fog_now != g_limit_fog_now) {
        float solid;

        g_limit_far = g_far_now;
        g_limit_fog = fog;
        g_limit_fog_now = g_fog_now;
        dr_limit = g_far_now;
        if (fog) {
            solid = df_fog_solid(g_fog_now > 0.0f ? g_fog_now : df_fog_far(g_far_now));
            if (solid < dr_limit) {
                dr_limit = solid;
            }
        }
    }
    dr_focal = camera_focal();
    if (dr_focal < 1.0f) {
        dr_focal = 1.0f;
    }
    dr_proj_cx = df_view_cx();
    dr_proj_cy = df_view_cy();
    dr_clip_x = (dr_proj_cx + CLIP_MARGIN) / dr_focal;
    dr_clip_y = (dr_proj_cy + CLIP_MARGIN) / dr_focal;
    /* The same four for the corner cache (viewvert.h). */
    dr_view_clip.limit = dr_limit;
    dr_view_clip.slope_x = dr_clip_x;
    dr_view_clip.slope_y = dr_clip_y;
    dr_view_clip.focal = dr_focal;
}

/* Not "far": windows.h defines far and near as empty macros. */
void draw_set_far(float dist)
{
    if (dist < DF_NEAR * 2.0f) {
        dist = DF_NEAR * 2.0f;
    }
    if (dist > DF_FAR_MAX) {
        dist = DF_FAR_MAX;
    }
    g_far = dist;
    g_far_now = dist;
    /*
     * The fog and the cull go with it, here, so no caller can move the
     * clip and leave them behind: fog solid a little before the clip (the
     * same ratio as 1100 of 1400), and the cull's limit the same distance.
     * The cull kept the old distance when only the clip was set.
     */
    glide_fog_range(DF_FOG_NEAR, df_fog_far(g_far));
    scene_set_limits(g_far, glide_fog_on());
}

void draw_view(float *far_now, float *fog_near, float *fog_far)
{
    *far_now = g_far_now;
    *fog_near = g_fog_near_now;
    *fog_far = g_fog_now;
}

/* The view's roll, as the game set it (draw_set_roll): any angle, in the frame's basis (camera_roll). */
static float g_roll;

void draw_set_roll(float radians)
{
    g_roll = radians;
}

float draw_roll(void)
{
    return g_roll;
}

float draw_far(void)
{
    return g_far;
}

/*
 * 1 (default): the frame's models are drawn nearest first, the ground
 * last (order_near_first). 0 draws them as the place stores them.
 */
static int g_near_first = 1;

void draw_set_near_first(int on)
{
    g_near_first = on ? 1 : 0;
}

int draw_near_first(void)
{
    return g_near_first;
}

void draw_set_faces(int on)
{
    dr_faces = on ? 1 : 0;
}

int draw_faces(void)
{
    return dr_faces;
}

void draw_stats(int *models, int *sprites, int *kept, int *dropped)
{
    if (models) {
        *models = g_vis_models;
    }
    if (sprites) {
        *sprites = g_vis_sprites;
    }
    if (kept) {
        *kept = dr_faces_kept;
    }
    if (dropped) {
        *dropped = dr_faces_drop;
    }
}

/*
 * World frame time, from one draw_frame to the next, read with the
 * performance counter (about 1.19 MHz on Windows 98; GetTickCount steps
 * in 55 ms there and cannot time a frame). An interval that spans a
 * console frame is dropped, so the frozen panel does not count. Each
 * second of frames is summed into one report: mean and worst.
 */
static df_u32 g_ft_freq;
static LARGE_INTEGER g_ft_last;
static int g_ft_have;
static df_u32 g_ft_sum;
static df_u32 g_ft_worst;
static int g_ft_frames;
static float g_ft_avg_ms;
static float g_ft_worst_ms;
static int g_ft_done;
static DWORD g_ft_hitch;

static void frame_time_read(LARGE_INTEGER *t)
{
    if (g_ft_freq == 0) {
        LARGE_INTEGER f;

        if (QueryPerformanceFrequency(&f) && f.HighPart == 0 && f.LowPart >= 1000u) {
            g_ft_freq = f.LowPart;
        } else {
            g_ft_freq = 1000u;
        }
    }
    if (g_ft_freq == 1000u || !QueryPerformanceCounter(t)) {
        t->HighPart = 0;
        t->LowPart = GetTickCount();
    }
}

/*
 * fresh drops the interval since the last world frame. Returns that
 * interval in seconds, 0 when dropped: what the world clock runs on.
 */
static float frame_time_tick(int fresh)
{
    LARGE_INTEGER now;
    df_u32 dt;

    frame_time_read(&now);
    if (fresh || !g_ft_have) {
        g_ft_last = now;
        g_ft_have = 1;
        g_ft_sum = 0;
        g_ft_worst = 0;
        g_ft_frames = 0;
        return 0.0f;
    }
    dt = (df_u32)(now.QuadPart - g_ft_last.QuadPart);
    g_ft_last = now;
    g_ft_sum += dt;
    g_ft_frames++;
    if (dt > g_ft_worst) {
        g_ft_worst = dt;
    }
    /* A tenth of a second is a stall worth a debug line, once a second. */
    if (dt > g_ft_freq / 10u && log_wants(LOG_DEBUG)
        && GetTickCount() - g_ft_hitch > 1000u) {
        g_ft_hitch = GetTickCount();
        log_print(LOG_DEBUG, "frame: one frame took %u ms",
                  (unsigned int)(dt / (g_ft_freq / 1000u)));
    }
    if (g_ft_sum >= g_ft_freq) {
        g_ft_avg_ms = (float)g_ft_sum * 1000.0f / ((float)g_ft_freq * (float)g_ft_frames);
        g_ft_worst_ms = (float)g_ft_worst * 1000.0f / (float)g_ft_freq;
        g_ft_done = g_ft_frames;
        g_ft_sum = 0;
        g_ft_worst = 0;
        g_ft_frames = 0;
    }
    return (float)dt / (float)g_ft_freq;
}

int draw_frame_time(float *avg_ms, float *worst_ms)
{
    if (avg_ms) {
        *avg_ms = g_ft_avg_ms;
    }
    if (worst_ms) {
        *worst_ms = g_ft_worst_ms;
    }
    return g_ft_done;
}

void draw_set_extra(void (*fn)(void))
{
    g_extra = fn;
}

void draw_set_under(void (*fn)(void))
{
    g_under = fn;
}

static void draw_covers(void);

/*
 * Fog for the frame: clear to near_z, solid at fog_far. The table, the
 * cull and the clip move only when either moves by more than a fraction
 * of a percent: during a change that is a 64-entry table a frame.
 */
static void fog_apply(float near_z, float fog_far)
{
    if (near_z > fog_far - 1.0f) {
        near_z = fog_far - 1.0f;
    }
    if (g_fog_now > 0.0f && df_absf(fog_far - g_fog_now) < fog_far * 0.002f
        && df_absf(near_z - g_fog_near_now) < fog_far * 0.002f) {
        return;
    }
    g_fog_now = fog_far;
    g_fog_near_now = near_z;
    glide_fog_range(near_z, fog_far);
    scene_set_fog_far(fog_far);
}

/* At night the simulated view shortens by this much: dark is near. */
#define WEATHERSIM_NIGHT 0.4f
/* And never under this, whatever the weather. */
#define WEATHERSIM_MIN 256.0f

/*
 * The use key: the left button or E, on its edge (docs/interact.md). The
 * console has its own keys and is not drawn through here while open.
 */
static int g_use_was = 1;

/*
 * 1 (default): the frame polls the use key itself, the left button or
 * E, as the viewers want. 0: the game owns its keys (its left button
 * attacks) and asks for a use with interact_request_use.
 */
static int g_use_key = 1;

/* The game's pause (gfx_set_pause): the frame is drawn, the world stands still. */
static int g_pause;

void draw_set_pause(int on)
{
    g_pause = on ? 1 : 0;
}

int draw_pause(void)
{
    return g_pause;
}

void draw_set_use_key(int on)
{
    g_use_key = on ? 1 : 0;
    g_use_was = 0;
}

static int use_edge(void)
{
    int down;
    int edge;

    edge = interact_take_use();
    if (!g_use_key) {
        return edge;
    }
    down = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) || (GetAsyncKeyState('E') & 0x8000)) ? 1 : 0;
    edge = edge || (down && !g_use_was);
    g_use_was = down;
    return edge;
}

/*
 * The sky over the weather's fog: gone where the fog goes solid nearer than
 * SKY_FOG_GONE, whole from SKY_FOG_GONE + SKY_FOG_SPAN out, between in a line.
 */
#define SKY_FOG_GONE 500.0f
#define SKY_FOG_SPAN 2100.0f
/* Under water: where the fog starts and where it is solid. */
#define UNDER_NEAR 32.0f
#define UNDER_FAR 640.0f

static void cover_bar(float x, float y, float w, float h, float r, float g, float b);

/* interact_say's line, at the middle of the glass, a third of the way up. */
static void draw_saying(void)
{
    const char *s;
    int alpha;

    int wide;
    int line;
    int x;
    int top;

    s = interact_saying(&alpha);
    if (!s || alpha <= 0) {
        return;
    }
    wide = ui_string_width(s);
    line = ui_line_height();
    x = (df_view_w() - wide) / 2;
    top = df_view_h() / 3;
    /* On a plate, as the screenshot note is: white on a pale wall is lost. */
    glide_dim(1, alpha * 3 / 4);
    cover_bar((float)(x - 6), (float)(top - line - 4), (float)(wide + 12), (float)(line + 8),
              0.0f, 0.0f, 0.0f);
    glide_dim(0, 0);
    ui_string_alpha(x, top, s, alpha);
}

/* A black wash over the whole glass at opacity alpha 0..255. */
static void wash_glass(int alpha)
{
    DrawVert v[4];
    int i;

    if (alpha <= 0) {
        return;
    }
    for (i = 0; i < 4; i++) {
        v[i].oow = 1.0f;
        v[i].ooz = 1.0f;
        v[i].sow = 0.0f;
        v[i].tow = 0.0f;
        v[i].r = 0.0f;
        v[i].g = 0.0f;
        v[i].b = 0.0f;
    }
    v[0].x = 0.0f;
    v[0].y = (float)df_view_h();
    v[1].x = (float)df_view_w();
    v[1].y = (float)df_view_h();
    v[2].x = (float)df_view_w();
    v[2].y = 0.0f;
    v[3].x = 0.0f;
    v[3].y = 0.0f;
    glide_dim(1, alpha > 255 ? 255 : alpha);
    glide_polygon(v, 4);
    glide_dim(0, 0);
}

/* Holding a passage's last frame dims it this much; the next place comes up from black. */
#define HOLD_DIM 150
/* The wash's alpha at black: a fade's 1. */
#define WASH_BLACK 255.0f

static float g_fade_left;
static float g_fade_total;
/* The game's own fade to black (draw_set_fade), 0..1: held until it sets another. */
static float g_fade_out;

void draw_fade_in(float secs)
{
    g_fade_total = secs > 0.0f ? secs : 0.0f;
    g_fade_left = g_fade_total;
}

void draw_set_fade(float amount)
{
    g_fade_out = amount < 0.0f ? 0.0f : (amount > 1.0f ? 1.0f : amount);
}

float draw_fade(void)
{
    return g_fade_out;
}

/*
 * The black wash over this frame, 0..255: a passage's fade-in, run down
 * by secs, or the game's fade (draw_set_fade), whichever is darker. Drawn
 * last, over the HUD and the game's pictures; the console's frame is
 * apart and never under it.
 */
static int frame_wash(float secs)
{
    int alpha;
    int game;

    alpha = 0;
    if (g_fade_left > 0.0f && g_fade_total > 0.0f) {
        alpha = df_iround(WASH_BLACK * g_fade_left / g_fade_total);
        g_fade_left -= secs;
    }
    game = df_iround(WASH_BLACK * g_fade_out);
    return game > alpha ? game : alpha;
}

void draw_hold(const char *text)
{
    const df_u8 *pix;
    int stride;

    glide_sprite_alpha(0);
    pix = shot_grab(&stride);
    if (!pix || !glide_lfb_write(pix, stride)) {
        glide_clear();
    }
    wash_glass(HOLD_DIM);
    if (text && text[0]) {
        ui_string((df_view_w() - ui_string_width(text)) / 2, (df_view_h() + ui_line_height()) / 2, text);
    }
    glide_swap();
}
#define WINDOW_DAY_R 52.0f
#define WINDOW_DAY_G 69.0f
#define WINDOW_DAY_B 82.0f

/*
 * The frame's models nearest first, the ground last (docs/culling.md,
 * The order they are drawn in). The cull lists them as the place stores
 * them, which is no order on the glass: a far house was drawn, then the
 * near one over it, every pixel of the far one read, textured, written
 * and written again. Nearest first, the far one's pixels fail the depth
 * test, and the card writes nothing for them. The ground (mesh id 0)
 * lies under everything and is half hidden by what stands on it, so it
 * goes last whatever its distance.
 *
 * Near is the distance from the camera to the model's box, 0 inside it:
 * the room the camera stands in goes first. A counting sort into
 * NEAR_BUCKETS steps of the far clip: two walks of the list, no compares,
 * and models at one step keep the place's order.
 */
#define NEAR_BUCKETS 64

static void order_near_first(const Scene *scene, const Camera *cam, int *order, int n)
{
    static int sorted[VIS_MAX];
    static df_u8 key[VIS_MAX];
    int start[NEAR_BUCKETS];
    float scale;
    int i;
    int at;

    if (n < 2 || n > VIS_MAX || !scene->bounds) {
        return;
    }
    for (i = 0; i < NEAR_BUCKETS; i++) {
        start[i] = 0;
    }
    scale = (float)(NEAR_BUCKETS - 2) / dr_limit;
    for (i = 0; i < n; i++) {
        const Bound *b;
        const Mesh *mesh;
        float dx, dy, dz;
        int k;

        b = &scene->bounds[order[i]];
        mesh = scene->models[order[i]].mesh;
        if (mesh && mesh->id == 0) {
            k = NEAR_BUCKETS - 1;
        } else {
            dx = df_absf(b->cx - cam->x) - b->ex;
            dy = df_absf(b->cy - cam->y) - b->ey;
            dz = df_absf(b->cz - cam->z) - b->ez;
            dx = dx > 0.0f ? dx : 0.0f;
            dy = dy > 0.0f ? dy : 0.0f;
            dz = dz > 0.0f ? dz : 0.0f;
            k = df_iround(df_sqrt(dx * dx + dy * dy + dz * dz) * scale);
            k = k < 0 ? 0 : (k > NEAR_BUCKETS - 2 ? NEAR_BUCKETS - 2 : k);
        }
        key[i] = (df_u8)k;
        start[k]++;
    }
    at = 0;
    for (i = 0; i < NEAR_BUCKETS; i++) {
        int c;

        c = start[i];
        start[i] = at;
        at += c;
    }
    for (i = 0; i < n; i++) {
        sorted[start[key[i]]++] = order[i];
    }
    for (i = 0; i < n; i++) {
        order[i] = sorted[i];
    }
}

static int g_cap_models;
static int g_cap_sprites;

/* Once when a visible list reaches the cap, again only after it drops. */
static void cap_warn(int *state, int n, const char *what)
{
    if (n >= VIS_MAX && !*state) {
        log_print(LOG_WARN, "draw: %d visible %s, the cap; the rest are not drawn",
                  n, what);
    }
    *state = n >= VIS_MAX;
}

/* This frame's daylight colours by angle to the key light. */
df_u32 dr_shade[DAYLIGHT_STEPS + 1];

/* The game's own models in view this frame, and their boxes (scene_visible_extras). */
static int g_extra_order[SCENE_EXTRA_MAX];
static Bound g_extra_bounds[SCENE_EXTRA_MAX];

/*
 * A frame with no place (gfx_frame(cam, 0)): a game's screen before any
 * place, its menu. The background, the game's overlays, the notes, a
 * fade in, the console over it. No clock, no world, no HUD; the sound
 * goes on (docs/pictures.md).
 */
static void draw_screen(const Camera *cam)
{
    float secs;

    if (!cam) {
        return;
    }
    console_bind(cam);
    console_pump();
    if (console_open()) {
        console_present(cam);
        g_ft_have = 0;
        ambience_idle();
        return;
    }
    console_release();
    secs = frame_time_tick(0);
    if (secs < 0.0f || secs > 1.0f) {
        secs = 0.0f;
    }
    /* No place, no light: the eye answers white (its world colour is kept). */
    dr_eye_world = 0;
    ambience_idle();
    glide_clear();
    if (g_under) {
        g_under();
    }
    if (g_extra) {
        g_extra();
    }
    /* Over the game's screen: a menu shows the counter too. */
    hud_counter_draw();
    glide_level_palette();
    shot_note();
    build_legend();
    wash_glass(frame_wash(secs));
    glide_swap();
}

void draw_frame(const Camera *cam, const Level *level)
{
    unsigned short fpu_was;
    Basis basis;
    Daylight dl;
    int order[VIS_MAX];
    int norder;
    int oi;
    int outdoor;
    int lit;
    int sky;
    int sky_alpha;
    df_u32 sky_tint;
    Weather w;
    float secs;
    /* The frame's real seconds even while paused: the fade-in runs on them, not on world time. */
    float real_secs;
    float flash;
    float fog_far;
    float fog_near;
    ModelPass mp;
    df_u32 sprite_day;
    df_u32 ambient;
    int noted;
    int under;
    df_u32 under_rgb;

    if (!level) {
        draw_screen(cam);
        return;
    }
    console_bind(cam);
    console_pump();
    if (console_open()) {
        console_present(cam);
        g_ft_have = 0;
        /* The sound runs on under the console. */
        ambience_idle();
        return;
    }
    console_release();
    /* Pictures on the card by distance (a stream's, a place's): the frame notes how near each was drawn. */
    noted = texcache_resident();
    prof_begin(PROF_FRAME);
    prof_begin(PROF_SIM);
    /* Real seconds for the rain and the lightning; game minutes for the clock and the weather. */
    secs = frame_time_tick(0);
    if (secs < 0.0f || secs > 1.0f) {
        secs = 0.0f;
    }
    real_secs = secs;
    /* The game's pause (gfx_set_pause): drawn, but no time passes in the world. */
    if (g_pause) {
        secs = 0.0f;
    }
    weather_advance(clock_advance(secs));
    weather_state(&w);
    /* A game's tint eases on, indoors too, so a door's ease is over when the street is seen. */
    daylight_tint_step(secs, clock_day(), clock_minute());
    dr_anim_time += secs;
    if (dr_anim_time > 3600.0f) {
        dr_anim_time -= 3600.0f;
    }
    /*
     * Collision (tcl): the body follows the console's camera, which is
     * the one drawn, and puts it back at its eye before anything reads
     * it. See docs/collision.md.
     */
    if (walker_on() && !walker_game() && (const Camera *)console_camera() == cam && !g_pause) {
        walker_step(console_camera(), &level->scene, secs);
    }
    /*
     * Use what the middle of the view rests on, on the use key's edge,
     * then move the doors and levers on (docs/interact.md). Before the
     * cull, which reads the poses they write. Not while paused: nothing
     * is used, walked into or moved.
     */
    if (!g_pause) {
        interact_frame(&level->scene, cam, secs, use_edge());
    }
    /* A teleport used or reached (docs/interact.md): the player's camera goes, the body with it. */
    {
        float tx, ty, tz, tyaw;

        /* A game with its own player takes its teleports itself (walker_set_game). */
        if (!walker_game() && (const Camera *)console_camera() == cam
            && interact_teleport(&tx, &ty, &tz, &tyaw)) {
            Camera *pc;

            pc = console_camera();
            camera_set(pc, tx, ty, tz, tyaw, pc->pitch);
            walker_place();
        }
    }
    prof_end(PROF_SIM);
    g_vis_models = 0;
    g_vis_sprites = 0;
    dr_faces_kept = 0;
    dr_faces_drop = 0;
    /*
     * Outdoors: the hour's light, and the sky, whose horizon is the clear
     * and the fog. See docs/daylight.md.
     */
    outdoor = level->scene.outdoor;
    lit = outdoor && daylight_on();
    flash = outdoor ? dr_flash_tick(w.storm, secs) : 0.0f;
    if (lit) {
        daylight_at(clock_minute(), &dl);
        dr_weather_light(&dl, &w);
        /* A game's tint on the land (docs/daylight.md, A game's tint), under lightning's white. */
        daylight_tint_light(&dl);
        dr_flash_light(&dl, flash);
        daylight_table(&dl, dr_shade);
        light_set_lamps(df_iround(dl.lamps * 255.0f));
    } else if (outdoor) {
        light_set_lamps(0);
    }
    /* The glass's daylight colour in the palette, fading as the lamps come on; black elsewhere. */
    if (lit && level->glass) {
        float day = 1.0f - dl.lamps;

        glide_glass(((df_u32)df_iround(WINDOW_DAY_R * day) << 16) | ((df_u32)df_iround(WINDOW_DAY_G * day) << 8)
                    | (df_u32)df_iround(WINDOW_DAY_B * day));
    } else {
        glide_glass(0);
    }
    /*
     * The place's sound: its song, the weather's loops and thunder, its
     * emitters, heard from this camera; then the card is refilled. The
     * night is the lamps' share of the hour. See docs/sound.md.
     */
    prof_begin(PROF_SOUND);
    ambience_frame(level, cam, &w, lit ? dl.lamps : 0.0f, outdoor && dr_stroke, secs);
    prof_end(PROF_SOUND);
    /*
     * The view. Outdoors the weather closes the fog in; under the
     * simulation it also sets the far clip, ceiling the far setting,
     * and where the fog starts. See docs/weather.md.
     */
    if (outdoor && weather_on() && weather_sim()) {
        g_far_now = w.view * (1.0f - WEATHERSIM_NIGHT * (lit ? dl.lamps : 0.0f));
        if (g_far_now > g_far) {
            g_far_now = g_far;
        }
        if (g_far_now < WEATHERSIM_MIN) {
            g_far_now = WEATHERSIM_MIN;
        }
        /* Solid on a table entry at or before the clip: nothing past it is half seen. */
        fog_far = df_fog_below(g_far_now);
        if (w.fog < fog_far) {
            fog_far = w.fog;
        }
        fog_near = w.haze * fog_far;
    } else {
        g_far_now = g_far;
        fog_far = df_fog_far(g_far);
        if (outdoor && w.fog < fog_far) {
            fog_far = w.fog;
        }
        fog_near = DF_FOG_NEAR < fog_far * 0.25f ? DF_FOG_NEAR : fog_far * 0.25f;
    }
    /*
     * The eye under water (docs/water.md): the fog closes in to the
     * water's colour, and the cull with it. Its colour is set below,
     * after the sky's.
     */
    under = 0;
    under_rgb = 0;
    if (dr_water && scene_water_body(&level->scene, cam->x, cam->y, cam->z) == WATER_HEAD) {
        under = 1;
        scene_water_at(&level->scene, cam->x, cam->z, 0, &under_rgb);
        fog_near = UNDER_NEAR;
        fog_far = UNDER_FAR < fog_far ? UNDER_FAR : fog_far;
    }
    /* Two stores; gfx_set_far and gfx_set_fog set it too, so set it every frame. */
    scene_set_limits(g_far_now, glide_fog_on());
    fog_apply(fog_near, fog_far);
    sky = outdoor && level->sky && sky_on() && sky_ready() && !under;
    sky_alpha = 255;
    sky_tint = 0xffffffu;
    if (sky) {
        int hr, hg, hb;
        float sky_show;

        /* The game changed the sky in place (another climate): the same tiles, another picture. */
        if (level->sky_serial != dr_sky_serial) {
            sky_change(level->sky);
            dr_sky_serial = level->sky_serial;
        }
        sky_update(clock_minute(), w.sky);
        sky_horizon(&hr, &hg, &hb);
        /*
         * The sky fades into the fog as the fog closes in, and in a thick
         * fog is not drawn at all: half a screen of fill saved. A stroke
         * fades it into the whitened fog too, so the whole sky lights up
         * and a far roof is not a pale shape on a dark sky.
         */
        sky_show = (w.fog - SKY_FOG_GONE) * (1.0f / SKY_FOG_SPAN);
        sky_alpha = df_iround(255.0f * sky_show * (1.0f - flash));
        sky_alpha = sky_alpha < 0 ? 0 : (sky_alpha > 255 ? 255 : sky_alpha);
        /*
         * The fog is the horizon's colour exactly, so a fogged house meets
         * the bottom of the sky with no seam; the weather's own sky is
         * already grey. A game's tint takes the sky's tint where the sky
         * shows and the fog's own as it fades (daylight_tint_fog). A
         * stroke of lightning whitens it.
         */
        if (lit) {
            /* The fog's share alone, not a stroke's: the flash whitens the fog below, the same for every tint. */
            daylight_tint_fog(dl.lamps, sky_show, &hr, &hg, &hb);
            sky_tint = daylight_tint_sky(dl.lamps);
        }
        hr = df_iround((float)hr + 160.0f * flash);
        hg = df_iround((float)hg + 160.0f * flash);
        hb = df_iround((float)hb + 170.0f * flash);
        glide_sky_color(1, hr, hg, hb);
    } else if (under) {
        /* Under water: the clear and the fog are the water's colour. */
        glide_sky_color(1, (int)((under_rgb >> 16) & 255u), (int)((under_rgb >> 8) & 255u),
                        (int)(under_rgb & 255u));
    } else {
        glide_sky_color(0, 0, 0, 0);
    }
    glide_clear();
    clip_slopes();
    /*
     * The view's roll (gfx_set_roll) is in the frame's basis, so every 3D
     * pass, the cull and the cells turn with the camera and the clip cuts
     * to the screen itself. The overlay after them takes no basis: the
     * HUD, the game's pictures and the console never turn.
     */
    scene_set_roll(g_roll);
    camera_basis(cam, &basis);
    camera_roll(&basis, g_roll);
    dr_flats_face(cam, &basis);
    /* Before the sky: the HUD may have left blending or a fade on. */
    glide_sprite_alpha(0);
    /* The render passes at the x87's single precision: float all through (df_fpu_single). */
    fpu_was = dr_fpu_single ? df_fpu_single() : 0;
    prof_begin(PROF_SKY);
    if (sky && sky_alpha > 8) {
        if (sky_alpha < 255) {
            glide_opacity(sky_alpha, 0);
        }
        draw_sky(cam, &basis, sky_alpha, sky_tint);
        if (sky_alpha < 255) {
            glide_opacity(-1, 0);
        }
    }
    prof_end(PROF_SKY);
    /* The place's ambient, white when it is unlit. See docs/lighting.md. */
    ambient = lit ? dr_shade[DAYLIGHT_STEPS / 2] : light_ambient_rgb();
    glide_tint(ambient);
    dr_lights_drawn = 0;
    dr_decals_drawn = 0;
    dr_corners_asked = 0;
    dr_corners_made = 0;
    prof_begin(PROF_CULL);
    /* The automap marks what a frame draws: while it does, the cells may not rest (docs/culling.md). */
    if (automap_place() && !g_pause) {
        scene_occlude_wake();
    }
    norder = scene_visible_models(&level->scene, cam, order, VIS_MAX);
    /* What this frame shows goes on the automap, while the game names a place (docs/automap.md). */
    if (automap_place() && !g_pause) {
        automap_frame(&level->scene, cam, order, norder);
    }
    /* Spawns the camera has left behind go (docs/spawn.md). */
    ent_frame(&level->scene, cam);
    if (g_near_first) {
        order_near_first(&level->scene, cam, order, norder);
    }
    prof_end(PROF_CULL);
    prof_begin(PROF_MODELS);
    g_vis_models = norder;
    cap_warn(&g_cap_models, norder, "models");
    mp.level = level;
    mp.cam = cam;
    mp.basis = &basis;
    mp.dl = &dl;
    mp.lit = lit;
    mp.noted = noted;
    mp.ambient = ambient;
    mp.tinted = ambient;
    for (oi = 0; oi < norder; oi++) {
        draw_model(&mp, &level->scene.models[order[oi]],
                   level->scene.bounds ? &level->scene.bounds[order[oi]] : 0, order[oi]);
    }
    /* The game's own models (an arrow in flight), culled by this frame's view and cells (docs/culling.md). */
    if (level->scene.extra_models) {
        int n;

        n = scene_visible_extras(&level->scene, cam, g_extra_order, g_extra_bounds, SCENE_EXTRA_MAX);
        for (oi = 0; oi < n; oi++) {
            draw_model(&mp, &level->scene.extra_models[g_extra_order[oi]], &g_extra_bounds[oi], -1);
        }
        g_vis_models += n;
    }
    prof_end(PROF_MODELS);
    prof_begin(PROF_DECALS);
    draw_lights(cam, &basis);
    prof_end(PROF_DECALS);
    /* The windows after dark; by day their glass is in the walls' own pass (glide_glass). */
    prof_begin(PROF_WINDOWS);
    if (lit) {
        draw_windows(cam, &basis, level, order, norder, dl.lamps, fog_near, fog_far);
    }
    prof_end(PROF_WINDOWS);
    prof_begin(PROF_SPRITES);
    glide_sprite_alpha(1);
    if (dr_sprite_point) {
        glide_point_sample(1);
    }
    norder = scene_visible_sprites(&level->scene, cam, order, VIS_MAX);
    g_vis_sprites = norder;
    cap_warn(&g_cap_sprites, norder, "sprites");
    sprite_day = lit ? daylight_sprite(&dl, basis.fx, basis.fz) : 0xffffffu;
    /* The eye's light: what a sprite at the camera gets, by the same calls as the sprites below; one light walk. */
    dr_eye_rgb = light_ease_rgb(dr_eye, outdoor ? light_point_over(cam->x, cam->y, cam->z, sprite_day)
                                              : light_point_rgb(cam->x, cam->y, cam->z),
                               dr_eye_snap ? -1.0f : real_secs, LIGHT_EYE_EASE);
    dr_eye_snap = 0;
    dr_eye_world = 1;
    for (oi = 0; oi < norder; oi++) {
        /* One colour per sprite from the lights around it; torches full bright. */
        glide_tint(outdoor ? light_sprite_over(order[oi], sprite_day)
                           : light_sprite_rgb(order[oi]));
        if (noted) {
            const Flat *fl;
            float dx, dz;

            fl = &level->scene.sprites[order[oi]];
            dx = fl->x - cam->x;
            dz = fl->z - cam->z;
            texcache_note((int)fl->slot, df_sqrt(dx * dx + dz * dz));
        }
        draw_flat(cam, &basis, level, &level->scene.sprites[order[oi]]);
    }
    /* The entities, each as the view of it the camera has (docs/entities.md), in daylight's colour. */
    if (dr_any_entities(&level->scene)) {
        /* Their shadows on the floor first, so each stands over its own (docs/sprites.md, Blob shadows). */
        draw_entity_shadows(cam, &basis, level, real_secs);
        glide_tint(outdoor ? sprite_day : light_ambient_rgb());
        draw_entities(cam, &basis, level, noted,outdoor ? sprite_day : light_ambient_rgb());
    }
    glide_sprite_alpha(0);
    if (dr_sprite_point) {
        glide_point_sample(0);
    }
    glide_tint(0xffffffu);
    /* The water's surface, over everything under it (docs/water.md). */
    draw_water_pass(cam, &basis, &level->scene);
    /* See-through entities, a ghost, over everything behind them, the water too (docs/entities.md, See-through). */
    draw_entities_blended(cam, &basis, level);
    prof_end(PROF_SPRITES);
    prof_begin(PROF_PRECIP);
    if (outdoor) {
        float light;

        light = lit ? (dl.ar + dl.ag + dl.ab) * (1.0f / 3.0f) + 0.3f * dl.kg : 1.0f;
        draw_precip(cam, &basis, &w, light + flash, secs);
    }
    prof_end(PROF_PRECIP);
    /* Back before the overlay: a viewer's panel may print a double (a world position). */
    if (dr_fpu_single) {
        df_fpu_restore(fpu_was);
    }
    prof_begin(PROF_OVERLAY);
    draw_light_view(cam, &basis);
    draw_sound_view(cam, &basis, &level->scene);
    draw_sound_voices(cam, &basis);
    draw_use_view(cam, &basis, &level->scene);
    draw_trigger_view(cam, &basis, &level->scene);
    draw_saying();
    if (g_under) {
        g_under();
    }
    hud_draw(cam);
    if (g_extra) {
        g_extra();
    }
    /* Above the game's own overlay (its HUD bar), so the counter is never under it. */
    hud_counter_draw();
    /* A picture drawn above may have left its palette on TMU0 (docs/pictures.md). */
    glide_level_palette();
    shot_note();
    build_legend();
    draw_covers();
    /*
     * Coming through a passage: the new place comes up from black (draw_hold).
     * In real seconds: a page that pauses the game as the place opens (the
     * new game's first message) is under the wash, and on world time the
     * wash never lifted until the page was closed. The game's own fade
     * (draw_set_fade) is the same wash, the darker of the two.
     */
    wash_glass(frame_wash(real_secs));
    prof_end(PROF_OVERLAY);
    /*
     * A streamed world: sharper copies of what was drawn near, after the
     * frame (docs/streaming.md); a place loaded whole, of its entities'
     * pictures (docs/memory.md).
     */
    if (texcache_resident()) {
        prof_begin(PROF_STREAM);
        texcache_stream_service(dr_focal, STREAM_UPLOAD_BYTES);
        prof_end(PROF_STREAM);
    }
    prof_begin(PROF_SWAP);
    glide_swap();
    prof_end(PROF_SWAP);
    prof_end(PROF_FRAME);
    {
        LARGE_INTEGER now;

        frame_time_read(&now);
        prof_frame(now.LowPart, g_ft_freq);
    }
}

static void cover_bar(float x, float y, float w, float h, float r, float g, float b)
{
    DrawVert v[4];
    int i;

    if (w < 1.0f || h < 1.0f) {
        return;
    }
    for (i = 0; i < 4; i++) {
        v[i].oow = 1.0f;
        v[i].ooz = 1.0f;
        v[i].sow = 0.0f;
        v[i].tow = 0.0f;
        v[i].r = r;
        v[i].g = g;
        v[i].b = b;
    }
    v[0].x = x;
    v[0].y = y + h;
    v[1].x = x + w;
    v[1].y = y + h;
    v[2].x = x + w;
    v[2].y = y;
    v[3].x = x;
    v[3].y = y;
    glide_polygon(v, 4);
}

/*
 * The occlusion cells of this frame as a green wash. A model or sprite
 * whose screen box lands only on green, and is behind it, was not
 * drawn. One quad per run of cells in a row, so a wall is a few dozen
 * quads, not one per cell.
 */
static void draw_covers(void)
{
    int i;
    int n;
    float x0, y0, x1, y1;

    if (!scene_cover_draw()) {
        return;
    }
    n = scene_cover_count();
    if (n < 1) {
        return;
    }
    glide_dim(1, 72);
    for (i = 0; i < n; i++) {
        scene_cover_at(i, &x0, &y0, &x1, &y1);
        cover_bar(x0, y0, x1 - x0, y1 - y0, 40.0f, 255.0f, 80.0f);
    }
    glide_dim(0, 0);
}
