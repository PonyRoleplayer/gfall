#ifndef FALLKIT_KIT_H
#define FALLKIT_KIT_H

#include "engine/core/df.h"

/*
 * FALLKIT's model (docs/fallkit.md, 4, 5, 9, 15..19): one game folder, its data files, the
 * book they merge into, and the active plugin's changes over it. No window: the GTK files only
 * call this, and the host test (apps/fallkit/check.c) runs all of it.
 *
 * The base is every file named in DATA\LOADORDR.TXT but the active plugin, merged by id and
 * field in load order after MAIN.DAT (apps/datfall/books.c, the game's rule). The active
 * plugin's own rows are read as changes over the base; editing adds changes; saving writes
 * them all, and only them, as DATA\<NAME>.DAT.
 *
 * A table is a kind, 0..kit_kinds()-1; a record is a kind and an id; a field is an index of
 * the kind's fields, 0 the id. Values go in and out as text: a whole number, a decimal for a
 * float, the text itself for a text field, and for an array the elements joined by ", ". They
 * are kept as the bytes a row holds, in the field's own type and size.
 *
 * One project at a time, in static state. Host only (DF_HOST).
 */

/* Files in DATA\ the kit lists, the master included. */
#define KIT_FILES 32
/* A file's name: eight characters, ".DAT" and the end (books.h's BOOKS_NAME). */
#define KIT_FILE_NAME 16
/* A plugin's stem at most: a DOS name (maindat.c's MOD_NAME_MOST). */
#define KIT_PLUGIN_STEM 8
#define KIT_KINDS 48
/* One field's bytes at most (a list's 64 four-byte values). */
#define KIT_VALUE 256
/* One field as text at most. */
#define KIT_TEXT 1024
#define KIT_PATH 512

/* ---- The game folder ---- */

/* Opens folder (holding ARENA2 and DATA). 1 when it opened; 0 and kit_error when it did not. */
int kit_open(const char *folder);
void kit_close(void);
const char *kit_error(void);
const char *kit_folder(void);
/* 1 when DATA\MAIN.DAT was missing or stale and the kit cooked one in memory. */
int kit_cooked(void);

/* ---- Data files (docs/fallkit.md, 5) ---- */

/* 0 is MAIN.DAT; then the files LOADORDR.TXT names, in order; then the other .DAT files in DATA\, by name; then a new active plugin not yet written. */
int kit_files(void);
const char *kit_file_name(int i);
df_u32 kit_file_size(int i);
/* 1 when the file is merged: MAIN.DAT, or named in LOADORDR.TXT. */
int kit_file_loaded(int i);
/* 1 when its bytes are a record file. */
int kit_file_ok(int i);
/* The records it carries, every table but its HEAD counted. */
int kit_file_records(int i);
/* The active plugin's file index, -1 for none. */
int kit_active(void);
const char *kit_active_name(void);
/* 1 when name is a plugin name the game reads: one to eight letters, digits or _ and -, ".DAT" or nothing after. */
int kit_plugin_name_ok(const char *name);
/*
 * The load order (names without MAIN.DAT, in order) and the active plugin (one of them, a new
 * name, or "" for none): LOADORDR.TXT written when the order changed, and everything reloaded.
 * The active plugin's unsaved changes are lost: the window asks first. 1 when it worked.
 */
int kit_set_files(const char *const *names, int n, const char *active);
/* The active plugin alone, the order as it is (a new name is added to the order when saved). */
int kit_set_active(const char *name);

/* ---- Tables ---- */

int kit_kinds(void);
const char *kit_kind_tag(int k);
const char *kit_kind_table(int k);
/* The kind of this tag, -1 for none. */
int kit_kind_of(const char *tag);
int kit_fields(int k);
const char *kit_field_name(int k, int f);
/* type is REC_INT, REC_UINT, REC_FLOAT or REC_TEXT; size one element's bytes; count the elements (1 for text). */
int kit_field(int k, int f, int *type, int *size, int *count);
int kit_field_of(int k, const char *name);

/* ---- Records ---- */

int kit_records(int k);
/* Record i of kind k in id order. */
df_i32 kit_record_id(int k, int i);
/* The index of that id, -1 when it is no record. */
int kit_record_index(int k, df_i32 id);
enum { KIT_REC_NONE = 0, KIT_REC_BASE, KIT_REC_CHANGED, KIT_REC_NEW };
int kit_record_state(int k, df_i32 id);
/* The row's name: its label field (kitref.h), else a name the kit makes (an item group place: "Weapons 10: Longsword"), else empty. */
void kit_record_label(int k, df_i32 id, char *dst, int cap);
/* The last file that sets any field of the record, the active plugin when it changes one. */
void kit_record_from(int k, df_i32 id, char *dst, int cap);

/* ---- Values ---- */

/* Element elem as text (the active plugin's value, else the base's, else the table's default). 0 when out of range. */
int kit_get(int k, df_i32 id, int f, int elem, char *dst, int cap);
/* Every element, joined by ", " (a text field's text). */
int kit_get_text(int k, df_i32 id, int f, char *dst, int cap);
/* A number field's element as an integer (a float truncated). */
int kit_get_int(int k, df_i32 id, int f, int elem, df_i32 *out);
/* The value below the active plugin. */
int kit_base_text(int k, df_i32 id, int f, char *dst, int cap);
/* 1 when the active plugin sets the field. */
int kit_field_changed(int k, df_i32 id, int f);
/*
 * Sets element elem from text, held to the field's type and size: 0 and nothing changed when the
 * text is no such number, out of range, or longer than a text field holds, or the field is the
 * id, or there is no active plugin. Each call is one undo step unless inside kit_step_begin/_end.
 * A value set back to the base's drops the change.
 */
int kit_set(int k, df_i32 id, int f, int elem, const char *text);
/* Every element from text: numbers with commas between, from the first, the rest as they were; a text field's text. */
int kit_set_text(int k, df_i32 id, int f, const char *text);
int kit_set_int(int k, df_i32 id, int f, int elem, df_i32 v);
/* What a refused kit_set was refused for, for the status bar. */
const char *kit_refusal(void);
void kit_revert_field(int k, df_i32 id, int f);
void kit_revert_record(int k, df_i32 id);

/* ---- New records (docs/fallkit.md, 15) ---- */

/* The id a new record of kind k would take: templates from ITEM_TEMPLATES_BASE, others after the highest; -1 when the table takes none (settings, lists, texts) or is full. Ids any file in DATA\ uses are skipped. */
df_i32 kit_next_id(int k);
/* A new record: a copy of record `from` (-1 for the table's defaults) at id (-1 for kit_next_id). Every field is the active plugin's. Its id, or -1. */
df_i32 kit_new_record(int k, df_i32 from, df_i32 id);
/* Removes a record new in the active plugin; a base record cannot be removed (0). */
int kit_remove_record(int k, df_i32 id);
/* The next free place of an item group: places run from 0 up to the first one missing. */
int kit_group_next(int group);
/*
 * Lists template t in group at its next place with this slot: an IGRP row. In the weapons group
 * a WPNS row for that place is made too, copied from weapon place `stats_from` (-1: zeros). The
 * IGRP id, or -1. One undo step.
 */
df_i32 kit_list_in_group(df_i32 t, int group, int slot, int stats_from);

/* ---- Undo (docs/fallkit.md, 19) ---- */

int kit_undo(void);
int kit_redo(void);
int kit_can_undo(void);
int kit_can_redo(void);
/* Calls between these are one step. */
void kit_step_begin(void);
void kit_step_end(void);

/* ---- The plugin ---- */

/* 1 when there are changes not saved. */
int kit_dirty(void);
/* Records the active plugin holds, in kind k (-1: every kind). */
int kit_plugin_records(int k);
/* The plugin as a record file's bytes: how many, 0 when dst is short or there is no active plugin. */
df_u32 kit_plugin_bytes(df_u8 *dst, df_u32 cap);
/* Writes DATA\<NAME>.DAT (through a .TMP, the old kept as .BAK), its pictures, and adds it to LOADORDR.TXT. 1 when written. */
int kit_save(void);
/* The plugin as dfrec text (docs/data.md): how many characters, 0 when dst is short. */
df_u32 kit_plugin_text(char *dst, df_u32 cap);

/* ---- Details, conflicts, use info, check (docs/fallkit.md, 9, 14, 17, 18) ---- */

typedef struct KitSource {
    /* The file, an index of kit_files. */
    int file;
    char value[96];
} KitSource;
/* Every loaded file that sets this field, in load order, the active plugin where it stands. How many. */
int kit_sources(int k, df_i32 id, int f, KitSource *out, int cap);
/* 1 and the file's name when a file after the active plugin in the load order sets this field too: it wins in the game. */
int kit_overridden(int k, df_i32 id, int f, char *by, int cap);

typedef struct KitUse {
    int kind;
    df_i32 id;
    int field;
} KitUse;
/* Records whose reference fields name this one (kitref_refs). How many. */
int kit_uses(int k, df_i32 id, KitUse *out, int cap);

typedef struct KitConflict {
    int kind;
    df_i32 id;
    int field;
    /* How many loaded files set it, and the one that wins. */
    int files;
    int winner;
} KitConflict;
/* Every field two or more loaded files set (the active plugin counted where it stands). How many, at most cap. */
int kit_conflicts(KitConflict *out, int cap);

enum { KIT_ISSUE_ERROR = 0, KIT_ISSUE_WARNING };
typedef struct KitIssue {
    int level;
    int kind;
    df_i32 id;
    char text[160];
} KitIssue;
/* Problems in the active plugin, errors first. How many, at most cap. */
int kit_check(KitIssue *out, int cap);

/* ---- Pictures a plugin brings (docs/fallkit.md, 13; kitpic.h makes them) ---- */

/* The archive number the active plugin's pictures go in, choosing one when it has none yet: the highest number under the texture cache's that no ARENA2 file and no other mod's file uses. -1 when none is free. */
int kit_picture_archive(void);
/* The same without choosing: -1 while the plugin has none. */
int kit_picture_archive_peek(void);
/* A picture of w x h palette indices added to that archive: its picture number (archive * IMAGE_ARCHIVE_STRIDE + record), -1 when it does not fit. Written with the plugin. */
df_i32 kit_picture_add(const df_u8 *index, int w, int h);
/* Records the plugin's archive holds, those already on disk included. */
int kit_picture_records(void);
/* A picture added and not yet saved, by its picture number: 1 with its indices (the kit's, not to be freed) and size; 0 when that number is none of them (the game's reader has it, or nothing does). */
int kit_picture_pending(df_i32 number, const df_u8 **index, int *w, int *h);

#endif
