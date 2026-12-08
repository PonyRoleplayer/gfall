#ifndef DF_MAINDAT_H
#define DF_MAINDAT_H

#include "engine/assets/recfile.h"

/*
 * MAIN.DAT and the .DAT files over it: Daggerfall's tables as records.
 * Read docs/data.md before editing.
 *
 * The first run cooks MAIN.DAT in DATA\ beside the exe: classic's tables that
 * live inside FALL.EXE (classic.c), and later what ARENA2's files hold,
 * read through formats/. Models, pictures, blocks and sounds stay in
 * ARENA2. At every start the game merges MAIN.DAT, then each file
 * LOADORDR.TXT names, into its tables by id (recfile.h): a new id adds a
 * record, an existing one takes the fields that file carries. Every one
 * of them sits in DATA\, LOADORDR.TXT too.
 *
 * Plain C: the programs and hostcheck run it. Reads go through the VFS
 * (ARENA2 must be mounted); maindat_start reads and writes beside it.
 */

/* The folder beside the program that holds MAIN.DAT, LOADORDR.TXT and the mods. */
#define MAINDAT_DIR "DATA"
#define MAINDAT_NAME "MAIN.DAT"
#define MAINDAT_ORDER "LOADORDR.TXT"
/* The importer's version. A change makes every MAIN.DAT stale, so the next start cooks it again. */
#define MAINDAT_VERSION 25

/* The tables a .DAT can carry, in the order the importer writes them. */
int maindat_table_count(void);
RecTable *maindat_table(int i);
/* A table by its chunk tag (ENEM) or its name in a tool's text (enemy); 0 for none. */
RecTable *maindat_find(const char *tag_or_name);

/*
 * Extra tables (docs/extending.md, 3): a chunk whose tag no table above has is a mod's own table. It is kept, merged by id and by field name like any other, and read by tag and
 * field name: by game code written for it, later by a script. The first file that brings a tag gives the table its fields. At most EXTRA_TABLES of them, EXTRA_BYTES of rows in
 * all and EXTRA_ROW_MOST bytes a row, kept for the process; a chunk past a limit is not kept, and the merge's log line counts it.
 */
#define EXTRA_TABLES 16
#define EXTRA_BYTES 65536u
#define EXTRA_ROW_MOST 512
RecTable *maindat_extra(const char *tag);
int maindat_extra_count(void);
/* A number or a text of an extra table's record, by the field's name: 1 and the value when the record and the field are there and of that kind (a float is rounded). */
int extra_int(const RecTable *t, df_i32 id, const char *field, int element, df_i32 *out);
int extra_text(const RecTable *t, df_i32 id, const char *field, char *out, int cap);

/*
 * A table the game registers (docs/extending.md, 3: a new table of the program's own in one call): its RecTable, the function that writes FALL.EXE's rows of it when
 * MAIN.DAT is cooked, and the one that binds the merged rows into what the code reads (either may be 0). From then on it is a table like the built-in ones: found by tag and
 * name, merged, cooked, bound by maindat_apply, shown and edited by the console's rec. Registered before MAIN.DAT is read (play/gamelists.c); at most GAME_TABLES; the same
 * table twice is once.
 */
#define GAME_TABLES 16
int maindat_register(RecTable *(*table)(void), int (*put)(RecPut put, void *ctx), void (*bind)(void));

/* Writes MAIN.DAT's bytes: its HEAD, then each table classic's data fills. */
int maindat_import(RecPut put, void *ctx);
/* 1 when bytes are not a MAIN.DAT this importer made from the ARENA2 mounted now. */
int maindat_stale(const df_u8 *bytes, df_u32 n);

/* Every table empty, and no file merged. */
void maindat_reset(void);
/*
 * One .DAT into the tables, after those merged so far. A file whose HEAD
 * needs one not merged yet is skipped whole. 0 when skipped or not a
 * record file; the log says why.
 */
int maindat_merge(const df_u8 *bytes, df_u32 n, const char *name);
/*
 * 1 when the tables hold what MAIN.DAT must give (every table some
 * records, the calendar its record) and no chunk was refused as damaged
 * since the last reset.
 */
int maindat_whole(void);
/* The files merged so far, in order. */
int maindat_merged(void);
const char *maindat_merged_name(int i);
/* After the last merge: hands the engine the values it takes from data: the weather's looks, the calendar. */
void maindat_apply(void);

/*
 * A program's start: DATA\MAIN.DAT beside the exe (the folder made when
 * missing), cooked when missing or stale, and cooked again once when it
 * merges damaged; then the files DATA\LOADORDR.TXT names, from DATA\,
 * then maindat_apply. A damaged mod is skipped with a log line. 0 when
 * MAIN.DAT cannot be written, or is damaged even as cooked:
 * maindat_error says what to do, for a person.
 */
int maindat_start(void);
const char *maindat_error(void);
/*
 * The settings that are off their defaults now, and the records edited in the game (maindat_edit), written as a mod: DATA\<name>.DAT beside the program, needing MAIN.DAT, a record a setting with its value alone
 * (docs/extending.md, Editing in the game). name is 1..MOD_NAME_MOST letters and digits. How many settings and edited fields it holds; 0 when nothing is changed (no file is written), -1 when the
 * name is no such name or the file could not be written. The file plays only once its name is in LOADORDR.TXT.
 */
#define MOD_NAME_MOST 8
int maindat_write_settings(const char *name);
/*
 * A record edited in the game (the console's `rec`; docs/extending.md, Editing in the game): the field named of the record id of a table (its tag or its name in text)
 * takes the value written as a mod's text has it (a number; numbers with commas between for an array, from its first; text to the end). A new id adds a record, as a mod's
 * does. The lookups are bound again at once, and the edit is remembered (at most EDITS_MOST of them, until the tables are reset) for maindat_write_settings, which writes
 * each as a record of that one field after the changed settings. 1 when done; 0 for no such table, field or number, a value out of the field's range, or no room.
 * The settings' own table is not edited this way: `setting` changes those.
 */
#define EDITS_MOST 256
int maindat_edit(const char *table, df_i32 id, const char *field, const char *value);
int maindat_edits(void);

#endif
