#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/holidaydefs.h"
#include "engine/core/df.h"
#include "game/dagger/tables/holidaydata.h"

int holiday_today(unsigned minutes, int region)
{
    int day, h;

    day = (int)((minutes % 518400u) / 1440u) + 1;
    if (day > 355) {
        return 0;
    }
    region++;
    for (h = 0; h < 53; h++) {
        if ((g_holiday_region[h] == 255 || g_holiday_region[h] == region) && g_holiday_day[h] == day) {
            return h + 1;
        }
    }
    return 0;
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "holiday_holiday_day", g_holiday_day, 2, 1, (df_u32)sizeof(g_holiday_day) },
    { "holiday_holiday_region", g_holiday_region, 1, 0, (df_u32)sizeof(g_holiday_region) }
};
void lists_of_holidaydefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
