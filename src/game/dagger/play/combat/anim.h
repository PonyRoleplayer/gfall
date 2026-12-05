#ifndef GFALL_ANIM_H
#define GFALL_ANIM_H

/* XnGine's ASCR frame/event interpreter, independent of sprite loading.
 * Requests are the original action numbers. See docs/game.md. */
#include "game/dagger/tables/combatdefs.h"

/* The script op that sets the picture's record, and the record a creature stands on (monster pictures: stand). */
#define ANIM_OP_RECORD 11
#define ANIM_RECORD_STAND 15
/* The wait of a frame held for good: op 3 with a wait of 0 holds its frame until the monster picks another action (the interpreter's 255). */
#define ANIM_WAIT_HOLD 255

typedef struct Anim {
    const AnimScript *script;
    int pc, wait, record, frame, action, events, ended;
    float time;
} Anim;

void anim_start(Anim *anim, const AnimScript *script, int action);
/* One script tick, not one render frame. Returns the new event mask. */
int anim_tick(Anim *anim);

#endif
