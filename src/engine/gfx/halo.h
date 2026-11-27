#ifndef ENG_HALO_H
#define ENG_HALO_H

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/*
 * A lamp's halo (docs/lighting.md, A lamp's halo): a small disc of its
 * light's colour, added over the lamp's flat, so a lamp reads as lit.
 * Its numbers are here, plain C, so hostcheck holds them: which lamps
 * get one (the nearest few the frame drew, between two distances), how
 * strong at a distance, how wide, and the octagon it is drawn as. The
 * card's cost is its pixels (a halo is filled whole, its clear corners
 * too), so everything here keeps it small: see the doc's cost model.
 */

/* Halos a frame at most (lampglow's top), and by default. */
#define HALO_MAX 4
#define HALO_COUNT_DEFAULT 2
/* A halo's width in world units (lampglowsize): its default and range. */
#define HALO_SIZE_DEFAULT 32
#define HALO_SIZE_MIN 8
#define HALO_SIZE_MAX 64
/* Never wider than this times its flat's larger side: a candle's halo is small. */
#define HALO_PER_FLAT 1.5f
/*
 * Drawn between HALO_NEAR and HALO_FAR from the eye, faded in to full by
 * HALO_NEAR_FULL and out from HALO_FAR_FULL. Nearer, the lamp's pool on
 * the wall is the mark, and the disc would fill the screen; farther, it
 * is a few pixels.
 */
#define HALO_NEAR 96.0f
#define HALO_NEAR_FULL 160.0f
#define HALO_FAR_FULL 450.0f
#define HALO_FAR 600.0f
/*
 * An octagon round the disc, not its square: 8 tan(pi/8) = 3.31 of the
 * square's 4 radius squared, 17% fewer pixels, for 6 more corners. Its
 * corners lie on the square's edges, tan(pi/8) from their middles.
 */
#define HALO_SIDES 8
#define HALO_OCT 0.41421356f

/* The nearest halos of a frame: the flats' indices and their squared distances, nearest first. */
typedef struct HaloPick {
    int n;
    int cap;
    int sprite[HALO_MAX];
    float d2[HALO_MAX];
} HaloPick;

/* A frame's pick, keeping at most cap (0..HALO_MAX). */
static void halo_pick_begin(HaloPick *p, int cap)
{
    p->n = 0;
    p->cap = cap < 0 ? 0 : (cap > HALO_MAX ? HALO_MAX : cap);
}

/* A lit flat drawn this frame at squared distance d2: kept if it is among the cap nearest in range. */
static void halo_pick_note(HaloPick *p, int sprite, float d2)
{
    int k;

    if (d2 < HALO_NEAR * HALO_NEAR || d2 >= HALO_FAR * HALO_FAR || p->cap < 1) {
        return;
    }
    if (p->n == p->cap && d2 >= p->d2[p->n - 1]) {
        return;
    }
    k = p->n < p->cap ? p->n++ : p->n - 1;
    while (k > 0 && p->d2[k - 1] > d2) {
        p->sprite[k] = p->sprite[k - 1];
        p->d2[k] = p->d2[k - 1];
        k--;
    }
    p->sprite[k] = sprite;
    p->d2[k] = d2;
}

/* Its strength's share at distance d from the eye: 0 outside the range, 1 inside its full part. */
static float halo_fade(float d)
{
    if (d <= HALO_NEAR || d >= HALO_FAR) {
        return 0.0f;
    }
    if (d < HALO_NEAR_FULL) {
        return (d - HALO_NEAR) / (HALO_NEAR_FULL - HALO_NEAR);
    }
    if (d > HALO_FAR_FULL) {
        return (HALO_FAR - d) / (HALO_FAR - HALO_FAR_FULL);
    }
    return 1.0f;
}

/* The halo's width for a flat w by h at the size setting. */
static float halo_side(float size, float w, float h)
{
    float most;

    most = HALO_PER_FLAT * (w > h ? w : h);
    return size < most ? size : most;
}

/*
 * Corner k of the octagon, clockwise from the top's left as a flat's
 * corners go: x, y across a disc of radius 1 (view right and up), and
 * u, v on the falloff picture, 0..1, v down.
 */
static void halo_corner(int k, float *x, float *y, float *u, float *v)
{
    static const float cx[HALO_SIDES] = { -HALO_OCT, HALO_OCT, 1.0f, 1.0f, HALO_OCT, -HALO_OCT, -1.0f, -1.0f };
    static const float cy[HALO_SIDES] = { 1.0f, 1.0f, HALO_OCT, -HALO_OCT, -1.0f, -1.0f, -HALO_OCT, HALO_OCT };

    *x = cx[k];
    *y = cy[k];
    *u = 0.5f + 0.5f * cx[k];
    *v = 0.5f - 0.5f * cy[k];
}

#pragma GCC diagnostic pop

#endif
