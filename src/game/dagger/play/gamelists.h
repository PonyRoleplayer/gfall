#ifndef GFALL_GAMELISTS_H
#define GFALL_GAMELISTS_H

/*
 * Every table of numbers of the game registered as a list (tables/lists.h; docs/extending.md, 2), before MAIN.DAT is read or cooked: the program's start calls it once
 * (apps/gfall/boot.c, and the suites before they cook a MAIN.DAT). Each file that includes a data header has a lists_of_<file> that registers that header's arrays.
 */
void game_lists_register(void);

#endif
