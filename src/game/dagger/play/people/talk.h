#ifndef GFALL_TALK_H
#define GFALL_TALK_H

#include "game/dagger/tables/settings.h"
#include "game/dagger/play/people/standing.h"
#include "engine/core/df.h"

/*
 * talk_start, talk_open, talk_roll_attitude, talk_roll_knows (talk.c; inline there). Social groups 0..SOCIAL_GROUPS-1 have a reputation; refusing to talk under TALK_REFUSE_BELOW. The greeting roll
 * is 0..GREETING_ROLL_MAX less GREETING_ROLL_SHIFT, the allied row at a reputation of GREETING_ALLIED_REP; the plain greeting is cool under GREET_COOL_BELOW and warm under GREET_WARM_BELOW.
 * Etiquette or streetwise against a roll of 1..100 adds TONE_PASS or TONE_FAIL; the attitude roll is 0..ATTITUDE_ROLL_MAX and ATTITUDE_BEST_OVER over it is the best answer. A person knows
 * when 1..KNOWS_ROLL_MAX is within the table's number plus KNOWS_BASE; the Shadow Spies and the Dark Plotters always do. There are TALK_BUILDING_CATEGORIES building categories, the last (TALK_CATEGORY_OTHER)
 * any; building flag TALK_BUILDING_FLAG admits it. Texts: news already asked, the work tab (TALK_TAB_WORK) with no work or by attitude, a regional place known or not, the directions with or
 * without a mark (a building within TALK_MARK_NEAR, or one time in TALK_MARK_CHANCE).
 */
#define SOCIAL_GROUPS 5
#define TALK_REFUSE_BELOW GSI(TALK_REFUSE_BELOW)
#define GREETING_ROLL_MAX GSI(GREETING_ROLL_MAX)
#define GREETING_ROLL_SHIFT 10
#define GREETING_ALLIED_REP GSI(GREETING_ALLIED_REP)
#define GREET_COOL_BELOW GSI(GREET_COOL_BELOW)
#define GREET_WARM_BELOW GSI(GREET_WARM_BELOW)
#define TONE_PASS 10
#define TONE_FAIL -5
#define ATTITUDE_ROLL_MAX GSI(ATTITUDE_ROLL_MAX)
#define ATTITUDE_BEST_OVER GSI(ATTITUDE_BEST_OVER)
#define FACTION_SHADOW_SPIES 806
#define FACTION_DARK_PLOTTERS 842
#define KNOWS_ROLL_MAX GSI(KNOWS_ROLL_MAX)
#define KNOWS_BASE 10
#define TALK_BUILDING_CATEGORIES 13
#define TALK_CATEGORY_OTHER 13
#define TALK_BUILDING_FLAG 8
#define TALK_QUEST_SITE_FLAG 16
#define TALK_TEXT_NEWS_ASKED 1457
#define TALK_TAB_WORK 3
#define TALK_TEXT_WORK 8075
#define TALK_TEXT_NO_WORK 8078
#define TALK_TEXT_REGIONAL 28
#define TALK_TEXT_REGION_KNOWN 10
#define TALK_TEXT_REGION_UNKNOWN 11
#define TALK_MARK_NEAR GSI(TALK_MARK_NEAR)
#define TALK_MARK_CHANCE GSI(TALK_MARK_CHANCE)
#define TALK_TEXT_MARKED 7332
#define TALK_TEXT_DIRECTIONS 7333

/*
 * Conversation with a person: who will talk, how they greet, and the rolls behind a question. Slice 6 of
 * people and law (docs/game-people.md), from the decomp's talk_start (src/lifted/talk.c 356), talk_open
 * (src/hand/func_00014AE8.c), talk_faction_greeting, talk_faction_relation (src/hand/func_00018BDC.c),
 * talk_roll_attitude and talk_roll_knows (talk.c 1378..1457), with the notes in docs/ai-social-math.md
 * ("Dialogue disposition"). The greetings' record numbers, the chance to know and the attitudes are read out
 * of FALL.EXE (tables/talkdata.h, generated). Pure rules over the session: the window, its topics and the
 * answers they give (places, people, things, work, news) are the next part.
 *
 * Two quirks of the original are kept: the Streetwise tone's first use is tested on the neutral tone's cache,
 * and the third attitude cache is not cleared between conversations.
 */

/* The record numbers: a person who will not be spoken to, and one who has nothing to say to the player. */
#define TALK_TEXT_NOT_A_PERSON 7204
#define TALK_TEXT_REFUSES 7205
/* A person's mood when no faction greets: by the disposition, below nothing, under 10, under 30, more. */
#define TALK_TEXT_HOSTILE 7206
#define TALK_TEXT_COOL 7207
#define TALK_TEXT_WARM 7208
#define TALK_TEXT_FRIENDLY 7209

enum { TONE_POLITE, TONE_NORMAL, TONE_BLUNT };
/* The question's kind: asked of "where is" (mode 0) or "tell me about" (mode 1) under a tab (0 places, 1 people, 2 things, 3 work). */

typedef struct TalkState {
    int open;
    unsigned npc;
    /* The person's own faction, and the one whose reputation speaks for them: the first of type 2, 7 or 9 up the tree. */
    int own, faction;
    /* The disposition (talk_disposition), the score the greeting adds to (D_001966AC), whether the greeting was hostile. */
    int disposition, score, hostile;
    int tone, mode, tab, row, style, attitude;
    int cache[3];
    /* talk_news_asked: the news is given once a conversation (not by the king's or the underworld's person). */
    int news_asked;
} TalkState;

typedef struct TalkWho {
    unsigned npc;
    /* The person's own faction id. */
    int faction;
    /* A person at all (type 8, 18 or 53), and one who will not talk (npc_flags 0x8000). */
    int person, blocked;
} TalkWho;

typedef struct TalkPlayer {
    /* The factions the player belongs to (their memberships), and a local temple's rank (guild_local_temple_rank). */
    const int *members;
    int member_count;
    int temple_rank;
} TalkPlayer;

/* The factions the last faction greeting named (%fpc, %fnpc, %fpa, %fe, %fa, %fae, %fea): kept until the next, as FALL.EXE's globals are. */
const FactionRelation *talk_relation(void);
/* talk_start's checks and the disposition. 1 to go on; 0 refused, with the record in *text. */
int talk_start(TalkState *talk, const TalkWho *who, const TalkPlayer *player, int *text);

enum { TALK_REFUSED, TALK_OPEN, TALK_HOSTILE };
/*
 * talk_open: the tone, the question's place, the speech style and the first attitude; then what the person says
 * first (*text): a faction's greeting for how they see the player, else a word by the disposition. A hostile
 * greeting (TALK_HOSTILE) is shown and the talk closes. rumour: the person has a quest's rumour to say instead (no greeting).
 * Not kept, on the user's word (2026-11-30): FALL.EXE's crime of talking to the underworld (social group 4) in a guard's sight
 * (func_00014AE8.c 76..81: crime 7 and the watch). Nothing marks a thief or an assassin to the eye, so it would punish blindly;
 * and no underworld person stands where a guard looks, so it never fired. Bring it back only with people who look the part.
 */
int talk_open(TalkState *talk, const TalkPlayer *player, int rumour, int *text);

/* talk_roll_attitude: 0 cold, 1 plain, 2 warm, from the tone and the player's skill, the question's kind and Personality. */
int talk_attitude(TalkState *talk);
/* talk_roll_knows: whether the person knows what the row asks, from the speech style; 806 and 842 always do. */
int talk_knows(TalkState *talk);

/* talk_button_tone: a new tone, its attitude rolled again. */
void talk_tone(TalkState *talk, int tone);

/*
 * The window's topics and what a question gets back (talk_build_place_topics, talk_draw_categories,
 * talk_button_okay, talk_hint_text_id). A town's buildings come from the world (TalkBuilding); the original
 * counts every building of a town that is not a house (type 1) or past 16, and a quest site is a category of its
 * own ("General", 13).
 */
#define TALK_CATEGORIES 16
#define TALK_REGIONAL 14
#define TALK_CATEGORY_QUEST 15
/* Up to 64 town blocks of 32 buildings, plus the Regional entry. */
#define TALK_TOPICS 2049

typedef struct TalkBuilding {
    unsigned id;
    int type, flags, distance;
} TalkBuilding;

typedef struct TalkTopic {
    int category, distance;
    /* The building's id; 0 for the regional entry that ends the list. */
    unsigned building;
} TalkTopic;

/* building_category: the category a building is listed under, or -1 for none (a house that is not a quest site). */
int talk_category(int building_type, int building_flags);
const char *talk_category_name(int category);
/* talk_build_place_topics: every listed building, then the regional entry; the buildings sorted nearest first (the original's bubble sort leaves the regional entry alone). Returns the count. */
int talk_topics(TalkTopic *out, int cap, const TalkBuilding *buildings, int count);
/* town_has_category: whether a category is on offer (the regional one always is). */
int talk_has_category(const TalkBuilding *buildings, int count, int category);

typedef struct TalkAsk {
    /* 0 "tell me about", 1 "where is". */
    int mode;
    /* The tab (0 places, 1 people, 2 things, 3 work) and, for places, the category chosen. */
    int tab, category;
    /* The row picked on the tab: row 0 of "tell me about" is the news. */
    int row;
    /* The news the person could tell (rumor_pick_news found one), its text kept by the caller. */
    int news;
    /* Work: the player is in a dungeon (environment 3), or no quest giver is to be found (quest_find_potential_questor). */
    int no_work;
} TalkAsk;

enum { ANSWER_TEXT, ANSWER_NEWS };
/*
 * talk_button_okay: what the person says. The knowing roll is made, the news given once, work answered by the
 * attitude, "regional" with record 28, else the answer table's record by knowing, style and attitude. A where-is
 * answer carries a hint macro; talk_hint says which record fills it. Returns ANSWER_TEXT (*text) or
 * ANSWER_NEWS.
 */
int talk_answer(TalkState *talk, const TalkAsk *ask, int *text);

/*
 * talk_hint_text_id for a where-is question: 10 or 11 for a regional topic (the person knows one or not), 7332
 * when the building is within 2048 units or a one in four roll lets them recall it (and the player is out in the
 * streets), else 7333. *noted says the building goes on the town map.
 */
int talk_hint(const TalkAsk *ask, int regional_known, int distance, int outdoors, int *noted);

/*
 * The regional search (talk_find_regional, the decomp's src/lifted/talk.c 1163; location_pick_random_with_service, src/lifted/maplogic_00087D71.c; location_has_service,
 * src/hand/run_0008795D.c). The Regional list has TALK_REGIONAL_ROWS rows (tables/talkdata.h): a temple by its god, a knightly order, the two guilds, then eight kinds of shop. FALL.EXE
 * keeps a service kind beside each row's id (g_regional_service, its D_00179CC8) and asks the region's map table which locations have that service: a bit of the row's services
 * (MAP_SERVICE_*, formats/dungeon.h). One of them is drawn, each as likely as another, and the answer names it (TEXT.RSC 10, %fcn); with none the person has no idea (11).
 *
 * The service kinds are FALL.EXE's own numbers, the cases of location_has_service the table asks for. A temple's god is the row's id, a faction: the first TALK_REGIONAL_TEMPLES rows
 * are the gods in the order of the map's temple bits. Every knightly order reads one bit (an order is listed only in its own region). FALL.EXE has no case for the armourer's kind, so
 * nobody there ever knows of an armourer elsewhere; the map has the bit (MAP_SERVICE_ARMOUR) and ours reads it (docs/fixed-bugs.md).
 */
#define TALK_REGIONAL_ROWS 28
#define TALK_REGIONAL_TEMPLES 8
/* The rows from here on are shops, known by their building type; the ones before by the faction that keeps them (talk_draw_regional_list's two ways of asking town_has_building). */
#define TALK_REGIONAL_SHOPS 20
enum {
    TALK_SERVICE_TAVERN = 0,
    TALK_SERVICE_WEAPONS = 3,
    TALK_SERVICE_ARMOUR = 4,
    TALK_SERVICE_ALCHEMIST = 5,
    TALK_SERVICE_BANK = 6,
    TALK_SERVICE_BOOKS = 7,
    TALK_SERVICE_CLOTHES = 8,
    TALK_SERVICE_LIBRARY = 11,
    TALK_SERVICE_TEMPLE = 13,
    TALK_SERVICE_KNIGHTS_FIRST = 25,
    TALK_SERVICE_KNIGHTS_LAST = 35,
    TALK_SERVICE_MAGES = 36,
    TALK_SERVICE_FIGHTERS = 39
};
/* A regional row's building, as a town is asked whether it has one (town_has_building): its building type for a shop (*by_type 1), else the faction that keeps it (0). */
int talk_regional_key(int index, int *by_type);
/* The map's service bits a regional row asks for (index is the row, 0..TALK_REGIONAL_ROWS-1); 0 for no row. */
df_u32 talk_regional_services(int index);
/*
 * The location a regional question is answered with: services is the region's map table (exterior_table: a row a location), count its rows, here the index of the location the player
 * is in (-1 for none), which is never the answer: the question is after a place elsewhere. One draw of the game's dice when some location has the service. The location's index; -1
 * when the region has none.
 */
int talk_regional_pick(int index, const df_u32 *services, int count, int here);

#endif
