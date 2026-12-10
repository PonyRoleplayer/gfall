# FALLKIT, the GFALL construction kit

FALLKIT is a Linux program, written in C over GTK 3, for making mods for GFALL. It opens a game
folder, shows every table of `MAIN.DAT` and every mod over it, lets a modder change records,
add new ones and bring in pictures of their own, and saves the result as one mod file the game
loads from `DATA\LOADORDR.TXT`. It is what the Creation Kit is to Skyrim and the Construction
Set was to Morrowind and Oblivion, scaled to what GFALL lets a mod change today
(`docs/extending.md`).

This document is the design. It was written before the code. The last section, "Built", records
what the first version does and does not do, and is kept true as the kit grows.

Contents:

1. Why a kit, and what the examples do
2. What FALLKIT is and is not
3. A modder's session, start to finish
4. The game folder
5. Data files: the master, the plugins and the active one
6. The main window
7. The object window: categories and tables
8. The record list
9. The record editor
10. The editors made for one table
11. Game settings
12. Lists and texts
13. Pictures: seeing them, choosing them, bringing in new ones
14. Use info: what names a record
15. New records and their ids
16. Saving a mod
17. Checking a mod
18. Conflicts between mods
19. Undo
20. How the program is built
21. Tests
22. The order of the work
23. Not yet
24. Built

---

## 1. Why a kit, and what the examples do

GFALL's rules and tables live in `DATA\MAIN.DAT`, cooked on the first run from FALL.EXE's own
tables, and a mod is a `.DAT` beside it that carries only the fields it changes
(`docs/data.md`, `docs/extending.md`). Today a modder has three ways to make one:

- `dfrec`, a command-line tool: write a text file, build it into a `.DAT`. Exact and
  scriptable, but blind: a modder has to know that a template's `dropped_image` of 32513 is
  record 1 of `TEXTURE.254`, that a group's places must have no gap, and which of the 288
  templates is the longsword.
- The game's console: `setting`, `rec` and `modsave`. Good for tuning while playing, poor for
  making anything new.
- DATFALL, the Windows 98 construction set on the disc: browses every table and writes one
  field at a time into `DATA\EDITS.DAT`. It runs on the target, in a 640 × 480 world with
  Win32 controls, and cannot add a record.

None of them shows what a change *means*: which picture a number points at, what a creature
looks like walking, how heavy a dwarven longsword comes out, which groups a template is rolled
from, or whether two mods fight over the same field. A construction kit is that view.

### What Bethesda's kits do

Morrowind's TES Construction Set, Oblivion's, and Skyrim's Creation Kit are built the same way:

- **Data files.** A dialog lists every master (`.esm`) and plugin (`.esp`) in the data folder.
  The modder ticks the ones to load and sets one as **active**. Everything they change goes into
  the active plugin; the masters are never written.
- **The object window.** A tree of record types on the left (Actors, Items, Magic, World
  Objects, Miscellaneous, Game Settings), and on the right the records of the type chosen: id,
  name, a few key columns, a mark on the ones the active plugin changed.
- **Record dialogs.** Double-clicking a record opens a form made for its type: a weapon shows
  damage, speed, reach, value, weight and its model in a turning preview; an NPC shows its race,
  class, face and inventory. Fields that name other records are drop-downs of those records.
- **The render window.** A 3D view of a cell, where objects are placed by dragging.
- **Game settings.** A searchable list of every GMST (`fJumpHeightMin`, `iLevelUpMult`...),
  each with its value, edited in place.
- **Use info.** Right-click a record to see every other record that names it.
- **New and duplicate.** Changing a record's id and saving makes a new record, so the usual way
  to make a new sword is to open the old one, rename its id, change what differs.
- **Details.** For the record chosen, which loaded file last changed it: the conflict view.
- **Check for errors.** A pass that reports records naming something missing.
- **Leveled lists**, the tables things are rolled from, edited as lists of entries with levels.
- **Loose files.** Textures and meshes in the data folder override the archives' by path, so a
  new picture is a new file, named from a record.

### What GFALL has of each

| Bethesda | GFALL | FALLKIT |
|---|---|---|
| `.esm` master | `DATA\MAIN.DAT` | read only, cooked in memory if missing |
| `.esp` plugin | a mod's `.DAT` named in `LOADORDR.TXT` | listed, loaded, one active |
| record types | tables by tag: `TMPL`, `IGRP`, `ENEM`... | the object window's tree |
| GMST | settings, `GSET` (542 of them) | the settings window |
| leveled lists | item groups (`IGRP`) and loot tables (`LTBL`) | group and loot editors |
| loose textures | `DATA\TEXTURES\TEXTURE.###` | picture browser and import |
| meshes | ARCH3D in `ARENA2` | shown later (section 23); not moddable yet |
| scripts, quests, dialogue | QBN/QRC quests in `ARENA2` | not moddable yet |
| cells, the render window | RMB and RDB blocks | not moddable yet |

So FALLKIT is the object window, the record dialogs, game settings, leveled lists, use info,
details, check for errors and the data files dialog, with a picture browser in place of the
render window. The render window waits until places can be modded (section 23).

## 2. What FALLKIT is and is not

**It is** a native Linux program, built on the host with `gcc` and GTK 3, from the same C as
the game's host build (`make hostcheck`). It links the game's own record reader
(`src/engine/assets/recfile.c`), MAIN.DAT's tables and cook (`src/game/dagger/tables/`), the
picture readers (`src/game/dagger/formats/`) and DATFALL's windowless parts (`apps/datfall/`:
the parsed record file, the load-order merge, creature poses, paper dolls, weapons made in a
material, the atlas). What the game reads is what the kit shows, because it is the same code.

**It is not** a period program. It never goes on the disc, never runs on Windows 98, and the
`pe_check` rules (no SSE, two imports, gnu90) do not apply to its window code. Its model files
(section 20) keep the project's gnu90 C so the host test builds them with the same flags as
every other host file.

**It does not change the game's formats.** Everything it writes is a record file `dfrec`
could have built, or a `TEXTURE.###` the game's reader already reads. A mod made with the kit
loads in a GFALL that has never heard of the kit.

**It never writes `ARENA2`, and never writes `MAIN.DAT`.** ARENA2 is read in place
(`docs/data.md`, the rule that the original files are never copied). MAIN.DAT is the game's,
cooked by the game; the kit cooks one in memory when a folder has none, and saves only mods.

**It does not replace dfrec or DATFALL.** dfrec stays the scriptable path and the round-trip
test; DATFALL stays the browser on the target. The kit can export a mod as dfrec text (section
16), so a mod made by hand and a mod made by clicking are the same thing.

**It costs the game nothing.** No byte of the game, no frame on the 233, changes for it.

## 3. A modder's session, start to finish

The kit's first version is judged by whether these five jobs can be done without a text
editor, a hex dump or a look at the source.

### A new sword

1. *File → Open game folder* and choose the folder holding `ARENA2` and `DATA`.
2. *File → Data Files*: tick nothing new, type `SWORDS` as a new active plugin, OK.
3. In the object window, *Items → Item templates*. Type `long` in the filter: Longsword shows.
4. Select it. The editor shows its name, weight, value, condition, variants, flags, its dropped
   picture (the sword lying on the ground) and its inventory picture, and on the Use info tab
   the item group place that lists it (*Weapons*, place 10) and its weapon stats row.
5. *Edit → Duplicate* (Ctrl+D). A new template appears with the next free id, 288 or above,
   every field copied, marked **new** in the list.
6. Rename it `Runeblade`, raise its value, pick another inventory picture with the picture
   chooser (or bring in a new one: section 13).
7. On the editor's *Groups* box, *List in group…* → *Weapons*. The kit adds an `IGRP` row at
   the group's next free place and a `WPNS` row for that weapon place, copied from the
   longsword's, so the blade has damage and a swing sound. The made-in-materials table under
   the preview shows its weight, value and condition in iron through daedric.
8. *File → Save* (Ctrl+S). The kit writes `DATA\SWORDS.DAT` and adds `SWORDS.DAT` to
   `LOADORDR.TXT`. In the game the blade can be rolled in shops and loot.

### A new shirt

The same, under *Men's clothing*: duplicate a shirt, change its name, list it in group 6 at
the next free place. The group row's `slot` is chosen from the list of equipment slots by name
(Chest, Legs, Feet...), not typed as a number. The paper-doll picture is the template's
inventory picture plus the body shape the game adds for each race; the preview shows it on a
Breton and on an Argonian.

### Retuning the game

*View → Game Settings*. Filter `chance`; every setting whose name has the word shows with its
value, its default, its least and most, and the note from `settings.def`. Change three.
Settings held off their default are bold; *Reset* puts one back. Save: the mod holds three
`GSET` rows of id and value.

### A tougher creature

*Actors → Creatures*, choose the Orc. The preview walks: five views turning, walk, attack,
hurt, stand and corpse from its `ENEM` row's archives. Raise its health and its level range in
the form; its `FOED` row (the rule numbers the combat code reads) is one click away on the Use
info tab. The encounter tables that roll it are listed there too.

### A picture of one's own

*View → Pictures*, then *Import…*: choose a PNG. The kit matches each pixel to the nearest
colour of the game's palette, makes clear what was transparent, shows the result beside the
original, and writes it as a record of a `TEXTURE.###` in `DATA\TEXTURES\` at an archive number
no ARENA2 file uses. Its picture number (`archive × 128 + record`) is then one click away for
any template's picture field.

## 4. The game folder

A game folder is what GFALL.EXE sees beside itself:

```
game/
  ARENA2/            the original data, read only (a link is fine)
  DATA/
    MAIN.DAT         cooked by the game on its first run
    LOADORDR.TXT     the mods to load, one name a line, in order
    SWORDS.DAT       a mod
    TEXTURES/
      TEXTURE.499    a mod's pictures
```

The kit mounts `game/ARENA2` as the virtual file system's root (`vfs_mount`), as the game does,
so `fs_read_beside("DATA\\MAIN.DAT")` and every other "beside the program" path land in
`game/DATA/`. On Linux the backslashes in those names are plain characters the host file layer
turns into slashes (`src/engine/platform/fs.c`).

**When `DATA\MAIN.DAT` is missing** (a folder that has never run the game) the kit cooks one in
memory with `maindat_import`, after registering the tables the game registers
(`game_lists_register`: lists, texts, creature and disease definitions). So the kit sees the
same 34 + 4 tables the game does. It does not write that MAIN.DAT; the game will cook its own,
byte for byte the same, on its first start. The status bar says *MAIN.DAT cooked in memory*.

dfrec's `import` and DATFALL do not register the game's own tables today, so their MAIN.DAT
lacks `LIST`, `TXTS`, `FOED` and `DISD`. The kit does not share that gap; section 23 notes it
for dfrec.

**A folder the kit cannot use** (no `ARENA2`, no `TEXTURE.000`, an unreadable MAIN.DAT) is
refused with the reason, and the kit offers the folder chooser again. The last folder opened is
remembered in `~/.config/fallkit/fallkit.ini`, with the window's size and panes.

## 5. Data files: the master, the plugins and the active one

*File → Data Files* opens a dialog listing:

- `MAIN.DAT`, always first, always loaded, never active (greyed tick).
- Every `.DAT` in `DATA\` in `LOADORDR.TXT`'s order, ticked; then every other `.DAT` in the
  folder, unticked, by name. Each line shows the file's size, the number of records it carries
  per table, and what its `HEAD` says it needs.
- *Up* and *Down* move a ticked file in the order. *Set active* makes the chosen file the
  active plugin. *New plugin* asks for a name: eight letters or digits, the DOS name the game
  reads (`MOD_NAME_MOST`), `.DAT` added.

**OK writes `LOADORDR.TXT`** when the ticks or the order changed (a comment line naming the
kit, then one name a line), and reloads.

**What the kit merges.** The *base* is every ticked file except the active one, merged in load
order by id and field (`apps/datfall/books.c`, the same rule as `maindat_merge`). The active
plugin's own rows are then read as the kit's *changes* over that base: every field it carries
for every record it carries. Editing adds to those changes; saving writes them all back. So
opening an existing mod as active and saving it without touching anything writes the same
records again.

The active plugin is put last in `LOADORDR.TXT` when it is new. When it already stands earlier
in the order, it stays there; a later file that sets the same field wins in the game, and the
kit says so on that field (section 18).

**No active plugin** is allowed: the kit then browses only, and every editing command is off.

## 6. The main window

```
+----------------------------------------------------------------------------------+
| File  Edit  View  Help                                                           |
| [Data Files] [Save] | [New] [Duplicate] [Revert] [Undo] [Redo] | [Settings]      |
| [Pictures] [Check] [Map]                        Active: SWORDS.DAT (unsaved)     |
+----------------------+---------------------------+-------------------------------+
| Object window        | Filter: [long          ] | Record: template 288 (new)    |
|                      |---------------------------|  ___________   ___________    |
| v Items              |  ID   Name       Value  * | | dropped   | | inventory |   |
|     Item templates   |  139  Longsword  80       | |  picture  | |  picture  |   |
|     Item groups      |  288  Runeblade  400    N | |___________| |___________|   |
|     Weapon stats     |                           |  [Form] [Use info] [Details]   |
|     Metals           |                           |  name       [Runeblade     ]   |
|     Loot tables      |                           |  weight     [ 10  ] 2.5 kg     |
|     Weapons (classic)|                           |  value      [ 400 ]            |
|     Armour  (classic)|                           |  condition  [1200 ]            |
|     Materials        |                           |  dropped    [254]/[ 1] [Pick]  |
| > Actors             |                           |  ...                           |
| > Characters         |                           |  Groups: Weapons place 21      |
| > Magic              |                           |  [List in group...]            |
| > World              |                           |  Made in: iron 2.5 kg 400 ...  |
| > Game settings      |                           |                                |
| > Lists and texts    |                           |                                |
| > Mod tables         |                           |                                |
+----------------------+---------------------------+-------------------------------+
| 288 templates, 1 new, 2 changed | MAIN.DAT + FINERY.DAT, active SWORDS.DAT        |
+----------------------------------------------------------------------------------+
```

Three panes side by side (GtkPaned, sizes remembered): the object window, the record list, the
record editor. The toolbar repeats the commands used most. The status bar names the loaded
files and counts what the active plugin holds.

Keys: Ctrl+O open folder, Ctrl+L data files, Ctrl+S save, Ctrl+N new record, Ctrl+D duplicate,
Ctrl+Z / Ctrl+Y undo and redo, Ctrl+F the filter, Ctrl+G game settings, Ctrl+P pictures, F5
check, Delete in the record list removes a new record (a base record cannot be removed: section
23; Delete is the list's key, not a menu accelerator, so it still deletes text in a field). The
title bar carries a `*` while there is something unsaved, and closing asks first.

## 7. The object window: categories and tables

Every table of the merged book is in the tree under a category, with its row count. The kit
names each table in words and knows a few things about it (a catalogue in
`apps/fallkit/kitref.c`):

| Category | Tag | Table | Shown as | Label field | New rows used by the game |
|---|---|---|---|---|---|
| Items | `TMPL` | template | Item templates | name | yes, from id 288 |
| Items | `IGRP` | itemgroup | Item groups | (its template's name) | yes, at a group's next place |
| Items | `WPNS` | weaponstat | Weapon stats | (the weapon at that place) | yes, for a new weapon place |
| Items | `METL` | metal | Metals | name | no: ten metals |
| Items | `LTBL` | loottable | Loot tables | (index) | no: 21 lists |
| Items | `ITEM` | item | Items (classic) | name | no |
| Items | `WEAP` | weapon | Weapons (classic) | (item name) | no |
| Items | `ARMR` | armor | Armour (classic) | (item name) | no |
| Items | `MATL` | material | Materials | name | no |
| Items | `LOOT` | loot | Loot (classic) | | no |
| Items | `LDUN` | dungeon_loot | Dungeon loot | | no |
| Actors | `ENEM` | enemy | Creatures | name | no |
| Actors | `FOED` | foedef | Creature rules | (creature name) | no |
| Actors | `ENCT` | encounter | Encounter tables | | no |
| Actors | `ESPL` | foespell | Creature spells | | no |
| Characters | `RACE` | race | Races | name | no |
| Characters | `CLAS` | class | Classes | name | no |
| Characters | `SKIL` | skill | Skills | name | no |
| Characters | `NAME` | name | Name pieces | | yes |
| Magic | `EFCT` | effect | Spell effects | name | no |
| Magic | `SPEL` | spell | Spells | name | no |
| Magic | `DISE` | disease | Diseases (classic) | name | no |
| Magic | `DISD` | diseasedef | Disease rules | (disease name) | no |
| World | `BLDG` | building | Buildings | | no |
| World | `CRIM` | crime | Crimes | | no |
| World | `HOLI` | holiday | Holidays | name | no |
| World | `GILD` | guild | Guilds | name | no |
| World | `QUES` | quest | Quests offered | name | no |
| World | `WTHR` | weather | Weather odds | | no |
| World | `WLOK` | look | Weather looks | | no |
| World | `CMON` | month | Months | name | no |
| World | `CWEK` | weekday | Weekdays | name | no |
| World | `CALE` | calendar | Calendar | | no |
| Game settings | `GSET` | setting | Game settings | name | no: the code's 542 |
| Lists and texts | `LIST` | list | Number lists | (name) | no |
| Lists and texts | `TXTS` | text | Text lists | (name) | no |
| Mod tables | any other | as declared | its table name | first text field | the mod's own reader |

"New rows used by the game" is what each table's binder does with an id it has never seen. A
table marked *no* still takes a new row (the format merges any id), but the game reads only the
rows its code expects, so the kit warns when one is made: *The game reads FALL.EXE's rows of
this table; a new row is kept in the mod but not used.* The column is the kit's catalogue and
is checked against the binders when a table learns to grow (`docs/extending.md`).

A table the catalogue does not know (a later version's, or a mod's own: `maindat_extra`) shows
under *Mod tables* by its tag and table name, with the generic editor.

## 8. The record list

The middle pane lists the records of the table chosen, in id order:

- **Columns**: the id; the label (the table's label field, or the name a reference resolves
  to, so an item group row reads *Weapons 10: Longsword*); two to four key fields the catalogue
  names for the table (a template's weight, value and variants; a creature's level and health);
  and **From**, the last file that set any field of the record.
- **Marks**: *N* for a record new in the active plugin, *C* for one the active plugin changes,
  *!* for one where a file after the active plugin also sets a field the active one sets.
  New records are drawn bold, changed ones in the accent colour.
- **The filter** above matches the id, the label and every text field, case folded, as you
  type. A filter of `#` and a number goes to that id. *Changed only* shows the active plugin's
  records alone.
- Columns sort by clicking their heads. Selecting a row fills the editor; double-clicking it
  focuses the editor's first field.

## 9. The record editor

The right pane edits the record chosen. It has a preview strip on top (only for tables with
pictures) and three tabs.

### The form

One line per field of the table's schema, in schema order:

- The **id** is shown, never edited: a record's id is what it is. New records get theirs when
  made (section 15).
- **Whole numbers** are spin buttons held to the field's type and size: a `u8` 0..255, an `i16`
  -32768..32767. Typing a number out of range is refused, with the range in the tooltip.
- **Floats** are entries that accept a decimal number.
- **Text** fields are entries held to the field's size less one (the terminating zero).
- **Arrays** (a field with a count above 1: a loot table's 15 chances, a list's 64 values) are a
  row of small spin buttons, wrapped, with the element's index in each tooltip. Lists show all 64.
- **References**: a field the catalogue knows names a record of another table (an item group's
  `template`, an encounter's creature kinds, a creature's spells) is a drop-down of that table's
  records by label, with the raw number beside it. Choosing one sets the number; a number with no
  such record shows *(missing)* in red.
- **Pictures**: a field holding `archive × 128 + record` (a template's `dropped_image` and
  `inventory_image`) is two spin buttons, archive and record, a small thumbnail, and *Pick…*,
  which opens the picture browser in choosing mode (section 13).
- **Named numbers**: a field whose numbers have names (an item group's `slot`; a creature's
  type) is a drop-down of the names, the number beside.
- **Units**: where the catalogue knows one, the field's meaning follows it in grey: a weight in
  quarter-kilograms shows *2.5 kg*, a duration in minutes shows *1 h 30 min*.

Each field has a **revert** button (a small arrow) when the active plugin changes it, putting it
back to the base value; the field's name is bold while changed. *Edit → Revert record* reverts
every field of the record. Changes are applied as soon as a field loses focus or Enter is
pressed; each is one undo step (section 19).

A field a mod added to a known table (a new field name in a mod's chunk) shows after the
schema's own, with its type as the mod declared it, and a note that the game's reader ignores
it unless a later version knows the name.

### Use info

Every record of every table whose reference fields name this one (section 14), as a list of
table, id and label. Double-clicking one goes to it. For a template this lists its group places
and loot that rolls it; for a creature its encounter tables and its rules row.

### Details

Each loaded file that carries this record, in load order, with the fields it sets and their
values, and the value the game ends with. A field set by more than one file is highlighted, and
a field the active plugin sets that a later file also sets is red: the game will use the later
file's value.

## 10. The editors made for one table

The generic form edits any table. A few tables have more, because the numbers mean something
the modder needs to see.

**Item templates (`TMPL`).** The preview strip shows the dropped picture and the inventory
picture, and for armour and clothing (templates listed in groups 2, 6, 12) the variants as a
strip and the body shapes: the inventory picture is `inventory_image + body_shape × 128`, and
armour adds `ARMOR_MALE_OFFSET × 128` for a man (`play/items/inventory.c`). Under the form, the
**Groups** box lists every group place that holds the template and *List in group…*, which adds
an `IGRP` row at the chosen group's next free place (and a `WPNS` row copied from a chosen
weapon when the group is Weapons). For a weapon, a **made in** table gives its weight, value and
condition in each metal (`apps/datfall/made.c`, the game's sums over `METL`).

**Item groups (`IGRP`).** The id is split into *group* (named: Weapons, Men's clothing...) and
*place*. The template is a drop-down by name with its picture beside it; the slot is a
drop-down of the equipment slots by name. The list of the group's places shows below, and a
gap in it is flagged: the game reads a group's places from 0 up to the first one missing, so a
place after a gap is never rolled.

**Weapon stats (`WPNS`).** Its weapon's name and picture from the group place it belongs to;
the skill as a drop-down of the weapon skills; the damage range drawn as a bar.

**Metals (`METL`).** The ten metals side by side: each one's share of the material roll as a
bar of the whole, so a change to one share shows what the others lose.

**Loot tables (`LTBL`).** The 15 chances drawn as bars, each column named by what it rolls.

**Creatures (`ENEM`).** The preview animates the creature: pose (walk, attack, hurt, stand,
corpse) and view (front, front-side, side, back-side, back, with the game's mirrors) chosen by
buttons, at the record's own frame rate (`apps/datfall/beast.c`, the same records the game's
entities use, `docs/entities.md`). Its `FOED` row and its encounter tables are on Use info.

**Races (`RACE`).** The paper doll from the race's own picture fields (body, head, arms...), so
a mod that points a race at other pictures shows them (`apps/datfall/paper.c`), and the heads
of that race as a strip.

**Classes, skills, spells, effects.** References by name: a class's skills, a spell's effects.

## 11. Game settings

*View → Game Settings* (Ctrl+G) is the GMST window: all 542 settings in one list.

- Columns: name (as a mod's text writes it, lower case), value, default, least, most, the note
  from `settings.def`, and From.
- The filter matches the name and the note.
- The value is edited in the list itself; it is held to the setting's limits as the game would
  hold it (`settings_set`), and a value outside them is refused with the limits shown.
- Settings off their default are bold; *Reset to default* puts the chosen ones back (a change
  in the active plugin, so a mod can reset what an earlier mod changed).
- Floats show as decimals, integers as integers; the kind comes from the setting itself.

A mod holds only the settings it changes (`settings_write_changed` writes them the same way),
as `GSET` rows of id and value: the id is the name's hash (`setting_id`), so a mod made with the
kit and one written by hand in dfrec as `[setting name]` are the same rows.

## 12. Lists and texts

Number lists (`LIST`) and text lists (`TXTS`) are the tables of `tables/*data.h` and the
hand-written ones, registered by name (`docs/extending.md`). Their rows are keyed by the name's
hash plus a part or place, so the kit shows them by **name**: the list *guild_rank_primary*, part
0, its 64 values in a grid; the text list *month_names*, place 3, its string. The name comes from
the registered definitions (`lists_register`, `texts_register`), which the kit has because it
links the same tables and calls `game_lists_register`.

## 13. Pictures: seeing them, choosing them, bringing in new ones

### The picture browser

*View → Pictures* (Ctrl+P) opens a window:

- **Left**: every `TEXTURE.###` the game can open, with its record count; an archive a mod
  brings (`DATA\TEXTURES\`) is marked and listed first.
- **Middle**: the chosen archive's records as thumbnails, each at most 64 pixels a side, with
  its record number.
- **Right**: the chosen record at its size, two or four times larger with no smoothing; its
  width, height, offset, frames and scale; animated records play at their frame time. The
  picture number used by item fields (`archive × 128 + record`) is shown and copied with one
  click.

Pictures are decoded by the game's own reader (`texture_load_frame`) and coloured with the
palette the game draws them with (`ART_PAL.COL`, as `places/dunstream.c` and DATFALL do).
Index 0 is transparent and drawn over a checkerboard.

**Choosing mode.** Opened from a picture field's *Pick…*, the browser has *Use this picture*,
which writes the number into the field and closes.

### Bringing in a picture of one's own

*Import…* in the browser takes a PNG (or any picture GdkPixbuf reads) and makes it a record of a
mod's own archive:

1. **Size.** A record is written uncompressed, rows of 256 bytes as Daggerfall's files have them
   (`texture.c`, `read_uncompressed`), so a picture is at most 256 × 256. A larger one is
   refused with the size; the kit does not scale pictures behind the modder's back.
2. **Colours.** Each pixel becomes the palette index whose colour is nearest in RGB, searched
   over indices 1..255; a pixel whose alpha is under half becomes index 0, transparent. The
   dialog shows the original and the result side by side, so a picture that loses too much to
   the palette is seen before it is saved.
3. **The archive.** The picture goes into the active plugin's archive: a `TEXTURE.###` in
   `DATA\TEXTURES\` whose number no ARENA2 file uses and that is under the texture cache's
   `FILE_CACHE` (512) and no other plugin claims. The first import picks the highest free number;
   the plugin remembers it in a small chunk of its own, `KITP` (`kitpictures`: the archive's
   number and its record count), which the game keeps as a mod's table and never reads
   (`maindat_extra`). Later imports add records to the same archive, and the browser lists it
   first as *this plugin's*. A picture brought in shows everywhere at once (the form's thumbnails,
   the browser) and is written as a file when the plugin is saved.
   An item picture's record must stay under 128 (`IMAGE_ARCHIVE_STRIDE`), so an archive holds
   at most 128 records for items.
4. **Never an original's number.** The kit does not write an archive that replaces an ARENA2
   file: that would copy the original pictures into a mod (`docs/data.md`). A mod that wants a
   new look for an old thing points the thing's record at a new picture instead.

The archive file is written when the mod is saved (section 16), with the records imported so
far. The kit's writer and the game's reader are tested against each other (section 21).

Animated records (several frames, the flames and the creatures) and the RLE forms are read but
not written in the first version (section 23).

## 14. Use info: what names a record

The catalogue lists the fields that name a record of another table:

| From | Field | Names |
|---|---|---|
| `IGRP` | `template` | `TMPL` by id |
| `IGRP` | id's group | a group (named, not a table) |
| `WPNS` | id | the weapon at `IGRP` group 3, that place |
| `FOED` | id | `ENEM` by id |
| `DISD` | id | `DISE` by id |
| `ENCT` | creature kinds | `ENEM` by id |
| `ESPL` | creature | `ENEM` by id |
| `WEAP` | id | `ITEM` by id |
| `ARMR` | id | `ITEM` by id |
| `CLAS` | skills | `SKIL` by id |

Use info walks these for the record chosen. A reference the catalogue does not know is not
listed; the table grows as editors are written.

## 15. New records and their ids

*Edit → New record* (Ctrl+N) makes a record with the table's defaults (zeros, or the schema's
defaults where the game has them, as a merge would: `docs/data.md`). *Edit → Duplicate* (Ctrl+D)
copies every field of the record chosen. Either way the new record is wholly the active
plugin's: every field is written when saved, so it does not depend on the file it was copied
from.

**Ids by table:**

- `TMPL`: the lowest id from `ITEM_TEMPLATES_BASE` (288) up that no loaded file and no change
  uses, under `ITEM_TEMPLATES_MOST` (512).
- `IGRP`: chosen as a group and its next free place (`group × 256 + place`), under
  `ITEM_GROUP_KINDS_MOST` (128) places.
- `WPNS`: the weapon place of the `IGRP` row it goes with.
- Any other table: the highest id loaded, plus one.
- Named tables (`GSET`, `LIST`, `TXTS`): no new records; their rows are the code's.

**Ids and other mods.** Two mods that each add template 288 overwrite each other: the format has
no per-mod name space yet (section 23). The kit lowers the chance: a new id skips every id any
file in `DATA\` uses, ticked or not, and *Check* reports an id the active plugin shares with
another file there.

A record new in the active plugin can be removed (Delete). A record of the base cannot: the
format has no way to say a row is gone (section 23).

## 16. Saving a mod

*File → Save* (Ctrl+S) writes the active plugin to `DATA\<NAME>.DAT`:

- A `HEAD` chunk: the mod's own name (`REC_HEAD_SELF`) and `MAIN.DAT` as what it needs
  (`REC_HEAD_NEEDS`), as `edits_bytes` and dfrec write them.
- For each table, the records the active plugin holds, grouped so that records changing the same
  fields share one chunk: a chunk's schema is the id and those fields, each in its own type and
  size, laid out on its own alignment. The merge sets a chunk's fields on every row it carries,
  so records that change different fields are in different chunks. A new record carries every
  field.
- Nothing the active plugin does not change. A field changed and then put back to the base value
  is dropped.

The file is written to `DATA\<NAME>.TMP` first and moved over the old one (`fs_move`), so a
failed write never leaves half a mod; the old file is kept as `<NAME>.BAK`. When the plugin is
not yet in `LOADORDR.TXT` it is added at the end. Imported pictures are written to their
`TEXTURE.###` in the same save.

*File → Export as text* writes the active plugin as dfrec text (`[table id]`, then `field =
value` lines, names for settings, lists and texts), so it can be read, diffed, kept in git, and
built again with `dfrec build`. The round trip (kit → `.DAT` → `dfrec dump` → `dfrec build` →
same records) is tested (section 21).

## 17. Checking a mod

*View → Check* (F5) lists problems in the active plugin, each with the record it is about
(double-click to go there):

- **Errors** (the game will do something wrong):
  - a reference to a record that is in no loaded file (an item group naming a missing template);
  - a gap in an item group's places before a place the plugin adds;
  - a picture number whose archive or record does not exist;
  - a group place at or past `ITEM_GROUP_KINDS_MOST`, a template id at or past
    `ITEM_TEMPLATES_MOST`;
  - a setting outside its limits (the game holds it, with a log line).
- **Warnings** (probably not what was meant):
  - a new record in a table whose new rows the game does not use;
  - an id the plugin adds that another file in `DATA\` also uses;
  - a field the plugin sets that a later file in the load order also sets;
  - a new template listed in no group (nothing will ever roll it);
  - a weapon place with no `WPNS` row (it strikes with no damage).

Saving does not wait on the check: a mod with warnings is a legitimate mod.

## 18. Conflicts between mods

Two mods conflict on a field when both set it; the later one in `LOADORDR.TXT` wins, field by
field (`docs/data.md`). The kit shows conflicts three ways: the *!* mark in the record list, the
Details tab (section 9), and *View → Conflicts*, a list of every record where two or more loaded
files set the same field, with the winner. Nothing is merged automatically; the modder decides
by changing the order in Data Files or by setting the field in their own plugin.

## 19. Undo

Every change is one step on an undo stack: a field set, a record made, duplicated, reverted or
removed, a group place listed. Ctrl+Z undoes, Ctrl+Y redoes. The stack is the model's, not the
window's, so it is tested on the host. It is emptied when another plugin is made active. A step
remembers the field's whole value before and after, so undoing an array edit puts back every
element.

## 20. How the program is built

### Files

```
apps/fallkit/
  kit.h  kit.c       the model: the folder, data files, the base book, changes, new records,
                     undo, saving, export, details, conflicts, use info, check. No GTK.
  kitref.h kitref.c  the catalogue: categories, names, labels, key columns, references,
                     named numbers, units, which tables grow. No GTK.
  kitpic.h kitpic.c  pictures to RGBA and back: a TEXTURE record or frame, a CIF frame,
                     a creature pose; nearest-palette import; the TEXTURE.### writer. No GTK.
  check.c            the host test of the three above (build/fallkit-host).
  main.c             GTK: the application, the main window, menus, toolbar, object tree,
                     record list, status bar, the folder chooser.
  form.c             GTK: the record editor, its form, the table editors and previews.
  wins.c             GTK: Data Files, Game Settings, Pictures, Import, Check, Conflicts.
  gui.h              what the three GTK files share.
```

The model files (`kit*.c`) and `check.c` are gnu90 C built with `HOST_CFLAGS`, like dfrec, so
the project's rules hold where the game's code is linked. The GTK files are built with
`-std=gnu99` and `pkg-config --cflags gtk+-3.0`, because GLib's headers need C99, and they call
only the model: they never read a record file, a table or a picture themselves.

The kit links `HOST_SRC` (the engine's host build, every Daggerfall format and table, and the
play layer, for `game_lists_register`), `tests/host_card.c` (the host's fake Glide card, as
dfrec does), and DATFALL's windowless files: `view.c`, `books.c`, `beast.c`, `paper.c`,
`made.c`, `means.c`, `pics.c`, `atlas.c`. The layer rule allows it: `apps/` may include any
layer, and one app's plain C may be another's (`tools/check-layers`).

### The model's shape

The model holds one project at a time in static state, as the game's own modules do:

- `kit_open(folder)` mounts `ARENA2`, reads `DATA\MAIN.DAT` (or cooks it in memory), the load
  order, every `.DAT` in `DATA\`, builds the base book from the ticked files but the active one,
  and loads the active plugin's rows as changes.
- A record is named by its table (the kit's kind index) and its id. `kit_get` returns a field's
  value as text as the kit shows it: the change if there is one, else the base. `kit_set` takes
  text, checks it against the field's type, size and count, and records an undo step.
- Values are kept as the bytes a row would hold, in the field's own type and size, so saving is
  a copy and nothing is lost to text.
- `kit_save` writes the plugin and its pictures; `kit_mod_bytes` gives the bytes alone, for the
  test.

### The window's shape

GTK 3 widgets throughout: GtkPaned for the three panes, GtkTreeView over a GtkTreeStore for the
object window and a GtkListStore with a GtkTreeModelFilter for the record list, a GtkGrid of
widgets for the form, GtkDrawingArea with cairo for every picture (an RGBA buffer from `kitpic.c`
wrapped in a cairo image surface, scaled with nearest filtering), a timer for animations. No
Glade file: the window is built in code, so the build needs nothing but GTK's development files.

### The build

- `make fallkit` builds `build/fallkit`; `make fallkit-check` builds and runs `build/fallkit-host`
  and, when GTK is there, builds `build/fallkit` too, so `make all` compiles the window code.
- GTK 3 is optional: when `pkg-config --exists gtk+-3.0` fails, `make all` still builds and runs
  the host test, and prints that the window was skipped. (`tools/check-deps` stays the list of
  what the game's build needs.)
- The kit links what hostcheck links (`HOST_SRC` and `GFALL_HOST_SRC`, with
  `tests/host_card.c`), because `game_lists_register` is in the game proper; the window's three
  files and `-lm` come on top.
- `gtk_init` takes the person's locale; the kit puts numbers back in C's (`LC_NUMERIC`), so a
  float is written with a point on a desktop whose language writes a comma. A comma inside a
  value would split it, since an array's values are joined by commas, and dfrec reads a point.
- Running: `build/fallkit [game folder]`. With no folder it opens the last one, or asks.

### Why GTK 3

The kit has to link the game's C directly, and GTK is a C toolkit; it is installed with its
development files on the machine the project is built on; cairo draws the palette pictures and
animations well; and the kit is wanted for Linux. Its costs: no docking windows like the
Creation Kit's (panes and separate windows instead), GTK 3 is in maintenance while new work goes
to GTK 4, and it is a poor choice for shipping on Windows or macOS (Qt would be the choice
there, as OpenMW's construction set made). Because every rule lives in the GTK-free model, a move
to GTK 4 or to Qt replaces `main.c`, `form.c` and `wins.c` and nothing else.

## 21. Tests

`build/fallkit-host` (`apps/fallkit/check.c`), run by `make fallkit-check` and so by `make all`,
works on a game folder made under `build/fallkit-data/` with `ARENA2` linked to
`daggerfall/DAGGER/ARENA2` and no MAIN.DAT, so it also proves the cook in memory:

- **Open**: every table the game cooks is there, the four game-registered ones included; the
  template count is FALL.EXE's 288; the Longsword is found by name.
- **Edit**: a template's value set, read back as the change, the base unchanged; an out-of-range
  number and an over-long name refused; an array's second element set alone.
- **Undo**: the edit undone and redone; a duplicate undone removes the record.
- **New records**: a duplicate of the Longsword takes id 288 and every field; listing it in the
  Weapons group takes the next free place and makes its `WPNS` row; a second duplicate takes 289.
- **Save and reload**: the plugin written, `LOADORDR.TXT` naming it, reopened as active with the
  same records and values; opened as a plain loaded file, its fields win over MAIN.DAT's in the
  base book; the game's own `maindat_merge` over the same bytes gives the same template.
- **Settings**: a setting changed, held to its limits, written as one `GSET` row with the name's
  hash.
- **Export**: the test writes the plugin's text; the Makefile builds it with `dfrec build` and
  compares `dfrec dump` of both files, less the `#` lines and the kit's `KITP` table (which the
  text leaves out): the same records, field for field.
- **Pictures**: the emerald's picture through the palette to RGBA and back to the same colours;
  an RGBA picture brought in (a clear pixel as index 0), written as a `TEXTURE.###`, read back by
  the game's own reader with the same indices; the plugin's archive found again on reopening.
- **Details and conflicts**: a second plugin setting the same field reported, the later winning.
- **Check**: a group gap, a missing template and a missing picture each reported.

The window itself is not run by `make`. It is checked by hand, and on a machine with no display
it can be run under GTK's Broadway backend, which draws it in a web browser:

```
broadwayd -a 127.0.0.1 -p 8085 :5 &
env -u DISPLAY -u WAYLAND_DISPLAY GDK_BACKEND=broadway BROADWAY_DISPLAY=:5 build/fallkit build/fallkit-data
```

then `http://127.0.0.1:8085`. Removing `DISPLAY` and `WAYLAND_DISPLAY` keeps it off the desktop
whatever happens; under Broadway the kit opens its window at the top left, as there is no window
manager to place it. Two quirks of Broadway itself: `broadwayd` aborts when its client is killed
(start it again), and a browser driven by a test tool may not pass typed keys through, so typing
in a field is checked on a real desktop.

## 22. The order of the work

1. This document.
2. The settings' limits and notes as getters (`settings_least`, `settings_most`, `settings_note`
   and their float forms) in `tables/settings.c`: the only change outside `apps/fallkit/`.
3. The catalogue (`kitref.c`) and the model (`kit.c`): open, kinds, records, get and set,
   changes, undo, new records, save, reload. Tested.
4. Pictures (`kitpic.c`): decode, import, write. Tested against the game's reader.
5. The main window: object tree, record list, generic form, save. Seen under Broadway.
6. Data Files, Game Settings, Pictures with choosing and import, Check, Conflicts.
7. The table editors: templates with groups and made-in, item groups, creatures animated, races,
   metals and loot as bars.
8. Docs and the `make` wiring; `AGENTS.md` gains the kit's line.

## 23. Not yet

Each of these is a later step, not part of the first version:

- **A 3D view.** ARCH3D models (`formats/arch3d.c`) shown turning in a GtkGLArea or by a cairo
  software renderer: worth it when a mod can point a thing at a mesh, which it cannot yet.
- **Places.** An RMB/RDB block editor, the Creation Kit's render window: waits on places being
  moddable at all (`docs/extending.md`, Not yet).
- **Quests, dialogue, books, sounds, songs.** Not moddable yet in the game.
- **Removing a record** from the base, and **namespaced ids** so two mods cannot both claim
  template 288: both need the format and the game first (`docs/gaps-to-fix.md`).
- **Animated and RLE pictures** written by the importer.
- **Several active plugins**, or a master of one's own that other mods need.
- **dfrec's import registering the game's tables**, so its MAIN.DAT matches the game's and the
  kit's.
- **A Windows build.** GTK on Windows works but is heavy to ship; a Qt front end over the same
  model is the likelier path if a Windows kit is wanted.

## 24. Built

**First version, 2026-12-10.** `apps/fallkit/`: `kit.c` (the model), `kitref.c` (the
catalogue), `kitpic.c` (pictures), `check.c` (the host test), and the GTK 3 window in `main.c`,
`form.c` and `wins.c` over `gui.h`. Outside the kit: `settings_least`, `settings_most`, their
float forms and `settings_note` in `tables/settings.c`; DATFALL's `dat_number` (a number exactly
as the row holds it; `dat_value` rounds a float to three places) in `apps/datfall/view.c`; and
`books.c`'s row cap raised from 1,024 to 4,096 a table, so the text lists' 1,204 rows merge whole.

What it does, as sections 3 to 19 describe:

- Opens a game folder, cooking MAIN.DAT in memory when the folder has none (or a stale one),
  with the game's own registered tables: 36 tables, the game's 288 templates and 542 settings.
- Data Files: the load order ticked and moved, a plugin made active or made new, `LOADORDR.TXT`
  written.
- The object window by category, with each table's count and, in brackets, the active plugin's
  records; the record list with key columns, From, the N / C / ! marks, a filter and "Plugin's
  only".
- The form for any table: spin buttons held to the field's type and size, text held to its room,
  arrays as grids, equipment slots and item groups by name, references as drop-downs with a jump,
  pictures as archive and record with a thumbnail and a chooser, weights in kilograms, a revert
  button and a red note where a later plugin wins.
- Previews: an item template's dropped and inventory pictures, its group places, *List in
  group...*, and for a weapon its weight, value and condition in each metal; an item group
  place's template; a weapon's damage; the metals' shares and a loot table's chances as bars; a
  creature animated in each pose and view.
- Use info and Details tabs; the Conflicts window; Check with its errors and warnings.
- New, Duplicate (template ids from 288, a name piece at its set's next place), List in group
  (the place and, for a weapon, its stats row), Remove for new records, Revert, Undo and Redo.
- Game Settings: all 542 with defaults, limits and notes, edited in place, held to their limits.
- Pictures: every archive, thumbnails, the record enlarged and animated, its picture number, and
  *Bring in a picture...* from a PNG to the plugin's own `TEXTURE.###`.
- Save: `DATA\<NAME>.DAT` through a `.TMP`, the old kept as `.BAK`, the pictures, the load order.
  Export as dfrec text.

Checked: `make fallkit-check` (the model, the catalogue, the pictures, the game's own merge over
a saved plugin, the dfrec round trip). The window was run under Broadway on 2026-12-10 and looked
at: the object window and lists, an item template and its pictures, the Runeblade from a saved
plugin with its later-plugin warning, Data Files making a plugin active, an edit by the spin
button (the list, title and Undo followed), a creature's poses and views, Game Settings, and the
picture browser. That run found and fixed the decimal comma (section 20) and the form's width.

Not yet checked on a desktop: typing in fields and the keyboard shortcuts (Broadway in the test
browser passed no typed keys), the file choosers, bringing in a PNG through the window (the model's
import is tested), and Export through its dialog.

Not built from the design: the race's paper doll (section 10; DATFALL's `paper.c` is there to
use), units beyond weight, and per-element reference names in arrays beyond their tooltips.
