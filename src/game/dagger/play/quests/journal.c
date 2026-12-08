#include "game/dagger/tables/lists.h"
#include "internal.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/tables/datedefs.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/people/names.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

QuestTextHooks quest_text_hooks;
static const QuestNames *g_names;
static int (*g_macros)(const char *in, char *out, int cap);
static const char *(*g_place)(void);

void quest_set_text(int (*read)(const char *quest, int message, int in_text_rsc, char *out, int cap)) { quest_text_hooks.read = read; }
void quest_set_say(void (*say)(const char *text)) { quest_text_hooks.say = say; }
void quest_set_ask(int (*ask)(const char *words, void (*answer)(int yes))) { quest_text_hooks.ask = ask; }
void quest_set_scene(int (*scene)(char code, const char *words, int ask, void (*answer)(int answer))) { quest_text_hooks.scene = scene; }
void quest_set_names(const QuestNames *names) { g_names = names; }
void quest_set_macros(int (*fill)(const char *in, char *out, int cap)) { g_macros = fill; }
void quest_set_place(const char *(*current)(void)) { g_place = current; }
/* ---- Text (parse_expand, quest_symbol_text) ---- */

/* D_0017A144: the name banks a creature foe's =foe_ name is drawn from, by the quest's id modulo QUEST_FOE_NAME_BANKS (FALL.EXE, qkey.c 217). */
static df_u8 g_foe_name_bank[QUEST_FOE_NAME_BANKS] = { 8, 9, 10 };

/* pronoun_he, pronoun_him and pronoun_his (0x17D01E, 0x17D02A, 0x17D036), by PRONOUN_*: %g, %g2 and %g3. */
static const char *const g_pronoun[3][PRONOUN_GENDERS] = {
    { "he", "she", "it" }, { "him", "her", "it" }, { "his", "her", "its" }
};
/* text_macro_gender (0x19628F): the sex of the quest person named last, in any text (quest.h). */
static int g_pronoun_gender = PRONOUN_HE;

int quest_pronoun_gender(void) { return g_pronoun_gender; }
void quest_set_pronoun_gender(int gender) { if (gender >= 0 && gender < PRONOUN_GENDERS) { g_pronoun_gender = gender; } }

/* Which pronoun code a text's %code is, 0..2 for %g, %g2 and %g3, -1 for another: the code is its whole run of letters and digits (%g2self is not %g2). */
static int pronoun_code(const char *at, int *length)
{
    int n = 1;

    if (at[0] != '%' || at[1] != 'g') { return -1; }
    while ((at[n] >= 'a' && at[n] <= 'z') || (at[n] >= '0' && at[n] <= '9')) { n++; }
    *length = n;
    if (n == 2) { return 0; }
    if (n == 3 && at[2] == '2') { return 1; }
    if (n == 3 && at[2] == '3') { return 2; }
    return -1;
}

static int put(char *out, int cap, int at, const char *s)
{
    while (*s && at < cap - 1) { out[at++] = *s++; }
    return at;
}

/* A symbol said: items, places, persons, foes, timers, the first whose hash it is; blank for none. */
static int symbol_text(int slot, df_i32 hash, int form, df_i32 hash2, char *out, int cap)
{
    const QuestState *q;
    int i;
    df_u32 delay;

    out[0] = 0;
    q = &quest_runtime.slots[slot];
    for (i = 0; i < q->qbn.n_item; i++) {
        if (q->qbn.item[i].symbol != hash) { continue; }
        if (q->item[i].gold) { return log_format(out, cap, "%d", q->item[i].amount) > 0; }
        if (q->item[i].object && g_names && g_names->item && g_names->item(slot, i, form, out, cap)) { return 1; }
        /* Given away or deleted: the name it had. */
        return log_format(out, cap, "%s", q->item[i].said) > 0;
    }
    for (i = 0; i < q->qbn.n_place; i++) {
        if (q->qbn.place[i].symbol != hash) { continue; }
        /* A building says its sign (0), the surrounding town (16, 32) or the region (48). */
        if (q->place[i].bound) {
            if (form >= QSYMBOL_FORM_REGION && quest_world && quest_world->region_name) { return quest_world->region_name(q->place[i].region, out, cap) > 0; }
            if (form < QSYMBOL_FORM_STEP && q->place[i].block >= 0 && g_names && g_names->place &&
                g_names->place(slot, i, form, out, cap)) { return 1; }
            return log_format(out, cap, "%s", q->place[i].name) > 0;
        }
        return g_names && g_names->place && g_names->place(slot, i, form, out, cap);
    }
    for (i = 0; i < q->qbn.n_person; i++) {
        if (q->qbn.person[i].symbol != hash) { continue; }
        /* qkey.c 177..184: a person bound to someone, not a faction standing for one, sets the pronouns' sex. */
        if (q->person[i].bound && q->qbn.person[i].kind != QBN_PERSON_KIND_FACTION) { g_pronoun_gender = q->person[i].female ? PRONOUN_SHE : PRONOUN_HE; }
        /* A person bound to someone says their name (0), their town (32) or the region (48); the building (16) is the town's here. */
        if (q->person[i].bound && q->qbn.person[i].kind == QBN_PERSON_KIND_QUESTOR) {
            if (form >= QSYMBOL_FORM_REGION && quest_world && quest_world->region_name) { int region, here, px, py; quest_world->here(&region, &here, &px, &py); return quest_world->region_name(region, out, cap) > 0; }
            return log_format(out, cap, "%s", form >= QSYMBOL_FORM_STEP ? q->person[i].town : q->person[i].name) > 0;
        }
        return g_names && g_names->person && g_names->person(slot, i, form, out, cap);
    }
    for (i = 0; i < q->qbn.n_foe; i++) {
        if (q->qbn.foe[i].symbol == hash) {
            const FoeDef *def;
            const EnemyKind *kind;
            int type = q->qbn.foe[i].type;

            /* =foe_ (qkey.c 213..218): a name of their own, a class foe's from the region's names, a creature's from one of three banks by the quest's id; the original seeds it by
             * the foe's object, ours by the quest and the foe, so it reads the same each time. */
            if (form & QSYMBOL_FORM_EQUALS) {
                int region = 0, here, px, py;
                df_u32 seed = QUEST_FOE_NAME_SEED + (df_u32)q->qbn.id * QUEST_FOE_NAME_PER_QUEST + (df_u32)i;

                if (quest_world && quest_world->here) { quest_world->here(&region, &here, &px, &py); }
                name_seeded(type >= ENEMY_FIRST_CLASS ? region_bank(region) : g_foe_name_bank[q->qbn.id % QUEST_FOE_NAME_BANKS], 0, seed, out, cap);
                return out[0] != 0;
            }
            /* _foe_: a creature's name, a class foe's class (D_0017CCFA, kinds ENEMY_FIRST_CLASS and up). */
            def = foe_def(type);
            kind = def ? 0 : enemy_kind(type);
            return log_format(out, cap, "%s", def ? def->name : kind ? kind->name : "") > 0;
        }
    }
    for (i = 0; i < q->qbn.n_timer; i++) {
        if (q->qbn.timer[i].hash == hash) {
            delay = q->timer[i].delay;
            /* _a`b_: the second timer's delay is added to the first's. */
            for (i = 0; hash2 && i < q->qbn.n_timer; i++) { if (q->qbn.timer[i].hash == hash2) { delay += q->timer[i].delay; } }
            return form == 0 ? log_format(out, cap, "%d", (int)delay) : log_format(out, cap, "%d", (int)((delay + MINUTES_PER_DAY - 1u) / MINUTES_PER_DAY));
        }
    }
    return 0;
}

/* Which resource a symbol is, for a test's report: item, person, place, foe, timer, or '?' for none of the quest's. */
static char symbol_kind(int slot, df_i32 hash)
{
    const QuestState *q = &quest_runtime.slots[slot];
    int i;

    for (i = 0; i < q->qbn.n_item; i++) { if (q->qbn.item[i].symbol == hash) { return q->item[i].object ? 'I' : 'i'; } }
    for (i = 0; i < q->qbn.n_place; i++) { if (q->qbn.place[i].symbol == hash) { return q->place[i].bound ? 'L' : 'l'; } }
    for (i = 0; i < q->qbn.n_person; i++) { if (q->qbn.person[i].symbol == hash) { return q->person[i].bound ? 'P' : 'p'; } }
    for (i = 0; i < q->qbn.n_foe; i++) { if (q->qbn.foe[i].symbol == hash) { return 'f'; } }
    for (i = 0; i < q->qbn.n_timer; i++) { if (q->qbn.timer[i].hash == hash) { return 't'; } }
    return '?';
}

/* The symbols a text named that said nothing (quest_blank_symbols), and the last of them. */
static unsigned g_blank_count;
static char g_blank_last[48];
unsigned quest_blank_symbols(const char **last)
{
    if (last) { *last = g_blank_last; }
    return g_blank_count;
}

/* The length of code when text starts with it as a whole code (not the head of a longer run of letters and digits, as parse_expand reads one), else 0. */
static int code_length(const char *text, const char *code)
{
    int n;
    char next;

    for (n = 0; code[n]; n++) {
        if (text[n] != code[n]) { return 0; }
    }
    next = text[n];
    return (next >= 'a' && next <= 'z') || (next >= '0' && next <= '9') ? 0 : n;
}

int quest_expand(int slot, const char *in, char *out, int cap, df_u32 minutes, const char *place)
{
    static char stage[QUEST_DIALOG_CAP];
    char name[24], name2[24], said[256];
    int at, n, k, form, second;
    char lead;

    if (cap < 1) { return 0; }
    at = 0;
    while (*in && at < (int)sizeof(stage) - 1) {
        if ((*in == '_' || *in == '=') && slot >= 0 && slot < QUESTS && quest_runtime.slots[slot].used) {
            lead = *in; n = 0;
            while (in[n] == lead) { n++; }
            k = 0; second = 0;
            while (in[n + k] && in[n + k] != '_' && in[n + k] != ' ' && in[n + k] != '\n' && k < QSYMBOL_NAME_MOST) {
                if (in[n + k] == '`') { second = k + 1; }
                k++;
            }
            if (in[n + k] == '_' && k > 0) {
                int j;

                for (j = 0; j < k && (!second || j < second - 1); j++) { name[j] = in[n + j]; }
                name[j] = 0; name2[0] = 0;
                if (second) { int m; for (m = 0; second + m < k; m++) { name2[m] = in[n + second + m]; } name2[m] = 0; }
                form = lead == '_' ? (n - 1) * QSYMBOL_FORM_STEP : n;
                said[0] = 0;
                if (!symbol_text(slot, qbn_hash(name), form, name2[0] ? qbn_hash(name2) : 0, said, sizeof(said)) || !said[0]) {
                    g_blank_count++;
                    log_format(g_blank_last, (int)sizeof(g_blank_last), "%s %s(%c%d)", quest_runtime.slots[slot].qbn.name, name, symbol_kind(slot, qbn_hash(name)), form);
                }
                at = put(stage, sizeof(stage), at, said);
                in += n + k + 1;
                continue;
            }
        }
        /* %g, %g2, %g3: said here, in order with the symbols, by the person named last (quest.h). */
        {
            int length, which = pronoun_code(in, &length);

            if (which >= 0) { at = put(stage, sizeof(stage), at, g_pronoun[which][g_pronoun_gender]); in += length; continue; }
        }
        stage[at++] = *in++;
    }
    stage[at] = 0;
    /*
     * %qdt and %qdat: the date a log entry was written (FALL.EXE's table sends both to macro_qdt_quest_date; %qdat's one use is D0B00Y00's log, whose
     * date was missing until 2026-12-03); %cn: its place, when it has one.
     */
    {
        static char second[QUEST_DIALOG_CAP];
        int s, d, date_code;
        char date[64];

        s = 0;
        for (d = 0; stage[d] && s < (int)sizeof(second) - 1; ) {
            date_code = code_length(stage + d, "%qdat");
            if (!date_code) { date_code = code_length(stage + d, "%qdt"); }
            if (date_code) {
                date_text(minutes, date, sizeof(date)); s = put(second, sizeof(second), s, date); d += date_code;
            } else if (place && stage[d] == '%' && stage[d + 1] == 'c' && stage[d + 2] == 'n') {
                s = put(second, sizeof(second), s, place); d += 3;
            } else { second[s++] = stage[d++]; }
        }
        second[s] = 0;
        if (g_macros) { return g_macros(second, out, cap); }
        out[0] = 0; at = put(out, cap, 0, second); out[at] = 0;
        return at;
    }
}

/* ---- The logbook (logbook.c) ---- */

const LogSlot *logbook_slot(int i) { return i >= 0 && i < LOG_SLOTS ? &quest_runtime.log[i] : 0; }
void logbook_clear(void) { mem_zero(quest_runtime.log, sizeof(quest_runtime.log)); }

static int logbook_quest(const LogSlot *entry)
{
    int i;

    for (i = 0; i < QUESTS; i++) {
        if (quest_runtime.slots[i].used && quest_runtime.slots[i].qbn.id == entry->quest_id) { return i; }
    }
    return -1;
}

void logbook_finish(int slot)
{
    static char raw[QUEST_DIALOG_CAP], said[QUEST_DIALOG_CAP];
    FinishedQuest *done;
    int i, k, n, at;

    if (slot < 0 || slot >= QUESTS || !quest_runtime.slots[slot].used || !quest_text_hooks.read) { return; }
    for (i = 0; i < LOG_SLOTS; i++) {
        const LogSlot *entry = &quest_runtime.log[i];
        char text[FINISHED_TEXT];

        if (!entry->used || entry->quest_id != quest_runtime.slots[slot].qbn.id) { continue; }
        at = 0; text[0] = 0;
        for (k = 0; k < 10; k++) {
            if (!entry->message[k]) { continue; }
            raw[0] = 0;
            if (quest_text_hooks.read(quest_runtime.slots[slot].qbn.name, entry->message[k], 0, raw, sizeof(raw)) <= 0 || !raw[0]) { continue; }
            quest_expand(slot, raw, said, sizeof(said), entry->minutes[k], entry->place[k]);
            at += log_format(text+at, FINISHED_TEXT-at, "%s%s", at ? "\n" : "", said);
            if (at >= FINISHED_TEXT-1) { break; }
        }
        if (!text[0]) { return; }
        for (n = 0; n < FINISHED_MOST && quest_runtime.finished[n].used; n++) { }
        if (n == FINISHED_MOST) {
            for (n = 1; n < FINISHED_MOST; n++) { quest_runtime.finished[n-1] = quest_runtime.finished[n]; }
            n = FINISHED_MOST-1;
        }
        done = &quest_runtime.finished[n];
        done->used = 1; done->minute = game_state()->minutes;
        log_format(done->text, FINISHED_TEXT, "%s", text);
        return;
    }
}

int logbook_finished_count(void)
{
    int n;

    for (n = 0; n < FINISHED_MOST && quest_runtime.finished[n].used; n++) { }
    return n;
}

int logbook_finished_entry(int index, char *out, int cap)
{
    if (index < 0 || index >= FINISHED_MOST || !quest_runtime.finished[index].used) { out[0] = 0; return 0; }
    log_format(out, cap, "%s", quest_runtime.finished[index].text);
    return 1;
}

void logbook_forget_quest(int id)
{
    int i;

    for (i = 0; i < LOG_SLOTS; i++) {
        LogSlot *entry = &quest_runtime.log[i];

        if (entry->used && entry->quest_id == id) { mem_zero(entry, sizeof(*entry)); }
    }
}

static int entry_index(int index) { return ((index % 10) + 10) % 10; }

/* Older saves could retain a prior quest's filename when an id was reused.
 * Keep cached entries that the current quest's executed log ops wrote. */
static int repair_entry(LogSlot *entry, const Qbn *qbn)
{
    int i, k, found = 0;

    for (i = 0; i < 10; i++) {
        if (!entry->message[i]) { continue; }
        for (k = 0; k < qbn->n_op; k++) {
            const QbnOp *op = &qbn->op[k];

            if (op->opcode == QOP_LOG_SET && (op->flags & 1) &&
                entry_index(op->arg[2].value) == i && op->arg[1].value == entry->message[i] &&
                entry->minutes[i] >= op->last_minutes) { break; }
        }
        if (k < qbn->n_op) { found = 1; }
        else { entry->message[i] = 0; entry->minutes[i] = 0; entry->place[i][0] = 0; }
    }
    if (found) { df_copy(entry->name, qbn->name, sizeof(entry->name)); }
    return found;
}

/* logbook_prune_quests: the slot of a quest that is not running is free. */
static void prune(int restoring)
{
    int i, slot;

    for (i = 0; i < LOG_SLOTS; i++) {
        LogSlot *entry = &quest_runtime.log[i];

        if (!entry->used) { continue; }
        slot = logbook_quest(entry);
        if (slot >= 0) {
            const Qbn *qbn = &quest_runtime.slots[slot].qbn;

            if (df_eq(entry->name, qbn->name) || (restoring && repair_entry(entry, qbn))) { continue; }
        }
        mem_zero(entry, sizeof(*entry));
    }
}

void logbook_repair(void) { prune(1); }

void logbook_add(int quest_slot, int index, int message)
{
    int i, found, k;
    const char *where;

    if (!quest_at(quest_slot)) { return; }
    prune(0);
    found = -1;
    for (i = 0; i < LOG_SLOTS; i++) { if (quest_runtime.log[i].used && quest_runtime.log[i].quest_id == quest_runtime.slots[quest_slot].qbn.id) { found = i; } }
    if (found < 0) {
        for (i = 0; i < LOG_SLOTS && quest_runtime.log[i].used; i++) { }
        /* A full log writes nothing and the quest goes on (7.7: the original wrote slot -1). */
        if (i == LOG_SLOTS) { return; }
        found = i;
        mem_zero(&quest_runtime.log[found], sizeof(quest_runtime.log[found]));
        quest_runtime.log[found].used = 1; quest_runtime.log[found].quest_id = quest_runtime.slots[quest_slot].qbn.id;
        for (k = 0; k < 8; k++) { quest_runtime.log[found].name[k] = quest_runtime.slots[quest_slot].qbn.name[k]; }
    }
    index = entry_index(index);
    quest_runtime.log[found].message[index] = message;
    quest_runtime.log[found].minutes[index] = game_state()->minutes;
    where = g_place ? g_place() : 0;
    for (k = 0; where && where[k] && k < 31; k++) { quest_runtime.log[found].place[index][k] = where[k]; }
    quest_runtime.log[found].place[index][k] = 0;
}

void logbook_remove(int quest_slot, int index)
{
    int i;

    if (!quest_at(quest_slot)) { return; }
    index = entry_index(index);
    for (i = 0; i < LOG_SLOTS; i++) {
        if (quest_runtime.log[i].used && quest_runtime.log[i].quest_id == quest_runtime.slots[quest_slot].qbn.id) { quest_runtime.log[i].message[index] = 0; quest_runtime.log[i].minutes[index] = 0; quest_runtime.log[i].place[index][0] = 0; }
    }
}

int logbook_entry(int index, char *out, int cap)
{
    int i, k, quest, seen;
    static char raw[QUEST_DIALOG_CAP];

    prune(0);
    seen = 0;
    for (i = 0; i < LOG_SLOTS; i++) {
        if (!quest_runtime.log[i].used) { continue; }
        quest = logbook_quest(&quest_runtime.log[i]);
        if (quest < 0) { continue; }
        for (k = 0; k < 10; k++) {
            if (!quest_runtime.log[i].message[k] || !quest_text_hooks.read) { continue; }
            raw[0] = 0;
            if (quest_text_hooks.read(quest_runtime.slots[quest].qbn.name, quest_runtime.log[i].message[k], 0, raw, sizeof(raw)) <= 0 || !raw[0]) { continue; }
            if (seen++ != index) { continue; }
            quest_expand(quest, raw, out, cap, quest_runtime.log[i].minutes[k], quest_runtime.log[i].place[k]);
            return 1;
        }
    }
    out[0] = 0;
    return 0;
}

int logbook_entries(void)
{
    int i, k, quest, n;
    static char raw[QUEST_DIALOG_CAP];

    prune(0);
    n = 0;
    for (i = 0; i < LOG_SLOTS; i++) {
        if (!quest_runtime.log[i].used) { continue; }
        quest = logbook_quest(&quest_runtime.log[i]);
        if (quest < 0) { continue; }
        for (k = 0; k < 10; k++) {
            if (!quest_runtime.log[i].message[k] || !quest_text_hooks.read) { continue; }
            raw[0] = 0;
            if (quest_text_hooks.read(quest_runtime.slots[quest].qbn.name, quest_runtime.log[i].message[k], 0, raw, sizeof(raw)) <= 0 || !raw[0]) { continue; }
            n++;
        }
    }
    return n;
}

int logbook_text(char *out, int cap)
{
    int i, k, n, quest;
    static char raw[QUEST_DIALOG_CAP], said[QUEST_DIALOG_CAP];

    prune(0);
    n = 0; out[0] = 0;
    for (i = 0; i < LOG_SLOTS; i++) {
        if (!quest_runtime.log[i].used) { continue; }
        quest = logbook_quest(&quest_runtime.log[i]);
        if (quest < 0) { continue; }
        for (k = 0; k < 10; k++) {
            if (!quest_runtime.log[i].message[k] || !quest_text_hooks.read) { continue; }
            raw[0] = 0;
            if (quest_text_hooks.read(quest_runtime.slots[quest].qbn.name, quest_runtime.log[i].message[k], 0, raw, sizeof(raw)) <= 0 || !raw[0]) { continue; }
            quest_expand(quest, raw, said, sizeof(said), quest_runtime.log[i].minutes[k], quest_runtime.log[i].place[k]);
            n += log_format(out + n, cap - n, "%s\n", said);
        }
    }
    return n;
}


/* rumor_add_quest: the message's text, filled in, kept with the quest's id; 30 days, or 180 for the questor's. A full list loses its first. */
void quest_rumour_add(int slot, int message, int target, int flags)
{
    Rumour *r;
    char raw[1024], said[1024];
    int i;

    if (!quest_text_hooks.read) { return; }
    raw[0] = 0;
    if (quest_text_hooks.read(quest_runtime.slots[slot].qbn.name, message, 0, raw, sizeof(raw)) <= 0 || !raw[0]) { return; }
    quest_expand(slot, raw, said, sizeof(said), game_state()->minutes, 0);
    for (i = 0; i < RUMOURS && quest_runtime.rumours[i].used; i++) { }
    if (i == RUMOURS) { for (i = 1; i < RUMOURS; i++) { quest_runtime.rumours[i - 1] = quest_runtime.rumours[i]; } i = RUMOURS - 1; }
    r = &quest_runtime.rumours[i];
    mem_zero(r, sizeof(*r));
    r->used = 1; r->quest_id = quest_runtime.slots[slot].qbn.id; r->message = message; r->flags = flags; r->target = target;
    r->expires = game_state()->minutes + (flags & RUMOUR_QUESTOR ? RUMOUR_QUESTOR_DAYS : RUMOUR_NEWS_DAYS) * MINUTES_PER_DAY;
    log_format(r->name, sizeof(r->name), "%s", quest_runtime.slots[slot].qbn.name);
    log_format(r->text, sizeof(r->text), "%s", said);
}

/* The questor's own rumour at the quest's end: the person of kind 21. */
void quest_rumour_questor(int slot, int rewarded)
{
    int i;

    for (i = 0; i < quest_runtime.slots[slot].qbn.n_person; i++) {
        if (quest_runtime.slots[slot].qbn.person[i].kind == QBN_PERSON_KIND_QUESTOR && quest_runtime.slots[slot].person[i].bound) { quest_rumour_add(slot, rewarded ? QUEST_TEXT_QUESTOR_PLEASED : QUEST_TEXT_QUESTOR_LET_DOWN, quest_runtime.slots[slot].person[i].who, RUMOUR_QUESTOR); return; }
    }
}

const Rumour *rumour_at(int i) { return i >= 0 && i < RUMOURS && quest_runtime.rumours[i].used ? &quest_runtime.rumours[i] : 0; }

int quest_news(int faction, char *out, int cap)
{
    int i, n, pick;

    (void)faction;
    n = 0;
    for (i = 0; i < RUMOURS; i++) { if (quest_runtime.rumours[i].used && (quest_runtime.rumours[i].flags & RUMOUR_NEWS) && quest_runtime.rumours[i].expires > game_state()->minutes) { n++; } }
    if (!n) { return 0; }
    pick = random_range(0, n - 1);
    for (i = 0; i < RUMOURS; i++) {
        if (quest_runtime.rumours[i].used && (quest_runtime.rumours[i].flags & RUMOUR_NEWS) && quest_runtime.rumours[i].expires > game_state()->minutes && pick-- == 0) { log_format(out, cap, "%s", quest_runtime.rumours[i].text); return 1; }
    }
    return 0;
}

int quest_news_drawn(df_u32 *draw, char *out, int cap)
{
    int i, n, pick;

    n = 0;
    for (i = 0; i < RUMOURS; i++) { if (quest_runtime.rumours[i].used && (quest_runtime.rumours[i].flags & RUMOUR_NEWS) && quest_runtime.rumours[i].expires > game_state()->minutes) { n++; } }
    if (!n) { return 0; }
    pick = draw_private(draw, 0, n - 1);
    for (i = 0; i < RUMOURS; i++) {
        if (quest_runtime.rumours[i].used && (quest_runtime.rumours[i].flags & RUMOUR_NEWS) && quest_runtime.rumours[i].expires > game_state()->minutes && pick-- == 0) { log_format(out, cap, "%s", quest_runtime.rumours[i].text); return 1; }
    }
    return 0;
}

int quest_rumour_for(int who, char *out, int cap)
{
    int i;

    for (i = 0; i < RUMOURS; i++) {
        if (quest_runtime.rumours[i].used && (quest_runtime.rumours[i].flags & 2) && quest_runtime.rumours[i].target == who && quest_runtime.rumours[i].expires > game_state()->minutes) { log_format(out, cap, "%s", quest_runtime.rumours[i].text); return 1; }
    }
    return 0;
}

/* ---- Talk topics ---- */

/*
 * The nth topic, or with n below 0 how many there are: its quest, the section (0 item, 3 person, 4 place) and the record. talk_add_quest_info_topics (talk.c 1285): for each running
 * quest its places, then its people, then its items; a resource is a topic when it has a message and is not hidden (QBN_TOPIC_HIDDEN on an item and a place, QBN_PERSON_TOPIC_HIDDEN on a
 * person). Not the person being talked to (npc), and not a letter (item group ITEM_GROUP_CURIO, index CURIO_LETTER): a letter's second message is the letter itself, and listed, anyone
 * asked about the "Parchment" read it out, the main quest's among them.
 */
static int topic_walk(unsigned npc, int n, int *quest, int *section, int *index)
{
    int s, i, count = 0;

    for (s = 0; s < QUESTS; s++) {
        const QuestState *q;

        q = &quest_runtime.slots[s];
        if (!q->used) { continue; }
        for (i = 0; i < q->qbn.n_place; i++) {
            if ((q->qbn.place[i].flags & QBN_TOPIC_HIDDEN) || (q->qbn.place[i].message[0] <= 0 && q->qbn.place[i].message[1] <= 0)) { continue; }
            if (count++ == n) { *quest = s; *section = 4; *index = i; return 1; }
        }
        for (i = 0; i < q->qbn.n_person; i++) {
            if ((q->qbn.person[i].flags & QBN_PERSON_TOPIC_HIDDEN) || (q->qbn.person[i].message[0] <= 0 && q->qbn.person[i].message[1] <= 0)) { continue; }
            if (q->person[i].bound && q->person[i].who == (int)npc) { continue; }
            if (count++ == n) { *quest = s; *section = 3; *index = i; return 1; }
        }
        for (i = 0; i < q->qbn.n_item; i++) {
            if ((q->qbn.item[i].flags & QBN_TOPIC_HIDDEN) || (q->qbn.item[i].message[0] <= 0 && q->qbn.item[i].message[1] <= 0)) { continue; }
            if (q->qbn.item[i].group == ITEM_GROUP_CURIO && q->qbn.item[i].index == CURIO_LETTER) { continue; }
            if (count++ == n) { *quest = s; *section = 0; *index = i; return 1; }
        }
    }
    return n < 0 ? count : 0;
}

static int topic_find(unsigned npc, int n, int *quest, int *section, int *index)
{
    return n >= 0 && topic_walk(npc, n, quest, section, index);
}

/* The i-th person of the Where-is list (quest.h): the quest and the person in it. */
static int where_find(unsigned npc, int n, int *quest, int *person)
{
    int s, i, region, index, px, py;

    if (!quest_world || !quest_world->here) { return 0; }
    quest_world->here(&region, &index, &px, &py);
    if (index < 0) { return 0; }
    for (s = 0; s < QUESTS; s++) {
        const QuestState *q = &quest_runtime.slots[s];

        if (!q->used) { continue; }
        for (i = 0; i < q->qbn.n_person; i++) {
            const QuestPerson *p = &q->person[i];

            if ((q->qbn.person[i].flags & QBN_PERSON_TOPIC_HIDDEN) || !p->bound || !p->homed || p->who == (int)npc) { continue; }
            if (p->home_region != region || p->home_index != index) { continue; }
            if (n-- == 0) { *quest = s; *person = i; return 1; }
        }
    }
    return 0;
}

int quest_where_count(unsigned npc)
{
    int n, quest, person;

    for (n = 0; where_find(npc, n, &quest, &person); n++) { }
    return n;
}

int quest_where_person(unsigned npc, int i, char *name, int cap, int *region, int *index, int *block, int *record)
{
    int quest, person;
    const QuestPerson *p;

    name[0] = 0;
    if (!where_find(npc, i, &quest, &person)) { return 0; }
    p = &quest_runtime.slots[quest].person[person];
    if (g_names && g_names->person) { g_names->person(quest, person, 0, name, cap); }
    if (!name[0]) { log_format(name, cap, "%s", p->name); }
    *region = p->home_region; *index = p->home_index; *block = p->home_block; *record = p->home_record;
    return 1;
}

int quest_topic_count(unsigned npc)
{
    int quest, section, index;

    return topic_walk(npc, -1, &quest, &section, &index);
}

int quest_topic_name(unsigned npc, int i, char *out, int cap)
{
    int quest, section, index, ok;

    out[0] = 0;
    if (!topic_find(npc, i, &quest, &section, &index) || !g_names) { return 0; }
    ok = 0;
    if (section == 0 && g_names->item) { ok = g_names->item(quest, index, 0, out, cap); }
    else if (section == 3 && g_names->person) { ok = g_names->person(quest, index, 0, out, cap); }
    else if (section == 4 && g_names->place) { ok = g_names->place(quest, index, 0, out, cap); }
    return ok;
}

int quest_topic_answer(unsigned npc, int i, char *out, int cap)
{
    int quest, section, index, message;
    char raw[1024];

    out[0] = 0;
    if (!quest_text_hooks.read || !topic_find(npc, i, &quest, &section, &index)) { return 0; }
    if (section == 0) { message = quest_runtime.slots[quest].qbn.item[index].message[1] > 0 ? quest_runtime.slots[quest].qbn.item[index].message[1] : quest_runtime.slots[quest].qbn.item[index].message[0]; }
    else if (section == 3) { message = quest_runtime.slots[quest].qbn.person[index].message[1] > 0 ? quest_runtime.slots[quest].qbn.person[index].message[1] : quest_runtime.slots[quest].qbn.person[index].message[0]; }
    else { message = quest_runtime.slots[quest].qbn.place[index].message[1] > 0 ? quest_runtime.slots[quest].qbn.place[index].message[1] : quest_runtime.slots[quest].qbn.place[index].message[0]; }
    raw[0] = 0;
    if (quest_text_hooks.read(quest_runtime.slots[quest].qbn.name, message, 0, raw, sizeof(raw)) <= 0 || !raw[0]) { return 0; }
    quest_expand(quest, raw, out, cap, game_state()->minutes, 0);
    return 1;
}

int quest_item_text(df_u32 item, char *out, int cap)
{
    int s, i;
    static char raw[QUEST_DIALOG_CAP];

    if (!item || !quest_text_hooks.read) { return 0; }
    for (s = 0; s < QUESTS; s++) {
        if (!quest_runtime.slots[s].used) { continue; }
        for (i = 0; i < quest_runtime.slots[s].qbn.n_item; i++) {
            if (quest_runtime.slots[s].item[i].object != item || quest_runtime.slots[s].qbn.item[i].message[1] <= 0) { continue; }
            raw[0] = 0;
            if (quest_text_hooks.read(quest_runtime.slots[s].qbn.name, quest_runtime.slots[s].qbn.item[i].message[1], 0, raw, sizeof(raw)) <= 0 || !raw[0]) { return 0; }
            quest_expand(s, raw, out, cap, game_state()->minutes, 0);
            return 1;
        }
    }
    return 0;
}

const QuestFace *quest_face(int i) { return i >= 0 && i < QUEST_FACES && quest_runtime.faces[i].used ? &quest_runtime.faces[i] : 0; }

/* quest_face_add and its removal: one slot a person or foe of a quest; a full list takes none. */
/* The regions whose people are drawn from the second bank of faces (D_001841E3): the south and east. */
static int face_second_bank(int region)
{
    static const df_u8 regions[] = { 0, 1, 7, 8, 10, 11, 14, 20, 22, 25, 28, 29, 61 };
    int k;

    if (region >= QFACE_BANK_RUN_FIRST && region <= QFACE_BANK_RUN_LAST) { return 1; }
    for (k = 0; k < (int)sizeof(regions); k++) { if (regions[k] == region) { return 1; } }
    return 0;
}

void quest_face_set(const QuestState *q, int kind, int index, int on)
{
    int i, free_slot;

    free_slot = -1;
    for (i = 0; i < QUEST_FACES; i++) {
        if (quest_runtime.faces[i].used && quest_runtime.faces[i].quest_id == q->qbn.id && quest_runtime.faces[i].kind == kind && quest_runtime.faces[i].index == index) {
            if (!on) { quest_runtime.faces[i].used = 0; }
            return;
        }
        if (!quest_runtime.faces[i].used && free_slot < 0) { free_slot = i; }
    }
    if (on && free_slot >= 0) {
        int woman, bank, region, here, px, py, child;

        /* quest_face_add: the sex (a person's by their flag, a foe's male here), the region's name bank (D_001841E3), a child's face for faction 514, else a picture of the bank 0..9 at random. */
        woman = kind == 1 && q->person[index].female;
        child = kind == 1 && q->person[index].faction == FACTION_CHILDREN;
        region = 0;
        if (quest_world && quest_world->here) { quest_world->here(&region, &here, &px, &py); }
        /* The regions of the second bank (D_001841E3): 0, 1, 7, 8, 10, 11, 14, 20, 22, 25, 28, 29, 43..56 and 61. */
        bank = face_second_bank(region);
        quest_runtime.faces[free_slot].used = 1; quest_runtime.faces[free_slot].quest_id = q->qbn.id; quest_runtime.faces[free_slot].kind = kind; quest_runtime.faces[free_slot].index = index;
        quest_runtime.faces[free_slot].face = (woman ? QFACE_WOMAN : 0) | (bank ? QFACE_SECOND_BANK : 0) | (child ? QFACE_CHILD : 0) | (child ? (woman ? 1 : 0) + bank * 2 : random_range(0, QFACE_PICTURES - 1));
    }
}

/* ---- The messages ---- */

/* The records come broken into lines of about 45 letters, each continuation starting with a space. The parchment fits its own lines, so a break before a space is joined; the rest stay. */
static void join_lines(char *text)
{
    int from, to;

    for (from = to = 0; text[from]; from++) {
        if (text[from] == '\n' && text[from + 1] == ' ') { continue; }
        text[to++] = text[from];
    }
    text[to] = 0;
}

void quest_show_message(const QuestState *q, int message)
{
    static char text[QUEST_DIALOG_CAP], said[QUEST_DIALOG_CAP];

    if (message == -1 || !quest_text_hooks.read || !quest_text_hooks.say) { return; }
    text[0] = 0;
    if (quest_text_hooks.read(q->qbn.name, message & QBN_MESSAGE_ID, (message & QBN_MESSAGE_TEXT_RSC) != 0, text, sizeof(text)) > 0 && text[0]) {
        log_print(LOG_INFO, "quest: %s says %s %d", q->qbn.name, (message & QBN_MESSAGE_TEXT_RSC) ? "TEXT.RSC" : "QRC", message & QBN_MESSAGE_ID);
        quest_expand((int)(q - quest_runtime.slots), text, said, sizeof(said), game_state()->minutes, 0);
        join_lines(said);
        quest_text_hooks.say(said);
    }
}

/* This file's own tables of numbers as lists (tables/lists.h; docs/extending.md, 2): cooked into MAIN.DAT's LIST table and written back from the merged rows. */
static const ListDef g_lists_here[] = {
    { "journal_foe_name_bank", g_foe_name_bank, 1, 0, (df_u32)sizeof(g_foe_name_bank) }
};
void lists_of_journal(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
