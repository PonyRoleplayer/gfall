#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/datedefs.h"
#include "engine/core/df.h"
#include "engine/core/log.h"
#include "game/dagger/tables/datedata.h"

int date_text(unsigned minutes, char *out, int cap)
{
    int day_of_year, month, day;

    day_of_year = (int)((minutes % 518400u) / 1440u);
    month = day_of_year / 30;
    day = day_of_year % 30;
    return log_format(out, cap, "%s the %d%s of %s", g_day_name[day_of_year % 7], day + 1, g_ordinal[day > 3 ? 3 : day], g_month_name[month]);
}

const char *legal_title(int reputation)
{
    int i;

    reputation = reputation < -100 ? -100 : reputation > 100 ? 100 : reputation;
    for (i = 0; i < 13; i++) {
        if (reputation >= g_legal_range[i][0] && reputation <= g_legal_range[i][1]) { return g_legal_name[i]; }
    }
    return g_legal_name[6];
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "date_legal_range", g_legal_range, 2, 1, (df_u32)sizeof(g_legal_range) }
};
void lists_of_datedefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }

/* This file's tables of words as texts (tables/lists.h; docs/extending.md, 2): each array of strings below is cooked into MAIN.DAT's TXTS table and pointed at the merged rows. */
static const TextDef g_texts_here[] = {
    { "date_day_name", (const char **)g_day_name, (int)(sizeof(g_day_name) / sizeof(const char *)) },
    { "date_month_name", (const char **)g_month_name, (int)(sizeof(g_month_name) / sizeof(const char *)) },
    { "date_ordinal", (const char **)g_ordinal, (int)(sizeof(g_ordinal) / sizeof(const char *)) },
    { "date_legal_name", (const char **)g_legal_name, (int)(sizeof(g_legal_name) / sizeof(const char *)) }
};
void texts_of_datedefs(void) { texts_register(g_texts_here, (int)(sizeof(g_texts_here) / sizeof(g_texts_here[0]))); }
