/*
 * The models: a face clipped to the view and sent to the card, a model's
 * corners turned once (viewvert.h), a model's pass, the lit windows, and
 * RENDERFALL's one model. Every per-face helper is here and static, so
 * the faces keep them inlined as they were in one file; the other parts
 * send their polygons through dr_emit_poly.
 */

#include "engine/gfx/draw_internal.h"

/*
 * View signs live in camera_view. This file only clips and submits.
 * Texel v grows down the source image. Row 0 is uploaded first, and
 * Glide t = 0 is that first row, so v is not flipped.
 * TEX_V_SIGN is the one place to mirror it if a wall is upside down.
 *
 * Glide 2 tiles a texture across s,t in [0, 256], for any pixel size.
 * A coordinate in [0, 1] covers a single texel, so the face is one colour.
 * A non-square picture is uploaded as a square of repeated copies.
 * image_inv shrinks s,t so one copy still fills the face.
 */

#define TEX_V_SIGN 1.0f
#define GLIDE_TEXEL 256.0f

/* Two corners' distances this close cut no edge: the edge runs along the plane. */
#define CLIP_FLAT_DENOM 1.0e-8f

static int clip_plane(const Vtx *in, int n, Vtx *out, int plane)
{
    int i;
    int nout;
    float dist[CLIP_MAX];

    nout = 0;
    for (i = 0; i < n; i++) {
        dist[i] = plane_side(plane, &in[i]);
    }
    for (i = 0; i < n; i++) {
        int j;
        int ain;
        int bin;
        float denom;
        float t;
        Vtx hit;

        j = i + 1 < n ? i + 1 : 0;
        /* Not below 0 by the sign of the distance plus 0 (a -0 becomes +0): >= 0's answer, no fcom and fnstsw. */
        ain = !df_negative(dist[i] + 0.0f);
        bin = !df_negative(dist[j] + 0.0f);
        if (ain && bin) {
            if (nout < CLIP_MAX) {
                out[nout++] = in[j];
            }
            continue;
        }
        denom = dist[i] - dist[j];
        /* |denom|, never negative, below the bar by their bits. */
        if (df_bits(df_absf(denom)) < df_bits(CLIP_FLAT_DENOM)) {
            continue;
        }
        /*
         * Always walk from the inside vertex to the outside one. Two
         * triangles that share this edge see it in opposite orders, and
         * a lerp from either end rounds differently. The two cut points
         * then snap to different 1/16 pixels on the card and leave a
         * crack along a wall that crosses the near plane or the glass.
         * From the inside end, both triangles do the same arithmetic on
         * the same numbers and meet exactly.
         */
        if (ain) {
            t = dist[i] / denom;
            lerp_vtx(&hit, &in[i], &in[j], t);
        } else {
            t = dist[j] / -denom;
            lerp_vtx(&hit, &in[j], &in[i], t);
        }
        if (ain && !bin) {
            if (nout < CLIP_MAX) {
                out[nout++] = hit;
            }
        } else if (!ain && bin) {
            if (nout < CLIP_MAX) {
                out[nout++] = hit;
            }
            if (nout < CLIP_MAX) {
                out[nout++] = in[j];
            }
        }
    }
    return nout;
}

/*
 * n corners of a convex polygon, n at most FACE_MAX, cut to the view.
 * crossed is corners_out's "any": only the planes some corner is beyond
 * are looked at. A cut makes corners on the polygon's own edges, inside
 * every plane the old corners were inside, so the others stay skipped.
 *
 * The first cut reads in itself and each cut writes the other of the
 * caller's two buffers; *res is left on the last one written, or on in
 * when no plane cut it. The corners were copied into a buffer first and
 * out of one last, 20 bytes a corner each way (a memcpy a polygon).
 */
static int clip_view(const Vtx *in, int n, Vtx buf[2][CLIP_MAX], df_u32 crossed, const Vtx **res)
{
    const Vtx *cur;
    int ncur;
    int dst;
    int plane;

    cur = in;
    ncur = n;
    dst = 0;
    for (plane = 0; plane < 6; plane++) {
        int ndst;
        int inside;
        int k;

        if (!(crossed & (1u << plane))) {
            continue;
        }
        /* An earlier cut may have taken off all that was beyond this one. Below 0 by the sign, as clip_plane's. */
        inside = 1;
        for (k = 0; k < ncur; k++) {
            if (df_negative(plane_side(plane, &cur[k]) + 0.0f)) {
                inside = 0;
                break;
            }
        }
        if (inside) {
            continue;
        }
        ndst = clip_plane(cur, ncur, buf[dst], plane);
        if (ndst < 3) {
            return 0;
        }
        cur = buf[dst];
        dst ^= 1;
        ncur = ndst;
    }
    *res = cur;
    return ncur;
}

/* A corner projected past this many pixels from the screen's origin, either way, is not sent: Glide's range, far past the glass. */
#define DRAW_SCREEN_LIMIT 2048.0f

/*
 * su and sv are the picture's texel scales with GLIDE_TEXEL (and
 * TEX_V_SIGN) in them, made once a polygon (texel_scales): a power of two
 * and a sign scale a product without changing its rounding, so u * su is
 * u * inv_w * GLIDE_TEXEL to the bit, one multiply a corner fewer each.
 */
static int project_vert(DrawVert *dv, const Vtx *v, float su, float sv,
                        float cr, float cg, float cb)
{
    float sx, sy, oow, ooz;

    /*
     * camera_project's arithmetic, in place: a call of seven arguments a
     * vertex was some twenty cycles of pushes on the 233. dr_focal is
     * camera_focal(), set each frame by clip_slopes before anything is drawn.
     */
    /*
     * By the floats' bits (df_bits), not compares: DF_NEAR is above 0, so
     * a depth below it, of either sign, has the lesser bits; |sx| and |sy|
     * are their bits less the sign, against the bound's. Each compare was
     * an fcom and an fnstsw, five a corner.
     */
    if (df_bits(v->z) < df_bits(DF_NEAR)) {
        return 0;
    }
    oow = 1.0f / v->z;
    ooz = (65535.0f * DF_NEAR) * oow;
    sx = dr_proj_cx + v->x * dr_focal * oow;
    sy = dr_proj_cy + v->y * dr_focal * oow;
    if ((df_u32)(df_bits(sx) & DF_ABS_BITS) > (df_u32)df_bits(DRAW_SCREEN_LIMIT)
        || (df_u32)(df_bits(sy) & DF_ABS_BITS) > (df_u32)df_bits(DRAW_SCREEN_LIMIT)) {
        return 0;
    }
    dv->x = sx;
    dv->y = sy;
    dv->oow = oow;
    dv->ooz = ooz;
    dv->sow = v->u * su * oow;
    dv->tow = v->v * sv * oow;
    dv->r = cr;
    dv->g = cg;
    dv->b = cb;
    return 1;
}

/* project_vert's su and sv from a picture's inv_w and inv_h: exact, GLIDE_TEXEL a power of two, TEX_V_SIGN 1 or -1. */
static void texel_scales(float inv_w, float inv_h, float *su, float *sv)
{
    *su = inv_w * GLIDE_TEXEL;
    *sv = TEX_V_SIGN * inv_h * GLIDE_TEXEL;
}

/* span/pot is the fraction of the square that holds one copy. */
static void image_inv(const Image *img, float *inv_w, float *inv_h)
{
    *inv_w = (float)img->span_w / ((float)img->pot_w * (float)img->width);
    *inv_h = (float)img->span_h / ((float)img->pot_h * (float)img->height);
}

/*
 * Which of the view's six planes the polygon's corners are beyond, a bit
 * a plane in plane_side's order (near, far, left, right, bottom, top):
 * *any is the planes some corner is beyond, *all the planes every corner
 * is beyond.
 *
 *   any == 0   the polygon is wholly on the glass: projected as it is.
 *   all != 0   it is wholly off it, past one plane: nothing to draw. Most
 *              faces of a model that only pokes into the view end here,
 *              and used to be copied and cut down to nothing.
 *   otherwise  it crosses the planes in any, and is cut to those alone.
 *
 * Each test is the sign of a float taken as an integer (df_negative), so
 * a corner is six stores and no branch: the x87 has no compare that sets
 * the flags (fcomi is a P6's), and each one was fcom, fnstsw, sahf and a
 * jump the Pentium guessed wrong half the time.
 */
static void corners_out(const Vtx *v, int n, df_u32 *any, df_u32 *all)
{
    df_u32 some;
    df_u32 every;
    int i;

    some = 0;
    every = VIEW_PLANES;
    for (i = 0; i < n; i++) {
        df_u32 out;

        out = view_out(&dr_view_clip, v[i].x, v[i].y, v[i].z);
        some |= out;
        every &= out;
    }
    *any = some;
    *all = every;
}

static void submit(const Vtx *poly, int n, float inv_w, float inv_h,
                   float cr, float cg, float cb);

static void emit_poly(const Vtx *view, int n, float inv_w, float inv_h,
                      float cr, float cg, float cb)
{
    Vtx buf[2][CLIP_MAX];
    const Vtx *clipped;
    df_u32 any;
    df_u32 all;
    int nout;

    corners_out(view, n, &any, &all);
    if (!any) {
        submit(view, n, inv_w, inv_h, cr, cg, cb);
        return;
    }
    if (all) {
        return;
    }
    nout = clip_view(view, n, buf, any, &clipped);
    if (nout < 3) {
        return;
    }
    submit(clipped, nout, inv_w, inv_h, cr, cg, cb);
}

/*
 * emit_poly for the other parts: flats, light decals, the sky, water.
 * This file's faces call the static one, so GCC still folds its constant
 * colour and passes its arguments in registers, as before the split; a
 * call through here pushes them, once a polygon.
 */
void dr_emit_poly(const Vtx *view, int n, float inv_w, float inv_h,
                  float cr, float cg, float cb)
{
    emit_poly(view, n, inv_w, inv_h, cr, cg, cb);
}

static void emit_tri(const Vtx *view, float inv_w, float inv_h,
                     float cr, float cg, float cb)
{
    emit_poly(view, 3, inv_w, inv_h, cr, cg, cb);
}

static void submit(const Vtx *poly, int n, float inv_w, float inv_h,
                   float cr, float cg, float cb)
{
    DrawVert dv[CLIP_MAX];
    float su, sv;
    int i;
    int ok;

    if (n < 3 || n > CLIP_MAX) {
        return;
    }
    texel_scales(inv_w, inv_h, &su, &sv);
    ok = 1;
    for (i = 0; i < n; i++) {
        if (!project_vert(&dv[i], &poly[i], su, sv, cr, cg, cb)) {
            ok = 0;
            break;
        }
    }
    if (!ok) {
        return;
    }
    glide_polygon(dv, n);
}

static const Image *level_image(const Level *level, int slot);

/* Image.wall_ms against dr_anim_time's seconds. */
#define WALL_MS_PER_SECOND 1000.0f

/*
 * The slot a face naming slot shows now, and its picture in *img: the
 * same for a still wall. A wall of several frames (Image.wall_frames,
 * docs/sprites.md, Walls that move) is on frame (seconds * 1000 /
 * wall_ms) % frames of real time, the whole quotient wrapped (FALL.EXE
 * wraps only its low word, Q-TEX-07). A frame whose picture is not there
 * (a streamed one not read yet) shows frame 0. A test of one field a face
 * for every other wall.
 */
static int wall_frame(const Level *level, int slot, const Image **img)
{
    const Image *now;
    int k;
    int at;

    if (!*img || (*img)->wall_frames <= 1 || (*img)->wall_ms <= 0) {
        return slot;
    }
    k = df_ifloor(dr_anim_time * (WALL_MS_PER_SECOND / (float)(*img)->wall_ms)) % (*img)->wall_frames;
    if (k <= 0) {
        return slot;
    }
    at = (*img)->wall_first + k - 1;
    now = level_image(level, at);
    if (!now) {
        return slot;
    }
    *img = now;
    return at;
}

/* The card's residency notes (texcache_note) for a face's picture, and for each of its frames when it has several, so they all sharpen together. */
static void note_slot(const Level *level, int slot, float d)
{
    const Image *img;
    int k;

    texcache_note(slot, d);
    img = level_image(level, slot);
    for (k = 1; img && k < img->wall_frames; k++) {
        texcache_note(img->wall_first + k - 1, d);
    }
}

/*
 * image_inv is two divides. A face repeats the same picture, so the
 * pair is stored by slot and reused. The pointer compare alone does not
 * notice a new place: LEVELFALL's next place is a new temp heap that
 * can hand out the same addresses, so a picture could take the last
 * place's scale. draw_prepare empties the table for each level.
 */
#define INV_SLOTS 4096
static const Image *g_inv_img[INV_SLOTS];
static float g_inv_w[INV_SLOTS];
static float g_inv_h[INV_SLOTS];

/*
 * The eye's light (gfx_eye_light): the colour a sprite at the camera was
 * drawn with, worked out once a world frame and eased over
 * LIGHT_EYE_EASE, for a game's first-person pictures. A new place starts
 * it where it is (no ease from the last place's light); a screen frame
 * answers white and keeps it for the world's return.
 */
float dr_eye[3] = {255.0f, 255.0f, 255.0f};
df_u32 dr_eye_rgb = 0xffffffu;
int dr_eye_snap = 1;
int dr_eye_world;

df_u32 draw_eye_light(void)
{
    return dr_eye_world ? dr_eye_rgb : 0xffffffu;
}

void draw_prepare(void)
{
    int i;

    for (i = 0; i < INV_SLOTS; i++) {
        g_inv_img[i] = 0;
    }
    dr_eye_snap = 1;
    /* The card is reset before this: a picture of the last place's must not be bound for this one's. */
    dr_water_forget();
    dr_shadow_forget();
}

static void image_scale(const Image *img, int slot, float *inv_w, float *inv_h)
{
    if ((unsigned)slot < INV_SLOTS && g_inv_img[slot] == img) {
        *inv_w = g_inv_w[slot];
        *inv_h = g_inv_h[slot];
        return;
    }
    image_inv(img, inv_w, inv_h);
    if ((unsigned)slot < INV_SLOTS) {
        g_inv_img[slot] = img;
        g_inv_w[slot] = *inv_w;
        g_inv_h[slot] = *inv_h;
    }
}

/* image_scale for drawflat.c; the faces here call the static one, its arguments in registers. */
void dr_image_scale(const Image *img, int slot, float *inv_w, float *inv_h)
{
    image_scale(img, slot, inv_w, inv_h);
}

/*
 * The corner cache (viewvert.h): what the frame has worked out for each
 * distinct corner of the model being drawn, good while it carries
 * g_vert_stamp. model_view starts a model: its ModelView, and a new stamp.
 */
static ViewVert g_vert[MESH_VERTS_MAX] __attribute__((aligned(32)));
static df_u16 g_vert_stamp;
/* 1 (default): an indexed mesh's corners go through the cache. 0: every face works out its own, as before. */
static int g_vert_cache = 1;
/* This frame: face corners asked of the cache, and how many of them had to be worked out. */
int dr_corners_asked;
int dr_corners_made;

void draw_set_vert_cache(int on)
{
    g_vert_cache = on ? 1 : 0;
}

int draw_vert_cache(void)
{
    return g_vert_cache;
}

void draw_corner_stats(int *asked, int *made)
{
    if (asked) {
        *asked = dr_corners_asked;
    }
    if (made) {
        *made = dr_corners_made;
    }
}

/*
 * The picture emit_cached last bound, for the next polygon on the same
 * slot: a land chunk's triangles and a wall's faces come in runs of one
 * picture, and each looked it up again (level_image, wall_frame, the
 * bind, image_scale). key is the slot asked for, slot the frame it drew
 * (wall_frame), -1 for none. Forgotten at each model and at any other
 * bind in this file, so it only stands for the texture still bound;
 * within a model nothing else binds, and none of the four changes its
 * answer during a frame.
 */
static struct {
    int key;
    int slot;
    const Image *img;
    float inv_w;
    float inv_h;
} g_pick = { -1, 0, 0, 0.0f, 0.0f };

static void model_view(ModelView *mv, const Instance *in, const Camera *cam, const Basis *basis)
{
    g_pick.key = -1;
    modelview_build(mv, in, cam, basis);
    view_begin(g_vert, &g_vert_stamp);
}

/* 1 when the instance's mesh has its corners numbered and the cache is on. */
static int cached_mesh(const Instance *in)
{
    return g_vert_cache && in->mesh->vid != 0;
}

/* Corner k of triangle t of the instance's mesh, from the cache. */
static __inline__ ViewVert *cached_corner(const Instance *in, const ModelView *mv, int t, int k)
{
    ViewVert *v;

    v = &g_vert[in->mesh->vid[t * 3 + k]];
    dr_corners_asked++;
    dr_corners_made += v->seen != g_vert_stamp;
    return view_corner(g_vert, g_vert_stamp, mv, &dr_view_clip, in->mesh, t, k);
}

/*
 * A polygon of cached corners, n of them in order, with its texels (u, v
 * a corner) and its picture's slot: emit_poly for corners already in
 * view space with their planes known.
 *
 *   Every corner beyond one plane: nothing is drawn, and nothing was
 *   looked up for its picture.
 *   No corner beyond any: each is put on the glass, once a model, and
 *   the polygon goes to the card.
 *   Otherwise the corners are copied out and cut as any polygon is.
 *
 * The sums are project_vert's and emit_poly's own, on the same numbers:
 * what reaches the card is what the uncached path sends, bit for bit.
 */
static void emit_cached(const Level *level, int slot, ViewVert *const *pv,
                        const float *tu, const float *tv, int n)
{
    const Image *img;
    df_u32 any;
    df_u32 all;
    float inv_w;
    float inv_h;
    int flat;
    int i;

    any = 0;
    all = VIEW_PLANES;
    for (i = 0; i < n; i++) {
        any |= pv[i]->out;
        all &= pv[i]->out;
    }
    if (all) {
        return;
    }
    if (slot == g_pick.key) {
        /* Still bound: the same picture as the last polygon (g_pick). */
        slot = g_pick.slot;
        img = g_pick.img;
        inv_w = g_pick.inv_w;
        inv_h = g_pick.inv_h;
        flat = 0;
    } else {
        int key;

        key = slot;
        img = level_image(level, slot);
        slot = wall_frame(level, slot, &img);
        /* A null image is a texture the loader could not read: flat magenta, so the face is not silently dropped. */
        flat = !img || img->width < 1 || img->height < 1;
        if (flat) {
            inv_w = 1.0f;
            inv_h = 1.0f;
            glide_flat(1);
            g_pick.key = -1;
        } else {
            texcache_bind(slot);
            image_scale(img, slot, &inv_w, &inv_h);
            g_pick.key = key;
            g_pick.slot = slot;
            g_pick.img = img;
            g_pick.inv_w = inv_w;
            g_pick.inv_h = inv_h;
        }
    }
    if (!any) {
        DrawVert dv[FACE_MAX];
        float su, sv;

        texel_scales(inv_w, inv_h, &su, &sv);
        for (i = 0; i < n; i++) {
            ViewVert *v;

            v = pv[i];
            view_project(v, g_vert_stamp, &dr_view_clip);
            dv[i].x = v->sx;
            dv[i].y = v->sy;
            dv[i].oow = v->oow;
            dv[i].ooz = (65535.0f * DF_NEAR) * v->oow;
            dv[i].sow = tu[i] * su * v->oow;
            dv[i].tow = tv[i] * sv * v->oow;
            dv[i].r = 255.0f;
            dv[i].g = flat ? 0.0f : 255.0f;
            dv[i].b = 255.0f;
        }
        glide_polygon(dv, n);
    } else {
        Vtx poly[FACE_MAX];
        Vtx buf[2][CLIP_MAX];
        const Vtx *clipped;
        int nout;

        for (i = 0; i < n; i++) {
            poly[i].x = pv[i]->x;
            poly[i].y = pv[i]->y;
            poly[i].z = pv[i]->z;
            poly[i].u = tu[i];
            poly[i].v = tv[i];
        }
        nout = clip_view(poly, n, buf, any, &clipped);
        if (nout >= 3) {
            submit(clipped, nout, inv_w, inv_h, 255.0f, flat ? 0.0f : 255.0f, 255.0f);
        }
    }
    if (flat) {
        glide_flat(0);
    }
}

/*
 * Triangles first..first + count of the instance, one by one. mv is the
 * instance's way to the view (modelview_build), made once by the caller.
 */
static void draw_tris(const Level *level, const Instance *in, const ModelView *mv,
                      int first, int count)
{
    int t;
    int end;

    end = first + count;
    if (first < 0) {
        first = 0;
    }
    if (!in->mesh || end > in->mesh->ntris) {
        end = in->mesh ? in->mesh->ntris : 0;
    }
    for (t = first; t < end; t++) {
        const Tri *tri;
        const Image *img;
        Vtx view[3];
        int k;
        int slot;
        float inv_w;
        float inv_h;

        tri = &in->mesh->tris[t];
        if (tri->slot == SLOT_NONE) {
            continue;
        }
        if (cached_mesh(in)) {
            ViewVert *pv[3];

            for (k = 0; k < 3; k++) {
                pv[k] = cached_corner(in, mv, t, k);
            }
            emit_cached(level, (int)tri->slot, pv, tri->u, tri->v, 3);
            continue;
        }
        slot = (int)tri->slot;
        img = level_image(level, slot);
        slot = wall_frame(level, slot, &img);
        for (k = 0; k < 3; k++) {
            modelview_point(mv, tri->x[k], tri->y[k], tri->z[k],
                            &view[k].x, &view[k].y, &view[k].z);
            view[k].u = tri->u[k];
            view[k].v = tri->v[k];
        }
        /*
         * A null image is a texture the loader could not read.
         * Draw it flat magenta so the face is not silently dropped.
         */
        if (!img || img->width < 1 || img->height < 1) {
            glide_flat(1);
            emit_tri(view, 1.0f, 1.0f, 255.0f, 0.0f, 255.0f);
            glide_flat(0);
            continue;
        }
        texcache_bind(slot);
        g_pick.key = -1;
        image_scale(img, slot, &inv_w, &inv_h);
        emit_tri(view, inv_w, inv_h, 255.0f, 255.0f, 255.0f);
    }
}

/*
 * 1 when a face's triangles are one polygon fanned from its first
 * corner, as the ARCH3D loader emits them: every triangle starts on
 * corner 0 and on the corner the last one ended on, with the same
 * position, the same texel, and the same picture. Checked once per
 * face and kept in face->fan.
 */
static int face_fan(const Mesh *mesh, Face *face)
{
    if (face->fan == 0) {
        const Tri *t0;
        int t;
        int ok;

        t0 = &mesh->tris[face->first];
        ok = face->ntris >= 2 && face->ntris + 2 <= FACE_MAX;
        for (t = face->first + 1; ok && t < face->first + face->ntris; t++) {
            const Tri *a;
            const Tri *b;

            a = &mesh->tris[t - 1];
            b = &mesh->tris[t];
            ok = b->slot == t0->slot
                && b->x[0] == t0->x[0] && b->y[0] == t0->y[0] && b->z[0] == t0->z[0]
                && b->u[0] == t0->u[0] && b->v[0] == t0->v[0]
                && b->x[1] == a->x[2] && b->y[1] == a->y[2] && b->z[1] == a->z[2]
                && b->u[1] == a->u[2] && b->v[1] == a->v[2];
        }
        face->fan = ok ? 1 : 2;
    }
    return face->fan == 1;
}

/*
 * One ARCH3D plane as one polygon: each corner transformed and
 * projected once (a quad is 4, not 6), clipped once, and sent to the
 * card as one planar polygon. A face that is not an exact fan goes
 * triangle by triangle as before.
 */
static void draw_face(const Level *level, const Instance *in, const ModelView *mv, Face *face)
{
    const Tri *tris;
    const Tri *t0;
    const Image *img;
    Vtx poly[FACE_MAX];
    float inv_w;
    float inv_h;
    int n;
    int t;
    int slot;

    if (face->first + face->ntris > in->mesh->ntris || !face_fan(in->mesh, face)) {
        draw_tris(level, in, mv, face->first, face->ntris);
        return;
    }
    tris = in->mesh->tris;
    t0 = &tris[face->first];
    if (t0->slot == SLOT_NONE) {
        return;
    }
    if (cached_mesh(in)) {
        ViewVert *pv[FACE_MAX];
        float tu[FACE_MAX];
        float tv[FACE_MAX];

        /* The fan's corners: the first triangle's first two, then each triangle's last. */
        pv[0] = cached_corner(in, mv, face->first, 0);
        tu[0] = t0->u[0];
        tv[0] = t0->v[0];
        pv[1] = cached_corner(in, mv, face->first, 1);
        tu[1] = t0->u[1];
        tv[1] = t0->v[1];
        n = 2;
        for (t = face->first; t < face->first + face->ntris; t++) {
            pv[n] = cached_corner(in, mv, t, 2);
            tu[n] = tris[t].u[2];
            tv[n] = tris[t].v[2];
            n++;
        }
        emit_cached(level, (int)t0->slot, pv, tu, tv, n);
        return;
    }
    modelview_point(mv, t0->x[0], t0->y[0], t0->z[0], &poly[0].x, &poly[0].y, &poly[0].z);
    poly[0].u = t0->u[0];
    poly[0].v = t0->v[0];
    modelview_point(mv, t0->x[1], t0->y[1], t0->z[1], &poly[1].x, &poly[1].y, &poly[1].z);
    poly[1].u = t0->u[1];
    poly[1].v = t0->v[1];
    n = 2;
    for (t = face->first; t < face->first + face->ntris; t++) {
        modelview_point(mv, tris[t].x[2], tris[t].y[2], tris[t].z[2],
                        &poly[n].x, &poly[n].y, &poly[n].z);
        poly[n].u = tris[t].u[2];
        poly[n].v = tris[t].v[2];
        n++;
    }
    slot = (int)t0->slot;
    img = level_image(level, slot);
    slot = wall_frame(level, slot, &img);
    if (!img || img->width < 1 || img->height < 1) {
        glide_flat(1);
        emit_poly(poly, n, 1.0f, 1.0f, 255.0f, 0.0f, 255.0f);
        glide_flat(0);
        return;
    }
    texcache_bind(slot);
    g_pick.key = -1;
    image_scale(img, slot, &inv_w, &inv_h);
    emit_poly(poly, n, inv_w, inv_h, 255.0f, 255.0f, 255.0f);
}

/* 1 (default): the render passes run at the x87's single precision (df_fpu_single). */
int dr_fpu_single = 1;

void draw_set_fpu_single(int on)
{
    dr_fpu_single = on ? 1 : 0;
}

int draw_fpu_single(void)
{
    return dr_fpu_single;
}

/* Upright quad. It faces yaw and does not tilt with pitch. */
static const Image *level_image(const Level *level, int slot)
{
    if (!level || slot < 0 || slot >= level->nimages) {
        return 0;
    }
    return level->images[slot];
}

/* level_image for drawflat.c; the faces here call the static one, its arguments in registers. */
const Image *dr_level_image(const Level *level, int slot)
{
    return level_image(level, slot);
}

/*
 * A model in a rectangle of a game's screen (gfx_model_view; docs/
 * pictures.md, A model in a screen). The depth its rectangle is cleared
 * to: as far as the card's W goes, gfx_automap's ground's.
 */
#define MODEL_VIEW_DEPTH 60000.0f

void draw_model_picture(const Image *img, int pic, ModelPicture *out)
{
    out->pic = pic;
    out->inv_w = 0.0f;
    out->inv_h = 0.0f;
    if (img && img->width > 0 && img->height > 0 && img->pot_w > 0 && img->pot_h > 0) {
        image_inv(img, &out->inv_w, &out->inv_h);
    }
}

void draw_model_view(const Mesh *mesh, const ModelPicture *pics, int npics, int x, int top, int w, int h,
                     float yaw, float distance, float height)
{
    DrawVert q[4];
    float was_cx, was_cy, was_clip_x, was_clip_y, was_limit, was_focal;
    ViewClip was_view_clip;
    float c, s, ex, ey, ez;
    int fog;
    int bound;
    int f;
    int k;

    if (!mesh || !mesh->tris || !pics || w < 1 || h < 1 || distance <= DF_NEAR) {
        return;
    }
    fog = glide_fog_on();
    glide_fog(0);
    /* The rectangle's depth, its colour kept: alpha 0 over it, the depth written always, as far as W goes. */
    glide_opacity(0, 0);
    glide_flat_reset(1);
    for (k = 0; k < 4; k++) {
        q[k].x = (float)((k == 1 || k == 2) ? x + w : x);
        q[k].y = (float)(k >= 2 ? top - h : top);
        q[k].oow = 1.0f / MODEL_VIEW_DEPTH;
        q[k].ooz = 65535.0f * DF_NEAR / MODEL_VIEW_DEPTH;
        q[k].sow = 0.0f;
        q[k].tow = 0.0f;
        q[k].r = 0.0f;
        q[k].g = 0.0f;
        q[k].b = 0.0f;
    }
    glide_polygon(q, 4);
    glide_flat_reset(0);
    glide_opacity(-1, 0);
    /* Full bright: FALL.EXE's 16128 of 65535 is 63 of its 64 shade rows, the top. */
    glide_tint(0xffffffu);
    /* The world's projection, its axis through the rectangle's middle, cut exactly at its edges. */
    was_cx = dr_proj_cx;
    was_cy = dr_proj_cy;
    was_clip_x = dr_clip_x;
    was_clip_y = dr_clip_y;
    was_limit = dr_limit;
    was_focal = dr_focal;
    dr_focal = camera_focal();
    if (dr_focal < 1.0f) {
        dr_focal = 1.0f;
    }
    dr_proj_cx = (float)x + (float)w * 0.5f;
    dr_proj_cy = (float)top - (float)h * 0.5f;
    dr_clip_x = (float)w * 0.5f / dr_focal;
    dr_clip_y = (float)h * 0.5f / dr_focal;
    dr_limit = MODEL_VIEW_DEPTH;
    /*
     * The corner test's copy too (corners_out reads dr_view_clip, not the
     * four above). Left at the world's, a ship past the room's far clip had
     * every corner "beyond the far plane" and was not drawn at all (the
     * bank's ships stand at 1500 and 2300, a room's fog is solid at 1170),
     * and what was drawn was cut to the whole screen, not the rectangle.
     */
    was_view_clip = dr_view_clip;
    dr_view_clip.limit = dr_limit;
    dr_view_clip.slope_x = dr_clip_x;
    dr_view_clip.slope_y = dr_clip_y;
    dr_view_clip.focal = dr_focal;
    /*
     * The model turns by yaw (x' = c x + s z, z' = c z - s x) and the eye
     * stands at (0, height, -distance). In the model's own frame the eye
     * is that turned back, for the back-face test.
     */
    c = df_cos(yaw);
    s = df_sin(yaw);
    ex = s * distance;
    ey = height;
    ez = -c * distance;
    bound = 0;
    for (f = 0; f < (mesh->faces ? mesh->nfaces : 1); f++) {
        int first;
        int n;
        int t;

        if (mesh->faces) {
            const Face *face;
            const Tri *tri;

            face = &mesh->faces[f];
            if (face->ntris < 1 || face->first < 0 || face->first + face->ntris > mesh->ntris) {
                continue;
            }
            tri = &mesh->tris[face->first];
            /* The world's rule (modelview_faces): a lone triangle shows both sides. */
            if (face->ntris >= 2 && face->nx * (tri->x[0] - ex) + face->ny * (tri->y[0] - ey)
                + face->nz * (tri->z[0] - ez) >= 0.0f) {
                continue;
            }
            first = face->first;
            n = face->ntris;
        } else {
            first = 0;
            n = mesh->ntris;
        }
        for (t = first; t < first + n; t++) {
            const Tri *tri;
            Vtx v[3];
            int slot;

            tri = &mesh->tris[t];
            slot = (int)tri->slot;
            if (tri->slot == SLOT_NONE || slot >= npics || pics[slot].pic < 1) {
                continue;
            }
            if (pics[slot].pic != bound) {
                df_u32 handle;

                if (!pic_texture(pics[slot].pic, &handle)) {
                    continue;
                }
                glide_bind(handle);
                g_pick.key = -1;
                bound = pics[slot].pic;
            }
            for (k = 0; k < 3; k++) {
                v[k].x = c * tri->x[k] + s * tri->z[k];
                v[k].y = tri->y[k] - height;
                v[k].z = c * tri->z[k] - s * tri->x[k] + distance;
                v[k].u = tri->u[k];
                v[k].v = tri->v[k];
            }
            emit_poly(v, 3, pics[slot].inv_w, pics[slot].inv_h, 255.0f, 255.0f, 255.0f);
        }
    }
    dr_proj_cx = was_cx;
    dr_proj_cy = was_cy;
    dr_clip_x = was_clip_x;
    dr_clip_y = was_clip_y;
    dr_limit = was_limit;
    dr_focal = was_focal;
    dr_view_clip = was_view_clip;
    glide_fog(fog);
}

/*
 * Exterior glass reflects muted blue daylight and turns warm with the
 * lamps (docs/daylight.md, Windows). By day the colour is the level
 * palette's glass entry (glide_glass), so the walls' own pass shows it and
 * no pass of its own is drawn; after dark the glass pass adds the warm
 * light, from when the lamps pass WINDOW_LAMPS_ON.
 */
#define WINDOW_LAMPS_ON 0.02f
#define WINDOW_NIGHT_R 204.0f
#define WINDOW_NIGHT_G 146.0f
#define WINDOW_NIGHT_B 45.0f

/* 1 when the mesh has a face whose picture has glass (its slot keys, from paint). */
static int mesh_has_glass(const Mesh *mesh, const df_u8 *glass, int nimages)
{
    int k;

    if (!mesh->have_keys) {
        return 1;
    }
    for (k = 0; k < mesh->nslot_keys; k++) {
        int slot;

        slot = (int)mesh->slot_keys[k];
        if (slot < nimages && glass[slot]) {
            return 1;
        }
    }
    return 0;
}

/*
 * The windows' night pass, outdoors (docs/daylight.md): each visible face
 * whose picture is a window is drawn again, read through a palette that
 * is black but for the glass (glide_glow), added onto the frame. Black
 * adds nothing, so only the glass lights, at full strength however dark
 * the night has made the wall. The fog does not touch an added pass, so
 * each model is faded by hand toward the fog's far end instead. By day it
 * is not drawn: the glass's daylight colour is the palette's (glide_glass).
 */
void draw_windows(const Camera *cam, const Basis *basis, const Level *level,
                  const int *order, int norder, float lamps,
                  float fog_near, float fog_far)
{
    df_u32 rgb;
    int oi;
    int on;

    if (!level->glass || lamps <= WINDOW_LAMPS_ON) {
        return;
    }
    rgb = ((df_u32)df_iround(WINDOW_NIGHT_R * lamps) << 16) | ((df_u32)df_iround(WINDOW_NIGHT_G * lamps) << 8)
        | (df_u32)df_iround(WINDOW_NIGHT_B * lamps);
    on = 0;
    for (oi = 0; oi < norder; oi++) {
        const Instance *in;
        ModelView mv;
        float fade;
        int f;

        in = &level->scene.models[order[oi]];
        if (!in->mesh || !in->mesh->faces || !mesh_has_glass(in->mesh, level->glass, level->nimages)) {
            continue;
        }
        fade = 1.0f;
        if (level->scene.bounds && fog_far > fog_near) {
            const Bound *b;
            float dx, dz, d;

            b = &level->scene.bounds[order[oi]];
            dx = b->cx - cam->x;
            dz = b->cz - cam->z;
            d = df_sqrt(dx * dx + dz * dz);
            fade = d <= fog_near ? 1.0f : (fog_far - d) / (fog_far - fog_near);
        }
        if (fade <= 0.02f) {
            continue;
        }
        if (fade > 1.0f) {
            fade = 1.0f;
        }
        model_view(&mv, in, cam, basis);
        for (f = 0; f < in->mesh->nfaces; f++) {
            Face *face;
            const Tri *tri;
            int slot;

            face = &in->mesh->faces[f];
            if (face->ntris < 1 || face->first < 0) {
                continue;
            }
            tri = &in->mesh->tris[face->first];
            slot = (int)tri->slot;
            if (slot >= level->nimages || !level->glass[slot]) {
                continue;
            }
            if (dr_faces && face->ntris >= 2 &&
                !modelview_faces(&mv, face->nx, face->ny, face->nz,
                                 tri->x[0], tri->y[0], tri->z[0])) {
                continue;
            }
            if (!on) {
                glide_glow(1, rgb);
                on = 1;
            }
            {
                int g;

                g = df_iround(fade * 255.0f);
                glide_tint(((df_u32)g << 16) | ((df_u32)g << 8) | (df_u32)g);
            }
            draw_face(level, in, &mv, face);
        }
    }
    if (on) {
        glide_glow(0, 0);
    }
}

/*
 * One model: a place's (index its number in the scene, for a mover's
 * light) or the game's own (index -1: the ambient indoors, as an
 * entity's, since a light walk a model a frame is too dear in a stream).
 * b is its world box, for how sharp its pictures are sent.
 */
void draw_model(ModelPass *p, const Instance *in, const Bound *b, int index)
{
    const Camera *cam;
    ModelView mv;
    float kx = 0.0f;
    float ky = 0.0f;
    float kz = 0.0f;

    if (!in->mesh) {
        return;
    }
    cam = p->cam;
    /* Model to view, the camera in the model's frame, and a fresh corner cache: once, for every face below. */
    model_view(&mv, in, cam, p->basis);
    /*
     * Pictures on the card by distance (a streamed world, a place past
     * the card): how near each was drawn decides how sharp it is sent.
     */
    if (p->noted && b && in->mesh->have_keys) {
        float dx, dy, dz, d;
        int k;

        dx = b->cx - cam->x;
        dy = b->cy - cam->y;
        dz = b->cz - cam->z;
        d = df_sqrt(dx * dx + dy * dy + dz * dz) - (b->ex > b->ez ? b->ex : b->ez);
        for (k = 0; k < in->mesh->nslot_keys; k++) {
            note_slot(p->level, (int)in->mesh->slot_keys[k], d > 0.0f ? d : 0.0f);
        }
    }
    /* A moving model indoors has no decals: one colour from the lights round it. The game's own take the ambient. */
    if (!p->lit && (index < 0 || p->level->scene.nmovers > 0)) {
        df_u32 c;

        c = index < 0 ? p->ambient : light_model_rgb(index, p->ambient);
        if (c != p->tinted) {
            glide_tint(c);
            p->tinted = c;
        }
    }
    if (p->lit) {
        /* The key light in the mesh's frame: one dot product a face. */
        kx = in->m[0] * p->dl->kx + in->m[3] * p->dl->ky + in->m[6] * p->dl->kz;
        ky = in->m[1] * p->dl->kx + in->m[4] * p->dl->ky + in->m[7] * p->dl->kz;
        kz = in->m[2] * p->dl->kx + in->m[5] * p->dl->ky + in->m[8] * p->dl->kz;
    }
    if (in->mesh->nfaces > 0 && in->mesh->faces) {
        int f;

        for (f = 0; f < in->mesh->nfaces; f++) {
            Face *face;
            const Tri *tri;

            face = &in->mesh->faces[f];
            if (face->ntris < 1 || face->first < 0) {
                continue;
            }
            tri = &in->mesh->tris[face->first];
            if (dr_faces && face->ntris >= 2 &&
                !modelview_faces(&mv, face->nx, face->ny, face->nz,
                                 tri->x[0], tri->y[0], tri->z[0])) {
                dr_faces_drop++;
                continue;
            }
            dr_faces_kept++;
            if (p->lit) {
                float d;
                int step;

                d = face->nx * kx + face->ny * ky + face->nz * kz;
                /* A lone triangle is drawn from both sides: lit from either. */
                if (face->ntris == 1 && d < 0.0f) {
                    d = -d;
                }
                step = d > 0.0f ? df_iround(d * (float)DAYLIGHT_STEPS) : 0;
                if (step > DAYLIGHT_STEPS) {
                    step = DAYLIGHT_STEPS;
                }
                glide_tint(dr_shade[step]);
            }
            draw_face(p->level, in, &mv, face);
        }
    } else {
        if (p->lit) {
            glide_tint(dr_shade[DAYLIGHT_STEPS / 2]);
        }
        draw_tris(p->level, in, &mv, 0, in->mesh->ntris);
    }
}
