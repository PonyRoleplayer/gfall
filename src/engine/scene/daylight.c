#include "engine/scene/daylight.h"
#include "engine/scene/clock.h"

/*
 * See daylight.h and docs/daylight.md. Runs once a frame (a dozen
 * interpolations and two sines), not per face.
 */

/*
 * The colours through the day, one row per moment: minute, ambient
 * r g b, key r g b, lamps. Between rows they blend in a straight line;
 * the last row runs into the first across midnight. The key is the sun
 * from SUN_UP to SUN_DOWN and the moon the rest of the night; at both
 * switches its colour is almost nothing, so nothing jumps.
 *
 * Noon is a white sun on a blue-grey ambient: a wall that faces the sun
 * is its texture as painted, one that faces away about half of it. The
 * low sun is orange on a duller ambient, so an hour after dawn the east
 * fronts of a street burn while the street is still in shade. Night is
 * a cold blue: the moon gives the faces it reaches a little more.
 */
#define ROWS 15
static const float g_rows[ROWS][8] = {
    {    0.0f, 0.18f, 0.20f, 0.32f, 0.20f, 0.23f, 0.34f, 1.0f },
    {  270.0f, 0.18f, 0.20f, 0.32f, 0.20f, 0.23f, 0.34f, 1.0f },
    {  330.0f, 0.22f, 0.21f, 0.32f, 0.04f, 0.04f, 0.06f, 1.0f },
    {  360.0f, 0.30f, 0.26f, 0.34f, 0.22f, 0.10f, 0.04f, 0.7f },
    {  405.0f, 0.38f, 0.33f, 0.40f, 0.95f, 0.55f, 0.30f, 0.0f },
    {  480.0f, 0.45f, 0.45f, 0.53f, 0.95f, 0.80f, 0.62f, 0.0f },
    {  600.0f, 0.50f, 0.53f, 0.62f, 0.95f, 0.92f, 0.84f, 0.0f },
    {  720.0f, 0.52f, 0.55f, 0.64f, 0.96f, 0.94f, 0.88f, 0.0f },
    {  840.0f, 0.50f, 0.53f, 0.62f, 0.95f, 0.92f, 0.84f, 0.0f },
    {  960.0f, 0.45f, 0.44f, 0.52f, 0.95f, 0.78f, 0.58f, 0.0f },
    { 1035.0f, 0.38f, 0.32f, 0.38f, 1.00f, 0.55f, 0.28f, 0.0f },
    { 1080.0f, 0.30f, 0.25f, 0.34f, 0.25f, 0.10f, 0.05f, 0.6f },
    { 1110.0f, 0.22f, 0.21f, 0.32f, 0.04f, 0.04f, 0.06f, 1.0f },
    { 1170.0f, 0.18f, 0.20f, 0.32f, 0.20f, 0.23f, 0.34f, 1.0f },
    { 1440.0f, 0.18f, 0.20f, 0.32f, 0.20f, 0.23f, 0.34f, 1.0f },
};

/* The sun is the key from a quarter hour before six to a quarter after eighteen. */
#define SUN_UP 345.0f
#define SUN_DOWN 1095.0f
/*
 * Each body runs along a circle from east to west through the south,
 * tipped from the zenith by this many degrees' sine and cosine: the sun
 * 30, a noon height of 60; the moon 40, lower.
 */
#define SUN_TILT_S 0.5f
#define SUN_TILT_C 0.866f
#define MOON_TILT_S 0.643f
#define MOON_TILT_C 0.766f
#define PI 3.14159265f

static int g_on = 1;

void daylight_set_on(int on)
{
    g_on = on ? 1 : 0;
}

int daylight_on(void)
{
    return g_on;
}

static float clamp01(float v)
{
    if (v < 0.0f) {
        return 0.0f;
    }
    if (v > 1.0f) {
        return 1.0f;
    }
    return v;
}

void daylight_at(float minute, Daylight *out)
{
    const float *a;
    const float *b;
    float t;
    float ang;
    int i;

    while (minute >= 1440.0f) {
        minute -= 1440.0f;
    }
    while (minute < 0.0f) {
        minute += 1440.0f;
    }
    i = 0;
    while (i < ROWS - 2 && g_rows[i + 1][0] <= minute) {
        i++;
    }
    a = g_rows[i];
    b = g_rows[i + 1];
    t = (minute - a[0]) / (b[0] - a[0]);
    t = clamp01(t);
    out->ar = a[1] + (b[1] - a[1]) * t;
    out->ag = a[2] + (b[2] - a[2]) * t;
    out->ab = a[3] + (b[3] - a[3]) * t;
    out->kr = a[4] + (b[4] - a[4]) * t;
    out->kg = a[5] + (b[5] - a[5]) * t;
    out->kb = a[6] + (b[6] - a[6]) * t;
    out->lamps = a[7] + (b[7] - a[7]) * t;
    out->sun = minute >= SUN_UP && minute < SUN_DOWN;
    if (out->sun) {
        /* 0 at six in the east, half a turn at eighteen in the west. */
        ang = (minute - 360.0f) * (PI / 720.0f);
        out->kx = df_cos(ang);
        out->ky = df_sin(ang) * SUN_TILT_C;
        out->kz = -df_sin(ang) * SUN_TILT_S;
    } else {
        /* The moon rises at eighteen and sets at six. */
        ang = minute - 1080.0f;
        if (ang < 0.0f) {
            ang += 1440.0f;
        }
        ang *= PI / 720.0f;
        out->kx = df_cos(ang);
        out->ky = df_sin(ang) * MOON_TILT_C;
        out->kz = -df_sin(ang) * MOON_TILT_S;
    }
}

/*
 * At most 254: pure white is the tint that switches glidedraw.c's colour
 * combine back to the plain texture, and a face that turned it on and
 * off would cost two combine changes. 254 of 255 is not visible.
 */
static df_u32 pack(float r, float g, float b)
{
    int ir;
    int ig;
    int ib;

    ir = df_iround(clamp01(r) * 254.0f);
    ig = df_iround(clamp01(g) * 254.0f);
    ib = df_iround(clamp01(b) * 254.0f);
    return ((df_u32)ir << 16) | ((df_u32)ig << 8) | (df_u32)ib;
}

void daylight_table(const Daylight *dl, df_u32 *table)
{
    int i;

    for (i = 0; i <= DAYLIGHT_STEPS; i++) {
        float f;

        f = (float)i * (1.0f / (float)DAYLIGHT_STEPS);
        table[i] = pack(dl->ar + dl->kr * f, dl->ag + dl->kg * f, dl->ab + dl->kb * f);
    }
}

df_u32 daylight_sprite(const Daylight *dl, float fx, float fz)
{
    float d;
    float f;

    /* The flat faces back along the view: its normal is -(fx, 0, fz). */
    d = -(fx * dl->kx + fz * dl->kz);
    f = clamp01(0.5f + 0.5f * d);
    /* A high sun lights a standing flat less than a low one in front of it. */
    f *= 0.55f + 0.45f * clamp01(1.0f - dl->ky);
    return pack(dl->ar + dl->kr * f, dl->ag + dl->kg * f, dl->ab + dl->kb * f);
}

/*
 * A game's tint (daylight.h, docs/daylight.md, A game's tint). The game
 * sets a target; the tint shown eases from where it was toward it. Each
 * is kept as floats: the three layers by day and at night, how much the
 * fog takes a colour of its own (0..1, so it eases in and out), and that
 * colour by day and at night, 0..255. Once a frame, never per face.
 */
typedef struct TintNow {
    float day[DAYLIGHT_LAYERS][3];
    float night[DAYLIGHT_LAYERS][3];
    float own;
    float fog_day[3];
    float fog_night[3];
} TintNow;

/* A sky channel's top: the constant colour's 0..255. */
#define TINT_SKY_FULL 255.0f

static TintNow g_tint_from;
static TintNow g_tint_to;
static TintNow g_tint_now;
/* How far from g_tint_from to g_tint_to, 0..1; 1 when nothing eases. */
static float g_tint_t = 1.0f;
/* The ease's length in its unit, and where it began: the seconds so far, or the clock's day and minute. */
static float g_tint_len;
static int g_tint_unit;
static float g_tint_secs;
static int g_tint_day;
static float g_tint_minute;
/* 1 while g_tint_now is not none or an ease runs: 0 keeps every frame exactly as untinted. */
static int g_tint_on;

static void tint_clear(TintNow *t)
{
    int l;
    int c;

    for (l = 0; l < DAYLIGHT_LAYERS; l++) {
        for (c = 0; c < 3; c++) {
            t->day[l][c] = 1.0f;
            t->night[l][c] = 1.0f;
        }
    }
    t->own = 0.0f;
    for (c = 0; c < 3; c++) {
        t->fog_day[c] = 0.0f;
        t->fog_night[c] = 0.0f;
    }
}

static int tint_is_none(const TintNow *t)
{
    int l;
    int c;

    if (t->own > 0.0f) {
        return 0;
    }
    for (l = 0; l < DAYLIGHT_LAYERS; l++) {
        for (c = 0; c < 3; c++) {
            if (t->day[l][c] != 1.0f || t->night[l][c] != 1.0f) {
                return 0;
            }
        }
    }
    return 1;
}

static float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

/* g_tint_now at g_tint_t of the way. A fog colour only one end has is that end's while its share eases. */
static void tint_blend(void)
{
    const TintNow *a;
    const TintNow *b;
    float t;
    int l;
    int c;

    /* At the end exactly the target: a mix to 1 can stop a rounding short of it, and none must be none. */
    if (g_tint_t >= 1.0f) {
        g_tint_now = g_tint_to;
        g_tint_on = !tint_is_none(&g_tint_now);
        return;
    }
    a = &g_tint_from;
    b = &g_tint_to;
    t = g_tint_t;
    for (l = 0; l < DAYLIGHT_LAYERS; l++) {
        for (c = 0; c < 3; c++) {
            g_tint_now.day[l][c] = mix(a->day[l][c], b->day[l][c], t);
            g_tint_now.night[l][c] = mix(a->night[l][c], b->night[l][c], t);
        }
    }
    g_tint_now.own = mix(a->own, b->own, t);
    for (c = 0; c < 3; c++) {
        if (a->own > 0.0f && b->own > 0.0f) {
            g_tint_now.fog_day[c] = mix(a->fog_day[c], b->fog_day[c], t);
            g_tint_now.fog_night[c] = mix(a->fog_night[c], b->fog_night[c], t);
        } else if (b->own > 0.0f) {
            g_tint_now.fog_day[c] = b->fog_day[c];
            g_tint_now.fog_night[c] = b->fog_night[c];
        } else {
            g_tint_now.fog_day[c] = a->fog_day[c];
            g_tint_now.fog_night[c] = a->fog_night[c];
        }
    }
    g_tint_on = 1;
}

void daylight_tint_none(DaylightTint *out)
{
    int l;
    int c;

    for (l = 0; l < DAYLIGHT_LAYERS; l++) {
        for (c = 0; c < 3; c++) {
            out->day[l][c] = 1.0f;
            out->night[l][c] = 1.0f;
        }
    }
    out->fog_own = 0;
    for (c = 0; c < 3; c++) {
        out->fog_day[c] = 0;
        out->fog_night[c] = 0;
    }
}

/* A layer's multiplier held to what it can show: the land up to DAYLIGHT_TINT_LAND_MOST (the faces' table clamps each entry), the sky and the fog to 1 (the card's constant colour, the horizon's bytes). */
static float tint_limit(int layer, float v)
{
    if (layer != DAYLIGHT_LAND) {
        return clamp01(v);
    }
    if (v < 0.0f) {
        return 0.0f;
    }
    return v > DAYLIGHT_TINT_LAND_MOST ? DAYLIGHT_TINT_LAND_MOST : v;
}

void daylight_set_tint(const DaylightTint *tint, float ease, int unit)
{
    int l;
    int c;

    /* The first call: nothing was set, so the tint shown is none. */
    if (!g_tint_on && g_tint_t >= 1.0f) {
        tint_clear(&g_tint_now);
    }
    g_tint_from = g_tint_now;
    tint_clear(&g_tint_to);
    if (tint) {
        for (l = 0; l < DAYLIGHT_LAYERS; l++) {
            for (c = 0; c < 3; c++) {
                g_tint_to.day[l][c] = tint_limit(l, tint->day[l][c]);
                g_tint_to.night[l][c] = tint_limit(l, tint->night[l][c]);
            }
        }
        g_tint_to.own = tint->fog_own ? 1.0f : 0.0f;
        for (c = 0; c < 3; c++) {
            g_tint_to.fog_day[c] = (float)tint->fog_day[c];
            g_tint_to.fog_night[c] = (float)tint->fog_night[c];
        }
    }
    g_tint_len = ease;
    g_tint_unit = unit;
    g_tint_secs = 0.0f;
    g_tint_day = 0;
    g_tint_minute = -1.0f;
    g_tint_t = ease > 0.0f ? 0.0f : 1.0f;
    tint_blend();
}

int daylight_tinted(void)
{
    return g_tint_on;
}

void daylight_tint_step(float secs, int day, float minute)
{
    float done;

    if (g_tint_t >= 1.0f) {
        return;
    }
    if (g_tint_unit == DAYLIGHT_EASE_MINUTES) {
        /* The clock at the first step after the change is where it starts: the set may come before any frame. */
        if (g_tint_minute < 0.0f) {
            g_tint_day = day;
            g_tint_minute = minute;
        }
        /* Days and minutes apart, so a late date keeps its minutes exact in a float. */
        done = (float)(day - g_tint_day) * CLOCK_DAY + (minute - g_tint_minute);
        /* The clock went back (a save loaded): the ease is over, not stuck. */
        if (done < 0.0f) {
            done = g_tint_len;
        }
    } else {
        g_tint_secs += secs > 0.0f ? secs : 0.0f;
        done = g_tint_secs;
    }
    g_tint_t = clamp01(done / g_tint_len);
    tint_blend();
}

/* A layer's multiplier for channel c at lamps: day to night. */
static float tint_at(int layer, int c, float lamps)
{
    return mix(g_tint_now.day[layer][c], g_tint_now.night[layer][c], clamp01(lamps));
}

void daylight_tint_light(Daylight *dl)
{
    float r;
    float g;
    float b;

    if (!g_tint_on) {
        return;
    }
    r = tint_at(DAYLIGHT_LAND, 0, dl->lamps);
    g = tint_at(DAYLIGHT_LAND, 1, dl->lamps);
    b = tint_at(DAYLIGHT_LAND, 2, dl->lamps);
    /* A face is ambient + key * f per channel, so the two scaled scale every entry of the table. */
    dl->ar *= r;
    dl->ag *= g;
    dl->ab *= b;
    dl->kr *= r;
    dl->kg *= g;
    dl->kb *= b;
}

df_u32 daylight_tint_sky(float lamps)
{
    df_u32 rgb;
    int c;

    if (!g_tint_on) {
        return 0xffffffu;
    }
    rgb = 0;
    for (c = 0; c < 3; c++) {
        rgb = (rgb << 8) | (df_u32)df_iround(tint_at(DAYLIGHT_SKY, c, lamps) * TINT_SKY_FULL);
    }
    return rgb;
}

void daylight_tint_fog(float lamps, float sky, int *r, int *g, int *b)
{
    int *out[3];
    int c;

    if (!g_tint_on) {
        return;
    }
    out[0] = r;
    out[1] = g;
    out[2] = b;
    lamps = clamp01(lamps);
    sky = clamp01(sky);
    for (c = 0; c < 3; c++) {
        float horizon;
        float fog;

        horizon = (float)*out[c];
        fog = horizon * tint_at(DAYLIGHT_FOG, c, lamps);
        fog = mix(fog, mix(g_tint_now.fog_day[c], g_tint_now.fog_night[c], lamps), g_tint_now.own);
        fog = mix(fog, horizon * tint_at(DAYLIGHT_SKY, c, lamps), sky);
        *out[c] = df_iround(fog);
    }
}
