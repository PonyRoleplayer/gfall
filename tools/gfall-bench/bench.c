/*
 * A host benchmark of the game's frame (docs/game-performance-audit.md, A
 * second pass). Not built by make: tools/gfall-bench/build writes
 * build/gfall-bench and build/gfall-bench-trace from the game's host suite,
 * with this file's calls put into a copy of tests/check_world.c where the
 * game stands in Privateer's Hold and in Daggerfall's streets.
 *
 * bench_frames runs the app's own frame path (apps/gfall/main.c): the
 * rules, the world's step, the creatures, the HUD and pages, and what
 * draw_frame does for the game each frame (the entities' near-gather).
 * It prints each stage's mean and worst microseconds and the six worst
 * frames with the game minute they fell on. The run is the same every
 * time, so a spike's frame number can be given to the trace build, which
 * prints every function's time in that one frame:
 *
 *   BENCH_TRACE="hold, standing:26694" BENCH_STAGE=0 ./build/gfall-bench-trace
 *
 * BENCH_STAGE is 0 play_frame, 1 seam_world_step, 2 seam_creatures.
 * bench_rules also times game time passed in bulk (an hour, a rest's step;
 * a day; a week's journey), and BENCH_TRACE="time:hour" (or day, week)
 * traces the one pass. bench_fight wakes every creature of the hold after
 * the player; bench_pages puts each page up with the hand moving over it
 * (BENCH_TRACE="page:map:878" traces one frame); bench_rays times the use
 * key's cast, the wall ray and the line test round the camera.
 * BENCH_EVENTS=1 runs with the region events on (the tests turn them off).
 * Host microseconds; the 233 is taken as 50 to 100 times.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "engine/core/mem.h"
#include "engine/gfx/camera.h"
#include "engine/assets/level.h"
#include "engine/scene/ent.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/input/steer.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/combat/dungeon.h"
#include "engine/scene/interact.h"
#include "engine/scene/scene.h"

void seam_world_step(Camera *camera, float seconds);
void seam_creatures(const Camera *cam);
void seam_present(void);
Level *seam_level(void);
void play_draw(void);
/* Appended to the build's copy of play.c: the tests enter the hold without the frame that marks the game as in the world. */
void bench_world_on(void);
void trace_begin(void);
void trace_end(const char *label);
int quest_start(const char *name, int faction);
void quest_run(void);
void politics_round(df_u32 now, int write);
void state_pass_minutes(df_u32 minutes);

/* The frame's stages timed, the frame's length in seconds (20 a second, the 233's pace), and the worst frames kept a stage. */
enum { STAGE_PLAY, STAGE_WORLD, STAGE_CREATURES, STAGE_DRAW, STAGES };
#define FRAME_SECONDS 0.05f
#define SPIKES 6
/* A day's minutes and an hour's, to print a spike's time of day. */
#define DAY_MINUTES 1440u
#define HOUR_MINUTES 60u

static double g_spike[STAGES][SPIKES];
static unsigned g_spike_minute[STAGES][SPIKES];
static int g_spike_frame[STAGES][SPIKES];

static double now_us(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1.0e6 + (double)t.tv_nsec / 1.0e3;
}

/* A frame's time in a stage, kept if it is among the worst. */
static void spike(int stage, double us, int frame)
{
    int i;
    int j;

    for (i = 0; i < SPIKES; i++) {
        if (us > g_spike[stage][i]) {
            for (j = SPIKES - 1; j > i; j--) {
                g_spike[stage][j] = g_spike[stage][j - 1];
                g_spike_minute[stage][j] = g_spike_minute[stage][j - 1];
                g_spike_frame[stage][j] = g_spike_frame[stage][j - 1];
            }
            g_spike[stage][i] = us;
            g_spike_minute[stage][i] = (unsigned)game_state()->minutes;
            g_spike_frame[stage][i] = frame;
            return;
        }
    }
}

/* 1 when BENCH_TRACE names this run and this frame ("label:frame"). */
static int traced(const char *label, int frame)
{
    const char *want;
    const char *colon;

    want = getenv("BENCH_TRACE");
    colon = want ? strrchr(want, ':') : 0;
    return colon && (size_t)(colon - want) == strlen(label) && !strncmp(want, label, strlen(label)) && atoi(colon + 1) == frame;
}

/* frames of the game's frame at the camera, the walk key held if forward. */
void bench_frames(const char *label, Camera *cam, int frames, int forward)
{
    static const char *name[STAGES] = { "play_frame", "world_step", "creatures", "draw" };
    double sum[STAGES];
    double total;
    int stage_traced;
    int i;
    int k;

    bench_world_on();
    if (getenv("BENCH_EVENTS")) {
        Config c;

        c = *game_config();
        c.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS;
        config_set(&c);
    }
    stage_traced = getenv("BENCH_STAGE") ? atoi(getenv("BENCH_STAGE")) : STAGE_PLAY;
    memset(g_spike, 0, sizeof(g_spike));
    for (k = 0; k < STAGES; k++) {
        sum[k] = 0.0;
    }
    for (i = 0; i < frames; i++) {
        PlayIn in;
        double t[STAGES + 1];
        int trace;

        memset(&in, 0, sizeof(in));
        in.dt = FRAME_SECONDS;
        in.held[FORWARD] = (unsigned char)(forward != 0);
        /* Kept alive: a dying player runs the death's reel, not the game. */
        if (character_state()->health < character_state()->max_health) {
            character_state()->health = character_state()->max_health;
        }
        trace = traced(label, i);
        t[STAGE_PLAY] = now_us();
        if (trace && stage_traced == STAGE_PLAY) { trace_begin(); }
        play_frame(&in, cam, &seam_level()->scene);
        if (trace && stage_traced == STAGE_PLAY) { trace_end(label); }
        t[STAGE_WORLD] = now_us();
        if (!play_paused()) {
            if (trace && stage_traced == STAGE_WORLD) { trace_begin(); }
            seam_world_step(cam, in.dt);
            if (trace && stage_traced == STAGE_WORLD) { trace_end(label); }
        }
        t[STAGE_CREATURES] = now_us();
        if (!play_paused()) {
            if (trace && stage_traced == STAGE_CREATURES) { trace_begin(); }
            seam_creatures(cam);
            if (trace && stage_traced == STAGE_CREATURES) { trace_end(label); }
        }
        t[STAGE_DRAW] = now_us();
        seam_present();
        play_draw();
        t[STAGES] = now_us();
        /* As draw_frame does each frame: without it the entities' near-gather is never made and every step walks every entity. */
        ent_frame(&seam_level()->scene, cam);
        for (k = 0; k < STAGES; k++) {
            sum[k] += t[k + 1] - t[k];
            spike(k, t[k + 1] - t[k], i);
        }
    }
    total = 0.0;
    printf("BENCH %s, %d frames%s:", label, frames, play_paused() ? " (PAUSED: not the game's frame)" : "");
    for (k = 0; k < STAGES; k++) {
        printf("  %s %.2f", name[k], sum[k] / frames);
        total += sum[k];
    }
    printf("  total %.2f us a frame\n", total / frames);
    for (k = 0; k < STAGES; k++) {
        int j;

        printf("   worst %-10s", name[k]);
        for (j = 0; j < SPIKES; j++) {
            printf("  %.0f us at frame %d (%u:%02u)", g_spike[k][j], g_spike_frame[k][j],
                   (g_spike_minute[k][j] % DAY_MINUTES) / HOUR_MINUTES, g_spike_minute[k][j] % HOUR_MINUTES);
        }
        printf("\n");
    }
    fflush(stdout);
}

/*
 * The three rays a game asks of the place, each RAY_COUNT times round the camera (a ring of chest-high lines RAY_LENGTH long): the use key's cast (the
 * wall, then every usable and entity), the wall alone (interact_wall), and the line test (scene_line_blocked). Microseconds a ray.
 */
#define RAY_COUNT 2000
#define RAY_LENGTH 600.0f
#define RAY_CHEST 40.0f
#define RAY_RING 64

void bench_rays(const char *label, const Camera *cam)
{
    const Scene *scene;
    double t[4];
    float wall;
    int i;

    scene = &seam_level()->scene;
    t[0] = now_us();
    for (i = 0; i < RAY_COUNT; i++) {
        UseHit hit;
        float yaw = (float)(i % RAY_RING) * (DF_TAU / RAY_RING);

        interact_cast(scene, cam->x, cam->y - RAY_CHEST, cam->z, df_sin(yaw), 0.0f, df_cos(yaw), RAY_LENGTH, &hit);
    }
    t[1] = now_us();
    for (i = 0; i < RAY_COUNT; i++) {
        float yaw = (float)(i % RAY_RING) * (DF_TAU / RAY_RING);

        (void)interact_wall(scene, cam->x, cam->y - RAY_CHEST, cam->z, df_sin(yaw), 0.0f, df_cos(yaw), RAY_LENGTH, &wall);
    }
    t[2] = now_us();
    for (i = 0; i < RAY_COUNT; i++) {
        float yaw = (float)(i % RAY_RING) * (DF_TAU / RAY_RING);
        float from[3], to[3];

        from[0] = cam->x; from[1] = cam->y - RAY_CHEST; from[2] = cam->z;
        to[0] = from[0] + df_sin(yaw) * RAY_LENGTH; to[1] = from[1]; to[2] = from[2] + df_cos(yaw) * RAY_LENGTH;
        (void)scene_line_blocked(scene, from, to, 0.0f);
    }
    t[3] = now_us();
    printf("BENCH rays %s: use key's cast %.2f us, wall alone %.2f us, line test %.2f us\n", label,
           (t[1] - t[0]) / RAY_COUNT, (t[2] - t[1]) / RAY_COUNT, (t[3] - t[2]) / RAY_COUNT);
    fflush(stdout);
}

/* Every sleeper of the place woken and after the player, who stands and is kept alive: the creatures' frames at their busiest. */
/* How many of the place's creatures live, are awake, and stand within FIGHT_NEAR of the camera. */
#define FIGHT_NEAR 1024.0f
static void fight_count(const char *when, const Camera *cam)
{
    int i, live, awake, near;

    live = awake = near = 0;
    for (i = 0; i < dungeon_count(); i++) {
        const Entity *e = dungeon_entity(i);
        float dx, dz;

        if (!e->live || e->dead) { continue; }
        live++;
        awake += dungeon_awake(i) != 0;
        dx = e->x - cam->x; dz = e->z - cam->z;
        near += dx * dx + dz * dz < FIGHT_NEAR * FIGHT_NEAR;
    }
    printf("BENCH fight %s: %d creatures alive, %d awake, %d within %.0f\n", when, live, awake, near, FIGHT_NEAR);
}

/* A woken creature's patience: it hunts this long before it gives up (dungeon_put_back's give_up), the run's length and more. */
#define FIGHT_PATIENCE 100000

void bench_fight(const char *label, Camera *cam, int frames)
{
    int i;

    /* Each one awake and knowing where the player is, as one that saw the player: dungeon_put_back, the load's own way. */
    for (i = 0; i < dungeon_count(); i++) {
        if (dungeon_entity(i)->live && !dungeon_entity(i)->dead) {
            dungeon_put_back(i, dungeon_health(i), dungeon_max_health(i), 1, FIGHT_PATIENCE);
        }
    }
    fight_count("before", cam);
    bench_frames(label, cam, frames, 0);
    fight_count("after", cam);
}

/*
 * A page up instead of the world: its frames with the pointer going over it, the classic screen's 320 x 200 in POINTER_STEP pixel steps, as the
 * hand moves over the lists. Each frame is play_frame (the page's own) and its repaint (seam_present, play_draw). BENCH_TRACE="page:label:frame" traces one.
 */
#define PAGE_FRAMES 2000
#define CLASSIC_W 320
#define CLASSIC_H 200
#define POINTER_STEP 3
#define PAGE_SLOW_US 10.0

static void bench_page(const char *label, Camera *cam, int page, int map)
{
    char name[32];
    double sum;
    double worst;
    double slow;
    int worst_at;
    int slow_frames;
    int i;
    int at;

    sprintf(name, "page:%s", label);
    if (map ? !maps_open(0) : !possessions_open(page, 0)) {
        printf("BENCH page %s did not open\n", label);
        return;
    }
    sum = 0.0;
    worst = 0.0;
    worst_at = 0;
    slow = 0.0;
    slow_frames = 0;
    at = 0;
    for (i = 0; i < PAGE_FRAMES; i++) {
        PlayIn in;
        double t0;
        double d;
        int trace;

        memset(&in, 0, sizeof(in));
        in.dt = FRAME_SECONDS;
        in.on_picture = 1;
        at += POINTER_STEP;
        in.cx = at % CLASSIC_W;
        in.cy = (at / CLASSIC_W * POINTER_STEP * 7) % CLASSIC_H;
        trace = traced(name, i);
        t0 = now_us();
        if (trace) { trace_begin(); }
        play_frame(&in, cam, &seam_level()->scene);
        seam_present();
        play_draw();
        if (trace) { trace_end(name); }
        d = now_us() - t0;
        sum += d;
        if (i > 0 && d > worst) { worst = d; worst_at = i; }
        /* A frame past ten times the page's quiet frame: one that repainted or read something. */
        if (i > 0 && d > PAGE_SLOW_US) { slow += d; slow_frames++; }
    }
    printf("BENCH page %s, %d frames: %.2f us a frame (worst %.1f at frame %d; %d frames over %.0f us, %.1f us each)\n", label, PAGE_FRAMES,
           sum / PAGE_FRAMES, worst, worst_at, slow_frames, PAGE_SLOW_US, slow_frames ? slow / slow_frames : 0.0);
    fflush(stdout);
    if (map) { maps_close(); } else { possessions_close(); }
}

void bench_pages(Camera *cam)
{
    bench_page("inventory", cam, VIEW_INVENTORY, 0);
    bench_page("sheet", cam, VIEW_SHEET, 0);
    bench_page("spells", cam, VIEW_SPELLS, 0);
    bench_page("logbook", cam, VIEW_LOGBOOK, 0);
    bench_page("map", cam, 0, 1);
}

/* Game time passed at once: a rest's step is an hour, a journey days (journey.c), a sentence a day at a time. */
#define HOUR_PASS 60u
#define DAY_PASS 1440u
#define WEEK_PASS (7u * 1440u)
#define PASS_REPEATS 4

/* passes of minutes, the mean time a pass; traced once if BENCH_TRACE names it ("time:label"). */
static void bench_pass(const char *label, df_u32 minutes)
{
    char name[32];
    double t0;
    double t1;
    int i;
    int trace;

    sprintf(name, "time:%s", label);
    trace = getenv("BENCH_TRACE") && !strcmp(getenv("BENCH_TRACE"), name);
    t0 = now_us();
    for (i = 0; i < PASS_REPEATS; i++) {
        if (trace && i == 0) { trace_begin(); }
        state_pass_minutes(minutes);
        if (trace && i == 0) { trace_end(name); }
    }
    t1 = now_us();
    printf("BENCH %s passed (%u minutes): %.2f ms\n", label, (unsigned)minutes, (t1 - t0) / PASS_REPEATS / 1000.0);
    fflush(stdout);
}

/* The quest machine's frame with a quest running, and a politics round: neither shows in a short run's frames. */
#define BENCH_QUEST "M0C00Y14"
#define BENCH_QUEST_FACTION 41
#define BENCH_QUEST_RUNS 5000
#define BENCH_ROUNDS 60
#define NEW_GAME_ROUNDS 12

void bench_rules(void)
{
    double t0;
    double t1;
    int i;

    quest_start(BENCH_QUEST, BENCH_QUEST_FACTION);
    t0 = now_us();
    for (i = 0; i < BENCH_QUEST_RUNS; i++) {
        quest_run();
    }
    t1 = now_us();
    printf("BENCH quest_run %.3f us a frame with %s running\n", (t1 - t0) / BENCH_QUEST_RUNS, BENCH_QUEST);
    t0 = now_us();
    for (i = 0; i < BENCH_ROUNDS; i++) {
        politics_round((df_u32)game_state()->minutes, 0);
    }
    t1 = now_us();
    printf("BENCH politics_round %.1f us; a new game's %d rounds %.2f ms\n", (t1 - t0) / BENCH_ROUNDS,
           NEW_GAME_ROUNDS, (t1 - t0) / BENCH_ROUNDS * NEW_GAME_ROUNDS / 1000.0);
    fflush(stdout);
    bench_pass("hour", HOUR_PASS);
    bench_pass("day", DAY_PASS);
    bench_pass("week", WEEK_PASS);
}
