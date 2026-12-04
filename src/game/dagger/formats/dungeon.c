#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/climate.h"
#include "engine/assets/vfs.h"
#include "engine/core/mem.h"

#define MAP_NAME "MAPS.BSA"
#define REGION_NAME "MAPDITEM.017"
#define CLIMATE_NAME "CLIMATE.PAK"
#define HOLD_NAME "Privateer's Hold"
#define LOC_NAME 71
#define LOC_OBJECT_ID 31
#define LOC_ID 33
#define LOC_HAS_PARENT 39
#define LOC_PARENT 41
#define LOC_TAIL 112
#define EXT_BUILDING_START (LOC_TAIL + 7)
#define EXT_BUILDING_BYTES 26u
#define EXT_BUILDING_ID 20
#define DUN_HEAD 17
#define MAP_W 1000
#define MAP_H 500
#define MAP_DIV 128
#define TABLE_BYTES 17

static const char g_letters[] = "NWLSBM";
static char g_why[48];

static void why(const char *text)
{
    df_copy(g_why, text, (int)sizeof(g_why));
}

/* stem is "MAPDITEM." / "MAPPITEM." / "MAPTABLE." / "MAPNAMES." plus a dot. */
static void map_file(char *dst, const char *stem, int region)
{
    int i;

    i = 0;
    while (stem[i] && i < 12) {
        dst[i] = stem[i];
        i++;
    }
    dst[i++] = (char)('0' + region / 100);
    dst[i++] = (char)('0' + (region / 10) % 10);
    dst[i++] = (char)('0' + region % 10);
    dst[i] = 0;
}

static int sign8(df_u8 v)
{
    if (v & 0x80) {
        return (int)v - 256;
    }
    return (int)v;
}

static void block_name(char *dst, int letter, int number)
{
    int i;

    dst[0] = g_letters[letter];
    for (i = 7; i >= 1; i--) {
        dst[i] = (char)('0' + (number % 10));
        number /= 10;
    }
    dst[8] = '.';
    dst[9] = 'R';
    dst[10] = 'D';
    dst[11] = 'B';
    dst[12] = 0;
}

int climate_family(int climate)
{
    switch (climate) {
    case CLIMATE_DESERT:
    case CLIMATE_DESERT2:
    case CLIMATE_SUBTROPICAL:
        return TEX_DESERT;
    case CLIMATE_MOUNTAIN:
        return TEX_MOUNTAIN;
    case CLIMATE_WOODLANDS:
    case CLIMATE_HAUNTED:
    case CLIMATE_MOUNTAIN_WOODS:
        return TEX_WOODLAND;
    case CLIMATE_OCEAN:
    case CLIMATE_RAINFOREST:
    case CLIMATE_SWAMP:
        return TEX_SWAMP;
    default:
        return -1;
    }
}

int climate_nature(int climate, int winter)
{
    int archive;

    switch (climate) {
    case CLIMATE_DESERT:
    case CLIMATE_DESERT2:
        archive = NATURE_DESERT;
        break;
    case CLIMATE_MOUNTAIN:
        archive = NATURE_MOUNTAIN;
        break;
    case CLIMATE_RAINFOREST:
        archive = NATURE_RAINFOREST;
        break;
    case CLIMATE_SWAMP:
        archive = NATURE_SWAMP;
        break;
    case CLIMATE_SUBTROPICAL:
        archive = NATURE_SUBTROPICAL;
        break;
    case CLIMATE_MOUNTAIN_WOODS:
        archive = NATURE_MOUNTAIN_WOODS;
        break;
    case CLIMATE_HAUNTED:
        archive = NATURE_HAUNTED;
        break;
    default:
        /* The woodlands, and the sea's few islands. */
        archive = NATURE_WOODLANDS;
        break;
    }
    if (winter && (archive == NATURE_WOODLANDS || archive == NATURE_MOUNTAIN_WOODS
                   || archive == NATURE_HAUNTED || archive == NATURE_MOUNTAIN)) {
        archive += NATURE_SNOWY_NEXT;
    }
    return archive;
}

static void read_title(char *dst, const df_u8 *src)
{
    int i;

    for (i = 0; i < 31 && src[i]; i++) {
        dst[i] = (char)src[i];
    }
    dst[i] = 0;
}

static int read_climate(Bsa *maps, int region, int parent, int self_id, int *type);

/* Past the door list, or 0 when this is not a location record. */
static int location_at(const df_u8 *rec, df_u32 size, df_u32 *at_out)
{
    df_u32 doors;
    df_u32 at;

    if (size < 4) {
        return 0;
    }
    doors = df_ru32(rec);
    if (doors > 4096) {
        return 0;
    }
    at = 4u + doors * 6u;
    if (at > size || size - at < (df_u32)LOC_TAIL + DUN_HEAD) {
        return 0;
    }
    *at_out = at;
    return 1;
}

/* 1 = blocks stored, 0 = the list is unusable and dungeon_error is set. */
static int read_blocks(const df_u8 *rec, df_u32 size, df_u32 at, Dungeon *out)
{
    df_u32 head;
    df_u16 count;
    int i;

    head = at + (df_u32)LOC_TAIL;
    count = df_ru16(rec + head + 10);
    if (count < 1 || count > DUN_MAX_BLOCKS) {
        why("block count");
        return 0;
    }
    if (size - (head + DUN_HEAD) < (df_u32)count * 4u) {
        why("block list");
        return 0;
    }
    out->nblocks = 0;
    for (i = 0; i < (int)count; i++) {
        const df_u8 *b;
        df_u16 bits;
        int letter;
        int number;
        DunBlock *blk;

        b = rec + head + DUN_HEAD + (df_u32)i * 4u;
        bits = df_ru16(b + 2);
        letter = (int)(bits >> 11);
        number = (int)(bits & 0x3ff);
        if (letter < 0 || letter >= (int)sizeof(g_letters) - 1) {
            why("block letter");
            return 0;
        }
        blk = &out->block[out->nblocks];
        block_name(blk->name, letter, number);
        blk->x = sign8(b[0]);
        blk->z = sign8(b[1]);
        blk->start = (bits & 0x400) ? 1 : 0;
        out->nblocks++;
    }
    out->location_id = (int)df_ru16(rec + at + LOC_ID);
    /* The outside it is under: its parent location, or its own number when it has none. */
    out->exterior_id = out->location_id;
    if (df_ru16(rec + at + LOC_HAS_PARENT) != 0) {
        out->exterior_id = (int)df_ru16(rec + at + LOC_PARENT);
    }
    return 1;
}

static int apply_climate(const df_u8 *rec, df_u32 at, Dungeon *out, Bsa *maps, int region)
{
    int parent;

    parent = 0;
    if (df_ru16(rec + at + LOC_HAS_PARENT) != 0) {
        parent = (int)df_ru16(rec + at + LOC_PARENT);
    }
    out->climate = read_climate(maps, region, parent, out->location_id, &out->dungeon_type);
    if (climate_family(out->climate) < 0) {
        why("climate");
        return 0;
    }
    return 1;
}

/* 1 = Privateer's Hold, 0 = some other record, -1 = the hold is unreadable. */
static int take_hold(const df_u8 *rec, df_u32 size, Dungeon *out, Bsa *maps)
{
    df_u32 at;

    if (!location_at(rec, size, &at)) {
        return 0;
    }
    read_title(out->title, rec + at + LOC_NAME);
    if (!df_eq(out->title, HOLD_NAME)) {
        return 0;
    }
    if (!read_blocks(rec, size, at, out) || !apply_climate(rec, at, out, maps, 17)) {
        return -1;
    }
    return 1;
}

/* One row of CLIMATE.PAK's bytes. Runs are a uint16 count and one climate byte. */
static int climate_in(const df_u8 *file, df_u32 size, int x, int y)
{
    df_u32 row;
    df_u32 next;
    df_u32 p;
    int cx;

    if (size < (df_u32)MAP_H * 4u) {
        return -1;
    }
    row = df_ru32(file + (df_u32)y * 4u);
    if (y + 1 < MAP_H) {
        next = df_ru32(file + (df_u32)(y + 1) * 4u);
    } else {
        next = size;
    }
    if (row >= size || next > size || next < row) {
        return -1;
    }
    p = row;
    cx = 0;
    while (cx <= x && p + 3u <= next) {
        int n;
        int value;

        n = (int)df_ru16(file + p);
        value = (int)file[p + 2u];
        p += 3u;
        if (n < 1) {
            return -1;
        }
        if (cx + n > x) {
            return value;
        }
        cx += n;
    }
    return -1;
}

/*
 * A map pixel's climate: CLIMATE.PAK read, its row walked, the file given back (docs/dungeons.md, What a read keeps). Every whole record this file reads is
 * given back once it is used: they went to the heap in use, which a place's own heap keeps until the place closes, and the stream's main heap for good.
 */
static int climate_pixel(int x, int y)
{
    df_u8 *file;
    df_u32 size;
    int climate;

    if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) {
        return -1;
    }
    file = vfs_read(CLIMATE_NAME, &size);
    if (!file) {
        return -1;
    }
    climate = climate_in(file, size, x, y);
    mem_release(file, size);
    return climate;
}

/*
 * MAPTABLE is one 17-byte record per MAPNAMES entry, same index as
 * MAPPITEM. Longitude is bits 8..24 of the first bitfield, latitude
 * bits 8..23 of the next word. A pixel is those values divided by 128.
 */
static int climate_of_index(Bsa *maps, int region, int index, int *type)
{
    const BsaRec *rec;
    df_u8 *table;
    df_u32 bitfield;
    df_u32 latword;
    int longitude;
    int latitude;
    int x;
    int y;
    char name[16];

    map_file(name, "MAPTABLE.", region);
    rec = bsa_find_name(maps, name);
    if (!rec) {
        return -1;
    }
    table = bsa_read(maps, rec);
    if (!table) {
        return -1;
    }
    if ((df_u32)index * TABLE_BYTES + TABLE_BYTES > rec->size) {
        mem_release(table, rec->size);
        return -1;
    }
    /*
     * Byte +12, after the type bits and the latitude: the kind of the
     * location's dungeon (DUN_TYPE_*), 255 for none. A dungeon's row is
     * the outside it lies under, as its climate is.
     */
    if (type) {
        *type = (int)table[(df_u32)index * TABLE_BYTES + 12u];
    }
    bitfield = df_ru32(table + (df_u32)index * TABLE_BYTES + 4u);
    latword = df_ru32(table + (df_u32)index * TABLE_BYTES + 8u);
    /* The table is given back (climate_pixel says why): a town chunk of the stream asked it for every town it loaded, 22 KB of Daggerfall's region each. */
    mem_release(table, rec->size);
    longitude = (int)((bitfield & 0x1ffffffu) >> 8);
    latitude = (int)((latword & 0xffffffu) >> 8);
    x = longitude / MAP_DIV;
    y = (MAP_H - 1) - (latitude / MAP_DIV);
    return climate_pixel(x, y);
}

/* Index of the exterior whose LocationNum is `which` in its region's two lists' bytes, or -1. */
static int exterior_numbered(const df_u8 *name_bytes, df_u32 name_size, const df_u8 *item_bytes, df_u32 item_size, int which)
{
    df_u32 count;
    df_u32 base;
    df_u32 i;

    if (name_size < 4) {
        return -1;
    }
    count = df_ru32(name_bytes);
    base = count * 4u;
    if (count < 1 || count > 4096 || item_size < base) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        df_u32 rel;
        df_u32 pos;
        df_u32 doors;
        df_u32 at;

        rel = df_ru32(item_bytes + i * 4u);
        if (rel > item_size - base) {
            continue;
        }
        pos = base + rel;
        if (pos + 4u > item_size) {
            continue;
        }
        doors = df_ru32(item_bytes + pos);
        if (doors > 4096) {
            continue;
        }
        at = pos + 4u + doors * 6u;
        if (at + LOC_ID + 2u > item_size) {
            continue;
        }
        if ((int)df_ru16(item_bytes + at + LOC_ID) == which) {
            return (int)i;
        }
    }
    return -1;
}

/*
 * Index of the exterior whose LocationNum is `which`, or -1. The two lists are read and given back (climate_pixel says why): every dungeon's load asked it,
 * once or twice, and kept Daggerfall's region's 2 MB of MAPPITEM each time; a new vampire's crypt search (curse_haunt) loaded every dungeon of the region,
 * 268 of them in Daggerfall's, and asked for 577 MB.
 */
static int find_exterior(Bsa *maps, int region, int which)
{
    const BsaRec *names;
    const BsaRec *items;
    df_u8 *name_bytes;
    df_u8 *item_bytes;
    char name[16];
    int index;

    map_file(name, "MAPNAMES.", region);
    names = bsa_find_name(maps, name);
    map_file(name, "MAPPITEM.", region);
    items = bsa_find_name(maps, name);
    if (!names || !items) {
        return -1;
    }
    name_bytes = bsa_read(maps, names);
    item_bytes = bsa_read(maps, items);
    index = name_bytes && item_bytes ? exterior_numbered(name_bytes, names->size, item_bytes, items->size, which) : -1;
    if (item_bytes) {
        mem_release(item_bytes, items->size);
    }
    if (name_bytes) {
        mem_release(name_bytes, names->size);
    }
    return index;
}

static int read_climate(Bsa *maps, int region, int parent, int self_id, int *type)
{
    int which;
    int index;

    which = parent ? parent : self_id;
    index = find_exterior(maps, region, which);
    if (index < 0 && parent && self_id != parent) {
        index = find_exterior(maps, region, self_id);
    }
    if (index < 0) {
        return -1;
    }
    return climate_of_index(maps, region, index, type);
}

int dungeon_load(Dungeon *out)
{
    Bsa *maps;
    const BsaRec *rec;
    df_u8 *bytes;
    df_u32 count;
    df_u32 base;
    df_u32 i;

    why("load failed");
    if (!out) {
        return 0;
    }
    out->nblocks = 0;
    out->title[0] = 0;
    out->location_id = 0;
    out->exterior_id = 0;
    out->climate = 0;
    out->dungeon_type = DUN_TYPE_NONE;
    out->outdoor = 0;
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        why(MAP_NAME);
        return 0;
    }
    rec = bsa_find_name(maps, REGION_NAME);
    if (!rec) {
        why(REGION_NAME);
        bsa_close(maps);
        return 0;
    }
    bytes = bsa_read(maps, rec);
    if (!bytes || rec->size < 12) {
        if (bytes) {
            mem_release(bytes, rec->size);
        }
        bsa_close(maps);
        why(REGION_NAME);
        return 0;
    }
    count = df_ru32(bytes);
    if (count < 1 || count > 4096 || rec->size < 4u + count * 8u) {
        why(REGION_NAME);
        mem_release(bytes, rec->size);
        bsa_close(maps);
        return 0;
    }
    base = 4u + count * 8u;
    for (i = 0; i < count; i++) {
        df_u32 rel;
        df_u32 pos;

        rel = df_ru32(bytes + 4u + i * 8u);
        if (rel > rec->size - base) {
            continue;
        }
        pos = base + rel;
        {
            int got;

            /* take_hold copies what it takes (the title, the blocks): the record is given back below (climate_pixel says why). */
            got = take_hold(bytes + pos, rec->size - pos, out, maps);
            if (got < 0) {
                mem_release(bytes, rec->size);
                bsa_close(maps);
                return 0;
            }
            if (got > 0) {
                out->region = 17;
                out->index = (int)i;
                mem_release(bytes, rec->size);
                bsa_close(maps);
                why("");
                return 1;
            }
        }
    }
    mem_release(bytes, rec->size);
    bsa_close(maps);
    why(HOLD_NAME);
    return 0;
}

static void region_name(char *dst, int region)
{
    map_file(dst, "MAPDITEM.", region);
}

/* Walk one MAPDITEM. visit returns 0 to stop. Returns 0 if the file is missing. */
static int each_record(Bsa *maps, int region,
                       int (*visit)(const df_u8 *rec, df_u32 size, int index, void *user),
                       void *user)
{
    char name[16];
    const BsaRec *file;
    df_u8 *bytes;
    df_u32 count;
    df_u32 base;
    df_u32 i;

    region_name(name, region);
    file = bsa_find_name(maps, name);
    if (!file) {
        return 1;
    }
    if (file->size < 12) {
        return 1;
    }
    bytes = bsa_read(maps, file);
    if (!bytes) {
        why(name);
        return 0;
    }
    count = df_ru32(bytes);
    if (count < 1 || count > 4096 || file->size < 4u + count * 8u) {
        mem_release(bytes, file->size);
        return 1;
    }
    base = 4u + count * 8u;
    /* The visits copy what they take (a title, the blocks, a row of the list): the record is given back after them (climate_pixel says why). */
    for (i = 0; i < count; i++) {
        df_u32 rel;
        df_u32 pos;

        rel = df_ru32(bytes + 4u + i * 8u);
        if (rel > file->size - base) {
            continue;
        }
        pos = base + rel;
        if (!visit(bytes + pos, file->size - pos, (int)i, user)) {
            break;
        }
    }
    mem_release(bytes, file->size);
    return 1;
}

struct ListWalk {
    DunRef *out;
    int cap;
    int n;
    int region;
};

static int list_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct ListWalk *walk;
    Dungeon dun;
    df_u32 at;
    DunRef *row;

    walk = (struct ListWalk *)user;
    if (!location_at(rec, size, &at)) {
        return 1;
    }
    read_title(dun.title, rec + at + LOC_NAME);
    if (!read_blocks(rec, size, at, &dun)) {
        return 1;
    }
    if (walk->out && walk->n < walk->cap) {
        row = &walk->out[walk->n];
        df_copy(row->name, dun.title, (int)sizeof(row->name));
        row->region = walk->region;
        row->index = index;
        row->nblocks = dun.nblocks;
        row->location_id = dun.location_id;
        row->exterior_id = dun.exterior_id;
        row->outdoor = 0;
    }
    walk->n++;
    return 1;
}

int dungeon_list(DunRef *out, int cap)
{
    Bsa *maps;
    struct ListWalk walk;
    int region;

    why("load failed");
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        why(MAP_NAME);
        return 0;
    }
    walk.out = out;
    walk.cap = cap;
    walk.n = 0;
    for (region = 0; region < DUN_REGIONS; region++) {
        walk.region = region;
        if (!each_record(maps, region, list_visit, &walk)) {
            bsa_close(maps);
            return 0;
        }
    }
    bsa_close(maps);
    why("");
    return walk.n;
}

struct OneWalk {
    int want;
    int region;
    Dungeon *out;
    Bsa *maps;
    int found;
    int bad;
};

static int one_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct OneWalk *walk;
    df_u32 at;

    walk = (struct OneWalk *)user;
    if (index != walk->want) {
        return 1;
    }
    walk->found = 1;
    if (!location_at(rec, size, &at)) {
        why("dungeon record");
        walk->bad = 1;
        return 0;
    }
    read_title(walk->out->title, rec + at + LOC_NAME);
    if (!read_blocks(rec, size, at, walk->out)
        || !apply_climate(rec, at, walk->out, walk->maps, walk->region)) {
        walk->bad = 1;
        return 0;
    }
    return 0;
}

int dungeon_load_at(int region, int index, Dungeon *out)
{
    Bsa *maps;
    struct OneWalk walk;
    char name[16];

    why("load failed");
    if (!out || region < 0 || region >= DUN_REGIONS || index < 0) {
        return 0;
    }
    out->nblocks = 0;
    out->title[0] = 0;
    out->location_id = 0;
    out->exterior_id = 0;
    out->climate = 0;
    out->dungeon_type = DUN_TYPE_NONE;
    out->outdoor = 0;
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        why(MAP_NAME);
        return 0;
    }
    out->region = region;
    out->index = index;
    walk.want = index;
    walk.region = region;
    walk.out = out;
    walk.maps = maps;
    walk.found = 0;
    walk.bad = 0;
    if (!each_record(maps, region, one_visit, &walk)) {
        bsa_close(maps);
        return 0;
    }
    bsa_close(maps);
    if (walk.bad || !walk.found || out->nblocks < 1) {
        if (!walk.bad) {
            region_name(name, region);
            why(name);
        }
        return 0;
    }
    why("");
    return 1;
}

/*
 * RMB block file. Prefixes are the building kind. Letter 1 is the
 * location's letter when bit 0x10 is set, otherwise A. Letter 2 is
 * ALMS from the top two bits of (character * 2) masked to a byte.
 * Temples (index 13 and 14) use a letter plus the number. Everything
 * else uses a two-digit number, three when the number is 100 or more.
 */
static const char *const g_rmb_prefix[45] = {
    "TVRN", "GENR", "RESI", "WEAP", "ARMR", "ALCH", "BANK", "BOOK",
    "CLOT", "FURN", "GEMS", "LIBR", "PAWN", "TEMP", "TEMP", "PALA",
    "FARM", "DUNG", "CAST", "MANR", "SHRI", "RUIN", "SHCK", "GRVE",
    "FILL", "KRAV", "KDRA", "KOWL", "KMOO", "KCAN", "KFLA", "KHOR",
    "KROS", "KWHE", "KSCA", "KHAW", "MAGE", "THIE", "DARK", "FIGH",
    "CUST", "WALL", "MARK", "SHIP", "WITC"
};

static const char g_letter2[] = "ALMS";

static int emit_char(char *dst, int n, char c)
{
    if (n < 0 || n >= DUN_NAME_MAX - 1) {
        return -1;
    }
    dst[n] = c;
    return n + 1;
}

static int emit_str(char *dst, int n, const char *s)
{
    int i;

    for (i = 0; s[i]; i++) {
        n = emit_char(dst, n, s[i]);
        if (n < 0) {
            return -1;
        }
    }
    return n;
}

static int emit_dec(char *dst, int n, int value, int width)
{
    char tmp[8];
    int k;

    if (value < 0) {
        value = 0;
    }
    k = 0;
    do {
        tmp[k++] = (char)('0' + (value % 10));
        value /= 10;
    } while (value && k < (int)sizeof(tmp));
    while (k < width && k < (int)sizeof(tmp)) {
        tmp[k++] = '0';
    }
    while (k > 0) {
        n = emit_char(dst, n, tmp[--k]);
        if (n < 0) {
            return -1;
        }
    }
    return n;
}

static int rmb_block_name(char *dst, int letter1, int block_index, int block_number, int block_character)
{
    int n;
    int letter;

    if (block_index < 0 || block_index >= (int)(sizeof(g_rmb_prefix) / sizeof(g_rmb_prefix[0]))) {
        return 0;
    }
    n = emit_str(dst, 0, g_rmb_prefix[block_index]);
    if ((block_character & 0x10) && letter1 >= 32 && letter1 < 127) {
        letter = letter1;
    } else {
        letter = 'A';
    }
    n = emit_char(dst, n, (char)letter);
    n = emit_char(dst, n, g_letter2[((block_character * 2) & 0xff) >> 6]);
    if (n < 0) {
        return 0;
    }
    if (block_index == 13 || block_index == 14) {
        n = emit_char(dst, n, (char)((block_character & 0x0f) + 65));
        n = emit_dec(dst, n, block_number, 1);
    } else if (block_number >= 100) {
        n = emit_dec(dst, n, block_number, 3);
    } else {
        n = emit_dec(dst, n, block_number, 2);
    }
    n = emit_str(dst, n, ".RMB");
    if (n < 0) {
        return 0;
    }
    dst[n] = 0;
    return 1;
}

static void read_map_name(char *dst, const df_u8 *src)
{
    int i;

    for (i = 0; i < 32 && src[i]; i++) {
        dst[i] = (char)src[i];
    }
    dst[i] = 0;
}

/* Past the doors and the shared header. 0 when the record is short. */
static int exterior_at(const df_u8 *rec, df_u32 size, df_u32 *ext_out, int *width, int *height, int *letter1)
{
    df_u32 doors;
    df_u32 at;
    int buildings;
    df_u32 ext;

    if (size < 4) {
        return 0;
    }
    doors = df_ru32(rec);
    if (doors > 4096) {
        return 0;
    }
    at = 4u + doors * 6u;
    if (at > size || size - at < (df_u32)LOC_TAIL + 2u) {
        return 0;
    }
    buildings = (int)df_ru16(rec + at + LOC_TAIL);
    if (buildings < 0 || buildings > 4096) {
        return 0;
    }
    ext = at + EXT_BUILDING_START + (df_u32)buildings * EXT_BUILDING_BYTES;
    if (ext > size || size - ext < 241u) {
        return 0;
    }
    *width = (int)rec[ext + 40];
    *height = (int)rec[ext + 41];
    *letter1 = (int)rec[ext + 46];
    if (*width < 1 || *height < 1 || (*width * *height) > DUN_MAX_BLOCKS) {
        return 0;
    }
    *ext_out = ext;
    return 1;
}

static int fill_rmb_blocks(const df_u8 *rec, df_u32 ext, int width, int height, int letter1, Dungeon *out)
{
    int n;
    int i;

    n = width * height;
    out->nblocks = 0;
    for (i = 0; i < n; i++) {
        int block_index;
        int block_number;
        int block_character;
        DunBlock *blk;

        block_index = (int)rec[ext + 49u + (df_u32)i];
        block_number = (int)rec[ext + 113u + (df_u32)i];
        block_character = (int)rec[ext + 177u + (df_u32)i];
        blk = &out->block[out->nblocks];
        if (!rmb_block_name(blk->name, letter1, block_index, block_number, block_character)) {
            why("block name");
            return 0;
        }
        blk->x = i % width;
        blk->z = i / width;
        blk->start = 0;
        out->nblocks++;
    }
    return 1;
}

typedef struct ExtNames {
    const df_u8 *names;
    df_u32 name_bytes;
    int region;
} ExtNames;

struct ExtWalk {
    ExtNames src;
    DunRef *out;
    int cap;
    int n;
};

/*
 * exterior_keep: while on, MAPS.BSA stays open and the last region's
 * MAPNAMES and MAPPITEM stay read, in a heap of their own. A streamed
 * world asks for town after town of one region; opening the archive and
 * reading the region again for each was a millisecond on the host, a
 * dropped frame or two on the 233 (docs/streaming.md).
 */
static int g_keep;
static MemHeap *g_keep_heap;
static Bsa *g_keep_maps;
static int g_keep_region = -1;
static df_u8 *g_keep_names;
static df_u8 *g_keep_items;
static df_u32 g_keep_nsize;
static df_u32 g_keep_isize;

void exterior_keep(int on)
{
    if (g_keep_maps) {
        bsa_close(g_keep_maps);
    }
    mem_heap_delete(g_keep_heap);
    g_keep_maps = 0;
    g_keep_heap = 0;
    g_keep_region = -1;
    g_keep = on ? 1 : 0;
    /* Opened now, on the caller's heap: a load may run in a heap thrown away after it. */
    if (g_keep) {
        g_keep_maps = bsa_open(MAP_NAME);
        g_keep = g_keep_maps != 0;
    }
}

/* The region's names and items: 1 read, -1 when the region has none, 0 when a read failed. */
static int region_bytes(Bsa *maps, int region, df_u8 **names, df_u32 *nsize,
                        df_u8 **items, df_u32 *isize)
{
    char name[16];
    const BsaRec *names_rec;
    const BsaRec *items_rec;
    MemHeap *was;

    if (g_keep && region == g_keep_region) {
        *names = g_keep_names;
        *nsize = g_keep_nsize;
        *items = g_keep_items;
        *isize = g_keep_isize;
        return 1;
    }
    map_file(name, "MAPNAMES.", region);
    names_rec = bsa_find_name(maps, name);
    map_file(name, "MAPPITEM.", region);
    items_rec = bsa_find_name(maps, name);
    if (!names_rec || !items_rec || names_rec->size < 4 || items_rec->size < 4) {
        return -1;
    }
    was = 0;
    if (g_keep) {
        /* The last region's bytes go; this one's are kept instead. */
        mem_heap_delete(g_keep_heap);
        g_keep_region = -1;
        g_keep_heap = mem_heap_new();
        was = mem_heap_use(g_keep_heap);
    }
    *names = bsa_read(maps, names_rec);
    *items = bsa_read(maps, items_rec);
    if (g_keep) {
        mem_heap_use(was);
    }
    if (!*names || !*items) {
        /* Outside the keep, the one read is given back (each_exterior gives back both after its walk); the keep's heap goes with the next region. */
        if (!g_keep && *names) {
            mem_release(*names, names_rec->size);
        }
        if (!g_keep && *items) {
            mem_release(*items, items_rec->size);
        }
        why(name);
        return 0;
    }
    *nsize = names_rec->size;
    *isize = items_rec->size;
    if (g_keep) {
        g_keep_region = region;
        g_keep_names = *names;
        g_keep_items = *items;
        g_keep_nsize = *nsize;
        g_keep_isize = *isize;
    }
    return 1;
}

static int each_exterior(Bsa *maps, int region, ExtNames *src,
                         int (*visit)(const df_u8 *rec, df_u32 size, int index, void *user),
                         void *user)
{
    df_u8 *names;
    df_u8 *items;
    df_u32 nsize;
    df_u32 isize;
    df_u32 count;
    df_u32 base;
    df_u32 i;
    int got;

    got = region_bytes(maps, region, &names, &nsize, &items, &isize);
    if (got <= 0) {
        return got < 0;
    }
    count = df_ru32(names);
    base = count * 4u;
    if (count >= 1 && count <= 4096 && isize >= base && 4u + count * 32u <= nsize) {
        src->names = names;
        src->name_bytes = nsize;
        src->region = region;
        for (i = 0; i < count; i++) {
            df_u32 rel;
            df_u32 pos;

            rel = df_ru32(items + i * 4u);
            if (rel > isize - base) {
                continue;
            }
            pos = base + rel;
            if (!visit(items + pos, isize - pos, (int)i, user)) {
                break;
            }
        }
    }
    /*
     * Outside the stream's keep (dungeon_keep_region), the region's two lists are given back after the walk (climate_pixel says why): a bank's ship or house
     * (exterior_is_port, exterior_load_town), a quest's search through every region (exterior_find_number) and a dungeon's outside (dungeon_outside) each
     * kept Daggerfall's 2 MB of MAPPITEM. The visits copy what they take; src->names is theirs only during the walk.
     */
    if (!g_keep) {
        src->names = 0;
        src->name_bytes = 0;
        mem_release(items, isize);
        mem_release(names, nsize);
    }
    return 1;
}

static int ext_list_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct ExtWalk *walk;
    df_u32 ext;
    int width;
    int height;
    int letter1;
    DunRef *row;

    walk = (struct ExtWalk *)user;
    if (!exterior_at(rec, size, &ext, &width, &height, &letter1)) {
        return 1;
    }
    if (walk->out && walk->n < walk->cap) {
        row = &walk->out[walk->n];
        if (4u + (df_u32)index * 32u + 32u <= walk->src.name_bytes) {
            read_map_name(row->name, walk->src.names + 4u + (df_u32)index * 32u);
        } else {
            row->name[0] = 0;
        }
        row->region = walk->src.region;
        row->index = index;
        row->nblocks = width * height;
        row->location_id = 0;
        row->exterior_id = 0;
        if (size >= 4) {
            df_u32 doors;
            df_u32 at;

            doors = df_ru32(rec);
            at = 4u + doors * 6u;
            if (doors <= 4096 && at + LOC_ID + 2u <= size) {
                row->location_id = (int)df_ru16(rec + at + LOC_ID);
            }
        }
        row->exterior_id = row->location_id;
        row->outdoor = 1;
    }
    walk->n++;
    return 1;
}

struct ExtFind {
    int number;
    int index;
};

/* An outside's LOC_ID against the number asked: the visit stops (returns 0) at the first match. */
static int ext_find_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct ExtFind *find;
    df_u32 ext, doors, at;
    int width, height, letter1;

    find = (struct ExtFind *)user;
    if (!exterior_at(rec, size, &ext, &width, &height, &letter1)) {
        return 1;
    }
    if (size >= 4) {
        doors = df_ru32(rec);
        at = 4u + doors * 6u;
        if (doors <= 4096 && at + LOC_ID + 2u <= size && (int)df_ru16(rec + at + LOC_ID) == find->number) {
            find->index = index;
            return 0;
        }
    }
    return 1;
}

int exterior_find_number(int number, int *region, int *index)
{
    Bsa *maps;
    ExtNames src;
    struct ExtFind find;
    int r;

    *region = -1; *index = -1;
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        return 0;
    }
    find.number = number; find.index = -1;
    src.names = 0; src.name_bytes = 0;
    for (r = 0; r < DUN_REGIONS && find.index < 0; r++) {
        src.region = r;
        each_exterior(maps, r, &src, ext_find_visit, &find);
        if (find.index >= 0) { *region = r; *index = find.index; }
    }
    bsa_close(maps);
    return find.index >= 0;
}

int exterior_list_region(int region, DunRef *out, int cap)
{
    Bsa *maps;
    struct ExtWalk walk;

    if (region < 0 || region >= DUN_REGIONS) {
        return 0;
    }
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        return 0;
    }
    walk.out = out;
    walk.cap = cap;
    walk.n = 0;
    walk.src.names = 0;
    walk.src.name_bytes = 0;
    walk.src.region = region;
    each_exterior(maps, region, &walk.src, ext_list_visit, &walk);
    bsa_close(maps);
    return walk.n;
}

int exterior_list(DunRef *out, int cap)
{
    Bsa *maps;
    struct ExtWalk walk;
    int region;

    why("load failed");
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        why(MAP_NAME);
        return 0;
    }
    walk.out = out;
    walk.cap = cap;
    walk.n = 0;
    walk.src.names = 0;
    walk.src.name_bytes = 0;
    walk.src.region = 0;
    for (region = 0; region < DUN_REGIONS; region++) {
        if (!each_exterior(maps, region, &walk.src, ext_list_visit, &walk)) {
            bsa_close(maps);
            return 0;
        }
    }
    bsa_close(maps);
    why("");
    return walk.n;
}

struct ExtOne {
    ExtNames src;
    int want;
    Dungeon *out;
    Bsa *maps;
    ExteriorBuildings *buildings;
    int found;
    int bad;
};

static int ext_one_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct ExtOne *one;
    df_u32 ext;
    int width;
    int height;
    int letter1;
    df_u32 doors;
    df_u32 at;

    one = (struct ExtOne *)user;
    if (index != one->want) {
        return 1;
    }
    one->found = 1;
    if (!exterior_at(rec, size, &ext, &width, &height, &letter1)) {
        why("exterior record");
        one->bad = 1;
        return 0;
    }
    if (4u + (df_u32)index * 32u + 32u > one->src.name_bytes || !one->src.names) {
        why("map name");
        one->bad = 1;
        return 0;
    }
    read_map_name(one->out->title, one->src.names + 4u + (df_u32)index * 32u);
    if (!fill_rmb_blocks(rec, ext, width, height, letter1, one->out)) {
        one->bad = 1;
        return 0;
    }
    doors = df_ru32(rec);
    at = 4u + doors * 6u;
    if (one->buildings) {
        ExteriorBuildings *buildings = one->buildings;
        int i, count = (int)df_ru16(rec + at + LOC_TAIL);
        const df_u8 *row = rec + at + EXT_BUILDING_START;

        buildings->location_id = df_ru32(rec + at + LOC_OBJECT_ID);
        buildings->count = count < buildings->capacity ? count : buildings->capacity;
        for (i = 0; i < buildings->count; i++, row += EXT_BUILDING_BYTES) {
            buildings->rows[i].id = df_ru32(row + EXT_BUILDING_ID);
            buildings->rows[i].name_seed = df_ru16(row);
            mem_zero(buildings->rows[i].sites, sizeof(buildings->rows[i].sites));
        }
        for (i = 0; i < (int)doors; i++) {
            const df_u8 *site = rec + 4 + i * 6;
            int building = df_ru16(site), flags = df_ru16(site + 2) & 0x5000;

            if (building >= buildings->count || !flags) { continue; }
            buildings->rows[building].sites[SITE_ANY]++;
            if (flags == DUN_SITE_PERSON) { buildings->rows[building].sites[SITE_QUEST]++; }
            if (flags & DUN_SITE_ITEM) { buildings->rows[building].sites[SITE_ITEM]++; }
        }
    }
    one->out->location_id = (int)df_ru16(rec + at + LOC_ID);
    one->out->exterior_id = one->out->location_id;
    one->out->climate = climate_of_index(one->maps, one->src.region, index, 0);
    if (climate_family(one->out->climate) < 0) {
        why("climate");
        one->bad = 1;
        return 0;
    }
    one->out->outdoor = 1;
    return 0;
}

int exterior_load_town(int region, int index, Dungeon *out, ExteriorBuildings *buildings)
{
    Bsa *maps;
    struct ExtOne one;
    char name[16];

    why("load failed");
    if (buildings) { buildings->count = 0; }
    if (!out || region < 0 || region >= DUN_REGIONS || index < 0) {
        return 0;
    }
    out->nblocks = 0;
    out->title[0] = 0;
    out->location_id = 0;
    out->exterior_id = 0;
    out->climate = 0;
    out->dungeon_type = DUN_TYPE_NONE;
    out->outdoor = 0;
    maps = g_keep ? g_keep_maps : bsa_open(MAP_NAME);
    if (!maps) {
        why(MAP_NAME);
        return 0;
    }
    out->region = region;
    out->index = index;
    one.src.names = 0;
    one.src.name_bytes = 0;
    one.src.region = region;
    one.want = index;
    one.out = out;
    one.maps = maps;
    one.buildings = buildings;
    one.found = 0;
    one.bad = 0;
    if (!each_exterior(maps, region, &one.src, ext_one_visit, &one)) {
        if (!g_keep) {
            bsa_close(maps);
        }
        return 0;
    }
    if (!g_keep) {
        bsa_close(maps);
    }
    if (one.bad || !one.found || out->nblocks < 1) {
        if (!one.bad) {
            map_file(name, "MAPPITEM.", region);
            why(name);
        }
        return 0;
    }
    why("");
    return 1;
}

int exterior_load_at(int region, int index, Dungeon *out)
{
    return exterior_load_town(region, index, out, 0);
}

/* ---- A location's quest sites: the 6-byte records before its location record (quest-places-and-start.md 1) ---- */

struct SiteWalk {
    int want;
    DunSite *out;
    int cap;
    int n;
    int found;
    ExtNames src;
};

static void sites_of(const df_u8 *rec, df_u32 size, struct SiteWalk *walk)
{
    df_u32 doors, i;

    walk->found = 1;
    doors = df_ru32(rec);
    if (doors > 4096 || 4u + doors * 6u > size) { return; }
    for (i = 0; i < doors; i++) {
        if (walk->out && walk->n < walk->cap) {
            walk->out[walk->n].building = df_ru16(rec + 4 + i * 6);
            walk->out[walk->n].flags = df_ru16(rec + 6 + i * 6);
            walk->out[walk->n].object = df_ru16(rec + 8 + i * 6);
        }
        walk->n++;
    }
}

static int site_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct SiteWalk *walk;

    walk = (struct SiteWalk *)user;
    if (index != walk->want) { return 1; }
    sites_of(rec, size, walk);
    return 0;
}

/* Where a MAPTABLE row keeps its dungeon's kind and its services. */
#define TABLE_DUNGEON_TYPE 12u
#define TABLE_SERVICES 13u

struct ExtNumbers {
    ExtNames src;
    int *numbers;
    int cap;
    int n;
};

static int ext_number_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct ExtNumbers *walk;
    df_u32 doors;
    df_u32 at;

    walk = (struct ExtNumbers *)user;
    if (index >= walk->n) {
        walk->n = index + 1;
    }
    if (index >= walk->cap || size < 4u) {
        return 1;
    }
    doors = df_ru32(rec);
    at = 4u + doors * 6u;
    walk->numbers[index] = doors <= 4096 && at + LOC_ID + 2u <= size ? (int)df_ru16(rec + at + LOC_ID) : -1;
    return 1;
}

int exterior_numbers(int region, int *numbers, int cap)
{
    Bsa *maps;
    struct ExtNumbers walk;
    int i;

    if (region < 0 || region >= DUN_REGIONS || !numbers) {
        return 0;
    }
    for (i = 0; i < cap; i++) {
        numbers[i] = -1;
    }
    maps = g_keep ? g_keep_maps : bsa_open(MAP_NAME);
    if (!maps) {
        return 0;
    }
    walk.src.names = 0;
    walk.src.name_bytes = 0;
    walk.src.region = region;
    walk.numbers = numbers;
    walk.cap = cap;
    walk.n = 0;
    if (!each_exterior(maps, region, &walk.src, ext_number_visit, &walk)) {
        walk.n = 0;
    }
    if (!g_keep) {
        bsa_close(maps);
    }
    return walk.n;
}

int dungeon_ref_kind(const DunRef *ref, const int *numbers, int rows, const unsigned char *kinds, int kinds_n)
{
    int i;
    int want;
    int pass;

    /* read_climate's order: the parent's number (exterior_id), then the dungeon's own when they differ. */
    for (pass = 0; pass < 2; pass++) {
        want = pass ? ref->location_id : ref->exterior_id;
        if (pass && want == ref->exterior_id) {
            break;
        }
        for (i = 0; i < rows; i++) {
            if (numbers[i] == want) {
                return i < kinds_n ? kinds[i] : DUN_TYPE_NONE;
            }
        }
    }
    return DUN_TYPE_NONE;
}

int exterior_table(int region, unsigned char *dungeon_types, df_u32 *services, int cap)
{
    Bsa *maps;
    const BsaRec *rec;
    df_u8 *table;
    char name[16];
    int count, i;

    if (region < 0 || region >= DUN_REGIONS) { return 0; }
    maps = bsa_open(MAP_NAME);
    if (!maps) { return 0; }
    count = 0;
    map_file(name, "MAPTABLE.", region);
    rec = bsa_find_name(maps, name);
    table = rec ? bsa_read(maps, rec) : 0;
    if (table) {
        count = (int)(rec->size / TABLE_BYTES);
        for (i = 0; i < count && i < cap; i++) {
            const df_u8 *row = table + (df_u32)i * TABLE_BYTES;

            if (dungeon_types) { dungeon_types[i] = row[TABLE_DUNGEON_TYPE]; }
            if (services) { services[i] = df_ru32(row + TABLE_SERVICES); }
        }
        /* Given back at once, as exterior_services gives its own: every talk's regional search and quest binding asked again, and a streamed world's heap kept each copy to the session's end. */
        mem_release(table, rec->size);
    }
    bsa_close(maps);
    return count;
}

df_u32 exterior_services(int region, int index)
{
    Bsa *maps;
    const BsaRec *rec;
    df_u8 *table;
    char name[16];
    df_u32 services = 0;

    if (region < 0 || region >= DUN_REGIONS || index < 0) { return 0; }
    maps = bsa_open(MAP_NAME);
    if (!maps) { return 0; }
    map_file(name, "MAPTABLE.", region);
    rec = bsa_find_name(maps, name);
    table = rec ? bsa_read(maps, rec) : 0;
    if (table && (df_u32)index < rec->size / TABLE_BYTES) { services = df_ru32(table + (df_u32)index * TABLE_BYTES + TABLE_SERVICES); }
    /* Given back at once: asked once a town in a streamed world, whose heap frees nothing until the session closes. */
    if (table) { mem_release(table, rec->size); }
    bsa_close(maps);
    return services;
}

int dungeon_sites(int region, int index, DunSite *out, int cap)
{
    Bsa *maps;
    struct SiteWalk walk;

    if (region < 0 || region >= DUN_REGIONS || index < 0) { return 0; }
    maps = bsa_open(MAP_NAME);
    if (!maps) { return 0; }
    walk.want = index; walk.out = out; walk.cap = cap; walk.n = 0; walk.found = 0;
    each_record(maps, region, site_visit, &walk);
    bsa_close(maps);
    return walk.n;
}

static int ext_site_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct SiteWalk *walk;

    walk = (struct SiteWalk *)user;
    if (index != walk->want) { return 1; }
    sites_of(rec, size, walk);
    return 0;
}

int exterior_sites(int region, int index, DunSite *out, int cap)
{
    Bsa *maps;
    struct SiteWalk walk;

    if (region < 0 || region >= DUN_REGIONS || index < 0) { return 0; }
    maps = g_keep ? g_keep_maps : bsa_open(MAP_NAME);
    if (!maps) { return 0; }
    walk.want = index; walk.out = out; walk.cap = cap; walk.n = 0; walk.found = 0;
    walk.src.names = 0; walk.src.name_bytes = 0; walk.src.region = region;
    each_exterior(maps, region, &walk.src, ext_site_visit, &walk);
    if (!g_keep) { bsa_close(maps); }
    return walk.n;
}

/* Whether the exterior at index of a region is a port. After the doors comes the 119-byte location record (its building count, a u16, at +0x70), then the buildings of 26 bytes, then the exterior data,
 * whose byte at +0x2F is DFU's PortTownAndUnknown: 16 in the 39 ports (every one has a bank); the original's bank sells ships wherever it is not 0, which also counts eight small towns with a low
 * value and no bit 16: bit 16 is taken. */
#define LOC_RECORD_BYTES 0x77
#define LOC_BUILDING_COUNT 0x70
#define LOC_BUILDING_BYTES 26
#define EXTERIOR_PORT 0x2F
#define PORT_BIT 16
struct PortWalk {
    int want;
    int port;
    ExtNames src;
};

static int port_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct PortWalk *walk;
    df_u32 doors, at, exterior;

    walk = (struct PortWalk *)user;
    if (index != walk->want) { return 1; }
    if (size >= 4) {
        doors = df_ru32(rec);
        at = 4u + doors * 6u;
        if (doors <= 4096 && at + LOC_RECORD_BYTES <= size) {
            exterior = at + LOC_RECORD_BYTES + LOC_BUILDING_BYTES * (df_u32)df_ru16(rec + at + LOC_BUILDING_COUNT);
            if (exterior + EXTERIOR_PORT + 1u <= size) { walk->port = (rec[exterior + EXTERIOR_PORT] & PORT_BIT) != 0; }
        }
    }
    return 0;
}

int exterior_is_port(int region, int index)
{
    Bsa *maps;
    struct PortWalk walk;

    if (region < 0 || region >= DUN_REGIONS || index < 0) { return 0; }
    maps = g_keep ? g_keep_maps : bsa_open(MAP_NAME);
    if (!maps) { return 0; }
    walk.want = index; walk.port = 0; walk.src.names = 0; walk.src.name_bytes = 0; walk.src.region = region;
    each_exterior(maps, region, &walk.src, port_visit, &walk);
    if (!g_keep) { bsa_close(maps); }
    return walk.port;
}

const char *dungeon_error(void)
{
    return g_why;
}

/* A walk over one region's records for the location numbered want: found its index, -1 for none. */
struct PairWalk {
    int want;
    int found;
    ExtNames src;
};

static int outside_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct PairWalk *walk;
    df_u32 doors;
    df_u32 at;

    walk = (struct PairWalk *)user;
    if (size < 4) {
        return 1;
    }
    doors = df_ru32(rec);
    at = 4u + doors * 6u;
    if (doors <= 4096 && at + LOC_ID + 2u <= size && (int)df_ru16(rec + at + LOC_ID) == walk->want) {
        walk->found = index;
        return 0;
    }
    return 1;
}

/*
 * dungeon_outside's answers, kept: the walk reads the region's whole
 * exterior list (about 2 MB for region 17) to find one index, and the
 * game asks where the player stands every frame (a quest's "is the
 * player in this place"). MAPS.BSA does not change while the program
 * runs, so an answer, found or -1, is good for ever. A file that would
 * not open is not kept. See docs/dungeons.md, The other half.
 */
#define OUTSIDE_MEMO 8
static struct {
    int region;
    int exterior_id;
    int found;
} g_outside_memo[OUTSIDE_MEMO];
static int g_outside_memos;
static int g_outside_next;

int dungeon_outside(int region, int exterior_id)
{
    Bsa *maps;
    struct PairWalk walk;
    int i;

    if (region < 0 || region >= DUN_REGIONS) {
        return -1;
    }
    for (i = 0; i < g_outside_memos; i++) {
        if (g_outside_memo[i].region == region && g_outside_memo[i].exterior_id == exterior_id) {
            return g_outside_memo[i].found;
        }
    }
    /* A stream open keeps MAPS.BSA and the region it last read: the same file, or a second open of it. */
    maps = g_keep ? g_keep_maps : bsa_open(MAP_NAME);
    if (!maps) {
        return -1;
    }
    walk.want = exterior_id;
    walk.found = -1;
    each_exterior(maps, region, &walk.src, outside_visit, &walk);
    if (!g_keep) {
        bsa_close(maps);
    }
    /* The oldest answer gives way when all are taken. */
    g_outside_memo[g_outside_next].region = region;
    g_outside_memo[g_outside_next].exterior_id = exterior_id;
    g_outside_memo[g_outside_next].found = walk.found;
    g_outside_next = (g_outside_next + 1) % OUTSIDE_MEMO;
    if (g_outside_memos < OUTSIDE_MEMO) {
        g_outside_memos++;
    }
    return walk.found;
}

static int under_visit(const df_u8 *rec, df_u32 size, int index, void *user)
{
    struct PairWalk *walk;
    Dungeon dun;
    df_u32 at;

    walk = (struct PairWalk *)user;
    if (!location_at(rec, size, &at) || !read_blocks(rec, size, at, &dun)) {
        return 1;
    }
    if (dun.exterior_id == walk->want) {
        walk->found = index;
        return 0;
    }
    return 1;
}

int dungeon_under(int region, int location_id)
{
    Bsa *maps;
    struct PairWalk walk;

    if (region < 0 || region >= DUN_REGIONS) {
        return -1;
    }
    maps = bsa_open(MAP_NAME);
    if (!maps) {
        return -1;
    }
    walk.want = location_id;
    walk.found = -1;
    each_record(maps, region, under_visit, &walk);
    bsa_close(maps);
    return walk.found;
}
