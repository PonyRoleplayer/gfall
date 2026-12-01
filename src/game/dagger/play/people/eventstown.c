#include "game/dagger/play/people/events_internal.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/state.h"
#include "game/dagger/places/people.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/play/travel/worldstate.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/diseases.h"
#include "game/dagger/tables/sounds.h"
#include "engine/core/mem.h"

/*
 * What a region's events show in its towns (docs/game-events.md 7, 8): the street's mood and its props' counts for places/ (events_town_mood), the shops a plague shuts, the Plague caught
 * in the streets, the crime wave's night. The clock that runs the events is events.c.
 */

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

int events_town_mood(int region, int index, TownMood *out)
{
    TownMood row;
    int kind, stage, count = 0, k, column;

    mem_zero(out, sizeof(*out));
    out->seed = ((df_u32)region * PEOPLE_TOWN_STRIDE + (df_u32)index) * DF_HASH_MIX;
    for (kind = 0; kind < EVENTS_KINDS; kind++) {
        if (!events_running(region, kind, &stage)) { continue; }
        /* The war's end is won or lost; the props' table has both. */
        column = kind == EVENT_WAR && stage == EVENT_END && region_flag(region, REGION_WAR_LOST) ? PROPS_LOST : stage;
        for (k = 0; k < PROPS_ROWS; k++) {
            if (g_props[k].kind == kind && g_props[k].count[column] > out->props[g_props[k].set]) { out->props[g_props[k].set] = g_props[k].count[column]; }
        }
        out->seed = (out->seed ^ ES->ev[region][kind].start_day) * DF_HASH_MIX;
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
    h = (key ^ ES->ev[region][EVENT_PLAGUE].start_day) * DF_HASH_MIX;
    return (h >> DF_HASH_SHIFT) % EVENTS_SHUT_ONE_IN == 0;
}

int events_hour(void)
{
    int region, stage, caught;
    df_u32 keep;

    /* Only while the world runs (GAME_WORLD): a journey passes its hours with the player still in the town left behind, and the rest screen passes them in blocks (the quest courier's
     * rule, docs/game-events.md 8.2). */
    if (game_state()->mode != GAME_WORLD) { return 0; }
    if (!events_town_underfoot(&region, 0) || !events_running(region, EVENT_PLAGUE, &stage) || stage != EVENT_MIDDLE || ailments_has(-1, DISEASE_PLAGUE)) { return 0; }
    if (events_draw(1, EVENTS_ROLL_TOP) > EVENTS_PLAGUE_CATCH) { return 0; }
    /* The resistance and the disease's days draw from the game's stream: lent and given back. */
    keep = events_lend();
    caught = disease_infect(-1, DISEASE_PLAGUE, 0);
    events_give_back(keep);
    return caught;
}

int events_crime_wave(int region) { return events_running(region, EVENT_CRIME, 0); }

/* ---- The town's outdoors (docs/game-events-ambience.md) ---- */

int events_town_underfoot(int *region, int *index)
{
    const WorldState *w = world_where();
    int r, i;

    if (w->where.kind != WHERE_WORLD || !worldmap_location(w->px, w->py, &r, &i) || !people_settle(worldmap_location_type(w->px, w->py))) { return 0; }
    if (region) { *region = r; }
    if (index) { *index = i; }
    return 1;
}

int events_town_ambience(int region, TownAmbience *out)
{
    int plague_stage, war_stage;

    mem_zero(out, sizeof(*out));
    out->song = EVENT_SONG_NONE;
    out->plague = events_running(region, EVENT_PLAGUE, &plague_stage);
    out->famine = events_running(region, EVENT_FAMINE, 0);
    if (events_running(region, EVENT_WAR, &war_stage)) {
        out->war = war_stage != EVENT_END;
        out->war_won = war_stage == EVENT_END && region_flag(region, REGION_WAR_WON);
    }
    out->witches = out->fog = events_running(region, EVENT_WITCHES, 0);
    /* The song by the order plague, famine, war, witches (3). */
    if (out->plague) { out->song = EVENT_SONG_PLAGUE; }
    else if (out->famine || out->war) { out->song = EVENT_SONG_TENSE; }
    else if (out->witches) { out->song = EVENT_SONG_WITCHES; }
    /* One tint, the plague's else the war's, full at its worst or its battles (5.2, 5.6). */
    if (out->plague) { out->tint = TOWN_TINT_PLAGUE; out->tint_percent = plague_stage == EVENT_MIDDLE ? TINT_STAGE_FULL : TINT_STAGE_HALF; }
    else if (out->war) { out->tint = TOWN_TINT_WAR; out->tint_percent = war_stage == EVENT_MIDDLE ? TINT_STAGE_FULL : TINT_STAGE_HALF; }
    return out->song != EVENT_SONG_NONE || out->war_won;
}

/* A colour's multiplier at a strength in hundredths: 1 - s (1 - colour). */
static float tint_at(float colour, int percent) { return 1.0f - (float)percent * (1.0f - colour) / (float)TINT_STAGE_FULL; }

int events_town_tint(const TownAmbience *am, DaylightTint *out)
{
    static const float plague[3] = TINT_PLAGUE, plague_night[3] = TINT_PLAGUE_NIGHT, war[3] = TINT_WAR, war_night[3] = TINT_WAR_NIGHT;
    static const df_u8 pyre_day[3] = FOG_PYRE_DAY, pyre_night[3] = FOG_PYRE_NIGHT;
    const float *day = 0, *night = 0;
    int c, s = am->tint_percent;

    daylight_tint_none(out);
    if (am->tint == TOWN_TINT_PLAGUE) { day = plague; night = plague_night; }
    else if (am->tint == TOWN_TINT_WAR) { day = war; night = war_night; }
    for (c = 0; day && c < 3; c++) {
        out->day[DAYLIGHT_LAND][c] = out->night[DAYLIGHT_LAND][c] = tint_at(day[c], s);
        out->day[DAYLIGHT_SKY][c] = tint_at(day[c], s * TINT_SKY_SHARE / PERCENT);
        out->day[DAYLIGHT_FOG][c] = tint_at(day[c], s);
        out->night[DAYLIGHT_SKY][c] = out->night[DAYLIGHT_FOG][c] = tint_at(night[c], s);
    }
    /* The pyre smoke is the fog's own colour; the land keeps the plague's or the war's tint under it (5.6). */
    if (am->fog) {
        out->fog_own = 1;
        for (c = 0; c < 3; c++) { out->fog_day[c] = pyre_day[c]; out->fog_night[c] = pyre_night[c]; }
    }
    return day || am->fog;
}
