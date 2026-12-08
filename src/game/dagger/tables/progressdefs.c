#include "game/dagger/tables/lists.h"
#include "engine/core/df.h"
#include "game/dagger/tables/progressdefs.h"
#include "game/dagger/tables/progressdata.h"
int skill_advance_factor(int skill) { return skill >= 0 && skill < 35 ? g_skill_advance[skill] : 1; }

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "progress_skill_advance", g_skill_advance, 2, 1, (df_u32)sizeof(g_skill_advance) }
};
void lists_of_progressdefs(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
