#include "game/dagger/tables/lists.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/formats/factionfile.h"
#include "engine/core/mem.h"
#include "game/dagger/tables/namedata.h"
#include "game/dagger/tables/names.h"

/* See names.h. */

static const df_u8 *g_data;
static df_u32 g_size;
static void (*g_expand)(const char *in, char *out, int cap);

/* One bank's six sets, as namegen_read_part has them in namegen_part_offsets and _counts. */
static df_u32 g_offset[NAME_SETS], g_count[NAME_SETS];

void names_set_data(const df_u8 *bytes, df_u32 size)
{
    g_data = bytes;
    g_size = size;
}

void names_set_expand(void (*expand)(const char *in, char *out, int cap))
{
    g_expand = expand;
}

int region_bank(int region)
{
    return region >= 0 && region < REGIONS ? g_region_bank[region] : 0;
}

/* rand() % n on the session's stream, as the original writes it. */
static int rand_mod(int n)
{
    return random_range(0, RAND_MAX_WATCOM) % n;
}

static df_u32 word(const df_u8 *p)
{
    return (df_u32)p[0] | (df_u32)p[1] << 8 | (df_u32)p[2] << 16 | (df_u32)p[3] << 24;
}

/* Append src to dst, never past cap bytes in all (func_000A1054, strncat at the call's limit). */
static void append(char *dst, int cap, const char *src)
{
    int n, i;

    n = 0;
    while (dst[n]) {
        n++;
    }
    for (i = 0; src[i] && n < cap - 1; i++) {
        dst[n++] = src[i];
    }
    dst[n] = 0;
}

/* namegen_read_part: one piece of the set, picked at random, into piece (at most 10 characters). */
static void read_part(int set, char *piece)
{
    df_u32 at;
    int i;

    piece[0] = 0;
    if (!g_count[set]) {
        return;
    }
    at = g_offset[set] + (df_u32)rand_mod((int)g_count[set]) * 10u;
    for (i = 0; i < NAME_PIECE_MOST && at + (df_u32)i < g_size && g_data[at + (df_u32)i]; i++) {
        piece[i] = (char)g_data[at + (df_u32)i];
    }
    piece[i] = 0;
}

/* The part to the name: copied when first, else appended. */
static void part(char *name, int cap, int set, int first)
{
    char piece[NAME_PIECE_MOST + 1];

    read_part(set, piece);
    if (first) {
        name[0] = 0;
    }
    append(name, cap, piece);
}

/* name_generate_first, by bank. */
static void given(int bank, int female, char *name, int cap)
{
    int p;

    switch (bank) {
    case NAME_BANK_REDGUARD:
        part(name, cap, 0, 1);
        part(name, cap, 1, 0);
        part(name, cap, 2, 0);
        if (!female && rand_mod(PERCENT) < NAME_REDGUARD_EXTRA) {
            part(name, cap, 3, 0);
        }
        if (female) {
            part(name, cap, 4, 0);
        }
        break;
    case NAME_BANK_NORD:
        p = female ? 2 : 0;
        part(name, cap, p, 1);
        part(name, cap, p + 1, 0);
        break;
    case NAME_BANK_MONSTER1:
        part(name, cap, 0, 1);
        if (rand_mod(NAME_MIDDLE_ROLL) < NAME_MIDDLE_UNDER) {
            part(name, cap, 1, 0);
        }
        part(name, cap, 2, 0);
        break;
    case NAME_BANK_MONSTER2:
        part(name, cap, 0, 1);
        if (rand_mod(NAME_MIDDLE_ROLL) < NAME_MIDDLE_UNDER) {
            part(name, cap, 1, 0);
        }
        part(name, cap, 2, 0);
        if (female) {
            part(name, cap, 3, 0);
        }
        break;
    case NAME_BANK_MONSTER3:
        if (!female && rand_mod(PERCENT) < NAME_TITLE_CHANCE) {
            part(name, cap, 3, 1);
            append(name, cap, " ");
            part(name, cap, 0, 0);
        } else {
            part(name, cap, 0, 1);
        }
        part(name, cap, 1, 0);
        part(name, cap, 2, 0);
        break;
    default:
        p = female ? 2 : 0;
        part(name, cap, p, 1);
        part(name, cap, p + 1, 0);
        break;
    }
}

/* name_generate_surname: banks 1, 8, 9 and 10 have none; the Nords' is two pieces and "sen"; the rest 4 and 5. */
static void family(int bank, char *name, int cap)
{
    name[0] = 0;
    switch (bank) {
    case NAME_BANK_REDGUARD: case NAME_BANK_MONSTER1: case NAME_BANK_MONSTER2: case NAME_BANK_MONSTER3:
        break;
    case NAME_BANK_NORD:
        part(name, cap, 0, 0);
        part(name, cap, 1, 0);
        append(name, cap, g_surname_sen);
        break;
    default:
        part(name, cap, NAME_SURNAME_FIRST, 0);
        part(name, cap, NAME_SURNAME_SECOND, 0);
        break;
    }
}

void name_generate(int bank, int female, char *out, int cap)
{
    char first[NAME_PART_MOST], last[NAME_PART_MOST];
    const df_u8 *b;
    int i;

    out[0] = 0;
    if (!g_data || bank < 0 || bank >= NAME_BANKS || g_size < (df_u32)(bank + 1) * NAME_BANK_HEAD) {
        return;
    }
    b = g_data + bank * NAME_BANK_HEAD;
    for (i = 0; i < NAME_SETS; i++) {
        g_offset[i] = word(b + i * 4);
        g_count[i] = word(b + NAME_COUNTS_AT + i * 4);
    }
    first[0] = 0;
    given(bank, female, first, NAME_PART_MOST);
    /* The given name is copied out (40 characters at most) before the surname reuses the part buffer. */
    for (i = 0; first[i] && i < NAME_WHOLE_MOST - 1 && i < cap - 1; i++) {
        out[i] = first[i];
    }
    out[i] = 0;
    family(bank, last, NAME_PART_MOST);
    if (last[0]) {
        append(out, cap < NAME_WHOLE_MOST + 1 ? cap : NAME_WHOLE_MOST + 1, " ");
        append(out, cap < NAME_WHOLE_MOST + 1 ? cap : NAME_WHOLE_MOST + 1, last);
    }
}

void name_seeded(int bank, int female, df_u32 seed, char *out, int cap)
{
    int saved;

    saved = random_range(0, RAND_MAX_WATCOM);
    random_seed(seed);
    name_generate(bank, female, out, cap);
    random_seed((df_u32)saved);
}

int npc_name(const NpcName *npc, char *out, int cap)
{
    int i;

    out[0] = 0;
    if (npc->type != RECORD_PERSON && npc->type != RECORD_PEDESTRIAN) {
        return 0;
    }
    if (npc->faction && npc->faction_is_individual && npc->faction_name) {
        for (i = 0; npc->faction_name[i] && i < cap - 1; i++) {
            out[i] = npc->faction_name[i];
        }
        out[i] = 0;
        return 1;
    }
    if (npc->twin) {
        name_seeded(region_bank(npc->region), npc->twin_female, npc->name_seed, out, cap);
    } else {
        name_seeded(region_bank(npc->region), npc->female, npc->id, out, cap);
    }
    return 1;
}

/* An entry of a list ended by a null pointer, drawn by str_list_random: one rand_range(0, count - 1). */
static const char *pick(const char *const *list)
{
    int n;

    n = 0;
    while (list[n]) {
        n++;
    }
    return list[random_range(0, n - 1)];
}

static void copy(char *out, int cap, const char *text)
{
    out[0] = 0;
    append(out, cap, text);
}

const char *name_ruler_title(int ruler)
{
    static const char *const titles[] = {
        "Lord", "King", "Queen", "Duke", "Duchess", "Marquis", "Marquise",
        "Count", "Countess", "Baron", "Baroness", "Lord", "Lady"
    };

    return ruler > 0 && ruler < (int)(sizeof(titles) / sizeof(titles[0])) ? titles[ruler] : titles[0];
}

/* "%s %s" of two words, run through the macro expander when the game gave one. */
static void two_words(char *out, int cap, const char *first, const char *second)
{
    char line[96];

    copy(line, (int)sizeof(line), first);
    append(line, (int)sizeof(line), " ");
    append(line, (int)sizeof(line), second);
    if (g_expand) {
        g_expand(line, out, cap);
    } else {
        copy(out, cap, line);
    }
}

void building_name(const BuildingName *b, char *out, int cap)
{
    int saved;
    const char *first;
    const char *last;

    out[0] = 0;
    saved = random_range(0, RAND_MAX_WATCOM);
    if (b->player_house) {
        copy(out, cap, g_your_house);
        random_seed((df_u32)saved);
        return;
    }
    random_seed(b->name_seed);
    switch (b->type) {
    case BUILDING_ALCHEMIST:
    case BUILDING_ARMORER:
    case BUILDING_BOOKSELLER:
    case BUILDING_CLOTHING:
    case BUILDING_FURNITURE:
    case BUILDING_GEMS:
    case BUILDING_GENERAL:
    case BUILDING_LIBRARY:
    case BUILDING_PAWN:
    case BUILDING_WEAPONS:
        /* FALL.EXE evaluates the suffix's draw first (building_name at 0x8BE9C). */
        last = pick(g_shop_last[b->type]);
        first = pick(g_shop_first);
        two_words(out, cap, first, last);
        break;
    case BUILDING_HOUSE_FOR_SALE:
        copy(out, cap, b->for_sale ? g_house_for_sale : g_your_house);
        break;
    case BUILDING_BANK:
        /* "The Bank of %s": the region's name takes the place of %s (the format's own words are read from FALL.EXE). */
        copy(out, cap, g_bank_of);
        {
            int n;

            n = 0;
            while (out[n] && !(out[n] == '%' && out[n + 1] == 's')) {
                n++;
            }
            out[n] = 0;
            append(out, cap, b->region_name ? b->region_name : "");
        }
        break;
    case BUILDING_GUILD_HALL:
        if (b->faction_name) {
            copy(out, cap, b->faction_name);
        }
        break;
    case BUILDING_TEMPLE:
        if (b->child_name) {
            copy(out, cap, b->child_name);
        } else if (b->faction_name) {
            copy(out, cap, b->faction_name);
        }
        break;
    case BUILDING_TAVERN:
        last = pick(g_tavern_last);
        first = pick(g_tavern_first);
        two_words(out, cap, first, last);
        break;
    case BUILDING_PALACE:
        copy(out, cap, g_palace);
        break;
    case BUILDING_CITY_WALL:
        copy(out, cap, g_city_wall);
        break;
    default:
        if (b->faction == FACTION_DARK_BROTHERHOOD && b->brotherhood) {
            copy(out, cap, g_brotherhood);
        } else if (b->faction == FACTION_THIEVES_GUILD && b->thieves) {
            copy(out, cap, g_thieves);
        } else if (b->resident && b->resident[0]) {
            copy(out, cap, "The ");
            append(out, cap, b->resident);
            append(out, cap, " Residence");
        } else {
            copy(out, cap, g_residence);
        }
        break;
    }
    random_seed((df_u32)saved);
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "name_region_bank", g_region_bank, 1, 0, (df_u32)sizeof(g_region_bank) }
};
void lists_of_names(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }

/* This file's tables of words as texts (tables/lists.h; docs/extending.md, 2): each array of strings below is cooked into MAIN.DAT's TXTS table and pointed at the merged rows. */
static const TextDef g_texts_here[] = {
    { "name_shop_first", (const char **)g_shop_first, (int)(sizeof(g_shop_first) / sizeof(const char *)) },
    { "name_tavern_first", (const char **)g_tavern_first, (int)(sizeof(g_tavern_first) / sizeof(const char *)) },
    { "name_tavern_last", (const char **)g_tavern_last, (int)(sizeof(g_tavern_last) / sizeof(const char *)) },
    { "name_shop_last0", (const char **)g_shop_last0, (int)(sizeof(g_shop_last0) / sizeof(const char *)) },
    { "name_shop_last1", (const char **)g_shop_last1, (int)(sizeof(g_shop_last1) / sizeof(const char *)) },
    { "name_shop_last2", (const char **)g_shop_last2, (int)(sizeof(g_shop_last2) / sizeof(const char *)) },
    { "name_shop_last5", (const char **)g_shop_last5, (int)(sizeof(g_shop_last5) / sizeof(const char *)) },
    { "name_shop_last6", (const char **)g_shop_last6, (int)(sizeof(g_shop_last6) / sizeof(const char *)) },
    { "name_shop_last7", (const char **)g_shop_last7, (int)(sizeof(g_shop_last7) / sizeof(const char *)) },
    { "name_shop_last8", (const char **)g_shop_last8, (int)(sizeof(g_shop_last8) / sizeof(const char *)) },
    { "name_shop_last9", (const char **)g_shop_last9, (int)(sizeof(g_shop_last9) / sizeof(const char *)) },
    { "name_shop_last10", (const char **)g_shop_last10, (int)(sizeof(g_shop_last10) / sizeof(const char *)) },
    { "name_shop_last12", (const char **)g_shop_last12, (int)(sizeof(g_shop_last12) / sizeof(const char *)) },
    { "name_shop_last13", (const char **)g_shop_last13, (int)(sizeof(g_shop_last13) / sizeof(const char *)) }
};
void texts_of_names(void) { texts_register(g_texts_here, (int)(sizeof(g_texts_here) / sizeof(g_texts_here[0]))); }
