#include "game/dagger/play/character/death.h"
#include "game/dagger/play/play.h"
#include "engine/core/df.h"

/* See death.h. */

static int g_phase = DEATH_NONE;
/* Seconds into the phase, and the side the fall goes to (1 right, -1 left): the sway's lean when it ends. */
static float g_time;
static float g_side = 1.0f;

int death_phase(void) { return g_phase; }
int death_dying(void) { return g_phase >= DEATH_STAGGER && g_phase <= DEATH_FADE; }

void death_reset(void)
{
    g_phase = DEATH_NONE;
    g_time = 0.0f;
}

void death_begin(void)
{
    if (g_phase != DEATH_NONE) { return; }
    g_phase = DEATH_STAGGER;
    g_time = 0.0f;
}

/* The stagger's roll at t seconds: a sway growing from the least to the most. */
static float reel(float t)
{
    float grow = t / DEATH_STAGGER_SECONDS;

    if (grow > 1.0f) { grow = 1.0f; }
    return (DEATH_REEL_LEAST + (DEATH_REEL_MOST - DEATH_REEL_LEAST) * grow) * df_sin(DF_TAU * DEATH_REEL_HZ * t);
}

/* How far into the fall, eased as a body falls (the square: slow, then fast). */
static float fallen(void)
{
    float f = g_time / DEATH_FALL_SECONDS;

    if (f > 1.0f) { f = 1.0f; }
    return f * f;
}

void death_step(float dt, int pressed)
{
    /* The funeral is shown once: the step after it begins is the choice. */
    if (g_phase == DEATH_FUNERAL) { g_phase = DEATH_CHOICE; return; }
    if (g_phase == DEATH_NONE || g_phase >= DEATH_FUNERAL) { return; }
    g_time += dt;
    switch (g_phase) {
    case DEATH_STAGGER:
        if (g_time >= DEATH_STAGGER_SECONDS) {
            /* The fall goes the way the last sway leaned; none leans when it ends at the middle, then to the right. */
            g_side = reel(DEATH_STAGGER_SECONDS) < 0.0f ? -1.0f : 1.0f;
            g_phase = DEATH_FALL; g_time = 0.0f;
        }
        break;
    case DEATH_FALL:
        if (g_time >= DEATH_FALL_SECONDS) {
            /* The quarter turn reached: the body hits the ground. */
            play_sound(DEATH_BODY_FALL);
            g_phase = DEATH_DOWN; g_time = 0.0f;
        }
        break;
    case DEATH_DOWN:
        if (g_time >= DEATH_DOWN_GRACE && pressed) { g_phase = DEATH_FADE; g_time = 0.0f; }
        break;
    case DEATH_FADE:
        if (g_time >= DEATH_FADE_SECONDS) { g_phase = DEATH_FUNERAL; g_time = 0.0f; }
        break;
    default:
        break;
    }
}

float death_roll(void)
{
    switch (g_phase) {
    case DEATH_STAGGER: return reel(g_time);
    case DEATH_FALL: return reel(DEATH_STAGGER_SECONDS) + (g_side * DEATH_ROLL_DOWN - reel(DEATH_STAGGER_SECONDS)) * fallen();
    case DEATH_DOWN:
    case DEATH_FADE: return g_side * DEATH_ROLL_DOWN;
    default: return 0.0f;
    }
}

float death_eye_drop(float eye)
{
    float most = eye > DEATH_EYE_FLOOR ? eye - DEATH_EYE_FLOOR : 0.0f, stagger;

    switch (g_phase) {
    case DEATH_STAGGER:
        stagger = g_time / DEATH_STAGGER_SECONDS;
        return most * DEATH_REEL_SINK * (stagger > 1.0f ? 1.0f : stagger);
    case DEATH_FALL: return most * (DEATH_REEL_SINK + (1.0f - DEATH_REEL_SINK) * fallen());
    case DEATH_DOWN:
    case DEATH_FADE: return most;
    default: return 0.0f;
    }
}

float death_fade(void)
{
    float f;

    /* Only while it fades: the funeral and the choice must be seen (the engine holds a fade until it is set again). */
    if (g_phase != DEATH_FADE) { return 0.0f; }
    f = g_time / DEATH_FADE_SECONDS;
    return f > 1.0f ? 1.0f : f;
}

int death_may_look(void) { return g_phase == DEATH_DOWN || g_phase == DEATH_FADE; }

const char *death_song(int fm)
{
    /* From the first frame of the death to the choice's end (a load or a new game); the movie holds the music off while it plays. */
    return g_phase != DEATH_NONE ? (fm ? DEATH_SONG_FM : DEATH_SONG) : 0;
}
