/*
 * Occlusion (docs/culling.md, Occlusion): the screen's cells, the near
 * models chosen as occluders and their faces written into the cells
 * (sceneface.c), whether a box is wholly behind them, the seams between
 * faces (sceneseam.c), and the cover counts the console shows.
 */

#include "engine/scene/scene_internal.h"
/*
 * A model is looked at only when part of its box is nearer than this.
 * It was 640, which kept a castle hall's walls, a few hundred units
 * past that, from ever covering anything: the rooms behind them drew.
 * What a candidate is worth is its size on the glass, not its distance.
 */
#define OCC_NEAR 4096.0f
/* A screen box smaller than 3x3 cells cannot fill enough cells to pay. */
#define OCC_MODEL_AREA (9.0f * OCC_CELL * OCC_CELL)
/* Models looked at per frame, the largest on screen, and faces drawn into the cells. */
#define OCC_MODELS 48
/*
 * Faces are clipped this far past the picture, not to its edge, so a
 * wall that fills the glass also fills the border cells.
 */
#define OCC_MARGIN 16.0f
/*
 * A box has to be this much farther than the cell, as a factor on 1/z.
 * 0.1% keeps a sign or a door that is flush with its wall.
 */
#define OCC_SLACK 1.001f

/* 1/z per cell. 0 is no cover. */
float sc_occ[OCC_W * OCC_H];
OccFace sc_face[OCC_FACES];
/* Partial covers per cell: count, face index, and that face's 1/z bound there. */
unsigned char sc_npart[OCC_W * OCC_H];
unsigned char sc_part_f[OCC_W * OCC_H][OCC_PART];
float sc_part_w[OCC_W * OCC_H][OCC_PART];
/* 1 once the seam pass has tried the cell. See occ_seam. */
unsigned char sc_tried[OCC_W * OCC_H];
/* Cells with a partial cover, inclusive. Empty when x0 > x1. */
int sc_part_x0 = OCC_W;
int sc_part_y0 = OCC_H;
int sc_part_x1 = -1;
int sc_part_y1 = -1;
/* Set once every face is in: only then may a box test resolve a seam. */
static int g_occ_lazy;
int sc_occ_seams;
/* Written cells, inclusive. Empty when x0 > x1. Clearing reads only this. */
int sc_occ_x0 = OCC_W;
int sc_occ_y0 = OCC_H;
int sc_occ_x1 = -1;
int sc_occ_y1 = -1;
int sc_occ_on = 1;
static int g_occ_faces;
int sc_occ_hidden;
static int g_cover_draw;
/*
 * Whether the cells pay (docs/culling.md, When occlusion does not pay):
 * the faces they hid this frame, a hidden model's faces and 1 a hidden
 * sprite; whether this frame built them; built frames in a row that did
 * not pay; and frames since the last probe while they rest.
 */
int sc_occ_hidden_faces;
static int g_occ_built;
static int g_occ_idle;
static int g_occ_rest_count;
static int g_occ_rest_on = 1;
int sc_occ_budget = OCC_FACES;

void scene_set_occlude(int on)
{
    sc_occ_on = on ? 1 : 0;
}

int scene_occlude(void)
{
    return sc_occ_on;
}

void scene_occ_stats(int *faces, int *hidden)
{
    if (faces) {
        *faces = g_occ_faces;
    }
    if (hidden) {
        *hidden = sc_occ_hidden;
    }
}

void scene_set_occlude_rest(int on)
{
    g_occ_rest_on = on ? 1 : 0;
    g_occ_idle = 0;
    g_occ_rest_count = 0;
}

int scene_occlude_rest(void)
{
    return g_occ_rest_on;
}

void scene_occlude_wake(void)
{
    g_occ_idle = 0;
    g_occ_rest_count = 0;
}

void scene_occ_pay(int *hidden_faces, int *resting)
{
    if (hidden_faces) {
        *hidden_faces = sc_occ_hidden_faces;
    }
    if (resting) {
        *resting = g_occ_rest_on && g_occ_idle >= OCC_IDLE_FRAMES;
    }
}

/*
 * Last frame's cells judged, once its sprites have been through them too:
 * they paid when they hid at least OCC_PAY_RATIO faces for each face
 * written into them. A frame that wrote none paid nothing.
 */
void occ_judge(void)
{
    if (!g_occ_built) {
        return;
    }
    g_occ_built = 0;
    if (sc_occ_hidden_faces > 0 && (float)sc_occ_hidden_faces >= OCC_PAY_RATIO * (float)g_occ_faces) {
        g_occ_idle = 0;
    } else if (g_occ_idle < OCC_IDLE_FRAMES) {
        g_occ_idle++;
    }
}

/*
 * 1 when this frame builds the cells: always while they pay, and while
 * they rest one frame in OCC_PROBE, to see whether they pay again.
 */
int occ_due(void)
{
    int due;

    due = 1;
    if (g_occ_rest_on && g_occ_idle >= OCC_IDLE_FRAMES) {
        g_occ_rest_count++;
        due = g_occ_rest_count >= OCC_PROBE;
        if (due) {
            g_occ_rest_count = 0;
        }
    }
    g_occ_built = due;
    return due;
}

/* Clears last frame's cells. Only the rectangle that was written. */
void occ_reset(void)
{
    int y;

    if (sc_occ_x0 <= sc_occ_x1) {
        for (y = sc_occ_y0; y <= sc_occ_y1; y++) {
            mem_zero(&sc_occ[y * OCC_W + sc_occ_x0],
                     (df_u32)(sc_occ_x1 - sc_occ_x0 + 1) * (df_u32)sizeof(float));
        }
    }
    sc_occ_x0 = OCC_W;
    sc_occ_y0 = OCC_H;
    sc_occ_x1 = -1;
    sc_occ_y1 = -1;
    g_occ_faces = 0;
    sc_occ_hidden_faces = 0;
    sc_occ_seams = 0;
    g_occ_lazy = 0;
    sc_part_x0 = OCC_W;
    sc_part_y0 = OCC_H;
    sc_part_x1 = -1;
    sc_part_y1 = -1;
    mem_zero(sc_npart, (df_u32)sizeof(sc_npart));
    mem_zero(sc_tried, (df_u32)sizeof(sc_tried));
}

/* The last scene_visible_models' frustum and view, for scene_box_visible. */
Plane sc_last_planes[6];
View sc_last_view;
int sc_last_ok;

void sc_view_build(View *v, const Camera *cam)
{
    Basis b;
    float rows[9];

    /* Rolled with the view (sc_basis), so a cell is where the card puts its pixels. */
    sc_basis(cam, &b);
    camera_rows(&b, rows);
    v->ex = cam->x;
    v->ey = cam->y;
    v->ez = cam->z;
    v->rx = rows[0];
    v->ry = rows[1];
    v->rz = rows[2];
    v->ux = rows[3];
    v->uy = rows[4];
    v->uz = rows[5];
    v->fx = rows[6];
    v->fy = rows[7];
    v->fz = rows[8];
    v->focal = camera_focal();
    v->arx = df_absf(v->rx);
    v->ary = df_absf(v->ry);
    v->arz = df_absf(v->rz);
    v->aux = df_absf(v->ux);
    v->auy = df_absf(v->uy);
    v->auz = df_absf(v->uz);
    v->afx = df_absf(v->fx);
    v->afy = df_absf(v->fy);
    v->afz = df_absf(v->fz);
}

/*
 * Screen rectangle of a world box, and the view depth of its nearest
 * point. The box is turned into view space as a center plus half-sizes,
 * the same trick as instance_world_box, so the view box holds every
 * corner. x / z over a depth range peaks at one end of it, so two
 * divisions bound the whole box. 0 when part of it is nearer than the
 * near plane: the box then reaches the eye and is never hidden.
 */
static int box_screen(const View *v, float cx, float cy, float cz,
                      float ex, float ey, float ez,
                      float *sx0, float *sy0, float *sx1, float *sy1,
                      float *znear)
{
    float dx, dy, dz;
    float vx, vy, vz;
    float hx, hy, hz;
    float i0, i1;
    float a, b, t;

    dx = cx - v->ex;
    dy = cy - v->ey;
    dz = cz - v->ez;
    vz = dx * v->fx + dy * v->fy + dz * v->fz;
    hz = ex * v->afx + ey * v->afy + ez * v->afz;
    /* Below the near plane, by the bits: DF_NEAR is above 0, so a depth of either sign below it has the lesser bits (no fcom and fnstsw). */
    if (df_bits(vz - hz) < df_bits(DF_NEAR)) {
        return 0;
    }
    vx = dx * v->rx + dy * v->ry + dz * v->rz;
    vy = dx * v->ux + dy * v->uy + dz * v->uz;
    hx = ex * v->arx + ey * v->ary + ez * v->arz;
    hy = ex * v->aux + ey * v->auy + ez * v->auz;
    i0 = v->focal / (vz - hz);
    i1 = v->focal / (vz + hz);
    /*
     * Each pair is one sum t times i0 and times i1, and i0 >= i1 > 0, so
     * the less of the two is t * i1 when t is not negative and t * i0
     * when it is: the sign of t picks it (df_negative, a store and a
     * shift), where a < b was an fcom and an fnstsw. The same value as
     * the compare's, including when the two are equal.
     */
    t = vx - hx;
    a = t * i0;
    b = t * i1;
    *sx0 = df_view_cx() + (df_negative(t) ? a : b);
    t = vx + hx;
    a = t * i0;
    b = t * i1;
    *sx1 = df_view_cx() + (df_negative(t) ? b : a);
    t = vy - hy;
    a = t * i0;
    b = t * i1;
    *sy0 = df_view_cy() + (df_negative(t) ? a : b);
    t = vy + hy;
    a = t * i0;
    b = t * i1;
    *sy1 = df_view_cy() + (df_negative(t) ? b : a);
    *znear = vz - hz;
    return 1;
}

static void xf_build(Xf *x, const Instance *in, const View *v)
{
    float dx, dy, dz;
    int j;

    for (j = 0; j < 3; j++) {
        float ax, ay, az;

        /* Column j of m[] is local axis j in the world. */
        ax = in->m[j];
        ay = in->m[3 + j];
        az = in->m[6 + j];
        x->m[j] = v->rx * ax + v->ry * ay + v->rz * az;
        x->m[3 + j] = v->ux * ax + v->uy * ay + v->uz * az;
        x->m[6 + j] = v->fx * ax + v->fy * ay + v->fz * az;
    }
    dx = in->x - v->ex;
    dy = in->y - v->ey;
    dz = in->z - v->ez;
    x->t[0] = v->rx * dx + v->ry * dy + v->rz * dz;
    x->t[1] = v->ux * dx + v->uy * dy + v->uz * dz;
    x->t[2] = v->fx * dx + v->fy * dy + v->fz * dz;
    /*
     * The eye in mesh space: modelview_build's sums on the same numbers
     * (v->ex is the camera's x, as cam->x is there), so occ_face asks a
     * face's back exactly as the model pass will.
     */
    x->e[0] = -(in->m[0] * dx + in->m[3] * dy + in->m[6] * dz);
    x->e[1] = -(in->m[1] * dx + in->m[4] * dy + in->m[7] * dz);
    x->e[2] = -(in->m[2] * dx + in->m[5] * dy + in->m[8] * dz);
}

/*
 * Fills the cells from the visible list. Ground patches are mesh id 0:
 * nothing is under the ground, so they are not worth the time.
 *
 * The OCC_MODELS candidates are the ones whose boxes cover the most of
 * the glass; a box around the eye counts as all of it. They used to be
 * the nearest, which in a hall spent the budget on the chairs and
 * torches by the camera and never reached the walls. The chosen ones
 * are then written nearest first, so a candidate already behind the
 * cells is skipped and the face cap drops the far ones.
 */
/*
 * The visible models' rectangles on the glass, by their place in the
 * list, as occ_build worked them out to rank its candidates: occ_filter,
 * called next on the same list with the same view, takes them where it
 * worked each out again (box_screen, two divides a box). The same sums on
 * the same numbers, so the same rectangles. Kept for the first
 * OCC_RECTS of the list; a model occ_build passed over before its box
 * (no faces, the ground) is worked out by occ_filter as before.
 * g_rects_n is the list's length they are for, 0 when there are none.
 */
#define OCC_RECTS 1024
static float g_rect[OCC_RECTS][5];
/* 0 not worked out, 1 on the glass (g_rect holds it), 2 reaching the eye (box_screen's 0: never hidden). */
static unsigned char g_rect_is[OCC_RECTS];
static int g_rects_n;

void occ_build(const Scene *scene, const View *v, const int *idx, int n)
{
    int cand[OCC_MODELS];
    df_i32 cz[OCC_MODELS];
    df_i32 carea[OCC_MODELS];
    df_i32 abits;
    float hx, hy;
    int nc;
    int i;
    int j;

    nc = 0;
    g_rects_n = n;
    for (i = 0; i < n; i++) {
        const Instance *in;
        float cx, cy, czz, ex, ey, ez;
        float sx0, sy0, sx1, sy1, z;
        float area;
        int on;

        if (i < OCC_RECTS) {
            g_rect_is[i] = 0;
        }
        in = &scene->models[idx[i]];
        if (!in->mesh || in->mesh->id == 0 || in->mesh->nfaces < 1 ||
            !in->mesh->faces || !in->mesh->tris) {
            continue;
        }
        if (!sc_model_box(scene, idx[i], &cx, &cy, &czz, &ex, &ey, &ez)) {
            continue;
        }
        on = box_screen(v, cx, cy, czz, ex, ey, ez, &sx0, &sy0, &sx1, &sy1, &z);
        if (i < OCC_RECTS) {
            g_rect_is[i] = on ? 1 : 2;
            g_rect[i][0] = sx0;
            g_rect[i][1] = sy0;
            g_rect[i][2] = sx1;
            g_rect[i][3] = sy1;
            g_rect[i][4] = z;
        }
        if (on) {
            float w;
            float h;

            if (df_bits(z) >= df_bits(OCC_NEAR)) {
                continue;
            }
            w = clamp0(sx1, (float)df_view_w()) - clamp0(sx0, (float)df_view_w());
            h = clamp0(sy1, (float)df_view_h()) - clamp0(sy0, (float)df_view_h());
            area = w * h;
            if (df_bits(area) < df_bits(OCC_MODEL_AREA)) {
                continue;
            }
        } else {
            /* The eye is in or against the box: the best cover there is. */
            z = 0.0f;
            area = (float)(df_view_w() * df_view_h()) * 2.0f;
        }
        /*
         * Kept largest first; a smaller one than the last of a full list
         * waits. The areas and depths (z) are never negative, so they are
         * kept and compared as their bits (df_bits), where each compare
         * was an fcom and an fnstsw, some five a model in view.
         */
        abits = df_bits(area);
        if (nc == OCC_MODELS && abits <= carea[nc - 1]) {
            continue;
        }
        if (nc < OCC_MODELS) {
            nc++;
        }
        j = nc - 1;
        while (j > 0 && carea[j - 1] < abits) {
            cand[j] = cand[j - 1];
            cz[j] = cz[j - 1];
            carea[j] = carea[j - 1];
            j--;
        }
        cand[j] = idx[i];
        cz[j] = df_bits(z);
        carea[j] = abits;
    }
    /* Written nearest first. At most 48: an insertion sort is enough. */
    for (i = 1; i < nc; i++) {
        int c0;
        df_i32 z0;

        c0 = cand[i];
        z0 = cz[i];
        j = i;
        while (j > 0 && cz[j - 1] > z0) {
            cand[j] = cand[j - 1];
            cz[j] = cz[j - 1];
            j--;
        }
        cand[j] = c0;
        cz[j] = z0;
    }
    hx = (df_view_cx() + OCC_MARGIN) / v->focal;
    hy = (df_view_cy() + OCC_MARGIN) / v->focal;
    for (i = 0; i < nc && g_occ_faces < sc_occ_budget; i++) {
        const Instance *in;
        float cx, cy, czz, ex, ey, ez;
        Xf xf;
        int f;

        /*
         * Nearest first, so a model already behind the cells could only
         * add cells farther than the ones it is behind. Skipping it
         * saves its faces. It is still dropped by the filter below.
         */
        if (sc_occ_x0 <= sc_occ_x1 &&
            sc_model_box(scene, cand[i], &cx, &cy, &czz, &ex, &ey, &ez) &&
            occ_hides(v, cx, cy, czz, ex, ey, ez)) {
            continue;
        }
        in = &scene->models[cand[i]];
        xf_build(&xf, in, v);
        for (f = 0; f < in->mesh->nfaces && g_occ_faces < sc_occ_budget; f++) {
            if (occ_face(in->mesh, &in->mesh->faces[f], &xf, hx, hy, v->focal,
                         g_occ_faces)) {
                g_occ_faces++;
            }
        }
    }
    /*
     * Every face is in. From here a box test may resolve a seam, and
     * the box of cells to test and to clear reaches the listed cells.
     */
    g_occ_lazy = 1;
    if (sc_part_x0 <= sc_part_x1) {
        occ_mark(sc_part_x0, sc_part_y0);
        occ_mark(sc_part_x1, sc_part_y1);
    }
}

/* occ_hides for a box already on the glass (box_screen's rectangle and nearest depth). */
static int occ_rect_hides(float sx0, float sy0, float sx1, float sy1, float z)
{
    float wt;
    OccFloat wt_bits;
    int gx0, gy0, gx1, gy1;
    int gx, gy;

    /* Off the glass is not a view past the wall. */
    gx0 = df_ifloor(clamp0(sx0, (float)df_view_w() - 0.5f) * OCC_INV);
    gy0 = df_ifloor(clamp0(sy0, (float)df_view_h() - 0.5f) * OCC_INV);
    gx1 = df_ifloor(clamp0(sx1, (float)df_view_w() - 0.5f) * OCC_INV);
    gy1 = df_ifloor(clamp0(sy1, (float)df_view_h() - 0.5f) * OCC_INV);
    if (gx0 < sc_occ_x0 || gy0 < sc_occ_y0 || gx1 > sc_occ_x1 || gy1 > sc_occ_y1) {
        return 0;
    }
    wt = OCC_SLACK / z;
    /* As the fill's (sceneface.c): the cover and the box's depth are never negative, so their bits compare as they do. */
    wt_bits.f = wt;
    for (gy = gy0; gy <= gy1; gy++) {
        const OccCellBits *row;

        row = (const OccCellBits *)&sc_occ[gy * OCC_W];
        for (gx = gx0; gx <= gx1; gx++) {
            int c;

            if (row[gx] > wt_bits.i) {
                continue;
            }
            /* Not covered yet. Faces that share it may still be. */
            c = gy * OCC_W + gx;
            if (!g_occ_lazy || sc_tried[c] || sc_npart[c] < 2) {
                return 0;
            }
            occ_seam(c);
            if (row[gx] <= wt_bits.i) {
                return 0;
            }
        }
    }
    return 1;
}

/* 1 when every cell under the box is nearer than the box. */
int occ_hides(const View *v, float cx, float cy, float cz,
              float ex, float ey, float ez)
{
    float sx0, sy0, sx1, sy1, z;

    if (!box_screen(v, cx, cy, cz, ex, ey, ez, &sx0, &sy0, &sx1, &sy1, &z)) {
        return 0;
    }
    return occ_rect_hides(sx0, sy0, sx1, sy1, z);
}

/*
 * What a hidden entry would have cost to draw, for occ_judge: a model's
 * faces, or its triangles when it has no face list, and 1 a sprite.
 */
static int hidden_worth(const Scene *scene, int index, int sprites)
{
    const Mesh *mesh;

    if (sprites) {
        return 1;
    }
    mesh = scene->models[index].mesh;
    if (!mesh) {
        return 1;
    }
    if (mesh->nfaces > 0) {
        return mesh->nfaces;
    }
    return mesh->ntris > 0 ? mesh->ntris : 1;
}

/* Drops the hidden entries from idx, in place. Storage order is kept. */
int occ_filter(const Scene *scene, const View *v, int *idx, int n, int sprites)
{
    int i;
    int w;

    int rects;

    /* occ_build's rectangles, when this is the model list it just ranked (g_rect). */
    rects = !sprites && g_rects_n == n;
    g_rects_n = 0;
    w = 0;
    for (i = 0; i < n; i++) {
        float cx, cy, cz, ex, ey, ez;
        int hid;

        if (rects && i < OCC_RECTS && g_rect_is[i]) {
            hid = g_rect_is[i] == 1
                && occ_rect_hides(g_rect[i][0], g_rect[i][1], g_rect[i][2], g_rect[i][3], g_rect[i][4]);
        } else if (sprites) {
            hid = sc_flat_box(&scene->sprites[idx[i]], &cx, &cy, &cz, &ex, &ey, &ez)
                && occ_hides(v, cx, cy, cz, ex, ey, ez);
        } else {
            hid = sc_model_box(scene, idx[i], &cx, &cy, &cz, &ex, &ey, &ez)
                && occ_hides(v, cx, cy, cz, ex, ey, ez);
        }
        if (hid) {
            sc_occ_hidden++;
            sc_occ_hidden_faces += hidden_worth(scene, idx[i], sprites);
            continue;
        }
        idx[w++] = idx[i];
    }
    return w;
}

/*
 * The debug picture: each written row of cells as runs of neighbours.
 * Built when asked, from the cells the last frame left.
 */
#define OCC_RUNS 512

static short g_run[OCC_RUNS][3];
static int g_nrun;

void scene_set_cover_draw(int on)
{
    g_cover_draw = on ? 1 : 0;
}

int scene_cover_draw(void)
{
    return g_cover_draw;
}

int scene_cover_count(void)
{
    int gy;

    g_nrun = 0;
    if (!g_cover_draw || sc_occ_x0 > sc_occ_x1) {
        return 0;
    }
    /* The overlay shows every seam the faces close, asked about or not. */
    if (g_occ_lazy) {
        int c;

        for (c = 0; c < OCC_W * OCC_H; c++) {
            if (!sc_tried[c] && sc_npart[c] >= 2) {
                occ_seam(c);
            }
        }
    }
    for (gy = sc_occ_y0; gy <= sc_occ_y1; gy++) {
        int gx;

        gx = sc_occ_x0;
        while (gx <= sc_occ_x1 && g_nrun < OCC_RUNS) {
            int start;

            if (sc_occ[gy * OCC_W + gx] <= 0.0f) {
                gx++;
                continue;
            }
            start = gx;
            while (gx <= sc_occ_x1 && sc_occ[gy * OCC_W + gx] > 0.0f) {
                gx++;
            }
            g_run[g_nrun][0] = (short)start;
            g_run[g_nrun][1] = (short)(gx - 1);
            g_run[g_nrun][2] = (short)gy;
            g_nrun++;
        }
    }
    return g_nrun;
}

void scene_cover_at(int index, float *x0, float *y0, float *x1, float *y1)
{
    if (index < 0 || index >= g_nrun) {
        return;
    }
    if (x0) {
        *x0 = (float)(g_run[index][0] * OCC_CELL);
    }
    if (y0) {
        *y0 = (float)(g_run[index][2] * OCC_CELL);
    }
    if (x1) {
        *x1 = (float)((g_run[index][1] + 1) * OCC_CELL);
    }
    if (y1) {
        *y1 = (float)((g_run[index][2] + 1) * OCC_CELL);
    }
}
