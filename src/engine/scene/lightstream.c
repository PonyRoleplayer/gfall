/*
 * A streamed world's lights (docs/lighting.md, A streamed world): each
 * light's decals cut into its chunk's heap under the service's budget,
 * the queue of lights and slots of sprites waiting, and what a chunk
 * coming or going, or the origin moving, changes.
 */

#include "engine/scene/light_internal.h"

/*
 * A streamed scene (light_stream_begin). Each light's decals are its
 * own, in a heap per slot of the stream, freed with the chunk; lt_decal
 * and lt_corner are then the scratch a light is cut into. Lights to cut
 * and slots whose sprites to light wait in a queue for the service.
 */
#define SCRATCH_DECALS 512
#define SCRATCH_CORNERS 4096
int lt_stream;
Decal **lt_ldecal;
float **lt_lcorner;
static df_u8 *g_pending;
static int *g_queue;
static int g_qhead;
static int g_qcount;
static int g_per_slot;
/* The stream's slots (stream_slots): 121 for the world, 25 for a dungeon at radius 1. */
static int g_nslots;
static MemHeap *g_slot_heap[STREAM_SLOTS];
/* A slot's chunk and its box (models and sprites), kept for when it goes. */
static int g_slot_live[STREAM_SLOTS];
static float g_slot_box[STREAM_SLOTS][6];
static df_u8 g_slot_sprites[STREAM_SLOTS];
static int g_sprite_slots;
/* The longest light or slot of sprites the service did since light_stream_worst asked. */
static df_u32 g_unit_worst;
/*
 * The light being cut now, -1 for none: indoors its shadow rays make one
 * light tens of ms on the 233, so its cut goes a face at a time across
 * the service's calls, the model and face it is at kept here.
 */
static int g_cut = -1;
static int g_cut_model;
static int g_cut_face;
static void cut_abandon(void);

/*
 * A streamed scene (docs/streaming.md, Lights). The chunks come and go
 * a slot at a time; a slot's lights are cut when it arrives, against the
 * models of the loaded slots they reach, and so are the lights of its
 * neighbours that reach into it, before and after it goes. The cutting
 * is the light's own work, queued and done a few lights a frame under
 * light_stream_service's budget: a chunk arrives at the edge of the
 * stream, where its lamps are too far to draw, so a pool a few frames
 * late is never seen.
 */

static float slot_reach(void)
{
    /* RMB lamps all burn at one radius; the largest a light of the slot has would do as well. */
    return 160.0f * (float)lt_range;
}

int light_stream_begin(const Scene *scene)
{
    int i;
    int s;

    light_build(0);
    lt_scene = scene;
    lt_outdoor = scene->outdoor;
    lt_epoch = mem_epoch();
    lt_nlights = scene->nlights;
    lt_nsprites = scene->nsprites;
    lt_nmodels = scene->nmodels;
    lt_nmovers = 0;
    lt_count = (int *)mem_alloc((df_u32)lt_nlights * (df_u32)sizeof(int));
    lt_first = (int *)mem_alloc((df_u32)lt_nlights * (df_u32)sizeof(int));
    lt_box = (float *)mem_alloc((df_u32)lt_nlights * 6u * (df_u32)sizeof(float));
    lt_ldecal = (Decal **)mem_alloc((df_u32)lt_nlights * (df_u32)sizeof(Decal *));
    lt_lcorner = (float **)mem_alloc((df_u32)lt_nlights * (df_u32)sizeof(float *));
    g_pending = (df_u8 *)mem_alloc((df_u32)lt_nlights);
    g_nslots = stream_slots();
    g_queue = (int *)mem_alloc((df_u32)(lt_nlights + g_nslots) * (df_u32)sizeof(int));
    lt_sprite_light = (df_u8 *)mem_alloc((df_u32)(lt_nsprites > 0 ? lt_nsprites : 1) * 3u);
    lt_moves = (df_u16 *)mem_alloc((df_u32)(lt_nmodels > 0 ? lt_nmodels : 1) * (df_u32)sizeof(df_u16));
    lt_near = (int *)mem_alloc((df_u32)(lt_nmodels > 0 ? lt_nmodels : 1) * (df_u32)sizeof(int));
    lt_decal = (Decal *)mem_alloc(SCRATCH_DECALS * (df_u32)sizeof(Decal));
    lt_corner = (float *)mem_alloc(SCRATCH_CORNERS * LIGHT_CORNER * (df_u32)sizeof(float));
    if (!lt_count || !lt_first || !lt_box || !lt_ldecal || !lt_lcorner || !g_pending || !g_queue
        || !lt_sprite_light || !lt_moves || !lt_near || !lt_decal || !lt_corner) {
        log_text(LOG_ERROR, "lights: out of memory, the stream is unlit");
        lt_nlights = 0;
        lt_nsprites = 0;
        lt_nmodels = 0;
        lt_epoch = 0;
        return 0;
    }
    lt_near_cap = lt_nmodels;
    lt_decal_cap = 0;
    lt_corner_cap = 0;
    lt_light_cap = 0;
    lt_sprite_cap = 0;
    lt_moves_cap = 0;
    lt_mover_cap = 0;
    for (i = 0; i < lt_nlights; i++) {
        lt_count[i] = 0;
        lt_first[i] = 0;
        lt_ldecal[i] = 0;
        lt_lcorner[i] = 0;
        g_pending[i] = 0;
    }
    for (i = 0; i < lt_nsprites * 3; i++) {
        lt_sprite_light[i] = 0;
    }
    for (i = 0; i < lt_nmodels; i++) {
        lt_moves[i] = 0;
    }
    for (s = 0; s < g_nslots; s++) {
        g_slot_heap[s] = 0;
        g_slot_live[s] = 0;
        g_slot_sprites[s] = 0;
    }
    /* The stream's arrays are its slots' ranges end to end (stream_open). */
    g_per_slot = lt_nlights / g_nslots;
    g_sprite_slots = lt_nsprites / g_nslots;
    g_cut = -1;
    g_qhead = 0;
    g_qcount = 0;
    lt_stream_decals = 0;
    lt_stream = 1;
    return 1;
}

void light_stream_end(void)
{
    int s;

    if (!lt_stream) {
        return;
    }
    for (s = 0; s < g_nslots; s++) {
        mem_heap_delete(g_slot_heap[s]);
        g_slot_heap[s] = 0;
    }
    g_cut = -1;
    lt_stream = 0;
    lt_nlights = 0;
    lt_nsprites = 0;
    lt_nmodels = 0;
    lt_ndecal = 0;
    lt_ncorner = 0;
    lt_scene = 0;
    /* What was allocated went with the heap it was on; never reused. */
    lt_epoch = 0;
}

int light_streaming(void)
{
    return lt_stream;
}

/* Queue entries: a light, or g_nslots ahead of the lights, a slot whose sprites to light. */
static void queue_push(int v)
{
    if (g_qcount < lt_nlights + g_nslots) {
        g_queue[(g_qhead + g_qcount) % (lt_nlights + g_nslots)] = v;
        g_qcount++;
    }
}

static void queue_light(int i)
{
    if (!g_pending[i]) {
        g_pending[i] = 1;
        queue_push(i);
    }
}

static void queue_sprites(int s)
{
    if (!g_slot_sprites[s]) {
        g_slot_sprites[s] = 1;
        queue_push(lt_nlights + s);
    }
}

static int boxes_meet(const float *a, const float *b, float grow)
{
    return a[0] - grow <= b[3] && b[0] <= a[3] + grow
        && a[2] - grow <= b[5] && b[2] <= a[5] + grow;
}

/* Light i's decals go, and the heap they were in has them back. */
static void clear_light(int i)
{
    MemHeap *h;

    h = g_slot_heap[i / g_per_slot];
    if (h) {
        mem_heap_free(h, lt_ldecal[i]);
        mem_heap_free(h, lt_lcorner[i]);
    }
    lt_stream_decals -= lt_count[i];
    lt_ldecal[i] = 0;
    lt_lcorner[i] = 0;
    lt_count[i] = 0;
}

/*
 * Cut light i against the still models of the loaded slots it reaches,
 * into its slot's heap: cut_start finds the models and empties the
 * scratch, cut_run cuts them a face at a time until the deadline,
 * cut_finish keeps what was cut. 0 from cut_start: nothing to cut.
 *
 * The cut may span frames, and frames draw between its calls. The light
 * has no decals from cut_start to cut_finish (lt_count 0), so the draw
 * pass skips it: what is in the scratch is not its to draw yet.
 */
static int cut_start(int i)
{
    const Light *li;
    float reach;
    float lb[6];
    int s;
    int n;

    clear_light(i);
    li = &lt_scene->lights[i];
    reach = li->radius * (float)lt_range;
    s = i / g_per_slot;
    if (reach < 1.0f || !g_slot_live[s]) {
        return 0;
    }
    lb[0] = li->x - reach;
    lb[1] = li->y - reach;
    lb[2] = li->z - reach;
    lb[3] = li->x + reach;
    lb[4] = li->y + reach;
    lb[5] = li->z + reach;
    lt_nnear = 0;
    for (n = 0; n < g_nslots; n++) {
        int first;
        int near;
        int far;
        int rest;
        int pass;

        if (!g_slot_live[n] || !boxes_meet(g_slot_box[n], lb, 0.0f)) {
            continue;
        }
        /* The near ground and the rest: the far ground draws only where a lamp is too far to. */
        stream_slot_models(n, &first, &near, &far, &rest);
        for (pass = 0; pass < 2; pass++) {
            int m;
            int end;

            m = pass ? first + near + far : first;
            end = pass ? m + rest : first + near;
            for (; m < end && lt_nnear < lt_near_cap; m++) {
                const Instance *in;
                const Bound *bd;

                in = &lt_scene->models[m];
                if (!in->mesh || !in->mesh->faces || lt_moves[m]) {
                    continue;
                }
                bd = &lt_scene->bounds[m];
                if (df_absf(bd->cx - li->x) > bd->ex + reach
                    || df_absf(bd->cy - li->y) > bd->ey + reach
                    || df_absf(bd->cz - li->z) > bd->ez + reach) {
                    continue;
                }
                lt_near[lt_nnear++] = m;
            }
        }
    }
    lt_decal_cap = SCRATCH_DECALS;
    lt_corner_cap = SCRATCH_CORNERS;
    /* The scratch holds one light's cut at a time, from its start. */
    lt_ndecal = 0;
    lt_ncorner = 0;
    lt_first[i] = 0;
    g_cut = i;
    g_cut_model = 0;
    g_cut_face = 0;
    return 1;
}

/* The light being cut, a face at a time, until done (1) or start + limit has passed (0; limit 0: one face). */
static int cut_run(df_u32 start, df_u32 limit)
{
    const Light *li;
    float reach;

    li = &lt_scene->lights[g_cut];
    reach = li->radius * (float)lt_range;
    while (g_cut_model < lt_nnear) {
        const Instance *in;

        in = &lt_scene->models[lt_near[g_cut_model]];
        if (!in->mesh || g_cut_face >= in->mesh->nfaces) {
            g_cut_model++;
            g_cut_face = 0;
            continue;
        }
        lt_light_faces(in, li, reach, 1, g_cut, g_cut_face, g_cut_face + 1);
        g_cut_face++;
        if (limit == 0 || prof_now() - start >= limit) {
            return g_cut_model >= lt_nnear;
        }
    }
    return 1;
}

static void cut_finish(void)
{
    MemHeap *was;
    Decal *d;
    float *c;
    int i;
    int s;

    i = g_cut;
    g_cut = -1;
    s = i / g_per_slot;
    /* It lit nothing, or below there is no memory: it stays with no decals, as cut_start left it. */
    if (lt_ndecal < 1) {
        return;
    }
    if (!g_slot_heap[s]) {
        g_slot_heap[s] = mem_heap_new();
    }
    was = mem_heap_use(g_slot_heap[s]);
    d = g_slot_heap[s] ? (Decal *)mem_alloc((df_u32)lt_ndecal * (df_u32)sizeof(Decal)) : 0;
    c = g_slot_heap[s] ? (float *)mem_alloc((df_u32)lt_ncorner * LIGHT_CORNER * (df_u32)sizeof(float)) : 0;
    mem_heap_use(was);
    if (!d || !c) {
        if (g_slot_heap[s]) {
            mem_heap_free(g_slot_heap[s], d);
            mem_heap_free(g_slot_heap[s], c);
        }
        return;
    }
    mem_copy(d, lt_decal, (df_u32)lt_ndecal * (df_u32)sizeof(Decal));
    mem_copy(c, lt_corner, (df_u32)lt_ncorner * LIGHT_CORNER * (df_u32)sizeof(float));
    lt_ldecal[i] = d;
    lt_lcorner[i] = c;
    /* Stored whole: from here the draw pass may take them. */
    lt_count[i] = lt_ndecal;
    lt_stream_decals += lt_ndecal;
}

/* Slot s's sprites, from the lights of the slots near enough to reach them. */
static void stream_sprites(int s)
{
    float reach;
    int i;

    g_slot_sprites[s] = 0;
    if (!g_slot_live[s]) {
        return;
    }
    reach = slot_reach();
    for (i = s * g_sprite_slots; i < (s + 1) * g_sprite_slots; i++) {
        const Flat *fl;
        float r;
        float g;
        float b;
        int n;

        fl = &lt_scene->sprites[i];
        lt_sprite_light[i * 3] = 0;
        lt_sprite_light[i * 3 + 1] = 0;
        lt_sprite_light[i * 3 + 2] = 0;
        if (fl->w <= 0.0f || fl->glow) {
            continue;
        }
        r = g = b = 0.0f;
        for (n = 0; n < g_nslots; n++) {
            int k;

            if (!g_slot_live[n] || !boxes_meet(g_slot_box[n], g_slot_box[s], reach)) {
                continue;
            }
            for (k = n * g_per_slot; k < (n + 1) * g_per_slot; k++) {
                const Light *li;
                float lr, dx, dy, dz, d2, l;

                li = &lt_scene->lights[k];
                lr = li->radius * (float)lt_range;
                if (lr < 1.0f) {
                    continue;
                }
                dx = fl->x - li->x;
                dy = fl->y - li->y;
                dz = fl->z - li->z;
                d2 = dx * dx + dy * dy + dz * dz;
                if (d2 >= lr * lr) {
                    continue;
                }
                l = falloff(root(d2) / lr, 1.0f);
                {
                    float cr, cg, cb;

                    lt_light_colour(li, &cr, &cg, &cb);
                    r += l * cr;
                    g += l * cg;
                    b += l * cb;
                }
            }
        }
        lt_sprite_light[i * 3] = byte01(r);
        lt_sprite_light[i * 3 + 1] = byte01(g);
        lt_sprite_light[i * 3 + 2] = byte01(b);
    }
}

/* The lights of other loaded slots that reach slot s's box, and their slots' sprites. */
static void queue_neighbours(int s)
{
    float reach;
    int n;

    reach = slot_reach();
    for (n = 0; n < g_nslots; n++) {
        int k;
        int any;

        if (n == s || !g_slot_live[n] || !boxes_meet(g_slot_box[n], g_slot_box[s], reach)) {
            continue;
        }
        any = 0;
        for (k = n * g_per_slot; k < (n + 1) * g_per_slot; k++) {
            const Light *li;
            float lr;
            float lb[6];

            li = &lt_scene->lights[k];
            lr = li->radius * (float)lt_range;
            if (lr < 1.0f) {
                continue;
            }
            lb[0] = li->x - lr;
            lb[1] = li->y - lr;
            lb[2] = li->z - lr;
            lb[3] = li->x + lr;
            lb[4] = li->y + lr;
            lb[5] = li->z + lr;
            if (boxes_meet(g_slot_box[s], lb, 0.0f)) {
                queue_light(k);
                any = 1;
            }
        }
        if (any) {
            queue_sprites(n);
        }
    }
}

void light_stream_changed(int s, int loaded)
{
    int first;
    int near;
    int far;
    int rest;
    int i;
    int any;

    if (!lt_stream || s < 0 || s >= g_nslots) {
        return;
    }
    stream_slot_models(s, &first, &near, &far, &rest);
    if (!loaded) {
        cut_abandon();
        for (i = s * g_per_slot; i < (s + 1) * g_per_slot; i++) {
            lt_stream_decals -= lt_count[i];
            lt_count[i] = 0;
            lt_ldecal[i] = 0;
            lt_lcorner[i] = 0;
        }
        mem_heap_delete(g_slot_heap[s]);
        g_slot_heap[s] = 0;
        for (i = s * g_sprite_slots; i < (s + 1) * g_sprite_slots; i++) {
            lt_sprite_light[i * 3] = lt_sprite_light[i * 3 + 1] = lt_sprite_light[i * 3 + 2] = 0;
        }
        for (i = s * (lt_nmodels / g_nslots); i < (s + 1) * (lt_nmodels / g_nslots); i++) {
            lt_moves[i] = 0;
        }
        g_slot_live[s] = 0;
        /* Its neighbours' pools that lay over it, cut again without it. */
        queue_neighbours(s);
        return;
    }
    /* The slot's box, models and sprites, for the lights that reach it after it goes too. */
    any = 0;
    for (i = first; i < first + near + far + rest; i++) {
        const Bound *b;
        float *bx;

        b = &lt_scene->bounds[i];
        if (!lt_scene->models[i].mesh || b->ex < 0.0f) {
            continue;
        }
        bx = g_slot_box[s];
        if (!any) {
            bx[0] = b->cx - b->ex;
            bx[1] = b->cy - b->ey;
            bx[2] = b->cz - b->ez;
            bx[3] = b->cx + b->ex;
            bx[4] = b->cy + b->ey;
            bx[5] = b->cz + b->ez;
            any = 1;
            continue;
        }
        bx[0] = b->cx - b->ex < bx[0] ? b->cx - b->ex : bx[0];
        bx[1] = b->cy - b->ey < bx[1] ? b->cy - b->ey : bx[1];
        bx[2] = b->cz - b->ez < bx[2] ? b->cz - b->ez : bx[2];
        bx[3] = b->cx + b->ex > bx[3] ? b->cx + b->ex : bx[3];
        bx[4] = b->cy + b->ey > bx[4] ? b->cy + b->ey : bx[4];
        bx[5] = b->cz + b->ez > bx[5] ? b->cz + b->ez : bx[5];
    }
    for (i = s * g_sprite_slots; i < (s + 1) * g_sprite_slots; i++) {
        const Flat *fl;
        float *bx;

        fl = &lt_scene->sprites[i];
        if (fl->w <= 0.0f) {
            continue;
        }
        bx = g_slot_box[s];
        if (!any) {
            bx[0] = bx[3] = fl->x;
            bx[1] = bx[4] = fl->y;
            bx[2] = bx[5] = fl->z;
            any = 1;
        }
        bx[0] = fl->x < bx[0] ? fl->x : bx[0];
        bx[1] = fl->y < bx[1] ? fl->y : bx[1];
        bx[2] = fl->z < bx[2] ? fl->z : bx[2];
        bx[3] = fl->x > bx[3] ? fl->x : bx[3];
        bx[4] = fl->y > bx[4] ? fl->y : bx[4];
        bx[5] = fl->z > bx[5] ? fl->z : bx[5];
    }
    if (!any) {
        return;
    }
    /* Its moving models (doors) take no decals: they would stay where the door stood. */
    for (i = 0; i < lt_scene->nmovers; i++) {
        const Mover *mv;

        mv = &lt_scene->movers[i];
        if (mv->inst && mv->model >= first && mv->model < first + near + far + rest) {
            lt_moves[mv->model] = 1;
        }
    }
    g_slot_live[s] = 1;
    for (i = s * g_per_slot; i < (s + 1) * g_per_slot; i++) {
        if (lt_scene->lights[i].radius > 0.0f) {
            queue_light(i);
        }
    }
    queue_sprites(s);
    queue_neighbours(s);
}

void lt_stream_rebuild(void)
{
    int i;
    int s;

    for (s = 0; s < g_nslots; s++) {
        if (!g_slot_live[s]) {
            continue;
        }
        for (i = s * g_per_slot; i < (s + 1) * g_per_slot; i++) {
            if (lt_scene->lights[i].radius > 0.0f) {
                queue_light(i);
            }
        }
        queue_sprites(s);
    }
}

void light_stream_service(float budget_ms)
{
    df_u32 start;
    df_u32 limit;

    if (!lt_stream) {
        return;
    }
    start = prof_now();
    limit = (df_u32)df_iround(budget_ms * (float)prof_per_ms());
    for (;;) {
        df_u32 t0;

        t0 = prof_now();
        if (g_cut < 0) {
            int v;

            if (g_qcount < 1) {
                break;
            }
            v = g_queue[g_qhead];
            g_qhead = (g_qhead + 1) % (lt_nlights + g_nslots);
            g_qcount--;
            if (v >= lt_nlights) {
                stream_sprites(v - lt_nlights);
            } else {
                g_pending[v] = 0;
                if (cut_start(v) && cut_run(start, limit)) {
                    cut_finish();
                }
            }
        } else if (cut_run(start, limit)) {
            cut_finish();
        }
        t0 = prof_now() - t0;
        g_unit_worst = t0 > g_unit_worst ? t0 : g_unit_worst;
        /* One unit at least; uncalibrated, one a call. */
        if (limit == 0 || prof_now() - start >= limit) {
            break;
        }
    }
}

/*
 * The light being cut is given up and queued again from the start: its
 * models went with a slot, or moved with the origin. A slot coming in
 * needs nothing: its neighbours' lights are queued again anyway.
 */
static void cut_abandon(void)
{
    int i;

    if (g_cut < 0) {
        return;
    }
    i = g_cut;
    g_cut = -1;
    /* Its lt_count is 0 already: nothing of an unfinished cut was ever published. */
    queue_light(i);
}

float light_stream_worst(void)
{
    df_u32 per;
    float ms;

    per = prof_per_ms();
    ms = per ? (float)g_unit_worst / (float)per : 0.0f;
    g_unit_worst = 0;
    return ms;
}

int light_stream_pending(void)
{
    return lt_stream ? g_qcount + (g_cut >= 0) : 0;
}

void light_stream_shift(float dx, float dz)
{
    int i;
    int s;

    if (!lt_stream) {
        return;
    }
    cut_abandon();
    for (s = 0; s < g_nslots; s++) {
        g_slot_box[s][0] -= dx;
        g_slot_box[s][3] -= dx;
        g_slot_box[s][2] -= dz;
        g_slot_box[s][5] -= dz;
    }
    for (i = 0; i < lt_nlights; i++) {
        int k;
        int q;

        if (lt_count[i] < 1) {
            continue;
        }
        lt_box[i * 6] -= dx;
        lt_box[i * 6 + 3] -= dx;
        lt_box[i * 6 + 2] -= dz;
        lt_box[i * 6 + 5] -= dz;
        for (k = 0; k < lt_count[i]; k++) {
            Decal *d;

            d = &lt_ldecal[i][k];
            /* Its plane through the moved points: n . (p - shift) + d' = 0. */
            d->d += d->nx * dx + d->nz * dz;
            d->cx -= dx;
            d->cz -= dz;
            for (q = d->first; q < d->first + d->n; q++) {
                lt_lcorner[i][q * LIGHT_CORNER] -= dx;
                lt_lcorner[i][q * LIGHT_CORNER + 2] -= dz;
            }
        }
    }
}
