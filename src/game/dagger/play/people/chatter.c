#include "game/dagger/tables/lists.h"
#include "game/dagger/play/people/chatter.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/watcom.h"
#include "game/dagger/formats/textrsc.h"
#include "engine/core/mem.h"

/* See chatter.h and docs/game-street-talk.md. */

/* The records a talk says, held for the process (9): about 10 KB of TEXT.RSC. */
static int g_records[] = {
    RECORD_TALK_GREET_STRANGER, RECORD_TALK_GREET_FRIEND,
    RECORD_TALK_HAIL, RECORD_TALK_HAIL + MANNER_PLAIN, RECORD_TALK_HAIL + MANNER_BLUNT,
    RECORD_TALK_REACT, RECORD_TALK_REACT + MANNER_PLAIN, RECORD_TALK_REACT + MANNER_BLUNT,
    RECORD_TALK_ADDRESS, RECORD_TALK_ADDRESS + MANNER_PLAIN, RECORD_TALK_ADDRESS + MANNER_BLUNT,
    RECORD_TALK_ASK, RECORD_TALK_ASK + MANNER_PLAIN, RECORD_TALK_ASK + MANNER_BLUNT,
    RECORD_TALK_KNOW_NONE,
    RECORD_GOSSIP_FIRST, RECORD_GOSSIP_FIRST + 1, RECORD_GOSSIP_FIRST + 2, RECORD_GOSSIP_FIRST + 3, RECORD_GOSSIP_FIRST + 4, RECORD_GOSSIP_FIRST + 5, RECORD_GOSSIP_LAST,
    RECORD_TALK_WAR_WON, RECORD_TALK_CRIME, RECORD_TALK_TEMPLE, RECORD_TALK_FAMINE, RECORD_TALK_PLAGUE, RECORD_TALK_WAR
};
#define RECORDS ((int)(sizeof(g_records) / sizeof(g_records[0])))
/* The most variants a record has (1453's nine), and the bytes they all take with room to spare. */
#define VARIANTS_MOST 12
#define TEXT_BYTES 16384
/* A line's pages at most (a long rumour at a quarter of the view's width), and the gossip a talk can tell (seven records). */
#define PAGES_MOST 8
#define PERCENT_TOP 100
/* The topics of section 6: the factions', the quests', the gossip; then the modifiers' extras. */
enum { TOPIC_FACTIONS, TOPIC_QUESTS, TOPIC_GOSSIP, TOPICS_BASE };
#define TOPICS_ALL (TOPICS_BASE + CHATTER_EXTRA_TOPICS)
/* The first name of a talker: what precedes the first space of the full name. */
#define NAME_BYTES 64

static char *g_text;
static int g_text_used;
static short g_start[RECORDS][VARIANTS_MOST];
static unsigned char g_count[RECORDS];
static int g_loaded;

typedef struct Talk {
    int used;
    ChatterTalker t[2];
    int step;
    int speaker;
    int gap;
    float left;
    char line[CHATTER_LINE];
    int page, pages, page_chars[PAGES_MOST];
    int teller;
    int told;
    int back;
    df_u32 draw;
} Talk;

static Talk g_talk[CHATTER_TALKS];
static struct { unsigned who; float until; } g_rest[CHATTER_RESTS];
static struct { unsigned a, b; } g_pair[TALK_PAIRS_KEPT];
static int g_pairs, g_pair_next;
static float g_now, g_tick;
static df_u32 g_draw = 1u;
static int g_most = TALKS_DEFAULT;
static ChatterMods g_mods;
static const char *g_region = "";
static const char *g_title = "";
static int g_bank;
static void (*g_name)(unsigned who, int female, char *out, int cap);
static ChatterSay g_factions, g_quests;
static int (*g_pages)(const char *text, int *chars, int most);

/* ---- The records ---- */

static int record_slot(int record)
{
    int r;

    for (r = 0; r < RECORDS; r++) { if (g_records[r] == record) { return r; } }
    return -1;
}

int chatter_load(void)
{
    int r, v, n, len;

    if (g_loaded) { return 1; }
    g_text = (char *)mem_keep(TEXT_BYTES);
    if (!g_text) { return 0; }
    g_text_used = 0;
    for (r = 0; r < RECORDS; r++) {
        n = textrsc_variants(g_records[r]);
        if (n > VARIANTS_MOST) { n = VARIANTS_MOST; }
        g_count[r] = 0;
        for (v = 0; v < n; v++) {
            len = textrsc_variant(g_records[r], v, g_text + g_text_used, TEXT_BYTES - g_text_used);
            if (len < 0 || g_text_used + len + 1 >= TEXT_BYTES) { break; }
            g_start[r][v] = (short)g_text_used;
            g_text_used += len + 1;
            g_count[r]++;
        }
    }
    g_loaded = 1;
    return 1;
}

int chatter_variants(int record)
{
    int r = record_slot(record);

    return r >= 0 && g_loaded ? g_count[r] : 0;
}

static const char *variant_text(int record, int variant)
{
    int r = record_slot(record);

    if (r < 0 || !g_loaded || variant < 0 || variant >= g_count[r]) { return ""; }
    return g_text + g_start[r][variant];
}

/* ---- The two talkers ---- */

static df_u32 mix(df_u32 x) { x *= DF_HASH_MIX; return x ^ (x >> DF_HASH_SHIFT); }
int chatter_manner(unsigned who) { return (int)(mix(who) % MANNERS); }
int chatter_friends(unsigned who_a, unsigned who_b) { return mix(mix(who_a ^ who_b) + who_a + who_b) % TALK_FRIENDS_ONE_IN == 0; }

static void first_name(const ChatterTalker *t, char *out, int cap)
{
    char full[NAME_BYTES];
    int i;

    full[0] = 0;
    if (g_name) { g_name(t->who, t->female, full, (int)sizeof(full)); }
    for (i = 0; full[i] && full[i] != ' ' && i < cap - 1; i++) { out[i] = full[i]; }
    out[i] = 0;
}

/* The values a line's macros take (5.2): %n, %pcf, %1com, %reg, %lt1, and the integration's %fx1, %fx2, %nrn, %ptm; never the player's. */
typedef struct Fill { const char *n, *pcf, *com, *fx1, *fx2, *nrn, *ptm; } Fill;

static void fill(const char *raw, const Fill *f, char *out, int cap)
{
    int o = 0, k;

    while (*raw && o < cap - 1) {
        char macro[8];
        const char *value;

        if (*raw != '%') { out[o++] = *raw++; continue; }
        raw++;
        for (k = 0; ((*raw >= 'a' && *raw <= 'z') || (*raw >= '0' && *raw <= '9')) && k < (int)sizeof(macro) - 1; k++) { macro[k] = *raw++; }
        macro[k] = 0;
        value = df_eq(macro, "n") ? f->n : df_eq(macro, "pcf") ? f->pcf : df_eq(macro, "1com") ? f->com : df_eq(macro, "reg") ? g_region : df_eq(macro, "lt1") ? g_title :
                df_eq(macro, "fx1") ? f->fx1 : df_eq(macro, "fx2") ? f->fx2 : df_eq(macro, "nrn") ? f->nrn : df_eq(macro, "ptm") ? f->ptm : "";
        /* A macro with no meaning between two townspeople says nothing, as words.c does for one it does not know. */
        for (; value && *value && o < cap - 1; value++) { out[o++] = *value; }
    }
    out[o] = 0;
}

static int draw(df_u32 *state, int least, int most) { return draw_private(state, least, most); }

/* One variant of a talk's record (-1 draws one), its macros bound to speaker and listener (5.2); every choice from state, the talk's own draw. */
static int say_record(int record, int variant, const ChatterTalker *speaker, const ChatterTalker *listener, df_u32 *state, char *out, int cap)
{
    char name[NAME_BYTES], third[NAME_BYTES];
    Fill f;
    int n = chatter_variants(record), manner = speaker ? chatter_manner(speaker->who) : MANNER_PLAIN;

    out[0] = 0;
    if (n < 1) { return 0; }
    if (variant < 0) { variant = draw(state, 0, n - 1); }
    f.n = f.pcf = f.com = f.fx1 = f.fx2 = f.nrn = f.ptm = "";
    name[0] = third[0] = 0;
    if (listener) { first_name(listener, name, (int)sizeof(name)); }
    if (record >= RECORD_TALK_HAIL && record <= RECORD_TALK_HAIL + MANNER_BLUNT) {
        /* The hail's %n: the listener's first name between friends, else the speaker's manner's address word (7221..7223). */
        if (speaker && listener && chatter_friends(speaker->who, listener->who)) { f.n = name; }
        else { int a = chatter_variants(RECORD_TALK_ADDRESS + manner); f.n = variant_text(RECORD_TALK_ADDRESS + manner, a > 0 ? draw(state, 0, a - 1) : 0); }
    } else if (record == RECORD_TALK_GREET_FRIEND) {
        f.pcf = name;
    } else if (record >= RECORD_TALK_ASK && record <= RECORD_TALK_ASK + MANNER_BLUNT) {
        /* %1com after the greeting: the acknowledgement by the asker's manner (talk_macro_1com). */
        int a = chatter_variants(RECORD_TALK_REACT + manner);

        f.com = variant_text(RECORD_TALK_REACT + manner, a > 0 ? draw(state, 0, a - 1) : 0);
    } else if (record >= RECORD_GOSSIP_FIRST && record <= RECORD_GOSSIP_LAST) {
        /* The gossip's %n: a third name, from the region's names with the talk's draw (6). */
        name_seeded(g_bank, draw(state, 0, 1), (df_u32)draw(state, 0, RAND_MAX_WATCOM), third, (int)sizeof(third));
        f.n = third;
    }
    fill(variant_text(record, variant), &f, out, cap);
    return out[0] != 0;
}

int chatter_say(int record, int variant, const ChatterTalker *speaker, const ChatterTalker *listener, char *out, int cap)
{
    return say_record(record, variant, speaker, listener, &g_draw, out, cap);
}

int chatter_say_words(int record, int variant, const ChatterWords *words, df_u32 *draw, char *out, int cap)
{
    Fill f;
    int n = chatter_variants(record), i, o;

    out[0] = 0;
    if (n < 1 || !words) { return 0; }
    if (variant < 0) { variant = draw_private(draw, 0, n - 1); }
    if (variant >= n) { return 0; }
    f.pcf = f.com = "";
    f.n = words->n ? words->n : ""; f.fx1 = words->fx1 ? words->fx1 : ""; f.fx2 = words->fx2 ? words->fx2 : "";
    f.nrn = words->nrn ? words->nrn : ""; f.ptm = words->ptm ? words->ptm : "";
    fill(variant_text(record, variant), &f, out, cap);
    /* Speech, not a notice: the signature cut, the line breaks spaces, no space twice, none at the end. */
    for (i = 0; out[i]; i++) { if (out[i] == '-' && out[i + 1] == '-') { out[i] = 0; break; } }
    for (i = o = 0; out[i]; i++) {
        char c = out[i] == '\n' || out[i] == '\r' ? ' ' : out[i];

        if (c == ' ' && (o == 0 || out[o - 1] == ' ')) { continue; }
        out[o++] = c;
    }
    while (o > 0 && out[o - 1] == ' ') { o--; }
    out[o] = 0;
    return o > 0;
}

/* ---- The topics (6) ---- */

static int gossip(df_u32 *state, char *out, int cap)
{
    return say_record(draw(state, RECORD_GOSSIP_FIRST, RECORD_GOSSIP_LAST), -1, 0, 0, state, out, cap);
}

/* A topic for the teller, drawn by weight among those not told yet in the talk that have something to say; 1457 when none. Which topic, back in told. */
static void tell(Talk *t, char *out, int cap)
{
    ChatterTopic topic[TOPICS_ALL];
    int n = 0, k, tried = 0, total, roll, which;

    topic[n].weight = TOPIC_WEIGHT_FACTIONS; topic[n++].say = g_factions;
    topic[n].weight = TOPIC_WEIGHT_QUESTS; topic[n++].say = g_quests;
    topic[n].weight = TOPIC_WEIGHT_GOSSIP; topic[n++].say = gossip;
    for (k = 0; k < g_mods.extra_topics && k < CHATTER_EXTRA_TOPICS; k++) { topic[n++] = g_mods.extra_topic[k]; }
    for (;;) {
        total = 0;
        for (k = 0; k < n; k++) { if (topic[k].say && topic[k].weight && !((t->told | tried) & (1 << k))) { total += topic[k].weight; } }
        if (!total) { break; }
        /* The weights renormalise over the topics left. */
        roll = draw(&t->draw, 0, total - 1);
        for (which = 0; which < n; which++) {
            if (!topic[which].say || !topic[which].weight || ((t->told | tried) & (1 << which))) { continue; }
            if (roll < topic[which].weight) { break; }
            roll -= topic[which].weight;
        }
        if (topic[which].say(&t->draw, out, cap)) { t->told |= 1 << which; return; }
        tried |= 1 << which;
    }
    say_record(RECORD_TALK_KNOW_NONE, -1, &t->t[t->speaker], 0, &t->draw, out, cap);
}

/* ---- A talk's steps (4.3, 7.3) ---- */

static float page_time(int chars)
{
    float s = TALK_LINE_BASE + TALK_LINE_PER_CHAR * (float)chars;

    return s > TALK_LINE_MOST ? TALK_LINE_MOST : s;
}

/* The line of the talk's step, its pages and the first page's time. */
static void make_line(Talk *t)
{
    const ChatterTalker *me = &t->t[t->speaker], *other = &t->t[1 - t->speaker];
    int manner = chatter_manner(me->who), k;
    df_u32 *state = &t->draw;

    t->line[0] = 0;
    switch (t->step) {
    case TALK_STEP_HAIL: say_record(RECORD_TALK_HAIL + manner, -1, me, other, state, t->line, CHATTER_LINE); break;
    case TALK_STEP_GREET: say_record(chatter_friends(me->who, other->who) ? RECORD_TALK_GREET_FRIEND : RECORD_TALK_GREET_STRANGER, -1, me, other, state, t->line, CHATTER_LINE); break;
    case TALK_STEP_ASK: case TALK_STEP_ASK_BACK: say_record(RECORD_TALK_ASK + manner, -1, me, other, state, t->line, CHATTER_LINE); break;
    case TALK_STEP_TELL: case TALK_STEP_TELL_BACK: tell(t, t->line, CHATTER_LINE); t->teller = t->speaker; break;
    case TALK_STEP_REACT: case TALK_STEP_REACT_BACK: say_record(RECORD_TALK_REACT + manner, -1, me, other, state, t->line, CHATTER_LINE); break;
    case TALK_STEP_CLOSE:
        /* The last teller closes with 7220's ending variants (5.4): all right or okay, a shrug for the blunt. */
        {
            int pick = draw(state, 0, manner == MANNER_BLUNT ? 2 : 1);

            say_record(RECORD_TALK_CLOSE, pick == 0 ? CLOSE_ALL_RIGHT : pick == 1 ? CLOSE_OKAY : CLOSE_WHATEVER, me, other, state, t->line, CHATTER_LINE);
        }
        break;
    default: break;
    }
    t->pages = g_pages ? g_pages(t->line, t->page_chars, PAGES_MOST) : 0;
    if (t->pages < 1) { t->pages = 1; for (t->page_chars[0] = 0; t->line[t->page_chars[0]]; t->page_chars[0]++) { } }
    for (k = 0; k < t->pages; k++) { if (t->page_chars[k] < 0) { t->page_chars[k] = 0; } }
    t->page = 0;
    t->gap = 0;
    t->left = page_time(t->page_chars[0]);
}

/* The step after this one, and who says it. */
static void next_step(Talk *t)
{
    switch (t->step) {
    case TALK_STEP_HAIL: t->step = TALK_STEP_GREET; t->speaker = 1; break;
    case TALK_STEP_GREET: t->step = TALK_STEP_ASK; t->speaker = 0; break;
    case TALK_STEP_ASK: t->step = TALK_STEP_TELL; t->speaker = 1; break;
    case TALK_STEP_TELL: t->step = TALK_STEP_REACT; t->speaker = 0; break;
    case TALK_STEP_REACT: if (t->back) { t->step = TALK_STEP_ASK_BACK; t->speaker = 1; } else { t->step = TALK_STEP_CLOSE; t->speaker = t->teller; } break;
    case TALK_STEP_ASK_BACK: t->step = TALK_STEP_TELL_BACK; t->speaker = 0; break;
    case TALK_STEP_TELL_BACK: t->step = TALK_STEP_REACT_BACK; t->speaker = 1; break;
    case TALK_STEP_REACT_BACK: t->step = TALK_STEP_CLOSE; t->speaker = t->teller; break;
    case TALK_STEP_CLOSE: t->step = TALK_STEP_PART; t->left = TALK_PART; t->line[0] = 0; return;
    default: t->step = TALK_STEP_DONE; return;
    }
    make_line(t);
}

static void step_talk(Talk *t, float dt)
{
    t->left -= dt;
    while (t->used && t->left <= 0.0f && t->step != TALK_STEP_DONE) {
        if (t->step == TALK_STEP_PART) { t->step = TALK_STEP_DONE; return; }
        if (!t->gap && t->page + 1 < t->pages) { t->page++; t->left += page_time(t->page_chars[t->page]); continue; }
        if (!t->gap) { t->gap = 1; t->left += TALK_GAP; continue; }
        next_step(t);
    }
}

/* ---- Rests, pairs, the roll ---- */

static int resting(unsigned who)
{
    int i;

    for (i = 0; i < CHATTER_RESTS; i++) { if (g_rest[i].until > g_now && g_rest[i].who == who) { return 1; } }
    return 0;
}

static void rest(unsigned who)
{
    int i, slot = 0;

    for (i = 0; i < CHATTER_RESTS; i++) {
        if (g_rest[i].who == who || g_rest[i].until <= g_now) { slot = i; break; }
        if (g_rest[i].until < g_rest[slot].until) { slot = i; }
    }
    g_rest[slot].who = who; g_rest[slot].until = g_now + TALK_REST;
}

static int noted(unsigned a, unsigned b)
{
    int i;

    for (i = 0; i < g_pairs; i++) { if ((g_pair[i].a == a && g_pair[i].b == b) || (g_pair[i].a == b && g_pair[i].b == a)) { return 1; } }
    return 0;
}

int chatter_pair_ok(unsigned who_a, unsigned who_b)
{
    int chance;

    if (who_a == who_b || resting(who_a) || resting(who_b) || noted(who_a, who_b)) { return 0; }
    g_pair[g_pair_next].a = who_a; g_pair[g_pair_next].b = who_b;
    g_pair_next = (g_pair_next + 1) % TALK_PAIRS_KEPT;
    if (g_pairs < TALK_PAIRS_KEPT) { g_pairs++; }
    chance = TALK_CHANCE * g_mods.chance_percent / MODS_CHANCE_NEUTRAL;
    return draw(&g_draw, 1, PERCENT_TOP) <= chance;
}

/* ---- The street's talks ---- */

void chatter_reset(void)
{
    mem_zero(g_talk, sizeof(g_talk));
    mem_zero(g_rest, sizeof(g_rest));
    mem_zero(g_pair, sizeof(g_pair));
    g_pairs = g_pair_next = 0;
    g_now = g_tick = 0.0f;
    mem_zero(&g_mods, sizeof(g_mods));
    g_mods.chance_percent = MODS_CHANCE_NEUTRAL;
}

void chatter_set_town(const char *region, const char *title, int bank) { g_region = region ? region : ""; g_title = title ? title : ""; g_bank = bank; }
void chatter_set_names(void (*name)(unsigned who, int female, char *out, int cap)) { g_name = name; }
void chatter_set_news(ChatterSay factions, ChatterSay quests) { g_factions = factions; g_quests = quests; }
void chatter_set_pages(int (*pages)(const char *text, int *chars, int most)) { g_pages = pages; }

void chatter_set_mods(const ChatterMods *mods)
{
    if (!mods) { mem_zero(&g_mods, sizeof(g_mods)); g_mods.chance_percent = MODS_CHANCE_NEUTRAL; return; }
    g_mods = *mods;
    if (g_mods.chance_percent > MODS_CHANCE_MOST) { g_mods.chance_percent = MODS_CHANCE_MOST; }
    if (g_mods.extra_topics > CHATTER_EXTRA_TOPICS) { g_mods.extra_topics = CHATTER_EXTRA_TOPICS; }
}

const ChatterMods *chatter_mods(void) { return &g_mods; }

void chatter_set_most(int most) { g_most = most < 0 ? 0 : most > TALKS_MOST_CAP ? TALKS_MOST_CAP : most; }
int chatter_most(void) { return g_most; }

int chatter_allowed(void)
{
    int n = g_most ? g_most + g_mods.most_extra : 0;

    /* 0 is off whatever the modifiers say: the street is today's. */
    return n < 0 ? 0 : n > TALKS_MOST_CAP ? TALKS_MOST_CAP : n;
}

int chatter_running(void)
{
    int i, n = 0;

    for (i = 0; i < CHATTER_TALKS; i++) { n += g_talk[i].used; }
    return n;
}

int chatter_tick(float dt)
{
    g_tick += dt;
    if (g_tick < TALK_TICK) { return 0; }
    g_tick = 0.0f;
    return g_loaded && chatter_running() < chatter_allowed();
}

int chatter_begin(const ChatterTalker *a, const ChatterTalker *b)
{
    int slot;
    Talk *t;

    if (!g_loaded || chatter_running() >= chatter_allowed()) { return -1; }
    for (slot = 0; slot < CHATTER_TALKS && g_talk[slot].used; slot++) { }
    if (slot == CHATTER_TALKS) { return -1; }
    t = &g_talk[slot];
    mem_zero(t, sizeof(*t));
    t->used = 1;
    t->t[0] = *a; t->t[1] = *b;
    t->draw = (df_u32)draw(&g_draw, 0, RAND_MAX_WATCOM) * DF_HASH_MIX + 1u;
    t->back = draw(&t->draw, 1, PERCENT_TOP) <= TALK_BACK_CHANCE;
    t->step = TALK_STEP_HAIL;
    t->speaker = 0;
    make_line(t);
    return slot;
}

void chatter_frame(float dt)
{
    int i;

    g_now += dt;
    for (i = 0; i < CHATTER_TALKS; i++) { if (g_talk[i].used) { step_talk(&g_talk[i], dt); } }
}

int chatter_talk(int slot, ChatterTalker *a, ChatterTalker *b, int *step)
{
    if (slot < 0 || slot >= CHATTER_TALKS || !g_talk[slot].used) { return 0; }
    if (a) { *a = g_talk[slot].t[0]; }
    if (b) { *b = g_talk[slot].t[1]; }
    if (step) { *step = g_talk[slot].step; }
    return 1;
}

int chatter_line(int slot, int *speaker_pool, char *out, int cap)
{
    const Talk *t;
    int from = 0, k, n;

    if (slot < 0 || slot >= CHATTER_TALKS || !g_talk[slot].used) { return 0; }
    t = &g_talk[slot];
    if (t->gap || t->step == TALK_STEP_PART || t->step == TALK_STEP_DONE || !t->line[0]) { return 0; }
    for (k = 0; k < t->page; k++) { from += t->page_chars[k]; }
    n = t->page_chars[t->page];
    if (n > cap - 1) { n = cap - 1; }
    for (k = 0; k < n && t->line[from + k]; k++) { out[k] = t->line[from + k]; }
    out[k] = 0;
    if (speaker_pool) { *speaker_pool = t->t[t->speaker].pool; }
    return k > 0;
}

static void free_talk(int slot)
{
    rest(g_talk[slot].t[0].who);
    rest(g_talk[slot].t[1].who);
    g_talk[slot].used = 0;
}

void chatter_end(int slot)
{
    if (slot >= 0 && slot < CHATTER_TALKS && g_talk[slot].used) { free_talk(slot); }
}

int chatter_finish(int slot)
{
    if (slot < 0 || slot >= CHATTER_TALKS || !g_talk[slot].used || g_talk[slot].step != TALK_STEP_DONE) { return 0; }
    free_talk(slot);
    return 1;
}

/* This file's own tables of numbers as lists (tables/lists.h; docs/extending.md, 2): cooked into MAIN.DAT's LIST table and written back from the merged rows. */
static const ListDef g_lists_here[] = {
    { "chatter_records", g_records, 4, 1, (df_u32)sizeof(g_records) }
};
void lists_of_chatter(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
