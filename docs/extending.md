# Extending the game: mods

How a person who is not us adds to the game or changes it: new items and clothing, other numbers for the rules, tables of their own, their own pictures. The user's order of 2026-12-08, with Morrowind and Oblivion as the examples. This is the design and the record of what is built; the record file itself, MAIN.DAT's first run and dfrec are `docs/data.md`.

Read this before adding a rule number to the game layer, a table to MAIN.DAT, or a reader of a file a mod may replace.

## What the examples do, and what we take

Morrowind's `Data Files` and Oblivion's `Data` are one folder each:

| There | What it is | Here |
| --- | --- | --- |
| `Morrowind.esm`, `Oblivion.esm` | the base game's records: typed records by tag (`WEAP`, `ARMO`, `CLOT`, `MISC`, `GMST`...) | `DATA\MAIN.DAT`, cooked on the player's machine from their own ARENA2 and FALL.EXE's tables |
| `*.esp`, the expansions' `.esm` | a mod: records that add to the base or replace its records by id | `DATA\NAME.DAT`, merged by id and by field |
| `Morrowind.ini`'s `GameFile` lines, `DLCList.txt` | the load order; a later file wins | `DATA\LOADORDR.TXT` |
| `GMST` (1,449 in Morrowind.esm, 301 of them numbers: `fRepairMult`, `fJumpAcroMultiplier`...) | the rules' numbers, by name, outside the program | the `GSET` table, `[setting name]` |
| `Morrowind.bsa`, and loose `Textures\`, `Meshes\` over it | art in an archive; a loose file of the same name wins, a new name adds | ARENA2 as it is; `DATA\TEXTURES\TEXTURE.###` over it |
| a master a plugin depends on | refused or warned when missing | `needs = FILE.DAT` (`HEAD`'s `NEEDS`) |

What we do not take: scripts, dialogue trees, a per-reference world (cells full of placed objects). Daggerfall's world is made from blocks and seeds; a mod of the world is a later design.

What we do better for this machine: a mod carries only the fields it changes (an `.esp` replaces the whole record, so two mods that touch one record fight; ours merge unless they set the same field), and everything is resolved once at start: nothing a mod adds costs a search in a frame.

## A mod, as a player has it

```
GFALL.EXE
ARENA2\                 Daggerfall's own files, never changed, never copied
DATA\MAIN.DAT           the base tables, made by the first run
DATA\LOADORDR.TXT       one mod's file name a line, in order; # starts a comment
DATA\FINERY.DAT         a mod's records
DATA\TEXTURES\          a mod's pictures: TEXTURE.### files
```

Installing a mod is copying its `.DAT` and its pictures into `DATA\` and adding one line to `LOADORDR.TXT`. Removing it is taking the line out. There is one `TEXTURES` folder for all mods, as Morrowind has one `Textures`: two mods that ship the same file name overwrite each other on the disk, and the player sees which they copied last.

A mod is made as text and built with dfrec (`docs/data.md`, The tool):

```
needs = MAIN.DAT

[setting dye_keep_chance]     # a rule's number, by name
value = 10

[template 288]                # a new item template: the base has 0..287
name = Brocade doublet
weight = 2
condition = 150
value = 45
dropped_image = 26112        # on the ground: archive 204, record 0 (archive * 128 + record)
inventory_image = 30592      # worn: archive 239, record 0, FALL.EXE's "Straps"; a mod's own would be its TEXTURE.###
rarity = 6

[itemgroup 6*256+41]          # men's clothing (group 6), the next free place (FALL.EXE lists 0..40)
template = 288
slot = 17
```

## The four things a mod can do

### 1. Change a number a rule reads: settings (`GSET`)

**Built.** A setting is one number with a name: a chance, a price, a duration, a multiplier. The program used to hold each as a `#define`; a setting is the same name, read from a table a mod can change.

- **One list declares them all:** `src/game/dagger/tables/settings.def`, one line a setting: its C name, its default (FALL.EXE's number, or ours), and what it is. The line makes an enum entry (`GS_DYE_KEEP_CHANCE`), a row of `GSET` in MAIN.DAT, and a macro of the old name: `DYE_KEEP_CHANCE` now reads `gs_int[GS_DYE_KEEP_CHANCE]`. Code that used the `#define` does not change.
- **In text a setting is its name in lower case:** `[setting dye_keep_chance]`. A record's id is an integer, so the id of a setting is a hash of its name (FNV-1a, 31 bits; `setting_id`), which dfrec computes when a section's id is a name, and turns back into the name in a dump. hostcheck fails if two names of the list ever hash alike.
- **The owner keeps the name and the comment.** The header that owned the `#define` still has it, as `#define DYE_KEEP_CHANCE GSI(DYE_KEEP_CHANCE)` under the comment that says what the rule is and where FALL.EXE has it; `settings.def` holds the default and the limits. A row of `GSET` also carries a `note`, a line of plain words DATFALL and a dump show beside the value.
- **Integers and floats:** `GS_INT` and `GS_FLOAT` lines; the row has `value` (integer) and `real` (float) and the program reads the one its line declares.
- **Read cost:** one load from a static array. No search, no call. What is lost against a `#define` is constant folding (a division by a setting is a real division, some 40 cycles on the P55C): a loop that runs per face or per texel keeps its numbers compiled in, and a per-frame rule that divides by a setting many times reads it into a local first.
- **Defaults are compiled in.** With no MAIN.DAT merged (a test that never cooks one) every setting has its default. A mod's value for a name the program does not have is kept in the table and ignored (a mod made for a newer build still loads).
- **Limits come from the line:** each setting has a least and a most (`GS_INT(name, default, least, most, ...)`), and a mod's value outside them is held to them with a log line. A chance stays 0..100; a count the code uses to size nothing stays sane.

**What becomes a setting, and what does not** (the rule for new code, with `AGENTS.md`'s rule on magic numbers):
- **A setting:** a number a modder could want another value for, and the game still works with it: a chance, a roll's range, a price or a multiplier, a duration, a distance of a rule, a level threshold, a count that is not an array's length.
- **Not a setting, a `#define` as before:** an array's length, a bit or a flag, a file format's offset, an id that names a record (those become records: 2 below), a text id, anything a `switch` or a static initialiser needs at compile time, and anything in a per-face or per-texel loop.
- **Not the game's at all:** the engine's numbers (the fog, the cull, the mixer) stay the engine's, given by setters (`docs/data.md`, The rule); a game setting may feed a setter.

**Migration: done by a tool, `tools/settings-migrate.py` (2026-12-08).** The game layer (`play/`, `tables/`, `apps/gfall`) has some 2,050 `#define`s of a plain number. The tool takes the ones whose names say they are rules (a word of its `RULE` list between underscores: CHANCE, MIN, MAX, DIV, COST, MINUTES, RANGE, REACH, SPEED...) and not ids, sizes, flags, units or places on the screen (`NOT_RULE`, `NOT_FIRST`, `SKIP`), rewrites each `#define NAME 5` as `#define NAME GSI(NAME)` where it stands (the comment beside it kept, `GSF` for a float), and adds its line to `settings.def`. A plain decimal int stays an int and a float with `f` stays a float, so every expression means what it meant. What a setting cannot be is a constant expression, and the tool finds those by compiling: every source of every program and of the tests goes through the compiler's syntax pass (with `-Wvla`, so a block array that would silently become variable-length is caught), and a name an error points at, itself or through another macro, is put back as it was.
- **The result:** 542 settings (547 were made, and an audit of their uses put five back: `CRIME_FINE_MUL`, `_MIN` and `_MAX` are columns of the fines' table, `QARG_SPAWN_CHANCE` an argument's place, `DAEDRA_DAYS` a table's length). The 547 were: 23 written by hand, 401 migrated in a first run, 100 in a second with more rule words (BELOW, OVER, WEAR, ONE_IN, MULTIPLIER, MINUTE...), and 23 more by hand that the tool had put back: 18 noise waits and volumes that sat in static tables (the tables name the settings now, `play/noises.c`) and 5 compared with an unsigned (a cast at each use). Two named rule numbers stay constants because they size arrays: `COLLECTORS_MAX` and `CHATTER_EXTRA_TOPICS`. The suites pass unchanged, and the game's frame on the host is the same within noise with all of it in (`tools/gfall-bench`, microseconds a frame before any of this and after the last of it: the hold standing 7.47 and 7.08, walking 8.08 and 7.58; Daggerfall's streets standing 6.04 and 5.77, walking 13.29 and 12.88). The 233 is not measured.
- **A setting the code divides by is never 0:** the tool looks for `/ NAME` and `% NAME` in the sources and gives such a name a least of 1 (a float: a thousandth), whatever its name says.
- **No setting can run the code past a table (audited 2026-12-08, and the tool holds the rule from now on):** every use of every setting, and of the nine macros made from settings, was looked for inside an index, as a `for` loop's bound and as a shift's count. The five found were put back as constants; none is left. With the divisors guarded, a setting is only ever added, multiplied, compared, divided by (never 0) or handed to the dice, so the worst a mod's value does is make a rule behave oddly, not make the program fault. The same is not true of a list: a list's numbers may be places in another table, and a mod that changes one is trusted, as a plugin's record is in Morrowind.
- **Limits are set by rule** from the name and the value (`guess_limits`), and say what range makes sense, not what is safe (the audit above is what makes it safe): a chance 0..100; a divisor, a rate or a time never under 1; a roll's top and a lone `_MAX` no higher than the default (it may be a table's end); anything else from 0 to a hundred times the default. `settings_bind` also puts a `NAME_MIN` / `NAME_MAX` pair back at its defaults when a mod sets them the wrong way round. A mod's author tests what they change, as with Morrowind's GMSTs; tighten a limit in `settings.def` when a rule is known to want a narrower range.
- **A migrated setting's note** is only "A rule number of play/combat/ai.h": what the rule is, and where FALL.EXE has it, is the comment beside its `#define` in that file.
- **Run it again** after new rule numbers are named (it leaves the names already in `settings.def` alone): `python3 tools/settings-migrate.py`, then `make hostcheck` and `make all`. `--dry` lists what it would try.
- **What is not a setting, by the rule above:** the other numeric `#define`s are ids (texts, sounds, records, items), sizes and counts, bits, layout and file formats: names for things, not rules' numbers.
- **Numbers still written inline** (counted 2026-12-08: 4,186 literals other than 0, 1 and 2 in `play/*.c` outside `#define`s) are almost all screen layout: `chargen.c` 466, `travelmap.c` 315, `controls.c` 208, the possessions pages, `ui.c`, `talkwin.c`. The rule files hold few and those are the arithmetic's own (`vitals.c` 1, `survival.c` 0, `law.c` 13, `trade.c` 29: the `<< 8`, `/ 256` and `100 -` of FALL.EXE's fixed point): the cleanup of 2026-11-17 and 18 named the rules' numbers (`docs/magic-numbers-gap.md`, Status), which is why the tool found them. What that note still lists as open is screen rectangles, the quest machine's op numbers, the save's bounds and the guilds' person-faction tables: layout, ids and format, not tunable rules. A rule number found inline later is named as `AGENTS.md` asks and the tool takes it at its next run.

**Four ways to edit:** in the game by the console (below), in DATFALL's window (F2 on a field of its Data grid, Ctrl+S; `docs/data.md`), as text built by dfrec, and in FALLKIT, the Linux construction kit (`docs/fallkit.md`: every table in forms, new templates listed in groups, the settings, pictures brought in, a plugin checked and saved). All four write the same thing: a `.DAT` whose records carry only the fields changed.

**Editing in the game.** The console has three commands (`play/cheats.c`):
- `setting` lists the settings that are off their defaults; `setting text` those whose names hold the text; `setting name` reads one; `setting name value` sets it now, held to its limits, until the program ends. The rule reads the new value from the next use on.
- `rec table id` shows a record of any table (`rec template 141`, `rec metal 1`, `rec list guild_rank_primary`, `rec enemy 0`); `rec table id field value` sets one field now: a number, numbers with commas between for an array, or text to the end of the line (`maindat_edit`). The lookups are bound again at once, so the next item made, shop stocked or blow struck uses it. A new id adds a record, as a mod's does. Up to `EDITS_MOST` (256) edits are remembered.
- `modsave name` writes every changed setting and every edited field as `DATA\NAME.DAT` (`maindat_write_settings`): a mod like any other, each record carrying the one field that was changed, needing MAIN.DAT. Its name goes into `LOADORDR.TXT` by hand to play with it. So the tables and the numbers are edited while playing and kept as a file; the text way (dump, edit, `dfrec build`) is for a mod made outside the game.

### 2. Add or change a thing: records

**Built for item templates and their groups; the tables in `docs/data.md` as before.** A table is rows by id; a mod's row with a new id adds a thing, with an id that exists changes only the fields it names.

The game's own rule tables are still mostly C arrays generated from FALL.EXE (`tables/*data.h`, read through `*defs.c`). They move into MAIN.DAT table by table: the generated array becomes what the first run cooks from (as `classic.c` is), and the accessor reads the merged records. The accessor's signature does not change, so the rules do not.

- **`TMPL` (`template`)**: FALL.EXE's 288 item templates by their index: name, weight, condition, value, variants, draw order, flags, the dropped and the inventory picture, rarity, capacity. A mod adds 288 and up.
- **`IGRP` (`itemgroup`)**: which template is at each place of each of the 29 item groups, id = group × 256 + index, with the equipment slot the thing is worn or held in (`slot`; -1, a new row's default, for a thing that is not worn). FALL.EXE's rule for the slot (by group, and two tables for clothing) is worked out when the rows are cooked, so a mod's new armour, ring or shirt names its slot like any other. One template may be listed in several groups (classic lists the plants in two). A mod lists its template at the next free index of a group; `item_kinds(group)` grows, and everything that rolls "an item of this group" (shops' shelves, loot, the item maker) can roll it.
- **Bound once:** after the last file is merged `templates_bind` copies the rows into the arrays `item_def`, `item_kinds`, `template_index` and `item_slot` read (`maindat_apply`). A lookup in play is an array read, as before.
- **Limits:** `ITEM_TEMPLATES_MOST` 512 templates, `ITEM_GROUP_KINDS_MOST` 128 places a group (128 keeps an item's index in a signed byte wherever one is kept so). A row past a limit, a place that lists a template no file has, and a place after a gap in its group are not used, each with a log line.
- **With no MAIN.DAT merged** (a test that reads an item before any) the lookups bind FALL.EXE's own rows, so they never answer from empty tables.
- **What a mod's item does not have yet:** a new piece of clothing takes no special dye or style (those tables are still arrays by the picture's record). A new template in an existing group is otherwise a full item: made, named, priced, weighed, described, stocked and worn; a new weapon strikes once it has its `weaponstat` row.

- **`WPNS` (`weaponstat`)**: a weapon's numbers by its index among the weapons: `damage_min`, `damage_max`, its swing's `sound`, the `skill` that wields it. A mod's new weapon is a template, a place in group 3 and a row here; a weapon with no row does no damage and makes no sound.
- **`METL` (`metal`)**: the ten metals by index (iron 0 to daedric 9): `name`, the `share` of the material roll, and the `value`, `weight`, `condition` and to-`hit` numbers. Ten is the code's (an item's material is one of ten everywhere); the numbers are the table's.
- **`LTBL` (`loottable`)**: FALL.EXE's 21 loot lists by index, 15 `chance` numbers each.

- **`LIST` (`list`): every other table of plain numbers.** FALL.EXE's tables that are arrays of numbers (145 of them in `tables/*data.h`: a shop's stock by quality, the clothing's styles and dyes, the books, a guild's rank thresholds and messages, the hours buildings open, crime's losses and fines, the spell effects' costs, the enchantments' points, the creatures' corpses and weights, the encounter tables...) are each registered under a name (`shop_takes`, `guild_rank_primary`, `law_crime_fine`: the data header's stem, then the array's own), cooked into `LIST` rows of `LIST_PART` 64 values (id = the name's hash with its low byte clear, plus the part), and after the last merge written back into the arrays themselves (`lists_bind`). The code that reads `g_rank_primary[rank]` is unchanged. A mod changes a list's numbers; it cannot make one longer. In text: `[list guild_rank_primary]`, `[list combat_encounter+3]` for a later part, `value = ...` from the row's first value.
  - **How they are registered:** each `.c` that includes a data header ends with a block naming its arrays and a `lists_of_<file>()`; `game_lists_register` (`play/gamelists.c`) calls them all, before MAIN.DAT is read (`apps/gfall/boot.c`). The arrays are no longer `const` (the generators `tools/gfall-*.py` write them so). A program without the game in it (dfrec, DATFALL, LEVELFALL) registers none and cooks a MAIN.DAT without lists; the game, finding fewer `LIST` rows than it registered, cooks it again.
  - A table's meaning is still the code's: the list is the numbers, not what they index.
- **`TXTS` (`text`): the tables of words.** The 49 arrays of strings in the data headers (1,204 strings: a condition's name, the pieces of shop and tavern names, guild rank titles, crime names, the item maker's labels, the days and months, the foods) are registered the same way (`texts_of_<file>()`), a row a string, id = the name's hash with its low twelve bits clear, plus the string's place; after the merge each pointer of the array points at its row's words (`texts_bind`). `[text item_condition_name+3]`, `value = ...`, under 64 characters.
- **`FOED` (`foedef`) and `DISD` (`diseasedef`): the creatures' and the diseases' definitions**, a schema each over the game's own struct (a creature's name, hit dice, armour, loot list, the metal that hurts it, flags, level, attributes and attack ranges; a disease's eleven drains, damage, days and stage), written back into the tables `foe_def` and `disease_def` read. These two are tables the game registers by `maindat_register(table, put, bind)`: one call makes any table of the game's own a table of MAIN.DAT, cooked, merged, bound and editable like the built-in ones, which is how a new table is added from code.

The creatures' 60 animation scripts (`combat_anim0`...: byte code, a list a kind) and the number tables written by hand at the top of `play/` and `tables/` files (20 of them: the vampire's and the lycanthrope's skills, a town's face archives, the temples' songs, the map's dots...) are lists too, 225 lists in all. What is left compiled in: tables declared inside a function (a handful of small lookups), two layout tables in `apps/gfall`, and the first-run importer's own sources (`classic*.c`, which are what MAIN.DAT is cooked from). A new table goes the same way: a number array gets one line in its file's list block, a struct table a schema and a `maindat_register` call. The legacy tables `ITEM`, `WEAP`, `ARMR`, `MATL`, `LOOT` and `LDUN` are the retired first game's, by Daggerfall Unity's ids; only DATFALL's Items view reads them. They are replaced as the game's own tables arrive, and DATFALL moved to those.

**Ids.** A record's id is an integer. In dfrec's text an id may be:
- a number: `[enemy 200]`;
- a sum of products: `[itemgroup 6*256+32]`, for the tables whose id is two numbers packed (group and index, month and day);
- a name: `[setting dye_keep_chance]`, hashed. For settings only today; a table of named things (a mod's own) can use names the same way.

Two mods that add the same new id overwrite each other's fields, the later winning. Until ids are namespaced, a mod's notes say which ids it takes; the base's free ranges are in each table's line above.

### 3. Add a table of its own: extra tables

**Built (kept and readable; nothing in the base game reads one yet).** A chunk whose tag no table of the program has is no longer dropped: it is merged by id and by field name into an **extra table**, as DATFALL's book already does. The first file that brings a tag gives the table its fields (a later file changes and adds records, but a field it adds is not taken). Game code, and later a script, reads it by tag and field name (`maindat_extra`, `extra_int`, `extra_text`; `maindat_find` answers for it too). Limits: `EXTRA_TABLES` 16 tables, `EXTRA_BYTES` 64 KB of rows in all, `EXTRA_ROW_MOST` 512 bytes a row, kept for the process; a chunk past them is not kept, and the merge's log line counts it.

A table the program reads gets a row struct and a `RecSchema` (`docs/data.md`, The tables); `maindat.c`'s list of tables is one array of functions now, a line a table.

dfrec builds a chunk for a table it has no schema for from a declaration in the text:

```
[table NOTE note]             # tag, name in text
field = id u4                 # the id first: one integer
field = words s32             # text of 32 bytes
field = weight i2 3           # an array of three

[note 1]
words = Hello
weight = 0, 7, 0
```

The types are `i1 i2 i4 u1 u2 u4 f4` and `sN`. A dump of a file that carries such a table prints the declaration from the chunk's own field list, so the text builds again.

### 4. Bring pictures: `DATA\TEXTURES`

**Built for `TEXTURE.###`.** A file `DATA\TEXTURES\TEXTURE.###` is read instead of ARENA2's of that name, or beside them when ARENA2 has none of that number. Item pictures, clothing, creatures, flats, walls: everything the game draws from a texture archive (`inventory_image` = archive × 128 + record).

- **Scanned once:** `texture_mods_scan` (`formats/texture.c`) lists the folder at start (`maindat_start`) and keeps a bit a number. Opening a picture asks the bits, never the disk: a game with no mods pays nothing, and no open is tried twice. The names are matched whatever their case.
- **Numbers:** the reader takes archives 0..511 (`FILE_CACHE`), and ARENA2 uses 472 of them. A mod's new archives go where ARENA2 has none, 40 numbers in the shipped game: 21, 32, 34, 51, 52, 78, 187..189, 191..193, 196, 219..232, 243, 244, 294, 367, 373, 421, 441, 471, 472, 496..499. Raising `FILE_CACHE` gives more (a table of that many entries, and three-digit names end at 999).
- **Which picture an item shows** is its template's `dropped_image` and `inventory_image`, archive × 128 + record. For clothing and armour the worn picture is the first body shape's: the game adds one archive a body shape (0..3, `body_shape`), and four more for a man in armour, as FALL.EXE lays its archives out. A mod with worn pictures of its own ships an archive a shape, in a row of free numbers.
- **A picture no file has** (a mod's item whose archive was not shipped, or a number past the reader's 512) is no picture: `texture_load_frame` answers none, and the inventory and the paper doll leave the item's place empty (`apps/gfall/screen/doll.c`; `check_mod_pictures` holds the reader's side). The example mod uses FALL.EXE's own pictures so that it shows something.
- **The card:** a mod's picture obeys the same limits as the game's (`AGENTS.md`, Textures): the 2 MB card's budget does not grow. hostcheck's sum is over the base game alone; a mod that fills a place's budget loses detail there first (`docs/memory.md`, Detail).
- **Format:** Daggerfall's own `TEXTURE.###` layout, so the original tools and Daggerfall Unity's exporters work. A plainer format (a BMP a record) is a tool's job: `dfrec pack` (planned) builds the archive from pictures.

Later, the same way: `DATA\MESHES` over ARCH3D.BSA (by the model's id), `DATA\SOUND` over DAGGER.SND, `DATA\MUSIC` over MIDI.BSA, `DATA\QUESTS` for `.QBN`/`.QRC` (the `QUES` table already names quest files).

## What a save needs

**Built (save version 32).** A save holds items by group and index and creatures by kind, so a save made with a mod that adds things needs that mod. The save lists the files merged over MAIN.DAT when it was written (`GameState.mods`, at most `STATE_MODS` 8 names, noted by `state_capture_world`), and a load under another list says so once in the message feed (`STATE_MODS_WARNING`) and goes on. A missing mod's item is an item the tables do not have: `item_def` answers 0 and the screens show it without a name. A stricter rule (refusing the load, or a list to choose from) is a later choice.

## The order of a start

1. `game_lists_register`: the game's tables of numbers are named (GFALL only).
2. `maindat_start`: MAIN.DAT read, or cooked when missing, stale (`MAINDAT_VERSION`) or short of the lists registered; then each file of `LOADORDR.TXT`, in order, each after its `needs`.
3. `maindat_apply`: the settings' values into `gs_int` and `gs_float` (`settings_bind`), the item templates, groups, weapons, metals and loot lists into their arrays (`templates_bind`), the lists into theirs (`lists_bind`), the weather's looks and the calendar to the engine.
4. `texture_mods_scan`: the pictures a mod brought.
5. The game starts. Nothing above runs again, but for an edit made in the console.

**What it costs the 233 (not measured there).** MAIN.DAT as the game cooks it is some 474 KB (475,060 bytes measured by `check_extension` with 547 settings; 542 now, 288 templates, 225 lists in 609 rows, 1,204 strings, the definitions and the older tables; the animation scripts are 126 KB of it, a list's value being four bytes a number; list and text rows are written a batch a chunk, since a chunk a row cost 160 KB more); cooking it is one pass of writes at the first start of a build, and reading and merging it at every start is a linear pass with a search by id for each row of a mod. The tables stay in memory for the program's life (about the file's size again), which the 64 MB machine has. Nothing of it runs in a frame: a setting is an array read, a list is the array it always was.

## Tests

**In the target's own code: `tools/modcheck` (not built by make).** `sh tools/modcheck/build` builds LEVELFALL's sources with `modcheck.c` as a console main (i686, Pentium MMX flags, no C runtime, as the programs are built), lays out `DATA\` beside it (the example mod built by dfrec and named in `LOADORDR.TXT`, a `TEXTURE.499` in `DATA\TEXTURES`), and `sh tools/modcheck/build run` runs it under wine with no window. It proves the Win32 side of what hostcheck proves on the host: MAIN.DAT cooked and written beside the program, read back, the mod found and merged, the mod's setting and new clothing read, its own table kept, a second start reading the same file, the picture folder listed and the mod's picture loaded, a setting changed and written as a mod. On 2026-12-08 every line was ok: the first start's cook and merge took 13 ms on the host under wine, a later start 4 ms. It has not the game's `play/` lists in it (it links what LEVELFALL links). It is not the 233: the checklist's row 211 is still the check on the real machine.


- `check_dagger.c`, `check_extension`: every setting's default is its row in the cooked MAIN.DAT; no two names hash alike; a mod's value is read by the old `#define`'s name, and one past its limit is held; a mod's template and its place in a group are found by `item_def`, counted by `item_kinds` and worn in its slot, the base's 288 unchanged; a place of a template no file has is not listed; an extra table is kept with its fields and a second file changes one field of it; MAIN.DAT alone puts all of it back.
- `check_combat.c`, `mod_clothing`: in play, a mod's kind of men's clothing is made by `item_create`, named and described by its template, and worn.
- `check_game.c`, `check_mod_pictures`: a `TEXTURE.###` in `DATA\TEXTURES` is read for a number ARENA2 lacks, and wins over ARENA2's for a number it has; with the files gone ARENA2 is what it was.
- `check_dagger.c`, `check_extension` also: a mod's new weapon strikes by its `weaponstat` row and one with no row does not; a mod's value for steel and a loot list's chance reach the lookups alone.
- `check_combat.c`, `mod_clothing` also: a setting set live is what the rule reads, held to its limits; the changed settings written by `maindat_write_settings` merge back to the same values.
- `check_state.c`: the save's list of mods, and the warning at a load under another list.
- Lists and edits: `check_extension` registers the game's lists, finds every one in the cooked MAIN.DAT with no two names alike, and a mod's number reaching the array the code reads; `mod_clothing` edits a template and a list with `maindat_edit`, runs the console's `setting` and `rec`, and finds all of it in the written mod.
- `check_extension` also: the words, the creature and the disease definitions are all in the cooked MAIN.DAT, and a mod's rat, disease and condition name reach what the code reads alone.
- `datacheck` (dfrec, `make hostcheck`): `tests/data/finery.txt`, the example above with a declared table, builds; its dump shows the setting by name and the product id as its number, and builds again to the same text.

## Not yet

- Removing a record (a mod can add and change, not delete).
- Namespaced ids, so two mods cannot take the same new id.
- The rule numbers that have no name yet, and the tables written by hand inside `play/` files.
- A mod's meshes, sounds, songs, quests and text (`TEXT.RSC` strings by id).
- Seeing DATFALL's edit box on a screen. DATFALL writes since 2026-12-08 (`docs/data.md`, The viewer, Editing): F2 on a field in its Data grid, Ctrl+S for `DATA\EDITS.DAT`; its Items view makes an item from the game's own `TMPL`, `IGRP` and `METL`. The edit's core and the written mod are tested on the host; the box and the keys are not (no screen to open the window on).

## Built on 2026-12-08, and what it changed

- `tables/settings.def`, `settings.h`, `settings.c`: the settings; `GSET` in MAIN.DAT. `tools/settings-migrate.py`: the migration of 401 named rule numbers.
- `tools/modcheck`: the extension system in the target's code under wine.
- `tables/lists.c`, `lists.h`, `play/gamelists.c` and a list block in 28 files: the `LIST` table; the texts (`TXTS`, a block in 12 files); `FOED` and `DISD` by `maindat_register`; the console's `rec`, `maindat_edit`.
- `WPNS`, `METL`, `LTBL` in `itemdefs.c`; the console's `setting` and `modsave` (`play/cheats.c`, `maindat_write_settings`); the save's list of mods (`state.c`, save version 32).
- `tables/itemdefs.c`, `itemdefs.h`: `TMPL` and `IGRP`, `templates_bind`; `itemdata.h` (generated from FALL.EXE) is the importer's source only. `itemdefs.c` moved to the tables every program links (`TABLES_SRC`), since `maindat.c` names its tables.
- `tables/maindat.c`: the table list as one array, the extra tables, `maindat_apply` binding the settings and the templates, the picture scan at the end of `maindat_start`. `MAINDAT_VERSION` 25: every MAIN.DAT is cooked again at the next start.
- `formats/texture.c`: a mod's picture files.
- `apps/dfrec`: ids as names and as products, a declared table, a dump that names settings and declares a mod's own table.
- The game plays the same with no mod: every setting's default is the number its `#define` had, and the 288 templates and their groups come through the records unchanged (the suites pass unchanged).
