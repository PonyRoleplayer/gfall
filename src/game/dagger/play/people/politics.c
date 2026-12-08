#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/people/guild.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/ui/words.h"
#include "game/dagger/play/state.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/tables/politicsdata.h"
#include "engine/core/mem.h"

/* See politics.h. */

#define ST (standing_state())
#define PS (politics_state())
/* Rumours are kept only in a round that writes them (the start-up rounds 1..11 do not). */
static int g_writing;
static df_u32 g_now;
/* Set through politics_start's twelve rounds, which stay FALL.EXE's whatever the region events' switch says (docs/game-events.md 6.4). */
static int g_starting;
/* The round leaves the regional events to events.c (docs/game-events.md 4). */
static int own_events(void) { return events_on() && !g_starting; }
/* The most tries at a text with a macro a rumour cannot say (a variant naming a person), and at a random faction of a kind. */
#define SAY_TRIES 8
#define RANDOM_FACTION_TRIES 4096
/* A faction's type (FACTION.TXT): 2 a group, 3 a subgroup, 7 a noble, 8 a coven, 9 a temple. */
/* The name banks a ruler's name draws from: rand() & NAME_BANK_MASK, one of eight. */
#define NAME_BANK_MASK 7
#define TYPE_GROUP 2
#define TYPE_SUBGROUP 3
#define TYPE_NOBLE 7
#define TYPE_COVEN 8
#define TYPE_TEMPLE 9
#define TYPE_INDIVIDUAL 4
/* A faction with this flag keeps its ruler (func_00019676.c: flags & 16). */
#define FACTION_KEEPS_RULER 16
#define POWER_MOST 100
#define POWER_FLOOR GSI(POWER_FLOOR)
/* region_update_prices' region count and a price roll's top. */
#define ROLL_TOP 100

static int total(void) { return faction_total(); }
static const FactionDef *def(int i) { return i >= 0 ? faction_def(i) : 0; }
static int region_of(int i) { const FactionDef *d = def(i); return d ? d->region : -1; }
static int is_noble(int i) { const FactionDef *d = def(i); return d && d->type == TYPE_NOBLE && d->region >= 0; }
static int is_party(int i) { const FactionDef *d = def(i); return d && (d->type == TYPE_GROUP || d->type == TYPE_SUBGROUP || d->type == TYPE_NOBLE); }
static int rolled(int low, int high) { return random_range(low, high); }

static int power(int i) { return i >= 0 ? ST->power[i] : 0; }
/* faction_add_power: at most 100, and a result under 0 becomes 1. */
static void add_power(int i, int amount)
{
    if (i < 0) { return; }
    ST->power[i] = (short)(ST->power[i] + amount);
    if (ST->power[i] > POWER_MOST) { ST->power[i] = POWER_MOST; }
    else if (ST->power[i] < 0) { ST->power[i] = POWER_FLOOR; }
}
/* The direct losses of a round (power-- and the battle's): the original lets them go under 0; here they stop at the floor. */
static void lose_power(int i, int amount)
{
    if (i < 0) { return; }
    ST->power[i] = (short)(ST->power[i] - amount);
    if (ST->power[i] < POWER_FLOOR) { ST->power[i] = POWER_FLOOR; }
}

static int has_ally(int f, int other)
{
    int j;

    if (f < 0 || other < 0) { return 0; }
    for (j = 0; j < FACTION_LINKS; j++) { if (ST->ally[f][j] == other) { return 1; } }
    return 0;
}
static int has_enemy(int f, int other)
{
    int j;

    if (f < 0 || other < 0) { return 0; }
    for (j = 0; j < FACTION_LINKS; j++) { if (ST->enemy[f][j] == other) { return 1; } }
    return 0;
}
static int any_has_enemy(int f, int other) { int j, n = 0; for (j = 0; j < FACTION_LINKS; j++) { n |= has_enemy(ST->ally[f][j], other); } return n; }

/* faction_shared_relations: 3 for each pair of an ally of the one that is an ally of an ally of the other, and each pair of enemies likewise. (The original returned a scratch word, not this.) */
static int shared(int f, int o)
{
    int i, j, n = 0;

    for (i = 0; i < FACTION_LINKS; i++) { for (j = 0; j < FACTION_LINKS; j++) { if (has_ally(ST->ally[f][i], ST->ally[o][j])) { n += 3; } } }
    for (i = 0; i < FACTION_LINKS; i++) { for (j = 0; j < FACTION_LINKS; j++) { if (has_enemy(ST->enemy[f][i], ST->enemy[o][j])) { n += 3; } } }
    return n;
}

static int parent_of(int i) { const FactionDef *d = def(i); return d && d->parent ? faction_index(d->parent) : -1; }
static int in_subtree(int root, int i)
{
    int guard;

    for (guard = 0; i >= 0 && guard < total(); guard++) { if (i == root) { return 1; } i = parent_of(i); }
    return 0;
}

/* faction_tree_relation: 3 when o is under f, 2 when they share a parent, 1 when o is over f, else 0. (The original's 3 could never be returned: it searched o's own subtree for o.) */
static int tree_relation(int f, int o)
{
    if (o != f && in_subtree(f, o)) { return 3; }
    if (parent_of(f) >= 0 && parent_of(o) == parent_of(f)) { return 2; }
    if (f != o && in_subtree(o, f)) { return 1; }
    return 0;
}

/*
 * Everything under each faction, listed once from the table (ours, for speed: the tree is FACTION.TXT's and does not change). g_under[g_under_first[f] ..
 * g_under_first[f + 1]) are the factions with f above them, every i but f itself that in_subtree(f, i) holds for. max_child_power asked in_subtree of every
 * faction for every party of a round, a walk up the tree each: 55,000 walks a round, 0.46 ms on the host, some 25 to 45 ms of the 233 in one frame every
 * POLITICS_PERIOD and twelve times over under a new game's loading screen. UNDER_MOST entries hold a tree UNDER_DEPTH deep on average; a table past that
 * (none is) leaves the lists unmade and the walks as they were.
 */
#define UNDER_DEPTH 8
#define UNDER_MOST (FACTIONS_MAX * UNDER_DEPTH)
static short g_under[UNDER_MOST];
static int g_under_first[FACTIONS_MAX + 1];
/* The table's size the lists were made for (-1 not yet), as regions_know keys its own, and whether that table fitted them. */
static int g_under_for = -1;
static int g_under_made;

/* f's place in the walk up from i, each faction once: a ring in the tree (FACTION.TXT has none) ends the walk where it closes, as in_subtree's guard does. */
static void under_know(void)
{
    static short seen[FACTIONS_MAX];
    int n, i, a, pass, at;

    n = total();
    if (g_under_for == n) { return; }
    g_under_for = n; g_under_made = 0;
    if (n > FACTIONS_MAX) { return; }
    /* Counted, laid out, then filled: the same walk each pass. */
    for (pass = 0; pass < 2; pass++) {
        if (pass == 0) { for (a = 0; a <= n; a++) { g_under_first[a] = 0; } }
        for (a = 0; a < n; a++) { seen[a] = -1; }
        for (i = 0; i < n; i++) {
            seen[i] = (short)i;
            for (a = parent_of(i); a >= 0 && a < n && seen[a] != (short)i; a = parent_of(a)) {
                seen[a] = (short)i;
                if (pass == 0) { g_under_first[a + 1]++; }
                else { g_under[g_under_first[a]++] = (short)i; }
            }
        }
        if (pass == 0) {
            for (at = 0, a = 0; a < n; a++) { int count = g_under_first[a + 1]; g_under_first[a + 1] = at; at += count; }
            if (at > UNDER_MOST) { return; }
            /* g_under_first[a + 1] is where a's list starts; the fill moves it to its end, which is a + 1's start. */
            for (a = 0; a < n; a++) { g_under_first[a] = g_under_first[a + 1]; }
        }
    }
    /* The fill left each start at its list's end: back by a place, the first at nothing. */
    for (a = n; a > 0; a--) { g_under_first[a] = g_under_first[a - 1]; }
    g_under_first[0] = 0;
    g_under_made = 1;
}

/* faction_max_child_power: the highest power among everything under f. */
static int max_child_power(int f)
{
    int i, best = 0;

    under_know();
    if (!g_under_made || f < 0 || f >= g_under_for) {
        for (i = 0; i < total(); i++) { if (i != f && in_subtree(f, i) && power(i) > best) { best = power(i); } }
        return best;
    }
    for (i = g_under_first[f]; i < g_under_first[f + 1]; i++) { if (power(g_under[i]) > best) { best = power(g_under[i]); } }
    return best;
}

int regions_border(int a, int b)
{
    int i, v;

    if (a < 0 || a >= REGIONS || b < 0 || b >= REGIONS) { return 0; }
    for (i = 0; i < REGION_NEIGHBOURS; i++) {
        v = g_region_neighbours[a][i];
        if (v == REGION_NEIGHBOUR_END) { return 0; }
        if (v == b) {
            if (b != 0) { return 1; }
            /* A 0 is padding unless region 0 lists a back. */
            for (i = 0; i < REGION_NEIGHBOURS && g_region_neighbours[0][i] != REGION_NEIGHBOUR_END; i++) { if (g_region_neighbours[0][i] == a) { return 1; } }
            return 0;
        }
    }
    return 0;
}
static int borders(int f, int o) { return region_of(f) >= 0 && region_of(o) >= 0 && regions_border(region_of(f), region_of(o)); }

/* ---- Region flags ---- */

void region_flag_clear(int region, int flag)
{
    if (region < 0 || region >= REGIONS || flag < 0 || flag >= POLITICS_FLAGS) { return; }
    PS->flags[region][flag] = 0;
    PS->groups[region][g_flag_group[flag]] = 0;
}

void region_flag_set(int region, int flag)
{
    int i;

    if (region < 0 || region >= REGIONS || flag < 0 || flag >= POLITICS_FLAGS) { return; }
    if (PS->groups[region][g_flag_group[flag]]) {
        for (i = 0; i < POLITICS_FLAGS; i++) { if (g_flag_group[i] == g_flag_group[flag]) { PS->flags[region][i] = 0; } }
    }
    PS->flags[region][flag] = 1;
    PS->groups[region][g_flag_group[flag]] = 1;
    (void)rolled(g_flag_duration[flag][0], g_flag_duration[flag][1]);
}

int region_flag(int region, int flag) { return region >= 0 && region < REGIONS && flag >= 0 && flag < POLITICS_FLAGS && PS->flags[region][flag]; }

/* ---- Rumours ---- */

/* faction_player_related: the faction is one of the player's memberships, or an ally or enemy of it. */
static int player_related(int f)
{
    int k;

    if (f < 0) { return 0; }
    for (k = 0; k < MEMBERSHIPS; k++) {
        int m;

        if (!guilds_state()->m[k].used) { continue; }
        m = faction_index(guilds_state()->m[k].faction);
        if (m == f || has_ally(m, f) || has_enemy(m, f)) { return 1; }
    }
    return 0;
}

static const char *name_of(int i) { const FactionDef *d = def(i); return d ? d->name : ""; }

/* %fl1 (the ruler named from a 16-bit seed): a noble whose first child is an individual (type 4) is that person; else a name of one of the eight banks and a sex taken from the seed (the original
 * seeds its generator with the word and draws them: the draw is ours). seed 0 is the faction's own word's low half, 1 its high half (the old ruler). */
static void ruler_name(int f, int old, char *out, int cap)
{
    int r = region_of(f), i;
    df_u32 s;

    out[0] = 0;
    if (f < 0 || r < 0) { return; }
    for (i = 0; !old && i < total(); i++) {
        const FactionDef *d = def(i);
        if (d->parent == def(f)->id && d->type == TYPE_INDIVIDUAL) { df_copy(out, d->name, cap); return; }
    }
    s = old ? PS->seed[f] >> 16 : PS->seed[f] & 0xFFFFu;
    /* macro_fl1 / macro_ol1: srand(the half), then name_generate(rand() & 7, rand() & 1), as FALL.EXE draws them. */
    {
        df_u32 keep = game_state()->random;
        int bank, female;

        random_seed(s);
        bank = random_range(0,RAND_MAX_WATCOM) & NAME_BANK_MASK;
        female = random_range(0,RAND_MAX_WATCOM) & 1;
        name_generate(bank, female, out, cap);
        random_seed(keep);
    }
}

/* ruler_titles (FALL.EXE): from a number 1..12, King and Queen, Duke and Duchess, Marquis and Marquise, Count and Countess, Baron and Baroness, Lord and Lady: odd is a man, even a woman.
 * The simulated news uses the region number to pick a title (region % 12 + 1). */
#define RULER_TITLES 12
#define RULER_FATES 6

/* The general gossip (1450..1456) names no faction, which the original's test for "player related" refuses, so it never wrote any: here it is written at the end of a round (a deliberate addition). */
static int g_free_gossip;

/* Whether a region has a name to say (%reg): its province faction's. The eighteen with none are the map's unused regions (Glenpoint Foothills, Bantha, the coasts). */
static int region_named(int region)
{
    const Faction *province = faction_province_of(region);

    return province && province->name[0];
}

/*
 * rumor_add_faction's region for a rumour that names none, nor any faction with one: FALL.EXE rolls any of the 62 (rand_range(0, 61)) and says it from its own list of region
 * names, the unused regions' placeholders among them. Ours says a region by its province, so the roll is among the regions that have one, in one draw as before. Only the general
 * gossip, our addition, comes here; until 2026-12-03 it rolled any of the 62, and some three rumours in ten read "in , the".
 */
static int rumour_region(void)
{
    int region, named = 0, k;

    for (region = 0; region < REGIONS; region++) { named += region_named(region); }
    if (!named) { return rolled(0, REGIONS - 1); }
    k = rolled(0, named - 1);
    for (region = 0; region < REGIONS; region++) {
        if (region_named(region) && k-- == 0) { return region; }
    }
    return 0;
}

static void rumour_add(int f1, int f2, int kind, int region, int text)
{
    NewsRumour *r;
    Words w;
    char said[RUMOUR_TEXT], ruler[40], old_ruler[40], temple[FACTION_NAME];
    const Faction *province;
    int i, tries, slot, noble, said_ok;

    if (!g_writing) { return; }
    if ((kind == NEWS_GOSSIP || kind == NEWS_RULER_GOSSIP) && !g_free_gossip && !player_related(f1) && !player_related(f2)) { return; }
    if (region < 0 && f1 >= 0) { region = region_of(f1); }
    if (region < 0 && f2 >= 0) { region = region_of(f2); }
    if (region < 0) { region = rumour_region(); }
    mem_zero(&w, sizeof(w));
    w.faction1 = name_of(f1); w.faction2 = name_of(f2);
    province = faction_province_of(region);
    w.region = province ? province->name : "";
    noble = f1 >= 0 && is_noble(f1) ? f1 : politics_ruler(region);
    ruler_name(noble, 0, ruler, sizeof(ruler)); w.ruler = ruler;
    {
        static const char *const fates[RULER_FATES] = { "died of heart failure", "struck his head", "died of the plague", "stepped down", "was overthrown", "was murdered in his bed" };
        int number = region % RULER_TITLES;

        ruler_name(noble, 1, old_ruler, sizeof(old_ruler)); w.ruler_old = old_ruler;
        w.title = name_ruler_title(number + 1); w.pronoun = number & 1 ? "her" : "his";
        /* %olf: ruler_fates[rand_range(0, 5)] under srand(seed & 0xFFFF). */
        {
            df_u32 keep = game_state()->random;

            random_seed(PS->seed[noble >= 0 ? noble : 0] & 0xFFFFu);
            w.fate = fates[random_range(0,RULER_FATES-1)];
            random_seed(keep);
        }
    }
    temple[0] = 0;
    if (PS->persecuted[region] > 0) { const FactionDef *t = def(faction_index(PS->persecuted[region])); if (t) { for (i = 0; i < FACTION_NAME - 1 && t->name[i]; i++) { temple[i] = t->name[i]; } temple[i] = 0; } }
    w.temple = temple;
    words_use(&w);
    said_ok = 0;
    for (tries = 0; tries < SAY_TRIES && !said_ok; tries++) { said_ok = words_say_plain(text, said, (int)sizeof(said)) > 0; }


    /* The expansion's macros live on this frame: nothing may keep pointing at them. */
    words_use(0);
    if (!said_ok) { return; }
    slot = -1;
    for (i = 0; i < RUMOURS_MOST; i++) {
        if (!PS->rumour[i].used) { slot = i; break; }
        if (slot < 0 || PS->rumour[i].expires < PS->rumour[slot].expires) { slot = i; }
    }
    r = &PS->rumour[slot];
    mem_zero(r, sizeof(*r));
    r->used = 1; r->faction1 = (short)(f1 >= 0 ? def(f1)->id : 0); r->faction2 = (short)(f2 >= 0 ? def(f2)->id : 0); r->kind = (short)kind; r->region = (unsigned char)region;
    r->flags = (unsigned char)(kind == NEWS_PLAGUE || kind == NEWS_FAMINE || kind == NEWS_WITCHES || kind == NEWS_TEMPLE || kind == NEWS_ALLIANCE || kind == NEWS_ENEMIES || kind == NEWS_WAR_STATE ? NEWSFLAG_REGIONAL : NEWSFLAG_FACTION);
    r->expires = g_now + RUMOUR_LIFE;
    for (i = 0; said[i] && i < RUMOUR_TEXT - 1; i++) { r->text[i] = said[i]; }
}

/* An event's regional rumour (war, plague, famine, witches, a persecuted temple): its kind is the first flag of its group (NEWS_WAR_STATE, 28, is the war's group too). */
static int event_rumour(const NewsRumour *r)
{
    return r->kind == NEWS_WAR || r->kind == NEWS_WAR_STATE || r->kind == NEWS_PLAGUE || r->kind == NEWS_FAMINE || r->kind == NEWS_WITCHES || r->kind == NEWS_TEMPLE;
}

/* rumor_file_purge: a faction's rumours stay while they last, every regional one goes. Under the region events an event's own stays while its flags are set: events.c drops it when the event
 * clears (docs/game-events.md 9). */
static void purge(void)
{
    int i;

    for (i = 0; i < RUMOURS_MOST; i++) {
        NewsRumour *r = &PS->rumour[i];

        if (!r->used) { continue; }
        if (own_events() && event_rumour(r) && r->region < REGIONS && PS->groups[r->region][g_flag_group[r->kind]]) { continue; }
        if ((r->flags & NEWSFLAG_REGIONAL) || !(r->flags & NEWSFLAG_FACTION) || r->expires <= g_now) { r->used = 0; }
    }
}

int politics_rumours(void) { int i, n = 0; for (i = 0; i < RUMOURS_MOST; i++) { n += PS->rumour[i].used; } return n; }

int politics_region_temple(int region)
{
    if (region == GOD_REGION_DAGGERFALL) { return GOD_TEMPLE_KYNARETH; }
    return region >= 0 && region < (int)(sizeof(g_temple_by_region) / sizeof(g_temple_by_region[0])) ? g_temple_by_region[region] : 0;
}

#define GOSSIP_SUBJECT "The "
#define GOSSIP_SUBJECT_LENGTH ((int)sizeof(GOSSIP_SUBJECT) - 1)
/* The general gossip said now (9): the region's name for %reg, and for %lt1 the region's simulated ruler's title as a subject ("The Duke": its one use opens a sentence). A variant
 * with %n names no one here and is passed over (words_say_plain). */
static int gossip(char *out, int cap)
{
    Words w;
    const Faction *province;
    char title[FACTION_NAME];
    int region = game_state()->region, tries, said = 0;

    mem_zero(&w, sizeof(w));
    province = faction_province_of(region);
    w.region = province ? province->name : "";
    politics_ruler_subject(region, title, (int)sizeof(title));
    w.title = title;
    words_use(&w);
    for (tries = 0; tries < SAY_TRIES && !said; tries++) { said = words_say_plain(rolled(TEXT_GOSSIP_FIRST, TEXT_GOSSIP_LAST), out, cap) > 0; }
    words_use(0);
    return said;
}

const char *politics_ruler_faction_name(int region) { return name_of(politics_ruler(region)); }

void politics_ruler_name(int region, char *out, int cap) { ruler_name(politics_ruler(region), 0, out, cap); }

const char *politics_persecuted_name(int region)
{
    if (region < 0 || region >= REGIONS || PS->persecuted[region] <= 0) { return ""; }
    return name_of(faction_index(PS->persecuted[region]));
}

void politics_ruler_subject(int region, char *out, int cap)
{
    df_copy(out, GOSSIP_SUBJECT, cap);
    if (cap > GOSSIP_SUBJECT_LENGTH) { df_copy(out + GOSSIP_SUBJECT_LENGTH, name_ruler_title(region % RULER_TITLES + 1), cap - GOSSIP_SUBJECT_LENGTH); }
}

int politics_news(char *out, int cap)
{
    int i, n, pick, ok[RUMOURS_MOST];

    n = 0;
    for (i = 0; i < RUMOURS_MOST; i++) {
        const NewsRumour *r = &PS->rumour[i];
        int roll = rolled(1, ROLL_TOP);

        ok[i] = 0;
        if (!r->used || !(r->flags & NEWSFLAG_FACTION) || r->expires <= game_state()->minutes) { continue; }
        /* Under the region events the round's written gossip is not told: it is said fresh below. */
        if (own_events() && r->kind == NEWS_GOSSIP && !r->faction1 && !r->faction2) { continue; }
        /* A faction rumour whose faction asks for hush passes only on a high roll (rumor_is_eligible). */
        if (r->faction1 && (faction_def(faction_index(r->faction1))->flags & NEWSFLAG_HUSH) && roll <= RUMOUR_HUSH_ROLL) { continue; }
        ok[i] = 1; n++;
    }
    if (own_events() && (!n || rolled(1, EVENTS_GOSSIP_ONE_IN) == 1) && gossip(out, cap)) { return 1; }
    if (!n) { return 0; }
    pick = rolled(0, n - 1);
    for (i = 0; i < RUMOURS_MOST; i++) {
        if (ok[i] && pick-- == 0) { df_copy(out, PS->rumour[i].text, cap); return 1; }
    }
    return 0;
}

int politics_board(int region, char *out, int cap)
{
    int i, used;

    used = 0; out[0] = 0;
    for (i = 0; i < RUMOURS_MOST; i++) {
        const NewsRumour *r = &PS->rumour[i];
        int k;

        if (!r->used || !(r->flags & NEWSFLAG_REGIONAL) || r->region != region) { continue; }
        for (k = 0; r->text[k] && used < cap - 2; k++) { out[used++] = r->text[k]; }
        out[used++] = '\n';
    }
    out[used] = 0;
    return used;
}

/* ---- The round ---- */

static int random_party(void)
{
    int tries, i;

    for (tries = 0; tries < RANDOM_FACTION_TRIES; tries++) { i = rolled(0, total() - 1); if (is_party(i)) { return i; } }
    return -1;
}

static void make_alliance(int f, int slot, int o)
{
    int k;

    ST->ally[f][slot] = (short)o;
    for (k = 0; k < FACTION_LINKS; k++) { if (ST->ally[o][k] < 0) { ST->ally[o][k] = (short)f; return; } }
}
static void make_enemies(int f, int slot, int o)
{
    int k;

    ST->enemy[f][slot] = (short)o;
    for (k = 0; k < FACTION_LINKS; k++) { if (ST->enemy[o][k] < 0) { ST->enemy[o][k] = (short)f; return; } }
}
static void drop_link(short *list, int other) { int k; for (k = 0; k < FACTION_LINKS; k++) { if (list[k] == other) { list[k] = -1; } } }
static void break_alliance(int f, int slot) { int o = ST->ally[f][slot]; ST->ally[f][slot] = -1; if (o >= 0) { drop_link(ST->ally[o], f); } }
static void make_peace(int f, int slot) { int o = ST->enemy[f][slot]; ST->enemy[f][slot] = -1; if (o >= 0) { drop_link(ST->enemy[o], f); } }

/* region_reset_war: a noble's region has no war flag and no group. */
static void reset_war(int f)
{
    int r, k;

    if (!is_noble(f)) { return; }
    r = region_of(f);
    PS->groups[r][GROUP_WAR] = 0;
    for (k = REGION_WAR_BEGINNING; k <= REGION_WAR_LOST; k++) { PS->flags[r][k] = 0; }
}

static int can_war(int f, int o) { return o >= 0 && is_noble(f) && is_noble(o) && has_enemy(f, o) && borders(f, o); }

static int sum_allies(int f) { int j, n = 0; for (j = 0; j < FACTION_LINKS; j++) { n += power(ST->ally[f][j]); } return n; }

/* The war between two bordering nobles who are each other's enemies (the original read the region's flags of any faction: only a noble has a region). */
static void war(int f, int e)
{
    int rf = region_of(f), re = region_of(e), strength, enemy_strength;

    if (PS->flags[rf][REGION_WAR_WON] || PS->flags[rf][REGION_WAR_LOST]) {
        reset_war(f); reset_war(e);
        drop_link(ST->enemy[f], e); drop_link(ST->enemy[e], f);
    } else if (PS->flags[rf][REGION_WAR_BEGINNING]) {
        rumour_add(f, e, NEWS_WAR, rf, TEXT_NEWS_WAR);
        rumour_add(e, f, NEWS_WAR, re, TEXT_NEWS_WAR);
        region_flag_set(rf, REGION_WAR_ONGOING); region_flag_set(re, REGION_WAR_ONGOING);
    } else if (PS->flags[rf][REGION_WAR_ONGOING]) {
        if (rolled(1, ROLL_TOP) <= 5) {
            region_flag_clear(rf, REGION_WAR_ONGOING); region_flag_clear(re, REGION_WAR_ONGOING);
            return;
        }
        strength = sum_allies(f) / 5 + power(f);
        enemy_strength = sum_allies(e) / 5 + power(e);
        /* A battle costs each side 1 to a tenth of its strength (the original could draw from 1 to 0). */
        lose_power(f, rolled(1, strength / 10 > 1 ? strength / 10 : 1));
        lose_power(e, rolled(1, enemy_strength / 10 > 1 ? enemy_strength / 10 : 1));
        if (strength < enemy_strength) {
            if (enemy_strength - strength > strength) {
                rumour_add(e, f, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_WON);
                add_power(e, power(f) / 2);
                region_flag_set(re, REGION_WAR_WON); region_flag_set(rf, REGION_WAR_LOST);
            } else { rumour_add(f, e, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_GOSSIP); }
        } else if (strength - enemy_strength > enemy_strength) {
            rumour_add(f, e, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_WON);
            add_power(f, power(e) / 2);
            region_flag_set(re, REGION_WAR_LOST); region_flag_set(rf, REGION_WAR_WON);
        } else { rumour_add(f, e, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_GOSSIP); }
    }
}

/* One regional event of a noble's region: its famine and plague (flags 7..9 and 4..6), persecution, crime wave and witch burnings. */
static void events(int f)
{
    int r = region_of(f), allies, other, temple, j;
    const FactionDef *d;

    allies = sum_allies(f) / 10;
    if (PS->flags[r][REGION_FAMINE_ENDING]) { region_flag_clear(r, REGION_FAMINE_ENDING); }
    else if (PS->flags[r][REGION_FAMINE_ONGOING]) {
        if (rolled(0, ROLL_TOP) < allies + PS->factor[f] / 5 + power(f) / 5) { rumour_add(f, -1, NEWS_FAMINE, r, TEXT_NEWS_FAMINE); region_flag_set(r, REGION_FAMINE_ENDING); }
    } else if (PS->flags[r][REGION_FAMINE_BEGINNING]) { rumour_add(f, -1, NEWS_FAMINE, r, TEXT_NEWS_FAMINE); region_flag_set(r, REGION_FAMINE_ONGOING); }
    else if (rolled(1, ROLL_TOP) <= 2 && rolled(0, ROLL_TOP) > PS->factor[f] + allies) { rumour_add(f, -1, NEWS_FAMINE, r, TEXT_NEWS_FAMINE); region_flag_set(r, REGION_FAMINE_BEGINNING); }
    temple = g_temple_by_region[r] ? faction_index(g_temple_by_region[r]) : -1;
    d = def(temple);
    if (d && d->type != TYPE_TEMPLE) { temple = -1; }
    if (PS->flags[r][REGION_PLAGUE_ENDING]) { region_flag_clear(r, REGION_PLAGUE_ENDING); }
    else if (PS->flags[r][REGION_PLAGUE_ONGOING]) {
        lose_power(temple, 1); lose_power(f, 1);
        if (rolled(0, ROLL_TOP) < allies + PS->factor[f] / 5 + power(f) / 5) { rumour_add(f, -1, NEWS_PLAGUE, r, TEXT_NEWS_PLAGUE); region_flag_set(r, REGION_PLAGUE_ENDING); }
    } else if (PS->flags[r][REGION_PLAGUE_BEGINNING]) { lose_power(temple, 1); lose_power(f, 1); rumour_add(f, -1, NEWS_PLAGUE, r, TEXT_NEWS_PLAGUE); region_flag_set(r, REGION_PLAGUE_ONGOING); }
    else if (rolled(1, ROLL_TOP) <= 2 && rolled(0, ROLL_TOP) > PS->factor[f] + allies) { lose_power(temple, 1); lose_power(f, 1); rumour_add(f, -1, NEWS_PLAGUE, r, TEXT_NEWS_PLAGUE); region_flag_set(r, REGION_PLAGUE_BEGINNING); }
    if (temple >= 0) {
        if (PS->flags[r][REGION_TEMPLE_PERSECUTED]) { lose_power(temple, 1); }
        if (rolled(0, ROLL_TOP) < (power(temple) - power(f) + 5) / 5 && power(temple) < power(f) * 2) {
            /* The temple that out-powered the noble is the one outlawed (the original overwrote it with a random god). */
            PS->persecuted[r] = def(temple)->id;
            rumour_add(f, -1, NEWS_TEMPLE, r, TEXT_NEWS_TEMPLE);
            region_flag_set(r, REGION_TEMPLE_PERSECUTED);
            lose_power(temple, 1);
        } else { region_flag_clear(r, REGION_TEMPLE_PERSECUTED); }
    } else { region_flag_clear(r, REGION_TEMPLE_PERSECUTED); }
    if (PS->flags[r][REGION_CRIME_WAVE]) { lose_power(f, 1); }
    j = (power(faction_index(FACTION_THIEVES_GUILD)) + power(faction_index(FACTION_DARK_BROTHERHOOD))) / 2;
    if (rolled(0, ROLL_TOP) < (j - power(f) + 5) / 5) { rumour_add(-1, -1, NEWS_CRIME, r, TEXT_NEWS_CRIME); region_flag_set(r, REGION_CRIME_WAVE); lose_power(f, 1); }
    else { region_flag_clear(r, REGION_CRIME_WAVE); }
    /* The region's coven, the first in the table's order: kept with the rulers (regions_know), not looked for through the 366 factions for each region of a round. */
    other = politics_coven(r);
    if (PS->flags[r][REGION_WITCH_BURNINGS]) { add_power(other, -1); }
    if (other >= 0 && rolled(0, ROLL_TOP) < (power(other) - power(f) + 5) / 5) { rumour_add(f, -1, NEWS_WITCHES, r, TEXT_NEWS_WITCHES); region_flag_set(r, REGION_WITCH_BURNINGS); lose_power(other, 1); }
    else { region_flag_clear(r, REGION_WITCH_BURNINGS); }
}

void politics_round(df_u32 now, int write)
{
    int f, j, o, roll, bonus, count, tally;

    g_now = now; g_writing = write;
    PS->now_last = now;
    if (write) { purge(); }
    for (f = 0; f < total(); f++) {
        if (!is_party(f)) { continue; }
        /* A. Drift. */
        roll = rolled(0, ROLL_TOP);
        if (PS->factor[f] + sum_allies(f) / 10 - (power(ST->enemy[f][0]) + power(ST->enemy[f][1]) + power(ST->enemy[f][2])) / 10 + (parent_of(f) >= 0 ? power(parent_of(f)) / 10 : 0) > roll) { add_power(f, 1); }
        else { add_power(f, -1); }
        if (power(f) < max_child_power(f)) { add_power(f, 1); }
        bonus = power(f) / 5;
        /* B. Between factions. War declared becomes war ongoing, directly (not under the region events: their clock moves a war on). */
        if (!own_events() && is_noble(f) && PS->flags[region_of(f)][REGION_WAR_BEGINNING]) { PS->flags[region_of(f)][REGION_WAR_BEGINNING] = 0; PS->flags[region_of(f)][REGION_WAR_ONGOING] = 1; }
        for (j = 0; j < FACTION_LINKS; j++) {
            o = ST->ally[f][j];
            if (o >= 0 && (shared(f, o) + PS->factor[f] + bonus) / 5 + 70 < rolled(0, ROLL_TOP)) { break_alliance(f, j); }
        }
        for (j = 0; j < FACTION_LINKS; j++) {
            o = ST->enemy[f][j];
            if (o >= 0 && !borders(f, o) && (shared(f, o) + PS->factor[f] + bonus) / 5 < rolled(0, ROLL_TOP)) { make_peace(f, j); }
        }
        for (j = 0; j < FACTION_LINKS; j++) {
            if (ST->ally[f][j] >= 0) { continue; }
            o = random_party();
            if (o < 0 || o == f || has_ally(f, o) || has_enemy(f, o) || any_has_enemy(f, o)) { continue; }
            { int k, skip = 0; for (k = 0; k < FACTION_LINKS; k++) { skip |= has_ally(ST->enemy[f][k], o); } if (skip || tree_relation(f, o)) { continue; } }
            if ((shared(f, o) + PS->factor[f] + bonus) / 5 <= rolled(0, ROLL_TOP)) { break; }
            if (is_noble(f)) { rumour_add(f, o, NEWS_ALLIANCE, region_of(f), TEXT_NEWS_ALLIANCE); }
            if (is_noble(o)) { rumour_add(o, f, NEWS_ALLIANCE, region_of(o), TEXT_NEWS_ALLIANCE); }
            make_alliance(f, j, o);
            break;
        }
        for (j = 0; !own_events() && j < FACTION_LINKS; j++) { if (can_war(f, ST->enemy[f][j])) { war(f, ST->enemy[f][j]); break; } }
        for (j = 0; j < FACTION_LINKS; j++) {
            int relation, k, skip;

            if (ST->enemy[f][j] >= 0) { continue; }
            o = random_party();
            if (o < 0 || o == f || has_ally(f, o) || has_enemy(f, o)) { continue; }
            skip = 0;
            for (k = 0; k < FACTION_LINKS; k++) { skip |= has_enemy(ST->enemy[f][k], o) | has_ally(ST->ally[f][k], o); }
            if (skip) { continue; }
            relation = tree_relation(f, o);
            if (relation == 1 || relation == 3) { continue; }
            if ((shared(f, o) + PS->factor[f] + bonus) / 5 + (relation == 2 ? 10 : 0) + 70 >= rolled(0, ROLL_TOP)) { break; }
            if (is_noble(f)) { rumour_add(f, o, NEWS_ENEMIES, region_of(f), TEXT_NEWS_ENEMIES); }
            if (is_noble(o)) { rumour_add(o, f, NEWS_ENEMIES, region_of(o), TEXT_NEWS_ENEMIES); }
            make_enemies(f, j, o);
            if (own_events() && is_noble(f) && is_noble(o) && borders(f, o)) {
                /* Under the region events the war is theirs, begun only between two regions at peace and resting (events_war_declared writes these same rumours). */
                (void)events_war_declared(region_of(f), region_of(o));
            } else if (is_noble(f) && is_noble(o) && borders(f, o)) {
                rumour_add(f, o, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_GOSSIP);
                rumour_add(f, o, NEWS_WAR_STATE, region_of(f), TEXT_NEWS_WAR);
                rumour_add(o, f, NEWS_WAR_STATE, region_of(o), TEXT_NEWS_WAR);
                region_flag_set(region_of(f), REGION_WAR_BEGINNING); region_flag_set(region_of(o), REGION_WAR_BEGINNING);
            }
            break;
        }
        /* C. A new ruler. */
        if (!(def(f)->flags & FACTION_KEEPS_RULER) && rolled(0, ROLL_TOP) > PS->factor[f] / 3 + 70) {
            if (is_noble(f)) { rumour_add(f, -1, NEWS_NEW_RULER, region_of(f), TEXT_NEWS_NEW_RULER); }
            PS->factor[f] = (unsigned char)(rolled(0, 50) + 20);
            PS->seed[f] = (PS->seed[f] << 16) | (df_u32)rolled(0, 32767);
            rumour_add(f, -1, NEWS_RULER_GOSSIP, 0, TEXT_NEWS_RULER_GOSSIP);
        }
        /* D. The region's events (nobles only); under the region events, their month's roll instead. */
        if (is_noble(f) && !own_events()) { events(f); }
    }
    /* E. The Thieves and the Brotherhood by the crime waves, the Merchants by prices and by war and famine. */
    count = 0; for (j = 0; j < REGIONS; j++) { count += PS->flags[j][REGION_CRIME_WAVE]; }
    add_power(faction_index(FACTION_THIEVES_GUILD), count - 1); add_power(faction_index(FACTION_DARK_BROTHERHOOD), count - 1);
    count = 0; for (j = 0; j < REGIONS; j++) { count += PS->flags[j][REGION_PRICES_HIGH]; }
    if (count >= 3) { add_power(faction_index(FACTION_MERCHANTS), 1); }
    count = 0; for (j = 0; j < REGIONS; j++) { count += PS->flags[j][REGION_PRICES_LOW]; }
    if (count >= 3) { add_power(faction_index(FACTION_MERCHANTS), -1); }
    tally = 0; for (j = 0; j < REGIONS; j++) { tally += PS->groups[j][GROUP_FAMINE]; }
    if (tally >= 3) { add_power(faction_index(FACTION_MERCHANTS), -1); }
    tally = 0; for (j = 0; j < REGIONS; j++) { tally += PS->groups[j][GROUP_WAR]; }
    if (tally >= 3) { add_power(faction_index(FACTION_MERCHANTS), 1); }
    /* The general gossip: one of each of the seven texts, in no faction's name. */
    g_free_gossip = 1;
    for (j = TEXT_GOSSIP_FIRST; j <= TEXT_GOSSIP_LAST; j++) { rumour_add(-1, -1, NEWS_GOSSIP, -1, j); }
    g_free_gossip = 0;
    g_writing = 0;
}

/* ---- Prices ---- */

void politics_prices(void)
{
    int r, f, chance, price;

    for (r = 0; r < REGIONS; r++) {
        f = politics_ruler(r);
        if (f < 0) { continue; }
        price = ST->price[r];
        chance = (power(faction_index(FACTION_MERCHANTS)) - power(f)) / PRICE_CHANCE_DIV;
        chance = chance + PRICE_CHANCE_BASE - (price - PRICE_NORMAL) / PRICE_CHANCE_STEP;
        price = rolled(0, ROLL_TOP) < chance ? price * PRICE_DRIFT_UP / PRICE_DRIFT_DIV : price * PRICE_DRIFT_DOWN / PRICE_DRIFT_DIV;
        if (price < PRICE_LEAST) { price = PRICE_LEAST; }
        if (price > PRICE_MOST) { price = PRICE_MOST; }
        ST->price[r] = (unsigned short)price;
        if (price > PRICE_HIGH) { region_flag_set(r, REGION_PRICES_HIGH); }
        else if (price < PRICE_LOW) { region_flag_set(r, REGION_PRICES_LOW); }
        else { region_flag_clear(r, REGION_PRICES_HIGH); region_flag_clear(r, REGION_PRICES_LOW); }
    }
}

void politics_minute(df_u32 minute)
{
    if (!ST->ready || !PS->ready) { return; }
    if (minute % MINUTES_PER_DAY == 0) {
        politics_prices();
        if (events_on()) { events_day(minute / MINUTES_PER_DAY); }
    }
    if (minute % MINUTES_PER_HOUR == 0 && events_on()) { (void)events_hour(); }
    if (minute % POLITICS_PERIOD == 0) { politics_round(minute, 1); }
}

/* ---- The start ---- */

void politics_defaults(PoliticsState *s)
{
    int i;

    mem_zero(s, sizeof(*s));
    for (i = 0; i < faction_total(); i++) {
        s->factor[i] = (unsigned char)(random_range(0, 50) + 20);
        s->seed[i] = ((df_u32)random_range(0, 32767) << 16) | (df_u32)random_range(0, 32767);
    }
    s->ready = 1;
}

int politics_valid(const PoliticsState *s)
{
    int i;

    for (i = 0; i < RUMOURS_MOST; i++) { if (s->rumour[i].used && s->rumour[i].text[RUMOUR_TEXT - 1]) { return 0; } }
    for (i = 0; i < REGIONS; i++) { if (s->persecuted[i] < 0) { return 0; } }
    return 1;
}

void politics_start(df_u32 now)
{
    int i;

    politics_defaults(PS);
    /* init_game_data: every region starts at a price of 750..1250. */
    for (i = 0; i < REGIONS; i++) { ST->price[i] = (unsigned short)(random_range(0, 500) + 750); }
    g_starting = 1;
    for (i = 0; i < POLITICS_START_ROUNDS; i++) { politics_round(now, i == POLITICS_START_ROUNDS - 1); }
    g_starting = 0;
}

/* ---- For the region events (see politics.h) ---- */

/*
 * Each region's ruler, coven and temple by faction index, and the underworld's two guilds, worked out once from the faction table instead of a walk of its 366 factions at every ask: the
 * month's roll asks thousands of times (some 20 ms on the 233 when it walked). The table does not change after the boot; a table of another size is worked out again.
 */
static short g_ruler_of[REGIONS], g_coven_of[REGIONS], g_temple_of[REGIONS];
static int g_thieves_at, g_brotherhood_at;
static int g_regions_known = -1;

static void regions_know(void)
{
    int r, i, temple;

    if (g_regions_known == total()) { return; }
    for (r = 0; r < REGIONS; r++) { g_ruler_of[r] = g_coven_of[r] = g_temple_of[r] = -1; }
    /* The first in the table's order, as the walks found them. */
    for (i = 0; i < total(); i++) {
        const FactionDef *d = def(i);

        if (!d || d->region < 0 || d->region >= REGIONS) { continue; }
        if (d->type == TYPE_NOBLE && g_ruler_of[d->region] < 0) { g_ruler_of[d->region] = (short)i; }
        if (d->type == TYPE_COVEN && g_coven_of[d->region] < 0) { g_coven_of[d->region] = (short)i; }
    }
    /* Part D's temple: the region's god's order, when it is a temple (region 17's is a Daedra prince, no temple). */
    for (r = 0; r < REGIONS; r++) {
        if (!g_temple_by_region[r]) { continue; }
        temple = faction_index(g_temple_by_region[r]);
        if (def(temple) && def(temple)->type == TYPE_TEMPLE) { g_temple_of[r] = (short)temple; }
    }
    g_thieves_at = faction_index(FACTION_THIEVES_GUILD);
    g_brotherhood_at = faction_index(FACTION_DARK_BROTHERHOOD);
    g_regions_known = total();
}

int politics_ruler(int region)
{
    if (region < 0 || region >= REGIONS) { return -1; }
    regions_know();
    return g_ruler_of[region];
}

int politics_power(int faction) { return faction >= 0 && faction < total() ? power(faction) : 0; }
void politics_lose_power(int faction, int amount) { if (faction >= 0 && faction < total()) { lose_power(faction, amount); } }
int politics_factor(int faction) { return faction >= 0 && faction < total() ? PS->factor[faction] : 0; }
int politics_allies_tenth(int faction) { return faction >= 0 && faction < total() ? sum_allies(faction) / 10 : 0; }

int politics_coven(int region)
{
    if (region < 0 || region >= REGIONS) { return -1; }
    regions_know();
    return g_coven_of[region];
}

int politics_temple(int region)
{
    if (region < 0 || region >= REGIONS) { return -1; }
    regions_know();
    return g_temple_of[region];
}

int politics_underworld(void)
{
    regions_know();
    return (power(g_thieves_at) + power(g_brotherhood_at)) / 2;
}

void politics_persecute(int region)
{
    int temple = politics_temple(region);

    if (temple >= 0) { PS->persecuted[region] = def(temple)->id; }
}

int politics_rulers_enemies(int a, int b)
{
    int f = politics_ruler(a), o = politics_ruler(b);

    return f >= 0 && o >= 0 && has_enemy(f, o);
}

void politics_flag_days(int flag, int *least, int *most)
{
    *least = *most = 0;
    if (flag < 0 || flag >= POLITICS_FLAGS) { return; }
    *least = g_flag_duration[flag][0]; *most = g_flag_duration[flag][1];
}

/* A rumour written outside a round: at the minute now, kept. */
static int writing_open(void) { int was = g_writing; g_writing = 1; g_now = game_state()->minutes; return was; }

void politics_event_news(int region, int kind, int other)
{
    int f = politics_ruler(region), o = politics_ruler(other), was;
    static const short text[POLITICS_FLAGS] = { TEXT_NEWS_WAR, 0, 0, 0, TEXT_NEWS_PLAGUE, 0, 0, TEXT_NEWS_FAMINE, 0, 0, TEXT_NEWS_WITCHES, TEXT_NEWS_CRIME, 0, 0, 0, 0, 0, 0, TEXT_NEWS_TEMPLE };

    if (region < 0 || region >= REGIONS) { return; }
    was = writing_open();
    if (kind == NEWS_WAR_STATE) {
        /* Part B 6's three: the war's gossip, and the war on both boards. */
        rumour_add(f, o, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_GOSSIP);
        rumour_add(f, o, NEWS_WAR_STATE, region, TEXT_NEWS_WAR);
        if (other >= 0 && other < REGIONS) { rumour_add(o, f, NEWS_WAR_STATE, other, TEXT_NEWS_WAR); }
    } else if (kind == NEWS_CRIME) {
        rumour_add(-1, -1, NEWS_CRIME, region, TEXT_NEWS_CRIME);
    } else if (kind >= 0 && kind < POLITICS_FLAGS && text[kind]) {
        rumour_add(f, -1, kind, region, text[kind]);
    }
    g_writing = was;
}

int politics_street_news(df_u32 *draw, char *out, int cap)
{
    int i, n = 0, pick, ok[RUMOURS_MOST];

    for (i = 0; i < RUMOURS_MOST; i++) {
        const NewsRumour *r = &PS->rumour[i];

        ok[i] = 0;
        if (!r->used || !(r->flags & NEWSFLAG_FACTION) || r->expires <= game_state()->minutes) { continue; }
        if (r->kind == NEWS_NEW_RULER || r->kind == NEWS_RULER_GOSSIP || (r->kind == NEWS_GOSSIP && !r->faction1 && !r->faction2)) { continue; }
        if (r->faction1 && (faction_def(faction_index(r->faction1))->flags & NEWSFLAG_HUSH) && draw_private(draw, 1, ROLL_TOP) <= RUMOUR_HUSH_ROLL) { continue; }
        ok[i] = 1; n++;
    }
    if (!n) { return 0; }
    pick = draw_private(draw, 0, n - 1);
    for (i = 0; i < RUMOURS_MOST; i++) {
        if (ok[i] && pick-- == 0) { df_copy(out, PS->rumour[i].text, cap); return 1; }
    }
    return 0;
}

int politics_events_board(int region, char *out, int cap)
{
    int i, used = 0, k;

    out[0] = 0;
    for (i = 0; i < RUMOURS_MOST; i++) {
        const NewsRumour *r = &PS->rumour[i];

        if (!r->used || !(r->flags & NEWSFLAG_REGIONAL) || r->region != region || !event_rumour(r)) { continue; }
        if (used && used < cap - 1) { out[used++] = '\n'; }
        for (k = 0; r->text[k] && used < cap - 1; k++) { out[used++] = r->text[k]; }
    }
    out[used] = 0;
    return used;
}

void politics_news_drop(int region, int kind)
{
    int i;

    for (i = 0; i < RUMOURS_MOST; i++) {
        NewsRumour *r = &PS->rumour[i];

        if (!r->used || r->region != region) { continue; }
        if (r->kind == kind || ((kind == NEWS_WAR || kind == NEWS_WAR_STATE) && (r->kind == NEWS_WAR || r->kind == NEWS_WAR_STATE))) { r->used = 0; }
    }
}

int politics_battle(int a, int b)
{
    int f = politics_ruler(a), e = politics_ruler(b), strength, enemy_strength, winner, was;

    if (f < 0 || e < 0) { return -1; }
    was = writing_open();
    winner = -1;
    strength = sum_allies(f) / 5 + power(f);
    enemy_strength = sum_allies(e) / 5 + power(e);
    /* A battle costs each side 1 to a tenth of its strength (war(), part B 5). */
    lose_power(f, rolled(1, strength / 10 > 1 ? strength / 10 : 1));
    lose_power(e, rolled(1, enemy_strength / 10 > 1 ? enemy_strength / 10 : 1));
    if (enemy_strength - strength > strength) {
        rumour_add(e, f, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_WON);
        add_power(e, power(f) / 2);
        region_flag_set(b, REGION_WAR_WON); region_flag_set(a, REGION_WAR_LOST);
        winner = b;
    } else if (strength - enemy_strength > enemy_strength) {
        rumour_add(f, e, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_WON);
        add_power(f, power(e) / 2);
        region_flag_set(b, REGION_WAR_LOST); region_flag_set(a, REGION_WAR_WON);
        winner = a;
    } else {
        rumour_add(f, e, NEWS_GOSSIP, 0, TEXT_NEWS_WAR_GOSSIP);
    }
    g_writing = was;
    return winner;
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "politics_temple_by_region", g_temple_by_region, 2, 1, (df_u32)sizeof(g_temple_by_region) }
};
void lists_of_politics(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
