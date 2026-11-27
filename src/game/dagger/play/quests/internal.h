#ifndef GFALL_QUEST_INTERNAL_H
#define GFALL_QUEST_INTERNAL_H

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
void quest_foe_dropped(QuestState *q, int f);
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
