#ifndef DF_RMB_H
#define DF_RMB_H

#include "game/dagger/formats/rdb.h"

/*
 * One RMB block: the exterior shell of a town or wilderness location.
 * Building models, props, and flats. A house's inside loads on its own
 * (rmb_load_interior), when its door is used.
 * ground_file is the climate's ground archive (texture family + 2).
 * Pass 0 to skip the ground plane.
 * nature is the climate's nature archive (climate_nature): the block's
 * own trees and rocks, its ground scenery layer, come after its flats as
 * flats of that archive tagged FLAT_SCENERY, their base on the ground.
 * Pass 0 to leave them out.
 */

struct Bsa;

Block *rmb_load(const df_u8 *rmb, df_u32 size, struct Bsa *arch, int ground_file, int nature,
                ArchEnt *cache, int *ncache);
/*
 * The ARCH3D ids of every outside model rmb_load would place, in its
 * order, repeats included, at most cap. A streamed world parses them
 * into the cache one a frame (arch_cached) before rmb_load, which then
 * only places them.
 */
int rmb_model_ids(const df_u8 *rmb, df_u32 size, df_u32 *ids, int cap);
/* The trees and rocks of a block's ground scenery layer: the flats rmb_load adds when given a nature archive. 0 for a block too short to have the layer. */
int rmb_scenery_count(const df_u8 *rmb, df_u32 size);

/* A building record's type, faction, quality (0..20) and place in its block, as its outside is placed. 0 past the block's records. */
int rmb_building_at(const df_u8 *rmb, df_u32 size, int record, int *type, int *faction, int *quality, float *x, float *z);

/* Objects that advance Classic's town object counter, by RMB subrecord. */
#define RMB_BUILDINGS_MAX 32
typedef struct RmbObjectCounts {
    int outside, inside;
} RmbObjectCounts;
int rmb_object_counts(const df_u8 *rmb, df_u32 size, RmbObjectCounts out[RMB_BUILDINGS_MAX], int *loose);

/* The block's own editor marker (199) of that record, as the block places its flats: where a ship's deck starts (8). The one inside the block when several are. 0 when there is none. */
int rmb_editor_marker(const df_u8 *rmb, df_u32 size, int record, float *x, float *z);

/*
 * The inside of building record (its subrecord): models, flats, people,
 * the editor markers (199: 8 is where a visitor enters), and the hinged
 * doors of its door list, ModelAct.hinged. Placed as the building's
 * outside is, so the two meet at its doors. 0 when it has no inside.
 */
Block *rmb_load_interior(const df_u8 *rmb, df_u32 size, struct Bsa *arch, int record,
                         ArchEnt *cache, int *ncache);
/*
 * An interior's section 3 (the building's restriction points, 16 bytes each: x, y, z and a word whose byte 1 is the restriction: interior_restriction_at_player, run_0007E815.c 52..80,
 * which takes (data >> 8) & 255): each point placed in the interior's own frame as rmb_load_interior places its flats, and that byte. At most cap; the count. 0 when it has none.
 */
typedef struct RmbRestriction {
    float x, y, z;
    int level;
} RmbRestriction;
#define RMB_RESTRICTIONS_MAX 255
int rmb_restrictions(const df_u8 *rmb, df_u32 size, int record, RmbRestriction *out, int cap);
/*
 * What building record is (Daggerfall Unity's BuildingTypes: 15 a
 * tavern, 14 a temple, 17 and up houses) and its faction. 0 for none.
 */
int rmb_building(const df_u8 *rmb, df_u32 size, int record, int *type, int *faction);
/* A building record's name seed (the first word of its 26 bytes: the original's building name_seed, which names its sign); 0 past the block's records. */
int rmb_building_seed(const df_u8 *rmb, df_u32 size, int record);

#endif
