#include "game/dagger/tables/lists.h"
#include "game/dagger/play/people/talkwin.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/play.h"
#include "engine/core/mem.h"
#include "game/dagger/tables/talkdata.h"
#include "game/dagger/play/ui/ui.h"

/* See talkwin.h. */

static TalkWin g;
static TalkWinWorld g_world;
static char g_key[65];

/* talk_buttons (FALL.EXE 0x179B78): x0, y0, x1, y1. */
static short g_button[TB_COUNT][4] = {
    {4, 4, 110, 13}, {4, 14, 110, 23}, {4, 26, 110, 35}, {4, 36, 110, 45}, {4, 46, 110, 55}, {4, 56, 110, 65},
    {258, 18, 263, 23}, {258, 28, 263, 33}, {258, 38, 263, 43}, {118, 158, 184, 175}, {118, 183, 184, 192},
    {102, 69, 110, 84}, {102, 161, 110, 176}, {4, 177, 19, 185}, {86, 177, 101, 185}, {7, 71, 101, 176},
    {303, 64, 311, 79}, {303, 176, 311, 191}, {4, 186, 110, 195}
};

void talkwin_world(const TalkWinWorld *world)
{
    g_world = *world;
}

const TalkWin *talkwin_state(void)
{
    return &g;
}

const short *talkwin_button(int button)
{
    return g_button[button];
}

const char *talkwin_key_text(void)
{
    return g_key;
}

static int text_width(const char *text)
{
    int n;

    if (g_world.width) {
        return g_world.width(text);
    }
    for (n = 0; text[n]; n++) { }
    return n * 5;
}

static void copy(char *to, int cap, const char *from)
{
    int i;

    for (i = 0; from[i] && i < cap - 1; i++) {
        to[i] = from[i];
    }
    to[i] = 0;
}

/* Say a record with the window's macros; the raw record when the game cannot say it. */
static void say(int text, const TalkWinSay *ctx, char *out, int cap)
{
    out[0] = 0;
    if (!text) {
        return;
    }
    if (g_world.say && g_world.say(text, ctx, out, cap) >= 0) {
        return;
    }
    copy(out, cap, words_state(text));
}

static void context(TalkWinSay *ctx)
{
    mem_zero(ctx, sizeof(*ctx));
    ctx->key = g_key;
    ctx->tone = g.tone;
    ctx->faction = g.talk.faction;
    ctx->disposition = g.talk.disposition;
    ctx->first = !g.asked_any;
}

/* ---- Lines: talk_wrap_text. Words and single spaces are the units; a line holds while its width stays under the box's. ---- */

static void push_answer(const char *text, int asked)
{
    int i;

    if (g.answer_count >= TW_LINES) {
        for (i = 1; i < TW_LINES; i++) {
            copy(g.answer[i - 1], TW_LINE, g.answer[i]);
            g.asked[i - 1] = g.asked[i];
        }
        g.answer_count--;
    }
    copy(g.answer[g.answer_count], TW_LINE, text);
    g.asked[g.answer_count++] = (unsigned char)asked;
}

static void push_question(const char *text)
{
    if (g.question_count < TW_QUESTION) {
        copy(g.question[g.question_count++], TW_LINE, text);
    }
}

/* Cut text into lines under limit pixels; each to add(). */
static void wrap(const char *text, int limit, void (*add)(const char *, int), int flag)
{
    char line[TW_LINE], token[TW_LINE];
    int used, len, t;

    line[0] = 0;
    used = 0;
    len = 0;
    while (*text) {
        t = 0;
        if (*text > ' ') {
            while (*text > ' ' && t < TW_LINE - 1) {
                token[t++] = *text++;
            }
        } else {
            token[t++] = *text++;
        }
        token[t] = 0;
        if (used + text_width(token) < limit && len + t < TW_LINE - 1) {
            copy(line + len, TW_LINE - len, token);
            len += t;
            used += text_width(token);
        } else {
            add(line, flag);
            copy(line, TW_LINE, token);
            len = t;
            used = text_width(token);
        }
    }
    add(line, flag);
}

static void answer_line(const char *text, int flag)
{
    push_answer(text, flag);
}

static void question_line(const char *text, int flag)
{
    (void)flag;
    push_question(text);
}

/* talk_say_text and talk_say_string: a blank line between sayings, then the words (190..302), the log at its end. */
static void say_lines(const char *text)
{
    copy(g.last, TW_LAST, text);
    if (g.answer_count) {
        push_answer("", 0);
    }
    wrap(text, 112, answer_line, 0);
    g.answer_scroll = g.answer_count - TW_ANSWER_ROWS;
    if (g.answer_scroll < 0) {
        g.answer_scroll = 0;
    }
}

/* talk_log_question: a blank line and the question's lines, marked as asked, into the log; the question box empties. */
static void log_question(void)
{
    int i;

    push_answer("", 0);
    for (i = 0; i < g.question_count; i++) {
        push_answer(g.question[i], 1);
    }
    g.question_count = 0;
}

/* ---- The list under the tabs, rebuilt whenever what it depends on changes (the original builds it as it draws). ---- */

/* A Where-is person's value in the list: WHERE_PERSON_BASE and the quest person's number in the town's list. TEXT.RSC 11 is the regional "no idea". */
#define WHERE_PERSON_BASE 2000
#define TEXT_NO_IDEA 11

static void add_item(const char *text, int value)
{
    if (g.count < TW_ITEMS) {
        copy(g.item[g.count].text, TW_ITEM_TEXT, text);
        g.item[g.count++].value = value;
    }
}

/* talk_draw_regional_list: the places elsewhere asked after, the orders only in their own region. */
static void regional_items(void)
{
    char name[TW_ITEM_TEXT];
    int i, has, key, key_type;

    for (i = 0; i < TALK_REGIONAL_ROWS; i++) {
        if (i >= 8 && i <= 17) {
            if (g_world.region != g_regional_region[i - 8]) {
                continue;
            }
        }
        key = talk_regional_key(i, &key_type);
        has = g_world.town_has ? g_world.town_has(key, key_type) : 0;
        if (!has) {
            int n, k;

            for (n = 0; g_any_format[n] && g_any_format[n] != '%'; n++) {
                name[n] = g_any_format[n];
            }
            for (k = 0; g_regional_name[i][k] && n < TW_ITEM_TEXT - 1; k++) {
                name[n++] = g_regional_name[i][k];
            }
            name[n] = 0;
            add_item(name, i);
        }
    }
}

static int local_list(void)
{
    return g.mode == 1 && g.tab == 0 && !g.categories && g.category != TALK_REGIONAL;
}

int talkwin_item(int row, TwItem *out)
{
    if (row < 0 || row >= g.count) {
        return 0;
    }
    if (row > 0 && local_list()) {
        out->value = g.local_topic[row];
        out->text[0] = 0;
        if (g_world.building_name) {
            df_u32 seed;

            /* Drawing and scrolling the list must not advance gameplay's random stream. */
            seed = game_state()->random;
            g_world.building_name(g.topic[out->value].building, out->text, (int)sizeof(out->text));
            random_seed(seed);
        }
    } else {
        *out = g.item[row];
    }
    return 1;
}

static void rebuild(void)
{
    char name[TW_ITEM_TEXT];
    int i, category;

    g.count = 0;
    if (g.mode == 0) {
        /* talk_draw_tell_list: the news, then the organisations (the quest's topics would come between). */
        add_item(g_any_news, -1);
        /* The quests' topics come between the news and the organisations. */
        for (i = 0; g_world.topic_count && g_world.topic_name && i < g_world.topic_count(g.who.npc) && g.count < TW_ITEMS - 34; i++) {
            if (g_world.topic_name(g.who.npc, i, name, (int)sizeof(name)) && name[0]) { add_item(name, 1000 + i); }
        }
        for (i = 0; i < 34; i++) {
            const FactionDef *f;

            f = faction_def(faction_index(g_organisation[i]));
            add_item(f ? f->name : "", i);
        }
        return;
    }
    if (g.tab == 1 && g_world.people_count && g_world.person_name) {
        /* Where-is, People: the running quests' people in a building of the town, in quest order (no sort, no distance). */
        for (i = 0; i < g_world.people_count(g.who.npc) && g.count < TW_ITEMS; i++) {
            if (g_world.person_name(g.who.npc, i, name, (int)sizeof(name)) && name[0]) { add_item(name, WHERE_PERSON_BASE + i); }
        }
        if (g.row >= g.count) { g.row = g.count ? g.count-1 : 0; }
        return;
    }
    if (g.tab == 0) {
        if (g.categories) {
            if (talk_has_category(g.building, g.building_count, TALK_CATEGORY_QUEST)) {
                add_item(talk_category_name(TALK_CATEGORY_QUEST), TALK_CATEGORY_QUEST);
            }
            for (category = 0; category < TALK_CATEGORY_QUEST; category++) {
                if (talk_has_category(g.building, g.building_count, category)) {
                    add_item(talk_category_name(category), category);
                }
            }
            for (i = 0; i < g.count; i++) {
                if (g.item[i].value == g.row) {
                    return;
                }
            }
            if (g.count) {
                g.row = g.item[0].value;
            }
            return;
        }
        add_item(g_previous_list, -1);
        if (g.category == TALK_REGIONAL) {
            regional_items();
        } else {
            for (i = 0; i < g.topic_count; i++) {
                if (g.topic[i].category == g.category) {
                    g.local_topic[g.count++] = (unsigned short)i;
                }
            }
        }
    }
}

/* What the selected row calls itself: the question's %key. */
static void select_key(void)
{
    TwItem item;

    g_key[0] = 0;
    if (g.mode == 1 && g.tab == 1) {
        /* A quest person: the name is the key. */
        if (g.row >= 0 && g.row < g.count) { copy(g_key, (int)sizeof(g_key), g.item[g.row].text); }
        return;
    }
    if (g.mode == 1 && (g.tab != 0 || g.categories || g.row == 0)) {
        return;
    }
    if (talkwin_item(g.row, &item)) {
        copy(g_key, (int)sizeof(g_key), item.text);
    }
}

/* talk_draw: the question in the box above the list, by the tone, the way of asking and the tab. */
static void make_question(void)
{
    TalkWinSay ctx;
    char text[240];
    int base, news_row;

    g.question_count = 0;
    select_key();
    context(&ctx);
    if (g.tab == 3) {
        say(7211, &ctx, g_key, (int)sizeof(g_key));
        base = 7212;
    } else if (g.mode == 1) {
        if (g.categories && g.tab == 0) {
            return;
        }
        if (g.count == 0) {
            return;
        }
        base = 7225;
    } else {
        news_row = g.row == 0;
        base = news_row ? 7231 : 7212;
    }
    context(&ctx);
    say(base + g.tone, &ctx, text, (int)sizeof(text));
    wrap(text, 111, question_line, 0);
}

static void refresh(void)
{
    rebuild();
    make_question();
    g.revision++;
}

/* ---- Opening ---- */

int talkwin_open(const TalkWho *who, const TalkPlayer *player, int *text)
{
    TalkState talk;
    int r, n, rumour;
    char greeting[400];
    TalkWinSay ctx;

    *text = 0;
    if (!talk_start(&talk, who, player, text)) {
        return 0;
    }
    /* talk_open (func_00014AE8.c 117, 138..139): a person with a quest's rumour says it, and the faction's greeting is not rolled at all. */
    rumour = g_world.rumour_for && g_world.rumour_for(who->npc, greeting, (int)sizeof(greeting)) && greeting[0];
    r = talk_open(&talk, player, rumour, text);
    if (r == TALK_REFUSED || r == TALK_HOSTILE) {
        return 0;
    }
    mem_zero(&g, sizeof(g));
    g.open = 1;
    g.talk = talk;
    g.player = *player;
    g.who = *who;
    g.tone = TONE_NORMAL;
    g.mode = 1;
    g.tab = 0;
    g.categories = 1;
    g.row = 0;
    g_key[0] = 0;
    /* talk_open: the town's buildings (their distances taken now), the topics made of them, the quest sites a category of their own. */
    n = g_world.buildings ? g_world.buildings(g.building, TALK_TOPICS) : 0;
    g.building_count = n;
    g.topic_count = talk_topics(g.topic, TALK_TOPICS, g.building, n);
    context(&ctx);
    /* The person who gave a quest greets with the rumour of it, found above. */
    if (rumour) { say_lines(greeting); refresh(); return 1; }
    say(*text, &ctx, greeting, (int)sizeof(greeting));
    say_lines(greeting);
    refresh();
    return 1;
}

void talkwin_close(void)
{
    g.open = 0;
    g.revision++;
}

/* ---- Buttons ---- */

static int inside(int button, int x, int y)
{
    return x > g_button[button][0] && x < g_button[button][2] && y > g_button[button][1] && y < g_button[button][3];
}

/* The rows the list shows: the categories one more than any other list. */
static int list_rows(void)
{
    return g.mode == 1 && g.tab == 0 && g.categories ? TW_CATEGORY_ROWS : TW_LIST_ROWS;
}

static void list_scroll(int delta)
{
    int top, rows;

    rows = list_rows();
    top = g.top + delta;
    if (delta < 0 && g.top == 0) {
        return;
    }
    if (delta > 0 && g.top + rows >= g.count) {
        return;
    }
    g.top = top;
    g.revision++;
}

/* talk_list_click(100): the category picked, its places listed with the first of them selected. */
static void pick_category(void)
{
    g.category = g.row;
    g.scroll_x = 0;
    g.categories = 0;
    g.row = 1;
    g.top = 0;
    refresh();
}

/* talk_list_click: a click in the list, or Enter on the category. */
static void list_click(int y)
{
    int row, visible;

    visible = (y - 71) / 7;
    row = g.top + visible;
    if (row >= g.count || visible >= list_rows()) {
        return;
    }
    if (g.mode == 1 && g.tab == 0) {
        if (g.categories) {
            g.row = g.item[row].value;
        } else if (row == 0) {
            /* The first row is the way back to the categories (a double click in the original, Enter or this click here). */
            g.categories = 1;
            g.scroll_x = 0;
            g.row = 0;
            g.top = 0;
        } else {
            g.row = row;
        }
    } else {
        g.row = row;
    }
    refresh();
}

/* The answer: talk_button_okay, after the question has been logged. */
static void ask(void)
{
    TalkAsk a;
    TalkWinSay ctx;
    char hint[400], text[600];
    int answer, id, noted, regional, found;
    int topic_text, person_row;

    person_row = 0;
    if (g.mode == 1 && g.tab == 0 && g.categories) {
        /* talk_list_click(100): open the selected category. */
        pick_category();
        return;
    }
    if (g.count == 0 && g.tab != 3) {
        return;
    }
    select_key();
    log_question();
    mem_zero(&a, sizeof(a));
    a.mode = g.mode;
    a.tab = g.tab;
    a.category = g.category;
    a.row = g.row;
    a.news = 0;
    a.no_work = g_world.no_work;
    /* rumor_pick_news: the person's one piece of news, if the region has any. */
    /* A quest's topic answers in its own words. */
    if (g.mode == 0 && g.row >= 0 && g.row < g.count && g.item[g.row].value >= 1000 && g_world.topic_answer) {
        if (g_world.topic_answer(g.who.npc, g.item[g.row].value - 1000, text, (int)sizeof(text))) { say_lines(text); }
        refresh();
        return;
    }
    if (g.mode == 0 && g.row == 0 && g_world.news && g_world.news(g.talk.faction, text, (int)sizeof(text))) {
        a.news = 1;
    }
    context(&ctx);
    answer = talk_answer(&g.talk, &a, &id);
    if (answer == ANSWER_NEWS) {
        say_lines(text);
        refresh();
        return;
    }
    hint[0] = 0;
    /* The hint (%hnt): a where-is answer carries one, and the regional answer (record 28) is nothing else. None after the news was asked. */
    if (g.tab != TALK_TAB_WORK && id != TALK_TEXT_NEWS_ASKED) {
        if (g.mode == 1) {
            unsigned building;
            char place[TW_ITEM_TEXT];

            building = 0;
            regional = g.category == TALK_REGIONAL && g.tab == 0;
            place[0] = 0;
            found = 0;
            if (regional) {
                int index;

                index = g.row >= 0 && g.row < g.count ? g.item[g.row].value : -1;
                found = index >= 0 && g_world.regional_found ? g_world.regional_found(index, place, (int)sizeof(place)) : 0;
            } else if (local_list() && g.row > 0 && g.row < g.count) {
                building = g.topic[g.local_topic[g.row]].building;
                copy(place, (int)sizeof(place), g_key);
            } else if (g.tab == 1 && g.row >= 0 && g.row < g.count && g.item[g.row].value >= WHERE_PERSON_BASE && g_world.person_building) {
                /* A quest person: the building they stand in, named as a building is. */
                building = g_world.person_building(g.who.npc, g.item[g.row].value - WHERE_PERSON_BASE);
                copy(place, (int)sizeof(place), g_key);
                person_row = 1;
            }
            if (person_row && !building) {
                /* The original asks for a regional place for a person who is in no building, which means nothing; ours does not know (TEXT 11). */
                topic_text = TEXT_NO_IDEA; noted = 0;
            } else {
                topic_text = talk_hint(&a, found, building && g_world.distance ? g_world.distance(building) : 99999, g_world.outdoors, &noted);
            }
            if (noted && building && g_world.note_building) { g_world.note_building(building); }
            context(&ctx);
            ctx.loc = place;
            ctx.building = building;
            say(topic_text, &ctx, hint, (int)sizeof(hint));
        } else if (g.row > 0 && g.row < g.count && g.item[g.row].value < 1000) {
            /* A topic's own record: organisation i is 860 + i, one on from 868 (talk_draw_tell_list). */
            topic_text = g.item[g.row].value > 7 ? g.item[g.row].value + 861 : g.item[g.row].value + 860;
            context(&ctx);
            say(topic_text, &ctx, hint, (int)sizeof(hint));
        }
    }
    context(&ctx);
    ctx.hint = hint;
    ctx.building = 0;
    say(id, &ctx, text, (int)sizeof(text));
    say_lines(text);
    /* The first question is asked: from now %1com acknowledges. */
    g.asked_any = 1;
    refresh();
}

static void set_mode(int mode)
{
    g.mode = mode;
    g.top = 0;
    g.scroll_x = 0;
    g.row = mode == 1 ? 1 : 0;
    refresh();
}

static void set_tab(int tab)
{
    g.top = 0;
    g.scroll_x = 0;
    g.tab = tab;
    if (tab == 0) {
        g.row = 1;
    } else if (tab == 1) {
        g.row = 0;
    }
    refresh();
}

int talkwin_click(int x, int y)
{
    int b;

    if (!g.open) {
        return 0;
    }
    for (b = 0; b < TB_COUNT; b++) {
        if (!inside(b, x, y)) {
            continue;
        }
        switch (b) {
        case TB_TELL: set_mode(0); break;
        case TB_WHERE: set_mode(1); break;
        case TB_PLACES: set_tab(0); break;
        case TB_PEOPLE: set_tab(1); break;
        case TB_THINGS: set_tab(2); break;
        case TB_WORK: set_tab(3); break;
        case TB_POLITE: case TB_NORMAL: case TB_BLUNT:
            talk_tone(&g.talk, b - TB_POLITE);
            g.tone = g.talk.tone;
            make_question();
            g.revision++;
            break;
        case TB_COPY:
            /* talk_button_copy_to_logbook: only after something was said; each press appends again, no sound. */
            if (g.last[0]) { notes_copy(g.last, text_width); }
            break;
        case TB_GOODBYE: talkwin_close(); break;
        case TB_LIST_UP: list_scroll(-1); break;
        case TB_LIST_DOWN: list_scroll(1); break;
        case TB_LIST_LEFT: if (g.scroll_x < 0) { g.scroll_x += 4; g.revision++; } break;
        case TB_LIST_RIGHT: {
            TwItem item;
            int row;

            for (row = g.top; row < g.top + TW_LIST_ROWS && talkwin_item(row, &item); row++) {
                if (text_width(item.text) + g.scroll_x > TW_LIST_WIDTH) {
                    g.scroll_x -= 4;
                    g.revision++;
                    break;
                }
            }
            break;
        }
        case TB_LIST: list_click(y); break;
        case TB_ANSWER_UP: if (g.answer_scroll) { g.answer_scroll--; g.revision++; } break;
        case TB_ANSWER_DOWN: if (g.answer_count - TW_ANSWER_ROWS > g.answer_scroll) { g.answer_scroll++; g.revision++; } break;
        case TB_OKAY: ask(); break;
        default: break;
        }
        return g.open;
    }
    return g.open;
}

int talkwin_wheel(int notches, int x)
{
    int moved;

    if (!g.open || !notches) {
        return 0;
    }
    /* Right of the list's arrows is the conversation's side: the answers scroll there, the list anywhere else. */
    if (x >= g_button[TB_LIST_UP][2]) {
        moved = ui_wheel_top(&g.answer_scroll, notches, UI_WHEEL_ROWS, g.answer_count, TW_ANSWER_ROWS);
    } else {
        moved = ui_wheel_top(&g.top, notches, UI_WHEEL_ROWS, g.count, list_rows());
    }
    if (moved) {
        g.revision++;
    }
    return moved;
}

int talkwin_key(int key)
{
    int i;

    if (!g.open) {
        return 0;
    }
    switch (key) {
    case TW_KEY_ENTER: ask(); break;
    case TW_KEY_UP: list_scroll(-1); break;
    case TW_KEY_DOWN: list_scroll(1); break;
    case TW_KEY_PGUP: for (i = 0; i < 10; i++) { list_scroll(-1); } break;
    case TW_KEY_PGDN: for (i = 0; i < 10; i++) { list_scroll(1); } break;
    case TW_KEY_ESC:
        /* talk_update: Escape on the categories (or any other tab) leaves; it also goes back to the categories. */
        if ((g.tab == 0 && g.categories) || g.tab != 0) {
            talkwin_close();
            break;
        }
        g.categories = 1;
        g.scroll_x = 0;
        g.top = 0;
        g.row = 0;
        refresh();
        break;
    default: break;
    }
    return g.open;
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "talkwin_button", g_button, 2, 1, (df_u32)sizeof(g_button) },
    { "talk_greeting", g_greeting, 2, 1, (df_u32)sizeof(g_greeting) },
    { "talk_knows", g_knows, 2, 1, (df_u32)sizeof(g_knows) },
    { "talk_attitude_mod", g_attitude_mod, 2, 1, (df_u32)sizeof(g_attitude_mod) },
    { "talk_category_type", g_category_type, 1, 0, (df_u32)sizeof(g_category_type) },
    { "talk_regional_id", g_regional_id, 2, 1, (df_u32)sizeof(g_regional_id) },
    { "talk_regional_service", g_regional_service, 2, 1, (df_u32)sizeof(g_regional_service) },
    { "talk_organisation", g_organisation, 2, 1, (df_u32)sizeof(g_organisation) }
};
void lists_of_talkwin(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }

/* This file's tables of words as texts (tables/lists.h; docs/extending.md, 2): each array of strings below is cooked into MAIN.DAT's TXTS table and pointed at the merged rows. */
static const TextDef g_texts_here[] = {
    { "talk_category_name", (const char **)g_category_name, (int)(sizeof(g_category_name) / sizeof(const char *)) },
    { "talk_regional_name", (const char **)g_regional_name, (int)(sizeof(g_regional_name) / sizeof(const char *)) }
};
void texts_of_talkwin(void) { texts_register(g_texts_here, (int)(sizeof(g_texts_here) / sizeof(g_texts_here[0]))); }
