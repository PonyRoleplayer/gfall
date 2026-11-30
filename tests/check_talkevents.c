#include <stdio.h>
#include <string.h>
#include "check_talkevents.h"
#include "check_util.h"
#include "game/dagger/play/people/talkevents.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/config.h"
#include "engine/core/mem.h"

/*
 * Street talk during events (docs/game-street-talk-events.md 10.1): each event and stage's factor, extra and topic; several at once; no holiday changing anything; a killing seen talked of
 * for three days, naming the victim and not the player, the ninth town forgetting the first; the war's line naming both sides, the persecution's the temple, no notice's signature said.
 */

/* A day far into a game (past the events' rests), and the days a year is tried over for the holidays. */
#define TE_TEST_DAY 1000u
#define TE_TEST_DRAWS 64
#define STATE_EDIT ((GameState *)game_state())

static void te_fresh(void)
{
    standing_defaults(standing_state());
    politics_defaults(politics_state());
    STATE_EDIT->minutes = TE_TEST_DAY * MINUTES_PER_DAY;
    events_start(TE_TEST_DAY);
    talkevents_reset();
}

static int te_pair(int *a, int *b)
{
    int r, o;

    for (r = 0; r < REGIONS; r++) {
        if (politics_ruler(r) < 0) { continue; }
        for (o = 0; o < REGIONS; o++) { if (o != r && politics_ruler(o) >= 0 && regions_border(r, o)) { *a = r; *b = o; return 1; } }
    }
    return 0;
}

/* A topic's lines over many draws: one said that holds want (and none that holds avoid, nor "--"). */
static int topic_says(const ChatterMods *m, int k, const char *want, const char *avoid)
{
    char line[CHATTER_LINE];
    df_u32 draw = 1u;
    int i, found = 0, bad = 0;

    if (k >= m->extra_topics || !m->extra_topic[k].say) { return 0; }
    for (i = 0; i < TE_TEST_DRAWS; i++) {
        if (!m->extra_topic[k].say(&draw, line, (int)sizeof(line))) { continue; }
        found |= !want || strstr(line, want) != 0;
        bad |= strstr(line, "--") != 0 || strchr(line, '%') != 0 || (avoid && strstr(line, avoid) != 0);
    }
    return found && !bad;
}

static void step_day(df_u32 *day) { (*day)++; STATE_EDIT->minutes = *day * MINUTES_PER_DAY; events_day(*day); }

void check_talkevents(void)
{
    Config on = *game_config(), was = *game_config();
    ChatterMods m;
    df_u32 day, minutes = game_state()->minutes, random = game_state()->random;
    int a, b, j;
    char ruler[RUMOUR_TEXT];

    on.flags &= ~CONFIG_FLAG_NO_REGION_EVENTS;
    config_set(&on);
    chatter_load();
    if (!te_pair(&a, &b)) { check_expect(0, "talkevents: no two bordering regions with rulers"); config_set(&was); return; }

    /* No event: neutral. Out of a town: neutral. */
    te_fresh();
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.chance_percent == MODS_CHANCE_NEUTRAL && !m.most_extra && !m.extra_topics, "talkevents: a town with no event is not neutral");
    /* No holiday changes it: every day of a year gives the same (6.1). */
    for (day = TE_TEST_DAY, j = 0; day < TE_TEST_DAY + DAYS_PER_YEAR; day++) {
        STATE_EDIT->minutes = day * MINUTES_PER_DAY;
        talkevents_mods(a, 0, 1, &m);
        j |= m.chance_percent != MODS_CHANCE_NEUTRAL || m.most_extra || m.extra_topics;
    }
    check_expect(!j, "talkevents: a day of the year (a holiday) changed the talk");

    /* The plague (5): three quarters at its edges, half at its worst, its notice said as speech, no signature. */
    te_fresh();
    events_begin(a, EVENT_PLAGUE, -1, EVENTS_DAYS_MOST);
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.chance_percent == TALK_FACTOR_QUIET && m.extra_topics == 1 && m.extra_topic[0].weight == TALK_EVENT_WEIGHT && topic_says(&m, 0, "plague", 0),
                 "talkevents: a plague's beginning is not three quarters, with its notice said");
    day = TE_TEST_DAY;
    while (events_days_left(a, EVENT_PLAGUE) && events_state()->ev[a][EVENT_PLAGUE].stage != EVENT_MIDDLE) { step_day(&day); }
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.chance_percent == TALK_FACTOR_PLAGUE, "talkevents: a plague at its worst is not half the talk");
    /* With a famine too: the factors multiply, the topics join. */
    events_begin(a, EVENT_FAMINE, -1, EVENTS_DAYS_MOST);
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.chance_percent == TALK_FACTOR_PLAGUE * TALK_FACTOR_QUIET / TALK_FACTOR_NEUTRAL && m.extra_topics == 2 && topic_says(&m, 1, "famine", 0),
                 "talkevents: a plague and a famine did not multiply their factors and join their topics");

    /* The war (5): its line names both sides; won half again and one more, lost three quarters; 1408 the winner first. */
    te_fresh();
    for (j = 0; j < FACTION_LINKS; j++) { standing_state()->ally[politics_ruler(a)][j] = standing_state()->ally[politics_ruler(b)][j] = -1; }
    standing_state()->power[politics_ruler(a)] = 100; standing_state()->power[politics_ruler(b)] = 1;
    events_begin(a, EVENT_WAR, b, 1);
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.chance_percent == MODS_CHANCE_NEUTRAL && m.extra_topics == 1 && topic_says(&m, 0, politics_ruler_faction_name(b), 0) && topic_says(&m, 0, politics_ruler_faction_name(a), 0),
                 "talkevents: a war's line does not name both sides");
    day = TE_TEST_DAY;
    step_day(&day); step_day(&day);
    talkevents_mods(a, 0, 1, &m);
    check_expect(region_flag(a, REGION_WAR_WON) && m.chance_percent == TALK_FACTOR_WAR_WON && m.most_extra == TALK_EXTRA_WAR_WON && topic_says(&m, 0, politics_ruler_faction_name(a), 0),
                 "talkevents: a war won is not half again and one more, its winner named");
    talkevents_mods(b, 0, 1, &m);
    check_expect(region_flag(b, REGION_WAR_LOST) && m.chance_percent == TALK_FACTOR_QUIET && !m.most_extra, "talkevents: a war lost is not three quarters");

    /* The persecution names its temple; a crime wave's lines are its own. */
    te_fresh();
    events_begin(a, EVENT_TEMPLE, -1, EVENTS_DAYS_MOST);
    talkevents_mods(a, 0, 1, &m);
    if (politics_persecuted_name(a)[0]) { check_expect(topic_says(&m, 0, politics_persecuted_name(a), 0), "talkevents: a persecution's line does not name the temple"); }
    te_fresh();
    events_begin(a, EVENT_CRIME, -1, EVENTS_DAYS_MOST);
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.extra_topics == 1 && topic_says(&m, 0, 0, 0), "talkevents: a crime wave's lines were not said whole");

    /* A killing seen (6.2): the town talks of its victim for three days, above any event, never naming the player; the ninth town forgets the first. */
    te_fresh();
    df_copy(ruler, "Ottilie Vane", (int)sizeof(ruler));
    talkevents_killing(a, 0, ruler);
    talkevents_mods(a, 0, 1, &m);
    check_expect(m.extra_topics == 1 && m.extra_topic[0].weight == TALK_CRIME_WEIGHT && topic_says(&m, 0, "Ottilie Vane", character_state()->name[0] ? character_state()->name : 0),
                 "talkevents: a killing seen is not talked of with its victim's name");
    talkevents_mods(a, 1, 1, &m);
    check_expect(!m.extra_topics, "talkevents: another town talked of the killing");
    STATE_EDIT->minutes += (df_u32)TALK_CRIME_HOURS * MINUTES_PER_HOUR;
    talkevents_mods(a, 0, 1, &m);
    check_expect(!m.extra_topics, "talkevents: a killing was still talked of after three days");
    te_fresh();
    for (j = 0; j <= TALK_CRIMES_KEPT; j++) { talkevents_killing(a, j, ruler); }
    talkevents_mods(a, 0, 1, &m);
    check_expect(!m.extra_topics, "talkevents: the ninth town's killing did not push out the first");
    talkevents_mods(a, TALK_CRIMES_KEPT, 1, &m);
    check_expect(m.extra_topics == 1, "talkevents: the newest killing was forgotten");

    te_fresh();
    events_start(0);
    talkevents_reset();
    STATE_EDIT->minutes = minutes; STATE_EDIT->random = random;
    config_set(&was);
}
