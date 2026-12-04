#ifndef GFALL_QUEST_H
#define GFALL_QUEST_H

/*
 * The quest machine (qcom.c, qinit.c, tamriel.c quests_run_all of the decompilation; docs/quest-machine.md there, docs/game-quests.md here for the plan and the bugs
 * fixed). A quest is its QBN (formats/qbn.h) and the state it has run to: the states, each op's done bit, the timers. Quests run every frame of play and every passing
 * minute: each op in file order, looked at once; the states change as the ops run, so an op sees what the ones before it did this run.
 *
 * An op's first argument is its state: for most ops a gate ("when set"), for the ones that compute a result (52, 53, 31, 77, 16 ...) and the events (1, 2, 28 ...) the
 * state they set. -1 is always true. Most ops act once. The done bit records
 * that execution, and the message is shown on the first execution.
 * machine.c implements the opcode switch. internal.h is private to this subsystem.
 */
#include "game/dagger/formats/qbn.h"
#include "game/dagger/play/travel/travel.h"

#define QUESTS 32

/* A place a quest names, bound to a location of the map (quest_init_place, qinit.c 2.4): the location's number in the map's list, its region and index there, its kind, its pixel, name. */
/* The key of a quest's creature: this bit, the foe's number and the copy (up to 16 of a foe). A kill reads the number back. */
#define QUEST_FOE_MASK 0xe0000000u
#define QUEST_FOE_KEY QUEST_FOE_MASK
#define QUEST_FOE_NUMBER_SHIFT 4
#define QUEST_FOE_NUMBER_MASK 0xffffffu
#define QUEST_FOE_THING(number, copy) (QUEST_FOE_KEY | (((df_u32)(number) & QUEST_FOE_NUMBER_MASK) << QUEST_FOE_NUMBER_SHIFT) | (df_u32)(copy))
/* Whether a thing key is a quest's creature, and the foe's number in it. */
#define QUEST_FOE_IS(thing) (((thing) & QUEST_FOE_MASK) == QUEST_FOE_KEY)
#define QUEST_FOE_NUMBER(thing) ((int)(((thing) >> QUEST_FOE_NUMBER_SHIFT) & QUEST_FOE_NUMBER_MASK))

typedef struct QuestPlace {
    int bound, ordinal, region, index, type, px, py;
    /* A fixed place's object, as the low word of its id (1 the location itself, 0xFA01.. its quest markers). */
    int marker;
    /* A building place (p1 0): which building of the town, as a door's tag names it; -1 for none (the whole location). */
    int block, record;
    char name[33];
} QuestPlace;
/* A timer's running state: its flags (the bits of 2.8, 64 running and 128 expired changing), the minute it started and its delay. */
/* A person a quest names, bound to someone in the world (quest_init_person, 2.3). Step 6 binds the questor (kind 21: the one who offered the quest) and the persons that are only a faction
 * (kind -8, type 65); the others wait for the town's buildings (step 9). who identifies a person of the world (the talk window's id), name and town are what text says of them. */
typedef struct QuestPerson {
    int bound, who, faction;
    /* The place (+1) op 30 put the person in; 0 for none. */
    int at;
    /* The building the person stands in (their site at the start, or the place op 30 put them in): the town and the building's block and record; homed 0 for none. */
    int homed, home_region, home_index, home_block, home_record;
    /* 1 when the site was picked by a building type (kinds 0 and up, -6): the person is one of that building's own people, not an added one. */
    int takeover;
    /* The person is a woman (flags 0x200, or a toss when neither sex is asked). */
    int female;
    char name[40], town[33];
} QuestPerson;
typedef struct QuestTimer {
    int flags;
    df_u32 start, delay;
} QuestTimer;

/* A foe the quest names: its number in the world (the counter every foe of every quest takes one from), whether op 22 placed it and where (a place of the quest, -1 near the player), and how many of it are live. */
typedef struct QuestFoe {
    int number, placed, place, live, next;
    /* How many of its count have been put in the world so far (their deaths do not make more). */
    int made, pacified;
} QuestFoe;

/* How long a quest item's kept name may be (QuestItem.said). */
#define QUEST_ITEM_SAID 32
/* An item a quest names: gold's amount is rolled when the quest starts (quest_init_item); a reward is given once. Other items wait for step 9. */
typedef struct QuestItem {
    int gold, amount, given;
    /* The item made when the quest began (0 for gold, none made, or one forgotten, given away or deleted); op 0's place (-1 none) not yet laid there, the foe (+1) that carries it. */
    df_u32 object;
    int place, laid, carrier;
    /* The made thing's name, kept when it is made and read again at a load, not saved: the quest's text still says it once the thing is given away or deleted (quest_symbol_text reads the
     * object the original keeps). A thing given away before a save says nothing after the load. */
    char said[QUEST_ITEM_SAID];
} QuestItem;

typedef struct QuestState {
    int used, ended, rewarded;
    QuestItem item[QBN_ITEMS];
    Qbn qbn;
    QuestPlace place[QBN_PLACES];
    QuestTimer timer[QBN_TIMERS];
    QuestFoe foe[QBN_FOES];
    QuestPerson person[QBN_PERSONS];
} QuestState;

/* What the quests ask of the map: the locations (the travel list's), where the player is, a region's name and a journey's minutes by the quests' estimate (quest_travel_minutes). */
typedef struct QuestWorld {
    int (*count)(void);
    int (*location)(int ordinal, LocationInfo *out);
    /* The player's region, the location they are in (-1 outdoors) and their map pixel. */
    void (*here)(int *region, int *index, int *px, int *py);
    int (*region_name)(int region, char *out, int cap);
    int (*journey)(int sx, int sy, int ex, int ey);
    /* The map shows a location (location_reveal). */
    void (*reveal)(int ordinal);
    /* A creature of a kind placed in the dungeon the player is in, unseen and near (quest_place_object); thing is its key (QUEST_FOE_KEY and the number and copy). 1 when placed. */
    int (*spawn_foe)(int kind, df_u32 thing);
    /* The player taken to a place on the map (op 30 and op 83): the Mages Guild's teleport. */
    int (*go)(int region, int index);
    /* A pile at the player's feet for an item (a quest's item set down in its place, or dropped by its foe): the container's id, 0 for none. */
    df_u32 (*place_item)(void);
    /* Where the location numbered so is (a fixed place's p1: the outside's number, its dungeon's one more): the region and the index of the outside in it; 1 when found. */
    int (*find_number)(int number, int *region, int *index);
    /* A quest marker of the dungeon the player is in, its point in the game's frame: marker >= 0 the n-th (0xFA01 is 0), else one of the record (11 a person's or foe's, 18 an item's) picked by the seed;
     * 1 when the dungeon is open and has it. A foe placed on the floor near a point (0 while that floor is not loaded: tried again), and a pile for an item at a point. */
    int (*marker_at)(int marker, int record, unsigned seed, float *x, float *y, float *z);
    int (*spawn_foe_at)(int kind, df_u32 thing, float x, float y, float z);
    df_u32 (*place_item_at)(float x, float y, float z);
    /* A building of a town for a place that is one (p1 0): the town (region, index), the building's type (below 0 any shop-like one, 17..20 any house, 11 only a Mages Guild) and a seed that picks among them; its block and record. 1 when there is one. */
    int (*pick_building)(int region, int index, int type, int site, unsigned seed, int *block, int *record);
    /* A building of a town for a person's site (quest_init_person): mode 0 of the type value (17..20 any house, 11 only a Mages Guild), 1 any shop-like one, 2 of the faction value, 3 of a faction of the type
     * value; picked by the seed; its block, record and faction. 1 when there is one. */
    int (*pick_site)(int region, int index, int mode, int value, unsigned seed, int *block, int *record, int *faction);
    /* A name for a person of the quests (the same each time for the same id). */
    void (*person_name)(int who, int faction, int female, char *out, int cap);
    /* The player is out of doors (the streamed world's streets and fields, not a building or a dungeon): a guild's invitation comes then. */
    int (*outdoors)(void);
    /* The creatures loaded and alive (creature_count): the courier of op 76 comes only when there are none. */
    int (*creatures)(void);
    /* Whether the player is inside the named building, as opposed to elsewhere in its town. */
    int (*inside)(int region, int index, int block, int record);
    /* Whether the player's actual location is the fixed MAPS location number. */
    int (*fixed_here)(int number, int px, int py);
    /* Two columns of a region's map table, by the location's index: the kind of each location's dungeon (DUN_TYPE_*, DUN_TYPE_NONE for none) and each town's services (which kinds of
     * building it has, the bits FALL.EXE's location_has_service reads); how many locations. 0 or not set: a place that asks for a kind of dungeon takes any, and a building place draws
     * among all the region's towns. */
    int (*region_table)(int region, unsigned char *kinds, df_u32 *services, int cap);
    /* Whether the dungeon of a location (its region and its index) has a quest site of the door kind a place asks for (p3: -1 any marker, 0 a person's or foe's, 1 an item's), by the map's
     * site list, as FALL.EXE's quest_init_place reads a drawn location's doors. A dungeon with none is an empty pass and another is drawn: 774 cemeteries and two other dungeons have no
     * marker at all, and a quest sent to one had its foe made "near the player" instead. Not set: every dungeon is taken to have one. */
    int (*dungeon_has_site)(int region, int index, int door);
} QuestWorld;
void quest_set_world(const QuestWorld *world);

/* The text of a message of a quest's QRC (id, or a TEXT.RSC id when asked): the game fills it in; 0 when there is none. And what shows it (a message box). */
void quest_set_text(int (*read)(const char *quest, int message, int in_text_rsc, char *out, int cap));
void quest_set_say(void (*say)(const char *text));

/*
 * A symbol's form in a quest's text (quest_symbol_text, qkey.c 101): _name_ is 0 and each '_' more a step (16 the building or town, 32 the town, 48 the region); =name_ is the count of its
 * '=' instead, under QSYMBOL_FORM_EQUALS (1 a flat's caption, 2 and up a faction's name).
 */
#define QSYMBOL_FORM_STEP 16
#define QSYMBOL_FORM_TOWN 32
#define QSYMBOL_FORM_REGION 48
#define QSYMBOL_FORM_EQUALS 15

/* What the world says of a resource a quest names (3.2 of the document): the text of its item, place or person in a form (0 the first of its kinds, 16 and 32 one more, 48 the last; 1 and up for `=`), 0
 * when it has none to give (a resource not bound yet reads blank). Set by the game as the steps that bind them are built. */
typedef struct QuestNames {
    int (*item)(int slot, int index, int form, char *out, int cap);
    int (*place)(int slot, int index, int form, char *out, int cap);
    int (*person)(int slot, int index, int form, char *out, int cap);
} QuestNames;
void quest_set_names(const QuestNames *names);
/* The macros of TEXT.RSC filled in a text (%pcn, %cn ...): set by the game. */
void quest_set_macros(int (*fill)(const char *in, char *out, int cap));
/* The current place's name, kept with a logbook entry and said by its %cn. */
void quest_set_place(const char *(*current)(void));
/* parse_expand: the symbols in a quest's text (`_name_`, `___name_`, `=name_`, `_a`b_`) said by what they name, then %qdt and %qdat (the date of minutes) and %cn (place when given), then the
 * game's macros. Items, places, persons, foes and timers are looked up in that order, the first hash that matches (7.2). Returns the length. */
int quest_expand(int slot, const char *in, char *out, int cap, df_u32 minutes, const char *place);
/*
 * The pronoun codes %g, %g2 and %g3 of a quest's text (parse.c 665..675): he/she/it, him/her/it, his/her/its by the sex of the quest person named last before them
 * (quest_symbol_text, qkey.c 184, sets text_macro_gender when a person symbol is said). quest_expand says them in the same pass as the symbols, so each takes the person
 * before it; the sex is kept from one text to the next until another person is named, as FALL.EXE's global is. A person bound to no one yet, and a faction standing for a
 * person, change nothing. PRONOUN_IT is never set by a quest. quest_pronoun_gender is the sex now, quest_set_pronoun_gender sets it (a test's).
 */
enum { PRONOUN_HE, PRONOUN_SHE, PRONOUN_IT, PRONOUN_GENDERS };
int quest_pronoun_gender(void);
void quest_set_pronoun_gender(int gender);

/* The logbook (logbook.c, 3.4): 32 slots of ten entries, an entry a QRC message with the minute and the place it was written; the slot of a quest that has ended is free. */
#define LOG_SLOTS 32
typedef struct LogSlot {
    int used, quest_id;
    char name[9];
    int message[10];
    df_u32 minutes[10];
    char place[10][32];
} LogSlot;
const LogSlot *logbook_slot(int i);
void logbook_clear(void);
/* logbook_add_entry (op 23) and op 24: entry index % 10 of the quest's slot. */
void logbook_add(int quest_slot, int index, int message);
void logbook_remove(int quest_slot, int index);
/* logbook_build_entries: every entry of the quests that are running, in order, as text; its length. */
int logbook_text(char *out, int cap);
/*
 * The logbook's entries one at a time (logbook_build_entries): quest slot 0..31, then step 0..9, each message expanded with its quest's names, its place (%cn) and the minute it was written (%qdt),
 * a message with no text skipped. Entry index into out; 0 past the last. logbook_entries counts them.
 */
int logbook_entry(int index, char *out, int cap);
int logbook_entries(void);
/*
 * The finished quests (ours: FALL.EXE has no finished list, Daggerfall Unity has a Finished view): when a quest ends, what its log said, each message expanded as it was, is kept as one entry,
 * the newest last, at most FINISHED_MOST (the oldest goes). A quest that logged nothing leaves none. Saved with the quests.
 */
#define FINISHED_MOST 24
#define FINISHED_TEXT 480
int logbook_finished_count(void);
int logbook_finished_entry(int index, char *out, int cap);

/*
 * The notes page: what was copied from the talk window (logbook_copy_text). ONE file beside the program, gfall\COPYFILE.DAT, for every character and save (the original's ARENA2\COPYFILE.DAT; the
 * game never writes into ARENA2). Entries are NUL-terminated strings; a copy is wrapped to NOTES_LINE_PIXELS, each line its own entry, then a one-space entry; a file over NOTES_TRIM_BYTES
 * before an append loses whole lines from its front until it is under it; at most NOTES_LOAD_BYTES are read.
 */
#define NOTES_LINE_PIXELS 240
#define NOTES_TRIM_BYTES 32768
#define NOTES_LOAD_BYTES 35000
#define NOTES_FILE "gfall\\COPYFILE.DAT"
/* width(text) is the pixels of a string in the font the text is shown in. Appends; 1 when written. */
int notes_copy(const char *text, int (*width)(const char *text));
/* Read the file; how many entries (0 with no file). notes_entry(i) is entry i, or "" past them. */
int notes_load(void);
const char *notes_entry(int index);

/* Rumours (3.6): a line of text a quest adds when it starts (1005), ends (1006 lost, 1007 won) and for its questor (1008 and 1009, to be told in the greeting). People tell them as news
 * (flags 4 and 8) for 30 days, the questor's for 180. A quest that ended takes its start rumour with it. */
#define RUMOURS 32
typedef struct Rumour {
    int used, quest_id, message, flags, target;
    df_u32 expires;
    char name[9];
    char text[200];
} Rumour;
const Rumour *rumour_at(int i);
/* rumor_pick_news: one rumour of the news kind, at random, not yet gone stale; 0 when there is none. */
int quest_news(int faction, char *out, int cap);
/* The same with a caller's own draw (a street talk's, docs/game-street-talk.md 6): the game's stream is not moved, and the rumour stays to be asked about. */
int quest_news_drawn(df_u32 *draw, char *out, int cap);
/* rumor_find_for_npc: the questor's own rumour (the person is the one who gave the quest); 0 when there is none. */
int quest_rumour_for(int who, char *out, int cap);

/* The talk window's quest topics ("Tell me about", talk_add_quest_info_topics): each running quest's places, people and items, in that order, that are not hidden and have a message; not
 * the person being talked to (whose talk id is npc), and never a letter (its message is the letter itself). How many, a topic's name and its answer. */
int quest_topic_count(unsigned npc);
int quest_topic_name(unsigned npc, int i, char *out, int cap);
int quest_topic_answer(unsigned npc, int i, char *out, int cap);
/*
 * The Where-is PEOPLE list (talk_add_quest_topics(5), talk.c 986..1090): the running quests' people, quest order then file order, who stand in a building of the town the player is in, are not hidden
 * (the topic flag 0x8000) and are not the person being talked to (whose talk id is npc). Not sorted, no distance. (The original wrote these rows over the town's own list, which could name a quest
 * person's building in a wrong category; ours are a list of their own.) quest_where_person: the name and the building's key parts (town_building_key); 1 when there is an i-th.
 */
int quest_where_count(unsigned npc);
int quest_where_person(unsigned npc, int i, char *name, int cap, int *region, int *index, int *block, int *record);

/* Building access a quest granted (op 17): the building's place, the access kind and the minute it lasts to. Nothing reads them until a quest's buildings stand in a town. */
#define QUEST_ACCESS 16
typedef struct QuestAccess { int used, quest_id, region, index, block, record, access; df_u32 until; } QuestAccess;
/* A building (the town's region and index, the building's block and record) a running quest has marked open to it (op 81's place flag 64 on a place of it, or the flag 0x4000 on a person who stands in it): the door lets the player in. */
int quest_building_open(int region, int index, int block, int record);
/*
 * Ours: 1 when a running quest expects the player in this building: it is a place of the quest, or the home of one of its people, that the quest has not hidden, and the quest was not given by
 * the Thieves Guild or the Dark Brotherhood, whose work is to get in unasked. FALL.EXE opens a quest's building only by op 81 (quest_building_open), and of the 120 building places in the 232
 * quest files 102 are never opened: a quest that draws a house (a Fighters Guild's pest in "any building", M0B00Y06; a commoner's errand to a residence) leaves the player at a locked door
 * unless the house is one of the half open by day. The door's rule (building_try_enter) lets a house in on this; a shop keeps its hours.
 * The two guilds are told by the quest's family, since a quest's faction is its giver's own (a hall's person), not the guild's.
 */
int quest_building_expected(int region, int index, int block, int record);
/* A quest's family is the first letter of its file's name, the letter its giver's kind picks it by (quest_pick; guild_quest_family in FALL.EXE's hall code): the Dark Brotherhood's and the Thieves Guild's. */
#define QUEST_FAMILY_BROTHERHOOD 'L'
#define QUEST_FAMILY_THIEVES 'O'
/* 1 when the quest named so is of that family, case blind. */
int quest_family_is(const char *name, char family);
/* quest_find_site_for_building as the talk window and building_name use it: 1 when a running quest has a place that is this building or a person standing in it; surname the quest person's, or one made from
 * the building when it is a place (a quest residence is "The Surname Residence"). */
int quest_building_site(int region, int index, int block, int record, char *surname, int cap);
/* Whether a quest foe can spawn at this site. Dungeons use the exterior index and -1 for block and record. */
int quest_foe_at_site(const QuestState *q, int foe, int region, int index, int block, int record);
/* The access level op 17 granted the building, while its minutes last (building_access_level: 10 and over opens its door to a lockpicker); 0 for none. */
int quest_building_access(int region, int index, int block, int record, df_u32 now);
const QuestAccess *quest_access(int i);

/* The quest people standing in a building (op 30 put them in a place that is one): the building's block and record in the town at region and index. Each is made a person of the building when
 * it is entered (the seam installs the engine's people hook); their flat carries QUEST_PERSON_TAG, which a use of them is known by. */
/* takeover: the person is one of the building's own people (a quest person of a building type takes over an NPC of it: the original's NPC site); seed picks which. */
/* A person put in a dungeon (block -2) has the point of their quest marker in the game's frame (has_point), when the dungeon is open and has one. */
typedef struct QuestHere { int slot, person, female, faction, takeover; unsigned seed; int has_point; float x, y, z; } QuestHere;
int quest_people_in(int region, int index, int block, int record, QuestHere *out, int cap);
#define QUEST_PERSON_MARK 0x7000
#define QUEST_PERSON_TAG(slot, person) (QUEST_PERSON_MARK + (slot) * QBN_PERSONS + (person))
/* The person a flat's tag names: their id, faction, sex and name; 0 when it names none. */
int quest_person_of_tag(int tag, int *who, int *faction, int *female, char *name, int cap);

/* The words of a quest's letter item (group 9, index 5): its QRC message of the quest that still holds it, filled in; 0 when no running quest has the item. */
int quest_item_text(df_u32 item, char *out, int cap);

/* The faces at the top of the screen (3.11, ops 55, 56, 63 and 64): ten slots of a quest's person or foe. kind 1 person, 2 foe. */
#define QUEST_FACES 10
/* face is the original's byte: bit 7 a woman, bit 6 the name bank, bit 4 a child's (faction 514: KIDS00I0), bits 0..3 the picture. */
typedef struct QuestFace { int used, quest_id, kind, index, face; } QuestFace;
const QuestFace *quest_face(int i);

/* The 64 global states every quest shares (the main story's). */
const df_u8 *quest_globals(void);
void quest_globals_clear(void);
/* A dungeon's action 31 (RDB: a clickable model, Mantellan Crux's sets 36, Lysandus' Tomb's 43): the global state set. */
void quest_global_set(int state);

/* Run the minute-based quest ops. Only live clock ticks play timed sounds. */
void quest_run_minute(int realtime);
/* How many symbols in a quest's text have said nothing since the start (a resource unbound, or no words for it), and in *last the quest and symbol of the latest: a test's sweep counts them. */
unsigned quest_blank_symbols(const char **last);
/* How many minute runs the quests have had: a test counts a pass's. */
unsigned quest_minute_runs(void);
/*
 * The quests for a pass of minutes (time_pass_minutes runs quests_run_all for each one, none while a sentence is served): one run a minute with the game's minute set to that minute, so a timer, a courier's
 * roll (op 76) and the reputation checks fall due at their own minute whatever the batch (a night's rest, a journey). Over QUEST_PASS_RUNS runs the minutes are taken in strides, one run for each,
 * so a journey of months costs no more than a fortnight's rest; the 233 does not run a world walk a minute for two hundred thousand minutes.
 */
#define QUEST_PASS_RUNS 20160
/* state_pass_minutes runs it (state.c). */

/* quests_start_initial: the quest that starts with a new game (_BRISIEN; _TUTOR__ is left out), begun at the first frame of play in the world. */
void quest_start_initial_later(void);
void quest_reset(void);
/* The quests as bytes for a save and back (step 8): the global states, the logbook, the foe counter and each running quest's name, id, faction and what changed since its QBN was read (the
 * states, ops done, foes killed, timers, bound places, persons and items). A quest comes back by reading its QBN again. pack returns the length, or -1 when it does not fit; unpack
 * returns 0 for bytes it cannot read (nothing is then running). */
int quest_pack(df_u8 *out, int cap);
int quest_unpack(const df_u8 *in, int len);
/* quest_start's file part: NAME.QBN read into the first free slot with its id (1..255 not in use); the slot, or -1. Binding to the world is later steps. */
int quest_start(const char *name, int faction);
/* The same from bytes already in memory (a quest of a test). */
int quest_start_bytes(const char *name, const df_u8 *bytes, df_u32 size, int faction);
int quest_count(void);
/* The console command that lists the running quests (cheats_startup registers it). */
void quest_commands(void);
/* 1 while a quest can be started: one of the QUESTS slots is free. What starts a quest nobody asked for (a quest's own child, a guild's invitation) waits for room instead of losing
 * its turn: with every slot taken the child's op was marked done and the invitation spent, and neither quest ever began. */
int quest_room(void);
const QuestState *quest_at(int slot);
/* A quest ended (op 6): its slot and owned foes are removed. */
void quest_end(int slot);
/* Remove world rows left by finished quests in older saves, before the place opens. */
void quest_prune_foes(void);

/* quest_pick_file (func_0004C274): the quest files whose name begins with a letter or the other (0 for none), then '0', then the membership letter ('B' members only, 'C' anyone), whose
 * rank digit is at most the rank, one picked at random into name (9 bytes). 0 when none qualifies. (DAGGER.GRD's hiding of X quests is not read: there is no such file.) */
int quest_pick(char letter, char letter2, char membership, int rank, char *name);
int quest_pick_seeded(char letter, char letter2, char membership, int rank, unsigned seed, char *name);
/* Whether a quest of that name is running (quest_is_active). */
int quest_active(const char *name);
/* The region and location index a running quest's place is bound to, by the quest's file name and the place's number: 1, or 0 when the quest does not run or the place is not bound. */
int quest_place_of(const char *name, int place, int *region, int *index);
/* 1 while a running quest has a place bound to the location at region and index (the whole location or a building of it). */
int quest_location_in_use(int region, int index);
/* What asks the player (a yes/no box) and says the quest's words, set by the game. */
void quest_set_ask(int (*ask)(const char *words, void (*answer)(int yes)));
/* The prince's scene a Daedra's quest (first letter T..Z, 1..9) is offered and answered in (quest_offer_prompt plays his FLC with messages 1000, then 1002 or 1001); with none, or when it
 * cannot be shown, the box of quest_set_ask and quest_set_say is used. */
/* The scene's answer for a yes (the others, 2 and 0, are no and left). */
#define QUEST_SCENE_YES 1
void quest_set_scene(int (*scene)(char code, const char *words, int ask, void (*answer)(int answer)));
/* quest_start and the offer (quest_offer_prompt): the quest is started with the giver's faction when its name has a Y at its sixth place (else none); a name other than S0000xxx
 * and a Y quest or a Daedra's is asked yes or no (QRC 1000), answered by 1002 or 1001, and a no ends it. Returns the slot, -1 for none started (a missing file, a refused name,
 * a quest of that name running, no free slot). */
int quest_begin(const char *name, int faction);

/* The person the player has just spoken to, who a kind-21 person binds to when a quest starts (the last clicked NPC): their id, faction, name and town. */
void quest_set_questor(int who, int faction, const char *name, const char *town);
/* Whether the person already belongs to a quest (a quest giver with a quest does not offer another). */
int quest_person_busy(int who);
/* npc_talk's quest part (click.c 695): the events of talking (28 and 1 and 71 to the quests of the person, 78 by their faction): 1 when a quest took it and the talk window should not open. */
int quest_talk(int who, int faction);

/* A dungeon (a location) has just been loaded: the foes placed there and not yet live are made. */
void quest_location_loaded(int region, int index);
/* Event 2 (a creature died) and 21 (the player hit one): the foe's number, read from the creature's key. Ops 2 count the kills to their number and set their state. */
/* An event of the state (the pack took or lost an item, a spell was cast): ops 3, 5 and 73 watch for them. */
void quest_event(int kind, df_u32 subject, df_u32 other);
/* Whether that building is already the site of a running quest (a bound place's building, a bound person's home): a picker leaves it out before it draws. */
int quest_site_in_use(int region, int index, int block, int record);
void quest_foe_killed(int number);
/* The same, with the dying foe's own container (its corpse's loot): an item the foe carried for the quest (op 39) goes into it. */
void quest_foe_killed_in(int number, df_u32 corpse);
void quest_foe_hit(int number);
int quest_foe_pacified(int number);
/*
 * A living copy of a quest's foe was let go by the world, not killed: one made under the open sky that the player left behind, that went with its place, or that was asked for
 * and could not be made (encounter_place answers 1 for one on its way). A foe an op placed (22, 33) is owed again and is made when the player is next where it belongs; a foe
 * of op 9 or 87 is only one fewer alive. A kept creature (a dungeon's, a building's) never comes here: its row holds it.
 */
void quest_foe_left(df_u32 thing);

/* quest_run_opcodes for every quest: from the frame and from each passing minute. */
void quest_run(void);

/* The states, by hash or index, for tests and the later steps (the timer's state is by its hash). */
int quest_state(int slot, int index);
void quest_set_state(int slot, int index, int value);
int quest_state_by_hash(int slot, df_i32 hash);

#endif
