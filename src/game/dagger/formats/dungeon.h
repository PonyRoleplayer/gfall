#ifndef DF_DUNGEON_H
#define DF_DUNGEON_H

#include "engine/core/df.h"

/* RMB names run to TEMP + letters + a 3-digit number + ".RMB". */
#define DUN_NAME_MAX 16
#define DUN_MAX_BLOCKS 64

typedef struct DunBlock {
    char name[DUN_NAME_MAX];
    int x;
    int z;
    int start;
} DunBlock;

typedef struct Dungeon {
    char title[33];
    DunBlock block[DUN_MAX_BLOCKS];
    int nblocks;
    /* LocationNum in the dungeon record, and the climate id of its map pixel. */
    int location_id;
    /*
     * The location of the outside it lies under: a dungeon's parent, when
     * it names one, else its own number; an outside's own number.
     */
    int exterior_id;
    int climate;
    /*
     * A dungeon's kind (DUN_TYPE_*, MAPTABLE's byte at +12 for its
     * location): which creatures its random markers draw from
     * (docs/entities.md). DUN_TYPE_NONE for an outside.
     */
    int dungeon_type;
    /* 0 = RDB tiles of 2048. 1 = RMB tiles of 4096. */
    int outdoor;
    /* Where the map's lists have it: dungeon_load_at's or exterior_load_at's two numbers. */
    int region;
    int index;
} Dungeon;

/* Daggerfall's dungeon kinds (DFU's DFRegion.DungeonTypes), 0..18; 255 for none. */
enum {
    DUN_TYPE_CRYPT, DUN_TYPE_ORC_STRONGHOLD, DUN_TYPE_HUMAN_STRONGHOLD, DUN_TYPE_PRISON,
    DUN_TYPE_DESECRATED_TEMPLE, DUN_TYPE_MINE, DUN_TYPE_NATURAL_CAVE, DUN_TYPE_COVEN,
    DUN_TYPE_VAMPIRE_HAUNT, DUN_TYPE_LABORATORY, DUN_TYPE_HARPY_NEST, DUN_TYPE_RUINED_CASTLE,
    DUN_TYPE_SPIDER_NEST, DUN_TYPE_GIANT_STRONGHOLD, DUN_TYPE_DRAGONS_DEN,
    DUN_TYPE_BARBARIAN_STRONGHOLD, DUN_TYPE_VOLCANIC_CAVES, DUN_TYPE_SCORPION_NEST,
    DUN_TYPE_CEMETERY,
    DUN_TYPE_NONE = 255
};

/* One place. region is the file number (MAPDITEM.017 is 17).
   index is the record inside that file. outdoor is 0 for MAPDITEM
   and 1 for MAPPITEM. Climate is filled by the load call, not the list. */
typedef struct DunRef {
    char name[33];
    int region;
    int index;
    int nblocks;
    int location_id;
    int exterior_id;
    int outdoor;
} DunRef;

/* Classic region files are MAPDITEM.000 through MAPDITEM.061. */
#define DUN_REGIONS 62
/* The most locations a region's MAPNAMES lists (the count this file's readers accept). */
#define DUN_REGION_LOCATIONS 4096

/* Privateer's Hold from MAPDITEM.017. */
int dungeon_load(Dungeon *out);

/* Every dungeon record that has a block list. out may be null to count.
   A cap that is too small still returns the full count; extra records
   are not written. Bytes read for the scan stay allocated until exit. */
int dungeon_list(DunRef *out, int cap);

/* One dungeon record, including climate. 0 leaves dungeon_error set. */
int dungeon_load_at(int region, int index, Dungeon *out);

/* Every MAPPITEM location that has a block grid. Same cap rules as
   dungeon_list. Names come from MAPNAMES, which can be 32 bytes with
   no trailing NUL. */
int exterior_list(DunRef *out, int cap);

/* One outdoor location. Blocks are RMB names on a width*height grid. */
int exterior_load_at(int region, int index, Dungeon *out);
/* MAPPITEM's kept buildings, in exterior object ID order. */
enum { SITE_QUEST, SITE_ITEM, SITE_ANY, SITE_KINDS };
typedef struct ExteriorBuilding {
    df_u32 id;
    df_u16 name_seed;
    df_u16 sites[SITE_KINDS];
} ExteriorBuilding;
typedef struct ExteriorBuildings {
    ExteriorBuilding *rows;
    int capacity, count;
    df_u32 location_id;
} ExteriorBuildings;
int exterior_load_town(int region, int index, Dungeon *out, ExteriorBuildings *buildings);
/* One region's outdoor places, as exterior_list, in their MAPPITEM order: row i is index i. How many there are, which may be more than cap. */
int exterior_list_region(int region, DunRef *out, int cap);
/* The outside whose LOC_ID is number: its region and index; one open of MAPS.BSA, each region read once, stopping at the match. 1 when found. */
int exterior_find_number(int number, int *region, int *index);
/*
 * The two halves of a location, within one region: the index of the outside
 * whose number is exterior_id (a dungeon's Dungeon.exterior_id), and of the
 * dungeon under the town numbered location_id. -1 when the map has none.
 */
int dungeon_outside(int region, int exterior_id);
int dungeon_under(int region, int location_id);
/*
 * On: MAPS.BSA stays open and the last region's location records stay
 * read, for exterior_load_at after exterior_load_at (a streamed world).
 * Off (or on again) closes and frees them. Both on the current heap's
 * side: the archive on the current heap, the records in their own.
 */
void exterior_keep(int on);

/*
 * A location's quest sites (the 6-byte records ahead of its location record: really a list of where a quest may stand a person or put a thing): the building's index in the location (0xFFFF for
 * none), flags (0x4000 a quest marker 199.11 inside, 0x1000 an item marker 199.18, 0x2000 an NPC's flat with its faction in the low 10 bits, 0x8000 a woman) and the low word of the object's id.
 * Into out (cap) as many as fit; how many there are. A dungeon by its record's index, an outside by its place in its region's list.
 */
typedef struct DunSite {
    unsigned short building, flags, object;
} DunSite;
/* A site's flags: a quest marker for a person or a foe (TEXTURE.199 record 11) and one for an item (record 18), inside the location. */
#define DUN_SITE_PERSON 0x4000
#define DUN_SITE_ITEM 0x1000
int dungeon_sites(int region, int index, DunSite *out, int cap);
/*
 * Two columns of a region's MAPTABLE, a row a location, the same index as MAPPITEM, in one read: the kind of the location's dungeon (DUN_TYPE_*, DUN_TYPE_NONE for none; the byte at +12)
 * and its services (the four bytes at +13, the first the lowest: which kinds of building a town has, as FALL.EXE's location_has_service reads them). Either may be 0 when not wanted. Into
 * each as many rows as fit; how many locations the region has, 0 when the table will not read.
 */
int exterior_table(int region, unsigned char *dungeon_types, df_u32 *services, int cap);
/*
 * Each location's number (MAPPITEM's LocationNum, a dungeon's exterior_id or location_id names its outside by it) at its index in the region's list, the same index as
 * exterior_table's rows, in one walk of the region's lists: as many as fit in numbers; how many locations the region has, 0 when its lists will not read. With
 * exterior_table it gives every dungeon's kind in a region without loading each (a new vampire's crypt search; dungeon_load_at reads the region's lists for each one).
 */
int exterior_numbers(int region, int *numbers, int cap);
/*
 * A dungeon's kind (DUN_TYPE_*) from its region's numbers and kinds (exterior_numbers, exterior_table): the outside its exterior_id names, or the one its own number names
 * when that names none, as dungeon_load_at's climate read finds it; DUN_TYPE_NONE when neither does (where dungeon_load_at fails).
 */
int dungeon_ref_kind(const DunRef *ref, const int *numbers, int rows, const unsigned char *kinds, int kinds_n);
/* One row's services (as exterior_table's), for one town: 0 when the region's table will not read or has no such row. One read of MAPS.BSA. */
df_u32 exterior_services(int region, int index);
/*
 * A row's services, bit by bit, as FALL.EXE's location_has_service reads them (the decomp's run_0008795D.c; its notes in quests-math.md): a town has the bit set when it has a building
 * of the kind. The first byte is the temples, a bit a god (MAP_SERVICE_TEMPLE_FIRST the lowest: Akatosh, Arkay, Dibella, Julianos, Kynareth, Mara, Stendarr, Zen). The armourer's bit is
 * set in 766 towns and FALL.EXE never reads it (its service kind 4 has no case). Bits 19 and 20 are read for two kinds no table of ours asks for and are not named.
 */
#define MAP_SERVICE_TEMPLE_FIRST 0x1u
#define MAP_SERVICE_TEMPLES 0xffu
#define MAP_SERVICE_TAVERN 0x100u
#define MAP_SERVICE_WEAPONS 0x200u
#define MAP_SERVICE_ARMOUR 0x400u
#define MAP_SERVICE_ALCHEMIST 0x800u
#define MAP_SERVICE_BANK 0x1000u
#define MAP_SERVICE_BOOKS 0x2000u
#define MAP_SERVICE_CLOTHES 0x4000u
#define MAP_SERVICE_GEMS 0x8000u
#define MAP_SERVICE_LIBRARY 0x10000u
#define MAP_SERVICE_KNIGHTS 0x20000u
#define MAP_SERVICE_MAGES 0x40000u
#define MAP_SERVICE_FIGHTERS 0x200000u
#define MAP_SERVICE_PAWN 0x400000u
#define MAP_SERVICE_PALACE 0x800000u
#define MAP_SERVICE_GENERAL 0x1000000u
/* Whether an exterior (by its index in the region) is a port, where a ship can be bought. */
int exterior_is_port(int region, int index);
int exterior_sites(int region, int index, DunSite *out, int cap);

const char *dungeon_error(void);

#endif
