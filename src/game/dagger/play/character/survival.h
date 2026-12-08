#ifndef GFALL_SURVIVAL_H
#define GFALL_SURVIVAL_H

/*
 * Breath and fatigue (breath_update, fatigue_update, fatigue_add; inline in the decomp). Breath is END / BREATH_END_DIV, at most BREATH_MOST, and goes one a BREATH_TICKS BIOS ticks
 * (BIOS_HZ a second). A minute of effort costs FATIGUE_MOVE of fatigue, FATIGUE_SWIM_FAIL when a swimming roll fails, FATIGUE_RUN running, FATIGUE_CLIMB climbing; at nothing the player
 * collapses, dead if a creature is within ENEMIES_NEAR (ours; the original: any creature), else an hour passes (COLLAPSE_MINUTES).
 */
#define BIOS_HZ 18.2065f
#define BREATH_END_DIV GSI(BREATH_END_DIV)
#define BREATH_MOST 50
/* A member of Kynareth's temple (kind TEMPLE_KYNARETH) holds BREATH_PER_TEMPLE_RANK more breath for each rank (breath_update:26..27). */
#define TEMPLE_KYNARETH 149
#define BREATH_PER_TEMPLE_RANK GSI(BREATH_PER_TEMPLE_RANK)
/* A save holds at most this much breath (50 plus 3 for each of 9 ranks, with room). */
#define BREATH_SAVE_MOST 80
#define BREATH_TICKS GSI(BREATH_TICKS)
#define FATIGUE_MOVE GSI(FATIGUE_MOVE)
#define FATIGUE_SWIM_FAIL GSI(FATIGUE_SWIM_FAIL)
#define FATIGUE_RUN GSI(FATIGUE_RUN)
#define FATIGUE_CLIMB GSI(FATIGUE_CLIMB)
#define COLLAPSE_MINUTES GSI(COLLAPSE_MINUTES)
/* The biography's FT: with it set, a minute whose number has these bits clear (one in four) costs no fatigue (fatigue_update, rest.c 117). */
#define BIO_FATIGUE_SKIP_MASK 3

/* Original breath_update and minute-based fatigue_update. The engine only
 * supplies body/water queries. See docs/game.md. */
#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"
#include "engine/scene/scene.h"
typedef struct Survival {
    int breath;
    df_u32 ticks, last_tick;
    float fraction;
    float climb_time;
    df_u32 climb_minute;
    int climbing, climb_failed;
} Survival;
Survival *survival_state(void);
void survival_step(const Scene *scene, float seconds);
void survival_minutes(int count, int running, int climbing);

#endif
