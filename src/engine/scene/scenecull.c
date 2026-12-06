/*
 * A frame's cull (docs/culling.md): the switches, the far limits and the
 * fog, the view's planes, the box tests, a flat's facing, and the lists
 * of visible models, sprites and extras the draw walks. What the
 * occluders hide is sceneocc.c's answer.
 */

#include "engine/scene/scene_internal.h"

/* 0 lists every stored entity, the same path as a null camera. */
static int g_cull = 1;

static int g_flora = 1;
static int g_flora_density = SCENE_FLORA_DENSITY;
static int g_flora_sight;
/* Flats tilt with a pitched view (scene.h, FLAT_LEAN_MAX): off, they stand upright. */
static int g_flat_lean;

void scene_set_flat_lean(int on)
{
    g_flat_lean = on ? 1 : 0;
}

int scene_flat_lean(void)
{
    return g_flat_lean;
}

void scene_set_flora(int on)
{
    g_flora = on ? 1 : 0;
}

int scene_flora(void)
{
    return g_flora;
}

void scene_set_flora_density(int percent)
{
    g_flora_density = percent < 0 ? 0 : (percent > 100 ? 100 : percent);
}

int scene_flora_density(void)
{
    return g_flora_density;
}

void scene_set_flora_sight(int units)
{
    g_flora_sight = units < 0 ? 0 : units;
}

int scene_flora_sight(void)
{
    return g_flora_sight;
}

void scene_set_cull(int on)
{
    g_cull = on ? 1 : 0;
}

int scene_cull(void)
{
    return g_cull;
}

static int fill_order(int count, int *out, int cap)
{
    int i;
    int n;

    if (!out || cap < 1 || count < 1) {
        return 0;
    }
    n = count;
    if (n > cap) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        out[i] = i;
    }
    return n;
}

/*
 * clip_far is the card clip. Fog, when on, is solid closer than that
 * and the clear is the same colour, so a box past the solid distance
 * cannot be seen. The fraction matches gfx_set_far. Glide will not
 * put solid fog closer than the fog start, and neither does this.
 */
static float g_clip = DF_FAR;
static int g_fog = 1;

void scene_set_limits(float clip_far, int fog)
{
    if (clip_far < DF_NEAR * 2.0f) {
        clip_far = DF_NEAR * 2.0f;
    }
    if (clip_far > DF_FAR_MAX) {
        clip_far = DF_FAR_MAX;
    }
    g_clip = clip_far;
    g_fog = fog ? 1 : 0;
}

/* Where draw.c put the fog this frame; 0 is the far clip's own (df_fog_far). */
static float g_fog_far;

void scene_set_fog_far(float fog_far)
{
    g_fog_far = fog_far > 0.0f ? fog_far : 0.0f;
}

static float visible_far(void)
{
    float far;
    float fog_far;

    far = g_clip;
    if (!g_fog) {
        return far;
    }
    /* The table's first solid entry, the same distance draw.c clips at. */
    fog_far = df_fog_solid(g_fog_far > 0.0f ? g_fog_far : df_fog_far(g_clip));
    if (fog_far < far) {
        far = fog_far;
    }
    return far;
}

static void plane_through(Plane *p, float nx, float ny, float nz,
                          float px, float py, float pz)
{
    float len;
    float inv;

    len = nx * nx + ny * ny + nz * nz;
    __asm__ __volatile__("fsqrt" : "=t"(len) : "0"(len));
    if (len < 1.0e-8f) {
        p->nx = 0.0f;
        p->ny = 1.0f;
        p->nz = 0.0f;
        p->d = -py;
    } else {
        inv = 1.0f / len;
        p->nx = nx * inv;
        p->ny = ny * inv;
        p->nz = nz * inv;
        p->d = -(p->nx * px + p->ny * py + p->nz * pz);
    }
    p->ax = df_absf(p->nx);
    p->ay = df_absf(p->ny);
    p->az = df_absf(p->nz);
}

/* The view's roll, radians (scene_set_roll): the cull's and the occlusion cells' view turn with it. */
float sc_roll;

void scene_set_roll(float radians)
{
    sc_roll = radians;
}

/* The camera's basis with the view's roll (sc_roll), for the frustum and the cells. */
void sc_basis(const Camera *cam, Basis *basis)
{
    camera_basis(cam, basis);
    camera_roll(basis, sc_roll);
}

/*
 * Screen edges, not the Glide guard. The guard is wide so a triangle
 * that crosses the picture stays inside +/-2048. A box that misses the
 * picture has no pixels. Slopes match camera_project: half the view
 * divided by the focal length.
 */
static void frustum_planes(const Camera *cam, float far, Plane *p)
{
    Basis basis;
    float rows[9];
    float fx, fy, fz;
    float rx, ry, rz;
    float ux, uy, uz;
    float sx, sy;

    sc_basis(cam, &basis);
    /* The view's rows, rolled: the side planes are the turned screen's own edges, exactly. */
    camera_rows(&basis, rows);
    rx = rows[0];
    ry = rows[1];
    rz = rows[2];
    ux = rows[3];
    uy = rows[4];
    uz = rows[5];
    fx = rows[6];
    fy = rows[7];
    fz = rows[8];
    sx = df_view_cx() / camera_focal();
    sy = df_view_cy() / camera_focal();

    /* Far first: a city is mostly past this plane. */
    plane_through(&p[0], -fx, -fy, -fz,
                  cam->x + fx * far, cam->y + fy * far, cam->z + fz * far);
    plane_through(&p[1], fx, fy, fz,
                  cam->x + fx * DF_NEAR, cam->y + fy * DF_NEAR, cam->z + fz * DF_NEAR);
    plane_through(&p[2], rx + fx * sx, ry + fy * sx, rz + fz * sx,
                  cam->x, cam->y, cam->z);
    plane_through(&p[3], -rx + fx * sx, -ry + fy * sx, -rz + fz * sx,
                  cam->x, cam->y, cam->z);
    plane_through(&p[4], ux + fx * sy, uy + fy * sy, uz + fz * sy,
                  cam->x, cam->y, cam->z);
    plane_through(&p[5], -ux + fx * sy, -uy + fy * sy, -uz + fz * sy,
                  cam->x, cam->y, cam->z);
}

/* True when every corner is outside this plane. */
static int box_out(const Plane *p, float cx, float cy, float cz,
                   float ex, float ey, float ez)
{
    float dist;
    float rad;

    dist = p->nx * cx + p->ny * cy + p->nz * cz + p->d;
    rad = ex * p->ax + ey * p->ay + ez * p->az;
    /* Below 0 by the sign of the sum plus 0 (a -0 becomes +0): the compare's answer, without its fcom and fnstsw. */
    return (int)df_negative(dist + rad + 0.0f);
}

static int box_visible(const Plane *planes, float cx, float cy, float cz,
                       float ex, float ey, float ez)
{
    int i;

    for (i = 0; i < 6; i++) {
        if (box_out(&planes[i], cx, cy, cz, ex, ey, ez)) {
            return 0;
        }
    }
    return 1;
}

/*
 * A box against the planes named in ask (bit i: plane i). -1 when it is
 * wholly outside one of them; otherwise the planes of ask it crosses.
 *
 * A block's box is asked about all six. A plane it comes back wholly
 * inside of cannot cut any model in the block, whose boxes lie in the
 * block's, so the models are asked only about the planes the block
 * crosses: one or two for most blocks in view, none for a block in the
 * middle of the glass, whose models are then taken untested.
 */
#define PLANES_ALL SCENE_PLANES_ALL

static int box_crosses(const Plane *planes, int ask, float cx, float cy, float cz,
                       float ex, float ey, float ez)
{
    int cross;
    int i;

    cross = 0;
    for (i = 0; i < 6; i++) {
        const Plane *p;
        float dist;
        float rad;

        if (!(ask & (1 << i))) {
            continue;
        }
        p = &planes[i];
        dist = p->nx * cx + p->ny * cy + p->nz * cz + p->d;
        rad = ex * p->ax + ey * p->ay + ez * p->az;
        /* As box_out: signs of the sums plus 0, each exactly < 0, no fcom and fnstsw. */
        if (df_negative(dist + rad + 0.0f)) {
            return -1;
        }
        cross |= (int)df_negative(dist - rad + 0.0f) << i;
    }
    return cross;
}

/*
 * A flat faces yaw and stays upright, so it fits in a box of half the
 * width on X and Z and half the height on Y.
 */
void flat_facing(float pitch, float fx, float fz, float *ux, float *uy, float *uz)
{
    float lean;
    float s;
    float c;

    /* Upright: the card is a wall facing the camera's yaw, its bottom on the floor it stands on. */
    if (!g_flat_lean) {
        *ux = 0.0f;
        *uy = 1.0f;
        *uz = 0.0f;
        return;
    }
    /*
     * Positive pitch looks up. The picture's up axis is the camera's own: looking down the top goes away from
     * the camera (forward) and looking up it comes toward it, so the picture stays square to the view up to the
     * cap and its corners keep one depth. (The top used to go the other way, doubling the skew: a steep look
     * put its top close to the lens and turned the picture over.)
     */
    lean = -pitch;
    if (lean > FLAT_LEAN_MAX) {
        lean = FLAT_LEAN_MAX;
    }
    if (lean < -FLAT_LEAN_MAX) {
        lean = -FLAT_LEAN_MAX;
    }
    s = df_sin(lean);
    c = df_cos(lean);
    *ux = fx * s;
    *uy = c;
    *uz = fz * s;
}

static int flat_box(const Flat *fl, float *cx, float *cy, float *cz,
                    float *ex, float *ey, float *ez)
{
    float lean;

    if (!fl || fl->w < 1.0f || fl->h < 1.0f) {
        return 0;
    }
    *cx = fl->x;
    *cy = fl->y;
    *cz = fl->z;
    *ex = fl->w * 0.5f;
    /* The lean, when on, swings the top out past a narrow picture. The box has to hold that. */
    lean = g_flat_lean ? fl->h * 0.5f * FLAT_LEAN_SIN : 0.0f;
    if (lean > *ex) {
        *ex = lean;
    }
    *ey = fl->h * 0.5f;
    *ez = *ex;
    return 1;
}

/* flat_box for the occluders; the sprites here call the static one. */
int sc_flat_box(const Flat *fl, float *cx, float *cy, float *cz,
                float *ex, float *ey, float *ez)
{
    return flat_box(fl, cx, cy, cz, ex, ey, ez);
}

/* Models first..first + count in view, asked only about the planes in ask (box_crosses). */
static int take_visible(const Scene *scene, const Plane *planes, int ask,
                        int first, int count, int *out, int cap, int n)
{
    int i;
    int end;

    end = first + count;
    if (first < 0) {
        first = 0;
    }
    if (end > scene->nmodels) {
        end = scene->nmodels;
    }
    if (scene->bounds) {
        /*
         * The stored boxes read where they lie: sc_model_box's answer when
         * a scene has them (always 1, the box as stored), without a call
         * into scene.c and six stores a model in view.
         */
        for (i = first; i < end; i++) {
            const Bound *b;

            b = &scene->bounds[i];
            if (ask && box_crosses(planes, ask, b->cx, b->cy, b->cz, b->ex, b->ey, b->ez) < 0) {
                continue;
            }
            if (n >= cap) {
                return n;
            }
            out[n++] = i;
        }
        return n;
    }
    for (i = first; i < end; i++) {
        float cx, cy, cz, ex, ey, ez;

        if (!sc_model_box(scene, i, &cx, &cy, &cz, &ex, &ey, &ez)) {
            continue;
        }
        if (ask && box_crosses(planes, ask, cx, cy, cz, ex, ey, ez) < 0) {
            continue;
        }
        if (n >= cap) {
            return n;
        }
        out[n++] = i;
    }
    return n;
}

int scene_visible_models(const Scene *scene, const Camera *cam, int *out, int cap)
{
    Plane planes[6];
    View view;
    float far;
    int n;
    int s;

    /* Last frame's cells judged before they go (occ_judge). */
    occ_judge();
    /* The sprite pass reads these cells, so a skipped frame leaves none. */
    occ_reset();
    sc_occ_hidden = 0;
    sc_last_ok = 0;
    if (!scene || !out || cap < 1 || scene->nmodels < 1) {
        return 0;
    }
    if (!cam || !g_cull) {
        return fill_order(scene->nmodels, out, cap);
    }
    far = visible_far();
    frustum_planes(cam, far, planes);
    /* The game's own views need fewer faces in the cells than LEVELFALL's long ones (OCC_FACES_NEAR). */
    sc_occ_budget = far > OCC_FAR_NEAR ? OCC_FACES : OCC_FACES_NEAR;
    /* Kept for scene_box_visible: the light pass asks after this call. */
    for (s = 0; s < 6; s++) {
        sc_last_planes[s] = planes[s];
    }
    sc_view_build(&sc_last_view, cam);
    sc_last_ok = 1;
    n = 0;
    if (scene->nspans > 0 && scene->spans) {
        for (s = 0; s < scene->nspans; s++) {
            const Span *sp;
            int ask;

            sp = &scene->spans[s];
            if (sp->count < 1) {
                continue;
            }

            ask = box_crosses(planes, PLANES_ALL, sp->cx, sp->cy, sp->cz, sp->ex, sp->ey, sp->ez);
            if (ask < 0) {
                continue;
            }
            n = take_visible(scene, planes, ask, sp->first, sp->count, out, cap, n);
            if (n >= cap) {
                break;
            }
        }
    } else {
        n = take_visible(scene, planes, PLANES_ALL, 0, scene->nmodels, out, cap, 0);
    }
    if (!sc_occ_on || n < 1 || !occ_due()) {
        return n;
    }
    sc_view_build(&view, cam);
    occ_build(scene, &view, out, n);
    if (sc_occ_x0 > sc_occ_x1) {
        return n;
    }
    return occ_filter(scene, &view, out, n, 0);
}

/*
 * Sprites never hide anything: a flat has see-through texels. They are
 * hidden by the cells the model pass of the same frame wrote, so call
 * scene_visible_models first, as draw_frame does.
 */
/*
 * Flora (a flat with a sight): drawn when flora is on, it is within its
 * sight (or the console's) across the ground, and its rank is under the
 * density's share there: the whole share within SCENE_FLORA_NEAR, then
 * less with the ground's area out to SCENE_FLORA_FAR_KEEP of it at the
 * sight's edge. Squared distances: no root a plant.
 */
static int sprite_in_sight(const Flat *fl, const Camera *cam)
{
    float dx;
    float dz;
    float r;
    float d2;
    float share;

    if (!fl->sight) {
        return 1;
    }
    if (!g_flora || (int)fl->thin * 100 >= g_flora_density * 256) {
        return 0;
    }
    dx = fl->x - cam->x;
    dz = fl->z - cam->z;
    r = g_flora_sight ? (float)g_flora_sight : (float)fl->sight * (float)FLAT_SIGHT_UNIT;
    d2 = dx * dx + dz * dz;
    if (d2 > r * r) {
        return 0;
    }
    if (d2 <= SCENE_FLORA_NEAR * SCENE_FLORA_NEAR || r <= SCENE_FLORA_NEAR) {
        return 1;
    }
    share = (float)g_flora_density * (256.0f / 100.0f)
        * (1.0f - (1.0f - SCENE_FLORA_FAR_KEEP) * (d2 - SCENE_FLORA_NEAR * SCENE_FLORA_NEAR)
                      / (r * r - SCENE_FLORA_NEAR * SCENE_FLORA_NEAR));
    return (float)fl->thin < share;
}

int scene_visible_sprites(const Scene *scene, const Camera *cam, int *out, int cap)
{
    Plane planes[6];
    View view;
    int i;
    int n;

    if (!scene || !out || cap < 1 || scene->nsprites < 1) {
        return 0;
    }
    if (!cam || !g_cull) {
        return fill_order(scene->nsprites, out, cap);
    }
    frustum_planes(cam, visible_far(), planes);
    n = 0;
    if (scene->sprite_spans && scene->spans) {
        int s;

        /* A streamed world: a chunk out of view is skipped with its sprites. */
        for (s = 0; s < scene->nspans && n < cap; s++) {
            const Span *sp;
            int ask;

            sp = &scene->spans[s];
            if (sp->scount < 1) {
                continue;
            }
            /* As for models: a sprite is asked only about the planes its chunk crosses. */
            ask = box_crosses(planes, PLANES_ALL, sp->cx, sp->cy, sp->cz, sp->ex, sp->ey, sp->ez);
            if (ask < 0) {
                continue;
            }
            for (i = sp->sfirst; i < sp->sfirst + sp->scount && n < cap; i++) {
                float cx, cy, cz, ex, ey, ez;

                if (!sprite_in_sight(&scene->sprites[i], cam)
                    || !flat_box(&scene->sprites[i], &cx, &cy, &cz, &ex, &ey, &ez)
                    || (ask && box_crosses(planes, ask, cx, cy, cz, ex, ey, ez) < 0)) {
                    continue;
                }
                out[n++] = i;
            }
        }
    } else {
        for (i = 0; i < scene->nsprites; i++) {
            float cx, cy, cz, ex, ey, ez;

            if (!sprite_in_sight(&scene->sprites[i], cam)
                || !flat_box(&scene->sprites[i], &cx, &cy, &cz, &ex, &ey, &ez)) {
                continue;
            }
            if (!box_visible(planes, cx, cy, cz, ex, ey, ez)) {
                continue;
            }
            if (n >= cap) {
                break;
            }
            out[n++] = i;
        }
    }
    if (!sc_occ_on || sc_occ_x0 > sc_occ_x1 || n < 1) {
        return n;
    }
    sc_view_build(&view, cam);
    return occ_filter(scene, &view, out, n, 1);
}

/*
 * A box against this frame's frustum and the cells scene_visible_models
 * wrote, the same tests a model box gets. The light pass asks it for
 * each light's decals, after the model pass.
 */
int scene_box_visible(float cx, float cy, float cz, float ex, float ey, float ez)
{
    if (!sc_last_ok) {
        return 1;
    }
    if (!box_visible(sc_last_planes, cx, cy, cz, ex, ey, ez)) {
        return 0;
    }
    if (!sc_occ_on || sc_occ_x0 > sc_occ_x1) {
        return 1;
    }
    return !occ_hides(&sc_last_view, cx, cy, cz, ex, ey, ez);
}

int scene_box_ask(int ask, float cx, float cy, float cz, float ex, float ey, float ez)
{
    int cross;

    if (!sc_last_ok) {
        return 0;
    }
    /* No planes to ask (a box inside one already inside them all): the cells alone. */
    cross = 0;
    if (ask) {
        cross = box_crosses(sc_last_planes, ask, cx, cy, cz, ex, ey, ez);
        if (cross < 0) {
            return -1;
        }
    }
    if (sc_occ_on && sc_occ_x0 <= sc_occ_x1 && occ_hides(&sc_last_view, cx, cy, cz, ex, ey, ez)) {
        return -1;
    }
    return cross;
}

int scene_visible_extras(const Scene *scene, const Camera *cam, int *out, Bound *bounds, int cap)
{
    Plane planes[6];
    int own;
    int i;
    int n;

    if (!scene || !scene->extra_models || !out || !bounds || cap < 1) {
        return 0;
    }
    /* No planes kept this frame (a scene with no models of its own): the camera's, without the cells. */
    own = cam && g_cull && !sc_last_ok;
    if (own) {
        frustum_planes(cam, visible_far(), planes);
    }
    n = 0;
    for (i = 0; i < scene->nextra_models && n < cap; i++) {
        const Instance *in;
        Bound *b;

        in = &scene->extra_models[i];
        b = &bounds[n];
        if (!in->mesh || !instance_world_box(in, b)) {
            continue;
        }
        if (cam && g_cull) {
            if (own ? !box_visible(planes, b->cx, b->cy, b->cz, b->ex, b->ey, b->ez)
                    : !scene_box_visible(b->cx, b->cy, b->cz, b->ex, b->ey, b->ez)) {
                continue;
            }
        }
        out[n++] = i;
    }
    return n;
}
