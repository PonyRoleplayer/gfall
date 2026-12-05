#ifndef DF_H
#define DF_H

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/*
 * Engine integers and x87 helpers. unsigned int is 32 bits on the Win32
 * exe and on the host. Names stay short because every file uses them.
 */

typedef unsigned int df_u32;
typedef int df_i32;
typedef unsigned short df_u16;
typedef short df_i16;
typedef unsigned char df_u8;

/*
 * The view: the size of the screen the card draws, in pixels, set once
 * when Glide opens its mode (glide_open, gfx_set_mode) and 640 x 480
 * until then. df_view_w() and df_view_h() read it, df_view_cx() and
 * df_view_cy() its centre as floats: each a read, no call, so per-vertex
 * code pays nothing for it. Only df_set_view writes it (core/view.c).
 * A static buffer sized by the view takes DF_VIEW_MAX_W x DF_VIEW_MAX_H,
 * the largest mode (800 x 600, a Voodoo 1 with 4 MB of frame buffer).
 */
#define DF_VIEW_MAX_W 800
#define DF_VIEW_MAX_H 600
extern int df_view_size[2];
extern float df_view_centre[2];
#define df_view_w() (df_view_size[0])
#define df_view_h() (df_view_size[1])
#define df_view_cx() (df_view_centre[0])
#define df_view_cy() (df_view_centre[1])
/* The view is w x h from now on: Glide opened that mode. Sizes past the largest are refused. */
void df_set_view(int w, int h);
/*
 * The old names, for the game's and the viewers' code until it moves to
 * the calls above: the view's size, read now, no longer constants.
 */
#define DF_VIEW_W df_view_w()
#define DF_VIEW_H df_view_h()
#define DF_FOCAL 400.0f
#define DF_NEAR 4.0f
/* Fog is solid at DF_FOG_FAR. The default clip is a little farther. */
#define DF_FOG_NEAR 280.0f
#define DF_FOG_FAR 1100.0f
#define DF_FAR 1400.0f
/* gfx_set_far will not go past this. The Z-buffer's ooz, 65535 * DF_NEAR / z, is 16 here. */
#define DF_FAR_MAX 16384.0f
#define DF_TAU 6.28318530718f

static df_u16 df_ru16(const df_u8 *p)
{
    return (df_u16)(p[0] | (p[1] << 8));
}

static df_i16 df_ri16(const df_u8 *p)
{
    return (df_i16)df_ru16(p);
}

static df_u32 df_ru32(const df_u8 *p)
{
    return (df_u32)p[0]
        | ((df_u32)p[1] << 8)
        | ((df_u32)p[2] << 16)
        | ((df_u32)p[3] << 24);
}

static df_i32 df_ri32(const df_u8 *p)
{
    return (df_i32)df_ru32(p);
}

static int df_eq(const char *a, const char *b)
{
    int i;

    i = 0;
    while (a[i] && a[i] == b[i]) {
        i++;
    }
    return a[i] == b[i];
}

/* Knuth's multiplicative hash: a number times DF_HASH_MIX (2^32 over the golden ratio) spreads its bits, the high ones (from DF_HASH_SHIFT up) the best mixed. A seed made of a place's numbers, a
 * pick that must be the same each time without a stream. */
#define DF_HASH_MIX 2654435761u
#define DF_HASH_SHIFT 16

/*
 * A private stream of draws, least..most, from *state: a linear congruential generator (Numerical Recipes' constants), its high bits used. For a draw that must be its own and the same
 * from the same seed: a game's private streams, a place's seeded props.
 */
#define DF_DRAW_MULTIPLIER 1664525u
#define DF_DRAW_ADD 1013904223u
#define DF_DRAW_SHIFT 16
static int df_draw(df_u32 *state, int least, int most)
{
    *state = *state * DF_DRAW_MULTIPLIER + DF_DRAW_ADD;
    if (most <= least) {
        return least;
    }
    return least + (int)((*state >> DF_DRAW_SHIFT) % (df_u32)(most - least + 1));
}

static void df_copy(char *dst, const char *src, int n)
{
    int i;

    if (n < 1) {
        return;
    }
    for (i = 0; i < n - 1 && src[i]; i++) {
        dst[i] = src[i];
    }
    dst[i] = 0;
}

/*
 * |v|: the x87's fabs, one cycle, where (v < 0 ? -v : v) was an fcom, an
 * fnstsw and a jump (the compare's -0.0 stayed -0.0, which GCC had to
 * keep; fabs gives +0.0, a magnitude either way).
 */
static float df_absf(float v)
{
    return __builtin_fabsf(v);
}

static float df_wrap_tau(float a)
{
    while (a >= DF_TAU) {
        a -= DF_TAU;
    }
    while (a < 0.0f) {
        a += DF_TAU;
    }
    return a;
}

/* x87, so the Pentium MMX build does not emit a libm call. */
static float df_sin(float x)
{
    float r;

    __asm__ __volatile__("fsin" : "=t"(r) : "0"(x));
    return r;
}

static float df_cos(float x)
{
    float r;

    __asm__ __volatile__("fcos" : "=t"(r) : "0"(x));
    return r;
}

/* The angle of (x, y), -pi..pi: fpatan takes y over x and pops x. */
static float df_atan2(float y, float x)
{
    float r;

    __asm__ __volatile__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
    return r;
}

/* x87 fsqrt; 0 below 0. */
static float df_sqrt(float x)
{
    float r;

    if (x <= 0.0f) {
        return 0.0f;
    }
    __asm__ __volatile__("fsqrt" : "=t"(r) : "0"(x));
    return r;
}

/*
 * Nearest integer, for |v| below 2^22. A C cast on the x87 switches the
 * rounding mode twice (fnstcw, fldcw, fistp, fldcw), about 30 cycles on
 * a Pentium. Adding 1.5 * 2^23 pushes the fraction out of a float's
 * 23-bit mantissa, so storing the sum rounds it to an integer in the
 * current mode, which is nearest, and the low bits are that integer.
 */
static int df_iround(float v)
{
    union {
        float f;
        df_i32 i;
    } u;

    u.f = v + 12582912.0f;
    return (int)(u.i - 0x4B400000);
}

/*
 * A float's bits as an integer: a store and a load. Non-negative floats
 * order as their bits do, any float's sign bit masked off is |v|'s, and a
 * negative one reads as a negative number: compares done many times a
 * frame read these, where a float compare on the x87 is an fcom and an
 * fnstsw (docs/glide.md). Inside the render passes (df_fpu_single) a float
 * stored is its register's own value.
 */
static df_i32 df_bits(float v)
{
    union {
        float f;
        df_i32 i;
    } u;

    u.f = v;
    return u.i;
}

/* A float's bits less its sign: |v| as an integer, for a bound tested either side at once. */
#define DF_ABS_BITS 0x7fffffffu
/*
 * An IEEE single's fields: 23 bits of mantissa below 8 of exponent, the
 * exponent biased by 127, and the leading 1 of a normal number not
 * stored (its hidden bit, put back to read the mantissa as an integer).
 */
#define DF_FLOAT_MANT_BITS 23
#define DF_FLOAT_MANT_MASK 0x007fffffu
#define DF_FLOAT_HIDDEN 0x00800000u
#define DF_FLOAT_EXP_BIAS 127

/*
 * 1 when v is below zero, by its sign bit: a store and a shift, where a
 * compare on the x87 is fcom, fnstsw, sahf and a jump (fcomi is a P6's).
 * For tests done many times a corner, and gathered into a mask. -0.0
 * counts as negative, which v < 0.0f does not: use it where a sum or a
 * difference is tested, which gives +0 when it gives zero.
 */
static df_u32 df_negative(float v)
{
    union {
        float f;
        df_u32 u;
    } bits;

    bits.f = v;
    return bits.u >> 31;
}

/*
 * The x87's precision control, for the render passes (docs/glide.md,
 * The FPU): at 24 bits a Pentium divides in 19 cycles, not 33 at the 53
 * Windows sets, as Quake's Sys_LowFPPrecision did. The frame's geometry
 * is all float, so nothing it computes changes but the time. Rounding
 * is untouched (df_iround's fistp, df_snap16's store). Never around
 * double math: 24 bits rounds a double's sums too. df_fpu_single
 * returns the word to give back to df_fpu_restore.
 */
static unsigned short df_fpu_single(void)
{
    unsigned short was;
    unsigned short cw;

    __asm__ __volatile__("fnstcw %0" : "=m"(was));
    cw = (unsigned short)(was & ~0x0300u);
    __asm__ __volatile__("fldcw %0" : : "m"(cw));
    return was;
}

static void df_fpu_restore(unsigned short was)
{
    __asm__ __volatile__("fldcw %0" : : "m"(was));
}

/*
 * v rounded to the nearest 1/16, for |v| below 2^18. The SST-1 takes
 * screen x and y in 12.4 fixed point. Adding 1.5 * 2^19 leaves a float
 * four fraction bits, so the store rounds to 1/16 and the subtraction
 * is exact. volatile forces that store: on the x87 the sum would
 * otherwise stay in an 80-bit register with every bit. A union read of
 * the same member is not enough, GCC keeps it in the register.
 */
static float df_snap16(float v)
{
    volatile float t;

    t = v + 786432.0f;
    return t - 786432.0f;
}

/*
 * Where fog is meant to go solid for a far clip: the same fraction of
 * it as DF_FOG_FAR is of DF_FAR, never nearer than DF_FOG_NEAR + 1.
 * gfx uploads the fog table with this, and scene and draw read it.
 */
static float df_fog_far(float clip_far)
{
    float f;

    f = clip_far * (DF_FOG_FAR / DF_FAR);
    if (f < DF_FOG_NEAR + 1.0f) {
        f = DF_FOG_NEAR + 1.0f;
    }
    return f;
}

/*
 * Where the card's fog really is solid. The table's 64 entries sit at
 * w = 2^(3 + i/4) / (8 - i % 4), and the SST-1 blends between two
 * entries, so fog only reaches 255 at the first entry at or past
 * fog_far: 1170 for the default 1100, where 1100 itself is about 95%
 * fog. Culling or clipping nearer than this cuts off what is still a
 * few percent visible; drawing past it fills pixels the fog colours
 * over completely. Past the last entry, fog_far itself.
 */
static float df_fog_solid(float fog_far)
{
    int i;

    for (i = 0; i < 64; i++) {
        float w;

        w = (float)(8u << (i >> 2)) / (float)(8 - (i & 3));
        if (w >= fog_far) {
            return w;
        }
    }
    return fog_far;
}

/*
 * The fog table's farthest entry at or before limit: a fog that goes
 * solid there is solid by limit, so with the far clip at limit nothing
 * is cut off while still a few percent visible. The weather's simulated
 * view puts its fog end here (docs/weather.md). The first entry, 1,
 * when limit is nearer.
 */
static float df_fog_below(float limit)
{
    int i;
    float best;

    best = 1.0f;
    for (i = 0; i < 64; i++) {
        float w;

        w = (float)(8u << (i >> 2)) / (float)(8 - (i & 3));
        if (w > limit) {
            break;
        }
        best = w;
    }
    return best;
}

/*
 * Largest integer not above v, for |v| below 2^22. No mode switch, and no
 * compare: df_iround's sum rounds v to the nearest integer r, and v - r,
 * exact, is negative exactly when r is above v, so its sign bit takes one
 * off. Adding 0 turns a -0 (v = -0) into +0. The compare it replaces,
 * (float)i > v, was a store, an fild, an fcom and an fnstsw, which waits
 * for the x87 to drain and pairs with nothing on a Pentium. The sum is
 * read back from memory (volatile) so r is the stored float at any
 * precision. Checked against the compare over every float of the range
 * at the x87's 24-bit and 53-bit precision, and with SSE.
 */
static int df_ifloor(float v)
{
    volatile union {
        float f;
        df_i32 i;
    } u;
    union {
        float f;
        df_i32 i;
    } d;

    u.f = v + 12582912.0f;
    d.f = (v - (u.f - 12582912.0f)) + 0.0f;
    return (int)(u.i - 0x4B400000) + (int)(d.i >> 31);
}

/*
 * Largest integer not above a double, for |v| below 2^31: df_ifloor's
 * trick with 1.5 * 2^52, which pushes the fraction out of a double's
 * 52-bit mantissa, so the store rounds to the nearest integer and the low
 * word is it; one step down when that was above v. For the world's
 * doubles (the land's sampler, docs/streaming.md). The x87 has to be at
 * double or extended precision, as Windows leaves it: never inside a
 * df_fpu_single pass, which has no double math anyway. Under extended
 * precision the sum may round twice, which can only pick the other of
 * the two nearest integers, and the step down still lands on the floor.
 */
static int df_ifloord(double v)
{
    union {
        double d;
        df_u32 w[2];
    } u;
    int i;

    u.d = v + 6755399441055744.0;
    i = (int)(df_i32)u.w[0];
    if ((double)i > v) {
        i--;
    }
    return i;
}

#pragma GCC diagnostic pop

#endif
