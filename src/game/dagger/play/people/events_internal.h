#ifndef GFALL_EVENTS_INTERNAL_H
#define GFALL_EVENTS_INTERNAL_H

/* What events.c (the clock) and eventstown.c (what the towns show) share. Not for other modules: events.h is the interface. */
#include "game/dagger/play/people/events.h"

#define ES (events_state())

/* The events' own draw (EventsState.draw), least..most. */
int events_draw(int least, int most);
/* The game's stream lent a seed of the events' own while a call draws from it (a flag's countdown, a battle, a rumour's words, a disease's resistance); the stream as it was given back. */
df_u32 events_lend(void);
void events_give_back(df_u32 keep);

#endif
