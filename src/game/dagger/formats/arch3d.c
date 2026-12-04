#include "game/dagger/formats/arch3d.h"
#include "engine/core/mem.h"
#include "engine/scene/scene.h"

#define MAX_FACE 24
/* The gate's pavement shares y=0 with the exterior ground tiles. */
#define GATE_OPEN_MODEL 446u
#define GATE_CLOSED_MODEL 447u
#define GATE_PAVEMENT_LIFT 2.0f
/* Corners a face may have once weld has inserted its neighbours' corners. */
#define WELD_MAX 32
/*
 * How far off an edge, in file units (1/256 of a world unit), a point
 * may sit and still be welded into it, and how far from either end it
 * has to be. 16 is 1/16 of a world unit, well under any real feature.
 */
#define WELD_NEAR 16.0
/* WELD_NEAR as whole units, and one more for rounding: a box round what may lie within WELD_NEAR. */
#define WELD_MARGIN ((int)WELD_NEAR + 1)
/*
 * Face corners of one model weld looks at; past this the model is not
 * welded. The most in ARCH3D.BSA is 2720, model 451. The tables below
 * are static, about 84 bytes a corner: some 260 KB.
 */
#define WELD_POINTS 3072
/*
 * A file point no farther than this from the straight line between its
 * neighbours, in file units, is on that edge, not a corner: 4 is 1/64
 * of a world unit. The thinnest real feature, a 2-unit door jamb, puts
 * its corners about 100 units off.
 */
#define STRAIGHT_NEAR 4.0
#define POINT_DIV 256.0f
#define UV_DIV 16.0f

static int g_uv_fail;
static int g_bad_refs;
/* decode_plane runs three times a model; it counts bad references once. */
static int g_counting;

int arch3d_uv_failures(void)
{
    return g_uv_fail;
}

int arch3d_bad_refs(void)
{
    return g_bad_refs;
}

typedef struct Pt {
    int x, y, z;
    int u, v;
} Pt;

static void uv_unpack(int *u)
{
    int next_mult;
    int prev_mult;
    int mult;

    /* Ids under 905 store a few UVs packed against a multiple of 8192. */
    if (*u > -14336 && *u < 14336 && *u != -7168) {
        return;
    }
    next_mult = *u - 1;
    next_mult = next_mult >> 13;
    next_mult++;
    next_mult = next_mult << 13;
    prev_mult = next_mult - 8192;
    if (*u - prev_mult < next_mult - *u) {
        mult = prev_mult;
    } else {
        mult = next_mult;
    }
    *u -= mult;
}

/*
 * A C cast's cut toward zero, for |v| below 2^31, without the cast's x87
 * rounding-mode switch (fnstcw, fldcw, fistp, fldcw, about 30 cycles on
 * a Pentium; df_ifloord). A float given here is exact as a double, so
 * the result is the cast's.
 */
static int itrunc(double v)
{
    return v < 0.0 ? -df_ifloord(-v) : df_ifloord(v);
}

static int face_uv(const Pt *in, int n, int *ou, int *ov)
{
    float p0x, p0y, p0z, p1x, p1y, p1z, p2x, p2y, p2z;
    float v0x, v0y, v0z, v1x, v1y, v1z;
    float d00, d10, scale;
    float x0, y0, x1, y1, x2, y2;
    float u0, u1, u2, v0, v1, v2;
    float det;
    float xi0, xi1, xi2, yi0, yi1, yi2, zi0, zi1, zi2;
    float ua, ub, ud, va, vb, vd;
    int i;

    if (n < 3) {
        return 0;
    }
    p0x = (float)in[0].x;
    p0y = (float)in[0].y;
    p0z = (float)in[0].z;
    p1x = (float)in[1].x;
    p1y = (float)in[1].y;
    p1z = (float)in[1].z;
    p2x = (float)in[2].x;
    p2y = (float)in[2].y;
    p2z = (float)in[2].z;
    v0x = p1x - p0x;
    v0y = p1y - p0y;
    v0z = p1z - p0z;
    v1x = p2x - p0x;
    v1y = p2y - p0y;
    v1z = p2z - p0z;
    d00 = v0x * v0x + v0y * v0y + v0z * v0z;
    if (d00 < 1.0f) {
        return 0;
    }
    d10 = v1x * v0x + v1y * v0y + v1z * v0z;
    scale = d10 / d00;
    v1x -= v0x * scale;
    v1y -= v0y * scale;
    v1z -= v0z * scale;
    {
        float s;

        s = v0x * v0x + v0y * v0y + v0z * v0z;
        __asm__ __volatile__("fsqrt" : "=t"(s) : "0"(s));
        if (s < 1.0e-8f) {
            return 0;
        }
        v0x /= s;
        v0y /= s;
        v0z /= s;
        s = v1x * v1x + v1y * v1y + v1z * v1z;
        __asm__ __volatile__("fsqrt" : "=t"(s) : "0"(s));
        if (s < 1.0e-8f) {
            return 0;
        }
        v1x /= s;
        v1y /= s;
        v1z /= s;
    }
    x0 = (float)itrunc(p0x * v0x + p0y * v0y + p0z * v0z);
    y0 = (float)itrunc(p0x * v1x + p0y * v1y + p0z * v1z);
    x1 = (float)itrunc(p1x * v0x + p1y * v0y + p1z * v0z);
    y1 = (float)itrunc(p1x * v1x + p1y * v1y + p1z * v1z);
    x2 = (float)itrunc(p2x * v0x + p2y * v0y + p2z * v0z);
    y2 = (float)itrunc(p2x * v1x + p2y * v1y + p2z * v1z);
    u0 = (float)in[0].u;
    v0 = (float)in[0].v;
    u1 = (float)in[0].u + (float)in[1].u;
    v1 = (float)in[0].v + (float)in[1].v;
    u2 = u1 + (float)in[2].u;
    v2 = v1 + (float)in[2].v;
    det = x0 * y1 + y0 * x2 + x1 * y2 - y1 * x2 - y0 * x1 - x0 * y2;
    if (det == 0.0f) {
        return 0;
    }
    xi0 = (y1 - y2) / det;
    xi1 = (-x1 + x2) / det;
    xi2 = (x1 * y2 - x2 * y1) / det;
    yi0 = (-y0 + y2) / det;
    yi1 = (x0 - x2) / det;
    yi2 = (-x0 * y2 + x2 * y0) / det;
    zi0 = (y0 - y1) / det;
    zi1 = (-x0 + x1) / det;
    zi2 = (x0 * y1 - x1 * y0) / det;
    ua = u0 * xi0 + u1 * yi0 + u2 * zi0;
    ub = u0 * xi1 + u1 * yi1 + u2 * zi1;
    ud = u0 * xi2 + u1 * yi2 + u2 * zi2;
    va = v0 * xi0 + v1 * yi0 + v2 * zi0;
    vb = v0 * xi1 + v1 * yi1 + v2 * zi1;
    vd = v0 * xi2 + v1 * yi2 + v2 * zi2;
    for (i = 0; i < n; i++) {
        if (i == 0) {
            ou[i] = in[0].u;
            ov[i] = in[0].v;
        } else if (i == 1) {
            ou[i] = in[0].u + in[1].u;
            ov[i] = in[0].v + in[1].v;
        } else if (i == 2) {
            ou[i] = in[0].u + in[1].u + in[2].u;
            ov[i] = in[0].v + in[1].v + in[2].v;
        } else {
            float px, py, pz, s, t;

            px = (float)in[i].x;
            py = (float)in[i].y;
            pz = (float)in[i].z;
            s = (float)itrunc(px * v0x + py * v0y + pz * v0z);
            t = (float)itrunc(px * v1x + py * v1y + pz * v1z);
            ou[i] = itrunc(s * ua + t * ub + ud);
            ov[i] = itrunc(s * va + t * vb + vd);
        }
    }
    return 1;
}

/*
 * The corner to fan from: the one whose triangle with its next two
 * corners is largest, so push_face takes a real normal from the first
 * triangle. A corner weld inserted along an edge next to the apex makes
 * a zero-area triangle; the card skips it, and it keeps the fan exact,
 * which draw.c and the occlusion pass need. In ARCH3D.BSA 2 faces are
 * not convex, and their fans from this corner still cover them exactly.
 */
static int fan_apex(const Pt *pts, int n)
{
    double best;
    int apex;
    int k;

    best = -1.0;
    apex = 0;
    for (k = 0; k < n; k++) {
        const Pt *a;
        const Pt *b;
        const Pt *c;
        double ax, ay, az, bx, by, bz, cx, cy, cz, d;

        a = &pts[k];
        b = &pts[(k + 1) % n];
        c = &pts[(k + 2) % n];
        ax = (double)(b->x - a->x);
        ay = (double)(b->y - a->y);
        az = (double)(b->z - a->z);
        bx = (double)(c->x - a->x);
        by = (double)(c->y - a->y);
        bz = (double)(c->z - a->z);
        cx = ay * bz - az * by;
        cy = az * bx - ax * bz;
        cz = ax * by - ay * bx;
        d = cx * cx + cy * cy + cz * cz;
        if (d > best) {
            best = d;
            apex = k;
        }
    }
    return apex;
}

static void emit_tri(Mesh *mesh, int cap, const Pt *pts, const int *uv_u, const int *uv_v,
                      int i0, int i1, int i2, df_u16 file, df_u16 image)
{
    Tri *t;
    int k;
    int idx[3];

    if (mesh->ntris >= cap || i0 == i1 || i1 == i2 || i0 == i2) {
        return;
    }
    idx[0] = i0;
    idx[1] = i1;
    idx[2] = i2;
    t = &mesh->tris[mesh->ntris];
    for (k = 0; k < 3; k++) {
        int p;

        p = idx[k];
        t->x[k] = (float)pts[p].x / POINT_DIV;
        /* File Y grows downward. The camera treats larger Y as up. */
        t->y[k] = -(float)pts[p].y / POINT_DIV;
        t->z[k] = (float)pts[p].z / POINT_DIV;
        t->u[k] = (float)uv_u[p] / UV_DIV;
        t->v[k] = (float)uv_v[p] / UV_DIV;
    }
    t->tex_file = file;
    t->tex_image = image;
    t->slot = 0xffff;
    mesh->ntris++;
}

/*
 * A plane's floor sound, byte 4 of its 8-byte header (Daggerfall Unity's
 * PlaneHeader Unknown2): FALL.EXE's floor_sound, 0 stone, 1 wood, 2 land,
 * 3 snow, 4 shallow water, which picks a step's clip on that floor
 * (daggerfall-decomp docs/sound-and-music.md, section 4). In ARCH3D.BSA
 * all but 190 of 204,402 planes are stone; wood on 21 models, land on 29.
 */
#define PLANE_SURFACE 4

/* The plane's floor sound on the triangles emit_fan made for it, from first on (Tri.surface). */
static void set_surface(Mesh *mesh, int first, df_u8 surface)
{
    int t;

    for (t = first; t < mesh->ntris; t++) {
        mesh->tris[t].surface = surface;
    }
}

/* Triangles emit_fan makes for this face: a fan over every point. */
static int tri_count(const Pt *pts, int npts)
{
    (void)pts;
    return npts >= 3 ? npts - 2 : 0;
}

/*
 * One plane. 1 means pts and tex are filled. 0 means this plane was
 * skipped and *p advanced. -1 means the record ends here.
 */
static int decode_plane(const df_u8 *rec, df_u32 size, df_u32 *p_io,
                        int v25, df_i32 point_off, df_i32 point_end, df_u32 id,
                        Pt *pts, int *npts_out, df_u16 *tex_out)
{
    df_u32 p;
    int npts;
    int k;

    p = *p_io;
    if (p + 8 > size) {
        return -1;
    }
    npts = rec[p];
    *tex_out = df_ru16(rec + p + 2);
    p += 8;
    if (npts < 3 || npts > MAX_FACE) {
        if (npts > MAX_FACE || p + (df_u32)npts * 8 > size) {
            return -1;
        }
        *p_io = p + (df_u32)npts * 8;
        return 0;
    }
    if (p + (df_u32)npts * 8 > size) {
        return -1;
    }
    for (k = 0; k < npts; k++) {
        df_i32 off;
        df_i32 u;
        df_i32 v;
        df_i32 pp;

        off = df_ri32(rec + p);
        u = df_ri16(rec + p + 4);
        v = df_ri16(rec + p + 6);
        p += 8;
        if (k < 3 && id < 905) {
            uv_unpack(&u);
            uv_unpack(&v);
        }
        /*
         * A point reference is a byte offset into the point table. In
         * v2.6 and v2.7 the table's points are 12 bytes, so it is the
         * offset itself. In v2.5 it counts 4 bytes a point: index * 4.
         * It used to be read as an index, multiplied by 12, which sent
         * the 8 v2.5 records in ARCH3D.BSA (41500-41505, 41509, 41510)
         * three times past their tables into the rest of the file:
         * points in the millions and faces collapsed to one point.
         * Only points inside the table are taken now.
         */
        if (v25) {
            pp = point_off + (off / 4) * 12;
        } else {
            pp = point_off + off;
        }
        if (off < 0 || pp < point_off || pp + 12 > point_end || (df_u32)pp + 12 > size) {
            /* This face only: the next plane starts after its references. */
            g_bad_refs += g_counting;
            *p_io = *p_io + 8u + (df_u32)npts * 8u;
            return 0;
        }
        pts[k].x = df_ri32(rec + pp);
        pts[k].y = df_ri32(rec + pp + 4);
        pts[k].z = df_ri32(rec + pp + 8);
        pts[k].u = u;
        pts[k].v = v;
    }
    *p_io = p;
    *npts_out = npts;
    return 1;
}

/*
 * The cross product of the emitted winding points away from the side
 * you are meant to see. A ground quad does the same: its winding points
 * down, and the patch normal is stored pointing up. Flip this one too,
 * so instance_faces keeps the near wall instead of the far one.
 */
static void push_face(Mesh *mesh, int first)
{
    Tri *t;
    float ax, ay, az;
    float bx, by, bz;
    Face *f;

    if (!mesh->faces || mesh->nfaces >= mesh->face_cap || mesh->ntris <= first) {
        return;
    }
    t = &mesh->tris[first];
    ax = t->x[1] - t->x[0];
    ay = t->y[1] - t->y[0];
    az = t->z[1] - t->z[0];
    bx = t->x[2] - t->x[0];
    by = t->y[2] - t->y[0];
    bz = t->z[2] - t->z[0];
    f = &mesh->faces[mesh->nfaces];
    f->nx = az * by - ay * bz;
    f->ny = ax * bz - az * bx;
    f->nz = ay * bx - ax * by;
    /*
     * Unit length: outdoors a face's light is one dot product with the
     * sun a frame (docs/daylight.md). Everything else reads only its
     * sign or normalises it again.
     */
    {
        float len;

        len = f->nx * f->nx + f->ny * f->ny + f->nz * f->nz;
        if (len > 1.0e-12f) {
            __asm__ __volatile__("fsqrt" : "=t"(len) : "0"(len));
            f->nx /= len;
            f->ny /= len;
            f->nz /= len;
        }
    }
    f->first = first;
    f->ntris = mesh->ntris - first;
    mesh->nfaces++;
}

/* Texel coordinates for each file point, uv_u and uv_v in 1/UV_DIV texel. */
static void plane_uv(const Pt *pts, int npts, int *uv_u, int *uv_v)
{
    int k;

    if (npts == 3) {
        uv_u[0] = pts[0].u;
        uv_v[0] = pts[0].v;
        uv_u[1] = pts[0].u + pts[1].u;
        uv_v[1] = pts[0].v + pts[1].v;
        uv_u[2] = uv_u[1] + pts[2].u;
        uv_v[2] = uv_v[1] + pts[2].v;
    } else if (!face_uv(pts, npts, uv_u, uv_v)) {
        g_uv_fail++;
        uv_u[0] = pts[0].u;
        uv_v[0] = pts[0].v;
        uv_u[1] = pts[0].u + pts[1].u;
        uv_v[1] = pts[0].v + pts[1].v;
        uv_u[2] = uv_u[1] + pts[2].u;
        uv_v[2] = uv_v[1] + pts[2].v;
        for (k = 3; k < npts; k++) {
            uv_u[k] = uv_u[2];
            uv_v[k] = uv_v[2];
        }
    }
}

/* Squared distance of p from the line through a and b, in file units. */
static double off_line2(const Pt *a, const Pt *b, const Pt *p)
{
    double ex, ey, ez, px, py, pz, cx, cy, cz, len2;

    ex = (double)b->x - a->x;
    ey = (double)b->y - a->y;
    ez = (double)b->z - a->z;
    px = (double)p->x - a->x;
    py = (double)p->y - a->y;
    pz = (double)p->z - a->z;
    len2 = ex * ex + ey * ey + ez * ez;
    if (len2 <= 0.0) {
        return px * px + py * py + pz * pz;
    }
    cx = py * ez - pz * ey;
    cy = pz * ex - px * ez;
    cz = px * ey - py * ex;
    return (cx * cx + cy * cy + cz * cz) / len2;
}

/*
 * Drops the file points that lie on the straight line between their
 * neighbours, and repeats, so only the outline's real corners stay.
 * A point the file puts along an edge is often where the next face
 * ends; weld puts it back exactly where another face of this model
 * has a corner. Kept everywhere, it put a corner on a model's outer
 * edge that the next model's face, along the same line, does not have:
 * a new T-junction between two models, in the stair hall's floor.
 *
 * This is a distance test. The old loader used the turn seen from two
 * points back, under 0.6 degrees, and on a 2-unit door jamb or frame a
 * real corner turns less than that: 477 faces lost a triangle-sized
 * piece, up to 16% of their area. uv_u may be 0.
 */
static int straighten(Pt *pts, int n, int *uv_u, int *uv_v)
{
    int changed;

    do {
        int i;

        changed = 0;
        for (i = 0; i < n && n > 3; i++) {
            const Pt *a;
            const Pt *b;
            int k;

            a = &pts[(i + n - 1) % n];
            b = &pts[(i + 1) % n];
            if (off_line2(a, b, &pts[i]) > STRAIGHT_NEAR * STRAIGHT_NEAR) {
                continue;
            }
            /* Only a point between its neighbours, not a spike back along the line. */
            if (((double)pts[i].x - a->x) * ((double)b->x - pts[i].x)
                + ((double)pts[i].y - a->y) * ((double)b->y - pts[i].y)
                + ((double)pts[i].z - a->z) * ((double)b->z - pts[i].z) < 0.0) {
                continue;
            }
            for (k = i; k < n - 1; k++) {
                pts[k] = pts[k + 1];
                if (uv_u) {
                    uv_u[k] = uv_u[k + 1];
                    uv_v[k] = uv_v[k + 1];
                }
            }
            n--;
            changed = 1;
            i--;
        }
    } while (changed);
    return n;
}

/*
 * Every face's real corners in one model, and which face each belongs
 * to, filled before the model's triangles are made. g_corners is -1
 * when a model has more than WELD_POINTS; it is then not welded.
 */
static int g_cx[WELD_POINTS];
static int g_cy[WELD_POINTS];
static int g_cz[WELD_POINTS];
static int g_cface[WELD_POINTS];
/* The corner before and after each corner in its own face. */
static Pt g_cprev[WELD_POINTS];
static Pt g_cnext[WELD_POINTS];
static int g_corners;

static void corners_add(const Pt *pts, int n, int face)
{
    int i;

    for (i = 0; i < n && g_corners >= 0; i++) {
        if (g_corners >= WELD_POINTS) {
            g_corners = -1;
            return;
        }
        g_cx[g_corners] = pts[i].x;
        g_cy[g_corners] = pts[i].y;
        g_cz[g_corners] = pts[i].z;
        g_cface[g_corners] = face;
        g_cprev[g_corners] = pts[(i + n - 1) % n];
        g_cnext[g_corners] = pts[(i + 1) % n];
        g_corners++;
    }
}

/*
 * The corners in order of x (g_byx, indices into the tables above), so
 * a face looks only at those inside its own box: a corner on one of its
 * edges is. Scanning every corner of the model for every face was the
 * whole cost of a big model, 7 ms on the host for model 451, a quarter
 * second on the 233, when a streamed town met it (docs/streaming.md).
 */
static int g_byx[WELD_POINTS];
/*
 * And in order of y and of z: a face scans the run of whichever axis
 * its box holds the fewest corners along (a long wall down x is narrow
 * in z). The corners found are the same on any axis.
 */
static int g_byy[WELD_POINTS];
static int g_byz[WELD_POINTS];

/* A radix digit: 8 bits, four passes over a 32-bit key. */
#define SORT_DIGIT_BITS 8
#define SORT_DIGITS (1 << SORT_DIGIT_BITS)
#define SORT_PASSES (32 / SORT_DIGIT_BITS)
/* Flips a signed key's sign bit, so its bits sort as the number does. */
#define SORT_SIGN 0x80000000u
static int g_sort_tmp[WELD_POINTS];

/*
 * The corners' numbers in order of key[], ties by number: a radix sort,
 * least digit first, each pass stable, so a tie keeps the order of the
 * numbers and the order is the table's, as the shell sort before it
 * gave, in four passes, not some hundred thousand comparisons.
 */
static void corners_by(const int *key, int *by)
{
    int count[SORT_DIGITS];
    int pass;
    int i;
    int *from;
    int *to;

    for (i = 0; i < g_corners; i++) {
        by[i] = i;
    }
    from = by;
    to = g_sort_tmp;
    for (pass = 0; pass < SORT_PASSES; pass++) {
        int shift;
        int sum;

        shift = pass * SORT_DIGIT_BITS;
        for (i = 0; i < SORT_DIGITS; i++) {
            count[i] = 0;
        }
        for (i = 0; i < g_corners; i++) {
            count[(((df_u32)key[from[i]] ^ SORT_SIGN) >> shift) & (SORT_DIGITS - 1)]++;
        }
        sum = 0;
        for (i = 0; i < SORT_DIGITS; i++) {
            int c;

            c = count[i];
            count[i] = sum;
            sum += c;
        }
        for (i = 0; i < g_corners; i++) {
            int v;

            v = from[i];
            to[count[(((df_u32)key[v] ^ SORT_SIGN) >> shift) & (SORT_DIGITS - 1)]++] = v;
        }
        from = to;
        to = from == by ? g_sort_tmp : by;
    }
    /* An even number of passes ends back in by. */
}

static void corners_sort(void)
{
    if (g_corners < 1) {
        return;
    }
    corners_by(g_cx, g_byx);
    corners_by(g_cy, g_byy);
    corners_by(g_cz, g_byz);
}

/* The first of the corners sorted by[] on key[] at or past v: a binary search. */
static int corners_from(const int *key, const int *by, int v)
{
    int lo;
    int hi;

    lo = 0;
    hi = g_corners;
    while (lo < hi) {
        int mid;

        mid = (lo + hi) / 2;
        if (key[by[mid]] < v) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

static int g_cand[WELD_POINTS];
static int g_ncand;
static double g_near_x[WELD_POINTS];
static double g_near_y[WELD_POINTS];
static double g_near_z[WELD_POINTS];
static int g_near_k[WELD_POINTS];

/*
 * Welds T-junctions inside one model, at load. Where another face of
 * the same model runs along one of this face's edges and ends inside
 * it, a corner of that face lies on the edge, within WELD_NEAR of the
 * line and at least that far from both ends, and the card left a crack
 * along the seam, a pixel here and there that the occlusion pass also
 * has to treat as open. A corner where a face only touches the edge
 * from another direction, such as the end of a crossing wall, closes no
 * seam; inserting it would only put a corner on the model's outer edge
 * that the next model's face does not have, so it is left out. weld inserts a corner
 * there, on the edge itself, in order along it, with the edge's texel
 * coordinates interpolated, exact for the face's flat mapping. Then the
 * two faces share the seam exactly. uv_u may be 0 to count only.
 * Returns the new corner count, never past WELD_MAX. Only one model's
 * corners are seen: a seam between two placed models is as the file
 * has it.
 */
static int weld(int face, Pt *pts, int n, int *uv_u, int *uv_v)
{
    Pt out[WELD_MAX];
    int ou[WELD_MAX];
    int ov[WELD_MAX];
    double nx, ny, nz, nl, d0;
    int near;
    int m;
    int i;
    int k;

    if (g_corners < 1 || n < 3) {
        return n;
    }
    nx = 0.0;
    ny = 0.0;
    nz = 0.0;
    for (i = 0; i < n; i++) {
        const Pt *a;
        const Pt *b;

        a = &pts[i];
        b = &pts[(i + 1) % n];
        nx += ((double)a->y - b->y) * ((double)a->z + b->z);
        ny += ((double)a->z - b->z) * ((double)a->x + b->x);
        nz += ((double)a->x - b->x) * ((double)a->y + b->y);
    }
    nl = nx * nx + ny * ny + nz * nz;
    if (nl <= 0.0) {
        return n;
    }
    __asm__ __volatile__("fsqrt" : "=t"(nl) : "0"(nl));
    nx /= nl;
    ny /= nl;
    nz /= nl;
    d0 = nx * pts[0].x + ny * pts[0].y + nz * pts[0].z;
    /*
     * Only another face's corners on this face's plane, inside its box,
     * can lie on its edges: the box's run of the corners by x, then y and
     * z, then the plane. Gathered in the table's order, as a scan of
     * every corner had them, so the weld is the same to the bit.
     */
    {
        int bx0, bx1, by0, by1, bz0, bz1;
        int lo;
        int hi;

        bx0 = bx1 = pts[0].x;
        by0 = by1 = pts[0].y;
        bz0 = bz1 = pts[0].z;
        for (i = 1; i < n; i++) {
            bx0 = pts[i].x < bx0 ? pts[i].x : bx0;
            bx1 = pts[i].x > bx1 ? pts[i].x : bx1;
            by0 = pts[i].y < by0 ? pts[i].y : by0;
            by1 = pts[i].y > by1 ? pts[i].y : by1;
            bz0 = pts[i].z < bz0 ? pts[i].z : bz0;
            bz1 = pts[i].z > bz1 ? pts[i].z : bz1;
        }
        /* WELD_NEAR off a line, and its rounding: a margin of a little more. */
        bx0 -= WELD_MARGIN;
        bx1 += WELD_MARGIN;
        by0 -= WELD_MARGIN;
        by1 += WELD_MARGIN;
        bz0 -= WELD_MARGIN;
        bz1 += WELD_MARGIN;
        /* Each axis's run of corners inside the box, and the shortest of the three scanned. */
        {
            int run;
            int from;
            int end;
            const int *by;

            lo = corners_from(g_cx, g_byx, bx0);
            hi = corners_from(g_cx, g_byx, bx1 + 1);
            by = g_byx;
            run = hi - lo;
            from = corners_from(g_cy, g_byy, by0);
            end = corners_from(g_cy, g_byy, by1 + 1);
            if (end - from < run) {
                lo = from;
                hi = end;
                by = g_byy;
                run = end - from;
            }
            from = corners_from(g_cz, g_byz, bz0);
            end = corners_from(g_cz, g_byz, bz1 + 1);
            if (end - from < run) {
                lo = from;
                hi = end;
                by = g_byz;
            }
            g_ncand = 0;
            for (i = lo; i < hi; i++) {
                k = by[i];
                if (g_cx[k] < bx0 || g_cx[k] > bx1 || g_cy[k] < by0 || g_cy[k] > by1 || g_cz[k] < bz0 || g_cz[k] > bz1) {
                    continue;
                }
                /* In the table's order: an insertion, the run is short. */
                {
                    int j;

                    for (j = g_ncand; j > 0 && g_cand[j - 1] > k; j--) {
                        g_cand[j] = g_cand[j - 1];
                    }
                    g_cand[j] = k;
                    g_ncand++;
                }
            }
        }
    }
    near = 0;
    for (i = 0; i < g_ncand; i++) {
        double x, y, z, d;

        k = g_cand[i];
        if (g_cface[k] == face) {
            continue;
        }
        x = (double)g_cx[k];
        y = (double)g_cy[k];
        z = (double)g_cz[k];
        d = nx * x + ny * y + nz * z - d0;
        if (d < -WELD_NEAR || d > WELD_NEAR) {
            continue;
        }
        g_near_x[near] = x;
        g_near_y[near] = y;
        g_near_z[near] = z;
        g_near_k[near] = k;
        near++;
    }
    m = 0;
    for (i = 0; i < n && m < WELD_MAX; i++) {
        const Pt *a;
        const Pt *b;
        double ex, ey, ez, len2, len;
        double hit_t[WELD_MAX];
        int gx0, gx1, gy0, gy1, gz0, gz1;
        int nh;
        int h;

        a = &pts[i];
        b = &pts[(i + 1) % n];
        out[m] = *a;
        ou[m] = uv_u ? uv_u[i] : 0;
        ov[m] = uv_v ? uv_v[i] : 0;
        m++;
        ex = (double)b->x - a->x;
        ey = (double)b->y - a->y;
        ez = (double)b->z - a->z;
        len2 = ex * ex + ey * ey + ez * ez;
        if (len2 < 4.0 * WELD_NEAR * WELD_NEAR) {
            continue;
        }
        len = len2;
        __asm__ __volatile__("fsqrt" : "=t"(len) : "0"(len));
        /*
         * A corner within WELD_NEAR of the edge lies in the edge's box
         * grown by WELD_MARGIN: whole numbers, compared before the
         * divide, so the corners the tests below take are the same and
         * most others cost no divide.
         */
        gx0 = (a->x < b->x ? a->x : b->x) - WELD_MARGIN;
        gx1 = (a->x > b->x ? a->x : b->x) + WELD_MARGIN;
        gy0 = (a->y < b->y ? a->y : b->y) - WELD_MARGIN;
        gy1 = (a->y > b->y ? a->y : b->y) + WELD_MARGIN;
        gz0 = (a->z < b->z ? a->z : b->z) - WELD_MARGIN;
        gz1 = (a->z > b->z ? a->z : b->z) + WELD_MARGIN;
        nh = 0;
        for (k = 0; k < near; k++) {
            double px, py, pz, t, cx, cy, cz;
            int c;

            c = g_near_k[k];
            if (g_cx[c] < gx0 || g_cx[c] > gx1 || g_cy[c] < gy0 || g_cy[c] > gy1 || g_cz[c] < gz0 || g_cz[c] > gz1) {
                continue;
            }
            px = g_near_x[k] - a->x;
            py = g_near_y[k] - a->y;
            pz = g_near_z[k] - a->z;
            t = (px * ex + py * ey + pz * ez) / len2;
            if (t * len < WELD_NEAR || (1.0 - t) * len < WELD_NEAR) {
                continue;
            }
            cx = px - t * ex;
            cy = py - t * ey;
            cz = pz - t * ez;
            if (cx * cx + cy * cy + cz * cz > WELD_NEAR * WELD_NEAR) {
                continue;
            }
            /* The other face has to run along this edge from that corner. */
            if (off_line2(a, b, &g_cprev[g_near_k[k]]) > WELD_NEAR * WELD_NEAR
                && off_line2(a, b, &g_cnext[g_near_k[k]]) > WELD_NEAR * WELD_NEAR) {
                continue;
            }
            /* Several faces may share that corner: insert it once. */
            for (h = 0; h < nh; h++) {
                if ((t - hit_t[h]) * len < 1.0 && (hit_t[h] - t) * len < 1.0) {
                    break;
                }
            }
            if (h < nh || nh >= WELD_MAX) {
                continue;
            }
            /* In order along the edge. */
            for (h = nh; h > 0 && hit_t[h - 1] > t; h--) {
                hit_t[h] = hit_t[h - 1];
            }
            hit_t[h] = t;
            nh++;
        }
        for (h = 0; h < nh && m < WELD_MAX; h++) {
            double t;

            /*
             * Where the edge passes the corner, not the corner itself,
             * which may sit up to WELD_NEAR off the line: that would
             * bend this edge against whatever lies along the rest of it.
             */
            t = hit_t[h];
            out[m].x = a->x + (int)(ex * t + (ex * t >= 0.0 ? 0.5 : -0.5));
            out[m].y = a->y + (int)(ey * t + (ey * t >= 0.0 ? 0.5 : -0.5));
            out[m].z = a->z + (int)(ez * t + (ez * t >= 0.0 ? 0.5 : -0.5));
            out[m].u = 0;
            out[m].v = 0;
            if (uv_u) {
                ou[m] = uv_u[i] + (int)((double)(uv_u[(i + 1) % n] - uv_u[i]) * t
                                        + (t >= 0.0 ? 0.5 : -0.5));
                ov[m] = uv_v[i] + (int)((double)(uv_v[(i + 1) % n] - uv_v[i]) * t
                                        + (t >= 0.0 ? 0.5 : -0.5));
            }
            m++;
        }
    }
    if (m == n) {
        return n;
    }
    for (i = 0; i < m; i++) {
        pts[i] = out[i];
        if (uv_u) {
            uv_u[i] = ou[i];
            uv_v[i] = ov[i];
        }
    }
    return m;
}

/*
 * Slits (docs/culling.md, Slits): a face that stops short of a face of
 * the same model it would meet square, across a gap the void shows
 * through. Model 61218, the hold's stair, has twelve treads and risers
 * ending 2 units short of its own side wall: a black slit full height.
 * Across ARCH3D.BSA, 827 models have such a face.
 *
 * A face F closes onto a face G of its model when: they meet near square
 * (|nF . nG| at most SLIT_SQUARE), all F's corners are on one side of G's
 * plane, none on it (nearer than SLIT_TOUCH: F meets G already, a trim's
 * side), the nearest within SLIT_GAP; some corner within SLIT_GAP has its
 * foot on G's plane inside G (F's edge runs along G: a stair's side wall
 * follows its steps, and a tread's nose stands just past its outline);
 * and no other face of the model lies between any such corner and its
 * foot (a wall's back face, past its front). Those
 * corners then move onto G's plane along G's normal, which, F being
 * square to G, keeps F flat; their texels follow F's mapping. Each
 * corner goes to the nearest G it closes onto, so a tread between two
 * walls closes at both ends. The moves are found once from the corner table and
 * made to the table (so weld sees them) and to each pass's face.
 */
#define SLIT_SQUARE 0.1
#define SLIT_GAP (3.0 * POINT_DIV)
#define SLIT_TOUCH (0.25 * POINT_DIV)
/* How far outside G a foot may fall and count as on it: WELD_NEAR. */
#define SLIT_INSIDE WELD_NEAR
/* Faces of one model the pass looks at: the file's most (arch3d_load refuses more). */
#define SLIT_FACES 4096

/* Each face's corners in the corner table, its plane and its box; g_sn 0 for a face not there. */
static short g_sfirst[SLIT_FACES];
static df_u8 g_sn[SLIT_FACES];
static float g_snx[SLIT_FACES];
static float g_sny[SLIT_FACES];
static float g_snz[SLIT_FACES];
static double g_sd[SLIT_FACES];
static int g_sbox[SLIT_FACES][6];
/* The faces in order of their boxes' lowest x, so a face looks only at those whose box can reach its own. */
static short g_sbyx[SLIT_FACES];
static int g_nsbyx;
/* Each corner's move onto the plane it closes on, in file units; 0 for none. */
static int g_smx[WELD_POINTS];
static int g_smy[WELD_POINTS];
static int g_smz[WELD_POINTS];
/* 1 when this model's moves were found (its corners fit the table). */
static int g_slit_ok;
static int g_slit_faces;

/*
 * The faces by where they stand, for the pairs a face may close onto (slit_find) and the faces that may lie between (slit_between): a grid of
 * SLIT_GRID cells a side over the model's box, each face listed in every cell its box reaches (all three axes: a house's storeys stand over
 * one another, and a grid over x and z alone gave a face every floor above and below it). A face asked only the faces of the
 * cells its box, SLIT_GAP wider, reaches. It walked every face whose box began left of its own end along x: 11.8 million box tests over
 * ARCH3D.BSA, a third of every model's load, and a town's largest model parsed in a stream's step in 1.7 ms on the host (some 100 ms of the
 * 233). The pairs found are the same: a face takes, of the nearest faces it closes onto, the one the x-sorted walk met last (its rank,
 * g_srank), whatever the order the grid gives them in. A model whose faces would list past SLIT_GRID_REFS keeps the walk.
 */
#define SLIT_GRID 16
#define SLIT_CELLS (SLIT_GRID * SLIT_GRID * SLIT_GRID)
#define SLIT_GRID_REFS 65536
/* A model of fewer faces than this walks them: the grid's making costs more than it saves there, and most models are small. */
#define SLIT_GRID_FACES 96
static int g_sg_first[SLIT_CELLS + 1];
static short g_sg_ref[SLIT_GRID_REFS];
/* The grid's lowest corner and one over a cell's side, each axis: a value's cell is a multiply. */
static int g_sg_lo[3];
static double g_sg_inv[3];
static int g_sg_ok;
/* Each face's place in the x-sorted list (g_sbyx), and the stamp that lists a face once for one asking face. */
static int g_srank[SLIT_FACES];
static int g_sstamp[SLIT_FACES];
static int g_sstamp_now;

int arch3d_slit_faces(void)
{
    return g_slit_faces;
}

static double fabs_d(double v)
{
    return v < 0.0 ? -v : v;
}

static double sqrt_d(double v)
{
    __asm__ __volatile__("fsqrt" : "=t"(v) : "0"(v));
    return v;
}

/* To the nearest whole file unit, at load: a move of a few hundred, which a float holds exactly. */
static int round_d(double v)
{
    return df_iround((float)v);
}

static double slit_dist(int face, double x, double y, double z)
{
    return (double)g_snx[face] * x + (double)g_sny[face] * y + (double)g_snz[face] * z - g_sd[face];
}

/* 1 when point p, on face g's plane, lies inside g (or within SLIT_INSIDE of its edge): the crossing rule in g's flattest view. */
static int slit_inside(int g, const double *p)
{
    int ax;
    int ay;
    int i;
    int n;
    int first;
    int in;

    ax = 1;
    ay = 2;
    if (fabs_d(g_sny[g]) >= fabs_d(g_snx[g]) && fabs_d(g_sny[g]) >= fabs_d(g_snz[g])) {
        ax = 0;
        ay = 2;
    } else if (fabs_d(g_snz[g]) >= fabs_d(g_snx[g])) {
        ax = 0;
        ay = 1;
    }
    first = g_sfirst[g];
    n = g_sn[g];
    in = 0;
    for (i = 0; i < n; i++) {
        double a[3];
        double b[3];
        double t;
        double dx;
        double dy;
        double len2;
        double px;
        double py;

        a[0] = g_cx[first + i];
        a[1] = g_cy[first + i];
        a[2] = g_cz[first + i];
        b[0] = g_cx[first + (i + 1) % n];
        b[1] = g_cy[first + (i + 1) % n];
        b[2] = g_cz[first + (i + 1) % n];
        if ((a[ay] > p[ay]) != (b[ay] > p[ay])
            && p[ax] < (b[ax] - a[ax]) * (p[ay] - a[ay]) / (b[ay] - a[ay]) + a[ax]) {
            in = !in;
        }
        /* Near the edge counts: the foot of a corner that ends where G's edge does. */
        dx = b[ax] - a[ax];
        dy = b[ay] - a[ay];
        len2 = dx * dx + dy * dy;
        t = len2 > 0.0 ? ((p[ax] - a[ax]) * dx + (p[ay] - a[ay]) * dy) / len2 : 0.0;
        t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
        px = a[ax] + dx * t - p[ax];
        py = a[ay] + dy * t - p[ay];
        if (px * px + py * py <= SLIT_INSIDE * SLIT_INSIDE) {
            return 1;
        }
    }
    return in;
}

/* The grid's cell along an axis (0 x, 1 y, 2 z) of a value, kept on the grid. */
static int slit_cell(double v, int axis)
{
    int cell;

    if (v <= (double)g_sg_lo[axis]) {
        return 0;
    }
    /* Above the grid's low edge, so the floor is the cast's, without its mode switch. */
    cell = df_ifloord((v - (double)g_sg_lo[axis]) * g_sg_inv[axis]);
    return cell < SLIT_GRID ? cell : SLIT_GRID - 1;
}

/* The cells a box (lowest and highest corner) reaches, each axis's first and last into first and last. */
static void slit_cells(const double *lo, const double *hi, int *first, int *last)
{
    int k;

    for (k = 0; k < 3; k++) {
        first[k] = slit_cell(lo[k], k);
        last[k] = slit_cell(hi[k], k);
    }
}

/* Face f's box, wider by grow on every side, as doubles. */
static void slit_box(int f, double grow, double *lo, double *hi)
{
    int k;

    for (k = 0; k < 3; k++) {
        lo[k] = (double)g_sbox[f][k] - grow;
        hi[k] = (double)g_sbox[f][k + 3] + grow;
    }
}

/* The faces of planes 0..nfaces-1 that have one, into the grid by their boxes (counted, laid out, filled). g_sg_ok 0 when they do not fit. */
static void slit_grid(int nfaces)
{
    int top[3];
    int pass;
    int total;
    int f;
    int i;
    int k;

    g_sg_ok = 0;
    if (nfaces < SLIT_GRID_FACES) {
        return;
    }
    total = 0;
    for (f = 0; f < nfaces; f++) {
        if (g_sn[f] < 3) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            if (!total || g_sbox[f][k] < g_sg_lo[k]) { g_sg_lo[k] = g_sbox[f][k]; }
            if (!total || g_sbox[f][k + 3] > top[k]) { top[k] = g_sbox[f][k + 3]; }
        }
        total++;
    }
    if (!total) {
        return;
    }
    for (k = 0; k < 3; k++) {
        g_sg_inv[k] = 1.0 / (double)((top[k] - g_sg_lo[k]) / SLIT_GRID + 1);
    }
    for (pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            for (i = 0; i <= SLIT_CELLS; i++) { g_sg_first[i] = 0; }
        } else {
            int run = 0;

            for (i = 0; i <= SLIT_CELLS; i++) { int n = g_sg_first[i]; g_sg_first[i] = run; run += n; }
            if (run > SLIT_GRID_REFS) { return; }
        }
        for (f = 0; f < nfaces; f++) {
            double lo[3], hi[3];
            int c0[3], c1[3], cx, cy, cz;

            if (g_sn[f] < 3) {
                continue;
            }
            slit_box(f, 0.0, lo, hi);
            slit_cells(lo, hi, c0, c1);
            for (cy = c0[1]; cy <= c1[1]; cy++) {
                for (cz = c0[2]; cz <= c1[2]; cz++) {
                    for (cx = c0[0]; cx <= c1[0]; cx++) {
                        int cell = (cy * SLIT_GRID + cz) * SLIT_GRID + cx;

                        if (pass == 0) { g_sg_first[cell]++; }
                        else { g_sg_ref[g_sg_first[cell]++] = (short)f; }
                    }
                }
            }
        }
    }
    /* The fill moved each start to the next cell's: back by a cell. */
    for (i = SLIT_CELLS; i > 0; i--) { g_sg_first[i] = g_sg_first[i - 1]; }
    g_sg_first[0] = 0;
    g_sg_ok = 1;
}

/* 1 when face h crosses the segment from c to q (f and g, its two ends' faces, are not asked). */
static int slit_crosses(int f, int g, int h, const double *c, const double *q)
{
    double dc;
    double dq;
    double t;
    double x[3];

    if (h == f || h == g || g_sn[h] < 3) {
        return 0;
    }
    /* The segment's box against h's: most faces are nowhere near. */
    if ((c[0] < g_sbox[h][0] && q[0] < g_sbox[h][0]) || (c[0] > g_sbox[h][3] && q[0] > g_sbox[h][3])
        || (c[1] < g_sbox[h][1] && q[1] < g_sbox[h][1]) || (c[1] > g_sbox[h][4] && q[1] > g_sbox[h][4])
        || (c[2] < g_sbox[h][2] && q[2] < g_sbox[h][2]) || (c[2] > g_sbox[h][5] && q[2] > g_sbox[h][5])) {
        return 0;
    }
    dc = slit_dist(h, c[0], c[1], c[2]);
    dq = slit_dist(h, q[0], q[1], q[2]);
    if ((dc > SLIT_INSIDE && dq < -SLIT_INSIDE) || (dc < -SLIT_INSIDE && dq > SLIT_INSIDE)) {
        t = dc / (dc - dq);
        x[0] = c[0] + (q[0] - c[0]) * t;
        x[1] = c[1] + (q[1] - c[1]) * t;
        x[2] = c[2] + (q[2] - c[2]) * t;
        return slit_inside(h, x);
    }
    return 0;
}

/* 1 when a face of the model other than f and g crosses the segment from c to its foot q: of the grid's cells under the segment, or of every face. */
static int slit_between(int f, int g, int nfaces, const double *c, const double *q)
{
    int h;

    if (g_sg_ok) {
        double lo[3], hi[3];
        int c0[3], c1[3], cx, cy, cz, r, k;

        for (k = 0; k < 3; k++) {
            lo[k] = c[k] < q[k] ? c[k] : q[k];
            hi[k] = c[k] > q[k] ? c[k] : q[k];
        }
        slit_cells(lo, hi, c0, c1);
        for (cy = c0[1]; cy <= c1[1]; cy++) {
            for (cz = c0[2]; cz <= c1[2]; cz++) {
                for (cx = c0[0]; cx <= c1[0]; cx++) {
                    int cell = (cy * SLIT_GRID + cz) * SLIT_GRID + cx;

                    for (r = g_sg_first[cell]; r < g_sg_first[cell + 1]; r++) {
                        if (slit_crosses(f, g, g_sg_ref[r], c, q)) {
                            return 1;
                        }
                    }
                }
            }
        }
        return 0;
    }
    for (h = 0; h < nfaces; h++) {
        if (slit_crosses(f, g, h, c, q)) {
            return 1;
        }
    }
    return 0;
}

/* Face f's plane and box from its corners in the table (Newell's normal); 0 when it has none. */
static int slit_plane(int f)
{
    double nx;
    double ny;
    double nz;
    double len;
    int first;
    int n;
    int i;

    first = g_sfirst[f];
    n = g_sn[f];
    nx = ny = nz = 0.0;
    for (i = 0; i < n; i++) {
        int a = first + i;
        int b = first + (i + 1) % n;

        nx += ((double)g_cy[a] - g_cy[b]) * ((double)g_cz[a] + g_cz[b]);
        ny += ((double)g_cz[a] - g_cz[b]) * ((double)g_cx[a] + g_cx[b]);
        nz += ((double)g_cx[a] - g_cx[b]) * ((double)g_cy[a] + g_cy[b]);
        if (i == 0) {
            g_sbox[f][0] = g_sbox[f][3] = g_cx[a];
            g_sbox[f][1] = g_sbox[f][4] = g_cy[a];
            g_sbox[f][2] = g_sbox[f][5] = g_cz[a];
        }
        g_sbox[f][0] = g_cx[a] < g_sbox[f][0] ? g_cx[a] : g_sbox[f][0];
        g_sbox[f][1] = g_cy[a] < g_sbox[f][1] ? g_cy[a] : g_sbox[f][1];
        g_sbox[f][2] = g_cz[a] < g_sbox[f][2] ? g_cz[a] : g_sbox[f][2];
        g_sbox[f][3] = g_cx[a] > g_sbox[f][3] ? g_cx[a] : g_sbox[f][3];
        g_sbox[f][4] = g_cy[a] > g_sbox[f][4] ? g_cy[a] : g_sbox[f][4];
        g_sbox[f][5] = g_cz[a] > g_sbox[f][5] ? g_cz[a] : g_sbox[f][5];
    }
    len = sqrt_d(nx * nx + ny * ny + nz * nz);
    if (len <= 0.0) {
        return 0;
    }
    g_snx[f] = (float)(nx / len);
    g_sny[f] = (float)(ny / len);
    g_snz[f] = (float)(nz / len);
    g_sd[f] = (double)g_snx[f] * g_cx[first] + (double)g_sny[f] * g_cy[first] + (double)g_snz[f] * g_cz[first];
    return 1;
}

/* 1 when face g's box is within SLIT_GAP of face f's on every axis. */
static int slit_near(int f, int g)
{
    int k;

    for (k = 0; k < 3; k++) {
        if ((double)g_sbox[g][k] > g_sbox[f][k + 3] + SLIT_GAP || (double)g_sbox[g][k + 3] < g_sbox[f][k] - SLIT_GAP) {
            return 0;
        }
    }
    return 1;
}

/*
 * Whether face f closes onto face g (the rules above), and if so each corner of f within SLIT_GAP takes g as its nearest when g is nearer
 * than the one it has, or as near and later in the x-sorted list (g_srank): the walk's own choice, whatever order the faces come in.
 */
static void slit_try(int f, int g, int nfaces, int *near_g, double *near_d)
{
    double lo;
    double hi;
    int ok;
    int met;
    int k;

    if (g == f || g_sn[g] < 3 || !slit_near(f, g)
        || fabs_d((double)g_snx[f] * g_snx[g] + (double)g_sny[f] * g_sny[g] + (double)g_snz[f] * g_snz[g]) > SLIT_SQUARE) {
        return;
    }
    lo = 1.0e30;
    hi = -1.0e30;
    for (k = 0; k < g_sn[f]; k++) {
        int c = g_sfirst[f] + k;
        double d = slit_dist(g, g_cx[c], g_cy[c], g_cz[c]);

        lo = d < lo ? d : lo;
        hi = d > hi ? d : hi;
    }
    /* All on one side, none on the plane, the nearest across a slit. */
    if ((lo < SLIT_TOUCH && hi > -SLIT_TOUCH) || (lo > 0.0 ? lo : -hi) > SLIT_GAP) {
        return;
    }
    ok = 1;
    met = 0;
    for (k = 0; k < g_sn[f] && ok; k++) {
        int c = g_sfirst[f] + k;
        double p[3];
        double q[3];
        double d;

        p[0] = g_cx[c];
        p[1] = g_cy[c];
        p[2] = g_cz[c];
        d = slit_dist(g, p[0], p[1], p[2]);
        if (fabs_d(d) > SLIT_GAP) {
            continue;
        }
        q[0] = p[0] - g_snx[g] * d;
        q[1] = p[1] - g_sny[g] * d;
        q[2] = p[2] - g_snz[g] * d;
        met |= slit_inside(g, q);
        ok = !slit_between(f, g, nfaces, p, q);
    }
    if (!ok || !met) {
        return;
    }
    for (k = 0; k < g_sn[f]; k++) {
        int c = g_sfirst[f] + k;
        double d = fabs_d(slit_dist(g, g_cx[c], g_cy[c], g_cz[c]));

        if (d < near_d[k] || (d == near_d[k] && (near_g[k] < 0 || g_srank[g] > g_srank[near_g[k]]))) {
            near_d[k] = d;
            near_g[k] = g;
        }
    }
}

/*
 * The moves of every face of the model whose corners are in the table
 * (planes 0..nfaces-1), made to the table: its corners, and the copies
 * of their neighbours weld reads.
 */
static void slit_find(int nfaces)
{
    int f;
    int i;

    g_slit_ok = 0;
    if (g_corners <= 0 || nfaces > SLIT_FACES) {
        return;
    }
    for (f = 0; f < nfaces; f++) {
        g_sn[f] = 0;
    }
    for (i = 0; i < g_corners; i++) {
        f = g_cface[i];
        if (f < 0 || f >= nfaces) {
            return;
        }
        if (g_sn[f] == 0) {
            g_sfirst[f] = (short)i;
        }
        g_sn[f]++;
        g_smx[i] = g_smy[i] = g_smz[i] = 0;
    }
    for (f = 0; f < nfaces; f++) {
        if (g_sn[f] >= 3 && !slit_plane(f)) {
            g_sn[f] = 0;
        }
    }
    /* By the box's lowest x, insertion: a model's faces come mostly in order already. */
    g_nsbyx = 0;
    for (f = 0; f < nfaces; f++) {
        int at;

        if (g_sn[f] < 3) {
            continue;
        }
        at = g_nsbyx++;
        while (at > 0 && g_sbox[g_sbyx[at - 1]][0] > g_sbox[f][0]) {
            g_sbyx[at] = g_sbyx[at - 1];
            at--;
        }
        g_sbyx[at] = (short)f;
    }
    for (i = 0; i < g_nsbyx; i++) {
        g_srank[g_sbyx[i]] = i;
    }
    for (f = 0; f < nfaces; f++) {
        g_sstamp[f] = 0;
    }
    g_sstamp_now = 0;
    slit_grid(nfaces);
    for (f = 0; f < nfaces; f++) {
        int near_g[WELD_MAX];
        double near_d[WELD_MAX];
        int moved;
        int g;
        int j;
        int k;

        if (g_sn[f] < 3 || g_sn[f] > WELD_MAX) {
            continue;
        }
        /* Each corner's nearest face it closes onto: a tread between two walls closes at both ends. */
        for (k = 0; k < g_sn[f]; k++) {
            near_g[k] = -1;
            near_d[k] = SLIT_GAP;
        }
        if (g_sg_ok) {
            double lo[3], hi[3];
            int c0[3], c1[3], cx, cy, cz, r;

            /* The faces of the cells F's box reaches, SLIT_GAP wider: every one slit_near could pass, each once. */
            g_sstamp_now++;
            slit_box(f, SLIT_GAP, lo, hi);
            slit_cells(lo, hi, c0, c1);
            for (cy = c0[1]; cy <= c1[1]; cy++) {
                for (cz = c0[2]; cz <= c1[2]; cz++) {
                    for (cx = c0[0]; cx <= c1[0]; cx++) {
                        int cell = (cy * SLIT_GRID + cz) * SLIT_GRID + cx;

                        for (r = g_sg_first[cell]; r < g_sg_first[cell + 1]; r++) {
                            g = g_sg_ref[r];
                            if (g_sstamp[g] == g_sstamp_now) {
                                continue;
                            }
                            g_sstamp[g] = g_sstamp_now;
                            slit_try(f, g, nfaces, near_g, near_d);
                        }
                    }
                }
            }
        } else {
            for (j = 0; j < g_nsbyx; j++) {
                g = g_sbyx[j];
                /* Past this every box starts beyond F's reach along x. */
                if ((double)g_sbox[g][0] > g_sbox[f][3] + SLIT_GAP) {
                    break;
                }
                slit_try(f, g, nfaces, near_g, near_d);
            }
        }
        moved = 0;
        for (k = 0; k < g_sn[f]; k++) {
            int c = g_sfirst[f] + k;
            double d;

            if (near_g[k] < 0) {
                continue;
            }
            g = near_g[k];
            d = slit_dist(g, g_cx[c], g_cy[c], g_cz[c]);
            g_smx[c] = round_d(-g_snx[g] * d);
            g_smy[c] = round_d(-g_sny[g] * d);
            g_smz[c] = round_d(-g_snz[g] * d);
            moved = 1;
        }
        g_slit_faces += moved;
    }
    /* The moves made to the table, then the neighbours' copies made again from it. */
    for (i = 0; i < g_corners; i++) {
        g_cx[i] += g_smx[i];
        g_cy[i] += g_smy[i];
        g_cz[i] += g_smz[i];
    }
    for (f = 0; f < nfaces; f++) {
        int n = g_sn[f];

        for (i = 0; i < n; i++) {
            int c = g_sfirst[f] + i;
            int pv = g_sfirst[f] + (i + n - 1) % n;
            int nx = g_sfirst[f] + (i + 1) % n;

            g_cprev[c].x = g_cx[pv];
            g_cprev[c].y = g_cy[pv];
            g_cprev[c].z = g_cz[pv];
            g_cnext[c].x = g_cx[nx];
            g_cnext[c].y = g_cy[nx];
            g_cnext[c].z = g_cz[nx];
        }
    }
    g_slit_ok = 1;
}

/*
 * Face plane's moves made to its points, straightened as the table's
 * were, with their texels moved along the face's own mapping (uv 0: the
 * table's pass, which has none).
 */
static void slit_apply(int plane, Pt *pts, int n, int *uv_u, int *uv_v)
{
    double e1[3];
    double e2[3];
    double g11;
    double g12;
    double g22;
    double det;
    int first;
    int b;
    int c2;
    int k;
    int u0, ub, uc, v0, vb, vc;

    if (!g_slit_ok || plane < 0 || plane >= SLIT_FACES || g_sn[plane] != n || n < 3) {
        return;
    }
    first = g_sfirst[plane];
    for (k = 0; k < n; k++) {
        if (g_smx[first + k] || g_smy[first + k] || g_smz[first + k]) {
            break;
        }
    }
    if (k == n) {
        return;
    }
    /* The face's texel gradient: from corner 0, the farthest corner and the one most off that line. */
    b = 1;
    c2 = 2;
    if (uv_u) {
        double best;

        best = -1.0;
        for (k = 1; k < n; k++) {
            double dx = (double)pts[k].x - pts[0].x, dy = (double)pts[k].y - pts[0].y, dz = (double)pts[k].z - pts[0].z;
            double d2 = dx * dx + dy * dy + dz * dz;

            if (d2 > best) {
                best = d2;
                b = k;
            }
        }
        best = -1.0;
        for (k = 1; k < n; k++) {
            double ax = (double)pts[b].x - pts[0].x, ay = (double)pts[b].y - pts[0].y, az = (double)pts[b].z - pts[0].z;
            double bx = (double)pts[k].x - pts[0].x, by = (double)pts[k].y - pts[0].y, bz = (double)pts[k].z - pts[0].z;
            double cx = ay * bz - az * by, cy = az * bx - ax * bz, cz = ax * by - ay * bx;
            double a2 = cx * cx + cy * cy + cz * cz;

            if (k != b && a2 > best) {
                best = a2;
                c2 = k;
            }
        }
    }
    e1[0] = (double)pts[b].x - pts[0].x;
    e1[1] = (double)pts[b].y - pts[0].y;
    e1[2] = (double)pts[b].z - pts[0].z;
    e2[0] = (double)pts[c2].x - pts[0].x;
    e2[1] = (double)pts[c2].y - pts[0].y;
    e2[2] = (double)pts[c2].z - pts[0].z;
    g11 = e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2];
    g12 = e1[0] * e2[0] + e1[1] * e2[1] + e1[2] * e2[2];
    g22 = e2[0] * e2[0] + e2[1] * e2[1] + e2[2] * e2[2];
    det = g11 * g22 - g12 * g12;
    /* The base texels as they were: a moved corner may be one of them. */
    u0 = ub = uc = v0 = vb = vc = 0;
    if (uv_u) {
        u0 = uv_u[0];
        ub = uv_u[b];
        uc = uv_u[c2];
        v0 = uv_v[0];
        vb = uv_v[b];
        vc = uv_v[c2];
    }
    for (k = 0; k < n; k++) {
        int mx = g_smx[first + k];
        int my = g_smy[first + k];
        int mz = g_smz[first + k];

        if (!mx && !my && !mz) {
            continue;
        }
        if (uv_u && det > 0.0) {
            /* The move as a e1 + b e2, in the face's plane; the texels move by as much of the corners' texels. */
            double m1 = mx * e1[0] + my * e1[1] + mz * e1[2];
            double m2 = mx * e2[0] + my * e2[1] + mz * e2[2];
            double a = (g22 * m1 - g12 * m2) / det;
            double bb = (g11 * m2 - g12 * m1) / det;

            uv_u[k] += round_d(a * (ub - u0) + bb * (uc - u0));
            uv_v[k] += round_d(a * (vb - v0) + bb * (vc - v0));
        }
        pts[k].x += mx;
        pts[k].y += my;
        pts[k].z += mz;
    }
}

/*
 * Each face as the counting pass left it, straightened and welded with
 * its texels, for the emitting pass to take instead of welding again:
 * the weld is most of a big model's load. A model whose faces do not
 * fit is welded twice, as before. Static, about 115 KB.
 */
#define KEPT_POINTS 4096
#define KEPT_FACES 4096
static Pt g_kpts[KEPT_POINTS];
static int g_ku[KEPT_POINTS];
static int g_kv[KEPT_POINTS];
static int g_kfirst[KEPT_FACES];
static signed char g_kn[KEPT_FACES];
static int g_nkept;

static void emit_fan(Mesh *mesh, int cap, const Pt *pts, int npts,
                     const int *uv_u, const int *uv_v, df_u16 tex)
{
    int apex;
    int k;
    int first;

    apex = fan_apex(pts, npts);
    first = mesh->ntris;
    for (k = 1; k < npts - 1; k++) {
        emit_tri(mesh, cap, pts, uv_u, uv_v, apex, (apex + k) % npts, (apex + k + 1) % npts,
                 (df_u16)(tex >> 7), (df_u16)(tex & 0x7f));
    }
    push_face(mesh, first);
}

Mesh *arch3d_load(const df_u8 *rec, df_u32 size, df_u32 id)
{
    int v25;
    df_i32 plane_count;
    df_i32 point_end;
    df_i32 point_off;
    df_i32 plane_off;
    int cap;
    int nface;
    Mesh *mesh;
    df_u32 p;
    int plane;

    if (!rec || size < 64) {
        return 0;
    }
    if (!(rec[0] == 'v' && rec[1] == '2' && rec[2] == '.' &&
          (rec[3] == '5' || rec[3] == '6' || rec[3] == '7'))) {
        return 0;
    }
    v25 = rec[3] == '5';
    /* The point table: df_ri32(rec + 4) points of 12 bytes from point_off. */
    point_end = df_ri32(rec + 48) + df_ri32(rec + 4) * 12;
    plane_count = df_ri32(rec + 8);
    point_off = df_ri32(rec + 48);
    plane_off = df_ri32(rec + 60);
    if (plane_count < 0 || plane_count > 4096) {
        return 0;
    }
    if (point_off < 64 || plane_off < 64 || (df_u32)plane_off >= size) {
        return 0;
    }
    /* Every face's real corners first, for weld. */
    g_corners = 0;
    p = (df_u32)plane_off;
    for (plane = 0; plane < plane_count; plane++) {
        Pt pts[WELD_MAX];
        int npts;
        df_u16 tex;
        int got;

        got = decode_plane(rec, size, &p, v25, point_off, point_end, id, pts, &npts, &tex);
        if (got < 0) {
            break;
        }
        if (got == 0) {
            continue;
        }
        npts = straighten(pts, npts, 0, 0);
        corners_add(pts, npts, plane);
    }
    /* Faces that stop short of a face across close onto it, in the table first (Slits, above). */
    slit_find(plane_count);
    corners_sort();
    /*
     * The old cap was the file length over 8, which reserved a triangle
     * for every few bytes of points. Count the faces, then allocate that.
     */
    cap = 0;
    nface = 0;
    g_nkept = 0;
    p = (df_u32)plane_off;
    for (plane = 0; plane < plane_count; plane++) {
        Pt pts[WELD_MAX];
        int uv_u[WELD_MAX];
        int uv_v[WELD_MAX];
        int npts;
        df_u16 tex;
        int got;
        int nt;

        if (plane < KEPT_FACES) {
            g_kn[plane] = -1;
        }
        got = decode_plane(rec, size, &p, v25, point_off, point_end, id, pts, &npts, &tex);
        if (got < 0) {
            break;
        }
        if (got == 0) {
            continue;
        }
        /* As the emitting pass does it, texels and all, and kept for it. */
        plane_uv(pts, npts, uv_u, uv_v);
        npts = straighten(pts, npts, uv_u, uv_v);
        slit_apply(plane, pts, npts, uv_u, uv_v);
        npts = weld(plane, pts, npts, uv_u, uv_v);
        if (plane < KEPT_FACES && g_nkept + npts <= KEPT_POINTS) {
            int q;

            g_kfirst[plane] = g_nkept;
            g_kn[plane] = (signed char)npts;
            for (q = 0; q < npts; q++) {
                g_kpts[g_nkept + q] = pts[q];
                g_ku[g_nkept + q] = uv_u[q];
                g_kv[g_nkept + q] = uv_v[q];
            }
            g_nkept += npts;
        }
        nt = tri_count(pts, npts);
        cap += nt;
        if (nt > 0) {
            nface++;
        }
    }
    if (cap < 1) {
        return 0;
    }
    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    if (!mesh) {
        return 0;
    }
    mesh->id = id;
    mesh->ntris = 0;
    mesh->tris = (Tri *)mem_alloc((df_u32)cap * (df_u32)sizeof(Tri));
    if (!mesh->tris) {
        return 0;
    }
    mesh->face_cap = nface;
    if (nface > 0) {
        mesh->faces = (Face *)mem_alloc((df_u32)nface * (df_u32)sizeof(Face));
        if (!mesh->faces) {
            mesh->face_cap = 0;
        }
    }
    p = (df_u32)plane_off;
    g_counting = 1;
    for (plane = 0; plane < plane_count; plane++) {
        Pt pts[WELD_MAX];
        int uv_u[WELD_MAX];
        int uv_v[WELD_MAX];
        int npts;
        df_u16 tex;
        int got;
        df_u32 head;
        int first;

        head = p;
        got = decode_plane(rec, size, &p, v25, point_off, point_end, id, pts, &npts, &tex);
        if (got < 0) {
            break;
        }
        if (got == 0) {
            continue;
        }
        first = mesh->ntris;
        if (plane < KEPT_FACES && g_kn[plane] >= 0) {
            emit_fan(mesh, cap, &g_kpts[g_kfirst[plane]], g_kn[plane], &g_ku[g_kfirst[plane]],
                     &g_kv[g_kfirst[plane]], tex);
            set_surface(mesh, first, rec[head + PLANE_SURFACE]);
            continue;
        }
        /* The file's texel rule reads its first three points, so before straighten. */
        {
            int failed;

            /* Its texel failure was counted by the counting pass already. */
            failed = g_uv_fail;
            plane_uv(pts, npts, uv_u, uv_v);
            g_uv_fail = failed;
        }
        npts = straighten(pts, npts, uv_u, uv_v);
        slit_apply(plane, pts, npts, uv_u, uv_v);
        npts = weld(plane, pts, npts, uv_u, uv_v);
        emit_fan(mesh, cap, pts, npts, uv_u, uv_v, tex);
        set_surface(mesh, first, rec[head + PLANE_SURFACE]);
    }
    g_counting = 0;
    if (id == GATE_OPEN_MODEL || id == GATE_CLOSED_MODEL) {
        int i;

        for (i = 0; i < mesh->ntris; i++) {
            Tri *t = &mesh->tris[i];

            if (t->y[0] == 0 && t->y[1] == 0 && t->y[2] == 0) {
                t->y[0] = t->y[1] = t->y[2] = GATE_PAVEMENT_LIFT;
            }
        }
    }
    mesh_measure(mesh);
    /* Its corners numbered: the draw turns each to the view once a model (mesh_index). */
    mesh_index(mesh);
    return mesh;
}
