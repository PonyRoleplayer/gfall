#include "internal.h"
#include "engine/core/log.h"
#include "game/dagger/play/character/chargen.h"

static void (*g_answer)(const char *);
/* Messages waiting behind the one shown (a service that has several things to say). */
static char g_queue[4][sizeof(possessions_view.notice)];
static int g_queued;
/* The question waiting behind a message (possessions_message_then_ask). */
static char g_after_ask[sizeof(possessions_view.offer)];
static void (*g_after_cb)(int);
/* What to do once the message is taken away and its page closed (possessions_message_then). */
static void (*g_after_do)(void);

/* A dialog over the world: the message page already up and between questions is used again (an answer's follow-up), else one is opened. */
static int dialog_ready(void)
{
    if ((possessions_view.page == VIEW_MESSAGE || possessions_view.page == VIEW_POTION || possessions_view.page == VIEW_SPELLSHOP || possessions_view.page == VIEW_MAKER || possessions_view.page == VIEW_ITEMMAKER) && !possessions_view.prompt) { return 1; }
    return !possessions_view.page && possessions_open(VIEW_MESSAGE,0);
}

static void (*g_ask_cb)(int yes);
static void (*g_number_cb)(int amount);
static void (*g_list_cb)(int row);
/* The ship list's rows (bank_draw_ship_list, bank.c): the prices at x SHIP_LIST_X0 (+ the text), seven pixels a row from y SHIP_LIST_Y, within SHIP_LIST_X1. */
#define SHIP_LIST_X0 51
#define SHIP_LIST_X1 160
#define SHIP_LIST_Y 38
#define SHIP_LIST_ROW 7

int possessions_list(const char names[][LIST_NAME], int count, void (*pick)(int row))
{
    int i;

    /* Over the bank too: its Buy House and Buy Ship lists (bank_buy_house_click, bank_buy_ship_click) opened nowhere until 2026-11-30, and nothing could be bought. */
    if (!names || count < 1 || count > LIST_MOST || !pick || (!dialog_ready() && !(possessions_view.page == VIEW_BANK && !possessions_view.prompt))) { return 0; }
    for (i = 0; i < count; i++) { df_copy(possessions_view.list[i],names[i],LIST_NAME); }
    possessions_view.list_count = count; possessions_view.list_top = 0; possessions_view.list_hover = 0; possessions_view.prompt = PROMPT_LIST; g_list_cb = pick; possessions_view.revision++;
    return 1;
}

int possessions_ask(const char *words, void (*answer)(int yes))
{
    if (!words || !*words || !answer || !dialog_ready()) { return 0; }
    df_copy(possessions_view.offer,words,sizeof(possessions_view.offer));
    possessions_view.offer_page = 0;
    df_copy(possessions_view.yes,"Yes",sizeof(possessions_view.yes)); df_copy(possessions_view.no,"No",sizeof(possessions_view.no));
    possessions_view.prompt = PROMPT_ASK; g_ask_cb = answer; possessions_view.revision++;
    return 1;
}

/* A message and, once it is taken away, a yes/no question: two boxes in a row, as guild_heal says TEXT 350 and then asks 403. */
int possessions_message_then_ask(const char *first, const char *question, void (*answer)(int yes))
{
    if (!question || !*question || !answer || !possessions_message(first,0)) { return 0; }
    df_copy(g_after_ask,question,sizeof(g_after_ask)); g_after_cb = answer;
    return 1;
}

int possessions_message_then(const char *first, void (*after)(void))
{
    if (!after || !possessions_message(first,0)) { return 0; }
    g_after_do = after;
    return 1;
}

int possessions_number(const char *words, void (*answer)(int amount))
{
    return possessions_number_from(words, 0, answer);
}

int possessions_number_from(const char *words, int initial, void (*answer)(int amount))
{
    if (!words || !*words || !answer || !dialog_ready()) { return 0; }
    df_copy(possessions_view.offer,words,sizeof(possessions_view.offer)); possessions_view.input[0] = 0;
    if (initial > 0) { log_format(possessions_view.input,sizeof(possessions_view.input),"%d",initial); }
    possessions_view.prompt = PROMPT_NUMBER; g_number_cb = answer; possessions_view.revision++;
    return 1;
}

int possessions_message(const char *text, void (*answer)(const char *))
{
    /* A message said while another is up waits its turn (up to four); said over an answered question it is shown at once. */
    /* Over a window that is up (the potion maker, the spell shop), the words are shown over it. */
    if (text && *text && (possessions_view.page == VIEW_POTION || possessions_view.page == VIEW_SPELLSHOP) && !possessions_view.prompt && !possessions_view.notice[0]) {
        df_copy(possessions_view.notice,text,sizeof(possessions_view.notice)); possessions_view.notice_page = 0; possessions_view.revision++; return 1;
    }
    if (text && *text && possessions_view.page == VIEW_MESSAGE && !possessions_view.prompt) {
        if (!possessions_view.notice[0]) { df_copy(possessions_view.notice,text,sizeof(possessions_view.notice)); possessions_view.notice_page = 0; possessions_view.revision++; return 1; }
        if (g_queued < 4) { df_copy(g_queue[g_queued++],text,sizeof(g_queue[0])); return 1; }
        return 0;
    }
    if (!text || !*text || possessions_view.page || !possessions_open(VIEW_MESSAGE,0)) { return 0; }
    df_copy(possessions_view.notice,text,sizeof(possessions_view.notice)); g_answer = answer;
    if (answer) { possessions_view.prompt = PROMPT_ANSWER; }
    possessions_view.revision++;
    return 1;
}

static void submit_answer(int accepted)
{
    char text[32];
    void (*callback)(const char *);
    df_copy(text,possessions_view.input,sizeof(text)); callback = g_answer; g_answer = 0;
    possessions_close();
    if (callback) { callback(accepted ? text : 0); }
}

/* The parchment's text width in pixels, measured by the app's font; none until it is set (then 40 letters a line). */
static int (*g_measure)(const char *text);
void possessions_set_measure(int (*measure)(const char *text)) { g_measure = measure; }
#define NOTICE_PIXELS 250

/* How much of the line at text, length letters long, fits the parchment: all of it, else up to its last space that fits (a word longer than the box is cut where it stops fitting). */
static int fit(const char *text, int length)
{
    char probe[96];
    int n, k, best, limit;

    if (!g_measure) {
        if (length <= 40) { return length; }
        for (n = 40; n > 0; n--) { if (text[n] == ' ') { return n; } }
        return 40;
    }
    best = 0; limit = length > 95 ? 95 : length;
    for (n = 1; n <= limit; n++) {
        for (k = 0; k < n; k++) { probe[k] = text[k]; }
        probe[n] = 0;
        if (g_measure(probe) > NOTICE_PIXELS) { break; }
        best = n;
    }
    if (best == length) { return length; }
    if (text[best] == ' ') { return best; }
    for (n = best; n > 0; n--) { if (text[n] == ' ') { return n; } }
    return best > 0 ? best : 1;
}

int notice_lines(const char *text, int first, char out[][96], int capacity)
{
    int count, length, n, split;
    count = 0;
    while (*text) {
        while (*text == '\n' || *text == ' ') { text++; }
        if (!*text) { break; }
        for (length = 0; text[length] && text[length] != '\n' && length < 95; length++) { }
        split = fit(text,length);
        if (out && count >= first && count-first < capacity) {
            for (n = 0; n < split; n++) { out[count-first][n] = text[n]; }
            while (n && out[count-first][n-1] == ' ') { n--; }
            out[count-first][n] = 0;
        }
        text += split; count++;
    }
    return count;
}

static void prompt_accept(void)
{
    int value, i;
    if (possessions_view.prompt == PROMPT_ANSWER) { submit_answer(1); return; }
    if (possessions_view.prompt == PROMPT_AMOUNT) {
        int amount, k;
        amount = 0;
        for (k = 0; possessions_view.input[k] && amount < 100000000; k++) { amount = amount * 10 + possessions_view.input[k] - '0'; }
        possessions_view.prompt = 0; possessions_view.input[0] = 0;
        possessions_bank_run(possessions_view.bank_op, amount, 0);
        return;
    }
    if (possessions_view.prompt == PROMPT_NUMBER) {
        int amount, k;
        void (*cb)(int);

        amount = 0;
        for (k = 0; possessions_view.input[k] && amount < 100000000; k++) { amount = amount * 10 + possessions_view.input[k] - '0'; }
        cb = g_number_cb; g_number_cb = 0;
        possessions_view.prompt = 0; possessions_view.offer[0] = 0; possessions_view.input[0] = 0;
        if (cb) { cb(amount); }
        return;
    }
    if (possessions_view.prompt == PROMPT_ASK) {
        if (possessions_view.page == VIEW_COURT) { possessions_court_answer(1); return; }
        /* A question of possessions_ask is answered by its own callback on whatever page it was asked over (the spell shop's price, a maker's): until 2026-11-30 only over a message, and
         * over another page the yes ran the bank's last action instead, so the spell shop's Buy button bought nothing. The bank's own questions (possessions_bank_run) set no callback. */
        if (possessions_view.page != VIEW_BANK && g_ask_cb) {
            void (*cb)(int);

            cb = g_ask_cb; g_ask_cb = 0;
            possessions_view.prompt = 0; possessions_view.offer[0] = 0;
            cb(1);
            return;
        }
        possessions_view.prompt = 0; possessions_view.offer[0] = 0;
        possessions_bank_run(possessions_view.bank_op, possessions_view.bank_amount, 1);
        return;
    }
    if (possessions_view.prompt == PROMPT_OFFER) { possessions_trade_answer(1); return; }
    value = 0;
    for (i = 0; possessions_view.input[i] && value < 10000000; i++) { value = value * 10 + possessions_view.input[i] - '0'; }
    if (possessions_view.prompt == PROMPT_NAME) {
        if (!possessions_view.input[0]) { return; }
        df_copy(character_state()->name, possessions_view.input, NAME_LEN);
    } else if (possessions_view.prompt == PROMPT_SPELL_NAME && possessions_view.page == VIEW_ITEMMAKER) {
        possessions_itemmaker_name();
    } else if (possessions_view.prompt == PROMPT_SPELL_NAME && possessions_view.page == VIEW_MAKER) {
        possessions_spellmaker_name();
    } else if (possessions_view.prompt == PROMPT_SPELL_NAME) {
        possessions_spellbook_name();
    } else if (possessions_view.prompt == PROMPT_GOLD) {
        if (!possessions_drop_gold(value)) { return; }
    } else if (possessions_view.prompt == PROMPT_PAGE) { possessions_book_page(value-1); }
    possessions_view.prompt = 0; possessions_view.input[0] = 0;
}

/* The no, Escape, or the Reject button: whatever is asked is answered no. */
static void prompt_reject(void)
{
    if (possessions_view.prompt == PROMPT_ANSWER) { submit_answer(0); return; }
    if (possessions_view.prompt == PROMPT_OFFER) { possessions_trade_answer(0); }
    if (possessions_view.prompt == PROMPT_ASK && possessions_view.page == VIEW_COURT) { possessions_court_answer(0); return; }
    if (possessions_view.prompt == PROMPT_ASK && possessions_view.page != VIEW_BANK && g_ask_cb) {
        void (*cb)(int);

        cb = g_ask_cb; g_ask_cb = 0;
        possessions_view.offer[0] = 0; possessions_view.prompt = 0;
        cb(0);
        return;
    }
    if (possessions_view.prompt == PROMPT_LIST) {
        void (*cb)(int);

        cb = g_list_cb; g_list_cb = 0;
        possessions_view.prompt = 0; possessions_view.list_count = 0; possessions_view.list_ships = 0;
        if (cb) { cb(-1); }
        return;
    }
    if (possessions_view.prompt == PROMPT_NUMBER) { g_number_cb = 0; }
    possessions_view.offer[0] = 0; possessions_view.prompt = 0;
}

int possessions_parchment_ask(void)
{
    return possessions_view.prompt == PROMPT_ASK &&
           (possessions_view.page == VIEW_MESSAGE || possessions_view.page == VIEW_COURT);
}

int possessions_ask_offset(int lines)
{
    /* court_frame anchors the parchment's bottom at 194. Surrender is centred over the world. */
    return possessions_view.page == VIEW_COURT && possessions_view.court.open ? 94 - box_ask_height(lines) / 2 : 0;
}

/* The lines the open question shows on its page (ASK_LINES at most; a long one is paged). */
int possessions_ask_lines(void)
{
    int total, first, shown;

    total = notice_lines(possessions_view.offer,0,0,0);
    first = possessions_view.offer_page * ASK_LINES;
    shown = total - first;
    if (shown > ASK_LINES) { shown = ASK_LINES; }
    return shown < 1 ? 1 : shown;
}

void possessions_prompt_frame(const PlayIn *in, int click)
{
    int n;

    if (possessions_parchment_ask()) {
        int last;
        /* msgbox_button_at: strictly inside the 32 x 16 button, which sits where box_button_y puts the row for this many lines. */
        int lines = possessions_ask_lines();
        int by = box_button_y(lines) + possessions_ask_offset(lines);
        int left = click && in->cx > CHOICE_X0 && in->cx < CHOICE_X0+CHOICE_W && in->cy > by && in->cy < by+CHOICE_H;
        int right = click && in->cx > CHOICE_X1 && in->cx < CHOICE_X1+CHOICE_W && in->cy > by && in->cy < by+CHOICE_H;

        if (!left && !right && in->ch != 13 && in->ch != 27 && in->key != KEY_PRIOR && in->key != KEY_NEXT && !in->wheel) { return; }
        last = (notice_lines(possessions_view.offer,0,0,0)-1)/ASK_LINES;
        if (in->ch == 27) { prompt_reject(); }
        /* The wheel (ours) turns the question's pages and never answers it. */
        else if (!left && !right && in->ch != 13 && in->key != KEY_PRIOR && in->key != KEY_NEXT) { ui_wheel_top(&possessions_view.offer_page, in->wheel, UI_WHEEL_PAGES, last+1, 1); }
        else if (in->key == KEY_PRIOR || (right && possessions_view.offer_page < last)) {
            if (possessions_view.offer_page > 0) { possessions_view.offer_page--; }
        } else if (in->key == KEY_NEXT) {
            if (possessions_view.offer_page < last) { possessions_view.offer_page++; }
        } else if (in->ch == 13 || left) {
            if (possessions_view.offer_page < last) { possessions_view.offer_page++; }
            else { prompt_accept(); }
        } else if (right) { prompt_reject(); }
        return;
    }
    if (possessions_view.prompt == PROMPT_LIST && possessions_view.list_ships) {
        /* The ship list (bank_draw_ship_list): prices at x 52, seven pixels a row from y 38, the ship under the pointer turning on the right; a click picks, Escape none. */
        int row = (in->cy-SHIP_LIST_Y)/SHIP_LIST_ROW;

        if (in->cx > SHIP_LIST_X0 && in->cx < SHIP_LIST_X1 && in->cy >= SHIP_LIST_Y && row < possessions_view.list_count && row != possessions_view.list_hover) { possessions_view.list_hover = row; possessions_view.revision++; }
        if (in->ch == 27) { prompt_reject(); }
        else if (click && in->cx > SHIP_LIST_X0 && in->cx < SHIP_LIST_X1 && in->cy >= SHIP_LIST_Y && row < possessions_view.list_count) {
            void (*cb)(int);

            cb = g_list_cb; g_list_cb = 0;
            possessions_view.prompt = 0; possessions_view.list_count = 0; possessions_view.list_ships = 0;
            if (cb) { cb(row); }
        }
        return;
    }
    if (possessions_view.prompt == PROMPT_LIST) {
        /* The rows are POPUP_ROW pixels from POPUP_Y; a click on one picks it, the arrows scroll, Escape none. */
        int shown;

        shown = possessions_view.list_count < LIST_SHOWN ? possessions_view.list_count : LIST_SHOWN;
        if (in->ch == 27) { prompt_reject(); }
        else if (in->key == KEY_DOWN || in->key == KEY_NEXT) { if (possessions_view.list_top+shown < possessions_view.list_count) { possessions_view.list_top += in->key == KEY_NEXT ? shown : 1; if (possessions_view.list_top+shown > possessions_view.list_count) { possessions_view.list_top = possessions_view.list_count-shown; } possessions_view.revision++; } }
        else if (in->key == KEY_UP || in->key == KEY_PRIOR) { if (possessions_view.list_top) { possessions_view.list_top -= in->key == KEY_PRIOR ? shown : 1; if (possessions_view.list_top < 0) { possessions_view.list_top = 0; } possessions_view.revision++; } }
        /* The wheel (ours): a row a notch, as the arrows; the row under the pointer is picked by a click only. */
        else if (in->wheel && !click) { if (ui_wheel_top(&possessions_view.list_top, in->wheel, UI_WHEEL_ROWS, possessions_view.list_count, shown)) { possessions_view.revision++; } }
        else if (click && possessions_hit(in->cx,in->cy,POPUP_ARROW_X-1,POPUP_UP_Y-1,POPUP_ARROW_X+POPUP_ARROW_W,POPUP_UP_Y+POPUP_ARROW_H)) {
            if (possessions_view.list_top > 0) { possessions_view.list_top--; possessions_view.revision++; }
        } else if (click && possessions_hit(in->cx,in->cy,POPUP_ARROW_X-1,POPUP_DOWN_Y-1,POPUP_ARROW_X+POPUP_ARROW_W,POPUP_DOWN_Y+POPUP_ARROW_H)) {
            if (possessions_view.list_top+shown < possessions_view.list_count) { possessions_view.list_top++; possessions_view.revision++; }
        } else if (possessions_hit(in->cx,in->cy,POPUP_X-1,POPUP_Y-1,POPUP_X+POPUP_W,POPUP_Y+shown*POPUP_ROW) && (in->cy-POPUP_Y)/POPUP_ROW != possessions_view.list_hover-possessions_view.list_top && !click) {
            possessions_view.list_hover = possessions_view.list_top+(in->cy-POPUP_Y)/POPUP_ROW; possessions_view.revision++;
        } else if (click && possessions_hit(in->cx,in->cy,POPUP_X-1,POPUP_Y-1,POPUP_X+POPUP_W,POPUP_Y+shown*POPUP_ROW)) {
            void (*cb)(int);
            int row;

            row = possessions_view.list_top+(in->cy-POPUP_Y)/POPUP_ROW;
            cb = g_list_cb; g_list_cb = 0;
            possessions_view.prompt = 0; possessions_view.list_count = 0;
            if (cb) { cb(row); }
        }
    }
    else if (possessions_view.prompt == PROMPT_STACK) { possessions_stack_frame(in, click); }
    else if (in->ch == 27) { prompt_reject(); }
    else if (in->ch == 13 || (click && possessions_hit(in->cx,in->cy,84,116,151,134))) { prompt_accept(); }
    else if (click && possessions_hit(in->cx,in->cy,169,116,236,134)) { prompt_reject(); }
    else {
        for (n = 0; possessions_view.input[n]; n++) { }
        if (in->ch == 8 && n) { possessions_view.input[n-1] = 0; }
        else if (in->ch >= 32 && in->ch <= 126 && n < (int)sizeof(possessions_view.input)-1 &&
                 (possessions_view.prompt == PROMPT_NAME || (possessions_view.prompt == PROMPT_ANSWER && n < 16) ||
                  (possessions_view.prompt == PROMPT_SPELL_NAME && n < 24) ||
                  (possessions_view.prompt != PROMPT_SPELL_NAME && possessions_view.prompt != PROMPT_ANSWER && possessions_view.prompt != PROMPT_OFFER && possessions_view.prompt != PROMPT_ASK && in->ch >= '0' && in->ch <= '9' && n < 10))) {
            possessions_view.input[n] = (char)in->ch; possessions_view.input[n+1] = 0;
        }
    }
}

void possessions_notice_frame(const PlayIn *in, int click)
{
    int pages;
    pages = (notice_lines(possessions_view.notice,0,0,0)+NOTICE_LINES-1)/NOTICE_LINES;
    if (in->key == KEY_PRIOR) { if (possessions_view.notice_page) { possessions_view.notice_page--; } }
    else if (in->key == KEY_NEXT) { if (possessions_view.notice_page+1 < pages) { possessions_view.notice_page++; } }
    /* The wheel (ours) turns the pages back and forth and never takes the notice away: at its last page it stays. */
    else if (in->wheel && !click && !in->ch && !(in->mouse_pressed & 2)) { ui_wheel_top(&possessions_view.notice_page, in->wheel, UI_WHEEL_PAGES, pages, 1); }
    else if (in->ch == 27 || (in->mouse_pressed & 2)) { possessions_view.notice[0] = 0; }
    else if (in->ch == 13 || in->ch == ' ' || click) {
        if (possessions_view.notice_page+1 < pages) { possessions_view.notice_page++; } else { possessions_view.notice[0] = 0; }
    }
    if (!possessions_view.notice[0]) { possessions_inventory_notice_closed(); }
    if (!possessions_view.notice[0] && possessions_view.page == VIEW_COURT) { possessions_court_notice_closed(); }
}

void possessions_dialog_clear(void)
{
    g_answer = 0;
    g_queued = 0;
    g_after_cb = 0;
    g_after_do = 0;
}

void possessions_message_frame(void)
{
    if (possessions_view.page == VIEW_MESSAGE && !possessions_view.notice[0] && !possessions_view.prompt && g_queued) {
        int k;

        df_copy(possessions_view.notice,g_queue[0],sizeof(possessions_view.notice)); possessions_view.notice_page = 0;
        for (k = 1; k < g_queued; k++) { df_copy(g_queue[k-1],g_queue[k],sizeof(g_queue[0])); }
        g_queued--; possessions_view.revision++;
    }
    if (possessions_view.page == VIEW_MESSAGE && !possessions_view.notice[0] && !possessions_view.prompt && g_after_cb) {
        void (*cb)(int);

        cb = g_after_cb; g_after_cb = 0;
        df_copy(possessions_view.offer,g_after_ask,sizeof(possessions_view.offer)); possessions_view.offer_page = 0;
        df_copy(possessions_view.yes,"Yes",sizeof(possessions_view.yes)); df_copy(possessions_view.no,"No",sizeof(possessions_view.no));
        possessions_view.prompt = PROMPT_ASK; g_ask_cb = cb; possessions_view.revision++;
    }
    if (possessions_view.page == VIEW_MESSAGE && !possessions_view.notice[0] && !possessions_view.prompt) {
        /* Closing clears the dialogs' callbacks: what follows the message is taken first, and done once no page is up. */
        void (*after)(void) = g_after_do;

        possessions_close();
        if (after && !possessions_view.page) { after(); }
    }
}
