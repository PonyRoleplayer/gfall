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

int instance_ray(const Instance *in, const float *o, const float *d, float len, float *t)
{
    float lo[3];
    float ld[3];
    float at;
    int hit;
    int k;

    if (!in || !in->mesh || !in->mesh->tris) {
        return 0;
    }
    ray_into_model(in, o, d, lo, ld);
    hit = 0;
    for (k = 0; k < in->mesh->ntris; k++) {
        if (ray_tri(lo, ld, &in->mesh->tris[k], len, &at)) {
            len = at;
            hit = 1;
        }
    }
    if (hit) {
        *t = len;
    }
    return hit;
}

int instance_ray_any(const Instance *in, const float *o, const float *d, float len)
{
    float lo[3];
    float ld[3];
    float at;
    int k;

    if (!in || !in->mesh || !in->mesh->tris) {
        return 0;
    }
    ray_into_model(in, o, d, lo, ld);
    for (k = 0; k < in->mesh->ntris; k++) {
        if (ray_tri(lo, ld, &in->mesh->tris[k], len, &at)) {
            return 1;
        }
    }
    return 0;
}

int instance_faces(const Instance *in, const Camera *cam, const Basis *basis,
                   float nx, float ny, float nz,
                   float lx, float ly, float lz)
{
    float wx, wy, wz;
    float vx, vy, vz;
    float x1, z1;
    float vnx, vny, vnz;

    if (!in || !cam || !basis) {
        return 1;
    }
    if (nx * nx + ny * ny + nz * nz < 1.0e-8f) {
        return 1;
    }
    wx = in->m[0] * nx + in->m[1] * ny + in->m[2] * nz;
    wy = in->m[3] * nx + in->m[4] * ny + in->m[5] * nz;
    wz = in->m[6] * nx + in->m[7] * ny + in->m[8] * nz;
    x1 = wx * basis->rx + wz * basis->rz;
    z1 = wx * basis->fx + wz * basis->fz;
    vnx = x1;
    vny = wy * basis->cp - z1 * basis->sp;
    vnz = wy * basis->sp + z1 * basis->cp;
    instance_point(in, lx, ly, lz, &wx, &wy, &wz);
    camera_view(cam, basis, wx, wy, wz, &vx, &vy, &vz);
    return vnx * vx + vny * vy + vnz * vz < 0.0f;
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

/* 1 when model i has a drawn triangle on the segment. The first one found answers: which is nearest does not matter. */
static int model_on_segment(const Scene *scene, int i, const float *o, const float *d, float len)
{
    const Instance *in;
    float cx, cy, cz, ex, ey, ez;
    float lo[3];
    float ld[3];
    float at;
    int k;

    in = &scene->models[i];
    if (!in->mesh || !in->mesh->tris || !model_box(scene, i, &cx, &cy, &cz, &ex, &ey, &ez)
        || !segment_meets_box(o, d, len, cx, cy, cz, ex, ey, ez)) {
        return 0;
    }
    ray_into_model(in, o, d, lo, ld);
    for (k = 0; k < in->mesh->ntris; k++) {
        if (in->mesh->tris[k].slot != SLOT_NONE && ray_tri(lo, ld, &in->mesh->tris[k], len, &at)) {
            return 1;
        }
    }
    return 0;
}

int scene_line_blocked(const Scene *scene, const float *from, const float *to, float stop_short)
{
    float d[3];
    float len;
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
    if (scene->nspans < 1 || !scene->spans) {
        for (i = 0; i < scene_solid_models(scene); i++) {
            if (model_on_segment(scene, i, from, d, len)) {
                return 1;
            }
        }
        return 0;
    }
    /* A span's box first: a stream's thousands of model slots are mostly in spans the line misses. */
    for (s = 0; s < scene->nspans; s++) {
        const Span *sp;

        sp = &scene->spans[s];
        if (sp->count < 1 || !segment_meets_box(from, d, len, sp->cx, sp->cy, sp->cz, sp->ex, sp->ey, sp->ez)) {
            continue;
        }
        for (i = sp->first; i < sp->first + sp->count && i < scene_solid_models(scene); i++) {
            if (model_on_segment(scene, i, from, d, len)) {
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

int scene_water_at(const Scene *scene, float x, float z, float *y, df_u32 *color)
{
    const struct Water *best;
    int i;

    best = 0;
    for (i = 0; scene && scene->water && i < scene->nwater; i++) {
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
