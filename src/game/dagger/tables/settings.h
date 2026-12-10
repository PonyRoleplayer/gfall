#ifndef GFALL_SETTINGS_H
#define GFALL_SETTINGS_H

#include "engine/assets/recfile.h"

/*
 * The game's settings: the rules' numbers a mod can change (docs/extending.md, 1; Morrowind's GMST). settings.def lists them, one line each; this header turns the list into an
 * index a setting (GS_<NAME>) and the two arrays the rules read, and settings.c into the GSET table's rows that MAIN.DAT carries and a mod overrides by name.
 *
 * A rule reads a setting through its old name: the header that owns the rule has `#define DYE_KEEP_CHANCE GSI(DYE_KEEP_CHANCE)`, so code written against the #define is
 * unchanged. The read is one load from a static array. The arrays hold the defaults from the first instruction of the program (static initialisers), so a program or a test that
 * never merges a MAIN.DAT plays by the defaults; settings_bind, after the last file is merged, puts in what the files say.
 *
 * Not for: an array's length, a bit, an id, anything a switch or a static initialiser needs at compile time, or a number in a per-face loop (extending.md says why).
 */

/* The most any count before a creature gives up may be set to: a keep row holds it in a byte of fours (play/combat/dungeon.c, FOE_ROW_GIVE_UP_UNIT). */
#define GS_GIVE_UP_LIMIT 1020

enum {
#define GS_INT(name, def, least, most, note) GS_##name,
#define GS_FLOAT(name, def, least, most, note) GS_##name,
#include "game/dagger/tables/settings.def"
#undef GS_INT
#undef GS_FLOAT
    GS_COUNT
};

extern int gs_int[GS_COUNT];
extern float gs_float[GS_COUNT];
/* A setting read by its name in settings.def: an integer one, a float one. */
#define GSI(name) (gs_int[GS_##name])
#define GSF(name) (gs_float[GS_##name])

/* A setting's row in GSET: id is setting_id(name); kind is REC_INT or REC_FLOAT; value is read for an integer setting, real for a float one. */
#define SETTING_NAME 40
#define SETTING_NOTE 72
typedef struct RuleSetting {
    df_u32 id;
    char name[SETTING_NAME];
    df_u8 kind;
    df_i32 value;
    float real;
    char note[SETTING_NOTE];
} RuleSetting;
extern const RecSchema setting_schema;
RecTable *setting_table(void);

/*
 * A name's record id: FNV-1a over the name in lower case, 31 bits, never 0. A record's id is an integer; a named thing (a setting, a mod's own named record) is its name's hash,
 * which dfrec computes when a section's id is a name. hostcheck checks that no two settings hash alike.
 */
df_u32 setting_id(const char *name);
/* The program's settings as GSET rows with their defaults, for the importer; how many (GS_COUNT). */
int settings_rows(RuleSetting *out, int cap);
/* Every setting back at its default. */
void settings_defaults(void);
/* After the last merge: each setting takes its row's value, held to its limits (a log line when held); one with no row keeps its default. How many were changed from the default. */
int settings_bind(void);
/* A setting's index by its name in either case, -1 for none; setting it live, held to its limits (the console's `setting`: 1 when i is a setting); whether it is off its default. */
int settings_find(const char *name);
int settings_set(int i, float value);
int settings_changed(int i);
/* The settings that are off their defaults as GSET rows of id and value alone: what a mod's file holds. How many were written, -1 when put failed. */
int settings_write_changed(RecPut put, void *ctx);
/* Setting i's name in a mod's text (lower case), its default and its limits (for an integer setting; a float's are read with settings_real). "" past the last. */
const char *settings_name(int i);
int settings_is_float(int i);
int settings_default(int i);
float settings_default_real(int i);
/* Its limits as settings.def gives them (an integer setting's, then a float's; the other kind's are 0), and its note: what a construction kit shows (docs/fallkit.md, 11). */
int settings_least(int i);
int settings_most(int i);
float settings_least_real(int i);
float settings_most_real(int i);
const char *settings_note(int i);

#endif
