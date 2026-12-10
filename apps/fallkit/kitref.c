#include "kitref.h"

#include "engine/core/df.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/state.h"

/* See kitref.h and docs/fallkit.md, 7. */

static const char *const g_category[KIT_CATS] = {
    "Items", "Actors", "Characters", "Magic", "World", "Game settings", "Lists and texts", "Mod tables"
};

const char *kitref_category_name(int cat)
{
    return cat >= 0 && cat < KIT_CATS ? g_category[cat] : "";
}

/*
 * Every table the game cooks into MAIN.DAT or registers (maindat.c's g_tables, then
 * game_lists_register's), in the order the object window lists them inside a category.
 * `grows` is what each table's binder does with an id it has never seen: templates and item
 * groups bind every row (itemdefs.c, templates_bind), weapon stats go with a weapon's group
 * place, name pieces are read from 0 up to the first one missing in a set (names.c). The rest
 * read the rows their code expects.
 */
static const KitTable g_table[] = {
    { "TMPL", KIT_CAT_ITEMS, "Item templates", "name", 1, 0, { "weight", "value", "variants", "dropped_image" } },
    { "IGRP", KIT_CAT_ITEMS, "Item groups", 0, 1, 0, { "template", "slot", 0, 0 } },
    { "WPNS", KIT_CAT_ITEMS, "Weapon stats", 0, 1, 0, { "damage_min", "damage_max", "skill", 0 } },
    { "METL", KIT_CAT_ITEMS, "Metals", "name", 0, 0, { "share", "value", "weight", "condition" } },
    { "LTBL", KIT_CAT_ITEMS, "Loot tables", 0, 0, 0, { 0, 0, 0, 0 } },
    { "ITEM", KIT_CAT_ITEMS, "Items (classic)", "name", 0, 0, { "weight", "price", 0, 0 } },
    { "WEAP", KIT_CAT_ITEMS, "Weapons (classic)", 0, 0, 0, { "damage_min", "damage_max", "skill", 0 } },
    { "ARMR", KIT_CAT_ITEMS, "Armour (classic)", 0, 0, 0, { "part", 0, 0, 0 } },
    { "MATL", KIT_CAT_ITEMS, "Materials", "name", 0, 0, { "weight_q", "value_q", "condition_q", 0 } },
    { "LOOT", KIT_CAT_ITEMS, "Loot (classic)", 0, 0, 0, { "gold_min", "gold_max", 0, 0 } },
    { "LDUN", KIT_CAT_ITEMS, "Dungeon loot", 0, 0, 0, { "letter", 0, 0, 0 } },
    { "ENEM", KIT_CAT_ACTORS, "Creatures", "name", 0, 0, { "level", "health_min", "health_max", "armor" } },
    { "FOED", KIT_CAT_ACTORS, "Creature rules", "name", 0, 0, { "level", "dice", "armor", 0 } },
    { "ENCT", KIT_CAT_ACTORS, "Encounter tables", 0, 0, 0, { "count", 0, 0, 0 } },
    { "ESPL", KIT_CAT_ACTORS, "Creature spells", 0, 0, 0, { "kind", "number", 0, 0 } },
    { "RACE", KIT_CAT_CHARACTERS, "Races", "name", 0, 0, { 0, 0, 0, 0 } },
    { "CLAS", KIT_CAT_CHARACTERS, "Classes", "name", 0, 0, { "hp_per_level", 0, 0, 0 } },
    { "SKIL", KIT_CAT_CHARACTERS, "Skills", "name", 0, 0, { "attribute", "advance", 0, 0 } },
    { "NAME", KIT_CAT_CHARACTERS, "Name pieces", "text", 1, 0, { "bank", "set", 0, 0 } },
    { "EFCT", KIT_CAT_MAGIC, "Spell effects", "group", 0, 0, { "sub", "school", 0, 0 } },
    { "SPEL", KIT_CAT_MAGIC, "Spells", "name", 0, 0, { "price", "element", 0, 0 } },
    { "DISE", KIT_CAT_MAGIC, "Diseases (classic)", "name", 0, 0, { "days_min", "days_max", 0, 0 } },
    { "DISD", KIT_CAT_MAGIC, "Disease rules", 0, 0, 0, { "days", "stage", 0, 0 } },
    { "BLDG", KIT_CAT_WORLD, "Buildings", "name", 0, 0, { "open", "close", 0, 0 } },
    { "CRIM", KIT_CAT_WORLD, "Crimes", "name", 0, 0, { "base", "low", "high", 0 } },
    { "HOLI", KIT_CAT_WORLD, "Holidays", "name", 0, 0, { "flags", 0, 0, 0 } },
    { "GILD", KIT_CAT_WORLD, "Guilds", 0, 0, 0, { "group", "skill", 0, 0 } },
    { "QUES", KIT_CAT_WORLD, "Quests offered", "name", 0, 0, { "group", "least", 0, 0 } },
    { "WTHR", KIT_CAT_WORLD, "Weather odds", 0, 0, 0, { 0, 0, 0, 0 } },
    { "WLOK", KIT_CAT_WORLD, "Weather looks", 0, 0, 0, { "fog", "sky", 0, 0 } },
    { "CMON", KIT_CAT_WORLD, "Months", "name", 0, 0, { "days", "season", 0, 0 } },
    { "CWEK", KIT_CAT_WORLD, "Weekdays", "name", 0, 0, { 0, 0, 0, 0 } },
    { "CALE", KIT_CAT_WORLD, "Calendar", 0, 0, 0, { "start_year", 0, 0, 0 } },
    { "GSET", KIT_CAT_SETTINGS, "Game settings", "name", 0, 1, { "value", "real", 0, 0 } },
    { "LIST", KIT_CAT_LISTS, "Number lists", "name", 0, 1, { "part", "count", 0, 0 } },
    { "TXTS", KIT_CAT_LISTS, "Text lists", "name", 0, 1, { "place", "value", 0, 0 } }
};
#define TABLES ((int)(sizeof(g_table) / sizeof(g_table[0])))

int kitref_tables(void) { return TABLES; }
const KitTable *kitref_table_at(int i) { return i >= 0 && i < TABLES ? &g_table[i] : 0; }

const KitTable *kitref_table(const char *tag)
{
    int i;

    for (i = 0; tag && i < TABLES; i++) {
        if (df_eq(g_table[i].tag, tag)) { return &g_table[i]; }
    }
    return 0;
}

/* Fields whose numbers mean something more than a number. */
typedef struct Meaning {
    const char *tag;
    const char *field;
    int says;
    const char *to;
    int names;
} Meaning;

static const Meaning g_meaning[] = {
    { "TMPL", "dropped_image", KIT_SAYS_PICTURE, 0, 0 },
    { "TMPL", "inventory_image", KIT_SAYS_PICTURE, 0, 0 },
    { "TMPL", "weight", KIT_SAYS_QUARTER_KG, 0, 0 },
    { "IGRP", "template", KIT_SAYS_RECORD, "TMPL", 0 },
    { "IGRP", "slot", KIT_SAYS_NAMES, 0, KIT_NAMES_SLOT },
    { "ENCT", "kind", KIT_SAYS_RECORD, "ENEM", 0 },
    { "ESPL", "kind", KIT_SAYS_RECORD, "ENEM", 0 },
    { "CLAS", "primary", KIT_SAYS_RECORD, "SKIL", 0 },
    { "CLAS", "major", KIT_SAYS_RECORD, "SKIL", 0 },
    { "CLAS", "minor", KIT_SAYS_RECORD, "SKIL", 0 }
};
#define MEANINGS ((int)(sizeof(g_meaning) / sizeof(g_meaning[0])))

void kitref_field(const char *tag, const char *field, KitSays *out)
{
    int i;

    out->says = KIT_SAYS_PLAIN; out->tag = 0; out->names = 0;
    for (i = 0; tag && field && i < MEANINGS; i++) {
        if (df_eq(g_meaning[i].tag, tag) && df_eq(g_meaning[i].field, field)) {
            out->says = g_meaning[i].says; out->tag = g_meaning[i].to; out->names = g_meaning[i].names;
            return;
        }
    }
}

/*
 * Use info's references: the fields above that name a record, and the tables whose own id is
 * another table's (a creature's rules row FOED by the creature's id: combatdefs.c gives FOED
 * the classic creature index, which is ENEM's id for the 43 monsters; a disease's rules row
 * DISD by the disease's; a classic weapon or armour row by its ITEM).
 */
typedef struct Ref { const char *from, *field, *to; } Ref;
static const Ref g_ref[] = {
    { "IGRP", "template", "TMPL" },
    { "ENCT", "kind", "ENEM" },
    { "ESPL", "kind", "ENEM" },
    { "CLAS", "primary", "SKIL" },
    { "CLAS", "major", "SKIL" },
    { "CLAS", "minor", "SKIL" },
    { "FOED", "id", "ENEM" },
    { "DISD", "id", "DISE" },
    { "WEAP", "id", "ITEM" },
    { "ARMR", "id", "ITEM" }
};
#define REFS ((int)(sizeof(g_ref) / sizeof(g_ref[0])))

int kitref_refs(void) { return REFS; }

int kitref_ref_at(int i, const char **from, const char **field, const char **to)
{
    if (i < 0 || i >= REFS) { return 0; }
    *from = g_ref[i].from; *field = g_ref[i].field; *to = g_ref[i].to;
    return 1;
}

typedef struct Named { int value; const char *name; } Named;

/* FALL.EXE's equipment slots by the game's own names for them (play/state.h); the two unused ones are left out. */
static const Named g_slot[] = {
    { ITEM_SLOT_NONE, "Not worn" },
    { EQUIP_AMULET0, "Amulet" }, { EQUIP_AMULET1, "Amulet (second)" },
    { EQUIP_BRACELET0, "Bracelet" }, { EQUIP_BRACELET1, "Bracelet (second)" },
    { EQUIP_RING0, "Ring" }, { EQUIP_RING1, "Ring (second)" },
    { EQUIP_BRACER0, "Bracer" }, { EQUIP_BRACER1, "Bracer (second)" },
    { EQUIP_MARK0, "Mark" }, { EQUIP_MARK1, "Mark (second)" },
    { EQUIP_CRYSTAL0, "Crystal" }, { EQUIP_CRYSTAL1, "Crystal (second)" },
    { EQUIP_HEAD, "Head" }, { EQUIP_RIGHT_PAULDRON, "Right pauldron" }, { EQUIP_CLOAK0, "Cloak" },
    { EQUIP_LEFT_PAULDRON, "Left pauldron" }, { EQUIP_CLOAK1, "Cloak (second)" },
    { EQUIP_CHEST_CLOTHES, "Chest clothes" }, { EQUIP_CUIRASS, "Cuirass" },
    { EQUIP_RIGHT_HAND, "Right hand" }, { EQUIP_GAUNTLETS, "Gauntlets" }, { EQUIP_LEFT_HAND, "Left hand" },
    { EQUIP_GREAVES, "Greaves" }, { EQUIP_LEGS_CLOTHES, "Legs clothes" }, { EQUIP_BOOTS, "Boots" }
};

/* The item groups in Daggerfall Unity's ItemGroups order (tables/itemdefs.h). */
static const Named g_group[] = {
    { ITEM_GROUP_DRUGS, "Drugs" }, { ITEM_GROUP_USELESS, "Useless items" }, { ITEM_GROUP_ARMOR, "Armour" },
    { ITEM_GROUP_WEAPON, "Weapons" }, { ITEM_GROUP_MAGIC_ITEM, "Magic items" }, { ITEM_GROUP_ARTIFACT, "Artifacts" },
    { ITEM_GROUP_MENS_CLOTHING, "Men's clothing" }, { ITEM_GROUP_BOOK, "Books" }, { ITEM_GROUP_FURNITURE, "Furniture" },
    { ITEM_GROUP_CURIO, "Curios" }, { ITEM_GROUP_RELIGIOUS, "Religious items" }, { ITEM_GROUP_MAP, "Maps" },
    { ITEM_GROUP_WOMENS_CLOTHING, "Women's clothing" }, { ITEM_GROUP_PAINTING, "Paintings" }, { ITEM_GROUP_GEM, "Gems" },
    { ITEM_GROUP_INGREDIENT_FIRST, "Plant ingredients" }, { ITEM_GROUP_INGREDIENT_FIRST + 1, "Plant ingredients (second)" },
    { ITEM_GROUP_INGREDIENT_FIRST + 2, "Creature ingredients" }, { ITEM_GROUP_INGREDIENT_FIRST + 3, "Creature ingredients (second)" },
    { ITEM_GROUP_INGREDIENT_FIRST + 4, "Creature ingredients (third)" }, { ITEM_GROUP_INGREDIENT_FIRST + 5, "Miscellaneous ingredients" },
    { ITEM_GROUP_INGREDIENT_FIRST + 6, "Metal ingredients" }, { ITEM_GROUP_INGREDIENT_LAST, "Miscellaneous ingredients (second)" },
    { ITEM_GROUP_TRANSPORT, "Transportation" }, { ITEM_GROUP_DEED, "Deeds" }, { ITEM_GROUP_JEWELRY, "Jewellery" },
    { ITEM_GROUP_QUEST_ITEM, "Quest items" }, { ITEM_GROUP_MISC, "Miscellaneous items" }, { ITEM_GROUP_CURRENCY, "Currency" }
};

static const Named *set_of(int set, int *n)
{
    if (set == KIT_NAMES_SLOT) { *n = (int)(sizeof(g_slot) / sizeof(g_slot[0])); return g_slot; }
    if (set == KIT_NAMES_GROUP) { *n = (int)(sizeof(g_group) / sizeof(g_group[0])); return g_group; }
    *n = 0;
    return 0;
}

int kitref_names(int set) { int n; set_of(set, &n); return n; }

int kitref_name_value(int set, int i)
{
    int n;
    const Named *s = set_of(set, &n);

    return s && i >= 0 && i < n ? s[i].value : 0;
}

const char *kitref_name_at(int set, int i)
{
    int n;
    const Named *s = set_of(set, &n);

    return s && i >= 0 && i < n ? s[i].name : "";
}

const char *kitref_name_of(int set, int v)
{
    int n, i;
    const Named *s = set_of(set, &n);

    for (i = 0; s && i < n; i++) {
        if (s[i].value == v) { return s[i].name; }
    }
    return "";
}
