# Record files (`recfile.h`)

A game's tables as small binary files, read and merged in a load order: what a game's data and its mods are written in. The engine reads and writes them and knows no table; a game describes each of its tables once and merges the files it loads. Read this before editing `src/engine/assets/recfile.c` or `recfile.h`.

(Daggerfall's MAIN.DAT, its mods, the dfrec tool and the construction kits that edit these files are on the branch `dagger`, `docs/data.md` there.)

## The file

A file is `GDAT`, a u32 format version (`REC_FORMAT`, 1), then chunks until the end of the file. Each chunk is a 4-character tag, a u32 size, the data, and a pad byte to make the size even, as RIFF lays them out.

A record chunk describes itself:

```
u16 1, u16 fields, u16 row size, u16 0, u32 rows
per field (24 bytes): char name[16], u8 type, u8 size, u16 count, u16 offset, u16 0
rows: each row size bytes, little-endian
```

- **Field types:** `i` signed and `u` unsigned integers of 1, 2 or 4 bytes, `f` a 4-byte float, `s` text of a fixed size. A number field may be an array (`count` more than 1).
- **Field 0 is the id**, an integer. Rows are keyed by it.
- **The game describes each table once**, as a `RecSchema` over its own row struct (`REC_FIELD`, `REC_ARRAY`). Writing, merging and any tool's text all use that schema, so they can't drift apart.
- **A tool reads any chunk without the game** (`rec_view`, `rec_view_field`, `rec_view_value`): the fields' names, types and sizes are in the chunk.

## Merging (`rec_merge`)

A chunk merges into the table that has its tag.
- **A new id adds a row:** the schema's defaults (`RecSchema.defaults`, or zeros), then the file's fields.
- **An existing id takes only the fields the chunk carries.** A mod's chunk with just `id` and one field changes that field of that row and nothing else.
- **Fields are matched by name.** A file's field the schema lacks is skipped and counted. Numbers convert among integer types and floats, and are clamped to the schema's range. Text is cut to fit. Text never goes into a number, or the other way round.
- **An array takes the elements the file carries**, from the start; the rest keep their values.
- **A chunk that is damaged is refused whole:** one that runs past the file, has a field outside its row, or uses an unknown type.

A table grows by doubling, and its old rows stay in `mem_keep`. That is fine because tables are small and built once at start.

**For load time only.** `rec_row` is a linear search by id, and a row's address can move while files are still merging. Look rows up while a place loads, not in a frame's loop. Code that needs a row every frame copies it into its own arrays once the merge is done.

## HEAD

Every file starts with a `HEAD` chunk (`rec_head_schema`): rows of role, size and name.

| Role | Name | Size |
| --- | --- | --- |
| `REC_HEAD_SELF` | this file | the version of what made it |
| `REC_HEAD_SOURCE` | a file it was made from | that file's size then |
| `REC_HEAD_NEEDS` | a file that must be merged before this one | 0 |

A game decides what to do with them: refuse a file whose needs are not merged yet, make its base file again when a source's size changed.

## Tests

`tests/check_engine.c`, `check_recfile`: rows written and merged back the same; a chunk of some fields changes those alone; another program's wider types are clamped, converted and cut; a field the schema lacks is skipped; a chunk past the bytes and a field past its row are refused.
