#include "engine/gfx/sky.h"
#include "engine/core/log.h"
#include "engine/gfx/glide.h"
#include "engine/gfx/mip.h"
#include "engine/gfx/skybody.h"

/*
 * The picture as the game hands it over, then one tile at a time. Both
 * static: 220 KB and 64 KB, kept for the process, so no heap (the
 * viewers' temp heap dies with each place).
 */
static df_u8 g_pixels[SKY_W * SKY_H];
static df_u8 g_tile[SKY_TILE * SKY_TILE];
static df_u8 g_rgb[768];
static df_u32 g_tiles[SKY_TILES];
static df_u16 g_cap_px[SKY_CAP * SKY_CAP];
static df_u32 g_cap;
/*
 * A copy of the place's Sky, not a pointer into it: the place lives on
 * a viewer's temp heap, and a pointer would outlive it.
 */
static Sky g_sky_copy;
static const Sky *g_sky;
static int g_key = -1;
static int g_ready;
static int g_on = 1;
static int g_hr, g_hg, g_hb;
static int g_zr, g_zg, g_zb;
/*
 * A new picture comes in over frames (sky_update), not in one: its
 * pieces read a part a frame into g_pixels and g_rgb_next (g_part, the
 * next), then a tile a frame sent (g_tile_at), each drawn under the
 * palette of the picture it shows (g_tile_new), then the dome and the
 * horizon's colours. g_next is the key coming, -1 for none. On the 233
 * the whole change was 224 KB of disk and 256 KB to the card in a frame.
 */
static int g_next = -1;
static int g_part;
static int g_tile_at;
static df_u8 g_rgb_next[768];
static df_u8 g_tile_new[SKY_TILES];
/*
 * A sky the game changed to (sky_change) while a picture was coming in:
 * taken once that picture is whole (finish_change). Swapped in at once,
 * the pieces still to read came from the new sky's file and the ones
 * already read from the old one's: a sky of two climates' halves, which
 * stayed until the hour changed, since its key was then the new sky's own.
 */
static Sky g_sky_wait;
static int g_sky_waits;

/* The rows the fog colour is the mean of: the last few above the horizon. */
#define HORIZON_ROWS 6

/*
 * The bodies on the sky (sky_set_body): where each is and its corners,
 * and its picture padded into its room with its palette, kept for the
 * process (static: the viewers' temp heap dies with each place) so every
 * place's sky_prepare sends it again. g_bodies_up when the rooms are on
 * the card, their handles in g_body_tex.
 */
typedef struct BodyState {
    SkyBody at;
    float corners[4][3];
    int placed;
    int have;
    int w;
    int h;
} BodyState;

static BodyState g_body[SKY_BODIES];
static df_u8 g_body_px[SKY_BODIES][SKY_BODY_SIDE * SKY_BODY_SIDE];
static df_u8 g_body_rgb[SKY_BODIES][768];
static df_u32 g_body_tex[SKY_BODIES];
static int g_bodies_up;
/* One body's texels as the card takes them, 1555, for glide_replace. */
static df_u8 g_body_texels[SKY_BODY_SIDE * SKY_BODY_SIDE * 2];

void sky_set_on(int on)
{
    g_on = on ? 1 : 0;
}

int sky_on(void)
{
    return g_on;
}

void sky_reset(void)
{
    int i;

    g_ready = 0;
    g_bodies_up = 0;
    g_sky = 0;
    g_key = -1;
    g_next = -1;
    g_sky_waits = 0;
    for (i = 0; i < SKY_TILES; i++) {
        g_tile_new[i] = 0;
    }
}

int sky_ready(void)
{
    return g_ready;
}

df_u32 sky_tile(int i)
{
    return (i >= 0 && i < SKY_TILES) ? g_tiles[i] : 0;
}

df_u32 sky_cap(void)
{
    return g_cap;
}

static void mean_rows(int y0, int y1, int *r, int *g, int *b);

/* The rows the dome starts from: the top of the picture. */
#define CAP_ROWS 2

static df_u16 pack565(int r, int g, int b)
{
    return (df_u16)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/*
 * g_cap_px from g_pixels: see SKY_CAP. Once a picture, not per frame.
 * Each row of the dome blurs the ring of top-row colours a texel wider
 * on each side than the last, and fades to the zenith mean by row 48:
 * the top row's clouds soften into an even sky overhead. Pulling each
 * column straight to the apex instead drew rays.
 */
#define CAP_FADE 48

static void make_cap(void)
{
    static int ring[SKY_CAP][3];
    static int sum[3 * SKY_CAP + 1][3];
    int zr, zg, zb;
    int u;
    int v;
    int k;

    mean_rows(0, CAP_ROWS, &zr, &zg, &zb);
    for (u = 0; u < SKY_CAP; u++) {
        int acc[3];
        int y;

        acc[0] = acc[1] = acc[2] = 0;
        for (y = 0; y < CAP_ROWS; y++) {
            int x;

            for (x = u * (SKY_W / SKY_CAP); x < (u + 1) * (SKY_W / SKY_CAP); x++) {
                const df_u8 *c;

                c = &g_rgb[g_pixels[y * SKY_W + x] * 3];
                acc[0] += c[0];
                acc[1] += c[1];
                acc[2] += c[2];
            }
        }
        for (k = 0; k < 3; k++) {
            ring[u][k] = acc[k] / (CAP_ROWS * (SKY_W / SKY_CAP));
        }
    }
    /* Running sums round the ring three times, so no window has to wrap. */
    for (k = 0; k < 3; k++) {
        sum[0][k] = 0;
    }
    for (u = 0; u < 3 * SKY_CAP; u++) {
        for (k = 0; k < 3; k++) {
            sum[u + 1][k] = sum[u][k] + ring[u % SKY_CAP][k];
        }
    }
    for (v = 0; v < SKY_CAP; v++) {
        int rad;
        int t;

        rad = 1 + v;
        if (rad > SKY_CAP / 2 - 1) {
            rad = SKY_CAP / 2 - 1;
        }
        /* Smoothstep to the zenith, 0..256. */
        t = v >= CAP_FADE ? 256 : v * 256 / CAP_FADE;
        t = t * t * (768 - 2 * t) / 65536;
        for (u = 0; u < SKY_CAP; u++) {
            int lo;
            int c[3];

            /* The window u - rad .. u + rad, a ring on: lo >= 1, lo + 2 rad + 1 < 3 rings. */
            lo = u - rad + SKY_CAP;
            for (k = 0; k < 3; k++) {
                c[k] = (sum[lo + 2 * rad + 1][k] - sum[lo][k]) / (2 * rad + 1);
            }
            g_cap_px[v * SKY_CAP + u] = pack565(c[0] + (zr - c[0]) * t / 256,
                                                c[1] + (zg - c[1]) * t / 256,
                                                c[2] + (zb - c[2]) * t / 256);
        }
    }
}

const df_u8 *sky_tile_palette(int i)
{
    return i >= 0 && i < SKY_TILES && g_tile_new[i] ? g_rgb_next : g_rgb;
}

const df_u8 *sky_palette(void)
{
    return g_rgb;
}

void sky_horizon(int *r, int *g, int *b)
{
    *r = g_hr;
    *g = g_hg;
    *b = g_hb;
}

void sky_zenith(int *r, int *g, int *b)
{
    *r = g_zr;
    *g = g_zg;
    *b = g_zb;
}

/* Tile i of g_pixels into g_tile: 256 columns, the horizon row repeated below. */
static void cut_tile(int i)
{
    int y;

    for (y = 0; y < SKY_TILE; y++) {
        const df_u8 *src;
        df_u8 *dst;
        int x;

        src = &g_pixels[(y < SKY_H ? y : SKY_H - 1) * SKY_W + i * SKY_TILE];
        dst = &g_tile[y * SKY_TILE];
        for (x = 0; x < SKY_TILE; x++) {
            dst[x] = src[x];
        }
    }
}

static void mean_rows(int y0, int y1, int *r, int *g, int *b)
{
    df_u32 sr;
    df_u32 sg;
    df_u32 sb;
    df_u32 n;
    int y;

    sr = 0;
    sg = 0;
    sb = 0;
    for (y = y0; y < y1; y++) {
        int x;

        for (x = 0; x < SKY_W; x++) {
            const df_u8 *c;

            c = &g_rgb[g_pixels[y * SKY_W + x] * 3];
            sr += c[0];
            sg += c[1];
            sb += c[2];
        }
    }
    n = (df_u32)(y1 - y0) * (df_u32)SKY_W;
    *r = (int)(sr / n);
    *g = (int)(sg / n);
    *b = (int)(sb / n);
}

/* Read key's picture and work out its colours. 0 when the game could not. */
static int load_key(int key)
{
    if (!g_sky || !g_sky->read || !g_sky->read(g_sky, key, g_pixels, g_rgb)) {
        log_print(LOG_WARN, "sky: picture %d could not be read", key);
        return 0;
    }
    mean_rows(SKY_H - HORIZON_ROWS, SKY_H, &g_hr, &g_hg, &g_hb);
    mean_rows(0, 1, &g_zr, &g_zg, &g_zb);
    return 1;
}

/* A palette of 768 bytes as the three channels mip_build and glide_upload take. */
static void split_palette(const df_u8 *rgb, df_u8 *pr, df_u8 *pg, df_u8 *pb)
{
    int i;

    for (i = 0; i < 256; i++) {
        pr[i] = rgb[i * 3];
        pg[i] = rgb[i * 3 + 1];
        pb[i] = rgb[i * 3 + 2];
    }
}

/*
 * Every body's room on the card, its picture in it (clear when it has
 * none), right after the sky's tiles: 4 x 8 KB before the place's
 * pictures. No room: the sky draws without its bodies.
 */
static void bodies_prepare(void)
{
    static df_u8 pr[256], pg[256], pb[256];
    int i;

    for (i = 0; i < SKY_BODIES; i++) {
        split_palette(g_body_rgb[i], pr, pg, pb);
        if (!glide_upload(g_body_px[i], SKY_BODY_SIDE, 1, 0, 0, pr, pg, pb, &g_body_tex[i])) {
            log_text(LOG_WARN, "sky: no room on the card for the bodies on the sky");
            return;
        }
    }
    g_bodies_up = 1;
}

int sky_body_picture(int slot, const df_u8 *pixels, int w, int h, const df_u8 *rgb)
{
    static df_u8 pr[256], pg[256], pb[256];
    int i;

    if (slot < 0 || slot >= SKY_BODIES || !rgb || !sky_body_pad(pixels, w, h, g_body_px[slot])) {
        return 0;
    }
    for (i = 0; i < 768; i++) {
        g_body_rgb[slot][i] = rgb[i];
    }
    g_body[slot].have = 1;
    g_body[slot].w = w;
    g_body[slot].h = h;
    /* On the card now: the same room, new texels (one 8 KB send, when the game changes the picture). */
    if (g_bodies_up) {
        split_palette(rgb, pr, pg, pb);
        if (mip_build(g_body_px[slot], SKY_BODY_SIDE, 1, 0, 0, pr, pg, pb, g_body_texels)) {
            glide_replace(g_body_tex[slot], g_body_texels);
        }
    }
    return 1;
}

void sky_set_body(int slot, const SkyBody *b)
{
    if (slot < 0 || slot >= SKY_BODIES) {
        return;
    }
    if (!b) {
        g_body[slot].placed = 0;
        return;
    }
    g_body[slot].at = *b;
    sky_body_corners(b, g_body[slot].corners);
    g_body[slot].placed = 1;
}

void sky_clear_bodies(void)
{
    int i;
    int k;

    for (i = 0; i < SKY_BODIES; i++) {
        g_body[i].placed = 0;
        g_body[i].have = 0;
        for (k = 0; k < SKY_BODY_SIDE * SKY_BODY_SIDE; k++) {
            g_body_px[i][k] = 0;
        }
    }
}

int sky_body(int slot, df_u32 *tex, float corners[4][3], int *w, int *h, df_u32 *tint, int *alpha)
{
    const BodyState *bs;
    int k;

    if (slot < 0 || slot >= SKY_BODIES || !g_bodies_up) {
        return 0;
    }
    bs = &g_body[slot];
    if (!bs->placed || !bs->have || bs->at.alpha < 1) {
        return 0;
    }
    *tex = g_body_tex[slot];
    for (k = 0; k < 4; k++) {
        corners[k][0] = bs->corners[k][0];
        corners[k][1] = bs->corners[k][1];
        corners[k][2] = bs->corners[k][2];
    }
    *w = bs->w;
    *h = bs->h;
    *tint = bs->at.tint & 0xffffffu;
    *alpha = bs->at.alpha > 255 ? 255 : bs->at.alpha;
    return 1;
}

int sky_prepare(const Sky *sky, float minute, int weather)
{
    int i;
    int key;

    sky_reset();
    if (!sky || !sky->pick || !sky->read) {
        return 1;
    }
    g_sky_copy = *sky;
    g_sky = &g_sky_copy;
    key = g_sky->pick(g_sky, minute, weather);
    if (!load_key(key)) {
        g_sky = 0;
        return 1;
    }
    for (i = 0; i < SKY_TILES; i++) {
        cut_tile(i);
        if (!glide_upload_p8(g_tile, SKY_TILE, &g_tiles[i])) {
            log_text(LOG_WARN, "sky: no room for the sky on the card");
            g_sky = 0;
            return 0;
        }
    }
    make_cap();
    if (!glide_upload_565(g_cap_px, SKY_CAP, &g_cap)) {
        log_text(LOG_WARN, "sky: no room for the sky on the card");
        g_sky = 0;
        return 0;
    }
    g_key = key;
    g_ready = 1;
    bodies_prepare();
    return 1;
}

void sky_change(const Sky *sky)
{
    if (!g_ready || !sky || !sky->pick || !sky->read) {
        return;
    }
    /* A picture is coming in: it ends under the sky it began with, then this one is read (g_sky_wait). */
    if (g_next >= 0) {
        g_sky_wait = *sky;
        g_sky_waits = 1;
        return;
    }
    g_sky_copy = *sky;
    g_sky = &g_sky_copy;
    /* No key is -1: the next update reads the new sky's picture whatever its key. */
    g_key = -1;
}

/* Every tile sent: the new picture's palette is the sky's, and its dome and colours follow. */
static void finish_change(void)
{
    int i;

    for (i = 0; i < 768; i++) {
        g_rgb[i] = g_rgb_next[i];
    }
    for (i = 0; i < SKY_TILES; i++) {
        g_tile_new[i] = 0;
    }
    mean_rows(SKY_H - HORIZON_ROWS, SKY_H, &g_hr, &g_hg, &g_hb);
    mean_rows(0, 1, &g_zr, &g_zg, &g_zb);
    /* RGB 565, little-endian as Glide reads it, as df_u16 already is on x86. */
    make_cap();
    glide_replace(g_cap, (const df_u8 *)g_cap_px);
    g_key = g_next;
    g_next = -1;
    /* The sky the game changed to meanwhile: read from the next update on, whatever its key. */
    if (g_sky_waits) {
        g_sky_waits = 0;
        g_sky_copy = g_sky_wait;
        g_sky = &g_sky_copy;
        g_key = -1;
    }
}

void sky_update(float minute, int weather)
{
    int key;
    int r;

    if (!g_ready || !g_sky) {
        return;
    }
    if (g_next < 0) {
        key = g_sky->pick(g_sky, minute, weather);
        if (key == g_key) {
            return;
        }
        /* A change runs to its end before the next is asked: its tiles are half one picture. */
        g_next = key;
        g_part = 0;
        g_tile_at = -1;
    }
    if (g_tile_at < 0) {
        /* Reading: one piece a frame; a game with no pieces is read at once. */
        if (g_sky->read_part) {
            r = g_sky->read_part(g_sky, g_next, g_part++, g_pixels, g_rgb_next);
        } else {
            r = g_sky->read(g_sky, g_next, g_pixels, g_rgb_next) ? 0 : -1;
        }
        if (r < 0) {
            /* Marked as had: a picture that fails is not read again every frame. */
            log_print(LOG_WARN, "sky: picture %d could not be read", g_next);
            g_key = g_next;
            g_next = -1;
            /* A failed read ends the change too: the sky waiting behind it is taken. */
            if (g_sky_waits) {
                g_sky_waits = 0;
                g_sky_copy = g_sky_wait;
                g_sky = &g_sky_copy;
                g_key = -1;
            }
            return;
        }
        if (r == 0) {
            g_tile_at = 0;
        }
        return;
    }
    if (g_tile_at < SKY_TILES) {
        cut_tile(g_tile_at);
        glide_replace(g_tiles[g_tile_at], g_tile);
        g_tile_new[g_tile_at] = 1;
        g_tile_at++;
        return;
    }
    finish_change();
}
