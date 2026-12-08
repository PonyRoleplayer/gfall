#ifndef GFALL_LAW_H
#define GFALL_LAW_H

#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"
#include "game/dagger/play/people/standing.h"

/*
 * Crime and the court. Slice 5 of people and law (docs/game-people.md), from the decomp:
 * crime_reputation_penalty, court_reputation_restore, court_restore_vitals, court_frame
 * (src/lifted/crime.c), court_open (src/hand/func_00020C87.c), prison_serve_sentence
 * (src/lifted/crime_000217E7.c), gold_spend and gold_total (src/lifted/support.c), with its notes in
 * docs/ai-social-math.md ("Crime, fine, jail, legal reputation"). The crime table and the fine rows
 * are read out of FALL.EXE (tables/lawdata.h, generated).
 *
 * Pure rules over the session. The court is a state machine the screen steps through: it says what
 * the original says (TEXT.RSC records) and what is to be done to the world (where the player is put,
 * how long they sit in prison), and the caller does those. The watch (guards made and sent) and the
 * crimes' callers (a witnessed theft, vagrancy) come after.
 */

#define CRIMES 13

/* Crimes by the original's id, 1..13. */
/*
 * The court (court_open, court_frame, crime.c; FALL.EXE leaves the numbers inline). A region's punishment flags are PUNISH_BANISHED and PUNISH_DEATH (PUNISH_MASK both). The severity of a crime is
 * a roll of 1..100 against the lower of COURT_SEVERITY_MOST and the legal standing's loss (or half of it); the fine's columns are CRIME_FINE_MUL, _BASE, _MIN and _MAX; each COURT_FINE_STEP of it
 * is that much gold or COURT_STEP_DAYS days by a coin. A guild may clear a crime when its rank is at least a roll of 0..COURT_GUILD_ROLL. A plea's chance is held to CHANCE_MIN..CHANCE_MAX; at
 * severity 2 a failed plea halves the fine over PLEA_HALVE_OVER and doubles it under PLEA_DOUBLE_UNDER. Guards made when nobody turned: GUARDS_MADE_MIN..MAX; they come after
 * GUARDS_DELAY_MIN..MAX seconds when only a commoner saw. A player hurt below ARREST_DEATH_BELOW is dead unless they surrendered.
 */
#define PUNISH_BANISHED 1
#define PUNISH_DEATH 2
#define PUNISH_MASK 3
#define CRIME_NAMES 14
#define COURT_SEVERITY_MOST 75
#define CRIME_FINE_MUL GSI(CRIME_FINE_MUL)
#define CRIME_FINE_BASE 1
#define CRIME_FINE_MIN GSI(CRIME_FINE_MIN)
#define CRIME_FINE_MAX GSI(CRIME_FINE_MAX)
#define COURT_FINE_STEP GSI(COURT_FINE_STEP)
#define COURT_STEP_DAYS GSI(COURT_STEP_DAYS)
#define COURT_GUILD_ROLL GSI(COURT_GUILD_ROLL)
#define CHANCE_MIN GSI(CHANCE_MIN)
#define CHANCE_MAX GSI(CHANCE_MAX)
#define PLEA_HALVE_OVER GSI(PLEA_HALVE_OVER)
#define PLEA_DOUBLE_UNDER GSI(PLEA_DOUBLE_UNDER)
#define GUARDS_MADE_MIN GSI(GUARDS_MADE_MIN)
#define GUARDS_MADE_MAX GSI(GUARDS_MADE_MAX)
/* time_pass_minutes (tamriel.c 247..254), once for a pass, not once a minute: a region whose legal reputation is under LAW_BAD_STANDING rolls 1..100 under LAW_BAD_ROLL, a banished one under
 * LAW_BANISHED_ROLL; a hit is Criminal Conspiracy (CRIME_CONSPIRACY) and guards_summon(0). Both can hit; neither rolls in a court, a prison or a menu. */
#define LAW_BAD_STANDING GSI(LAW_BAD_STANDING)
#define LAW_BAD_ROLL GSI(LAW_BAD_ROLL)
#define LAW_BANISHED_ROLL GSI(LAW_BANISHED_ROLL)
/* The watch's roll for a pass of game time in a region (the world running: not a court, a prison or a menu). */
void law_time_pass(int region);
#define GUARDS_DELAY_MIN GSI(GUARDS_DELAY_MIN)
#define GUARDS_DELAY_MAX GSI(GUARDS_DELAY_MAX)
/*
 * Wanted (GFALL's own: FALL.EXE calls the watch once, at the crime, and a watch that loses the player is gone for good): once the watch has been called for a crime the player is wanted for
 * WANTED_MINUTES of game time, until arrested or a court sits. While wanted and no guard of the watch is after the player, a guard of the street that sees them (the guards' bit of
 * guards_witnesses) turns on them, checked each WANTED_LOOK_SECONDS; and the offer to surrender is made again at their first blow (law_calm), the crime's penalty taken once.
 */
/* A setting (tables/settings.def: 1440, one game day, ours; docs/extending.md, 1). */
#define WANTED_MINUTES GSI(WANTED_MINUTES)
#define WANTED_LOOK_SECONDS GSF(WANTED_LOOK_SECONDS)
#define ARREST_DEATH_BELOW GSI(ARREST_DEATH_BELOW)
enum {
    CRIME_NONE,
    CRIME_ATTEMPTED_BREAKING = 1,
    CRIME_TRESPASS,
    CRIME_BREAKING,
    CRIME_ASSAULT,
    CRIME_MURDER,
    CRIME_TAX_EVASION,
    CRIME_CONSPIRACY,
    CRIME_VAGRANCY,
    CRIME_SMUGGLING,
    CRIME_PIRACY,
    CRIME_HIGH_TREASON,
    CRIME_PICKPOCKETING,
    CRIME_THEFT
};

/*
 * A fighter of the street as a save keeps it (ours; version 31): a guard of the watch in pursuit, a person the watch took in, or a class person (a rider too) a blow or a killing
 * turned on the player. They are persons of the street's pool made creatures where they stand (apps/gfall/people/street.c), with no key, so neither the keep nor the open sky's
 * rows (encounter.h, EncounterRoll) hold them. A save used to keep a count of the guards alone and a load made that many fresh ones near the player, at full health, with the
 * watch's whole count before giving up: wounding the watch and loading healed it, and a class person's fight was gone while its crime stayed noted. Now each is made again where
 * it stood, by the same call that made it, then given the health and the count it had (dungeon_put_back). Which it is is told by its creature kind and the archive it walked as:
 * the watch (ENEMY_CITY_WATCH, ENEMY_ARCHIVE_WATCH), or a class (ENEMY_FIRST_CLASS + the class) in a class person's own archive (people_archive_folk); the class is in the row
 * because a look is worn by several classes and the person's was rolled when it came (people.c, folk_class_of). Its gear is not in the row: one with no key is given its gear
 * when it dies (dungeon_gear_to).
 */
#define STREET_BACK_USED 1
/* It knew where the player was (dungeon_awake); one without had given up and stood where it stopped. */
#define STREET_BACK_AWAKE 2
#define STREET_BACK_FLAGS 3
/* The most fighters a save keeps: the street takes no new one past GUARDS_CREATURES_MOST creatures, and a summons may bring five more. */
#define STREET_ROWS 16
/* Ours: the most health a row may claim (a save's reader refuses more), as an open sky's creature's (ENC_BACK_HEALTH_MOST). */
#define STREET_BACK_HEALTH_MOST 100000
/* Ours: how far from the scene's origin a row may stand, either way, for a save's reader (the bound state.c puts on every saved position). */
#define STREET_BACK_FAR 100000000.0f
typedef struct StreetRoll {
    int flags;
    int kind, archive;
    /* Its feet in the scene's frame at the save; the stream's origin may be another at the load and move after it (law_shift). */
    float x, y, z;
    int health, maximum;
    /* The ticks it had left before it gives up (dungeon_give_up), 0..FOE_GIVE_UP_MOST. */
    int give_up;
} StreetRoll;

/* What is kept between frames of play (crime_current) and per region (the region's punishment_flags: 1 banished, 2 death sentence). */
typedef struct LawState {
    int crime;
    unsigned char punishment[REGIONS];
    /* The game minute the player stops being wanted, 0 for not wanted (law_wanted; saved from schema 26). */
    df_u32 wanted_until;
    /* The street's fighters at the save (StreetRoll above; law_capture writes them, version 31). A load makes each again where it stood (law_restored, guards_tick). */
    StreetRoll street[STREET_ROWS];
} LawState;
/* How long the street is given to take a load's fighters (it fills, and its ground loads, over its first frames) before those still owed are let go, and how often each is tried
 * (a try is a search for floor: not one a frame for each). */
#define STREET_RESUME_SECONDS GSF(STREET_RESUME_SECONDS)
#define STREET_RESUME_EVERY GSF(STREET_RESUME_EVERY)
/* A session begins (a new game or a load; state.c): what the law holds between frames and no save keeps goes back to its start. That is a summons counting down, the offer to surrender made,
 * the crime's penalty taken, the court's grace and a sentence being served. They used to outlive the game they belonged to: a theft seen in one game brought the watch, seconds after a load,
 * to a character who had done nothing, and the grace of a release from court left the next character proof against every hurt until a creature came within reach. */
void law_fresh(void);
/* A state was loaded: the fighters it was saved with are owed to the street (guards_tick makes them). Called after law_fresh. */
void law_restored(void);
/* Before a save is written: the street's fighters alive now into LawState.street (the world's capture hook), then those a load still owes. */
void law_capture(void);
/* The stream's origin moved by (dx, dz): the fighters still owed stood in the old frame. */
void law_shift(float dx, float dz);
/* How many of a load's fighters the street is still owed. */
int law_owed(void);

LawState *law_state(void);
int law_valid(const LawState *law);

int crime_loss(int crime);
const char *crime_name(int crime);
/* crime_current: noted when the crime is seen; the watch and the court read it. */
void law_note(int crime);

/* While a prison sentence's days pass the legal standing does not decay (prison_serve_sentence sets D_001962B0). */
void law_serving(int on);
int law_is_serving(void);
/* The grace after a court (court_reputation_restore sets D_001962B2; func_000733AD.c 88..90): no damage reaches the player until the next melee swing finishes, anyone's. Not saved. */
int law_grace(void);
void law_grace_end(void);

/* gold_total, gold_can_afford and gold_spend: coins and letters of credit as one purse; a spend takes a letter that covers it, else walks the letters, then the coins. */
int gold_can_afford(int amount);
void gold_spend(int amount);

/*
 * crime_reputation_penalty (a guard strikes the player): the crime's loss off the region's legal
 * standing, and half of it off the region's own people (the faction of type 15 there).
 */
void crime_penalty(int region, int crime);
/* court_reputation_restore: what a sentence taken gives back (a quarter of the loss, less a point). */
void court_restore_reputation(int region, int change);
/* court_restore_vitals: health, magicka and fatigue to their most. */
void court_restore_vitals(void);

/* Where the court puts the player when it is done: a marker kind in the town (8 the street, 4 the death sentence's, 12 the acquittal's). */
enum { RELEASE_NONE, RELEASE_STREET = 8, RELEASE_BANISHED = 4, RELEASE_ACQUITTED = 12 };
/* The court's own records (TEXT.RSC). */
enum {
    TEXT_COURT_ASK = 8050,
    TEXT_COURT_PLEA = 8064,
    TEXT_COURT_SHORT = 8052,
    TEXT_COURT_SENTENCE = 8055,
    TEXT_COURT_BANISHED = 8063,
    TEXT_COURT_DEATH = 8060,
    TEXT_COURT_ACQUITTED = 8062,
    TEXT_GUILD_BROTHERHOOD = 551,
    TEXT_GUILD_THIEVES = 550
};

typedef struct Court {
    int open;
    /* 0-based crime, its fine, the days to serve, what the sentence gives back, and the severity (0 a banishment, 2 the usual fine and days). */
    int crime, fine, days, change, severity, region;
} Court;

/* What a step of the court asks the caller to do. */
typedef struct CourtStep {
    /* Up to three records to show, in order (0 ends the list). */
    int text[3];
    /* Where to put the player (RELEASE_*), the days to serve first, and the gold the court took. */
    int release, serve_days, gold_taken;
    /* The region's punishment flag set (1 banished, 2 death sentence), and the sentence's reputation restored. */
    int flag;
    /* Another question follows: the plea (8064). */
    int ask_plea;
    int done;
} CourtStep;

/* The membership the guilds give (their rank, -1 for none): the Dark Brotherhood clears crimes 4 and 5, the Thieves Guild crimes 1..3 and 12. */
typedef struct CourtGuilds {
    int brotherhood_rank, thieves_rank;
} CourtGuilds;

/*
 * court_open: the fine and days from the crime (1..13) and the region's legal standing, the severity,
 * the court's question. A guild may clear it at once (step->done, its record in text[0]): rank >=
 * rand_range(0, 19) for the matching crimes. 0 for no crime.
 */
int court_open(Court *court, int crime, int region, const CourtGuilds *guilds, CourtStep *step);
/* The answer to the first question: guilty (accept the sentence) is the court's Yes. */
void court_accept(Court *court, CourtStep *step);
/* The plea after a no, by Etiquette (the polite word) or Streetwise: a skill's rank, and the person's Personality. */
void court_plead(Court *court, int streetwise, int skill, int personality, CourtStep *step);
/* ---- Guards and the arrest (src/lifted/text.c 758..826, src/hand/func_00040C87.c, src/hand/func_00040FC1.c, qkey.c damage_apply) ---- */

/*
 * What the world gives the law: whether guards stand about (guards_are_present: a creature of the City
 * Watch, hostile), how many creatures there are, one guard made near the player (guard_spawn; 1 when made),
 * who saw (people_check_witnesses: bit 0 another person, bit 1 a guard), and whether the place is a dungeon.
 * Missing hooks are nothing: no guards, no witnesses, and nowhere to put one.
 */
typedef struct GuardWorld {
    /* How many guards are after the player now, 0 for none. */
    int (*present)(void);
    int (*count)(void);
    int (*spawn)(void);
    int (*witnesses)(void);
    int (*in_dungeon)(void);
    void (*dismiss)(void);
    /* The street's people made into guards (guards_summon): guards_only is 1 for a guard seen, else the people behind the player, a quarter of them, are too; how many. */
    int (*convert)(int guards_only);
    /* A save's rows (law.h, StreetRoll): the street's fighters alive now written into rows, at most `most`; how many. */
    int (*capture)(StreetRoll *rows, int most);
    /* One of a load's rows made again where it stood and as it was; 1 when it is, 0 for not yet (the street or its floor is not there). */
    int (*restore)(const StreetRoll *row);
} GuardWorld;
void guards_set_world(const GuardWorld *world);
int guards_present(void);
/* people_check_witnesses through the world's hook: bit 0 another person saw, bit 1 a guard; 0 with no hook. */
int guards_witnesses(void);

/* The most creatures in a place for the watch to be called (guards_summon returns past ten). */
#define GUARDS_CREATURES_MOST 10
/*
 * guards_summon. Immediate (now): rand_range(2, 5) guards made near. Deferred: a witness that is a guard
 * calls the watch at once; another person who saw it starts a timer of rand_range(5, 10) seconds, at the end
 * of which the watch comes. Nothing in a dungeon. How many were made now.
 */
int guards_summon(int now);
/* 1 while the player is wanted: the watch was called for a crime not yet answered (WANTED_MINUTES). */
int law_wanted(void);
/* guards_timer_tick, once a frame: the timer counts down and summons when it ends, and a wanted player in a guard's sight is set on (WANTED_MINUTES). */
void guards_tick(float seconds);
/* The timer's seconds left, -1 for none. */
float guards_timer(void);
void guards_reset(void);
/* court_remove_creatures: after a court the watch about is gone. */
void guards_dismiss(void);

/* The guard's soft "Halt" (DAGGER.SND id 46, Daggerfall Unity's HaltWeak), played once as the offer to surrender opens: GFALL's own, on the user's word (2026-11-30); FALL.EXE asks TEXT.RSC 15 there in silence and never plays this clip. */
#define SOUND_HALT_WEAK 46
/* The watch has been called by a crime: the first blow at the player is the offer to surrender (record 15). */
enum { BLOW_FREE, BLOW_ASK };
/* damage_apply: a blow at the player while guards are present, before it is dealt. BLOW_ASK says the question is to be put and the blow held back; the penalty for the crime is taken once. */
int law_blow(int region);
/* Cleared when no guards are about (the original clears it when no creature is). */
void law_calm(void);

enum { ARREST_DEATH, ARREST_COURT };
/*
 * crime_guards_or_court: health to 1, then by the legal standing: below -20 and not surrendered is death; from
 * -20 to 0 it is a coin's toss unless they surrendered; else the court opens on the crime noted. surrendered is
 * the yes to record 15. On ARREST_COURT the court and its first step are set; on ARREST_DEATH the
 * caller kills the player.
 */
int law_guards_or_court(int surrendered, int region, const CourtGuilds *guilds, Court *court, CourtStep *step);

/* After a court (court_close): a prison sentence's days pass one at a time, then 240 minutes more, with the fatigue kept (the caller passes the time). */
#define COURT_CLOSE_MINUTES GSI(COURT_CLOSE_MINUTES)

#endif
