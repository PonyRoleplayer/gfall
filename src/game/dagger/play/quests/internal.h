#ifndef GFALL_QUEST_INTERNAL_H
#define GFALL_QUEST_INTERNAL_H

#include "game/dagger/tables/settings.h"
#include "quest.h"

/* The most a quest message or a letter holds once its names are put in: the longest record of the quests' .QRC files is 5628 characters (S0000011.QRC 1010), the next ones under 2100. A shorter buffer cut a letter off. */
#define QUEST_DIALOG_CAP 6144

/* Shared by quest modules. persist.c encodes each field explicitly. */
typedef struct FinishedQuest {
    int used;
    df_u32 minute;
    char text[FINISHED_TEXT];
} FinishedQuest;

typedef struct QuestRuntime {
    QuestState slots[QUESTS];
    df_u8 globals[64];
    LogSlot log[LOG_SLOTS];
    Rumour rumours[RUMOURS];
    QuestFace faces[QUEST_FACES];
    QuestAccess access[QUEST_ACCESS];
    FinishedQuest finished[FINISHED_MOST];
} QuestRuntime;

typedef struct QuestTextHooks {
    int (*read)(const char *quest, int message, int in_text_rsc, char *out, int cap);
    void (*say)(const char *text);
    int (*ask)(const char *words, void (*answer)(int yes));
    /* A prince's scene (his animation with the words): the quest's first letter, the words, whether it asks (the answer: 1 yes, 2 no, 0 left); 0 when it cannot be shown. */
    int (*scene)(char code, const char *words, int ask, void (*answer)(int answer));
} QuestTextHooks;

extern QuestRuntime quest_runtime;
extern int quest_foe_counter;
extern const QuestWorld *quest_world;
/* The quest ops (quest-machine.md 3.x), by what each does; the numbers are the files'. Ops 58, 59, 82 and 84 are the curse ops (docs/curses.md). A face op below QOP_FACE_FIRST_FOE is a person's. */
/* Op 29 (ask yes or no): its operands are the state set with no beside the state set with yes, and the question's QRC id; the yes state is 1, the no state 2 (prompt_answer). */
#define QOP_ASK_MESSAGE_ARG 3
/*
 * The ops that events and talk answer rather than run (events.c; quest-machine.md 3.x): a person talked to, one paid, an item given to one, a faction's person talked to, an item the pack took and
 * one put down, a spell cast, a foe killed and a foe hit.
 */
#define QOP_FOE_KILLED 2
#define QOP_FOE_HIT 21
#define QOP_ITEM_TAKEN 3
#define QOP_ITEM_DROPPED 5
#define QOP_GIVE_TO_PERSON 1
#define QOP_TALK_PERSON 28
#define QOP_PAY_PERSON 71
#define QOP_SPELL_CAST 73
#define QOP_TALK_FACTION 78
/* The flags of a QBN record (qbn.h), as the machine reads and writes them: a place or an item hidden from the talk topics (op 11), a person's the same; a person shown in a house's list, one the
 * talk passes through, one a building is opened for (ops 46, 48, 82, 81); a place opened by op 81. */
#define QBN_TOPIC_HIDDEN 128
#define QBN_PERSON_TOPIC_HIDDEN 0x8000
#define QBN_PERSON_OFF_STAGE 0xA00
#define QBN_PERSON_TALK_THROUGH 0x2000
#define QBN_PERSON_OPENS_BUILDING 0x4000
#define QBN_PERSON_FACTION_ONLY 0x100
#define QBN_PLACE_OPENED 64
/* A timer's flags (quest_timer_update, quest-machine.md 2.9): bits 0 and 1 latch its state when it expires, bit 1 makes it a pulse of one run, bit 2 toggles it, bit 3 restarts it, bit 4 doubles
 * its delay, bit 6 is set while it runs and bit 7 is the state it sets. QBN_TIMER_NO_LINKS (0x300) is the file's marker for a timer with no places. */
#define QTIMER_LATCH 1
#define QTIMER_PULSE 2
#define QTIMER_TOGGLE 4
#define QTIMER_RESTART 8
#define QTIMER_DOUBLE 16
#define QTIMER_RUNNING 64
#define QTIMER_EXPIRED 128
#define QBN_TIMER_NO_LINKS 0x300
/* A timer's kind (the QBN timer's type byte, quest-machine.md 2.8): its delay is a draw between its two numbers, its first number, or a journey's time: to its first place (2, and 4 the
 * same), between its two places, or to the first and on to the second. */
enum { QTIMER_KIND_RANDOM = 0, QTIMER_KIND_FIXED = 1, QTIMER_KIND_TO_PLACE = 2, QTIMER_KIND_BETWEEN = 3, QTIMER_KIND_TO_PLACE_AGAIN = 4, QTIMER_KIND_THERE_AND_ON = 5 };
/* The operands of the spawn ops (QOP_SPAWN_REPEAT and its kin): the chance in a hundred at each period, and how many more are to come (-1 without end). */
#define QARG_SPAWN_CHANCE GSI(QARG_SPAWN_CHANCE)
#define QARG_SPAWN_COUNT 4
/* A QBN person of kind -8 is a faction with no body (quest_init_person, quest-machine.md 2.4): nobody to stand anywhere. */
#define QBN_PERSON_KIND_FACTION (-8)
/* The other kinds of a QBN person (quest_init_person, quest-machine.md 2.4): the questor (the NPC who offered the quest); one of a faction (-1); a person linked to another of the quest:
 * of its gender (-7), of its building's faction (-5), an enemy (-4) or an ally (-3) of it; anyone in a building below a house (-6); 0 and up a building type, 40 never. */
#define QBN_PERSON_KIND_QUESTOR 21
#define QBN_PERSON_KIND_OF_FACTION (-1)
#define QBN_PERSON_KIND_ALLY (-3)
#define QBN_PERSON_KIND_ENEMY (-4)
#define QBN_PERSON_KIND_LIKE_FACTION (-5)
#define QBN_PERSON_KIND_ANYONE (-6)
#define QBN_PERSON_KIND_LIKE_GENDER (-7)
#define QBN_PERSON_KIND_NEVER 40
/* Kind -4 with this faction number: a faction the player stands badly with. */
#define QBN_FACTION_DISLIKED 10000
/* A QBN person's flags beside the ones above: the low byte says the town (0 this one, 255 this or another by a coin, else another), the sex asked for, and what is kept of the word at
 * the quest's start. */
#define QBN_PERSON_TOWN 0xff
#define QBN_PERSON_TOWN_EITHER 255
#define QBN_PERSON_FEMALE 0x200
#define QBN_PERSON_MALE 0x400
#define QBN_PERSON_FLAGS_KEPT 0x0fff
/* A QBN place's p2 is read as an unsigned word (a marker's kind; 2 is taken as 1). */
#define QBN_PLACE_P2_WORD 0xffff
/* A timer's flag bit 10 of the file, cleared with the expired bit as a quest starts. */
#define QTIMER_FILE_BIT_10 1024
/* Binding the persons: the passes over them while some wait for a linked person, the towns tried for one, and the numbers our seeds are mixed with (ours: a person is the same person at
 * every load). */
#define QUEST_PERSON_PASSES 21
/* The empty passes a place is allowed before its quest fails (quest_init_place: tries counts only empty passes; at 100, TEXT.RSC 600). */
#define QUEST_PLACE_PASSES 100
#define QUEST_PERSON_TRIES 50
#define QUEST_SEED_PER_QUEST 977
#define QUEST_SEED_PER_PERSON 131
#define QUEST_SEED_PER_TRY 7919u
#define QUEST_SEED_PERSON_MARKER 200
#define QUEST_SEED_PER_PLACE 31
#define QUEST_SEED_PER_EXTRA 7
#define QUEST_SEED_ITEM_MARKER 100
/* A place's marker number as the binding keeps it starts here (the file's id word); below it the place has no marker of its own. */
#define QBN_PLACE_MARKER_FIRST 0xFA01
/* A resident of a quest's house is named from this seed, the block and the record (ours: the same name at every visit). */
#define QUEST_HOUSE_NAME_SEED 0x50000000
#define QUEST_HOUSE_NAME_PER_BLOCK 251
/* A quest's items: group 100 names one of the four item templates op 75 sets (quest-machine.md 2.10); a group left to chance is drawn this many times at most for one that exists. */
#define QBN_ITEM_GROUP_TEMPLATE 100
#define QUEST_TEMPLATES 4
#define QUEST_ITEM_GROUP_TRIES 200
/* A bound person's id (QuestPerson.who): this bit, the quest's slot above the person's index. */
#define QUEST_PERSON_WHO 0x40000000u
#define QUEST_PERSON_WHO_SLOT 8
/* The reward's gold (quest_reward_gold): the questor's level counted to 10 at most, the faction's power (50 with none) plus 50, the region's price by half plus 500, a draw of 150 to
 * 200 a level, over 1000 and a hundred. */
#define QUEST_GOLD_LEVEL_MOST 10
#define QUEST_GOLD_POWER_PLAIN 50
#define QUEST_GOLD_POWER_ADD 50
#define QUEST_GOLD_PRICE_ADD 500
#define QUEST_GOLD_LEVEL_LOW 150
#define QUEST_GOLD_LEVEL_HIGH 200
#define QUEST_GOLD_PRICE_DIV 1000
/* The made thing's name into QuestItem.said: when it is made, and at a load. */
void quest_item_keep_name(QuestState *q, int i);
/* A foe's =foe_ name: one of this many banks for a creature (journal.c), and the seed it is drawn from, by quest and foe (ours: the original seeds it by the foe's object). */
#define QUEST_FOE_NAME_BANKS 3
#define QUEST_FOE_NAME_SEED 0x464F45u
#define QUEST_FOE_NAME_PER_QUEST 64u
/* A symbol's name runs to this many characters (its forms are quest.h's QSYMBOL_FORM_*). */
#define QSYMBOL_NAME_MOST 20
/* A rumour's flags and how long each kind is told (quest.h, Rumours): the questor's own (2) for 180 days, the news (4 a start, 8 an end) for 30. The questor's two lines. */
#define RUMOUR_QUESTOR 2
#define RUMOUR_START 4
#define RUMOUR_NEWS 12
#define RUMOUR_QUESTOR_DAYS 180u
#define RUMOUR_NEWS_DAYS 30u
#define QUEST_TEXT_QUESTOR_PLEASED 1008
#define QUEST_TEXT_QUESTOR_LET_DOWN 1009
/* A quest face's byte (quest-hooks.md 3.11): a woman, the second bank of faces (by region), a child (faction 514's people), and one of ten pictures in the low bits. */
#define QFACE_WOMAN 0x80
#define QFACE_SECOND_BANK 0x40
#define QFACE_CHILD 0x10
#define QFACE_PICTURES 10
#define QFACE_BANK_RUN_FIRST 43
#define QFACE_BANK_RUN_LAST 56
#define FACTION_CHILDREN 514
/* A quest's file name has eight characters (S0000977, M0B00Y16); a running quest has an id of its own below this; a quest picked with this for a seed is picked by the game's dice. */
#define QBN_NAME_CHARS 8
#define QUEST_IDS 256
#define QUEST_PICK_BY_CHANCE 0xffffffffu
/* More of a quest's own lines (QRC ids the machine says itself): the rumour of its start, and what the questor says to a no and to a yes. */
#define QUEST_TEXT_STARTED 1005
#define QUEST_TEXT_OFFER 1000
/* TEXT.RSC's line for a quest that found no place for one of its sites and ended at its start. */
#define QUEST_TEXT_NO_SITE 600
/* The characters of a quest's file name that say who may be offered it (quest-machine.md 1.x): the membership asked, the rank at the least, and 'Y' for a quest asked yes or no. */
#define QBN_NAME_MEMBERSHIP 2
#define QBN_NAME_RANK 3
#define QBN_NAME_ASKED 5
#define QUEST_TEXT_REFUSED 1001
#define QUEST_TEXT_ACCEPTED 1002
/* An op's message word: bit 15 set names a TEXT.RSC record in the low 15 bits, clear a record of the quest's own QRC (quest_show_message). */
#define QBN_MESSAGE_ID 0x7fff
#define QBN_MESSAGE_TEXT_RSC 0x8000
/* The bit that tells an ASCII letter's case: two names compared without it are the same name. */
#define ASCII_CASE_BIT 32
/* A quest's journey estimate (quest_travel_minutes): the route's minutes plus QUEST_TRAVEL_PAD, times QUEST_TRAVEL_NUM over 2^QUEST_TRAVEL_SHIFT (a half more), and a week more for each end that is a far kind. */
#define QUEST_TRAVEL_PAD 2880
#define QUEST_TRAVEL_NUM 384
#define QUEST_TRAVEL_SHIFT 8
#define QUEST_FAR_PLACE_MINUTES 10080
/* The quests' global states (quest_runtime.globals): the number a state's value is taken from, 6 bits. */
#define QUEST_GLOBALS 64
/* The texts of a quest's end and rewards (TEXT.RSC/QRC ids the machine says itself): the reward box, and the rumours of a quest lost and won; rumour flags 8: ended. */
#define QUEST_TEXT_REWARD 1004
#define QUEST_TEXT_LOST 1006
#define QUEST_TEXT_WON 1007
#define QUEST_RUMOUR_ENDED 8
/* The reputation a reward gives with the quest's faction, and the foes a repeating op makes at once at most. */
#define QUEST_REWARD_REPUTATION 5
#define QUEST_FOES_AT_ONCE 16
/* A foe's thing key takes its copy number in four bits. */
#define QUEST_FOE_COPY_MASK 15
enum {
    QOP_PLACE_ITEM = 0,
    QOP_REWARD = 4,
    QOP_END = 6,
    QOP_CLEAR_STATES = 7,
    QOP_START_QUEST = 8,
    QOP_SPAWN_REPEAT = 9,
    QOP_TOPICS_SHOW = 10,
    QOP_TOPICS_HIDE = 11,
    QOP_TIMER_START = 12,
    QOP_TIMER_STOP = 13,
    QOP_DAY_RANGE = 16,
    QOP_GRANT_ACCESS = 17,
    QOP_REVEAL_PLACE = 19,
    QOP_REVEAL_PLACE_2 = 20,
    QOP_PLACE_FOE = 22,
    QOP_LOG_SET = 23,
    QOP_LOG_REMOVE = 24,
    QOP_COUNTDOWN = 25,
    QOP_GIVE_ITEM = 26,
    QOP_REVEAL_LOCATION = 27,
    QOP_ASK_YES_NO = 29,
    QOP_MOVE_PERSON = 30,
    QOP_MINUTE_RANGE = 31,
    QOP_PLACE_FOE_2 = 33,
    QOP_SET_ONE_OF = 34,
    QOP_CLEAR_AND_NEXT = 35,
    QOP_DELETE_ITEM = 36,
    QOP_REPUTATION_AT_LEAST = 37,
    QOP_FOE_CARRIES = 39,
    QOP_IN_PLACE = 43,
    QOP_DELETE_PERSON = 44,
    QOP_HIDE_PERSON = 46,
    QOP_SHOW_PERSON = 48,
    QOP_CURE_DISEASES = 49,
    QOP_PLAY_MOVIE = 50,
    QOP_SAY = 51,
    QOP_ALL_OF = 52,
    QOP_ANY_OF = 53,
    QOP_FORGET_ITEM = 54,
    QOP_FACE_PERSON_ON = 55,
    QOP_FACE_PERSON_OFF = 56,
    QOP_ITEM_USED = 57,
    QOP_OP_58 = 58,
    QOP_OP_59 = 59,
    QOP_CHANGE_REPUTATION = 61,
    QOP_FACE_FOE_ON = 63,
    QOP_FACE_FOE_OFF = 64,
    QOP_LEGAL_REPUTATION = 65,
    QOP_PACIFY_FOE = 68,
    QOP_CARRIES_ALL = 70,
    QOP_INFECT = 72,
    QOP_TEMPLATE_ITEMS = 75,
    QOP_DELIVER_LATER = 76,
    QOP_LEVEL_AT_LEAST = 77,
    QOP_FACTION_REPUTATION = 79,
    QOP_SHOW_MESSAGE = 80,
    QOP_OPEN_BUILDING = 81,
    QOP_OP_82 = 82,
    QOP_TELEPORT_PLAYER = 83,
    QOP_OP_84 = 84,
    QOP_SOUND = 60,
    QOP_CAST_ON_FOE = 69,
    QOP_FACTION_FLAG_SET = 85,
    QOP_FACTION_FLAG_CLEAR = 86,
    QOP_RESPAWN_FOE = 87,
    QOP_FACE_FIRST_FOE = 60
};

extern QuestTextHooks quest_text_hooks;

/* Binding and world resources. */
int quest_location_is_dungeon(int type);
/*
 * A town's services, as the map's table has them (QuestWorld.region_table) and FALL.EXE's quest_pick_location reads them for a building place (quests-math.md: D_00187EE4 and
 * location_has_service): the bit a town has set when it has a building of the type, by building type 0..16; 0 for a type with no bit (an armourer's is never read, a house for sale is
 * redrawn), where any town is a candidate. A temple is any bit of the first byte, the temples by god. The bits are the map's (MAP_SERVICE_*, formats/dungeon.h).
 */
#define QUEST_SERVICE_TYPES 17
#define QUEST_SERVICE_BITS { MAP_SERVICE_ALCHEMIST, 0, 0, MAP_SERVICE_BANK, MAP_SERVICE_BANK, MAP_SERVICE_BOOKS, MAP_SERVICE_CLOTHES, MAP_SERVICE_CLOTHES, MAP_SERVICE_GEMS, \
    MAP_SERVICE_GENERAL, MAP_SERVICE_LIBRARY, MAP_SERVICE_MAGES, MAP_SERVICE_PAWN, MAP_SERVICE_WEAPONS, MAP_SERVICE_TEMPLES, MAP_SERVICE_TAVERN, MAP_SERVICE_PALACE }
int quest_bind_resources(int slot);
void quest_repair_places(QuestState *q);
int quest_repeat_place(const QuestState *q, const QbnOp *repeat);
int quest_marker_point(const QuestState *q, int place, int record, int extra, float *x, float *y, float *z);
void quest_spawn_foe(QuestState *q, int f);
void quest_forget_foe(const QuestFoe *foe);
void quest_set_foe_pacified(QuestFoe *foe, int pacified);
void quest_cast_on_foe(const QuestFoe *foe, int spell);
void quest_remove_foe(const QuestFoe *foe);
/* The caster magic_apply takes for the player (the spells the player casts). */
#define QUEST_CASTER_PLAYER (-1)
/* The flag ops 85 and 86 set and clear on a person's faction (a faction's flags are the FACTION.TXT's; nothing in FALL.EXE reads this bit, so it is not kept). */
#define FACTION_FLAG_QUEST 0x200
void quest_make_item(QuestState *q, int i);
int quest_item_carried(df_u32 id);
void quest_item_forget(QuestState *q, int n);
int quest_in_place(const QuestState *q, int n);
void quest_put_item_down(QuestState *q, int i);
void quest_foe_dropped(QuestState *q, int f, df_u32 corpse);
/* Journal and text. */
void logbook_forget_quest(int id);
/* The quest in slot ends: its log is kept as a finished entry (before it is forgotten). */
void logbook_finish(int slot);
void logbook_repair(void);
void quest_face_set(const QuestState *q, int kind, int index, int on);
void quest_rumour_add(int slot, int message, int target, int flags);
void quest_rumour_questor(int slot, int rewarded);
void quest_show_message(const QuestState *q, int message);
/* Shared interpreter operations. */
void quest_timer_start(QuestState *q, int t);
int quest_arg_state(const QuestState *q, const QbnOp *op, int n);
void quest_arg_set(QuestState *q, const QbnOp *op, int n, int value);
void quest_op_done(QuestState *q, QbnOp *op);

void quest_reset_questor(void);
void quest_reset_initial_start(void);
void quest_item_template_set(int slot, int group, int index);
void quest_item_templates_clear(void);

#endif
