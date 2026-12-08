#ifndef GFALL_TALKEVENTS_H
#define GFALL_TALKEVENTS_H

/*
 * Street talk during events (docs/game-street-talk-events.md, the user's design of 2026-11-30): the region's events and a killing the town saw change the street's talk through its
 * modifiers (chatter.h's ChatterMods) and nothing else. The factors multiply, the extras add, the topics join (4). The watch's hunt is a rule of sight, the app's (overheard.c, 6.3).
 * Holidays change nothing (6.1). Plain C, host-tested; not saved: a load forgets the killings, as it forgets the street.
 */
#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"
#include "game/dagger/play/people/chatter.h"

/* The chance factors in 100 (5, the user's): a war won half again, a war lost, a famine and a plague's edges three quarters, a plague at its worst half; and a war won's one more talk. */
#define TALK_FACTOR_NEUTRAL GSI(TALK_FACTOR_NEUTRAL)
#define TALK_FACTOR_WAR_WON GSI(TALK_FACTOR_WAR_WON)
#define TALK_FACTOR_QUIET GSI(TALK_FACTOR_QUIET)
#define TALK_FACTOR_PLAGUE GSI(TALK_FACTOR_PLAGUE)
#define TALK_EXTRA_WAR_WON GSI(TALK_EXTRA_WAR_WON)
/* The topics' weights (proposals): a running event's, and a killing the town saw, above any event's. */
#define TALK_EVENT_WEIGHT GSI(TALK_EVENT_WEIGHT)
#define TALK_CRIME_WEIGHT GSI(TALK_CRIME_WEIGHT)
/* A killing seen is remembered TALK_CRIME_HOURS game hours (the user's 3 days), in the last TALK_CRIMES_KEPT towns. */
#define TALK_CRIME_HOURS GSI(TALK_CRIME_HOURS)
#define TALK_CRIMES_KEPT 8
#define TALK_VICTIM_NAME 48
/* The speakable variants (5, 6.2; 0-based): 1476's first, 1477's third, 1478's second, 1479's second; 1410's first (lock your doors) and second (a killing in daylight, %n). */
#define TALK_VARIANT_TEMPLE 0
#define TALK_VARIANT_FAMINE 2
#define TALK_VARIANT_PLAGUE 1
#define TALK_VARIANT_WAR 1
#define TALK_VARIANT_CRIME_DOORS 0
#define TALK_VARIANT_CRIME_KILLED 1

/* The town's modifiers (4): neutral out of a town; the town remembered for the topics' words. */
void talkevents_mods(int region, int index, int in_town, ChatterMods *out);
/* A killing the town saw (6.2): the victim's name as the talk window names them. */
void talkevents_killing(int region, int index, const char *victim);
/* Moves when a killing is noted (the app works the modifiers out again). */
unsigned talkevents_serial(void);
/* A new session: no killing remembered. */
void talkevents_reset(void);

#endif
