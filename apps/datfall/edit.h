#ifndef DATFALL_EDIT_H
#define DATFALL_EDIT_H

#include "view.h"

/*
 * Edits (docs/extending.md, Editing; docs/data.md, The viewer): DATFALL writes. A field of a record shown in the Data tab is set to a value typed as a mod's text has it
 * (a number; numbers with commas between for an array, from its first, the rest as they were; text to the end), and the edits are written as a mod: a .DAT that needs
 * MAIN.DAT, a record chunk an edit with the record's id and that one field, in the field's own type and size as the book shows it. The book in memory is not changed: the
 * grid shows an edited field's value from here (edits_value) until the mod is in the load order and the program started again.
 *
 * Plain C over view.h and recfile.h, no window: the host check runs it.
 */
#define EDITS_MAX 256
/* The most bytes a field edited here may have, and the room of its value as text. */
#define EDIT_BYTES 256
#define EDIT_TEXT 192
/* The file DATFALL writes its edits to, in DATA\ beside the program. */
#define EDITS_FILE "EDITS.DAT"

/* Field `field` of row `row` of table `kind` of f takes the value text says. 1 when taken; 0 for the id field (0), a field too wide, a number that is none or does not fit
 * the field, more values than the array holds, text too long, or no room for another edit. The same field of the same record again replaces the edit. */
int edits_set(const DatFile *f, int kind, int row, int field, const char *text);
int edits_count(void);
void edits_clear(void);
/* The value an edit gave a field, as the grid shows it: 1 and the text when that field of that record (by the table's tag and the record's id as text) is edited. */
int edits_value(const char *tag, const char *id, const char *field, char *dst, int cap);
/* The edits as a mod's bytes, named self in its HEAD and needing MAIN.DAT: how many bytes, 0 when there is none or dst is too small. */
df_u32 edits_bytes(df_u8 *dst, df_u32 cap, const char *self);

#endif
