/*
 * The engine's frame timed under wine with a glide2x.dll that draws
 * nothing (stubglide.c): the code is the target's (i686, pentium-mmx,
 * x87), so the relative cost of the stages is closer to the 233's than a
 * 64-bit host build's. Not built by make: tools/drawbench/build writes
 * build/drawbench/. The places: Privateer's Hold loaded whole (turned
 * round at its start, then at 48 of its flats) and streamed by block as
 * GFALL opens a dungeon; Daggerfall's castle (its start and its flats);
 * Daggerfall loaded whole and the streamed world at Daggerfall (their
 * start, then a grid of standpoints round it, the eye clear of every
 * model's box); the stream walked east 22 chunks and the castle streamed
 * by block walked across, each with its longest step a frame by name;
 * the streamed town again at 23:00, its lamps lit; each stream's first
 * view primed (gfx_prime), and the castle's and the town's loads by the
 * world's stages (world_load_times), timed as load. Each frame-profile stage (docs/profile.md) is summed,
 * with what the card was sent and the occlusion cells' counts. Beside
 * them: df_ifloord on the x87 at both precisions, the land's sampler,
 * the mixer, a 256 sprite's sharp copy, and every ARCH3D model parsed.
 *
 * Each place gets the far clip GFALL gives it (4096 a stream, the
 * engine's DF_FAR a place loaded whole, apps/gfall/main.c).
 *
 * Environment: BENCH_REPEAT=n turns n times; BENCH_OCC=0 turns occlusion
 * off, BENCH_REST=0 builds its cells every frame (docs/culling.md, When
 * occlusion does not pay); BENCH_CELLS=1 checksums the occlusion cells
 * after every frame, and every vertex the card is sent (stubglide.c's
 * stub_hash), for a change that must leave them to the bit (a pass whose
 * animation follows the real clock differs from run to run);
 * BENCH_FAR=units sets the far clip for all; BENCH_MESHES=1
 * parses every model (BENCH_MESH_RECORD=r one, many times); BENCH_SPRITE=1
 * stops after the sprite's copy; BENCH_SAMPLE=1 samples the main thread
 * about every millisecond into samples.txt, for names.py (the profile
 * build); BENCH_SAMPLE_US=n samples every n microseconds instead, spinning.
 * Host microseconds; the 233 is taken as 50 or more times.
 */
#include <windows.h>
#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/core/log.h"
#include "engine/core/prof.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/gfx.h"
#include "engine/platform/win32.h"
#include "engine/platform/fs.h"
#include "engine/scene/stream.h"
#include "engine/scene/scene.h"
#include "engine/ui/hud.h"
#include "engine/ui/build.h"
#include "engine/scene/walker.h"
#include "engine/scene/clock.h"
#include "engine/assets/level.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/places/terrain.h"
#include "game/dagger/places/dunstream.h"
#include "game/dagger/formats/bsa.h"
#include "engine/sound/mixer.h"
#include "engine/gfx/mip.h"
#include "game/dagger/formats/arch3d.h"
#include "game/dagger/tables/maindat.h"

/* Places listed (MAPDITEM and MAPPITEM rows), frames a turn round, frames before the sums start. */
#define MAX_ROWS 20000
#define TURN_FRAMES 720
#define WARM_FRAMES 60
/* The stream's and the creatures' budget a frame, as LEVELFALL gives when the spare time is unknown. */
#define STREAM_FALLBACK_MS 2.0f
/* GFALL's far clip for a streamed level, its dungeons by block among them (apps/gfall/main.c); a place loaded whole keeps DF_FAR. */
#define GAME_STREAM_FAR 4096.0f
static int g_far_forced;
/* The far clip as GFALL sets it for the place opening, unless BENCH_FAR forced one. */
static void game_far(int streamed)
{
    if (!g_far_forced) { gfx_set_far(streamed ? GAME_STREAM_FAR : DF_FAR); }
}
/* 23:00, the lamps lit (docs/daylight.md). */
#define NIGHT_MINUTE (23 * 60)
/* Daggerfall's region in the map files, and its castle's location id (docs/culling.md's interior case). */
#define DAGGERFALL_REGION 17
#define CASTLE_DAGGERFALL_LOCATION 50027
/* Sleep between calibration frames, so the profile's quarter second passes (prof.c). */
#define CALIBRATE_SLEEP_MS 1
#define CALIBRATE_FRAMES_MAX 100000

typedef void (*counts_fn)(unsigned *out);
static counts_fn g_counts;
/* The stub's hash of every vertex sent (stub_hash), summed a pass with BENCH_CELLS. */
typedef unsigned (*hash_fn)(void);
static hash_fn g_hash;
static df_u32 g_card_sum;

static void out(const char *s)
{
    DWORD n;
    int len = 0;
    while (s[len]) { len++; }
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, (DWORD)len, &n, 0);
}

/* No CRT: the engine's log_format, integers only. */
static void outf(const char *fmt, int a, int b, int c, int d)
{
    char line[256];
    log_format(line, (int)sizeof(line), fmt, a, b, c, d);
    out(line);
}

/* Each stage's sum and worst over the frames timed; the card's counts (stub_counts' eight). */
#define CARD_COUNTS 8
static double g_sum[PROF_STAGES], g_peak[PROF_STAGES];
static double g_occ_faces, g_occ_hidden, g_occ_hf, g_occ_resting;
static unsigned g_csum[CARD_COUNTS];

static void stage_reset(void)
{
    int i;
    for (i = 0; i < PROF_STAGES; i++) { g_sum[i] = 0.0; g_peak[i] = 0.0; }
    for (i = 0; i < CARD_COUNTS; i++) { g_csum[i] = 0; }
    g_occ_faces = 0.0;
    g_occ_hidden = 0.0;
    g_occ_hf = 0.0;
    g_occ_resting = 0.0;
}

/*
 * BENCH_CELLS=1: a checksum of the occlusion cells (sceneocc.c's sc_occ
 * and each cell's count of partial faces) after every frame, for a change
 * that must leave them to the bit (the scene layer's globals, read here).
 */
#define CELLS_W 50
#define CELLS_H 38
extern float sc_occ[CELLS_W * CELLS_H];
extern unsigned char sc_npart[CELLS_W * CELLS_H];
static int g_cells;
static df_u32 g_cell_sum;
static void cells_take(void)
{
    const df_u32 *w = (const df_u32 *)sc_occ;
    int i;
    for (i = 0; i < CELLS_W * CELLS_H; i++) {
        g_cell_sum = g_cell_sum * 1000003u + w[i];
        g_cell_sum = g_cell_sum * 31u + sc_npart[i];
    }
}

static void stage_take(void)
{
    if (g_cells) { cells_take(); }
    if (g_cells && g_hash) { g_card_sum = g_card_sum * 31u + g_hash(); }
    unsigned c[CARD_COUNTS];
    int i;
    for (i = 0; i < PROF_STAGES; i++) {
        float ms = prof_last_ms(i);
        g_sum[i] += ms;
        if (ms > g_peak[i]) { g_peak[i] = ms; }
    }
    {
        int fa, hi;
        int hf, rs;
        scene_occ_stats(&fa, &hi);
        scene_occ_pay(&hf, &rs);
        g_occ_faces += fa;
        g_occ_hidden += hi;
        g_occ_hf += hf;
        g_occ_resting += rs;
    }
    if (g_counts) {
        g_counts(c);
        for (i = 0; i < CARD_COUNTS; i++) { g_csum[i] += c[i]; }
    }
}

/* log_format's subset has no floats: microseconds as integers. */
static void stage_print_us(const char *label, int frames)
{
    char line[256];
    int i;
    out("== "); out(label); out(" ==\n");
    for (i = 0; i < PROF_STAGES; i++) {
        if (g_sum[i] <= 0.0) { continue; }
        log_format(line, (int)sizeof(line), "  %s: mean %d us, peak %d us\n", prof_name(i),
                   (int)(g_sum[i] * 1000.0 / frames), (int)(g_peak[i] * 1000.0));
        out(line);
    }
    log_format(line, (int)sizeof(line), "  card a frame: tris %d, polys %d (verts %d), lines %d\n",
               (int)(g_csum[0] / (unsigned)frames), (int)(g_csum[1] / (unsigned)frames),
               (int)(g_csum[2] / (unsigned)frames), (int)(g_csum[3] / (unsigned)frames));
    out(line);
    log_format(line, (int)sizeof(line), "  card a frame: downloads %d (%d bytes), states %d\n",
               (int)(g_csum[4] / (unsigned)frames), (int)(g_csum[5] / (unsigned)frames),
               (int)(g_csum[7] / (unsigned)frames), 0);
    out(line);
    if (g_cells) {
        log_format(line, (int)sizeof(line), "  cells checksum %x, card checksum %x\n", (int)g_cell_sum, (int)g_card_sum, 0, 0);
        out(line);
        g_cell_sum = 0;
        g_card_sum = 0;
    }
    log_format(line, (int)sizeof(line), "  occlusion a frame: faces %d, hidden %d (%d faces), resting %d%%\n",
               (int)(g_occ_faces / frames), (int)(g_occ_hidden / frames), (int)(g_occ_hf / frames),
               (int)(100.0 * g_occ_resting / frames));
    out(line);
}


/*
 * A sampling profiler: a second thread stops the main one about every
 * millisecond and keeps where it was and the return addresses up its frame
 * pointers (the profile build keeps them, -fno-omit-frame-pointer), with
 * the scene's number. They go to samples.txt for tools to name.
 */
#define SAMPLES 300000
#define SDEPTH 12
static DWORD g_samp[SAMPLES][SDEPTH + 1];
static volatile LONG g_nsamp;
static volatile int g_sampling, g_quit, g_scene;
static HANDLE g_main;

/* BENCH_SAMPLE_US under 1000: the sampler spins on the performance counter instead of sleeping. */
static int g_sample_us = 1000;
static void sample_wait(void)
{
    LARGE_INTEGER f, t0, t;
    if (g_sample_us >= 1000) { Sleep(1); return; }
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    do { QueryPerformanceCounter(&t); }
    while ((t.QuadPart - t0.QuadPart) * 1000000 < (LONGLONG)g_sample_us * f.QuadPart);
}

static DWORD WINAPI sampler(LPVOID p)
{
    CONTEXT c;
    (void)p;
    while (!g_quit) {
        sample_wait();
        if (!g_sampling || g_nsamp >= SAMPLES) { continue; }
        if (SuspendThread(g_main) == (DWORD)-1) { continue; }
        c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        if (GetThreadContext(g_main, &c)) {
            DWORD *row = g_samp[g_nsamp];
            DWORD ebp = c.Ebp, esp = c.Esp;
            int k;
            row[0] = (DWORD)g_scene;
            row[1] = c.Eip;
            for (k = 2; k <= SDEPTH; k++) { row[k] = 0; }
            for (k = 2; k <= SDEPTH; k++) {
                DWORD next;
                if (ebp < esp || ebp > esp + 0x100000u || (ebp & 3u)) { break; }
                row[k] = ((DWORD *)ebp)[1];
                next = ((DWORD *)ebp)[0];
                if (next <= ebp) { break; }
                ebp = next;
            }
            g_nsamp++;
        }
        ResumeThread(g_main);
    }
    return 0;
}

static void samples_write(void)
{
    HANDLE f = CreateFileA("samples.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    char line[16 * (SDEPTH + 2)];
    LONG i;
    int k, n;
    DWORD w;
    if (f == INVALID_HANDLE_VALUE) { return; }
    for (i = 0; i < g_nsamp; i++) {
        n = 0;
        for (k = 0; k <= SDEPTH; k++) {
            n += log_format(line + n, (int)sizeof(line) - n, k ? " %x" : "%x", (unsigned)g_samp[i][k]);
        }
        line[n++] = '\n';
        WriteFile(f, line, (DWORD)n, &w, 0);
    }
    CloseHandle(f);
}

static int env_int(const char *name, int dflt)
{
    char v[16];
    DWORD n = GetEnvironmentVariableA(name, v, sizeof(v));
    int r = 0, i;
    if (n == 0 || n >= sizeof(v)) { return dflt; }
    for (i = 0; v[i] >= '0' && v[i] <= '9'; i++) { r = r * 10 + (v[i] - '0'); }
    return i ? r : dflt;
}
static int g_repeat = 1;


typedef void (*step_fn)(Camera *cam);
static void stream_step(Camera *cam)
{
    wild_update(cam, gfx_stream_budget(STREAM_FALLBACK_MS));
}

/* A dungeon streamed by block, as GFALL opens one (travel.c, dunstream.c). */
static void dungeon_step(Camera *cam)
{
    dunstream_update(cam, gfx_stream_budget(STREAM_FALLBACK_MS));
}

static void spin(const char *label, Camera *cam, const Level *level, World *world, step_fn step)
{
    float x = cam->x, y = cam->y, z = cam->z, yaw0 = cam->yaw;
    int f;

    for (f = 0; f < WARM_FRAMES; f++) {
        if (step) { step(cam); }
        if (world) { world_creatures_step(world, cam, 0.0f, gfx_stream_budget(STREAM_FALLBACK_MS)); }
        gfx_frame(cam, level);
    }
    stage_reset();
    g_sampling = 1;
    for (f = 0; f < TURN_FRAMES * g_repeat; f++) {
        camera_set(cam, x, y, z, df_wrap_tau(yaw0 + DF_TAU * (float)(f % TURN_FRAMES) / (float)TURN_FRAMES), 0.0f);
        if (step) { step(cam); }
        if (world) { world_creatures_step(world, cam, 0.0f, gfx_stream_budget(STREAM_FALLBACK_MS)); }
        gfx_frame(cam, level);
        stage_take();
    }
    g_sampling = 0;
    g_scene++;
    stage_print_us(label, TURN_FRAMES * g_repeat);
}


/* Many standpoints round the start, each turned round in steps: the eye never inside a model's box. */
#define GRID_HALF 4
#define GRID_STEP 512.0f
#define GRID_TURN 36
#define GRID_CLEAR 48.0f
static int eye_clear(const Level *level, float x, float y, float z)
{
    int i;
    if (!level->scene.bounds) { return 1; }
    for (i = 0; i < level->scene.nmodels; i++) {
        const Bound *b = &level->scene.bounds[i];
        if (df_absf(x - b->cx) < b->ex + GRID_CLEAR && df_absf(y - b->cy) < b->ey + GRID_CLEAR
            && df_absf(z - b->cz) < b->ez + GRID_CLEAR) { return 0; }
    }
    return 1;
}

static void grid(const char *label, Camera *cam, const Level *level, World *world, step_fn step)
{
    float x0 = cam->x, y0 = cam->y, z0 = cam->z;
    int gx, gz, f, spots = 0, frames = 0;
    stage_reset();
    g_sampling = 1;
    for (gz = -GRID_HALF; gz <= GRID_HALF; gz++) {
        for (gx = -GRID_HALF; gx <= GRID_HALF; gx++) {
            float x = x0 + (float)gx * GRID_STEP, z = z0 + (float)gz * GRID_STEP;
            if (!eye_clear(level, x, y0, z)) { continue; }
            spots++;
            for (f = 0; f < GRID_TURN * g_repeat; f++) {
                camera_set(cam, x, y0, z, DF_TAU * (float)(f % GRID_TURN) / (float)GRID_TURN, 0.0f);
                if (step) { step(cam); }
                if (world) { world_creatures_step(world, cam, 0.0f, gfx_stream_budget(STREAM_FALLBACK_MS)); }
                gfx_frame(cam, level);
                if (f >= GRID_TURN / 4) { stage_take(); frames++; }
            }
        }
    }
    g_sampling = 0;
    g_scene++;
    outf("%d standpoints\n", spots, 0, 0, 0);
    if (frames) { stage_print_us(label, frames); }
    camera_set(cam, x0, y0, z0, 0.0f, 0.0f);
}

/*
 * Indoors, standpoints at the place's flats (a torch, a prop, a chair:
 * each stands in a room; an RDB flat's point is its centre, about eye
 * height), spread evenly over them, each turned round in steps.
 */
#define FLAT_SPOTS 48
static void flats(const char *label, Camera *cam, const Level *level, World *world)
{
    int k, f, spots = 0, frames = 0, n = level->scene.nsprites;
    stage_reset();
    g_sampling = 1;
    for (k = 0; k < FLAT_SPOTS && n > 0; k++) {
        const Flat *fl = &level->scene.sprites[(int)((long)k * n / FLAT_SPOTS)];
        spots++;
        for (f = 0; f < GRID_TURN * g_repeat; f++) {
            camera_set(cam, fl->x, fl->y, fl->z, DF_TAU * (float)(f % GRID_TURN) / (float)GRID_TURN, 0.0f);
            if (world) { world_creatures_step(world, cam, 0.0f, gfx_stream_budget(STREAM_FALLBACK_MS)); }
            gfx_frame(cam, level);
            if (f >= GRID_TURN / 4) { stage_take(); frames++; }
        }
    }
    g_sampling = 0;
    g_scene++;
    outf("%d standpoints\n", spots, 0, 0, 0);
    if (frames) { stage_print_us(label, frames); }
}


/*
 * The stream walked east over the land at a horse's pace, the eye on the
 * ground: each frame's wild_update timed, and the stream's longest single
 * step a frame (stream_worst) kept by its step. A step is what a frame can
 * overrun its budget by; on the 233, 50 or more times these.
 */
#define WALK_FRAMES 3000
#define WALK_PACE 30.0f
#define WALK_STEPS 16
/* A step longer than this, host, would overrun the 233's 2 ms budget at 50 times (40 us). */
#define WALK_OVER_US 40
static const char *g_step_name[WALK_STEPS] = {
    "start", "land", "list", "meshes", "block", "tiles", "near", "far", "rest", "flora",
    "hold flats", "pictures", "flats", "doors", "?", "?"
};
static void walk(const char *label, Camera *cam, const Level *level)
{
    double upd_sum = 0.0, upd_peak = 0.0, step_peak[WALK_STEPS];
    int step_over[WALK_STEPS], step_seen[WALK_STEPS];
    float x = cam->x, z = cam->z, y = cam->y;
    int f, k;
    char line[160];

    for (k = 0; k < WALK_STEPS; k++) { step_peak[k] = 0.0; step_over[k] = 0; step_seen[k] = 0; }
    stage_reset();
    g_sampling = 1;
    for (f = 0; f < WALK_FRAMES * g_repeat; f++) {
        double wx, wz, us;
        float ground, worst;
        int step;
        df_u32 t0;

        x += WALK_PACE;
        stream_world(x, z, &wx, &wz);
        if (wild_tile(wx, wz, &ground) >= 0) { y = ground + WALK_EYE; }
        camera_set(cam, x, y, z, DF_TAU * 0.25f, 0.0f);
        t0 = prof_now();
        wild_update(cam, gfx_stream_budget(STREAM_FALLBACK_MS));
        us = (double)(prof_now() - t0) * 1000.0 / (double)prof_per_ms();
        upd_sum += us;
        if (us > upd_peak) { upd_peak = us; }
        stream_worst(&worst, &step);
        if (step >= 0 && step < WALK_STEPS && worst > 0.0f) {
            step_seen[step]++;
            if (worst * 1000.0f > step_peak[step]) { step_peak[step] = worst * 1000.0f; }
            if (worst * 1000.0f > (float)WALK_OVER_US) { step_over[step]++; }
        }
        x = cam->x;
        z = cam->z;
        gfx_frame(cam, level);
        stage_take();
    }
    g_sampling = 0;
    g_scene++;
    stage_print_us(label, WALK_FRAMES * g_repeat);
    log_format(line, (int)sizeof(line), "  wild_update: mean %d us, peak %d us\n",
               (int)(upd_sum / (WALK_FRAMES * g_repeat)), (int)upd_peak, 0, 0);
    out(line);
    for (k = 0; k < WALK_STEPS; k++) {
        if (!step_seen[k]) { continue; }
        out("  step ");
        out(g_step_name[k]);
        log_format(line, (int)sizeof(line), ": worst of %d frames, peak %d us, %d over %d us\n",
                   step_seen[k], (int)step_peak[k], step_over[k], WALK_OVER_US);
        out(line);
    }
}

/*
 * df_ifloord on the x87 itself, at the precision Windows leaves (53 bits)
 * and at 64: against the cast and a step down, over a sweep of world
 * coordinates and their neighbours a hair either side of each integer.
 */
#define FLOOR_SWEEP 200000
static void floor_check(void)
{
    static const unsigned short cw[2] = { 0x027f, 0x037f };
    unsigned short was;
    int p, k, bad = 0;

    __asm__ __volatile__("fnstcw %0" : "=m"(was));
    for (p = 0; p < 2; p++) {
        __asm__ __volatile__("fldcw %0" : : "m"(cw[p]));
        for (k = 0; k < FLOOR_SWEEP; k++) {
            double base = ((double)k - (double)(FLOOR_SWEEP / 2)) * 163.84;
            double v[3];
            int j;
            v[0] = base;
            v[1] = (double)(long)base - 1.0e-9;
            v[2] = (double)(long)base + 0.5;
            for (j = 0; j < 3; j++) {
                int want = (int)v[j];
                if ((double)want > v[j]) { want--; }
                bad += df_ifloord(v[j]) != want;
            }
        }
    }
    __asm__ __volatile__("fldcw %0" : : "m"(was));
    outf("df_ifloord on the x87: %d of %d differ from the cast's floor\n", bad, 2 * 3 * FLOOR_SWEEP, 0, 0);
}

/* The land's sampler alone: terrain_natural over a sweep east of Daggerfall, microseconds a sample. */
#define LAND_SAMPLES 200000
#define LAND_STEP 61.0
static void land_check(void)
{
    double x0 = 6800000.0, z0 = 9100000.0, sum = 0.0;
    df_u32 t0;
    int k;

    t0 = prof_now();
    for (k = 0; k < LAND_SAMPLES; k++) {
        sum += terrain_natural(x0 + (double)(k % 700) * LAND_STEP, z0 + (double)(k / 700) * LAND_STEP);
    }
    outf("terrain_natural: %d ns a sample (sum %d)\n",
         (int)((double)(prof_now() - t0) * 1.0e6 / prof_per_ms() / LAND_SAMPLES), (int)sum, 0, 0);
}

/*
 * ARCH3D.BSA's models parsed one after another, as the stream's meshes
 * step parses a town's (arch3d_load): the time a model and the worst,
 * with the sampler on (a scene of its own). Each batch in a temp heap.
 */
#define MESH_BATCH 200
static void mesh_check(void)
{
    Bsa *bsa;
    int n, i, done = 0, worst_i = -1;
    double sum = 0.0, worst = 0.0;
    char line[160];

    bsa = bsa_open("ARCH3D.BSA");
    if (!bsa) { out("ARCH3D.BSA did not open\n"); return; }
    n = bsa_count(bsa);
    g_sampling = 1;
    /* BENCH_MESH_RECORD=r: that record alone, MESH_BATCH times over. */
    if (env_int("BENCH_MESH_RECORD", -1) >= 0 && env_int("BENCH_MESH_RECORD", -1) < n) {
        int r = env_int("BENCH_MESH_RECORD", -1), k;
        const BsaRec *rec = bsa_at(bsa, r);
        df_u8 *bytes = rec ? bsa_read(bsa, rec) : 0;
        for (k = 0; bytes && k < MESH_BATCH * g_repeat; k++) {
            df_u32 t0;
            double us;
            if (!mem_temp_begin()) { break; }
            t0 = prof_now();
            (void)arch3d_load(bytes, rec->size, rec->id);
            us = (double)(prof_now() - t0) * 1000.0 / prof_per_ms();
            sum += us;
            done++;
            if (us > worst) { worst = us; worst_i = r; }
            mem_temp_end();
        }
        n = 0;
    }
    for (i = 0; i < n; i += MESH_BATCH) {
        int k;
        if (!mem_temp_begin()) { break; }
        for (k = i; k < n && k < i + MESH_BATCH; k++) {
            const BsaRec *rec = bsa_at(bsa, k);
            df_u8 *bytes;
            df_u32 t0;
            double us;
            if (!rec) { continue; }
            bytes = bsa_read(bsa, rec);
            if (!bytes) { continue; }
            t0 = prof_now();
            (void)arch3d_load(bytes, rec->size, rec->id);
            us = (double)(prof_now() - t0) * 1000.0 / prof_per_ms();
            sum += us;
            done++;
            if (us > worst) { worst = us; worst_i = k; }
        }
        mem_temp_end();
    }
    g_sampling = 0;
    g_scene++;
    bsa_close(bsa);
    log_format(line, (int)sizeof(line), "== meshes ==\n  %d models, mean %d us, worst %d us (record %d)\n",
               done, done ? (int)(sum / done) : 0, (int)worst, worst_i);
    out(line);
}

/*
 * The mixer a frame: 16 voices (the engine's) looping into a 20th of a
 * second at 11025 a second (the card's rate, Daggerfall's clips' own),
 * half at that rate (the MMX loop), half stepped (the C loop), with MMX
 * on and off.
 */
#define MIX_VOICES 16
#define MIX_RATE 11025
#define MIX_FRAMES (MIX_RATE / 20)
#define MIX_CLIP 8192
#define MIX_RUNS 2000
static void mix_check(void)
{
    static signed char clip[MIX_CLIP];
    static df_i16 buf[MIX_FRAMES * 2];
    MixVoice v[MIX_VOICES];
    int mmx, k, r;
    char line[160];

    for (k = 0; k < MIX_CLIP; k++) { clip[k] = (signed char)((k * 37) & 0x7f); }
    for (mmx = 1; mmx >= 0; mmx--) {
        df_u32 t0;
        mix_set_mmx(mmx);
        for (k = 0; k < MIX_VOICES; k++) {
            v[k].data = clip; v[k].frames = MIX_CLIP; v[k].pos = (df_u32)(k * 97); v[k].frac = 0;
            v[k].step = (k & 1) ? MIX_ONE : MIX_ONE / 2u; v[k].gl = 12000; v[k].gr = 9000; v[k].loop = 1; v[k].on = 1;
        }
        t0 = prof_now();
        for (r = 0; r < MIX_RUNS; r++) {
            mix_clear(buf, MIX_FRAMES);
            for (k = 0; k < MIX_VOICES; k++) { mix_voice(&v[k], buf, MIX_FRAMES); }
        }
        log_format(line, (int)sizeof(line), "mixer, MMX %d (has %d): %d us a frame of 16 voices\n", mmx, mix_has_mmx(),
                   (int)((double)(prof_now() - t0) * 1000.0 / prof_per_ms() / MIX_RUNS), 0);
        out(line);
    }
    mix_set_mmx(1);
}

/*
 * A 256 sprite's sharp copy made as the residency makes it in the frame
 * (mip_build's cutout top, docs/streaming.md): an oval of colours on
 * clear ground, the way a creature's frame is padded, microseconds a
 * copy. BENCH_SPRITE=1 runs it on its own, sampled (a scene of its own).
 */
#define SPRITE_SIDE 256
#define SPRITE_RUNS 400
static void sprite_check(void)
{
    static df_u8 pic[SPRITE_SIDE * SPRITE_SIDE];
    static df_u8 outbuf[SPRITE_SIDE * SPRITE_SIDE * 2];
    static df_u8 pal[3][256];
    df_u32 t0, sum = 0;
    int x, y, k;
    char line[120];

    for (k = 0; k < 256; k++) { pal[0][k] = (df_u8)k; pal[1][k] = (df_u8)(255 - k); pal[2][k] = (df_u8)(k * 3); }
    for (y = 0; y < SPRITE_SIDE; y++) {
        for (x = 0; x < SPRITE_SIDE; x++) {
            int dx = x - SPRITE_SIDE / 2, dy = y - SPRITE_SIDE / 2;
            /* An oval a third of the square wide and four fifths tall. */
            int in = dx * dx * 9 + dy * dy * 25 / 16 < (SPRITE_SIDE / 2) * (SPRITE_SIDE / 2);
            pic[y * SPRITE_SIDE + x] = in ? (df_u8)(1 + ((x * 7 + y * 13) % 255)) : 0;
        }
    }
    g_sampling = 1;
    t0 = prof_now();
    for (k = 0; k < SPRITE_RUNS * g_repeat; k++) {
        sum += mip_build(pic, SPRITE_SIDE, 1, 0, 0, pal[0], pal[1], pal[2], outbuf);
    }
    g_sampling = 0;
    g_scene++;
    log_format(line, (int)sizeof(line), "sprite's sharp copy (256, cutout): %d us (bytes %d)\n",
               (int)((double)(prof_now() - t0) * 1000.0 / prof_per_ms() / (SPRITE_RUNS * g_repeat)),
               (int)(sum / (df_u32)(SPRITE_RUNS * g_repeat)), 0, 0);
    out(line);
}

/*
 * A dungeon streamed by block, walked: the castle opened as GFALL opens
 * a dungeon, the camera across its blocks in a line at a walk (through
 * its walls: only the loading is asked), each frame's dunstream_update
 * timed and the stream's longest step a frame kept by its step's name
 * (dunstream.c's steps).
 */
#define DUNGEON_WALK_FRAMES 1500
#define STUTTER_MS 5.0f
#define DUNGEON_WALK_PACE 12.0f
static const char *g_dun_step_name[WALK_STEPS] = {
    "start", "block", "models", "hold", "pictures", "flats", "doors", "foes", "water",
    "?", "?", "?", "?", "?", "?", "?"
};
static void dungeon_walk(const char *label, Camera *cam, const Level *level)
{
    double upd_sum = 0.0, upd_peak = 0.0, step_peak[WALK_STEPS];
    int step_over[WALK_STEPS], step_seen[WALK_STEPS];
    float x = cam->x, y = cam->y, z = cam->z;
    int f, k;
    char line[160];

    for (k = 0; k < WALK_STEPS; k++) { step_peak[k] = 0.0; step_over[k] = 0; step_seen[k] = 0; }
    stage_reset();
    g_sampling = 1;
    for (f = 0; f < DUNGEON_WALK_FRAMES * g_repeat; f++) {
        float worst;
        int step;
        df_u32 t0;
        double us;

        /* Out along x, then back along z: across the castle's blocks. */
        if ((f / DUNGEON_WALK_FRAMES) % 2 == 0) { x += DUNGEON_WALK_PACE; } else { z += DUNGEON_WALK_PACE; }
        camera_set(cam, x, y, z, 0.0f, 0.0f);
        t0 = prof_now();
        dunstream_update(cam, gfx_stream_budget(STREAM_FALLBACK_MS));
        us = (double)(prof_now() - t0) * 1000.0 / prof_per_ms();
        upd_sum += us;
        if (us > upd_peak) { upd_peak = us; }
        stream_worst(&worst, &step);
        if (step >= 0 && step < WALK_STEPS && worst > 0.0f) {
            step_seen[step]++;
            if (worst * 1000.0f > step_peak[step]) { step_peak[step] = worst * 1000.0f; }
            if (worst * 1000.0f > (float)WALK_OVER_US) { step_over[step]++; }
        }
        x = cam->x;
        z = cam->z;
        gfx_frame(cam, level);
        stage_take();
        /* A frame past STUTTER_MS of stream named, with what the stream was doing. */
        if (prof_last_ms(PROF_STREAM) > STUTTER_MS) {
            log_format(line, (int)sizeof(line), "  frame %d: stream %d us (update %d us, step %d)\n", f,
                       (int)(prof_last_ms(PROF_STREAM) * 1000.0f), (int)us, step);
            out(line);
        }
    }
    g_sampling = 0;
    g_scene++;
    stage_print_us(label, DUNGEON_WALK_FRAMES * g_repeat);
    log_format(line, (int)sizeof(line), "  dunstream_update: mean %d us, peak %d us\n",
               (int)(upd_sum / (DUNGEON_WALK_FRAMES * g_repeat)), (int)upd_peak, 0, 0);
    out(line);
    for (k = 0; k < WALK_STEPS; k++) {
        if (!step_seen[k]) { continue; }
        out("  step ");
        out(g_dun_step_name[k]);
        log_format(line, (int)sizeof(line), ": worst of %d frames, peak %d us, %d over %d us\n",
                   step_seen[k], (int)step_peak[k], step_over[k], WALK_OVER_US);
        out(line);
    }
}

/* A place's first view primed (gfx_prime: its sharp copies before the first frame), timed: load time, behind the loading screen. */
static void prime_timed(const char *label, const Level *level, const Camera *cam)
{
    char line[160];
    df_u32 t0 = prof_now();

    gfx_prime(level, cam);
    log_format(line, (int)sizeof(line), "%s: gfx_prime %d us\n", label,
               prof_per_ms() ? (int)((double)(prof_now() - t0) * 1000.0 / prof_per_ms()) : -1, 0, 0);
    out(line);
}

/* A place's load by the world's stages (world_load_times, cycles), in microseconds: behind the loading screen, but the 233 waits it out. */
static void load_times(const char *label, df_u32 whole)
{
    WorldLoadTimes w;
    char line[200];
    double k;

    if (!prof_per_ms()) { return; }
    k = 1000.0 / (double)prof_per_ms();
    world_load_times(&w);
    log_format(line, (int)sizeof(line), "%s load: %d us; blocks %d, pictures %d", label,
               (int)(whole * k), (int)(w.blocks * k), (int)(w.pictures * k));
    out(line);
    log_format(line, (int)sizeof(line), ", creatures %d, water %d, doors %d, rest %d\n",
               (int)(w.creatures * k), (int)(w.water * k), (int)(w.doors * k), (int)(w.rest * k));
    out(line);
}

static int find_row(DunRef *rows, int n, const char *name, int outdoor, int region)
{
    int i, k;
    for (i = 0; i < n; i++) {
        if (rows[i].outdoor != outdoor || rows[i].region != region) { continue; }
        for (k = 0; name[k] && rows[i].name[k] == name[k]; k++) {}
        if (!name[k] && !rows[i].name[k]) { return i; }
    }
    return -1;
}

static int bench_main(void *instance)
{
    DunRef *rows;
    int nin, nout, row;
    Dungeon dun;
    World *world;
    Level level;
    Camera cam;
    float x, y, z, yaw, pitch;
    HMODULE stub;

    mem_init();
    g_repeat = env_int("BENCH_REPEAT", 1);
    g_cells = env_int("BENCH_CELLS", 0);
    scene_set_occlude(env_int("BENCH_OCC", 1));
    scene_set_occlude_rest(env_int("BENCH_REST", 1));
    /*
     * GFALL turns the position corner off (apps/gfall/main.c); the build
     * stamp goes too, since under a headless wine the Terminal strike does
     * not rasterize and the engine's fallback face is not what a 233 draws.
     */
    hud_set(0);
    build_set_draw(0);
    /* BENCH_FAR=units: the far clip (LEVELFALL's 8192, the game's 1400 default). */
    if (env_int("BENCH_FAR", 0) > 0) { gfx_set_far((float)env_int("BENCH_FAR", 0)); g_far_forced = 1; }
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main, 0, FALSE, DUPLICATE_SAME_ACCESS);
    g_sample_us = env_int("BENCH_SAMPLE_US", 1000);
    if (env_int("BENCH_SAMPLE", 0)) { CreateThread(0, 0, sampler, 0, 0, 0); }
    /* No window under a headless wine: the root beside the program, as win_startup finds it. */
    {
        char root[260];
        DWORD len = GetModuleFileNameA(0, root, (DWORD)sizeof(root) - (DWORD)sizeof("ARENA2"));
        while (len > 0 && root[len - 1] != '\\' && root[len - 1] != '/') { len--; }
        df_copy(root + len, "ARENA2", 260 - (int)len);
        fs_set_root(root);
        out(root); out("\n");
    }
    /* The tables' start (docs/data.md): cooked on the first run, read after; timed by the performance counter, the profile's clock not yet calibrated. */
    {
        LARGE_INTEGER f, t0, t1;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&t0);
        if (!maindat_start()) { out("maindat failed\n"); }
        QueryPerformanceCounter(&t1);
        outf("maindat_start: %d us\n", (int)((t1.QuadPart - t0.QuadPart) * 1000000 / f.QuadPart), 0, 0, 0);
    }
    if (!gfx_startup(0)) { out("gfx_startup: "); out(gfx_error()); out("\n"); return 1; }
    stub = GetModuleHandleA("glide2x.dll");
    g_counts = stub ? (counts_fn)(void *)GetProcAddress(stub, "stub_counts") : 0;
    g_hash = stub ? (hash_fn)(void *)GetProcAddress(stub, "stub_hash") : 0;
    outf("cycles a ms %d\n", (int)prof_per_ms(), 0, 0, 0);
    floor_check();

    /* Privateer's Hold. */
    if (mem_temp_begin()) {
        world = world_load();
        game_far(0);
        if (world) {
            world_as_level(world, &level);
            if (gfx_prepare(&level)) {
                world_start(world, &x, &y, &z, &yaw, &pitch);
                camera_set(&cam, x, y, z, yaw, 0.0f);
                world_creatures_step(world, &cam, 0.0f, 0.0f);
                gfx_prime(&level, &cam);
                /* The profile calibrates its clock over a quarter second of frames first. */
                {
                    int k;
                    for (k = 0; k < CALIBRATE_FRAMES_MAX && prof_per_ms() == 0; k++) { gfx_frame(&cam, &level); Sleep(CALIBRATE_SLEEP_MS); }
                }
                outf("cycles a ms %d\n", (int)prof_per_ms(), 0, 0, 0);
                spin("hold", &cam, &level, world, 0);
                flats("hold, standpoints", &cam, &level, world);
            }
        } else { out("hold failed\n"); }
        texture_cache_clear();
        mem_temp_end();
    }

    /* The hold again, streamed by block as the game opens a dungeon. */
    if (mem_temp_begin()) {
        game_far(1);
        if (dungeon_load(&dun) && dunstream_open(&dun, &level, &x, &y, &z, &yaw, &pitch) && gfx_prepare(&level)) {
            camera_set(&cam, x, y, z, yaw, 0.0f);
            dunstream_fill(&cam);
            prime_timed("hold, streamed", &level, &cam);
            spin("hold, streamed", &cam, &level, 0, dungeon_step);
        } else { out("hold, streamed, failed\n"); }
        dunstream_close();
        texture_cache_clear();
        mem_temp_end();
    }
    /* After the hold: the profile's clock has calibrated. */
    land_check();
    mix_check();
    sprite_check();
    if (env_int("BENCH_SPRITE", 0)) { g_quit = 1; samples_write(); return 0; }
    if (env_int("BENCH_MESHES", 0)) { mesh_check(); }
    rows = (DunRef *)mem_alloc((df_u32)MAX_ROWS * (df_u32)sizeof(DunRef));
    nin = 0; nout = 0;
    if (rows && mem_temp_begin()) {
        nin = dungeon_list(rows, MAX_ROWS);
        if (nin < 0 || nin > MAX_ROWS) { nin = 0; }
        nout = exterior_list(rows + nin, MAX_ROWS - nin);
        if (nout < 0 || nin + nout > MAX_ROWS) { nout = 0; }
        texture_cache_clear();
        mem_temp_end();
    }
    row = rows ? find_row(rows, nin + nout, "Daggerfall", 1, DAGGERFALL_REGION) : -1;
    outf("rows %d, Daggerfall at %d\n", nin + nout, row, 0, 0);

    /* Daggerfall's castle, inside. */
    {
        int i, castle = -1;
        for (i = 0; rows && i < nin; i++) {
            if (rows[i].location_id == CASTLE_DAGGERFALL_LOCATION) { castle = i; }
        }
        if (castle >= 0 && mem_temp_begin()) {
            df_u32 t_load = prof_now();
            game_far(0);
            if (dungeon_load_at(rows[castle].region, rows[castle].index, &dun) && (world = world_load_dungeon(&dun)) != 0) {
                load_times("castle", prof_now() - t_load);
                world_as_level(world, &level);
                if (gfx_prepare(&level)) {
                    world_start(world, &x, &y, &z, &yaw, &pitch);
                    camera_set(&cam, x, y, z, yaw, 0.0f);
                    world_creatures_step(world, &cam, 0.0f, 0.0f);
                    gfx_prime(&level, &cam);
                    spin("castle", &cam, &level, world, 0);
                    flats("castle, standpoints", &cam, &level, world);
                }
            } else { out("castle failed\n"); }
            texture_cache_clear();
            mem_temp_end();
        }
        /* The castle again, streamed by block and walked across. */
        if (castle >= 0 && mem_temp_begin()) {
            game_far(1);
            if (dungeon_load_at(rows[castle].region, rows[castle].index, &dun)
                && dunstream_open(&dun, &level, &x, &y, &z, &yaw, &pitch) && gfx_prepare(&level)) {
                camera_set(&cam, x, y, z, yaw, 0.0f);
                dunstream_fill(&cam);
                prime_timed("castle, streamed", &level, &cam);
                dungeon_walk("castle, streamed, walked", &cam, &level);
            } else { out("castle, streamed, failed\n"); }
            dunstream_close();
            texture_cache_clear();
            mem_temp_end();
        }
    }

    /* Daggerfall loaded whole. */
    if (row >= 0 && mem_temp_begin()) {
        df_u32 t_load = prof_now();
        game_far(0);
        if (exterior_load_at(rows[row].region, rows[row].index, &dun) && (world = world_load_dungeon(&dun)) != 0) {
            load_times("Daggerfall whole", prof_now() - t_load);
            world_as_level(world, &level);
            if (gfx_prepare(&level)) {
                world_start(world, &x, &y, &z, &yaw, &pitch);
                camera_set(&cam, x, y, z, yaw, 0.0f);
                world_creatures_step(world, &cam, 0.0f, 0.0f);
                gfx_prime(&level, &cam);
                spin("Daggerfall whole", &cam, &level, world, 0);
                grid("Daggerfall whole, standpoints", &cam, &level, world, 0);
            }
        } else { out("Daggerfall failed: "); out(dungeon_error()); out(" / "); out(world_error()); out("\n"); }
        texture_cache_clear();
        mem_temp_end();
    }

    /* The streamed world at Daggerfall. */
    if (row >= 0 && worldmap_open()) {
        double start_wx = 0.0, start_wz = 0.0;
        int px, py;
        if (worldmap_pixel_of(rows[row].region, rows[row].index, &px, &py) && mem_temp_begin()) {
            int radius;
            game_far(1);
            radius = travel_radius(gfx_far());
            if (wild_open(px, py, radius, &level, &x, &y, &z) && gfx_prepare(&level)) {
                camera_set(&cam, x, y, z, 0.0f, 0.0f);
                stream_set_radius(radius);
                wild_fill(&cam);
                prime_timed("stream at Daggerfall", &level, &cam);
                spin("stream at Daggerfall", &cam, &level, 0, stream_step);
                grid("stream at Daggerfall, standpoints", &cam, &level, 0, stream_step);
                /* Where the start is in the world, for the way back after the walk moves the origin. */
                stream_world(x, z, &start_wx, &start_wz);
                walk("stream walked east", &cam, &level);
                /* Back at Daggerfall at night: the lamps lit, the stream's lights walked by its slots (docs/lighting.md). */
                {
                    float lx, lz;
                    clock_set_minute(NIGHT_MINUTE);
                    stream_local(start_wx, start_wz, &lx, &lz);
                    camera_set(&cam, lx, y, lz, 0.0f, 0.0f);
                    wild_fill(&cam);
                    spin("stream at Daggerfall, night", &cam, &level, 0, stream_step);
                }
            } else { out("stream failed\n"); }
            texture_cache_clear();
            mem_temp_end();
        }
    }
    g_quit = 1;
    samples_write();
    gfx_shutdown();
    return 0;
}

void WinMainCRTStartup(void)
{
    ExitProcess((UINT)bench_main(GetModuleHandleA(0)));
}
