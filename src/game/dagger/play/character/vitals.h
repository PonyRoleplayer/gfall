#ifndef GFALL_VITALS_H
#define GFALL_VITALS_H
#include "game/dagger/tables/settings.h"

/*
 * hud_draw's bar heights, the jump's integer magnitude, and fall
 * damage. The expressions associate left to right, as C does for
 * << and / . A non-positive numerator, or a zero max, draws nothing
 * and does not divide.
 */

/* Fixed point: a ratio is worked in 1/RATIO_ONE ths (a shift of RATIO_SHIFT), and a bar is BAR_PIXELS tall (a shift of BAR_SHIFT). */
#define RATIO_SHIFT 8
#define RATIO_ONE 256
#define BAR_SHIFT 5
/* Fatigue is counted in units, FATIGUE_UNIT to a point of strength or endurance: the most is (STR + END) * FATIGUE_UNIT, and a night's rest gives back an eighth of it (FATIGUE_REST_SHIFT). */
#define FATIGUE_UNIT 64
#define FATIGUE_REST_SHIFT 3
/* The jump: ((speed + strength) / JUMP_AVERAGE) + JUMP_BASE, then jumping skill percent of it (JUMP_SKILL_PERCENT). */
#define JUMP_AVERAGE 2
#define JUMP_BASE 50
#define JUMP_SKILL_PERCENT GSI(JUMP_SKILL_PERCENT)
/* The fall: the impact speed in 1/256 units is divided by 256 and by FALL_SPEED_STEP, FALL_SAFE of it is free, and the rest squared over FALL_DAMAGE_DIVISOR. */
#define FALL_SPEED_STEP GSI(FALL_SPEED_STEP)
#define FALL_SAFE GSI(FALL_SAFE)
#define FALL_DAMAGE_DIVISOR GSI(FALL_DAMAGE_DIVISOR)
/* The most fatigue a body of this strength and endurance can have. */
int fatigue_maximum(int strength, int endurance);

/* Health and magicka: (((n << 8) / max) << 5) / 256. 0..32. */
int bar_ratio(int numerator, int denominator);
/* Fatigue: (((fatigue << 8) / max) << 5) >> 8. max is (STR+END)<<6. */
int bar_fatigue(int fatigue, int strength, int endurance);

/* ((SPD + STR) / 2) + 50, then jumping * that / 100. Before the negate. */
int jump_magnitude(int speed, int strength, int jumping);
/*
 * Acrobat (conditions 0x10000) doubles the magnitude. Class flag bit 2
 * then replaces the impulse with magnitude + magnitude/2, which drops
 * the double. That is the decomp's order (intrface.c).
 */
int jump_impulse(int magnitude, int acrobat, int class_flag_bit2);
/* The magnitude is already world units a second: the << 8 and the / 256 cancel. */
float jump_ups(int impulse);

/*
 * Fall damage on the classic impact speed v (1/256 world units a
 * second), only when the quotient is positive: ((v/256)/40)-7, then
 * squared over 2. fall_v maps body_landed's downward speed back
 * into that v.
 */
int fall_v(float down_units_per_sec);
int fall_damage(int v);

/* A jump spends 11. Clamped at 0; the collapse into rest is not slice 1. */
int fatigue_add(int fatigue, int amount, int strength, int endurance);
/*
 * A bandage used (ours, docs/game-additions.md 42, the user's design): it heals BANDAGE_HEAL_BASE and a BANDAGE_HEAL_SKILL_SHARE-th of the
 * Medical skill at once (5 to 25 over a skill of 0 to 100), never past the most health; it counts BANDAGE_MEDICAL_USES uses of Medical toward
 * the skill's rise, and is spent. FALL.EXE's bandage (item 249) has no use: its Medical works in a bed alone (TEXT.RSC 1384).
 */
#define BANDAGE_HEAL_BASE 5
#define BANDAGE_HEAL_SKILL_SHARE GSI(BANDAGE_HEAL_SKILL_SHARE)
#define BANDAGE_MEDICAL_USES GSI(BANDAGE_MEDICAL_USES)
/* How much a bandage heals by a Medical skill. */
int bandage_heal(int medical);

#endif
