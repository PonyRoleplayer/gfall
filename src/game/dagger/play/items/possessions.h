#ifndef GFALL_POSSESSIONS_H
#define GFALL_POSSESSIONS_H

/* Public interface for the page controllers in possessions/.
 * Painting is the app adapter's responsibility. No UI pointers enter the save. */
#include "game/dagger/play/play.h"
#include "game/dagger/play/magic/spellbook.h"
#include "game/dagger/play/people/market.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/talkwin.h"

enum { VIEW_NONE, VIEW_INVENTORY, VIEW_SHEET, VIEW_SPELLS, VIEW_BOOK, VIEW_MESSAGE, VIEW_BANK, VIEW_COURT, VIEW_TALK, VIEW_SERVICE, VIEW_POTION, VIEW_SPELLSHOP, VIEW_MAKER, VIEW_ITEMMAKER, VIEW_TRANSPORT, VIEW_LOGBOOK };
enum { ITEM_INFO, ITEM_EQUIP, ITEM_REMOVE, ITEM_USE };
/* PROMPT_STACK is ours: how many of a stack to move (docs/game.md, Taking part of a stack); the question is in offer, the number typed in input. */
enum { PROMPT_NONE, PROMPT_GOLD, PROMPT_NAME, PROMPT_PAGE, PROMPT_SPELL_NAME, PROMPT_ANSWER, PROMPT_OFFER, PROMPT_AMOUNT, PROMPT_ASK, PROMPT_NUMBER, PROMPT_LIST, PROMPT_STACK };
#define LIST_MOST 64
/* How many of a list's rows show at once; the rest scroll. */
/*
 * The list popup (list_popup_open_strings, support.c; DOCUMENTER): PICK00I0.IMG centred (x 60, y 36), the rows in a rectangle of POPUP_W by LIST_SHOWN * POPUP_ROW at (POPUP_X, POPUP_Y), the up
 * arrow (POPUP_ARROW_X, POPUP_UP_Y) and the down arrow (POPUP_ARROW_X, POPUP_DOWN_Y), each POPUP_ARROW_W by POPUP_ARROW_H, and the bar at POPUP_ARROW_X + 0, from POPUP_BAR_Y, POPUP_BAR_W by
 * POPUP_BAR_H; inks 146, the selected row 244.
 */
#define LIST_SHOWN 9
#define POPUP_X 85
#define POPUP_Y 62
#define POPUP_W 140
#define POPUP_ROW 8
#define POPUP_ARROW_X 239
#define POPUP_UP_Y 47
#define POPUP_DOWN_Y 145
#define POPUP_ARROW_W 8
#define POPUP_ARROW_H 9
#define POPUP_BAR_Y 58
#define POPUP_BAR_W 9
#define POPUP_BAR_H 83
#define POPUP_INK 146
#define POPUP_SELECTED_INK 244
/*
 * The rows the pages' lists show at once; the rest scroll, by their arrows and keys as the original's and by the mouse wheel (ours: docs/game-additions.md, The wheel in lists).
 * INVENTORY_ROWS in each of the inventory's two columns (four 38-pixel rows from y 48), SPELL_ROWS in the spellbook's and the spell shop's list, IM_ITEM_ROWS in the item maker's
 * column of items, and the potion maker's ingredients INGREDIENT_COLS across, INGREDIENT_ROWS down, scrolled a row of INGREDIENT_COLS at a time.
 */
#define INVENTORY_ROWS 4
#define SPELL_ROWS 14
#define IM_ITEM_ROWS 4
#define INGREDIENT_COLS 3
#define INGREDIENT_ROWS 4
/* The inventory's two lists by x (inventory_click): the pack's column from INVENTORY_PACK_X0 to INVENTORY_PACK_X1, the other side's (a pile, a chest, a shop) from INVENTORY_OTHER_X. */
#define INVENTORY_PACK_X0 163
#define INVENTORY_PACK_X1 222
#define INVENTORY_OTHER_X 261
/* The character sheet's skill popup: SKILL_ROWS rows at once; only the miscellaneous group (SKILL_GROUP_MISC) is longer, SKILL_MISC_SCROLL_MOST rows more (the 35 skills less the
 * career's 12, less the 16 shown). */
#define SKILL_ROWS 16
#define SKILL_GROUP_MISC 3
#define SKILL_MISC_SCROLL_MOST 7
#define LIST_NAME 24
/* The most a notice, a letter or a quest message holds: the longest quest record is 5628 characters (QUEST_DIALOG_CAP, quests/internal.h), paged NOTICE_LINES lines at a time. */
#define NOTICE_MAX 6144
/* The logbook's views: the running quests' entries, the finished quests (ours) and the notes page (what was copied from the talk window). */
enum { LOGBOOK_QUESTS, LOGBOOK_FINISHED, LOGBOOK_NOTES, LOGBOOK_VIEWS };
/* A notice line with a tab is two columns (the Affiliations box): the text after the tab starts AFFILIATION_RANK_X pixels along the box, the original's x 128; the header is in AFFILIATION_HEADER_INK, the rows in the notice's. */
#define AFFILIATION_RANK_X 128
#define AFFILIATION_HEADER_INK 236
#define NOTICE_LINES 16
#define ASK_LINES 13
typedef struct Possessions {
    int page, underlay, tab, action, scroll[2], selected, skill_group, skill_scroll;
    int prompt, book_page, notice_page, offer_page, painting, casting;
    int drag, drag_offset, repeat_step;
    /* The logbook (logbook.c): the first entry shown, the view (LOGBOOK_QUESTS, LOGBOOK_FINISHED or LOGBOOK_NOTES: the dialog's button cycles them) and how many entries it has. */
    int logbook_first, logbook_view, logbook_count;
    /* The bank's ship list (BANK01I0, the turning ship): 1 while the list is the ships', and the row the pointer is on (the ship shown). */
    int list_ships, list_hover;
    float repeat_time;
    df_u32 remote, book;
    /* A shop session over the inventory (MARKET_*, 0 for none), the total its cost panel shows, and the offer box's words. */
    int trade, price;
    /* The bank over the world: which region's account, the action an amount or a yes is for, and the amount waiting on the yes. */
    int bank_region, bank_op, bank_amount;
    /* The shopkeeper's panel (SERVICE_*) when page is VIEW_SERVICE. */
    int service, service_member;
    char service_label[40];
    unsigned transport_enabled;
    /* The court's case, question, first button frame and pending records. The two answer labels are also used when button art is missing. */
    Court court;
    int court_stage, court_button, court_texts[3], court_text_at;
    char yes[16], no[16];
    /* A list to choose from (list_popup_open_strings): its rows. */
    char list[LIST_MOST][LIST_NAME];
    int list_count, list_top;
    /* The item maker: the inventory tab its list shows and how far it is scrolled. */
    int im_tab, im_scroll;
    /* The spell shop's list: the spell definitions offered. */
    int shop[96], shop_count;
    char offer[NOTICE_MAX];
    char notice[NOTICE_MAX], input[32];
    unsigned revision;
} Possessions;
void possessions_reset(void);
const Possessions *possessions_state(void);
const BookInfo *reading_state(void);
int possessions_open(int page, df_u32 remote);
/* Words laid over the page that is open (a parchment a click takes away), as possessions_message cannot while another page is up. */
void possessions_notice_over(const char *text);
/* logbook_open: the quests' entries, or the notes page when notes is 1 (the notebook key). */
int possessions_logbook_open(int notes);
/*
 * The inventory as a shop (inventory_open's trade mode): the player's pack on the left and, on
 * the right, the shelf's goods for buying or the counter for selling and repair. mode is
 * MARKET_BUY, SELL or REPAIR; shelves a container; shop the building's prices. 0 when refused.
 */
/* The bank's screen (BANK00I0.IMG) for a region's account; 0 when refused. */
int possessions_bank(int region);
/* The spell maker (SPELLMAKER window, INFO01I0.IMG) over the world: the spell begins empty (spellmaker.h); 0 when refused. */
/* inv_use_item: use an item of the pack (an enchanted one fires its powers first). */
int possessions_use(df_u32 id);
int possessions_spellmaker(void);
/* The magic item key: a list of the carried items that cast when used; the pick is used. 0 when there is none. */
int possessions_magic_items(void);
/* The item maker (ITEM00I0.IMG, itemmaker.h) over the world; 0 when refused. */
int possessions_itemmaker(void);
/* The enchantable items of the tab the item maker shows, and the rows of one column of its slots (power 0, side effect 1): their words and the slot a click on them takes out (-1 for a gap). */
int possessions_im_range(int first, df_u32 *ids, int capacity);
int possessions_im_list(df_u32 *ids, int cap);
typedef struct ImRow { char text[48]; int slot, soul; } ImRow;
int possessions_im_rows(int side, ImRow *rows, int cap);
/*
 * The arrest (damage_apply, qkey.c 535): the offer to surrender to the guards (record 15). Yes is the
 * court (crime_guards_or_court with surrendered), No leaves the fight to go on. 0 when refused.
 */
int possessions_surrender(void);
/* A player brought down while guards are about (crime_guards_or_court, not surrendered): the court or the end. */
int possessions_arrested(void);
/*
 * What the court's words say and where it leaves the player. The words are a TEXT.RSC record with the case's
 * macros (%cri %pen %dip %pdg %prn %pcn %cn) said; release puts the player where the court says (RELEASE_*:
 * the street, past the walls, set free), after the sentence's days have passed.
 */
void possessions_set_court(int (*say)(int text, const Court *court, char *out, int cap), void (*release)(int where));
/*
 * The talk window (talk_start, talk_open) over the world, painted by the seam from talkwin_state(). 1 when it opens;
 * 0 when the person will not talk, with *text the record to show as a message (the caller shows it).
 */
int possessions_talk(const TalkWho *who, const TalkPlayer *player, int *text);
/*
 * A shopkeeper's panel (repair_menu_open, service_menu_open, src/lifted/click.c 1150..1200, 710..800): over the world, a few
 * buttons. SERVICE_REPAIR is REPR01I0 (Repair item, Talk, Sell, Exit); the other two are GNRC01I0 (Talk, the service row,
 * Exit) with the service's word, "Banking" or "Sell". What each button does is the game's: the actions below.
 */
/* SERVICE_COVEN is a witches' coven's menu (coven_menu_open: DAED00I0.IMG, Talk, Summon, Quest, Exit; the buttons at (99,51), (99,60) and (99,69), nine pixels each). */
enum { SERVICE_REPAIR = 1, SERVICE_BANK, SERVICE_SELL, SERVICE_GUILD, SERVICE_TAVERN, SERVICE_COVEN };
enum { SERVICE_TALK, SERVICE_DO, SERVICE_REPAIR_ITEM, SERVICE_SELL_ITEMS, SERVICE_JOIN, SERVICE_ROOM, SERVICE_FOOD, SERVICE_SUMMON, SERVICE_QUEST };
int possessions_service(int kind);
enum { TRANSPORT_ON_FOOT, TRANSPORT_RIDE_HORSE, TRANSPORT_RIDE_CART, TRANSPORT_BOARD_SHIP, TRANSPORT_EXIT, TRANSPORT_ROWS };
int possessions_transport(unsigned enabled, void (*choose)(int option));
const short *possessions_transport_rect(int option);
/* A guild hall's menu (guild_menu, GILD0xI0.IMG): Join (not for a member), Talk, the service row carrying label, Exit. */
int possessions_guild(int member, const char *label);
/* A yes or no over the world (msgbox_yes_no_rsc): the words, and the answer (1 yes, 0 no or Escape) given to the callback. 0 when something else is open. */
int possessions_ask(const char *words, void (*answer)(int yes));
/* A number typed (msgbox_prompt_number): the words over the box, the amount (digits only) given to the callback, 0 for Escape. */
/* The same with a number already typed in (msgbox_prompt_number's default). */
int possessions_number_from(const char *words, int initial, void (*answer)(int amount));
int possessions_number(const char *words, void (*answer)(int amount));
/* A book opened to read by its number (book_open: BOOKS\BOKnnnnn.TXT), as using one in the pack does: a library's shelf opens the book chosen from its list. 0 when it cannot be read. */
int possessions_read_open(int record);
/* A list popup over the world: the row clicked (0 on) is given to the callback, -1 for Escape. 0 when something else is open or there are no rows. */
int possessions_list(const char names[][LIST_NAME], int count, void (*pick)(int row));
void possessions_set_service(void (*act)(int what));
/* The potion maker (potionmaker_open, MASK00I0.IMG): the pack's ingredients, the cauldron, Recipes, Mix, Exit. 0 when the player has no ingredients (record 34 is said). */
int possessions_potion(void);
/*
 * The Mages Guild's spell shop (spellshop_open, SPBK01I0.IMG over MASK04I0.IMG): the spells offered (their definition ids) listed to choose from, a click selecting one and
 * its price shown; Buy asks the game to sell the selected one (buy(id)), the window staying up; Enter buys it and leaves; Exit or Escape leaves. 0 when none are offered.
 */
int possessions_spellshop(const int *ids, int count, void (*buy)(int id));
int possessions_trade(int mode, const ShopState *shop, df_u32 shelves);
/* Info on an item, as a click on it in Info mode gives it: the first box in the notice, a second (a recipe's ingredients, an enchanted thing's powers) after the first is let go. */
void possessions_item_info(df_u32 item);
/* The rows on one side of the inventory, with the category applied only to the pack. */
int possessions_inventory_rows(int remote, int first, df_u32 *ids, int capacity);
/*
 * The offer box's words are one variant of a TEXT.RSC record (text_rsc_load picks one at random) with
 * its macros filled in: %a the price, %cpn the shop, %cn the town. The seam knows the town and the
 * shop; without it the record's first variant has only %a put in.
 */
void possessions_set_offer_words(int (*say)(int text, int price, char *out, int cap));
/* A letter of a quest (group 9, index 5, its message the QRC id) read: the words, from the quest that holds it; 0 when none. */
void possessions_set_letter(int (*text)(df_u32 item, char *out, int cap));
int possessions_cast(void);
void possessions_close(void);
/* A parchment over the world. An optional answer callback receives up to 16
 * typed characters, or NULL on cancellation; no callback is serialized. */
int possessions_message(const char *text, void (*answer)(const char *));
int possessions_parchment_ask(void);
/* Offset from a centred box for the courtroom's bottom-anchored questions. */
int possessions_ask_offset(int lines);
/* The text lines of the open question's page, for the box under it (the button row's y is box_button_y of this). */
int possessions_ask_lines(void);
/* A message and, once it is taken away, a yes/no question over the same page (the guild heal's TEXT 350 then 403). 0 when the message could not be shown. */
int possessions_message_then_ask(const char *first, const char *question, void (*answer)(int yes));
/* A message and, once it is taken away and its page closed, a call (a guild person with no service talks after the promotion's box: guild_service_dispatch). 0 when the message could not be shown; the call is then not made. */
int possessions_message_then(const char *first, void (*after)(void));
void possessions_frame(const PlayIn *input);
int possessions_use(df_u32 id);
/* Wrapped message lines; returns the total, filling at most capacity from first.
 * With out=0, only counts. Drawing and paging share this geometry. */
/* The text width in pixels for a line: the notice then fits its lines to the parchment, not to 40 letters. */
void possessions_set_measure(int (*measure)(const char *text));
int notice_lines(const char *text, int first, char out[][96], int capacity);
void spell_scrollbar(int *top, int *height);
/* Adapter fills one slot number per 110x184 doll pixel, 255 for no item. */
df_u8 *doll_owners(void);
#endif
