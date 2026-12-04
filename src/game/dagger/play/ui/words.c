#include "game/dagger/play/watcom.h"
#include "game/dagger/play/ui/words.h"
#include "game/dagger/formats/textrsc.h"
#include "game/dagger/tables/tables.h"
#include "engine/core/df.h"
#include "engine/core/log.h"

/* See words.h. */

/* Records that name records: how deep a macro's text may go, and how long any line can be. */
#define DEPTH_MOST 3
#define LINE_MOST 512
/* The greeting, the follow-up and "friend or stranger", each three records by tone. */
#define RECORD_GREETING 7215
#define RECORD_FOLLOW_UP 7218
#define RECORD_NAME_FOR 7221
/* %jok (macro_jok_joke): a variant of the jokes' record. */
#define RECORD_JOKE 200
/* A race's oaths: its own record, in the order of g_oath_of_race. */
#define RECORD_OATHS 201

/* %fn, %fn2, %mn, %mn2 (macro_fn_female_name and its kin): a random name from the expansion's one seed (parse_name_seed, taken when an expansion starts) plus the code's own
 * offset, its bank the stream's first draw masked by NAME_ROLL_BANKS. */
#define NAME_SEED_FN 0u
#define NAME_SEED_FN2 123u
#define NAME_SEED_MN 3457u
#define NAME_SEED_MN2 9543u
#define NAME_ROLL_BANKS 7u

/* Which of the oath records each race (RACE_*) swears by. */
static const signed char g_oath_of_race[9] = { 3, 3, 2, 0, 7, 6, 5, 1, 4 };

static const Words *g_words;
/* Inside %1com's greeting for a person who thinks ill of the player: %n is the address word by the tone (FALL.EXE's text_macro_n_text). */
static int g_n_address;
static const CharacterState *g_player;
static const char *(*g_race_name)(int race);

void words_set_player(const CharacterState *player, const char *(*race_name)(int race))
{
    g_player = player;
    g_race_name = race_name;
}

static int text_length(const char *s)
{
    int n;

    n = 0;
    while (s[n]) {
        n++;
    }
    return n;
}

static void expand(const char *src, char *out, int cap, int depth);

void words_use(const Words *w)
{
    g_words = w;
}

static int (*g_roll)(int n);
static df_u32 g_dice = 12345u;
/* parse_name_seed: taken once at the start of each expansion, so one name code said twice in a text is the same name. */
static df_u32 g_name_seed;

static void name_seed_take(void) { g_name_seed = watcom_next(&g_dice); }

/* The game's names (words_set_namer); none in a program that has no people (dfrec, the viewers), and %fn says nothing there. */
static void (*g_namer)(int bank, int female, df_u32 seed, char *out, int cap);

void words_set_namer(void (*namer)(int bank, int female, df_u32 seed, char *out, int cap)) { g_namer = namer; }

/* A random name for %fn and its kin: the bank drawn first on the code's stream, then the name on the stream after it. */
static void random_name(df_u32 offset, int female, char *out, int cap)
{
    df_u32 seed = g_name_seed + offset;
    int bank = (int)(watcom_next(&seed) & NAME_ROLL_BANKS);

    if (cap > 0) { out[0] = 0; }
    if (g_namer) { g_namer(bank, female, seed, out, cap); }
}

void words_set_roll(int (*roll)(int n)) { g_roll = roll; }

/* A variant of n: the game's dice, else a generator of ours. */
static int words_roll(int n)
{
    if (n <= 1) { return 0; }
    if (g_roll) { return g_roll(n); }
    return (int)(watcom_next(&g_dice) % (df_u32)n);
}

/* A record chosen and filled in, as a macro's text. */
static void say_into(int record, char *out, int cap, int depth)
{
    char line[LINE_MOST];
    int n;

    n = textrsc_variants(record);
    out[0] = 0;
    if (n > 0 && textrsc_variant(record, words_roll(n), line, (int)sizeof(line)) >= 0) {
        expand(line, out, cap, depth + 1);
    }
}

/* The character's name up to its first space. */
static void first_name(const char *name, char *out, int cap)
{
    int i;

    for (i = 0; i < cap - 1 && name[i] && name[i] != ' '; i++) {
        out[i] = name[i];
    }
    out[i] = 0;
}

/* What macro says, in out: its name without the %, the letters read. */
static void say_macro(const char *macro, char *out, int cap, int depth)
{
    const Words *w;
    const char *text;
    int race;

    w = g_words;
    out[0] = 0;
    if (!w || depth >= DEPTH_MOST) {
        return;
    }
    text = 0;
    if (df_eq(macro, "pcn") || df_eq(macro, "pc")) {
        text = g_player ? g_player->name : "";
    } else if (df_eq(macro, "pcf") || df_eq(macro, "pcnf")) {
        first_name(g_player ? g_player->name : "", out, cap);
        return;
    } else if (df_eq(macro, "ra")) {
        /* Classic uses the original race even when the player changes form. */
        text = g_player && g_race_name ? g_race_name(g_player->race) : "";
        if (!text[0]) { text = "stranger"; }
    } else if (df_eq(macro, "lev") || df_eq(macro, "pct")) {
        /* macro_lev_guild_rank answers both %lev and %pct: the rank in the guild talked to, else the player's name. %pct said "Sir" or "Lady" until 2026-12-03. */
        text = w->guild_rank && w->guild_rank[0] ? w->guild_rank : g_player ? g_player->name : "";
    } else if (df_eq(macro, "t") && w->ruler_title) {
        /* macro_t_ruler_title: the title of the region's noble faction (the caller's gfall_region_ruler_title); without one, the honorific below. */
        text = w->ruler_title;
    } else if (df_eq(macro, "hnr") || df_eq(macro, "t")) {
        text = g_player && g_player->female ? "Lady" : "Sir";
    } else if (df_eq(macro, "oth")) {
        race = w->oath_race;
        say_into(RECORD_OATHS + g_oath_of_race[race >= 0 && race < 9 ? race : 0], out, cap, depth);
        return;
    } else if (df_eq(macro, "1com")) {
        /* talk_macro_1com (talk.c 1109..1121): before the first question the greeting by the tone, in which %n is the address word when the person thinks ill of the player;
         * after it the acknowledgement by the tone. */
        if (w->npc_name && !w->first_question) { say_into(RECORD_FOLLOW_UP + w->tone, out, cap, depth); return; }
        g_n_address = w->npc_name && w->reaction <= 0;
        say_into(RECORD_GREETING + w->tone, out, cap, depth);
        g_n_address = 0;
        return;
    } else if (df_eq(macro, "2com")) {
        /* FALL.EXE's table has no %2com: it says nothing (%1com carries the acknowledgement). */
        return;
    } else if (df_eq(macro, "n")) {
        /* macro_n_npc_name (parse.c 1052..1061): in a talk the address word inside an ill-disposed greeting, else the person's name; out of a talk as before, the address word
         * for one who thinks ill, else the player's first name. */
        if (g_n_address || (!w->npc_name && w->reaction <= 0)) {
            say_into(RECORD_NAME_FOR + w->tone, out, cap, depth);
        } else if (w->npc_name) {
            df_copy(out, w->npc_name, cap);
        } else {
            first_name(g_player ? g_player->name : "", out, cap);
        }
        return;
    } else if (df_eq(macro, "key")) {
        text = w->key;
    } else if (df_eq(macro, "loc")) {
        text = w->loc;
    } else if (df_eq(macro, "di")) {
        text = w->direction;
    } else if (df_eq(macro, "hnt") || df_eq(macro, "hnt2")) {
        text = w->hint;
    } else if (df_eq(macro, "cn")) {
        text = w->city;
    } else if (df_eq(macro, "ct")) {
        text = w->location_type;
    } else if (df_eq(macro, "ef")) {
        if (w->shop_owner) { w->shop_owner(out, cap); }
        return;
    } else if (df_eq(macro, "rt")) {
        text = w->title;
    } else if (df_eq(macro, "rn") || df_eq(macro, "reg") || df_eq(macro, "lp")) {
        text = w->region;
    } else if (df_eq(macro, "cpn") || df_eq(macro, "tcn")) {
        text = w->place;
    } else if (df_eq(macro, "pqn")) {
        text = w->questor;
    } else if (df_eq(macro, "pqp")) {
        text = w->questor_place;
    } else if (df_eq(macro, "cri")) {
        text = w->crime;
    } else if (df_eq(macro, "pen")) {
        text = w->penalty;
    } else if (df_eq(macro, "fx1")) {
        text = w->faction1;
    } else if (df_eq(macro, "fx2")) {
        text = w->faction2;
    } else if (df_eq(macro, "nrn") || df_eq(macro, "fl1")) {
        text = w->ruler;
    } else if (df_eq(macro, "ol1")) {
        text = w->ruler_old;
    } else if (df_eq(macro, "olf")) {
        text = w->fate;
    } else if (df_eq(macro, "lt1")) {
        text = w->title;
    } else if (df_eq(macro, "g3")) {
        text = w->pronoun;
    } else if (df_eq(macro, "god")) {
        text = w->god;
    } else if (df_eq(macro, "gdd")) {
        text = w->temple_god;
    } else if (df_eq(macro, "gii")) {
        /* macro_gii_gold_carried: a temple's "You only have %gii gold on you" (TEXT.RSC 702) said nothing until 2026-12-03. */
        log_format(out, cap, "%d", g_player ? g_player->gold : 0);
        return;
    } else if (df_eq(macro, "dwr")) {
        /* The innkeeper's "still rented for %dwr hours" (5100): apps/gfall/people/services.c filled it after this had dropped it, so it never found it. */
        log_format(out, cap, "%d", w->room_hours);
        return;
    } else if (df_eq(macro, "vam")) {
        text = w->clan;
    } else if (df_eq(macro, "kno")) {
        text = w->order;
    } else if (df_eq(macro, "jok")) {
        say_into(RECORD_JOKE, out, cap, depth);
        return;
    } else if (df_eq(macro, "ptm")) {
        text = w->temple;
    } else if (df_eq(macro, "fpc")) {
        text = w->faction_player;
    } else if (df_eq(macro, "fpa")) {
        text = w->faction_parent;
    } else if (df_eq(macro, "fe")) {
        text = w->faction_enemy;
    } else if (df_eq(macro, "fa")) {
        text = w->faction_ally;
    } else if (df_eq(macro, "fae")) {
        text = w->faction_ally_enemy;
    } else if (df_eq(macro, "fea")) {
        text = w->faction_enemy_ally;
    } else if (df_eq(macro, "fn") || df_eq(macro, "fn2") || df_eq(macro, "mn") || df_eq(macro, "mn2")) {
        /* Until 2026-12-03 these said nothing: a talk's "Does %key have anythin' ta do with %fn?" (TEXT.RSC 7269) lost its name. */
        random_name(df_eq(macro, "fn") ? NAME_SEED_FN : df_eq(macro, "fn2") ? NAME_SEED_FN2 : df_eq(macro, "mn") ? NAME_SEED_MN : NAME_SEED_MN2, macro[0] == 'f', out, cap);
        return;
    } else if (df_eq(macro, "fcn")) {
        text = w->far_town ? w->far_town : "";
    } else if (macro[0] == 'f') {
        /* %fnpc, and any other faction code: the faction this person answers for. */
        text = w->faction;
    } else if (df_eq(macro, "a")) {
        log_format(out, cap, "%d", w->amount);
        return;
    } else if (df_eq(macro, "dip")) {
        log_format(out, cap, "%d", w->days);
        return;
    } else if (df_eq(macro, "pdg")) {
        log_format(out, cap, "%d", w->more_days);
        return;
    } else if (df_eq(macro, "prn")) {
        text = w->prison;
    } else if (df_eq(macro, "dae")) {
        text = w->daedra;
    } else if (df_eq(macro, "dat")) {
        text = w->date;
    }
    if (text) {
        df_copy(out, text, cap);
    }
}

static void expand(const char *src, char *out, int cap, int depth)
{
    int n;

    n = 0;
    while (*src && n < cap - 1) {
        if (*src == '%' && ((src[1] >= 'a' && src[1] <= 'z') || (src[1] >= '0' && src[1] <= '9'))) {
            char macro[8];
            char said[LINE_MOST];
            int k;
            int i;

            src++;
            k = 0;
            while (((*src >= 'a' && *src <= 'z') || (*src >= '0' && *src <= '9')) && k < (int)sizeof(macro) - 1) {
                macro[k++] = *src++;
            }
            macro[k] = 0;
            say_macro(macro, said, (int)sizeof(said), depth);
            for (i = 0; said[i] && n < cap - 1; i++) {
                out[n++] = said[i];
            }
        } else {
            out[n++] = *src++;
        }
    }
    out[n] = 0;
}

void words_expand(const char *src, char *out, int cap)
{
    name_seed_take();
    expand(src, out, cap, 0);
}

/* 1 when say_macro has an answer for macro. */
static int macro_known(const char *macro)
{
    static const char *const known[] = {
        "pcn", "pc", "pcf", "pcnf", "ra", "lev", "hnr", "pct", "t", "oth", "1com", "2com", "n", "key", "loc",
        "di", "hnt", "hnt2", "cn", "ct", "ef", "rt", "rn", "reg", "lp", "cpn", "tcn", "cri", "pen", "a", "dip", "pdg", "prn", "fnpc", "fpc", "pqn", "pqp", "dae", "dat", "fx1", "fx2", "nrn", "ptm", "fl1", "god", "gdd", "vam", "kno", "jok", "fpa", "fe", "fa", "fae", "fea", "ol1", "olf", "lt1", "g3", "fn", "fn2", "mn", "mn2", "gii", "dwr"
    };
    int i;

    for (i = 0; i < (int)(sizeof(known) / sizeof(known[0])); i++) {
        if (df_eq(macro, known[i])) {
            return 1;
        }
    }
    return 0;
}

int words_say_plain(int record, char *out, int cap)
{
    char line[LINE_MOST];
    const char *s;
    int n;

    n = textrsc_variants(record);
    out[0] = 0;
    if (n < 1 || textrsc_variant(record, words_roll(n), line, (int)sizeof(line)) < 0) {
        return -1;
    }
    for (s = line; *s; s++) {
        if (*s == '%') {
            char macro[8];
            int k;

            k = 0;
            s++;
            while (((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9')) && k < (int)sizeof(macro) - 1) {
                macro[k++] = *s++;
            }
            macro[k] = 0;
            /* A person's name for %n needs a stranger to name: not in a rumour. */
            if (!macro_known(macro) || df_eq(macro, "n")) {
                return -1;
            }
            s--;
        }
    }
    name_seed_take();
    expand(line, out, cap, 0);
    return text_length(out);
}

int words_say(int record, char *out, int cap)
{
    if (textrsc_variants(record) < 1) {
        out[0] = 0;
        return -1;
    }
    name_seed_take();
    say_into(record, out, cap, 0);
    return text_length(out);
}
