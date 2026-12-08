#include "game/dagger/play/cheats.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/people/events.h"
#include "engine/ui/cmd.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/lists.h"
#include "engine/core/mem.h"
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

/*
 * The settings in the console (docs/extending.md, Editing in the game): `setting` alone lists the ones off their defaults; `setting text` those whose names hold the text;
 * `setting name` one's value; `setting name value` sets it now, held to its limits, for as long as the program runs. `modsave name` writes what is changed as DATA\NAME.DAT,
 * a mod like any other, to be named in LOADORDR.TXT.
 */
/* The most lines one `setting` prints. */
#define SETTING_LINES 40
static void setting_line(int i)
{
    if (settings_is_float(i)) { log_print(LOG_PRINT, "%s = %d.%03d%s", settings_name(i), (int)gs_float[i], df_iround((gs_float[i] - (float)(int)gs_float[i]) * 1000.0f) % 1000, settings_changed(i) ? " (changed)" : ""); }
    else { log_print(LOG_PRINT, "%s = %d%s (default %d)", settings_name(i), gs_int[i], settings_changed(i) ? ", changed" : "", settings_default(i)); }
}

/* A number as typed: digits, a sign, a point. 0 when it is none. */
static int setting_number(const char *s, float *out)
{
    float v = 0.0f, place = 0.1f;
    int sign = 1, digits = 0;

    if (*s == '-') { sign = -1; s++; }
    for (; *s >= '0' && *s <= '9'; s++) { v = v * 10.0f + (float)(*s - '0'); digits++; }
    if (*s == '.') { for (s++; *s >= '0' && *s <= '9'; s++) { v += (float)(*s - '0') * place; place *= 0.1f; digits++; } }
    if (*s || !digits) { return 0; }
    *out = sign < 0 ? -v : v;
    return 1;
}

static void setting_command(int argc, char **argv)
{
    float value;
    int i, k, n, shown = 0;

    if (argc >= 3) {
        i = settings_find(argv[1]);
        if (i < 0 || !setting_number(argv[2], &value)) { log_text(LOG_PRINT, "setting name value: no such setting, or not a number."); return; }
        settings_set(i, value);
        setting_line(i);
        return;
    }
    i = argc == 2 ? settings_find(argv[1]) : -1;
    if (i >= 0) { setting_line(i); return; }
    /* A list: those whose names hold the text, or with no text those that are changed. */
    for (i = 0, n = 0; *settings_name(i); i++) {
        const char *name = settings_name(i);
        int holds = argc < 2;

        for (k = 0; argc == 2 && name[k] && !holds; k++) {
            int c;

            for (c = 0; argv[1][c] && name[k + c] == argv[1][c]; c++) { }
            holds = !argv[1][c];
        }
        if (!holds || (argc < 2 && !settings_changed(i))) { continue; }
        n++;
        if (shown < SETTING_LINES) { setting_line(i); shown++; }
    }
    if (argc < 2) { log_print(LOG_PRINT, "%d settings changed of %d. setting text lists by name; setting name value sets one.", n, i); }
    else if (n > shown) { log_print(LOG_PRINT, "%d more: give more of the name.", n - shown); }
    else if (!n) { log_text(LOG_PRINT, "No setting's name holds that."); }
}

/*
 * A record in the console (docs/extending.md, Editing in the game): `rec table id` shows the record's fields; `rec table id field value` sets one (numbers with commas
 * between for an array, text to the end of the line), bound at once and remembered for modsave. The id is a number; a list's is its name, with +N for a later part, and a text's its name with +N for the string's place.
 */
/* The most elements of an array a line shows, and the room of a line of them. */
#define REC_SHOWN 12
#define REC_LINE 160
static int rec_id(const RecTable *t, const char *text, df_i32 *id)
{
    char name[NUMBER_LIST_NAME];
    int k, part = 0, value;

    if (cmd_parse_int(text, &value)) { *id = value; return 1; }
    if (t != list_table() && t != text_table()) { return 0; }
    for (k = 0; k < NUMBER_LIST_NAME - 1 && text[k] && text[k] != '+'; k++) { name[k] = text[k]; }
    name[k] = 0;
    if (text[k] == '+' && !cmd_parse_int(text + k + 1, &part)) { return 0; }
    if (text[k] && text[k] != '+') { return 0; }
    *id = (df_i32)((t == list_table() ? list_id(name) : text_id(name)) + (df_u32)part);
    return 1;
}

static void rec_command(int argc, char **argv)
{
    char line[REC_LINE], value[REC_LINE];
    RecTable *t;
    const RecSchema *sc;
    const df_u8 *row;
    df_i32 id, number;
    int i, e, k, n;

    t = argc >= 3 ? maindat_find(argv[1]) : 0;
    if (!t || !rec_id(t, argv[2], &id)) { log_text(LOG_PRINT, "rec table id [field [value]]: a table's tag or name (template, itemgroup, weaponstat, metal, loottable, list, enemy...) and a record's id."); return; }
    sc = t->schema;
    if (argc >= 5) {
        /* The value as typed, the words joined again. */
        for (i = 4, n = 0; i < argc; i++) {
            for (k = 0; argv[i][k] && n < REC_LINE - 2; k++) { value[n++] = argv[i][k]; }
            if (i + 1 < argc) { value[n++] = ' '; }
        }
        value[n] = 0;
        if (!maindat_edit(argv[1], id, argv[3], value)) { log_text(LOG_PRINT, "Not set: no such field, a number out of the field's range, or the settings' table (use setting)."); return; }
        log_print(LOG_PRINT, "%s %d: %s set. %d edits to save with modsave.", sc->table, (int)id, argv[3], maindat_edits());
        return;
    }
    row = (const df_u8 *)rec_row(t, id);
    if (!row) { log_text(LOG_PRINT, "No such record."); return; }
    for (i = 1; i < sc->nfield; i++) {
        const RecField *f = &sc->field[i];

        if (argc == 4 && !df_eq(argv[3], f->name)) { continue; }
        if (f->type == REC_TEXT) { log_print(LOG_PRINT, "%s = %s", f->name, (const char *)(row + f->offset)); continue; }
        n = log_format(line, REC_LINE, "%s =", f->name);
        for (e = 0; e < f->count && e < REC_SHOWN && n < REC_LINE - 16; e++) {
            const df_u8 *p = row + f->offset + e * f->size;

            if (f->type == REC_FLOAT) { float real; mem_copy(&real, p, sizeof(real)); number = df_iround(real * 1000.0f); n += log_format(line + n, REC_LINE - n, " %d.%03d", (int)(number / 1000), (int)(number < 0 ? -number % 1000 : number % 1000)); continue; }
            if (f->size == 1) { number = f->type == REC_INT ? (df_i32)(signed char)p[0] : (df_i32)p[0]; }
            else if (f->size == 2) { number = f->type == REC_INT ? (df_i32)df_ri16(p) : (df_i32)df_ru16(p); }
            else { number = (df_i32)df_ru32(p); }
            n += log_format(line + n, REC_LINE - n, " %d", (int)number);
        }
        if (f->count > REC_SHOWN) { log_format(line + n, REC_LINE - n, " ... (%d in all)", (int)f->count); }
        log_text(LOG_PRINT, line);
    }
}

static void modsave_command(int argc, char **argv)
{
    int n;

    if (argc != 2) { log_text(LOG_PRINT, "modsave name: write the changed settings as DATA\\NAME.DAT (up to eight letters and digits)."); return; }
    n = maindat_write_settings(argv[1]);
    if (n > 0) { log_print(LOG_PRINT, "%d settings and edited fields written to DATA\\%s.DAT. Add that name to DATA\\LOADORDR.TXT to play with it.", n, argv[1]); }
    else if (!n) { log_text(LOG_PRINT, "No setting is changed and no record edited: nothing written."); }
    else { log_text(LOG_PRINT, "The mod could not be written (a name of up to eight letters and digits, in a folder the game may write to)."); }
}

void cheats_startup(void)
{
    g_god = 0;
    magic_commands();
    quest_commands();
    cmd_add("gold",gold_command,"amount","Add gold to the player (a negative amount takes it away).");
    cmd_add("wait",wait_command,"hh:mm [day month]","Pass the time to the next such hour, or that hour of a day of the year.");
    cmd_add("setting",setting_command,"[name [value]]","A rule's number (docs/extending.md): list the changed ones, find by name, read one, or set one now.");
    cmd_add("rec",rec_command,"table id [field [value]]","A record of MAIN.DAT's tables (docs/extending.md): show it, or set one field now.");
    cmd_add("modsave",modsave_command,"name","Write the changed settings and the edited records as a mod, DATA\\NAME.DAT.");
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
