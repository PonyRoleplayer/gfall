#include "game/dagger/play/combat/anim.h"
#include "game/dagger/play/state.h"
#include "engine/core/mem.h"

void anim_start(Anim *a, const AnimScript *script, int action)
{
    int entry;
    mem_zero(a,sizeof(*a));
    a->script = script;
    a->action = action;
    if (!script || action < 0 || 6+action*2+2 > script->size) { a->ended = 1; return; }
    entry = df_ru16(script->bytes+6+action*2);
    if (entry == 0x8000) { entry = df_ru16(script->bytes+6); }
    a->pc = entry;
}

int anim_tick(Anim *a)
{
    const df_u8 *s;
    int op, pc, budget, target;
    a->events = 0;
    if (a->ended || a->wait == ANIM_WAIT_HOLD || !a->script) { return 0; }
    if (a->wait) { a->wait--; return 0; }
    s = a->script->bytes;
    for (budget = 0; budget < 64; budget++) {
        pc = a->pc;
        if (pc < 0 || pc >= a->script->size) { break; }
        op = s[pc];
        if (op >= 128) { a->frame = 255-op; a->pc++; return a->events; }
        if (pc+1+(op == 6 ? 0 : op == 9 || op == 10 || op == 11 ? 1 : op == 7 ? 3 : 2) > a->script->size) { break; }
        switch (op) {
        case 2: a->events |= df_ru16(s+pc+1); a->pc += 3; break;
        case 3:
            a->frame = s[pc+1]; a->wait = s[pc+2] ? s[pc+2] : ANIM_WAIT_HOLD;
            a->pc += 3;
            /*
             * A frame held for good is the action's end: FALL.EXE holds it until the monster's next think picks another action (monster_set_action), and ours picks one once the
             * action has ended. Seven spells end so, on the stand (action 48): the Ghost's, the Frost Daedra's, the Daedra Seducer's, the Vampire Ancient's, the Daedra Lord's, the
             * Lich's and the Ancient Lich's. Each stood frozen in that frame for good after its first spell, neither striking nor following (docs/fixed-bugs.md).
             */
            if (a->wait == ANIM_WAIT_HOLD) { a->ended = 1; }
            return a->events;
        case 4:
            target = df_ru16(s+pc+1);
            if (target >= a->script->size) { a->ended = 1; return a->events; }
            /* Combat actions return to idle/walk in the script itself. */
            if (target <= df_ru16(s+6) || (a->action == 8 && s[target] == 11)) { a->ended = 1; return a->events; }
            /* A bow's script ends on a loop of its own that holds the standing picture (type 45: 11 15, a frame, a jump back) until the monster picks another action: that is the end of the shot, or the archer stood there for ever. */
            if (target < pc && s[target] == ANIM_OP_RECORD && s[target+1] == ANIM_RECORD_STAND) { a->ended = 1; return a->events; }
            a->pc = target; break;
        case 6: a->ended = 1; return a->events;
        case 7:
            a->pc = random_range(0,100) < s[pc+1] ? df_ru16(s+pc+2) : pc+4; break;
        case 9: a->pc += 2; break; /* The engine chooses mirroring by view. */
        case 10: a->pc += 2; break;
        case 11: a->record = s[pc+1]; a->pc += 2; break;
        default: a->ended = 1; return a->events;
        }
    }
    a->ended = 1; /* Malformed scripts cannot hang the frame. */
    return a->events;
}
