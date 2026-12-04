#include <string.h>
#include <stdio.h>
#include "check_talkwin.h"
#include "check_util.h"
#include "game/dagger/play/people/talkwin.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/play.h"

/* A town of a bank (type 3), two taverns (15), an armorer (2) and a house (1), at known distances from the player. */
static int town(TalkBuilding *out, int cap)
{
    static const int type[5] = { 3, 15, 15, 2, 1 };
    static const int dist[5] = { 900, 2500, 300, 600, 10 };
    int i;

    (void)cap;
    for (i = 0; i < 5; i++) {
        out[i].id = 100u + (unsigned)i;
        out[i].type = type[i];
        out[i].flags = 0;
        out[i].distance = dist[i];
    }
    return 5;
}

static void name(unsigned id, char *out, int cap)
{
    snprintf(out, (size_t)cap, "Place %u", id);
}

static int has(int key, int by_type)
{
    (void)key; (void)by_type;
    return 0;
}

/*
 * A region of three locations for the regional search: the town the player is in (location 0, the one temple of Akatosh, the first temple bit), a town with a temple of Arkay
 * (the second) and a tavern, and a town with an armourer. No location has a bank.
 */
#define FAKE_REGION_LOCATIONS 3
static int regional(int index, char *out, int cap)
{
    static const df_u32 services[FAKE_REGION_LOCATIONS] = { MAP_SERVICE_TEMPLE_FIRST, (MAP_SERVICE_TEMPLE_FIRST << 1) | MAP_SERVICE_TAVERN, MAP_SERVICE_ARMOUR };
    int pick;

    pick = talk_regional_pick(index, services, FAKE_REGION_LOCATIONS, 0);
    if (pick < 0) { out[0] = 0; return 0; }
    snprintf(out, (size_t)cap, "Town %d", pick);
    return 1;
}

/* A regional row asked: the row whose service bits are these is found in the list (scrolled into view), clicked and asked; what the person said, whole. */
static const char *ask_regional(df_u32 bits)
{
    const TalkWin *w = talkwin_state();
    TwItem item;
    int r;

    for (r = 1; talkwin_item(r, &item) && talk_regional_services(item.value) != bits; r++) { }
    if (r >= w->count) { return ""; }
    while (r < w->top) { talkwin_key(TW_KEY_UP); }
    while (r - w->top >= TW_LIST_ROWS) { talkwin_key(TW_KEY_DOWN); }
    talkwin_click(20, 71 + (r - w->top) * 7 + 2);
    talkwin_key(TW_KEY_ENTER);
    return w->last;
}

static int distance(unsigned id)
{
    return id == 100u ? 900 : 5000;
}

static int said_news;
static int news(int faction, char *out, int cap)
{
    (void)faction;
    snprintf(out, (size_t)cap, "A dragon was seen.");
    return said_news;
}

/* The record's raw words, with the hint and key put where the macros are, so a test can see them. */
static int say(int text, const TalkWinSay *ctx, char *out, int cap)
{
    snprintf(out, (size_t)cap, "[%d|%s|%s|%s]", text, ctx->key ? ctx->key : "", ctx->loc ? ctx->loc : "", ctx->hint ? ctx->hint : "");
    return (int)strlen(out);
}

static int width(const char *t)
{
    return (int)strlen(t) * 5;
}

static int click_in(int button)
{
    const short *b;

    b = talkwin_button(button);
    return talkwin_click(b[0] + 2, b[1] + 2);
}

/* A click on the list's row r (rows are seven pixels from 71). */
static int row_click(int r)
{
    return talkwin_click(20, 71 + r * 7 + 2);
}

/* The Where-is People list: two quest people, one standing in a building and one not. */
static int people_count(unsigned npc) { (void)npc; return 2; }
static int person_name(unsigned npc, int i, char *out, int cap) { (void)npc; snprintf(out, (size_t)cap, i ? "Lady Nowhere" : "Sir Housed"); return 1; }
static unsigned person_building(unsigned npc, int i) { (void)npc; return i ? 0u : 100u; }

void check_talkwin(void)
{
    static TalkWinWorld world;
    TalkWho who;
    TalkPlayer player;
    static const int none[1] = { 0 };
    const TalkWin *w;
    int text, i, found, person, group;

    standing_defaults(standing_state());
    for (i = 0; i < 5; i++) { character_state()->reputation[i] = 0; }
    world.buildings = town; world.building_name = name; world.town_has = has; world.regional_found = regional;
    world.distance = distance; world.news = news; world.say = say; world.width = width;
    world.outdoors = 1; world.region = 17; world.no_work = 0;
    talkwin_world(&world);
    player.members = none; player.member_count = 0; player.temple_rank = 0;

    /* Any individual under a group (type 4) in the real table. */
    person = 0;
    for (i = 0; i < faction_total() && !person; i++) {
        const FactionDef *d;

        d = faction_def(i);
        if (d->type == 15 && d->parent) { person = d->id; group = d->parent; }
    }
    (void)group;
    check_expect(person != 0, "talkwin: no regional person in FACTION.TXT");
    if (!person) { return; }
    who.npc = 555u; who.faction = person; who.person = 1; who.blocked = 0;

    check_expect(talkwin_open(&who, &player, &text) && talkwin_state()->open, "talkwin: a person would not talk");
    w = talkwin_state();
    check_expect(w->categories && w->mode == 1 && w->tone == TONE_NORMAL && w->answer_count > 0, "talkwin: the window did not open on the categories with a greeting");
    /* Where-is lists the categories the town has (bank 2, armorer 1, tavern 12, and "General" is for none here) and Regional. */
    check_expect(w->count == 4 && !strcmp(w->item[0].text, "Armorers") && !strcmp(w->item[1].text, "Banks") &&
                 !strcmp(w->item[2].text, "Taverns") && !strcmp(w->item[3].text, "Regional"), "talkwin: the categories are not the town's");

    /* Pick Taverns: the first row is the way back, then the nearest first. */
    row_click(2);
    check_expect(w->row == 12, "talkwin: a category click did not select its number");
    click_in(TB_OKAY);
    {
        TwItem previous, near, far;

        check_expect(!w->categories && w->category == 12 && w->count == 3 && w->row == 1 &&
                     talkwin_item(0, &previous) && !strcmp(previous.text, "Previous List") &&
                     talkwin_item(1, &near) && !strcmp(near.text, "Place 102") &&
                     talkwin_item(2, &far) && !strcmp(far.text, "Place 101"), "talkwin: the tavern list is not nearest first");
    }
    check_expect(w->question_count > 0 && strstr(w->question[0], "[7226|Place 102") != 0, "talkwin: the question for the nearest tavern is not 7226 (normal tone) with its name");

    /* Tones change the question's record. */
    click_in(TB_BLUNT);
    check_expect(w->tone == TONE_BLUNT && strstr(w->question[0], "[7227|") != 0, "talkwin: a blunt tone did not change the question");
    click_in(TB_NORMAL);

    /* Ask: the question is logged marked asked, and an answer follows with the hint said; the hint for a far place is 7333. */
    i = w->answer_count;
    click_in(TB_OKAY);
    check_expect(w->answer_count > i + 2, "talkwin: asking did not log and answer");
    found = 0;
    for (i = 0; i < w->answer_count; i++) { if (w->asked[i]) { found = 1; } }
    check_expect(found, "talkwin: the question was not marked asked in the log");
    found = 0;
    for (i = 0; i < w->answer_count; i++) { if (strstr(w->answer[i], "|[7333|") || strstr(w->answer[i], "|[7332|")) { found = 1; } }
    check_expect(found, "talkwin: a far tavern's answer carries neither directions (7332) nor the vague one (7333)");

    /* Back to the categories by the first row; Escape on them leaves. */
    row_click(0);
    check_expect(w->categories, "talkwin: Previous List did not go back");

    /*
     * Regional (talk_find_regional): the town has none of the 28 (the fake town_has), so the list is the way back, the 8 temples, the region's own order, the two guilds and the 8
     * shops. The answer is record 28, which is only its hint: record 10 with the town found (%fcn; the fake say shows it as the place) when a location elsewhere in the region has the
     * service, record 11 when none has. The town the player is in is never the answer, and the armourer's bit is read (FALL.EXE never reads it).
     */
    row_click(3);
    click_in(TB_OKAY);
    check_expect(!w->categories && w->category == TALK_REGIONAL && w->count == 1 + TALK_REGIONAL_TEMPLES + 1 + 2 + (TALK_REGIONAL_ROWS - TALK_REGIONAL_SHOPS),
                 "talkwin: the regional list is not the temples, the region's order, the guilds and the shops");
    {
        const char *said;

        said = ask_regional(MAP_SERVICE_TAVERN);
        check_expect(!strncmp(said, "[28|", 4) && strstr(said, "|[10|") && strstr(said, "|Town 1|"), "talkwin: a regional tavern was not answered with the town that has one (record 10 in 28)");
        said = ask_regional(MAP_SERVICE_TEMPLE_FIRST << 1);
        check_expect(strstr(said, "|[10|") && strstr(said, "|Town 1|"), "talkwin: a regional temple was not found by its god's bit");
        said = ask_regional(MAP_SERVICE_ARMOUR);
        check_expect(strstr(said, "|[10|") && strstr(said, "|Town 2|"), "talkwin: a regional armourer was not found by the map's armourer bit");
        said = ask_regional(MAP_SERVICE_BANK);
        check_expect(!strncmp(said, "[28|", 4) && strstr(said, "|[11|") && !strstr(said, "Town"), "talkwin: a service no location of the region has was not answered with record 11");
        said = ask_regional(MAP_SERVICE_TEMPLE_FIRST);
        check_expect(strstr(said, "|[11|") && !strstr(said, "Town"), "talkwin: the town the player is in was named as the place elsewhere");
    }
    /* The rule's edges: no row, no bits; a table of nothing, no location. */
    check_expect(talk_regional_services(-1) == 0 && talk_regional_services(TALK_REGIONAL_ROWS) == 0 && talk_regional_pick(0, 0, 0, -1) == -1, "talkwin: the regional search answered for no row or no map");
    check_expect(talkwin_key(TW_KEY_ESC) && w->categories, "talkwin: Escape did not go back from the regional list to the categories");
    check_expect(!talkwin_key(TW_KEY_ESC) && !talkwin_state()->open, "talkwin: Escape on the categories did not leave");

    /* Tell me about: news row first, then the organisations; the news once, then 1457 (no roll). */
    check_expect(talkwin_open(&who, &player, &text), "talkwin: a person would not talk again");
    said_news = 1;
    click_in(TB_TELL);
    check_expect(w->mode == 0 && w->count == 35 && !strcmp(w->item[0].text, "Any news?") && w->row == 0, "talkwin: tell me about does not list the news and 34 organisations");
    /* The wheel (ours): over the list (left of its arrows) the list scrolls, over the conversation's side the answers do and the list stays; the selected row stays. */
    check_expect(talkwin_wheel(-2, talkwin_button(TB_LIST)[0] + 2) && w->top == 2 && w->row == 0, "talkwin: the wheel over the list did not scroll it two rows");
    talkwin_wheel(-1, talkwin_button(TB_LIST_UP)[2] + 40);
    check_expect(w->top == 2, "talkwin: the wheel over the answers moved the list");
    talkwin_wheel(-w->count, talkwin_button(TB_LIST)[0] + 2);
    check_expect(w->top == w->count - TW_LIST_ROWS, "talkwin: the wheel did not stop at the list's last rows");
    check_expect(talkwin_wheel(w->count, talkwin_button(TB_LIST)[0] + 2) && w->top == 0 && w->row == 0, "talkwin: the wheel did not scroll back to the first row");
    check_expect(strstr(w->question[0], "[7232|") != 0, "talkwin: the news question is not 7232 at a normal tone");
    click_in(TB_OKAY);
    check_expect(strstr(w->answer[w->answer_count - 1], "dragon") != 0, "talkwin: the news was not said");
    click_in(TB_OKAY);
    check_expect(strstr(w->answer[w->answer_count - 1], "1457") != 0, "talkwin: the news was told twice");
    /* The answers, asked again until they outgrow their pane, scroll by the wheel over the conversation's side, and the list stays. */
    for (i = 0; i < TW_ANSWER_ROWS && w->answer_count <= TW_ANSWER_ROWS; i++) { click_in(TB_OKAY); }
    check_expect(w->answer_count > TW_ANSWER_ROWS && w->answer_scroll == w->answer_count - TW_ANSWER_ROWS, "talkwin: the answers did not outgrow their pane, scrolled to the last");
    i = w->top;
    check_expect(talkwin_wheel(1, talkwin_button(TB_LIST_UP)[2] + 40) && w->answer_scroll == w->answer_count - TW_ANSWER_ROWS - 1 && w->top == i,
                 "talkwin: the wheel over the answers did not scroll them a line, the list left as it was");

    /* Work: a question of its own, answered by 8078 when there is none; asked after the news it is still 1457 (the news check comes first). */
    click_in(TB_WORK);
    click_in(TB_OKAY);
    check_expect(strstr(w->answer[w->answer_count - 1], "1457") != 0, "talkwin: work after the news was not 1457");
    talkwin_close();
    check_expect(talkwin_open(&who, &player, &text), "talkwin: a person would not talk a third time");
    world.no_work = 1;
    said_news = 0;
    talkwin_world(&world);
    click_in(TB_TELL);
    click_in(TB_WORK);
    click_in(TB_OKAY);
    check_expect(strstr(w->answer[w->answer_count - 1], "8078") != 0, "talkwin: no work was not 8078");
    talkwin_close();

    /* The People tab of Where is lists the quests' people in quest order; Copy to logbook keeps the last answer only. */
    world.no_work = 0; world.people_count = people_count; world.person_name = person_name; world.person_building = person_building;
    talkwin_world(&world);
    check_expect(talkwin_open(&who, &player, &text), "talkwin: a person would not talk for the people list");
    click_in(TB_PEOPLE);
    check_expect(w->mode == 1 && w->tab == 1 && w->count == 2 && !strcmp(w->item[0].text, "Sir Housed") && !strcmp(w->item[1].text, "Lady Nowhere") && w->row == 0,
                 "talkwin: the People tab does not list the quests' people from the first row");
    click_in(TB_OKAY);
    check_expect(w->last[0] != 0, "talkwin: an answer left nothing for Copy to logbook");
    talkwin_close();
}
