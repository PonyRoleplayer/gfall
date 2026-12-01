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
}
