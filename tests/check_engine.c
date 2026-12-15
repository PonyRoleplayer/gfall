/*
 * Engine tests. No Daggerfall archives. Transforms, camera, the visibility
 * list, the loader table, the VFS mount string, and the console's log,
 * command table, history, and line editing.
 */

#include <stdio.h>
#include <string.h>
/* The host's own calls, to make writes fail and files big for the fs tests (check_fs_writes). */
#include <fcntl.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include "engine/scene/pack.h"
#include "engine/ui/packview.h"
#include "engine/scene/rpg.h"
#include "engine/ui/rpgview.h"
#include "check_util.h"

#include "engine/assets/loader.h"
#include "engine/assets/recfile.h"
#include "engine/assets/vfs.h"
#include "engine/platform/fs.h"
#include "engine/platform/input.h"
#include "engine/ui/pic.h"
#include "engine/scene/keep.h"
#include "engine/scene/stream.h"
#include "engine/scene/automap.h"
#include "engine/scene/spawn.h"
#include "engine/scene/ent.h"
#include "engine/scene/interact.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/modelview.h"
#include "engine/gfx/viewvert.h"
#include "engine/gfx/flatview.h"
#include "engine/gfx/skybody.h"
#include "engine/gfx/shadowplane.h"
#include "engine/gfx/mip.h"
#include "engine/gfx/pace.h"
#include "engine/scene/light.h"
#include "engine/scene/clock.h"
#include "engine/scene/daylight.h"
#include "engine/scene/weather.h"
#include "engine/scene/walker.h"
#include "engine/scene/body.h"
#include "engine/gfx/rig.h"
#include "engine/scene/interact.h"
#include "engine/core/prof.h"
#include "engine/core/cpu.h"
#include "engine/gfx/texres.h"
#include "engine/scene/collide.h"
#include "engine/scene/scene.h"
#include "engine/scene/entity.h"
#include "engine/ui/cmd.h"
#include "engine/sound/mixer.h"
#include "engine/sound/music.h"
#include "engine/sound/ambience.h"
#include "engine/gfx/draw.h"
#include "engine/sound/sound.h"

static int probe_hits;

static int probe_load(const char *name, const df_u8 *bytes, df_u32 size, void *out)
{
    int *flag;

    (void)name;
    (void)bytes;
    (void)size;
    flag = (int *)out;
    if (flag) {
        *flag = 1;
    }
    probe_hits++;
    return 1;
}

static void check_rotation(void)
{
    Instance in;
    float x, y, z;

    mem_zero(&in, sizeof(in));
    instance_set_rotation(&in, 0.0f, 0.0f, 0.0f);
    instance_point(&in, 3.0f, 4.0f, 5.0f, &x, &y, &z);
    check_expect(check_near(x, 3.0f, 0.02f) && check_near(y, 4.0f, 0.02f) &&
                 check_near(z, 5.0f, 0.02f),
                 "zero rotation moved the point");

    /* Right-hand +90 degrees about Y takes local +X to world -Z. */
    instance_set_rotation(&in, 0.0f, 1.5707963f, 0.0f);
    instance_point(&in, 1.0f, 0.0f, 0.0f, &x, &y, &z);
    check_expect(check_near(x, 0.0f, 0.02f) && check_near(y, 0.0f, 0.02f) &&
                 check_near(z, -1.0f, 0.02f),
                 "+Y rotation did not take +X toward -Z");
}

/*
 * A model's composed way to the view (modelview.h) against the two steps
 * it replaced, instance_point then camera_view, and its face test against
 * instance_faces: a few hundred turns of model and camera, far from the
 * world's origin as a streamed town is, every other one with the view
 * rolled (camera_roll) any way round, and camera_rows against camera_view
 * for the same point. Faces within a hair of edge-on are not compared:
 * there the two round apart, and such a face covers no pixel either way.
 */
static void check_modelview(void)
{
    df_u32 seed;
    float worst;
    float rworst;
    int flips;
    int edge;
    int i;

    seed = 12345u;
    worst = 0.0f;
    rworst = 0.0f;
    flips = 0;
    edge = 0;
    for (i = 0; i < 400; i++) {
        Instance in;
        Camera cam;
        Basis basis;
        ModelView mv;
        float r[12];
        float wx, wy, wz;
        float ax, ay, az;
        float bx, by, bz;
        float nx, ny, nz;
        float len;
        float side;
        int k;

        for (k = 0; k < 12; k++) {
            seed = seed * 1664525u + 1013904223u;
            r[k] = (float)(seed >> 8) * (1.0f / 16777216.0f);
        }
        mem_zero(&in, sizeof(in));
        instance_set_rotation(&in, r[0] * DF_TAU, r[1] * DF_TAU, r[2] * DF_TAU);
        in.x = 20000.0f + r[3] * 4000.0f;
        in.y = 12000.0f + r[4] * 500.0f;
        in.z = -30000.0f + r[5] * 4000.0f;
        camera_set(&cam, in.x + (r[6] - 0.5f) * 3000.0f, in.y + (r[7] - 0.5f) * 600.0f,
                   in.z + (r[8] - 0.5f) * 3000.0f, r[9] * DF_TAU, (r[10] - 0.5f) * 3.0f);
        camera_basis(&cam, &basis);
        if (i & 1) {
            camera_roll(&basis, (r[7] - 0.5f) * 2.0f * DF_TAU);
        }
        modelview_build(&mv, &in, &cam, &basis);
        /* A corner. */
        ax = (r[11] - 0.5f) * 2000.0f;
        ay = (r[0] - 0.5f) * 800.0f;
        az = (r[1] - 0.5f) * 2000.0f;
        instance_point(&in, ax, ay, az, &wx, &wy, &wz);
        camera_view(&cam, &basis, wx, wy, wz, &bx, &by, &bz);
        {
            float rows[9];
            float dx, dy, dz;

            /* The rows camera_rows gives are camera_view's turn: the cull and the decals lean on them. */
            camera_rows(&basis, rows);
            dx = wx - cam.x;
            dy = wy - cam.y;
            dz = wz - cam.z;
            rworst = df_absf(rows[0] * dx + rows[1] * dy + rows[2] * dz - bx) > rworst
                ? df_absf(rows[0] * dx + rows[1] * dy + rows[2] * dz - bx) : rworst;
            rworst = df_absf(rows[3] * dx + rows[4] * dy + rows[5] * dz - by) > rworst
                ? df_absf(rows[3] * dx + rows[4] * dy + rows[5] * dz - by) : rworst;
            rworst = df_absf(rows[6] * dx + rows[7] * dy + rows[8] * dz - bz) > rworst
                ? df_absf(rows[6] * dx + rows[7] * dy + rows[8] * dz - bz) : rworst;
        }
        modelview_point(&mv, ax, ay, az, &wx, &wy, &wz);
        worst = df_absf(wx - bx) > worst ? df_absf(wx - bx) : worst;
        worst = df_absf(wy - by) > worst ? df_absf(wy - by) : worst;
        worst = df_absf(wz - bz) > worst ? df_absf(wz - bz) : worst;
        /* A face through it. */
        nx = r[2] - 0.5f;
        ny = r[3] - 0.5f;
        nz = r[4] - 0.5f;
        len = df_sqrt(nx * nx + ny * ny + nz * nz);
        if (len < 0.01f) {
            continue;
        }
        nx /= len;
        ny /= len;
        nz /= len;
        side = nx * (ax - mv.ex) + ny * (ay - mv.ey) + nz * (az - mv.ez);
        if (df_absf(side) < 0.05f) {
            edge++;
            continue;
        }
        flips += modelview_faces(&mv, nx, ny, nz, ax, ay, az)
            != instance_faces(&in, &cam, &basis, nx, ny, nz, ax, ay, az);
    }
    printf("modelview: 400 models, half rolled, a corner at most %.4f units from the two-step answer (rows %.4f), %d faces differ (%d edge-on skipped)\n",
           (double)worst, (double)rworst, flips, edge);
    check_expect(worst < 0.02f, "a model's composed transform put a corner elsewhere");
    check_expect(rworst < 0.02f, "the view's rows are not camera_view's turn");
    check_expect(flips == 0, "a face's side in the model's frame is not its side in the view");
    {
        Instance in;
        Camera cam;
        Basis basis;
        ModelView mv;

        mem_zero(&in, sizeof(in));
        instance_set_rotation(&in, 0.0f, 0.0f, 0.0f);
        camera_set(&cam, 0.0f, 0.0f, -100.0f, 0.0f, 0.0f);
        camera_basis(&cam, &basis);
        modelview_build(&mv, &in, &cam, &basis);
        check_expect(modelview_faces(&mv, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f)
                     && !modelview_faces(&mv, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f),
                     "a wall facing the camera is not the one kept");
        check_expect(modelview_faces(&mv, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f),
                     "a face with no normal was dropped");
        {
            float vx, vy, vz;

            /*
             * The roll's way round (gfx_set_roll): rolled right a quarter
             * turn, the camera on its right side, a point right of the
             * middle goes to the top of the glass (view y up), the picture
             * turned counter-clockwise; the depth is the same.
             */
            camera_roll(&basis, DF_TAU / 4.0f);
            camera_view(&cam, &basis, 50.0f, 0.0f, 100.0f, &vx, &vy, &vz);
            check_expect(df_absf(vx) < 0.01f && df_absf(vy - 50.0f) < 0.01f && df_absf(vz - 200.0f) < 0.01f,
                         "a quarter roll right did not take a point on the right to the top");
            camera_roll(&basis, 0.0f);
            check_expect(basis.cr == 1.0f && basis.sr == 0.0f, "no roll left the basis turned");
        }
        check_expect(df_negative(-1.0f) == 1u && df_negative(1.0f) == 0u && df_negative(0.0f) == 0u
                     && df_negative(2.0f - 2.0f) == 0u,
                     "df_negative is not the sign");
        /*
         * df_ifloord, the world's floor without a mode switch, against the
         * cast and a step down: halves either way (the store rounds them
         * to even), a hair off an integer either side, a world's
         * coordinates, and the edges of its range.
         */
        {
            static const double v[] = {
                0.0, -0.0, 0.5, -0.5, 1.5, -1.5, 2.5, -2.5, 7.0, -7.0, 1.0 - 1.0e-12, -1.0 + 1.0e-12,
                3.0 + 1.0e-9, -3.0 - 1.0e-9, 32768000.25, -32768000.25, 2147483647.0, -2147483648.0,
                2147483646.75, -2147483647.25
            };
            int k;
            int same;

            same = 1;
            for (k = 0; k < (int)(sizeof(v) / sizeof(v[0])); k++) {
                int want;

                want = (int)v[k];
                if ((double)want > v[k]) {
                    want--;
                }
                same &= df_ifloord(v[k]) == want;
            }
            check_expect(same, "df_ifloord is not the floor of a double");
        }
        /*
         * df_ifloor, the float floor by the sign of v less its rounding,
         * against the compare it replaced: -0, halves either way, a hair
         * either side of integers, and a sweep through the range's ends.
         */
        {
            static const float v[] = {
                0.0f, -0.0f, 0.5f, -0.5f, 1.5f, -1.5f, 2.5f, -2.5f, 0.999999f, -0.999999f,
                1.000001f, -1.000001f, 4194303.5f, -4194303.5f, 4194304.0f, -4194304.0f, 1.0e-30f, -1.0e-30f
            };
            int k;
            int same;

            same = 1;
            for (k = 0; k < (int)(sizeof(v) / sizeof(v[0])); k++) {
                int want;

                want = df_iround(v[k]);
                if ((float)want > v[k]) {
                    want--;
                }
                same &= df_ifloor(v[k]) == want;
            }
            for (k = -100000; k <= 100000; k++) {
                float x;
                int want;

                x = (float)k * 41.937f + 0.25f;
                want = df_iround(x);
                if ((float)want > x) {
                    want--;
                }
                same &= df_ifloor(x) == want;
            }
            check_expect(same, "df_ifloor is not the floor of a float");
        }
    }
}

/*
 * A mesh's corners numbered (mesh_index) and the draw's cache over them
 * (viewvert.h; docs/glide.md, Corners once a model). Two quads that share
 * an edge, one corner written as -0: 12 triangle corners, 6 places. Each
 * place turns to the view once a model and gives what modelview_point and
 * camera_project give, to the bit; the next model works them out again.
 */
static void check_corner_cache(void)
{
    static ViewVert table[MESH_VERTS_MAX];
    /* Quad a: 0,0 1,0 1,1 0,1 at z 50; quad b: 1,0 2,0 2,1 1,1. Scaled by 40. */
    static const float qx[2][4] = { { -0.0f, 40.0f, 40.0f, 0.0f }, { 40.0f, 80.0f, 80.0f, 40.0f } };
    static const float qy[4] = { 0.0f, 0.0f, 40.0f, 40.0f };
    Mesh *mesh;
    Instance in;
    Camera cam;
    Basis basis;
    ModelView mv;
    ViewClip clip;
    df_u16 stamp;
    int q;
    int t;
    int k;
    int same;
    int exact;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    check_expect(mesh != 0, "corner cache mesh was not allocated");
    if (!mesh) {
        return;
    }
    mesh->ntris = 4;
    mesh->tris = (Tri *)mem_alloc(4u * (df_u32)sizeof(Tri));
    for (q = 0; q < 2; q++) {
        static const int fan[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

        for (t = 0; t < 2; t++) {
            for (k = 0; k < 3; k++) {
                Tri *tri;

                tri = &mesh->tris[q * 2 + t];
                tri->x[k] = qx[q][fan[t][k]];
                tri->y[k] = qy[fan[t][k]];
                tri->z[k] = 50.0f;
            }
        }
    }
    mesh_index(mesh);
    check_expect(mesh->vid != 0 && mesh->nverts == 6, "two quads sharing an edge are not 6 corners");
    if (!mesh->vid) {
        return;
    }
    /* Same place, same number; another place, another. */
    same = 1;
    for (t = 0; t < 4; t++) {
        for (k = 0; k < 3; k++) {
            int t2;
            int k2;

            for (t2 = 0; t2 < 4; t2++) {
                for (k2 = 0; k2 < 3; k2++) {
                    int here;

                    here = mesh->tris[t].x[k] == mesh->tris[t2].x[k2] && mesh->tris[t].y[k] == mesh->tris[t2].y[k2];
                    same = same && here == (mesh->vid[t * 3 + k] == mesh->vid[t2 * 3 + k2]);
                }
            }
        }
    }
    check_expect(same, "a mesh's corner numbers do not follow its corners' places");

    mem_zero(&in, sizeof(in));
    in.mesh = mesh;
    instance_set_rotation(&in, 0.3f, 1.1f, 0.2f);
    in.x = 2000.0f;
    in.z = -900.0f;
    camera_set(&cam, 1960.0f, 30.0f, -1100.0f, 0.4f, 0.1f);
    camera_basis(&cam, &basis);
    modelview_build(&mv, &in, &cam, &basis);
    clip.limit = DF_FAR;
    clip.focal = camera_focal();
    clip.slope_x = (df_view_cx() + 16.0f) / clip.focal;
    clip.slope_y = (df_view_cy() + 16.0f) / clip.focal;
    mem_zero(table, sizeof(table));
    stamp = VIEW_NO_STAMP;
    view_begin(table, &stamp);
    exact = 1;
    for (t = 0; t < 4; t++) {
        for (k = 0; k < 3; k++) {
            ViewVert *v;
            float x, y, z;

            v = view_corner(table, stamp, &mv, &clip, mesh, t, k);
            modelview_point(&mv, mesh->tris[t].x[k], mesh->tris[t].y[k], mesh->tris[t].z[k], &x, &y, &z);
            exact = exact && v->x == x && v->y == y && v->z == z && v->out == view_out(&clip, x, y, z);
            if (z >= DF_NEAR) {
                float sx, sy, oow, ooz;

                view_project(v, stamp, &clip);
                camera_project(x, y, z, &sx, &sy, &oow, &ooz);
                exact = exact && v->sx == sx && v->sy == sy && v->oow == oow;
            }
        }
    }
    check_expect(exact, "a cached corner is not what the transform and the projection give");
    /* Asked again in the same model, it is not worked out again; in the next model, it is. */
    {
        ViewVert *v;
        float was;

        v = view_corner(table, stamp, &mv, &clip, mesh, 0, 1);
        was = v->x;
        v->x = 12345.0f;
        check_expect(view_corner(table, stamp, &mv, &clip, mesh, 2, 0)->x == 12345.0f,
                     "a corner two faces share was worked out twice in one model");
        view_begin(table, &stamp);
        check_expect(view_corner(table, stamp, &mv, &clip, mesh, 2, 0)->x == was,
                     "the next model was given the last model's corner");
        /* The stamp comes round: the table is cleared, so 65536 models on nothing is taken for fresh. */
        stamp = 65535u;
        table[5].seen = 1;
        view_begin(table, &stamp);
        check_expect(stamp == 1 && table[5].seen == VIEW_NO_STAMP, "the corner cache's stamp came round without a clear");
    }
    check_expect(view_out(&clip, 0.0f, 0.0f, 100.0f) == 0u && (view_out(&clip, 0.0f, 0.0f, 1.0f) & 1u)
                 && (view_out(&clip, 0.0f, 0.0f, DF_FAR + 10.0f) & 2u)
                 && (view_out(&clip, -500.0f, 0.0f, 100.0f) & 4u) && (view_out(&clip, 500.0f, 0.0f, 100.0f) & 8u),
                 "a point's planes are not near, far, left, right");
}

/*
 * The view at another mode (gfx_set_mode): 320 x 240 as Glide would set
 * it. The field of view is kept, so the focal length halves with the
 * width, the centre moves to 160, 120, and the edge of the view is still
 * the edge of the glass. A size past the largest is refused.
 */
static void check_view_size(void)
{
    float sx, sy, oow, ooz;
    float edge;

    check_expect(df_view_w() == 640 && df_view_h() == 480 && df_view_cx() == 320.0f
                 && df_view_cy() == 240.0f, "the view did not start at 640 x 480");
    df_set_view(320, 240);
    camera_set_fov(75.0f);
    check_expect(df_view_w() == 320 && df_view_h() == 240 && df_view_cx() == 160.0f
                 && df_view_cy() == 120.0f, "the view did not take 320 x 240");
    check_expect(check_near(camera_focal(), 417.042f * 0.5f, 0.05f),
                 "the focal length did not follow the view's width");
    check_expect(camera_project(0.0f, 0.0f, 100.0f, &sx, &sy, &oow, &ooz)
                 && check_near(sx, 160.0f, 0.01f) && check_near(sy, 120.0f, 0.01f),
                 "a point ahead did not land in the small view's middle");
    /* tan(37.5 degrees) across: the right edge, as at 640. */
    edge = 100.0f * 0.767327f;
    check_expect(camera_project(edge, 0.0f, 100.0f, &sx, &sy, &oow, &ooz) && check_near(sx, 320.0f, 0.1f),
                 "the field of view's edge was not the small view's edge");
    df_set_view(DF_VIEW_MAX_W + 1, 480);
    check_expect(df_view_w() == 320, "a view past the largest was taken");
    df_set_view(640, 480);
    camera_set_fov(75.0f);
    check_expect(check_near(camera_focal(), 417.042f, 0.05f), "the focal length did not come back at 640");
}

/* The frame's pace (pace.h): the limit's clamp and beat, and the counter, on a counter of 6000 or 1000 ticks a second. */
static void check_pace(void)
{
    int i;
    int early;

    pace_reset();
    pace_set_limit(0);
    check_expect(pace_plan(100u, 6000u, 0) == 0 && pace_plan(101u, 6000u, 0) == 0, "no limit still waited");
    pace_set_limit(10);
    check_expect(pace_limit() == PACE_MIN, "a limit under 20 was not held to 20");
    pace_set_limit(500);
    check_expect(pace_limit() == PACE_MAX, "a limit over 240 was not held to 240");
    pace_set_limit(-3);
    check_expect(pace_limit() == 0, "a negative limit was not off");

    /* 60 a second: a period of 100 ticks. The first swap is not held; the next waits for its time. */
    pace_set_limit(60);
    check_expect(pace_plan(1000u, 6000u, 0) == 0, "the first paced swap waited");
    check_expect(pace_plan(1030u, 6000u, 0) == 70u, "a quick frame did not wait for its period");
    check_expect(pace_plan(1110u, 6000u, 0) == 90u, "the beat did not follow on from the last swap's time");
    /* Late by half a frame: no wait, the beat kept (the next due at 1400). */
    check_expect(pace_plan(1350u, 6000u, 0) == 0, "a late frame waited");
    check_expect(pace_plan(1380u, 6000u, 0) == 20u, "a frame half late did not keep the beat");
    /* Late by more than a frame: nothing paid back, the beat from now. */
    check_expect(pace_plan(1700u, 6000u, 0) == 0, "a frame very late waited");
    check_expect(pace_plan(1750u, 6000u, 0) == 50u, "after a long frame the pace did not start again from it");
    /* The vsync at 60 Hz already holds 60: no wait. At 30 it does not, and the swap is paced. */
    check_expect(pace_plan(1760u, 6000u, 60) == 0 && pace_plan(1770u, 6000u, 60) == 0,
                 "with vsync at the limit the swap still waited");
    pace_set_limit(30);
    early = (int)pace_plan(2000u, 6000u, 60);
    check_expect(early == 0 && pace_plan(2050u, 6000u, 60) == 150u, "with vsync over the limit the swap was not paced");
    /* The counter's low half wraps between two swaps: still a short wait. */
    pace_reset();
    pace_set_limit(60);
    pace_plan(0xffffffc0u, 6000u, 0);
    check_expect(pace_plan(0xfffffff0u, 6000u, 0) == 52u, "the wait went wrong across the counter's wrap");
    pace_set_limit(0);

    /* The counter: nothing for half a second, then 30 swaps 17 ms apart read 59. */
    pace_reset();
    pace_count(0u, 1000u);
    for (i = 1; i < 30; i++) {
        pace_count((df_u32)(i * 17), 1000u);
    }
    check_expect(pace_fps() == 0, "the counter read before half a second");
    pace_count(510u, 1000u);
    check_expect(pace_fps() == 59, "30 swaps in 510 ms did not read 59 frames a second");
    pace_reset();
    check_expect(pace_fps() == 0, "the counter was not forgotten");
}

static void check_camera(void)
{
    Camera cam;
    Basis basis;
    float vx, vy, vz, sx, sy, oow, ooz;

    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    camera_basis(&cam, &basis);
    check_expect(check_near(basis.fx, 0.0f, 0.02f) && check_near(basis.fz, 1.0f, 0.02f),
                 "yaw 0 forward is not +Z");
    check_expect(check_near(basis.rx, 1.0f, 0.02f) && check_near(basis.rz, 0.0f, 0.02f),
                 "yaw 0 right is not +X");
    camera_view(&cam, &basis, 10.0f, 0.0f, 20.0f, &vx, &vy, &vz);
    check_expect(check_near(vx, 10.0f, 0.02f) && check_near(vy, 0.0f, 0.02f) &&
                 check_near(vz, 20.0f, 0.02f),
                 "yaw 0 did not put +X on the right and +Z in front");
    check_expect(camera_project(vx, vy, vz, &sx, &sy, &oow, &ooz),
                 "point in front did not project");
}

static void check_scene(void)
{
    Instance models[2];
    Flat sprites[1];
    Scene scene;
    int order[4];
    int n;

    mem_zero(models, sizeof(models));
    mem_zero(sprites, sizeof(sprites));
    mem_zero(&scene, sizeof(scene));
    scene.models = models;
    scene.nmodels = 2;
    scene.sprites = sprites;
    scene.nsprites = 1;
    n = scene_visible_models(&scene, 0, order, 4);
    check_expect(n == 2 && order[0] == 0 && order[1] == 1,
                 "models were not listed in storage order");
    n = scene_visible_sprites(&scene, 0, order, 4);
    check_expect(n == 1 && order[0] == 0,
                 "sprites were not listed in storage order");
}

/* Quad in local XY, normal -Z, so it faces a camera looking along +Z. */
static Mesh *wall_mesh(float half)
{
    Mesh *mesh;
    Tri *tris;
    Face *face;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    tris = (Tri *)mem_alloc((df_u32)sizeof(Tri) * 2u);
    face = (Face *)mem_alloc(sizeof(Face));
    if (!mesh || !tris || !face) {
        return 0;
    }
    tris[0].x[0] = -half;
    tris[0].y[0] = -half;
    tris[0].z[0] = 0.0f;
    tris[0].x[1] = half;
    tris[0].y[1] = -half;
    tris[0].z[1] = 0.0f;
    tris[0].x[2] = half;
    tris[0].y[2] = half;
    tris[0].z[2] = 0.0f;
    tris[1].x[0] = -half;
    tris[1].y[0] = -half;
    tris[1].z[0] = 0.0f;
    tris[1].x[1] = half;
    tris[1].y[1] = half;
    tris[1].z[1] = 0.0f;
    tris[1].x[2] = -half;
    tris[1].y[2] = half;
    tris[1].z[2] = 0.0f;
    face->nx = 0.0f;
    face->ny = 0.0f;
    face->nz = -1.0f;
    face->first = 0;
    face->ntris = 2;
    mesh->tris = tris;
    mesh->ntris = 2;
    mesh->faces = face;
    mesh->nfaces = 1;
    mesh->face_cap = 1;
    return mesh;
}

static Mesh *tri_mesh(float x0, float y0, float z0,
                      float x1, float y1, float z1,
                      float x2, float y2, float z2)
{
    Mesh *mesh;
    Tri *tri;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    tri = (Tri *)mem_alloc(sizeof(Tri));
    if (!mesh || !tri) {
        return 0;
    }
    tri->x[0] = x0;
    tri->y[0] = y0;
    tri->z[0] = z0;
    tri->x[1] = x1;
    tri->y[1] = y1;
    tri->z[1] = z1;
    tri->x[2] = x2;
    tri->y[2] = y2;
    tri->z[2] = z2;
    mesh->tris = tri;
    mesh->ntris = 1;
    return mesh;
}

/* Left wall plus a roof. Unioning those two faces fills the picture. */
static Mesh *porch_mesh(void)
{
    Mesh *mesh;
    Tri *tris;
    Face *faces;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    tris = (Tri *)mem_alloc((df_u32)sizeof(Tri) * 4u);
    faces = (Face *)mem_alloc((df_u32)sizeof(Face) * 2u);
    if (!mesh || !tris || !faces) {
        return 0;
    }
    tris[0].x[0] = -30.0f; tris[0].y[0] = -50.0f; tris[0].z[0] = 20.0f;
    tris[0].x[1] = -30.0f; tris[0].y[1] = -50.0f; tris[0].z[1] = 100.0f;
    tris[0].x[2] = -30.0f; tris[0].y[2] = 50.0f; tris[0].z[2] = 100.0f;
    tris[1].x[0] = -30.0f; tris[1].y[0] = -50.0f; tris[1].z[0] = 20.0f;
    tris[1].x[1] = -30.0f; tris[1].y[1] = 50.0f; tris[1].z[1] = 100.0f;
    tris[1].x[2] = -30.0f; tris[1].y[2] = 50.0f; tris[1].z[2] = 20.0f;
    tris[2].x[0] = -100.0f; tris[2].y[0] = 40.0f; tris[2].z[0] = 10.0f;
    tris[2].x[1] = 100.0f; tris[2].y[1] = 40.0f; tris[2].z[1] = 10.0f;
    tris[2].x[2] = 100.0f; tris[2].y[2] = 40.0f; tris[2].z[2] = 140.0f;
    tris[3].x[0] = -100.0f; tris[3].y[0] = 40.0f; tris[3].z[0] = 10.0f;
    tris[3].x[1] = 100.0f; tris[3].y[1] = 40.0f; tris[3].z[1] = 140.0f;
    tris[3].x[2] = -100.0f; tris[3].y[2] = 40.0f; tris[3].z[2] = 140.0f;
    faces[0].nx = 1.0f;
    faces[0].ny = 0.0f;
    faces[0].nz = 0.0f;
    faces[0].first = 0;
    faces[0].ntris = 2;
    faces[1].nx = 0.0f;
    faces[1].ny = -1.0f;
    faces[1].nz = 0.0f;
    faces[1].first = 2;
    faces[1].ntris = 2;
    mesh->tris = tris;
    mesh->ntris = 4;
    mesh->faces = faces;
    mesh->nfaces = 2;
    mesh->face_cap = 2;
    mesh->id = 1;
    return mesh;
}

/* Trapezoid in local XY. The outer square includes the empty corner
   above the short edge. A cover that uses that square fails the test. */
static Mesh *slope_mesh(void)
{
    Mesh *mesh;
    Tri *tris;
    Face *face;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    tris = (Tri *)mem_alloc((df_u32)sizeof(Tri) * 2u);
    face = (Face *)mem_alloc(sizeof(Face));
    if (!mesh || !tris || !face) {
        return 0;
    }
    tris[0].x[0] = -50.0f;
    tris[0].y[0] = -30.0f;
    tris[0].z[0] = 0.0f;
    tris[0].x[1] = 50.0f;
    tris[0].y[1] = -50.0f;
    tris[0].z[1] = 0.0f;
    tris[0].x[2] = 50.0f;
    tris[0].y[2] = 50.0f;
    tris[0].z[2] = 0.0f;
    tris[1].x[0] = -50.0f;
    tris[1].y[0] = -30.0f;
    tris[1].z[0] = 0.0f;
    tris[1].x[1] = 50.0f;
    tris[1].y[1] = 50.0f;
    tris[1].z[1] = 0.0f;
    tris[1].x[2] = -50.0f;
    tris[1].y[2] = 30.0f;
    tris[1].z[2] = 0.0f;
    face->nx = 0.0f;
    face->ny = 0.0f;
    face->nz = -1.0f;
    face->first = 0;
    face->ntris = 2;
    mesh->tris = tris;
    mesh->ntris = 2;
    mesh->faces = face;
    mesh->nfaces = 1;
    mesh->face_cap = 1;
    mesh->id = 1;
    return mesh;
}

/* 1 when (x, y) is inside the projected trapezoid. A point on the edge counts. */
static int quad_inside(float x, float y, const float *qx, const float *qy)
{
    int i;
    int sign;

    sign = 0;
    for (i = 0; i < 4; i++) {
        int j;
        float cross;
        int s;

        j = (i + 1) & 3;
        cross = (qx[j] - qx[i]) * (y - qy[i]) - (qy[j] - qy[i]) * (x - qx[i]);
        if (cross > 1.0f) {
            s = 1;
        } else if (cross < -1.0f) {
            s = -1;
        } else {
            continue;
        }
        if (sign == 0) {
            sign = s;
        } else if (s != sign) {
            return 0;
        }
    }
    return sign != 0;
}

/*
 * One ARCH3D-style plane: a fan of n points, triangle k is
 * (0, k + 1, k + 2), the same order the loader fans a plane into.
 * The normal is the plane's front. id 1, so it is not ground.
 */
static Mesh *fan_mesh(const float *x, const float *y, const float *z, int n,
                      float nx, float ny, float nz)
{
    Mesh *mesh;
    Tri *tris;
    Face *face;
    int k;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    tris = (Tri *)mem_alloc((df_u32)sizeof(Tri) * (df_u32)(n - 2));
    face = (Face *)mem_alloc(sizeof(Face));
    if (!mesh || !tris || !face) {
        return 0;
    }
    for (k = 0; k < n - 2; k++) {
        tris[k].x[0] = x[0];
        tris[k].y[0] = y[0];
        tris[k].z[0] = z[0];
        tris[k].x[1] = x[k + 1];
        tris[k].y[1] = y[k + 1];
        tris[k].z[1] = z[k + 1];
        tris[k].x[2] = x[k + 2];
        tris[k].y[2] = y[k + 2];
        tris[k].z[2] = z[k + 2];
    }
    face->nx = nx;
    face->ny = ny;
    face->nz = nz;
    face->first = 0;
    face->ntris = n - 2;
    mesh->tris = tris;
    mesh->ntris = n - 2;
    mesh->faces = face;
    mesh->nfaces = 1;
    mesh->face_cap = 1;
    mesh->id = 1;
    return mesh;
}

static void place_at(Instance *in, Mesh *mesh, float x, float y, float z)
{
    mem_zero(in, sizeof(*in));
    in->mesh = mesh;
    in->x = x;
    in->y = y;
    in->z = z;
    instance_set_rotation(in, 0.0f, 0.0f, 0.0f);
}

static void check_cull(void)
{
    Mesh *mesh;
    Mesh *span;
    Mesh *behind;
    Instance models[4];
    Flat sprites[2];
    Bound bounds[2];
    Span spans[2];
    Scene scene;
    Camera cam;
    Basis basis;
    int order[4];
    int n;

    mesh = tri_mesh(-1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f);
    /* Local Z from -400 to 0, so a placement past the fog can still reach back. */
    span = tri_mesh(0.0f, 0.0f, -400.0f, 1.0f, 0.0f, -400.0f, 0.0f, 1.0f, 0.0f);
    /* Local Z around -800. A half turn about Y brings it in front of the camera. */
    behind = tri_mesh(0.0f, 0.0f, -800.0f, 1.0f, 0.0f, -800.0f, 0.0f, 1.0f, -790.0f);
    check_expect(mesh && span && behind, "cull meshes were not allocated");
    if (!mesh || !span || !behind) {
        return;
    }

    mem_zero(&scene, sizeof(scene));
    scene_set_limits(DF_FAR, 1);
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    place_at(&models[0], mesh, 0.0f, 0.0f, 200.0f);
    place_at(&models[1], mesh, 0.0f, 0.0f, -80.0f);
    place_at(&models[2], mesh, 900.0f, 0.0f, 40.0f);
    place_at(&models[3], mesh, 0.0f, 0.0f, DF_FOG_FAR + 80.0f);
    scene.models = models;
    scene.nmodels = 4;
    scene.sprites = 0;
    scene.nsprites = 0;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1 && order[0] == 0,
                 "frustum kept a model outside the view");

    /*
     * The view's roll (scene_set_roll): the frustum is the turned screen's
     * own. 200 ahead the screen reaches 153.5 across and 115.1 up. A model
     * 140 up is above it; on the view's side, a quarter roll either way,
     * the screen is 153.5 tall and shows it. A model 140 to the right is
     * on it; a quarter roll lays the screen's 115.1 that way and drops it.
     * At 45 degrees a model 110 right and 110 up is inside the box round
     * the turned screen (189.9 a side) but off the screen's corner (155.6
     * up its turned side): dropped, where the box kept it.
     */
    place_at(&models[0], mesh, 0.0f, 140.0f, 200.0f);
    scene.nmodels = 1;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 0, "roll: a model above the screen was kept with no roll");
    scene_set_roll(DF_TAU / 4.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1, "roll: a model a quarter roll right brings on was dropped");
    scene_set_roll(-DF_TAU / 4.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1, "roll: a model a quarter roll left brings on was dropped");
    place_at(&models[0], mesh, 140.0f, 0.0f, 200.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 0, "roll: a model a quarter roll takes off the screen was kept");
    scene_set_roll(0.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1, "roll: a model on the screen was dropped with no roll");
    place_at(&models[0], mesh, 110.0f, 110.0f, 200.0f);
    scene_set_roll(DF_TAU / 8.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    scene_set_roll(0.0f);
    check_expect(n == 0, "roll: a model off the turned screen's corner was kept");
    place_at(&models[0], mesh, 0.0f, 0.0f, 200.0f);

    place_at(&models[0], mesh, 0.0f, 900.0f, 30.0f);
    scene.nmodels = 1;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 0, "model above the view was kept");

    /* Positive yaw looks toward world +X. The side model is then in front. */
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 1.5707963f, 0.0f);
    place_at(&models[0], mesh, 0.0f, 0.0f, 200.0f);
    place_at(&models[1], mesh, 0.0f, 0.0f, -80.0f);
    place_at(&models[2], mesh, 900.0f, 0.0f, 40.0f);
    place_at(&models[3], mesh, 0.0f, 0.0f, DF_FOG_FAR + 80.0f);
    scene.nmodels = 4;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1 && order[0] == 2,
                 "yaw did not keep the model in front");

    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    place_at(&models[0], span, 0.0f, 0.0f, DF_FOG_FAR + 100.0f);
    scene.nmodels = 1;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1 && order[0] == 0,
                 "model crossing the fog was dropped");

    /*
     * The fog table is solid only from its first entry past 1100,
     * 8192 / 7. Between the two the card shows a few percent of the
     * model, so the cull keeps it.
     */
    check_expect(check_near(df_fog_solid(df_fog_far(DF_FAR)), 8192.0f / 7.0f, 0.01f),
                 "fog's first solid entry is not 8192 / 7 for the default far clip");
    place_at(&models[0], mesh, 0.0f, 0.0f, DF_FOG_FAR + 40.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1, "a model fog does not yet hide was culled");

    place_at(&models[0], behind, 0.0f, 0.0f, 50.0f);
    instance_set_rotation(&models[0], 0.0f, 3.14159265f, 0.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1 && order[0] == 0,
                 "rotated model in front was dropped");

    scene_set_limits(DF_FAR, 0);
    place_at(&models[0], mesh, 0.0f, 0.0f, (DF_FOG_FAR + DF_FAR) * 0.5f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1, "fog off hid a model inside the far clip");
    place_at(&models[0], mesh, 0.0f, 0.0f, DF_FAR + 80.0f);
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 0, "fog off kept a model past the far clip");

    scene_set_limits(DF_FAR, 1);
    mem_zero(sprites, sizeof(sprites));
    sprites[0].x = 0.0f;
    sprites[0].y = 0.0f;
    sprites[0].z = 150.0f;
    sprites[0].w = 32.0f;
    sprites[0].h = 64.0f;
    sprites[1].x = 0.0f;
    sprites[1].y = 0.0f;
    sprites[1].z = DF_FOG_FAR + 200.0f;
    sprites[1].w = 32.0f;
    sprites[1].h = 64.0f;
    scene.models = 0;
    scene.nmodels = 0;
    scene.sprites = sprites;
    scene.nsprites = 2;
    n = scene_visible_sprites(&scene, &cam, order, 4);
    check_expect(n == 1 && order[0] == 0,
                 "sprite past the fog was kept");

    place_at(&models[0], mesh, 0.0f, 0.0f, 100.0f);
    place_at(&models[1], mesh, 0.0f, 0.0f, -100.0f);
    place_at(&models[2], mesh, 0.0f, 0.0f, 180.0f);
    scene.models = models;
    scene.nmodels = 3;
    scene.sprites = 0;
    scene.nsprites = 0;
    n = scene_visible_models(&scene, &cam, order, 1);
    check_expect(n == 1 && order[0] == 0,
                 "cap did not keep the first visible model");

    /* Normal +Z on a point in front points away from a camera looking +Z. */
    place_at(&models[0], mesh, 0.0f, 0.0f, 0.0f);
    camera_basis(&cam, &basis);
    check_expect(!instance_faces(&models[0], &cam, &basis,
                                 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 10.0f),
                 "back face was kept");
    check_expect(instance_faces(&models[0], &cam, &basis,
                                0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 10.0f),
                 "front face was dropped");

    place_at(&models[0], mesh, 0.0f, 0.0f, 200.0f);
    place_at(&models[1], mesh, 0.0f, 0.0f, 8000.0f);
    check_expect(instance_world_box(&models[0], &bounds[0]), "near box was not baked");
    check_expect(instance_world_box(&models[1], &bounds[1]), "far box was not baked");
    spans[0].first = 0;
    spans[0].count = 1;
    spans[0].cx = bounds[0].cx;
    spans[0].cy = bounds[0].cy;
    spans[0].cz = bounds[0].cz;
    spans[0].ex = bounds[0].ex;
    spans[0].ey = bounds[0].ey;
    spans[0].ez = bounds[0].ez;
    spans[1].first = 1;
    spans[1].count = 1;
    spans[1].cx = bounds[1].cx;
    spans[1].cy = bounds[1].cy;
    spans[1].cz = bounds[1].cz;
    spans[1].ex = bounds[1].ex;
    spans[1].ey = bounds[1].ey;
    spans[1].ez = bounds[1].ez;
    scene.models = models;
    scene.bounds = bounds;
    scene.nmodels = 2;
    scene.spans = spans;
    scene.nspans = 2;
    scene.sprites = 0;
    scene.nsprites = 0;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 1 && order[0] == 0,
                 "block past the fog was kept");
    scene_set_limits(DF_FAR, 1);

    /*
     * A wall at 100 hides the model straight behind it and leaves the
     * one beside it. Cull off lists all three.
     */
    {
        Mesh *wall;

        wall = wall_mesh(40.0f);
        check_expect(wall != 0, "wall mesh was not allocated");
        if (wall) {
            scene.bounds = 0;
            scene.spans = 0;
            scene.nspans = 0;
            camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
            /* Farther than the close-wall test, so it does not cover the street. */
            wall->id = 1;
            place_at(&models[0], wall, 0.0f, 0.0f, 100.0f);
            place_at(&models[1], mesh, 10.0f, -20.0f, 400.0f);
            place_at(&models[2], mesh, 150.0f, 0.0f, 250.0f);
            scene.models = models;
            scene.nmodels = 3;
            scene.sprites = 0;
            scene.nsprites = 0;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2 && order[0] == 0 && order[1] == 2,
                         "model beside the wall was dropped");

            mem_zero(sprites, sizeof(sprites));
            sprites[0].x = 10.0f;
            sprites[0].y = -20.0f;
            sprites[0].z = 400.0f;
            sprites[0].w = 8.0f;
            sprites[0].h = 8.0f;
            sprites[1].x = 150.0f;
            sprites[1].y = 0.0f;
            sprites[1].z = 250.0f;
            sprites[1].w = 8.0f;
            sprites[1].h = 8.0f;
            scene.sprites = sprites;
            scene.nsprites = 2;
            n = scene_visible_sprites(&scene, &cam, order, 4);
            check_expect(n == 1 && order[0] == 1,
                         "sprite beside the wall was dropped");

            scene_set_cull(0);
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 3, "cull off still hid the model behind the wall");
            scene_set_cull(1);
            /*
             * Nose in a tall mesh. The wall slants from z=40 at its
             * bottom edge to behind the eye at its top, so its box
             * reaches from behind the eye to z=40 and it fills the
             * picture. The model at z=80 is behind it, so it is not
             * drawn. Both triangles stay one plane, fanned from the
             * bottom-left corner as the loader fans one.
             */
            wall->tris[0].z[0] = 40.0f;
            wall->tris[0].z[1] = 40.0f;
            wall->tris[0].z[2] = -20.0f;
            wall->tris[1].z[0] = 40.0f;
            wall->tris[1].z[1] = -20.0f;
            wall->tris[1].z[2] = -20.0f;
            wall->bound_n = 0;
            place_at(&models[0], wall, 0.0f, 0.0f, 0.0f);
            place_at(&models[1], mesh, 0.0f, 0.0f, 80.0f);
            scene.nmodels = 2;
            scene.nsprites = 0;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 1 && order[0] == 0,
                         "model past the lens wall was kept");
            /*
             * A closer wall that does not fill the picture. The model
             * straight behind it goes. The one beside it stays.
             */
            {
                Mesh *part;

                part = wall_mesh(32.0f);
                check_expect(part != 0, "partial wall was not allocated");
                if (part) {
                    part->id = 1;
                    place_at(&models[0], part, 0.0f, 0.0f, 55.0f);
                    place_at(&models[1], mesh, 0.0f, 0.0f, 120.0f);
                    place_at(&models[2], mesh, 55.0f, 0.0f, 80.0f);
                    scene.nmodels = 3;
                    n = scene_visible_models(&scene, &cam, order, 4);
                    check_expect(n == 2 && order[0] == 0 && order[1] == 2,
                                 "model beside the wall was dropped");
                }
            }
            /*
             * Under a porch. The roof and the side wall must not
             * combine into one rectangle the size of the picture.
             * The model in the opening stays.
             */
            {
                Mesh *porch;

                porch = porch_mesh();
                check_expect(porch != 0, "porch was not allocated");
                if (porch) {
                    place_at(&models[0], porch, 0.0f, 0.0f, 0.0f);
                    place_at(&models[1], mesh, 0.0f, 0.0f, 180.0f);
                    scene.nmodels = 2;
                    scene.nsprites = 0;
                    n = scene_visible_models(&scene, &cam, order, 4);
                    check_expect(n == 2 && order[0] == 0 && order[1] == 1,
                                 "model under the roof was dropped");
                }
            }
            /*
             * A trapezoid. The outer square covers the empty corner
             * above the short edge. The cover has to stay on the
             * trapezoid, and a model in that corner stays.
             */
            {
                Mesh *slope;
                float qx[4];
                float qy[4];
                float oow;
                float ooz;
                int ci;
                int ok;
                static const float lx[4] = {-50.0f, 50.0f, 50.0f, -50.0f};
                static const float ly[4] = {-30.0f, -50.0f, 50.0f, 30.0f};

                slope = slope_mesh();
                check_expect(slope != 0, "slope was not allocated");
                if (slope) {
                    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
                    for (ci = 0; ci < 4; ci++) {
                        camera_project(lx[ci], ly[ci], 100.0f,
                                       &qx[ci], &qy[ci], &oow, &ooz);
                    }
                    place_at(&models[0], slope, 0.0f, 0.0f, 100.0f);
                    place_at(&models[1], mesh, 0.0f, 0.0f, 250.0f);
                    place_at(&models[2], mesh, -125.0f, 125.0f, 250.0f);
                    scene.nmodels = 3;
                    scene.nsprites = 0;
                    n = scene_visible_models(&scene, &cam, order, 4);
                    check_expect(n == 2 && order[0] == 0 && order[1] == 2,
                                 "model past the slanted edge was dropped");
                    /* Every covered cell has to sit on the trapezoid. */
                    scene_set_cover_draw(1);
                    ok = scene_cover_count() > 0;
                    for (ci = 0; ci < scene_cover_count(); ci++) {
                        float x0, y0, x1, y1;

                        scene_cover_at(ci, &x0, &y0, &x1, &y1);
                        if (!quad_inside(x0, y0, qx, qy) ||
                            !quad_inside(x1, y0, qx, qy) ||
                            !quad_inside(x0, y1, qx, qy) ||
                            !quad_inside(x1, y1, qx, qy)) {
                            ok = 0;
                        }
                    }
                    scene_set_cover_draw(0);
                    check_expect(ok, "slope cover left the trapezoid");
                }
            }
        }
    }
}

/*
 * A game's own models (Scene.extra_models, an arrow in flight): kept in
 * view with a mesh, dropped behind the camera, past the fog, behind a
 * facade's cells or without a mesh; their boxes beside their indices;
 * the camera's planes when the scene has no models of its own; all of
 * them with the cull off; never more than cap.
 */
static void check_extras(void)
{
    static const float lx[4] = {-80.0f, 0.0f, 0.0f, -80.0f};
    static const float rx[4] = {0.0f, 80.0f, 80.0f, 0.0f};
    static const float py[4] = {-40.0f, -40.0f, 40.0f, 40.0f};
    static const float pz[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    Mesh *dot;
    Mesh *left;
    Mesh *right;
    Instance models[2];
    Instance extras[6];
    Bound bounds[SCENE_EXTRA_MAX];
    Scene scene;
    Camera cam;
    int order[4];
    int out[SCENE_EXTRA_MAX];
    int n;

    dot = tri_mesh(-1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f);
    left = fan_mesh(lx, py, pz, 4, 0.0f, 0.0f, -1.0f);
    right = fan_mesh(rx, py, pz, 4, 0.0f, 0.0f, -1.0f);
    check_expect(dot && left && right, "extra model meshes were not allocated");
    if (!dot || !left || !right) {
        return;
    }
    mem_zero(&scene, sizeof(scene));
    mem_zero(extras, sizeof(extras));
    scene_set_limits(DF_FAR, 1);
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    /* The place: a facade across the view at z 100, x -80..80, y -40..40. */
    place_at(&models[0], left, 0.0f, 0.0f, 100.0f);
    place_at(&models[1], right, 0.0f, 0.0f, 100.0f);
    scene.models = models;
    scene.nmodels = 2;
    /* In front of the facade; behind the camera; behind the facade; no mesh; past the fog; above the facade. */
    place_at(&extras[0], dot, 20.0f, 0.0f, 60.0f);
    place_at(&extras[1], dot, 0.0f, 0.0f, -80.0f);
    place_at(&extras[2], dot, -40.0f, 0.0f, 300.0f);
    place_at(&extras[3], dot, 0.0f, 0.0f, 50.0f);
    extras[3].mesh = 0;
    place_at(&extras[4], dot, 0.0f, 0.0f, DF_FOG_FAR + 80.0f);
    place_at(&extras[5], dot, 0.0f, 120.0f, 300.0f);
    scene.extra_models = extras;
    scene.nextra_models = 6;
    n = scene_visible_models(&scene, &cam, order, 4);
    check_expect(n == 2, "the facade before the extra models was not drawn");
    n = scene_visible_extras(&scene, &cam, out, bounds, SCENE_EXTRA_MAX);
    check_expect(n == 2 && out[0] == 0 && out[1] == 5,
                 "extra models: the view, the facade's cells, the fog or a missing mesh were not honoured");
    check_expect(n == 2 && check_near(bounds[0].cx, 20.0f, 0.01f) && check_near(bounds[0].cz, 60.0f, 0.01f)
                 && check_near(bounds[1].cy, 120.0f, 0.01f),
                 "extra models' boxes are not beside their indices");
    n = scene_visible_extras(&scene, &cam, out, bounds, 1);
    check_expect(n == 1 && out[0] == 0, "extra models passed the cap");

    /* No models of the place: the camera's own planes, no cells. */
    scene.nmodels = 0;
    scene_visible_models(&scene, &cam, order, 4);
    n = scene_visible_extras(&scene, &cam, out, bounds, SCENE_EXTRA_MAX);
    check_expect(n == 3 && out[0] == 0 && out[1] == 2 && out[2] == 5,
                 "extra models in a scene without models did not use the camera's view");

    /* The cull off, or no camera: every one with a mesh. */
    scene.nmodels = 2;
    scene_set_cull(0);
    scene_visible_models(&scene, &cam, order, 4);
    n = scene_visible_extras(&scene, &cam, out, bounds, SCENE_EXTRA_MAX);
    check_expect(n == 5, "extra models with the cull off were dropped");
    scene_set_cull(1);
    n = scene_visible_extras(&scene, 0, out, bounds, SCENE_EXTRA_MAX);
    check_expect(n == 5, "extra models without a camera were dropped");
    scene.extra_models = 0;
    n = scene_visible_extras(&scene, &cam, out, bounds, SCENE_EXTRA_MAX);
    check_expect(n == 0, "a scene without extra models listed some");
}

/*
 * A body on the sky (skybody.h): its quad a unit out along its direction,
 * facing the eye, subtending its angles, upright at any height, the
 * right way round through the camera, the same wherever the camera
 * stands; too wide clamped; and its picture's room, clear round the
 * picture and cut out there by mip_build.
 */
static void check_sky_bodies(void)
{
    static df_u8 room[SKY_BODY_SIDE * SKY_BODY_SIDE];
    static df_u8 texels[SKY_BODY_SIDE * SKY_BODY_SIDE * 2];
    static df_u8 pr[256], pg[256], pb[256];
    static const df_u8 pic[6] = {5, 6, 7, 8, 0, 9};
    SkyBody b;
    Camera cam;
    Camera far_cam;
    Basis basis;
    Basis far_basis;
    float c[4][3];
    float v[4][3];
    float centre[3];
    float half;
    int k;
    int i;

    mem_zero(&b, sizeof(b));
    b.width = 0.2f;
    b.height = 0.1f;
    sky_body_corners(&b, c);
    half = df_sin(0.1f) / df_cos(0.1f);
    check_expect(check_near(c[0][0], -half, 0.0001f) && check_near(c[1][0], half, 0.0001f)
                 && check_near(c[0][2], 1.0f, 0.0001f) && c[0][1] > 0.0f && c[3][1] < 0.0f,
                 "a body ahead at the horizon is not a quad a unit out, top-left first");
    check_expect(check_near(c[0][1] - c[3][1], 2.0f * df_sin(0.05f) / df_cos(0.05f), 0.0001f),
                 "a body's quad does not subtend its height");

    /* High in the sky, turned: the quad faces the eye, its right level, its up still upward. */
    b.yaw = 2.3f;
    b.pitch = 1.2f;
    sky_body_corners(&b, c);
    for (k = 0; k < 3; k++) {
        centre[k] = (c[0][k] + c[1][k] + c[2][k] + c[3][k]) * 0.25f;
    }
    check_expect(check_near(centre[1], df_sin(1.2f), 0.0001f)
                 && check_near(centre[0], df_sin(2.3f) * df_cos(1.2f), 0.0001f),
                 "a body's quad is not centred on its direction");
    check_expect(check_near(c[1][1], c[0][1], 0.0001f) && c[0][1] > c[3][1],
                 "a body high in the sky is not upright: its top edge is not level, or not above its bottom");
    check_expect(check_near((c[1][0] - c[0][0]) * centre[0] + (c[1][1] - c[0][1]) * centre[1]
                            + (c[1][2] - c[0][2]) * centre[2], 0.0f, 0.0001f),
                 "a body's quad does not face the eye");

    /* Through a camera looking straight at it: centred on the glass, its left on the left and its top up. */
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 2.3f, 1.2f);
    camera_basis(&cam, &basis);
    for (k = 0; k < 4; k++) {
        camera_view(&cam, &basis, c[k][0], c[k][1], c[k][2], &v[k][0], &v[k][1], &v[k][2]);
    }
    check_expect(check_near(v[0][0] + v[2][0], 0.0f, 0.001f) && check_near(v[0][1] + v[2][1], 0.0f, 0.001f)
                 && v[0][2] > 0.0f,
                 "a body the camera looks straight at is not in the middle of the view");
    check_expect(v[0][0] < v[1][0] && v[0][1] > v[3][1] && check_near(v[1][0] - v[0][0], 0.2f / 0.1f * half, 0.001f),
                 "a body is mirrored, upside down or the wrong width through the camera");

    /* Where the camera stands does not move it: the sky pass adds the camera's position. */
    camera_set(&far_cam, 5000.0f, -300.0f, 12000.0f, 2.3f, 1.2f);
    camera_basis(&far_cam, &far_basis);
    for (k = 0; k < 4; k++) {
        float x, y, z;

        camera_view(&far_cam, &far_basis, far_cam.x + c[k][0], far_cam.y + c[k][1], far_cam.z + c[k][2], &x, &y, &z);
        check_expect(check_near(x, v[k][0], 0.01f) && check_near(y, v[k][1], 0.01f) && check_near(z, v[k][2], 0.01f),
                     "a body on the sky moved with the camera's position");
    }

    /* Too wide: drawn at SKY_BODY_ARC_MAX, not off to infinity. */
    b.yaw = 0.0f;
    b.pitch = 0.0f;
    b.width = 3.1f;
    b.height = 3.1f;
    sky_body_corners(&b, c);
    half = df_sin(SKY_BODY_ARC_MAX * 0.5f) / df_cos(SKY_BODY_ARC_MAX * 0.5f);
    check_expect(check_near(c[1][0], half, 0.0001f), "a body wider than SKY_BODY_ARC_MAX was not clamped");

    /* The picture's room: 3 x 2 at its top-left, clear round it; refused when it does not fit. */
    check_expect(sky_body_pad(pic, 3, 2, room) && room[0] == 5 && room[2] == 7 && room[3] == 0
                 && room[SKY_BODY_SIDE] == 8 && room[SKY_BODY_SIDE + 2] == 9 && room[2 * SKY_BODY_SIDE] == 0,
                 "a body's picture was not put at its room's top-left with clear round it");
    check_expect(!sky_body_pad(pic, SKY_BODY_SIDE + 1, 1, room) && !sky_body_pad(pic, 0, 2, room),
                 "a body's picture that does not fit its room was taken");
    sky_body_pad(pic, 3, 2, room);
    for (i = 0; i < 256; i++) {
        pr[i] = (df_u8)i;
        pg[i] = (df_u8)i;
        pb[i] = (df_u8)i;
    }
    /* ARGB 1555 little-endian: bit 15, the high byte's top bit, is the texel kept. */
    check_expect(mip_build(room, SKY_BODY_SIDE, 1, 0, 0, pr, pg, pb, texels) == SKY_BODY_SIDE * SKY_BODY_SIDE * 2u
                 && (texels[1] & 0x80u) && !(texels[3 * 2 + 1] & 0x80u)
                 && !(texels[(SKY_BODY_SIDE + 1) * 2 + 1] & 0x80u),
                 "a body's room is not cut out round its picture and at its clear texels");
}

/*
 * Occlusion. Each case is a shape the old wall rectangles got wrong:
 * the model that has a pixel on the glass has to stay.
 */
/*
 * A stream's lights walked by its done slots (light_first, light_next;
 * Span.lfirst, lcount): six lights, two lit in two slots' ranges and the
 * rest dark as a stream's empty slots are. The walk visits the two in
 * order, and the light at a point is the whole array's to the bit.
 */
static void check_light_walk(void)
{
    enum { LIGHTS = 6, SPANS = 4 };
    Light lights[LIGHTS];
    Span spans[SPANS];
    Scene scene;
    LightWalk w;
    df_u32 by_spans;
    df_u32 whole;
    int seen[LIGHTS];
    int n;
    int i;

    mem_zero(lights, sizeof(lights));
    mem_zero(spans, sizeof(spans));
    mem_zero(&scene, sizeof(scene));
    lights[2].x = 0.0f;
    lights[2].radius = 100.0f;
    lights[2].rgb = 0xffc878u;
    lights[4] = lights[2];
    lights[4].x = 60.0f;
    spans[1].lfirst = 2;
    spans[1].lcount = 1;
    spans[3].lfirst = 4;
    spans[3].lcount = 1;
    scene.lights = lights;
    scene.nlights = LIGHTS;
    scene.spans = spans;
    scene.nspans = SPANS;
    scene.sprite_spans = 1;
    light_build(&scene);
    n = 0;
    for (i = light_first(&w); i >= 0 && n < LIGHTS; i = light_next(&w, i)) {
        seen[n++] = i;
    }
    by_spans = light_point_rgb(20.0f, 0.0f, 0.0f);
    scene.sprite_spans = 0;
    light_build(&scene);
    whole = light_point_rgb(20.0f, 0.0f, 0.0f);
    check_expect(n == 2 && seen[0] == 2 && seen[1] == 4, "a stream's light walk did not visit its done slots' lights in order");
    check_expect(by_spans == whole && whole != light_ambient_rgb(),
                 "the light at a point by a stream's slots is not the whole array's");
    light_build(0);
}

/*
 * A stream's water and movers by its done slots (Span.wfirst, wcount,
 * mfirst, mcount, ufirst, ucount): six rectangles, the empty ones
 * inverted as a stream's are, a door swinging in a slot's range and one
 * usable in another's. The water walk visits the two that hold water, in
 * order; the highest surface over a point is the whole array's; the door
 * steps; the usable walk finds the one usable.
 */
static void check_stream_walks(void)
{
    enum { RECTS = 6, SPANS = 4, MOVERS = 6, USABLES = 6 };
    Water water[RECTS];
    Mover movers[MOVERS];
    Usable usables[USABLES];
    Span spans[SPANS];
    Scene scene;
    SceneWalk w;
    float by_spans;
    float whole;
    int seen[RECTS];
    int n;
    int i;

    mem_zero(water, sizeof(water));
    mem_zero(movers, sizeof(movers));
    mem_zero(usables, sizeof(usables));
    mem_zero(spans, sizeof(spans));
    mem_zero(&scene, sizeof(scene));
    for (i = 0; i < RECTS; i++) {
        water[i].x0 = 1.0f;
        water[i].z0 = 1.0f;
    }
    water[2].x0 = 0.0f;
    water[2].x1 = 100.0f;
    water[2].z0 = 0.0f;
    water[2].z1 = 100.0f;
    water[2].y = 5.0f;
    water[4] = water[2];
    water[4].x0 = 50.0f;
    water[4].x1 = 150.0f;
    water[4].y = 8.0f;
    spans[1].wfirst = 2;
    spans[1].wcount = 1;
    spans[3].wfirst = 4;
    spans[3].wcount = 1;
    movers[3].state = MOVER_FORWARD;
    movers[3].secs = 1.0f;
    spans[2].mfirst = 3;
    spans[2].mcount = 1;
    scene.water = water;
    scene.nwater = RECTS;
    scene.movers = movers;
    scene.nmovers = MOVERS;
    usables[5].reach = 64.0f;
    spans[3].ufirst = 5;
    spans[3].ucount = 1;
    scene.usables = usables;
    scene.nusables = USABLES;
    scene.spans = spans;
    scene.nspans = SPANS;
    scene.sprite_spans = 1;
    n = 0;
    for (i = scene_water_first(&scene, &w); i >= 0 && n < RECTS; i = scene_water_next(&scene, &w, i)) {
        seen[n++] = i;
    }
    i = scene_usable_first(&scene, &w);
    check_expect(i == 5 && scene_usable_next(&scene, &w, i) < 0, "a stream's usable walk did not visit its done slots' usables alone");
    by_spans = 0.0f;
    whole = 0.0f;
    (void)scene_water_at(&scene, 60.0f, 50.0f, &by_spans, 0);
    mover_step(&scene, 0.5f);
    check_expect(movers[3].t > 0.4f && movers[3].t < 0.6f, "a door swinging in a stream's slot did not step");
    scene.sprite_spans = 0;
    (void)scene_water_at(&scene, 60.0f, 50.0f, &whole, 0);
    check_expect(n == 2 && seen[0] == 2 && seen[1] == 4, "a stream's water walk did not visit its done slots' water in order");
    check_expect(by_spans == whole && whole == water[4].y, "the water over a point by a stream's slots is not the whole array's");
}

/* Builds of the occlusion cells over frames: a frame built them when it wrote a face into them. */
static int occ_builds(const Scene *scene, const Camera *cam, int frames)
{
    int order[4];
    int builds;
    int faces;
    int f;

    builds = 0;
    for (f = 0; f < frames; f++) {
        (void)scene_visible_models(scene, cam, order, 4);
        scene_occ_stats(&faces, 0);
        builds += faces > 0;
    }
    return builds;
}

/*
 * The cells rest while they do not pay (docs/culling.md, When occlusion
 * does not pay): a wall with only a model in front of it writes its face
 * every frame and hides nothing, so after OCC_IDLE_FRAMES built frames they
 * are built one frame in OCC_PROBE; a model behind the wall makes the
 * next probe pay, and they build every frame again. A wake, or the
 * switch off, builds them at once.
 */
static void check_occlusion_rest(void)
{
    static const float wx[4] = {-100.0f, 100.0f, 100.0f, -100.0f};
    static const float wy[4] = {-50.0f, -50.0f, 50.0f, 50.0f};
    static const float wz[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    Mesh *wall;
    Mesh *dot;
    Instance models[2];
    Scene scene;
    Camera cam;
    int resting;
    int builds;

    wall = fan_mesh(wx, wy, wz, 4, 0.0f, 0.0f, -1.0f);
    dot = tri_mesh(-1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f);
    check_expect(wall && dot, "occlusion rest meshes were not allocated");
    if (!wall || !dot) {
        return;
    }
    mem_zero(&scene, sizeof(scene));
    scene.models = models;
    scene_set_limits(DF_FAR, 1);
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    place_at(&models[0], wall, 0.0f, 0.0f, 100.0f);
    place_at(&models[1], dot, 0.0f, 0.0f, 50.0f);
    scene.nmodels = 2;
    scene_occlude_wake();
    /* A frame is judged as the next one starts: the one after the last of them rests. */
    builds = occ_builds(&scene, &cam, OCC_IDLE_FRAMES + 1);
    scene_occ_pay(0, &resting);
    check_expect(builds == OCC_IDLE_FRAMES && resting, "cells that hid nothing did not rest");
    builds = occ_builds(&scene, &cam, 2 * OCC_PROBE);
    check_expect(builds == 2, "resting cells were not built one frame in a probe's");
    /* Behind the wall now: a triangle hidden for the one face written, which pays. */
    place_at(&models[1], dot, 0.0f, 0.0f, 300.0f);
    (void)occ_builds(&scene, &cam, OCC_PROBE);
    builds = occ_builds(&scene, &cam, OCC_IDLE_FRAMES);
    scene_occ_pay(0, &resting);
    check_expect(builds == OCC_IDLE_FRAMES && !resting, "cells that paid again did not build every frame");
    /* In front again: they rest, and a wake builds them at once. */
    place_at(&models[1], dot, 0.0f, 0.0f, 50.0f);
    (void)occ_builds(&scene, &cam, OCC_IDLE_FRAMES + 1);
    scene_occlude_wake();
    builds = occ_builds(&scene, &cam, OCC_PROBE - 1);
    check_expect(builds == OCC_PROBE - 1, "a wake did not build the cells every frame");
    scene_set_occlude_rest(0);
    builds = occ_builds(&scene, &cam, OCC_IDLE_FRAMES + OCC_PROBE);
    check_expect(builds == OCC_IDLE_FRAMES + OCC_PROBE, "occrest 0 still rested the cells");
    scene_set_occlude_rest(1);
    scene_occlude_wake();
}

static void check_occlusion(void)
{
    Mesh *dot;
    Mesh *tall;
    Instance models[4];
    Scene scene;
    Camera cam;
    int order[4];
    int n;

    dot = tri_mesh(-1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f);
    /* A post from y -60 to 200. Its center is low, its top is high. */
    tall = tri_mesh(-2.0f, -60.0f, 0.0f, 2.0f, -60.0f, 0.0f, 0.0f, 200.0f, 0.0f);
    check_expect(dot && tall, "occlusion meshes were not allocated");
    if (!dot || !tall) {
        return;
    }
    mem_zero(&scene, sizeof(scene));
    scene.models = models;
    scene_set_limits(DF_FAR, 1);
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

    /*
     * A wall down the right side of the street, x = 60, from z 10 to
     * 400. A post on the street at z 150 is in front of the far end of
     * the wall, though it is farther than the wall's nearest point. The
     * old test hid it. A post past the wall at z 200 goes.
     */
    {
        static const float wx[4] = {60.0f, 60.0f, 60.0f, 60.0f};
        static const float wy[4] = {-50.0f, -50.0f, 50.0f, 50.0f};
        static const float wz[4] = {10.0f, 400.0f, 400.0f, 10.0f};
        Mesh *side;

        side = fan_mesh(wx, wy, wz, 4, -1.0f, 0.0f, 0.0f);
        check_expect(side != 0, "side wall was not allocated");
        if (side) {
            place_at(&models[0], side, 0.0f, 0.0f, 0.0f);
            place_at(&models[1], dot, 50.0f, 0.0f, 150.0f);
            place_at(&models[2], dot, 120.0f, 0.0f, 200.0f);
            scene.nmodels = 3;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2 && order[0] == 0 && order[1] == 1,
                         "post in front of a wall seen at an angle was wrong");
        }
    }

    /*
     * Two panels of one facade, x -80..0 and 0..80, y -40..40, at z 100.
     * The post behind them has its center inside the facade and its top
     * above it. The old joined rectangle tested the center and hid it.
     * A small model behind the left panel goes.
     */
    {
        static const float lx[4] = {-80.0f, 0.0f, 0.0f, -80.0f};
        static const float rx[4] = {0.0f, 80.0f, 80.0f, 0.0f};
        static const float py[4] = {-40.0f, -40.0f, 40.0f, 40.0f};
        static const float pz[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        Mesh *left;
        Mesh *right;

        left = fan_mesh(lx, py, pz, 4, 0.0f, 0.0f, -1.0f);
        right = fan_mesh(rx, py, pz, 4, 0.0f, 0.0f, -1.0f);
        check_expect(left && right, "facade was not allocated");
        if (left && right) {
            place_at(&models[0], left, 0.0f, 0.0f, 100.0f);
            place_at(&models[1], right, 0.0f, 0.0f, 100.0f);
            place_at(&models[2], tall, 10.0f, 0.0f, 300.0f);
            place_at(&models[3], dot, -40.0f, 0.0f, 300.0f);
            scene.nmodels = 4;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 3 && order[2] == 2,
                         "post above the facade was dropped or the panel hid nothing");
            /*
             * The seam between the panels is x = 0, the edge of two
             * cells, so neither panel covers those cells alone. Cut
             * together they do, and a model straight behind the seam
             * goes.
             */
            place_at(&models[2], dot, 0.0f, 0.0f, 300.0f);
            scene.nmodels = 3;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2, "model behind the seam of two panels was kept");
        }
    }

    /*
     * The same panels a unit apart: four pixels of open glass, with
     * samples in it. The model behind the gap stays.
     */
    {
        static const float lx[4] = {-80.0f, -0.5f, -0.5f, -80.0f};
        static const float rx[4] = {0.5f, 80.0f, 80.0f, 0.5f};
        static const float py[4] = {-40.0f, -40.0f, 40.0f, 40.0f};
        static const float pz[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        Mesh *left;
        Mesh *right;

        left = fan_mesh(lx, py, pz, 4, 0.0f, 0.0f, -1.0f);
        right = fan_mesh(rx, py, pz, 4, 0.0f, 0.0f, -1.0f);
        check_expect(left && right, "split facade was not allocated");
        if (left && right) {
            place_at(&models[0], left, 0.0f, 0.0f, 100.0f);
            place_at(&models[1], right, 0.0f, 0.0f, 100.0f);
            place_at(&models[2], dot, 0.0f, 0.0f, 300.0f);
            scene.nmodels = 3;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 3, "model seen through a gap between panels was dropped");
        }
    }

    /*
     * A wall at z 100 standing on a floor at y -50 that ends at the
     * wall. Their edge is one line on the glass, and every cell along
     * it is part wall, part floor. A model behind that line goes.
     */
    {
        static const float wx[4] = {-100.0f, 100.0f, 100.0f, -100.0f};
        static const float wy[4] = {-50.0f, -50.0f, 50.0f, 50.0f};
        static const float wz[4] = {100.0f, 100.0f, 100.0f, 100.0f};
        static const float fx[4] = {-100.0f, -100.0f, 100.0f, 100.0f};
        static const float fy[4] = {-50.0f, -50.0f, -50.0f, -50.0f};
        static const float fz[4] = {0.0f, 100.0f, 100.0f, 0.0f};
        Mesh *wall;
        Mesh *floor;

        wall = fan_mesh(wx, wy, wz, 4, 0.0f, 0.0f, -1.0f);
        floor = fan_mesh(fx, fy, fz, 4, 0.0f, 1.0f, 0.0f);
        check_expect(wall && floor, "wall and floor were not allocated");
        if (wall && floor) {
            place_at(&models[0], wall, 0.0f, 0.0f, 0.0f);
            place_at(&models[1], floor, 0.0f, 0.0f, 0.0f);
            /* y -150 at z 300 is on the line y -50 at z 100 from the eye. */
            place_at(&models[2], dot, 0.0f, -150.0f, 300.0f);
            scene.nmodels = 3;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2, "model behind the edge of a wall and its floor was kept");
        }
    }

    /*
     * An L: the fan of a plane with a notch at the top right. Its
     * outline is not convex, and a cell filled from it could sit in
     * the notch, so the plane is not a cover at all. A model seen
     * through the notch stays.
     */
    {
        static const float lx[6] = {-40.0f, 40.0f, 40.0f, 0.0f, 0.0f, -40.0f};
        static const float ly[6] = {-40.0f, -40.0f, 0.0f, 0.0f, 40.0f, 40.0f};
        static const float lz[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        Mesh *ell;

        ell = fan_mesh(lx, ly, lz, 6, 0.0f, 0.0f, -1.0f);
        check_expect(ell != 0, "notched plane was not allocated");
        if (ell) {
            place_at(&models[0], ell, 0.0f, 0.0f, 100.0f);
            place_at(&models[1], dot, 20.0f, 20.0f, 300.0f);
            scene.nmodels = 2;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2, "model seen through the notch was dropped");
        }
    }

    /* A plane with no texture is never drawn, so it hides nothing. */
    {
        Mesh *bare;

        bare = wall_mesh(40.0f);
        check_expect(bare != 0, "bare wall was not allocated");
        if (bare) {
            bare->id = 1;
            bare->tris[0].slot = 0xffff;
            bare->tris[1].slot = 0xffff;
            place_at(&models[0], bare, 0.0f, 0.0f, 100.0f);
            place_at(&models[1], dot, 0.0f, 0.0f, 300.0f);
            scene.nmodels = 2;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2, "untextured wall hid a model");
        }
    }

    /*
     * Looking down at a floor, y -50. A model under it goes, a model
     * standing on it stays. The old test skipped floors entirely.
     */
    {
        static const float fx[4] = {-400.0f, 400.0f, 400.0f, -400.0f};
        static const float fy[4] = {-50.0f, -50.0f, -50.0f, -50.0f};
        static const float fz[4] = {0.0f, 0.0f, 600.0f, 600.0f};
        Mesh *floor;

        floor = fan_mesh(fx, fy, fz, 4, 0.0f, 1.0f, 0.0f);
        check_expect(floor != 0, "floor was not allocated");
        if (floor) {
            camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, -0.8f);
            place_at(&models[0], floor, 0.0f, 0.0f, 0.0f);
            place_at(&models[1], dot, 0.0f, -150.0f, 150.0f);
            place_at(&models[2], dot, 0.0f, -40.0f, 45.0f);
            scene.nmodels = 3;
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 2 && order[0] == 0 && order[1] == 2,
                         "floor did not hide the model under it");
            /* Occlusion off keeps the frustum and lists all three. */
            scene_set_occlude(0);
            n = scene_visible_models(&scene, &cam, order, 4);
            check_expect(n == 3, "occlude off still hid the model under the floor");
            scene_set_occlude(1);
            camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        }
    }
}

static void check_loader(void)
{
    int flag;

    flag = 0;
    check_expect(loader_register("probe", probe_load), "probe loader was not registered");
    check_expect(loader_call("probe", "x", 0, 0, &flag) && flag == 1 && probe_hits == 1,
                 "probe loader did not run");
    check_expect(!loader_call("missing", 0, 0, 0, 0), "unknown loader returned success");
}

static void check_vfs(void)
{
    char root[64];

    vfs_mount("engine-mount");
    vfs_root(root, (int)sizeof(root));
    check_expect(root[0] == 'e' && root[6] == '-' && root[12] == 0,
                 "vfs mount did not keep the root string");
}

/*
 * A game's data folder beside the program: made, made again, written,
 * read back, and a file where a folder is asked for. The root need not
 * exist; build/ is the folder beside it.
 */
static void check_beside(void)
{
    char was[260];
    static const df_u8 bytes[5] = { 'C', 'A', 'L', 'E', 7 };
    df_u8 *got;
    df_u32 n;

    vfs_root(was, (int)sizeof(was));
    vfs_mount("build/ARENA2");
    check_expect(fs_make_dir("fsbeside"), "fs_make_dir did not make the folder");
    check_expect(fs_make_dir("fsbeside"), "fs_make_dir failed on a folder already there");
    check_expect(fs_create("fsbeside\\T.DAT") && fs_append(bytes, 5), "no file in the new folder");
    fs_finish();
    n = 0;
    got = vfs_read_beside("fsbeside\\T.DAT", &n);
    check_expect(got && n == 5 && got[3] == 'E' && got[4] == 7,
                 "vfs_read_beside did not read back what was written");
    check_expect(!fs_make_dir("fsbeside\\T.DAT"), "fs_make_dir took a file for a folder");
    check_expect(!vfs_read_beside("fsbeside\\NONE.DAT", &n), "read a file that is not there");
    vfs_mount(was);
}

/* fs_list's callback: counts, and notes whether "Anna Smith" was seen as a folder and S0001.SAV as a file. */
typedef struct ListSeen {
    int n;
    int folder;
    int file;
    int old;
} ListSeen;

static void list_seen(const char *name, int is_dir, void *ctx)
{
    ListSeen *s;

    s = (ListSeen *)ctx;
    s->n++;
    s->folder |= is_dir && df_eq(name, "Anna Smith");
    s->file |= !is_dir && df_eq(name, "S0001.SAV");
    s->old |= df_eq(name, "S0001.SAV.OLD");
}

/*
 * A game's saves beside the program (a save screen's files): folders two
 * deep, a file written under its own name and moved over the real one,
 * the old one never lost and its ".OLD" gone after, a listing, a partial
 * read, deletes, an empty folder removed and a full one kept, names that
 * would leave the folder refused, the local time.
 */
static void check_beside_saves(void)
{
    char was[260];
    static const df_u8 one[3] = { 'o', 'n', 'e' };
    static const df_u8 two[5] = { 't', 'w', 'o', '!', '!' };
    ListSeen seen;
    FsFile *f;
    FsTime now;
    df_u8 got[8];
    df_u8 *all;
    df_u32 n;

    vfs_root(was, (int)sizeof(was));
    vfs_mount("build/ARENA2");
    /* What a run before may have left. */
    fs_delete("fssaves\\Anna Smith\\S0001.SAV");
    fs_delete("fssaves\\Anna Smith\\S0001.TMP");
    fs_delete("fssaves\\Anna Smith\\S0001.SAV.OLD");
    fs_remove_dir("fssaves\\Anna Smith");
    fs_remove_dir("fssaves");
    check_expect(!fs_exists("fssaves") && fs_make_dirs("fssaves\\Anna Smith") && fs_exists("fssaves\\Anna Smith"),
                 "fs_make_dirs did not make two folders deep");
    check_expect(fs_make_dirs("fssaves\\Anna Smith"), "fs_make_dirs failed on folders already there");
    check_expect(fs_create("fssaves\\Anna Smith\\S0001.SAV") && fs_append(one, 3), "no file two folders deep");
    fs_finish();
    /* Written under a name of its own, then moved over the real one. */
    check_expect(fs_create("fssaves\\Anna Smith\\S0001.TMP") && fs_append(two, 5), "no temporary file");
    fs_finish();
    check_expect(fs_move("fssaves\\Anna Smith\\S0001.TMP", "fssaves\\Anna Smith\\S0001.SAV"),
                 "fs_move did not replace the file there");
    all = vfs_read_beside("fssaves\\Anna Smith\\S0001.SAV", &n);
    check_expect(all && n == 5 && all[0] == 't' && !fs_exists("fssaves\\Anna Smith\\S0001.TMP")
                 && !fs_exists("fssaves\\Anna Smith\\S0001.SAV.OLD"),
                 "the moved file was not the new one, or left its temporary or .OLD behind");
    /* A move from nothing changes nothing; a stale .OLD from a crash is dropped by the next move. */
    check_expect(!fs_move("fssaves\\Anna Smith\\NONE.TMP", "fssaves\\Anna Smith\\S0001.SAV")
                 && fs_exists("fssaves\\Anna Smith\\S0001.SAV"), "a move from nothing lost the file");
    check_expect(fs_create("fssaves\\Anna Smith\\S0001.SAV.OLD") && fs_append(one, 3), "no stale .OLD");
    fs_finish();
    check_expect(fs_create("fssaves\\Anna Smith\\S0001.TMP") && fs_append(one, 3), "no second temporary");
    fs_finish();
    check_expect(fs_move("fssaves\\Anna Smith\\S0001.TMP", "fssaves\\Anna Smith\\S0001.SAV")
                 && !fs_exists("fssaves\\Anna Smith\\S0001.SAV.OLD"), "a stale .OLD stopped the move or stayed");
    /* The listing: the folder in its parent, the file in it, nothing in a folder that is not there. */
    mem_zero(&seen, sizeof(seen));
    check_expect(fs_list("fssaves", list_seen, &seen) == 1 && seen.folder, "the character's folder was not listed");
    mem_zero(&seen, sizeof(seen));
    check_expect(fs_list("fssaves\\Anna Smith", list_seen, &seen) == 1 && seen.file && !seen.old,
                 "the save was not listed alone");
    mem_zero(&seen, sizeof(seen));
    check_expect(fs_list("fssaves\\Nobody", list_seen, &seen) == 0 && seen.n == 0,
                 "a folder that is not there listed something");
    /* Only its first bytes, as a save list reads each save's head. */
    f = fs_open_beside("fssaves\\Anna Smith\\S0001.SAV");
    check_expect(f && fs_size(f) == 3 && fs_read_at(f, 1, got, 2) && got[0] == 'n' && got[1] == 'e',
                 "a partial read of a file beside the program failed");
    fs_close(f);
    /* Names that would leave the folder. */
    check_expect(!fs_create("..\\escape.txt") && !fs_create("fssaves\\..\\..\\escape.txt")
                 && !fs_create("\\escape.txt") && !fs_create("C:\\escape.txt") && !fs_exists("/etc")
                 && !fs_make_dirs("fssaves\\..\\..\\up") && !fs_list("..", list_seen, &seen),
                 "a name outside the program's folder was taken");
    /* A full folder stays; a folder is not a file to delete; then all gone, twice. */
    check_expect(!fs_remove_dir("fssaves\\Anna Smith") && fs_exists("fssaves\\Anna Smith"),
                 "a folder with a save in it was removed");
    check_expect(!fs_delete("fssaves\\Anna Smith"), "fs_delete took a folder");
    check_expect(fs_delete("fssaves\\Anna Smith\\S0001.SAV") && !fs_exists("fssaves\\Anna Smith\\S0001.SAV")
                 && fs_delete("fssaves\\Anna Smith\\S0001.SAV"), "a deleted save was there, or a second delete failed");
    check_expect(fs_remove_dir("fssaves\\Anna Smith") && fs_remove_dir("fssaves") && !fs_exists("fssaves")
                 && fs_remove_dir("fssaves"), "the empty folders were not removed");
    fs_local_time(&now);
    check_expect(now.year >= 2000 && now.month >= 1 && now.month <= 12 && now.day >= 1 && now.day <= 31
                 && now.hour >= 0 && now.hour <= 23 && now.minute >= 0 && now.minute <= 59
                 && now.second >= 0 && now.second <= 60, "the local time is out of range");
    vfs_mount(was);
}

/*
 * Writes that can fail, as a save game's do: a good file finishes with 1
 * and is all there; a drive with no room (/dev/full under the file's
 * name) is FS_ERR_DISK_FULL at the write, and a finish that fails says so
 * and leaves the file; a write cut short (the process's file size limit)
 * is FS_ERR_DISK_FULL; a folder not to be written in is FS_ERR_ACCESS, at
 * a create or a move; free bytes are told; a file past 2 GB opens and
 * reads at its end.
 */
static void check_fs_writes(void)
{
    static df_u8 block[5000];
    static const df_u8 mark[4] = {'E', 'N', 'D', '!'};
    /* 2.5 GB: past what a signed offset reaches, short of FAT32's 4 GB. */
    const df_u32 big = 0xa0000000u;
    char was[260];
    char path[260];
    df_u8 got[4];
    df_u32 free_bytes;
    df_u32 n;
    df_u8 *all;
    FsFile *f;
    int i;

    for (i = 0; i < 5000; i++) {
        block[i] = (df_u8)i;
    }
    vfs_root(was, (int)sizeof(was));
    vfs_mount("build/ARENA2");
    /* What a run before may have left. */
    fs_delete("fswrite\\GOOD.DAT");
    fs_delete("fswrite\\NEW.TMP");
    fs_delete("fswrite\\FULL.DAT");
    fs_delete("fswrite\\PART.DAT");
    fs_delete("fswrite\\BIG.DAT");
    if (fs_beside(path, (int)sizeof(path), "fswrite\\locked")) {
        chmod(path, 0755);
    }
    fs_remove_dir("fswrite\\locked");
    check_expect(fs_make_dirs("fswrite"), "no folder for the write tests");

    /* A good file: 1 at the finish, nothing wrong, all of it there. */
    check_expect(fs_create("fswrite\\GOOD.DAT") && fs_last_error() == FS_ERR_NONE && fs_append(block, 5000)
                 && fs_finish() == 1 && fs_last_error() == FS_ERR_NONE, "a good file did not finish with 1");
    all = vfs_read_beside("fswrite\\GOOD.DAT", &n);
    check_expect(all && n == 5000 && all[4999] == (df_u8)4999, "a finished file was not all there");
    check_expect(!fs_finish() && fs_last_error() == FS_ERR_OTHER && !fs_append(block, 1)
                 && fs_last_error() == FS_ERR_OTHER, "a finish or a write with no file open was taken");
    check_expect(fs_free_bytes("fswrite\\GOOD.DAT", &free_bytes) && free_bytes > 0
                 && fs_free_bytes("fswrite\\not\\made\\yet.sav", &free_bytes)
                 && !fs_free_bytes("..\\up.sav", &free_bytes),
                 "free bytes were not told, for a name not there yet too, or a name outside was taken");

    /* No room: /dev/full under the file's name. Its flush (fsync) fails too, and the file is left. */
    if (fs_beside(path, (int)sizeof(path), "fswrite\\FULL.DAT") && access("/dev/full", W_OK) == 0
        && symlink("/dev/full", path) == 0) {
        check_expect(fs_create("fswrite\\FULL.DAT") && !fs_append(block, 5000)
                     && fs_last_error() == FS_ERR_DISK_FULL, "a write to a full drive was not FS_ERR_DISK_FULL");
        check_expect(!fs_finish() && fs_last_error() != FS_ERR_NONE && fs_exists("fswrite\\FULL.DAT"),
                     "a finish that failed said it worked, or took the file away");
        check_expect(fs_delete("fswrite\\FULL.DAT"), "the file a failed finish left could not be deleted");
    } else {
        printf("fs: no /dev/full here, the full drive is not tried\n");
    }

    /* Cut short: past the process's file size limit a write stops short, then fails (EFBIG, no SIGXFSZ). */
    {
        struct rlimit lim;
        struct rlimit lim_was;
        void (*sig_was)(int);
        int ok;

        if (getrlimit(RLIMIT_FSIZE, &lim_was) == 0) {
            lim = lim_was;
            lim.rlim_cur = 1000;
            check_expect(fs_create("fswrite\\PART.DAT"), "no file for the write cut short");
            sig_was = signal(SIGXFSZ, SIG_IGN);
            setrlimit(RLIMIT_FSIZE, &lim);
            ok = fs_append(block, 5000);
            setrlimit(RLIMIT_FSIZE, &lim_was);
            signal(SIGXFSZ, sig_was);
            check_expect(!ok && fs_last_error() == FS_ERR_DISK_FULL, "a write cut short was not FS_ERR_DISK_FULL");
            check_expect(fs_finish() == 1 && fs_delete("fswrite\\PART.DAT"),
                         "the file cut short did not close, or could not be deleted");
        }
    }

    /* Moves: from nothing an other; a good one nothing wrong. */
    check_expect(!fs_move("fswrite\\NONE.TMP", "fswrite\\GOOD.DAT") && fs_last_error() == FS_ERR_OTHER,
                 "a move from nothing was not an other");
    check_expect(fs_create("fswrite\\NEW.TMP") && fs_append(block, 10) && fs_finish()
                 && fs_move("fswrite\\NEW.TMP", "fswrite\\GOOD.DAT") && fs_last_error() == FS_ERR_NONE,
                 "a good move did not say so");
    /* A folder not to be written in: a create and a move into it are FS_ERR_ACCESS. Root writes anywhere. */
    if (geteuid() != 0 && fs_make_dirs("fswrite\\locked") && fs_beside(path, (int)sizeof(path), "fswrite\\locked")
        && chmod(path, 0555) == 0) {
        check_expect(!fs_create("fswrite\\locked\\X.DAT") && fs_last_error() == FS_ERR_ACCESS,
                     "a create in a folder not to be written in was not FS_ERR_ACCESS");
        check_expect(!fs_move("fswrite\\GOOD.DAT", "fswrite\\locked\\GOOD.DAT") && fs_last_error() == FS_ERR_ACCESS
                     && fs_exists("fswrite\\GOOD.DAT"), "a move into a folder not to be written in was not FS_ERR_ACCESS");
        chmod(path, 0755);
    }
    fs_remove_dir("fswrite\\locked");

    /* Past 2 GB: a sparse file opens, says its size and reads at its end. */
    if (fs_beside(path, (int)sizeof(path), "fswrite\\BIG.DAT")) {
        struct stat st;
        int fd;
        int made;

        fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        made = fd >= 0 && ftruncate(fd, (off_t)big) == 0 && pwrite(fd, mark, 4, (off_t)big - 4) == 4
            && fstat(fd, &st) == 0 && st.st_blocks < 2048;
        if (fd >= 0) {
            close(fd);
        }
        if (made) {
            f = fs_open_beside("fswrite\\BIG.DAT");
            check_expect(f && fs_size(f) == big && fs_read_at(f, big - 4, got, 4) && memcmp(got, mark, 4) == 0,
                         "a file past 2 GB did not open, or did not read at its end");
            fs_close(f);
        } else {
            printf("fs: no sparse file here, past 2 GB is not tried\n");
        }
        fs_delete("fswrite\\BIG.DAT");
    }
    fs_delete("fswrite\\GOOD.DAT");
    check_expect(fs_remove_dir("fswrite"), "the write tests left something behind");
    printf("fs: a checked finish, a full drive, a write cut short and a locked folder say why; %u MB free; 2.5 GB read\n",
           (unsigned)(free_bytes >> 20));
    vfs_mount(was);
}

/*
 * The screen's pictures on a fake card: the tiles a Daggerfall screen
 * is cut in, the quads a draw sends, a shared palette, a cutout's clear
 * texels, a room too small and then big enough, and the room given back.
 */
static df_u32 g_pc_next;
static int g_pc_uploads;
static int g_pc_quads;
static int g_pc_pal;
static int g_pc_bad;
static float g_pc_area;
static float g_pc_x0, g_pc_y0, g_pc_x1, g_pc_y1;
static df_u8 g_pc_texel[4];
static int g_pc_how;
static df_u32 g_pc_entry[256];

static df_u32 pc_bytes(int side, int wide)
{
    return (df_u32)side * (df_u32)side * (wide ? 2u : 1u);
}

/* The format of the last tile sent (PIC_FMT_P8, _1555, _565). */
static int g_pc_format;

/* The last P_8 tile sent, whole, and its side: what pic_update cut past a picture's edge. */
static df_u8 g_pc_tile[PIC_TILE_MAX * PIC_TILE_MAX];
static int g_pc_side;

static int pc_upload(const df_u8 *texels, int side, int format, df_u32 addr, df_u32 *handle)
{
    (void)addr;
    g_pc_format = format;
    g_pc_uploads++;
    g_pc_texel[0] = texels[0];
    g_pc_texel[1] = texels[1];
    if (format == PIC_FMT_P8) {
        mem_copy(g_pc_tile, texels, (df_u32)side * (df_u32)side);
        g_pc_side = side;
    }
    *handle = g_pc_next++;
    return 1;
}

static void pc_release(df_u32 handle)
{
    (void)handle;
    g_pc_uploads--;
}

static void pc_begin(int how, int alpha)
{
    (void)alpha;
    g_pc_how = how;
    g_pc_quads = 0;
    g_pc_pal = -1;
    g_pc_area = 0.0f;
    g_pc_x0 = 1e9f;
    g_pc_y0 = -1e9f;
    g_pc_x1 = -1e9f;
    g_pc_y1 = 1e9f;
}

static void pc_palette(int id, const df_u32 *table)
{
    int i;

    g_pc_pal = id;
    for (i = 0; i < 256; i++) {
        g_pc_entry[i] = table[i];
    }
}

static void pc_quad(df_u32 handle, float x0, float y0, float x1, float y1,
                    float s0, float t0, float s1, float t1)
{
    (void)handle;
    g_pc_quads++;
    g_pc_area += (x1 - x0) * (y0 - y1);
    g_pc_x0 = x0 < g_pc_x0 ? x0 : g_pc_x0;
    g_pc_x1 = x1 > g_pc_x1 ? x1 : g_pc_x1;
    g_pc_y0 = y0 > g_pc_y0 ? y0 : g_pc_y0;
    g_pc_y1 = y1 < g_pc_y1 ? y1 : g_pc_y1;
    if (s0 < 0.0f || t0 < 0.0f || s1 > 256.0f || t1 > 256.0f || s1 <= s0 || t1 <= t0) {
        g_pc_bad++;
    }
}

static void pc_end(void)
{
}

static void check_pictures(void)
{
    /* A card with the chroma key: cutouts go as P_8 under a keyed palette. */
    static PicOps ops = {
        pc_bytes, pc_upload, pc_release, pc_begin, pc_palette, pc_quad, pc_end, 1
    };
    /* 320 x 200, and 256 x 256 read from the same bytes. */
    static df_u8 screen[256 * 256];
    static df_u8 rgb[768];
    df_u8 sprite[40 * 30];
    int a;
    int b;
    int c;
    int pics;
    int on;
    df_u32 used;
    df_u32 room;
    int i;

    for (i = 0; i < 256 * 256; i++) {
        screen[i] = (df_u8)(i & 0xff);
    }
    for (i = 0; i < 768; i++) {
        rgb[i] = (df_u8)i;
    }
    for (i = 0; i < 40 * 30; i++) {
        sprite[i] = (df_u8)(i % 7 == 0 ? 0 : 9);
    }
    g_pc_next = 1;
    pic_begin(4096, 4096 + 256u * 1024u, &ops);
    /* 320 x 200: 2 of 128, 2 + 5 of 64, 20 of 16 for the last 8 rows; 66560 bytes, not 128 KB. */
    a = pic_load(screen, 320, 200, rgb, 0);
    pic_stats(&pics, &on, &used, &room);
    check_expect(a && pics == 1 && on == 29 && used == 66560u && room == 256u * 1024u,
                 "a 320 x 200 screen was not cut in its 29 tiles");
    pic_draw(a, 0, 440, 640, 400);
    check_expect(g_pc_quads == 29 && g_pc_bad == 0 && g_pc_pal >= 0
                 && check_near(g_pc_area, 640.0f * 400.0f, 1.0f)
                 && check_near(g_pc_x0, 0.0f, 0.01f) && check_near(g_pc_x1, 640.0f, 0.01f)
                 && check_near(g_pc_y0, 440.0f, 0.01f) && check_near(g_pc_y1, 40.0f, 0.01f),
                 "the screen did not cover its 640 x 400 exactly");
    /*
     * pic_update: one pixel changed is one tile sent again (the 64 at
     * 256, 0 holds pixel 256, 0), into the same count of tiles on the
     * card; the same pixels again send nothing.
     */
    {
        static df_u8 upd[320 * 200];
        df_u32 next;
        int on_was;

        mem_copy(upd, screen, sizeof(upd));
        upd[256] = 0x77;
        on_was = on;
        next = g_pc_next;
        check_expect(pic_update(a, upd) == 1 && g_pc_next == next + 1 && g_pc_texel[0] == 0x77,
                     "a pixel changed did not send its one tile again");
        pic_stats(&pics, &on, &used, &room);
        check_expect(on == on_was && used == 66560u && g_pc_uploads == on, "pic_update changed the card's room");
        next = g_pc_next;
        check_expect(pic_update(a, upd) == 0 && g_pc_next == next, "the same pixels were sent again");
        upd[199 * 320 + 5] = 0x55;
        upd[199 * 320 + 300] = 0x55;
        check_expect(pic_update(a, upd) == 2, "two pixels in two of the bottom strip's tiles did not send two");
        /*
         * Only the inside of a tile is compared with the pixels. The bottom
         * strip's 16 x 16 at 0, 192 holds rows 200..207 past the picture, the
         * last row again: a pixel of row 199 changed is that tile sent again,
         * cut whole, its padding under the pixel the new value with it.
         */
        upd[199 * 320] = 0x66;
        check_expect(pic_update(a, upd) == 1 && g_pc_side == PIC_TILE_MIN
                     && g_pc_tile[(PIC_TILE_MIN / 2 - 1) * PIC_TILE_MIN] == 0x66
                     && g_pc_tile[(PIC_TILE_MIN - 1) * PIC_TILE_MIN] == 0x66
                     && g_pc_tile[(PIC_TILE_MIN - 1) * PIC_TILE_MIN + 5] == 0x55,
                     "a pixel on the picture's last row did not cut its tile's padding again");
        check_expect(pic_update(a, upd) == 0, "a tile padded past the picture was sent again unchanged");
        check_expect(pic_update(PIC_MAX + 1, upd) == -1 && pic_update(a, 0) == -1, "a bad pic_update was taken");
        pic_update(a, screen);
    }
    /*
     * pic_set_palette, a movie's colours: the table alone changes, under a
     * new key so the card sends it again, nothing is uploaded, and
     * pic_update goes on working. Pictures sharing a slot part when one
     * changes and share again when their colours meet.
     */
    {
        static df_u8 rgb2[768];
        static df_u8 upd[320 * 200];
        df_u32 next;
        int key;
        int key_b;

        for (i = 0; i < 768; i++) {
            rgb2[i] = (df_u8)(255 - (i & 0xff));
        }
        pic_draw(a, 0, 440, 640, 400);
        key = g_pc_pal;
        next = g_pc_next;
        check_expect(pic_set_palette(a, rgb2) == 0 && g_pc_next == next, "a new palette uploaded tiles");
        pic_draw(a, 0, 440, 640, 400);
        check_expect(g_pc_pal >= 0 && g_pc_pal != key && g_pc_entry[1] == 0xfcfbfau && g_pc_quads == 29,
                     "a new palette was not drawn under a new key");
        key = g_pc_pal;
        check_expect(pic_set_palette(a, rgb2) == 0, "the same palette again was refused");
        pic_draw(a, 0, 440, 640, 400);
        check_expect(g_pc_pal == key, "the same palette again took a new key");
        mem_copy(upd, screen, sizeof(upd));
        upd[256] = 0x77;
        check_expect(pic_update(a, upd) == 1, "pic_update did not work after a new palette");
        pic_update(a, screen);
        b = pic_load(screen, 64, 64, rgb2, 0);
        pic_draw(b, 0, 64, 64, 64);
        check_expect(b && g_pc_pal == key, "a picture under the same colours did not share the slot");
        check_expect(pic_set_palette(a, rgb) == 0, "a shared slot's picture could not change its palette");
        pic_draw(b, 0, 64, 64, 64);
        key_b = g_pc_pal;
        check_expect(key_b == key && g_pc_entry[1] == 0xfcfbfau, "the picture left in the slot lost its colours");
        pic_draw(a, 0, 440, 640, 400);
        check_expect(g_pc_pal != key_b && g_pc_entry[1] == 0x030405u, "the picture that changed kept the shared slot");
        key = g_pc_pal;
        pic_set_palette(b, rgb);
        pic_draw(b, 0, 64, 64, 64);
        check_expect(g_pc_pal == key, "two pictures whose colours met again did not share a slot");
        pic_free(b);
        check_expect(pic_set_palette(PIC_MAX + 1, rgb) == -1 && pic_set_palette(a, 0) == -1,
                     "a bad pic_set_palette was taken");
    }
    /* A part: 30 x 40 at 10, 20, into 60 x 80 at 100, 300. */
    pic_draw_part(a, 10, 20, 30, 40, 100, 300, 60, 80, 128);
    check_expect(g_pc_bad == 0 && check_near(g_pc_area, 60.0f * 80.0f, 0.1f)
                 && check_near(g_pc_x0, 100.0f, 0.01f) && check_near(g_pc_x1, 160.0f, 0.01f)
                 && check_near(g_pc_y0, 300.0f, 0.01f) && check_near(g_pc_y1, 220.0f, 0.01f),
                 "a part of the screen did not land on its rectangle");
    /* The same palette is the same slot. */
    b = pic_load(screen, 64, 64, rgb, 0);
    c = g_pc_pal;
    pic_draw(b, 0, 64, 64, 64);
    check_expect(b && g_pc_pal == c && g_pc_quads == 1, "a second picture under one palette took another");
    pic_free(b);
    /*
     * A cutout on a keyed card: P_8, a byte a texel, drawn keyed under its
     * own palette, entry 0 the key and an entry that was magenta (index
     * 255's 0xfd00fe here, 565's magenta) nudged off it.
     */
    rgb[255 * 3] = 0xfd;
    rgb[255 * 3 + 1] = 0x00;
    rgb[255 * 3 + 2] = 0xfe;
    {
        df_u32 keyed_bytes;

        b = pic_load(sprite, 40, 30, rgb, 1);
        pic_stats(&pics, &on, &used, &room);
        keyed_bytes = used - 66560u;
        pic_draw(b, 0, 30, 40, 30);
        check_expect(b && g_pc_how == PIC_KEYED && g_pc_pal >= 0 && g_pc_pal != c
                     && g_pc_entry[0] == PIC_KEY && g_pc_entry[255] != PIC_KEY
                     && ((g_pc_entry[255] >> 8) & 0xffu) >= 4u && g_pc_entry[9] == 0x1b1c1du
                     && g_pc_bad == 0 && check_near(g_pc_area, 40.0f * 30.0f, 0.1f),
                     "a cutout on a keyed card was not drawn keyed under its own palette, whole");
        /*
         * A cutout's padding is clear, not compared: the same pixels send
         * nothing, and its last pixel (39, 29, in the 16 x 16 at 32, 16)
         * changed sends that tile, the texels past the picture still 0.
         */
        check_expect(pic_update(b, sprite) == 0, "a cutout's unchanged pixels were sent again");
        sprite[29 * 40 + 39] = 5;
        check_expect(pic_update(b, sprite) == 1 && g_pc_side == PIC_TILE_MIN
                     && g_pc_tile[13 * PIC_TILE_MIN + 7] == 5 && g_pc_tile[13 * PIC_TILE_MIN + 8] == 0
                     && g_pc_tile[14 * PIC_TILE_MIN + 7] == 0,
                     "a cutout's last pixel did not go up with clear padding round it");
        sprite[29 * 40 + 39] = 9;
        pic_update(b, sprite);
        pic_free(b);
        /* The same on a card with no key: 1555, twice the bytes, alpha-tested, no palette. */
        ops.chroma = 0;
        pic_begin(4096, 4096 + 256u * 1024u, &ops);
        b = pic_load(sprite, 40, 30, rgb, 1);
        pic_stats(&pics, &on, &used, &room);
        g_pc_pal = -1;
        pic_draw(b, 0, 30, 40, 30);
        check_expect(b && used - 66560u == 2u * keyed_bytes && g_pc_how == PIC_ALPHA && g_pc_pal == -1,
                     "a cutout on a card with no key did not go as 1555, alpha-tested");
        /* Its colours are in its texels: a new palette widens and sends each of its tiles again. */
        {
            static df_u8 rgb3[768];
            df_u32 next;
            int on_b;
            int sent;

            for (i = 0; i < 768; i++) {
                rgb3[i] = (df_u8)(i / 3);
            }
            on_b = on;
            pic_free(b);
            pic_stats(&pics, &on, &used, &room);
            on_b -= on;
            b = pic_load(sprite, 40, 30, rgb, 1);
            next = g_pc_next;
            sent = pic_set_palette(b, rgb3);
            pic_stats(&pics, &on, &used, &room);
            check_expect(sent == on_b && g_pc_next == next + (df_u32)on_b && g_pc_format == PIC_FMT_1555
                         && used - 66560u == 2u * keyed_bytes,
                         "a new palette on a 1555 cutout did not send its tiles again in their room");
        }
        pic_free(b);
        ops.chroma = 1;
        pic_begin(4096, 4096 + 256u * 1024u, &ops);
        /* Each pic_begin sent the screen again on a new card: the fake counts what is on it now. */
        pic_stats(&pics, &on, &used, &room);
        g_pc_uploads = on;
    }
    rgb[255 * 3] = (df_u8)(255 * 3);
    rgb[255 * 3 + 1] = (df_u8)(255 * 3 + 1);
    rgb[255 * 3 + 2] = (df_u8)(255 * 3 + 2);
    pic_free(a);
    pic_stats(&pics, &on, &used, &room);
    check_expect(pics == 0 && on == 0 && used == 0 && g_pc_uploads == 0,
                 "freed pictures left tiles on the card");
    /* A room too small: kept, not drawn; the next place's room takes it. */
    pic_begin(0, 32u * 1024u, &ops);
    a = pic_load(screen, 320, 200, rgb, 0);
    g_pc_quads = 0;
    pic_draw(a, 0, 440, 640, 400);
    check_expect(a && g_pc_quads == 0, "a picture short of room was drawn with holes");
    pic_begin(0, 128u * 1024u, &ops);
    pic_draw(a, 0, 440, 640, 400);
    check_expect(g_pc_quads == 29, "the next place's room did not take the picture");
    /*
     * Given back and joined: in 140 KB, two screens, then the first
     * freed; a 256 x 256 tile (64 KB) fits only where its 29 tiles, the
     * largest 16 KB, have joined into one.
     */
    pic_free(a);
    pic_begin(0, 140u * 1024u, &ops);
    a = pic_load(screen, 320, 200, rgb, 0);
    b = pic_load(screen, 320, 200, rgb, 0);
    pic_stats(&pics, &on, &used, &room);
    check_expect(a && b && on == 58 && used == 2u * 66560u, "two screens did not fit in 140 KB");
    pic_free(a);
    a = pic_load(screen, 256, 256, rgb, 0);
    pic_stats(&pics, &on, &used, &room);
    check_expect(a && on == 30 && used == 66560u + 65536u, "the room did not join what was freed");
    pic_free(a);
    pic_free(b);
    /* A clear texel: index 0 on a keyed card, 0x0000 in 1555 on one without the key. */
    g_pc_texel[0] = 0xff;
    b = pic_load(sprite, 40, 30, rgb, 1);
    check_expect(b && g_pc_texel[0] == 0 && g_pc_texel[1] == 9, "a keyed cutout's clear texel is not index 0");
    pic_free(b);
    ops.chroma = 0;
    pic_begin(0, 140u * 1024u, &ops);
    g_pc_texel[1] = 0xff;
    b = pic_load(sprite, 40, 30, rgb, 1);
    check_expect(b && g_pc_texel[0] == 0 && g_pc_texel[1] == 0, "a 1555 cutout's clear texel is not 0");
    pic_free(b);
    ops.chroma = 1;
    /*
     * The player's texture detail at its lowest, walls and sprites: a
     * screen picture is the game's, never the world's, and goes on the
     * card as at High, its 29 tiles and every byte, a keyed cutout too.
     */
    {
        df_u32 high_used;
        int high_on;

        pic_begin(0, 140u * 1024u, &ops);
        a = pic_load(screen, 320, 200, rgb, 0);
        b = pic_load(sprite, 40, 30, rgb, 1);
        pic_stats(&pics, &high_on, &high_used, &room);
        pic_free(a);
        pic_free(b);
        mip_set_detail(MIP_DETAIL_LOW, MIP_DETAIL_LOW);
        pic_begin(0, 140u * 1024u, &ops);
        a = pic_load(screen, 320, 200, rgb, 0);
        b = pic_load(sprite, 40, 30, rgb, 1);
        pic_stats(&pics, &on, &used, &room);
        g_pc_quads = 0;
        pic_draw(a, 0, 440, 640, 400);
        check_expect(a && b && on == high_on && used == high_used && used > 66560u && g_pc_quads == 29,
                     "Low texture detail changed a screen picture on the card");
        pic_free(a);
        pic_free(b);
        mip_set_detail(MIP_DETAIL_HIGH, MIP_DETAIL_HIGH);
    }
    /*
     * A full colour picture, a save's 160 x 120 snapshot: 565 tiles, 2
     * bytes a texel, 40 KB of room, no palette at the draw, every pixel
     * covered, its first texel little-endian as given.
     */
    {
        static df_u16 snap[160 * 120];
        df_u32 before;
        int tiles_before;

        for (i = 0; i < 160 * 120; i++) {
            snap[i] = (df_u16)(0xf800u | (df_u16)(i & 0x7ff));
        }
        pic_begin(0, 140u * 1024u, &ops);
        pic_stats(&pics, &tiles_before, &before, &room);
        a = pic_load_565(snap, 160, 120);
        pic_stats(&pics, &on, &used, &room);
        check_expect(a && g_pc_format == PIC_FMT_565 && used - before == 40960u && on - tiles_before == 29,
                     "a 160 x 120 full colour picture did not take its 29 tiles, 40 KB");
        g_pc_pal = -1;
        g_pc_quads = 0;
        pic_draw(a, 0, 120, 160, 120);
        check_expect(g_pc_quads == 29 && g_pc_pal == -1 && g_pc_how == PIC_OPAQUE && g_pc_bad == 0
                     && check_near(g_pc_area, 160.0f * 120.0f, 0.1f),
                     "a full colour picture was not drawn opaque, whole, without a palette");
        pic_free(a);
        /* Tiles go out newest first, so the last sent is the first cut, at the top left: pixel 0, 0xf800. */
        check_expect(g_pc_texel[0] == 0x00 && g_pc_texel[1] == 0xf8,
                     "a full colour tile's texels were not the picture's, little-endian");
    }
    /*
     * A picture as a model's texture (pic_texture, gfx_model_view): a
     * 64 x 64 opaque square is one tile, its handle given and its palette
     * sent; a 128 x 64 (two tiles) and a cutout are not textures.
     */
    {
        df_u32 handle;
        int t;
        int wide;
        int cut;

        pic_begin(0, 140u * 1024u, &ops);
        t = pic_load(screen, 64, 64, rgb, 0);
        wide = pic_load(screen, 128, 64, rgb, 0);
        cut = pic_load(screen, 64, 64, rgb, 1);
        handle = 0;
        g_pc_pal = -1;
        check_expect(pic_texture(t, &handle) && handle != 0 && g_pc_pal >= 0,
                     "a 64 x 64 picture was not one texture with its palette sent");
        check_expect(!pic_texture(wide, &handle) && !pic_texture(cut, &handle) && !pic_texture(0, &handle),
                     "a picture of two tiles, a cutout or no picture was taken as a texture");
        pic_free(t);
        pic_free(wide);
        pic_free(cut);
    }
    pic_end();
}

/*
 * The snapshot's shrink (pic_box_565): each pixel the rounded mean of
 * its box, a size that divides and one that does not, every source pixel
 * counted once.
 */
static void check_pic_box(void)
{
    /* 4 x 2: red, black, white, black on top; all black under. */
    static const df_u16 four[8] = { 0xf800u, 0x0000u, 0xffffu, 0x0000u, 0, 0, 0, 0 };
    df_u8 src[64 * 2];
    df_u16 out[4];
    int i;

    for (i = 0; i < 8; i++) {
        src[i * 2] = (df_u8)(four[i] & 0xff);
        src[i * 2 + 1] = (df_u8)(four[i] >> 8);
    }
    check_expect(pic_box_565(src, 4, 2, 8, out, 2, 1), "a 4 x 2 did not shrink to 2 x 1");
    /* Left box: one red of four, 31 / 4 rounds to 8. Right: one white, 8, 16, 8. */
    check_expect(out[0] == (df_u16)(8u << 11) && out[1] == (df_u16)((8u << 11) | (16u << 5) | 8u),
                 "a box's mean was not rounded to the nearest");
    /* 5 x 3 to 2 x 2, all one grey: boxes of 2 and 3 across, 1 and 2 down, every one that grey. */
    for (i = 0; i < 15; i++) {
        src[i * 2] = (df_u8)(0x8410u & 0xff);
        src[i * 2 + 1] = (df_u8)(0x8410u >> 8);
    }
    check_expect(pic_box_565(src, 5, 3, 10, out, 2, 2)
                 && out[0] == 0x8410u && out[1] == 0x8410u && out[2] == 0x8410u && out[3] == 0x8410u,
                 "a size that does not divide lost or doubled a source pixel");
    check_expect(!pic_box_565(src, 5, 3, 10, out, 6, 2) && !pic_box_565(src, 5, 3, 8, out, 2, 2),
                 "a larger output or a short stride was taken");
}

/* A bind screen's key names: letters, digits, F keys, the pad, the table, the mouse, and a key with none. */
static void check_key_names(void)
{
    char name[16];

    input_key_name('W', name, (int)sizeof(name));
    check_expect(df_eq(name, "W"), "W is not named W");
    input_key_name(0x20, name, (int)sizeof(name));
    check_expect(df_eq(name, "Space"), "the space bar is not Space");
    input_key_name(0x01, name, (int)sizeof(name));
    check_expect(df_eq(name, "Left Button"), "the left button is not named");
    input_key_name(0x7B, name, (int)sizeof(name));
    check_expect(df_eq(name, "F12"), "F12 is not named");
    input_key_name(0x67, name, (int)sizeof(name));
    check_expect(df_eq(name, "Num 7"), "the pad's 7 is not named");
    input_key_name(0x10, name, (int)sizeof(name));
    check_expect(df_eq(name, "Shift"), "Shift is not named");
    input_key_name(0xE9, name, (int)sizeof(name));
    check_expect(df_eq(name, "Key 233"), "a key with no name is not numbered");
    input_key_name(0x1B, name, 4);
    check_expect(df_eq(name, "Esc"), "a short buffer ran past its cap");
    input_key_name('H', name, (int)sizeof(name));
    check_expect(df_eq(name, "H"), "H, the hands' default key, is not named H");
    input_key_name(0x09, name, (int)sizeof(name));
    check_expect(df_eq(name, "Tab"), "Tab, the HUD cursor's default key, is not named Tab");
    input_key_name(0x11, name, (int)sizeof(name));
    check_expect(df_eq(name, "Ctrl"), "Ctrl, crouch's default key, is not named Ctrl");
    /* These ids are the saved binding format: new actions must be appended. */
    check_expect(INPUT_FORWARD == 9 && INPUT_RIGHT == 12 && INPUT_SWAP_HANDS == 13
                 && INPUT_CURSOR == 14 && INPUT_SWING == 15
                 && INPUT_TURN_LEFT == 16 && INPUT_TURN_RIGHT == 17
                 && INPUT_LOOK_UP == 18 && INPUT_LOOK_DOWN == 19
                 && INPUT_LOOK_CENTER == 20 && INPUT_FREELOOK == 21 && INPUT_TRAVEL_MAP == 22
                 && INPUT_TRANSPORT == 23 && INPUT_CROUCH == 24 && INPUT_SPELLBOOK == 25
                 && INPUT_RECAST == 26 && INPUT_ACTIONS == 27,
                 "the actions moved: a game's saved bindings would mean other keys");
}

/* A click the poll missed, and a key already held. was, saw down, saw up, polled. */
static void expect_edges(int was, int down, int up, int polled, int want_p, int want_r, int want_h, const char *msg)
{
    int press;
    int release;
    int held;

    press = -1;
    release = -1;
    held = -1;
    input_fold_edges(was, down, up, polled, &press, &release, &held);
    check_expect(press == want_p && release == want_r && held == want_h, msg);
}

static void check_input_edges(void)
{
    /* Down and up between reads: one press, one release, not held. */
    expect_edges(0, 1, 1, 0, 1, 1, 0, "a click between reads was dropped");
    /* Down, still down. */
    expect_edges(0, 1, 0, 1, 1, 0, 1, "a press that stayed down was not reported");
    /* The message arrived and the poll has not caught it yet: held, so the next read is not a second press. */
    expect_edges(0, 1, 0, 0, 1, 0, 1, "a down the poll has not caught was not held");
    expect_edges(1, 0, 0, 1, 0, 0, 1, "a held key pressed again");
    expect_edges(1, 0, 1, 0, 0, 1, 0, "a release was not an edge");
    expect_edges(0, 0, 0, 1, 1, 0, 1, "the poll's own press was missed");
    expect_edges(1, 0, 0, 0, 0, 1, 0, "the poll's own release was missed");
    expect_edges(1, 1, 0, 1, 0, 0, 1, "a repeat was a new press");
    expect_edges(1, 1, 1, 1, 1, 1, 1, "a second press in one read was dropped");
    expect_edges(0, 0, 0, 0, 0, 0, 0, "an idle key was an edge");
    expect_edges(0, 0, 1, 0, 0, 0, 0, "a stray release was an edge");
}

/*
 * State that outlives a load (keep.h): a door opened and a lock picked
 * come back after the place is built again; a door shut again leaves no
 * row; a creature moved keeps its place across an origin moved by a
 * chunk, and one killed stays dead; the game's bytes alone keep a row
 * without moving the creature; the table goes to a save file and back.
 */
static void build_keep_place(Scene *sc, Mover *mv, Instance *in, Entity *en)
{
    int i;

    mem_zero(mv, 3 * sizeof(Mover));
    mem_zero(in, 2 * sizeof(Instance));
    for (i = 0; i < 2; i++) {
        in[i].m[0] = in[i].m[4] = in[i].m[8] = 1.0f;
        in[i].x = 100.0f * (float)i;
        mv[i].inst = &in[i];
        mv[i].model = -1;
        mv[i].tx = 0.0f;
        mv[i].ty = 64.0f;
        mv[i].secs = 1.0f;
        mv[i].next = -1;
        mv[i].key.place = 17;
        mv[i].key.thing = (df_u32)(1u << 24) | (df_u32)(500 + i);
    }
    mv[1].lock = 2;
    mv[2].teleport = 1;
    mv[2].next = -1;
    mv[2].key.place = 17;
    mv[2].key.thing = 999;
    mover_init(mv, 3);
    for (i = 0; i < 3; i++) {
        entity_init(&en[i]);
        en[i].live = 1;
        en[i].x = 300.0f + 10.0f * (float)i;
        en[i].z = 400.0f;
        en[i].key.place = 17;
        en[i].key.thing = (df_u32)(2u << 24) | (df_u32)(700 + i);
    }
    mem_zero(sc, sizeof(Scene));
    sc->movers = mv;
    sc->nmovers = 3;
}

static void check_keep(void)
{
    static Scene sc;
    static Mover mv[3];
    static Instance in[2];
    static Entity en[3];
    Keep *g;
    Keep rows[8];
    int n;
    int i;

    keep_clear();
    build_keep_place(&sc, mv, in, en);
    keep_restore(&sc, 0, 3, en, 3, 0.0f, 0.0f, 0.0f);
    check_expect(keep_count() == 0 && mv[0].t == 0.0f && en[0].homed, "an empty table changed a new place");
    /* Play: door 0 opening (kept at its end), door 1's lock picked, the teleport used. */
    mv[0].state = MOVER_FORWARD;
    mv[1].lock = 0;
    mv[2].state = MOVER_END;
    /* The stream's origin moves a chunk east: the scene's frame shifts, the place's does not. */
    for (i = 0; i < 3; i++) {
        en[i].x -= 2048.0f;
    }
    en[0].x += 50.0f;
    en[1].dead = 1;
    g = keep_get(en[2].key, KEEP_ENTITY);
    check_expect(g && g->placed == 0, "keep_get did not make a row");
    g->game[0] = 5;
    keep_save(&sc, 0, 3, en, 3, 2048.0f, 0.0f, 0.0f);
    check_expect(keep_count() == 5, "keep_save did not write only what changed (two doors, two creatures, the game's row)");
    /* Built again from its file, at the old origin. */
    build_keep_place(&sc, mv, in, en);
    keep_restore(&sc, 0, 3, en, 3, 0.0f, 0.0f, 0.0f);
    check_expect(mv[0].state == MOVER_END && mv[0].t == 1.0f && check_near(in[0].y, 64.0f, 0.01f)
                 && mv[1].state == MOVER_START && mv[1].lock == 0 && mv[2].state == MOVER_START,
                 "the opened door or the picked lock did not come back, or the teleport was kept");
    check_expect(check_near(en[0].x, 350.0f, 0.01f) && en[1].dead == 1 && en[1].live == 1
                 && check_near(en[2].x, 320.0f, 0.01f) && !en[2].dead,
                 "a creature's place across the moved origin, a death, or the game's row moved it");
    /* Door 0 shut, creature 0 home again: their rows go; the game's row stays. */
    mover_set_end(&mv[0], 0);
    en[0].x = 300.0f;
    keep_save(&sc, 0, 3, en, 3, 0.0f, 0.0f, 0.0f);
    check_expect(keep_count() == 3 && !keep_find(mv[0].key) && !keep_find(en[0].key)
                 && keep_find(en[2].key) && keep_find(en[2].key)->game[0] == 5,
                 "a thing back as its file has it kept its row, or the game's bytes were lost");
    /* A save file: out, the table cleared, back in, the same rows in key order. */
    n = keep_count();
    for (i = 0; i < n && i < 8; i++) {
        rows[i] = *keep_at(i);
    }
    keep_clear();
    check_expect(keep_count() == 0, "keep_clear left rows");
    for (i = n - 1; i >= 0; i--) {
        keep_put(&rows[i]);
    }
    for (i = 0; i + 1 < keep_count(); i++) {
        check_expect(keep_at(i)->key.place < keep_at(i + 1)->key.place
                     || (keep_at(i)->key.place == keep_at(i + 1)->key.place
                         && keep_at(i)->key.thing < keep_at(i + 1)->key.thing),
                     "the table is not in key order");
    }
    check_expect(keep_count() == n && keep_find(mv[1].key) && keep_find(mv[1].key)->lock == 0,
                 "a save file's rows did not come back");
    /* Many rows: the table grows past its first block. */
    for (i = 0; i < 600; i++) {
        KeepKey k;

        k.place = 99;
        k.thing = (df_u32)(600 - i);
        keep_get(k, KEEP_MOVER);
    }
    {
        KeepKey k;

        k.place = 99;
        k.thing = 300;
        check_expect(keep_count() == n + 600 && keep_find(k) && keep_find(k)->key.thing == 300,
                     "the table did not grow, or lost a row growing");
    }
    keep_clear();
    /* A teleport has no motion endpoint to retain, but its lock and a game's
     * bytes have the same lifetime as those of any other mover. */
    build_keep_place(&sc, mv, in, en);
    mv[2].lock = 4; mv[2].state = MOVER_END;
    keep_save(&sc,0,3,0,0,0,0,0);
    check_expect(keep_count() == 1 && keep_find(mv[2].key) &&
                 keep_find(mv[2].key)->lock == 4 && !keep_find(mv[2].key)->at_end,
                 "a teleport retains its changed lock without retaining an endpoint");
    build_keep_place(&sc, mv, in, en);
    keep_restore(&sc,0,3,0,0,0,0,0);
    check_expect(mv[2].lock == 4 && mv[2].state == MOVER_START,
                 "a rebuilt teleport restores its lock without changing its motion state");
    g = keep_get(mv[2].key,KEEP_MOVER); g->game[0] = 7;
    mv[2].lock = mv[2].lock0;
    keep_save(&sc,0,3,0,0,0,0,0);
    check_expect(keep_count() == 1 && keep_find(mv[2].key)->game[0] == 7 && !keep_find(mv[2].key)->lock,
                 "a teleport back at its original lock retains game-owned bytes alone");
    g = keep_get(mv[2].key,KEEP_MOVER); g->game[0] = 0;
    keep_save(&sc,0,3,0,0,0,0,0);
    check_expect(keep_count() == 0,"an unchanged teleport with no game bytes does not keep a row");
    keep_clear();
}

/*
 * A dungeon streamed by block (docs/streaming.md, Dungeons), on a fake
 * source: chunks of 2048 on a sparse layout, each block a model, its
 * door, a creature and a pool. The ring of radius 1 loads the blocks
 * present round the camera and empty chunks for the rest; walked away,
 * they drop, and what the player changed in them (a door opened, a
 * creature moved and killed) comes back with them.
 */
static int dun_present(int cx, int cz)
{
    return (cx == 0 && cz == 0) || (cx == 1 && cz == 0) || (cx == 2 && cz == 0) || (cx == 0 && cz == 1);
}

static KeepKey dun_key(int cx, int cz, int what)
{
    KeepKey k;

    k.place = 5;
    k.thing = (df_u32)((cx + 8) << 16) | (df_u32)((cz + 8) << 8) | (df_u32)what;
    return k;
}

static int g_dun_fills;

static int dun_fill(void *user, int cx, int cz, StreamOut *out)
{
    Instance *in;
    Mover *m;
    Entity *e;
    Water *w;

    (void)user;
    g_dun_fills++;
    if (!dun_present(cx, cz)) {
        return 1;
    }
    in = &out->models[0];
    mem_zero(in, sizeof(Instance));
    in->m[0] = in->m[4] = in->m[8] = 1.0f;
    in->x = 1024.0f;
    in->z = 1024.0f;
    /* Its mark (stream_model_tag): the chunk's key, as a town marks a model's building. */
    out->model_tags[0] = dun_key(cx, cz, 0).thing;
    out->models_n = 1;
    m = &out->movers[0];
    mem_zero(m, sizeof(Mover));
    m->model = 0;
    m->ty = 64.0f;
    m->secs = 1.0f;
    m->next = -1;
    m->key = dun_key(cx, cz, 1);
    out->movers_n = 1;
    /* Its start pose, in the chunk's frame, as doors_build does. */
    m->inst = in;
    mover_init(m, 1);
    e = &out->entities[0];
    entity_init(e);
    e->live = 1;
    e->radius = 12.0f;
    e->x = 1000.0f;
    e->z = 900.0f;
    e->key = dun_key(cx, cz, 2);
    out->entities_n = 1;
    w = &out->water[0];
    w->x0 = 0.0f;
    w->x1 = 2048.0f;
    w->z0 = 0.0f;
    w->z1 = 2048.0f;
    w->y = -32.0f;
    w->color = 0x1c4652u;
    out->water_n = 1;
    return 1;
}

static void dun_walk(Camera *cam, float x, float z)
{
    int k;

    cam->x = x;
    cam->z = z;
    for (k = 0; k < 40; k++) {
        stream_update(cam, 0.0f);
    }
}

static Mover *dun_mover(Scene *sc, int cx, int cz)
{
    KeepKey k;
    int i;

    k = dun_key(cx, cz, 1);
    for (i = 0; i < sc->nmovers; i++) {
        if (sc->movers[i].inst && sc->movers[i].key.place == k.place && sc->movers[i].key.thing == k.thing) {
            return &sc->movers[i];
        }
    }
    return 0;
}

static Entity *dun_entity(Scene *sc, int cx, int cz)
{
    KeepKey k;
    int i;

    k = dun_key(cx, cz, 2);
    for (i = 0; i < sc->nentities; i++) {
        if (sc->entities[i].live && sc->entities[i].key.thing == k.thing) {
            return (Entity *)&sc->entities[i];
        }
    }
    return 0;
}

static void check_dungeon_stream(void)
{
    static Scene sc;
    StreamSource src;
    Camera cam;
    Mover *m;
    Entity *e;
    float y;
    df_u32 color;
    int loaded;
    int live;
    int i;
    int ok;

    keep_clear();
    mem_zero(&sc, sizeof(sc));
    mem_zero(&src, sizeof(src));
    src.fill = dun_fill;
    src.caps.models = 4;
    src.caps.movers = 2;
    src.caps.entities = 2;
    src.caps.water = 2;
    camera_set(&cam, 1024.0f, 60.0f, 1024.0f, 0.0f, 0.0f);
    ok = stream_open_sized(&sc, &src, 1, 0, 0, 2048);
    check_expect(ok && stream_chunk_size() == 2048 && sc.nentities == 25 * 2 && sc.nwater == 25 * 2,
                 "a dungeon's stream did not open with 25 slots of 2048 chunks, entities and water");
    stream_set_radius(3);
    check_expect(stream_radius() == 1, "the radius went past the slots made for it");
    dun_walk(&cam, 1024.0f, 1024.0f);
    stream_stats(&loaded, 0, 0, 0);
    live = 0;
    for (i = 0; i < sc.nentities; i++) {
        live += sc.entities[i].live;
    }
    check_expect(loaded == 9 && live == 3 && g_dun_fills == 9,
                 "the ring of 3 x 3 did not load the 3 blocks present and 6 empty chunks");
    check_expect(scene_water_at(&sc, 2048.0f + 500.0f, 500.0f, &y, &color) && check_near(y, -32.0f, 0.01f)
                 && !scene_water_at(&sc, -500.0f, 500.0f, &y, &color),
                 "a block's water is not where its chunk is, or an empty chunk has some");
    {
        int s;
        int first;
        int n;
        int cx;
        int cz;
        int found;

        found = 0;
        for (s = 0; s < STREAM_SLOTS; s++) {
            if (stream_slot_chunk(s, &cx, &cz) && cx == 1 && cz == 0) {
                found = stream_slot_entities(s, &first, &n) != 0 && n == 1
                    && check_near(sc.entities[first].x, 2048.0f + 1000.0f, 0.01f);
            }
        }
        check_expect(found, "stream_slot_entities did not give block 1,0's creature, in the scene's frame");
        /* Each model's mark as its fill gave it, by its scene index; a model not marked, and no model, 0. */
        found = 0;
        for (s = 0; s < STREAM_SLOTS; s++) {
            int f, nn, fa, r;

            if (stream_slot_chunk(s, &cx, &cz) && cx == 1 && cz == 0) {
                stream_slot_models(s, &f, &nn, &fa, &r);
                found = stream_model_tag(f) == dun_key(1, 0, 0).thing && stream_model_tag(f + 1) == 0;
            }
        }
        check_expect(found && stream_model_tag(-1) == 0 && stream_model_tag(sc.nmodels) == 0,
                     "a streamed model's mark is not the one its fill gave");
    }
    /* Play: block 1,0's door opened; block 0,1's creature moved 100 east and killed. */
    m = dun_mover(&sc, 1, 0);
    e = dun_entity(&sc, 0, 1);
    check_expect(m && e, "the door or the creature is not in the scene");
    if (!m || !e) {
        stream_close();
        return;
    }
    mover_set_end(m, 1);
    e->x += 100.0f;
    e->dead = 1;
    /*
     * A save game with those blocks still loaded: their changes reach the
     * keep table, in the place's frame, and every chunk stays as it is.
     */
    {
        const Keep *door;
        const Keep *creature;
        int fills;
        int still_loaded;

        check_expect(keep_count() == 0, "a change in a loaded block was kept before anything asked");
        fills = g_dun_fills;
        stream_keep_now();
        door = keep_find(dun_key(1, 0, 1));
        creature = keep_find(dun_key(0, 1, 2));
        check_expect(keep_count() == 2 && door && door->at_end && creature && creature->dead
                     && check_near(creature->x, 1100.0f, 0.01f) && check_near(creature->z, 2048.0f + 900.0f, 0.01f),
                     "stream_keep_now did not write the loaded blocks' changes, or wrote more");
        stream_stats(&still_loaded, 0, 0, 0);
        check_expect(still_loaded == loaded && g_dun_fills == fills && dun_mover(&sc, 1, 0) == m
                     && dun_entity(&sc, 0, 1) == e && m->state == MOVER_END && e->dead,
                     "stream_keep_now disturbed the chunks it saved");
    }
    /* Walk 6 blocks east: blocks 0..2 drop, their changes kept. */
    dun_walk(&cam, 1024.0f + 6.0f * 2048.0f, 1024.0f);
    check_expect(!dun_mover(&sc, 1, 0) && keep_count() == 2, "the dropped blocks' changes were not kept, or were not all");
    /* And back: they fill again from their file, then what changed is put back. */
    dun_walk(&cam, 1024.0f, 1024.0f);
    m = dun_mover(&sc, 1, 0);
    e = dun_entity(&sc, 0, 1);
    check_expect(m && m->state == MOVER_END && m->inst && check_near(m->inst->y, 64.0f, 0.01f)
                 && e && e->dead && check_near(e->x, 1100.0f, 0.01f) && check_near(e->z, 2048.0f + 900.0f, 0.01f),
                 "a door opened or a creature moved and killed in a dropped block did not come back so");
    m = dun_mover(&sc, 0, 0);
    check_expect(m && m->state == MOVER_START, "a door no one opened came back open");
    stream_close();
    /* With no stream open there is nothing to save, and no scene to read. */
    i = keep_count();
    stream_keep_now();
    check_expect(keep_count() == i, "stream_keep_now did something with no stream open");
    keep_clear();
}

/*
 * The collision fixes from the hold (docs/collision.md): a quad in a
 * plane, x0..x1 by y0..y1 at z, or flat at y over x0..x1 by z0..z1.
 */
static Mesh *upright_quad(float x0, float x1, float y0, float y1, float z)
{
    float x[4], y[4], zz[4];

    x[0] = x0; y[0] = y0; zz[0] = z;
    x[1] = x1; y[1] = y0; zz[1] = z;
    x[2] = x1; y[2] = y1; zz[2] = z;
    x[3] = x0; y[3] = y1; zz[3] = z;
    return fan_mesh(x, y, zz, 4, 0.0f, 0.0f, 1.0f);
}

static Mesh *side_quad(float z0, float z1, float y0, float y1, float x)
{
    float xx[4], y[4], z[4];

    xx[0] = x; y[0] = y0; z[0] = z0;
    xx[1] = x; y[1] = y0; z[1] = z1;
    xx[2] = x; y[2] = y1; z[2] = z1;
    xx[3] = x; y[3] = y1; z[3] = z0;
    return fan_mesh(xx, y, z, 4, 1.0f, 0.0f, 0.0f);
}

static Mesh *flat_quad(float x0, float x1, float z0, float z1, float y)
{
    float x[4], yy[4], z[4];

    x[0] = x0; yy[0] = y; z[0] = z0;
    x[1] = x1; yy[1] = y; z[1] = z0;
    x[2] = x1; yy[2] = y; z[2] = z1;
    x[3] = x0; yy[3] = y; z[3] = z1;
    return fan_mesh(x, yy, z, 4, 0.0f, 1.0f, 0.0f);
}

static void body_scene(Scene *sc, Instance *in, Mesh **m, int n)
{
    int i;
    int k;

    mem_zero(sc, sizeof(*sc));
    for (i = 0; i < n; i++) {
        /* Textured, so collision counts them (a picture-less triangle is not part of the place). */
        for (k = 0; k < m[i]->ntris; k++) {
            m[i]->tris[k].slot = 1;
        }
        place_at(&in[i], m[i], 0.0f, 0.0f, 0.0f);
    }
    sc->models = in;
    sc->nmodels = n;
    sc->version++;
}

/*
 * What a body stands on (Body.surface, docs/collision.md): two floors side
 * by side, their triangles marked as two kinds; a body on the first
 * reports the first, walked onto the second the second, and the floor
 * found by collide_floor says its own.
 */
#define SURFACE_WEST 1
#define SURFACE_EAST 2

static void check_body_surface(void)
{
    static Scene sc;
    static Instance in[2];
    Mesh *m[2];
    Body b;
    float fy;
    int f, k, west_ok;

    m[0] = flat_quad(-200.0f, 0.0f, -200.0f, 200.0f, 0.0f);
    m[1] = flat_quad(0.0f, 200.0f, -200.0f, 200.0f, 0.0f);
    check_expect(m[0] && m[1], "surface: the floors were not made");
    if (!m[0] || !m[1]) { return; }
    for (k = 0; k < m[0]->ntris; k++) { m[0]->tris[k].surface = SURFACE_WEST; }
    for (k = 0; k < m[1]->ntris; k++) { m[1]->tris[k].surface = SURFACE_EAST; }
    body_scene(&sc, in, m, 2);
    check_expect(collide_floor_at(&sc, 100.0f, 0.0f, 50.0f, -50.0f, &fy) && collide_floor_surface() == SURFACE_EAST
                 && !collide_floor_at(&sc, 900.0f, 0.0f, 50.0f, -50.0f, &fy) && collide_floor_surface() == 0,
                 "surface: the floor found does not say its kind, or one not found says one");
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, -100.0f, 0.0f, 0.0f);
    for (f = 0; f < 10; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
    }
    west_ok = b.grounded && b.surface == SURFACE_WEST;
    for (f = 0; f < 120 && b.feet[0] < 100.0f; f++) {
        body_step(&b, &sc, 4.0f, 0.0f, 1.0f / 60.0f);
    }
    check_expect(west_ok && b.grounded && b.feet[0] >= 100.0f && b.surface == SURFACE_EAST,
                 "surface: a body does not report the kind of floor it stands on");
}

static void check_body_fixes(void)
{
    static Scene sc;
    static Instance in[8];
    Mesh *m[8];
    float c[3];
    Body b;
    int f;
    int ok;

    /*
     * A wall's end edge (the hold's corridor): a thin wall in the plane z 0,
     * x 0..200. A body 8 off its plane, beside its end, moves on along x and
     * a hair away from the plane: the end's edge stops it 16 from it.
     * Returning on "moving away from the plane" walked it in to 12.8.
     */
    m[0] = upright_quad(0.0f, 200.0f, -100.0f, 100.0f, 0.0f);
    body_scene(&sc, in, m, 1);
    collide_use(&sc);
    collide_set_shape(16.0f, 24.0f);
    collide_gather(-60.0f, -60.0f, -60.0f, 60.0f, 60.0f, 60.0f);
    c[0] = -20.0f;
    c[1] = 0.0f;
    c[2] = 8.0f;
    collide_slide(c, 10.0f, 0.0f, 0.001f, 0);
    /* It meets the edge and slides round it: never nearer than its radius. */
    check_expect(c[0] * c[0] + c[2] * c[2] >= 15.9f * 15.9f && c[0] > -20.0f && !collide_overlap(c),
                 "sliding past a wall's end, a hair away from its plane, went into its edge");
    /* Already inside the edge by a unit: slide without getting deeper, then back out. */
    c[0] = -13.0f;
    c[1] = 0.0f;
    c[2] = 8.0f;
    collide_slide(c, 5.0f, 0.0f, 0.0f, 0);
    ok = c[0] * c[0] + c[2] * c[2] >= 13.0f * 13.0f + 8.0f * 8.0f - 0.1f;
    c[0] = -13.0f;
    c[2] = 8.0f;
    collide_slide(c, -5.0f, 0.0f, 0.0f, 0);
    check_expect(ok && check_near(c[0], -18.0f, 0.01f), "a body inside an edge went deeper, or could not leave it");

    /* A floor, and a ceiling 100 up: a jump at 600 a second stops under it, every frame. */
    m[0] = flat_quad(-200.0f, 200.0f, -200.0f, 200.0f, 0.0f);
    m[1] = flat_quad(-200.0f, 200.0f, -200.0f, 200.0f, 100.0f);
    body_scene(&sc, in, m, 2);
    /*
     * The floor under a point in one call (collide_floor_at): from between
     * the two it is the lower, from over both the upper, the same from 4000
     * up, and past the place's edge there is none.
     */
    {
        float fy;

        check_expect(collide_floor_at(&sc, 10.0f, -30.0f, 50.0f, -500.0f, &fy) && check_near(fy, 0.0f, 0.01f),
                     "the floor under a point between two floors is not the lower one");
        check_expect(collide_floor_at(&sc, 10.0f, -30.0f, 4000.0f, -500.0f, &fy) && check_near(fy, 100.0f, 0.01f),
                     "the floor under a point from high above is not the highest one");
        check_expect(!collide_floor_at(&sc, 900.0f, 0.0f, 4000.0f, -500.0f, &fy)
                     && !collide_floor_at(0, 10.0f, -30.0f, 50.0f, -500.0f, &fy),
                     "a floor was found past the place's edge, or with no place");
    }
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, 0.0f, 0.0f, 0.0f);
    for (f = 0; f < 10; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
    }
    ok = b.grounded && body_jump(&b, 600.0f);
    for (f = 0; f < 60; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
        ok = ok && b.feet[1] + b.height <= 100.0f + 0.1f;
    }
    check_expect(ok && b.grounded, "a fast jump went through the ceiling: its rise was past the gather");

    /*
     * A step 20 up at x 40, with a ceiling 70 over the step (no room for the
     * head): walked into, the body stays off it, its feet at 0 every frame,
     * never part way up.
     */
    m[0] = flat_quad(-200.0f, 40.0f, -200.0f, 200.0f, 0.0f);
    m[1] = flat_quad(40.0f, 300.0f, -200.0f, 200.0f, 20.0f);
    m[2] = side_quad(-200.0f, 200.0f, 0.0f, 20.0f, 40.0f);
    m[3] = flat_quad(30.0f, 300.0f, -200.0f, 200.0f, 90.0f);
    body_scene(&sc, in, m, 4);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, 0.0f, 0.0f, 0.0f);
    ok = 1;
    for (f = 0; f < 60; f++) {
        body_step(&b, &sc, 3.0f, 0.0f, 1.0f / 60.0f);
        if (f > 5) {
            ok = ok && b.feet[1] == 0.0f && b.grounded;
        }
    }
    check_expect(ok && b.feet[0] < 40.0f, "a step with no room for the head left the body part way up it, or on it");

    /*
     * A shelf 12 high ahead (x 40 on): a body in the air coming at it with
     * its feet under the shelf's top stops at its front, legs and all; it
     * never ends a frame cut into it.
     */
    m[0] = flat_quad(-200.0f, 300.0f, -200.0f, 200.0f, 0.0f);
    m[1] = flat_quad(40.0f, 300.0f, -200.0f, 200.0f, 12.0f);
    m[2] = side_quad(-200.0f, 200.0f, 0.0f, 12.0f, 40.0f);
    body_scene(&sc, in, m, 3);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    b.gravity = 800.0f;
    body_place(&b, 10.0f, 0.0f, 0.0f);
    for (f = 0; f < 10; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
    }
    ok = body_jump(&b, 60.0f);
    for (f = 0; f < 20; f++) {
        float whole[3];

        body_step(&b, &sc, 4.0f, 0.0f, 1.0f / 60.0f);
        collide_set_shape(b.radius - 0.5f, b.height * 0.5f - 0.5f);
        collide_gather(b.feet[0] - 40.0f, b.feet[1] - 40.0f, b.feet[2] - 40.0f,
                       b.feet[0] + 40.0f, b.feet[1] + 120.0f, b.feet[2] + 40.0f);
        whole[0] = b.feet[0];
        whole[1] = b.feet[1] + b.height * 0.5f;
        whole[2] = b.feet[2];
        ok = ok && !collide_overlap(whole);
    }
    check_expect(ok, "in the air the legs went into a shelf at their height");
}

/*
 * A crouch (docs/collision.md, A body's size): a floor, a ceiling 50 up
 * over x 40..300 and a wall at x 400. Standing, the head stops at the
 * ceiling's edge; crouched (36 tall, Daggerfall Unity's half), the body
 * walks under it, has no room to stand there, and stands past it, even
 * pressed to the wall. The eye eases down and up, never a pop.
 */
#define CROUCH_HEIGHT 36.0f
#define CROUCH_EYE 32.4f

static void check_body_crouch(void)
{
    static Scene sc;
    static Instance in[3];
    Mesh *m[3];
    Camera cam;
    Body b;
    float first;
    float x;
    int f;
    int ok;

    m[0] = flat_quad(-200.0f, 500.0f, -200.0f, 200.0f, 0.0f);
    m[1] = flat_quad(40.0f, 300.0f, -200.0f, 200.0f, 50.0f);
    m[2] = side_quad(-200.0f, 200.0f, 0.0f, 200.0f, 400.0f);
    body_scene(&sc, in, m, 3);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, 0.0f, 0.0f, 0.0f);
    for (f = 0; f < 60; f++) {
        body_step(&b, &sc, 3.0f, 0.0f, 1.0f / 60.0f);
    }
    check_expect(b.grounded && b.feet[0] < 40.0f - WALK_RADIUS + 0.5f && b.feet[1] == 0.0f,
                 "standing, the body walked under a ceiling lower than its head");
    check_expect(body_can_stand(&b, &sc, WALK_HEIGHT) && body_can_stand(&b, &sc, CROUCH_HEIGHT),
                 "a body standing in the open had no room to stand");

    /* Crouched: the collision at once, the eye a step at a time. */
    body_set_size(&b, CROUCH_HEIGHT, CROUCH_EYE);
    body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
    first = b.eye_now;
    for (f = 0; f < 9; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
    }
    rig_first(&cam, &b);
    check_expect(check_near(first, WALK_EYE - BODY_EYE_SPEED / 60.0f, 0.01f) && b.eye_now == CROUCH_EYE
                 && check_near(cam.y, CROUCH_EYE, 0.01f) && b.height == CROUCH_HEIGHT,
                 "the crouched eye popped, or never got there, or the camera was not at it");
    ok = 1;
    for (f = 0; f < 50; f++) {
        body_step(&b, &sc, 3.0f, 0.0f, 1.0f / 60.0f);
        ok = ok && b.grounded && b.feet[1] == 0.0f;
    }
    check_expect(ok && b.feet[0] > 150.0f, "crouched, the body did not walk under the low ceiling");
    check_expect(!body_can_stand(&b, &sc, WALK_HEIGHT) && body_can_stand(&b, &sc, 40.0f),
                 "under a ceiling 50 up, a body had room to stand 72 tall, or none to stand 40");

    /* Past the ceiling and on to the wall: room to stand, pressed to it and all. */
    for (f = 0; f < 120; f++) {
        body_step(&b, &sc, 3.0f, 0.0f, 1.0f / 60.0f);
    }
    x = b.feet[0];
    check_expect(x > 400.0f - WALK_RADIUS - 1.0f && x < 400.0f && body_can_stand(&b, &sc, WALK_HEIGHT),
                 "crouched against a wall in the open, the body had no room to stand");
    body_set_size(&b, WALK_HEIGHT, WALK_EYE);
    for (f = 0; f < 20; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, 1.0f / 60.0f);
    }
    check_expect(b.grounded && b.feet[1] == 0.0f && check_near(b.feet[0], x, 0.01f) && b.eye_now == WALK_EYE,
                 "stood up, the body moved, or its eye did not rise to standing");

    /* Asked too small, the size keeps an upper body; an eye over the head comes down to it. */
    body_set_size(&b, 10.0f, 50.0f);
    check_expect(b.height == WALK_STEP + 1.0f && b.eye == b.height, "a size under a step was taken as asked");
    body_set_size(&b, WALK_HEIGHT, WALK_EYE);
}

/* A solid entity 64 tall and radius across at x, y, z, for the spawn tests. */
static void spawn_body(Entity *e, float x, float y, float z, float radius)
{
    int p;

    entity_init(e);
    for (p = 0; p < ENTITY_POSES; p++) {
        e->pose[p].w[0] = 32;
        e->pose[p].h[0] = 64;
    }
    e->x = x;
    e->y = y;
    e->z = z;
    e->radius = radius;
    e->live = 1;
}

/*
 * Spawned entities (docs/spawn.md) on a floor 1200 across with a wall
 * at x 200 and water over x < -100: the pool's ids, its cap, leash,
 * shift and place; where spawn_find puts one, in sight or not, dry or
 * not; and a spawn solid to what walks.
 */
/*
 * The registry (ent.h): one id for the scene's own entries, a game's range
 * and the pool; renewed entries' ids gone, the rest kept; found by key and
 * by address; walked across all three; a new heap forgets them all.
 */
static void check_registry(void)
{
    static Scene sc;
    static Entity own[4];
    static Entity mine[3];
    EntList lists[ENT_LISTS];
    KeepKey key;
    Entity e;
    EntId a;
    EntId b;
    EntId c;
    EntId first;
    EntId id;
    int walked;
    int i;

    ent_clear();
    mem_zero(&sc, sizeof(sc));
    for (i = 0; i < 4; i++) {
        entity_init(&own[i]);
        own[i].live = i != 2;
        own[i].key.place = 7;
        own[i].key.thing = (df_u32)(100 + i);
    }
    sc.entities = own;
    sc.nentities = 4;
    ent_place(&sc);
    a = ent_id(&own[1]);
    first = ent_id(&own[0]);
    key.place = 7;
    key.thing = 103;
    check_expect(a != 0 && ent_get(a) == &own[1] && ent_by_key(key) == ent_id(&own[3]) && ent_by_key(key) != 0,
                 "a scene's own entity had no id, or its key did not find it");
    for (i = 0; i < 3; i++) {
        entity_init(&mine[i]);
        mine[i].live = 1;
    }
    check_expect(ent_register_range(&sc, mine, 3, ENT_HOME_ROAM), "a game's range was refused");
    b = ent_id(&mine[2]);
    entity_init(&e);
    e.live = 1;
    c = ent_add(&sc, &e);
    check_expect(b != 0 && ent_get(b) == &mine[2] && c != 0 && ent_get(c) != 0 && ent_count() == 1,
                 "a range's entry or a pool entry had no id");
    check_expect(ent_lists(&sc, lists, ENT_LISTS) == 3, "the walk did not see the scene's array, the pool and the range");
    walked = 0;
    for (i = 0; (i = ent_next(i, &id)) != 0;) {
        walked += ent_get(id) != 0;
    }
    /* The pool's one, the scene's three live (not entry 2), the range's three. */
    check_expect(walked == 7, "ent_next did not walk every live entity once");
    ent_renew(&sc, 1, 1);
    check_expect(ent_get(a) == 0 && ent_get(ent_id(&own[1])) == &own[1] && ent_get(first) == &own[0],
                 "a renewed entry kept its old id, or another lost its own");
    ent_unregister_range(mine);
    check_expect(ent_get(b) == 0 && ent_id(&mine[2]) == 0 && ent_lists(&sc, lists, ENT_LISTS) == 2,
                 "a dropped range was still walked or named");
    ent_remove(c);
    check_expect(ent_get(c) == 0 && ent_count() == 0, "a removed pool entry was still there");
    mem_temp_begin();
    mem_temp_end();
    check_expect(ent_get(first) == 0, "a new heap (a new place) kept the scene's ids");
    ent_clear();
}

/*
 * The near-gather (ent_near_solid): 500 entities scattered over 20000
 * units, 200 steps tested before the first frame (every entity walked)
 * and after it (the grid): the same answers, some of them blocked; and a
 * gather that hands back only the few near.
 */
static void check_near_gather(void)
{
    static Scene sc;
    static Entity many[500];
    static df_u8 before[200];
    const Entity *near_ents[128];
    Entity self;
    Camera cam;
    df_u32 seed;
    int same;
    int blocked;
    int n;
    int i;

    ent_clear();
    mem_zero(&sc, sizeof(sc));
    seed = 12345u;
    for (i = 0; i < 500; i++) {
        entity_init(&many[i]);
        seed = seed * 1103515245u + 12345u;
        many[i].x = (float)((seed >> 8) % 20000u) - 10000.0f;
        seed = seed * 1103515245u + 12345u;
        many[i].z = (float)((seed >> 8) % 20000u) - 10000.0f;
        many[i].radius = 16.0f;
        many[i].live = 1;
        many[i].pose[ENTITY_WALK].slot[0] = 0;
        many[i].pose[ENTITY_WALK].w[0] = 32;
        many[i].pose[ENTITY_WALK].h[0] = 64;
    }
    sc.entities = many;
    sc.nentities = 500;
    ent_place(&sc);
    self = many[0];
    /* A step from 60 units off to a point 20 past an entity, 0, 20 or 40 aside: it meets two in three. */
    for (i = 0; i < 200; i++) {
        self.x = many[i * 2 + 1].x - 60.0f;
        self.z = many[i * 2 + 1].z + (float)(i % 3) * 20.0f;
        before[i] = (df_u8)entity_blocked(&sc, &self, many[i * 2 + 1].x + 20.0f, self.z);
    }
    check_expect(ent_near_solid(&sc, 0.0f, 0.0f, 16.0f, near_ents, 128) == -1, "the gather answered before the first frame");
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    ent_frame(&sc, &cam);
    same = 1;
    blocked = 0;
    for (i = 0; i < 200; i++) {
        int now;

        self.x = many[i * 2 + 1].x - 60.0f;
        self.z = many[i * 2 + 1].z + (float)(i % 3) * 20.0f;
        now = entity_blocked(&sc, &self, many[i * 2 + 1].x + 20.0f, self.z);
        same = same && now == before[i];
        blocked += now;
    }
    check_expect(same && blocked > 50 && blocked < 200, "the grid's steps did not match every entity walked");
    n = ent_near_solid(&sc, many[7].x, many[7].z, 16.0f, near_ents, 128);
    check_expect(n >= 1 && n < 20, "the gather did not hand back only the near ones");
    ent_clear();
}

static df_u32 g_used_entity;

static int record_entity_use(const Scene *scene, df_u32 id)
{
    (void)scene;
    g_used_entity = id;
    return 1;
}

/*
 * Use on entities (interact_cast, docs/entities.md, Use): on a floor with
 * a wall at x 200, a ray along +x takes a usable entity in reach, not one
 * past its reach, behind the wall or hidden; the nearer of an entity and
 * a usable wins; the use key's handler gets the entity's id.
 */
static void check_entity_use(void)
{
    static Scene sc;
    static Instance in[2];
    static Entity ents[2];
    static Usable u;
    Mesh *m[2];
    UseHit hit;
    int got;

    ent_clear();
    m[0] = flat_quad(-600.0f, 600.0f, -600.0f, 600.0f, 0.0f);
    m[1] = side_quad(-600.0f, 600.0f, 0.0f, 200.0f, 200.0f);
    body_scene(&sc, in, m, 2);
    spawn_body(&ents[0], 100.0f, 0.0f, 0.0f, 16.0f);
    spawn_body(&ents[1], 300.0f, 0.0f, 0.0f, 16.0f);
    ents[0].flags = ENT_USABLE;
    ents[0].use.kind = USE_TALK;
    ents[0].use.reach = 300;
    ents[1].flags = ENT_USABLE;
    ents[1].use.kind = USE_TALK;
    ents[1].use.reach = 600;
    sc.entities = ents;
    sc.nentities = 2;
    ent_place(&sc);
    got = interact_aim_from(&sc, 0.0f, 40.0f, 0.0f, 1.0f, 0.0f, 0.0f, &hit);
    check_expect(got && hit.usable < 0 && hit.entity == ent_id(&ents[0]) && check_near(hit.dist, 84.0f, 0.1f),
                 "the use ray did not take the usable entity in reach");
    ents[0].use.reach = 50;
    got = interact_aim_from(&sc, 0.0f, 40.0f, 0.0f, 1.0f, 0.0f, 0.0f, &hit);
    check_expect(!got && hit.entity == 0, "the use ray took an entity past its reach, or one behind a wall");
    ents[0].use.reach = 300;
    ents[0].flags = ENT_USABLE | ENT_HIDDEN;
    got = interact_aim_from(&sc, 0.0f, 40.0f, 0.0f, 1.0f, 0.0f, 0.0f, &hit);
    check_expect(!got, "the use ray took a hidden entity");
    ents[0].flags = ENT_USABLE;
    /* A usable's box in front of the entity takes the ray; behind it, the entity does. */
    mem_zero(&u, sizeof(u));
    u.kind = USE_OTHER;
    u.model = -1;
    u.sprite = -1;
    u.cx = 50.0f;
    u.cy = 40.0f;
    u.nx = 1.0f;
    u.hw = 10.0f;
    u.hh = 10.0f;
    u.hd = 10.0f;
    u.reach = 300.0f;
    sc.usables = &u;
    sc.nusables = 1;
    got = interact_aim_from(&sc, 0.0f, 40.0f, 0.0f, 1.0f, 0.0f, 0.0f, &hit);
    check_expect(got && hit.usable == 0 && hit.entity == 0, "a usable before an entity did not take the ray");
    u.cx = 150.0f;
    got = interact_aim_from(&sc, 0.0f, 40.0f, 0.0f, 1.0f, 0.0f, 0.0f, &hit);
    check_expect(got && hit.usable < 0 && hit.entity == ent_id(&ents[0]), "an entity before a usable did not take the ray");
    interact_set_entity_handler(record_entity_use);
    g_used_entity = 0;
    check_expect(interact_use_entity(&sc, hit.entity) && g_used_entity == hit.entity,
                 "the entity's use did not reach the game's handler with its id");
    interact_set_entity_handler(0);
    sc.usables = 0;
    sc.nusables = 0;
    ent_clear();
}

static int g_revived;

/* The game's look for a kept entity of place 9: a size and a leash. Any other place's rows are declined. */
static int revive_place9(const Keep *row, Entity *out)
{
    int p;

    if (row->key.place != 9) {
        return 0;
    }
    for (p = 0; p < ENTITY_POSES; p++) {
        out->pose[p].w[0] = 32;
        out->pose[p].h[0] = 64;
    }
    out->radius = 16.0f;
    out->live = 1;
    out->leash = 4000.0f;
    g_revived++;
    return 1;
}

/*
 * Kept entities the game made (ent.h, docs/entities.md, Kept): one
 * standing in a stream chunk is filed under it and freed when the chunk
 * drops, and comes back where it stood, as it was, when the chunk fills
 * again after the origin moved; once, not twice; a place-resident one
 * stays; another place's row is declined; a place loaded whole keeps its
 * own and revives them; the rows come back from a save.
 */
static void check_kept_entities(void)
{
    static Scene sc;
    Keep rows[4];
    const Keep *row;
    Entity e;
    Entity *got;
    KeepKey key;
    EntId id;
    int nrows;
    int i;

    keep_clear();
    ent_clear();
    mem_zero(&sc, sizeof(sc));
    ent_place(&sc);
    ent_set_revive_hook(revive_place9);
    g_revived = 0;
    /* Origin at chunk 2 (4096 across): a kept hostile at 300, 500 in the scene stands in chunk 2, 0. */
    spawn_body(&e, 300.0f, 0.0f, 500.0f, 16.0f);
    e.flags = ENT_KEPT | ENT_HOSTILE;
    e.key.place = 9;
    e.key.thing = 1;
    e.owner = 77;
    e.yaw = 1.0f;
    e.act = 2;
    id = ent_add(&sc, &e);
    /* A place-resident one in the same chunk, and one in the chunk west of it. */
    e.flags = ENT_KEPT;
    e.residence = ENT_HOME_PLACE;
    e.key.thing = 2;
    ent_add(&sc, &e);
    e.residence = ENT_HOME_CHUNK;
    e.x = -300.0f;
    e.key.thing = 3;
    ent_add(&sc, &e);
    ent_chunk_dropped(&sc, 2, 0, 2048, 4096.0f, 0.0f);
    key.place = 9;
    key.thing = 1;
    row = keep_find(key);
    check_expect(ent_get(id) == 0 && ent_count() == 2 && row && row->made == 1 && row->cx == 2 && row->cz == 0
                 && check_near(row->x, 4396.0f, 0.01f) && row->owner == 77 && (row->flags & ENT_HOSTILE),
                 "a kept entity was not filed under its chunk and freed with it, or the others went too");
    /* The origin moved a chunk east: it comes back at 4396 - 2048 in the scene, as it was. */
    ent_chunk_filled(&sc, 2, 0, 2048, 2048.0f, 0.0f);
    got = ent_get(ent_by_key(key));
    check_expect(got && check_near(got->x, 2348.0f, 0.01f) && check_near(got->z, 500.0f, 0.01f)
                 && check_near(got->yaw, 1.0f, 0.001f) && got->act == 2 && got->owner == 77
                 && (got->flags & (ENT_KEPT | ENT_HOSTILE)) == (ENT_KEPT | ENT_HOSTILE) && got->leash == 4000.0f,
                 "a kept entity did not come back where it stood, as it was, with the game's look");
    ent_chunk_filled(&sc, 2, 0, 2048, 2048.0f, 0.0f);
    check_expect(g_revived == 1 && ent_count() == 3, "a kept entity came back twice");
    /* Another place's row, filed under the same chunk, is the game's to decline. */
    key.place = 8;
    keep_get(key, KEEP_ENTITY)->made = 1;
    keep_find(key)->cx = 5;
    ent_chunk_filled(&sc, 5, 0, 2048, 2048.0f, 0.0f);
    check_expect(ent_count() == 3, "another place's kept row was revived");
    keep_forget(key);
    /* A place loaded whole: kept now under the place, the pool emptied, revived when it is built again. */
    ent_keep_now(&sc, 0, 0.0f, 0.0f, 0.0f);
    nrows = 0;
    for (i = 0; i < keep_count() && nrows < 4; i++) {
        rows[nrows++] = *keep_at(i);
    }
    keep_clear();
    for (i = 0; i < nrows; i++) {
        keep_put(&rows[i]);
    }
    ent_clear();
    g_revived = 0;
    ent_revive_place(&sc, 0.0f, 0.0f, 0.0f);
    check_expect(nrows == 3 && g_revived == 3 && ent_count() == 3 && keep_find(key) == 0,
                 "a place's kept entities did not come back from its rows through a save");
    ent_set_revive_hook(0);
    keep_clear();
    ent_clear();
}

/* spawn_find's allow, for check_spawn: east of the origin only, and nowhere. */
static int spawn_east_only(float x, float z) { (void)z; return x > 0.0f; }
static int spawn_nowhere(float x, float z) { (void)x; (void)z; return 0; }
static void check_spawn(void)
{
    static Scene sc;
    static Scene other;
    static Instance in[2];
    static Water pond;
    Mesh *m[2];
    SpawnSpot want;
    SpawnId ids[SPAWN_MAX];
    SpawnId id;
    SpawnId old;
    Entity e;
    Entity me;
    Camera cam;
    float x, y, z;
    float d;
    int found;
    int i;
    int n;
    int ok;

    spawn_clear();
    m[0] = flat_quad(-600.0f, 600.0f, -600.0f, 600.0f, 0.0f);
    m[1] = side_quad(-600.0f, 600.0f, 0.0f, 200.0f, 200.0f);
    body_scene(&sc, in, m, 2);
    mem_zero(&other, sizeof(other));

    /* The pool: ids, a full pool, a freed entry's old id gone, the walk over it. */
    spawn_body(&e, 0.0f, 0.0f, 0.0f, 16.0f);
    ok = 1;
    for (i = 0; i < SPAWN_MAX; i++) {
        ids[i] = spawn_add(&sc, &e, 0.0f);
        ok = ok && ids[i] != 0 && spawn_get(ids[i]) != 0;
    }
    check_expect(ok && spawn_add(&sc, &e, 0.0f) == 0 && spawn_count() == SPAWN_MAX,
                 "the spawn pool did not hold SPAWN_MAX, or took one more");
    old = ids[3];
    spawn_remove(old);
    id = spawn_add(&sc, &e, 0.0f);
    check_expect(id != 0 && id != old && spawn_get(old) == 0 && spawn_get(id) == spawn_get(id),
                 "a freed spawn's old id still read as a spawn");
    n = 0;
    for (i = 0; (i = spawn_next(i, &id)) != 0;) {
        n += spawn_get(id) != 0;
    }
    check_expect(n == SPAWN_MAX, "spawn_next did not walk every spawn");
    spawn_clear();
    check_expect(spawn_count() == 0 && spawn_get(ids[0]) == 0, "spawn_clear left spawns");

    /* Leash and shift. */
    id = spawn_add(&sc, &e, 500.0f);
    old = spawn_add(&sc, &e, 0.0f);
    camera_set(&cam, 400.0f, 60.0f, 0.0f, 0.0f, 0.0f);
    spawn_frame(&sc, &cam);
    check_expect(spawn_get(id) && spawn_get(old), "a spawn inside its leash went");
    camera_set(&cam, 501.0f, 60.0f, 0.0f, 0.0f, 0.0f);
    spawn_frame(&sc, &cam);
    check_expect(!spawn_get(id) && spawn_get(old), "a spawn past its leash stayed, or one with none went");
    spawn_shift(&sc, 100.0f, -50.0f);
    check_expect(check_near(spawn_get(old)->x, -100.0f, 0.01f) && check_near(spawn_get(old)->z, 50.0f, 0.01f),
                 "an origin move did not move a spawn with the scene");

    /* Solid: another entity cannot walk into it; then another place, and another heap, empty the pool. */
    spawn_body(&me, -140.0f, 0.0f, 50.0f, 16.0f);
    check_expect(entity_blocked(&sc, &me, -120.0f, 50.0f) && !entity_blocked(&sc, &me, -160.0f, 50.0f),
                 "a spawned entity was not solid to another");
    /* The flags: 0 as before them; a ghost and a hidden entity are passed through. */
    check_expect(spawn_get(old)->flags == 0 && spawn_get(old)->residence == ENT_HOME_CHUNK
                 && entity_solid(spawn_get(old)), "a spawned entity's new fields were not zero");
    spawn_get(old)->flags = ENT_GHOST;
    check_expect(!entity_blocked(&sc, &me, -120.0f, 50.0f), "a ghost entity was solid");
    spawn_get(old)->flags = ENT_HIDDEN;
    check_expect(!entity_blocked(&sc, &me, -120.0f, 50.0f) && !entity_solid(spawn_get(old)),
                 "a hidden entity was solid");
    spawn_get(old)->flags = ENT_HOSTILE | ENT_MOVES;
    check_expect(entity_blocked(&sc, &me, -120.0f, 50.0f), "a hostile moving entity was not solid");
    spawn_get(old)->flags = 0;
    check_expect(spawn_entities(&other, &n) == 0 && n == 0, "the pool answered for a scene it is not in");
    id = spawn_add(&other, &e, 0.0f);
    check_expect(spawn_get(old) == 0 && spawn_get(id) && spawn_count() == 1,
                 "a spawn in another place kept the first place's");
    mem_temp_begin();
    mem_temp_end();
    check_expect(spawn_count() == 0 && spawn_get(id) == 0, "a new heap (a new place) kept the spawns");

    /* Where: in the ring, on the floor; nowhere past the floor's edge. */
    mem_zero(&want, sizeof(want));
    want.inner = 100.0f;
    want.outer = 300.0f;
    want.radius = 16.0f;
    want.height = 64.0f;
    want.climb = 32.0f;
    found = spawn_find(&sc, 0, &want, &x, &y, &z);
    d = df_sqrt(x * x + z * z);
    check_expect(found && y == 0.0f && check_near(d, 100.0f, 0.01f), "spawn_find did not stand one on the near ring's floor");
    /* Past the square's corners (848 out): no floor anywhere on the ring. */
    want.inner = 900.0f;
    want.outer = 1000.0f;
    check_expect(!spawn_find(&sc, 0, &want, &x, &y, &z), "spawn_find stood one off the floor's edge");

    /* Not in a wall: every try at the wall's x is refused. */
    want.inner = 100.0f;
    want.outer = 300.0f;
    ok = 1;
    for (i = 0; i < 16; i++) {
        want.seed = (df_u32)i;
        if (spawn_find(&sc, 0, &want, &x, &y, &z)) {
            ok = ok && (x < 200.0f - 16.0f + 0.5f || x > 200.0f + 16.0f - 0.5f);
        }
    }
    check_expect(ok, "spawn_find stood one in a wall");

    /* Crowded: a solid entity on the first spot moves the next spawn off it. */
    want.seed = 0;
    spawn_find(&sc, 0, &want, &x, &y, &z);
    spawn_body(&e, x, y, z, 16.0f);
    spawn_add(&sc, &e, 0.0f);
    found = spawn_find(&sc, 0, &want, &e.x, &e.y, &e.z);
    check_expect(found && (e.x - x) * (e.x - x) + (e.z - z) * (e.z - z) >= 32.0f * 32.0f,
                 "spawn_find stood one on another solid entity");
    spawn_clear();

    /* Dry: the pond over x < -100 is refused. */
    pond.x0 = -600.0f;
    pond.x1 = -100.0f;
    pond.z0 = -600.0f;
    pond.z1 = 600.0f;
    pond.y = 20.0f;
    sc.water = &pond;
    sc.nwater = 1;
    want.flags = SPAWN_DRY;
    ok = 1;
    n = 0;
    for (i = 0; i < 16; i++) {
        want.seed = (df_u32)i;
        if (spawn_find(&sc, 0, &want, &x, &y, &z)) {
            ok = ok && x > -100.0f;
            n++;
        }
    }
    check_expect(ok && n == 16, "spawn_find stood one in water, or found no dry spot");
    sc.water = 0;
    sc.nwater = 0;
    want.flags = 0;

    /* The game's own test (allow): every spot found passes it, and one that passes nothing finds nowhere. */
    want.allow = spawn_east_only;
    ok = 1;
    n = 0;
    for (i = 0; i < 16; i++) {
        want.seed = (df_u32)i;
        if (spawn_find(&sc, 0, &want, &x, &y, &z)) {
            ok = ok && x > 0.0f;
            n++;
        }
    }
    check_expect(ok && n == 16, "spawn_find stood one where the game's test refused it, or found nowhere it allowed");
    want.allow = spawn_nowhere;
    check_expect(!spawn_find(&sc, 0, &want, &x, &y, &z), "spawn_find stood one where the game's test refused every spot");
    want.allow = 0;

    /*
     * Unseen, from a camera at the origin looking along +z: every spot
     * found is outside the view, or east of the wall, where the camera
     * looking along +x cannot see through it.
     */
    camera_set(&cam, 0.0f, 60.0f, 0.0f, 0.0f, 0.0f);
    want.flags = SPAWN_UNSEEN;
    ok = 1;
    n = 0;
    for (i = 0; i < 16; i++) {
        float along;

        want.seed = (df_u32)i;
        if (spawn_find(&sc, &cam, &want, &x, &y, &z)) {
            along = z / df_sqrt(x * x + z * z);
            ok = ok && along < df_cos((camera_fov() * 0.5f) * (DF_TAU / 360.0f));
            n++;
        }
    }
    check_expect(ok && n == 16, "spawn_find stood one in the camera's view, or found nowhere out of it");
    camera_set(&cam, 0.0f, 60.0f, 0.0f, DF_TAU / 4.0f, 0.0f);
    want.inner = 250.0f;
    want.outer = 300.0f;
    ok = 1;
    n = 0;
    for (i = 0; i < 16; i++) {
        want.seed = (df_u32)i;
        if (spawn_find(&sc, &cam, &want, &x, &y, &z)) {
            float along;

            along = x / df_sqrt(x * x + z * z);
            ok = ok && (along < df_cos((camera_fov() * 0.5f) * (DF_TAU / 360.0f)) || x > 200.0f);
            n += x > 200.0f;
        }
    }
    check_expect(ok && n > 0, "spawn_find did not take a spot behind the wall, or took one in plain view");
    spawn_clear();
}

/*
 * A lift (docs/collision.md, Lifts): a floor, and a platform that is a
 * mover going up by rise in one second. dt is a slow frame's, the 233's.
 */
#define LIFT_DT (1.0f / 30.0f)

static void lift_scene(Scene *sc, Instance *in, Mover *lift, float rise)
{
    Mesh *m[2];

    m[0] = flat_quad(-400.0f, 400.0f, -400.0f, 400.0f, 0.0f);
    m[1] = flat_quad(-100.0f, 100.0f, -100.0f, 100.0f, 8.0f);
    body_scene(sc, in, m, 2);
    mem_zero(lift, sizeof(Mover));
    lift->inst = &in[1];
    lift->model = 1;
    lift->ty = rise;
    lift->secs = 1.0f;
    lift->next = -1;
    mover_init(lift, 1);
    sc->movers = lift;
    sc->nmovers = 1;
}

/* n frames of the body's step and then the movers', as a game's frame and draw_frame run them. */
static void lift_frames(Body *b, const Scene *sc, int n)
{
    int f;

    for (f = 0; f < n; f++) {
        body_step(b, sc, 0.0f, 0.0f, LIFT_DT);
        mover_step(sc, LIFT_DT);
    }
}

static void check_body_lifts(void)
{
    static Scene sc;
    static Instance in[2];
    static Mover lift;
    Body b;

    /* Stood on it: carried up with it, and down again, on its feet. */
    lift_scene(&sc, in, &lift, 224.0f);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, 0.0f, 8.0f, 0.0f);
    lift_frames(&b, &sc, 5);
    mover_start(&sc, 0);
    lift_frames(&b, &sc, 40);
    check_expect(check_near(b.feet[1], 232.0f, 0.5f) && b.grounded, "a body on a rising platform was not carried up");
    mover_start(&sc, 0);
    lift_frames(&b, &sc, 40);
    check_expect(check_near(b.feet[1], 8.0f, 0.5f) && b.grounded, "a body on a falling platform did not come down with it");
    /* Beside it, on the floor: it rises past and leaves the body where it stands. */
    body_place(&b, 300.0f, 0.0f, 0.0f);
    lift_frames(&b, &sc, 5);
    mover_start(&sc, 0);
    lift_frames(&b, &sc, 40);
    check_expect(check_near(b.feet[1], 0.0f, 0.5f), "a body beside a platform was carried with it");
    /* In the air over it, as it rises fast into the falling feet: it lands on it, not through it. */
    lift_scene(&sc, in, &lift, 600.0f);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, 0.0f, 60.0f, 0.0f);
    mover_start(&sc, 0);
    lift_frames(&b, &sc, 40);
    check_expect(check_near(b.feet[1], 608.0f, 0.5f) && b.grounded, "a body fell through a platform rising into its feet");
}

/*
 * Doors (docs/collision.md, Doors): a floor, and a door's leaf across the
 * way in the plane z 0, 80 wide and 120 tall, hinged at x -40 and swinging
 * a quarter turn in DOOR_SECS. Half way, it crosses the line x 0 at z 40.
 */
#define DOOR_SWING 1.57079633f
#define DOOR_SECS 1.0f
/* A walk's step a frame along z, and frames enough to go from z -100 past z +100 at it. */
#define DOOR_PACE 4.0f
#define DOOR_WALK 60

static void door_scene(Scene *sc, Instance *in, Mover *door)
{
    Mesh *m[2];

    m[0] = flat_quad(-400.0f, 400.0f, -400.0f, 400.0f, 0.0f);
    m[1] = upright_quad(0.0f, 80.0f, 0.0f, 120.0f, 0.0f);
    body_scene(sc, in, m, 2);
    in[1].x = -40.0f;
    mem_zero(door, sizeof(Mover));
    door->inst = &in[1];
    door->model = 1;
    door->ry = DOOR_SWING;
    door->secs = DOOR_SECS;
    door->next = -1;
    door->door = 1;
    mover_init(door, 1);
    sc->movers = door;
    sc->nmovers = 1;
}

/*
 * Slopes (docs/collision.md, Slopes): a floor, and a ramp from z
 * RAMP_FOOT rising RAMP_RISE at an angle, its foot across the way. A body
 * walks up one FALL.EXE walks up (under 74 degrees: the hold's cave slope
 * is 69) and is stopped by a steeper one.
 */
#define RAMP_FOOT 100.0f
#define RAMP_RISE 520.0f
#define RAMP_WALKABLE 1.204f
#define RAMP_TOO_STEEP 1.361f
/* Frames of walking at DOOR_PACE: far enough to go well up the ramp. */
#define RAMP_WALK 90

/* The body's feet after walking +z from z 0 into a ramp at angle radians from level. */
static float ramp_walk(float angle)
{
    static Scene sc;
    static Instance in[2];
    Mesh *m[2];
    float x[4], y[4], z[4];
    float run;
    Body b;
    int f;

    run = RAMP_RISE * df_cos(angle) / df_sin(angle);
    m[0] = flat_quad(-400.0f, 400.0f, -400.0f, 800.0f, 0.0f);
    x[0] = -200.0f; y[0] = 0.0f; z[0] = RAMP_FOOT;
    x[1] = 200.0f; y[1] = 0.0f; z[1] = RAMP_FOOT;
    x[2] = 200.0f; y[2] = RAMP_RISE; z[2] = RAMP_FOOT + run;
    x[3] = -200.0f; y[3] = RAMP_RISE; z[3] = RAMP_FOOT + run;
    m[1] = fan_mesh(x, y, z, 4, 0.0f, df_cos(angle), -df_sin(angle));
    body_scene(&sc, in, m, 2);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    body_place(&b, 0.0f, 0.0f, 0.0f);
    for (f = 0; f < RAMP_WALK; f++) {
        body_step(&b, &sc, 0.0f, DOOR_PACE, LIFT_DT);
    }
    return b.feet[1];
}

static void check_body_slopes(void)
{
    float up;
    float stopped;

    up = ramp_walk(RAMP_WALKABLE);
    stopped = ramp_walk(RAMP_TOO_STEEP);
    printf("slopes: up a 69-degree ramp to %.0f, at a 78-degree one %.0f\n", (double)up, (double)stopped);
    check_expect(up > RAMP_RISE * 0.25f, "a body did not walk up a 69-degree ramp, as FALL.EXE does");
    check_expect(stopped < WALK_STEP, "a body walked up a 78-degree ramp, steeper than FALL.EXE lets it");
}

/* A body put at x 0, z from, walking along z by dir for DOOR_WALK frames: where it ends along z. */
static float door_walk(Body *b, const Scene *sc, float from, float dir)
{
    int f;

    body_place(b, 0.0f, 0.0f, from);
    for (f = 0; f < DOOR_WALK; f++) {
        body_step(b, sc, 0.0f, DOOR_PACE * dir, LIFT_DT);
    }
    return b->feet[2];
}

static void check_body_doors(void)
{
    static Scene sc;
    static Instance in[2];
    static Mover door;
    Body b;
    float z;
    int f;

    door_scene(&sc, in, &door);
    body_init(&b, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(z < 0.0f && z > -2.0f * WALK_RADIUS, "a shut door did not stop a body at its face");
    /* Half way through its swing, the leaf across the path: no catch. */
    mover_start(&sc, 0);
    mover_step(&sc, DOOR_SECS * 0.5f);
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(door.state == MOVER_FORWARD && z > 100.0f, "a body caught on a swinging door");
    /* Open: through the doorway. */
    mover_step(&sc, DOOR_SECS);
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(door.state == MOVER_END && z > 100.0f, "a body could not walk through an open door");
    /*
     * Shut round a body standing where it shuts: not held, not pushed; it
     * walks out, and the door is solid to it again.
     */
    body_place(&b, 0.0f, 0.0f, 0.0f);
    body_step(&b, &sc, 0.0f, 0.0f, LIFT_DT);
    mover_start(&sc, 0);
    mover_step(&sc, DOOR_SECS);
    for (f = 0; f < DOOR_WALK / 4; f++) {
        body_step(&b, &sc, 0.0f, 0.0f, LIFT_DT);
    }
    check_expect(door.state == MOVER_START && df_absf(b.feet[0]) < 0.5f && df_absf(b.feet[2]) < 0.5f,
                 "a door shut round a body moved it");
    for (f = 0; f < DOOR_WALK; f++) {
        body_step(&b, &sc, 0.0f, -DOOR_PACE, LIFT_DT);
    }
    check_expect(b.feet[2] < -100.0f, "a body a door shut round could not walk out of it");
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(z < 0.0f, "a door shut round a body was not solid again once it was out");
    /* Kept open (a save, a block come back): open to collision too; kept shut, solid. */
    mover_set_end(&door, 1);
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(z > 100.0f, "a door restored open was solid");
    mover_set_end(&door, 0);
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(z < 0.0f, "a door restored shut let a body through");
    /* A mover that is no door (a lever, a lift, a portcullis) stays solid while it swings. */
    door.door = 0;
    sc.version++;
    mover_start(&sc, 0);
    mover_step(&sc, DOOR_SECS * 0.5f);
    z = door_walk(&b, &sc, -100.0f, 1.0f);
    check_expect(z < 100.0f, "a mover that is no door let a body through while it swung");
}

static int same(const char *a, const char *b)
{
    int i;

    for (i = 0; a[i] && a[i] == b[i]; i++) {
    }
    return a[i] == b[i];
}

static void check_format(void)
{
    char buf[64];

    log_format(buf, (int)sizeof(buf), "%d %u %x %s %c %%", -42, 7u, 0xbeefu, "ok", 'z');
    check_expect(same(buf, "-42 7 beef ok z %"), "log_format plain conversions");
    log_format(buf, (int)sizeof(buf), "[%5d][%-5d][%05d][%3s][%-3s]", 12, 12, -12, "a", "b");
    check_expect(same(buf, "[   12][12   ][-0012][  a][b  ]"), "log_format width and flags");
    log_format(buf, (int)sizeof(buf), "%.2f %.1f %.0f %f %.2f", 3.14159, -0.06, 2.5, 1.0, -0.001);
    check_expect(same(buf, "3.14 -0.1 3 1.00 0.00"), "log_format fixed point");
    log_format(buf, (int)sizeof(buf), "%.3s|%d", "abcdef", -2147483647 - 1);
    check_expect(same(buf, "abc|-2147483648"), "log_format precision and INT_MIN");
    check_expect(log_format(buf, 6, "%s", "longer than six") == 5 && same(buf, "longe"),
                 "log_format ran past its cap");
}

static int g_var;
static int g_hits;
static char g_last_arg[32];

static int get_var(void) { return g_var; }
static void set_var(int v) { g_var = v; }

static void probe_cmd(int argc, char **argv)
{
    g_hits++;
    g_last_arg[0] = 0;
    if (argc > 1) {
        int i;

        for (i = 0; argv[1][i] && i < 31; i++) {
            g_last_arg[i] = argv[1][i];
        }
        g_last_arg[i] = 0;
    }
}

static void type(const char *s)
{
    while (*s) {
        cmd_line_char(*s++);
    }
}

static void check_console(void)
{
    int i;

    check_format();

    /* Levels: a line past the level is not kept, a reply always is. */
    log_clear();
    log_set_level(LOG_WARN);
    log_print(LOG_INFO, "hidden %d", 1);
    log_print(LOG_WARN, "shown %d", 2);
    log_text(LOG_PRINT, "reply");
    check_expect(log_count() == 2, "log kept a line above its level");
    check_expect(same(log_get(0), "reply") && same(log_get(1), "warning: shown 2"),
                 "log lines or prefix wrong");
    check_expect(log_get_level(1) == LOG_WARN, "log lost a line's level");
    log_set_level(LOG_INFO);
    for (i = 0; i < LOG_LINES + 5; i++) {
        log_print(LOG_INFO, "line %d", i);
    }
    check_expect(log_count() == LOG_LINES, "log ring did not stop at LOG_LINES");
    check_expect(same(log_get(0), "line 260") && same(log_get(LOG_LINES - 1), "line 5"),
                 "log ring dropped the wrong end");
    log_text(LOG_PRINT, "tab\there");
    check_expect(same(log_get(0), "tab here"), "log kept a tab");

    /* Variables clamp, switches print on and off, and a toggle flips. */
    check_expect(cmd_var("probe_n", get_var, set_var, 10, 20, "test"), "cmd_var failed");
    check_expect(!cmd_var("probe_n", get_var, set_var, 10, 20, "test"), "cmd_var took a name twice");
    check_expect(cmd_add("probe", probe_cmd, "word", "test"), "cmd_add failed");
    log_clear();
    cmd_run("probe_n 99");
    check_expect(g_var == 20 && same(log_get(0), "probe_n 20"), "variable did not clamp");
    cmd_run("PROBE_N -5");
    check_expect(g_var == 10, "a command name was case sensitive");
    cmd_run("probe_n x");
    check_expect(g_var == 10 && same(log_get(0), "usage: probe_n 10..20"), "bad number was taken");
    check_expect(cmd_run("probe a; probe \"two words\" // probe c\n# probe d\nprobe e") == 3,
                 "cmd_run did not split commands and comments");
    check_expect(g_hits == 3 && same(g_last_arg, "e"), "cmd_run ran the wrong commands");
    cmd_run("probe \"two words\"");
    check_expect(same(g_last_arg, "two words"), "quotes did not keep one argument");
    /* A toggling switch flips on its bare name; a plain one only says what it is. */
    check_expect(cmd_var("zflip", get_var, set_var, 0, 1, "test") && cmd_toggles("zflip")
                 && !cmd_toggles("probe_n"), "cmd_toggles took a number, or refused a switch");
    g_var = 0;
    cmd_run("zflip");
    check_expect(g_var == 1 && same(log_get(0), "zflip on"), "a bare toggling switch did not flip on");
    cmd_run("zflip");
    check_expect(g_var == 0 && same(log_get(0), "zflip off"), "a bare toggling switch did not flip off");
    cmd_run("zflip on");
    cmd_run("zflip 1");
    check_expect(g_var == 1, "a toggling switch did not take a value");
    g_var = 15;
    cmd_run("probe_n");
    check_expect(g_var == 15, "a bare plain variable changed");
    cmd_run("nosuch");
    check_expect(same(log_get(0), "unknown command nosuch, help lists them"), "unknown command reply");

    /* The typed line: editing, Enter, history walk, and the saved draft. */
    type("probe one");
    cmd_line_key(CMD_KEY_HOME);
    cmd_line_key(CMD_KEY_DELETE);
    cmd_line_char('P');
    cmd_line_key(CMD_KEY_END);
    cmd_line_key(CMD_KEY_BACK);
    cmd_line_char('E');
    check_expect(same(cmd_line_text(), "Probe onE") && cmd_line_cursor() == 9, "line editing");
    cmd_line_key(CMD_KEY_ENTER);
    check_expect(same(cmd_line_text(), "") && same(g_last_arg, "onE"), "Enter did not run the line");
    type("probe two");
    cmd_line_key(CMD_KEY_ENTER);
    type("probe two");
    cmd_line_key(CMD_KEY_ENTER);
    check_expect(cmd_history_count() == 2 && same(cmd_history(0), "probe two")
                 && same(cmd_history(1), "Probe onE"), "history kept a repeat or lost a line");
    type("draft");
    cmd_line_key(CMD_KEY_UP);
    check_expect(same(cmd_line_text(), "probe two"), "Up did not recall the newest");
    cmd_line_key(CMD_KEY_UP);
    cmd_line_key(CMD_KEY_UP);
    check_expect(same(cmd_line_text(), "Probe onE"), "Up went past the oldest");
    cmd_line_key(CMD_KEY_DOWN);
    cmd_line_key(CMD_KEY_DOWN);
    check_expect(same(cmd_line_text(), "draft"), "Down did not give back the draft");
    cmd_line_key(CMD_KEY_KILL);

    /* Completion: one match fills in, several stop at their common start. */
    type("probe_");
    cmd_line_key(CMD_KEY_TAB);
    check_expect(same(cmd_line_text(), "probe_n "), "Tab did not complete a single match");
    cmd_line_key(CMD_KEY_KILL);
    type("pro");
    cmd_line_key(CMD_KEY_TAB);
    check_expect(same(cmd_line_text(), "probe"), "Tab did not stop at the common start");
    cmd_line_key(CMD_KEY_KILL);
    type("help probe_");
    cmd_line_key(CMD_KEY_TAB);
    check_expect(same(cmd_line_text(), "help probe_n "), "Tab did not complete after help");
    cmd_line_key(CMD_KEY_KILL);
    type("probe probe_");
    cmd_line_key(CMD_KEY_TAB);
    check_expect(same(cmd_line_text(), "probe probe_"), "Tab completed a plain argument");
    cmd_line_key(CMD_KEY_KILL);
    log_clear();
}

/* Bytes of one level-0 upload, no chain, 8-bit: the side squared. */
static df_u32 square_bytes(int side, int cutout)
{
    return (df_u32)side * (df_u32)side * (cutout ? 2u : 1u);
}

static df_u8 g_mip_out[MIP_MAX_BYTES];
static df_u8 g_mip_ref[MIP_MAX_BYTES];

/*
 * Independent byte-lane oracle: separate input/output, ordinary integer
 * division, no packed sums. This catches errors that nearest-palette or
 * 1555 conversion could hide. The production path still shrinks in place.
 */
static void mip_rgba_reference(const df_u32 *src, df_u32 *dst, int side)
{
    int x;
    int y;
    int c;
    int half;

    half = side >> 1;
    for (y = 0; y < half; y++) {
        for (x = 0; x < half; x++) {
            int at;
            df_u32 pixel;

            at = 2 * y * side + 2 * x;
            pixel = 0;
            for (c = 0; c < 4; c++) {
                unsigned int sum;

                sum = ((src[at] >> (8 * c)) & 255u)
                    + ((src[at + 1] >> (8 * c)) & 255u)
                    + ((src[at + side] >> (8 * c)) & 255u)
                    + ((src[at + side + 1] >> (8 * c)) & 255u);
                pixel |= ((sum + 2u) / 4u) << (8 * c);
            }
            dst[y * half + x] = pixel;
        }
    }
}

/* All buffers have guards; only the first half-size square may change. */
static df_u32 g_rgba_src[256 * 256 + 2];
static df_u32 g_rgba_ref[256 * 256 + 2];
static df_u32 g_rgba_got[256 * 256 + 2];

static void mip_rgba_pattern(df_u32 *p, int side, int pattern)
{
    df_u32 seed;
    int i;

    seed = 0x853c49e6u;
    for (i = 0; i < side * side; i++) {
        seed = seed * 1664525u + 1013904223u;
        switch (pattern) {
        case 0: p[i] = 0; break;
        case 1: p[i] = 0xffffffffu; break;
        case 2: p[i] = seed; break;
        case 3:
            /* Every lane sums to 2: one final rounding must give 1. */
            p[i] = ((i / side) % 2 == 0 && i % 2 == 0) ? 0x02020202u : 0;
            break;
        case 4:
            p[i] = (seed & 0x00ffffffu) | ((i & 1) ? 0x7f000000u : 0x80000000u);
            break;
        default:
            p[i] = (i & 1) ? 0xff00ff00u : 0x00ff00ffu;
            break;
        }
    }
    if (pattern == 6) {
        int x;
        int y;
        int c;

        /*
         * At side 64 and up, each channel sees every possible sum
         * 0..1020, including every rounding residue and alpha's 127/128
         * boundary. Rotate the four contributors to vary lane order.
         */
        for (i = 0; i < side * side; i++) {
            p[i] = 0;
        }
        for (y = 0; y < side / 2; y++) {
            for (x = 0; x < side / 2; x++) {
                int at;
                int block;

                at = 2 * y * side + 2 * x;
                block = y * (side / 2) + x;
                for (c = 0; c < 4; c++) {
                    int sum;
                    int j;

                    sum = (block + c * 257) % 1021;
                    for (j = 0; j < 4; j++) {
                        int corner;
                        int value;

                        corner = (j + block + c) & 3;
                        value = sum > 255 ? 255 : sum;
                        p[at + (corner / 2) * side + (corner & 1)] |= (df_u32)value << (8 * c);
                        sum -= value;
                    }
                }
            }
        }
    }
}

static void check_mip_rgba_mmx(void)
{
    volatile float nine;
    int side;
    int pattern;
    int mode;
    int offset;
    int ok;

    nine = 9.0f;
    mip_set_mmx(0);
    check_expect(!mip_mmx(), "mipmmx 0 did not force the scalar path");
    mip_set_mmx(1);
    check_expect(mip_mmx() == cpu_has_mmx() && mix_has_mmx() == cpu_has_mmx(),
                 "mip averaging and sound do not share the guarded CPU capability");
    ok = 1;
    for (side = 2; side <= 256; side <<= 1) {
        for (pattern = 0; pattern < 7; pattern++) {
            /*
             * Offsets 0 and 1 exercise both u32 alignments modulo 8,
             * independent of the linker's alignment of these arrays.
             */
            for (offset = 0; offset < 2; offset++) {
                memset(g_rgba_src, 0xa5, sizeof(g_rgba_src));
                mip_rgba_pattern(g_rgba_src + offset, side, pattern);
                memcpy(g_rgba_ref, g_rgba_src, sizeof(g_rgba_ref));
                mip_rgba_reference(g_rgba_src + offset, g_rgba_ref + offset, side);
                for (mode = 0; mode < 2; mode++) {
                    memcpy(g_rgba_got, g_rgba_src, sizeof(g_rgba_got));
                    mip_set_mmx(mode);
                    mip_halve_rgba(g_rgba_got + offset, side);
                    /* FSQRT must run before any other helper can mask a missing EMMS. */
                    if (df_sqrt(nine) != 3.0f) {
                        ok = 0;
                    }
                    if (memcmp(g_rgba_got, g_rgba_ref, sizeof(g_rgba_got)) != 0) {
                        ok = 0;
                    }
                }
            }
        }
    }
    check_expect(ok, "scalar/auto RGBA averaging differs from the byte oracle or overwrites its output");

    /* Feed each result directly to the next level, retaining all guards. */
    memset(g_rgba_src, 0x5a, sizeof(g_rgba_src));
    mip_rgba_pattern(g_rgba_src + 1, 256, 2);
    memcpy(g_rgba_ref, g_rgba_src, sizeof(g_rgba_ref));
    memcpy(g_rgba_got, g_rgba_src, sizeof(g_rgba_got));
    mip_set_mmx(1);
    for (side = 256; side >= 2; side >>= 1) {
        memcpy(g_rgba_src, g_rgba_ref, sizeof(g_rgba_src));
        mip_rgba_reference(g_rgba_src + 1, g_rgba_ref + 1, side);
        mip_halve_rgba(g_rgba_got + 1, side);
        check_expect(df_sqrt(nine) == 3.0f, "mip averaging did not release the x87 stack");
        check_expect(memcmp(g_rgba_got, g_rgba_ref, sizeof(g_rgba_got)) == 0,
                     "successive in-place RGBA levels lost a source texel or guard");
    }
    memcpy(g_rgba_src, g_rgba_got, sizeof(g_rgba_src));
    mip_halve_rgba(g_rgba_got + 1, 1);
    mip_halve_rgba(g_rgba_got + 1, 0);
    mip_halve_rgba(g_rgba_got + 1, -2);
    mip_halve_rgba(g_rgba_got + 1, 3);
    mip_halve_rgba(g_rgba_got + 1, 512);
    mip_halve_rgba(0, 4);
    check_expect(memcmp(g_rgba_src, g_rgba_got, sizeof(g_rgba_src)) == 0,
                 "RGBA averaging touched a bad shape or the final 1x1 level");
    printf("mip averaging: MMX %s; scalar/auto compared with byte oracle\n",
           cpu_has_mmx() ? "found" : "missing (auto uses scalar)");
}

/* Original fixed rectangles, planar palette reads, and one truncating divide. */
static void mip_box_reference(const df_u8 *index, int w, int h, int cols, int rows,
                               const df_u8 *pr, const df_u8 *pg, const df_u8 *pb, df_u8 *rgb)
{
    int bw;
    int bh;
    int x;
    int y;

    bw = w / cols;
    bh = h / rows;
    for (y = 0; y < rows; y++) {
        for (x = 0; x < cols; x++) {
            int r, g, b, i, j, at;

            r = g = b = 0;
            for (j = 0; j < bh; j++) {
                for (i = 0; i < bw; i++) {
                    df_u8 c;

                    c = index[(y * bh + j) * w + x * bw + i];
                    r += pr[c];
                    g += pg[c];
                    b += pb[c];
                }
            }
            at = (y * cols + x) * 3;
            rgb[at] = (df_u8)(r / (bw * bh));
            rgb[at + 1] = (df_u8)(g / (bw * bh));
            rgb[at + 2] = (df_u8)(b / (bw * bh));
        }
    }
}

static void check_mip_box_mmx(void)
{
    /* w,h,cols,rows: full rows, odd tails, crop, no-op scale and huge sums. */
    static const int shapes[][4] = {
        { 1, 1, 1, 1 }, { 1, 256, 1, 1 }, { 2, 1, 1, 1 }, { 8, 8, 1, 1 },
        { 2, 256, 1, 1 }, { 3, 256, 1, 1 }, { 7, 17, 1, 1 },
        { 8, 256, 8, 8 }, { 9, 9, 8, 8 }, { 15, 17, 8, 8 },
        { 17, 9, 8, 8 }, { 31, 33, 8, 8 }, { 63, 65, 8, 8 },
        { 64, 64, 8, 8 }, { 65, 63, 8, 8 }, { 127, 129, 8, 8 },
        { 255, 253, 8, 8 }, { 256, 256, 8, 8 }, { 256, 256, 1, 1 },
        { 256, 255, 1, 1 }, { 256, 256, 256, 256 }
    };
    df_u8 pr[256], pg[256], pb[256];
    volatile float nine;
    df_u32 seed;
    unsigned int k;
    int i, pattern, align, mode, ok;

    for (i = 0; i < 256; i++) {
        pr[i] = (df_u8)(i * 37);
        pg[i] = (df_u8)(i * 13 + 29);
        pb[i] = (df_u8)(255 - i);
    }
    pr[0] = 10; pg[0] = 20; pb[0] = 30; /* Index zero is not transparency. */
    pr[1] = 1; pg[1] = 3; pb[1] = 5;   /* Odd sums distinguish truncation. */
    pr[255] = pg[255] = pb[255] = 255;
    nine = 9.0f;
    mip_set_box_mmx(0);
    check_expect(!mip_box_mmx(), "mipboxmmx 0 did not select scalar sums");
    mip_set_mmx(0);
    mip_set_pack_mmx(0);
    mip_set_box_mmx(1);
    check_expect(mip_box_mmx() == cpu_has_mmx() && !mip_mmx() && !mip_pack_mmx(),
                 "indexed box MMX bypasses CPU detection or depends on another preference");
    seed = 0xf5e3b921u;
    ok = 1;
    for (k = 0; k < sizeof(shapes) / sizeof(shapes[0]); k++) {
        int w, h, cols, rows;

        w = shapes[k][0]; h = shapes[k][1];
        cols = shapes[k][2]; rows = shapes[k][3];
        for (pattern = 0; pattern < 5; pattern++) {
            for (align = 0; align < 8; align++) {
                df_u8 *src;
                int offset;

                src = (df_u8 *)g_rgba_src + align;
                offset = (align * 3 + pattern) & 7;
                memset(g_rgba_src, 0x3c, sizeof(g_rgba_src));
                for (i = 0; i < w * h; i++) {
                    seed = seed * 1664525u + 1013904223u;
                    switch (pattern) {
                    case 0: src[i] = 0; break;
                    case 1: src[i] = 255; break;
                    case 2: src[i] = (df_u8)(i & 1); break;
                    case 3: src[i] = (df_u8)(seed >> 24); break;
                    default:
                        /* The right/bottom fringe must never join a block. */
                        src[i] = i % w >= (w / cols) * cols || i / w >= (h / rows) * rows ? 255 : 1;
                        break;
                    }
                }
                memset(g_rgba_ref, 0xa5, sizeof(g_rgba_ref));
                mip_box_reference(src, w, h, cols, rows, pr, pg, pb, (df_u8 *)g_rgba_ref + offset);
                for (mode = 0; mode < 2; mode++) {
                    int result;

                    memset(g_rgba_got, 0xa5, sizeof(g_rgba_got));
                    mip_set_box_mmx(mode);
                    result = mip_box_rgb(src, w, h, cols, rows, pr, pg, pb, (df_u8 *)g_rgba_got + offset);
                    if (df_sqrt(nine) != 3.0f || !result
                        || memcmp(g_rgba_got, g_rgba_ref, sizeof(g_rgba_got)) != 0) {
                        ok = 0;
                    }
                }
            }
        }
    }
    check_expect(ok, "indexed scalar/auto block means differ in raw RGB, truncation, crop, sums or guards");
    /* Same caller-owned palette address, changed contents: no stale word LUT. */
    memset(g_rgba_src, 0, 64);
    mip_set_box_mmx(1);
    check_expect(mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 1, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && ((df_u8 *)g_rgba_got)[0] == 10 && ((df_u8 *)g_rgba_got)[2] == 30,
                 "a box did not preserve index zero's ordinary palette colour");
    pr[0] = 211; pg[0] = 223; pb[0] = 227;
    check_expect(mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 1, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && ((df_u8 *)g_rgba_got)[0] == 211 && ((df_u8 *)g_rgba_got)[1] == 223
                 && ((df_u8 *)g_rgba_got)[2] == 227, "indexed word palette did not refresh");
    memcpy(g_rgba_ref, g_rgba_got, sizeof(g_rgba_ref));
    check_expect(!mip_box_rgb(0, 8, 8, 1, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 257, 8, 1, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 8, 0, 1, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 0, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 9, 1, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 1, 9, pr, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 1, 1, 0, pg, pb, (df_u8 *)g_rgba_got)
                 && !mip_box_rgb((df_u8 *)g_rgba_src, 8, 8, 1, 1, pr, pg, pb, 0)
                 && memcmp(g_rgba_ref, g_rgba_got, sizeof(g_rgba_ref)) == 0,
                 "bad indexed box arguments changed the output");
    mip_set_mmx(1);
    mip_set_pack_mmx(1);
    mip_set_box_mmx(1);
    printf("indexed box means: MMX %s, scalar/auto raw RGB, crop and wide sums\n",
           cpu_has_mmx() ? "found" : "missing (auto uses scalar)");
}

/* Independent packing oracle: byte channels, division and multiplication. */
static void mip_pack_reference(const df_u8 *rgba, df_u32 count, df_u8 *out)
{
    df_u32 i;

    for (i = 0; i < count; i++) {
        const df_u8 *p;
        unsigned int value;

        p = rgba + i * 4u;
        value = (p[3] / 128u) * 32768u + (p[0] / 8u) * 1024u
              + (p[1] / 8u) * 32u + p[2] / 8u;
        out[i * 2u] = (df_u8)(value % 256u);
        out[i * 2u + 1u] = (df_u8)(value / 256u);
    }
}

static void mip_pack_pattern(df_u8 *rgba, df_u32 count, int pattern)
{
    static const df_u8 alpha[8] = { 0, 1, 126, 127, 128, 129, 254, 255 };
    df_u32 seed;
    df_u32 i;

    seed = 0x32f870b5u;
    for (i = 0; i < count; i++) {
        df_u8 *p;
        int c;

        p = rgba + i * 4u;
        switch (pattern) {
        case 0:
            for (c = 0; c < 4; c++) {
                seed = seed * 1664525u + 1013904223u;
                p[c] = (df_u8)(seed >> 24);
            }
            break;
        case 1:
            /* At 65536 texels, every alpha meets every red value. */
            p[0] = (df_u8)i;
            p[1] = (df_u8)(i * 37u);
            p[2] = (df_u8)(255u - i);
            p[3] = (df_u8)(i >> 8);
            break;
        case 2:
            /*
             * Every possible 1555 output word, with nonzero low colour
             * bits to discard and alpha 127/128 on either side of its
             * threshold. In particular, catch signed-pack saturation of
             * 0x8000..0xffff and swapping R/B or adjacent output words.
             */
            p[0] = (df_u8)(((i >> 10) & 31u) * 8u + ((i >> 5) & 7u));
            p[1] = (df_u8)(((i >> 5) & 31u) * 8u + ((i >> 2) & 7u));
            p[2] = (df_u8)((i & 31u) * 8u + (i & 7u));
            p[3] = (i & 32768u) ? 128 : 127;
            break;
        default:
            p[0] = (i & 8u) ? 255 : 0;
            p[1] = (i & 16u) ? 255 : 0;
            p[2] = (i & 32u) ? 255 : 0;
            p[3] = alpha[i & 7u];
            break;
        }
    }
}

static void check_mip_pack_mmx(void)
{
    static const df_u32 counts[] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 255, 256, 257,
        1023, 1024, 1025, 65533, 65534, 65535, 65536
    };
    volatile float nine;
    unsigned int k;
    int pattern;
    int align;
    int mode;
    int ok;

    nine = 9.0f;
    mip_set_mmx(0);
    mip_set_pack_mmx(1);
    check_expect(!mip_mmx() && mip_pack_mmx() == cpu_has_mmx(),
                 "packing MMX depends on the averaging preference or bypasses CPU detection");
    mip_set_mmx(1);
    mip_set_pack_mmx(0);
    check_expect(!mip_pack_mmx() && mip_mmx() == cpu_has_mmx(),
                 "forcing scalar packing also disabled mip averaging");
    ok = 1;
    for (k = 0; k < sizeof(counts) / sizeof(counts[0]); k++) {
        for (pattern = 0; pattern < 4; pattern++) {
            for (align = 0; align < 8; align++) {
                df_u8 *src;
                int offset;

                /*
                 * Reuse the raw averaging buffers, with byte offsets:
                 * each input and output alignment modulo eight occurs.
                 * All bytes beyond the exact output (including the
                 * scalar tail), and before it, must keep their sentinel.
                 */
                src = (df_u8 *)g_rgba_src + align;
                offset = (align * 3 + pattern) & 7;
                memset(g_rgba_src, 0x3c, sizeof(g_rgba_src));
                mip_pack_pattern(src, counts[k], pattern);
                memcpy(g_rgba_ref, g_rgba_src, sizeof(g_rgba_src));
                memset(g_mip_ref, 0xa5, sizeof(g_mip_ref));
                mip_pack_reference(src, counts[k], g_mip_ref + offset);
                for (mode = 0; mode < 2; mode++) {
                    memset(g_mip_out, 0xa5, sizeof(g_mip_out));
                    mip_set_pack_mmx(mode);
                    mip_pack_1555(src, counts[k], g_mip_out + offset);
                    /* No helper call between the MMX batch and x87. */
                    if (df_sqrt(nine) != 3.0f) {
                        ok = 0;
                    }
                    if (memcmp(g_mip_out, g_mip_ref, sizeof(g_mip_out)) != 0
                        || memcmp(g_rgba_src, g_rgba_ref, sizeof(g_rgba_src)) != 0) {
                        ok = 0;
                    }
                }
            }
        }
    }
    check_expect(ok, "scalar/auto 1555 packing differs from the byte oracle or damages source/guards");
    memcpy(g_mip_ref, g_mip_out, sizeof(g_mip_ref));
    mip_pack_1555(0, 4, g_mip_out);
    mip_pack_1555((const df_u8 *)g_rgba_src, 4, 0);
    check_expect(memcmp(g_mip_ref, g_mip_out, sizeof(g_mip_out)) == 0,
                 "1555 packing wrote through a null input");
    mip_set_pack_mmx(1);
    printf("cutout packing: MMX %s; scalar/auto compared with byte oracle\n",
           cpu_has_mmx() ? "found" : "missing (auto uses scalar)");
}

/*
 * Compare every dropped prefix and single level with the scalar full
 * chain, including clear cutouts and MIP_GLASS. This exercises the real
 * build dispatcher, top-level shortcuts, bleed, alpha and palette paths,
 * with averaging and packing forced scalar or permitted MMX separately.
 */
static void check_mip_build_mmx(void)
{
    static df_u8 pic[256 * 256];
    df_u8 pr[256];
    df_u8 pg[256];
    df_u8 pb[256];
    df_u32 seed;
    int side;
    int pattern;
    int cutout;
    int i;
    int ok;
    int mode;

    for (i = 0; i < 256; i++) {
        pr[i] = (df_u8)i;
        pg[i] = (df_u8)(i * 37);
        pb[i] = (df_u8)(255 - i);
    }
    seed = 0x195e43b1u;
    ok = 1;
    for (side = 1; side <= 256; side <<= 1) {
        for (pattern = 0; pattern < 5; pattern++) {
            for (i = 0; i < side * side; i++) {
                seed = seed * 1664525u + 1013904223u;
                switch (pattern) {
                case 0: pic[i] = 0; break;
                case 1: pic[i] = MIP_GLASS; break;
                case 2: pic[i] = (i & 1) ? 0 : MIP_GLASS; break;
                case 3: pic[i] = (df_u8)(seed >> 24); break;
                default: pic[i] = i % 17 ? 0 : 173; break;
                }
            }
            for (cutout = 0; cutout < 2; cutout++) {
                df_u32 bytes;
                df_u32 offset;
                int drop;
                int s;

                mip_set_mmx(0);
                mip_set_pack_mmx(0);
                bytes = mip_build(pic, side, cutout, 0, 1, pr, pg, pb, g_mip_ref);
                check_expect(bytes == mip_texels(side, 0, 1) * (cutout ? 2u : 1u),
                             "scalar mip reference chain has the wrong size");
                offset = 0;
                for (s = side, drop = 0; s > 0; s >>= 1, drop++) {
                    int chain;

                    for (chain = 0; chain < 2; chain++) {
                        df_u32 expected;
                        df_u32 n;

                        expected = mip_texels(side, drop, chain) * (cutout ? 2u : 1u);
                        /* Exercise each kernel independently and together. */
                        for (mode = 0; mode < 4; mode++) {
                            mip_set_mmx(mode & 1);
                            mip_set_pack_mmx(mode & 2);
                            n = mip_build(pic, side, cutout, drop, chain, pr, pg, pb, g_mip_out);
                            if (n != expected || memcmp(g_mip_out, g_mip_ref + offset, expected) != 0) {
                                ok = 0;
                            }
                        }
                    }
                    offset += (df_u32)(s * s) * (cutout ? 2u : 1u);
                }
            }
        }
    }
    check_expect(ok, "scalar and auto mip builds differ in a chain, dropped level, cutout or glass");
    /* Restore the engine's default preference for the remaining checks. */
    mip_set_mmx(1);
    mip_set_pack_mmx(1);
}

/*
 * A cutout's full level the plain way, every texel's 3 x 3 gathered,
 * wrapping: what mip_build's span-limited bleed (only within each row's
 * opaque span and a texel either side) must write, bit for bit.
 */
static void mip_reference(const df_u8 *pic, int side, const df_u8 *pr, const df_u8 *pg,
                          const df_u8 *pb, df_u8 *out)
{
    int m;
    int x;
    int y;

    m = side - 1;
    for (y = 0; y < side; y++) {
        for (x = 0; x < side; x++) {
            df_u16 pix;
            df_u8 c;

            c = pic[y * side + x];
            if (c) {
                pix = (df_u16)(0x8000u | ((pr[c] >> 3) << 10) | ((pg[c] >> 3) << 5) | (pb[c] >> 3));
            } else {
                int r, g, b, n, dx, dy;

                r = g = b = n = 0;
                for (dy = -1; dy <= 1; dy++) {
                    for (dx = -1; dx <= 1; dx++) {
                        df_u8 k;

                        k = pic[((y + dy) & m) * side + ((x + dx) & m)];
                        if (k) {
                            r += pr[k];
                            g += pg[k];
                            b += pb[k];
                            n++;
                        }
                    }
                }
                pix = n ? (df_u16)((((r / n) >> 3) << 10) | (((g / n) >> 3) << 5) | ((b / n) >> 3)) : 0;
            }
            out[(y * side + x) * 2] = (df_u8)(pix & 0xff);
            out[(y * side + x) * 2 + 1] = (df_u8)(pix >> 8);
        }
    }
}

/*
 * Sprites made up, of every side, small and wide, in the corner (their
 * bleed wraps round the edges) and in the middle, with gaps: the full
 * level alone (the card's sharpen) and the first of a chain are the
 * reference's.
 */
static void check_mip_spans(void)
{
    static df_u8 pic[256 * 256];
    df_u8 pr[256];
    df_u8 pg[256];
    df_u8 pb[256];
    df_u32 seed;
    int side;
    int k;
    int ok;

    seed = 12345u;
    for (k = 0; k < 256; k++) {
        pr[k] = (df_u8)(k * 7);
        pg[k] = (df_u8)(k * 13);
        pb[k] = (df_u8)(255 - k);
    }
    ok = 1;
    for (side = 1; side <= 256; side <<= 1) {
        for (k = 0; k < 6; k++) {
            int x0, y0, w, h, x, y, i;

            for (i = 0; i < side * side; i++) {
                pic[i] = 0;
            }
            seed = seed * 1664525u + 1013904223u;
            w = 1 + (int)((seed >> 8) % (df_u32)side);
            h = 1 + (int)((seed >> 16) % (df_u32)side);
            x0 = (k & 1) ? 0 : (int)((seed >> 4) % (df_u32)side);
            y0 = (k & 2) ? 0 : (int)((seed >> 12) % (df_u32)side);
            for (y = 0; y < h; y++) {
                for (x = 0; x < w; x++) {
                    seed = seed * 1664525u + 1013904223u;
                    /* A third clear inside too, as a sprite's outline is. */
                    pic[((y0 + y) % side) * side + (x0 + x) % side] = (df_u8)((seed >> 24) % 3u ? (seed >> 16) & 255u : 0u);
                }
            }
            mip_reference(pic, side, pr, pg, pb, g_mip_ref);
            ok = ok && mip_build(pic, side, 1, 0, 0, pr, pg, pb, g_mip_out) == (df_u32)side * (df_u32)side * 2u;
            for (i = 0; ok && i < side * side * 2; i++) {
                ok = g_mip_out[i] == g_mip_ref[i];
            }
            ok = ok && mip_build(pic, side, 1, 0, 1, pr, pg, pb, g_mip_out) > 0;
            for (i = 0; ok && i < side * side * 2; i++) {
                ok = g_mip_out[i] == g_mip_ref[i];
            }
        }
    }
    check_expect(ok, "a cutout's full level, alone or atop its chain, is not the plain 3 x 3 bleed");
}

/*
 * The player's texture detail (docs/memory.md, Detail): the levels each
 * kind of picture gives up, never below MIP_MIN_SIDE, and the load's
 * budget for a place at each level of walls and sprites, by hand.
 */
static void check_detail(void)
{
    /* Two 256 walls and a 64 one; a 256 sprite sheet and a 32 one. */
    static const int side[5] = { 256, 256, 64, 256, 32 };
    static const df_u8 cut[5] = { 0, 0, 0, 1, 1 };
    /* Bytes at a picture's own side and its halves, square_bytes: side * side, twice for a cutout. */
    static const df_u32 walls[3] = { 4096u * 2u + 256u, 16384u * 2u + 1024u, 65536u * 2u + 4096u };
    static const df_u32 sprites[3] = { 8192u + 128u, 32768u + 512u, 131072u + 2048u };
    int drop[5];
    int w;
    int sp;
    df_u32 n;

    check_expect(mip_wall_detail() == MIP_DETAIL_HIGH && mip_sprite_detail() == MIP_DETAIL_HIGH,
                 "texture detail did not start at High");
    check_expect(mip_detail_drop(256, 0) == 0 && mip_detail_drop(256, 1) == 0,
                 "High detail took a level off");
    mip_set_detail(MIP_DETAIL_MEDIUM, MIP_DETAIL_LOW);
    check_expect(mip_detail_drop(256, 0) == 1 && mip_detail_drop(16, 0) == 1 && mip_detail_drop(8, 0) == 0
                 && mip_detail_drop(256, 1) == 2 && mip_detail_drop(16, 1) == 1 && mip_detail_drop(4, 1) == 0,
                 "detail did not take its levels, or went below MIP_MIN_SIDE");
    mip_set_detail(7, -3);
    check_expect(mip_wall_detail() == MIP_DETAIL_HIGH && mip_sprite_detail() == MIP_DETAIL_LOW,
                 "detail out of range was not clamped");
    /* Room for all at full size: each level of each kind is its own size, the two apart. */
    for (w = MIP_DETAIL_LOW; w <= MIP_DETAIL_HIGH; w++) {
        for (sp = MIP_DETAIL_LOW; sp <= MIP_DETAIL_HIGH; sp++) {
            mip_set_detail(w, sp);
            n = mip_budget(side, cut, 5, 8u * 1024u * 1024u, square_bytes, drop);
            check_expect(n == walls[w] + sprites[sp]
                         && drop[0] == 2 - w && drop[1] == 2 - w && drop[2] == 2 - w
                         && drop[3] == 2 - sp && drop[4] == 2 - sp,
                         "the budget at a detail level was not the pictures' sizes at it");
        }
    }
    /*
     * Short of room at Low walls: the walls still give MIP_WALL_GRACE more
     * before the sheet gives one, counted from their Low size; then it is
     * the largest, the sheet.
     */
    mip_set_detail(MIP_DETAIL_LOW, MIP_DETAIL_HIGH);
    n = mip_budget(side, cut, 5, walls[0] + sprites[2] - 1u, square_bytes, drop);
    check_expect(drop[0] == 3 && drop[1] == 2 && drop[3] == 0 && n == 1024u + 4096u + 256u + sprites[2],
                 "a Low wall did not give a level before a High sprite");
    /* The walls at their grace (16, 16, and the 64 one at MIP_MIN_SIDE), and room for the sheet at half. */
    n = mip_budget(side, cut, 5, 256u * 2u + 64u + 32768u + 2048u, square_bytes, drop);
    check_expect(drop[0] == 4 && drop[1] == 4 && drop[2] == 3 && drop[3] == 1 && drop[4] == 0
                 && n == 256u * 2u + 64u + 32768u + 2048u,
                 "past the walls' grace the largest did not give");
    mip_set_detail(MIP_DETAIL_HIGH, MIP_DETAIL_HIGH);
}

static void check_mip(void)
{
    df_u8 pr[256];
    df_u8 pg[256];
    df_u8 pb[256];
    df_u8 pic[16];
    int side[3];
    df_u8 cut[3];
    int drop[3];
    df_u32 n;
    int i;

    check_expect(mip_texels(256, 0, 1) == 87381u && mip_texels(256, 1, 0) == 16384u
                 && mip_texels(4, 0, 1) == 21u && mip_texels(3, 0, 1) == 0u,
                 "mip_texels counted the levels wrong");
    check_expect(MIP_MAX_BYTES >= 2u * mip_texels(256, 0, 1), "MIP_MAX_BYTES is short");
    for (i = 0; i < 256; i++) {
        pr[i] = 255;
        pg[i] = 0;
        pb[i] = (df_u8)i;
    }
    pr[1] = 0;   pg[1] = 0;   pb[1] = 0;
    pr[2] = 255; pg[2] = 255; pb[2] = 255;
    pr[3] = 128; pg[3] = 128; pb[3] = 128;
    pr[4] = 200; pg[4] = 0;   pb[4] = 0;
    /* A 4 x 4 checker of black and white texels. */
    for (i = 0; i < 16; i++) {
        pic[i] = (df_u8)((((i & 3) + (i >> 2)) & 1) ? 2 : 1);
    }
    n = mip_build(pic, 4, 0, 0, 1, pr, pg, pb, g_mip_out);
    check_expect(n == 21u, "8-bit chain was not 16 + 4 + 1 bytes");
    for (i = 0; i < 16 && g_mip_out[i] == pic[i]; i++) {
    }
    check_expect(i == 16, "8-bit chain changed the full level");
    check_expect(g_mip_out[16] == 3 && g_mip_out[19] == 3 && g_mip_out[20] == 3,
                 "a black and white texel mean did not map to the grey entry");
    n = mip_build(pic, 4, 0, 1, 0, pr, pg, pb, g_mip_out);
    check_expect(n == 4u && g_mip_out[0] == 3, "drop 1 without a chain was not one 2 x 2 level");
    /* A cutout: one red texel in a transparent 4 x 4. */
    for (i = 0; i < 16; i++) {
        pic[i] = 0;
    }
    pic[5] = 4;
    n = mip_build(pic, 4, 1, 0, 1, pr, pg, pb, g_mip_out);
    check_expect(n == 42u, "cutout chain was not (16 + 4 + 1) x 2 bytes");
    check_expect(g_mip_out[10] == 0x00 && g_mip_out[11] == (0x8000u | (25u << 10)) >> 8,
                 "the opaque cutout texel lost its colour or alpha");
    check_expect(g_mip_out[0] == 0x00 && g_mip_out[1] == (25u << 10) >> 8,
                 "a transparent neighbour did not take the red, or kept alpha");
    check_expect(g_mip_out[30] == 0x00 && g_mip_out[31] == 0x00,
                 "a transparent texel two away from the sprite was not black");
    check_expect((g_mip_out[33] & 0x80) == 0, "a quarter-covered texel came out opaque");
    /* The budget: the largest picture loses its top level first. */
    side[0] = 256;
    side[1] = 256;
    side[2] = 64;
    cut[0] = 0;
    cut[1] = 0;
    cut[2] = 0;
    n = mip_budget(side, cut, 3, 65536u + 65536u + 4096u, square_bytes, drop);
    check_expect(n == 65536u + 65536u + 4096u && drop[0] == 0 && drop[1] == 0 && drop[2] == 0,
                 "budget shrank pictures that fit");
    n = mip_budget(side, cut, 3, 65536u + 65536u + 4095u, square_bytes, drop);
    check_expect(n == 16384u + 65536u + 4096u && drop[0] == 1 && drop[1] == 0 && drop[2] == 0,
                 "budget did not drop the first largest picture once");
    /*
     * A sprite last: a 256 wall and a 256 sprite (twice its bytes) a
     * little short of room. The wall gives first, though the sprite is
     * larger; only past MIP_WALL_GRACE levels does the sprite give one.
     */
    side[0] = 256;
    side[1] = 256;
    side[2] = 0;
    cut[0] = 0;
    cut[1] = 1;
    n = mip_budget(side, cut, 3, 65536u + 131072u - 1u, square_bytes, drop);
    check_expect(drop[0] == 1 && drop[1] == 0 && n == 16384u + 131072u,
                 "the budget took the sprite's level before the wall's");
    n = mip_budget(side, cut, 3, 4096u + 131072u - 1u, square_bytes, drop);
    check_expect(drop[0] == MIP_WALL_GRACE && drop[1] == 1 && n == 4096u + 32768u,
                 "the wall did not give its grace before the sprite gave one level");
    side[1] = 256;
    side[2] = 64;
    cut[1] = 0;
    cut[2] = 1;
    side[1] = 0;
    n = mip_budget(side, cut, 3, 100u, square_bytes, drop);
    check_expect(drop[0] == 5 && drop[1] == 0 && drop[2] == 3 && n == 64u + 128u,
                 "budget went below MIP_MIN_SIDE or counted a missing picture");
    /*
     * Glass: Daggerfall's palette has black at 0 and at MIP_GLASS. A
     * window's glass must stay MIP_GLASS down the chain, where at least
     * half a texel is glass, and filtering must never make it elsewhere.
     */
    {
        static df_u8 chain[MIP_MAX_BYTES];
        df_u8 win[16];
        int k;

        for (i = 0; i < 256; i++) {
            pr[i] = (df_u8)i;
            pg[i] = (df_u8)i;
            pb[i] = (df_u8)i;
        }
        pr[0] = pg[0] = pb[0] = 0;
        pr[MIP_GLASS] = pg[MIP_GLASS] = pb[MIP_GLASS] = 0;
        /* Rows of 4: the left half glass, the right half grey 200, and one glass texel there. */
        for (k = 0; k < 16; k++) {
            win[k] = (df_u8)((k % 4) < 2 ? MIP_GLASS : 200);
        }
        win[3] = MIP_GLASS;
        n = mip_build(win, 4, 0, 0, 1, pr, pg, pb, chain);
        check_expect(n == 21u && chain[16] == MIP_GLASS && chain[18] == MIP_GLASS
                     && chain[17] != MIP_GLASS && chain[19] != MIP_GLASS,
                     "a window's glass did not stay glass at half size, or a quarter became glass");
        check_expect(chain[20] == MIP_GLASS || chain[20] == 0, "the last level is not dark");
    }
}

/*
 * A 400-unit wall at z = 100 seen from the origin, a light 40 units in
 * front of it with radius 50 (reach 150 at the default x3): one decal,
 * in the wall's plane, cut to the square around the 145-unit circle,
 * seen from the camera's side. The same light behind the wall lights
 * nothing. The falloff picture is 0 at its corner and warm at its
 * centre. A sprite at the light is brighter than the ambient; a flat
 * that gives light is white; lights off is white.
 */
/* A light does not reach a face past another model (lightshadow). */
static void check_light_shadow(void)
{
    static const float wx[4] = { -200.0f, 200.0f, 200.0f, -200.0f };
    static const float wy[4] = { -200.0f, -200.0f, 200.0f, 200.0f };
    static const float wz[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    Mesh *sheet;
    Instance models[2];
    Light light;
    Scene scene;

    sheet = fan_mesh(wx, wy, wz, 4, 0.0f, 0.0f, -1.0f);
    check_expect(sheet != 0, "shadow meshes were not allocated");
    if (!sheet) {
        return;
    }
    /* The lit wall at z 100, the light at z 60, and a wall between at z 80. */
    place_at(&models[0], sheet, 0.0f, 0.0f, 100.0f);
    place_at(&models[1], sheet, 0.0f, 0.0f, 80.0f);
    mem_zero(&light, sizeof(light));
    light.z = 60.0f;
    light.radius = 50.0f;
    mem_zero(&scene, sizeof(scene));
    scene.models = models;
    scene.nmodels = 1;
    scene.lights = &light;
    scene.nlights = 1;
    light_set_on(1);
    light_set_range(3);
    light_set_shadow(1);
    check_expect(light_build(&scene) == 1, "a wall in the open did not get its decal");
    scene.nmodels = 2;
    check_expect(light_build(&scene) == 1, "a wall in front of the light did not get its own decal");
    {
        const Decal *d;
        int n;
        int k;
        int far_lit;

        n = light_decals(0, &d);
        far_lit = 0;
        for (k = 0; k < n; k++) {
            far_lit += d[k].cz > 90.0f;
        }
        check_expect(n == 1 && !far_lit, "a light reached a wall through the wall in front of it");
    }
    light_set_shadow(0);
    check_expect(light_build(&scene) == 2, "with lightshadow off the light does not reach through");
    light_set_shadow(1);
    light_build(0);
}

/*
 * The falloff pictures (docs/lighting.md, Black fill; The lamps in one
 * pass). Past light_lit of its half side a picture has no colour, less
 * the two texels of margin, so the octagon a decal is cut to loses
 * nothing; the highest band is all black and lays no decal. A street
 * lamp's picture and its core, one pass each, multiply to the two passes
 * of the plain picture they replaced, to within a step of RGB 565; the
 * core's own border is black, so its small decal has no edge.
 */
static void check_light_pictures(void)
{
    static df_u16 plain[LIGHT_TEX * LIGHT_TEX];
    static df_u16 lamp[LIGHT_TEX * LIGHT_TEX];
    static df_u16 core[LIGHT_CORE_TEX * LIGHT_CORE_TEX];
    float worst;
    int stray;
    int cores;
    int border;
    int v;

    worst = 0.0f;
    stray = 0;
    cores = 0;
    border = 0;
    for (v = 0; v < LIGHT_VARIANTS; v++) {
        float k;
        int x;
        int y;

        light_texture(v, plain);
        light_texture_lamp(v, lamp);
        k = light_core(v);
        if (k > 0.0f) {
            cores++;
            light_texture_core(v, core);
            for (x = 0; x < LIGHT_CORE_TEX; x++) {
                border += core[x] != 0 || core[(LIGHT_CORE_TEX - 1) * LIGHT_CORE_TEX + x] != 0
                    || core[x * LIGHT_CORE_TEX] != 0 || core[x * LIGHT_CORE_TEX + LIGHT_CORE_TEX - 1] != 0;
            }
        }
        for (y = 0; y < LIGHT_TEX; y++) {
            for (x = 0; x < LIGHT_TEX; x++) {
                float px;
                float py;
                float rho;
                float want;
                float got;
                float a;
                float b;

                px = ((float)x + 0.5f) / (float)LIGHT_TEX * 2.0f - 1.0f;
                py = ((float)y + 0.5f) / (float)LIGHT_TEX * 2.0f - 1.0f;
                rho = df_sqrt(px * px + py * py);
                /* A texel wholly past the lit circle, its own half diagonal allowed for. */
                if (rho - 1.5f / (float)LIGHT_TEX > light_lit(v, 0)) {
                    stray += plain[y * LIGHT_TEX + x] != 0;
                }
                if (rho - 1.5f / (float)LIGHT_TEX > light_lit(v, 1)) {
                    stray += lamp[y * LIGHT_TEX + x] != 0;
                }
                /* Red, the strongest: two layers of the plain picture against lamp times core. */
                want = 1.0f + (float)(plain[y * LIGHT_TEX + x] >> 11) / 31.0f;
                want *= want;
                a = (float)(lamp[y * LIGHT_TEX + x] >> 11) / 31.0f;
                b = 0.0f;
                if (k > 0.0f && df_absf(px) < k && df_absf(py) < k) {
                    int cx;
                    int cy;

                    cx = df_ifloor((px / k + 1.0f) * 0.5f * (float)LIGHT_CORE_TEX);
                    cy = df_ifloor((py / k + 1.0f) * 0.5f * (float)LIGHT_CORE_TEX);
                    b = (float)(core[cy * LIGHT_CORE_TEX + cx] >> 11) / 31.0f;
                }
                got = (1.0f + a) * (1.0f + b);
                worst = df_absf(got - want) > worst ? df_absf(got - want) : worst;
            }
        }
    }
    printf("light pictures: lit to %.2f of the half side (band 0), band %d black, %d bands with a core (band 0's %.2f wide); lamp x core within %.3f of two passes\n",
           (double)light_lit(0, 0), LIGHT_VARIANTS - 1, cores, (double)light_core(0), (double)worst);
    check_expect(stray == 0, "a falloff picture has colour past where its decals are cut");
    check_expect(light_lit(0, 0) > 0.5f && light_lit(0, 0) < 0.97f && light_lit(LIGHT_VARIANTS - 1, 0) == 0.0f,
                 "the lit part of a falloff picture is not what the cut expects");
    check_expect(cores > 0 && border == 0, "a lamp's core picture is missing, or not black at its border");
    check_expect(worst < 0.2f, "a lamp's one pass and its core are not the two passes they replace");
}

static void check_lights(void)
{
    static const float wx[4] = { -200.0f, 200.0f, 200.0f, -200.0f };
    static const float wy[4] = { -200.0f, -200.0f, 200.0f, 200.0f };
    static const float wz[4] = { 100.0f, 100.0f, 100.0f, 100.0f };
    static df_u16 tex[LIGHT_TEX * LIGHT_TEX];
    Instance model;
    Flat sprites[2];
    Light light;
    Scene scene;
    Mesh *wall;
    const Decal *d;
    const float *c;
    df_u32 amb;
    df_u32 lit;
    int n;
    int k;
    int ok;

    wall = fan_mesh(wx, wy, wz, 4, 0.0f, 0.0f, -1.0f);
    check_expect(wall != 0, "light wall was not allocated");
    if (!wall) {
        return;
    }
    place_at(&model, wall, 0.0f, 0.0f, 0.0f);
    mem_zero(sprites, sizeof(sprites));
    sprites[0].z = 60.0f;
    sprites[0].w = 16.0f;
    sprites[0].h = 16.0f;
    sprites[1] = sprites[0];
    sprites[1].glow = 1;
    mem_zero(&light, sizeof(light));
    light.z = 60.0f;
    light.radius = 50.0f;
    mem_zero(&scene, sizeof(scene));
    scene.models = &model;
    scene.nmodels = 1;
    scene.sprites = sprites;
    scene.nsprites = 2;
    scene.lights = &light;
    scene.nlights = 1;
    light_set_on(1);
    light_set_range(3);
    check_expect(light_build(&scene) == 1 && light_count() == 1, "the wall did not get one decal");
    {
        const float *kept;
        df_u32 epoch;

        /* A rebuild of the same place reuses its buffers... */
        kept = light_corners();
        light_build(&scene);
        check_expect(light_corners() == kept, "a rebuild of the same place did not reuse its decals");
        /* ...but not after a temp heap ended: they died with it (mem_epoch). */
        epoch = mem_epoch();
        mem_temp_begin();
        mem_temp_end();
        check_expect(mem_epoch() != epoch, "a temp heap did not move the heap epoch");
        light_build(&scene);
        check_expect(light_corners() != kept && light_decal_total() == 1,
                     "the next place's decals were written into the last place's buffers");
    }
    n = light_decals(0, &d);
    /* A whole pool on one wall: the octagon round where its picture has colour. */
    ok = n == 1 && d[0].n == 8 && d[0].nz < -0.99f && d[0].d > 0.0f;
    c = light_corners();
    for (k = 0; ok && k < d[0].n; k++) {
        const float *q;

        q = &c[(d[0].first + k) * LIGHT_CORNER];
        ok = check_near(q[2], 100.0f, 0.01f) && q[0] > -146.0f && q[0] < 146.0f
            && q[3] >= -0.001f && q[3] <= 1.001f && q[4] >= -0.001f && q[4] <= 1.001f;
    }
    check_expect(ok, "the decal is not the wall's octagon around the light");
    check_light_pictures();
    /* A steady light is full; a flame wavers between its low and full, and moves. */
    {
        int lo;
        int hi;
        int k;

        check_expect(light_flicker(0, 1.234f) == LIGHT_FLICKER_FULL, "a steady light flickers");
        light.flicker = 1;
        lo = LIGHT_FLICKER_FULL;
        hi = 0;
        for (k = 0; k < 200; k++) {
            int v;

            v = light_flicker(0, (float)k * 0.037f);
            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
        }
        check_expect(lo >= LIGHT_FLICKER_LOW && hi <= LIGHT_FLICKER_FULL && hi - lo > 30,
                     "a flame does not waver within its range");
        light.flicker = 0;
    }
    amb = light_ambient_rgb();
    lit = light_sprite_rgb(0);
    check_expect(((lit >> 16) & 255) > ((amb >> 16) & 255) && ((lit >> 16) & 255) >= ((lit >> 8) & 255)
                 && light_sprite_rgb(1) == 0xffffffu,
                 "sprite light is not ambient raised by a warm light, or a glowing flat is not white");
    /*
     * The eye's light (gfx_eye_light): a point where sprite 0 stands gets
     * sprite 0's colour, by the same sum worked out on the call; out of
     * every light's reach, the ambient. Outdoors, the daylight raised by
     * the lit lamps as the sprite is, and the daylight itself where none
     * reaches or the lamps are out.
     */
    check_expect(light_point_rgb(sprites[0].x, sprites[0].y, sprites[0].z) == lit
                 && light_point_rgb(0.0f, 0.0f, -500.0f) == amb,
                 "the light at a point is not a sprite's there, or out of reach not the ambient");
    {
        const df_u32 moon = 0x404060u;
        df_u32 here;

        scene.outdoor = 1;
        light_set_lamps(255);
        light_build(&scene);
        here = light_point_over(sprites[0].x, sprites[0].y, sprites[0].z, moon);
        check_expect(here == light_sprite_over(0, moon) && here != moon
                     && light_point_over(0.0f, 0.0f, -500.0f, moon) == moon,
                     "outdoors the light at a point is not a sprite's there under the lamps");
        light_set_lamps(0);
        check_expect(light_point_over(sprites[0].x, sprites[0].y, sprites[0].z, moon) == moon,
                     "outdoors a point was raised by lamps that are out");
        light_set_lamps(255);
        scene.outdoor = 0;
        light_build(&scene);
    }
    /* Its ease: halfway in half the span, all of it past the span, a snap at once, nothing in no time. */
    {
        float state[3] = {0.0f, 0.0f, 0.0f};
        df_u32 c;

        c = light_ease_rgb(state, 0xffffffu, LIGHT_EYE_EASE * 0.5f, LIGHT_EYE_EASE);
        check_expect(((c >> 16) & 255u) >= 127u && ((c >> 16) & 255u) <= 128u && (c & 255u) == ((c >> 16) & 255u),
                     "the eye's light did not ease halfway in half its span");
        check_expect(light_ease_rgb(state, 0xffffffu, LIGHT_EYE_EASE * 2.0f, LIGHT_EYE_EASE) == 0xffffffu,
                     "the eye's light did not arrive past its span");
        check_expect(light_ease_rgb(state, 0x204060u, -1.0f, LIGHT_EYE_EASE) == 0x204060u
                     && light_ease_rgb(state, 0x204060u, 0.0f, LIGHT_EYE_EASE) == 0x204060u,
                     "a snap did not take the eye's light at once, or no time moved it");
    }
    /*
     * A light's colour (Light.rgb): the plain pictures are white, so a
     * light's pool is its tint alone; one of its own is its tint and
     * colours a sprite beside it; none is a torch's.
     */
    {
        static df_u16 white[LIGHT_TEX * LIGHT_TEX];
        const df_u32 teal = 0x40a0c0u;
        df_u32 c;

        light_texture(0, white);
        c = white[(LIGHT_TEX / 2) * LIGHT_TEX + LIGHT_TEX / 2];
        check_expect((c >> 11) == 31u && ((c >> 5) & 63u) == 63u && (c & 31u) == 31u,
                     "the plain falloff picture is not white at its middle");
        check_expect(light_tint(0) == ((df_u32)df_iround(0.80f * 255.0f) << 8 | 0xff0000u
                                      | (df_u32)df_iround(0.55f * 255.0f)),
                     "a light with no colour of its own is not a torch's");
        light.rgb = teal;
        light_build(&scene);
        c = light_point_rgb(sprites[0].x, sprites[0].y, sprites[0].z);
        check_expect(light_tint(0) == teal && (c & 255u) > ((c >> 16) & 255u) && ((c >> 8) & 255u) > ((c >> 16) & 255u),
                     "a light's own colour is not its tint, or does not colour a sprite beside it");
        light.rgb = 0;
        light_build(&scene);
    }
    light_set_on(0);
    check_expect(light_sprite_rgb(0) == 0xffffffu && light_ambient_rgb() == 0xffffffu
                 && light_point_rgb(sprites[0].x, sprites[0].y, sprites[0].z) == 0xffffffu,
                 "lights off did not draw full bright");
    light_set_on(1);
    light.z = 140.0f;
    check_expect(light_build(&scene) == 0, "a light behind the wall lit its front");
    light_texture(0, tex);
    check_expect(tex[0] == 0 && tex[LIGHT_TEX * LIGHT_TEX - 1] == 0
                 && (tex[(LIGHT_TEX / 2) * LIGHT_TEX + LIGHT_TEX / 2] >> 11) == 31,
                 "the falloff picture is not 0 at its corner and full red at its centre");
    light_build(0);
}

static int red_of(df_u32 c)
{
    return (int)((c >> 16) & 255u);
}

static int blue_of(df_u32 c)
{
    return (int)(c & 255u);
}

/* The world clock and the light by the hour (docs/daylight.md). */
static void check_daylight(void)
{
    Daylight dl;
    df_u32 table[DAYLIGHT_STEPS + 1];
    int h;
    int m;
    int i;
    int ok;

    clock_set_scale(60);
    /* The calendar: the 1st of Midyear, 3E 405, is summer and a Sundas. */
    {
        int y, mo, d, day;

        clock_set_date(405, 5, 0);
        clock_date(&y, &mo, &d);
        check_expect(y == 405 && mo == 5 && d == 0 && clock_season() == CLOCK_SUMMER
                     && df_eq(clock_month_name(mo), "Midyear") && df_eq(clock_weekday_name(clock_weekday()), "Sundas"),
                     "the 1st of Midyear 405 is not a summer Sundas");
        day = clock_day();
        clock_set_minute(1439.0f);
        clock_advance(1.0f);
        clock_advance(1.0f);
        check_expect(clock_day() == day + 1, "midnight did not turn the day");
        clock_set_minute(-30.0f);
        check_expect(clock_day() == day + 1, "setting the hour moved the date");
        clock_set_date(405, 11, 29);
        clock_set_minute(1439.5f);
        clock_advance(1.0f);
        clock_date(&y, &mo, &d);
        check_expect(y == 406 && mo == 0 && d == 0 && clock_season() == CLOCK_WINTER,
                     "the last day of Evening Star did not turn into a winter new year");
        clock_set_season(CLOCK_FALL);
        clock_date(&y, &mo, &d);
        check_expect(y == 406 && mo == 8 && d == 0 && clock_season() == CLOCK_FALL
                     && df_eq(clock_month_name(mo), "Hearthfire"),
                     "season fall is not the 1st of Hearthfire");
        clock_set_date(405, 5, 0);
    }
    /*
     * The calendar a game installs: the default is Tamriel's exactly; a
     * calendar of its own is read through, its week runs on across months,
     * a broken one is refused, and the default comes back.
     */
    {
        Calendar c;
        Calendar now;
        int y, mo, d, day;

        clock_calendar_default(&c);
        check_expect(c.nmonths == 12 && c.nweekdays == 7 && c.week_restarts == 1
                     && c.month[0].days == 30 && c.month[11].season == CLOCK_WINTER
                     && df_eq(c.month[5].name, "Midyear") && df_eq(c.weekday[6], "Loredas")
                     && df_eq(c.era, "3E") && c.start_year == 405 && c.start_month == 5
                     && c.start_day == 0 && clock_year_days() == 360,
                     "the default calendar is not Tamriel's");
        clock_set_minute(600.0f);
        /* Three months, 10 + 20 + 5 days, a week of 4 running on; starts on the 3rd of month 1, year 7. */
        c.nmonths = 3;
        c.month[0].days = 10;
        c.month[0].season = CLOCK_WINTER;
        c.month[1].days = 20;
        c.month[1].season = CLOCK_SUMMER;
        c.month[2].days = 5;
        c.month[2].season = CLOCK_FALL;
        c.nweekdays = 4;
        c.week_restarts = 0;
        c.start_year = 7;
        c.start_month = 1;
        c.start_day = 2;
        check_expect(clock_set_calendar(&c), "a calendar of three months was refused");
        clock_date(&y, &mo, &d);
        check_expect(y == 7 && mo == 1 && d == 2 && clock_year_days() == 35
                     && clock_day() == 7 * 35 + 10 + 2 && clock_season() == CLOCK_SUMMER
                     && check_near(clock_minute(), 600.0f, 0.01f)
                     && df_eq(clock_month_name(1), "Sun's Dawn") && df_eq(clock_month_name(3), ""),
                     "the installed calendar's start date, season or time of day is wrong");
        check_expect(clock_weekday() == (7 * 35 + 12) % 4, "the week did not run on across months");
        clock_date_of(clock_day_of(7, 2, 4), &y, &mo, &d);
        check_expect(y == 7 && mo == 2 && d == 4, "clock_day_of and clock_date_of disagree");
        clock_date_of(clock_day_of(7, 2, 5), &y, &mo, &d);
        check_expect(y == 8 && mo == 0 && d == 0, "a day past the year did not carry into the next");
        clock_set_season(CLOCK_FALL);
        clock_date(&y, &mo, &d);
        check_expect(y == 7 && mo == 2 && d == 0, "season fall is not the first fall month");
        day = clock_day();
        clock_set_season(CLOCK_SPRING);
        check_expect(clock_day() == day, "a season no month has moved the date");
        now = c;
        now.month[1].days = 0;
        check_expect(!clock_set_calendar(&now) && clock_year_days() == 35,
                     "a month of no days was taken");
        now = c;
        now.start_day = 20;
        check_expect(!clock_set_calendar(&now), "a start day past its month was taken");
        check_expect(clock_set_calendar(0) && clock_year_days() == 360 && clock_months() == 12,
                     "the default did not come back");
        clock_calendar(&now);
        clock_calendar_default(&c);
        check_expect(now.nmonths == c.nmonths && df_eq(now.month[11].name, c.month[11].name)
                     && now.week_restarts == 1, "clock_calendar is not the default after a reset");
        /* Byte for byte, padding and name tails included: what a game's check compares. */
        {
            int i;

            for (i = 0; i < (int)sizeof(c) && ((df_u8 *)&now)[i] == ((df_u8 *)&c)[i]; i++) {
            }
            check_expect(i == (int)sizeof(c), "clock_calendar and the default differ in a byte");
        }
        clock_set_date(405, 5, 0);
    }
    clock_set_minute(1439.0f);
    clock_advance(2.0f);
    check_expect(check_near(clock_minute(), 1439.0f, 0.01f), "a two second frame moved the clock");
    clock_advance(0.75f);
    clock_advance(0.75f);
    check_expect(check_near(clock_minute(), 0.5f, 0.01f), "the clock did not run past midnight");
    clock_set_minute(-30.0f);
    clock_hm(&h, &m);
    check_expect(h == 23 && m == 30, "minus half an hour is not 23:30");
    clock_set_scale(0);
    clock_advance(0.5f);
    check_expect(check_near(clock_minute(), 1410.0f, 0.01f), "a stopped clock moved");
    clock_set_scale(CLOCK_SCALE);
    clock_set_minute(720.0f);
    /* A game's own time (clock_set_driven): the frame moves nothing and reports what the game moved. */
    {
        int day;

        clock_set_driven(1);
        check_expect(clock_driven() && check_near(clock_advance(0.5f), 0.0f, 0.001f) && check_near(clock_minute(), 720.0f, 0.01f),
                     "a driven clock moved by itself");
        clock_set_minute(750.0f);
        clock_set_driven(1);
        check_expect(check_near(clock_advance(0.0f), 30.0f, 0.01f),
                     "a driven clock did not report the game's half hour, or saying driven again lost it");
        check_expect(check_near(clock_advance(0.5f), 0.0f, 0.001f), "a driven clock reported the same minutes twice");
        day = clock_day();
        clock_set_day(day + 1);
        clock_set_minute(30.0f);
        check_expect(check_near(clock_advance(0.5f), CLOCK_DAY + 30.0f - 750.0f, 0.01f), "a driven clock did not report a night's rest");
        clock_set_day(day);
        check_expect(check_near(clock_advance(0.5f), 0.0f, 0.001f), "a driven clock set back reported minutes");
        clock_set_scale(600);
        check_expect(clock_scale() == 600 && check_near(clock_advance(0.5f), 0.0f, 0.001f) && check_near(clock_minute(), 30.0f, 0.01f),
                     "a driven clock's scale moved it");
        clock_set_driven(0);
        clock_set_scale(CLOCK_SCALE);
        check_expect(!clock_driven() && check_near(clock_advance(0.5f), 0.1f, 0.001f), "a clock given back to the frame did not run");
        clock_set_minute(720.0f);
    }

    daylight_at(720.0f, &dl);
    check_expect(dl.sun && dl.ky > 0.8f && dl.kz < -0.4f && dl.lamps == 0.0f,
                 "noon is not a high sun in the south with the lamps out");
    check_expect(dl.kr > 0.9f && dl.ar > 0.4f && dl.ar < 0.6f, "noon is not a white sun on a mid ambient");
    daylight_at(420.0f, &dl);
    check_expect(dl.sun && dl.kx > 0.9f && dl.ky > 0.0f && dl.kr > dl.kb * 1.5f,
                 "seven is not a low orange sun in the east");
    daylight_at(1020.0f, &dl);
    check_expect(dl.sun && dl.kx < -0.9f, "seventeen is not a sun in the west");
    daylight_at(0.0f, &dl);
    check_expect(!dl.sun && dl.ky > 0.7f && dl.lamps == 1.0f && dl.ab > dl.ar,
                 "midnight is not a high moon, lamps lit, a blue ambient");
    daylight_table(&dl, table);
    ok = 1;
    for (i = 1; i <= DAYLIGHT_STEPS; i++) {
        ok = ok && red_of(table[i]) >= red_of(table[i - 1]) && blue_of(table[i]) >= blue_of(table[i - 1]);
    }
    check_expect(ok && table[DAYLIGHT_STEPS] != table[0], "a face nearer the key is not brighter");
    daylight_at(420.0f, &dl);
    /* Looking west, the low eastern sun is behind the camera and on the flats' faces. */
    check_expect(red_of(daylight_sprite(&dl, -1.0f, 0.0f)) > red_of(daylight_sprite(&dl, 1.0f, 0.0f)),
                 "a flat facing the sun is not brighter than one with the sun behind it");
    /* The day and the night rows meet at midnight. */
    daylight_at(0.0f, &dl);
    {
        Daylight late;

        daylight_at(1439.9f, &late);
        check_expect(check_near(late.ar, dl.ar, 0.01f) && check_near(late.kb, dl.kb, 0.01f),
                     "the light jumps at midnight");
    }
}

/*
 * A game's tint (daylight_set_tint, docs/daylight.md, A game's tint). The
 * colours are made up for the test: the game's own are its rules, not the
 * engine's. None leaves the light exactly as it was.
 */
static const float g_tint_land_day[3] = { 0.5f, 1.0f, 0.25f };
static const float g_tint_land_night[3] = { 0.25f, 0.5f, 1.0f };
static const float g_tint_sky_day[3] = { 0.75f, 1.0f, 1.0f };
static const float g_tint_sky_night[3] = { 0.5f, 0.5f, 0.75f };
static const float g_tint_fog_day[3] = { 1.0f, 0.5f, 1.0f };
static const df_u8 g_tint_own_day[3] = { 120, 110, 100 };
static const df_u8 g_tint_own_night[3] = { 30, 20, 10 };
/* A horizon colour to make the fog's from. */
#define TINT_TEST_HR 200
#define TINT_TEST_HG 100
#define TINT_TEST_HB 50
/* The ease's length in the tests, real seconds or game minutes, and a day and hour to start it at. */
#define TINT_TEST_SECONDS 2.0f
#define TINT_TEST_MINUTES 60.0f
#define TINT_TEST_DAY 10
#define TINT_TEST_MINUTE 600.0f

static void tint_test_fill(DaylightTint *t)
{
    int c;

    daylight_tint_none(t);
    for (c = 0; c < 3; c++) {
        t->day[DAYLIGHT_LAND][c] = g_tint_land_day[c];
        t->night[DAYLIGHT_LAND][c] = g_tint_land_night[c];
        t->day[DAYLIGHT_SKY][c] = g_tint_sky_day[c];
        t->night[DAYLIGHT_SKY][c] = g_tint_sky_night[c];
        t->day[DAYLIGHT_FOG][c] = g_tint_fog_day[c];
        t->night[DAYLIGHT_FOG][c] = g_tint_sky_night[c];
    }
}

/* The land's red multiplier at noon now: the tinted ambient over the plain one. */
static float tint_test_red(void)
{
    Daylight plain;
    Daylight dl;

    daylight_at(720.0f, &plain);
    dl = plain;
    daylight_tint_light(&dl);
    return dl.ar / plain.ar;
}

static void check_daylight_tint(void)
{
    DaylightTint t;
    Daylight plain;
    Daylight dl;
    df_u32 before[DAYLIGHT_STEPS + 1];
    df_u32 after[DAYLIGHT_STEPS + 1];
    int r;
    int g;
    int b;
    int i;
    int same;

    /* None: the light, the sky and the fog exactly as untinted. */
    daylight_set_tint(0, 0.0f, DAYLIGHT_EASE_SECONDS);
    check_expect(!daylight_tinted(), "no tint is shown as one");
    daylight_at(720.0f, &plain);
    daylight_table(&plain, before);
    dl = plain;
    daylight_tint_light(&dl);
    daylight_table(&dl, after);
    same = 1;
    for (i = 0; i <= DAYLIGHT_STEPS; i++) {
        same = same && before[i] == after[i];
    }
    r = TINT_TEST_HR;
    g = TINT_TEST_HG;
    b = TINT_TEST_HB;
    daylight_tint_fog(0.0f, 0.0f, &r, &g, &b);
    check_expect(same && daylight_tint_sky(0.0f) == 0xffffffu && r == TINT_TEST_HR && g == TINT_TEST_HG
                     && b == TINT_TEST_HB,
                 "no tint changes the light, the sky or the fog");

    /* At once: the land by day at noon, by night at midnight, key and ambient alike. */
    tint_test_fill(&t);
    daylight_set_tint(&t, 0.0f, DAYLIGHT_EASE_SECONDS);
    dl = plain;
    daylight_tint_light(&dl);
    check_expect(daylight_tinted() && check_near(dl.ar, plain.ar * g_tint_land_day[0], 0.0001f)
                     && check_near(dl.ag, plain.ag * g_tint_land_day[1], 0.0001f)
                     && check_near(dl.kb, plain.kb * g_tint_land_day[2], 0.0001f),
                 "the land's tint by day is not on the key and the ambient");
    daylight_at(0.0f, &plain);
    dl = plain;
    daylight_tint_light(&dl);
    check_expect(check_near(dl.ar, plain.ar * g_tint_land_night[0], 0.0001f)
                     && check_near(dl.kb, plain.kb * g_tint_land_night[2], 0.0001f),
                 "the land's tint at night is not the night's");
    /* The land may brighten (a moonlit night) up to DAYLIGHT_TINT_LAND_MOST; the sky stays at most white. */
    {
        DaylightTint bright;
        int c;

        daylight_tint_none(&bright);
        for (c = 0; c < 3; c++) {
            bright.night[DAYLIGHT_LAND][c] = DAYLIGHT_TINT_LAND_MOST + 1.0f;
            bright.night[DAYLIGHT_SKY][c] = DAYLIGHT_TINT_LAND_MOST;
        }
        bright.night[DAYLIGHT_LAND][0] = DAYLIGHT_TINT_LAND_MOST * 0.5f + 0.5f;
        daylight_set_tint(&bright, 0.0f, DAYLIGHT_EASE_SECONDS);
        dl = plain;
        daylight_tint_light(&dl);
        check_expect(check_near(dl.ar, plain.ar * (DAYLIGHT_TINT_LAND_MOST * 0.5f + 0.5f), 0.0001f) && check_near(dl.ag, plain.ag * DAYLIGHT_TINT_LAND_MOST, 0.0001f)
                         && daylight_tint_sky(1.0f) == 0xffffffu,
                     "the land's tint cannot brighten, passes its limit, or the sky passes white");
        daylight_set_tint(&t, 0.0f, DAYLIGHT_EASE_SECONDS);
    }
    check_expect(daylight_tint_sky(0.0f) == ((df_u32)df_iround(g_tint_sky_day[0] * 255.0f) << 16 | 0xffffu)
                     && daylight_tint_sky(1.0f) != daylight_tint_sky(0.0f),
                 "the sky's constant colour is not its tint, by day or night");
    /* The fog: its own tint where the sky does not show, the sky's where it does. */
    r = TINT_TEST_HR;
    g = TINT_TEST_HG;
    b = TINT_TEST_HB;
    daylight_tint_fog(0.0f, 0.0f, &r, &g, &b);
    check_expect(r == TINT_TEST_HR && g == df_iround(TINT_TEST_HG * g_tint_fog_day[1]) && b == TINT_TEST_HB,
                 "the fog under no sky does not take the fog's tint");
    r = TINT_TEST_HR;
    g = TINT_TEST_HG;
    b = TINT_TEST_HB;
    daylight_tint_fog(0.0f, 1.0f, &r, &g, &b);
    check_expect(r == df_iround(TINT_TEST_HR * g_tint_sky_day[0]) && g == TINT_TEST_HG && b == TINT_TEST_HB,
                 "the fog under the whole sky does not meet the sky's tint");
    /* A fog colour of its own, by day and at night, whatever the horizon. */
    t.fog_own = 1;
    for (i = 0; i < 3; i++) {
        t.fog_day[i] = g_tint_own_day[i];
        t.fog_night[i] = g_tint_own_night[i];
    }
    daylight_set_tint(&t, 0.0f, DAYLIGHT_EASE_SECONDS);
    r = TINT_TEST_HR;
    g = TINT_TEST_HG;
    b = TINT_TEST_HB;
    daylight_tint_fog(0.0f, 0.0f, &r, &g, &b);
    check_expect(r == g_tint_own_day[0] && g == g_tint_own_day[1] && b == g_tint_own_day[2],
                 "the fog's own colour by day does not replace the horizon's");
    daylight_tint_fog(1.0f, 0.0f, &r, &g, &b);
    check_expect(r == g_tint_own_night[0] && g == g_tint_own_night[1] && b == g_tint_own_night[2],
                 "the fog's own colour at night is not the night's");

    /* Eased in real seconds: half of it after half the time, all of it at the end; and away again to none. */
    daylight_set_tint(0, 0.0f, DAYLIGHT_EASE_SECONDS);
    tint_test_fill(&t);
    daylight_set_tint(&t, TINT_TEST_SECONDS, DAYLIGHT_EASE_SECONDS);
    check_expect(daylight_tinted() && check_near(tint_test_red(), 1.0f, 0.0001f), "a tint easing in jumped");
    daylight_tint_step(TINT_TEST_SECONDS * 0.5f, 0, 0.0f);
    check_expect(check_near(tint_test_red(), (1.0f + g_tint_land_day[0]) * 0.5f, 0.0001f),
                 "a tint is not half in after half its ease");
    /* A change half way starts from there. */
    daylight_set_tint(0, TINT_TEST_SECONDS, DAYLIGHT_EASE_SECONDS);
    check_expect(check_near(tint_test_red(), (1.0f + g_tint_land_day[0]) * 0.5f, 0.0001f),
                 "a change while a tint eases jumped");
    daylight_tint_step(TINT_TEST_SECONDS, 0, 0.0f);
    check_expect(!daylight_tinted() && check_near(tint_test_red(), 1.0f, 0.0001f), "a tint eased away is still shown");

    /* Eased in game minutes: the frame's seconds do not move it, the clock does, across midnight. */
    daylight_set_tint(&t, TINT_TEST_MINUTES, DAYLIGHT_EASE_MINUTES);
    daylight_tint_step(0.0f, TINT_TEST_DAY, TINT_TEST_MINUTE);
    daylight_tint_step(TINT_TEST_SECONDS, TINT_TEST_DAY, TINT_TEST_MINUTE + TINT_TEST_MINUTES * 0.5f);
    check_expect(check_near(tint_test_red(), (1.0f + g_tint_land_day[0]) * 0.5f, 0.0001f),
                 "a tint eased in game minutes is not half in after half of them");
    daylight_tint_step(0.0f, TINT_TEST_DAY + 1, 0.0f);
    check_expect(check_near(tint_test_red(), g_tint_land_day[0], 0.0001f), "a rest does not finish a tint's ease");
    /* The clock set back (a save loaded) ends the ease rather than holding it. */
    daylight_set_tint(0, TINT_TEST_MINUTES, DAYLIGHT_EASE_MINUTES);
    daylight_tint_step(0.0f, TINT_TEST_DAY, TINT_TEST_MINUTE);
    daylight_tint_step(0.0f, TINT_TEST_DAY - 1, TINT_TEST_MINUTE);
    check_expect(!daylight_tinted(), "a tint's ease held when the clock went back");
    printf("daylight tint: land, sky and fog by day and night, eased in seconds and game minutes\n");
}

/* A course for the walker: corners of quads, two triangles each. */
static Tri g_course[64];
static int g_ncourse;

static void course_quad(float x0, float y0, float z0, float x1, float y1, float z1,
                        float x2, float y2, float z2, float x3, float y3, float z3)
{
    Tri *t;
    int k;

    for (k = 0; k < 2 && g_ncourse < 64; k++) {
        t = &g_course[g_ncourse++];
        mem_zero(t, sizeof(*t));
        t->slot = 1;
        t->x[0] = x0;
        t->y[0] = y0;
        t->z[0] = z0;
        t->x[1] = k ? x2 : x1;
        t->y[1] = k ? y2 : y1;
        t->z[1] = k ? z2 : z1;
        t->x[2] = k ? x3 : x2;
        t->y[2] = k ? y3 : y2;
        t->z[2] = k ? z3 : z2;
    }
}

/* A box, its six sides. */
static void course_box(float x0, float y0, float z0, float x1, float y1, float z1)
{
    course_quad(x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1);
    course_quad(x0, y0, z0, x0, y0, z1, x1, y0, z1, x1, y0, z0);
    course_quad(x0, y0, z0, x0, y1, z0, x0, y1, z1, x0, y0, z1);
    course_quad(x1, y0, z0, x1, y0, z1, x1, y1, z1, x1, y1, z0);
    course_quad(x0, y0, z0, x1, y0, z0, x1, y1, z0, x0, y1, z0);
    course_quad(x0, y0, z1, x0, y1, z1, x1, y1, z1, x1, y0, z1);
}

static void walk(Camera *cam, const Scene *scene, float dx, float dz, int frames)
{
    int f;

    for (f = 0; f < frames; f++) {
        cam->x += dx;
        cam->z += dz;
        walker_step(cam, scene, 1.0f / 30.0f);
    }
}

/* Collision and the walker (docs/collision.md). */
static void check_collision(void)
{
    static Mesh mesh;
    Instance in;
    Scene scene;
    Camera cam;
    float eye;

    g_ncourse = 0;
    /* A floor 1000 square at y 0, a wall at x 200, a step 20 high and a block 48 high. */
    course_quad(-500.0f, 0.0f, -500.0f, -500.0f, 0.0f, 500.0f, 500.0f, 0.0f, 500.0f, 500.0f, 0.0f, -500.0f);
    course_quad(200.0f, 0.0f, -500.0f, 200.0f, 200.0f, -500.0f, 200.0f, 200.0f, 500.0f, 200.0f, 0.0f, 500.0f);
    course_box(-400.0f, 0.0f, -100.0f, -300.0f, 20.0f, 100.0f);
    course_box(-100.0f, 0.0f, 300.0f, 0.0f, 48.0f, 400.0f);
    mem_zero(&mesh, sizeof(mesh));
    mesh.tris = g_course;
    mesh.ntris = g_ncourse;
    mesh_measure(&mesh);
    mem_zero(&in, sizeof(in));
    in.mesh = &mesh;
    instance_set_rotation(&in, 0.0f, 0.0f, 0.0f);
    mem_zero(&scene, sizeof(scene));
    scene.models = &in;
    scene.nmodels = 1;
    eye = WALK_EYE;

    walker_set_on(1);
    camera_set(&cam, 0.0f, 300.0f, 0.0f, 0.0f, 0.0f);
    walk(&cam, &scene, 0.0f, 0.0f, 150);
    check_expect(check_near(cam.y, eye, 0.5f) && walker_grounded(),
                 "a body dropped on the floor does not stand on it at eye height");
    walk(&cam, &scene, 10.0f, 0.0f, 60);
    check_expect(cam.x < 200.0f - WALK_RADIUS + 0.5f && cam.x > 200.0f - WALK_RADIUS - 2.0f
                 && check_near(cam.y, eye, 0.5f),
                 "walking into the wall does not stop a radius short of it");
    /* Just under the teleport distance, in one frame: the sweep still meets the wall. */
    walk(&cam, &scene, -400.0f, 0.0f, 1);
    walk(&cam, &scene, 700.0f, 0.0f, 1);
    check_expect(cam.x < 200.0f - WALK_RADIUS + 0.5f, "700 units in one frame went through the wall");
    camera_set(&cam, -250.0f, eye, 0.0f, 0.0f, 0.0f);
    walk(&cam, &scene, 0.0f, 0.0f, 2);
    walk(&cam, &scene, -6.0f, 0.0f, 25);
    check_expect(check_near(cam.y, 20.0f + eye, 1.0f) && cam.x < -320.0f,
                 "the body did not walk up a 20-unit step");
    camera_set(&cam, -50.0f, eye, 200.0f, 0.0f, 0.0f);
    walk(&cam, &scene, 0.0f, 0.0f, 2);
    walk(&cam, &scene, 0.0f, 6.0f, 30);
    check_expect(check_near(cam.y, eye, 1.0f) && cam.z < 300.0f - WALK_RADIUS + 0.5f,
                 "the body walked up a 48-unit block");
    /*
     * A jump: up at 260 a second it rises about 86 (260^2 / (2 g), less
     * a little at 30 frames a second), clears the 48-unit block it moves
     * onto and lands there, the drop from its top reported once; from the
     * floor, a jump in place lands at the speed it left with, from its
     * height; off the block's top, the fall is 48.
     */
    {
        float speed;
        float height;
        float top;
        int f;

        camera_set(&cam, -50.0f, eye, 230.0f, 0.0f, 0.0f);
        walker_place();
        walk(&cam, &scene, 0.0f, 0.0f, 30);
        walker_landed(&speed, &height);
        check_expect(walker_jump(260.0f) && !walker_jump(260.0f), "a jump did not start, or started again in the air");
        top = 0.0f;
        for (f = 0; f < 60 && (f == 0 || !walker_grounded()); f++) {
            walk(&cam, &scene, 0.0f, 4.0f, 1);
            top = cam.y - eye > top ? cam.y - eye : top;
        }
        check_expect(walker_grounded() && check_near(cam.y, 48.0f + eye, 1.0f) && top > 78.0f && top < 90.0f,
                     "a jump of 260 a second did not clear the 48-unit block and land on it");
        check_expect(walker_landed(&speed, &height) && check_near(height, top - 48.0f, 2.0f)
                     && !walker_landed(&speed, &height),
                     "landing on the block was not reported once, as the drop from the arc's top");
        camera_set(&cam, -300.0f, eye, 200.0f, 0.0f, 0.0f);
        walker_place();
        walk(&cam, &scene, 0.0f, 0.0f, 30);
        walker_landed(&speed, &height);
        walker_jump(200.0f);
        for (f = 0; f < 60 && (f == 0 || !walker_grounded()); f++) {
            walk(&cam, &scene, 0.0f, 0.0f, 1);
        }
        check_expect(walker_landed(&speed, &height) && check_near(speed, 200.0f, 15.0f)
                     && check_near(height, 200.0f * 200.0f / (2.0f * WALK_GRAVITY), 4.0f),
                     "a jump in place did not land at its own speed from its own height");
        /*
         * A body's own gravity: two bodies side by side jump at 200, one
         * at 9.8 m/s², one at Daggerfall Unity's 20; the second rises
         * about 25 where the first rose 51, and lands in about half the time.
         */
        {
            Body slow;
            Body fast;
            int k;
            int t_slow;
            int t_fast;
            float h_slow;
            float h_fast;
            float v;

            body_init(&slow, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
            body_init(&fast, WALK_RADIUS, WALK_HEIGHT, WALK_STEP, WALK_EYE);
            fast.gravity = 20.0f * WALK_UNITS_PER_M;
            check_expect(slow.gravity == WALK_GRAVITY, "body_init did not give WALK_GRAVITY");
            body_place(&slow, -300.0f, 0.0f, 200.0f);
            body_place(&fast, -300.0f, 0.0f, 260.0f);
            for (k = 0; k < 30; k++) {
                body_step(&slow, &scene, 0.0f, 0.0f, 1.0f / 30.0f);
                body_step(&fast, &scene, 0.0f, 0.0f, 1.0f / 30.0f);
            }
            body_landed(&slow, &v, &h_slow);
            body_landed(&fast, &v, &h_fast);
            check_expect(body_jump(&slow, 200.0f) && body_jump(&fast, 200.0f), "the bodies could not jump");
            t_slow = 0;
            t_fast = 0;
            h_slow = 0.0f;
            h_fast = 0.0f;
            for (k = 0; k < 60; k++) {
                body_step(&slow, &scene, 0.0f, 0.0f, 1.0f / 30.0f);
                body_step(&fast, &scene, 0.0f, 0.0f, 1.0f / 30.0f);
                if (!t_slow && body_landed(&slow, &v, &h_slow)) {
                    t_slow = k + 1;
                }
                if (!t_fast && body_landed(&fast, &v, &h_fast)) {
                    t_fast = k + 1;
                }
            }
            check_expect(t_slow && t_fast && check_near(h_fast, 25.0f, 4.0f) && check_near(h_slow, 51.0f, 5.0f)
                         && t_fast * 2 <= t_slow + 2,
                         "a body's own gravity did not shorten the jump");
        }
        camera_set(&cam, -50.0f, 48.0f + eye, 350.0f, 0.0f, 0.0f);
        walker_place();
        walk(&cam, &scene, 0.0f, 0.0f, 30);
        walker_landed(&speed, &height);
        speed = 0.0f;
        height = 0.0f;
        for (f = 0; f < 40 && !walker_landed(&speed, &height); f++) {
            walk(&cam, &scene, 0.0f, -6.0f, 1);
        }
        check_expect(check_near(cam.y, eye, 1.0f) && check_near(height, 48.0f, 2.0f) && speed > 100.0f,
                     "walking off the block did not land as a 48-unit fall");
    }
    /*
     * Entities in the way (Entity.radius): walking at one of radius 12,
     * the body stops its own radius and the entity's short of it; one of
     * radius 0 is walked through. entity_blocked: a step into the body is
     * blocked, one away is not; two solid entities do not step into each
     * other, but two already overlapping may walk apart.
     */
    {
        static Entity ents[2];
        int ok;

        mem_zero(ents, sizeof(ents));
        ents[0].x = 0.0f;
        ents[0].z = -200.0f;
        ents[0].live = 1;
        ents[0].radius = 12.0f;
        ents[0].pose[ENTITY_WALK].slot[0] = 0;
        ents[0].pose[ENTITY_WALK].w[0] = 30;
        ents[0].pose[ENTITY_WALK].h[0] = 70;
        ents[0].pose[ENTITY_IDLE].slot[0] = 0xffff;
        ents[0].moving = 1;
        ents[1] = ents[0];
        ents[1].z = -320.0f;
        scene.entities = ents;
        scene.nentities = 2;
        camera_set(&cam, 0.0f, eye, -100.0f, 0.0f, 0.0f);
        walker_place();
        walk(&cam, &scene, 0.0f, 0.0f, 2);
        walk(&cam, &scene, 0.0f, -5.0f, 40);
        check_expect(cam.z > -200.0f + 12.0f + WALK_RADIUS - 1.5f && cam.z < -200.0f + 12.0f + WALK_RADIUS + 1.5f,
                     "the body did not stop at a solid entity, its radius and the entity's short of it");
        ok = entity_blocked(&scene, &ents[0], 0.0f, cam.z - 20.0f) && !entity_blocked(&scene, &ents[0], 0.0f, -260.0f)
            && entity_blocked(&scene, &ents[1], 0.0f, -215.0f) && !entity_blocked(&scene, &ents[1], 0.0f, -260.0f);
        ents[1].z = -210.0f;
        ok = ok && !entity_blocked(&scene, &ents[1], 0.0f, -215.0f);
        ents[1].z = -320.0f;
        check_expect(ok, "entity_blocked does not see the body, or another solid entity, or holds two that overlap");
        ents[0].radius = 0.0f;
        walk(&cam, &scene, 0.0f, -5.0f, 20);
        check_expect(cam.z < -230.0f, "an entity of radius 0 stopped the body");
        ents[0].radius = 12.0f;
        /*
         * A game's player (walker_set_game): a body of radius 30 the game
         * owns. The frame does not step the walker (the camera stays where
         * it was put); a creature stops at the game's body by its radius,
         * 42 from it, not the walker's 28; with collision off it stops at
         * nothing; given back, the walker steps again.
         */
        {
            Body player;
            float bx, by, bz;

            body_init(&player, 30.0f, WALK_HEIGHT, WALK_STEP, WALK_EYE);
            body_place(&player, 0.0f, 0.0f, -165.0f);
            walker_set_game(&player);
            camera_set(&cam, 0.0f, eye + 300.0f, -100.0f, 0.0f, 0.0f);
            walker_step(&cam, &scene, 1.0f / 30.0f);
            ok = check_near(cam.y, eye + 300.0f, 0.01f) && walker_body(&bx, &by, &bz)
                && check_near(bz, -165.0f, 0.01f) && walker_own_body() == &player;
            /* ents[0] at z -200: 40 from the player stops it (30 + 12), 45 does not. */
            ok = ok && entity_blocked(&scene, &ents[0], 0.0f, -205.0f)
                && !entity_blocked(&scene, &ents[0], 0.0f, -210.0f);
            walker_set_on(0);
            ok = ok && !walker_body(&bx, &by, &bz) && !entity_blocked(&scene, &ents[0], 0.0f, -205.0f);
            walker_set_on(1);
            walker_set_game(0);
            camera_set(&cam, 0.0f, eye, -100.0f, 0.0f, 0.0f);
            walker_place();
            walk(&cam, &scene, 0.0f, 0.0f, 2);
            ok = ok && walker_own_body() != &player && walker_body(&bx, &by, &bz) && check_near(bz, -100.0f, 1.0f);
            check_expect(ok, "a game's player body did not stand in for the walker's");
        }
        scene.entities = 0;
        scene.nentities = 0;
    }
    /*
     * Bodies the game owns (body.h): two, each moving its own entity,
     * stop at each other, their radii apart; a rat's body (8 round, 24
     * tall, steps of 8) does not climb the 20-unit step a person walks
     * up. Rigs (rig.h): third person behind a body with a wall behind it
     * comes in short of the wall; with open ground behind, it is the
     * whole distance back.
     */
    {
        static Entity ents[2];
        Body a;
        Body b;
        Body rat;
        Camera rc;
        int f;

        walker_set_on(0);
        mem_zero(ents, sizeof(ents));
        for (f = 0; f < 2; f++) {
            ents[f].live = 1;
            ents[f].radius = 16.0f;
            ents[f].pose[ENTITY_WALK].w[0] = 32;
            ents[f].pose[ENTITY_WALK].h[0] = 72;
            ents[f].pose[ENTITY_IDLE].slot[0] = 0xffff;
            ents[f].moving = 1;
        }
        scene.entities = ents;
        scene.nentities = 2;
        body_init(&a, 16.0f, 72.0f, 24.0f, 68.4f);
        body_init(&b, 16.0f, 72.0f, 24.0f, 68.4f);
        a.self = &ents[0];
        b.self = &ents[1];
        body_place(&a, 0.0f, 0.0f, 0.0f);
        body_place(&b, 0.0f, 0.0f, -150.0f);
        for (f = 0; f < 40; f++) {
            body_step(&a, &scene, 0.0f, -5.0f, 1.0f / 30.0f);
            body_step(&b, &scene, 0.0f, 5.0f, 1.0f / 30.0f);
            ents[0].x = a.feet[0];
            ents[0].y = a.feet[1];
            ents[0].z = a.feet[2];
            ents[1].x = b.feet[0];
            ents[1].y = b.feet[1];
            ents[1].z = b.feet[2];
        }
        check_expect(a.feet[2] - b.feet[2] > 32.0f - 2.0f && a.feet[2] - b.feet[2] < 32.0f + 6.0f
                     && a.grounded && b.grounded,
                     "two bodies walking at each other did not stop their radii apart");
        scene.entities = 0;
        scene.nentities = 0;
        body_init(&rat, 8.0f, 24.0f, 8.0f, 20.0f);
        body_place(&rat, -250.0f, 0.0f, 0.0f);
        for (f = 0; f < 40; f++) {
            body_step(&rat, &scene, -5.0f, 0.0f, 1.0f / 30.0f);
        }
        check_expect(rat.feet[0] > -300.0f + 1.0f && rat.feet[1] < 1.0f,
                     "a rat's body climbed a step a person's height of steps over its own");
        body_place(&a, 150.0f, 0.0f, 0.0f);
        body_step(&a, &scene, 0.0f, 0.0f, 1.0f / 30.0f);
        rig_third(&rc, &a, -DF_TAU * 0.25f, 0.0f, 150.0f, &scene);
        check_expect(rc.x < 200.0f - RIG_MARGIN + 0.5f && rc.x > 150.0f + RIG_NEAREST - 0.5f
                     && check_near(rc.y, 68.4f, 0.5f),
                     "a third-person camera with a wall behind the body went into the wall");
        rig_third(&rc, &a, DF_TAU * 0.25f, 0.0f, 150.0f, &scene);
        check_expect(check_near(rc.x, 0.0f, 0.5f) && check_near(rc.z, 0.0f, 0.5f),
                     "a third-person camera with open ground behind did not sit the whole distance back");
        rig_first(&rc, &a);
        check_expect(check_near(rc.x, 150.0f, 0.01f) && check_near(rc.y, 68.4f, 0.01f),
                     "a first-person camera is not at the body's eye");
        walker_set_on(1);
    }
    /* Off the floor's edge: it falls out, and comes back to where it last stood. */
    camera_set(&cam, -50.0f, eye, -450.0f, 0.0f, 0.0f);
    walk(&cam, &scene, 0.0f, 0.0f, 2);
    walk(&cam, &scene, 0.0f, -8.0f, 20);
    walk(&cam, &scene, 0.0f, 0.0f, 150);
    check_expect(cam.y > 0.0f && cam.z > -520.0f, "a body that fell out of the place was not put back");
    /* Set inside the block: it is moved out to a free place with a floor. */
    camera_set(&cam, -50.0f, 30.0f, 350.0f, 0.0f, 0.0f);
    walk(&cam, &scene, 0.0f, 0.0f, 3);
    {
        float body[3];

        /* The upper body's centre, from the feet. */
        body[0] = cam.x;
        body[1] = cam.y - WALK_EYE + WALK_STEP + WALK_UPPER;
        body[2] = cam.z;
        collide_gather(body[0] - 40.0f, body[1] - 80.0f, body[2] - 40.0f,
                       body[0] + 40.0f, body[1] + 80.0f, body[2] + 40.0f);
        check_expect(!collide_overlap(body) && (cam.y - WALK_EYE > 47.0f || cam.z < 300.0f - WALK_RADIUS + 1.0f
                                                || cam.z > 400.0f + WALK_RADIUS - 1.0f
                                                || cam.x < -100.0f - WALK_RADIUS + 1.0f
                                                || cam.x > WALK_RADIUS - 1.0f),
                     "a body set inside a block was not moved out");
    }
    /*
     * Through a door to another place: the camera lands 100 units on, the
     * other side of the wall at x 200. Under the teleport distance, so only
     * the new place tells the walker to take the body there, not walk it.
     */
    {
        Scene next;

        camera_set(&cam, 150.0f, eye, 0.0f, 0.0f, 0.0f);
        walk(&cam, &scene, 0.0f, 0.0f, 30);
        next = scene;
        cam.x = 250.0f;
        walk(&cam, &next, 0.0f, 0.0f, 1);
        check_expect(check_near(cam.x, 250.0f, 0.5f),
                     "a body set past a wall in a new place was walked into the wall");
        cam.x = 150.0f;
        walker_place();
        walk(&cam, &next, 0.0f, 0.0f, 1);
        check_expect(check_near(cam.x, 150.0f, 0.5f), "walker_place did not take the body to the camera");
    }
    walker_set_on(0);
}

/* The weather's rolls and blends (docs/weather.md). */
static void check_weather(void)
{
    static const df_u8 only_fog[WEATHER_KINDS] = { 0, 0, 0, 100, 0, 0, 0 };
    static const df_u8 desert[WEATHER_KINDS] = { 85, 15, 0, 0, 0, 0, 0 };
    Weather w;
    float before;

    weather_seed(1234u);
    weather_set(WEATHER_SUNNY);
    weather_state(&w);
    check_expect(w.kind == WEATHER_SUNNY && w.blend == 1.0f && w.fog >= WEATHER_CLEAR
                 && w.rain == 0.0f && w.sky == WEATHER_SKY_CLEAR,
                 "sunny is not clear");
    weather_force(WEATHER_RAIN);
    weather_advance(WEATHER_BLEND * 0.4f);
    weather_state(&w);
    check_expect(w.kind == WEATHER_RAIN && w.from == WEATHER_SUNNY && w.rain > 0.1f && w.rain < 0.9f
                 && w.sky == WEATHER_SKY_CLEAR && w.fog < WEATHER_CLEAR && w.fog > 2400.0f,
                 "rain does not blend in, or its sky came before half way");
    before = w.rain;
    weather_advance(WEATHER_BLEND * 0.2f);
    weather_state(&w);
    check_expect(w.rain > before && w.sky == WEATHER_SKY_RAIN, "the rain sky did not come at half way");
    weather_advance(WEATHER_BLEND);
    weather_state(&w);
    check_expect(w.blend == 1.0f && w.rain == 1.0f && check_near(w.fog, 2400.0f, 1.0f),
                 "rain did not arrive whole");
    /* Held: rolls do not move it. */
    weather_set_odds(only_fog);
    weather_advance(WEATHER_HOLD_MAX * 2.0f);
    weather_state(&w);
    check_expect(w.kind == WEATHER_RAIN, "a held weather was rolled away");
    /* Given back to the odds: the next roll is fog. */
    weather_force(-1);
    weather_advance(WEATHER_HOLD_MAX + 1.0f);
    weather_advance(WEATHER_BLEND);
    weather_state(&w);
    check_expect(w.kind == WEATHER_FOG && w.fog < 700.0f && w.sky == WEATHER_SKY_OVERCAST,
                 "the odds did not roll fog");
    /* Odds that rule the weather out end it at once. */
    weather_set_odds(desert);
    weather_state(&w);
    check_expect((w.kind == WEATHER_SUNNY || w.kind == WEATHER_CLOUDY) && w.blend == 1.0f,
                 "fog stayed in a place where it cannot happen");
    weather_set_on(0);
    weather_force(WEATHER_SNOW);
    weather_advance(WEATHER_BLEND);
    weather_state(&w);
    check_expect(w.snow == 0.0f && w.fog >= WEATHER_CLEAR, "weather off still snows");
    weather_set_on(1);
    /* The simulated view: a fog's is short and fogged from near the camera, a clear day's long and hazy at the end. */
    weather_set(WEATHER_SUNNY);
    weather_state(&w);
    check_expect(w.view > 4000.0f && w.haze > 0.6f, "a clear day's view is not long with a late haze");
    weather_force(WEATHER_FOG);
    weather_advance(WEATHER_BLEND * 0.5f);
    weather_state(&w);
    check_expect(w.view < 4000.0f && w.view > 700.0f, "the view does not close in during a change");
    weather_advance(WEATHER_BLEND);
    weather_state(&w);
    check_expect(check_near(w.view, 700.0f, 1.0f) && w.haze < 0.2f, "a fog's view is not short");
    check_expect(df_fog_below(1400.0f) <= 1400.0f && df_fog_solid(df_fog_below(1400.0f)) <= 1400.0f
                 && df_fog_below(1400.0f) > 1200.0f,
                 "the simulated fog end is not a table entry just inside the clip");
    weather_force(-1);
    check_expect(weather_by_name("thunder") == WEATHER_THUNDER && weather_by_name("hail") == WEATHER_KINDS,
                 "weather names do not match the kinds");
    weather_force(-1);
    weather_set_odds(0);
    weather_set(WEATHER_SUNNY);
}

static df_u32 g_snd_seed = 12345u;

static int snd_rand(void)
{
    g_snd_seed = g_snd_seed * 1103515245u + 12345u;
    return (int)((g_snd_seed >> 16) & 0x7fff);
}

/* Left and right energy of a stereo buffer. */
static void snd_energy(const df_i16 *buf, int frames, double *l, double *r)
{
    int i;

    *l = 0.0;
    *r = 0.0;
    for (i = 0; i < frames; i++) {
        *l += (double)buf[i * 2] * buf[i * 2];
        *r += (double)buf[i * 2 + 1] * buf[i * 2 + 1];
    }
}

/* The mixer, the voices and the music's events (docs/sound.md). */
static void check_sound(void)
{
    static signed char samples[1001];
    static df_i16 a[2600 * 2];
    static df_i16 b[2600 * 2];
    static SongEvent ev[128];
    static df_u32 out[4096];
    SoundClip clip;
    MixVoice va;
    MixVoice vb;
    Song song;
    int i;

    for (i = 0; i < 1001; i++) {
        samples[i] = (signed char)(snd_rand() & 255);
    }
    samples[0] = 127;
    samples[1] = -128;
    for (i = 0; i < 2600 * 2; i++) {
        a[i] = (df_i16)(snd_rand() - 16384);
        if (i % 7 == 0) {
            a[i] = (df_i16)(i % 2 ? -32700 : 32700);
        }
        b[i] = a[i];
    }
    mem_zero(&va, sizeof(va));
    va.data = samples;
    va.frames = 1001;
    va.step = MIX_ONE;
    va.gl = 32767;
    va.gr = 12345;
    va.on = 1;
    vb = va;
    mix_set_mmx(0);
    mix_voice(&va, a, 1200);
    mix_set_mmx(1);
    mix_voice(&vb, b, 1200);
    check_expect(memcmp(a, b, sizeof(a)) == 0, "the MMX mixer does not match the C mixer");
    check_expect(!va.on && !vb.on, "a voice did not stop at the end of its clip");
    va.on = vb.on = 1;
    va.pos = vb.pos = 0;
    va.loop = vb.loop = 1;
    mix_set_mmx(0);
    mix_voice(&va, a, 2600);
    mix_set_mmx(1);
    mix_voice(&vb, b, 2600);
    check_expect(memcmp(a, b, sizeof(a)) == 0 && va.pos == 2600u % 1001u && vb.pos == va.pos,
                 "a looping voice differs between the mixers or lost its place");
    printf("mixer: MMX %s, C and MMX agree over 3800 frames\n", mix_has_mmx() ? "found" : "missing");
    mix_clear(a, 4);
    va.pos = 0;
    va.loop = 0;
    va.on = 1;
    mix_voice(&va, a, 2);
    check_expect(a[0] == 16255 && a[2] == -16384,
                 "a full sample at full gain is not half of full scale ((s << 8) * g >> 16)");
    a[0] = 32000;
    va.pos = 0;
    va.on = 1;
    mix_voice(&va, a, 1);
    check_expect(a[0] == 32767, "the mix did not saturate");
    mix_clear(a, 100);
    va.pos = 0;
    va.frac = 0;
    va.on = 1;
    va.step = MIX_ONE / 2;
    mix_voice(&va, a, 100);
    check_expect(va.pos == 50 && a[0] == a[2] && a[4] == a[6],
                 "a clip at half the output's rate did not hold each sample two frames");

    /* Voices from points: louder on the side they are on, quiet past reach, the quietest taken. */
    clip.data = samples;
    clip.frames = 1001;
    clip.rate = 11025;
    sound_set_mix_rate(11025);
    sound_set_on(1);
    sound_stop_all();
    sound_listen(0.0f, 0.0f, 0.0f, 0.0f);
    {
        double l;
        double r;
        int h;

        h = sound_play_at(&clip, 500.0f, 0.0f, 0.0f, 100.0f, 1000.0f, 1.0f, SOUND_LOOP);
        mix_clear(a, 1000);
        sound_mix(a, 1000);
        snd_energy(a, 1000, &l, &r);
        check_expect(h != 0 && r > l * 4.0, "a sound on the right is not louder on the right");
        sound_listen(0.0f, 0.0f, 0.0f, DF_TAU * 0.5f);
        sound_update();
        mix_clear(a, 1000);
        sound_mix(a, 1000);
        snd_energy(a, 1000, &l, &r);
        check_expect(l > r * 4.0, "turned round, the sound did not move to the left");
        sound_stop(h);
        check_expect(!sound_playing(h) && sound_busy() == 0, "a stopped voice still plays");
        check_expect(sound_play_at(&clip, 5000.0f, 0.0f, 0.0f, 100.0f, 1000.0f, 1.0f, 0) == 0,
                     "a sound out of reach took a voice");
        for (i = 0; i < SOUND_VOICES; i++) {
            sound_play(&clip, 0.5f, 0.0f, SOUND_LOOP);
        }
        check_expect(sound_busy() == SOUND_VOICES, "the voices did not fill");
        check_expect(sound_play(&clip, 0.1f, 0.0f, 0) == 0, "a quiet sound took a louder one's voice");
        h = sound_play(&clip, 1.0f, 0.0f, 0);
        check_expect(h != 0 && sound_playing(h) && sound_busy() == SOUND_VOICES,
                     "a loud sound did not take the quietest voice");
        sound_stop_all();
    }

    /* The events: forty notes at once under a limit of 32, the oldest ended first. */
    for (i = 0; i < 40; i++) {
        ev[i].tick = (df_u32)i;
        ev[i].msg = 0x90u | ((df_u32)(20 + i) << 8) | (100u << 16);
        ev[40 + i].tick = 100;
        ev[40 + i].msg = 0x80u | ((df_u32)(20 + i) << 8);
    }
    ev[80].tick = 50;
    ev[80].msg = 0xb0u | (7u << 8) | (100u << 16);
    /* Out of order on purpose: the sort puts it, and at tick 100 the note-offs first. */
    ev[81].tick = 100;
    ev[81].msg = 0x91u | (60u << 8) | (90u << 16);
    ev[82].tick = 120;
    ev[82].msg = 0x81u | (60u << 8);
    ev[83] = ev[0];
    ev[0].tick = 30;
    ev[0].msg = 0xc0u | (5u << 8);
    song.events = ev;
    song.count = 84;
    song.division = 480;
    song.tempo = 4000000u;
    song.length = 200;
    song_sort(&song);
    {
        int ok;

        ok = 1;
        for (i = 1; i < song.count; i++) {
            if (ev[i].tick < ev[i - 1].tick) {
                ok = 0;
            }
        }
        for (i = 0; i < song.count; i++) {
            if (ev[i].tick == 100 && ev[i].msg == (0x91u | (60u << 8) | (90u << 16))) {
                ok &= ev[i - 1].tick == 100 && (ev[i - 1].msg & 0xf0u) == 0x80u
                    && (i + 1 >= song.count || ev[i + 1].tick > 100);
            }
        }
        check_expect(ok, "the song's events are not in time order with note-offs first");
    }
    {
        int words;
        int stolen;
        int peak;
        int sounding;
        int most;
        int vol_ok;
        df_u32 t;

        words = music_render(&song, out, 4096, 32, 50, &stolen, &peak);
        sounding = 0;
        most = 0;
        vol_ok = 0;
        t = 0;
        for (i = 0; i < words; i += 3) {
            df_u32 e;

            t += out[i];
            e = out[i + 2];
            if ((e >> 24) != 0) {
                continue;
            }
            if ((e & 0xf0u) == 0x90u && ((e >> 16) & 0x7fu) > 0) {
                sounding++;
            } else if ((e & 0xf0u) == 0x80u) {
                sounding--;
            }
            most = sounding > most ? sounding : most;
            if ((e & 0xffffu) == 0x07b0u && t == 50) {
                vol_ok = ((e >> 16) & 0x7fu) == 50;
            }
        }
        check_expect(words > 0 && (out[2] >> 24) == 1 && (out[2] & 0xffffffu) == 4000000u,
                     "the stream does not open with the song's tempo");
        check_expect(stolen == 8 && peak == 32 && most <= 32 && sounding == 0,
                     "forty notes under a 32-voice limit did not end the oldest eight");
        check_expect(vol_ok, "a channel volume was not scaled by the music volume");
        check_expect(t == 200 && (out[words - 1] >> 24) == 2, "the stream does not end at the song's length");
        check_expect(music_render(&song, out, 30, 32, 100, 0, 0) == 0, "a stream too long for its room was made");
    }
}

/* A clip of samples mixed alone from silence into out (frames), for the stream to be held to. */
static void snd_clip_ref(const signed char *data, df_u32 n, df_u32 rate, df_i16 *out, int frames)
{
    SoundClip clip;
    int k;

    clip.data = data;
    clip.frames = n;
    clip.rate = rate;
    k = sound_play(&clip, 1.0f, 0.0f, 0);
    mix_clear(out, frames);
    sound_mix(out, frames);
    sound_stop(k);
}

/*
 * The streamed source (docs/sound.md, A stream): it mixes what a clip of
 * the same samples would, bit for bit, and stops where the pushes stop;
 * it drains by the step, skips a sample the step passed, keeps one short
 * of a full ring, agrees between C and MMX, keeps its voice from louder
 * sounds, and is gone once closed or stopped.
 */
static void check_sound_stream(void)
{
    static df_u8 raw[2000];
    static signed char flipped[2000];
    static df_u8 big[SOUND_STREAM_BYTES + 100];
    static df_i16 a[1500 * 2];
    static df_i16 b[1500 * 2];
    SoundClip quiet;
    int h;
    int k;
    int i;

    for (i = 0; i < 2000; i++) {
        raw[i] = (df_u8)(snd_rand() & 255);
        flipped[i] = (signed char)(raw[i] ^ 0x80);
    }
    sound_set_mix_rate(11025);
    sound_set_on(1);
    sound_set_volume(100);
    sound_stop_all();
    check_expect(sound_stream_open(0) == 0 && sound_stream_open(SOUND_STREAM_RATE_MAX + 1) == 0,
                 "a stream opened at a bad rate");

    /* At the mix's rate: the clip of the same 1000 samples, then silence where the pushes stop. */
    snd_clip_ref(flipped, 1000, 11025, b, 1500);
    h = sound_stream_open(11025);
    check_expect(h != 0 && sound_stream_open(11025) == 0, "a stream did not open, or a second one did");
    mix_clear(a, 100);
    sound_mix(a, 100);
    check_expect(sound_stream_queued(h) == 0 && a[0] == 0 && a[199] == 0, "a stream with nothing pushed was heard");
    check_expect(sound_stream_push(h, raw, 1000) == 1000 && sound_stream_queued(h) == 1000,
                 "a push was not taken whole");
    mix_clear(a, 1500);
    sound_mix(a, 400);
    check_expect(sound_stream_queued(h) == 600, "400 frames at the mix's rate did not take 400 samples");
    sound_mix(a + 400 * 2, 1100);
    check_expect(memcmp(a, b, sizeof(a)) == 0,
                 "the stream did not mix as a clip of its samples, or went on past the pushes");
    check_expect(sound_stream_queued(h) == 0 && sound_playing(h), "a stream run dry did not stay open");

    /*
     * Run dry, it resumes at the next sample pushed: a mix that had gone
     * on past the pushes (the ring's zeros sound like silence) would read
     * from further on. Then C and MMX on the same pushes: the run at the
     * mix's rate is the MMX loop's, and must agree.
     */
    mix_set_mmx(0);
    snd_clip_ref(flipped + 1000, 1000, 11025, b, 1500);
    sound_stream_push(h, raw + 1000, 1000);
    mix_clear(a, 1500);
    sound_mix(a, 1500);
    check_expect(memcmp(a, b, sizeof(a)) == 0, "a stream run dry did not resume at the next sample pushed");
    sound_stream_close(h);
    check_expect(sound_stream_queued(h) == -1 && sound_stream_push(h, raw, 10) == 0,
                 "a closed stream still takes samples");
    mix_set_mmx(1);
    h = sound_stream_open(11025);
    sound_stream_push(h, raw + 1000, 1000);
    mix_clear(b, 1500);
    sound_mix(b, 1500);
    check_expect(memcmp(a, b, sizeof(a)) == 0, "the stream differs between the C and MMX mixers");
    sound_stream_close(h);

    /* Twice the mix's rate: a frame takes two samples, the last frame reads only pushed ones. */
    snd_clip_ref(flipped, 101, 22050, b, 1000);
    h = sound_stream_open(22050);
    sound_stream_push(h, raw, 101);
    mix_clear(a, 1000);
    sound_mix(a, 1000);
    check_expect(memcmp(a, b, 1000 * 2 * sizeof(df_i16)) == 0 && sound_stream_queued(h) == 0,
                 "a stream at twice the mix's rate did not mix as its clip");
    check_expect(sound_stream_push(h, raw + 101, 10) == 10 && sound_stream_queued(h) == 9,
                 "a sample the step had passed was not skipped when it came");
    sound_stream_close(h);
    /* Half the mix's rate: each sample two frames, 100 samples 200 frames. */
    sound_set_mix_rate(22050);
    snd_clip_ref(flipped, 100, 11025, b, 1000);
    h = sound_stream_open(11025);
    sound_stream_push(h, raw, 100);
    mix_clear(a, 1000);
    sound_mix(a, 1000);
    check_expect(memcmp(a, b, 1000 * 2 * sizeof(df_i16)) == 0 && sound_stream_queued(h) == 0,
                 "a stream at half the mix's rate did not mix as its clip");
    sound_stream_close(h);
    sound_set_mix_rate(11025);

    /* The ring: one short of full, then room again as the mix takes samples. */
    for (i = 0; i < SOUND_STREAM_BYTES + 100; i++) {
        big[i] = (df_u8)i;
    }
    h = sound_stream_open(11025);
    check_expect(sound_stream_push(h, big, SOUND_STREAM_BYTES + 100) == SOUND_STREAM_BYTES - 1
                 && sound_stream_queued(h) == SOUND_STREAM_BYTES - 1 && sound_stream_push(h, big, 1) == 0,
                 "a full ring took more than one short of its size");
    mix_clear(a, 1000);
    sound_mix(a, 1000);
    check_expect(sound_stream_queued(h) == SOUND_STREAM_BYTES - 1 - 1000 && sound_stream_push(h, big, 2000) == 1000,
                 "the ring did not give back the room the mix took");

    /* Every other voice busy and a louder sound coming: it takes an effect's voice, not the stream's. */
    quiet.data = flipped;
    quiet.frames = 2000;
    quiet.rate = 11025;
    for (i = 0; i < SOUND_VOICES - 1; i++) {
        sound_play(&quiet, 0.01f, 0.0f, SOUND_LOOP);
    }
    k = sound_play(&quiet, 1.0f, 0.0f, 0);
    check_expect(k != 0 && sound_busy() == SOUND_VOICES && sound_stream_queued(h) > 0,
                 "a louder sound took the stream's voice");
    sound_stop_all();
    check_expect(sound_stream_queued(h) == -1, "sound_stop_all left the stream playing");
    sound_set_on(0);
    check_expect(sound_stream_open(11025) == 0, "a stream opened with sound off");
    sound_set_on(1);
    printf("sound stream: a clip's bits at 1x, 2x and 0.5x, C and MMX agree, ring %d\n", SOUND_STREAM_BYTES);
}

static int g_handled;
static int g_handled_what;

static int take_use(const Scene *scene, const Usable *u, int index)
{
    (void)scene;
    (void)index;
    g_handled++;
    g_handled_what = u->what;
    return 1;
}

/* Using things and the models that move (docs/interact.md). */
/*
 * Teleports (docs/interact.md): a pad walked into sends the eye to its
 * target, once as the body comes in, not each frame it stays; a pad at
 * the far end does not send it straight back; a hand use of one does
 * the same; not in reach of the hand, a walk-into pad is never aimed at.
 */
static void check_teleport(void)
{
    static const float px[4] = { -40.0f, 40.0f, 40.0f, -40.0f };
    static const float py[4] = { 0.0f, 0.0f, 80.0f, 80.0f };
    static const float pz[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    Mesh *pad;
    Instance models[2];
    Bound bounds[2];
    Mover movers[2];
    Usable uses[2];
    Scene scene;
    Camera cam;
    float x, y, z, yaw;
    int k;
    int ok;

    pad = fan_mesh(px, py, pz, 4, 0.0f, 0.0f, -1.0f);
    check_expect(pad != 0, "the teleport pad was not allocated");
    if (!pad) {
        return;
    }
    /* Pad 0 at z 100 sends to (1000, 68, 1000) facing +x; pad 1 stands there and sends back. */
    place_at(&models[0], pad, 0.0f, 0.0f, 100.0f);
    place_at(&models[1], pad, 1000.0f, 0.0f, 1000.0f);
    for (k = 0; k < 2; k++) {
        instance_world_box(&models[k], &bounds[k]);
    }
    mem_zero(movers, sizeof(movers));
    mem_zero(uses, sizeof(uses));
    for (k = 0; k < 2; k++) {
        movers[k].inst = &models[k];
        movers[k].model = k;
        movers[k].next = -1;
        movers[k].teleport = 1;
        uses[k].kind = USE_MOVER;
        uses[k].model = k;
        uses[k].sprite = -1;
        uses[k].mover = k;
        uses[k].touch = 1;
    }
    movers[0].to_x = 1000.0f;
    movers[0].to_y = 68.0f;
    movers[0].to_z = 1000.0f;
    movers[0].to_yaw = DF_TAU * 0.25f;
    movers[1].to_x = 0.0f;
    movers[1].to_y = 68.0f;
    movers[1].to_z = 100.0f;
    mover_init(movers, 2);
    mem_zero(&scene, sizeof(scene));
    scene.models = models;
    scene.bounds = bounds;
    scene.nmodels = 2;
    scene.usables = uses;
    scene.nusables = 2;
    scene.movers = movers;
    scene.nmovers = 2;
    interact_teleport(&x, &y, &z, &yaw);
    /* Walking up to the pad: nothing until the body is in its box. */
    camera_set(&cam, 0.0f, 68.0f, 0.0f, 0.0f, 0.0f);
    interact_frame(&scene, &cam, 0.016f, 0);
    ok = !interact_teleport(&x, &y, &z, &yaw);
    camera_set(&cam, 0.0f, 68.0f, 90.0f, 0.0f, 0.0f);
    interact_frame(&scene, &cam, 0.016f, 0);
    ok = ok && interact_teleport(&x, &y, &z, &yaw) && x == 1000.0f && z == 1000.0f && y == 68.0f
        && yaw == DF_TAU * 0.25f;
    check_expect(ok, "walking into a teleport pad did not send the eye to its target");
    /* Taken: the eye is on the far pad, which does not send it back; it stays there. */
    camera_set(&cam, x, y, z, yaw, 0.0f);
    ok = 1;
    for (k = 0; k < 5; k++) {
        interact_frame(&scene, &cam, 0.016f, 0);
        ok = ok && !interact_teleport(&x, &y, &z, &yaw);
    }
    check_expect(ok, "a teleport landed on another pad, which sent it back, or went again each frame");
    /* trigview draws the pad the body stands in red: the far one now. */
    check_expect(interact_touching() == 1, "the pad the body stands in is not the one touched");
    /* Off it and on again: then it sends back. */
    camera_set(&cam, 1000.0f, 68.0f, 800.0f, 0.0f, 0.0f);
    interact_frame(&scene, &cam, 0.016f, 0);
    camera_set(&cam, 1000.0f, 68.0f, 1000.0f, 0.0f, 0.0f);
    interact_frame(&scene, &cam, 0.016f, 0);
    check_expect(interact_teleport(&x, &y, &z, &yaw) && x == 0.0f && z == 100.0f,
                 "stepping onto the far pad again did not send the eye back");
    /* By hand: a pad with no reach is never aimed at; given one, a use sends the eye. */
    camera_set(&cam, 0.0f, 40.0f, 30.0f, 0.0f, 0.0f);
    interact_frame(&scene, &cam, 0.016f, 1);
    ok = !interact_teleport(&x, &y, &z, &yaw);
    uses[0].reach = 128.0f;
    interact_frame(&scene, &cam, 0.016f, 1);
    ok = ok && interact_teleport(&x, &y, &z, &yaw) && x == 1000.0f;
    check_expect(ok, "a teleport by hand went with no reach, or not with one");
    /*
     * Third person: a use cast from the body's eye along its facing, not
     * the camera's (interact_request_use_from); a pad set off by the
     * game's named body walking into it, the camera elsewhere.
     */
    {
        UseHit hit;
        Body pb;

        ok = interact_aim_from(&scene, 0.0f, 40.0f, 30.0f, 0.0f, 0.0f, 1.0f, &hit) && hit.usable == 0
            && !interact_aim_from(&scene, 0.0f, 40.0f, 30.0f, 0.0f, 0.0f, -1.0f, &hit);
        camera_set(&cam, 5000.0f, 68.0f, 5000.0f, 0.0f, 0.0f);
        interact_request_use_from(0.0f, 40.0f, 30.0f, 0.0f, 0.0f, 1.0f);
        interact_frame(&scene, &cam, 0.016f, interact_take_use());
        ok = ok && interact_teleport(&x, &y, &z, &yaw) && x == 1000.0f;
        check_expect(ok, "a use from the body's own eye and facing did not take what it faced");
        interact_frame(&scene, &cam, 0.016f, 0);
        body_init(&pb, 16.0f, 72.0f, 24.0f, 68.4f);
        pb.feet[0] = 0.0f;
        pb.feet[1] = 0.0f;
        pb.feet[2] = 95.0f;
        interact_set_body(&pb);
        interact_frame(&scene, &cam, 0.016f, 0);
        ok = interact_teleport(&x, &y, &z, &yaw) && x == 1000.0f;
        interact_set_body(0);
        check_expect(ok, "a named body walking onto a pad did not set it off, the camera far off");
    }
}

/*
 * The eye inside a usable's box (docs/interact.md, The use key). In
 * Wayrest's palace an action record of reach 0 held the player and met
 * the ray at t 0 at every yaw, so the exit 64 units ahead could not be
 * taken; in Sentinel's the box of a big hollow model with a reach did the
 * same. Reach 0 is never used by hand; a model usable round the eye is met
 * only where the ray meets its own triangles.
 */
static void check_use_inside(void)
{
    Usable uses[3];
    Instance model;
    Bound bound;
    Mesh *hollow;
    Scene scene;
    UseHit hit;
    int k;
    int ok;

    /*
     * The hollow model: one slanted triangle whose box, 400 a side, holds
     * the eye at the origin; its plane z - y + 100 = 0 crosses the eye's
     * line 100 behind it (-z), and the eye's +x line never.
     */
    hollow = tri_mesh(-200.0f, -100.0f, -200.0f, 200.0f, -100.0f, -200.0f, 0.0f, 300.0f, 200.0f);
    check_expect(hollow != 0, "the hollow model was not allocated");
    if (!hollow) {
        return;
    }
    place_at(&model, hollow, 0.0f, 0.0f, 0.0f);
    instance_world_box(&model, &bound);
    mem_zero(uses, sizeof(uses));
    for (k = 0; k < 3; k++) {
        uses[k].model = -1;
        uses[k].sprite = -1;
        uses[k].mover = -1;
        uses[k].nz = 1.0f;
    }
    /* 0: an action box 200 a side round the eye at the origin, reach 0, a chain's alone. */
    uses[0].kind = USE_OTHER;
    uses[0].hw = 100.0f;
    uses[0].hh = 100.0f;
    uses[0].hd = 100.0f;
    /* 1: an exit 64 ahead along +z, its face at 60, in reach. */
    uses[1].kind = USE_PASSAGE;
    uses[1].cz = 64.0f;
    uses[1].hw = 32.0f;
    uses[1].hh = 40.0f;
    uses[1].hd = 4.0f;
    uses[1].reach = 128.0f;
    /* 2: the hollow model, an action with a reach. */
    uses[2].kind = USE_OTHER;
    uses[2].model = 0;
    uses[2].reach = 128.0f;
    mem_zero(&scene, sizeof(scene));
    scene.models = &model;
    scene.bounds = &bound;
    scene.nmodels = 1;
    scene.usables = uses;
    scene.nusables = 3;
    ok = interact_aim_from(&scene, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, &hit) && hit.usable == 1
        && check_near(hit.dist, 60.0f, 0.01f);
    check_expect(ok, "a box round the eye took the ray from the exit ahead");
    ok = interact_aim_from(&scene, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, &hit) && hit.usable == 2
        && check_near(hit.dist, 100.0f, 0.01f);
    check_expect(ok, "the hollow model round the eye was not taken where the ray meets it");
    ok = !interact_aim_from(&scene, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, &hit) && hit.usable == -1;
    check_expect(ok, "a box round the eye was aimed at where the ray meets nothing");
    /* Out of its reach, the hollow model's triangle 100 away is not taken. */
    uses[2].reach = 64.0f;
    ok = !interact_aim_from(&scene, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, &hit);
    check_expect(ok, "the hollow model round the eye was taken past its reach");
}

/*
 * Water (docs/water.md): a body's depth by its eye, the walker's heights
 * (feet WALK_EYE under the eye, waist half WALK_HEIGHT over the feet);
 * dry off the rectangle; where two meet, the higher wins.
 */
static void check_water(void)
{
    Water w[2];
    Scene scene;
    float y;
    df_u32 c;
    int ok;

    mem_zero(w, sizeof(w));
    w[0].x0 = 0.0f;
    w[0].x1 = 1000.0f;
    w[0].z0 = 0.0f;
    w[0].z1 = 1000.0f;
    w[0].y = 100.0f;
    w[0].color = 0x102030u;
    w[1] = w[0];
    w[1].x0 = 800.0f;
    w[1].x1 = 2000.0f;
    w[1].y = 300.0f;
    w[1].color = 0x405060u;
    mem_zero(&scene, sizeof(scene));
    scene.water = w;
    scene.nwater = 2;
    ok = scene_water_body(&scene, 500.0f, 100.0f + WALK_EYE + 1.0f, 500.0f) == WATER_DRY
        && scene_water_body(&scene, 500.0f, 100.0f + WALK_EYE - 1.0f, 500.0f) == WATER_FEET
        && scene_water_body(&scene, 500.0f, 100.0f + WALK_EYE - WALK_HEIGHT * 0.5f - 1.0f, 500.0f) == WATER_WAIST
        && scene_water_body(&scene, 500.0f, 99.0f, 500.0f) == WATER_HEAD
        && scene_water_body(&scene, -10.0f, 0.0f, 500.0f) == WATER_DRY;
    check_expect(ok, "a body's depth in water is not dry, feet, waist, head by its eye");
    ok = scene_water_at(&scene, 900.0f, 500.0f, &y, &c) && y == 300.0f && c == 0x405060u
        && scene_water_at(&scene, 100.0f, 500.0f, &y, &c) && y == 100.0f
        && !scene_water_at(&scene, 3000.0f, 500.0f, &y, &c);
    scene.nwater = 0;
    ok = ok && !scene_water_at(&scene, 100.0f, 500.0f, &y, &c);
    check_expect(ok, "the water over a point is not the highest there, or there is some where none is");
}

static void check_interact(void)
{
    static const float qx[4] = { 0.0f, 40.0f, 40.0f, 0.0f };
    static const float qy[4] = { 0.0f, 0.0f, 80.0f, 80.0f };
    static const float qz[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    static const float wx[4] = { -500.0f, 500.0f, 500.0f, -500.0f };
    static const float wy[4] = { -10.0f, -10.0f, 200.0f, 200.0f };
    Mesh *door;
    Mesh *wall;
    Instance models[3];
    Mover movers[2];
    Usable uses[2];
    Scene scene;
    Camera cam;
    UseHit hit;
    Bound b;

    door = fan_mesh(qx, qy, qz, 4, 0.0f, 0.0f, -1.0f);
    wall = fan_mesh(wx, wy, qz, 4, 0.0f, 0.0f, -1.0f);
    check_expect(door && wall, "interact meshes were not allocated");
    if (!door || !wall) {
        return;
    }
    /* A door 40 wide hinged at its origin, at z 100; a wall at z 100 behind a passage at x 200. */
    place_at(&models[0], door, 0.0f, 0.0f, 100.0f);
    place_at(&models[1], wall, 700.0f, 0.0f, 100.0f);
    place_at(&models[2], wall, 0.0f, 0.0f, 80.0f);
    mem_zero(movers, sizeof(movers));
    movers[0].inst = &models[0];
    movers[0].model = 0;
    movers[0].ry = -DF_TAU * 0.25f;
    movers[0].secs = 1.0f;
    movers[0].next = -1;
    movers[0].door = 1;
    movers[1].inst = &models[0];
    movers[1].model = 0;
    movers[1].next = -1;
    mover_init(movers, 1);
    mem_zero(uses, sizeof(uses));
    uses[0].kind = USE_MOVER;
    uses[0].model = 0;
    uses[0].sprite = -1;
    uses[0].mover = 0;
    uses[0].reach = 128.0f;
    uses[1].kind = USE_PASSAGE;
    uses[1].model = -1;
    uses[1].sprite = -1;
    uses[1].mover = -1;
    uses[1].cx = 400.0f;
    uses[1].cy = 40.0f;
    uses[1].cz = 100.0f;
    uses[1].nx = 0.0f;
    uses[1].nz = -1.0f;
    uses[1].hw = 20.0f;
    uses[1].hh = 40.0f;
    uses[1].hd = 8.0f;
    uses[1].reach = 128.0f;
    uses[1].what = 7;
    mem_zero(&scene, sizeof(scene));
    scene.models = models;
    scene.nmodels = 2;
    scene.usables = uses;
    scene.nusables = 2;
    scene.movers = movers;
    scene.nmovers = 1;

    camera_set(&cam, 20.0f, 40.0f, 50.0f, 0.0f, 0.0f);
    check_expect(interact_aim(&scene, &cam, &hit) && hit.usable == 0 && check_near(hit.dist, 50.0f, 0.5f),
                 "the door in the middle of the view, 50 away, was not aimed at");
    camera_set(&cam, 20.0f, 40.0f, -100.0f, 0.0f, 0.0f);
    check_expect(!interact_aim(&scene, &cam, &hit), "a door 200 away was in reach");
    camera_set(&cam, 20.0f, 40.0f, 50.0f, DF_TAU * 0.25f, 0.0f);
    check_expect(!interact_aim(&scene, &cam, &hit), "a door beside the view was aimed at");
    /* The passage is a face of the wall: its box is met before the wall behind it. */
    camera_set(&cam, 400.0f, 40.0f, 30.0f, 0.0f, 0.0f);
    check_expect(interact_aim(&scene, &cam, &hit) && hit.usable == 1 && hit.model == 1
                 && hit.dist < hit.wall,
                 "a door painted on a wall was not used before the wall");
    /* A wall in front hides the door. */
    scene.nmodels = 3;
    camera_set(&cam, 20.0f, 40.0f, 50.0f, 0.0f, 0.0f);
    check_expect(!interact_aim(&scene, &cam, &hit) && hit.model == 2,
                 "a door was used through a wall");
    scene.nmodels = 2;

    /* The passage goes to the handler; nothing happens without one. */
    g_handled = 0;
    interact_set_handler(take_use);
    check_expect(interact_use(&scene, 1) && g_handled == 1 && g_handled_what == 7,
                 "a passage did not reach the game's handler");
    interact_set_handler(0);
    check_expect(!interact_use(&scene, 1) && g_handled == 1, "a passage was taken with no handler");

    /* A locked door says so and stays; with locks off it opens. */
    movers[0].lock = 10;
    check_expect(!interact_use(&scene, 0) && movers[0].state == MOVER_START,
                 "a locked door opened");
    check_expect(interact_saying(0) != 0, "a locked door said nothing");
    interact_set_locks(0);
    check_expect(interact_use(&scene, 0) && movers[0].state == MOVER_FORWARD,
                 "with locks off a locked door did not open");
    interact_set_locks(1);
    movers[0].lock = 0;
    mover_step(&scene, 0.5f);
    check_expect(check_near(movers[0].t, 0.5f, 0.001f) && mover_busy(&scene, 0),
                 "a door is not half open half way");
    check_expect(!mover_start(&scene, 0), "a moving door started again");
    mover_step(&scene, 0.6f);
    check_expect(movers[0].state == MOVER_END && check_near(models[0].m[0], 0.0f, 0.001f)
                 && check_near(models[0].m[6], 1.0f, 0.001f)
                 && check_near(models[0].x, 0.0f, 0.001f) && check_near(models[0].z, 100.0f, 0.001f),
                 "an open door is not a quarter turn about its hinge");
    /* Open, its box swung back: the eye that met it now misses it. */
    camera_set(&cam, 20.0f, 40.0f, 50.0f, 0.0f, 0.0f);
    check_expect(!interact_aim(&scene, &cam, &hit), "an open door is still in the doorway");
    check_expect(mover_sweep(&movers[0], &b) && b.ex > 19.0f && b.ez > 19.0f
                 && b.cx - b.ex < 0.5f && b.cz + b.ez > 139.0f,
                 "a door's sweep box does not hold its quarter turn");
    mover_start(&scene, 0);
    mover_step(&scene, 2.0f);
    check_expect(movers[0].state == MOVER_START && check_near(models[0].m[0], 1.0f, 0.001f),
                 "a door used again did not shut");

    /* A chain: starting the first starts the second; a once mover stays at its end. */
    movers[0].next = 1;
    movers[1].inst = 0;
    movers[1].once = 1;
    movers[1].secs = 0.0f;
    scene.nmovers = 2;
    check_expect(mover_start(&scene, 0) && movers[1].state == MOVER_FORWARD,
                 "the next mover in a chain did not start");
    mover_step(&scene, 1.5f);
    check_expect(movers[0].state == MOVER_END && movers[1].state == MOVER_END,
                 "a chain did not reach its end");
    mover_start(&scene, 0);
    check_expect(movers[0].state == MOVER_BACK && movers[1].state == MOVER_END,
                 "a once mover went back");
    mover_step(&scene, 1.5f);
    movers[0].next = -1;
    movers[1].state = MOVER_START; movers[0].next = 1;
    mover_restore_motion(&movers[0],0.25f,1);
    check_expect(mover_busy(&scene,0) && check_near(mover_progress(&movers[0]),0.25f,0.001f) &&
                 movers[1].state == MOVER_START,"restoring partial motion does not restart the mover's chain");
    mover_step(&scene,0.25f);
    check_expect(check_near(mover_progress(&movers[0]),0.5f,0.001f),"restored forward motion resumes from its saved fraction");
    mover_restore_motion(&movers[0],0.75f,-1); mover_step(&scene,0.25f);
    check_expect(check_near(mover_progress(&movers[0]),0.5f,0.001f),"restored backward motion resumes from its saved fraction");
    movers[0].next = -1;
}

/* A positioned voice's state by the handle's slot, the low five bits (sound.c). */
static SoundSpot voice_spot(int handle)
{
    SoundSpot spot;

    mem_zero(&spot, sizeof(spot));
    sound_voice_at(handle & 31, &spot);
    return spot;
}

/*
 * Water that moves and blob shadows (docs/water.md, docs/sprites.md): their pictures made by code. The ripple lies between DRAW_WATER_LOW
 * and white and is not flat, and its rows and columns wrap (whole periods); the shadow disc is darkest in its middle and white at its corners.
 */
static void check_water_shadow_pictures(void)
{
    static df_u16 water[DRAW_WATER_TEX * DRAW_WATER_TEX], shadow[DRAW_SHADOW_TEX * DRAW_SHADOW_TEX];
    int i, low = 0xffff, high = 0, white = 0xffff;

    draw_water_picture(water);
    for (i = 0; i < DRAW_WATER_TEX * DRAW_WATER_TEX; i++) {
        int g = (water[i] >> 5) & 63;

        if (g < low) { low = g; }
        if (g > high) { high = g; }
    }
    check_expect(low < high && low >= df_ifloor(DRAW_WATER_LOW * 63.0f) - 1 && high <= 63, "the water's ripple is flat or out of its range");
    check_expect(df_absf((float)((water[0] >> 5) & 63) - (float)((water[DRAW_WATER_TEX - 1] >> 5) & 63)) <= 6.0f &&
                 df_absf((float)((water[0] >> 5) & 63) - (float)((water[(DRAW_WATER_TEX - 1) * DRAW_WATER_TEX] >> 5) & 63)) <= 6.0f,
                 "the water's ripple does not wrap at its edges");
    draw_shadow_picture(shadow);
    check_expect(shadow[0] == white && shadow[DRAW_SHADOW_TEX * DRAW_SHADOW_TEX - 1] == white &&
                 ((shadow[(DRAW_SHADOW_TEX / 2) * DRAW_SHADOW_TEX + DRAW_SHADOW_TEX / 2] >> 5) & 63) < 63 - df_ifloor(DRAW_SHADOW_DEPTH * 63.0f) / 2,
                 "the shadow disc is not dark in its middle and white at its corners");
}

/*
 * A blob shadow's plane (shadowplane.h, docs/sprites.md): along an axis the halves that found a floor and are no steeper than
 * SHADOW_SLOPE_MOST tilt the disc, their mean when both count, the one alone when one does, level when neither; a side with no floor (a
 * wall), a drop (a ledge) or a riser either way (a stair's middle) never leaves the disc out, and the tilt never passes SHADOW_SLOPE_MOST.
 */
static void check_shadow_plane(void)
{
    const float y = 40.0f, r = 10.0f, ramp = SHADOW_SLOPE_MOST * 0.5f, cliff = SHADOW_SLOPE_MOST * 4.0f;
    int lo_ok, hi_ok, lo, hi, over = 0;

    check_expect(shadow_rise(y, 1, y, 1, y, r) == 0.0f, "a level floor tilts the shadow");
    check_expect(check_near(shadow_rise(y, 1, y - ramp * r, 1, y + ramp * r, r), ramp, 0.0001f),
                 "a shadow on an even ramp is not tilted to the ramp");
    check_expect(shadow_rise(y, 0, 0.0f, 1, y, r) == 0.0f && shadow_rise(y, 1, y, 0, 0.0f, r) == 0.0f,
                 "a shadow beside a wall on a level floor is tilted");
    check_expect(check_near(shadow_rise(y, 0, 0.0f, 1, y + ramp * r, r), ramp, 0.0001f),
                 "a shadow beside a wall on a ramp does not take the open half's rise");
    check_expect(shadow_rise(y, 1, y - cliff * r, 1, y, r) == 0.0f,
                 "a shadow at a ledge is tilted down the drop, not level with the floor it stands on");
    check_expect(check_near(shadow_rise(y, 1, y - cliff * r, 1, y + ramp * r, r), ramp, 0.0001f),
                 "a shadow at a ledge on a ramp does not take the ramp's half alone");
    check_expect(shadow_rise(y, 1, y - cliff * r, 1, y + cliff * r, r) == 0.0f && shadow_rise(y, 0, 0.0f, 0, 0.0f, r) == 0.0f,
                 "a shadow mid-stair, or with no floor either side, is not level");
    check_expect(check_near(shadow_rise(y, 0, 0.0f, 1, y + SHADOW_SLOPE_MOST * r * 0.99f, r), SHADOW_SLOPE_MOST * 0.99f, 0.0001f)
                 && shadow_rise(y, 0, 0.0f, 1, y + SHADOW_SLOPE_MOST * r * 1.01f, r) == 0.0f,
                 "a half just under SHADOW_SLOPE_MOST does not count, or one just past it does");
    /* Every pair of sides, found or not, a riser's height either way: the tilt within SHADOW_SLOPE_MOST. */
    for (lo_ok = 0; lo_ok < 2; lo_ok++) {
        for (hi_ok = 0; hi_ok < 2; hi_ok++) {
            for (lo = -40; lo <= 40; lo += 4) {
                for (hi = -40; hi <= 40; hi += 4) {
                    if (df_absf(shadow_rise(y, lo_ok, y + (float)lo, hi_ok, y + (float)hi, r)) > SHADOW_SLOPE_MOST + 0.0001f) { over++; }
                }
            }
        }
    }
    check_expect(over == 0, "a shadow tilted past SHADOW_SLOPE_MOST");
}

/*
 * Rain on the roof (docs/sound.md, Soundscape.roof): indoors under a roof the rain loop eases to SOUND_MUFFLE in a hundred of the weather's
 * rain; with no roof (a dungeon) none; outdoors the whole.
 */
/* Five seconds of frames: the rain's fade (half its volume a second) has reached any target. */
#define ROOF_TEST_FRAMES 150
static void check_sound_roof(void)
{
    static Level level;
    static Soundscape sc;
    static signed char data[64];
    SoundClip clip;
    Weather weather;
    Camera cam;
    int f;

    clip.data = data; clip.frames = 64; clip.rate = 11025;
    mem_zero(&weather, sizeof(weather)); mem_zero(&level, sizeof(level)); mem_zero(&sc, sizeof(sc));
    weather.kind = WEATHER_RAIN; weather.rain = 1.0f;
    sc.rain = &clip; sc.roof = 1;
    level.sound = &sc; level.scene.outdoor = 0;
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    sound_set_on(1);
    for (f = 0; f < ROOF_TEST_FRAMES; f++) { ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT); }
    check_expect(check_near(ambience_rain_gain(), (float)SOUND_MUFFLE / (float)SOUND_MUFFLE_WHOLE, 0.01f), "rain under a roof is not heard muffled");
    sc.roof = 0;
    for (f = 0; f < ROOF_TEST_FRAMES; f++) { ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT); }
    check_expect(ambience_rain_gain() == 0.0f, "rain is heard indoors with no roof (a dungeon)");
    level.scene.outdoor = 1;
    for (f = 0; f < ROOF_TEST_FRAMES; f++) { ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT); }
    check_expect(check_near(ambience_rain_gain(), 1.0f, 0.01f), "rain outdoors is not the whole");
    weather.rain = 0.0f; level.scene.outdoor = 0;
    for (f = 0; f < ROOF_TEST_FRAMES; f++) { ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT); }
    ambience_frame(0, &cam, &weather, 0.0f, 0, LIFT_DT);
}

/*
 * Through walls (docs/sound.md): a wall in the plane z 100 between the
 * listener at the origin and a sound at z 200, at the default 80% volume,
 * with the sound's inner radius past it so distance takes nothing.
 */
static void check_sound_walls(void)
{
    static Level level;
    static Instance in[1];
    static signed char data[64];
    SoundClip clip;
    SoundSpot free_voice;
    Weather weather;
    Camera cam;
    Mesh *wall;
    int behind;
    int beside;
    int f;

    clip.data = data;
    clip.frames = 64;
    clip.rate = 11025;
    mem_zero(&weather, sizeof(weather));
    mem_zero(&level, sizeof(level));
    wall = upright_quad(-100.0f, 100.0f, -100.0f, 100.0f, 100.0f);
    body_scene(&level.scene, in, &wall, 1);
    camera_set(&cam, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    sound_set_on(1);
    sound_set_mix_rate(11025);
    /* A new place stops every voice, so the first frame comes before the sounds. */
    ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT);
    behind = sound_play_at(&clip, 0.0f, 0.0f, 200.0f, 400.0f, 1000.0f, 1.0f, SOUND_LOOP);
    beside = sound_play_at(&clip, -300.0f, 0.0f, 0.0f, 400.0f, 1000.0f, 1.0f, SOUND_LOOP);
    /* Answered on their first frame, before they are ever mixed: a grunt is not heard through the wall. */
    ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT);
    check_expect(check_near(voice_spot(behind).gain, 0.8f * 0.35f, 0.01f) && voice_spot(behind).muffled == 1.0f,
                 "a sound behind a wall is not cut on its first frame");
    check_expect(check_near(voice_spot(beside).gain, 0.8f, 0.01f) && voice_spot(beside).muffled == 0.0f,
                 "a sound with nothing in the way was cut");
    /* The listener comes past the wall: it clears within sixteen voices' turns and an ease. */
    cam.z = 150.0f;
    for (f = 0; f < 30; f++) {
        ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT);
    }
    check_expect(voice_spot(behind).muffled == 0.0f && check_near(voice_spot(behind).gain, 0.8f, 0.01f),
                 "past the wall the sound stayed muffled");
    sound_stop_all();
    /* A sound against its own wall, as a torch is: the ray stops short of it. */
    cam.z = 0.0f;
    behind = sound_play_at(&clip, 0.0f, 0.0f, 104.0f, 400.0f, 1000.0f, 1.0f, SOUND_LOOP);
    ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT);
    check_expect(voice_spot(behind).muffled == 0.0f, "a sound against its own wall was taken as behind it");
    sound_stop_all();
    /* Switched off: no walls at all, and no ray answers. */
    sound_set_muffle(100);
    behind = sound_play_at(&clip, 0.0f, 0.0f, 200.0f, 400.0f, 1000.0f, 1.0f, SOUND_LOOP);
    ambience_frame(&level, &cam, &weather, 0.0f, 0, LIFT_DT);
    check_expect(check_near(voice_spot(behind).gain, 0.8f, 0.01f) && !voice_spot(behind).checked,
                 "with sndmuffle 100 a ray was still cast");
    sound_set_muffle(SOUND_MUFFLE);
    sound_stop_all();
    /* A free voice is not reported as a point. */
    check_expect(!sound_voice_at(0, &free_voice), "a free voice was reported as playing from a point");
}

/*
 * What is kept outlives a heap set with mem_heap_use, on the host as on
 * the target: a table first read under a screen's scratch heap died with
 * that heap on the host alone.
 */
static void check_mem_keep(void)
{
    MemHeap *heap;
    MemHeap *was;
    void *kept;
    void *inside;

    heap = mem_heap_new();
    was = mem_heap_use(heap);
    kept = mem_keep(64);
    inside = mem_alloc(32);
    mem_heap_use(was);
    check_expect(heap && kept && inside && mem_heap_bytes(heap) == 32,
                 "mem_keep went into the heap that was set, not the main one");
    mem_heap_delete(heap);
}

/*
 * Where mem_alloc takes from (mem_where) and a file's handle given back (fs.c's FsFile, docs/files.md): a heap set with mem_heap_use
 * stays the same one while temp heaps come and go, the main heap not once one has; an open and a close keep nothing on the main heap, a
 * temp heap or a heap of one's own, nor does an open that fails; a file opened on a heap of its own and closed under the main heap is
 * kept, and the main heap is not freed into.
 */
static void check_fs_close(void)
{
    static const df_u8 one[3] = { 'o', 'n', 'e' };
    char was[260];
    MemHeap *heap, *prev;
    MemWhere at_main, at_heap;
    FsFile *f;
    df_u32 m0, t0, m1, t1, kept;
    int ok;

    heap = mem_heap_new();
    prev = mem_heap_use(heap);
    mem_where(&at_heap);
    mem_heap_use(prev);
    mem_where(&at_main);
    ok = !prev && mem_where_same(&at_main) && !mem_where_same(&at_heap);
    mem_heap_use(heap);
    ok = ok && mem_where_same(&at_heap) && !mem_where_same(&at_main);
    mem_temp_begin();
    ok = ok && mem_where_same(&at_heap);
    mem_temp_end();
    ok = ok && mem_where_same(&at_heap);
    mem_heap_use(prev);
    check_expect(ok && !mem_where_same(&at_main), "mem_where: a heap of one's own changed with a temp heap, or the main heap stayed the same across one");

    vfs_root(was, (int)sizeof(was));
    vfs_mount("build/ARENA2");
    check_expect(fs_create("fsclose.dat") && fs_append(one, 3) && fs_finish(), "no file to open and close");

    mem_stats(&m0, &t0);
    fs_close(fs_open_beside("fsclose.dat"));
    ok = !fs_open_beside("fsclose.none");
    mem_stats(&m1, &t1);
    check_expect(ok && m1 == m0, "an open and a close, or a failed open, kept bytes on the main heap");

    mem_temp_begin();
    mem_stats(&m0, &t0);
    f = fs_open_beside("fsclose.dat");
    mem_stats(&m1, &t1);
    ok = f && t1 > t0;
    fs_close(f);
    ok = ok && !fs_open_beside("fsclose.none");
    mem_stats(&m1, &t1);
    mem_temp_end();
    check_expect(ok && t1 == t0, "an open and a close, or a failed open, kept bytes on a temp heap");

    prev = mem_heap_use(heap);
    f = fs_open_beside("fsclose.dat");
    kept = mem_heap_bytes(heap);
    fs_close(f);
    ok = f && kept > 0 && !fs_open_beside("fsclose.none") && mem_heap_bytes(heap) == 0;
    /* Opened on this heap, closed under the main heap: kept there, and the main heap not freed into. */
    f = fs_open_beside("fsclose.dat");
    mem_heap_use(prev);
    mem_stats(&m0, &t0);
    fs_close(f);
    mem_stats(&m1, &t1);
    check_expect(ok, "an open and a close, or a failed open, kept bytes on a heap of its own");
    check_expect(mem_heap_bytes(heap) == kept && m1 == m0, "a file closed under another heap than its open's was freed into it");
    mem_heap_delete(heap);

    fs_delete("fsclose.dat");
    vfs_mount(was);
}

/*
 * mem_release: a block given back to the heap it came from, off the track
 * that holds it (so its owner never frees it twice), kept when the track
 * has overflowed, and its bytes off the heap's count.
 */
static void check_mem_release(void)
{
    MemHeap *heap;
    MemHeap *was;
    void *list[4];
    void *a;
    void *b;
    void *c;
    df_u32 m0, t0, m1, t1;
    int count;

    heap = mem_heap_new();
    was = mem_heap_use(heap);
    count = 0;
    mem_track(list, 4, &count);
    a = mem_alloc(32);
    b = mem_alloc(48);
    c = mem_alloc(16);
    mem_release(b, 48);
    mem_track(0, 0, 0);
    mem_heap_use(was);
    check_expect(count == 2 && list[0] == a && list[1] == c && mem_heap_bytes(heap) == 48,
                 "mem_release did not take a block off its heap and its track");
    was = mem_heap_use(heap);
    count = 0;
    mem_track(list, 1, &count);
    a = mem_alloc(8);
    b = mem_alloc(8);
    mem_release(b, 8);
    mem_track(0, 0, 0);
    mem_heap_use(was);
    check_expect(a && count == 2 && mem_heap_bytes(heap) == 64,
                 "mem_release freed a block an overflowed track may still list");
    mem_heap_delete(heap);
    mem_stats(&m0, &t0);
    a = mem_alloc(1000);
    mem_release(a, 1000);
    mem_stats(&m1, &t1);
    check_expect(m1 == m0 && t1 == t0, "mem_release did not give the bytes back to the heap's count");
}

/* One frame fed to the profile: frame_ms long, swap_ms of it the swap, at mhz. */
static void prof_feed_frame(float frame_ms, float swap_ms, int mhz)
{
    df_u32 c[PROF_STAGES];
    int i;

    for (i = 0; i < PROF_STAGES; i++) {
        c[i] = 0;
    }
    c[PROF_FRAME] = (df_u32)(frame_ms * 1000.0f) * (df_u32)mhz;
    c[PROF_SWAP] = (df_u32)(swap_ms * 1000.0f) * (df_u32)mhz;
    prof_feed(c, mhz);
}

/*
 * The time spare before the retrace (prof_spare_ms), which the streams load
 * in. Each case is the last frame's work, its time without the swap.
 */
static void check_prof_spare(void)
{
    const float fallback = 3.0f;

    /* 10 ms of work: 16.67 - 10, less the 1.5 margin. */
    prof_feed_frame(12.0f, 2.0f, 100);
    check_expect(check_near(prof_spare_ms(1, fallback), 5.17f, 0.01f), "the spare time before the retrace is wrong");
    /* 2 ms of work leaves far more than a frame should spend loading. */
    prof_feed_frame(4.0f, 2.0f, 100);
    check_expect(check_near(prof_spare_ms(1, fallback), 8.0f, 0.01f), "the spare time passed its ceiling");
    /* 14 ms of work just makes this retrace, with little over the floor. */
    prof_feed_frame(16.0f, 2.0f, 100);
    check_expect(check_near(prof_spare_ms(1, fallback), 1.17f, 0.01f), "a tight frame's spare time is wrong");
    /* 15 ms of work has no room for the floor: it counts to the next retrace, under the ceiling. */
    prof_feed_frame(17.0f, 2.0f, 100);
    check_expect(check_near(prof_spare_ms(1, fallback), 8.0f, 0.01f), "a frame that misses its retrace did not count to the next");
    /* What cannot be known: vsync off, no frame timed, the counter not calibrated. */
    check_expect(prof_spare_ms(0, fallback) == fallback, "with vsync off the spare time is not the fallback");
    prof_feed_frame(0.0f, 0.0f, 100);
    check_expect(prof_spare_ms(1, fallback) == fallback, "with no frame timed the spare time is not the fallback");
    prof_feed_frame(12.0f, 2.0f, 0);
    check_expect(prof_spare_ms(1, fallback) == fallback, "uncalibrated, the spare time is not the fallback");
    /* The calibration back as check_prof left it. */
    prof_feed_frame(0.0f, 0.0f, 100);
}

/* The frame profile's sums (docs/profile.md): fed cycles at a known rate. */
static void check_prof(void)
{
    df_u32 c[PROF_STAGES];
    int f;
    int i;

    /* At 100 MHz a millisecond is 100000 cycles. Frames of 10 ms, models 4, one frame of models 9. */
    for (f = 0; f < 60 && prof_frames() == 0; f++) {
        for (i = 0; i < PROF_STAGES; i++) {
            c[i] = 0;
        }
        c[PROF_FRAME] = 1000000u;
        c[PROF_MODELS] = f == 3 ? 900000u : 400000u;
        prof_feed(c, 100);
    }
    check_expect(prof_frames() == 50 && prof_mhz() == 100, "the profile's half second is not 50 frames of 10 ms");
    check_expect(check_near(prof_ms(PROF_FRAME), 10.0f, 0.01f)
                 && check_near(prof_ms(PROF_MODELS), 4.1f, 0.01f)
                 && check_near(prof_peak_ms(PROF_MODELS), 9.0f, 0.01f)
                 && prof_ms(PROF_SWAP) == 0.0f,
                 "the profile's means or worst frame are wrong");
    check_expect(df_eq(prof_name(PROF_MODELS), "models") && df_eq(prof_name(PROF_STREAM), "stream")
                 && df_eq(prof_name(PROF_PLAY), "play"),
                 "the profile's stage names are wrong");
}

/* A fake card for the residency test: a P8 chain is 4/3 of its top level, a cutout twice that. */
static int g_fake_h;
static int g_fake_released;

static df_u32 fake_bytes(int side, int cutout)
{
    df_u32 b;

    b = (df_u32)side * (df_u32)side * 4u / 3u + 8u;
    return cutout ? b * 2u : b;
}

static int fake_upload(int slot, int drop, df_u32 addr, df_u32 *handle)
{
    (void)slot;
    (void)drop;
    (void)addr;
    *handle = (df_u32)++g_fake_h;
    return 1;
}

static void fake_release(df_u32 handle)
{
    (void)handle;
    g_fake_released++;
}

/*
 * A full card's eviction finds its copies TEXRES_EVICT_BATCH at a time
 * (texres.c, evict_queue_fill), in the order a pass each would: the
 * copies freed are always the least recently drawn. 60 small walls go
 * sharp a frame each, are drawn again in an order scattered against
 * where they lie on the card, and a 64 a side picture then wants room on
 * the full card: more than a batch must go before buddies make its
 * block, and exactly the longest undrawn go.
 */
static void check_texres_batch(void)
{
    enum { WALLS = 60, BIG = 100, WALL_SIDE = 16, BIG_SIDE = 64, SCATTER = 37 };
    TexResOps ops;
    int order[WALLS];
    int evicted;
    int prefix;
    int i;

    ops.bytes = fake_bytes;
    ops.upload = fake_upload;
    ops.release = fake_release;
    /* The walls' 8 x 8 and 16 x 16 copies and the big one's 8 x 8, with no 8 KB block left over. */
    texres_begin(4096u, 4096u + 48u * 1024u, &ops);
    for (i = 0; i < WALLS; i++) {
        texres_add(i, WALL_SIDE, 0, 0.25f);
    }
    texres_add(BIG, BIG_SIDE, 0, 0.25f);
    for (i = 0; i < WALLS; i++) {
        texres_note(i, 1.0f);
        texres_service(400.0f, 1024u * 1024u);
    }
    for (i = 0; i < WALLS; i++) {
        order[i] = (i * SCATTER) % WALLS;
        texres_note(order[i], 1.0f);
        texres_service(400.0f, 1024u * 1024u);
    }
    texres_note(BIG, 1.0f);
    texres_service(400.0f, 1024u * 1024u);
    evicted = 0;
    prefix = 1;
    for (i = 0; i < WALLS; i++) {
        int gone;

        gone = texres_drop(order[i]) > 0;
        evicted += gone;
        /* Drawn later than one that stayed, and gone: not the longest undrawn first. */
        if (gone && evicted != i + 1) {
            prefix = 0;
        }
    }
    check_expect(texres_drop(BIG) == 0, "the picture wanting room on a full card did not get its full size");
    check_expect(evicted > TEXRES_EVICT_BATCH && prefix,
                 "a full card's eviction did not free the longest undrawn copies, more than a batch of them, in order");
    for (i = 0; i < WALLS; i++) {
        texres_remove(i);
    }
    texres_remove(BIG);
    texres_end();
}

/*
 * A near sprite's floor (texres.c, NEAR_SPRITE): a card filled with the
 * sharp copies of walls drawn this frame at 0, nearer than anything, as
 * a dungeon room's are. A creature at 100 gets 32 a side at least from a
 * wall's room; one at 1000 is not rescued; the walls settle round it.
 */
static void check_texres_floor(void)
{
    TexResOps ops;
    int frame;
    int i;

    ops.bytes = fake_bytes;
    ops.upload = fake_upload;
    ops.release = fake_release;
    texres_begin(4096u, 4096u + 128u * 1024u, &ops);
    for (i = 0; i < 12; i++) {
        texres_add(i, 128, 0, 0.25f);
    }
    texres_add(20, 64, 1, 1.0f);
    texres_add(21, 64, 1, 1.0f);
    for (frame = 0; frame < 8; frame++) {
        for (i = 0; i < 12; i++) {
            texres_note(i, 0.0f);
        }
        texres_service(400.0f, 1024u * 1024u);
    }
    check_expect(texres_largest_free() < fake_bytes(32, 1),
                 "the walls did not fill the card for the floor test");
    /* The far one first: it is not near, so it stays as it is. */
    for (frame = 0; frame < 3; frame++) {
        for (i = 0; i < 12; i++) {
            texres_note(i, 0.0f);
        }
        texres_note(21, 1000.0f);
        texres_service(400.0f, 1024u * 1024u);
    }
    check_expect(texres_drop(21) == 3, "a far sprite took a nearer wall's room");
    for (frame = 0; frame < 3; frame++) {
        for (i = 0; i < 12; i++) {
            texres_note(i, 0.0f);
        }
        texres_note(20, 100.0f);
        texres_service(400.0f, 1024u * 1024u);
    }
    check_expect(texres_drop(20) >= 0 && texres_drop(20) <= 1,
                 "a near sprite was left below 32 a side while walls held the card");
    {
        int sharp_walls;

        sharp_walls = 0;
        for (i = 0; i < 12; i++) {
            sharp_walls += texres_drop(i) < 4;
        }
        check_expect(sharp_walls >= 3, "the walls did not settle round the rescued sprite");
    }
    for (i = 0; i < 12; i++) {
        texres_remove(i);
    }
    texres_remove(20);
    texres_remove(21);
    texres_end();
}

/* The card's residency for a streamed world (docs/streaming.md, The card). */
static void check_texres(void)
{
    TexResOps ops;
    df_u32 used, room;
    int added, sharp, uploads, evictions;
    int i;

    ops.bytes = fake_bytes;
    ops.upload = fake_upload;
    ops.release = fake_release;
    /* 256 KB: one 256 chain (a 128 KB block) beside the small copies, not two. */
    texres_begin(4096u, 4096u + 256u * 1024u, &ops);
    for (i = 0; i < 4; i++) {
        check_expect(texres_add(i, 256, 0, 0.25f), "a picture's small copy did not go on the card");
    }
    check_expect(texres_drop(0) == 5, "a 256 picture's small copy is not its 8 x 8 level");
    /* Near the camera (focal 400, density 0.25: full size within 1600 units). */
    texres_note(0, 100.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(0) == 0, "a picture drawn near did not get its full size");
    texres_note(1, 3000.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(1) == 1, "a picture drawn at 3000 did not get half size");
    /* Slot 2 near, this frame: the full card frees the copy drawn longest ago, slot 0's. */
    texres_note(1, 3000.0f);
    texres_service(400.0f, 1024u * 1024u);
    texres_note(2, 50.0f);
    texres_note(1, 3000.0f);
    texres_service(400.0f, 1024u * 1024u);
    texres_stats(&added, &sharp, &used, &room, &uploads, &evictions);
    check_expect(texres_drop(2) == 0 && texres_drop(1) == 1 && texres_drop(0) == 5 && evictions >= 1,
                 "a full card did not free the sharp copy drawn longest ago");
    /* Three near at once with room for one: the others settle a level or more down. */
    texres_note(0, 10.0f);
    texres_note(1, 10.0f);
    texres_note(2, 10.0f);
    texres_service(400.0f, 1024u * 1024u);
    texres_note(0, 10.0f);
    texres_note(1, 10.0f);
    texres_note(2, 10.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(0) < 5 && texres_drop(1) < 5 && texres_drop(2) < 5
                 && texres_drop(0) + texres_drop(1) + texres_drop(2) >= 2,
                 "three pictures near on a card for one were not downsized to fit");
    /* A budget too small for a 256 chain still sends one copy a frame, never two. */
    texres_note(3, 10.0f);
    texres_service(400.0f, 16u);
    check_expect(texres_drop(3) < 5, "a small budget sent nothing at all");
    for (i = 0; i < 4; i++) {
        texres_remove(i);
    }
    texres_stats(&added, &sharp, &used, &room, &uploads, &evictions);
    check_expect(added == 0 && sharp == 0 && used == 0 && room == 256u * 1024u,
                 "removing every picture did not give the whole card back");
    /* Joined again: the small copy in one 128 KB half, the full chain in the other, which was cut up. */
    check_expect(texres_add(0, 256, 0, 0.25f), "a small copy did not fit an empty card");
    texres_note(0, 10.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(0) == 0, "freed blocks did not join back into a 256 KB block");
    texres_remove(0);
    texres_end();
    /*
     * A sprite first (docs/streaming.md, The card): a 384 KB card has a
     * 256 KB block for one sprite's chain or a wall's, not both sharp.
     * The sprite is served first though the wall is nearer; then a sharp
     * wall drawn this frame keeps its room from a farther sprite, and
     * gives it to a nearer one.
     */
    texres_begin(4096u, 4096u + 384u * 1024u, &ops);
    check_expect(texres_add(0, 256, 0, 0.25f) && texres_add(1, 256, 1, 0.25f),
                 "a wall's or a sprite's small copy did not go on the card");
    texres_note(0, 10.0f);
    texres_note(1, 20.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(1) == 0 && texres_drop(0) > 0 && texres_drop(0) < 5,
                 "the nearer wall took the sprite's room, or the wall got nothing");
    texres_remove(1);
    texres_note(0, 10.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(0) == 0, "alone, the wall did not get its full size");
    check_expect(texres_add(1, 256, 1, 0.25f), "the sprite's small copy did not come back");
    /* A nearer wall (the ground under the camera) keeps its room: the sprite settles lower. */
    texres_note(0, 10.0f);
    texres_note(1, 500.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(0) == 0 && texres_drop(1) > 0 && texres_drop(1) < 5,
                 "a sprite took the room of a wall nearer than itself");
    /* A farther wall gives its room to a near sprite. */
    texres_note(0, 1000.0f);
    texres_note(1, 10.0f);
    texres_service(400.0f, 1024u * 1024u);
    check_expect(texres_drop(1) == 0 && texres_drop(0) > 0,
                 "a sharp wall farther than a near sprite did not give it its room");
    texres_remove(0);
    texres_remove(1);
    texres_end();
    /*
     * A walk's churn: pictures come and go and sharpen at all sizes, in
     * no order. The small blocks keep to the top of the card, so with
     * half of it free there is still a whole 128 KB block for a sprite.
     */
    {
        df_u32 seed;
        df_u32 largest;
        df_u32 free_bytes;
        int live[200];
        int step;

        texres_begin(4096u, 4096u + 1536u * 1024u, &ops);
        seed = 12345u;
        for (i = 0; i < 200; i++) {
            live[i] = 0;
        }
        for (step = 0; step < 4000; step++) {
            int k;

            seed = seed * 1664525u + 1013904223u;
            k = (int)((seed >> 8) % 200u);
            if (!live[k]) {
                live[k] = texres_add(k, 16 << ((seed >> 20) % 4u), (int)((seed >> 24) & 1u), 0.25f);
            } else if (((seed >> 16) & 7u) == 0) {
                texres_remove(k);
                live[k] = 0;
            } else {
                texres_note(k, (float)((seed >> 12) % 3000u));
                texres_service(400.0f, 1024u * 1024u);
            }
        }
        /* Every sharp copy given back, the small copies of 100 or so pictures stay. */
        for (i = 0; i < 200; i++) {
            if (live[i] && i % 2) {
                texres_remove(i);
                live[i] = 0;
            }
        }
        texres_stats(0, 0, 0, &free_bytes, 0, 0);
        largest = texres_largest_free();
        printf("texres: after a walk's churn, %u KB free, the largest block %u KB\n",
               (unsigned int)(free_bytes / 1024u), (unsigned int)(largest / 1024u));
        check_expect(free_bytes < 768u * 1024u || largest >= 128u * 1024u,
                     "half the card free and no 128 KB block whole: the small copies split it all");
        /* A sprite comes close: a region is freed whole for it, not a copy here and there. */
        check_expect(texres_add(200, 256, 1, 0.25f), "a sprite's small copy did not go on the card after the churn");
        texres_note(200, 10.0f);
        texres_service(400.0f, 1024u * 1024u);
        check_expect(texres_drop(200) == 0, "after a walk's churn a close sprite could not get its full size");
        texres_remove(200);
        for (i = 0; i < 200; i++) {
            if (live[i]) {
                texres_remove(i);
            }
        }
        texres_end();
    }
    /* Fair: three sprites wanting and a budget for nothing; the wall still gets its copy this frame. */
    texres_begin(4096u, 4096u + 1024u * 1024u, &ops);
    for (i = 0; i < 4; i++) {
        check_expect(texres_add(i, 128, i > 0, 0.25f), "a picture's small copy did not go on the card");
        texres_note(i, 10.0f);
    }
    texres_service(400.0f, 16u);
    check_expect(texres_drop(0) < 4 && (texres_drop(1) < 4 || texres_drop(2) < 4 || texres_drop(3) < 4),
                 "with sprites wanting and no budget, the wall or the sprites got no copy this frame");
    for (i = 0; i < 4; i++) {
        texres_remove(i);
    }
    texres_end();
}

/*
 * An entity's view (docs/entities.md): one facing north, seen from each
 * side, shows the record and mirroring Daggerfall's walking pictures
 * need; its sprite stands on its feet; idle, it faces the viewer.
 */
static void check_entities(void)
{
    static const float at[8][2] = {
        { 0.0f, 100.0f }, { -70.0f, 70.0f }, { -100.0f, 0.0f }, { -70.0f, -70.0f },
        { 0.0f, -100.0f }, { 70.0f, -70.0f }, { 100.0f, 0.0f }, { 70.0f, 70.0f }
    };
    /* From the north (in front), round by the west to the east: front, the left side, back, the right mirrored. */
    static const int view[8] = { 0, 1, 2, 3, 4, 3, 2, 1 };
    static const int flip[8] = { 0, 0, 0, 0, 0, 1, 1, 1 };
    Entity e;
    Flat fl;
    int ok;
    int k;

    mem_zero(&e, sizeof(e));
    e.yaw = 0.0f;
    e.moving = 1;
    e.live = 1;
    e.y = 10.0f;
    for (k = 0; k < ENTITY_VIEWS; k++) {
        e.pose[ENTITY_WALK].slot[k] = (df_u16)(100 + k);
        e.pose[ENTITY_WALK].w[k] = 40;
        e.pose[ENTITY_WALK].h[k] = 80;
        e.pose[ENTITY_IDLE].slot[k] = 0xffff;
    }
    e.pose[ENTITY_IDLE].slot[0] = 200;
    e.pose[ENTITY_IDLE].w[0] = 35;
    e.pose[ENTITY_IDLE].h[0] = 78;
    ok = 1;
    for (k = 0; k < 8; k++) {
        int f;
        int v;

        v = entity_view(&e, at[k][0], at[k][1], &f);
        ok = ok && v == view[k] && f == flip[k];
        ok = ok && entity_flat(&e, at[k][0], at[k][1], &fl) && fl.slot == 100 + view[k] && fl.flip == flip[k];
    }
    check_expect(ok, "an entity's view does not turn with it");
    /* Turned to face east, the camera in the east sees its front. */
    e.yaw = DF_TAU * 0.25f;
    check_expect(entity_flat(&e, 100.0f, 0.0f, &fl) && fl.slot == 100 && !fl.flip
                 && fl.y == 10.0f + 40.0f && fl.w == 40.0f,
                 "an entity turned east is not seen from the front from the east, or not on its feet");
    e.moving = 0;
    check_expect(entity_flat(&e, -100.0f, 0.0f, &fl) && fl.slot == 200 && !fl.flip && fl.h == 78.0f,
                 "an idle entity of one picture does not face the viewer in it");
    /*
     * A creature's idle pose turns as its walk does, each view at its own
     * size; one whose side-on picture faces the viewer's right (the
     * ghost's record 2) mirrors the other way.
     */
    e.yaw = 0.0f;
    for (k = 0; k < ENTITY_VIEWS; k++) {
        e.pose[ENTITY_IDLE].slot[k] = (df_u16)(300 + k);
        e.pose[ENTITY_IDLE].w[k] = (df_u16)(30 + k);
        e.pose[ENTITY_IDLE].h[k] = 60;
    }
    e.pose[ENTITY_IDLE].right = 1u << 2;
    ok = entity_flat(&e, -100.0f, 0.0f, &fl) && fl.slot == 302 && fl.flip && fl.w == 32.0f;
    ok = ok && entity_flat(&e, 100.0f, 0.0f, &fl) && fl.slot == 302 && !fl.flip;
    ok = ok && entity_flat(&e, -70.0f, 70.0f, &fl) && fl.slot == 301 && !fl.flip;
    ok = ok && entity_flat(&e, 0.0f, -100.0f, &fl) && fl.slot == 304 && !fl.flip;
    check_expect(ok, "a standing creature's views do not turn, or a right-facing record is not mirrored the other way");
    /* With no idle pose it stands in its walking one. */
    e.pose[ENTITY_IDLE].slot[0] = 0xffff;
    check_expect(entity_flat(&e, -100.0f, 0.0f, &fl) && fl.slot == 102 && !fl.flip && fl.h == 80.0f,
                 "an entity with no idle pose does not stand in its walking pictures");
    /*
     * Acts (Entity.act): an attack pose shows instead, turning as the
     * walk does, at its own rate; one not filled in is not shown (the
     * stand or walk is); a body (one picture) faces the viewer; a held
     * frame goes to the sprite. entity_init leaves no picture anywhere.
     */
    {
        Entity f;
        int k2;

        entity_init(&f);
        ok = 1;
        for (k2 = 0; k2 < ENTITY_POSES; k2++) {
            int v;

            for (v = 0; v < ENTITY_VIEWS; v++) {
                ok = ok && f.pose[k2].slot[v] == 0xffff;
            }
        }
        check_expect(ok && f.act == 0 && f.hold == 0 && f.radius == 0.0f, "entity_init left a picture in a pose");
        f.live = 1;
        f.moving = 1;
        for (k2 = 0; k2 < ENTITY_VIEWS; k2++) {
            f.pose[ENTITY_WALK].slot[k2] = (df_u16)(100 + k2);
            f.pose[ENTITY_WALK].w[k2] = 40;
            f.pose[ENTITY_WALK].h[k2] = 80;
            f.pose[ENTITY_ATTACK].slot[k2] = (df_u16)(500 + k2);
            f.pose[ENTITY_ATTACK].w[k2] = 50;
            f.pose[ENTITY_ATTACK].h[k2] = 82;
        }
        f.pose[ENTITY_WALK].rate = 6;
        f.pose[ENTITY_ATTACK].rate = 10;
        f.pose[ENTITY_DEAD].slot[0] = 900;
        f.pose[ENTITY_DEAD].w[0] = 90;
        f.pose[ENTITY_DEAD].h[0] = 30;
        f.act = ENTITY_ATTACK;
        ok = entity_flat(&f, -100.0f, 0.0f, &fl) && fl.slot == 502 && !fl.flip && fl.w == 50.0f && fl.rate == 10
            && entity_flat(&f, 100.0f, 0.0f, &fl) && fl.slot == 502 && fl.flip;
        check_expect(ok, "an attack does not show its own pose, turning as the walk does");
        f.act = ENTITY_HURT;
        check_expect(entity_flat(&f, -100.0f, 0.0f, &fl) && fl.slot == 102,
                     "a hurt pose not filled in was shown, not the walk");
        f.act = ENTITY_DEAD;
        f.hold = 1;
        f.frame = 3;
        check_expect(entity_flat(&f, 100.0f, 0.0f, &fl) && fl.slot == 900 && !fl.flip && fl.h == 30.0f
                     && fl.held && fl.frame == 3,
                     "a body does not face the viewer, or its held frame does not reach the sprite");
        /* See-through (ENT_TRANSLUCENT): in its walk, a swing and a hurt pose not filled in; never as a body, nor unmarked. */
        check_expect(!entity_translucent(&f), "a body is drawn see-through");
        f.flags |= ENT_TRANSLUCENT;
        check_expect(!entity_translucent(&f), "a see-through creature's body is drawn see-through");
        f.act = ENTITY_ATTACK;
        check_expect(entity_translucent(&f), "a see-through creature's swing is drawn whole");
        f.act = ENTITY_HURT;
        check_expect(entity_translucent(&f), "a see-through creature's walk, for a hurt pose not filled in, is drawn whole");
        /* A dead pose not filled in shows the walk, so it stays see-through. */
        f.act = ENTITY_DEAD;
        f.pose[ENTITY_DEAD].w[0] = 0;
        f.pose[ENTITY_DEAD].h[0] = 0;
        check_expect(entity_translucent(&f), "a see-through creature with no body picture went whole in its walk");
        f.flags &= ~(df_u32)ENT_TRANSLUCENT;
        f.act = 0;
        check_expect(!entity_translucent(&f), "an unmarked creature is drawn see-through");
    }
}

/* A table of the test's own, and a wider one a file of another program might carry. */
typedef struct RecT {
    df_u16 id;
    char name[8];
    signed char a;
    df_u8 arr[3];
    float f;
} RecT;

typedef struct RecW {
    df_u32 id;
    char name[16];
    df_i16 a;
    df_u8 arr[2];
    df_i32 f;
    df_u8 extra;
} RecW;

static const RecField g_rect_fields[] = {
    REC_FIELD("id", REC_UINT, RecT, id),
    REC_FIELD("name", REC_TEXT, RecT, name),
    REC_FIELD("a", REC_INT, RecT, a),
    REC_ARRAY("arr", REC_UINT, RecT, arr),
    REC_FIELD("f", REC_FLOAT, RecT, f)
};
static const RecSchema g_rect = { "TEST", "test", g_rect_fields, 5, (df_u16)sizeof(RecT), 0 };

static const RecField g_recw_fields[] = {
    REC_FIELD("id", REC_UINT, RecW, id),
    REC_FIELD("name", REC_TEXT, RecW, name),
    REC_FIELD("a", REC_INT, RecW, a),
    REC_ARRAY("arr", REC_UINT, RecW, arr),
    REC_FIELD("f", REC_INT, RecW, f),
    REC_FIELD("extra", REC_UINT, RecW, extra)
};
static const RecSchema g_recw = { "TEST", "test", g_recw_fields, 6, (df_u16)sizeof(RecW), 0 };

static df_u8 g_rec_buf[2048];
static df_u32 g_rec_n;

static int rec_put_test(void *ctx, const void *src, df_u32 n)
{
    (void)ctx;
    if (g_rec_n + n > sizeof(g_rec_buf)) {
        return 0;
    }
    memcpy(g_rec_buf + g_rec_n, src, n);
    g_rec_n += n;
    return 1;
}

/*
 * Record files (recfile.c, docs/records.md): rows written and merged back
 * the same; a chunk of some fields changes those alone; another
 * program's wider types are clamped, converted and cut; a field the
 * schema lacks is skipped; a damaged chunk is refused.
 */
static void check_recfile(void)
{
    RecT rows[2];
    RecW w;
    RecTable t;
    RecChunk c;
    RecMerge st;
    const RecT *r;
    df_u32 pos;
    int some[2];

    memset(rows, 0, sizeof(rows));
    rows[0].id = 7;
    strcpy(rows[0].name, "seven");
    rows[0].a = -5;
    rows[0].arr[0] = 1;
    rows[0].arr[1] = 2;
    rows[0].arr[2] = 3;
    rows[0].f = 0.25f;
    rows[1].id = 9;
    strcpy(rows[1].name, "nine");
    g_rec_n = 0;
    check_expect(rec_put_begin(rec_put_test, 0) && rec_put_rows(rec_put_test, 0, &g_rect, rows, 2, 0, 0),
                 "recfile: rows were not written");
    /* The id and a alone, for row 7. */
    rows[0].a = 42;
    some[0] = 0;
    some[1] = 2;
    check_expect(rec_put_rows(rec_put_test, 0, &g_rect, rows, 1, some, 2), "recfile: some fields were not written");
    check_expect(rec_is_file(g_rec_buf, g_rec_n), "recfile: the bytes are not a record file");
    rec_table_init(&t, &g_rect, 1);
    memset(&st, 0, sizeof(st));
    pos = 0;
    while (rec_next(g_rec_buf, g_rec_n, &pos, &c)) {
        check_expect(rec_merge(&t, &c, &st), "recfile: a chunk did not merge");
    }
    r = (const RecT *)rec_row(&t, 7);
    check_expect(t.count == 2 && st.added == 2 && st.changed == 1 && r && strcmp(r->name, "seven") == 0
                     && r->a == 42 && r->arr[2] == 3 && r->f == 0.25f && rec_row(&t, 9) != 0,
                 "recfile: the rows did not merge back with a's change alone");

    /* Another program's wider row: clamped, made a float, cut, an array in part, extra skipped. */
    memset(&w, 0, sizeof(w));
    w.id = 7;
    strcpy(w.name, "averylongname");
    w.a = 300;
    w.arr[0] = 9;
    w.f = 3;
    w.extra = 1;
    g_rec_n = 0;
    rec_put_begin(rec_put_test, 0);
    rec_put_rows(rec_put_test, 0, &g_recw, &w, 1, 0, 0);
    memset(&st, 0, sizeof(st));
    pos = 0;
    check_expect(rec_next(g_rec_buf, g_rec_n, &pos, &c) && rec_merge(&t, &c, &st), "recfile: a wider row did not merge");
    r = (const RecT *)rec_row(&t, 7);
    check_expect(r && r->a == 127 && r->f == 3.0f && strcmp(r->name, "averylo") == 0 && r->arr[0] == 9
                     && r->arr[2] == 3 && st.skipped == 1,
                 "recfile: a wider row was not clamped, converted, cut and skipped");

    /* Damaged: a chunk running past the bytes, and a field past its row. */
    pos = 0;
    check_expect(!rec_next(g_rec_buf, g_rec_n - 4, &pos, &c), "recfile: a chunk past the bytes was read");
    pos = 0;
    rec_next(g_rec_buf, g_rec_n, &pos, &c);
    g_rec_buf[8 + 8 + 12 + 20] = 200;
    check_expect(!rec_merge(&t, &c, &st), "recfile: a field past its row was merged");
}

/* The text packview_draw sends: lines counted, the last top seen. */
static int g_pv_lines;
static int g_pv_top;

static void pv_text(int x, int top, const char *s)
{
    (void)x;
    (void)s;
    g_pv_lines++;
    g_pv_top = top;
}

/* A pack: stacks and tags, the weight limit, slots and stats, moving, money; the list screen over two. */
static void check_pack(void)
{
    /* id, name, weight, stack, slot, stats */
    static const PackItem items[] = {
        { 1, "Arrow", 0.1f, 20, PACK_NO_SLOT, { 0, 0, 0, 0 } },
        { 2, "Sword", 3.0f, 1, 0, { 5, 0, 0, 0 } },
        { 3, "Helmet", 2.0f, 5, 1, { 0, 2, 0, 0 } },
        { 4, "Shield", 4.0f, 1, 1, { 0, 3, 0, 0 } }
    };
    static Pack a;
    static Pack b;
    PackView v;
    char line[PACKVIEW_LINE];

    pack_init(&a, items, 4, 10.0f);
    check_expect(pack_add(&a, 1, 30, 0) == 30 && a.count == 2 && a.stack[0].count == 20 && a.stack[1].count == 10,
                 "pack: thirty arrows are not stacks of twenty and ten");
    check_expect(pack_add(&a, 1, 5, 7) == 5 && a.count == 3, "pack: another tag merged into a stack");
    check_expect(pack_add(&a, 9, 1, 0) == 0 && pack_add(&a, 1, 0, 0) == 0, "pack: an unknown item or none was added");
    check_expect(check_near(pack_weight(&a), 3.5f, 0.001f), "pack: thirty-five arrows do not weigh 3.5");
    /* 6.5 left: two swords fit, a third does not. */
    check_expect(pack_add(&a, 2, 3, 0) == 2 && a.count == 5, "pack: the weight limit let in the wrong number");
    check_expect(!pack_equip(&a, 0) && pack_equip(&a, 3) && pack_worn(&a, 3) == 0 && pack_stat(&a, 0) == 5,
                 "pack: wearing a sword does not add its stat, or arrows were worn");
    check_expect(pack_equip(&a, 4) && pack_worn(&a, 3) == -1 && pack_stat(&a, 0) == 5,
                 "pack: a second sword does not take the slot from the first");
    /* A stack before the worn one goes: the slot follows its stack. */
    check_expect(pack_remove(&a, 0, 99) == 20 && pack_worn(&a, 3) == 0 && pack_stat(&a, 0) == 5,
                 "pack: a stack removed lost the worn one's place");
    check_expect(pack_remove(&a, 3, 1) == 1 && a.worn[0] == -1 && pack_stat(&a, 0) == 0,
                 "pack: the worn sword gone still counts");

    /* A stack of several: one is split off to wear, and nothing merges into it. */
    pack_init(&a, items, 4, 0.0f);
    pack_add(&a, 3, 3, 0);
    check_expect(pack_equip(&a, 0) && a.count == 2 && a.stack[0].count == 2 && a.stack[1].count == 1
                     && pack_worn(&a, 1) == 1 && pack_stat(&a, 1) == 2,
                 "pack: one of a stack is not split off to wear");
    pack_add(&a, 3, 1, 0);
    check_expect(a.stack[0].count == 3 && a.stack[1].count == 1, "pack: a new helmet merged into the worn one");
    pack_unequip(&a, 1);
    check_expect(pack_stat(&a, 1) == 0 && a.count == 2, "pack: taking it off did not take off its stat");

    /* Between packs: a limit holds some back; all of it, money too. */
    pack_init(&b, items, 4, 3.0f);
    a.money = 50;
    check_expect(pack_move(&a, 0, 2, &b) == 1 && a.stack[0].count == 2 && b.count == 1,
                 "pack: a move past the other's limit moved too many");
    b.max_weight = 0.0f;
    check_expect(pack_move_all(&a, &b) == 3 && a.count == 0 && b.money == 50 && !a.money
                     && check_near(pack_weight(&b), 8.0f, 0.001f),
                 "pack: everything and its money did not move");
    check_expect(pack_pay(&b, 20) && b.money == 30 && !pack_pay(&b, 31) && b.money == 30,
                 "pack: paying more than there is took money, or paying took none");

    /* The bytes alone, bound again: as a save brings it back. */
    {
        static Pack saved;

        saved = b;
        saved.items = 0;
        saved.nitems = 0;
        pack_bind(&saved, items, 4);
        check_expect(check_near(pack_weight(&saved), 8.0f, 0.001f), "pack: a pack bound again lost its things");
    }

    /* The list screen, two packs side by side, two rows a side. */
    pack_init(&a, items, 4, 0.0f);
    pack_init(&b, items, 4, 0.0f);
    pack_add(&a, 1, 5, 0);
    pack_add(&a, 2, 1, 0);
    pack_add(&a, 4, 1, 0);
    a.money = 9;
    packview_open(&v, &a, &b, 2);
    check_expect(!packview_command(&v, PACKVIEW_UP) && packview_command(&v, PACKVIEW_DOWN) && v.cursor[0] == 1,
                 "packview: the cursor does not move, or moved off the top");
    check_expect(packview_command(&v, PACKVIEW_USE) && pack_worn(&a, 1) == 0, "packview: use does not wear it");
    check_expect(packview_line(&v, 0, 1, line, (int)sizeof(line)) && strcmp(line, ">*Sword x1  3.0") == 0,
                 "packview: the worn thing under the cursor is not marked");
    packview_command(&v, PACKVIEW_USE);
    check_expect(pack_worn(&a, 1) == -1, "packview: use again does not take it off");
    check_expect(packview_command(&v, PACKVIEW_DOWN) && v.top[0] == 1 && !packview_command(&v, PACKVIEW_DOWN),
                 "packview: the list does not scroll, or ran off its end");
    check_expect(packview_line(&v, 0, 1, line, (int)sizeof(line)) && !packview_line(&v, 0, 2, line, (int)sizeof(line)),
                 "packview: a row past the end has text");
    check_expect(packview_command(&v, PACKVIEW_MOVE) && a.count == 2 && b.count == 1 && v.cursor[0] == 1,
                 "packview: move does not cross, or the cursor stayed past the end");
    packview_heading(&v, 0, line, (int)sizeof(line));
    check_expect(strcmp(line, "Weight 3.5/0.0  Money 9") == 0, "packview: the heading is not weight and money");
    g_pv_lines = 0;
    packview_draw(&v, 0, 400, 640, 10, pv_text);
    check_expect(g_pv_lines == 5 && g_pv_top == 390, "packview: the screen is not two headings and three things");
    check_expect(packview_command(&v, PACKVIEW_SWITCH) && packview_command(&v, PACKVIEW_MOVE_ALL) && !b.count && a.count == 3,
                 "packview: all of it does not come back across");
    packview_open(&v, &a, 0, 4);
    check_expect(!packview_command(&v, PACKVIEW_SWITCH) && !packview_command(&v, PACKVIEW_MOVE),
                 "packview: one pack alone switched or moved");
    printf("pack: stacks, weight, slots, moves and the list screen\n");
}

/* The text rpgview_draw sends: lines counted, the last top seen. */
static int g_rv_lines;
static int g_rv_top;

static void rv_text(int x, int top, const char *s)
{
    (void)x;
    (void)s;
    g_rv_lines++;
    g_rv_top = top;
}

/* A made-up ruleset: creation's points, levels, vitals, a blow's chance and damage, the screen; worked by hand. */
static void check_rpg(void)
{
    static RpgRules r;
    RpgSheet a;
    RpgSheet d;
    RpgBlow b;
    RpgView v;
    char line[RPGVIEW_LINE];
    df_u32 seed;
    int lo;
    int hi;
    int hits;
    int i;

    memset(&r, 0, sizeof(r));
    r.nattrs = 4;
    strcpy(r.attr_name[0], "Might");
    strcpy(r.attr_name[1], "Agility");
    strcpy(r.attr_name[2], "Wits");
    strcpy(r.attr_name[3], "Grit");
    r.attr_start = 10;
    r.attr_min = 5;
    r.attr_max = 30;
    r.create_points = 10;
    r.level_points = 2;
    r.nvitals = 3;
    strcpy(r.vital[0].name, "Health");
    r.vital[0].base = 20;
    r.vital[0].per_level = 5;
    r.vital[0].weight[3] = 100;
    strcpy(r.vital[1].name, "Stamina");
    r.vital[1].base = 10;
    r.vital[1].per_level = 2;
    r.vital[1].weight[1] = 50;
    r.vital[1].weight[3] = 50;
    strcpy(r.vital[2].name, "Focus");
    r.vital[2].weight[2] = 200;
    r.xp_first = 100;
    r.xp_growth = 150;
    r.level_max = 4;
    r.hit_base = 60;
    r.hit_min = 5;
    r.hit_max = 95;
    r.attack_weight[1] = 100;
    r.defence_weight[1] = 100;
    r.damage_weight[0] = 50;

    rpg_init(&a, &r);
    check_expect(a.level == 1 && a.points == 10 && a.vital[0] == 30 && a.vital[1] == 20 && a.vital[2] == 20,
                 "rpg: a new character is not level 1, 10 points, 30/20/20");
    for (i = 0; i < 6; i++) {
        rpg_raise(&a, &r, 0);
    }
    for (i = 0; i < 4; i++) {
        rpg_raise(&a, &r, 1);
    }
    check_expect(!a.points && a.attr[0] == 16 && a.attr[1] == 14 && !rpg_raise(&a, &r, 2),
                 "rpg: points do not spend, or spent past none");
    /* Creation may lower down to the least, which frees points. */
    check_expect(rpg_lower(&a, &r, 2) && a.attr[2] == 9 && a.points == 1 && !rpg_commit(&a, &r),
                 "rpg: a point back out does not free it, or commit took points unspent");
    rpg_raise(&a, &r, 2);
    check_expect(rpg_commit(&a, &r) && !rpg_lower(&a, &r, 0) && a.vital[1] == 22,
                 "rpg: commit does not fix the attributes, or fill Stamina to 10 + 12");
    check_expect(rpg_xp_next(&r, 1) == 100 && rpg_xp_next(&r, 2) == 150 && rpg_xp_next(&r, 3) == 225
                     && rpg_xp_next(&r, 4) == 0,
                 "rpg: experience is not 100, 150, 225, none at the last level");
    /* 350 is 100 and 150, with 100 toward the next. */
    check_expect(rpg_gain_xp(&a, &r, 350) == 2 && a.level == 3 && a.xp == 100 && a.points == 4,
                 "rpg: 350 experience is not two levels, 100 over, 4 points");
    check_expect(rpg_vital_max(&a, &r, 0) == 40 && a.vital[0] == 40, "rpg: Health at level 3 is not 20 + 10 + 10, full");
    check_expect(!rpg_hurt(&a, 0, 15) && a.vital[0] == 25 && rpg_hurt(&a, 0, 99) && !a.vital[0],
                 "rpg: a vital does not fall, or stop at 0");
    rpg_restore(&a, &r, 0, 10);
    check_expect(a.vital[0] == 10, "rpg: restore does not raise a vital");
    rpg_restore(&a, &r, 0, 999);
    check_expect(a.vital[0] == 40, "rpg: restore goes past the most");

    /* Blows: an Agility of 14 at one of 10, Might 16 giving +8. */
    rpg_init(&a, &r);
    a.attr[0] = 16;
    a.attr[1] = 14;
    rpg_init(&d, &r);
    check_expect(rpg_chance(&r, &a, &d, 0, 0) == 64 && rpg_chance(&r, &a, &d, 5, 3) == 66
                     && rpg_chance(&r, &a, &d, 90, 0) == 95 && rpg_chance(&r, &a, &d, 0, 90) == 5,
                 "rpg: the chance is not 60 + 14 - 10 and bonuses, held to 5..95");
    seed = 1;
    lo = 1000;
    hi = -1;
    hits = 0;
    for (i = 0; i < 4000; i++) {
        rpg_blow(&r, &a, &d, 4, 8, 0, 0, 0, &seed, &b);
        if (b.hit) {
            hits++;
            lo = b.damage < lo ? b.damage : lo;
            hi = b.damage > hi ? b.damage : hi;
        } else if (b.damage) {
            lo = -1;
        }
    }
    check_expect(lo == 12 && hi == 16, "rpg: a 4..8 weapon at +8 is not 12..16, or a miss did damage");
    check_expect(check_near((float)hits / 4000.0f, 0.64f, 0.03f), "rpg: blows hit at another rate than their chance");
    /* Armour: 50 takes 12..16 to 8..10, 100 halves it. */
    lo = 1000;
    hi = -1;
    for (i = 0; i < 2000; i++) {
        rpg_blow(&r, &a, &d, 4, 8, 90, 0, 50, &seed, &b);
        if (b.hit) {
            lo = b.damage < lo ? b.damage : lo;
            hi = b.damage > hi ? b.damage : hi;
        }
    }
    check_expect(lo == 8 && hi == 10, "rpg: armour 50 does not take 12..16 to 8..10");
    a.attr[0] = 0;
    do {
        rpg_blow(&r, &a, &d, 0, 0, 90, 0, 300, &seed, &b);
    } while (!b.hit);
    check_expect(b.damage == 1, "rpg: a blow that hits does less than 1");

    /* The screen. */
    rpg_init(&a, &r);
    rpgview_open(&v, &a, &r);
    check_expect(rpgview_lines(&v) == 8 && rpgview_line(&v, 0, line, (int)sizeof(line))
                     && strcmp(line, "Level 1  XP 0/100  Points 10") == 0,
                 "rpgview: the heading is not level, experience and points");
    check_expect(!rpgview_command(&v, RPGVIEW_UP) && rpgview_command(&v, RPGVIEW_RAISE) && a.attr[0] == 11,
                 "rpgview: the cursor moved off the top, or raise did not raise");
    check_expect(rpgview_line(&v, 1, line, (int)sizeof(line)) && strcmp(line, ">Might 11") == 0,
                 "rpgview: the attribute under the cursor is not marked");
    for (i = 0; i < 9; i++) {
        rpgview_command(&v, RPGVIEW_DOWN);
    }
    check_expect(v.cursor == 3 && rpgview_command(&v, RPGVIEW_LOWER) && a.attr[3] == 9 && !rpgview_command(&v, RPGVIEW_CONFIRM),
                 "rpgview: the cursor ran off the attributes, or confirm took points unspent");
    for (i = 0; i < 10; i++) {
        rpgview_command(&v, RPGVIEW_RAISE);
    }
    check_expect(!a.points && rpgview_command(&v, RPGVIEW_CONFIRM), "rpgview: confirm does not take the points spent");
    check_expect(rpgview_line(&v, 5, line, (int)sizeof(line)) && strcmp(line, " Health 39/39") == 0
                     && !rpgview_line(&v, 8, line, (int)sizeof(line)),
                 "rpgview: a vital's line is wrong, or a line past the end has text");
    g_rv_lines = 0;
    rpgview_draw(&v, 0, 400, 10, rv_text);
    check_expect(g_rv_lines == 8 && g_rv_top == 330, "rpgview: the screen is not eight lines going down");
    printf("rpg: points, levels, vitals, blows and the screen\n");
}

/* The automap's polygons, gathered: how many, and whether every corner stayed in the rectangle. */
static int g_am_polys;
static int g_am_outside;
static float g_am_lo_oow;
static df_u32 g_am_rgb;

static void am_emit(void *ctx, const AutomapCorner *corner, int n, df_u32 rgb)
{
    const AutomapView *v;
    int k;

    v = (const AutomapView *)ctx;
    g_am_polys++;
    g_am_rgb = rgb;
    for (k = 0; k < n; k++) {
        if (corner[k].x < v->x0 - 0.01f || corner[k].x > v->x1 + 0.01f || corner[k].y < v->y0 - 0.01f
            || corner[k].y > v->y1 + 0.01f) {
            g_am_outside++;
        }
        if (corner[k].oow < g_am_lo_oow) {
            g_am_lo_oow = corner[k].oow;
        }
    }
}

static int am_count(const Scene *sc, const AutomapView *v)
{
    g_am_polys = 0;
    g_am_outside = 0;
    g_am_lo_oow = 1.0e9f;
    return automap_polygons(sc, v, am_emit, (void *)v);
}

/*
 * The automap (docs/automap.md): a floor stood on is seen, one beside it
 * passed, a far one drawn is not; seen follows a model's key through a
 * scene rebuilt in another order, a place left and come back to, a save's
 * rows, and a door swung; from above only floors are drawn, cut to the
 * slice and the rectangle; from a camera what faces it.
 */
static void check_automap(void)
{
    static Scene sc;
    static Instance in[6];
    static Instance again[6];
    static Mover mv[1];
    static AutomapRow saved[8];
    Mesh *m[6];
    Camera cam;
    AutomapView v;
    float cx[4], cy[4], cz[4];
    float sx, sy;
    int drawn[2];
    int nsaved;
    int i;
    int ok;

    /* 0 the floor stood on, 1 a floor beside it, 2 a floor far off, 3 a door, 4 a ceiling, 5 a wall. */
    m[0] = flat_quad(-100.0f, 100.0f, -100.0f, 100.0f, 0.0f);
    m[1] = flat_quad(300.0f, 500.0f, -100.0f, 100.0f, 0.0f);
    m[2] = flat_quad(4900.0f, 5100.0f, -100.0f, 100.0f, 0.0f);
    m[3] = upright_quad(-20.0f, 20.0f, 0.0f, 80.0f, 0.0f);
    cx[0] = -100.0f; cy[0] = 100.0f; cz[0] = -100.0f;
    cx[1] = -100.0f; cy[1] = 100.0f; cz[1] = 100.0f;
    cx[2] = 100.0f;  cy[2] = 100.0f; cz[2] = 100.0f;
    cx[3] = 100.0f;  cy[3] = 100.0f; cz[3] = -100.0f;
    m[4] = fan_mesh(cx, cy, cz, 4, 0.0f, -1.0f, 0.0f);
    m[5] = upright_quad(-100.0f, 100.0f, 0.0f, 100.0f, -100.0f);
    for (i = 0; i < 6; i++) {
        check_expect(m[i] != 0, "automap: meshes were not allocated");
        if (!m[i]) {
            return;
        }
    }
    body_scene(&sc, in, m, 6);
    for (i = 0; i < 6; i++) {
        m[i]->id = 100u + (df_u32)i;
    }
    /* The door stands at x 0, z 60 when shut; a mover's key is where it starts. */
    in[3].z = 60.0f;
    mem_zero(mv, sizeof(mv));
    mv[0].inst = &in[3];
    mv[0].model = 3;
    mv[0].x0 = 0.0f;
    mv[0].y0 = 0.0f;
    mv[0].z0 = 60.0f;
    mv[0].next = -1;
    sc.movers = mv;
    sc.nmovers = 1;

    automap_clear();
    automap_set_place(0);
    camera_set(&cam, 0.0f, 40.0f, 0.0f, 0.0f, 0.0f);
    drawn[0] = 0;
    drawn[1] = 2;
    automap_frame(&sc, &cam, drawn, 2);
    check_expect(automap_count() == 0, "automap: a frame marked models with no place named");

    automap_set_place(17);
    automap_frame(&sc, &cam, drawn, 2);
    /* 0 drawn, 1 passed (200 off), 3 4 5 within reach; 2 drawn but 4800 off. */
    check_expect(automap_seen(&sc, 0) && automap_seen(&sc, 1) && !automap_seen(&sc, 2) && automap_seen(&sc, 3)
                     && automap_count() == 5,
                 "automap: the floor stood on, the one beside it or the room round them is not seen, or the far one is");

    /* The same models in another order, as a stream's slots fill: seen follows each model's key. */
    for (i = 0; i < 6; i++) {
        again[i] = in[5 - i];
    }
    mv[0].inst = &again[2];
    mv[0].model = 2;
    sc.models = again;
    sc.version++;
    check_expect(automap_seen(&sc, 5) && automap_seen(&sc, 4) && !automap_seen(&sc, 3) && automap_count() == 5,
                 "automap: a scene rebuilt in another order lost which models were seen");
    sc.models = in;
    mv[0].inst = &in[3];
    mv[0].model = 3;
    sc.version++;

    /* The door half open: its model has moved, its key has not. */
    in[3].x = 30.0f;
    in[3].z = 40.0f;
    sc.version++;
    check_expect(automap_seen(&sc, 3), "automap: a door swung open is no longer seen");

    /* Another place sees none of this one's; coming back, it is all there. */
    automap_set_place(18);
    ok = !automap_seen(&sc, 0);
    automap_set_place(17);
    check_expect(ok && automap_seen(&sc, 0), "automap: another place shares this one's seen models, or they were lost");

    /* A save's rows: out, cleared, back. */
    nsaved = automap_count();
    for (i = 0; i < nsaved && i < 8; i++) {
        saved[i] = *automap_at(i);
    }
    automap_clear();
    ok = automap_count() == 0 && !automap_seen(&sc, 0);
    for (i = 0; i < nsaved; i++) {
        automap_put(&saved[nsaved - 1 - i]);
    }
    check_expect(ok && automap_count() == nsaved && automap_seen(&sc, 0) && automap_seen(&sc, 1)
                     && !automap_seen(&sc, 2) && automap_at(0)->mesh <= automap_at(1)->mesh,
                 "automap: the rows did not come back from a save in key order");

    /* From above, centred on the player: two floors, not the ceiling, the wall or the door. */
    mem_zero(&v, sizeof(v));
    v.mode = AUTOMAP_TOP;
    v.x0 = 100.0f;
    v.y0 = 50.0f;
    v.x1 = 400.0f;
    v.y1 = 250.0f;
    v.scale = 0.25f;
    v.bottom = -100.0f;
    v.top = 90.0f;
    check_expect(am_count(&sc, &v) == 2 && g_am_polys == 2 && g_am_outside == 0 && g_am_lo_oow > 0.0f,
                 "automap: from above it did not draw the two seen floors inside the rectangle, and nothing else");
    /* The far floor's room, revealed: off the rectangle at this scale, so still two. */
    automap_reveal(&sc);
    check_expect(automap_count() == 6 && am_count(&sc, &v) == 2,
                 "automap: reveal missed a model, or a floor 5000 off was drawn in a rectangle 1200 wide");
    /* The floor at 300..500 is half past the rectangle's right edge (x 250 + 500 / 4 = 375 .. 400): cut, not dropped. */
    v.scale = 0.5f;
    check_expect(am_count(&sc, &v) == 2 && g_am_outside == 0,
                 "automap: a floor half out of the rectangle was dropped, or not cut to it");
    /* The slice under the floors: nothing. */
    v.top = -10.0f;
    check_expect(am_count(&sc, &v) == 0, "automap: a floor above the slice's top was drawn");
    v.top = 90.0f;
    /* The player at the centre; turned a quarter, a point east is up. */
    ok = automap_to_screen(&v, 0.0f, 0.0f, 0.0f, &sx, &sy) && check_near(sx, 250.0f, 0.01f)
         && check_near(sy, 150.0f, 0.01f);
    v.yaw = DF_TAU / 4.0f;
    ok = ok && automap_to_screen(&v, 100.0f, 0.0f, 0.0f, &sx, &sy) && check_near(sx, 250.0f, 0.01f)
         && check_near(sy, 200.0f, 0.01f);
    check_expect(ok && !automap_to_screen(&v, 0.0f, 0.0f, -1000.0f, &sx, &sy),
                 "automap: the player marker's place on the map is wrong, or a point off it said it was on");

    /* From a camera behind the door and above, looking down at it: what faces it, in the rectangle. */
    v.mode = AUTOMAP_3D;
    v.yaw = 0.0f;
    v.fov = 75.0f;
    v.top = 200.0f;
    camera_set(&v.cam, 0.0f, 300.0f, 400.0f, DF_TAU / 2.0f, -0.6f);
    am_count(&sc, &v);
    /* The floors, the door and the wall face it; the ceiling (down) does not, and the room at 5000 is off to its side. */
    check_expect(g_am_polys == 4 && g_am_outside == 0 && g_am_lo_oow > 0.0f,
                 "automap: from a camera it did not draw the four faces turned to it, inside the rectangle");
    automap_clear();
    automap_set_place(0);
    printf("automap: seen by sight and by passing, kept by key, floors from above, faces from a camera\n");
}

/*
 * Flora thinned with distance (scene.h, SCENE_FLORA_NEAR): a row of 256
 * plants, one of each rank, at three distances ahead of the camera. Near
 * the camera every rank under the density draws; at the sight's edge
 * about SCENE_FLORA_FAR_KEEP of them, and fewer the farther between.
 */
#define FLORA_RANKS_TEST 256
#define FLORA_SIGHT_TEST 3072.0f
static void check_flora_thinning(void)
{
    static const float dist[3] = {600.0f, 2000.0f, 3000.0f};
    static Flat flats[3 * FLORA_RANKS_TEST];
    static int vis[3 * FLORA_RANKS_TEST];
    int seen[3];
    int half;
    Scene scene;
    Camera cam;
    int d;
    int k;
    int v;
    int i;

    mem_zero(flats, sizeof(flats));
    for (d = 0; d < 3; d++) {
        for (k = 0; k < FLORA_RANKS_TEST; k++) {
            Flat *fl = &flats[d * FLORA_RANKS_TEST + k];

            fl->x = (float)(k - FLORA_RANKS_TEST / 2) * 0.5f;
            fl->y = 8.0f;
            fl->z = dist[d];
            fl->w = 16.0f;
            fl->h = 16.0f;
            fl->sight = (df_u16)(FLORA_SIGHT_TEST / 16.0f);
            fl->thin = (df_u8)k;
        }
    }
    mem_zero(&scene, sizeof(scene));
    scene.sprites = flats;
    scene.nsprites = 3 * FLORA_RANKS_TEST;
    camera_set(&cam, 0.0f, 8.0f, 0.0f, 0.0f, 0.0f);
    scene_set_limits(8192.0f, 0);
    scene_set_occlude(0);
    scene_set_flora(1);
    scene_set_flora_sight(0);
    scene_set_flora_density(100);
    v = scene_visible_sprites(&scene, &cam, vis, 3 * FLORA_RANKS_TEST);
    seen[0] = seen[1] = seen[2] = 0;
    for (i = 0; i < v; i++) {
        seen[vis[i] / FLORA_RANKS_TEST]++;
    }
    /* Ranks under 256 times the share kept: 0.76 of them at 2000, 0.36 at 3000 (the ground's area from 1024 to 3072). */
    check_expect(seen[0] == FLORA_RANKS_TEST && seen[1] > 185 && seen[1] < 205 && seen[2] > 85 && seen[2] < 100,
                 "flora is not whole near the camera and thinned toward its sight's edge");
    scene_set_flora_density(50);
    v = scene_visible_sprites(&scene, &cam, vis, 3 * FLORA_RANKS_TEST);
    half = 0;
    for (i = 0; i < v; i++) {
        half += vis[i] < FLORA_RANKS_TEST;
    }
    check_expect(half == FLORA_RANKS_TEST / 2, "half the density near the camera did not draw half the ranks");
    scene_set_flora_density(SCENE_FLORA_DENSITY);
    scene_set_limits(DF_FAR, 1);
    scene_set_occlude(1);
    printf("flora: by rank %d near, %d at 2000, %d at 3000 of %d\n", seen[0], seen[1], seen[2], FLORA_RANKS_TEST);
}

/*
 * A flat stands where it is at any pitch (docs/sprites.md, Upright): the
 * card draw_flat sends (flat_view_axes, flat_view_corners) has its corners
 * at the world points of an upright picture facing the camera's yaw, the
 * bottom two on the floor under its edges. So its feet go on the glass
 * where the floor there does, and its depth is where it stands: none of
 * it is pushed into the wall it stands against, at any roll of the view
 * too (camera_roll: the card stays upright in the world, its picture turns
 * on the glass). The lean (flatlean) lifts the feet off the floor, which
 * this sees.
 */
static void check_flat_anchor(void)
{
    static const float pitches[4] = {0.0f, -0.5235988f, -1.2217305f, 0.6981317f};
    /* No roll, Daggerfall's sway's most, a lean of 35 degrees, a fall on the side, and upside down. */
    static const float rolls[5] = {0.0f, 0.0214675f, -0.6108652f, 1.5707963f, 3.1415927f};
    /* A 60 x 100 flat, its feet on the floor at y 0, so its centre 50 up; the camera in front, a little aside and turned. */
    const float hx = 30.0f;
    const float hy = 50.0f;
    const float yaw = 0.2f;
    Camera cam;
    Basis basis;
    FlatAxes axes;
    float at[4][3];
    float cx, cy, cz;
    float worst;
    int p;
    int k;
    int i;

    worst = 0.0f;
    for (p = 0; p < 4 * 5; p++) {
        float want[4][3];

        camera_set(&cam, 40.0f, 64.0f, -300.0f, yaw, pitches[p % 4]);
        camera_basis(&cam, &basis);
        camera_roll(&basis, rolls[p / 4]);
        flat_view_axes(&cam, &basis, &axes);
        camera_view(&cam, &basis, 0.0f, hy, 0.0f, &cx, &cy, &cz);
        flat_view_corners(&axes, cx, cy, cz, hx, hy, at);
        /* The upright picture in the world: 0 top-left, 1 top-right, 2 bottom-right, 3 bottom-left; the bottom at y 0. */
        for (k = 0; k < 4; k++) {
            float side;
            float wx, wy, wz;

            side = k == 1 || k == 2 ? hx : -hx;
            wx = side * basis.rx;
            wy = k < 2 ? hy * 2.0f : 0.0f;
            wz = side * basis.rz;
            camera_view(&cam, &basis, wx, wy, wz, &want[k][0], &want[k][1], &want[k][2]);
            for (i = 0; i < 3; i++) {
                if (df_absf(at[k][i] - want[k][i]) > worst) {
                    worst = df_absf(at[k][i] - want[k][i]);
                }
            }
        }
    }
    check_expect(worst < 0.01f, "flat: an upright card's corners are not the picture standing on its floor");
    /* The lean, on, at 70 degrees down: the feet leave the floor (why it is off by default). */
    scene_set_flat_lean(1);
    camera_set(&cam, 40.0f, 64.0f, -300.0f, yaw, pitches[2]);
    camera_basis(&cam, &basis);
    flat_view_axes(&cam, &basis, &axes);
    camera_view(&cam, &basis, 0.0f, hy, 0.0f, &cx, &cy, &cz);
    flat_view_corners(&axes, cx, cy, cz, hx, hy, at);
    {
        float fx, fy, fz;

        camera_view(&cam, &basis, -hx * basis.rx, 0.0f, -hx * basis.rz, &fx, &fy, &fz);
        check_expect(df_absf(at[3][1] - fy) + df_absf(at[3][2] - fz) > 10.0f,
                     "flat: the lean did not lift the feet, so this test cannot see it");
    }
    scene_set_flat_lean(0);
    printf("flat: upright on its floor at 0, -30, -70 and 40 degrees, rolled 0, 1.23, -35, 90 and 180, within %.4f units\n",
           (double)worst);
}

static void check_flat_facing(void)
{
    float ux;
    float uy;
    float uz;

    /* Upright by default: world up at any pitch. */
    flat_facing(-1.4f, 0.0f, 1.0f, &ux, &uy, &uz);
    check_expect(ux == 0.0f && uy == 1.0f && uz == 0.0f, "flat: an upright card leaned with the view");
    /* The lean, flatlean 1, as it was. */
    scene_set_flat_lean(1);
    flat_facing(0.0f, 0.0f, 1.0f, &ux, &uy, &uz);
    check_expect(uy > 0.99f && ux * ux + uz * uz < 0.0001f, "flat: a level view leans the picture");
    /* Past the cap: sin(50 deg) is about 0.766, so looking down the top moves away from the camera, as far as the cap. */
    flat_facing(-1.4f, 0.0f, 1.0f, &ux, &uy, &uz);
    check_expect(uy > 0.60f && uy < 0.70f && uz > 0.70f && uz < 0.82f && ux * ux < 0.0001f,
                 "flat: looking straight down leans the top away, to the cap");
    /* Inside the cap the lean follows the pitch, so a side view is not pulled over. */
    flat_facing(-0.2f, 0.0f, 1.0f, &ux, &uy, &uz);
    check_expect(uy > 0.97f && uz > 0.15f && uz < 0.25f, "flat: a small look down leans the top away by the pitch");
    /* The picture's top keeps the depth of its centre: its up axis is square to the view's forward (within the cap), whichever way the camera looks. */
    {
        float pitch;
        float fx;
        float fz;

        for (pitch = -0.8f; pitch <= 0.8f; pitch += 0.4f) {
            flat_facing(pitch, 0.6f, 0.8f, &ux, &uy, &uz);
            fx = df_cos(pitch) * 0.6f;
            fz = df_cos(pitch) * 0.8f;
            check_expect(df_absf(ux * fx + uz * fz + uy * df_sin(pitch)) < 0.001f, "flat: the picture's up axis is not square to the view");
        }
    }
    scene_set_flat_lean(0);
}

void check_engine(void)
{
    check_rotation();
    check_camera();
    check_modelview();
    check_corner_cache();
    check_view_size();
    check_pace();
    check_flat_facing();
    check_flat_anchor();
    check_flora_thinning();
    check_scene();
    check_cull();
    check_extras();
    check_sky_bodies();
    check_occlusion();
    check_occlusion_rest();
    check_light_walk();
    check_stream_walks();
    check_loader();
    check_vfs();
    check_beside();
    check_beside_saves();
    check_fs_writes();
    check_pic_box();
    check_pictures();
    check_pack();
    check_rpg();
    check_key_names();
    check_input_edges();
    check_keep();
    check_automap();
    check_dungeon_stream();
    check_body_fixes();
    check_body_surface();
    check_body_crouch();
    check_registry();
    check_near_gather();
    check_entity_use();
    check_kept_entities();
    check_spawn();
    check_body_lifts();
    check_body_doors();
    check_body_slopes();
    check_console();
    check_mip();
    check_detail();
    check_mip_spans();
    check_mip_rgba_mmx();
    check_mip_pack_mmx();
    check_mip_build_mmx();
    check_mip_box_mmx();
    check_lights();
    check_light_shadow();
    check_daylight();
    check_daylight_tint();
    check_weather();
    check_collision();
    check_interact();
    check_teleport();
    check_use_inside();
    check_water();
    check_sound_walls();
    check_sound_roof();
    check_water_shadow_pictures();
    check_shadow_plane();
    check_mem_keep();
    check_mem_release();
    check_fs_close();
    check_prof();
    check_prof_spare();
    check_texres();
    check_texres_batch();
    check_texres_floor();
    check_entities();
    check_sound();
    check_sound_stream();
    check_recfile();
}
