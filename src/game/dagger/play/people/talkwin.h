#ifndef GFALL_TALKWIN_H
#define GFALL_TALKWIN_H

#include "game/dagger/play/people/talk.h"

/*
 * The talk window's behaviour: what talk_update, talk_draw and the 19 buttons of talk_buttons do (src/lifted/talk.c
 * 228..720, 805..1300, src/hand/func_00014AE8.c talk_open, func_0001889E.c talk_draw_tell_list), without drawing.
 * Slice 6 of people and law (docs/game-people.md), over slice 6's rules (talk.c). The seam paints the window
 * from this state on TALK01I0.IMG and answers the clicks here. Everything the window knows of the world comes
 * through TalkWinWorld, so it runs on the host with a stand-in.
 *
 * The window is one conversation: the tone (polite, normal, blunt), the way of asking (tell me about, where
 * is), the tab (places, people, things, work), the list under them and the question it makes, OKAY to ask,
 * and the log of what was asked and answered. Clicks are strictly inside a button's rectangle, as the original's.
 * The quest topics are in "Tell me about" (value 1000 and up); the quests' places and people in Where is wait for them to stand in a town (the lists stay empty). the copy to the logbook, the news
 * (the original reads rumours its region events write).
 */

/* The most of an answer the copy button holds. */
#define TW_LAST 2048
#define TW_ITEMS 96
#define TW_ITEM_TEXT 65
#define TW_LINES 160
#define TW_LINE 100
#define TW_QUESTION 8
/* Rows of the list shown at once (talk_list_bottom = top + 13), and of the answer. */
#define TW_LIST_ROWS 14
#define TW_CATEGORY_ROWS 15
#define TW_LIST_WIDTH 95
#define TW_ANSWER_ROWS 18

typedef struct TalkWinSay {
    /* What is asked about (%key) and the place named (%loc; the town a regional answer names, %fcn), the tone, and the hint already said (%hnt). */
    const char *key, *loc, *hint;
    int tone;
    int faction;
    /* The person's disposition (%n names them above 0, else the address word by the tone) and whether no question has been asked yet (%1com). */
    int disposition, first;
    /* The building a where-is is about (0 for a regional question), so the seam can say which way it lies. */
    unsigned building;
} TalkWinSay;

typedef struct TalkWinWorld {
    /* The town's buildings, each with its distance from the player now (building_distance); how many, 0 away from a town. */
    int (*buildings)(TalkBuilding *out, int cap);
    /* The sign over a door (building_name). */
    void (*building_name)(unsigned id, char *out, int cap);
    /* town_has_building: a building of this faction (by_type 0) or type (1) stands in this town. */
    int (*town_has)(int key, int by_type);
    /* talk_find_regional: a place elsewhere in the region with the service a Regional row (index) asks after, drawn by talk_regional_pick; its name in out. 0 when the region has none. */
    int (*regional_found)(int index, char *out, int cap);
    /* How far the building is from the player now, in the game's units. */
    int (*distance)(unsigned building);
    /* The NPC has offered to write the destination on the town map. */
    void (*note_building)(unsigned building);
    /* rumor_pick_news: one piece of news for the faction; 0 when none. */
    int (*news)(int faction, char *out, int cap);
    /* The quests' topics of "Tell me about" (a name and its answer, by number), and the rumour the person who gave a quest tells in their greeting (rumor_find_for_npc); 0 for none. */
    int (*topic_count)(unsigned npc);
    int (*topic_name)(unsigned npc, int i, char *out, int cap);
    int (*topic_answer)(unsigned npc, int i, char *out, int cap);
    int (*rumour_for)(unsigned npc, char *out, int cap);
    /* The quests' people of the town the window is in who stand in a building (the Where-is PEOPLE tab, talk_add_quest_topics(5)): how many, an i-th one's name, and the key of the building they stand in (0 for none). */
    int (*people_count)(unsigned npc);
    int (*person_name)(unsigned npc, int i, char *out, int cap);
    unsigned (*person_building)(unsigned npc, int i);
    /* A record said with its macros filled in; the length, or -1. */
    int (*say)(int text, const TalkWinSay *ctx, char *out, int cap);
    /* The width of text in the window's font. */
    int (*width)(const char *text);
    /* The player is out in the streets, and the region the town is in. */
    int outdoors, region;
    /* No work can be given here (a dungeon, or quest_find_potential_questor found no one). */
    int no_work;
} TalkWinWorld;

typedef struct TwItem {
    char text[TW_ITEM_TEXT];
    /* A category, a topic's index, a regional entry's number, an organisation's number; -1 for "Previous List". */
    int value;
} TwItem;

typedef struct TalkWin {
    int open;
    TalkState talk;
    TalkPlayer player;
    TalkWho who;
    int tone, mode, tab;
    /* Places: the categories are shown until one is picked (talk_showing_categories); the category picked. */
    int categories, category;
    /* The selected row, the first one shown and how many there are; a list's own horizontal scroll. */
    int row, top, count, scroll_x;
    TwItem item[TW_ITEMS];
    /* Local rows store topic indices. Names are resolved for display or when selected. */
    unsigned short local_topic[TALK_TOPICS];
    TalkTopic topic[TALK_TOPICS];
    int topic_count;
    TalkBuilding building[TALK_TOPICS];
    int building_count;
    char answer[TW_LINES][TW_LINE];
    unsigned char asked[TW_LINES];
    int answer_count, answer_scroll;
    char question[TW_QUESTION][TW_LINE];
    int question_count;
    /* The window closes after this text: a hostile greeting (record shown as a message). */
    int done;
    /* A question has been asked (talk_flags bit 2 cleared, talk.c 681..692): %1com is the greeting before the first, the acknowledgement after. */
    int asked_any;
    /* What the person said last, unwrapped, for the Copy to logbook button (D_001966BB: set by each answer, empty when the window opens). */
    char last[TW_LAST];
    unsigned revision;
} TalkWin;

void talkwin_world(const TalkWinWorld *world);
/*
 * talk_start and talk_open: 1 when the window opens (the greeting is the first line said). 0 when the person will not
 * talk: *text is the record to show as a message (TALK_TEXT_*, or a hostile greeting).
 */
int talkwin_open(const TalkWho *who, const TalkPlayer *player, int *text);
const TalkWin *talkwin_state(void);
int talkwin_item(int row, TwItem *out);
void talkwin_close(void);

/* A click at a classic pixel (strictly inside a rectangle counts). 1 when the window is still open. */
int talkwin_click(int x, int y);
/* Keys: Enter asks, Up and Down scroll the list (PgUp and PgDn ten), Escape goes back or leaves. */
enum { TW_KEY_ENTER = 1, TW_KEY_UP, TW_KEY_DOWN, TW_KEY_PGUP, TW_KEY_PGDN, TW_KEY_ESC };
int talkwin_key(int key);
/*
 * The mouse wheel (ours: docs/game-additions.md, The wheel in lists): notches as PlayIn.wheel, above 0 toward the top, a row a notch. With the pointer at classic x right of the
 * list's arrows (TB_LIST_UP's right edge) the answers scroll, anywhere else the list (pass -1 for no pointer); the selected row stays. 1 when something moved.
 */
int talkwin_wheel(int notches, int x);

/* The buttons' rectangles (x0, y0, x1, y1 exclusive of the edge), by talk_buttons' order, for the painter. */
enum { TB_TELL, TB_WHERE, TB_PLACES, TB_PEOPLE, TB_THINGS, TB_WORK, TB_POLITE, TB_NORMAL, TB_BLUNT,
       TB_COPY, TB_GOODBYE, TB_LIST_UP, TB_LIST_DOWN, TB_LIST_LEFT, TB_LIST_RIGHT, TB_LIST,
       TB_ANSWER_UP, TB_ANSWER_DOWN, TB_OKAY, TB_COUNT };
const short *talkwin_button(int button);
/* The question's key: what the selected row calls itself (talk_key_text). */
const char *talkwin_key_text(void);

#endif
