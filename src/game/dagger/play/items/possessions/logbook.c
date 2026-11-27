#include "internal.h"
#include "game/dagger/play/quests/quest.h"

/*
 * The logbook (logbook.c of FALL.EXE: logbook_open, logbook_update and its four buttons, docs/game.md, The logbook). LGBK00I0.IMG is the whole screen; the entries of the running quests are drawn from the
 * first one shown, and the arrows move that by ONE ENTRY. The dialog button (left) flips to the notes page, the text copied from the talk window, and back; the right button and Escape leave the notes
 * page for the quests' and, from there, close the book. No keys page it and nothing is typed or deleted: ours too. The rectangles are strict, as the original's.
 */
#define LOGBOOK_PREV_X0 181
#define LOGBOOK_PREV_Y0 188
#define LOGBOOK_PREV_X1 193
#define LOGBOOK_PREV_Y1 195
#define LOGBOOK_NEXT_X0 209
#define LOGBOOK_NEXT_X1 222
#define LOGBOOK_NOTES_X0 33
#define LOGBOOK_NOTES_Y0 187
#define LOGBOOK_NOTES_X1 99
#define LOGBOOK_NOTES_Y1 195
#define LOGBOOK_CLOSE_X0 278
#define LOGBOOK_CLOSE_X1 307
#define LOGBOOK_PAGE_SOUND 205
#define LOGBOOK_BOOK_SOUND 237

/* The entries the view has now: the notes' from the file, or the quests'. */
static void logbook_count(void)
{
    possessions_view.logbook_count = possessions_view.logbook_notes ? notes_load() : logbook_entries();
    possessions_view.revision++;
}

int possessions_logbook_open(int notes)
{
    if (!possessions_open(VIEW_LOGBOOK, 0)) { return 0; }
    possessions_view.logbook_first = 0;
    possessions_view.logbook_notes = notes;
    logbook_count();
    return 1;
}

void possessions_logbook_close(void)
{
    if (possessions_view.logbook_notes) {
        possessions_view.logbook_notes = 0; possessions_view.logbook_first = 0;
        logbook_count();
        return;
    }
    possessions_close();
}

void possessions_logbook_frame(const PlayIn *in, int click)
{
    if (!click) { return; }
    if (possessions_hit(in->cx,in->cy,LOGBOOK_PREV_X0,LOGBOOK_PREV_Y0,LOGBOOK_PREV_X1,LOGBOOK_PREV_Y1)) {
        if (possessions_view.logbook_first > 0) { possessions_view.logbook_first--; possessions_view.revision++; play_sound(LOGBOOK_PAGE_SOUND); }
    } else if (possessions_hit(in->cx,in->cy,LOGBOOK_NEXT_X0,LOGBOOK_PREV_Y0,LOGBOOK_NEXT_X1,LOGBOOK_PREV_Y1)) {
        if (possessions_view.logbook_first < possessions_view.logbook_count-1) { possessions_view.logbook_first++; possessions_view.revision++; play_sound(LOGBOOK_PAGE_SOUND); }
    } else if (possessions_hit(in->cx,in->cy,LOGBOOK_NOTES_X0,LOGBOOK_NOTES_Y0,LOGBOOK_NOTES_X1,LOGBOOK_NOTES_Y1)) {
        possessions_view.logbook_notes = !possessions_view.logbook_notes; possessions_view.logbook_first = 0;
        logbook_count();
        play_sound(LOGBOOK_BOOK_SOUND);
    } else if (possessions_hit(in->cx,in->cy,LOGBOOK_CLOSE_X0,LOGBOOK_NOTES_Y0,LOGBOOK_CLOSE_X1,LOGBOOK_PREV_Y1)) {
        possessions_logbook_close();
    }
}
