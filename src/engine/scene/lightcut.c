/*
 * The decals (docs/lighting.md): each face a light reaches cut to the
 * square or octagon round it, kept only where the light can see it (Line
 * of sight), a flat face of many triangles taken whole, and each decal
 * stored with its corners for drawlight.c to draw.
 */

#include "engine/scene/light_internal.h"
/* Corners a decal may have: a face of 32 cut by 4 sides, with room. */
#define DECAL_MAX 40
/* Corners a face may have here; a larger face is cut triangle by triangle. */
#define FACE_CORNERS 32

typedef struct Cut {
    float x, y, z;
    float u, v;
} Cut;

/* The part of in[] with au * u + av * v <= limit, lerped from the inside. */
static int cut_side(const Cut *in, int n, Cut *out, float au, float av, float limit)
{
    int i;
    int m;

    m = 0;
    for (i = 0; i < n && m < DECAL_MAX - 1; i++) {
        const Cut *a;
        const Cut *b;
        float da;
        float db;

        a = &in[i];
        b = &in[(i + 1) % n];
        da = au * a->u + av * a->v - limit;
        db = au * b->u + av * b->v - limit;
        if (da <= 0.0f) {
            out[m++] = *a;
        }
        if ((da <= 0.0f) != (db <= 0.0f)) {
            const Cut *p;
            const Cut *q;
            float dp;
            float dq;
            float t;

            /* From the inside end, as drawmodel.c cuts. */
            if (da <= 0.0f) {
                p = a;
                q = b;
                dp = da;
                dq = db;
            } else {
                p = b;
                q = a;
                dp = db;
                dq = da;
            }
            t = dp / (dp - dq);
            out[m].x = p->x + (q->x - p->x) * t;
            out[m].y = p->y + (q->y - p->y) * t;
            out[m].z = p->z + (q->z - p->z) * t;
            out[m].u = p->u + (q->u - p->u) * t;
            out[m].v = p->v + (q->v - p->v) * t;
            m++;
        }
    }
    return m;
}

/*
 * One face, n world corners, lit by light li reaching R. vis is the
 * face's world normal toward the side it is drawn from; two_sided
 * faces (a single triangle) are lit from either side. Writes the decal
 * when fill is set, and counts it either way.
 */
/*
 * Where a light meets a face's plane: the plane's unit normal toward
 * the light, the light's height h over it, the radius rr of the circle
 * it reaches there, the circle's centre, and two axes across the plane
 * (U, V) the square around the circle is cut along.
 */
typedef struct Frame {
    float nx, ny, nz;
    float h, rr;
    float cx, cy, cz;
    float ux, uy, uz, vx, vy, vz;
} Frame;

/* 0 when the light is behind the plane (and it is one-sided) or out of reach. */
static int light_frame(const float *vis, const float *p0, int two_sided,
                       const Light *li, float reach, Frame *f)
{
    float len;

    f->nx = vis[0];
    f->ny = vis[1];
    f->nz = vis[2];
    len = root(f->nx * f->nx + f->ny * f->ny + f->nz * f->nz);
    if (len < 1.0e-6f) {
        return 0;
    }
    f->nx /= len;
    f->ny /= len;
    f->nz /= len;
    f->h = f->nx * (li->x - p0[0]) + f->ny * (li->y - p0[1]) + f->nz * (li->z - p0[2]);
    if (f->h < 0.0f) {
        if (!two_sided) {
            return 0;
        }
        f->nx = -f->nx;
        f->ny = -f->ny;
        f->nz = -f->nz;
        f->h = -f->h;
    }
    if (f->h >= reach) {
        return 0;
    }
    f->rr = root(reach * reach - f->h * f->h);
    if (f->rr < 1.0f) {
        return 0;
    }
    f->cx = li->x - f->h * f->nx;
    f->cy = li->y - f->h * f->ny;
    f->cz = li->z - f->h * f->nz;
    /* Any two axes across the plane. A floor gets world x and z. */
    if (df_absf(f->nx) < 0.6f) {
        f->ux = 0.0f;
        f->uy = f->nz;
        f->uz = -f->ny;
    } else {
        f->ux = -f->nz;
        f->uy = 0.0f;
        f->uz = f->nx;
    }
    len = root(f->ux * f->ux + f->uy * f->uy + f->uz * f->uz);
    f->ux /= len;
    f->uy /= len;
    f->uz /= len;
    f->vx = f->ny * f->uz - f->nz * f->uy;
    f->vy = f->nz * f->ux - f->nx * f->uz;
    f->vz = f->nx * f->uy - f->ny * f->ux;
    return 1;
}

/* World corners into the frame's U, V. */
static void to_frame(const Frame *f, const float (*p)[3], int n, Cut *a)
{
    int k;

    for (k = 0; k < n; k++) {
        float dx, dy, dz;

        dx = p[k][0] - f->cx;
        dy = p[k][1] - f->cy;
        dz = p[k][2] - f->cz;
        a[k].x = p[k][0];
        a[k].y = p[k][1];
        a[k].z = p[k][2];
        a[k].u = dx * f->ux + dy * f->uy + dz * f->uz;
        a[k].v = dx * f->vx + dy * f->vy + dz * f->vz;
    }
}

/* The part of a[0..n) inside the square of half side rr round the centre, back in a. */
static int to_square(Cut *a, int n, float rr)
{
    Cut b[DECAL_MAX];
    int m;

    m = cut_side(a, n, b, 1.0f, 0.0f, rr);
    m = m >= 3 ? cut_side(b, m, a, -1.0f, 0.0f, rr) : 0;
    m = m >= 3 ? cut_side(a, m, b, 0.0f, 1.0f, rr) : 0;
    m = m >= 3 ? cut_side(b, m, a, 0.0f, -1.0f, rr) : 0;
    return m >= 3 ? m : 0;
}

/*
 * The part of a[0..n) inside the octagon round the circle of radius r,
 * back in a: the square, then its four corners off. The circle is where
 * the falloff picture has colour (light_lit); the square round it is 27%
 * black corners the card would fill for nothing, the octagon 5%. Up to
 * four more corners a decal, on the few that hold a whole pool.
 */
#define OCT 0.70710678f

static int to_octagon(Cut *a, int n, float r)
{
    Cut b[DECAL_MAX];
    int m;

    m = to_square(a, n, r);
    m = m >= 3 ? cut_side(a, m, b, OCT, OCT, r) : 0;
    m = m >= 3 ? cut_side(b, m, a, -OCT, OCT, r) : 0;
    m = m >= 3 ? cut_side(a, m, b, -OCT, -OCT, r) : 0;
    m = m >= 3 ? cut_side(b, m, a, OCT, -OCT, r) : 0;
    return m >= 3 ? m : 0;
}

/* Where the segment o + t d, t in 0..len, enters a world box; 0 when it misses. */
static int seg_box(const float *o, const float *d, float len, const Bound *b)
{
    float c[3], e[3];
    float t0, t1;
    int k;

    c[0] = b->cx;
    c[1] = b->cy;
    c[2] = b->cz;
    e[0] = b->ex;
    e[1] = b->ey;
    e[2] = b->ez;
    t0 = 0.0f;
    t1 = len;
    for (k = 0; k < 3; k++) {
        float a, z;

        if (d[k] > -1.0e-6f && d[k] < 1.0e-6f) {
            if (o[k] < c[k] - e[k] || o[k] > c[k] + e[k]) {
                return 0;
            }
            continue;
        }
        a = (c[k] - e[k] - o[k]) / d[k];
        z = (c[k] + e[k] - o[k]) / d[k];
        if (a > z) {
            float w;

            w = a;
            a = z;
            z = w;
        }
        t0 = a > t0 ? a : t0;
        t1 = z < t1 ? z : t1;
        if (t0 > t1) {
            return 0;
        }
    }
    return 1;
}

/* 1 when nothing of the models near the light lies on the way from it to x, y, z. */
static int light_reaches(const Light *li, float x, float y, float z)
{
    float o[3];
    float d[3];
    float len;
    int i;

    o[0] = li->x;
    o[1] = li->y;
    o[2] = li->z;
    d[0] = x - o[0];
    d[1] = y - o[1];
    d[2] = z - o[2];
    len = root(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    /* Stop short of the face itself. */
    if (len < 2.0f) {
        return 1;
    }
    d[0] /= len;
    d[1] /= len;
    d[2] /= len;
    len -= 1.0f;
    for (i = 0; i < lt_nnear; i++) {
        const Instance *in;
        Bound b;
        int m;

        m = lt_near[i];
        in = &lt_scene->models[m];
        if (lt_scene->bounds) {
            b = lt_scene->bounds[m];
        } else if (!instance_world_box(in, &b)) {
            continue;
        }
        if (seg_box(o, d, len, &b) && instance_ray_any(in, o, d, len)) {
            return 0;
        }
    }
    return 1;
}

/*
 * A decal the light cannot see is not cut: a lamp on the floor above
 * does not light the room below through its floor, nor a torch the
 * next room through a wall. It is seen when the way to its middle, or
 * to any of four of its corners drawn a fifth of the way in, is clear.
 * Moving models do not shade (they are not in lt_near).
 */
static int seen(const Light *li, const Cut *a, int m)
{
    float cx, cy, cz;
    int j;
    int k;

    /*
     * A streamed world's lamps are street lamps, and its houses have no
     * insides drawn: the rays were 97% of a lamp's cut (2 ms on the host,
     * a dropped frame or two on the 233) and changed next to nothing. A
     * face turned away from the lamp takes no pool anyway (light_frame).
     * A streamed dungeon (not outdoor) keeps them: a torch must not light
     * the next corridor through its wall. Its cut goes a face a call.
     */
    if (!lt_shadow || (lt_stream && lt_outdoor) || lt_nnear < 1) {
        return 1;
    }
    cx = cy = cz = 0.0f;
    for (k = 0; k < m; k++) {
        cx += a[k].x;
        cy += a[k].y;
        cz += a[k].z;
    }
    cx /= (float)m;
    cy /= (float)m;
    cz /= (float)m;
    if (light_reaches(li, cx, cy, cz)) {
        return 1;
    }
    for (j = 0; j < 4; j++) {
        k = j * m / 4;
        if (light_reaches(li, a[k].x + (cx - a[k].x) * 0.2f, a[k].y + (cy - a[k].y) * 0.2f,
                          a[k].z + (cz - a[k].z) * 0.2f)) {
            return 1;
        }
    }
    return 0;
}

/*
 * A cut stored as light's next decal (fill), or only counted. a[0..m) are
 * its corners with u, v in the plane, from the pool's centre; the picture
 * is `picture` and spans +/- half of them. nx..d0 is the face's plane.
 */
static void store_decal(const Cut *a, int m, int picture, float half,
                        float nx, float ny, float nz, float d0, int light, int fill)
{
    Decal *d;
    float *bx;
    float lo[3];
    float hi[3];
    int k;

    if (!fill) {
        lt_ndecal++;
        lt_ncorner += m;
        return;
    }
    if (lt_ndecal >= lt_decal_cap || lt_ncorner + m > lt_corner_cap) {
        return;
    }
    d = &lt_decal[lt_ndecal];
    d->first = lt_ncorner;
    d->n = m;
    d->variant = picture;
    d->nx = nx;
    d->ny = ny;
    d->nz = nz;
    d->d = d0;
    lo[0] = hi[0] = a[0].x;
    lo[1] = hi[1] = a[0].y;
    lo[2] = hi[2] = a[0].z;
    for (k = 1; k < m; k++) {
        lo[0] = a[k].x < lo[0] ? a[k].x : lo[0];
        lo[1] = a[k].y < lo[1] ? a[k].y : lo[1];
        lo[2] = a[k].z < lo[2] ? a[k].z : lo[2];
        hi[0] = a[k].x > hi[0] ? a[k].x : hi[0];
        hi[1] = a[k].y > hi[1] ? a[k].y : hi[1];
        hi[2] = a[k].z > hi[2] ? a[k].z : hi[2];
    }
    d->cx = (lo[0] + hi[0]) * 0.5f;
    d->cy = (lo[1] + hi[1]) * 0.5f;
    d->cz = (lo[2] + hi[2]) * 0.5f;
    d->ex = (hi[0] - lo[0]) * 0.5f;
    d->ey = (hi[1] - lo[1]) * 0.5f;
    d->ez = (hi[2] - lo[2]) * 0.5f;
    bx = &lt_box[light * 6];
    for (k = 0; k < m; k++) {
        float *c;

        c = &lt_corner[lt_ncorner * LIGHT_CORNER];
        c[0] = a[k].x;
        c[1] = a[k].y;
        c[2] = a[k].z;
        c[3] = a[k].u / (2.0f * half) + 0.5f;
        c[4] = a[k].v / (2.0f * half) + 0.5f;
        /* This light's first decal, first corner: the box starts here. */
        if (lt_ndecal == lt_first[light] && k == 0) {
            bx[0] = bx[3] = c[0];
            bx[1] = bx[4] = c[1];
            bx[2] = bx[5] = c[2];
        }
        bx[0] = c[0] < bx[0] ? c[0] : bx[0];
        bx[1] = c[1] < bx[1] ? c[1] : bx[1];
        bx[2] = c[2] < bx[2] ? c[2] : bx[2];
        bx[3] = c[0] > bx[3] ? c[0] : bx[3];
        bx[4] = c[1] > bx[4] ? c[1] : bx[4];
        bx[5] = c[2] > bx[5] ? c[2] : bx[5];
        lt_ncorner++;
    }
    lt_ndecal++;
}

static void cut_face(const float (*p)[3], int n, const float *vis, int two_sided,
                     const Light *li, float reach, int fill, int light)
{
    float nx, ny, nz, h, rr;
    float lit;
    float core;
    float d0;
    Frame f;
    Cut a[DECAL_MAX];
    int variant;
    int m;
    int k;

    if (n < 3 || n > DECAL_MAX - 8 || !light_frame(vis, p[0], two_sided, li, reach, &f)) {
        return;
    }
    nx = f.nx;
    ny = f.ny;
    nz = f.nz;
    h = f.h;
    rr = f.rr;
    variant = (int)(h / reach * (float)LIGHT_VARIANTS);
    if (variant >= LIGHT_VARIANTS) {
        variant = LIGHT_VARIANTS - 1;
    }
    /*
     * Only as far as its picture has colour: the outer ring of every
     * falloff picture rounds to black in RGB 565, and the highest band's
     * whole picture does (a light that only just reaches the face).
     */
    lit = light_lit(variant, lt_outdoor) * rr;
    if (lit < 1.0f) {
        return;
    }
    to_frame(&f, p, n, a);
    m = to_octagon(a, n, lit);
    if (m < 3) {
        return;
    }
    /* A patch in the octagon's corners, wholly outside the circle, adds nothing. */
    {
        float best;
        int inside;

        best = 1.0e30f;
        inside = 1;
        for (k = 0; k < m; k++) {
            const Cut *e0;
            const Cut *e1;
            float ex, ey, t, qx, qy, d2, cross;

            e0 = &a[k];
            e1 = &a[(k + 1) % m];
            ex = e1->u - e0->u;
            ey = e1->v - e0->v;
            /* Nearest point of this edge to the centre. */
            t = ex * ex + ey * ey;
            t = t > 0.0f ? -(e0->u * ex + e0->v * ey) / t : 0.0f;
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            qx = e0->u + ex * t;
            qy = e0->v + ey * t;
            d2 = qx * qx + qy * qy;
            best = d2 < best ? d2 : best;
            cross = ex * (-e0->v) - ey * (-e0->u);
            if (cross < 0.0f) {
                inside = 0;
            }
        }
        /* The centre inside a polygon wound either way: all crosses one sign. */
        if (!inside) {
            inside = 1;
            for (k = 0; k < m; k++) {
                const Cut *e0;
                const Cut *e1;

                e0 = &a[k];
                e1 = &a[(k + 1) % m];
                if ((e1->u - e0->u) * (-e0->v) - (e1->v - e0->v) * (-e0->u) > 0.0f) {
                    inside = 0;
                    break;
                }
            }
        }
        if (!inside && best >= lit * lit) {
            return;
        }
    }
    /*
     * The shadow rays only when filling: the count (light_build's first
     * pass) is then an upper bound, a decal a ray would drop counted too,
     * and the rays, three quarters of the cut, are cast once, not twice.
     */
    if (fill && !seen(li, a, m)) {
        return;
    }
    d0 = -(nx * p[0][0] + ny * p[0][1] + nz * p[0][2]);
    store_decal(a, m, variant, rr, nx, ny, nz, d0, light, fill);
    /*
     * A street lamp's hot middle, its second layer (light_texel): the
     * same face cut to the core's small square, drawn with the core's
     * picture. Most faces a lamp reaches miss that square and get none.
     */
    core = lt_outdoor ? light_core(variant) * rr : 0.0f;
    if (core >= 1.0f) {
        to_frame(&f, p, n, a);
        m = to_square(a, n, core);
        if (m >= 3) {
            store_decal(a, m, LIGHT_VARIANTS + variant, core, nx, ny, nz, d0, light, fill);
        }
    }
}

/*
 * A flat face of many triangles, as the ground is (a patch of 256-unit
 * tiles, two triangles each), would take a decal per triangle: about 32
 * on open ground under one street lamp, each transformed, clipped and
 * set up on the 233 every pass. When the triangles cover the whole of
 * the square that lies inside the face's outline, that rectangle is one
 * decal instead. A face that is not flat, or has a hole there (a tile
 * left out), returns 0 and is cut triangle by triangle.
 */
#define MERGE_FLAT 0.5f

static int merge_face(const Instance *in, const Mesh *mesh, const Face *face,
                      const float *vis, const Light *li, float reach, int fill, int light)
{
    const Tri *t0;
    float p0[3];
    float rect[4][3];
    float lo_u, hi_u, lo_v, hi_v;
    float area;
    Frame f;
    int t;
    int k;

    t0 = &mesh->tris[face->first];
    instance_point(in, t0->x[0], t0->y[0], t0->z[0], &p0[0], &p0[1], &p0[2]);
    if (!light_frame(vis, p0, 0, li, reach, &f)) {
        /* Before trusting that for every triangle, the face must be flat. */
        f.nx = vis[0];
        f.ny = vis[1];
        f.nz = vis[2];
        area = root(f.nx * f.nx + f.ny * f.ny + f.nz * f.nz);
        if (area < 1.0e-6f) {
            return 0;
        }
        f.nx /= area;
        f.ny /= area;
        f.nz /= area;
        for (t = face->first; t < face->first + face->ntris; t++) {
            for (k = 0; k < 3; k++) {
                float q[3];

                instance_point(in, mesh->tris[t].x[k], mesh->tris[t].y[k], mesh->tris[t].z[k],
                               &q[0], &q[1], &q[2]);
                if (df_absf(f.nx * (q[0] - p0[0]) + f.ny * (q[1] - p0[1])
                            + f.nz * (q[2] - p0[2])) > MERGE_FLAT) {
                    return 0;
                }
            }
        }
        return 1;
    }
    lo_u = lo_v = 1.0e30f;
    hi_u = hi_v = -1.0e30f;
    area = 0.0f;
    for (t = face->first; t < face->first + face->ntris; t++) {
        float q[3][3];
        Cut c[DECAL_MAX];
        int m;

        for (k = 0; k < 3; k++) {
            instance_point(in, mesh->tris[t].x[k], mesh->tris[t].y[k], mesh->tris[t].z[k],
                           &q[k][0], &q[k][1], &q[k][2]);
            if (df_absf(f.nx * (q[k][0] - f.cx) + f.ny * (q[k][1] - f.cy)
                        + f.nz * (q[k][2] - f.cz)) > MERGE_FLAT) {
                return 0;
            }
        }
        to_frame(&f, (const float (*)[3])q, 3, c);
        for (k = 0; k < 3; k++) {
            lo_u = c[k].u < lo_u ? c[k].u : lo_u;
            hi_u = c[k].u > hi_u ? c[k].u : hi_u;
            lo_v = c[k].v < lo_v ? c[k].v : lo_v;
            hi_v = c[k].v > hi_v ? c[k].v : hi_v;
        }
        m = to_square(c, 3, f.rr);
        for (k = 0; k < m; k++) {
            const Cut *e0;
            const Cut *e1;

            e0 = &c[k];
            e1 = &c[(k + 1) % m];
            area += e0->u * e1->v - e1->u * e0->v;
        }
    }
    area = df_absf(area) * 0.5f;
    lo_u = lo_u > -f.rr ? lo_u : -f.rr;
    hi_u = hi_u < f.rr ? hi_u : f.rr;
    lo_v = lo_v > -f.rr ? lo_v : -f.rr;
    hi_v = hi_v < f.rr ? hi_v : f.rr;
    if (hi_u <= lo_u || hi_v <= lo_v) {
        return 1;
    }
    /*
     * Every triangle wound the same way, so the signed sum is the area
     * covered; the rectangle is whole when it matches.
     */
    if (area < (hi_u - lo_u) * (hi_v - lo_v) * 0.999f) {
        return 0;
    }
    for (k = 0; k < 4; k++) {
        float u;
        float v;

        u = (k == 1 || k == 2) ? hi_u : lo_u;
        v = (k >= 2) ? hi_v : lo_v;
        rect[k][0] = f.cx + u * f.ux + v * f.vx;
        rect[k][1] = f.cy + u * f.uy + v * f.vy;
        rect[k][2] = f.cz + u * f.uz + v * f.vz;
    }
    cut_face((const float (*)[3])rect, 4, vis, 0, li, reach, fill, light);
    return 1;
}

/*
 * The face as one polygon when its triangles are an exact fan, as the
 * ARCH3D loader makes them; otherwise each triangle on its own.
 */
/* Faces f0..f1-1 of a model: a stream's cut goes a face at a time. */
static void light_faces(const Instance *in, const Light *li, float reach, int fill, int light, int f0, int f1)
{
    const Mesh *mesh;
    int f;

    mesh = in->mesh;
    for (f = f0; f < f1 && f < mesh->nfaces; f++) {
        const Face *face;
        const Tri *t0;
        float vis[3];
        float p[FACE_CORNERS][3];
        int fan;
        int t;
        int n;

        face = &mesh->faces[f];
        if (face->ntris < 1 || face->first < 0 || face->first + face->ntris > mesh->ntris) {
            continue;
        }
        t0 = &mesh->tris[face->first];
        if (t0->slot == SLOT_NONE) {
            continue;
        }
        vis[0] = in->m[0] * face->nx + in->m[1] * face->ny + in->m[2] * face->nz;
        vis[1] = in->m[3] * face->nx + in->m[4] * face->ny + in->m[5] * face->nz;
        vis[2] = in->m[6] * face->nx + in->m[7] * face->ny + in->m[8] * face->nz;
        fan = face->ntris + 2 <= FACE_CORNERS;
        for (t = face->first + 1; fan && t < face->first + face->ntris; t++) {
            const Tri *a;
            const Tri *b;

            a = &mesh->tris[t - 1];
            b = &mesh->tris[t];
            fan = b->x[0] == t0->x[0] && b->y[0] == t0->y[0] && b->z[0] == t0->z[0]
                && b->x[1] == a->x[2] && b->y[1] == a->y[2] && b->z[1] == a->z[2];
        }
        if (fan) {
            instance_point(in, t0->x[0], t0->y[0], t0->z[0], &p[0][0], &p[0][1], &p[0][2]);
            instance_point(in, t0->x[1], t0->y[1], t0->z[1], &p[1][0], &p[1][1], &p[1][2]);
            n = 2;
            for (t = face->first; t < face->first + face->ntris; t++) {
                instance_point(in, mesh->tris[t].x[2], mesh->tris[t].y[2], mesh->tris[t].z[2],
                               &p[n][0], &p[n][1], &p[n][2]);
                n++;
            }
            cut_face((const float (*)[3])p, n, vis, face->ntris == 1, li, reach, fill, light);
            continue;
        }
        if (face->ntris > 1 && merge_face(in, mesh, face, vis, li, reach, fill, light)) {
            continue;
        }
        for (t = face->first; t < face->first + face->ntris; t++) {
            int k;

            for (k = 0; k < 3; k++) {
                instance_point(in, mesh->tris[t].x[k], mesh->tris[t].y[k], mesh->tris[t].z[k],
                               &p[k][0], &p[k][1], &p[k][2]);
            }
            cut_face((const float (*)[3])p, 3, vis, face->ntris == 1, li, reach, fill, light);
        }
    }
}

/* light_faces for lightstream.c, a model of a chunk at a time; light_mesh here calls the static one. */
void lt_light_faces(const Instance *in, const Light *li, float reach, int fill, int light, int f0, int f1)
{
    light_faces(in, li, reach, fill, light, f0, f1);
}

static void light_mesh(const Instance *in, const Light *li, float reach, int fill, int light)
{
    light_faces(in, li, reach, fill, light, 0, in->mesh->nfaces);
}

void light_all(const Scene *scene, int fill)
{
    int i;
    int m;

    lt_ndecal = 0;
    lt_ncorner = 0;
    for (i = 0; i < scene->nlights; i++) {
        const Light *li;
        float reach;

        li = &scene->lights[i];
        reach = li->radius * (float)lt_range;
        if (fill) {
            lt_first[i] = lt_ndecal;
            lt_count[i] = 0;
        }
        if (reach < 1.0f) {
            continue;
        }
        /* The models it reaches, the still ones: they take its decals and shade it. */
        lt_nnear = 0;
        for (m = 0; m < scene->nmodels && lt_nnear < lt_near_cap; m++) {
            const Instance *in;
            const Bound *bd;

            in = &scene->models[m];
            if (!in->mesh || !in->mesh->faces || (m < lt_nmodels && lt_moves[m])) {
                continue;
            }
            if (scene->bounds) {
                bd = &scene->bounds[m];
                if (df_absf(bd->cx - li->x) > bd->ex + reach
                    || df_absf(bd->cy - li->y) > bd->ey + reach
                    || df_absf(bd->cz - li->z) > bd->ez + reach) {
                    continue;
                }
            }
            lt_near[lt_nnear++] = m;
        }
        for (m = 0; m < lt_nnear; m++) {
            light_mesh(&scene->models[lt_near[m]], li, reach, fill, i);
        }
        if (fill) {
            lt_count[i] = lt_ndecal - lt_first[i];
        }
    }
}
