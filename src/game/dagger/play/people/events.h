#ifndef GFALL_EVENTS_H
#define GFALL_EVENTS_H

/*
 * Region events in the towns (docs/game-events.md, the user's design of 2026-11-30): war, plague, famine, witch burnings, a crime wave and a persecuted temple, lasting days, not years. Not
 * FALL.EXE's: built on its region flags (politics.h's REGION_*, set and cleared through region_flag_set, so the board, %prg/%ptm, the powers and the prices read the same flags), its odds
 * (part D of faction_politics_update, politics.c's events()) and the countdown region_flag_set writes and nothing reads (0x178EAF, politics_flag_days), taken as days and capped at
 * EVENTS_DAYS_MOST.
 *
 * The clock (6.1): each game day every running event takes a day off; at 0 it moves on (beginning, ongoing, ending for the plague and the famine; beginning, ongoing, then the battle for a war;
 * the others clear), and one that clears rests EVENTS_REST_DAYS before it can start again there. A flag set with no length (FALL.EXE's twelve rounds at a new game, or a game played with the
 * switch off) is given one. The roll (6.2): every EVENTS_ROLL_DAYS days each region with a regional ruler rolls for each event not running and not resting, with FALL.EXE's formulas and
 * EVENTS_GATE, EVENTS_TROUBLE_BONUS and the chains (6.3) added, tuned so that about 1 town in 10 has an event (the user's target; tests/check_events.c counts it).
 *
 * The switch: region_events in the settings (CONFIG_FLAG_NO_REGION_EVENTS: set is off). Off, nothing here runs and politics_round is FALL.EXE's. On, the round leaves part D and the war
 * steps to this clock.
 *
 * The draws are the events' own (EventsState.draw, a generator saved with them), never the game's stream that the rules' rolls and the seeded places share; where a politics call draws from the
 * game's stream (a flag's countdown, a battle, a rumour's words), the stream is lent a seed of the events' and given back.
 */
#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"
#include "engine/scene/daylight.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/places/wild.h"

/* The six events, in this order everywhere (the save, the console's words). */
enum { EVENT_WAR, EVENT_PLAGUE, EVENT_FAMINE, EVENT_WITCHES, EVENT_CRIME, EVENT_TEMPLE, EVENTS_KINDS };
/*
 * A running event's stage: the props' beginning, middle and end (docs/game-events.md 7.3). A war: declared, ongoing, then won or lost; the plague and the famine their three flags; the
 * single-flag events middle for the first half of their days and end after (the witch's stake burns, then stands in ash). EVENT_LOST marks, on a war no longer running, that the region lost
 * it, for the famine's chain until its rest ends.
 */
enum { EVENT_BEGINNING, EVENT_MIDDLE, EVENT_END, EVENT_LOST };

/* The longest stage a FALL.EXE countdown may give, in days: the user's "30 days at most" (2026-11-30), so a persecution's 10..100 is drawn 10..30. A war's three stages and a plague's whole
 * length each stay within it. */
#define EVENTS_DAYS_MOST 30
/* Days an event that cleared waits before it can start again in that region (6.1, proposal). */
#define EVENTS_REST_DAYS GSI(EVENTS_REST_DAYS)
/* Days between the months' rolls (6.2, proposal). */
#define EVENTS_ROLL_DAYS GSI(EVENTS_ROLL_DAYS)
/* The plague's and the famine's first gate, in 100 a month (FALL.EXE: 2 in 100 a round of 266 days). Tuned to the user's 1 town in 10. */
#define EVENTS_GATE GSI(EVENTS_GATE)
/* Added to the witch burnings', the crime wave's and the persecution's FALL.EXE rolls, in 100 a month. Tuned with the gate. */
#define EVENTS_TROUBLE_BONUS GSI(EVENTS_TROUBLE_BONUS)
/* Two bordering regional rulers already enemies, both at peace and resting from none, start a war 1 in this many months (ours; FALL.EXE starts one only when they newly become enemies). */
#define EVENTS_WAR_ONE_IN GSI(EVENTS_WAR_ONE_IN)
/* The chains (6.3, ours), added to a gate or a roll: famine ongoing to the plague; each bordering region with a plague ongoing to the plague; a war lost, until its rest ends, to the famine;
 * plague or famine to the witch burnings and the persecution (scapegoats); famine to the crime wave. */
#define EVENTS_CHAIN_FAMINE_PLAGUE GSI(EVENTS_CHAIN_FAMINE_PLAGUE)
#define EVENTS_CHAIN_SPREAD GSI(EVENTS_CHAIN_SPREAD)
#define EVENTS_CHAIN_WAR_FAMINE GSI(EVENTS_CHAIN_WAR_FAMINE)
#define EVENTS_CHAIN_SCAPEGOAT GSI(EVENTS_CHAIN_SCAPEGOAT)
#define EVENTS_CHAIN_HUNGER_CRIME GSI(EVENTS_CHAIN_HUNGER_CRIME)
/* FALL.EXE's rolls (part D, func_00019676.c): rand_range(1, 100) for a gate, rand_range(0, 100) against a sum; a trouble's chance is (its power - the ruler's + EVENTS_TROUBLE_EDGE)
 * / EVENTS_TROUBLE_DIV; a temple is persecuted only while its power is under EVENTS_TEMPLE_RULER_TIMES the ruler's. */
#define EVENTS_ROLL_TOP 100
#define EVENTS_TROUBLE_EDGE GSI(EVENTS_TROUBLE_EDGE)
#define EVENTS_TROUBLE_DIV GSI(EVENTS_TROUBLE_DIV)
#define EVENTS_TEMPLE_RULER_TIMES GSI(EVENTS_TEMPLE_RULER_TIMES)
/* The plague's and the famine's whole length cut in quarters (6.1): a quarter beginning (at least a day), the last quarter, rounded up, ending, the rest ongoing: 5 days are 1, 3 and 1, 30
 * are 7, 15 and 8. */
#define EVENTS_QUARTERS 4

/*
 * The street's mood by event and stage (docs/game-events.md 7.2): of the usual count of walkers, how many in 100 are armed, how many of the armed are the watch. The war's 80 armed and
 * 20 civilians are the user's (2026-11-30), the half of the armed the watch a proposal; the rest proposals.
 */
#define MOOD_PEOPLE_USUAL GSI(MOOD_PEOPLE_USUAL)
#define MOOD_WAR_BEGIN_ARMED GSI(MOOD_WAR_BEGIN_ARMED)
#define MOOD_WAR_ARMED GSI(MOOD_WAR_ARMED)
#define MOOD_WATCH_OF_ARMED GSI(MOOD_WATCH_OF_ARMED)
#define MOOD_WAR_WON_PEOPLE GSI(MOOD_WAR_WON_PEOPLE)
#define MOOD_WAR_LOST_PEOPLE GSI(MOOD_WAR_LOST_PEOPLE)
#define MOOD_WAR_LOST_ARMED GSI(MOOD_WAR_LOST_ARMED)
#define MOOD_PLAGUE_EDGE_PEOPLE GSI(MOOD_PLAGUE_EDGE_PEOPLE)
#define MOOD_PLAGUE_PEOPLE GSI(MOOD_PLAGUE_PEOPLE)
#define MOOD_FAMINE_PEOPLE GSI(MOOD_FAMINE_PEOPLE)

/* One event in one region: RegionEvent's 12 bytes in the save (EVENT_WIRE_BYTES), the block the last roll, the generator and every region's six (EVENTS_WIRE_BYTES). */
#define EVENT_WIRE_BYTES 12
#define EVENTS_WIRE_BYTES (4 + 4 + REGIONS * EVENTS_KINDS * EVENT_WIRE_BYTES)
typedef struct RegionEvent {
    df_u32 start_day;      /* the day it began: the props' seed */
    unsigned char days;    /* days left in the stage; 0 not running */
    unsigned char total;   /* the whole length drawn: the plague's and the famine's quarters, a single-flag event's half */
    unsigned char stage;   /* EVENT_BEGINNING.. EVENT_END; EVENT_LOST on a war lost and at rest */
    unsigned char other;   /* a war: the other region plus one (both sides keep it), 0 for none; else 0 */
    df_u32 rest_until;     /* the day it may start again */
} RegionEvent;

typedef struct EventsState {
    df_u32 last_roll;      /* the day of the last month's roll */
    df_u32 draw;           /* the events' own generator */
    RegionEvent ev[REGIONS][EVENTS_KINDS];
} EventsState;

EventsState *events_state(void);
/* 1 while the region_events switch is on (the settings' CONFIG_FLAG_NO_REGION_EVENTS clear). */
int events_on(void);
/* A new game: no event, the first roll EVENTS_ROLL_DAYS after day. */
void events_start(df_u32 day);
/* A save's events: the stages and days in range. An event whose flag is not set is cleared by the next day's step and is not running meanwhile (events_running). */
int events_valid(const EventsState *s);
/* The day's step (6.1) and, every EVENTS_ROLL_DAYS, the month's roll (6.2). politics_minute calls it at each day's minute while the switch is on. */
void events_day(df_u32 day);
/* 1 while the event runs in the region (its days left and its flag set); its stage. */
int events_running(int region, int kind, int *stage);
/* A war's other region, -1 for none or no war. */
int events_war_other(int region);
/* The event's days left in its stage, 0 when not running. */
int events_days_left(int region, int kind);
/* The chance in 100 of an event's start roll this month (6.2, the chains included): the plague's and the famine's first gate, a trouble's whole roll; -1 when it cannot start there (no
 * ruler, no coven, no temple, a temple too strong). For the tests and the console. */
int events_chance(int region, int kind);
/*
 * What a town of the region shows (7.1), the hook places/ asks through wild_set_mood: each running event's row of the MOOD_* numbers, combined when several run (the fewest people,
 * the most armed with its watch, armoured if any is, festive only alone); the persecuted temple's faction. 0 and a zeroed mood with no event or the switch off. index is the town's in
 * its region (the props' seed, 2c).
 */
int events_town_mood(int region, int index, TownMood *out);
/*
 * The rules (8, behind the switch). Shut shops (8.1): while a plague is ongoing in the region, 1 shop in EVENTS_SHUT_ONE_IN (the user's 3) is shut all day, chosen by its key and the plague's
 * start, so the same stay shut for the stage; only the shops (the alchemist, the armourer, the bookseller, the clothier, the furniture store, the gem seller, the general store, the
 * pawnshop, the weaponsmith), never a temple, a tavern, a bank, a guild hall, a palace or a house. building_open asks it.
 */
#define EVENTS_SHUT_ONE_IN GSI(EVENTS_SHUT_ONE_IN)
int events_building_shut(int region, df_u32 key, int type);
/* The Plague (8.2): each game hour outdoors in a town of a region whose plague is ongoing, EVENTS_PLAGUE_CATCH in 100 (the user's 2) for the disease, resisted as any (disease_infect;
 * never at level 1); not while the player has it, and only while the world runs (not the hours of a journey or a rest). politics_minute calls it at each hour's minute. 1 when caught. */
#define EVENTS_PLAGUE_CATCH GSI(EVENTS_PLAGUE_CATCH)
int events_hour(void);
/* "Any news" says the general gossip 1 time in this many when it has faction news to tell (9, proposal). */
#define EVENTS_GOSSIP_ONE_IN GSI(EVENTS_GOSSIP_ONE_IN)
/* A crime wave holds in the region (8.3: its night thieves, combat/encounter.c). */
int events_crime_wave(int region);
/*
 * The town the player stands in, outdoors: the town of the map pixel underfoot where people settle (where.region and where.index keep the last location's, out in the wilds too). 0 in the
 * wilds, indoors and in a dungeon. The region events' outdoors (the arrival's words, the Plague caught, the song, the noises) all ask it.
 */
int events_town_underfoot(int *region, int *index);
/*
 * What a town's events do to its outdoors (docs/game-events-ambience.md 3): the song a fair day gives way to (EVENT_SONG_*, tables/sounds.h), the first running event's that has one in the
 * order plague, famine, war (declared or ongoing; won and lost are regular), witches; which events its distant noises are of (play/noises.c, 7); the tint, the plague's else the war's, at
 * its stage's strength (5.2, 5.6); and the witches' fog (6). 0, EVENT_SONG_NONE and none for a town at peace or the switch off.
 */
enum { TOWN_TINT_NONE, TOWN_TINT_PLAGUE, TOWN_TINT_WAR };
typedef struct TownAmbience {
    int song;
    /* Running: a plague, a famine, a war declared or ongoing, a war won (its end, the region the winner), witches burning. */
    int plague, famine, war, war_won, witches;
    /* TOWN_TINT_*, its strength in hundredths (TINT_STAGE_*), and the fog forced while witches burn. */
    int tint, tint_percent, fog;
} TownAmbience;
int events_town_ambience(int region, TownAmbience *out);
/*
 * The tints (5.2, 5.3; proposals to tune on the VM). Each is a full colour, r, g, b multipliers: by day on the land and the day's sky and fog, with a stronger night colour on the sky
 * and the fog at night so the cast still reads in the dark. A stage gives a strength s in hundredths; a layer's multiplier is 1 - s (1 - colour). The land takes s day and night, the
 * painted sky by day TINT_SKY_SHARE hundredths of it (large and bright, a full tint there reads as a filter).
 */
#define TINT_PLAGUE { 0.86f, 1.00f, 0.80f }
#define TINT_PLAGUE_NIGHT { 0.70f, 1.00f, 0.60f }
#define TINT_WAR { 1.00f, 0.84f, 0.80f }
#define TINT_WAR_NIGHT { 1.00f, 0.66f, 0.58f }
/* A stage's strength: half at a plague's beginning and ending and a war declared, full at a plague's worst and a war ongoing; a war won or lost none. */
#define TINT_STAGE_HALF 50
#define TINT_STAGE_FULL 100
#define TINT_SKY_SHARE GSI(TINT_SKY_SHARE)
/* The witches' pyre smoke, the fog's own colour (6), 0..255: by day, by night. The design's overcast shade is left out: the forced fog has a day and a night only. */
#define FOG_PYRE_DAY { 122, 116, 110 }
#define FOG_PYRE_NIGHT { 34, 32, 32 }
/* Eased in and out (5.6): over real seconds as the player crosses the town's edge or a door, over game minutes when a stage changes the strength in the same town. */
#define TINT_EASE_SECONDS GSF(TINT_EASE_SECONDS)
#define TINT_STAGE_MINUTES GSF(TINT_STAGE_MINUTES)
/* The engine's tint for a town's ambience (engine/scene/daylight.h): 0 and none when it has no tint and no fog. */
int events_town_tint(const TownAmbience *am, DaylightTint *out);
/* The day's step changed what a region shows (an event began, moved on or ended): told with the region (the street's mood, 7.1). */
void events_set_changed(void (*changed)(int region));
/*
 * Start one now (the console, the tests, the month's roll, and politics_round's new enemies under the switch): its first stage, its rumour on the board, its power losses. days > 0 is the
 * length to use instead of a draw, held to EVENTS_DAYS_MOST: a plague's or a famine's whole length (cut in quarters), each of a war's stages, the others' whole. A war needs other, a region
 * not at war; the others ignore it. 1 when started (not when one already runs).
 */
int events_begin(int region, int kind, int other, int days);
/* A war begun by politics_round when two bordering rulers become enemies (part B 6), under the switch: only when both are at peace and resting from none. 1 when it began. */
int events_war_declared(int region, int other);
/* Every event of the region ends now (the console): flags cleared, rumours gone, no rest. */
void events_clear(int region);
/* The console's event and events commands (docs/game-events.md 13.3). */
void events_commands(void);

#endif
