/*
 * Diagnostic views of what can be used (docs/interact.md): `useview`,
 * the use key's boxes, and `trigview`, the triggers and the movers they
 * run, drawn as edges.
 */

#include "engine/gfx/draw_internal.h"

/* One edge of a box in the world, cut at the near plane, then on the glass. */
static void view_edge(const Camera *cam, const Basis *basis, const float *a, const float *b,
                      float r, float g, float bl)
{
    float va[3];
    float vb[3];
    DrawVert p;
    DrawVert q;
    float oow, ooz;

    camera_view(cam, basis, a[0], a[1], a[2], &va[0], &va[1], &va[2]);
    camera_view(cam, basis, b[0], b[1], b[2], &vb[0], &vb[1], &vb[2]);
    if (va[2] < DF_NEAR && vb[2] < DF_NEAR) {
        return;
    }
    if (va[2] < DF_NEAR || vb[2] < DF_NEAR) {
        float *n;
        const float *f;
        float t;
        int k;

        n = va[2] < DF_NEAR ? va : vb;
        f = va[2] < DF_NEAR ? vb : va;
        t = (DF_NEAR - n[2]) / (f[2] - n[2]);
        for (k = 0; k < 3; k++) {
            n[k] += (f[k] - n[k]) * t;
        }
        n[2] = DF_NEAR;
    }
    if (!camera_project(va[0], va[1], va[2], &p.x, &p.y, &oow, &ooz)
        || !camera_project(vb[0], vb[1], vb[2], &q.x, &q.y, &oow, &ooz)) {
        return;
    }
    /*
     * Cut to the glass (Liang and Barsky): a box corner beside the eye
     * projects thousands of pixels out, and the SST-1 hangs on a line
     * past +/-2048 (docs/lighting.md, lightview).
     */
    {
        float t0, t1, dx, dy;
        float pv[4], qv[4];
        int k;

        t0 = 0.0f;
        t1 = 1.0f;
        dx = q.x - p.x;
        dy = q.y - p.y;
        pv[0] = -dx;
        qv[0] = p.x;
        pv[1] = dx;
        qv[1] = (float)df_view_w() - 1.0f - p.x;
        pv[2] = -dy;
        qv[2] = p.y;
        pv[3] = dy;
        qv[3] = (float)df_view_h() - 1.0f - p.y;
        for (k = 0; k < 4; k++) {
            float r;

            if (pv[k] == 0.0f) {
                if (qv[k] < 0.0f) {
                    return;
                }
                continue;
            }
            r = qv[k] / pv[k];
            if (pv[k] < 0.0f) {
                if (r > t1) {
                    return;
                }
                if (r > t0) {
                    t0 = r;
                }
            } else {
                if (r < t0) {
                    return;
                }
                if (r < t1) {
                    t1 = r;
                }
            }
        }
        q.x = p.x + dx * t1;
        q.y = p.y + dy * t1;
        p.x = p.x + dx * t0;
        p.y = p.y + dy * t0;
    }
    p.oow = q.oow = 1.0f;
    p.ooz = q.ooz = 1.0f;
    p.sow = q.sow = 0.0f;
    p.tow = q.tow = 0.0f;
    p.r = q.r = r;
    p.g = q.g = g;
    p.b = q.b = bl;
    glide_line(&p, &q);
}

/*
 * The box a usable is taken by, as eight world corners: a model's box as
 * it stands, a sprite's, or the passage's own about its face.
 */
static int use_corners(const Scene *scene, const Usable *u, float (*c)[3], float *mid)
{
    float ax[3], ay[3], az[3], o[3];
    float ex, ey, ez;
    int k;

    if (u->model >= 0) {
        const Instance *in;

        if (u->model >= scene->nmodels || !scene->models[u->model].mesh) {
            return 0;
        }
        in = &scene->models[u->model];
        mesh_measure(in->mesh);
        if (in->mesh->bound_n < 1) {
            return 0;
        }
        instance_point(in, in->mesh->cx, in->mesh->cy, in->mesh->cz, &o[0], &o[1], &o[2]);
        for (k = 0; k < 3; k++) {
            ax[k] = in->m[k * 3];
            ay[k] = in->m[k * 3 + 1];
            az[k] = in->m[k * 3 + 2];
        }
        ex = in->mesh->ex;
        ey = in->mesh->ey;
        ez = in->mesh->ez;
    } else if (u->sprite >= 0) {
        const Flat *fl;

        if (u->sprite >= scene->nsprites) {
            return 0;
        }
        fl = &scene->sprites[u->sprite];
        o[0] = fl->x;
        o[1] = fl->y;
        o[2] = fl->z;
        ax[0] = 1.0f; ax[1] = 0.0f; ax[2] = 0.0f;
        ay[0] = 0.0f; ay[1] = 1.0f; ay[2] = 0.0f;
        az[0] = 0.0f; az[1] = 0.0f; az[2] = 1.0f;
        ex = fl->w * 0.5f;
        ey = fl->h * 0.5f;
        ez = fl->w * 0.5f;
    } else {
        o[0] = u->cx;
        o[1] = u->cy;
        o[2] = u->cz;
        ax[0] = u->nz; ax[1] = 0.0f; ax[2] = -u->nx;
        ay[0] = 0.0f; ay[1] = 1.0f; ay[2] = 0.0f;
        az[0] = u->nx; az[1] = 0.0f; az[2] = u->nz;
        ex = u->hw;
        ey = u->hh;
        ez = u->hd;
    }
    for (k = 0; k < 8; k++) {
        float sx, sy, sz;
        int j;

        sx = (k & 1) ? ex : -ex;
        sy = (k & 2) ? ey : -ey;
        sz = (k & 4) ? ez : -ez;
        for (j = 0; j < 3; j++) {
            c[k][j] = o[j] + ax[j] * sx + ay[j] * sy + az[j] * sz;
        }
    }
    for (k = 0; k < 3; k++) {
        mid[k] = o[k];
    }
    return 1;
}

/*
 * `useview`: what can be used within interact_view() units, as boxes
 * with their words. Cyan for what moves, gold for a passage to another
 * place, green for a person, white for the rest; the one the use key
 * would take now is drawn bright, the rest dim. The nearest
 * USE_VIEW_COUNT only.
 */
#define USE_VIEW_COUNT 48

void draw_use_view(const Camera *cam, const Basis *basis, const Scene *scene)
{
    static const int edges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3},
        {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    int pick[USE_VIEW_COUNT];
    float dist2[USE_VIEW_COUNT];
    float mid[USE_VIEW_COUNT][3];
    float range2;
    int npick;
    int i;
    int j;

    if (interact_view() < 1 || !scene->usables || scene->nusables < 1) {
        return;
    }
    range2 = (float)interact_view() * (float)interact_view();
    npick = 0;
    for (i = 0; i < scene->nusables; i++) {
        float c[8][3];
        float m[3];
        float dx, dy, dz, d2;

        if (!use_corners(scene, &scene->usables[i], c, m)) {
            continue;
        }
        dx = m[0] - cam->x;
        dy = m[1] - cam->y;
        dz = m[2] - cam->z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > range2 || (npick == USE_VIEW_COUNT && d2 >= dist2[npick - 1])) {
            continue;
        }
        if (npick < USE_VIEW_COUNT) {
            npick++;
        }
        for (j = npick - 1; j > 0 && dist2[j - 1] > d2; j--) {
            dist2[j] = dist2[j - 1];
            pick[j] = pick[j - 1];
        }
        dist2[j] = d2;
        pick[j] = i;
    }
    if (npick < 1) {
        return;
    }
    glide_overlay(1);
    for (j = 0; j < npick; j++) {
        const Usable *u;
        float c[8][3];
        float r, g, b, k;
        int e;

        u = &scene->usables[pick[j]];
        if (!use_corners(scene, u, c, mid[j])) {
            continue;
        }
        switch (u->kind) {
        case USE_MOVER:
            r = 60.0f;
            g = 220.0f;
            b = 255.0f;
            break;
        case USE_PASSAGE:
            r = 255.0f;
            g = 200.0f;
            b = 40.0f;
            break;
        case USE_TALK:
            r = 90.0f;
            g = 255.0f;
            b = 90.0f;
            break;
        default:
            r = 230.0f;
            g = 230.0f;
            b = 230.0f;
            break;
        }
        k = pick[j] == interact_aimed() ? 1.0f : 0.45f;
        for (e = 0; e < 12; e++) {
            view_edge(cam, basis, c[edges[e][0]], c[edges[e][1]], r * k, g * k, b * k);
        }
    }
    glide_overlay(0);
    for (j = 0; j < npick; j++) {
        const Usable *u;
        float x, y, z, sx, sy, oow, ooz;

        u = &scene->usables[pick[j]];
        if (!u->label) {
            continue;
        }
        camera_view(cam, basis, mid[j][0], mid[j][1], mid[j][2], &x, &y, &z);
        if (z < DF_NEAR || !camera_project(x, y, z, &sx, &sy, &oow, &ooz)) {
            continue;
        }
        if (sx < 0.0f || sx > (float)(df_view_w() - 48) || sy < 0.0f || sy > (float)df_view_h()) {
            continue;
        }
        ui_string(df_iround(sx) - ui_string_width(u->label) / 2, df_iround(sy), u->label);
    }
}

/*
 * `trigview`: the triggers within interact_trigger_view() units (see
 * interact.h). One entry each: a usable that starts a mover or leads
 * somewhere, or a mover only a chain starts. The nearest TRIG_VIEW_COUNT.
 */
#define TRIG_VIEW_COUNT 32
#define TRIG_MOVERS 4096

typedef struct TrigPick {
    int use;
    int mover;
    float d2;
    float mid[3];
} TrigPick;

/* The eight corners of a box about c, half sizes e. */
static void box_corners(const float *c, const float *e, float (*out)[3])
{
    int k;

    for (k = 0; k < 8; k++) {
        out[k][0] = c[0] + ((k & 1) ? e[0] : -e[0]);
        out[k][1] = c[1] + ((k & 2) ? e[1] : -e[1]);
        out[k][2] = c[2] + ((k & 4) ? e[2] : -e[2]);
    }
}

static void trig_box(const Camera *cam, const Basis *basis, float (*c)[3], float r, float g, float b)
{
    static const int edges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3},
        {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    int e;

    for (e = 0; e < 12; e++) {
        view_edge(cam, basis, c[edges[e][0]], c[edges[e][1]], r, g, b);
    }
}

/* What a mover does, in a few words: a teleport and its target, a door and its lock, a turn, a slide, a relay; what it starts next. */
static void mover_words(const Mover *m, char *line, int cap)
{
    int n;

    if (m->teleport) {
        n = log_format(line, cap, "teleport to %d %d %d", df_iround(m->to_x), df_iround(m->to_y),
                       df_iround(m->to_z));
    } else {
        n = log_format(line, cap, "%s%s%s",
                       m->door ? "door" : (m->rx != 0.0f || m->ry != 0.0f || m->rz != 0.0f ? "turn"
                                           : (m->tx != 0.0f || m->ty != 0.0f || m->tz != 0.0f ? "slide"
                                                                                               : "relay")),
                       m->once ? " once" : "",
                       m->state == MOVER_START ? "" : (m->state == MOVER_END ? " at end" : " moving"));
    }
    if (m->lock > 0) {
        n += log_format(line + n, cap - n, " lock %d", m->lock);
    }
    if (m->next >= 0) {
        log_format(line + n, cap - n, " > m%d", m->next);
    }
}

void draw_trigger_view(const Camera *cam, const Basis *basis, const Scene *scene)
{
    static df_u8 started[TRIG_MOVERS];
    TrigPick pick[TRIG_VIEW_COUNT];
    float range2;
    int npick;
    int touching;
    int i;
    int j;

    if (interact_trigger_view() < 1 || (!scene->usables && !scene->movers)) {
        return;
    }
    range2 = (float)interact_trigger_view() * (float)interact_trigger_view();
    touching = interact_touching();
    for (i = 0; i < scene->nmovers && i < TRIG_MOVERS; i++) {
        started[i] = 0;
    }
    npick = 0;
    /* Usables first, marking the movers they start; then the movers only chains start. */
    for (i = 0; i < scene->nusables + scene->nmovers; i++) {
        TrigPick t;
        float dx, dy, dz;

        t.use = -1;
        t.mover = -1;
        if (i < scene->nusables) {
            const Usable *u;
            float c[8][3];

            u = &scene->usables[i];
            if ((u->kind != USE_MOVER && u->kind != USE_PASSAGE) || !use_corners(scene, u, c, t.mid)) {
                continue;
            }
            t.use = i;
            t.mover = u->kind == USE_MOVER ? u->mover : -1;
            if (t.mover >= 0 && t.mover < TRIG_MOVERS) {
                started[t.mover] = 1;
            }
        } else {
            const Mover *m;
            const Bound *b;

            t.mover = i - scene->nusables;
            m = &scene->movers[t.mover];
            if ((t.mover < TRIG_MOVERS && started[t.mover]) || m->model < 0 || m->model >= scene->nmodels
                || !scene->bounds) {
                continue;
            }
            b = &scene->bounds[m->model];
            t.mid[0] = b->cx;
            t.mid[1] = b->cy;
            t.mid[2] = b->cz;
        }
        dx = t.mid[0] - cam->x;
        dy = t.mid[1] - cam->y;
        dz = t.mid[2] - cam->z;
        t.d2 = dx * dx + dy * dy + dz * dz;
        if (t.d2 > range2 || (npick == TRIG_VIEW_COUNT && t.d2 >= pick[npick - 1].d2)) {
            continue;
        }
        if (npick < TRIG_VIEW_COUNT) {
            npick++;
        }
        for (j = npick - 1; j > 0 && pick[j - 1].d2 > t.d2; j--) {
            pick[j] = pick[j - 1];
        }
        pick[j] = t;
    }
    if (npick < 1) {
        return;
    }
    glide_overlay(1);
    for (j = 0; j < npick; j++) {
        const Usable *u;
        const Mover *m;
        float c[8][3];
        float mid[3];

        u = pick[j].use >= 0 ? &scene->usables[pick[j].use] : 0;
        m = pick[j].mover >= 0 && pick[j].mover < scene->nmovers ? &scene->movers[pick[j].mover] : 0;
        /* By hand: what the use key takes, violet; a passage gold. */
        if (u && (u->reach > 0.0f || u->kind == USE_PASSAGE) && use_corners(scene, u, c, mid)) {
            if (u->kind == USE_PASSAGE) {
                trig_box(cam, basis, c, 255.0f, 200.0f, 40.0f);
            } else {
                trig_box(cam, basis, c, 190.0f, 110.0f, 255.0f);
            }
        }
        /* Walked into: the volume the body sets it off in, orange; red while the body is in it. */
        if (u && u->touch && u->model >= 0 && u->model < scene->nmodels && scene->bounds) {
            const Bound *b;
            float ctr[3];
            float ext[3];

            b = &scene->bounds[u->model];
            ctr[0] = b->cx;
            ctr[1] = b->cy;
            ctr[2] = b->cz;
            ext[0] = b->ex + WALK_RADIUS;
            ext[1] = b->ey;
            ext[2] = b->ez + WALK_RADIUS;
            box_corners(ctr, ext, c);
            if (pick[j].use == touching) {
                trig_box(cam, basis, c, 255.0f, 40.0f, 40.0f);
            } else {
                trig_box(cam, basis, c, 255.0f, 140.0f, 0.0f);
            }
        }
        /* Only a chain starts it: its model's box, dim. */
        if (!u && m && scene->bounds) {
            const Bound *b;
            float ctr[3];
            float ext[3];

            b = &scene->bounds[m->model];
            ctr[0] = b->cx;
            ctr[1] = b->cy;
            ctr[2] = b->cz;
            ext[0] = b->ex;
            ext[1] = b->ey;
            ext[2] = b->ez;
            box_corners(ctr, ext, c);
            trig_box(cam, basis, c, 70.0f, 130.0f, 150.0f);
        }
        /* A teleport: a line to where it sends, and a cross there. */
        if (m && m->teleport) {
            float to[3];
            float a[3];
            float b[3];
            int k;

            to[0] = m->to_x;
            to[1] = m->to_y;
            to[2] = m->to_z;
            view_edge(cam, basis, pick[j].mid, to, 255.0f, 60.0f, 255.0f);
            for (k = 0; k < 3; k++) {
                a[0] = to[0];
                a[1] = to[1];
                a[2] = to[2];
                b[0] = to[0];
                b[1] = to[1];
                b[2] = to[2];
                a[k] -= 16.0f;
                b[k] += 16.0f;
                view_edge(cam, basis, a, b, 255.0f, 60.0f, 255.0f);
            }
        }
    }
    glide_overlay(0);
    for (j = 0; j < npick; j++) {
        const Usable *u;
        const Mover *m;
        char line[3][64];
        float x, y, z, sx, sy, oow, ooz;
        int top;
        int k;

        u = pick[j].use >= 0 ? &scene->usables[pick[j].use] : 0;
        m = pick[j].mover >= 0 && pick[j].mover < scene->nmovers ? &scene->movers[pick[j].mover] : 0;
        camera_view(cam, basis, pick[j].mid[0], pick[j].mid[1], pick[j].mid[2], &x, &y, &z);
        if (z < DF_NEAR || !camera_project(x, y, z, &sx, &sy, &oow, &ooz)) {
            continue;
        }
        /* How it goes off, and how far, in metres (40 units). */
        if (!u) {
            log_format(line[0], 64, "m%d by a chain  %.1fm", pick[j].mover, df_sqrt(pick[j].d2) / 40.0f);
        } else {
            log_format(line[0], 64, "u%d %s  %.1fm", pick[j].use,
                       u->kind == USE_PASSAGE ? "passage"
                                              : (u->touch && u->reach > 0.0f ? "by hand, walked into"
                                                                            : (u->touch ? "walked into" : "by hand")),
                       df_sqrt(pick[j].d2) / 40.0f);
        }
        /* What it does. */
        if (m) {
            mover_words(m, line[1], 64);
        } else {
            log_format(line[1], 64, "%s", u && u->label ? u->label : "");
        }
        /* The game's own numbers for it (Daggerfall: a mover's action and trigger, a passage's way and building). */
        line[2][0] = 0;
        if (u && (u->what || u->tag)) {
            log_format(line[2], 64, "what %d tag %d", u->what, u->tag);
        }
        top = df_iround(sy) - ui_line_height();
        for (k = 0; k < 3; k++) {
            int w;
            int lx;

            if (!line[k][0]) {
                continue;
            }
            w = ui_string_width(line[k]);
            lx = df_iround(sx) - w / 2;
            lx = lx < 0 ? 0 : (lx + w > df_view_w() ? df_view_w() - w : lx);
            if (top + k * ui_line_height() > 0 && top + k * ui_line_height() < df_view_h()) {
                ui_string(lx, top + k * ui_line_height(), line[k]);
            }
        }
    }
}
