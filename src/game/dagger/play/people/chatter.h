#ifndef GFALL_CHATTER_H
#define GFALL_CHATTER_H

/*
 * Talk in the street (docs/game-street-talk.md; the user's design of 2026-11-30): two passers-by meet, stop and talk, a greeting, a rumour or two, and they go their ways; the player reads
 * the lines over their sprites. Not FALL.EXE's: every line is its TEXT.RSC text. This is the talk itself, plain C and host-tested: the pairs noted and the rests, the roll, the steps and
 * their times, the manners and friendships, the records held in memory, the macros bound to the two talkers (never the player), the topic drawn, the modifiers the region's events will
 * fill. It knows no entity and draws nothing: places/people.c stands the two (people_talk_start), apps/gfall/people/overheard.c draws the lines.
 *
 * Its draws are its own (draw_private), never the game's stream; its records are read once for the process (chatter_load, mem_keep) and no file is read while a talk runs.
 */
#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"

/* The talk's pace and odds (docs/game-street-talk.md 4, 7.3; proposals): a pair looked for every TALK_TICK; a pair found talks TALK_CHANCE in 100; a talker rests TALK_REST seconds; the
 * last TALK_PAIRS_KEPT pairs are not paired again this visit; the listener asks back TALK_BACK_CHANCE in 100; TALK_PART after the closing line they walk on; two people know each other
 * 1 in TALK_FRIENDS_ONE_IN. A line stays TALK_LINE_BASE + TALK_LINE_PER_CHAR a character, at most TALK_LINE_MOST, then TALK_GAP. */
#define TALK_TICK 0.5f
#define TALK_CHANCE GSI(TALK_CHANCE)
#define TALK_REST GSF(TALK_REST)
#define TALK_PAIRS_KEPT 16
#define TALK_BACK_CHANCE GSI(TALK_BACK_CHANCE)
#define TALK_PART 0.5f
#define TALK_FRIENDS_ONE_IN GSI(TALK_FRIENDS_ONE_IN)
#define TALK_LINE_BASE 1.5f
#define TALK_LINE_PER_CHAR 0.06f
#define TALK_LINE_MOST 7.0f
#define TALK_GAP 0.3f
/* How many talks at once: the street_talks setting's default and its cap (11), however the modifiers add up. */
#define TALKS_DEFAULT 2
#define TALKS_MOST_CAP 4
/* The topics' weights (6): the factions' news, the quests' news, the gossip. */
#define TOPIC_WEIGHT_FACTIONS GSI(TOPIC_WEIGHT_FACTIONS)
#define TOPIC_WEIGHT_QUESTS GSI(TOPIC_WEIGHT_QUESTS)
#define TOPIC_WEIGHT_GOSSIP GSI(TOPIC_WEIGHT_GOSSIP)
/* The records (5): the hails by manner (formal, plain, blunt), the greetings back, the askings, the reactions, the address words, knowing none, the gossip. 7220 is also the closing
 * line, its ending variants only (5.4): CLOSE_ALL_RIGHT and CLOSE_OKAY (0-based: the second and the fourth), and CLOSE_WHATEVER (the first) for a blunt speaker. */
#define RECORD_TALK_HAIL 7215
#define RECORD_TALK_GREET_STRANGER 7207
#define RECORD_TALK_GREET_FRIEND 7208
#define RECORD_TALK_ASK 7231
#define RECORD_TALK_REACT 7218
#define RECORD_TALK_ADDRESS 7221
#define RECORD_TALK_KNOW_NONE 1457
#define RECORD_TALK_CLOSE 7220
#define CLOSE_WHATEVER 0
#define CLOSE_ALL_RIGHT 1
#define CLOSE_OKAY 3
#define RECORD_GOSSIP_FIRST 1450
#define RECORD_GOSSIP_LAST 1456
/* The manners (5.1), the tones the talk window gives the player's lines. */
enum { MANNER_FORMAL, MANNER_PLAIN, MANNER_BLUNT, MANNERS };
/* A line as said, and the talks at once at most. */
#define CHATTER_LINE 256
#define CHATTER_TALKS TALKS_MOST_CAP
#define CHATTER_EXTRA_TOPICS 4
/* Talkers resting at once (the street's whole pool could have talked). */
#define CHATTER_RESTS 96

/* One of the two: the person's number (what the name is made from, people_who), their sex, and their place in the street's pool (the app's; chatter only hands it back). */
typedef struct ChatterTalker {
    unsigned who;
    int female;
    int pool;
} ChatterTalker;

/* A topic's source: a line said into out, 0 when it has none; its draws from draw (the talk's own). */
typedef int (*ChatterSay)(df_u32 *draw, char *out, int cap);
typedef struct ChatterTopic {
    unsigned char weight;
    ChatterSay say;
} ChatterTopic;
/* What the town's state does to its talk (8): neutral { 100, 0, 0 }. The region events' integration fills it. */
typedef struct ChatterMods {
    unsigned char chance_percent;   /* of TALK_CHANCE: 0 no talk starts, 100 the basic chance, up to 200 */
    signed char most_extra;         /* added to the street_talks setting, held to 0..TALKS_MOST_CAP */
    unsigned char extra_topics;     /* how many of extra_topic[] are in use */
    unsigned char pad;
    ChatterTopic extra_topic[CHATTER_EXTRA_TOPICS];  /* a source and its weight, drawn with section 6's */
} ChatterMods;
#define MODS_CHANCE_NEUTRAL GSI(MODS_CHANCE_NEUTRAL)
#define MODS_CHANCE_MOST 200

/* The steps of a talk (4.3). */
enum {
    TALK_STEP_NONE, TALK_STEP_HAIL, TALK_STEP_GREET, TALK_STEP_ASK, TALK_STEP_TELL, TALK_STEP_REACT, TALK_STEP_ASK_BACK, TALK_STEP_TELL_BACK, TALK_STEP_REACT_BACK,
    TALK_STEP_CLOSE, TALK_STEP_PART, TALK_STEP_DONE
};

/* The records into memory, once for the process; 1 when they read. */
int chatter_load(void);
/* A place opened: no talk, the rests and the pairs noted this visit forgotten, the modifiers neutral. */
void chatter_reset(void);
/* The town's words for the gossip: the region's name (%reg), its ruler's title as a subject (%lt1, "The Duke"), the name bank a third name is drawn from (%n). */
void chatter_set_town(const char *region, const char *title, int bank);
/* A talker's name from their number (npc_name, as the talk window names them): the app's. */
void chatter_set_names(void (*name)(unsigned who, int female, char *out, int cap));
/* The factions' news and the quests' news (6): the game's stored rumours, drawn with the talk's draw. */
void chatter_set_news(ChatterSay factions, ChatterSay quests);
/* A line cut into pages for the screen (7.1): how many, and each one's characters into chars (at most most); with none, one page. */
void chatter_set_pages(int (*pages)(const char *text, int *chars, int most));
void chatter_set_mods(const ChatterMods *mods);
/* The modifiers in force (the tests). */
const ChatterMods *chatter_mods(void);
/* The street_talks setting (11), held to 0..TALKS_MOST_CAP; and the talks allowed now, the modifiers added and held. */
void chatter_set_most(int most);
int chatter_most(void);
int chatter_allowed(void);
/* The talks running. */
int chatter_running(void);

/* Each frame: 1 when a pair is to be looked for now (every TALK_TICK, while fewer talks run than allowed). */
int chatter_tick(float dt);
/* A pair the street offers: neither resting, not paired this visit; noted, then rolled. 1 when they talk. */
int chatter_pair_ok(unsigned who_a, unsigned who_b);
/* A talk begun between a (who speaks first) and b; its slot, -1 when none is free. */
int chatter_begin(const ChatterTalker *a, const ChatterTalker *b);
/* Every talk stepped on by dt. */
void chatter_frame(float dt);
/* A talk's slot: its two, its step; 0 for a free slot. */
int chatter_talk(int slot, ChatterTalker *a, ChatterTalker *b, int *step);
/* The page being said in the slot now and its speaker's pool; 0 between lines. */
int chatter_line(int slot, int *speaker_pool, char *out, int cap);
/* A talk broken off (4.4): no closing line; both rest. */
void chatter_end(int slot);
/* A talk done (its parting over): the slot freed, both rest. 1 when it was done. */
int chatter_finish(int slot);

/*
 * A held record said with a caller's values for its macros (the integration's topics, docs/game-street-talk-events.md 5, 6.2): %n, %fx1 and %fx2, %nrn, %ptm; %reg and %lt1 the town's;
 * any other says nothing. A notice's signature (from "--" on) is cut and its line breaks become spaces, so a board's text is said as speech. variant -1 draws one from draw. 1 when said.
 */
typedef struct ChatterWords { const char *n, *fx1, *fx2, *nrn, *ptm; } ChatterWords;
int chatter_say_words(int record, int variant, const ChatterWords *words, df_u32 *draw, char *out, int cap);
/* The integration's records, held with the talk's (7): the war won (1408), the crime wave (1410), the notices of a persecuted temple, a famine, a plague and a war (1476..1479). */
#define RECORD_TALK_WAR_WON 1408
#define RECORD_TALK_CRIME 1410
#define RECORD_TALK_TEMPLE 1476
#define RECORD_TALK_FAMINE 1477
#define RECORD_TALK_PLAGUE 1478
#define RECORD_TALK_WAR 1479

/* Manner and friendship, stable for the same numbers (5.1). */
int chatter_manner(unsigned who);
int chatter_friends(unsigned who_a, unsigned who_b);
/* A record's held variants, and one filled for a talk (tests): variant -1 draws one. */
int chatter_variants(int record);
int chatter_say(int record, int variant, const ChatterTalker *speaker, const ChatterTalker *listener, char *out, int cap);

#endif
