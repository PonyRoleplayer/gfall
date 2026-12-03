#include "game/dagger/play/moonsky.h"
#include "game/dagger/play/state.h"
#include "game/dagger/tables/moons.h"
#include "game/dagger/formats/cif.h"
#include "game/dagger/formats/img.h"
#include "engine/gfx/sky.h"
#include "engine/scene/weather.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/core/log.h"

/*
 * A moon's size on the screen: classic draws the CFA's own pixels on a
 * 320 x 200 screen. Our view is wider, so a pixel of the picture is an
 * angle: a quarter turn across the 320 columns of the original's view.
 */
#define MOON_ARC_PER_PIXEL 0.0049f
/* Masser's art is blue-white; the lore says red. A tint times the picture reddens it (a blue-white 0.8 0.85 1.0 comes out 0.8 0.39 0.31), Secunda stays as drawn. */
#define MASSER_TINT 0xff6650u
#define SECUNDA_TINT 0xffffffu
/* The lore: Masser is \"well over twice\" Secunda's size; the art is 1.6 times. Masser is drawn this many times Secunda's width, its own shape. */
#define MASSER_SIZE_RATIO 2.0f
#define MOON_FULL_ALPHA 255

/*
 * Where each moon's picture goes: one body slot each. The frame last given is
 * kept to send again only when it changes.
 */
typedef struct MoonSlot {
    CfaPicture art;
    int frame;
} MoonSlot;

static MoonSlot g_moon[MOON_COUNT];
static df_u8 g_rgb[768];
/* 0 not tried, 1 loaded, -1 the files did not read. The heap the pictures were read into, to know when it is gone. */
static int g_state;
static df_u32 g_epoch;
/* Whether the place has a sky (moonsky_place): MOON_PLACE_UNKNOWN until a place says, and then the pictures are read when night first asks, as before. */
enum { MOON_PLACE_UNKNOWN = -1, MOON_PLACE_NO_SKY, MOON_PLACE_SKY };
static int g_place = MOON_PLACE_UNKNOWN;
/* Where each moon stands, kept for the game minute it was worked out for: its direction moves once a minute, and a frame is a twentieth of a second. */
static struct { unsigned long minute; int known; float yaw, pitch; } g_at[MOON_COUNT];

static int moons_load(void)
{
    int m;

    for (m = 0; m < MOON_COUNT; m++) {
        g_moon[m].frame = -1;
        if (!cfa_load(moon_file(m), &g_moon[m].art) || g_moon[m].art.frames < MOON_FRAMES) { return 0; }
    }
    return img_art_palette(g_rgb);
}

/* 1 when the moons' pictures are in memory, reading them the first time or after their heap died. */
static int moons_ready(void)
{
    if (g_state == 1 && g_epoch == mem_epoch()) { return 1; }
    if (g_state < 0) { return 0; }
    g_state = moons_load() ? 1 : -1;
    g_epoch = mem_epoch();
    return g_state == 1;
}

/*
 * The night pictures paint a treeline and hills along their bottom rows, and the engine draws a moon over the
 * picture with no depth, so a low moon would hang in front of them. The highest painted land of NITE00..03 is
 * 0.4414 rad above the horizon (NITE03; the engine measured the rows); a moon's bottom edge stays above this
 * and fades in over the next MOON_RISE_FADE radians.
 */
#define MOON_RIDGE 0.45f
#define MOON_RISE_FADE 0.1f

/* How far a moon shows: nothing while its bottom edge is under the painted land, full once it clears it. */
static int rise_alpha(float pitch, float half)
{
    float f = (pitch-half-MOON_RIDGE)/MOON_RISE_FADE;

    if (f <= 0) { return 0; }
    if (f >= 1) { return MOON_FULL_ALPHA; }
    return df_iround(f*(float)MOON_FULL_ALPHA);
}

/* The weather lets the moons show, blended across a change: what it was, then what it is. */
static float sky_visible(const Weather *w)
{
    float was = moon_sky_open(1,w->from) ? 1.0f : 0.0f;
    float now = moon_sky_open(1,w->kind) ? 1.0f : 0.0f;

    return was+(now-was)*w->blend;
}

/* A moon's way through the sky at minutes, kept for the minute: yaw and pitch. */
static void moon_at(int m, unsigned long minutes)
{
    float dir[3], flat;

    if (g_at[m].known && g_at[m].minute == minutes) { return; }
    moon_direction(m,minutes,dir);
    flat = df_sqrt(dir[0]*dir[0]+dir[2]*dir[2]);
    g_at[m].yaw = df_atan2(dir[0],dir[2]);
    g_at[m].pitch = df_atan2(dir[1],flat);
    g_at[m].minute = minutes; g_at[m].known = 1;
}

float moonsky_light(unsigned long minutes, float *masser)
{
    static const float weight[MOON_COUNT] = { MOON_LIGHT_SECUNDA, MOON_LIGHT_MASSER };
    Weather w;
    float lit[MOON_COUNT], sum = 0.0f, open;
    unsigned long day = minutes/MINUTES_PER_DAY;
    int m;

    weather_state(&w);
    open = sky_visible(&w);
    for (m = 0; m < MOON_COUNT; m++) {
        int phase = moon_phase(m,day), from_new = phase - MOON_PHASE_NEW;
        /* The picture's own half height, as the sky places it: Secunda's art at its pixels, Masser at its ratio; without the art, the ridge alone. */
        float half = 0.0f;

        if (from_new < 0) { from_new = -from_new; }
        if (g_state == 1) {
            const CfaPicture *art = &g_moon[m].art;
            float scale = m == MOON_MASSER ? MASSER_SIZE_RATIO*(float)g_moon[MOON_SECUNDA].art.width/(float)art->width : 1.0f;

            half = (float)art->height*scale*MOON_ARC_PER_PIXEL*0.5f;
        }
        moon_at(m,minutes);
        lit[m] = weight[m]*(float)from_new/(float)MOON_PHASE_NEW*(float)rise_alpha(g_at[m].pitch,half)/(float)MOON_FULL_ALPHA*open;
        sum += lit[m];
    }
    if (masser) { *masser = sum > 0.0f ? lit[MOON_MASSER]/sum : 0.0f; }
    return sum;
}

/* A phase's word on the Status box. */
static const char *phase_word(int phase)
{
    if (phase == MOON_PHASE_FULL) { return "full"; }
    if (phase == MOON_PHASE_NEW) { return "new"; }
    return phase < MOON_PHASE_NEW ? "waning" : "waxing";
}

int moonsky_status(char *dst, int cap, unsigned long minutes)
{
    unsigned long day = minutes/MINUTES_PER_DAY;

    if (cap <= 0) { return 0; }
    return log_format(dst, cap, "Masser is %s, Secunda %s.", phase_word(moon_phase(MOON_MASSER, day)), phase_word(moon_phase(MOON_SECUNDA, day)));
}

void moonsky_place(int sky)
{
    g_place = sky ? MOON_PLACE_SKY : MOON_PLACE_NO_SKY;
    /* Under the loading screen: the two pictures read in the frame night fell were a hitch (two files, 0.18 ms on the host, 10 to 20 ms of the 233 and the disk). */
    if (sky) { (void)moons_ready(); }
}

void moonsky_frame(unsigned long minutes)
{
    Weather w;
    SkyBody body;
    float open;
    unsigned long day;
    int m, frame, hour;

    hour = (int)(minutes % MINUTES_PER_DAY);
    if ((hour >= DAWN_MINUTE && hour < DUSK_MINUTE) || g_place == MOON_PLACE_NO_SKY) {
        /* By day none shows (FALL.EXE draws the day sky and returns); nor in a place with no sky, where nothing is read for them. */
        for (m = 0; m < MOON_COUNT; m++) { sky_set_body(m,0); }
        return;
    }
    if (!moons_ready()) { return; }
    weather_state(&w);
    open = sky_visible(&w);
    day = minutes/MINUTES_PER_DAY;
    for (m = 0; m < MOON_COUNT; m++) {
        const CfaPicture *art = &g_moon[m].art;
        float half, scale;

        frame = moon_frame(moon_phase(m,day));
        if (frame != g_moon[m].frame) {
            sky_body_picture(m,art->pixels+frame*art->width*art->height,art->width,art->height,g_rgb);
            g_moon[m].frame = frame;
        }
        moon_at(m,minutes);
        body.yaw = g_at[m].yaw;
        body.pitch = g_at[m].pitch;
        /* A pixel's angle, times how many pixels the moon is drawn across: Masser's width is a ratio of Secunda's art, its height keeps its picture's shape. */
        scale = m == MOON_MASSER ? MASSER_SIZE_RATIO*(float)g_moon[MOON_SECUNDA].art.width/(float)art->width : 1.0f;
        body.width = (float)art->width*scale*MOON_ARC_PER_PIXEL;
        body.height = (float)art->height*scale*MOON_ARC_PER_PIXEL;
        body.tint = m == MOON_MASSER ? MASSER_TINT : SECUNDA_TINT;
        half = body.height*0.5f;
        body.alpha = df_iround((float)rise_alpha(body.pitch,half)*open);
        sky_set_body(m,body.alpha > 0 ? &body : 0);
    }
}
