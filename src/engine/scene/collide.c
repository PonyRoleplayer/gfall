#include "engine/scene/collide.h"
#include "engine/scene/interact.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

/*
 * See collide.h and docs/collision.md. Per frame: one gather, a few
 * sweeps over the gathered set. No allocation after collide_use, and no
 * float-to-int cast outside it (df_ifloor), so the x87 never changes its
 * rounding mode in the frame.
 */

/* The model grid's cells, world units on a side: a quarter of a city block. */
#define CELL 512.0f
#define GRID_MAX 256
/*
 * In ellipsoid space the body is a sphere of this radius: the world is
 * scaled by one over the body's radii, so every "1" in Fauerby's method
 * is this.
 */
#define SPHERE 1.0f
/* The whole of a sweep's motion, as the fraction t of it: a contact past this is not met. */
#define WHOLE_MOVE 1.0f
/*
 * The gap a sweep leaves before what it hits, in ellipsoid space (a unit
 * is the body's radius): 1/200 of it, a tenth of a world unit. Without
 * it the body ends exactly on the plane and the next sweep starts
 * embedded in it.
 */
#define VERY_CLOSE 0.005f
/* A small outward bias keeps rounding from turning a slide back into a hit. */
#define TANGENT_BIAS 1.0e-6f
/* Slides per sweep: hit, slide along, hit again. Five settles any corner. */
#define SLIDE_STEPS 5
/*
 * A body is inside a triangle when its centre is nearer than this,
 * squared: four gaps short of touching, (SPHERE - 4 VERY_CLOSE)^2. A
 * body resting a sweep's gap away, or two after a corner, is not inside.
 */
#define INSIDE_SQUARED 0.96f
/*
 * Too small to be anything: a length (a motion, a normal, twice a
 * sliver's area) under NOTHING is none, and NOTHING_SQUARED is the same
 * for a squared length or a quadratic's leading term.
 */
#define NOTHING 1.0e-6f
#define NOTHING_SQUARED 1.0e-12f
/* A motion's part toward a plane under this is along the plane: it never reaches it. */
#define ALONG_PLANE 1.0e-7f
/* A ray this nearly in a triangle's plane (the determinant of Moller and Trumbore) misses it. */
#define RAY_IN_PLANE 1.0e-9f
/* The half size of a model with no box (model_box). */
#define NO_BOX -1.0f
/* Past any coordinate: where a minimum or a maximum starts. */
#define FAR_OFF 1.0e30f
/* CollideHit.floor_y and ceiling_y before any contact: outside the -1..1 a unit normal's y can be. */
#define NO_FLOOR_Y -2.0f
#define NO_CEILING_Y 2.0f
/* The shape until collide_set_shape: a person's upper body, 16 across and 36 up. */
#define FIRST_RX 16.0f
#define FIRST_RY 36.0f
/* The least radius a shape may have, either way. */
#define LEAST_RADIUS 1.0f

/*
 * A gathered triangle, twice. WTri is its corners in the world, kept so
 * another shape can be asked of the same gather without gathering again.
 * CTri is the same triangle in ellipsoid space, what the sweeps read:
 * corners, unit normal, plane n . p + d = 0, and whether it is a floor.
 */
typedef struct WTri {
    float p[3][3];
    /* Its mesh triangle's Tri.surface, for the floor a body stands on (collide_floor_surface). */
    int surface;
} WTri;

typedef struct CTri {
    float a[3];
    float b[3];
    float c[3];
    float n[3];
    float d;
    /* 1 when a body can stand on it: its world normal rises at least COLLIDE_FLOOR, either way up. */
    int floor;
} CTri;

static WTri g_world[COLLIDE_SET];
static CTri g_set[COLLIDE_SET];
static int g_nset;
static int g_dropped;
static int g_quiet;

static float g_rx = FIRST_RX;
static float g_ry = FIRST_RY;
static float g_irx = 1.0f / FIRST_RX;
static float g_iry = 1.0f / FIRST_RY;
/*
 * 1 when the shape changed since g_set was made from g_world: the next
 * query makes it again (shape_set). A walking body asks two shapes of
 * one gather, its upper body and its whole body; each change used to
 * gather again, grid, boxes, triangles and all.
 */
static int g_shape_stale;

/* The model grid: for each cell, the models whose box reaches into it. */
static const Scene *g_scene;
static int g_nmodels;
/* Scene.version the grid was built for. */
static int g_version;
/*
 * The grid's buffers and their room, kept while the heap they came from
 * lives (cap_epoch): a streamed world rebuilds the grid every time a
 * chunk comes or goes, and new buffers each time would fill the heap.
 */
static int g_first_cap;
static int g_mark_cap;
static int g_refs_cap;
static df_u32 g_cap_epoch;
static df_u32 g_epoch;
static int g_built;
/*
 * 1 for a streamed scene (Scene.sprite_spans): no grid. The gather walks
 * the spans, two a chunk slot with their boxes, then the models of those
 * its box meets. A grid over every slot's models was built again each
 * time a chunk came or went: 23,000 boxes three times over, a hitch on
 * the 233 at every chunk crossed (docs/streaming.md).
 */
static int g_by_span;
static float g_x0;
static float g_z0;
static float g_cell;
static int g_gw;
static int g_gh;
static int *g_first;
static int *g_refs;
/* Gather stamps, so a model in several cells is gathered once. */
static df_u32 *g_mark;
static df_u32 g_stamp;
static float g_miny;
static float g_maxy;

/*
 * Doors (docs/collision.md, Doors): what each solid model is to a gather,
 * one byte a model, made again only when a mover's state changed
 * (mover_serial) or the scene did. A door's leaf is solid only shut.
 */
enum {
    LEAF_NONE,
    /* A door at MOVER_START: solid, but to a body already in it (collide_gather_body). */
    LEAF_SHUT,
    /* A door opening, open or closing: left out of every gather. */
    LEAF_OPEN
};
static df_u8 *g_leaf;
static int g_leaf_cap;
/* The heap g_leaf came from: a new one (another place) means a new buffer. */
static df_u32 g_leaf_epoch;
/* What the table was made from. */
static const Scene *g_leaf_scene;
static int g_leaf_version;
static int g_leaf_models;
static df_u32 g_leaf_serial;
static int g_leaf_made;
/* 1 when the scene has a door leaf at all: else the table is not read. */
static int g_leaf_any;
/* The body's centre the gather in hand leaves shut doors out for, or 0 (collide_gather_body). */
static const float *g_inside;

static int overlap_from(const float *pos, int first);

static float root(float x)
{
    if (x <= 0.0f) {
        return 0.0f;
    }
    __asm__ __volatile__("fsqrt" : "=t"(x) : "0"(x));
    return x;
}

static float dot3(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross3(const float *a, const float *b, float *out)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

void collide_set_shape(float rx, float ry)
{
    rx = rx > LEAST_RADIUS ? rx : LEAST_RADIUS;
    ry = ry > LEAST_RADIUS ? ry : LEAST_RADIUS;
    if (rx == g_rx && ry == g_ry) {
        return;
    }
    g_rx = rx;
    g_ry = ry;
    g_irx = 1.0f / g_rx;
    g_iry = 1.0f / g_ry;
    /* The set held is the old shape's: made again when next read, if it is. */
    g_shape_stale = g_nset > 0;
}

/*
 * A world triangle in the shape's ellipsoid space, with its plane. 0 for
 * a sliver, which has no plane to slide on; its neighbours carry the
 * shape.
 */
static int shape_tri(CTri *ct, const WTri *wt)
{
    float e1[3];
    float e2[3];
    float len;
    float wy;
    int k;

    for (k = 0; k < 3; k++) {
        float *p;

        p = k == 0 ? ct->a : (k == 1 ? ct->b : ct->c);
        p[0] = wt->p[k][0] * g_irx;
        p[1] = wt->p[k][1] * g_iry;
        p[2] = wt->p[k][2] * g_irx;
    }
    for (k = 0; k < 3; k++) {
        e1[k] = ct->b[k] - ct->a[k];
        e2[k] = ct->c[k] - ct->a[k];
    }
    cross3(e1, e2, ct->n);
    len = root(dot3(ct->n, ct->n));
    if (len < NOTHING) {
        return 0;
    }
    ct->n[0] /= len;
    ct->n[1] /= len;
    ct->n[2] /= len;
    ct->d = -dot3(ct->n, ct->a);
    /*
     * Flat enough to stand on: its normal, scaled back to the world,
     * rises at least COLLIDE_FLOOR. Either way up: the triangles are
     * two-sided, and ARCH3D winds a floor's normal down, away from the
     * side it is seen from. Worked out here once, not at each of the
     * ten points a step asks a floor of.
     */
    wy = ct->n[1] * g_iry;
    ct->floor = df_absf(ct->n[1]) >= NOTHING
        && wy * wy >= COLLIDE_FLOOR * COLLIDE_FLOOR
            * (ct->n[0] * ct->n[0] * g_irx * g_irx + wy * wy + ct->n[2] * ct->n[2] * g_irx * g_irx);
    return 1;
}

/* The set in the shape it is asked in: made again from the world triangles after a change of shape. */
static void shape_set(void)
{
    int i;
    int n;

    if (!g_shape_stale) {
        return;
    }
    g_shape_stale = 0;
    n = 0;
    for (i = 0; i < g_nset; i++) {
        if (shape_tri(&g_set[n], &g_world[i])) {
            g_world[n] = g_world[i];
            n++;
        }
    }
    g_nset = n;
}

void collide_extent(float *miny, float *maxy)
{
    *miny = g_miny;
    *maxy = g_maxy;
}

void collide_stats(int *gathered, int *dropped)
{
    shape_set();
    *gathered = g_nset;
    *dropped = g_dropped;
}

/* ---- The model grid ------------------------------------------------- */

static void model_box(const Scene *scene, int i, Bound *out)
{
    if (scene->bounds) {
        *out = scene->bounds[i];
        return;
    }
    if (!instance_world_box(&scene->models[i], out)) {
        /* No box: a negative half size, which the callers skip (ex < 0). */
        out->cx = out->cy = out->cz = 0.0f;
        out->ex = out->ey = out->ez = NO_BOX;
    }
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* The cells a box covers, clamped to the grid. */
static void cell_span(float minx, float minz, float maxx, float maxz,
                      int *x0, int *z0, int *x1, int *z1)
{
    *x0 = clampi(df_ifloor((minx - g_x0) / g_cell), 0, g_gw - 1);
    *z0 = clampi(df_ifloor((minz - g_z0) / g_cell), 0, g_gh - 1);
    *x1 = clampi(df_ifloor((maxx - g_x0) / g_cell), 0, g_gw - 1);
    *z1 = clampi(df_ifloor((maxz - g_z0) / g_cell), 0, g_gh - 1);
}

int collide_use(const Scene *scene)
{
    float minx, minz, maxx, maxz;
    int i;
    int nref;
    int pass;

    if (!scene || scene_solid_models(scene) < 1) {
        g_built = 0;
        return 0;
    }
    if (g_built && scene == g_scene && scene_solid_models(scene) == g_nmodels && g_epoch == mem_epoch()
        && scene->version == g_version) {
        return 1;
    }
    g_built = 0;
    if (scene->sprite_spans && scene->spans) {
        /* The height the scene spans, from the spans' boxes: a few hundred, not every model. */
        g_miny = FAR_OFF;
        g_maxy = -FAR_OFF;
        for (i = 0; i < scene->nspans; i++) {
            const Span *sp;

            sp = &scene->spans[i];
            if (sp->count < 1) {
                continue;
            }
            g_miny = sp->cy - sp->ey < g_miny ? sp->cy - sp->ey : g_miny;
            g_maxy = sp->cy + sp->ey > g_maxy ? sp->cy + sp->ey : g_maxy;
        }
        g_by_span = 1;
        g_scene = scene;
        g_nmodels = scene_solid_models(scene);
        g_version = scene->version;
        g_epoch = mem_epoch();
        g_built = 1;
        return 1;
    }
    g_by_span = 0;
    minx = minz = g_miny = FAR_OFF;
    maxx = maxz = g_maxy = -FAR_OFF;
    for (i = 0; i < scene_solid_models(scene); i++) {
        Bound b;

        model_box(scene, i, &b);
        if (b.ex < 0.0f) {
            continue;
        }
        minx = b.cx - b.ex < minx ? b.cx - b.ex : minx;
        maxx = b.cx + b.ex > maxx ? b.cx + b.ex : maxx;
        minz = b.cz - b.ez < minz ? b.cz - b.ez : minz;
        maxz = b.cz + b.ez > maxz ? b.cz + b.ez : maxz;
        g_miny = b.cy - b.ey < g_miny ? b.cy - b.ey : g_miny;
        g_maxy = b.cy + b.ey > g_maxy ? b.cy + b.ey : g_maxy;
    }
    if (maxx < minx) {
        return 0;
    }
    /* A wider cell for a huge place, so the grid stays at most GRID_MAX a side. */
    g_cell = CELL;
    while ((maxx - minx) / g_cell >= (float)GRID_MAX || (maxz - minz) / g_cell >= (float)GRID_MAX) {
        g_cell *= 2.0f;
    }
    g_x0 = minx;
    g_z0 = minz;
    g_gw = df_ifloor((maxx - minx) / g_cell) + 1;
    g_gh = df_ifloor((maxz - minz) / g_cell) + 1;
    if (g_cap_epoch != mem_epoch()) {
        g_first_cap = 0;
        g_mark_cap = 0;
        g_refs_cap = 0;
        g_cap_epoch = mem_epoch();
    }
    if (g_gw * g_gh + 1 > g_first_cap) {
        g_first = (int *)mem_alloc((df_u32)(g_gw * g_gh + 1) * (df_u32)sizeof(int));
        g_first_cap = g_first ? g_gw * g_gh + 1 : 0;
    }
    if (scene_solid_models(scene) > g_mark_cap) {
        g_mark = (df_u32 *)mem_alloc((df_u32)scene_solid_models(scene) * (df_u32)sizeof(df_u32));
        g_mark_cap = g_mark ? scene_solid_models(scene) : 0;
    }
    if (!g_first || !g_mark || !g_first_cap || !g_mark_cap) {
        log_text(LOG_ERROR, "collide: out of memory for the model grid");
        return 0;
    }
    for (i = 0; i <= g_gw * g_gh; i++) {
        g_first[i] = 0;
    }
    /* Count each cell's models, then lay them out, then fill. */
    nref = 0;
    for (pass = 0; pass < 2; pass++) {
        if (pass == 1) {
            int run;

            if (nref > g_refs_cap || !g_refs) {
                g_refs = (int *)mem_alloc((df_u32)(nref > 0 ? nref : 1) * (df_u32)sizeof(int));
                g_refs_cap = g_refs ? (nref > 0 ? nref : 1) : 0;
            }
            if (!g_refs || !g_refs_cap) {
                log_text(LOG_ERROR, "collide: out of memory for the model grid");
                return 0;
            }
            run = 0;
            for (i = 0; i <= g_gw * g_gh; i++) {
                int n;

                n = g_first[i];
                g_first[i] = run;
                run += n;
            }
        }
        for (i = 0; i < scene_solid_models(scene); i++) {
            Bound b;
            int x0, z0, x1, z1, x, z;

            model_box(scene, i, &b);
            if (b.ex < 0.0f || !scene->models[i].mesh) {
                continue;
            }
            cell_span(b.cx - b.ex, b.cz - b.ez, b.cx + b.ex, b.cz + b.ez, &x0, &z0, &x1, &z1);
            for (z = z0; z <= z1; z++) {
                for (x = x0; x <= x1; x++) {
                    if (pass == 0) {
                        g_first[z * g_gw + x]++;
                        nref++;
                    } else {
                        g_refs[g_first[z * g_gw + x]++] = i;
                    }
                }
            }
        }
    }
    /* The fill moved each start to the next cell's: shift back. */
    for (i = g_gw * g_gh; i > 0; i--) {
        g_first[i] = g_first[i - 1];
    }
    g_first[0] = 0;
    for (i = 0; i < scene_solid_models(scene); i++) {
        g_mark[i] = 0;
    }
    g_stamp = 0;
    g_scene = scene;
    g_nmodels = scene_solid_models(scene);
    g_version = scene->version;
    g_epoch = mem_epoch();
    g_built = 1;
    /* A streamed world rebuilds often: its grids are only a debug line. */
    log_print(scene->version ? LOG_DEBUG : LOG_INFO, "collide: %d models in a %d x %d grid of %d, %d entries",
              scene_solid_models(scene), g_gw, g_gh, df_iround(g_cell), nref);
    return 1;
}

/* ---- The gather ----------------------------------------------------- */

/*
 * One model's triangles that meet the box. The box goes into the model's
 * own frame (the matrix is a rotation, so its transpose undoes it), and
 * each triangle is tested there against its own corners' range: no
 * transform for the many that miss. A survivor is turned into the world
 * and kept there (g_world), and in ellipsoid space with its plane (g_set).
 */
static void gather_model(const Instance *in, const float *wc, const float *we)
{
    const float *m;
    const Mesh *mesh;
    /* The box in the model's frame: its lowest and highest corner. */
    float lo[3];
    float hi[3];
    float dx, dy, dz;
    int t;
    int k;

    m = in->m;
    mesh = in->mesh;
    dx = wc[0] - in->x;
    dy = wc[1] - in->y;
    dz = wc[2] - in->z;
    for (k = 0; k < 3; k++) {
        float centre;
        float half;

        centre = m[k] * dx + m[3 + k] * dy + m[6 + k] * dz;
        half = df_absf(m[k]) * we[0] + df_absf(m[3 + k]) * we[1] + df_absf(m[6 + k]) * we[2];
        lo[k] = centre - half;
        hi[k] = centre + half;
    }
    for (t = 0; t < mesh->ntris; t++) {
        const Tri *tri;
        WTri *wt;

        tri = &mesh->tris[t];
        /* A face the loader could not texture is not part of the place. */
        if (tri->slot == SLOT_NONE) {
            continue;
        }
        /* All three corners past one side of the box: it cannot meet it. */
        if ((tri->x[0] < lo[0] && tri->x[1] < lo[0] && tri->x[2] < lo[0])
            || (tri->x[0] > hi[0] && tri->x[1] > hi[0] && tri->x[2] > hi[0])
            || (tri->y[0] < lo[1] && tri->y[1] < lo[1] && tri->y[2] < lo[1])
            || (tri->y[0] > hi[1] && tri->y[1] > hi[1] && tri->y[2] > hi[1])
            || (tri->z[0] < lo[2] && tri->z[1] < lo[2] && tri->z[2] < lo[2])
            || (tri->z[0] > hi[2] && tri->z[1] > hi[2] && tri->z[2] > hi[2])) {
            continue;
        }
        if (g_nset >= COLLIDE_SET) {
            g_dropped++;
            continue;
        }
        wt = &g_world[g_nset];
        for (k = 0; k < 3; k++) {
            instance_point(in, tri->x[k], tri->y[k], tri->z[k], &wt->p[k][0], &wt->p[k][1], &wt->p[k][2]);
        }
        wt->surface = (int)tri->surface;
        if (shape_tri(&g_set[g_nset], wt)) {
            g_nset++;
        }
    }
}

/* A long sight ray's box is far wider than the set: what it leaves out is expected, and not worth a log line a frame. */
void collide_quiet(int on)
{
    g_quiet = on;
}

/*
 * The door table for g_scene as it stands: made again when a mover's state
 * changed or the scene did, else kept. A scene with no door leaf leaves
 * g_leaf_any 0 and nothing is read. Making it is a pass over the movers
 * and a byte a model, a few times each time a door is used.
 */
static void leaves_fresh(void)
{
    const Scene *s;
    int n;
    int i;

    s = g_scene;
    n = scene_solid_models(s);
    if (g_leaf_made && g_leaf_scene == s && g_leaf_version == s->version && g_leaf_models == n
        && g_leaf_serial == mover_serial() && g_leaf_epoch == mem_epoch()) {
        return;
    }
    if (g_leaf_epoch != mem_epoch()) {
        /* The heap the buffer came from may be gone with its place. */
        g_leaf = 0;
        g_leaf_cap = 0;
        g_leaf_epoch = mem_epoch();
    }
    g_leaf_made = 1;
    g_leaf_scene = s;
    g_leaf_version = s->version;
    g_leaf_models = n;
    g_leaf_serial = mover_serial();
    g_leaf_any = 0;
    for (i = 0; i < s->nmovers; i++) {
        const Mover *m;

        m = &s->movers[i];
        if (!m->door || m->teleport || !m->inst || m->model < 0 || m->model >= n) {
            continue;
        }
        if (!g_leaf_any) {
            if (n > g_leaf_cap) {
                g_leaf = (df_u8 *)mem_alloc((df_u32)n);
                g_leaf_cap = g_leaf ? n : 0;
            }
            if (!g_leaf_cap) {
                log_text(LOG_ERROR, "collide: out of memory for the doors, every door stays solid");
                return;
            }
            mem_zero(g_leaf, (df_u32)n);
            g_leaf_any = 1;
        }
        g_leaf[m->model] = (df_u8)(m->state == MOVER_START ? LEAF_SHUT : LEAF_OPEN);
    }
}

/*
 * Model i into the set, unless it is a door's leaf that is open or
 * swinging, or shut round the body the gather is for (g_inside): its
 * triangles go in, and come out again if that body's shape cuts them.
 */
static void gather_solid(int i, const float *wc, const float *we)
{
    int first;
    int leaf;

    leaf = g_leaf_any ? g_leaf[i] : LEAF_NONE;
    if (leaf == LEAF_OPEN) {
        return;
    }
    first = g_nset;
    gather_model(&g_scene->models[i], wc, we);
    if (leaf == LEAF_SHUT && g_inside && overlap_from(g_inside, first)) {
        g_nset = first;
    }
}

int collide_gather_body(float minx, float miny, float minz,
                        float maxx, float maxy, float maxz, const float *centre)
{
    int n;

    g_inside = centre;
    n = collide_gather(minx, miny, minz, maxx, maxy, maxz);
    g_inside = 0;
    return n;
}

int collide_gather(float minx, float miny, float minz,
                   float maxx, float maxy, float maxz)
{
    float wc[3];
    float we[3];
    int x0, z0, x1, z1, x, z;

    g_nset = 0;
    g_dropped = 0;
    /* What is gathered now is gathered in the shape as it is. */
    g_shape_stale = 0;
    if (!g_built) {
        return 0;
    }
    leaves_fresh();
    wc[0] = (minx + maxx) * 0.5f;
    wc[1] = (miny + maxy) * 0.5f;
    wc[2] = (minz + maxz) * 0.5f;
    we[0] = (maxx - minx) * 0.5f;
    we[1] = (maxy - miny) * 0.5f;
    we[2] = (maxz - minz) * 0.5f;
    if (g_by_span) {
        int s;

        /* A model is in one span at a time (its slot's ground, near or far, or the rest): no marks. */
        for (s = 0; s < g_scene->nspans; s++) {
            const Span *sp;
            int i;

            sp = &g_scene->spans[s];
            if (sp->count < 1 || df_absf(sp->cx - wc[0]) > sp->ex + we[0]
                || df_absf(sp->cy - wc[1]) > sp->ey + we[1] || df_absf(sp->cz - wc[2]) > sp->ez + we[2]) {
                continue;
            }
            for (i = sp->first; i < sp->first + sp->count && i < scene_solid_models(g_scene); i++) {
                const Bound *b;

                b = &g_scene->bounds[i];
                if (!g_scene->models[i].mesh || b->ex < 0.0f
                    || df_absf(b->cx - wc[0]) > b->ex + we[0] || df_absf(b->cy - wc[1]) > b->ey + we[1]
                    || df_absf(b->cz - wc[2]) > b->ez + we[2]) {
                    continue;
                }
                gather_solid(i, wc, we);
            }
        }
        if (g_dropped > 0 && !g_quiet) {
            log_print(LOG_WARN, "collide: %d triangles past the %d the set holds were left out",
                      g_dropped, COLLIDE_SET);
        }
        return g_nset;
    }
    g_stamp++;
    cell_span(minx, minz, maxx, maxz, &x0, &z0, &x1, &z1);
    for (z = z0; z <= z1; z++) {
        for (x = x0; x <= x1; x++) {
            int r;

            for (r = g_first[z * g_gw + x]; r < g_first[z * g_gw + x + 1]; r++) {
                int i;
                Bound b;

                i = g_refs[r];
                if (g_mark[i] == g_stamp) {
                    continue;
                }
                g_mark[i] = g_stamp;
                model_box(g_scene, i, &b);
                if (df_absf(b.cx - wc[0]) > b.ex + we[0] || df_absf(b.cy - wc[1]) > b.ey + we[1]
                    || df_absf(b.cz - wc[2]) > b.ez + we[2]) {
                    continue;
                }
                gather_solid(i, wc, we);
            }
        }
    }
    if (g_dropped > 0 && !g_quiet) {
        log_print(LOG_WARN, "collide: %d triangles past the %d the set holds were left out",
                  g_dropped, COLLIDE_SET);
    }
    return g_nset;
}

/* ---- The sweep ------------------------------------------------------ */

typedef struct Contact {
    int found;
    float t;
    float point[3];
} Contact;

/*
 * The smaller root of a t^2 + b t + c in (0, limit), if any: when the
 * sphere's surface reaches a corner or an edge's line.
 */
static int lowest_root(float a, float b, float c, float limit, float *out)
{
    float det;
    float t;

    /* With a positive leading term, distance is smallest at -b / (2a). */
    if (a < NOTHING_SQUARED || b >= 0.0f) {
        return 0;
    }
    /*
     * Already touching or inside: this motion would go deeper. Use a
     * contact now, since the positive root is where it comes out.
     */
    if (c <= 0.0f) {
        *out = 0.0f;
        return 1;
    }
    det = b * b - 4.0f * a * c;
    if (det < 0.0f) {
        return 0;
    }
    /* The smaller root without subtracting nearly equal numbers. */
    t = (2.0f * c) / (-b + root(det));
    if (t < limit) {
        *out = t;
        return 1;
    }
    return 0;
}

/* p on the triangle's plane inside it: barycentric, as Ericson's 3.4. */
static int inside(const CTri *tr, const float *p)
{
    float v0[3], v1[3], v2[3];
    float d00, d01, d02, d11, d12, den, u, v;
    int k;

    for (k = 0; k < 3; k++) {
        v0[k] = tr->c[k] - tr->a[k];
        v1[k] = tr->b[k] - tr->a[k];
        v2[k] = p[k] - tr->a[k];
    }
    d00 = dot3(v0, v0);
    d01 = dot3(v0, v1);
    d02 = dot3(v0, v2);
    d11 = dot3(v1, v1);
    d12 = dot3(v1, v2);
    den = d00 * d11 - d01 * d01;
    if (den <= NOTHING_SQUARED) {
        return 0;
    }
    /* The two weights times den, which is positive: inside is both at least 0 and their sum at most den. No divide. */
    u = d11 * d02 - d01 * d12;
    v = d00 * d12 - d01 * d02;
    return u >= 0.0f && v >= 0.0f && u + v <= den;
}

/*
 * A unit sphere at base moving by vel against one triangle, both sides.
 * Updates c when this contact comes sooner. vv is |vel|^2.
 */
static void sweep_tri(const CTri *tr, const float *base, const float *vel, float vv, Contact *c)
{
    float n[3];
    float dist;
    float ndv;
    float t0;
    float t;
    float point[3];
    int found;
    int embedded;
    int k;

    n[0] = tr->n[0];
    n[1] = tr->n[1];
    n[2] = tr->n[2];
    dist = dot3(n, base) + tr->d;
    ndv = dot3(n, vel);
    /* Both sides count: face the plane toward the sphere. */
    if (dist < 0.0f) {
        n[0] = -n[0];
        n[1] = -n[1];
        n[2] = -n[2];
        dist = -dist;
        ndv = -ndv;
    }
    embedded = 0;
    if (ndv > 0.0f) {
        /*
         * Moving away from the plane: its face cannot be met, and a body in
         * it can leave. But within reach of the plane (dist < 1) an edge or a
         * corner of the triangle off to its side still can, until the body
         * leaves that reach. Returning here let a body that had slid along
         * one wall walk into the end of the next, a wall's edge facing it
         * (docs/collision.md, The sweep).
         */
        if (dist >= SPHERE) {
            return;
        }
        embedded = 1;
        t0 = 0.0f;
    } else if (ndv > -ALONG_PLANE) {
        /* Along the plane: never its face, and its edges only within reach. */
        if (dist >= SPHERE) {
            return;
        }
        embedded = 1;
        t0 = 0.0f;
    } else {
        float t1;

        /* When the sphere's front reaches the plane, and when its back leaves it. */
        t0 = (SPHERE - dist) / ndv;
        t1 = (-SPHERE - dist) / ndv;
        if (t0 > t1) {
            t = t0;
            t0 = t1;
            t1 = t;
        }
        if (t0 > WHOLE_MOVE || t1 < 0.0f) {
            return;
        }
        t0 = t0 < 0.0f ? 0.0f : t0;
    }
    found = 0;
    t = c->found ? c->t : WHOLE_MOVE;
    /* The sphere meets the plane inside the triangle: that is the first contact. */
    if (!embedded && t0 < t) {
        float p[3];

        for (k = 0; k < 3; k++) {
            p[k] = base[k] - n[k] + vel[k] * t0;
        }
        if (inside(tr, p)) {
            c->found = 1;
            c->t = t0;
            c->point[0] = p[0];
            c->point[1] = p[1];
            c->point[2] = p[2];
            return;
        }
    }
    /* Otherwise it may meet a corner or an edge first. */
    {
        /* The corner after each, round the triangle. */
        static const int next[3] = { 1, 2, 0 };
        const float *v[3];
        float nt;

        v[0] = tr->a;
        v[1] = tr->b;
        v[2] = tr->c;
        for (k = 0; k < 3; k++) {
            float d[3];
            float b;
            float cc;

            d[0] = base[0] - v[k][0];
            d[1] = base[1] - v[k][1];
            d[2] = base[2] - v[k][2];
            b = 2.0f * dot3(vel, d);
            cc = dot3(d, d) - SPHERE * SPHERE;
            if (lowest_root(vv, b, cc, t, &nt)) {
                t = nt;
                found = 1;
                point[0] = v[k][0];
                point[1] = v[k][1];
                point[2] = v[k][2];
            }
        }
        for (k = 0; k < 3; k++) {
            const float *p1;
            const float *p2;
            float edge[3];
            float btv[3];
            float across[3];
            float offset[3];
            float es, a, b, cc, f;
            int j;

            p1 = v[k];
            p2 = v[next[k]];
            for (j = 0; j < 3; j++) {
                edge[j] = p2[j] - p1[j];
                btv[j] = p1[j] - base[j];
            }
            /* Use the actual perpendicular components. The difference of
             * two squared lengths can give a false edge hit when sliding
             * parallel to a long edge. */
            cross3(edge, vel, across);
            a = dot3(across, across);
            if (a < NOTHING_SQUARED) { continue; }
            cross3(edge, btv, offset);
            b = -2.0f * dot3(across, offset);
            if (b >= 0.0f) { continue; }
            es = dot3(edge, edge);
            cc = dot3(offset, offset) - es * SPHERE * SPHERE;
            if (lowest_root(a, b, cc, t, &nt)) {
                f = (dot3(edge, vel) * nt - dot3(edge, btv)) / es;
                if (f >= 0.0f && f <= 1.0f) {
                    t = nt;
                    found = 1;
                    for (j = 0; j < 3; j++) {
                        point[j] = p1[j] + f * edge[j];
                    }
                }
            }
        }
    }
    if (found) {
        c->found = 1;
        c->t = t;
        c->point[0] = point[0];
        c->point[1] = point[1];
        c->point[2] = point[2];
    }
}

float collide_slide(float *pos, float vx, float vy, float vz, CollideHit *hit)
{
    float base[3];
    float vel[3];
    float start[3];
    float want;
    int step;
    int i;

    if (hit) {
        hit->hit = 0;
        hit->floor_y = NO_FLOOR_Y;
        hit->ceiling_y = NO_CEILING_Y;
        hit->wall = 0;
        hit->wall_normal[0] = hit->wall_normal[1] = hit->wall_normal[2] = 0;
    }
    want = root(vx * vx + vy * vy + vz * vz);
    if (want < NOTHING) {
        return 1.0f;
    }
    shape_set();
    base[0] = pos[0] * g_irx;
    base[1] = pos[1] * g_iry;
    base[2] = pos[2] * g_irx;
    vel[0] = vx * g_irx;
    vel[1] = vy * g_iry;
    vel[2] = vz * g_irx;
    start[0] = pos[0];
    start[1] = pos[1];
    start[2] = pos[2];
    for (step = 0; step < SLIDE_STEPS; step++) {
        Contact c;
        float vv;
        float len;
        float sn[3];
        float sl;
        float back;
        float advance;
        float into;
        float wx, wy, wz, wl;

        vv = dot3(vel, vel);
        if (vv < NOTHING_SQUARED) {
            break;
        }
        len = root(vv);
        c.found = 0;
        c.t = WHOLE_MOVE;
        for (i = 0; i < g_nset; i++) {
            sweep_tri(&g_set[i], base, vel, vv, &c);
        }
        if (!c.found) {
            base[0] += vel[0];
            base[1] += vel[1];
            base[2] += vel[2];
            break;
        }
        /* Stop just short of contact. Use the normal at impact even if the
         * hit was too close to advance to it. */
        back = c.t * len;
        advance = back >= VERY_CLOSE ? (back - VERY_CLOSE) / len : 0.0f;
        for (i = 0; i < 3; i++) {
            sn[i] = (base[i] - c.point[i]) + vel[i] * c.t;
            base[i] += vel[i] * advance;
        }
        sl = root(dot3(sn, sn));
        if (sl < NOTHING) {
            break;
        }
        for (i = 0; i < 3; i++) {
            sn[i] /= sl;
        }
        if (hit) {
            /* The normal back in the world: scaled by 1 / radius, then unit. */
            wx = sn[0] * g_irx;
            wy = sn[1] * g_iry;
            wz = sn[2] * g_irx;
            wl = root(wx * wx + wy * wy + wz * wz);
            wy = wl > 0.0f ? wy / wl : 0.0f;
            hit->hit = 1;
            hit->floor_y = wy > hit->floor_y ? wy : hit->floor_y;
            hit->ceiling_y = wy < hit->ceiling_y ? wy : hit->ceiling_y;
            /* The most upright thing met is the wall the body is against. */
            if (wl > 0.0f && df_absf(wy) < COLLIDE_WALL
                && (!hit->wall || df_absf(wy) < df_absf(hit->wall_normal[1]))) {
                hit->wall = 1;
                hit->wall_normal[0] = wx / wl;
                hit->wall_normal[1] = wy;
                hit->wall_normal[2] = wz / wl;
            }
        }
        /* Project the displacement directly. Reconstructing it from world
         * positions rounds off small slides and can repeatedly hit the same
         * edge at t=0. Bias the tangent out by one part per million. */
        into = dot3(vel, sn) - len * TANGENT_BIAS;
        for (i = 0; i < 3; i++) {
            vel[i] = (vel[i] - sn[i] * into) * (1.0f - advance);
        }
    }
    pos[0] = base[0] * g_rx;
    pos[1] = base[1] * g_ry;
    pos[2] = base[2] * g_rx;
    {
        float dx, dy, dz;

        dx = pos[0] - start[0];
        dy = pos[1] - start[1];
        dz = pos[2] - start[2];
        return root(dx * dx + dy * dy + dz * dz) / want;
    }
}

/* ---- Static queries ------------------------------------------------- */

/* Closest point of a triangle to p: Ericson, Real-Time Collision Detection 5.1.5. */
static void closest(const CTri *tr, const float *p, float *out)
{
    float ab[3], ac[3], ap[3], bp[3], cp[3];
    float d1, d2, d3, d4, d5, d6, va, vb, vc, v, w, den;
    int k;

    for (k = 0; k < 3; k++) {
        ab[k] = tr->b[k] - tr->a[k];
        ac[k] = tr->c[k] - tr->a[k];
        ap[k] = p[k] - tr->a[k];
        bp[k] = p[k] - tr->b[k];
        cp[k] = p[k] - tr->c[k];
    }
    d1 = dot3(ab, ap);
    d2 = dot3(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        for (k = 0; k < 3; k++) {
            out[k] = tr->a[k];
        }
        return;
    }
    d3 = dot3(ab, bp);
    d4 = dot3(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        for (k = 0; k < 3; k++) {
            out[k] = tr->b[k];
        }
        return;
    }
    vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        v = d1 / (d1 - d3);
        for (k = 0; k < 3; k++) {
            out[k] = tr->a[k] + v * ab[k];
        }
        return;
    }
    d5 = dot3(ab, cp);
    d6 = dot3(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        for (k = 0; k < 3; k++) {
            out[k] = tr->c[k];
        }
        return;
    }
    vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        w = d2 / (d2 - d6);
        for (k = 0; k < 3; k++) {
            out[k] = tr->a[k] + w * ac[k];
        }
        return;
    }
    va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f) {
        w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        for (k = 0; k < 3; k++) {
            out[k] = tr->b[k] + w * (tr->c[k] - tr->b[k]);
        }
        return;
    }
    den = 1.0f / (va + vb + vc);
    v = vb * den;
    w = vc * den;
    for (k = 0; k < 3; k++) {
        out[k] = tr->a[k] + ab[k] * v + ac[k] * w;
    }
}

int collide_overlap(const float *pos)
{
    return overlap_from(pos, 0);
}

/* collide_overlap over the set from triangle first on: one model's, just gathered (gather_solid). */
static int overlap_from(const float *pos, int first)
{
    float p[3];
    int i;

    shape_set();
    p[0] = pos[0] * g_irx;
    p[1] = pos[1] * g_iry;
    p[2] = pos[2] * g_irx;
    for (i = first; i < g_nset; i++) {
        float q[3];
        float d[3];

        closest(&g_set[i], p, q);
        d[0] = p[0] - q[0];
        d[1] = p[1] - q[1];
        d[2] = p[2] - q[2];
        if (dot3(d, d) < INSIDE_SQUARED) {
            return 1;
        }
    }
    return 0;
}

int collide_ray(const float *o, const float *d, float len, float *t)
{
    float p[3];
    float v[3];
    float best;
    int found;
    int i;

    shape_set();
    /*
     * The segment in the set's space (the shape's 1/radius scale): a
     * fraction along it is the same fraction in the world.
     */
    p[0] = o[0] * g_irx;
    p[1] = o[1] * g_iry;
    p[2] = o[2] * g_irx;
    v[0] = d[0] * len * g_irx;
    v[1] = d[1] * len * g_iry;
    v[2] = d[2] * len * g_irx;
    /* As a fraction of the segment: its whole length to start with. */
    best = 1.0f;
    found = 0;
    for (i = 0; i < g_nset; i++) {
        const CTri *tr;
        float e1[3], e2[3], h[3], s[3], q[3];
        float a, f, u, w, k;

        /* Moller and Trumbore, from either side. */
        tr = &g_set[i];
        e1[0] = tr->b[0] - tr->a[0];
        e1[1] = tr->b[1] - tr->a[1];
        e1[2] = tr->b[2] - tr->a[2];
        e2[0] = tr->c[0] - tr->a[0];
        e2[1] = tr->c[1] - tr->a[1];
        e2[2] = tr->c[2] - tr->a[2];
        h[0] = v[1] * e2[2] - v[2] * e2[1];
        h[1] = v[2] * e2[0] - v[0] * e2[2];
        h[2] = v[0] * e2[1] - v[1] * e2[0];
        a = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
        if (df_absf(a) < RAY_IN_PLANE) {
            continue;
        }
        f = 1.0f / a;
        s[0] = p[0] - tr->a[0];
        s[1] = p[1] - tr->a[1];
        s[2] = p[2] - tr->a[2];
        u = f * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
        if (u < 0.0f || u > 1.0f) {
            continue;
        }
        q[0] = s[1] * e1[2] - s[2] * e1[1];
        q[1] = s[2] * e1[0] - s[0] * e1[2];
        q[2] = s[0] * e1[1] - s[1] * e1[0];
        w = f * (v[0] * q[0] + v[1] * q[1] + v[2] * q[2]);
        if (w < 0.0f || u + w > 1.0f) {
            continue;
        }
        k = f * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
        if (k >= 0.0f && k < best) {
            best = k;
            found = 1;
        }
    }
    if (found) {
        *t = best * len;
    }
    return found;
}

/* The Tri.surface of the floor collide_floor last found; 0 when it found none. */
static int g_floor_surface;

int collide_floor_surface(void)
{
    return g_floor_surface;
}

int collide_floor(float x, float z, float y_top, float y_bottom, float *y)
{
    float px;
    float pz;
    float best;
    int found;
    int surface;
    int i;

    shape_set();
    px = x * g_irx;
    pz = z * g_irx;
    best = y_bottom;
    found = 0;
    surface = 0;
    for (i = 0; i < g_nset; i++) {
        const CTri *tr;
        float d0, d1, d2, h;

        tr = &g_set[i];
        /* Only what a body can stand on (shape_tri). */
        if (!tr->floor) {
            continue;
        }
        /* x, z inside the triangle seen from above: the same side of all three edges. */
        d0 = (tr->b[0] - tr->a[0]) * (pz - tr->a[2]) - (tr->b[2] - tr->a[2]) * (px - tr->a[0]);
        d1 = (tr->c[0] - tr->b[0]) * (pz - tr->b[2]) - (tr->c[2] - tr->b[2]) * (px - tr->b[0]);
        d2 = (tr->a[0] - tr->c[0]) * (pz - tr->c[2]) - (tr->a[2] - tr->c[2]) * (px - tr->c[0]);
        if (!((d0 >= 0.0f && d1 >= 0.0f && d2 >= 0.0f) || (d0 <= 0.0f && d1 <= 0.0f && d2 <= 0.0f))) {
            continue;
        }
        h = -(tr->d + tr->n[0] * px + tr->n[2] * pz) / tr->n[1] * g_ry;
        if (h <= y_top && h >= best) {
            best = h;
            found = 1;
            /* g_world[i] is g_set[i]'s world triangle: shape_set keeps the two in step. */
            surface = g_world[i].surface;
        }
    }
    g_floor_surface = surface;
    if (found) {
        *y = best;
    }
    return found;
}

/* collide_floor_at's column reaches this far round the point: enough to hold the triangle under it. */
#define FLOOR_COLUMN 1.0f

int collide_floor_at(const Scene *scene, float x, float z, float y_top, float y_bottom, float *y)
{
    if (!collide_use(scene)) {
        return 0;
    }
    collide_gather(x - FLOOR_COLUMN, y_bottom, z - FLOOR_COLUMN, x + FLOOR_COLUMN, y_top, z + FLOOR_COLUMN);
    return collide_floor(x, z, y_top, y_bottom, y);
}
