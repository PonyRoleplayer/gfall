#include "game/dagger/play/people/events.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/config.h"
#include "game/dagger/places/people.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/play/travel/worldstate.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/diseases.h"
#include "engine/ui/cmd.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

/* See events.h and docs/game-events.md. */

#define ES (events_state())

static void (*g_changed)(int region);

/* Each event's flags: the first and the last of its stages (a war's four: declared, ongoing, won, lost), and the news it writes when it begins. */
static const unsigned char g_first[EVENTS_KINDS] = {
    REGION_WAR_BEGINNING, REGION_PLAGUE_BEGINNING, REGION_FAMINE_BEGINNING, REGION_WITCH_BURNINGS, REGION_CRIME_WAVE, REGION_TEMPLE_PERSECUTED
};
static const unsigned char g_last[EVENTS_KINDS] = {
    REGION_WAR_LOST, REGION_PLAGUE_ENDING, REGION_FAMINE_ENDING, REGION_WITCH_BURNINGS, REGION_CRIME_WAVE, REGION_TEMPLE_PERSECUTED
};
static const unsigned char g_news[EVENTS_KINDS] = { NEWS_WAR_STATE, NEWS_PLAGUE, NEWS_FAMINE, NEWS_WITCHES, NEWS_CRIME, NEWS_TEMPLE };
/* The console's words for them, in the kinds' order. */
static const char *const g_word[EVENTS_KINDS] = { "war", "plague", "famine", "witches", "crime", "temple" };

int events_on(void) { return !(game_config()->flags & CONFIG_FLAG_NO_REGION_EVENTS); }
void events_set_changed(void (*changed)(int region)) { g_changed = changed; }
static void changed(int region) { if (g_changed && region >= 0 && region < REGIONS) { g_changed(region); } }

static df_u32 today(void) { return game_state()->minutes / MINUTES_PER_DAY; }
static int range(int least, int most) { return draw_private(&ES->draw, least, most); }

/* The game's stream lent a seed of the events' own while a politics call draws from it (a flag's countdown, a battle, a rumour's words); the stream as it was given back. */
static df_u32 lend(void)
{
    df_u32 keep = game_state()->random;

    (void)range(0, 0);
    random_seed(ES->draw);
    return keep;
}
static void give_back(df_u32 keep) { random_seed(keep); }

static int multi_stage(int kind) { return kind == EVENT_PLAGUE || kind == EVENT_FAMINE; }

static int flag_set(int region, int kind)
{
    int f;

    for (f = g_first[kind]; f <= g_last[kind]; f++) { if (region_flag(region, f)) { return 1; } }
    return 0;
}

static void flags_clear(int region, int kind)
{
    int f;

    for (f = g_first[kind]; f <= g_last[kind]; f++) { region_flag_clear(region, f); }
}

/* The stage the flags say: a war's won and lost are both its end; a single-flag event is in its middle. */
static int flag_stage(int region, int kind)
{
    int f;

    if (kind == EVENT_WAR) {
        if (region_flag(region, REGION_WAR_BEGINNING)) { return EVENT_BEGINNING; }
        return region_flag(region, REGION_WAR_ONGOING) ? EVENT_MIDDLE : EVENT_END;
    }
    if (!multi_stage(kind)) { return EVENT_MIDDLE; }
    for (f = g_first[kind]; f <= g_last[kind]; f++) { if (region_flag(region, f)) { return f - g_first[kind]; } }
    return EVENT_BEGINNING;
}

/* A stage's days: FALL.EXE's countdown range of its flag (politics_flag_days), held to EVENTS_DAYS_MOST and at least a day. */
static int countdown(int flag)
{
    int least, most;

    politics_flag_days(flag, &least, &most);
    if (most > EVENTS_DAYS_MOST) { most = EVENTS_DAYS_MOST; }
    if (least < 1) { least = 1; }
    if (least > most) { least = most; }
    return range(least, most);
}

/* The plague's and the famine's stage of a whole length (EVENTS_QUARTERS). */
static int quarter_days(int total, int stage)
{
    int begin, end, middle;

    begin = total / EVENTS_QUARTERS; if (begin < 1) { begin = 1; }
    end = (total + EVENTS_QUARTERS / 2) / EVENTS_QUARTERS; if (end < 1) { end = 1; }
    middle = total - begin - end; if (middle < 1) { middle = 1; }
    return stage == EVENT_BEGINNING ? begin : stage == EVENT_END ? end : middle;
}

static int held(int days) { return days > EVENTS_DAYS_MOST ? EVENTS_DAYS_MOST : days; }

/* A war's other side, -1 for none: its record names this region back and its war flags are set (both sides count down together, so its days say nothing at a stage's end). */
static int war_partner(int region)
{
    const RegionEvent *e = &ES->ev[region][EVENT_WAR];
    int o = e->other ? e->other - 1 : -1;

    if (o < 0 || o >= REGIONS || o == region) { return -1; }
    return ES->ev[o][EVENT_WAR].other == region + 1 && flag_set(o, EVENT_WAR) ? o : -1;
}

int events_running(int region, int kind, int *stage)
{
    const RegionEvent *e;

    if (region < 0 || region >= REGIONS || kind < 0 || kind >= EVENTS_KINDS || !events_on()) { return 0; }
    e = &ES->ev[region][kind];
    if (!e->days || !flag_set(region, kind)) { return 0; }
    if (stage) { *stage = e->stage; }
    return 1;
}

int events_war_other(int region)
{
    if (!events_running(region, EVENT_WAR, 0)) { return -1; }
    return ES->ev[region][EVENT_WAR].other ? ES->ev[region][EVENT_WAR].other - 1 : -1;
}

int events_days_left(int region, int kind) { return events_running(region, kind, 0) ? ES->ev[region][kind].days : 0; }

/* The plague's cost to the ruler and the region's temple, at its start and at each of its stages (part D). */
static void plague_cost(int region)
{
    politics_lose_power(politics_temple(region), 1);
    politics_lose_power(politics_ruler(region), 1);
}

/* An event ends (6.1 step 4): its flags cleared, its rumours gone (9), its rest begun. A war lost is remembered as EVENT_LOST through its rest, for the famine's chain. */
static void end_event(int region, int kind, df_u32 day, int rest)
{
    RegionEvent *e = &ES->ev[region][kind];
    int lost = kind == EVENT_WAR && region_flag(region, REGION_WAR_LOST);

    flags_clear(region, kind);
    politics_news_drop(region, g_news[kind]);
    e->days = 0; e->total = 0; e->other = 0;
    e->stage = (unsigned char)(lost ? EVENT_LOST : EVENT_BEGINNING);
    e->rest_until = rest ? day + EVENTS_REST_DAYS : 0;
    changed(region);
}

/* A war's stage on both sides at once: the same days. */
static void war_stage(int a, int b, int stage, int flag_a, int flag_b, int days)
{
    region_flag_set(a, flag_a); region_flag_set(b, flag_b);
    ES->ev[a][EVENT_WAR].stage = ES->ev[b][EVENT_WAR].stage = (unsigned char)stage;
    ES->ev[a][EVENT_WAR].days = ES->ev[b][EVENT_WAR].days = (unsigned char)days;
    changed(a); changed(b);
}

int events_begin(int region, int kind, int other, int days)
{
    RegionEvent *e;
    df_u32 keep, day = today();
    int total;

    if (region < 0 || region >= REGIONS || kind < 0 || kind >= EVENTS_KINDS) { return 0; }
    e = &ES->ev[region][kind];
    if (e->days || flag_set(region, kind)) { return 0; }
    if (kind == EVENT_WAR && (other < 0 || other >= REGIONS || other == region || ES->ev[other][EVENT_WAR].days || flag_set(other, EVENT_WAR))) { return 0; }
    keep = lend();
    e->start_day = day;
    e->other = 0;
    switch (kind) {
    case EVENT_WAR:
        /* Both sides keep the war: the same start, the same days, each the other's region. total holds a stage's days the console set (0: each stage draws its own). */
        ES->ev[other][EVENT_WAR] = *e;
        e->other = (unsigned char)(other + 1); ES->ev[other][EVENT_WAR].other = (unsigned char)(region + 1);
        e->total = ES->ev[other][EVENT_WAR].total = (unsigned char)(days > 0 ? held(days) : 0);
        war_stage(region, other, EVENT_BEGINNING, REGION_WAR_BEGINNING, REGION_WAR_BEGINNING, days > 0 ? held(days) : countdown(REGION_WAR_BEGINNING));
        break;
    case EVENT_PLAGUE:
    case EVENT_FAMINE:
        total = days > 0 ? held(days) : countdown(g_first[kind]);
        e->total = (unsigned char)total;
        e->stage = EVENT_BEGINNING;
        e->days = (unsigned char)quarter_days(total, EVENT_BEGINNING);
        region_flag_set(region, g_first[kind]);
        if (kind == EVENT_PLAGUE) { plague_cost(region); }
        break;
    default:
        total = days > 0 ? held(days) : countdown(g_first[kind]);
        e->total = (unsigned char)total;
        e->stage = EVENT_MIDDLE;
        e->days = (unsigned char)total;
        region_flag_set(region, g_first[kind]);
        /* Part D's costs at the start: the coven burnt, the ruler robbed, the temple outlawed. */
        if (kind == EVENT_WITCHES) { politics_lose_power(politics_coven(region), 1); }
        if (kind == EVENT_CRIME) { politics_lose_power(politics_ruler(region), 1); }
        if (kind == EVENT_TEMPLE) { politics_persecute(region); politics_lose_power(politics_temple(region), 1); }
        break;
    }
    politics_event_news(region, g_news[kind], kind == EVENT_WAR ? other : -1);
    give_back(keep);
    changed(region);
    return 1;
}

/* A war is possible between two regions with rulers: neither at war nor resting from one. */
static int war_free(int region, df_u32 day)
{
    return politics_ruler(region) >= 0 && !ES->ev[region][EVENT_WAR].days && !flag_set(region, EVENT_WAR) && day >= ES->ev[region][EVENT_WAR].rest_until;
}

int events_war_declared(int region, int other)
{
    df_u32 day = today();

    if (other < 0 || other >= REGIONS || !war_free(region, day) || !war_free(other, day)) { return 0; }
    return events_begin(region, EVENT_WAR, other, 0);
}

void events_clear(int region)
{
    int kind, o;

    if (region < 0 || region >= REGIONS) { return; }
    for (kind = 0; kind < EVENTS_KINDS; kind++) {
        if (!ES->ev[region][kind].days && !flag_set(region, kind)) { continue; }
        o = kind == EVENT_WAR ? war_partner(region) : -1;
        end_event(region, kind, today(), 0);
        if (o >= 0) { end_event(o, kind, today(), 0); }
    }
}

/* 6.1 step 1: a flag set with no length is given one, as if it began today. A war looks for its other side among its neighbours at war with no length. */
static void give_length(int region, int kind, df_u32 day)
{
    RegionEvent *e = &ES->ev[region][kind];
    int o, flag;

    e->start_day = day;
    e->stage = (unsigned char)flag_stage(region, kind);
    e->other = 0;
    if (kind == EVENT_WAR) {
        flag = e->stage == EVENT_BEGINNING ? REGION_WAR_BEGINNING : e->stage == EVENT_MIDDLE ? REGION_WAR_ONGOING : REGION_WAR_WON;
        e->total = 0;
        e->days = (unsigned char)countdown(flag);
        for (o = 0; o < REGIONS; o++) {
            if (o == region || !regions_border(region, o) || !flag_set(o, EVENT_WAR) || ES->ev[o][EVENT_WAR].days) { continue; }
            ES->ev[o][EVENT_WAR] = *e;
            ES->ev[o][EVENT_WAR].stage = (unsigned char)flag_stage(o, EVENT_WAR);
            e->other = (unsigned char)(o + 1); ES->ev[o][EVENT_WAR].other = (unsigned char)(region + 1);
            changed(o);
            break;
        }
    } else if (multi_stage(kind)) {
        e->total = (unsigned char)countdown(g_first[kind]);
        e->days = (unsigned char)quarter_days(e->total, e->stage);
    } else {
        e->total = (unsigned char)countdown(g_first[kind]);
        e->days = e->total;
    }
    changed(region);
}

/* 6.1 step 3: a stage at 0 moves on. */
static void move_on(int region, int kind, df_u32 day)
{
    RegionEvent *e = &ES->ev[region][kind];
    int o, winner, days;

    if (multi_stage(kind)) {
        if (e->stage == EVENT_END) { end_event(region, kind, day, 1); return; }
        e->stage++;
        e->days = (unsigned char)quarter_days(e->total, e->stage);
        region_flag_set(region, g_first[kind] + e->stage);
        if (kind == EVENT_PLAGUE) { plague_cost(region); }
        changed(region);
        return;
    }
    if (kind != EVENT_WAR) { end_event(region, kind, day, 1); return; }
    o = war_partner(region);
    if (e->stage == EVENT_END || o < 0) {
        /* Won or lost and over, or a war with no other side left: both rest. */
        end_event(region, kind, day, 1);
        if (o >= 0) { end_event(o, kind, day, 1); }
        return;
    }
    days = e->total ? e->total : countdown(e->stage == EVENT_BEGINNING ? REGION_WAR_ONGOING : REGION_WAR_WON);
    if (e->stage == EVENT_BEGINNING) {
        war_stage(region, o, EVENT_MIDDLE, REGION_WAR_ONGOING, REGION_WAR_ONGOING, days);
        return;
    }
    /* The ongoing stage's end is the battle (6.2): a rout is won and lost (politics_battle sets the flags), no rout a truce, both at rest, the enmity kept. */
    winner = politics_battle(region, o);
    if (winner < 0) {
        end_event(region, kind, day, 1);
        end_event(o, kind, day, 1);
        return;
    }
    war_stage(region, o, EVENT_END, winner == region ? REGION_WAR_WON : REGION_WAR_LOST, winner == o ? REGION_WAR_WON : REGION_WAR_LOST, days);
}

/* 6.1 step 2: a day off; a single-flag event goes from its middle to its end at half its days (the stake's fire to ash). */
static void day_off(int region, int kind, df_u32 day)
{
    RegionEvent *e = &ES->ev[region][kind];
    int o = kind == EVENT_WAR ? war_partner(region) : -1;

    if (e->days) { e->days--; }
    if (o >= 0 && ES->ev[o][kind].days) { ES->ev[o][kind].days--; }
    if (!multi_stage(kind) && kind != EVENT_WAR && e->stage == EVENT_MIDDLE && e->days * 2 <= e->total) { e->stage = EVENT_END; changed(region); }
    if (!e->days) { move_on(region, kind, day); }
}

/* The chains (6.3): what one trouble adds to another's gate or roll. */
static int spreading(int region)
{
    int o, n = 0;

    for (o = 0; o < REGIONS; o++) { if (o != region && region_flag(o, REGION_PLAGUE_ONGOING) && regions_border(region, o)) { n++; } }
    return n * EVENTS_CHAIN_SPREAD;
}
static int scapegoat(int region) { return flag_set(region, EVENT_PLAGUE) || flag_set(region, EVENT_FAMINE) ? EVENTS_CHAIN_SCAPEGOAT : 0; }
static int war_lost(int region, df_u32 day)
{
    const RegionEvent *w = &ES->ev[region][EVENT_WAR];

    return region_flag(region, REGION_WAR_LOST) || (w->stage == EVENT_LOST && day < w->rest_until);
}

/* A trouble's chance in 100 (part D): its power against the ruler's. */
static int trouble(int power, int ruler) { return (power - ruler + EVENTS_TROUBLE_EDGE) / EVENTS_TROUBLE_DIV; }

int events_chance(int region, int kind)
{
    int ruler = politics_ruler(region), mine, other;
    df_u32 day = today();

    if (ruler < 0) { return -1; }
    mine = politics_power(ruler);
    switch (kind) {
    case EVENT_PLAGUE: return EVENTS_GATE + (region_flag(region, REGION_FAMINE_ONGOING) ? EVENTS_CHAIN_FAMINE_PLAGUE : 0) + spreading(region);
    case EVENT_FAMINE: return EVENTS_GATE + (war_lost(region, day) ? EVENTS_CHAIN_WAR_FAMINE : 0);
    case EVENT_WITCHES:
        other = politics_coven(region);
        return other < 0 ? -1 : trouble(politics_power(other), mine) + EVENTS_TROUBLE_BONUS + scapegoat(region);
    case EVENT_CRIME: return trouble(politics_underworld(), mine) + EVENTS_TROUBLE_BONUS + (flag_set(region, EVENT_FAMINE) ? EVENTS_CHAIN_HUNGER_CRIME : 0);
    case EVENT_TEMPLE:
        other = politics_temple(region);
        return other < 0 || politics_power(other) >= mine * EVENTS_TEMPLE_RULER_TIMES ? -1 : trouble(politics_power(other), mine) + EVENTS_TROUBLE_BONUS + scapegoat(region);
    default: return -1;
    }
}

/* Part D's start of one event in a region with a ruler (6.2): the plague's and the famine's gate, then FALL.EXE's second roll against the ruler's factor and allies; the troubles' one roll. */
static int starts(int region, int kind, int ruler)
{
    int chance = events_chance(region, kind);

    if (chance < 0) { return 0; }
    if (kind == EVENT_PLAGUE || kind == EVENT_FAMINE) {
        return range(1, EVENTS_ROLL_TOP) <= chance && range(0, EVENTS_ROLL_TOP) > politics_factor(ruler) + politics_allies_tenth(ruler);
    }
    return range(0, EVENTS_ROLL_TOP) < chance;
}

/* The month's roll (6.2). */
static void month_roll(df_u32 day)
{
    int region, kind, ruler, o;

    for (region = 0; region < REGIONS; region++) {
        ruler = politics_ruler(region);
        if (ruler < 0) { continue; }
        /* What a trouble that holds costs each roll, as part D takes it each round: the temple outlawed, the ruler robbed, the coven burnt. */
        if (events_running(region, EVENT_TEMPLE, 0)) { politics_lose_power(politics_temple(region), 1); }
        if (events_running(region, EVENT_CRIME, 0)) { politics_lose_power(ruler, 1); }
        if (events_running(region, EVENT_WITCHES, 0)) { politics_lose_power(politics_coven(region), 1); }
        for (kind = EVENT_PLAGUE; kind < EVENTS_KINDS; kind++) {
            const RegionEvent *e = &ES->ev[region][kind];

            if (e->days || flag_set(region, kind) || day < e->rest_until) { continue; }
            if (starts(region, kind, ruler)) { events_begin(region, kind, -1, 0); }
        }
        /* Two bordering rulers already enemies, both at peace: a war 1 in EVENTS_WAR_ONE_IN a month. Each pair once, from its lower region. */
        for (o = region + 1; o < REGIONS; o++) {
            if (!regions_border(region, o) || !war_free(region, day) || !war_free(o, day) || !politics_rulers_enemies(region, o)) { continue; }
            if (range(1, EVENTS_WAR_ONE_IN) == 1) { events_begin(region, EVENT_WAR, o, 0); }
        }
    }
}

void events_day(df_u32 day)
{
    int region, kind;
    df_u32 keep;

    if (!events_on()) { return; }
    keep = lend();
    for (region = 0; region < REGIONS; region++) {
        for (kind = 0; kind < EVENTS_KINDS; kind++) {
            RegionEvent *e = &ES->ev[region][kind];
            int set = flag_set(region, kind);

            /* A record whose flags went (FALL.EXE's round while the switch was off, a save's): it ends quietly, no rest. */
            if (e->days && !set) { e->days = 0; e->total = 0; e->other = 0; e->stage = EVENT_BEGINNING; changed(region); continue; }
            if (!e->days) {
                if (set) { give_length(region, kind, day); }
                continue;
            }
            /* A war's pair steps once a day, from the side the loop meets first. */
            if (kind == EVENT_WAR && war_partner(region) >= 0 && war_partner(region) < region) { continue; }
            day_off(region, kind, day);
        }
    }
    if (day - ES->last_roll >= EVENTS_ROLL_DAYS) {
        ES->last_roll = day;
        month_roll(day);
    }
    give_back(keep);
}

void events_start(df_u32 day)
{
    mem_zero(ES, sizeof(*ES));
    ES->last_roll = day;
    /* The events' own stream starts where the game's stands (read, not drawn from). */
    ES->draw = game_state()->random;
}

int events_valid(const EventsState *s)
{
    int region, kind;

    for (region = 0; region < REGIONS; region++) {
        for (kind = 0; kind < EVENTS_KINDS; kind++) {
            const RegionEvent *e = &s->ev[region][kind];

            if (e->days > EVENTS_DAYS_MOST || e->total > EVENTS_DAYS_MOST || e->stage > EVENT_LOST || e->other > REGIONS) { return 0; }
        }
    }
    return 1;
}

/* ---- The street's mood (7.1, 7.2) ---- */

/* One event's row: people, armed, watch of the armed, armoured, festive. */
static void mood_row(int region, int kind, int stage, TownMood *row)
{
    mem_zero(row, sizeof(*row));
    row->people_percent = MOOD_PEOPLE_USUAL;
    switch (kind) {
    case EVENT_WAR:
        if (stage == EVENT_END && region_flag(region, REGION_WAR_WON)) { row->people_percent = MOOD_WAR_WON_PEOPLE; row->festive = 1; break; }
        row->armoured = 1;
        row->watch_of_armed = MOOD_WATCH_OF_ARMED;
        if (stage == EVENT_END) { row->people_percent = MOOD_WAR_LOST_PEOPLE; row->armed_percent = MOOD_WAR_LOST_ARMED; }
        else { row->armed_percent = stage == EVENT_BEGINNING ? MOOD_WAR_BEGIN_ARMED : MOOD_WAR_ARMED; }
        break;
    case EVENT_PLAGUE: row->people_percent = stage == EVENT_MIDDLE ? MOOD_PLAGUE_PEOPLE : MOOD_PLAGUE_EDGE_PEOPLE; break;
    case EVENT_FAMINE: row->people_percent = MOOD_FAMINE_PEOPLE; break;
    default: break;
    }
}

/*
 * How many of each prop set an event's stage shows (docs/game-events.md 7.3, proposals): beginning, middle, end; a war's end won, then lost. Per block for the street's sets, per outer block
 * for the graves and the crosses, once a gate for the heads, once a town for the stake, the stocks and the temple's crosses.
 */
#define PROPS_STAGES 4
#define PROPS_LOST EVENT_LOST
static const struct { unsigned char kind, set, count[PROPS_STAGES]; } g_props[] = {
    { EVENT_PLAGUE, PROPS_PLAGUE_DEAD, { 1, 3, 1, 0 } },
    { EVENT_PLAGUE, PROPS_PLAGUE_HEAPS, { 0, 1, 0, 0 } },
    { EVENT_PLAGUE, PROPS_PLAGUE_FIRES, { 0, 1, 1, 0 } },
    { EVENT_PLAGUE, PROPS_PLAGUE_ASH, { 0, 0, 2, 0 } },
    { EVENT_PLAGUE, PROPS_CARTS, { 1, 1, 1, 0 } },
    { EVENT_PLAGUE, PROPS_GRAVES, { 0, 2, 4, 0 } },
    { EVENT_FAMINE, PROPS_FAMINE_CARTS, { 2, 3, 2, 0 } },
    { EVENT_FAMINE, PROPS_PENS, { 1, 1, 1, 0 } },
    { EVENT_WAR, PROPS_GRAVES, { 0, 2, 2, 4 } },
    { EVENT_WAR, PROPS_CROSSES, { 0, 2, 1, 3 } },
    { EVENT_WITCHES, PROPS_STAKE, { 0, 1, 0, 0 } },
    { EVENT_WITCHES, PROPS_STAKE_ASH, { 0, 0, 1, 0 } },
    { EVENT_CRIME, PROPS_GATE_HEADS, { 1, 1, 1, 0 } },
    { EVENT_CRIME, PROPS_STOCKS, { 1, 1, 1, 0 } },
    { EVENT_TEMPLE, PROPS_TEMPLE_CROSSES, { 1, 1, 1, 0 } }
};
#define PROPS_ROWS ((int)(sizeof(g_props) / sizeof(g_props[0])))
/* The props' seed: the town's region and index and the running events' start days, mixed (a Knuth multiplicative hash), so a town's props stand where they stood while its events hold. */
#define PROPS_SEED_MIX 2654435761u

int events_town_mood(int region, int index, TownMood *out)
{
    TownMood row;
    int kind, stage, count = 0, k, column;

    mem_zero(out, sizeof(*out));
    out->seed = ((df_u32)region * PEOPLE_TOWN_STRIDE + (df_u32)index) * PROPS_SEED_MIX;
    for (kind = 0; kind < EVENTS_KINDS; kind++) {
        if (!events_running(region, kind, &stage)) { continue; }
        /* The war's end is won or lost; the props' table has both. */
        column = kind == EVENT_WAR && stage == EVENT_END && region_flag(region, REGION_WAR_LOST) ? PROPS_LOST : stage;
        for (k = 0; k < PROPS_ROWS; k++) {
            if (g_props[k].kind == kind && g_props[k].count[column] > out->props[g_props[k].set]) { out->props[g_props[k].set] = g_props[k].count[column]; }
        }
        out->seed = (out->seed ^ ES->ev[region][kind].start_day) * PROPS_SEED_MIX;
        mood_row(region, kind, stage, &row);
        if (!count || row.people_percent < out->people_percent) { out->people_percent = row.people_percent; }
        if (row.armed_percent > out->armed_percent) { out->armed_percent = row.armed_percent; out->watch_of_armed = row.watch_of_armed; }
        out->armoured |= row.armoured;
        out->festive = (unsigned char)(!count && row.festive);
        count++;
    }
    if (events_running(region, EVENT_TEMPLE, 0)) { out->temple_faction = politics_state()->persecuted[region]; }
    if (!count) { mem_zero(out, sizeof(*out)); }
    return count > 0;
}

/* ---- The rules (8) ---- */

static int shop_type(int type)
{
    return type == BUILDING_ALCHEMIST || type == BUILDING_ARMORER || type == BUILDING_BOOKSELLER || type == BUILDING_CLOTHING || type == BUILDING_FURNITURE ||
        type == BUILDING_GEMS || type == BUILDING_GENERAL || type == BUILDING_PAWN || type == BUILDING_WEAPONS;
}

int events_building_shut(int region, df_u32 key, int type)
{
    int stage;
    df_u32 h;

    if (!shop_type(type) || !events_running(region, EVENT_PLAGUE, &stage) || stage != EVENT_MIDDLE) { return 0; }
    /* The building's key and the plague's start mixed: a third of the shops, the same third all stage. */
    h = (key ^ ES->ev[region][EVENT_PLAGUE].start_day) * PROPS_SEED_MIX;
    return (h >> DF_DRAW_SHIFT) % EVENTS_SHUT_ONE_IN == 0;
}

int events_hour(void)
{
    const WorldState *w = world_where();
    int stage, caught;
    df_u32 keep;

    if (w->where.kind != WHERE_WORLD || !w->where.located || !events_running(w->where.region, EVENT_PLAGUE, &stage) || stage != EVENT_MIDDLE) { return 0; }
    if (!people_settle(worldmap_location_type(w->px, w->py)) || ailments_has(-1, DISEASE_PLAGUE)) { return 0; }
    if (range(1, EVENTS_ROLL_TOP) > EVENTS_PLAGUE_CATCH) { return 0; }
    /* The resistance and the disease's days draw from the game's stream: lent and given back. */
    keep = lend();
    caught = disease_infect(-1, DISEASE_PLAGUE, 0);
    give_back(keep);
    return caught;
}

int events_crime_wave(int region) { return events_running(region, EVENT_CRIME, 0); }

/* ---- The console (docs/game-events.md 13.3) ---- */

static int kind_of_word(const char *word)
{
    int k;

    for (k = 0; k < EVENTS_KINDS; k++) { if (df_eq(word, g_word[k])) { return k; } }
    return -1;
}

/* event <kind> [days] | event clear: in the player's region; a war with the first bordering region that has a ruler and is free. */
static void event_command(int argc, char **argv)
{
    int region = game_state()->region, kind, days = 0, other = -1, o;

    if (!game_state()->ready || region < 0 || region >= REGIONS || argc < 2 || argc > 3) {
        log_text(LOG_PRINT, "event <war|plague|famine|witches|crime|temple> [days], or event clear: in this region."); return;
    }
    if (!events_on()) { log_text(LOG_PRINT, "The region events are off (region_events in the settings)."); return; }
    if (df_eq(argv[1], "clear")) { events_clear(region); log_text(LOG_PRINT, "The region's events are over."); return; }
    kind = kind_of_word(argv[1]);
    if (kind < 0 || (argc == 3 && (!cmd_parse_int(argv[2], &days) || days < 1))) { log_text(LOG_PRINT, "event <war|plague|famine|witches|crime|temple> [days]"); return; }
    if (kind == EVENT_WAR) {
        for (o = 0; o < REGIONS && other < 0; o++) { if (o != region && regions_border(region, o) && war_free(o, today())) { other = o; } }
        if (other < 0) { log_text(LOG_PRINT, "No bordering region with a ruler is free for a war."); return; }
    }
    if (!events_begin(region, kind, other, days)) { log_text(LOG_PRINT, "That event already holds here."); return; }
    log_print(LOG_PRINT, "The %s begins here: %d days in its first stage.", g_word[kind], ES->ev[region][kind].days);
}

static void events_list_command(int argc, char **argv)
{
    int region = game_state()->region, kind, any = 0, stage;
    df_u32 day = today();

    (void)argc; (void)argv;
    if (!game_state()->ready || region < 0 || region >= REGIONS) { return; }
    if (!events_on()) { log_text(LOG_PRINT, "The region events are off."); return; }
    for (kind = 0; kind < EVENTS_KINDS; kind++) {
        const RegionEvent *e = &ES->ev[region][kind];

        if (events_running(region, kind, &stage)) {
            log_print(LOG_PRINT, "%s: stage %d, %d days left, begun on day %d.", g_word[kind], stage, (int)e->days, (int)e->start_day);
            any = 1;
        } else if (day < e->rest_until) {
            log_print(LOG_PRINT, "%s: resting %d more days.", g_word[kind], (int)(e->rest_until - day));
        }
    }
    if (!any) { log_text(LOG_PRINT, "No event holds in this region."); }
    log_print(LOG_PRINT, "Next month's roll in %d days.", (int)(ES->last_roll + EVENTS_ROLL_DAYS - day));
}

void events_commands(void)
{
    cmd_add("event", event_command, "kind [days]", "Start a region event here (war, plague, famine, witches, crime, temple), or end them (clear).");
    cmd_add("events", events_list_command, "", "List this region's events, their stages and days left.");
}
