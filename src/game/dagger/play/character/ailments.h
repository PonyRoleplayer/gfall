#ifndef GFALL_AILMENTS_H
#define GFALL_AILMENTS_H
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/magic/magicstate.h"
/*
 * Diseases and poisons (spfx_disease_daily, poison_tick, disease_infect, poison_apply; the decomp leaves the numbers inline). An ailment's id is a disease below DISEASE_CURSE_FIRST, a curse
 * from it (no daily step), a poison from POISON_FIRST (id - POISON_FIRST is the POISON_*). A disease has DISEASE_STATS stats: the eight attributes, then health, fatigue and magicka. Its days
 * left are DISEASE_FOREVER (it never ends by itself) or a roll, AILMENT_RECOVERING once it has run its course. A poison's record (poison_def) is its onset's range then its length's.
 * A creature's disease list ends with LIST_END. The creatures' bites give a disease RAT_DISEASE_CHANCE, BAT_DISEASE_CHANCE, MUMMY_DISEASE_CHANCE or VAMPIRE_DISEASE_CHANCE percent of the
 * time, and a nymph drains NYMPH_FATIGUE_MIN..MAX (of FATIGUE_UNIT).
 */
#define DISEASE_STATS 11
#define DISEASE_STAT_HEALTH 8
#define DISEASE_STAT_FATIGUE 9
#define DISEASE_STAT_MAGICKA 10
#define DISEASE_FOREVER 255
/* DISEASE_FOREVER as the disease table keeps it: FALL.EXE's byte 0xFF read signed (tables/magicdata.h's days and stage). */
#define DISEASE_DAYS_TABLE_FOREVER (-1)
#define AILMENT_RECOVERING 254
/* The least an attribute is held to when something takes from it (drain: disease.c's and poison_tick's floor of 1; the curse's cure too, curse.c). */
#define ATTRIBUTE_LEAST 1
#define DISEASE_CURSE_FIRST 100
#define POISON_FIRST 128
#define LIST_END 255
#define POISON_DELAY_MIN 0
#define POISON_DELAY_MAX 1
#define POISON_DAYS_MIN 2
#define POISON_DAYS_MAX 3
#define POISON_STAGE_DONE 2
#define RESIST_KIND_DISEASE 2
#define RAT_DISEASE_CHANCE GSI(RAT_DISEASE_CHANCE)
#define BAT_DISEASE_CHANCE GSI(BAT_DISEASE_CHANCE)
#define MUMMY_DISEASE_CHANCE GSI(MUMMY_DISEASE_CHANCE)
#define VAMPIRE_DISEASE_CHANCE GSI(VAMPIRE_DISEASE_CHANCE)
#define NYMPH_FATIGUE_MIN GSI(NYMPH_FATIGUE_MIN)
#define NYMPH_FATIGUE_MAX GSI(NYMPH_FATIGUE_MAX)
#define SPELL_CREATURE_PARALYSIS 66
enum {
    POISON_NUX_VOMICA, POISON_ARSENIC, POISON_MOONSEED, POISON_DROTHWEED, POISON_SOMNALIUS, POISON_PYRRHIC_ACID,
    POISON_MAGEBANE, POISON_THYRWORT, POISON_INDULCET, POISON_SURSUM, POISON_QUAESTO_VIL, POISON_AEGROTAT
};
/* A character of this level is never infected or poisoned (disease.c:130: level 1 returns before the record is made). */
#define AILMENT_PROTECTED_LEVEL GSI(AILMENT_PROTECTED_LEVEL)

/* A poison's name (id from POISON_FIRST, or the POISON_*): "Nux Vomica" and the like, from FALL.EXE's names; "" for any other. */
const char *poison_name(int id);
int disease_infect(int target, int disease, int no_resist);
int poison_apply(int target, int poison, int no_resist);
void ailments_cure(int target, int poison);
/* guild_cure_diseases counts the target's diseases (an ailment whose id is under 100). */
int ailments_disease_count(int target);
/* 1 while the target has that ailment (a disease's or a poison's id). */
int ailments_has(int target, int id);
void ailments_minutes(df_u32 start, df_u32 count);
void ailments_strike(int creature, int kind);
#endif
