#include "game/dagger/play/ui/msg.h"
#include "engine/core/df.h"

/* The slots (hud_message_add, support.c): a message takes the first free one and keeps it until it expires; the rows between do not close up. */
static char g_entry[MSG_SLOTS][MESSAGE_LEN];
static float g_age[MSG_SLOTS];
static int g_live[MSG_SLOTS];
static int g_newest = -1;

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

void msg_set(const char *text)
{
    int i;

    if (!text) {
        msg_clear();
        return;
    }
    if (!text[0]) { return; }
    /* A line equal to the newest renews it (a held key's repeat): ours, the original stacks them. */
    if (g_newest >= 0 && g_live[g_newest] && same(g_entry[g_newest], text)) {
        g_age[g_newest] = 0;
        return;
    }
    for (i = 0; i < MSG_SLOTS && g_live[i]; i++) { }
    /* A seventeenth is dropped, as the original's. */
    if (i == MSG_SLOTS) { return; }
    {
        int k;

        for (k = 0; k < MESSAGE_LEN - 1 && text[k]; k++) { g_entry[i][k] = text[k]; }
        g_entry[i][k] = 0;
    }
    g_age[i] = 0; g_live[i] = 1; g_newest = i;
}

void msg_tick(float dt)
{
    int i;

    if (dt <= 0) { return; }
    for (i = 0; i < MSG_SLOTS; i++) {
        if (!g_live[i]) { continue; }
        g_age[i] += dt;
        if (g_age[i] >= MSG_LIFE) { g_live[i] = 0; if (g_newest == i) { g_newest = -1; } }
    }
}

const char *msg_entry(int slot, int *alpha)
{
    float left;

    if (slot < 0 || slot >= MSG_SLOTS || !g_live[slot]) { return 0; }
    if (alpha) {
        left = MSG_LIFE - g_age[slot];
        *alpha = left >= MSG_FADE ? 255 : df_ifloor(left * 255.0f / MSG_FADE) + 1;
        if (*alpha > 255) { *alpha = 255; }
    }
    return g_entry[slot];
}

const char *message_line(void)
{
    return g_newest >= 0 && g_live[g_newest] ? g_entry[g_newest] : "";
}

void msg_clear(void)
{
    int i;

    for (i = 0; i < MSG_SLOTS; i++) { g_live[i] = 0; }
    g_newest = -1;
}
