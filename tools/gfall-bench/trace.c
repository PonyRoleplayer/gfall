/*
 * One frame's time by function, for tools/gfall-bench (bench.c). The trace
 * build is compiled with -finstrument-functions, which calls the two hooks
 * below at every function's entry and exit; between trace_begin and
 * trace_end they add each function's time, itself and what it calls. The
 * hooks cost a clock read each, so the times are several times a plain
 * build's: read them against each other, not as microseconds of the game.
 * trace_end prints the heaviest as addresses; tools/gfall-bench/build's
 * "names" turns them into function names.
 */
#include <stdio.h>
#include <string.h>
#include <time.h>

#define NOINST __attribute__((no_instrument_function))
/* Functions told apart (a hash table's slots), calls deep, and lines printed. */
#define FUNCTIONS 4096
#define DEPTH 512
#define LINES 45
/* A function's address without its low bits, which its alignment leaves alike. */
#define ADDRESS_SHIFT 4

static int g_on;
static void *g_fn[FUNCTIONS];
static double g_time[FUNCTIONS];
static long g_calls[FUNCTIONS];
static void *g_stack_fn[DEPTH];
static double g_stack_at[DEPTH];
static int g_depth;

NOINST static double now_us(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1.0e6 + (double)t.tv_nsec / 1.0e3;
}

NOINST static int slot_of(void *fn)
{
    unsigned long h;

    h = ((unsigned long)fn >> ADDRESS_SHIFT) % FUNCTIONS;
    while (g_fn[h] && g_fn[h] != fn) {
        h = (h + 1) % FUNCTIONS;
    }
    g_fn[h] = fn;
    return (int)h;
}

NOINST void __cyg_profile_func_enter(void *fn, void *site)
{
    (void)site;
    if (!g_on || g_depth >= DEPTH) {
        return;
    }
    g_stack_fn[g_depth] = fn;
    g_stack_at[g_depth] = now_us();
    g_depth++;
}

NOINST void __cyg_profile_func_exit(void *fn, void *site)
{
    int s;

    (void)site;
    if (!g_on || g_depth < 1) {
        return;
    }
    g_depth--;
    if (g_stack_fn[g_depth] != fn) {
        return;
    }
    s = slot_of(fn);
    g_time[s] += now_us() - g_stack_at[g_depth];
    g_calls[s]++;
}

NOINST void trace_begin(void)
{
    memset(g_fn, 0, sizeof(g_fn));
    memset(g_time, 0, sizeof(g_time));
    memset(g_calls, 0, sizeof(g_calls));
    g_depth = 0;
    g_on = 1;
}

NOINST void trace_end(const char *label)
{
    int line;
    int i;

    g_on = 0;
    for (line = 0; line < LINES; line++) {
        int best;

        best = -1;
        for (i = 0; i < FUNCTIONS; i++) {
            if (g_fn[i] && g_time[i] > 0.0 && (best < 0 || g_time[i] > g_time[best])) {
                best = i;
            }
        }
        if (best < 0) {
            break;
        }
        printf("TRACE %p %9.1f us %7ld calls  (%s)\n", g_fn[best], g_time[best], g_calls[best], label);
        g_time[best] = 0.0;
    }
    fflush(stdout);
}
