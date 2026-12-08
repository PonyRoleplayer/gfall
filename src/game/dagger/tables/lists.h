#ifndef GFALL_LISTS_H
#define GFALL_LISTS_H

#include "engine/assets/recfile.h"

/*
 * Lists: FALL.EXE's tables of plain numbers as records (docs/extending.md, 2; the arrays' analogue of settings.h). The game's rule tables that are arrays of numbers (a
 * guild's rank thresholds, a shop's stock by quality, the hours a building opens, a food's price) are generated from the exe into tables/[a-z]*data.h and read where they are
 * included. Each is registered here under a name (item_shape, shop_takes, guild_rank_primary: its data header's stem, then the array's own), cooked into MAIN.DAT's LIST table
 * with every other, and written back into the array itself from the merged rows after the last file: the code that reads g_shape[i] is unchanged and reads what the files
 * say. A mod changes a list's numbers; it cannot make one longer (the array's length is the code's).
 *
 * A row holds LIST_PART values, so a long list is several rows: id = list_id(name) + part. In a mod's text: [list guild_rank_primary], and [list combat_encounter+3] for a
 * later part; `value = 1, 2, 3` sets the row's values from its first.
 *
 * Registered by the game alone (game_lists_register, play/lists.c), before MAIN.DAT is read: a program that has not the game in it (dfrec, DATFALL, LEVELFALL) cooks a
 * MAIN.DAT without lists, and the game, finding fewer than it registered, cooks it again.
 */
#define NUMBER_LIST_NAME 32
#define LIST_PART 64
/* A list's id leaves its low byte for the part: at most LIST_PARTS_MOST parts, LIST_PART * LIST_PARTS_MOST values. */
#define LIST_PARTS_MOST 256
/* The most lists the game registers (a slot each; an array included by two files takes two). */
#define LISTS_MOST 256
typedef struct ListRow {
    df_u32 id;
    char name[NUMBER_LIST_NAME];
    /* Which LIST_PART values of the list these are, and how many values the whole list has. */
    df_u16 part, count;
    df_i32 value[LIST_PART];
} ListRow;
extern const RecSchema list_schema;
RecTable *list_table(void);

/* An array as registered: its name, where it lies, one number's bytes (1, 2 or 4) and whether it is signed, and the array's bytes in all (a table of rows is one run of numbers). */
typedef struct ListDef {
    const char *name;
    void *data;
    df_u8 size, is_signed;
    df_u32 bytes;
} ListDef;
/* n arrays registered; the same defs twice is once. The values they hold now are kept as FALL.EXE's own. */
void lists_register(const ListDef *defs, int n);
/* A name's id, part 0: the name's hash (setting_id) with its low byte clear. */
df_u32 list_id(const char *name);
/* The rows the registered lists make, for MAIN.DAT's wholeness, and those rows written (the importer). */
int lists_rows_expected(void);
int lists_put(RecPut put, void *ctx);
/* After the last merge (maindat_apply): every registered array back at FALL.EXE's values, then the merged rows' values over them. How many numbers differ from FALL.EXE's. */
int lists_bind(void);
/*
 * Texts: FALL.EXE's tables of words the same way (a condition's name, a shop's name pieces, a guild's rank titles, a crime's name): each array of strings is registered
 * under a name and cooked into MAIN.DAT's TXTS table, a row a string, id = text_id(name) + its place in the array; after the last merge each pointer of the array points at
 * its row's words. [text item_condition_name+3] in a mod's text, `value = ...` the words (under TEXT_VALUE characters). A string the exe leaves out (a null) has no row,
 * and stays null unless a mod gives it one.
 */
#define TEXT_VALUE 64
/* A text's id leaves its low twelve bits for the place: at most TEXT_PLACES strings an array. */
#define TEXT_PLACES 4096
typedef struct TextRow {
    df_u32 id;
    char name[NUMBER_LIST_NAME];
    df_u16 place;
    char value[TEXT_VALUE];
} TextRow;
extern const RecSchema text_schema;
RecTable *text_table(void);
typedef struct TextDef {
    const char *name;
    const char **data;
    int count;
} TextDef;
void texts_register(const TextDef *defs, int n);
df_u32 text_id(const char *name);
int texts_rows_expected(void);
int texts_put(RecPut put, void *ctx);
/* After the last merge, and after any edit: every registered string back at FALL.EXE's, then each one that has a row pointing at the row's words. */
void texts_bind(void);
int texts_count(void);

/* Lists registered, and the i-th's name ("" past the last), for the console and the tests. */
int lists_count(void);
const char *lists_name(int i);
/* 1 when two registered names have one id (hostcheck). */
int lists_clash(void);

#endif
