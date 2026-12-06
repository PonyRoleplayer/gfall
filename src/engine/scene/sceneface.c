/*
 * One occluder face into the cells (docs/culling.md, Occlusion): turned
 * to the view and clipped, its outline checked convex, each cell it
 * covers wholly marked with its depth, and each cell it covers in part
 * listed for the seam pass.
 */

#include "engine/scene/scene_internal.h"
/*
 * A face smaller than this on screen is not written. Alone it covers no
 * cell, but a door jamb or a beam end still closes a seam.
 */
#define OCC_FACE_AREA (0.125f * OCC_CELL * OCC_CELL)
/*
 * occ_covered's allowance for float error, as a share of the plane's
 * largest term: a run's w is stepped some 50 times (OCC_W), each step
 * rounding by 2^-24 of the sum, well under 1e-5 of it.
 */
#define OCC_COVER_SLACK 1.0e-5f
/*
 * A face normal shorter than this, squared, is none (a sliver); and the
 * eye's offset from the plane has to be more than its square root times
 * the normal's length.
 */
#define OCC_FLAT_NORMAL2 1.0e-6f
/* cv_code's five planes' bits, all set. */
#define CV_PLANES 0x1fu
/* Corners closer than this, in pixels, after clipping are one corner. */
#define OCC_DUP 0.01f
/*
 * A corner may turn the wrong way by this much, as sin^2 of the angle,
 * before the outline counts as notched: float error on a clipped
 * corner, about 1e-5, not a notch a cell could sit in.
 */
#define OCC_BEND 1.0e-8f

typedef struct Cv {
    float x, y, z;
} Cv;

static void xf_point(const Xf *x, float lx, float ly, float lz, Cv *o)
{
    o->x = x->m[0] * lx + x->m[1] * ly + x->m[2] * lz + x->t[0];
    o->y = x->m[3] * lx + x->m[4] * ly + x->m[5] * lz + x->t[1];
    o->z = x->m[6] * lx + x->m[7] * ly + x->m[8] * lz + x->t[2];
}

/*
 * Near, then the four picture edges pushed out by OCC_MARGIN. hx and
 * hy are those slopes. No far plane: a wall that runs past the fog
 * still hides what is behind it, and that is farther still.
 */
static float cv_dist(int plane, float hx, float hy, const Cv *v)
{
    switch (plane) {
    case 0:
        return v->z - DF_NEAR;
    case 1:
        return v->z * hx + v->x;
    case 2:
        return v->z * hx - v->x;
    case 3:
        return v->z * hy + v->y;
    default:
        return v->z * hy - v->y;
    }
}

/*
 * Which of cv_dist's five planes corner v is beyond, a bit a plane: the
 * sign of each distance, with 0 added so a -0 is +0, which is exactly
 * cv_dist < 0 (df_negative: a store and a shift, where < was an fcom and
 * an fnstsw). The same five sums as cv_dist's, in its order of planes.
 */
static unsigned cv_code(float hx, float hy, const Cv *v)
{
    return df_negative(v->z - DF_NEAR + 0.0f)
        | (df_negative(v->z * hx + v->x + 0.0f) << 1)
        | (df_negative(v->z * hx - v->x + 0.0f) << 2)
        | (df_negative(v->z * hy + v->y + 0.0f) << 3)
        | (df_negative(v->z * hy - v->y + 0.0f) << 4);
}

static int cv_clip(const Cv *in, int n, Cv *out, int plane, float hx, float hy)
{
    float dist[CV_MAX];
    int i;
    int nout;

    if (n > CV_MAX) {
        n = CV_MAX;
    }
    nout = 0;
    for (i = 0; i < n; i++) {
        dist[i] = cv_dist(plane, hx, hy, &in[i]);
    }
    for (i = 0; i < n; i++) {
        int j;
        int ain;
        int bin;
        float denom;
        float t;
        Cv hit;

        j = i + 1 < n ? i + 1 : 0;
        /* Not beyond: the sign of the distance plus 0, as cv_code. */
        ain = !df_negative(dist[i] + 0.0f);
        bin = !df_negative(dist[j] + 0.0f);
        if (ain && bin) {
            if (nout < CV_MAX) {
                out[nout++] = in[j];
            }
            continue;
        }
        if (!ain && !bin) {
            continue;
        }
        denom = dist[i] - dist[j];
        if (denom > -1.0e-8f && denom < 1.0e-8f) {
            continue;
        }
        /* Inside end first, as drawmodel.c cuts, so two faces that share
           this edge get the same corner. */
        if (ain) {
            t = dist[i] / denom;
            hit.x = in[i].x + (in[j].x - in[i].x) * t;
            hit.y = in[i].y + (in[j].y - in[i].y) * t;
            hit.z = in[i].z + (in[j].z - in[i].z) * t;
        } else {
            t = dist[j] / -denom;
            hit.x = in[j].x + (in[i].x - in[j].x) * t;
            hit.y = in[j].y + (in[i].y - in[j].y) * t;
            hit.z = in[j].z + (in[i].z - in[j].z) * t;
        }
        if (nout < CV_MAX) {
            out[nout++] = hit;
        }
        if (bin && nout < CV_MAX) {
            out[nout++] = in[j];
        }
    }
    return nout;
}

/*
 * 1 when the outline, already turning left, is convex: no corner turns
 * right past OCC_BEND, and x reverses direction at most twice on the
 * way round. Turning one way alone would still pass a star that winds
 * twice. The x count refuses it.
 */
static int poly_convex(const float *px, const float *py, int n)
{
    int first;
    int last;
    int flips;
    int i;

    first = 0;
    last = 0;
    flips = 0;
    for (i = 0; i < n; i++) {
        float ax, ay, bx, by;
        float cross;
        int j;
        int k;
        int sx;
        df_i32 abits;

        j = i + 1 < n ? i + 1 : 0;
        k = i + 2 < n ? i + 2 : i + 2 - n;
        ax = px[j] - px[i];
        ay = py[j] - py[i];
        bx = px[k] - px[j];
        by = py[k] - py[j];
        cross = ax * by - ay * bx;
        /*
         * A point the loader kept along an edge snaps up to 1/32 pixel
         * off the line, so it can turn the wrong way by a hair. A dent
         * no deeper than OCC_SNAP from the chord i..k still passes:
         * occ_fill and the seam pass take an outline as the meet of its
         * edges' half-planes, which for such a dent is the dented face,
         * never more. A real notch is far deeper and is still refused.
         */
        /*
         * As compares' answers without them: the sign of cross plus 0, the
         * squares and products (never negative) by their bits, and ax's
         * direction by its magnitude's bits and its sign.
         */
        if (df_negative(cross + 0.0f) &&
            df_bits(cross * cross) > df_bits(OCC_BEND * (ax * ax + ay * ay) * (bx * bx + by * by)) &&
            df_bits(cross * cross) > df_bits(OCC_SNAP * OCC_SNAP *
                ((ax + bx) * (ax + bx) + (ay + by) * (ay + by)))) {
            return 0;
        }
        abits = df_bits(ax);
        sx = (df_u32)(abits & DF_ABS_BITS) > (df_u32)df_bits(OCC_DUP) ? (abits < 0 ? -1 : 1) : 0;
        if (sx == 0) {
            continue;
        }
        if (first == 0) {
            first = sx;
        } else if (sx != last) {
            flips++;
        }
        last = sx;
    }
    if (first != 0 && first != last) {
        flips++;
    }
    return flips <= 2;
}

/* 1 when the cell at origin x, y is inside every edge. */
static int cell_in(const float *ea, const float *eb, const float *ec, int n,
                   float x, float y)
{
    int i;

    /* Below 0 by the sign of the sum plus 0, exactly the compare. */
    for (i = 0; i < n; i++) {
        if (df_negative(ea[i] * x + eb[i] * y + ec[i] + 0.0f)) {
            return 0;
        }
    }
    return 1;
}

/* Lists face f on cell c, which it only partly covers. A full list keeps the nearest: the farthest (least w) gives way. */
/*
 * The caller widens the box of listed cells (sc_part_x0..) once a row,
 * from the row's first and last listed cell: a cell's own column and row
 * were a division and a remainder by OCC_W (50, no power of two) a cell.
 */
static void occ_part(int c, int f, float w)
{
    int k;
    int farthest;

    if (sc_npart[c] < OCC_PART) {
        sc_part_f[c][sc_npart[c]] = (unsigned char)f;
        sc_part_w[c][sc_npart[c]] = w;
        sc_npart[c]++;
        return;
    }
    farthest = 0;
    for (k = 1; k < OCC_PART; k++) {
        if (sc_part_w[c][k] < sc_part_w[c][farthest]) {
            farthest = k;
        }
    }
    if (w > sc_part_w[c][farthest]) {
        sc_part_f[c][farthest] = (unsigned char)f;
        sc_part_w[c][farthest] = w;
    }
}

/*
 * A run's ends to cells (occ_fill): floor(v / OCC_CELL), the cell v lies
 * in, and ceil(v / OCC_CELL), the first cell whose left edge is not left
 * of v. For v from 0 to below OCC_CELL << 23, in practice to the view's
 * width: a run's ends never leave the box of cells it started as
 * (occ_run only narrows lo and hi), and those cells are on the glass.
 *
 * By the float's own bits: v below OCC_CELL is cell 0 (for the ceiling,
 * 1 when v is above 0); otherwise v / OCC_CELL's integer part is the
 * mantissa with its hidden bit, shifted down by 23 less the exponent
 * plus OCC_CELL_SHIFT, and any bit shifted out is a part, which the
 * ceiling rounds up. Integer steps only, where df_ifloor's add, store,
 * reload, two subtracts and sign were a chain of dependent x87 steps,
 * four a row. v arrives a float stored: inside the render passes
 * (df_fpu_single) that is the value df_ifloor was given.
 */
static int occ_cell_floor(float v)
{
    OccFloat u;
    int e;

    u.f = v;
    e = (int)(u.i >> DF_FLOAT_MANT_BITS) - DF_FLOAT_EXP_BIAS - OCC_CELL_SHIFT;
    if (e < 0) {
        return 0;
    }
    return (int)(((df_u32)u.i & DF_FLOAT_MANT_MASK) | DF_FLOAT_HIDDEN) >> (DF_FLOAT_MANT_BITS - e);
}

static int occ_cell_ceil(float v)
{
    OccFloat u;
    df_u32 m;
    int e;
    int sh;

    u.f = v;
    e = (int)(u.i >> DF_FLOAT_MANT_BITS) - DF_FLOAT_EXP_BIAS - OCC_CELL_SHIFT;
    if (e < 0) {
        return ((df_u32)u.i & DF_ABS_BITS) != 0;
    }
    m = ((df_u32)u.i & DF_FLOAT_MANT_MASK) | DF_FLOAT_HIDDEN;
    sh = DF_FLOAT_MANT_BITS - e;
    return (int)(m >> sh) + ((m & ((1u << sh) - 1u)) != 0);
}

/*
 * One row's run between an outline's edges (occ_fill): lo and hi in,
 * narrowed by each edge at height y, e[] its constant. Empty when lo >
 * hi comes out, as it may at any edge; the rest are then not asked.
 */
static void occ_run(const int *left, int nleft, const int *right, int nright, const int *flat, int nflat,
                    const float *eb, const float *e, const float *ia, float y, float *lo, float *hi)
{
    int k;

    for (k = 0; k < nflat; k++) {
        if (eb[flat[k]] * y + e[flat[k]] < 0.0f) {
            *lo = *hi + 1.0f;
            return;
        }
    }
    for (k = 0; k < nleft; k++) {
        float x;
        int i;

        i = left[k];
        x = -(eb[i] * y + e[i]) * ia[i];
        if (x > *lo) {
            *lo = x;
        }
    }
    for (k = 0; k < nright; k++) {
        float x;
        int i;

        i = right[k];
        x = -(eb[i] * y + e[i]) * ia[i];
        if (x < *hi) {
            *hi = x;
        }
    }
}

/*
 * occ_run for the touched run (et) and the full run (ec) of one row at
 * once, for a row that has both: one walk of the edges, each edge's
 * eb * y worked out once for the two, where two calls walked them twice.
 * The same sums on the same numbers (at 24 bits a product held is the
 * product stored), each run the same most and least. A flat edge that
 * empties the touched run returns at once, as occ_run does, and the
 * caller then asks nothing of the full run; one that empties only the
 * full run leaves it empty at the end.
 */
static void occ_run2(const int *left, int nleft, const int *right, int nright, const int *flat, int nflat,
                     const float *eb, const float *et, const float *ec, const float *ia, float y,
                     float *tlo, float *thi, float *flo, float *fhi)
{
    int k;
    int fempty;

    fempty = 0;
    for (k = 0; k < nflat; k++) {
        float r;

        r = eb[flat[k]] * y;
        if (r + et[flat[k]] < 0.0f) {
            *tlo = *thi + 1.0f;
            return;
        }
        if (r + ec[flat[k]] < 0.0f) {
            fempty = 1;
        }
    }
    for (k = 0; k < nleft; k++) {
        float r, x;
        int i;

        i = left[k];
        r = eb[i] * y;
        x = -(r + et[i]) * ia[i];
        if (x > *tlo) {
            *tlo = x;
        }
        x = -(r + ec[i]) * ia[i];
        if (x > *flo) {
            *flo = x;
        }
    }
    for (k = 0; k < nright; k++) {
        float r, x;
        int i;

        i = right[k];
        r = eb[i] * y;
        x = -(r + et[i]) * ia[i];
        if (x < *thi) {
            *thi = x;
        }
        x = -(r + ec[i]) * ia[i];
        if (x < *fhi) {
            *fhi = x;
        }
    }
    if (fempty) {
        *flo = *fhi + 1.0f;
    }
}

/*
 * 1 when the face can change no cell of its touched box: every cell there
 * already holds a cover at least as near as the most the face could give
 * one. A cell is given at most the larger of wfar and the plane's w at
 * one of its corners, which all lie in the box from (tx0, ty0) to the far
 * side of (tx1, ty1); the plane is linear, so its most there is at one of
 * the box's four corners. OCC_COVER_SLACK of the plane's largest term over
 * the box allows for the run's w being stepped (w += dw), not worked out.
 * Then the fill would write no cell and list no part, and the region it
 * marks is the covered cells' own: it is skipped and nothing differs. A
 * quarter to half of the faces written in a dungeon change nothing, being
 * behind nearer covers already (tools/drawbench).
 */
static int occ_covered(float wa, float wb, float wc, float wfar, int tx0, int ty0, int tx1, int ty1)
{
    float x0, y0, x1, y1;
    float most, w, slack;
    int gx, gy;

    if (tx0 > tx1 || ty0 > ty1) {
        return 0;
    }
    x0 = (float)(tx0 * OCC_CELL);
    y0 = (float)(ty0 * OCC_CELL);
    x1 = (float)((tx1 + 1) * OCC_CELL);
    y1 = (float)((ty1 + 1) * OCC_CELL);
    most = wfar;
    w = wa * x0 + wb * y0 + wc;
    most = w > most ? w : most;
    w = wa * x1 + wb * y0 + wc;
    most = w > most ? w : most;
    w = wa * x0 + wb * y1 + wc;
    most = w > most ? w : most;
    w = wa * x1 + wb * y1 + wc;
    most = w > most ? w : most;
    slack = OCC_COVER_SLACK * (df_absf(wa) * x1 + df_absf(wb) * y1 + df_absf(wc));
    most += slack;
    for (gy = ty0; gy <= ty1; gy++) {
        const float *row;

        row = &sc_occ[gy * OCC_W];
        for (gx = tx0; gx <= tx1; gx++) {
            if (row[gx] < most) {
                return 0;
            }
        }
    }
    return 1;
}

/*
 * Writes face f into the cells. The outline turns left.
 * w(sx, sy) = wa * sx + wb * sy + wc is 1/z of the plane the face sits
 * on or in front of, and wfar is 1/z of its farthest clipped vertex.
 * Both are bounds on how far the face can be, so a cell keeps the
 * larger, nearer, of the two.
 *
 * Each edge is a line a * x + b * y + c, positive inside. Over a cell
 * that is smallest at one corner, picked by the signs of a and b, so a
 * cell is inside when that one corner is. With that corner baked into
 * c, "inside" is a * x + r >= 0 for the cell origin x, where r is the
 * row's b * y + c. An edge with a > 0 bounds the run from the left, one
 * with a < 0 from the right, so each row's run of covered cells is one
 * multiply per edge, not a test per cell. The two end cells are then
 * checked edge by edge, so rounding in that division cannot let in a
 * cell the outline misses. The same corner rule gives the farthest w
 * in a cell, and w steps by wa * OCC_CELL along the run.
 *
 * The opposite corner, the largest value, gives the run of cells the
 * face touches at all. A touched cell outside the full run is listed
 * for the seam pass. That run may include a cell the face only grazes:
 * the seam pass then cuts nothing from it, which costs time, not cover.
 */
static void occ_fill(int f, float wa, float wb, float wc, float wfar)
{
    const float *px;
    const float *py;
    float ea[CV_MAX];
    float eb[CV_MAX];
    float ec[CV_MAX];
    float et[CV_MAX];
    float ia[CV_MAX];
    /*
     * The edges by the sign of a, once a face, not tested again a row
     * and a pass: those that bound a run from the left (a > 0), from the
     * right (a < 0), and the flat ones (a = 0) that only empty it. A run
     * is the most of the left bounds and the least of the right ones, so
     * the order they are taken in changes nothing.
     */
    int left[CV_MAX];
    int right[CV_MAX];
    int flat[CV_MAX];
    int nleft, nright, nflat;
    float minx, miny, maxx, maxy;
    float wox, woy;
    int gx0, gy0, gx1, gy1;
    int tx0, ty0, tx1, ty1;
    OccCellBits *row;
    OccFloat far;
    df_i32 far_bits;
    int base;
    int lx0, lx1;
    int gy;
    int i;
    int n;

    px = sc_face[f].x;
    py = sc_face[f].y;
    n = sc_face[f].n;
    minx = maxx = px[0];
    miny = maxy = py[0];
    for (i = 1; i < n; i++) {
        if (px[i] < minx) {
            minx = px[i];
        }
        if (px[i] > maxx) {
            maxx = px[i];
        }
        if (py[i] < miny) {
            miny = py[i];
        }
        if (py[i] > maxy) {
            maxy = py[i];
        }
    }
    if (maxx < 0.0f || maxy < 0.0f || minx > (float)df_view_w() || miny > (float)df_view_h()) {
        return;
    }
    /* Cells wholly inside the outline's box can be covered. */
    gx0 = df_ifloor((clamp0(minx, (float)df_view_w()) + (float)OCC_CELL - 0.001f) * OCC_INV);
    gy0 = df_ifloor((clamp0(miny, (float)df_view_h()) + (float)OCC_CELL - 0.001f) * OCC_INV);
    gx1 = df_ifloor(clamp0(maxx, (float)df_view_w()) * OCC_INV) - 1;
    gy1 = df_ifloor(clamp0(maxy, (float)df_view_h()) * OCC_INV) - 1;
    /* Cells that overlap the box can be touched. */
    /* Grown like the cells are, or a face that stops just short of a
       row would never list itself on it. */
    tx0 = df_ifloor(clamp0(minx - OCC_EDGE, (float)df_view_w() - 0.5f) * OCC_INV);
    ty0 = df_ifloor(clamp0(miny - OCC_EDGE, (float)df_view_h() - 0.5f) * OCC_INV);
    tx1 = df_ifloor(clamp0(maxx + OCC_EDGE, (float)df_view_w() - 0.5f) * OCC_INV);
    ty1 = df_ifloor(clamp0(maxy + OCC_EDGE, (float)df_view_h() - 0.5f) * OCC_INV);
    if (occ_covered(wa, wb, wc, wfar, tx0, ty0, tx1, ty1)) {
        return;
    }
    /* The edges, after the box: a face occ_covered skips needs none of them (n divides). */
    for (i = 0; i < n; i++) {
        int j;
        float a, b, c;

        j = i + 1 < n ? i + 1 : 0;
        a = -(py[j] - py[i]);
        b = px[j] - px[i];
        c = -(a * px[i] + b * py[i]);
        /* Bake in the worst corner of the grown cell, relative to its origin. */
        ec[i] = c +
                a * (a > 0.0f ? -OCC_EDGE : (float)OCC_CELL + OCC_EDGE) +
                b * (b > 0.0f ? -OCC_EDGE : (float)OCC_CELL + OCC_EDGE);
        /* And the best corner, for the cells it touches. */
        et[i] = c +
                a * (a > 0.0f ? (float)OCC_CELL + OCC_EDGE : -OCC_EDGE) +
                b * (b > 0.0f ? (float)OCC_CELL + OCC_EDGE : -OCC_EDGE);
        ea[i] = a;
        eb[i] = b;
        ia[i] = a != 0.0f ? 1.0f / a : 0.0f;
    }
    nleft = 0;
    nright = 0;
    nflat = 0;
    for (i = 0; i < n; i++) {
        if (ea[i] > 0.0f) {
            left[nleft++] = i;
        } else if (ea[i] < 0.0f) {
            right[nright++] = i;
        } else {
            flat[nflat++] = i;
        }
    }

    far.f = wfar;
    far_bits = far.i;
    wox = wa > 0.0f ? 0.0f : (float)OCC_CELL;
    woy = wb > 0.0f ? 0.0f : (float)OCC_CELL;
    for (gy = ty0; gy <= ty1; gy++) {
        float y;
        float lo, hi;
        float flo, fhi;
        float w, dw;
        int full;
        int s, e;
        int ts, te;
        int gx;

        y = (float)(gy * OCC_CELL);
        /* The touched run, and on a row that has one the full run with it (occ_run2). */
        lo = (float)(tx0 * OCC_CELL);
        hi = (float)(tx1 * OCC_CELL);
        full = gy >= gy0 && gy <= gy1 && gx0 <= gx1;
        if (full) {
            flo = (float)(gx0 * OCC_CELL);
            fhi = (float)(gx1 * OCC_CELL);
            occ_run2(left, nleft, right, nright, flat, nflat, eb, et, ec, ia, y, &lo, &hi, &flo, &fhi);
        } else {
            occ_run(left, nleft, right, nright, flat, nflat, eb, et, ia, y, &lo, &hi);
        }
        if (lo > hi) {
            continue;
        }
        /*
         * The first cell whose left edge is not left of lo, ceil(lo / 16),
         * and the cell hi lies in: lo and hi are inside the touched box,
         * so from 0 to the view's width (occ_cell_floor). It was the floor
         * and, when that cell started left of lo, one more: an int turned
         * to a float and an fcom and an fnstsw; then df_ifloor's x87 chain.
         */
        ts = occ_cell_ceil(lo);
        te = occ_cell_floor(hi);
        if (ts < tx0) {
            ts = tx0;
        }
        if (te > tx1) {
            te = tx1;
        }
        if (ts > te) {
            continue;
        }
        /* The full run, inside the touched one. */
        s = te + 1;
        e = te;
        if (full) {
            if (flo <= fhi) {
                s = occ_cell_ceil(flo);
                e = occ_cell_floor(fhi);
                if (s < gx0) {
                    s = gx0;
                }
                if (e > gx1) {
                    e = gx1;
                }
                while (s <= e && !cell_in(ea, eb, ec, n, (float)(s * OCC_CELL), y)) {
                    s++;
                }
                while (e >= s && !cell_in(ea, eb, ec, n, (float)(e * OCC_CELL), y)) {
                    e--;
                }
            }
            if (s > e) {
                s = te + 1;
                e = te;
            }
        }
        w = wa * ((float)(ts * OCC_CELL) + wox) + wb * (y + woy) + wc;
        dw = wa * (float)OCC_CELL;
        /*
         * The touched run in its three parts, in order, so w steps as one
         * walk did: the cells left of the full run, listed; the full run,
         * written; the cells right of it, listed. With no full run (s past
         * e, s at te + 1) the left part is the whole touched run. Only a
         * face nearer than a cell's own cover can improve it.
         *
         * The compares are of the floats' bits (OccCellBits): w against the
         * far bound, a cell's value against its cover. A cell and the far
         * bound are never negative, and non-negative floats order as their
         * bits do; a negative w reads as a negative number, below the far
         * bound, as it is. Each float compare was an fcom and an fnstsw.
         * The render passes run the x87 at 24 bits (df_fpu_single), where
         * a float stored is the register's own value.
         */
        row = (OccCellBits *)&sc_occ[gy * OCC_W];
        base = gy * OCC_W;
        lx0 = OCC_W;
        lx1 = -1;
        for (gx = ts; gx <= te && gx < s; gx++) {
            OccFloat v;

            v.f = w;
            v.i = v.i < far_bits ? far_bits : v.i;
            w += dw;
            if (v.i > row[gx]) {
                occ_part(base + gx, f, v.f);
                lx0 = gx < lx0 ? gx : lx0;
                lx1 = gx;
            }
        }
        for (; gx <= e; gx++) {
            OccFloat v;

            v.f = w;
            v.i = v.i < far_bits ? far_bits : v.i;
            w += dw;
            if (v.i > row[gx]) {
                row[gx] = v.i;
            }
        }
        for (; gx <= te; gx++) {
            OccFloat v;

            v.f = w;
            v.i = v.i < far_bits ? far_bits : v.i;
            w += dw;
            if (v.i > row[gx]) {
                occ_part(base + gx, f, v.f);
                lx0 = gx < lx0 ? gx : lx0;
                lx1 = gx;
            }
        }
        if (lx0 <= lx1) {
            sc_part_x0 = lx0 < sc_part_x0 ? lx0 : sc_part_x0;
            sc_part_x1 = lx1 > sc_part_x1 ? lx1 : sc_part_x1;
            sc_part_y0 = gy < sc_part_y0 ? gy : sc_part_y0;
            sc_part_y1 = gy > sc_part_y1 ? gy : sc_part_y1;
        }
        if (s <= e) {
            occ_mark(s, gy);
            occ_mark(e, gy);
        }
    }
}

/*
 * One ARCH3D plane into the cells. 1 when it was drawn there.
 *
 * Only what draw_frame puts on the glass can hide anything:
 *   - a plane of two or more triangles has to face the eye, by the
 *     same normal test draw_frame uses. A single triangle is drawn
 *     from both sides, so it counts from both sides.
 *   - every triangle needs a texture slot. SLOT_NONE is never drawn.
 *
 * The loader fans a plane from its first corner: triangle k is corners
 * 0, k + 1 and k + 2, each copied from the same file point. So the
 * polygon comes back exactly when every triangle starts on corner 0
 * and on the corner the last one ended on. A mesh that is not such a
 * fan is not used as a cover. The polygon is transformed once per
 * corner and clipped once, not triangle by triangle.
 *
 * The cells need a convex outline, or a notch would be covered. After
 * clipping and projection the outline has to pass poly_convex.
 *
 * The depth is a plane through the polygon, with Newell's normal, to
 * which every corner contributes. It is pushed back to the farthest
 * corner, so a slightly bent face is never nearer than its plane. That
 * plane gives 1/z as a linear function of the pixel: the ray
 * (x', y', 1), with x' = (sx - 320) / focal, meets n.v + d = 0 at
 * z = -d / (n . ray).
 */
int occ_face(const Mesh *mesh, const Face *face, const Xf *xf,
             float hx, float hy, float focal, int slot)
{
    const Tri *tris;
    const Tri *t0;
    Cv poly[2][CV_MAX];
    float *px;
    float *py;
    float nx, ny, nz, d, side;
    float zfar, area;
    float wa, wb, wc;
    unsigned char code[CV_MAX];
    unsigned all_out, any_out;
    int t, tend;
    int n, np, k;
    int src, plane;

    tris = mesh->tris;
    tend = face->first + face->ntris;
    if (face->first < 0 || face->ntris < 1 || tend > mesh->ntris ||
        face->ntris + 2 > OCC_POLY) {
        return 0;
    }
    t0 = &tris[face->first];
    /*
     * A face's back, in mesh space before any corner is turned: the model
     * pass's own sum (modelview_faces) on the same numbers, the eye in mesh
     * space from xf_build as modelview_build has it, so a face hides only
     * when the model pass will draw it. Not below 0 by the sign of the sum
     * plus 0, exactly >= 0. It turned the normal and corner 0 to the view
     * first, 33 multiplies and adds where this is 8, half the faces a model
     * being backs.
     */
    if (face->ntris >= 2
        && !df_negative(face->nx * (t0->x[0] - xf->e[0]) + face->ny * (t0->y[0] - xf->e[1])
                        + face->nz * (t0->z[0] - xf->e[2]) + 0.0f)) {
        return 0;
    }
    xf_point(xf, t0->x[0], t0->y[0], t0->z[0], &poly[0][0]);
    /*
     * The model pass's note (Face.fan, drawmodel.c) of 1 is this fan and
     * more (one picture, the same texels): its triangles need no compare,
     * and the first one's picture is every one's.
     */
    if (face->fan == 1 && t0->slot == SLOT_NONE) {
        return 0;
    }
    for (t = face->fan == 1 ? tend : face->first; t < tend; t++) {
        const Tri *tri;

        tri = &tris[t];
        if (tri->slot == SLOT_NONE) {
            return 0;
        }
        if (t > face->first &&
            (tri->x[0] != t0->x[0] || tri->y[0] != t0->y[0] || tri->z[0] != t0->z[0] ||
             tri->x[1] != tri[-1].x[2] || tri->y[1] != tri[-1].y[2] ||
             tri->z[1] != tri[-1].z[2])) {
            return 0;
        }
    }

    /* Corner 0 is already in view space. */
    n = 1;
    xf_point(xf, t0->x[1], t0->y[1], t0->z[1], &poly[0][n++]);
    for (t = face->first; t < tend; t++) {
        xf_point(xf, tris[t].x[2], tris[t].y[2], tris[t].z[2], &poly[0][n++]);
    }
    /*
     * Each corner's planes once (cv_code): wholly behind the eye or off
     * one side is a plane every corner is beyond (no normal, no clip),
     * and until the first cut the clip below counts from the same bits.
     */
    all_out = CV_PLANES;
    any_out = 0;
    for (k = 0; k < n; k++) {
        code[k] = (unsigned char)cv_code(hx, hy, &poly[0][k]);
        all_out &= code[k];
        any_out |= code[k];
    }
    if (all_out) {
        return 0;
    }
    nx = ny = nz = 0.0f;
    side = 0.0f;
    for (k = 0; k < n; k++) {
        const Cv *p;
        const Cv *q;

        p = &poly[0][k];
        q = &poly[0][k + 1 < n ? k + 1 : 0];
        nx += (p->y - q->y) * (p->z + q->z);
        ny += (p->z - q->z) * (p->x + q->x);
        nz += (p->x - q->x) * (p->y + q->y);
    }
    if (df_bits(nx * nx + ny * ny + nz * nz) < df_bits(OCC_FLAT_NORMAL2)) {
        return 0;
    }
    /* Point the normal at the eye, the view origin, then find the back. */
    for (k = 0; k < n; k++) {
        side += nx * poly[0][k].x + ny * poly[0][k].y + nz * poly[0][k].z;
    }
    if (side > 0.0f) {
        nx = -nx;
        ny = -ny;
        nz = -nz;
    }
    d = -1.0e30f;
    for (k = 0; k < n; k++) {
        float e;

        e = -(nx * poly[0][k].x + ny * poly[0][k].y + nz * poly[0][k].z);
        if (e > d) {
            d = e;
        }
    }
    /* The eye has to be clearly in front of the plane: two squares, never negative, by their bits. */
    if (df_bits(d * d) <= df_bits(OCC_FLAT_NORMAL2 * (nx * nx + ny * ny + nz * nz))) {
        return 0;
    }

    /* Only a plane the polygon crosses cuts it; after a cut the new corners' bits are worked out again. */
    src = 0;
    for (plane = 0; plane < 5; plane++) {
        int out;

        if (!(any_out & (1u << plane))) {
            continue;
        }
        out = 0;
        for (k = 0; k < n; k++) {
            out += (code[k] >> plane) & 1u;
        }
        if (out == 0) {
            continue;
        }
        if (out == n) {
            return 0;
        }
        n = cv_clip(poly[src], n, poly[src ^ 1], plane, hx, hy);
        src ^= 1;
        if (n < 3) {
            return 0;
        }
        any_out = 0;
        for (k = 0; k < n; k++) {
            code[k] = (unsigned char)cv_code(hx, hy, &poly[src][k]);
            any_out |= code[k];
        }
    }

    /*
     * The outline goes straight into the face's slot, the next one free:
     * a face turned down below leaves it to the next face, which writes
     * it again (it was built here and copied there, a memcpy a face).
     */
    px = sc_face[slot].x;
    py = sc_face[slot].y;
    zfar = 0.0f;
    np = 0;
    for (k = 0; k < n; k++) {
        float iz, x, y;

        /* In front of the near plane, so above 0, as zfar is: their bits compare as they do. */
        if (df_bits(poly[src][k].z) > df_bits(zfar)) {
            zfar = poly[src][k].z;
        }
        /* Where the card will put the corner: camera_project's sums,
           then the snap glidedraw.c applies. See OCC_PART. */
        iz = 1.0f / poly[src][k].z;
        x = df_snap16(df_view_cx() + poly[src][k].x * focal * iz);
        y = df_snap16(df_view_cy() + poly[src][k].y * focal * iz);
        if (np > 0 && df_bits(df_absf(x - px[np - 1])) < df_bits(OCC_DUP)
            && df_bits(df_absf(y - py[np - 1])) < df_bits(OCC_DUP)) {
            continue;
        }
        px[np] = x;
        py[np] = y;
        np++;
    }
    if (np > 1 && df_absf(px[0] - px[np - 1]) < OCC_DUP && df_absf(py[0] - py[np - 1]) < OCC_DUP) {
        np--;
    }
    if (np < 3) {
        return 0;
    }
    /* occ_fill wants the outline turning left. A face seen from its back
       (a single triangle) arrives turning right. */
    area = poly_area2(px, py, np);
    if (area < 0.0f) {
        for (k = 0; k < np / 2; k++) {
            float x, y;

            x = px[k];
            y = py[k];
            px[k] = px[np - 1 - k];
            py[k] = py[np - 1 - k];
            px[np - 1 - k] = x;
            py[np - 1 - k] = y;
        }
        area = -area;
    }
    /* Twice the area. A sliver of a face still closes a seam, so the
       bar is a quarter of a cell, not a cell. */
    if (area < 2.0f * OCC_FACE_AREA || !poly_convex(px, py, np)) {
        return 0;
    }
    wa = -nx / (d * focal);
    wb = -ny / (d * focal);
    wc = -(nz - nx * (df_view_cx()) / focal -
           ny * (df_view_cy()) / focal) / d;
    sc_face[slot].n = np;
    occ_fill(slot, wa, wb, wc, 1.0f / zfar);
    return 1;
}
