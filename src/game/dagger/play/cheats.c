#include "game/dagger/play/cheats.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/people/events.h"
#include "engine/ui/cmd.h"
#include "engine/core/log.h"

static int g_god;

int god_mode(void) { return g_god; }

void god_protect(void)
{
    CharacterState *who;
    if (!g_god) { return; }
    who = character_state();
    who->health = who->max_health > 0 ? who->max_health : 1;
    who->fatigue = fatigue_maximum(who->attribute[ATTR_STR],who->attribute[ATTR_END]);
    who->magicka = who->max_magicka;
}

void god_set(int enabled)
{
    g_god = enabled != 0;
    god_protect();
}

/* The most gold a save accepts (state.c's validity check): the cheat stops there. */
#define GOLD_MOST 100000000

/* gold N: N more gold in the pack (a negative N takes it, to 0). */
static void gold_command(int argc, char **argv)
{
    int amount;
    long total;

    if (!game_state()->ready || argc != 2 || !cmd_parse_int(argv[1],&amount)) {
        log_text(LOG_PRINT,"gold <amount>: add that much gold (a negative amount takes it away)."); return;
    }
    total = (long)character_state()->gold+(long)amount;
    if (total < 0) { total = 0; }
    if (total > GOLD_MOST) { total = GOLD_MOST; }
    character_state()->gold = (int)total;
    log_print(LOG_PRINT,"You have %d gold.",character_state()->gold);
}

void cheats_startup(void)
{
    g_god = 0;
    magic_commands();
    quest_commands();
    cmd_add("gold",gold_command,"amount","Add gold to the player (a negative amount takes it away).");
    curse_commands();
    events_commands();
    if (cmd_var("tgm",god_mode,god_set,0,1,"God mode: certain hits and protected vitals.")) {
        cmd_toggles("tgm");
    }
}

int magicka_cost(int cost) { return g_god || cost < 0 ? 0 : cost; }

int magicka_spend(int cost)
{
    CharacterState *who;
    who = character_state(); cost = magicka_cost(cost);
    if (who->magicka < cost) { return 0; }
    who->magicka -= cost;
    return 1;
}

void fatigue_spend(int amount)
{
    CharacterState *who;
    if (g_god || amount <= 0) { return; }
    who = character_state();
    who->fatigue = fatigue_add(who->fatigue,-amount,who->attribute[ATTR_STR],who->attribute[ATTR_END]);
}
