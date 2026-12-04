#include "engine/scene/interact.h"
#include "engine/scene/ent.h"
#include "engine/scene/walker.h"
#include "engine/scene/body.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/sound/sound.h"

/*
 * See interact.h and docs/interact.md. Distances are world units, 40 a
 * metre (Daggerfall Unity's scale).
 */

/* A moving model is heard full within 2 m and not past 30: a door across a hall. */
#define MOVER_INNER 80.0f
#define MOVER_REACH 1200.0f
/* A chain longer than this is taken to loop back on itself. */
#define CHAIN_MAX 64
/* A usable this much behind the wall the ray met still counts: its face is the wall. */
#define WALL_SLACK 0.5f
#define SAY_MAX 64

static UseHandler g_handler;
static int g_locks = 1;
static int g_view;
static int g_aimed = -1;
static char g_say[SAY_MAX];
static float g_say_left;
/* The last frame's scene and the heap it was on: a place's heap dies with it. */
static const Scene *g_scene;
static df_u32 g_scene_epoch;

void interact_set_handler(UseHandler fn)
{
    g_handler = fn;
}

void interact_set_locks(int on)
{
    g_locks = on ? 1 : 0;
}

int interact_locks(void)
{
    return g_locks;
}

void interact_set_view(int units)
{
    /* A range too small to hold anything is "on": `useview 1`. */
    if (units > 0 && units < INTERACT_VIEW_SMALL) {
        units = INTERACT_VIEW_ON;
    }
    g_view = units < 0 ? 0 : (units > INTERACT_VIEW_MAX ? INTERACT_VIEW_MAX : units);
    if (!g_view) {
        g_aimed = -1;
    }
}

int interact_view(void)
{
    return g_view;
}

/* trigview: its range, 0 off. */
static int g_trig_view;

void interact_set_trigger_view(int units)
{
    if (units > 0 && units < INTERACT_VIEW_SMALL) {
        units = INTERACT_VIEW_ON;
    }
    g_trig_view = units < 0 ? 0 : (units > INTERACT_VIEW_MAX ? INTERACT_VIEW_MAX : units);
}

int interact_trigger_view(void)
{
    return g_trig_view;
}

int interact_aimed(void)
{
    return g_aimed;
}

const Scene *interact_scene(void)
{
    return g_scene && g_scene_epoch == mem_epoch() ? g_scene : 0;
}

void interact_say(const char *text)
{
    df_copy(g_say, text ? text : "", SAY_MAX);
    g_say_left = g_say[0] ? INTERACT_SAY : 0.0f;
}

const char *interact_saying(int *alpha)
{
    float half;

    half = INTERACT_SAY * 0.5f;
    if (g_say_left <= 0.0f || !g_say[0]) {
        if (alpha) {
            *alpha = 0;
        }
        return 0;
    }
    if (alpha) {
        *alpha = g_say_left >= half ? 255 : df_iround(255.0f * g_say_left / half);
    }
    return g_say;
}

/*
 * Clip the ray's span t0..t1 to the slab lo..hi of one axis, where the
 * ray starts at o and moves d along it. 0 when nothing of it is left.
 */
static int slab(float o, float d, float lo, float hi, float *t0, float *t1)
{
    float a;
    float b;
    float inv;

    if (d > -1.0e-6f && d < 1.0e-6f) {
        return o >= lo && o <= hi;
    }
    inv = 1.0f / d;
    a = (lo - o) * inv;
    b = (hi - o) * inv;
    if (a > b) {
        float s;

        s = a;
        a = b;
        b = s;
    }
    if (a > *t0) {
        *t0 = a;
    }
    if (b < *t1) {
        *t1 = b;
    }
    return *t0 <= *t1;
}

/* Where the ray enters a box of half sizes e about c, in the box's own axes. */
static int box_enter(const float *o, const float *d, const float *c, const float *e,
                     float len, float *t)
{
    float t0;
    float t1;
    int k;

    t0 = 0.0f;
    t1 = len;
    for (k = 0; k < 3; k++) {
        if (!slab(o[k], d[k], c[k] - e[k], c[k] + e[k], &t0, &t1)) {
            return 0;
        }
    }
    *t = t0;
    return 1;
}

/* The ray in a model's frame: its axes are m's columns, which are unit and square. */
static void to_model(const Instance *in, const float *o, const float *d, float *lo, float *ld)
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

/* Where the ray first meets usable u, within len. 0 when it does not. */
static int usable_enter(const Scene *scene, const Usable *u, const float *o, const float *d,
                        float len, float *t)
{
    float lo[3];
    float ld[3];
    float c[3];
    float e[3];

    if (u->model >= 0) {
        const Instance *in;

        if (u->model >= scene->nmodels) {
            return 0;
        }
        in = &scene->models[u->model];
        if (!in->mesh) {
            return 0;
        }
        mesh_measure(in->mesh);
        if (in->mesh->bound_n < 1) {
            return 0;
        }
        to_model(in, o, d, lo, ld);
        c[0] = in->mesh->cx;
        c[1] = in->mesh->cy;
        c[2] = in->mesh->cz;
        e[0] = in->mesh->ex;
        e[1] = in->mesh->ey;
        e[2] = in->mesh->ez;
        /*
         * The eye inside the model's box (a big hollow model round the
         * player, as in Sentinel's palace): the box is met at 0 in every
         * direction and would take every use. Then the usable is met only
         * where the ray meets its own triangles, within len (its reach,
         * and the first wall plus slack), so only when it is what the eye
         * looks at. From outside, its box stays the target, as before.
         */
        if (df_absf(lo[0] - c[0]) <= e[0] && df_absf(lo[1] - c[1]) <= e[1]
            && df_absf(lo[2] - c[2]) <= e[2]) {
            return instance_ray(in, o, d, len, t);
        }
        return box_enter(lo, ld, c, e, len, t);
    }
    if (u->sprite >= 0) {
        const Flat *fl;

        if (u->sprite >= scene->nsprites) {
            return 0;
        }
        fl = &scene->sprites[u->sprite];
        c[0] = fl->x;
        c[1] = fl->y;
        c[2] = fl->z;
        e[0] = fl->w * 0.5f;
        e[1] = fl->h * 0.5f;
        e[2] = fl->w * 0.5f;
        return box_enter(o, d, c, e, len, t);
    }
    {
        float rx, ry, rz;

        /* Across the face (t = up x n), up, out along the normal. */
        rx = o[0] - u->cx;
        ry = o[1] - u->cy;
        rz = o[2] - u->cz;
        lo[0] = u->nz * rx - u->nx * rz;
        lo[1] = ry;
        lo[2] = u->nx * rx + u->nz * rz;
        ld[0] = u->nz * d[0] - u->nx * d[2];
        ld[1] = d[1];
        ld[2] = u->nx * d[0] + u->nz * d[2];
        c[0] = 0.0f;
        c[1] = 0.0f;
        c[2] = 0.0f;
        e[0] = u->hw;
        e[1] = u->hh;
        e[2] = u->hd;
        return box_enter(lo, ld, c, e, len, t);
    }
}

/* The nearest model triangle along the ray within len; -1 for none. */
/*
 * The ray's own box, its lowest and highest corner, and whether a box
 * lies wholly past one side of it: six compares before box_enter's
 * slabs, which divide. Most models of a span the ray enters end here.
 */
typedef struct RaySpan {
    float lo[3];
    float hi[3];
} RaySpan;

static void ray_span(RaySpan *r, const float *o, const float *d, float len)
{
    int k;

    for (k = 0; k < 3; k++) {
        float end;

        end = o[k] + d[k] * len;
        r->lo[k] = o[k] < end ? o[k] : end;
        r->hi[k] = o[k] > end ? o[k] : end;
    }
}

static __inline__ int off_ray(const RaySpan *r, float cx, float cy, float cz, float ex, float ey, float ez)
{
    return cx - ex > r->hi[0] || cx + ex < r->lo[0]
        || cy - ey > r->hi[1] || cy + ey < r->lo[1]
        || cz - ez > r->hi[2] || cz + ez < r->lo[2];
}

/* Model i's wall on the ray within *len, if it has one: *len shortened to it, 1. span is the ray's box at its first length. */
static int wall_of(const Scene *scene, int i, const float *o, const float *d, float *len, const RaySpan *span)
{
    const Instance *in;
    Bound b;
    float c[3];
    float e[3];
    float at;

    in = &scene->models[i];
    if (!in->mesh || in->mesh->ntris < 1) {
        return 0;
    }
    if (scene->bounds) {
        b = scene->bounds[i];
    } else if (!instance_world_box(in, &b)) {
        return 0;
    }
    if (off_ray(span, b.cx, b.cy, b.cz, b.ex, b.ey, b.ez)) {
        return 0;
    }
    c[0] = b.cx;
    c[1] = b.cy;
    c[2] = b.cz;
    e[0] = b.ex;
    e[1] = b.ey;
    e[2] = b.ez;
    if (!box_enter(o, d, c, e, *len, &at) || !instance_ray(in, o, d, *len, &at)) {
        return 0;
    }
    *len = at;
    return 1;
}

/*
 * The nearest solid model the ray meets within len: its index and the
 * distance in *t, or -1 and len. Where the scene has spans (a place's
 * blocks, a stream's chunks) the ray is put to each span's box first
 * and only the models of the spans it enters are asked: a streamed town
 * has 23,000 model slots, and a climber asks this every frame.
 */
static int first_wall(const Scene *scene, const float *o, const float *d, float len, float *t)
{
    RaySpan span;
    int solid;
    int best;
    int i;
    int s;

    best = -1;
    ray_span(&span, o, d, len);
    solid = scene_solid_models(scene);
    if (scene->nspans < 1 || !scene->spans) {
        for (i = 0; i < solid; i++) {
            /* Shorter from each hit on: only a nearer wall can win. */
            if (wall_of(scene, i, o, d, &len, &span)) {
                best = i;
            }
        }
        *t = len;
        return best;
    }
    for (s = 0; s < scene->nspans; s++) {
        const Span *sp;
        float c[3];
        float e[3];
        float at;

        sp = &scene->spans[s];
        if (sp->count < 1) {
            continue;
        }
        c[0] = sp->cx;
        c[1] = sp->cy;
        c[2] = sp->cz;
        e[0] = sp->ex;
        e[1] = sp->ey;
        e[2] = sp->ez;
        if (off_ray(&span, sp->cx, sp->cy, sp->cz, sp->ex, sp->ey, sp->ez) || !box_enter(o, d, c, e, len, &at)) {
            continue;
        }
        for (i = sp->first; i < sp->first + sp->count && i < solid; i++) {
            if (wall_of(scene, i, o, d, &len, &span)) {
                best = i;
            }
        }
    }
    *t = len;
    return best;
}

int interact_wall(const Scene *scene, float x, float y, float z,
                  float dx, float dy, float dz, float len, float *wall)
{
    float o[3];
    float d[3];

    *wall = len;
    if (!scene || len <= 0.0f) {
        return -1;
    }
    o[0] = x;
    o[1] = y;
    o[2] = z;
    d[0] = dx;
    d[1] = dy;
    d[2] = dz;
    return first_wall(scene, o, d, len, wall);
}

int interact_cast(const Scene *scene, float x, float y, float z,
                  float dx, float dy, float dz, float len, UseHit *hit)
{
    float o[3];
    float d[3];
    float wall;
    float best_t;
    int best;
    int i;
    SceneWalk walk;

    hit->usable = -1;
    hit->entity = 0;
    hit->dist = 0.0f;
    hit->model = -1;
    hit->wall = len;
    if (!scene || len <= 0.0f) {
        return 0;
    }
    o[0] = x;
    o[1] = y;
    o[2] = z;
    d[0] = dx;
    d[1] = dy;
    d[2] = dz;
    hit->model = first_wall(scene, o, d, len, &wall);
    hit->wall = wall;
    best = -1;
    best_t = 0.0f;
    /* A stream's usables by its done slots (scene_usable_first): a dungeon's holds 15,488. */
    for (i = scene_usable_first(scene, &walk); i >= 0; i = scene_usable_next(scene, &walk, i)) {
        const Usable *u;
        float reach;
        float t;

        u = &scene->usables[i];
        /*
         * Reach 0 is not used by hand (Usable.touch): a walk-into trigger,
         * an action record only a chain starts, a pile emptied, an empty
         * stream slot. Without this an eye inside its box met it at t 0,
         * within a length of 0, and it beat every real usable: the exits of
         * Wayrest's palace could not be taken from beside them.
         */
        if (u->reach <= 0.0f) {
            continue;
        }
        reach = u->reach < wall + WALL_SLACK ? u->reach : wall + WALL_SLACK;
        if (!usable_enter(scene, u, o, d, reach, &t)) {
            continue;
        }
        if (best < 0 || t < best_t) {
            best = i;
            best_t = t;
        }
    }
    /* The usable entities (docs/entities.md, Use): a nearer one takes the ray from the usable. */
    {
        EntList lists[ENT_LISTS];
        df_u32 best_ent;
        int nl;
        int li;

        best_ent = 0;
        nl = ent_lists(scene, lists, ENT_LISTS);
        for (li = 0; li < nl; li++) {
            for (i = 0; i < lists[li].n; i++) {
                const Entity *e;
                float c[3];
                float ext[3];
                float reach;
                float h;
                float t;

                e = &lists[li].first[i];
                if (!(e->flags & ENT_USABLE) || (e->flags & ENT_HIDDEN) || !e->live || e->use.reach == 0) {
                    continue;
                }
                h = entity_height(e);
                ext[0] = e->radius > 0.0f ? e->radius : (float)entity_pose(e)->w[0] * 0.5f;
                ext[1] = h * 0.5f;
                ext[2] = ext[0];
                if (ext[0] <= 0.0f || h <= 0.0f) {
                    continue;
                }
                c[0] = e->x;
                c[1] = e->y + ext[1];
                c[2] = e->z;
                reach = (float)e->use.reach < wall + WALL_SLACK ? (float)e->use.reach : wall + WALL_SLACK;
                if (!box_enter(o, d, c, ext, reach, &t)) {
                    continue;
                }
                if ((best < 0 && !best_ent) || t < best_t) {
                    df_u32 id;

                    /* Named only in the registry's place: an entity with no id cannot be handed to the game. */
                    id = ent_id(e);
                    if (!id) {
                        continue;
                    }
                    best_ent = id;
                    best = -1;
                    best_t = t;
                }
            }
        }
        if (best_ent) {
            hit->entity = best_ent;
            hit->dist = best_t;
            return 1;
        }
    }
    if (best < 0) {
        return 0;
    }
    hit->usable = best;
    hit->dist = best_t;
    return 1;
}

/* The longest reach of a usable entity of scene, 0 for none: how far an aim must look. */
static float entity_reach(const Scene *scene)
{
    EntList lists[ENT_LISTS];
    float len;
    int nl;
    int li;
    int i;

    len = 0.0f;
    nl = ent_lists(scene, lists, ENT_LISTS);
    for (li = 0; li < nl; li++) {
        for (i = 0; i < lists[li].n; i++) {
            const Entity *e;

            e = &lists[li].first[i];
            if ((e->flags & ENT_USABLE) && e->live && (float)e->use.reach > len) {
                len = (float)e->use.reach;
            }
        }
    }
    return len;
}

int interact_aim_from(const Scene *scene, float x, float y, float z,
                      float dx, float dy, float dz, UseHit *hit)
{
    float len;
    int i;
    SceneWalk walk;

    hit->usable = -1;
    hit->entity = 0;
    hit->dist = 0.0f;
    hit->model = -1;
    hit->wall = 0.0f;
    if (!scene) {
        return 0;
    }
    len = entity_reach(scene);
    for (i = scene_usable_first(scene, &walk); i >= 0; i = scene_usable_next(scene, &walk, i)) {
        if (scene->usables[i].reach > len) {
            len = scene->usables[i].reach;
        }
    }
    if (len <= 0.0f) {
        return 0;
    }
    return interact_cast(scene, x, y, z, dx, dy, dz, len, hit);
}

int interact_aim(const Scene *scene, const Camera *cam, UseHit *hit)
{
    Basis basis;

    if (!cam) {
        hit->usable = -1;
        hit->entity = 0;
        hit->dist = 0.0f;
        hit->model = -1;
        hit->wall = 0.0f;
        return 0;
    }
    camera_basis(cam, &basis);
    /* Forward with the pitch: the middle of the glass. */
    return interact_aim_from(scene, cam->x, cam->y, cam->z,
                             basis.fx * basis.cp, basis.sp, basis.fz * basis.cp, hit);
}

/* Each axis in turn, as the place loaders turn a model (rdb.c). */
static void rot_x(float a, float *y, float *z)
{
    float c, s, y1;

    c = df_cos(a);
    s = df_sin(a);
    y1 = *y * c - *z * s;
    *z = *y * s + *z * c;
    *y = y1;
}

static void rot_y(float a, float *x, float *z)
{
    float c, s, x1;

    c = df_cos(a);
    s = df_sin(a);
    x1 = *x * c + *z * s;
    *z = -*x * s + *z * c;
    *x = x1;
}

static void rot_z(float a, float *x, float *y)
{
    float c, s, x1;

    c = df_cos(a);
    s = df_sin(a);
    x1 = *x * c - *y * s;
    *y = *x * s + *y * c;
    *x = x1;
}

/*
 * The pose at t: the start turned about the model's own axes, Z, then X,
 * then Y, as Unity's Transform.Rotate in Self space, which Daggerfall
 * Unity's actions use, then moved along the world.
 */
static void pose_at(const Mover *m, float t, Instance *out)
{
    float r[9];
    int j;

    for (j = 0; j < 3; j++) {
        float v[3];

        v[0] = j == 0 ? 1.0f : 0.0f;
        v[1] = j == 1 ? 1.0f : 0.0f;
        v[2] = j == 2 ? 1.0f : 0.0f;
        if (m->rz != 0.0f) {
            rot_z(m->rz * t, &v[0], &v[1]);
        }
        if (m->rx != 0.0f) {
            rot_x(m->rx * t, &v[1], &v[2]);
        }
        if (m->ry != 0.0f) {
            rot_y(m->ry * t, &v[0], &v[2]);
        }
        r[j] = v[0];
        r[3 + j] = v[1];
        r[6 + j] = v[2];
    }
    for (j = 0; j < 3; j++) {
        out->m[j * 3 + 0] = m->m0[j * 3] * r[0] + m->m0[j * 3 + 1] * r[3] + m->m0[j * 3 + 2] * r[6];
        out->m[j * 3 + 1] = m->m0[j * 3] * r[1] + m->m0[j * 3 + 1] * r[4] + m->m0[j * 3 + 2] * r[7];
        out->m[j * 3 + 2] = m->m0[j * 3] * r[2] + m->m0[j * 3 + 1] * r[5] + m->m0[j * 3 + 2] * r[8];
    }
    out->x = m->x0 + m->tx * t;
    out->y = m->y0 + m->ty * t;
    out->z = m->z0 + m->tz * t;
}

/* Moves with every change of a mover's state: mover_serial. */
static df_u32 g_mover_serial;

df_u32 mover_serial(void)
{
    return g_mover_serial;
}

void mover_init(Mover *movers, int n)
{
    int i;
    int k;

    g_mover_serial++;
    for (i = 0; i < n; i++) {
        Mover *m;

        m = &movers[i];
        m->state = MOVER_START;
        m->t = 0.0f;
        m->lock0 = m->lock;
        if (!m->inst) {
            continue;
        }
        m->x0 = m->inst->x;
        m->y0 = m->inst->y;
        m->z0 = m->inst->z;
        for (k = 0; k < 9; k++) {
            m->m0[k] = m->inst->m[k];
        }
    }
}

void mover_set_end(Mover *m, int at_end)
{
    g_mover_serial++;
    m->state = at_end ? MOVER_END : MOVER_START;
    m->t = at_end ? 1.0f : 0.0f;
    if (m->inst) {
        pose_at(m, m->t, m->inst);
    }
}

void mover_restore_motion(Mover *m, float progress, int direction)
{
    if (!m || m->teleport) { return; }
    if (!(progress >= 0)) { progress = 0; }
    if (progress > 1) { progress = 1; }
    m->t = progress;
    g_mover_serial++;
    m->state = direction > 0 ? MOVER_FORWARD : direction < 0 ? MOVER_BACK : progress > 0 ? MOVER_END : MOVER_START;
    if (m->inst) { pose_at(m,m->t,m->inst); }
}

float mover_progress(const Mover *m) { return m ? m->t : 0; }

int mover_at_end(const Mover *m)
{
    /* One in motion counts at the end it is heading for. */
    return m->state == MOVER_END || m->state == MOVER_FORWARD;
}

int mover_sweep(const Mover *m, Bound *out)
{
    float minx, miny, minz, maxx, maxy, maxz;
    int k;

    if (!m || !m->inst || !out) {
        return 0;
    }
    minx = miny = minz = 0.0f;
    maxx = maxy = maxz = 0.0f;
    /* Eight steps of the way: a quarter turn's box is near enough round. */
    for (k = 0; k <= 8; k++) {
        Instance in;
        Bound b;

        in.mesh = m->inst->mesh;
        pose_at(m, (float)k * 0.125f, &in);
        if (!instance_world_box(&in, &b)) {
            return 0;
        }
        if (k == 0 || b.cx - b.ex < minx) {
            minx = b.cx - b.ex;
        }
        if (k == 0 || b.cy - b.ey < miny) {
            miny = b.cy - b.ey;
        }
        if (k == 0 || b.cz - b.ez < minz) {
            minz = b.cz - b.ez;
        }
        if (k == 0 || b.cx + b.ex > maxx) {
            maxx = b.cx + b.ex;
        }
        if (k == 0 || b.cy + b.ey > maxy) {
            maxy = b.cy + b.ey;
        }
        if (k == 0 || b.cz + b.ez > maxz) {
            maxz = b.cz + b.ez;
        }
    }
    out->cx = (minx + maxx) * 0.5f;
    out->cy = (miny + maxy) * 0.5f;
    out->cz = (minz + maxz) * 0.5f;
    out->ex = (maxx - minx) * 0.5f;
    out->ey = (maxy - miny) * 0.5f;
    out->ez = (maxz - minz) * 0.5f;
    return 1;
}

int mover_busy(const Scene *scene, int i)
{
    int steps;

    for (steps = 0; scene && i >= 0 && i < scene->nmovers && steps < CHAIN_MAX; steps++) {
        const Mover *m;

        m = &scene->movers[i];
        if (m->state == MOVER_FORWARD || m->state == MOVER_BACK) {
            return 1;
        }
        i = m->next;
    }
    return 0;
}

static void sound_from(const Mover *m, const SoundClip *clip)
{
    float x, y, z;

    if (!clip || !m->inst || !m->inst->mesh) {
        return;
    }
    instance_point(m->inst, m->inst->mesh->cx, m->inst->mesh->cy, m->inst->mesh->cz, &x, &y, &z);
    sound_play_at(clip, x, y, z, MOVER_INNER, MOVER_REACH, 1.0f, 0);
}

/*
 * A teleport a chain reached (mover_start), for the frame to take
 * (interact_teleport); g_tele_arrive until the next interact_frame,
 * which takes what the body lands in as already entered: a teleporter
 * at the far end does not send it straight back.
 */
static int g_tele;
static int g_tele_arrive;
static float g_tele_x, g_tele_y, g_tele_z, g_tele_yaw;

int interact_teleport(float *x, float *y, float *z, float *yaw)
{
    if (!g_tele) {
        return 0;
    }
    g_tele = 0;
    *x = g_tele_x;
    *y = g_tele_y;
    *z = g_tele_z;
    *yaw = g_tele_yaw;
    return 1;
}

int mover_start(const Scene *scene, int i)
{
    int steps;
    int moved;

    if (!scene || i < 0 || i >= scene->nmovers || mover_busy(scene, i)) {
        return 0;
    }
    moved = 0;
    for (steps = 0; i >= 0 && i < scene->nmovers && steps < CHAIN_MAX; steps++) {
        Mover *m;

        m = &scene->movers[i];
        if (m->teleport) {
            /* No pose to toggle: every time it is reached, the player goes. */
            g_tele = 1;
            g_tele_arrive = 1;
            g_tele_x = m->to_x;
            g_tele_y = m->to_y;
            g_tele_z = m->to_z;
            g_tele_yaw = m->to_yaw;
            sound_from(m, m->go_sound);
            moved = 1;
        } else if (m->state == MOVER_START) {
            m->state = MOVER_FORWARD;
            g_mover_serial++;
            sound_from(m, m->go_sound);
            moved = 1;
        } else if (m->state == MOVER_END && !m->once) {
            m->state = MOVER_BACK;
            g_mover_serial++;
            sound_from(m, m->back_sound);
            moved = 1;
        }
        i = m->next;
    }
    return moved;
}

/* The most any mover rose in the last mover_step: see mover_rise. */
static float g_rise;

float mover_rise(void)
{
    return g_rise;
}

void mover_step(const Scene *scene, float secs)
{
    int s;
    int i;
    int end;

    g_rise = 0.0f;
    if (!scene || !scene->movers) {
        return;
    }
    /*
     * A stream's movers by its done slots' ranges (Span.mfirst, mcount),
     * not its whole array: a dungeon's holds 30,976, a few of them doors.
     * An empty slot's are at rest (stream.c), so the same ones step.
     */
    s = 0;
    i = 0;
    end = scene->nmovers;
    if (scene->sprite_spans && scene->spans) {
        end = 0;
    }
    for (;;) {
        Mover *m;
        float step;
        float was;
        float rose;

        if (i >= end) {
            if (!scene->sprite_spans || !scene->spans) {
                break;
            }
            while (s < scene->nspans && scene->spans[s].mcount < 1) {
                s++;
            }
            if (s >= scene->nspans) {
                break;
            }
            i = scene->spans[s].mfirst;
            end = i + scene->spans[s].mcount;
            s++;
            continue;
        }
        m = &scene->movers[i++];
        if (m->state != MOVER_FORWARD && m->state != MOVER_BACK) {
            continue;
        }
        was = m->t;
        step = m->secs > 0.0f ? secs / m->secs : 1.0f;
        if (m->state == MOVER_FORWARD) {
            m->t += step;
            if (m->t >= 1.0f) {
                m->t = 1.0f;
                m->state = MOVER_END;
                g_mover_serial++;
            }
        } else {
            m->t -= step;
            if (m->t <= 0.0f) {
                m->t = 0.0f;
                m->state = MOVER_START;
                g_mover_serial++;
            }
        }
        if (m->inst) {
            pose_at(m, m->t, m->inst);
        }
        rose = m->ty * (m->t - was);
        if (rose > g_rise) {
            g_rise = rose;
        }
    }
}

static int g_using_touch;
int interact_using_touch(void) { return g_using_touch; }

static EntityUseHandler g_ent_handler;

void interact_set_entity_handler(EntityUseHandler fn)
{
    g_ent_handler = fn;
}

int interact_use_entity(const Scene *scene, df_u32 id)
{
    const Entity *e;

    e = ent_get(id);
    if (!scene || !e) {
        return 0;
    }
    if (g_ent_handler && g_ent_handler(scene, id)) {
        return 1;
    }
    log_print(LOG_INFO, "use: %s (entity %u), nothing here takes it", e->use.label ? e->use.label : "entity",
              (unsigned int)id);
    return 0;
}

int interact_use(const Scene *scene, int i)
{
    const Usable *u;

    if (!scene || i < 0 || i >= scene->nusables) {
        return 0;
    }
    u = &scene->usables[i];
    if (u->kind == USE_MOVER) {
        const Mover *m;

        if (u->mover < 0 || u->mover >= scene->nmovers) {
            return 0;
        }
        m = &scene->movers[u->mover];
        /* Open or opening, a lock does not hold it: it shuts. */
        if (g_locks && m->lock > 0 && m->state == MOVER_START) {
            interact_say(m->door ? "This door is locked." : "It will not move.");
            log_print(LOG_INFO, "use: %s %d, locked (%d)", u->label ? u->label : "mover", i, m->lock);
            return 0;
        }
        if (mover_busy(scene, u->mover)) {
            log_print(LOG_INFO, "use: %s %d, still moving", u->label ? u->label : "mover", i);
            return 0;
        }
        log_print(LOG_INFO, "use: %s %d, %s", u->label ? u->label : "mover", i,
                  m->state == MOVER_START ? "to its end" : "back");
        return mover_start(scene, u->mover);
    }
    if (g_handler && g_handler(scene, u, i)) {
        return 1;
    }
    log_print(LOG_INFO, "use: %s %d, nothing here takes it", u->label ? u->label : "usable", i);
    return 0;
}

/*
 * The touch usable the body was in last frame (-1 none), and the scene it
 * was of: one is used on the frame the body comes into it, not each
 * frame it stays.
 */
static int g_touching = -1;
static const Scene *g_touch_scene;

/* The game's body for walk-into triggers (interact_set_body, below). */
static const Body *g_toucher;

/*
 * The usables with touch, by index in order: a town's stream holds
 * 15488 usables (1.2 MB) and none with touch, and walking them all each
 * frame was a cache miss an entry on the 233. Made again at the first
 * frame after the place's usables changed: another scene, array, count
 * or heap, or interact_usables_changed (the stream, as a slot fills or
 * empties). More than TOUCH_LIST walks every usable, as before.
 */
#define TOUCH_LIST 256
static int g_touch_list[TOUCH_LIST];
static int g_touch_n;
static int g_touch_all;
static int g_touch_dirty = 1;
static const Scene *g_touch_list_scene;
static const Usable *g_touch_list_array;
static int g_touch_list_count;
static df_u32 g_touch_list_epoch;

void interact_usables_changed(void)
{
    g_touch_dirty = 1;
}

static void touch_list(const Scene *scene)
{
    int i;
    SceneWalk walk;

    if (!g_touch_dirty && scene == g_touch_list_scene && scene->usables == g_touch_list_array
        && scene->nusables == g_touch_list_count && g_touch_list_epoch == mem_epoch()) {
        return;
    }
    g_touch_dirty = 0;
    g_touch_list_scene = scene;
    g_touch_list_array = scene->usables;
    g_touch_list_count = scene->nusables;
    g_touch_list_epoch = mem_epoch();
    g_touch_n = 0;
    g_touch_all = 0;
    for (i = scene_usable_first(scene, &walk); i >= 0; i = scene_usable_next(scene, &walk, i)) {
        if (!scene->usables[i].touch) {
            continue;
        }
        if (g_touch_n == TOUCH_LIST) {
            g_touch_all = 1;
            return;
        }
        g_touch_list[g_touch_n++] = i;
    }
}

/* The first usable with touch whose model's box the body (the walker's, under the eye) is in; -1 none. */
static int touched(const Scene *scene, const Camera *cam)
{
    float lo;
    float hi;
    float x;
    float z;
    float r;
    int n;
    int k;
    int i;

    /* The game's body, if it named one; else the walker's, under the camera's eye. */
    if (g_toucher) {
        x = g_toucher->feet[0];
        z = g_toucher->feet[2];
        lo = g_toucher->feet[1];
        hi = lo + g_toucher->height;
        r = g_toucher->radius;
    } else {
        x = cam->x;
        z = cam->z;
        lo = cam->y - WALK_EYE;
        hi = lo + WALK_HEIGHT;
        r = WALK_RADIUS;
    }
    touch_list(scene);
    n = g_touch_all ? scene->nusables : g_touch_n;
    for (k = 0; k < n; k++) {
        const Usable *u;
        const Bound *b;

        i = g_touch_all ? k : g_touch_list[k];
        u = &scene->usables[i];
        if (!u->touch || u->model < 0 || u->model >= scene->nmodels || !scene->bounds) {
            continue;
        }
        b = &scene->bounds[u->model];
        if (b->ex < 0.0f || hi < b->cy - b->ey || lo > b->cy + b->ey
            || df_absf(x - b->cx) > b->ex + r
            || df_absf(z - b->cz) > b->ez + r) {
            continue;
        }
        return i;
    }
    return -1;
}

/*
 * A use the game asked for (interact_request_use), for the next frame's
 * use edge; from its own origin and way (interact_request_use_from) when
 * g_use_from, else from the camera.
 */
static int g_use_request;
static int g_use_from;
static float g_use_o[3];
static float g_use_d[3];

void interact_request_use(void)
{
    g_use_request = 1;
    g_use_from = 0;
}

void interact_request_use_from(float x, float y, float z, float dx, float dy, float dz)
{
    g_use_request = 1;
    g_use_from = 1;
    g_use_o[0] = x;
    g_use_o[1] = y;
    g_use_o[2] = z;
    g_use_d[0] = dx;
    g_use_d[1] = dy;
    g_use_d[2] = dz;
}

void interact_set_body(const Body *b)
{
    g_toucher = b;
}

int interact_take_use(void)
{
    int r;

    r = g_use_request;
    g_use_request = 0;
    return r;
}

int interact_touching(void)
{
    return g_touching;
}

void interact_frame(const Scene *scene, const Camera *cam, float secs, int used)
{
    UseHit hit;

    if (g_say_left > 0.0f) {
        g_say_left -= secs;
    }
    g_scene = scene;
    g_scene_epoch = mem_epoch();
    if (!scene) {
        g_aimed = -1;
        return;
    }
    if (used || g_view > 0) {
        /* A use the game asked for from its own origin (third person: the body's eye, its facing). */
        if (used && g_use_from) {
            interact_aim_from(scene, g_use_o[0], g_use_o[1], g_use_o[2], g_use_d[0], g_use_d[1], g_use_d[2], &hit);
        } else {
            interact_aim(scene, cam, &hit);
        }
        g_use_from = 0;
        g_aimed = hit.usable;
        if (used && hit.usable >= 0) {
            interact_use(scene, hit.usable);
        } else if (used && hit.entity) {
            interact_use_entity(scene, hit.entity);
        } else if (used) {
            /* Say what the click met, so a use that does nothing can be told from one not taken. */
            if (hit.model >= 0) {
                log_print(LOG_INFO, "use: nothing in reach, a wall %d away", df_iround(hit.wall));
            } else {
                log_text(LOG_INFO, "use: nothing in reach");
            }
        }
    }
    /* Walked into: a collision trigger (Usable.touch), once as the body comes in. */
    {
        int t;

        if (scene != g_touch_scene) {
            g_touching = -1;
            g_touch_scene = scene;
        }
        t = touched(scene, cam);
        if (g_tele) {
            /* A teleport waits for the frame to take it: nothing more goes off where the body still is. */
        } else if (g_tele_arrive) {
            /* Landed: what the body stands in counts as come into already. */
            g_tele_arrive = 0;
        } else if (t >= 0 && t != g_touching) {
            g_using_touch = 1;
            interact_use(scene, t);
            g_using_touch = 0;
        }
        g_touching = t;
    }
    mover_step(scene, secs);
}
