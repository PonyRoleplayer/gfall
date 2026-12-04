#include "engine/scene/body.h"
#include "engine/scene/collide.h"
#include "engine/scene/entity.h"
#include "engine/scene/interact.h"
#include "engine/scene/spawn.h"
#include "engine/scene/walker.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

/*
 * See body.h and docs/collision.md. A frame is one gather, one sweep
 * of the upper body across the ground, a look for the floor under the
 * footprint, and one sweep up or down to it. Gravity is semi-implicit
 * Euler, v += g dt then y += v dt: two multiply-adds, nothing next to
 * the sweep. The rules are the walker's, which is one body now.
 */

/*
 * Every distance the rules below turn on, in world units (40 a metre),
 * named once. None is tuned to a place: each is a margin or a tolerance
 * of the method.
 */

/* Below the place's lowest point by this much, the body has fallen out. */
#define FALL_OUT 1024.0f
/* When it has, the floor to put it back on is looked for this far past the place's top and bottom. */
#define RECOVER_REACH 64.0f

/* The footprint: the middle and FOOT_ROUND points FOOT of the radius out. */
#define FOOT 0.7f
#define FOOT_ROUND 8
#define FOOT_POINTS (1 + FOOT_ROUND)

/* The frame's gather reaches this far past everything the frame's moves can touch. */
#define GATHER_SLACK 2.0f

/*
 * The feet are where they were asked to go when within REACHED of it: a
 * sweep stops a tenth of a unit short of what it meets (collide.c,
 * VERY_CLOSE), so an exact compare would never pass. A move under
 * NO_MOVE is none; a rise over LIFTED while sliding across is a slope
 * lifting the body.
 */
#define REACHED 0.05f
#define NO_MOVE 1.0e-4f
#define LIFTED 0.01f

/*
 * In the air, a floor counts from LAND_WINDOW above the feet to
 * LAND_WINDOW under the end of the frame's fall: the feet may already be
 * a hair inside it.
 */
#define LAND_WINDOW 0.5f
/* A place is safe to come back to with a floor within this of the feet, under the body's middle. */
#define SAFE_WINDOW 1.0f
/* Two bodies nearer than this, centre to centre, are on one spot: no direction to push along. */
#define SAME_SPOT 0.01f

/*
 * The unstick search (unstick): UNSTICK_RINGS rings of UNSTICK_DIRS
 * points, the first UNSTICK_FIRST out and each twice the last (8 to 256),
 * every point tried at the feet's height and at each of g_unstick_lift
 * above it: a step, two, and four of a person's.
 */
#define UNSTICK_RINGS 6
#define UNSTICK_DIRS 16
#define UNSTICK_FIRST 8.0f
#define UNSTICK_LIFTS 4
static const float g_unstick_lift[UNSTICK_LIFTS] = { 0.0f, 24.0f, 48.0f, 96.0f };
/* Its gathers reach this far past the ring, twice it under the feet, and over the highest lift. */
#define UNSTICK_SLACK 4.0f
#define UNSTICK_ABOVE (96.0f + UNSTICK_SLACK)

/* The footprint's directions round the middle, a unit circle, made once. */
static float g_foot_x[FOOT_POINTS];
static float g_foot_z[FOOT_POINTS];
static int g_foot_ready;

/* The upper body's half height: from a step above the feet to the head. */
static float upper_half(const Body *b)
{
    return (b->height - b->step) * 0.5f;
}

/*
 * Which ellipsoid the sweeps use. On the ground, the upper body: what is
 * under a step is walked onto (floor_under), not run into. In the air,
 * the whole body, feet to head: nothing is walked onto there, and with
 * the upper body alone the legs went into walls and ledges, and the
 * feet then found a floor behind them, or none.
 */
static int g_whole;

/* The shape the next sweeps use. What is gathered stays gathered: collide reads it in the new shape. */
static void shape(const Body *b, int whole)
{
    g_whole = whole;
    collide_set_shape(b->radius, whole ? b->height * 0.5f : upper_half(b));
}

/* The swept ellipsoid's centre's height above the feet. */
static float centre_up(const Body *b)
{
    return g_whole ? b->height * 0.5f : b->step + upper_half(b);
}

void body_init(Body *b, float radius, float height, float step, float eye)
{
    mem_zero(b, sizeof(Body));
    b->radius = radius;
    b->height = height;
    b->step = step;
    b->eye = eye;
    b->eye_now = eye;
    b->eye_speed = BODY_EYE_SPEED;
    b->gravity = WALK_GRAVITY;
}

void body_place(Body *b, float x, float feet_y, float z)
{
    b->feet[0] = x;
    b->feet[1] = feet_y;
    b->feet[2] = z;
    b->vy = 0.0f;
    b->grounded = 0;
    /* Set, not walked: the eye too is where it is going, not easing there. */
    b->eye_now = b->eye;
    /* Set, not walked: a fall from here counts from here, and no landing is owed. */
    b->top = feet_y;
    b->landed = 0;
    b->have_safe = 0;
    b->want_unstick = 1;
    b->hit_wall = 0;
}

int body_jump(Body *b, float up_speed)
{
    if (!b->grounded || up_speed <= 0.0f) {
        return 0;
    }
    b->vy = up_speed;
    b->grounded = 0;
    b->top = b->feet[1];
    return 1;
}

int body_landed(Body *b, float *speed, float *height)
{
    if (!b->landed) {
        return 0;
    }
    b->landed = 0;
    if (speed) {
        *speed = b->land_speed;
    }
    if (height) {
        *height = b->land_height;
    }
    return 1;
}

void body_eye(const Body *b, float *x, float *y, float *z)
{
    *x = b->feet[0];
    *y = b->feet[1] + b->eye_now;
    *z = b->feet[2];
}

void body_unstick(Body *b)
{
    b->want_unstick = 1;
}

/* Below this the upper body would have no height: the shape is a step and this, at least. */
#define LEAST_UPPER 1.0f

void body_set_size(Body *b, float height, float eye)
{
    if (height < b->step + LEAST_UPPER) {
        height = b->step + LEAST_UPPER;
    }
    if (eye > height) {
        eye = height;
    }
    b->height = height;
    b->eye = eye;
    if (b->eye_speed <= 0.0f) {
        b->eye_now = eye;
    }
}

int body_can_stand(const Body *b, const Scene *scene, float height)
{
    float half;
    float c[3];

    if (height <= b->height || !scene || !collide_use(scene)) {
        return 1;
    }
    /*
     * The upper body of the taller size, from a step above the feet to the
     * new head: what a step at that size would sweep. Below the step is
     * the floor's business, the same at any height.
     */
    half = (height - b->step) * 0.5f;
    collide_set_shape(b->radius, half);
    c[0] = b->feet[0];
    c[1] = b->feet[1] + b->step + half;
    c[2] = b->feet[2];
    /* A door shut round the body does not keep it crouched (collide_gather_body). */
    collide_gather_body(b->feet[0] - b->radius - GATHER_SLACK, b->feet[1] + b->step - GATHER_SLACK,
                        b->feet[2] - b->radius - GATHER_SLACK,
                        b->feet[0] + b->radius + GATHER_SLACK, b->feet[1] + height + GATHER_SLACK,
                        b->feet[2] + b->radius + GATHER_SLACK, c);
    return !collide_overlap(c);
}

/* The eye eased toward where it is going, eye_speed a second (body_set_size). */
static void ease_eye(Body *b, float dt)
{
    float d;
    float most;

    d = b->eye - b->eye_now;
    most = b->eye_speed * dt;
    if (b->eye_speed <= 0.0f || df_absf(d) <= most) {
        b->eye_now = b->eye;
    } else {
        b->eye_now += d > 0.0f ? most : -most;
    }
}

static void put(float *dst, const float *src)
{
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

/* The swept ellipsoid's centre (shape) for feet at f. */
static void upper(const Body *b, const float *f, float *c)
{
    c[0] = f[0];
    c[1] = f[1] + centre_up(b);
    c[2] = f[2];
}

/*
 * Gather round the whole body at feet f, reaching r across, down below and
 * up above, in the shape set: a door shut round it is left out
 * (collide_gather_body), so a door closing on a body never holds it.
 */
static void gather_round(const Body *b, const float *f, float r, float below, float above)
{
    float c[3];

    upper(b, f, c);
    collide_gather_body(f[0] - b->radius - r, f[1] - below, f[2] - b->radius - r,
                        f[0] + b->radius + r, f[1] + b->height + above, f[2] + b->radius + r, c);
}

/*
 * The highest floor under the footprint at x, z, from top down to
 * bottom: the middle and FOOT_ROUND points round it. 1 and its height in *y.
 */
static int floor_under(const Body *b, float x, float z, float top, float bottom, float *y)
{
    float best;
    float r;
    int found;
    int k;

    if (!g_foot_ready) {
        g_foot_x[0] = 0.0f;
        g_foot_z[0] = 0.0f;
        for (k = 1; k < FOOT_POINTS; k++) {
            float a;

            a = (float)(k - 1) * (DF_TAU / (float)FOOT_ROUND);
            g_foot_x[k] = df_cos(a);
            g_foot_z[k] = df_sin(a);
        }
        g_foot_ready = 1;
    }
    r = b->radius * FOOT;
    found = 0;
    best = bottom;
    for (k = 0; k < FOOT_POINTS; k++) {
        float h;

        if (collide_floor(x + r * g_foot_x[k], z + r * g_foot_z[k], top, best, &h)) {
            best = h;
            found = 1;
        }
    }
    if (found) {
        *y = best;
    }
    return found;
}

/* 1 when the upper body at feet f is clear and a floor holds it within a step. */
static int free_at(const Body *b, const float *f, float *floor_y)
{
    float c[3];

    upper(b, f, c);
    return !collide_overlap(c)
        && floor_under(b, f[0], f[2], f[1] + b->step, f[1] - b->step, floor_y);
}

/*
 * The nearest free place: rings of points round the body, nearest first,
 * each at the feet's height and lifted (the constants above); the feet
 * then go onto the floor found there. Then the last place it stood.
 */
static int unstick(Body *b)
{
    float r;
    float floor_y;
    int ring;

    /* Free is the upper body clear and a floor under it: the shape a body stands in. */
    shape(b, 0);
    gather_round(b, b->feet, UNSTICK_SLACK, b->step + UNSTICK_SLACK, UNSTICK_SLACK);
    if (free_at(b, b->feet, &floor_y)) {
        return 1;
    }
    r = UNSTICK_FIRST;
    for (ring = 0; ring < UNSTICK_RINGS; ring++, r *= 2.0f) {
        int h;

        gather_round(b, b->feet, r + UNSTICK_SLACK, b->step + 2.0f * UNSTICK_SLACK, UNSTICK_ABOVE);
        for (h = 0; h < UNSTICK_LIFTS; h++) {
            int k;

            for (k = 0; k < UNSTICK_DIRS; k++) {
                float p[3];
                float a;

                a = (float)k * (DF_TAU / (float)UNSTICK_DIRS);
                p[0] = b->feet[0] + r * df_cos(a);
                p[1] = b->feet[1] + g_unstick_lift[h];
                p[2] = b->feet[2] + r * df_sin(a);
                if (free_at(b, p, &floor_y)) {
                    p[1] = floor_y;
                    if (free_at(b, p, &floor_y)) {
                        put(b->feet, p);
                        b->vy = 0.0f;
                        return 1;
                    }
                }
            }
        }
    }
    if (b->have_safe) {
        put(b->feet, b->safe);
        b->vy = 0.0f;
        return 1;
    }
    return 0;
}

/*
 * Fallen out of the place: back on the highest floor under where it
 * fell, or, with none, the last place it stood, or on top of it all.
 */
static void recover(Body *b)
{
    float miny;
    float maxy;
    float floor_y;

    collide_extent(&miny, &maxy);
    collide_gather(b->feet[0] - b->radius, miny - RECOVER_REACH, b->feet[2] - b->radius,
                   b->feet[0] + b->radius, maxy + RECOVER_REACH, b->feet[2] + b->radius);
    if (floor_under(b, b->feet[0], b->feet[2], maxy + RECOVER_REACH, miny - RECOVER_REACH, &floor_y)) {
        b->feet[1] = floor_y;
    } else if (b->have_safe) {
        put(b->feet, b->safe);
    } else {
        b->feet[1] = maxy;
    }
    b->vy = 0.0f;
    log_text(LOG_INFO, "body: fell out of the place, put back on the ground");
}

/*
 * Up or down to feet height y, the upper body swept so nothing above is
 * passed through. Returns 1 when it got all the way.
 */
static int rise_to(Body *b, float y)
{
    float c[3];
    float want;

    want = y - b->feet[1];
    if (df_absf(want) < NO_MOVE) {
        return 1;
    }
    upper(b, b->feet, c);
    collide_slide(c, 0.0f, want, 0.0f, 0);
    /* Sliding off a slope may move the body across: keep where it went. */
    b->feet[0] = c[0];
    b->feet[2] = c[2];
    b->feet[1] = c[1] - centre_up(b);
    return df_absf(b->feet[1] - y) < REACHED;
}

/* The push out of one circle (another's feet at ox, oz, radius orad, from oy up oh) the body meets. */
static void push_from(const Body *b, float ox, float oy, float oz, float orad, float oh, float *px, float *pz)
{
    float dx;
    float dz;
    float d2;
    float reach;
    float d;

    if (oy + oh <= b->feet[1] || oy >= b->feet[1] + b->height) {
        return;
    }
    reach = orad + b->radius;
    dx = b->feet[0] - ox;
    dz = b->feet[2] - oz;
    d2 = dx * dx + dz * dz;
    if (d2 >= reach * reach) {
        return;
    }
    d = df_sqrt(d2);
    if (d < SAME_SPOT) {
        /* Right on it: out along +x, any way will do. */
        *px += reach;
        return;
    }
    *px += dx / d * (reach - d);
    *pz += dz / d * (reach - d);
}

/*
 * The scene's solid entities (Entity.radius) the body meets, all but its
 * own, and the walker's body when this is not it: pushed out of round
 * them across the floor, the push swept through collide like any move so
 * it never goes into a wall. They are not models: collide does not see them.
 */
/* The pushes out of the solid entities of list[0..n-1], all but the body's own. */
static void push_from_list(const Body *b, const Entity *list, int n, float *px, float *pz)
{
    int i;

    for (i = 0; list && i < n; i++) {
        const Entity *e;

        e = &list[i];
        if (e == b->self || !entity_solid(e)) {
            continue;
        }
        push_from(b, e->x, e->y, e->z, e->radius, entity_height(e), px, pz);
    }
}

/* The near-gather's candidates: as many as stand round one body at once, and more walks everything. */
#define NEAR_CAP 128

static void push_off(Body *b, const Scene *scene)
{
    EntList lists[ENT_LISTS];
    const Entity *near_ents[NEAR_CAP];
    float px;
    float pz;
    float wx, wy, wz;
    int n;
    int i;

    px = 0.0f;
    pz = 0.0f;
    /*
     * The place's own, the game's ranges and those made while playing
     * (docs/entities.md, The registry): the ones near, by the grid, or all
     * of them when there is no grid to ask.
     */
    n = ent_near_solid(scene, b->feet[0], b->feet[2], b->radius, near_ents, NEAR_CAP);
    if (n >= 0) {
        for (i = 0; i < n; i++) {
            const Entity *e;

            e = near_ents[i];
            if (e != b->self && entity_solid(e)) {
                push_from(b, e->x, e->y, e->z, e->radius, entity_height(e), &px, &pz);
            }
        }
    } else {
        n = ent_lists(scene, lists, ENT_LISTS);
        for (i = 0; i < n; i++) {
            push_from_list(b, lists[i].first, lists[i].n, &px, &pz);
        }
    }
    if (b != walker_own_body() && walker_body(&wx, &wy, &wz)) {
        push_from(b, wx, wy, wz, walker_own_body()->radius, walker_own_body()->height, &px, &pz);
    }
    if (px != 0.0f || pz != 0.0f) {
        float c[3];

        upper(b, b->feet, c);
        collide_slide(c, px, 0.0f, pz, 0);
        b->feet[0] = c[0];
        b->feet[2] = c[2];
    }
}

void body_fly_step(Body *b, const Scene *scene, float dx, float dy, float dz)
{
    CollideHit hit;
    float c[3];
    float travel;
    float below;
    float above;

    if (!b || !scene || !collide_use(scene)) {
        return;
    }
    /* A new place, or another heap: the last clear point was the old one's. */
    if (b->scene != scene || b->epoch != mem_epoch()) {
        b->have_safe = 0;
    }
    b->scene = scene;
    b->epoch = mem_epoch();
    b->grounded = 0;
    b->landed = 0;
    b->want_unstick = 0;
    /* The whole body, feet to head: nothing is walked onto in flight. */
    shape(b, 1);
    travel = df_absf(dx) > df_absf(dz) ? df_absf(dx) : df_absf(dz);
    below = dy < 0.0f ? -dy : 0.0f;
    above = dy > 0.0f ? dy : 0.0f;
    gather_round(b, b->feet, travel + GATHER_SLACK, below + GATHER_SLACK, above + GATHER_SLACK);
    upper(b, b->feet, c);
    /*
     * If a caller restores a bad point, retain the last clear point rather
     * than searching for a floor on a different storey. Feet still where the
     * last step left them clear (the safe point itself, as every flyer's are
     * from one frame to the next) need no asking: going back there would
     * change nothing. The overlap test is each gathered triangle's closest
     * point, and a flyer asked it twice a frame.
     */
    if (b->have_safe && (b->feet[0] != b->safe[0] || b->feet[1] != b->safe[1] || b->feet[2] != b->safe[2])
        && collide_overlap(c)) {
        put(b->feet, b->safe);
        upper(b, b->feet, c);
        gather_round(b, b->feet, travel + GATHER_SLACK, below + GATHER_SLACK, above + GATHER_SLACK);
    }
    collide_slide(c, dx, dy, dz, &hit);
    b->hit_wall = (df_u8)hit.wall;
    put(b->wall_normal, hit.wall_normal);
    b->feet[0] = c[0];
    b->feet[1] = c[1] - centre_up(b);
    b->feet[2] = c[2];
    push_off(b, scene);
    upper(b, b->feet, c);
    if (!collide_overlap(c)) {
        put(b->safe, b->feet);
        b->have_safe = 1;
    }
}

void body_step(Body *b, const Scene *scene, float want_dx, float want_dz, float dt)
{
    CollideHit hit;
    float dy;
    float travel;
    float floor_y;
    float miny;
    float maxy;
    float before[3];
    float c[3];
    int air;

    if (!b || !scene || !collide_use(scene)) {
        return;
    }
    b->hit_wall = 0;
    /* A new place, or another heap: out of whatever it is caught in where it stands. */
    if (scene != b->scene || mem_epoch() != b->epoch) {
        b->scene = scene;
        b->epoch = mem_epoch();
        b->want_unstick = 1;
        b->have_safe = 0;
    }
    if (b->want_unstick) {
        b->want_unstick = 0;
        if (!unstick(b)) {
            log_text(LOG_WARN, "body: no free place near; it stays where it is");
        }
    }
    ease_eye(b, dt);
    if (dt > 0.0f) {
        b->vy -= b->gravity * dt;
        if (b->vy < -WALK_TERMINAL) {
            b->vy = -WALK_TERMINAL;
        }
    }
    dy = b->vy * dt;
    /*
     * One gather round everything this frame's moves can reach: across by
     * the move, down by a step and the fall, up by a step and the rise. It
     * reached 2 over the head before: a jump rose through ceilings and
     * roofs it never gathered, and a step up under a low ceiling put the
     * head through it.
     */
    travel = df_absf(want_dx) > df_absf(want_dz) ? df_absf(want_dx) : df_absf(want_dz);
    air = !b->grounded;
    shape(b, air);
    gather_round(b, b->feet, travel + GATHER_SLACK, b->step + (dy < 0.0f ? -dy : 0.0f) + GATHER_SLACK,
                 b->step + (dy > 0.0f ? dy : 0.0f) + GATHER_SLACK);

    /*
     * Across. On the ground the upper body meets walls, and what is under
     * a step it walks over. A slope it meets lifts it as it slides; that
     * lift is undone by sliding back down, so the feet do not go forward
     * at their own height into what lifted it (a ladder, a riser too
     * high). But a slope it can walk up (COLLIDE_FLOOR), steep enough to
     * meet the upper body before the feet, holds it up: when the slide
     * back down is stopped and there is a floor at the new place higher
     * than the feet were and within a step of them, it goes on up it, as
     * FALL.EXE walks up any face its probe spheres miss.
     * In the air the whole body slides, up a slope and all.
     */
    put(before, b->feet);
    if (want_dx != 0.0f || want_dz != 0.0f) {
        float y0;

        upper(b, b->feet, c);
        y0 = c[1];
        collide_slide(c, want_dx, 0.0f, want_dz, &hit);
        b->hit_wall = (df_u8)hit.wall;
        put(b->wall_normal, hit.wall_normal);
        if (air) {
            b->feet[1] = c[1] - centre_up(b);
        } else if (df_absf(c[1] - y0) > LIFTED) {
            collide_slide(c, 0.0f, y0 - c[1], 0.0f, 0);
            if (df_absf(c[1] - y0) > REACHED) {
                float up;

                if (floor_under(b, c[0], c[2], before[1] + b->step, before[1] + LIFTED, &up)) {
                    /* Up a slope: the feet where the slide down stopped; the floor below settles them. */
                    b->feet[1] = c[1] - centre_up(b);
                } else {
                    /* It could not get back down: it stays where it was. */
                    c[0] = before[0];
                    c[2] = before[2];
                }
            }
        }
        b->feet[0] = c[0];
        b->feet[2] = c[2];
    }

    push_off(b, scene);

    /*
     * Down: standing, the floor may be a step up or a step down; falling,
     * anywhere in this frame's fall. The highest under the footprint wins.
     */
    if (b->grounded) {
        if (floor_under(b, b->feet[0], b->feet[2], b->feet[1] + b->step, b->feet[1] - b->step, &floor_y)) {
            if (rise_to(b, floor_y)) {
                b->vy = 0.0f;
            } else if (floor_y > before[1]) {
                /*
                 * No room over the step for the head: stay off it, all of
                 * the feet. Their height too: the rise got part way, and
                 * left at it the body hung over the step and jittered.
                 */
                put(b->feet, before);
            }
        } else {
            /* Off an edge: the fall counts from here. */
            b->grounded = 0;
            b->top = b->feet[1];
        }
    }
    if (!b->grounded) {
        float rise;

        /*
         * A lift rising into the feet has passed them by up to this much
         * since the last frame, and it catches a body still going up more
         * slowly than it does. docs/collision.md, Lifts.
         */
        rise = mover_rise();
        if (dy <= rise
            && floor_under(b, b->feet[0], b->feet[2], b->feet[1] + LAND_WINDOW + rise,
                           b->feet[1] + dy - LAND_WINDOW, &floor_y)) {
            float speed;

            speed = -b->vy;
            /* Onto the floor with the upper body, which the floor it lands on never meets. */
            shape(b, 0);
            rise_to(b, floor_y);
            b->grounded = df_absf(b->feet[1] - floor_y) < REACHED;
            if (b->grounded) {
                b->vy = 0.0f;
                /* Landed: how fast, and from how high (body_landed, once). */
                b->landed = 1;
                b->land_speed = speed > 0.0f ? speed : 0.0f;
                b->land_height = b->top > b->feet[1] ? b->top - b->feet[1] : 0.0f;
                b->top = b->feet[1];
            }
        } else {
            /* Up or down in the air: the whole body, so its legs go into nothing either. */
            shape(b, 1);
            if (!rise_to(b, b->feet[1] + dy) && dy > 0.0f) {
                /* Stop rising at a ceiling. Keep gravity while sliding
                 * down a riser until a floor actually supports the feet. */
                b->vy = 0.0f;
            }
        }
        if (!b->grounded && b->feet[1] > b->top) {
            b->top = b->feet[1];
        }
    }

    collide_extent(&miny, &maxy);
    if (b->feet[1] < miny - FALL_OUT) {
        recover(b);
    }
    /* A floor under the middle, not just the footprint's edge: safe to come back to. */
    if (b->grounded
        && collide_floor(b->feet[0], b->feet[2], b->feet[1] + SAFE_WINDOW, b->feet[1] - SAFE_WINDOW, &floor_y)) {
        put(b->safe, b->feet);
        b->have_safe = 1;
        /* And what that floor is made of, for the game's footsteps. */
        b->surface = (df_u8)collide_floor_surface();
    }
}
