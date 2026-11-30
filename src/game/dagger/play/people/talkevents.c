#include "game/dagger/play/people/talkevents.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/watcom.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/tables/names.h"
#include "engine/core/mem.h"

/* See talkevents.h and docs/game-street-talk-events.md. */

/* The town the topics speak of: the one the modifiers were last worked out for. */
static int g_region = -1, g_index = -1;
static struct { int used, region, index; df_u32 minute; char victim[TALK_VICTIM_NAME]; } g_crime[TALK_CRIMES_KEPT];
static int g_crime_next;
static unsigned g_serial;
/* A ruler's name, the topics' scratch. */
#define RULER_NAME_BYTES 48

void talkevents_reset(void)
{
    mem_zero(g_crime, sizeof(g_crime));
    g_crime_next = 0;
    g_serial++;
}

unsigned talkevents_serial(void) { return g_serial; }

void talkevents_killing(int region, int index, const char *victim)
{
    int i, slot = -1;

    /* The same town again: its newest killing replaces the old. Else the oldest is forgotten first (the ring's next). */
    for (i = 0; i < TALK_CRIMES_KEPT && slot < 0; i++) { if (g_crime[i].used && g_crime[i].region == region && g_crime[i].index == index) { slot = i; } }
    if (slot < 0) { slot = g_crime_next; g_crime_next = (g_crime_next + 1) % TALK_CRIMES_KEPT; }
    g_crime[slot].used = 1; g_crime[slot].region = region; g_crime[slot].index = index;
    g_crime[slot].minute = game_state()->minutes;
    df_copy(g_crime[slot].victim, victim ? victim : "", TALK_VICTIM_NAME);
    g_serial++;
}

/* The killing the town remembers now, -1 for none (6.2). */
static int killing_here(void)
{
    int i;

    for (i = 0; i < TALK_CRIMES_KEPT; i++) {
        if (g_crime[i].used && g_crime[i].region == g_region && g_crime[i].index == g_index &&
            game_state()->minutes - g_crime[i].minute < (df_u32)TALK_CRIME_HOURS * MINUTES_PER_HOUR) { return i; }
    }
    return -1;
}

/* ---- The topics (5, 6.2) ---- */

static int say_killing(df_u32 *draw, char *out, int cap)
{
    ChatterWords w;
    int k = killing_here();

    if (k < 0 || !g_crime[k].victim[0]) { return 0; }
    mem_zero(&w, sizeof(w));
    w.n = g_crime[k].victim;
    return chatter_say_words(RECORD_TALK_CRIME, TALK_VARIANT_CRIME_KILLED, &w, draw, out, cap);
}

/* The region's names for a notice: its ruling faction, its ruler, its temple. */
static void region_words(ChatterWords *w, char *ruler, int cap)
{
    mem_zero(w, sizeof(*w));
    politics_ruler_name(g_region, ruler, cap);
    w->nrn = ruler;
    w->fx1 = politics_ruler_faction_name(g_region);
    w->fx2 = politics_ruler_faction_name(events_war_other(g_region));
    w->ptm = politics_persecuted_name(g_region);
}

static int say_war(df_u32 *draw, char *out, int cap)
{
    char ruler[RULER_NAME_BYTES];
    ChatterWords w;

    region_words(&w, ruler, (int)sizeof(ruler));
    return w.fx2[0] && chatter_say_words(RECORD_TALK_WAR, TALK_VARIANT_WAR, &w, draw, out, cap);
}

/* 1408: the war won, the winner first: this region's ruler when it won, the other side's when it lost. */
static int say_war_end(df_u32 *draw, char *out, int cap)
{
    char ruler[RULER_NAME_BYTES];
    ChatterWords w;
    const char *mine;

    region_words(&w, ruler, (int)sizeof(ruler));
    if (!w.fx2[0]) { return 0; }
    if (region_flag(g_region, REGION_WAR_LOST)) { mine = w.fx1; w.fx1 = w.fx2; w.fx2 = mine; }
    return chatter_say_words(RECORD_TALK_WAR_WON, -1, &w, draw, out, cap);
}

static int say_notice(int record, int variant, df_u32 *draw, char *out, int cap)
{
    char ruler[RULER_NAME_BYTES];
    ChatterWords w;

    region_words(&w, ruler, (int)sizeof(ruler));
    return chatter_say_words(record, variant, &w, draw, out, cap);
}
static int say_plague(df_u32 *draw, char *out, int cap) { return say_notice(RECORD_TALK_PLAGUE, TALK_VARIANT_PLAGUE, draw, out, cap); }
static int say_famine(df_u32 *draw, char *out, int cap) { return say_notice(RECORD_TALK_FAMINE, TALK_VARIANT_FAMINE, draw, out, cap); }
static int say_temple(df_u32 *draw, char *out, int cap)
{
    return politics_persecuted_name(g_region)[0] && say_notice(RECORD_TALK_TEMPLE, TALK_VARIANT_TEMPLE, draw, out, cap);
}
static int say_witches(df_u32 *draw, char *out, int cap) { return say_notice(RECORD_GOSSIP_FIRST, -1, draw, out, cap); }

/* 1410: lock your doors, or a killing in daylight with a third name from the region's names. */
static int say_crime(df_u32 *draw, char *out, int cap)
{
    char third[TALK_VICTIM_NAME];
    ChatterWords w;
    int variant = draw_private(draw, TALK_VARIANT_CRIME_DOORS, TALK_VARIANT_CRIME_KILLED);

    mem_zero(&w, sizeof(w));
    name_seeded(name_bank_of_region(g_region), draw_private(draw, 0, 1), (df_u32)draw_private(draw, 0, RAND_MAX_WATCOM), third, (int)sizeof(third));
    w.n = third;
    return chatter_say_words(RECORD_TALK_CRIME, variant, &w, draw, out, cap);
}

/* ---- The modifiers (4, 5) ---- */

static void add_topic(ChatterMods *m, int weight, ChatterSay say)
{
    if (m->extra_topics >= CHATTER_EXTRA_TOPICS) { return; }
    m->extra_topic[m->extra_topics].weight = (unsigned char)weight;
    m->extra_topic[m->extra_topics].say = say;
    m->extra_topics++;
}

void talkevents_mods(int region, int index, int in_town, ChatterMods *out)
{
    int stage, factor = TALK_FACTOR_NEUTRAL;

    mem_zero(out, sizeof(*out));
    out->chance_percent = MODS_CHANCE_NEUTRAL;
    g_region = region; g_index = index;
    if (!in_town || region < 0 || region >= REGIONS) { return; }
    /* The killing first: above any event's, and the first to keep its place when the topics are many. */
    if (killing_here() >= 0) { add_topic(out, TALK_CRIME_WEIGHT, say_killing); }
    if (events_running(region, EVENT_WAR, &stage)) {
        if (stage == EVENT_END && region_flag(region, REGION_WAR_WON)) {
            factor = factor * TALK_FACTOR_WAR_WON / TALK_FACTOR_NEUTRAL;
            out->most_extra += TALK_EXTRA_WAR_WON;
            add_topic(out, TALK_EVENT_WEIGHT, say_war_end);
        } else if (stage == EVENT_END) {
            factor = factor * TALK_FACTOR_QUIET / TALK_FACTOR_NEUTRAL;
            add_topic(out, TALK_EVENT_WEIGHT, say_war_end);
        } else {
            add_topic(out, TALK_EVENT_WEIGHT, say_war);
        }
    }
    if (events_running(region, EVENT_PLAGUE, &stage)) {
        factor = factor * (stage == EVENT_MIDDLE ? TALK_FACTOR_PLAGUE : TALK_FACTOR_QUIET) / TALK_FACTOR_NEUTRAL;
        add_topic(out, TALK_EVENT_WEIGHT, say_plague);
    }
    if (events_running(region, EVENT_FAMINE, &stage)) {
        factor = factor * TALK_FACTOR_QUIET / TALK_FACTOR_NEUTRAL;
        add_topic(out, TALK_EVENT_WEIGHT, say_famine);
    }
    if (events_running(region, EVENT_WITCHES, 0)) { add_topic(out, TALK_EVENT_WEIGHT, say_witches); }
    if (events_running(region, EVENT_CRIME, 0)) { add_topic(out, TALK_EVENT_WEIGHT, say_crime); }
    if (events_running(region, EVENT_TEMPLE, 0)) { add_topic(out, TALK_EVENT_WEIGHT, say_temple); }
    /* Held to the talk's own limits: 0..200, and its cap on the talks (chatter_allowed). */
    out->chance_percent = (unsigned char)(factor > MODS_CHANCE_MOST ? MODS_CHANCE_MOST : factor < 0 ? 0 : factor);
}
