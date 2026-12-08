#include "game/dagger/tables/lists.h"
#include "game/dagger/play/people/hours.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/hoursdata.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/people/events.h"

/* See hours.h. */

int building_open(int type, int faction, df_u32 id, df_u32 now, int daytime, const HoursPlayer *player)
{
    int hour;

    if (faction == 108 && player->brotherhood >= 0) { return 1; }
    if (faction == 42 && player->thieves >= 0) { return 1; }
    if (faction == 41 && player->fighters >= 6) { return 1; }
    if (faction == 40 && player->mages >= 6) { return 1; }
    if (type >= BUILDING_HOUSE1 && type <= BUILDING_HOUSE4 && daytime && (id & 65535u) % 100u < 50u) { return 1; }
    if (type < 0 || type > 16) { return 0; }
    /* A plague ongoing in the region shuts a third of its shops all day (docs/game-events.md 8.1); the player's region is the building's. */
    if (events_building_shut(game_state()->region, id, type)) { return 0; }
    hour = (int)((now % MINUTES_PER_DAY) / MINUTES_PER_HOUR);
    return g_open_hour[type] <= hour && g_close_hour[type] > hour;
}

int building_minutes_to_close(int type, df_u32 now)
{
    int hour;

    if (type < 0 || type > 16) { return 0; }
    hour = (int)((now % MINUTES_PER_DAY) / MINUTES_PER_HOUR);
    if (g_open_hour[type] <= hour && g_close_hour[type] > hour) {
        return g_close_hour[type] * MINUTES_PER_HOUR - (int)(now % MINUTES_PER_DAY);
    }
    return 0;
}

int building_hours(int type, int *open, int *close)
{
    if (type < 0 || type > 16) { return 0; }
    *open = g_open_hour[type]; *close = g_close_hour[type];
    return 1;
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "hours_open_hour", g_open_hour, 1, 0, (df_u32)sizeof(g_open_hour) },
    { "hours_close_hour", g_close_hour, 1, 0, (df_u32)sizeof(g_close_hour) }
};
void lists_of_hours(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
