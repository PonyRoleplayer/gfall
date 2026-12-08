#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/doordefs.h"
#include "game/dagger/tables/doordata.h"

const char *lock_text(int message)
{
    return message >= 0 && message <= LOCK_OPEN ? g_lock_text[message] : "";
}

const char *lock_hint(int skill, int lock)
{
    int chance, index;

    if (lock <= 0) { return lock_text(LOCK_UNLOCKED); }
    if (lock >= 20) { return lock_text(LOCK_MAGIC); }
    chance = skill-lock*5;
    index = chance < 30 ? 0 : chance < 35 ? 1 : chance < 45 ? 2 : 3+(chance-45)/5;
    /* The original table ends here; boosted skills must not read past it. */
    if (index > 12) { index = 12; }
    return lock_text(index);
}

/* This file's tables of words as texts (tables/lists.h; docs/extending.md, 2): each array of strings below is cooked into MAIN.DAT's TXTS table and pointed at the merged rows. */
static const TextDef g_texts_here[] = {
    { "door_lock_text", (const char **)g_lock_text, (int)(sizeof(g_lock_text) / sizeof(const char *)) }
};
void texts_of_doordefs(void) { texts_register(g_texts_here, (int)(sizeof(g_texts_here) / sizeof(g_texts_here[0]))); }
