#include "game/dagger/play/gamelists.h"

/* See gamelists.h. One line a file that holds tables of numbers; a new such file adds its own. */
void lists_of_itemmaker(void);
void lists_of_magicitem(void);
void lists_of_potion(void);
void lists_of_guild(void);
void lists_of_hours(void);
void lists_of_law(void);
void lists_of_lodging(void);
void lists_of_names(void);
void lists_of_politics(void);
void lists_of_talk(void);
void lists_of_talkwin(void);
void lists_of_combatdefs(void);
void lists_of_datedefs(void);
void lists_of_holidaydefs(void);
void lists_of_itemdefs(void);
void lists_of_magicdefs(void);
void lists_of_progressdefs(void);
void lists_of_shopdefs(void);
void lists_of_traveldefs(void);
void texts_of_itemmaker(void);
void texts_of_guild(void);
void texts_of_law(void);
void texts_of_lodging(void);
void texts_of_names(void);
void texts_of_talk(void);
void texts_of_talkwin(void);
void texts_of_quest(void);
void texts_of_datedefs(void);
void texts_of_doordefs(void);
void texts_of_itemdefs(void);
void texts_of_magicdefs(void);
void foe_defs_register(void);
void disease_defs_register(void);

void game_lists_register(void)
{
    lists_of_itemmaker();
    lists_of_magicitem();
    lists_of_potion();
    lists_of_guild();
    lists_of_hours();
    lists_of_law();
    lists_of_lodging();
    lists_of_names();
    lists_of_politics();
    lists_of_talk();
    lists_of_talkwin();
    lists_of_combatdefs();
    lists_of_datedefs();
    lists_of_holidaydefs();
    lists_of_itemdefs();
    lists_of_magicdefs();
    lists_of_progressdefs();
    lists_of_shopdefs();
    lists_of_traveldefs();
    texts_of_itemmaker();
    texts_of_guild();
    texts_of_law();
    texts_of_lodging();
    texts_of_names();
    texts_of_talk();
    texts_of_talkwin();
    texts_of_quest();
    texts_of_datedefs();
    texts_of_doordefs();
    texts_of_itemdefs();
    texts_of_magicdefs();
    /* The tables of structs the game registers as tables of their own (maindat_register). */
    foe_defs_register();
    disease_defs_register();
}
