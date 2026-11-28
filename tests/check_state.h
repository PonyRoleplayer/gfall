#ifndef CHECK_STATE_H
#define CHECK_STATE_H

#include "game/dagger/play/state.h"

typedef struct TestSnapshot {
    GameState state;
    ObjectStore objects;
} TestSnapshot;

/* Fixtures own copies, so edits in the running game cannot change them. */
void check_capture(TestSnapshot *snapshot);
void check_copy(TestSnapshot *snapshot, const TestSnapshot *source);
int check_restore(const TestSnapshot *snapshot);
int check_matches(const TestSnapshot *snapshot);

/* Checks the completed chargen session, then restores it for the caller. */
void check_state(const char *root);

#endif
