#ifndef GFALL_MSG_H
#define GFALL_MSG_H
#include "game/dagger/tables/settings.h"

/*
 * The notification feed, as the original's HUD messages (hud_message_add, hud_messages_draw, support.c; DOCUMENTER): MSG_SLOTS slots, a message takes the first free one and keeps it
 * for MSG_LIFE (36 BIOS ticks of 18.2065 a second, 1.98 s), drawn centred at x 160 and y MSG_TOP + MSG_ROW times its slot of the classic 320 x 200 screen: a row stays where it is while
 * the ones above it go, and a seventeenth message is dropped. Ours: a line equal to the newest renews it (a held key's repeat), a short fade at the end of its life. Drawn by the app
 * with ui_string_shadow. msg_tick is called once a frame in real seconds, so the feed fades under a page too.
 */

#define MESSAGE_LEN 80
#define MSG_SLOTS 16
#define MSG_TOP 2
#define MSG_ROW 9
#define MSG_LIFE GSF(MSG_LIFE)
#define MSG_FADE GSF(MSG_FADE)

/* Adds an entry; null clears the feed. */
void msg_set(const char *text);
void msg_tick(float dt);
/* The message in slot 0..MSG_SLOTS-1, null for a free slot; *alpha is 1..255 when given. */
const char *msg_entry(int index, int *alpha);
/* The newest entry's text, "" when there is none. */
const char *message_line(void);
void msg_clear(void);

#endif
