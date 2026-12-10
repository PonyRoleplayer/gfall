#ifndef FALLKIT_KITREF_H
#define FALLKIT_KITREF_H

/*
 * FALLKIT's catalogue (docs/fallkit.md, 7, 8, 9, 14): what the kit knows about each table of
 * MAIN.DAT beyond its schema. The category it is listed under in the object window, its name
 * in words, the field that names a row, whether the game uses a row a mod adds, the key
 * columns of the record list, and what a field's numbers mean: a record of another table,
 * a picture, a name from a fixed set, a weight in quarter-kilograms.
 *
 * Plain C, no window: the host test reads it. A table the catalogue does not know is a mod's
 * own (docs/extending.md, maindat_extra) and is listed under KIT_CAT_MOD with nothing known.
 */

enum {
    KIT_CAT_ITEMS = 0,
    KIT_CAT_ACTORS,
    KIT_CAT_CHARACTERS,
    KIT_CAT_MAGIC,
    KIT_CAT_WORLD,
    KIT_CAT_SETTINGS,
    KIT_CAT_LISTS,
    KIT_CAT_MOD,
    KIT_CATS
};
const char *kitref_category_name(int cat);

/* The most key columns a table's record list shows besides the id, the label and From. */
#define KIT_COLUMNS 4

typedef struct KitTable {
    /* The chunk's four-character tag. */
    const char *tag;
    int category;
    /* The object window's name for it. */
    const char *title;
    /* The text field that names a row, or 0 (the kit then makes a label: kit_record_label). */
    const char *label;
    /* 1 when the game uses a row a mod adds (docs/fallkit.md, 7); 0 when it reads its own rows only. */
    int grows;
    /* 1 when a mod cannot add rows at all: the rows are the code's (settings, lists, texts). */
    int fixed;
    /* Key fields shown as columns, 0 after the last. */
    const char *column[KIT_COLUMNS];
} KitTable;

/* The table of this tag, or 0 when the catalogue does not know it. */
const KitTable *kitref_table(const char *tag);
int kitref_tables(void);
const KitTable *kitref_table_at(int i);

/* What a field's numbers mean. */
enum {
    KIT_SAYS_PLAIN = 0,
    /* The id of a record of another table (KitSays.tag). */
    KIT_SAYS_RECORD,
    /* A picture: archive * IMAGE_ARCHIVE_STRIDE + record (docs/fallkit.md, 13). */
    KIT_SAYS_PICTURE,
    /* A number with a name from a set (KitSays.names). */
    KIT_SAYS_NAMES,
    /* A weight in quarter-kilograms (an item template's: the longsword's 18 is 4.5 kg). */
    KIT_SAYS_QUARTER_KG
};
typedef struct KitSays {
    int says;
    const char *tag;
    int names;
} KitSays;

/* What field `field` of table `tag` means; KIT_SAYS_PLAIN for anything the catalogue does not name. */
void kitref_field(const char *tag, const char *field, KitSays *out);

/*
 * The references Use info walks (docs/fallkit.md, 14): field `field` of table `from` names a
 * record of table `to` by id. "id" as the field means the row's own id is the other table's
 * (a creature's rules row is the creature's id). How many; 0 past the last.
 */
int kitref_refs(void);
int kitref_ref_at(int i, const char **from, const char **field, const char **to);

/* The sets of named numbers. */
enum {
    /* An item group row's slot: FALL.EXE's equipment slots (play/state.h, EQUIP_*), -1 not worn. */
    KIT_NAMES_SLOT = 0,
    /* The 29 item groups (tables/itemdefs.h, ITEM_GROUP_*). */
    KIT_NAMES_GROUP,
    KIT_NAMES_SETS
};
int kitref_names(int set);
int kitref_name_value(int set, int i);
const char *kitref_name_at(int set, int i);
/* The name of value v in the set, "" when it has none. */
const char *kitref_name_of(int set, int v);

#endif
