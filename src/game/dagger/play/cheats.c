#include "game/dagger/play/cheats.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/play/character/rest.h"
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

/* The longest wait the command passes: a year, so any day of it can be reached. */
#define WAIT_MOST_MINUTES MINUTES_PER_YEAR

/*
 * wait hh:mm [day month]: the world's clock moved on to the next such time (and day of the year, month 1..12), the minutes passed as a rest
 * passes them (state_pass_minutes: the quests, the weather, the region's days). For the playtest's mornings, haunted nights and eclipses
 * (docs/game-additions.md); the clock never goes back.
 */
static void wait_command(int argc, char **argv)
{
    unsigned long now = game_state()->minutes, minute_of_day, target_day, today, wait;
    int h, m, day = 0, month = 0;
    const char *t;

    if (!game_state()->ready || (argc != 2 && argc != 4)) { log_text(LOG_PRINT,"wait hh:mm [day month]: pass the time to the next such hour (and day of the year)."); return; }
    t = argv[1];
    /*
     * Digits read only while the number can still be a time (an hour of the day, a minute of the hour): a longer run stops short of the ':' or leaves m out of range, and is
     * refused below, not summed past an int. No ':' is refused without stepping past the end ("wait 7" read beyond its argument).
     */
    for (h = 0; *t >= '0' && *t <= '9' && h * MINUTES_PER_HOUR < (int)MINUTES_PER_DAY; t++) { h = h * 10 + (*t - '0'); }
    if (*t != ':') { h = -1; } else { t++; }
    for (m = 0; *t >= '0' && *t <= '9' && m < MINUTES_PER_HOUR; t++) { m = m * 10 + (*t - '0'); }
    if (*t) { m = MINUTES_PER_HOUR; }
    if (argc == 4 && (!cmd_parse_int(argv[2],&day) || !cmd_parse_int(argv[3],&month))) { day = -1; }
    if (h < 0 || h * MINUTES_PER_HOUR + m >= (int)MINUTES_PER_DAY || m >= MINUTES_PER_HOUR || (argc == 4 && (day < 1 || day > (int)DAYS_PER_MONTH || month < 1 || month * (int)DAYS_PER_MONTH > (int)DAYS_PER_YEAR))) {
        log_text(LOG_PRINT,"wait hh:mm [day month]: 00:00 to 23:59, day 1..30, month 1..12."); return;
    }
    minute_of_day = (unsigned long)(h * MINUTES_PER_HOUR + m);
    today = now / MINUTES_PER_DAY;
    if (argc == 4) {
        /* The day of the year asked for, this year or the next. */
        target_day = today - today % DAYS_PER_YEAR + (unsigned long)((month - 1) * (int)DAYS_PER_MONTH + day - 1);
        if (target_day * MINUTES_PER_DAY + minute_of_day <= now) { target_day += DAYS_PER_YEAR; }
    } else {
        target_day = today + (today * MINUTES_PER_DAY + minute_of_day <= now ? 1u : 0u);
    }
    wait = target_day * MINUTES_PER_DAY + minute_of_day - now;
    if (wait > WAIT_MOST_MINUTES) { wait = WAIT_MOST_MINUTES; }
    state_pass_minutes((unsigned)wait);
    log_print(LOG_PRINT,"Waited %u minutes.",(unsigned)wait);
}

void cheats_startup(void)
{
    g_god = 0;
    magic_commands();
    quest_commands();
    cmd_add("gold",gold_command,"amount","Add gold to the player (a negative amount takes it away).");
    cmd_add("wait",wait_command,"hh:mm [day month]","Pass the time to the next such hour, or that hour of a day of the year.");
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
