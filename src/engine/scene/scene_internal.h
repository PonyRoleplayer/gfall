/*
 * What scene.c and its parts share: the occlusion cells' sizes and
 * state, the view a frame's cull builds, and the calls between the parts.
 * Only the scene files include it; scene.h is the interface. Which part
 * holds what is in docs/culling.md, The scene's files.
 */

#ifndef SCENE_INTERNAL_H
#define SCENE_INTERNAL_H

#include "engine/scene/scene.h"
#include "engine/scene/walker.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"

/* Inward normal. dot(n, point) + d >= 0 is inside. n is unit length. */
/*
 * A plane, and its normal's absolute values (ax, ay, az), worked out once
 * when the plane is: the box tests' radius (box_out, box_crosses) took
 * three fabs a plane a box from them.
 */
typedef struct Plane {
    float nx, ny, nz, d;
    float ax, ay, az;
} Plane;

/*
 * Occlusion.
 *
 * The frustum is a pyramid, so a wall in front of the eye still leaves
 * every box behind it "inside" out to the fog. Drawing those is the
 * slow frame: the floor is two models, the same street aimed at a wall
 * is a couple of hundred.
 *
 * The answer is a coarse depth picture built on the Pentium before
 * anything goes to the card:
 *
 *   1. The picture is cut into OCC_W x OCC_H cells of OCC_CELL pixels.
 *   2. Front faces of the nearest models are projected and rasterized
 *      into those cells. A face that covers all of a cell writes 1/z of
 *      the farthest point it can have there; of several, the nearest
 *      bound wins. A face that covers part of a cell lists itself on
 *      that cell instead.
 *   3. A cell that no one face covers may be covered by the faces listed
 *      on it together: a wall and its floor, two panels, a door leaf in
 *      its frame. The seam pass cuts them out of the cell and closes it
 *      when nothing a pixel could land in is left. See OCC_PART.
 *   4. A box is hidden when its screen rectangle lands only on covered
 *      cells, and every one of them is nearer than the nearest point of
 *      the box.
 *
 * Every step errs toward drawing. A cell is covered only when the faces
 * are known to be over every sample of it, and only with a depth no
 * nearer than they really are there. A box is dropped only when every
 * pixel it could reach is behind such a cell. So the cull can keep a
 * model that turns out to be hidden, and the Z buffer sorts that out,
 * but it cannot drop one that has a pixel on the glass.
 *
 * Joining walls is not a separate step. Two panels of one facade fill
 * their own cells and share the ones on their seam, and the box behind
 * the pair is tested against all of them. A gap between the panels is a
 * run of open cells, so whatever shows through the gap stays.
 *
 * The cost is held under the work it saves. A cell is 16 pixels, so the
 * grid is 40 x 30 floats at 640 x 480, and its 50 x 38 for the largest
 * view still sits in the Pentium's 16 KB data cache. A
 * row of cells is a span solved per edge, not a test per cell. A model
 * whose box is already hidden adds no faces. The seam pass runs only on
 * the cells a box test asks about. See docs/culling.md for the numbers.
 */

#define OCC_CELL 16
/*
 * Pixel to cell is a multiply and df_ifloor, never a C cast: on the
 * x87 a cast switches the rounding mode, about 30 cycles a time.
 */
#define OCC_INV (1.0f / (float)OCC_CELL)
/* OCC_CELL is 1 << OCC_CELL_SHIFT: a pixel's cell by a float's bits shifted (sceneface.c, occ_cell_floor). */
#define OCC_CELL_SHIFT 4
/*
 * The grid holds the largest view (DF_VIEW_MAX_W x DF_VIEW_MAX_H, 50 x
 * 38 cells, 7.6 KB of floats); OCC_W is its row stride. A smaller view
 * uses its top left: every cell is found from pixels clamped to the view
 * (df_view_w, df_view_h), so the cells past it are never written and stay
 * open. A view whose height is not a whole number of cells (300, 600)
 * has a last row partly off the glass: no face covers what is not drawn,
 * so that row stays open, which errs toward drawing.
 */
#define OCC_W ((DF_VIEW_MAX_W + OCC_CELL - 1) / OCC_CELL)
#define OCC_H ((DF_VIEW_MAX_H + OCC_CELL - 1) / OCC_CELL)
#define OCC_FACES 128
/*
 * Faces written per frame while what the frustum reaches (the far clip,
 * or the fog's solid edge if nearer) is no farther than OCC_FAR_NEAR,
 * twice the engine's default far: the game's own views. There, over 48
 * standpoints each in the hold and in Daggerfall's castle, 64 faces hid
 * within a polygon of what 128 did, for 14% less of the frame; at
 * LEVELFALL's 8192 the full OCC_FACES still hid 17 polygons more
 * (docs/culling.md, What counts as a candidate).
 */
#define OCC_FACES_NEAR 64
#define OCC_FAR_NEAR (2.0f * DF_FAR)
/* This frame's budget of faces: OCC_FACES_NEAR or OCC_FACES, set by scene_visible_models. */
extern int sc_occ_budget;
/*
 * A cell is tested grown by this much on every side. Outlines are
 * snapped to the 1/16 pixel the card draws at, but a corner the clip
 * made can land one step away from the one drawmodel.c sends, so an edge
 * may lie up to 1/32 pixel off. 1/16 covers that and the fill rule.
 */
#define OCC_EDGE (1.0f / 16.0f)
/*
 * A plane is rebuilt from its fan as one polygon of at most OCC_POLY
 * corners: ARCH3D's 24, since the loader keeps every point. Each of the
 * five clip planes adds at most one corner.
 */
#define OCC_POLY 24
#define CV_MAX (OCC_POLY + 6)

/*
 * A cell that no single face covers can still be covered by several:
 * a wall and the floor it stands on, two panels, a corner. Each face
 * lists itself on the cells it only partly covers, up to OCC_PART per
 * cell, nearest kept. occ_seam then cuts those faces out of the cell.
 *
 * The outlines are snapped to 1/16 pixel, the coordinates glidedraw.c hands
 * the card. Two faces that share an edge then share it exactly, on the
 * card and here, and the card's fill rule puts every sample on that
 * edge in one of them. So a piece left after the cuts is closed when:
 *   - it is thinner than OCC_NOISE: nothing but rounding in the cuts,
 *     the trace of an edge both faces share. Or
 *   - no sample point lies within OCC_SNAP of it. The card's own edge
 *     can sit up to 1/32 pixel from this one where a clip made the
 *     corner, so anything nearer than 1/16 could fall on either side.
 * Every half pixel is tried, so the test holds whether the SST-1
 * samples pixel centres or pixel corners. A T-junction, where a wall
 * ends partway along the floor's edge, is not shared: its hairline
 * wedge stays open wherever a sample comes near it. So does a door
 * leaf that stops a tenth of a pixel above its threshold.
 */
#define OCC_PART 8
#define OCC_SNAP (1.0f / 16.0f)
/* The faces written this frame, in screen space, for the seam pass. */
typedef struct OccFace {
    float x[CV_MAX];
    float y[CV_MAX];
    int n;
} OccFace;

/*
 * The camera as three rows, the same numbers camera_view uses: view x
 * is r, view y is u, view z is f. Built once per call, so a box or a
 * vertex is three dot products and no function call.
 */
typedef struct View {
    float ex, ey, ez;
    float rx, ry, rz;
    float ux, uy, uz;
    float fx, fy, fz;
    float focal;
    /* The rows' absolute values, once a view (sc_view_build): box_screen's half-sizes took nine fabs a box. */
    float arx, ary, arz;
    float aux, auy, auz;
    float afx, afy, afz;
} View;

/*
 * Mesh space straight to view space: the camera rows times m[], built
 * once per model. A vertex is then nine multiplies, the cost drawmodel.c
 * pays for the same point.
 */
typedef struct Xf {
    float m[9];
    float t[3];
    /* The eye in mesh space, as modelview_build works out its ex, ey, ez: occ_face's back test is the draw's own. */
    float e[3];
} Xf;

/* What the parts share, under the part that defines it. */

/* scene.c */
int sc_model_box(const Scene *scene, int index,
                 float *cx, float *cy, float *cz,
                 float *ex, float *ey, float *ez);

/* scenecull.c */
int sc_flat_box(const Flat *fl, float *cx, float *cy, float *cz, float *ex, float *ey, float *ez);

/* sceneocc.c */
extern float sc_occ[OCC_W * OCC_H];
/*
 * A cell's float as its bits, for the compares of the fill (sceneface.c)
 * and occ_hides: a cell and the depths it is compared with are never
 * negative, and non-negative floats order as their bits do, where a float
 * compare is an fcom and an fnstsw. The cells are floats, so the integer
 * view may alias them; OccFloat turns one value between the two.
 */
typedef df_i32 OccCellBits __attribute__((may_alias));
typedef union OccFloat {
    float f;
    df_i32 i;
} OccFloat;
extern OccFace sc_face[OCC_FACES];
extern unsigned char sc_npart[OCC_W * OCC_H];
extern unsigned char sc_part_f[OCC_W * OCC_H][OCC_PART];
extern float sc_part_w[OCC_W * OCC_H][OCC_PART];
extern unsigned char sc_tried[OCC_W * OCC_H];
extern int sc_part_x0;
extern int sc_part_y0;
extern int sc_part_x1;
extern int sc_part_y1;
extern int sc_occ_seams;
extern int sc_occ_x0;
extern int sc_occ_y0;
extern int sc_occ_x1;
extern int sc_occ_y1;
extern int sc_occ_on;
extern int sc_occ_hidden;
extern Plane sc_last_planes[6];
extern View sc_last_view;
extern int sc_last_ok;
void occ_reset(void);
extern int sc_occ_hidden_faces;
void occ_judge(void);
int occ_due(void);
void sc_view_build(View *v, const Camera *cam);
/* The view's roll (scene_set_roll), and the camera's basis rolled by it. */
extern float sc_roll;
void sc_basis(const Camera *cam, Basis *basis);
void occ_build(const Scene *scene, const View *v, const int *idx, int n);
int occ_hides(const View *v, float cx, float cy, float cz, float ex, float ey, float ez);
int occ_filter(const Scene *scene, const View *v, int *idx, int n, int sprites);

/* sceneface.c */
int occ_face(const Mesh *mesh, const Face *face, const Xf *xf,
             float hx, float hy, float focal, int slot);

/* sceneseam.c */
void occ_seam(int c);

/* Helpers every part needs inlined: static, one copy a part. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

/*
 * x clamped to 0..hi (hi above 0), by its bits (df_bits): a negative x,
 * its sign bit set, gives 0, and bits above hi's give hi; where a float
 * compare was an fcom and an fnstsw, two a call and up to twelve a face
 * or a box. A -0 gives +0 where the compares kept -0: every caller floors
 * the result to a cell or takes a width from it, the same either way.
 */
static float clamp0(float x, float hi)
{
    df_i32 b;

    b = df_bits(x);
    if (b < 0) {
        return 0.0f;
    }
    if (b > df_bits(hi)) {
        return hi;
    }
    return x;
}

/* Twice the signed area. Positive turns left. */
static float poly_area2(const float *sx, const float *sy, int n)
{
    float a;
    int i;

    a = 0.0f;
    for (i = 0; i < n; i++) {
        int j;

        j = i + 1 < n ? i + 1 : 0;
        a += sx[i] * sy[j] - sx[j] * sy[i];
    }
    return a;
}

static void occ_mark(int gx, int gy)
{
    if (gx < sc_occ_x0) {
        sc_occ_x0 = gx;
    }
    if (gx > sc_occ_x1) {
        sc_occ_x1 = gx;
    }
    if (gy < sc_occ_y0) {
        sc_occ_y0 = gy;
    }
    if (gy > sc_occ_y1) {
        sc_occ_y1 = gy;
    }
}

#pragma GCC diagnostic pop

#endif
