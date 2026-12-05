/*
 * The seam pass (docs/culling.md, The seam pass): a cell several faces
 * cover in part, cut by each face in turn, nearest first; when no
 * sample is left in what remains, the faces cover it together.
 */

#include "engine/scene/scene_internal.h"
#define OCC_NOISE (1.0f / 4096.0f)
/* Pieces a cell may break into while faces are cut out of it. */
#define OCC_PIECES 8
#define OCC_PV (CV_MAX + 4)

/*
 * A cell, or a piece of one, while faces are cut out of it. The
 * coordinates are relative to the cell's corner, so the numbers stay
 * small and the area of a sliver is exact enough to judge.
 */
typedef struct Pc {
    float x[OCC_PV];
    float y[OCC_PV];
    int n;
} Pc;

/* Keeps the part where sign * (a * x + b * y + c) >= 0. */
static void pc_cut(const Pc *in, float a, float b, float c, float sign, Pc *out)
{
    float d[OCC_PV];
    unsigned char keep[OCC_PV];
    int i;

    out->n = 0;
    for (i = 0; i < in->n; i++) {
        d[i] = sign * (a * in->x[i] + b * in->y[i] + c);
        /* Kept: d >= 0, as the sign of d plus 0 (a -0 is +0), no fcom and fnstsw. */
        keep[i] = !df_negative(d[i] + 0.0f);
    }
    for (i = 0; i < in->n; i++) {
        int j;

        j = i + 1 < in->n ? i + 1 : 0;
        if (keep[i] && out->n < OCC_PV) {
            out->x[out->n] = in->x[i];
            out->y[out->n] = in->y[i];
            out->n++;
        }
        if (keep[i] != keep[j] && out->n < OCC_PV) {
            float t;

            t = d[i] / (d[i] - d[j]);
            out->x[out->n] = in->x[i] + (in->x[j] - in->x[i]) * t;
            out->y[out->n] = in->y[i] + (in->y[j] - in->y[i]) * t;
            out->n++;
        }
    }
}

/*
 * 1 when the piece is only rounding from the cuts, thinner than
 * OCC_NOISE: the trace of an edge two faces share. See OCC_PART. The
 * width of a convex piece across its narrowest direction is at most
 * twice its area over its longest extent, and the longest side of its
 * box is no longer than that extent, so the test can only call a piece
 * thin when it is. Cheap: it runs on every piece a cut makes.
 */
static int pc_thin(const Pc *p)
{
    float minx, miny, maxx, maxy, side, w, h;
    df_i32 kminx, kmaxx, kminy, kmaxy;
    int i;

    if (p->n < 3) {
        return 1;
    }
    /*
     * The box by occ_key, the coordinates' bits made to order as they do,
     * keeping the first of equals as the compares did; then the side and
     * the area, never negative, by their bits. Each < was an fcom and an
     * fnstsw, six a corner of every piece a cut makes.
     */
    minx = maxx = p->x[0];
    miny = maxy = p->y[0];
    kminx = kmaxx = occ_key(minx);
    kminy = kmaxy = occ_key(miny);
    for (i = 1; i < p->n; i++) {
        df_i32 kx;
        df_i32 ky;

        kx = occ_key(p->x[i]);
        ky = occ_key(p->y[i]);
        if (kx < kminx) {
            kminx = kx;
            minx = p->x[i];
        }
        if (kx > kmaxx) {
            kmaxx = kx;
            maxx = p->x[i];
        }
        if (ky < kminy) {
            kminy = ky;
            miny = p->y[i];
        }
        if (ky > kmaxy) {
            kmaxy = ky;
            maxy = p->y[i];
        }
    }
    w = maxx - minx;
    h = maxy - miny;
    side = df_bits(w) > df_bits(h) ? w : h;
    return df_bits(side) < df_bits(OCC_NOISE) ||
           df_bits(df_absf(poly_area2(p->x, p->y, p->n))) <= df_bits(OCC_NOISE * side);
}

/*
 * 1 when no sample point lies within OCC_SNAP of the piece, so the card
 * cannot draw a pixel in it. See OCC_PART. Sample points are the
 * multiples of a half pixel in screen space; ox, oy is the cell corner.
 * The piece is convex and turns left, as the cell does and every cut
 * keeps. Each edge is pushed out by OCC_SNAP. Then, for each half-pixel
 * row in the piece's box, the edges bound the run of x inside it, the
 * same solve occ_fill uses for a row of cells, and the run is checked
 * for a half-pixel x. A long thin sliver costs one row per half pixel
 * of its height, not a test per point. This is the dear test, so it
 * runs only on what is left once every face has been cut out.
 */
static int pc_nosample(const Pc *p, float ox, float oy)
{
    float ea[OCC_PV];
    float eb[OCC_PV];
    float ec[OCC_PV];
    float minx, miny, maxx, maxy;
    int sy0, sy1, gy;
    int i;

    if (p->n < 3) {
        return 1;
    }
    minx = maxx = p->x[0];
    miny = maxy = p->y[0];
    for (i = 0; i < p->n; i++) {
        float dx, dy, l2, len;
        int j;

        if (p->x[i] < minx) {
            minx = p->x[i];
        }
        if (p->x[i] > maxx) {
            maxx = p->x[i];
        }
        if (p->y[i] < miny) {
            miny = p->y[i];
        }
        if (p->y[i] > maxy) {
            maxy = p->y[i];
        }
        /* Inside is ea * x + eb * y + ec >= 0, in screen space, grown. */
        j = i + 1 < p->n ? i + 1 : 0;
        dx = p->x[j] - p->x[i];
        dy = p->y[j] - p->y[i];
        l2 = dx * dx + dy * dy;
        __asm__ __volatile__("fsqrt" : "=t"(len) : "0"(l2));
        ea[i] = -dy;
        eb[i] = dx;
        ec[i] = dy * (p->x[i] + ox) - dx * (p->y[i] + oy) + OCC_SNAP * len;
    }
    minx += ox - OCC_SNAP;
    maxx += ox + OCC_SNAP;
    sy0 = df_ifloor((miny + oy - OCC_SNAP) * 2.0f) + 1;
    sy1 = df_ifloor((maxy + oy + OCC_SNAP) * 2.0f);
    for (gy = sy0; gy <= sy1; gy++) {
        float y, lo, hi;
        int sx;

        y = (float)gy * 0.5f;
        lo = minx;
        hi = maxx;
        for (i = 0; i < p->n && lo <= hi; i++) {
            float r;

            r = eb[i] * y + ec[i];
            if (ea[i] > 0.0f) {
                float x;

                x = -r / ea[i];
                if (x > lo) {
                    lo = x;
                }
            } else if (ea[i] < 0.0f) {
                float x;

                x = -r / ea[i];
                if (x < hi) {
                    hi = x;
                }
            } else if (r < 0.0f) {
                lo = hi + 1.0f;
            }
        }
        if (lo > hi) {
            continue;
        }
        /* The first half pixel at or after lo. */
        sx = df_ifloor(lo * 2.0f);
        if ((float)sx * 0.5f < lo) {
            sx++;
        }
        if ((float)sx * 0.5f <= hi) {
            return 0;
        }
    }
    return 1;
}

/* Drops the pieces that hold no sample. Returns how many are left. */
static int pc_prune(Pc *pieces, int np, float ox, float oy)
{
    int p;
    int w;

    w = 0;
    for (p = 0; p < np; p++) {
        if (!pc_nosample(&pieces[p], ox, oy)) {
            if (w != p) {
                pieces[w] = pieces[p];
            }
            w++;
        }
    }
    return w;
}

/*
 * Cuts face f out of every piece. A piece becomes the parts of it
 * outside each edge in turn: outside edge 0, then inside 0 and outside
 * 1, and so on, which are convex and do not overlap. What is inside
 * every edge is the face, and goes. An edge with the whole piece on one
 * side cuts nothing: wholly inside, it is skipped; wholly outside, the
 * rest of the piece is outside the face and stays as it is. *used is
 * set when the face took something. 0 when the pieces would pass
 * OCC_PIECES even after the ones with no sample are dropped: the cell
 * is then left as it was.
 */
static void pc_copy(Pc *dst, const Pc *src)
{
    int i;

    for (i = 0; i < src->n; i++) {
        dst->x[i] = src->x[i];
        dst->y[i] = src->y[i];
    }
    dst->n = src->n;
}

static int pc_subtract(Pc *pieces, int *np, int f, float ox, float oy, int *used)
{
    static Pc next[OCC_PIECES];
    static Pc work[2];
    const OccFace *fc;
    int nn;
    int p;

    fc = &sc_face[f];
    nn = 0;
    for (p = 0; p < *np; p++) {
        const Pc *cur;
        int side;
        int i;
        int took;

        /* cur is the part of the piece inside the edges so far. Cuts go
           straight into next[] and work[], so no piece is copied whole. */
        cur = &pieces[p];
        side = 0;
        took = 1;
        for (i = 0; i < fc->n; i++) {
            float a, b, c;
            int in, out, k, j;

            j = i + 1 < fc->n ? i + 1 : 0;
            a = -(fc->y[j] - fc->y[i]);
            b = fc->x[j] - fc->x[i];
            /* The edge in cell coordinates. */
            c = -(a * (fc->x[i] - ox) + b * (fc->y[i] - oy));
            in = 0;
            out = 0;
            /* Inside the edge: the sign of the sum plus 0, exactly >= 0, no fcom and fnstsw. */
            for (k = 0; k < cur->n; k++) {
                unsigned beyond;

                beyond = df_negative(a * cur->x[k] + b * cur->y[k] + c + 0.0f);
                out += (int)beyond;
                in += (int)(beyond ^ 1u);
            }
            if (out == 0) {
                continue;
            }
            if (nn >= OCC_PIECES) {
                nn = pc_prune(next, nn, ox, oy);
                if (nn >= OCC_PIECES) {
                    return 0;
                }
            }
            if (in == 0) {
                /* All of what is left is outside the face. */
                pc_copy(&next[nn], cur);
                if (!pc_thin(&next[nn])) {
                    nn++;
                }
                took = 0;
                break;
            }
            pc_cut(cur, a, b, c, -1.0f, &next[nn]);
            if (!pc_thin(&next[nn])) {
                nn++;
            }
            pc_cut(cur, a, b, c, 1.0f, &work[side]);
            cur = &work[side];
            side ^= 1;
            if (pc_thin(cur)) {
                took = 0;
                break;
            }
        }
        if (took) {
            *used = 1;
        }
    }
    for (p = 0; p < nn; p++) {
        pc_copy(&pieces[p], &next[p]);
    }
    *np = nn;
    return 1;
}

/*
 * The seam pass, for one cell. A cell listed by two or more faces is
 * cut by those faces, nearest first. When the pieces that are left
 * hold no sample, the faces that took a part cover it together, and
 * the farthest of their bounds is the cell's 1/z. It only replaces a
 * farther cover.
 *
 * It runs lazily. A cell is worth cutting only when a box test lands
 * on it, and a visible box stops at its first open cell, so most seam
 * cells are never asked about. occ_hides calls this the first time it
 * meets an uncovered cell with a list, once every face is in, and
 * sc_tried keeps the answer for the rest of the frame.
 */
void occ_seam(int c)
{
    Pc pieces[OCC_PIECES];
    unsigned char fo[OCC_PART];
    float wo[OCC_PART];
    float ox, oy;
    float w;
    int m;
    int k;
    int np;
    int ok;

    sc_tried[c] = 1;
    m = sc_npart[c];
    if (m < 2) {
        return;
    }
    /* Nearest first: insertion sort of at most OCC_PART. */
    for (k = 0; k < m; k++) {
        int j;

        j = k;
        /* The depths and the covers are never negative: their bits compare as they do (df_bits), here and below. */
        while (j > 0 && df_bits(wo[j - 1]) < df_bits(sc_part_w[c][k])) {
            wo[j] = wo[j - 1];
            fo[j] = fo[j - 1];
            j--;
        }
        wo[j] = sc_part_w[c][k];
        fo[j] = sc_part_f[c][k];
    }
    /* None of them can beat the cover the cell already has. */
    if (df_bits(wo[0]) <= df_bits(sc_occ[c])) {
        return;
    }
    pieces[0].n = 4;
    pieces[0].x[0] = -OCC_EDGE;
    pieces[0].y[0] = -OCC_EDGE;
    pieces[0].x[1] = (float)OCC_CELL + OCC_EDGE;
    pieces[0].y[1] = -OCC_EDGE;
    pieces[0].x[2] = (float)OCC_CELL + OCC_EDGE;
    pieces[0].y[2] = (float)OCC_CELL + OCC_EDGE;
    pieces[0].x[3] = -OCC_EDGE;
    pieces[0].y[3] = (float)OCC_CELL + OCC_EDGE;
    np = 1;
    ox = (float)((c % OCC_W) * OCC_CELL);
    oy = (float)((c / OCC_W) * OCC_CELL);
    w = 1.0e30f;
    ok = 1;
    for (k = 0; k < m && np > 0; k++) {
        int used;

        used = 0;
        if (!pc_subtract(pieces, &np, fo[k], ox, oy, &used)) {
            ok = 0;
            break;
        }
        if (used && df_bits(wo[k]) < df_bits(w)) {
            w = wo[k];
        }
    }
    if (!ok || df_bits(w) <= df_bits(sc_occ[c])) {
        return;
    }
    if (np > 0) {
        np = pc_prune(pieces, np, ox, oy);
    }
    if (np == 0) {
        sc_occ[c] = w;
        sc_occ_seams++;
    }
}
