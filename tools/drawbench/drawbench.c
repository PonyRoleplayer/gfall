/*
 * The engine's frame timed under wine with a glide2x.dll that draws
 * nothing (stubglide.c): the code is the target's (i686, pentium-mmx,
 * x87), so the relative cost of the stages is closer to the 233's than a
 * 64-bit host build's. Not built by make: tools/drawbench/build writes
 * build/drawbench/. Three places: Privateer's Hold, Daggerfall loaded
 * whole, and the streamed world at Daggerfall. In each the camera turns
 * round at its start, a frame a step; in the two towns it then turns at
 * each standpoint of a grid round the start, its eye clear of every
 * model's box. Each frame-profile stage (docs/profile.md) is summed, with
 * what the card was sent and the occlusion cells' counts.
 *
 * Environment: BENCH_REPEAT=n turns n times; BENCH_OCC=0 turns occlusion
 * off, BENCH_REST=0 builds its cells every frame (docs/culling.md, When
 * occlusion does not pay); BENCH_SAMPLE=1 samples the main thread about
 * every millisecond into samples.txt, for names.py (the profile build).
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
#include "engine/assets/level.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/tables/maindat.h"

/* Places listed (MAPDITEM and MAPPITEM rows), frames a turn round, frames before the sums start. */
#define MAX_ROWS 20000
#define TURN_FRAMES 720
#define WARM_FRAMES 60
/* The stream's and the creatures' budget a frame, as LEVELFALL gives when the spare time is unknown. */
#define STREAM_FALLBACK_MS 2.0f
/* Daggerfall's region in the map files, and its castle's location id (docs/culling.md's interior case). */
#define DAGGERFALL_REGION 17
#define CASTLE_DAGGERFALL_LOCATION 50027
/* Sleep between calibration frames, so the profile's quarter second passes (prof.c). */
#define CALIBRATE_SLEEP_MS 1
#define CALIBRATE_FRAMES_MAX 100000

typedef void (*counts_fn)(unsigned *out);
static counts_fn g_counts;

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

static void stage_take(void)
{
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

static DWORD WINAPI sampler(LPVOID p)
{
    CONTEXT c;
    (void)p;
    while (!g_quit) {
        Sleep(1);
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
    if (env_int("BENCH_FAR", 0) > 0) { gfx_set_far((float)env_int("BENCH_FAR", 0)); }
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main, 0, FALSE, DUPLICATE_SAME_ACCESS);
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
    if (!maindat_start()) { out("maindat failed\n"); }
    if (!gfx_startup(0)) { out("gfx_startup: "); out(gfx_error()); out("\n"); return 1; }
    stub = GetModuleHandleA("glide2x.dll");
    g_counts = stub ? (counts_fn)(void *)GetProcAddress(stub, "stub_counts") : 0;
    outf("cycles a ms %d\n", (int)prof_per_ms(), 0, 0, 0);

    /* Privateer's Hold. */
    if (mem_temp_begin()) {
        world = world_load();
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
            if (dungeon_load_at(rows[castle].region, rows[castle].index, &dun) && (world = world_load_dungeon(&dun)) != 0) {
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
    }

    /* Daggerfall loaded whole. */
    if (row >= 0 && mem_temp_begin()) {
        if (exterior_load_at(rows[row].region, rows[row].index, &dun) && (world = world_load_dungeon(&dun)) != 0) {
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
        int px, py;
        if (worldmap_pixel_of(rows[row].region, rows[row].index, &px, &py) && mem_temp_begin()) {
            int radius = travel_radius(gfx_far());
            if (wild_open(px, py, radius, &level, &x, &y, &z) && gfx_prepare(&level)) {
                camera_set(&cam, x, y, z, 0.0f, 0.0f);
                stream_set_radius(radius);
                wild_fill(&cam);
                gfx_prime(&level, &cam);
                spin("stream at Daggerfall", &cam, &level, 0, stream_step);
                grid("stream at Daggerfall, standpoints", &cam, &level, 0, stream_step);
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
