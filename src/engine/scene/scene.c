/*
 * An instance and its mesh: the rotation, the corners numbered once
 * (mesh_index), the measured box, rays into a model, the line of sight
 * between two points, and the water at a point. The cull is scenecull.c;
 * the occlusion cells are sceneocc.c, sceneface.c and sceneseam.c
 * (docs/culling.md).
 */

#include "engine/scene/scene_internal.h"

/*
 * Turns a local point into a world point. The three columns of m[] are
 * the rotated axes. Built once when the entity is placed.
 */

static void rot_x(float a, float *y, float *z)
{
    float c, s, y1, z1;

    c = df_cos(a);
    s = df_sin(a);
    y1 = *y * c - *z * s;
    z1 = *y * s + *z * c;
    *y = y1;
    *z = z1;
}

static void rot_y(float a, float *x, float *z)
{
    float c, s, x1, z1;

    c = df_cos(a);
    s = df_sin(a);
    x1 = *x * c + *z * s;
    z1 = -*x * s + *z * c;
    *x = x1;
    *z = z1;
}

static void rot_z(float a, float *x, float *y)
{
    float c, s, x1, y1;

    c = df_cos(a);
    s = df_sin(a);
    x1 = *x * c - *y * s;
    y1 = *x * s + *y * c;
    *x = x1;
    *y = y1;
}

/* X, then Y, then Z. */
static void rot_xyz(float rx, float ry, float rz, float *x, float *y, float *z)
{
    rot_x(rx, y, z);
    rot_y(ry, x, z);
    rot_z(rz, x, y);
}

static void set_axes(Instance *in,
                     void (*spin)(float, float, float, float *, float *, float *),
                     float rx, float ry, float rz)
{
    float x, y, z;

    x = 1.0f;
    y = 0.0f;
    z = 0.0f;
    spin(rx, ry, rz, &x, &y, &z);
    in->m[0] = x;
    in->m[3] = y;
    in->m[6] = z;

    x = 0.0f;
    y = 1.0f;
    z = 0.0f;
    spin(rx, ry, rz, &x, &y, &z);
    in->m[1] = x;
    in->m[4] = y;
    in->m[7] = z;

    x = 0.0f;
    y = 0.0f;
    z = 1.0f;
    spin(rx, ry, rz, &x, &y, &z);
    in->m[2] = x;
    in->m[5] = y;
    in->m[8] = z;
}

void instance_set_rotation(Instance *in, float rx, float ry, float rz)
{
    set_axes(in, rot_xyz, df_wrap_tau(rx), df_wrap_tau(ry), df_wrap_tau(rz));
}

/*
 * mesh_index's scratch. A mesh of up to INDEX_TRIS triangles is indexed;
 * the table is open addressing over the corners' bits, a power of two at
 * least four times the corners so a probe is short.
 */
#define INDEX_TRIS 4096
#define INDEX_TABLE 16384

void mesh_index(Mesh *mesh)
{
    static df_u16 vid[INDEX_TRIS * 3];
    /* A slot holds a corner number + 1; 0 is empty. */
    static df_u16 table[INDEX_TABLE];
    /* The triangle corner each number was first seen at, to compare positions with. */
    static df_u16 first_t[MESH_VERTS_MAX];
    static df_u8 first_k[MESH_VERTS_MAX];
    df_u32 size;
    df_u32 i;
    int n;
    int t;
    int k;

    if (!mesh || mesh->vid || !mesh->tris || mesh->ntris < 1 || mesh->ntris > INDEX_TRIS) {
        return;
    }
    size = 16;
    while (size < (df_u32)mesh->ntris * 12u && size < INDEX_TABLE) {
        size <<= 1;
    }
    for (i = 0; i < size; i++) {
        table[i] = 0;
    }
    n = 0;
    for (t = 0; t < mesh->ntris; t++) {
        const Tri *tri;

        tri = &mesh->tris[t];
        for (k = 0; k < 3; k++) {
            union {
                float f;
                df_u32 u;
            } bx, by, bz;
            df_u32 h;
            int found;

            /* + 0 turns -0 into 0: the two are one place and hash alike. */
            bx.f = tri->x[k] + 0.0f;
            by.f = tri->y[k] + 0.0f;
            bz.f = tri->z[k] + 0.0f;
            h = (bx.u * 73856093u) ^ (by.u * 19349663u) ^ (bz.u * 83492791u);
            h = (h ^ (h >> 15)) & (size - 1u);
            found = -1;
            while (table[h]) {
                const Tri *o;
                int v;
                int ok;

                v = (int)table[h] - 1;
                o = &mesh->tris[first_t[v]];
                ok = first_k[v];
                if (o->x[ok] == tri->x[k] && o->y[ok] == tri->y[k] && o->z[ok] == tri->z[k]) {
                    found = v;
                    break;
                }
                h = (h + 1u) & (size - 1u);
            }
            if (found < 0) {
                if (n >= MESH_VERTS_MAX) {
                    return;
                }
                found = n++;
                first_t[found] = (df_u16)t;
                first_k[found] = (df_u8)k;
                table[h] = (df_u16)(found + 1);
            }
            vid[t * 3 + k] = (df_u16)found;
        }
    }
    mesh->vid = (df_u16 *)mem_alloc((df_u32)mesh->ntris * 3u * (df_u32)sizeof(df_u16));
    if (!mesh->vid) {
        return;
    }
    mem_copy(mesh->vid, vid, (df_u32)mesh->ntris * 3u * (df_u32)sizeof(df_u16));
    mesh->nverts = n;
}

void instance_point(const Instance *in, float lx, float ly, float lz,
                    float *x, float *y, float *z)
{
    *x = in->m[0] * lx + in->m[1] * ly + in->m[2] * lz + in->x;
    *y = in->m[3] * lx + in->m[4] * ly + in->m[5] * lz + in->y;
    *z = in->m[6] * lx + in->m[7] * ly + in->m[8] * lz + in->z;
}

void mesh_measure(Mesh *mesh)
{
    float minx, miny, minz, maxx, maxy, maxz;
    int t;
    int k;

    if (!mesh || mesh->ntris < 1 || !mesh->tris) {
        return;
    }
    if (mesh->bound_n == mesh->ntris) {
        return;
    }
    minx = maxx = mesh->tris[0].x[0];
    miny = maxy = mesh->tris[0].y[0];
    minz = maxz = mesh->tris[0].z[0];
    for (t = 0; t < mesh->ntris; t++) {
        for (k = 0; k < 3; k++) {
            float x, y, z;

            x = mesh->tris[t].x[k];
            y = mesh->tris[t].y[k];
            z = mesh->tris[t].z[k];
            if (x < minx) {
                minx = x;
            }
            if (y < miny) {
                miny = y;
            }
            if (z < minz) {
                minz = z;
            }
            if (x > maxx) {
                maxx = x;
            }
            if (y > maxy) {
                maxy = y;
            }
            if (z > maxz) {
                maxz = z;
            }
        }
    }
    mesh->cx = (minx + maxx) * 0.5f;
    mesh->cy = (miny + maxy) * 0.5f;
    mesh->cz = (minz + maxz) * 0.5f;
    mesh->ex = (maxx - minx) * 0.5f;
    mesh->ey = (maxy - miny) * 0.5f;
    mesh->ez = (maxz - minz) * 0.5f;
    mesh->bound_n = mesh->ntris;
}

int instance_world_box(const Instance *in, Bound *out)
{
    float lx, ly, lz;
    float lex, ley, lez;

    if (!out || !in || !in->mesh) {
        return 0;
    }
    mesh_measure(in->mesh);
    if (in->mesh->bound_n != in->mesh->ntris || in->mesh->ntris < 1) {
        return 0;
    }
    lx = in->mesh->cx;
    ly = in->mesh->cy;
    lz = in->mesh->cz;
    lex = in->mesh->ex;
    ley = in->mesh->ey;
    lez = in->mesh->ez;
    instance_point(in, lx, ly, lz, &out->cx, &out->cy, &out->cz);
    out->ex = df_absf(in->m[0]) * lex + df_absf(in->m[1]) * ley + df_absf(in->m[2]) * lez;
    out->ey = df_absf(in->m[3]) * lex + df_absf(in->m[4]) * ley + df_absf(in->m[5]) * lez;
    out->ez = df_absf(in->m[6]) * lex + df_absf(in->m[7]) * ley + df_absf(in->m[8]) * lez;
    return 1;
}

/* Both sides: Moller and Trumbore, "Fast, Minimum Storage Ray/Triangle Intersection" (1997). */
static int ray_tri(const float *o, const float *d, const Tri *tri, float len, float *t)
{
    float e1[3], e2[3], p[3], q[3], s[3];
    float det, inv, u, v, at;

    e1[0] = tri->x[1] - tri->x[0];
    e1[1] = tri->y[1] - tri->y[0];
    e1[2] = tri->z[1] - tri->z[0];
    e2[0] = tri->x[2] - tri->x[0];
    e2[1] = tri->y[2] - tri->y[0];
    e2[2] = tri->z[2] - tri->z[0];
    p[0] = d[1] * e2[2] - d[2] * e2[1];
    p[1] = d[2] * e2[0] - d[0] * e2[2];
    p[2] = d[0] * e2[1] - d[1] * e2[0];
    det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
    if (det > -1.0e-6f && det < 1.0e-6f) {
        return 0;
    }
    inv = 1.0f / det;
    s[0] = o[0] - tri->x[0];
    s[1] = o[1] - tri->y[0];
    s[2] = o[2] - tri->z[0];
    u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * inv;
    if (u < 0.0f || u > 1.0f) {
        return 0;
    }
    q[0] = s[1] * e1[2] - s[2] * e1[1];
    q[1] = s[2] * e1[0] - s[0] * e1[2];
    q[2] = s[0] * e1[1] - s[1] * e1[0];
    v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) * inv;
    if (v < 0.0f || u + v > 1.0f) {
        return 0;
    }
    at = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * inv;
    if (at < 0.0f || at > len) {
        return 0;
    }
    *t = at;
    return 1;
}

/* A ray into the model's frame: its axes are m's columns, unit and square. */
static void ray_into_model(const Instance *in, const float *o, const float *d, float *lo, float *ld)
{
    float rx, ry, rz;

    rx = o[0] - in->x;
    ry = o[1] - in->y;
    rz = o[2] - in->z;
    lo[0] = in->m[0] * rx + in->m[3] * ry + in->m[6] * rz;
    lo[1] = in->m[1] * rx + in->m[4] * ry + in->m[7] * rz;
    lo[2] = in->m[2] * rx + in->m[5] * ry + in->m[8] * rz;
    ld[0] = in->m[0] * d[0] + in->m[3] * d[1] + in->m[6] * d[2];
    ld[1] = in->m[1] * d[0] + in->m[4] * d[1] + in->m[7] * d[2];
    ld[2] = in->m[2] * d[0] + in->m[5] * d[1] + in->m[8] * d[2];
}

/*
 * The box round a segment in a model's frame, RAY_BOX_SLACK wider on
 * every side: a triangle with all three corners past one side of it
 * cannot be on the segment, and saying so is six compares where the
 * exact test (ray_tri) is a dozen multiplies. Most of a model's
 * triangles end there, as collide's gather drops them, before any
 * arithmetic. The slack is rounding's: a hit lies on the triangle and
 * on the segment, so inside the segment's own box to a rounding.
 */
#define RAY_BOX_SLACK 0.5f

typedef struct RayBox {
    float lo[3];
    float hi[3];
} RayBox;

/* The box of the segment from lo along ld for len, both in the model's frame. */
static void ray_box(RayBox *b, const float *lo, const float *ld, float len)
{
    int k;

    for (k = 0; k < 3; k++) {
        float end;

        end = lo[k] + ld[k] * len;
        b->lo[k] = (lo[k] < end ? lo[k] : end) - RAY_BOX_SLACK;
        b->hi[k] = (lo[k] > end ? lo[k] : end) + RAY_BOX_SLACK;
    }
}

/* 1 when every corner of the triangle is past one side of the box: it is not on the segment. */
static __inline__ int tri_off_box(const RayBox *b, const Tri *tri)
{
    return (tri->x[0] < b->lo[0] && tri->x[1] < b->lo[0] && tri->x[2] < b->lo[0])
        || (tri->x[0] > b->hi[0] && tri->x[1] > b->hi[0] && tri->x[2] > b->hi[0])
        || (tri->y[0] < b->lo[1] && tri->y[1] < b->lo[1] && tri->y[2] < b->lo[1])
        || (tri->y[0] > b->hi[1] && tri->y[1] > b->hi[1] && tri->y[2] > b->hi[1])
        || (tri->z[0] < b->lo[2] && tri->z[1] < b->lo[2] && tri->z[2] < b->lo[2])
        || (tri->z[0] > b->hi[2] && tri->z[1] > b->hi[2] && tri->z[2] > b->hi[2]);
}

int instance_ray(const Instance *in, const float *o, const float *d, float len, float *t)
{
    RayBox box;
    float lo[3];
    float ld[3];
    float at;
    int hit;
    int k;

    if (!in || !in->mesh || !in->mesh->tris) {
        return 0;
    }
    ray_into_model(in, o, d, lo, ld);
    ray_box(&box, lo, ld, len);
    hit = 0;
    for (k = 0; k < in->mesh->ntris; k++) {
        if (tri_off_box(&box, &in->mesh->tris[k])) {
            continue;
        }
        if (ray_tri(lo, ld, &in->mesh->tris[k], len, &at)) {
            /* Only a nearer one can win from here: the box closes in with the segment. */
            len = at;
            hit = 1;
            ray_box(&box, lo, ld, len);
        }
    }
    if (hit) {
        *t = len;
    }
    return hit;
}

int instance_ray_any(const Instance *in, const float *o, const float *d, float len)
{
    RayBox box;
    float lo[3];
    float ld[3];
    float at;
    int k;

    if (!in || !in->mesh || !in->mesh->tris) {
        return 0;
    }
    ray_into_model(in, o, d, lo, ld);
    ray_box(&box, lo, ld, len);
    for (k = 0; k < in->mesh->ntris; k++) {
        if (!tri_off_box(&box, &in->mesh->tris[k]) && ray_tri(lo, ld, &in->mesh->tris[k], len, &at)) {
            return 1;
        }
    }
    return 0;
}

int instance_faces(const Instance *in, const Camera *cam, const Basis *basis,
                   float nx, float ny, float nz,
                   float lx, float ly, float lz)
{
    float wnx, wny, wnz;
    float wx, wy, wz;

    if (!in || !cam || !basis) {
        return 1;
    }
    if (nx * nx + ny * ny + nz * nz < 1.0e-8f) {
        return 1;
    }
    /*
     * The normal and the point from the eye, both in the world: the view's
     * turn (yaw, pitch and roll) is a rotation, which keeps their dot
     * product, so the answer is the view's without working the view out.
     */
    wnx = in->m[0] * nx + in->m[1] * ny + in->m[2] * nz;
    wny = in->m[3] * nx + in->m[4] * ny + in->m[5] * nz;
    wnz = in->m[6] * nx + in->m[7] * ny + in->m[8] * nz;
    instance_point(in, lx, ly, lz, &wx, &wy, &wz);
    return wnx * (wx - cam->x) + wny * (wy - cam->y) + wnz * (wz - cam->z) < 0.0f;
}

static int mesh_box(Mesh *mesh, float *cx, float *cy, float *cz,
                    float *ex, float *ey, float *ez)
{
    mesh_measure(mesh);
    if (!mesh || mesh->bound_n != mesh->ntris || mesh->ntris < 1) {
        return 0;
    }
    *cx = mesh->cx;
    *cy = mesh->cy;
    *cz = mesh->cz;
    *ex = mesh->ex;
    *ey = mesh->ey;
    *ez = mesh->ez;
    return 1;
}

/*
 * World box of the mesh. The half-size is the local half-size times
 * the absolute columns of m[], so a rotated model stays inside the box.
 */
static int instance_box(const Instance *in, float *cx, float *cy, float *cz,
                        float *ex, float *ey, float *ez)
{
    float lx, ly, lz;
    float lex, ley, lez;

    if (!in || !mesh_box(in->mesh, &lx, &ly, &lz, &lex, &ley, &lez)) {
        return 0;
    }
    instance_point(in, lx, ly, lz, cx, cy, cz);
    *ex = df_absf(in->m[0]) * lex + df_absf(in->m[1]) * ley + df_absf(in->m[2]) * lez;
    *ey = df_absf(in->m[3]) * lex + df_absf(in->m[4]) * ley + df_absf(in->m[5]) * lez;
    *ez = df_absf(in->m[6]) * lex + df_absf(in->m[7]) * ley + df_absf(in->m[8]) * lez;
    return 1;
}

static int model_box(const Scene *scene, int index,
                     float *cx, float *cy, float *cz,
                     float *ex, float *ey, float *ez)
{
    const Bound *b;

    if (scene->bounds) {
        b = &scene->bounds[index];
        *cx = b->cx;
        *cy = b->cy;
        *cz = b->cz;
        *ex = b->ex;
        *ey = b->ey;
        *ez = b->ez;
        return 1;
    }
    return instance_box(&scene->models[index], cx, cy, cz, ex, ey, ez);
}

/* model_box for the culling and the occluders; the line of sight here calls the static one. */
int sc_model_box(const Scene *scene, int index,
                 float *cx, float *cy, float *cz,
                 float *ex, float *ey, float *ez)
{
    return model_box(scene, index, cx, cy, cz, ex, ey, ez);
}

/* 1 when the segment from o along unit d, len long, meets the box of half sizes ex, ey, ez about cx, cy, cz. */
static int segment_meets_box(const float *o, const float *d, float len,
                             float cx, float cy, float cz, float ex, float ey, float ez)
{
    float c[3];
    float e[3];
    float t0;
    float t1;
    int k;

    c[0] = cx;
    c[1] = cy;
    c[2] = cz;
    e[0] = ex;
    e[1] = ey;
    e[2] = ez;
    t0 = 0.0f;
    t1 = len;
    for (k = 0; k < 3; k++) {
        float near_t;
        float far_t;

        /* Along the slab: inside it or never. */
        if (d[k] > -1.0e-6f && d[k] < 1.0e-6f) {
            if (o[k] < c[k] - e[k] || o[k] > c[k] + e[k]) {
                return 0;
            }
            continue;
        }
        near_t = (c[k] - e[k] - o[k]) / d[k];
        far_t = (c[k] + e[k] - o[k]) / d[k];
        if (near_t > far_t) {
            float swap;

            swap = near_t;
            near_t = far_t;
            far_t = swap;
        }
        t0 = near_t > t0 ? near_t : t0;
        t1 = far_t < t1 ? far_t : t1;
        if (t0 > t1) {
            return 0;
        }
    }
    return 1;
}

/*
 * A segment's own box, its lowest and highest corner, and whether a box
 * (centre and half sizes) lies wholly past one side of it. Six compares:
 * asked of a span or a model before segment_meets_box, whose slabs are
 * six divides, 39 cycles each on the Pentium. A line through a dungeon
 * block passes the boxes of a few of its seventy models; the rest end here.
 */
typedef struct SegBox {
    float lo[3];
    float hi[3];
} SegBox;

static void segment_box(SegBox *b, const float *o, const float *d, float len)
{
    int k;

    for (k = 0; k < 3; k++) {
        float end;

        end = o[k] + d[k] * len;
        b->lo[k] = o[k] < end ? o[k] : end;
        b->hi[k] = o[k] > end ? o[k] : end;
    }
}

static __inline__ int box_off_segment(const SegBox *b, float cx, float cy, float cz, float ex, float ey, float ez)
{
    return cx - ex > b->hi[0] || cx + ex < b->lo[0]
        || cy - ey > b->hi[1] || cy + ey < b->lo[1]
        || cz - ez > b->hi[2] || cz + ez < b->lo[2];
}

/* 1 when model i has a drawn triangle on the segment (seg is its box). The first one found answers: which is nearest does not matter. */
static int model_on_segment(const Scene *scene, int i, const float *o, const float *d, float len, const SegBox *seg)
{
    const Instance *in;
    RayBox box;
    float cx, cy, cz, ex, ey, ez;
    float lo[3];
    float ld[3];
    float at;
    int k;

    in = &scene->models[i];
    if (!in->mesh || !in->mesh->tris || !model_box(scene, i, &cx, &cy, &cz, &ex, &ey, &ez)
        || box_off_segment(seg, cx, cy, cz, ex, ey, ez)
        || !segment_meets_box(o, d, len, cx, cy, cz, ex, ey, ez)) {
        return 0;
    }
    ray_into_model(in, o, d, lo, ld);
    ray_box(&box, lo, ld, len);
    for (k = 0; k < in->mesh->ntris; k++) {
        const Tri *tri;

        tri = &in->mesh->tris[k];
        if (tri->slot != SLOT_NONE && !tri_off_box(&box, tri) && ray_tri(lo, ld, tri, len, &at)) {
            return 1;
        }
    }
    return 0;
}

int scene_line_blocked(const Scene *scene, const float *from, const float *to, float stop_short)
{
    SegBox seg;
    float d[3];
    float len;
    int solid;
    int i;
    int s;

    d[0] = to[0] - from[0];
    d[1] = to[1] - from[1];
    d[2] = to[2] - from[2];
    len = df_sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!scene || !scene->models || len <= stop_short) {
        return 0;
    }
    d[0] /= len;
    d[1] /= len;
    d[2] /= len;
    len -= stop_short;
    segment_box(&seg, from, d, len);
    solid = scene_solid_models(scene);
    if (scene->nspans < 1 || !scene->spans) {
        for (i = 0; i < solid; i++) {
            if (model_on_segment(scene, i, from, d, len, &seg)) {
                return 1;
            }
        }
        return 0;
    }
    /* A span's box first: a stream's thousands of model slots are mostly in spans the line misses. */
    for (s = 0; s < scene->nspans; s++) {
        const Span *sp;

        sp = &scene->spans[s];
        if (sp->count < 1 || box_off_segment(&seg, sp->cx, sp->cy, sp->cz, sp->ex, sp->ey, sp->ez)
            || !segment_meets_box(from, d, len, sp->cx, sp->cy, sp->cz, sp->ex, sp->ey, sp->ez)) {
            continue;
        }
        for (i = sp->first; i < sp->first + sp->count && i < solid; i++) {
            if (model_on_segment(scene, i, from, d, len, &seg)) {
                return 1;
            }
        }
    }
    return 0;
}

int scene_solid_models(const Scene *scene)
{
    if (!scene) { return 0; }
    return scene->solid_models > 0 && scene->solid_models < scene->nmodels ? scene->solid_models : scene->nmodels;
}

/* ---- Water (docs/water.md) ---------------------------------------- */

static int water_from(const Scene *scene, SceneWalk *w, int span)
{
    for (; span < scene->nspans; span++) {
        const Span *sp;

        sp = &scene->spans[span];
        if (sp->wcount > 0) {
            w->span = span;
            w->end = sp->wfirst + sp->wcount;
            return sp->wfirst;
        }
    }
    return -1;
}

int scene_water_first(const Scene *scene, SceneWalk *w)
{
    w->span = 0;
    w->end = 0;
    if (!scene || !scene->water || scene->nwater < 1) {
        return -1;
    }
    if (scene->sprite_spans && scene->spans) {
        return water_from(scene, w, 0);
    }
    w->end = scene->nwater;
    return 0;
}

int scene_water_next(const Scene *scene, SceneWalk *w, int i)
{
    if (i + 1 < w->end) {
        return i + 1;
    }
    if (scene->sprite_spans && scene->spans) {
        return water_from(scene, w, w->span + 1);
    }
    return -1;
}

static int usable_from(const Scene *scene, SceneWalk *w, int span)
{
    for (; span < scene->nspans; span++) {
        const Span *sp;

        sp = &scene->spans[span];
        if (sp->ucount > 0) {
            w->span = span;
            w->end = sp->ufirst + sp->ucount;
            return sp->ufirst;
        }
    }
    return -1;
}

int scene_usable_first(const Scene *scene, SceneWalk *w)
{
    w->span = 0;
    w->end = 0;
    if (!scene || !scene->usables || scene->nusables < 1) {
        return -1;
    }
    if (scene->sprite_spans && scene->spans) {
        return usable_from(scene, w, 0);
    }
    w->end = scene->nusables;
    return 0;
}

int scene_usable_next(const Scene *scene, SceneWalk *w, int i)
{
    if (i + 1 < w->end) {
        return i + 1;
    }
    if (scene->sprite_spans && scene->spans) {
        return usable_from(scene, w, w->span + 1);
    }
    return -1;
}

int scene_water_at(const Scene *scene, float x, float z, float *y, df_u32 *color)
{
    const struct Water *best;
    SceneWalk walk;
    int i;

    best = 0;
    for (i = scene_water_first(scene, &walk); i >= 0; i = scene_water_next(scene, &walk, i)) {
        const struct Water *w;

        w = &scene->water[i];
        if (x >= w->x0 && x <= w->x1 && z >= w->z0 && z <= w->z1 && (!best || w->y > best->y)) {
            best = w;
        }
    }
    if (!best) {
        return 0;
    }
    if (y) {
        *y = best->y;
    }
    if (color) {
        *color = best->color;
    }
    return 1;
}

int scene_water_body(const Scene *scene, float x, float eye_y, float z)
{
    float level;
    float feet;

    if (!scene_water_at(scene, x, z, &level, 0)) {
        return WATER_DRY;
    }
    feet = eye_y - WALK_EYE;
    if (eye_y < level) {
        return WATER_HEAD;
    }
    if (feet + WALK_HEIGHT * 0.5f < level) {
        return WATER_WAIST;
    }
    return feet < level ? WATER_FEET : WATER_DRY;
}
