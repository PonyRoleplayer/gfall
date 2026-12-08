#ifndef GFALL_COMBAT_H
#define GFALL_COMBAT_H

/* FALL.EXE damage_roll_to_hit / damage_resolve_attack. See docs/game.md. */
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/watcom.h"
#include "game/dagger/play/state.h"
#include "game/dagger/tables/items.h"

/*
 * The sums of damage_roll_to_hit and damage_resolve_attack (qkey.c), which the decomp leaves inline. The names say what each number does; none of them is a tuning knob.
 */
/* A part's armour value starts at ARMOR_BASE and each point of worn armour takes ARMOR_PER_POINT off (the sheet shows fifths), held to ARMOR_LIMIT either way. */
#define ARMOR_BASE 100
#define ARMOR_PER_POINT 5
#define ARMOR_LIMIT 100
/* A class with the adrenaline rush gains ADRENALINE_CHANCE to hit (its enemy loses as much) while its health is under a LOW_HEALTH_DIVISOR-th of its maximum. */
#define LOW_HEALTH_DIVISOR GSI(LOW_HEALTH_DIVISOR)
#define ADRENALINE_CHANCE GSI(ADRENALINE_CHANCE)
/* The attacker's agility and luck over the target's count a tenth of the difference. */
#define ATTRIBUTE_HIT_DIVISOR GSI(ATTRIBUTE_HIT_DIVISOR)
/* A creature that is not a class enemy is easier to hit. */
#define MONSTER_HIT_BONUS GSI(MONSTER_HIT_BONUS)
/* The attacker's Dodging takes a quarter off, and a critical strike roll under its skill adds a tenth of it. */
#define DODGE_DIVISOR GSI(DODGE_DIVISOR)
#define CRITICAL_HIT_DIVISOR GSI(CRITICAL_HIT_DIVISOR)
/* The sum is taken down by TO_HIT_OFFSET (the roll is 0..100) and held to TO_HIT_MIN..TO_HIT_MAX. */
#define TO_HIT_OFFSET 50
#define TO_HIT_MIN GSI(TO_HIT_MIN)
#define TO_HIT_MAX GSI(TO_HIT_MAX)
/* A blow's damage: a skilled class adds a third of its level and one; strength over STRENGTH_BASE adds a fifth; a material's hit a tenth. A Redguard or a Wood Elf gains a third of its level, a Dark Elf a quarter. */
#define EXPERT_LEVEL_DIVISOR GSI(EXPERT_LEVEL_DIVISOR)
#define STRENGTH_BASE 50
#define STRENGTH_DAMAGE_DIVISOR GSI(STRENGTH_DAMAGE_DIVISOR)
#define MATERIAL_DAMAGE_DIVISOR GSI(MATERIAL_DAMAGE_DIVISOR)
#define RACE_BONUS_LEVEL_DIVISOR GSI(RACE_BONUS_LEVEL_DIVISOR)
#define DARK_ELF_LEVEL_DIVISOR GSI(DARK_ELF_LEVEL_DIVISOR)
/* ItemDef.flags: a weapon that is blunt is not halved against a skeletal warrior. */
#define ITEM_FLAG_BLUNT 16
/* damage_player_hurt: the red flash of a hit follows the damage held to HURT_MIN..HURT_MAX, over HURT_MAX, and fades at HURT_FADE_PER_SECOND. */
#define HURT_MIN GSI(HURT_MIN)
#define HURT_MAX GSI(HURT_MAX)
#define HURT_FADE_PER_SECOND GSI(HURT_FADE_PER_SECOND)
/* item_wear: a blow wears an item by a tenth of its damage rounded, and about one time in five wears it by one when that came to nothing. */
#define WEAR_PERCENT GSI(WEAR_PERCENT)
#define WEAR_ROUND GSI(WEAR_ROUND)
#define WEAR_LAST_CHANCE 20

/*
 * The reach and aim of a blow (weapon_melee_strike, func_000733AD.c): a blow lands within MELEE_REACH of the body and MELEE_ARC (2048ths of a turn) of the view, and inside MELEE_ARC_SKIP
 * the arc is not looked at. A creature shown the player's back (more than BACKSTAB_ARC off its facing) is backstabbed, for BACKSTAB_MULTIPLIER times the damage. A blow strikes one of
 * BODY_PART_ROLLS places; without a weapon it does 1 + skill / HAND_DAMAGE_MIN_DIV to 1 + skill / HAND_DAMAGE_MAX_DIV. A creature without a weapon makes up to FOE_ATTACKS attacks,
 * each tried FOE_ATTACK_TRY_BASE percent less FOE_ATTACK_TRY_PER_REFLEX for each point of the player's reflexes above REFLEXES_NORMAL.
 */
#define PERCENT 100
/* A body's middle is BODY_MIDDLE above its feet (aim and hit); a creature aims CREATURE_AIM_HEIGHT above the target's feet. Ours; the original aims at the record's point. */
#define BODY_MIDDLE 40
#define CREATURE_AIM_HEIGHT 50

#define MELEE_REACH GSI(MELEE_REACH)
#define MELEE_ARC GSI(MELEE_ARC)
#define MELEE_ARC_SKIP GSI(MELEE_ARC_SKIP)
#define BACKSTAB_ARC GSI(BACKSTAB_ARC)
#define BACKSTAB_MULTIPLIER GSI(BACKSTAB_MULTIPLIER)
/* The HUD's line when the player's weapon is of a lesser material than the creature can be hurt by (FALL.EXE's string at 0x170968, said in qkey.c's blow; the blow then misses). */
#define TEXT_WEAPON_INEFFECTIVE "The material of the weapon you are using is ineffective."
#define BODY_PART_ROLLS 20
#define HAND_DAMAGE_MIN_DIV GSI(HAND_DAMAGE_MIN_DIV)
#define HAND_DAMAGE_MAX_DIV GSI(HAND_DAMAGE_MAX_DIV)
#define FOE_ATTACKS 5
#define FOE_ATTACK_TRY_BASE 50
#define FOE_ATTACK_TRY_PER_REFLEX GSI(FOE_ATTACK_TRY_PER_REFLEX)
#define REFLEXES_NORMAL 2
/* Knockback (damage_knockback): a blow of damage d throws with force d * KNOCK_FORCE_PER_DAMAGE and amount d * KNOCK_AMOUNT_PER_DAMAGE, at least KNOCK_SPEED_MIN, at most KNOCK_SPEED_MAX, a step
 * of at most KNOCK_STEP_MAX, slowing KNOCK_DECAY_PER_TICK a tick. */
#define KNOCK_FORCE_PER_DAMAGE GSI(KNOCK_FORCE_PER_DAMAGE)
#define KNOCK_AMOUNT_PER_DAMAGE GSI(KNOCK_AMOUNT_PER_DAMAGE)
#define KNOCK_SPEED_MIN GSI(KNOCK_SPEED_MIN)
#define KNOCK_SPEED_MAX GSI(KNOCK_SPEED_MAX)
#define KNOCK_STEP_MAX GSI(KNOCK_STEP_MAX)
#define KNOCK_DECAY_PER_TICK GSI(KNOCK_DECAY_PER_TICK)
/* A creature thrown against a wall takes half its speed in damage and stops (damage_knockback_move, func_0002F824.c 45); a throw slowed to KNOCK_STOP_SPEED or less ends. A step that gets under
 * KNOCK_WALL_RATIO of its length met a wall (the engine's body gives no collision flag). */
#define KNOCK_STOP_SPEED GSI(KNOCK_STOP_SPEED)
/* A horse and its rider: monster_weights[39], the weight of the horse FALL.EXE means (the rider's race is overwritten to a rat's, which weighs 2: a bug not kept). */
#define RIDER_WEIGHT GSI(RIDER_WEIGHT)
/* How near an arrow or a spell's missile passes a pedestrian to strike them (a body's width and a little over). */
#define ARROW_STREET_RADIUS GSF(ARROW_STREET_RADIUS)
/*
 * Where the player's arrow leaves: the bow's, ahead of the eye, to its right and below it, not the eye's own point (an arrow born at the eye and flying down the view is a speck in the middle
 * of the screen, behind the near plane for its first frame, and gone in a few: no one ever saw it). Offset like this it is seen leaving the bow and closing on the aim point, as a thrown or shot
 * thing in perspective does.
 */
/* An arrow's speed in units a second: Daggerfall Unity's ArrowMissile, 35 m/s at 40 units a metre (FALL.EXE moves 40 units a drawn frame, about 920 at 23 fps; ours was 2400, too quick to follow). Range: dropped 2048 from the shooter (weapons.c 260). No drop. */
#define ARROW_SPEED GSF(ARROW_SPEED)
#define ARROW_RANGE GSF(ARROW_RANGE)
/* GFALL's own: how long an arrow stays in the wall it struck. FALL.EXE frees it at once. */
#define ARROW_STUCK_SECONDS GSF(ARROW_STUCK_SECONDS)
#define ARROW_START_FORWARD 28.0f
#define ARROW_START_RIGHT 11.0f
#define ARROW_START_DOWN 6.0f
/* The nearest the player's arrow is aimed to cross the view's centre: a wall closer than this does not pull it harder. */
#define ARROW_CONVERGE_MIN GSF(ARROW_CONVERGE_MIN)
#define KNOCK_WALL_RATIO GSF(KNOCK_WALL_RATIO)
/* DAGGER.SND: a blow that hurts is one of SOUND_HIT_COUNT from SOUND_HIT_FIRST; a parry one of SOUND_PARRY_FIRST..SOUND_PARRY_LAST; a creature's blow SOUND_CLAW_HIT_FIRST or the next, or
 * SOUND_CLAW_MISS; a creature dying SOUND_DEATH. Watcom's rand() is 0..RAND_MAX_WATCOM. */
#define SOUND_HIT_FIRST 378
#define SOUND_HIT_COUNT 5
#define SOUND_PARRY_FIRST 291
#define SOUND_PARRY_LAST 299
#define SOUND_CLAW_HIT_FIRST 380
#define SOUND_CLAW_MISS 374
#define SOUND_DEATH 17

typedef struct FighterInfo {
    int race, level, health, maximum, flags, metal, armor[BODY_PARTS];
    int attribute[ATTRS], skill[SKILLS];
    int fatigue, magicka, max_magicka, conditions;
    /* The player's biography TH: taken off every chance to hit this fighter (qkey.c 437; 0 for a creature). */
    int to_hit_against;
} FighterInfo;

void fighter_player(FighterInfo *out);
/* The caller supplies both rolls so the rule is reproducible. */
int attack_chance(const FighterInfo *attacker, const FighterInfo *target,
                     int skill, int weapon, int material, int part, int swing, int critical);
int attack_damage(const FighterInfo *attacker, const FighterInfo *target,
                     int weapon, int material, int swing, int expert, int base);
void item_wear(df_u32 id, int damage);
void damage_player(int damage, int part);
/*
 * The player's voice when hurt, GFALL's own (FALL.EXE plays none; Daggerfall Unity adds it, 40 times in 100 a hit, the heavy one for a hit of a quarter of the
 * health or more). The clips are FALL.EXE's: DAGGER.SND ids PAIN_FIRST + PAIN_WOMAN_STEP for a woman + race * PAIN_PER_RACE + a clip 0..PAIN_PER_RACE-1, the last for a heavy blow
 * and the death scream. A beast (werewolf, wereboar) or a vampire does not use them.
 */
#define PAIN_FIRST 243
#define PAIN_WOMAN_STEP 24
#define PAIN_PER_RACE GSI(PAIN_PER_RACE)
#define PAIN_CHANCE GSI(PAIN_CHANCE)
#define PAIN_HEAVY_DIVISOR GSI(PAIN_HEAVY_DIVISOR)
/* The end of the player (the original's damage_creature_death on them): health nothing, the death cry and line. */
void player_slain(void);
void combat_step(float dt);
void combat_reset(void);
float combat_flash(void);

#endif
