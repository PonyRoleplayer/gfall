#include <stdio.h>
#include <string.h>
#include "check_chatter.h"
#include "check_util.h"
#include "game/dagger/play/people/chatter.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/state.h"
#include "game/dagger/formats/textrsc.h"
#include "game/dagger/play/config.h"
#include "engine/core/mem.h"

/*
 * Talk in the street, the talk itself (docs/game-street-talk.md 13.1): the steps in order and their times, the macros bound to the two (never the player), the topics and their weights,
 * new rulers never told, the modifiers, manners and friendships stable, the rests and the pairs noted, the setting held, the records read once and none while a talk runs.
 */

/* A frame's step, and how many frames a whole talk is given at most (some 40 seconds, with room). */
#define CHATTER_TEST_STEP 0.05f
#define CHATTER_TEST_FRAMES 2000
/* The lines a talk says at most (nine steps), with room. */
#define STEPS_TEST_MOST 16
/* A settings text's room, and a street_talks a file might hold past the cap. */
#define CONFIG_TEST_TEXT CONFIG_TEXT_MOST
#define CONFIG_TEST_PAST_CAP "9"
/* Talks drawn to try the words over many. */
#define CHATTER_TEST_TALKS 200
/* Two numbers known to be friends or strangers are looked for among these. */
#define CHATTER_TEST_NUMBERS 64
/* The names the tests' talkers have: what a first name is cut from. */
static void test_name(unsigned who, int female, char *out, int cap)
{
    (void)female;
    df_copy(out, who & 1 ? "Anna Smith" : "Bertrand Holt", cap);
}
static int g_extra_said;
static int extra_topic(df_u32 *draw, char *out, int cap) { (void)draw; df_copy(out, "An extra topic.", cap); g_extra_said++; return 1; }
static int no_news(df_u32 *draw, char *out, int cap) { (void)draw; (void)out; (void)cap; return 0; }

/* A whole talk run frame by frame: the steps met in order and their speakers; the lines said. */
static int run_talk(const ChatterTalker *a, const ChatterTalker *b, int *steps, int *speakers, int most, char lines[][CHATTER_LINE])
{
    int slot = chatter_begin(a, b), frame, n = 0, last = -1, step, speaker;
    char line[CHATTER_LINE];

    if (slot < 0) { return 0; }
    for (frame = 0; frame < CHATTER_TEST_FRAMES; frame++) {
        if (!chatter_talk(slot, 0, 0, &step)) { break; }
        if (step == TALK_STEP_DONE) { chatter_finish(slot); break; }
        if (step != last && chatter_line(slot, &speaker, line, (int)sizeof(line)) && n < most) {
            steps[n] = step; speakers[n] = speaker;
            if (lines) { df_copy(lines[n], line, CHATTER_LINE); }
            n++; last = step;
        }
        chatter_frame(CHATTER_TEST_STEP);
    }
    return n;
}

void check_chatter(void)
{
    ChatterTalker a, b;
    ChatterMods mods;
    static char lines[STEPS_TEST_MOST][CHATTER_LINE];
    int steps[STEPS_TEST_MOST], speakers[STEPS_TEST_MOST], n, i, k, ok, friends = -1, strangers = -1;
    df_u32 reads;

    check_expect(chatter_load() && chatter_variants(RECORD_TALK_HAIL) > 0 && chatter_variants(RECORD_GOSSIP_LAST) > 0, "chatter: the talk's records did not read");
    reads = textrsc_reads();
    check_expect(chatter_load() && textrsc_reads() == reads, "chatter: the records were read again");
    chatter_reset();
    chatter_set_names(test_name);
    chatter_set_news(no_news, no_news);
    chatter_set_pages(0);
    chatter_set_town("Daggerfall", "The King", 0);
    chatter_set_most(TALKS_DEFAULT);
    mem_zero(&a, sizeof(a)); mem_zero(&b, sizeof(b));
    a.who = 2u; a.pool = 10; b.who = 3u; b.pool = 11;

    /* The steps in order (4.3): hail, greeting back, asking, telling, reacting, perhaps the second exchange, the closing line by the last teller, the parting. */
    n = run_talk(&a, &b, steps, speakers, STEPS_TEST_MOST, lines);
    ok = n >= 6 && steps[0] == TALK_STEP_HAIL && speakers[0] == a.pool && steps[1] == TALK_STEP_GREET && speakers[1] == b.pool && steps[2] == TALK_STEP_ASK && speakers[2] == a.pool &&
         steps[3] == TALK_STEP_TELL && speakers[3] == b.pool && steps[4] == TALK_STEP_REACT && speakers[4] == a.pool && steps[n - 1] == TALK_STEP_CLOSE;
    if (ok && n > 6) { ok = n == 9 && steps[5] == TALK_STEP_ASK_BACK && speakers[5] == b.pool && steps[6] == TALK_STEP_TELL_BACK && speakers[6] == a.pool && steps[7] == TALK_STEP_REACT_BACK && speakers[8] == a.pool; }
    else if (ok) { ok = speakers[5] == b.pool; }
    check_expect(ok, "chatter: a talk's steps are not hail, greeting, asking, telling, reacting, then the last teller's closing line");
    check_expect(lines[3][0] != 0, "chatter: the telling said nothing");
    check_expect(textrsc_reads() == reads, "chatter: a running talk read the file");

    /* The words over many talks: no macro left, never the player; the closing line one of 7220's ending variants. */
    ok = 1;
    for (i = 0; i < CHATTER_TEST_TALKS; i++) {
        a.who = (unsigned)(i * 2 + 100); b.who = (unsigned)(i * 2 + 101);
        n = run_talk(&a, &b, steps, speakers, STEPS_TEST_MOST, lines);
        for (k = 0; k < n; k++) {
            ok &= strchr(lines[k], '%') == 0 && (!character_state()->name[0] || strstr(lines[k], character_state()->name) == 0);
        }
        if (n > 0) {
            char close[CHATTER_LINE], all_right[CHATTER_LINE], okay[CHATTER_LINE], whatever[CHATTER_LINE];

            df_copy(close, lines[n - 1], CHATTER_LINE);
            chatter_say(RECORD_TALK_CLOSE, CLOSE_ALL_RIGHT, 0, 0, all_right, CHATTER_LINE);
            chatter_say(RECORD_TALK_CLOSE, CLOSE_OKAY, 0, 0, okay, CHATTER_LINE);
            chatter_say(RECORD_TALK_CLOSE, CLOSE_WHATEVER, 0, 0, whatever, CHATTER_LINE);
            ok &= !strcmp(close, all_right) || !strcmp(close, okay) || !strcmp(close, whatever);
        }
    }
    check_expect(ok, "chatter: a line kept a macro, named the player, or closed with an opening variant of 7220");

    /* The macros (5.2): the hail's %n is the listener's first name between friends, else an address word; %pcf the listener's first name. */
    for (i = 0; i < CHATTER_TEST_NUMBERS && (friends < 0 || strangers < 0); i++) {
        if (chatter_friends(1u, (unsigned)i)) { if (friends < 0) { friends = i; } } else if (strangers < 0) { strangers = i; }
    }
    check_expect(friends >= 0 && strangers >= 0, "chatter: no friends and no strangers among the numbers");
    if (friends >= 0 && strangers >= 0) {
        char said[CHATTER_LINE], address[CHATTER_LINE];
        int manner, named = 0, addressed = 0, v, w;

        a.who = 1u;
        manner = chatter_manner(a.who);
        for (v = 0; v < chatter_variants(RECORD_TALK_HAIL + manner); v++) {
            b.who = (unsigned)friends;
            chatter_say(RECORD_TALK_HAIL + manner, v, &a, &b, said, CHATTER_LINE);
            named += strstr(said, b.who & 1 ? "Anna" : "Bertrand") != 0;
            b.who = (unsigned)strangers;
            chatter_say(RECORD_TALK_HAIL + manner, v, &a, &b, said, CHATTER_LINE);
            for (w = 0; w < chatter_variants(RECORD_TALK_ADDRESS + manner); w++) {
                chatter_say(RECORD_TALK_ADDRESS + manner, w, 0, 0, address, CHATTER_LINE);
                addressed += address[0] && strstr(said, address) != 0;
            }
            check_expect(strstr(said, "Smith") == 0 && strstr(said, "Holt") == 0, "chatter: a hail named a surname");
        }
        check_expect(named > 0 && addressed > 0, "chatter: a hail's %n is not the friend's first name, or the stranger's address word");
        b.who = 3u;
        chatter_say(RECORD_TALK_GREET_FRIEND, 0, &b, &a, said, CHATTER_LINE);
        /* 7208's first variant names the listener (a, number 1: "Anna"). */
        check_expect(strstr(said, "Anna") != 0, "chatter: %pcf is not the listener's first name");
    }

    /* The factions' news for a talk (6): never a new ruler (1406, 1480). */
    {
        PoliticsState *po = politics_state();
        char said[RUMOUR_TEXT];
        df_u32 draw = 1u;
        int ruler = 0, news = 0;

        for (i = 0; i < RUMOURS_MOST; i++) { po->rumour[i].used = 0; }
        for (i = 0; i < 3; i++) {
            po->rumour[i].used = 1; po->rumour[i].flags = NEWSFLAG_FACTION; po->rumour[i].expires = game_state()->minutes + RUMOUR_LIFE;
        }
        po->rumour[0].kind = NEWS_RULER_GOSSIP; df_copy(po->rumour[0].text, "A new ruler's gossip.", RUMOUR_TEXT);
        po->rumour[1].kind = NEWS_NEW_RULER; df_copy(po->rumour[1].text, "A new ruler.", RUMOUR_TEXT);
        po->rumour[2].kind = NEWS_ALLIANCE; df_copy(po->rumour[2].text, "An alliance.", RUMOUR_TEXT);
        for (i = 0; i < CHATTER_TEST_TALKS; i++) {
            if (!politics_street_news(&draw, said, (int)sizeof(said))) { continue; }
            ruler += strstr(said, "ruler") != 0; news++;
        }
        check_expect(news > 0 && !ruler, "chatter: a street talk told of a new ruler");
        for (i = 0; i < RUMOURS_MOST; i++) { po->rumour[i].used = 0; }
    }

    /* Manners and friendship stable (5.1). */
    check_expect(chatter_manner(12345u) == chatter_manner(12345u) && chatter_friends(7u, 9u) == chatter_friends(9u, 7u), "chatter: a manner or a friendship is not stable");

    /* The rests and the pairs noted (4.1): a pair is offered once a visit; a talker rests after a talk. */
    chatter_reset();
    mods.chance_percent = MODS_CHANCE_MOST; mods.most_extra = 0; mods.extra_topics = 0; mods.pad = 0;
    chatter_set_mods(&mods);
    for (i = 0, k = 0; i < CHATTER_TEST_TALKS; i++) { k += chatter_pair_ok(500u + (unsigned)i * 2u, 501u + (unsigned)i * 2u); }
    check_expect(k > 0, "chatter: no pair was ever let talk");
    /* The last pair offered is among the TALK_PAIRS_KEPT noted. */
    check_expect(!chatter_pair_ok(500u + (unsigned)(CHATTER_TEST_TALKS - 1) * 2u, 501u + (unsigned)(CHATTER_TEST_TALKS - 1) * 2u) &&
                 !chatter_pair_ok(501u + (unsigned)(CHATTER_TEST_TALKS - 1) * 2u, 500u + (unsigned)(CHATTER_TEST_TALKS - 1) * 2u), "chatter: a pair noted this visit was offered again");
    a.who = 900u; b.who = 901u;
    run_talk(&a, &b, steps, speakers, STEPS_TEST_MOST, 0);
    check_expect(!chatter_pair_ok(900u, 950u), "chatter: a talker did not rest after a talk");

    /* The modifiers (8): chance 0 starts none; most_extra held to the cap; 0 is off; an extra topic told by its weight. */
    chatter_reset();
    mods.chance_percent = 0; chatter_set_mods(&mods);
    for (i = 0, k = 0; i < CHATTER_TEST_TALKS; i++) { k += chatter_pair_ok(2000u + (unsigned)i * 2u, 2001u + (unsigned)i * 2u); }
    check_expect(!k, "chatter: a pair talked with the modifiers' chance at 0");
    mods.chance_percent = MODS_CHANCE_NEUTRAL; mods.most_extra = TALKS_MOST_CAP * 2; chatter_set_mods(&mods);
    chatter_set_most(TALKS_DEFAULT);
    check_expect(chatter_allowed() == TALKS_MOST_CAP, "chatter: the modifiers took the talks past the cap");
    chatter_set_most(0);
    check_expect(chatter_allowed() == 0, "chatter: street_talks 0 is not off");
    chatter_set_most(TALKS_MOST_CAP * 2);
    check_expect(chatter_most() == TALKS_MOST_CAP, "chatter: the setting was not held to the cap");
    chatter_reset();
    chatter_set_most(TALKS_DEFAULT);
    mods.chance_percent = MODS_CHANCE_NEUTRAL; mods.most_extra = 0; mods.extra_topics = 1;
    mods.extra_topic[0].weight = 1; mods.extra_topic[0].say = extra_topic;
    chatter_set_mods(&mods);
    g_extra_said = 0;
    for (i = 0; i < CHATTER_TEST_TALKS / 4; i++) {
        a.who = (unsigned)(3000 + i * 2); b.who = (unsigned)(3001 + i * 2);
        run_talk(&a, &b, steps, speakers, STEPS_TEST_MOST, 0);
    }
    check_expect(g_extra_said > 0, "chatter: an extra topic was never told");
    /* Never more talks than allowed. */
    chatter_reset();
    chatter_set_most(1);
    a.who = 4000u; b.who = 4001u;
    k = chatter_begin(&a, &b);
    a.who = 4002u; b.who = 4003u;
    check_expect(k >= 0 && chatter_begin(&a, &b) < 0 && chatter_running() == 1, "chatter: more talks ran than street_talks allows");
    chatter_end(k);
    chatter_reset();
    chatter_set_most(TALKS_DEFAULT);

    /* The setting (11): read, written and read again; a file's number past the cap held to it; applied to the talk. */
    {
        Config c = *game_config(), was = *game_config(), parsed;
        static char text[CONFIG_TEST_TEXT];

        check_expect(c.street_talks == TALKS_DEFAULT || c.street_talks <= TALKS_MOST_CAP, "chatter: street_talks is not in 0..4");
        c.street_talks = TALKS_MOST_CAP - 1;
        check_expect(config_format(&c, text, (int)sizeof(text)) && config_parse(&parsed, text) && parsed.street_talks == TALKS_MOST_CAP - 1, "chatter: street_talks did not round-trip");
        check_expect(config_parse(&parsed, "street_talks=" CONFIG_TEST_PAST_CAP "\r\n") && parsed.street_talks == TALKS_MOST_CAP, "chatter: a street_talks past the cap was not held to it");
        check_expect(config_set(&c) && chatter_most() == TALKS_MOST_CAP - 1, "chatter: the setting did not reach the talk");
        config_set(&was);
    }
}
