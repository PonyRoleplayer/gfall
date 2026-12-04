#include "game/dagger/places/dunstream.h"
#include "engine/scene/keep.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/places/wres.h"
#include "game/dagger/formats/bind.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/rdb.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/tables/swaps.h"
#include "engine/assets/loader.h"
#include "engine/assets/vfs.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/scene/entity.h"
#include "engine/scene/interact.h"
#include "engine/scene/light.h"
#include "engine/scene/stream.h"
#include "game/dagger/places/entbuild.h"
#include "engine/scene/walker.h"

/* See dunstream.h and docs/streaming.md (Dungeons). */

#define PAL_NAME "ART_PAL.COL"
/* A block's side, the stream's chunk. */
#define BLOCK 2048
/* The ring: 3 x 3 blocks reach past the far clip from anywhere in the camera's. */
#define RADIUS 1
/* A slot's room: one RDB block's worth of each. */
#define CAP_MODELS 1024
#define CAP_SPRITES 512
#define CAP_LIGHTS 128
#define CAP_EMITTERS 128
#define CAP_USABLES 256
#define CAP_MOVERS 256
#define CAP_ENTITIES 96
#define CAP_WATER 64
/* Pictures a block holds: its walls and flats, and its creatures' views. */
#define CHUNK_PICS 512
/*
 * Where a dungeon starts, as world.c's: its enter marker, 8, as DFU's
 * StartDungeonInterior prefers; marker 10 only if it has none. In the hold
 * marker 8 is the cave by the campfire, the bottom of the place, and marker
 * 10 stands beside the way out.
 */
#define ENTER_RECORD 8
#define START_RECORD 10
#define MARKER_HALF 20.0f
/* The archive of blood's splashes, and how fast one plays. */
#define BLOOD_ARCHIVE 380
#define BLOOD_RATE 12
/* As world.c: the flames' frames, a flame's light flickering, the creatures' poses and floors. */
#define LIGHT_FLATS 210
#define FLAME_RATE 12
#define FLAT_RATE 5
#define FLAME_NEAR 64.0f
#define FOE_LEVEL 1
#define FOE_MOVE_RATE 6
#define FOE_FLY_RATE 10
#define FOE_IDLE_RATE 4
/* A flinch's frames a second: its five frames in half a second. */
#define FOE_HURT_RATE 10
#define FOE_RAY_UP 8.0f
#define FOE_RAY_LEN 120.0f
/* A block's water in cells of 256 (world.c's), and its colour. */
#define WATER_CELL 256
#define WATER_CELLS (BLOCK / WATER_CELL)
#define DUNGEON_WATER 0x1c4652u

typedef struct Chunk {
    MemHeap *heap;
    /* The dungeon's block in this chunk: its index in the layout. */
    int b;
    Block *blk;
    /* The pictures it holds (wres), released when it goes. */
    df_u16 pics[CHUNK_PICS];
    int npics;
    int at;
    /* Its creatures before they are placed: the marker, the kind, a woman, passive. */
    int nfoes;
    /* The game's own people for the block (entbuild.h), asked for before its pictures are held: their pictures are held too, and they are placed with the creatures. */
    Entity *people;
    int npeople;
} Chunk;
#define CHUNK_PEOPLE 40

static int g_open;
static const Dungeon *g_dun;
static Level *g_level;
static Palette g_pal;
static Bsa *g_blocks;
static Bsa *g_arch;
static SwapDungeon g_pics;
static df_u32 g_keep_place;
static Soundscape g_scape;

/*
 * The dungeon's creatures, drawn once at open in its blocks' order, as a
 * whole load draws them (world.c): a random marker's slot 0 and a
 * class's gender take classic's rand, so the order decides who is where.
 * Block b's are g_draw[g_draw_first[b] .. g_draw_first[b + 1]).
 */
typedef struct Draw {
    float x, y, z;
    df_u32 pos;
    df_i16 kind;
    df_u8 female;
    df_u8 passive;
} Draw;
#define DRAWS_MAX 4096
#define MARKS_MAX 1024
static Draw *g_draw;
static int g_draw_first[DUN_MAX_BLOCKS + 1];
static Marker g_marks[MARKS_MAX];
/* The quest markers (editor records 11 and 18) in the blocks' order, as the original numbers them from 0xFA01: where, and in which block. */
#define QUEST_MARKERS_MAX 64
static struct { float x, y, z; int record, block; } g_qm[QUEST_MARKERS_MAX];
static int g_nqm;

/*
 * The dungeon's treasure, listed once at open as its creatures are. Block
 * b's are g_treasure[g_treasure_first[b] .. g_treasure_first[b + 1]).
 */
typedef struct Treasure {
    float x, y, z;
    df_u32 pos;
    /* Its picture in TEXTURE.216. */
    df_u16 record;
    /* 1 for a flat standing where the block's maker put it; 0 for a random marker's, put on the floor. */
    df_u8 fixed;
} Treasure;
#define TREASURES_MAX 1024
static Treasure *g_treasure;
static int g_treasure_first[DUN_MAX_BLOCKS + 1];

/* The pictures of TEXTURE.216 a heap of treasure can be (dunstream.h, treasure_icon). */
static const df_u8 g_treasure_icons[TREASURE_ICONS] = {
    0, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 37, 43, 44, 45, 46, 47
};

int treasure_icon(int n)
{
    return g_treasure_icons[(unsigned int)n % TREASURE_ICONS];
}
/* A spare thing's key: its block above as ever, and below this past any offset in a block's file. */
#define SPARE_THING 0xFFFF00u

/* The dungeon's remap, as a rule for the registry's paint. */
static int face(void *user, int archive, int record)
{
    (void)user;
    return swap_dungeon(&g_pics, archive, record, texture_record_count);
}

/* The block at layout place (cx, cz), or -1. */
static int block_at(int cx, int cz)
{
    int b;

    for (b = 0; b < g_dun->nblocks; b++) {
        if (g_dun->block[b].x == cx && g_dun->block[b].z == cz) {
            return b;
        }
    }
    return -1;
}

static void hold(Chunk *c, int slot)
{
    int i;

    if (slot < 0) {
        return;
    }
    for (i = 0; i < c->npics; i++) {
        if (c->pics[i] == (df_u16)slot) {
            return;
        }
    }
    if (c->npics < CHUNK_PICS) {
        c->pics[c->npics++] = (df_u16)slot;
        wres_hold(slot);
    }
}

/* Block b's file read and placed, its meshes painted once for the session; in the chunk's heap. */
static Block *read_block(int b, MemHeap *heap)
{
    const BsaRec *rec;
    df_u8 *bytes;
    ArchEnt *cache;
    int *ncache;
    int before;
    Block *blk;
    MemHeap *was;
    int i;

    rec = bsa_find_name(g_blocks, g_dun->block[b].name);
    bytes = rec ? bsa_read_scratch(g_blocks, rec, BSA_SCRATCH_BLOCK) : 0;
    cache = wres_meshes_dungeon(&ncache);
    if (!bytes || !cache) {
        return 0;
    }
    before = *ncache;
    was = mem_heap_use(heap);
    arch_cache_heap(wres_mesh_heap());
    blk = rdb_load(bytes, rec->size, g_arch, cache, ncache);
    arch_cache_heap(0);
    mem_heap_use(was);
    was = mem_heap_use(wres_mesh_heap());
    for (i = before; i < *ncache; i++) {
        wres_paint_by(cache[i].mesh, face, 0);
    }
    mem_heap_use(was);
    return blk;
}

/* Where a ray down from above (x, y, z) meets the block's models first; 0 for no floor in reach. */
static int floor_under(const Instance *inst, int n, float x, float y, float z, float *floor_y)
{
    float o[3];
    float d[3];
    float best;
    int i;

    o[0] = x;
    o[1] = y + FOE_RAY_UP;
    o[2] = z;
    d[0] = 0.0f;
    d[1] = -1.0f;
    d[2] = 0.0f;
    best = FOE_RAY_LEN;
    for (i = 0; i < n; i++) {
        Bound bd;
        float t;

        if (!instance_world_box(&inst[i], &bd)) {
            continue;
        }
        if (x < bd.cx - bd.ex || x > bd.cx + bd.ex || z < bd.cz - bd.ez || z > bd.cz + bd.ez
            || o[1] < bd.cy - bd.ey || o[1] - best > bd.cy + bd.ey) {
            continue;
        }
        if (instance_ray(&inst[i], o, d, best, &t) && t < best) {
            best = t;
        }
    }
    if (best >= FOE_RAY_LEN) {
        return 0;
    }
    *floor_y = o[1] - best;
    return 1;
}

/* A picture's size in world units by its slot; 0 when it is not read. */
static int size_of(int slot, df_u16 *w, df_u16 *h)
{
    const Image *img;
    int iw;
    int ih;

    img = wres_image(slot);
    if (!img) {
        return 0;
    }
    iw = texture_extent(img->width, img->xscale);
    ih = texture_extent(img->height, img->yscale);
    if (iw < 1 || ih < 1) {
        return 0;
    }
    *w = (df_u16)iw;
    *h = (df_u16)ih;
    return 1;
}

enum {
    STEP_START,
    STEP_BLOCK,
    STEP_MODELS,
    STEP_HOLD,
    STEP_PICTURES,
    STEP_FLATS,
    STEP_DOORS,
    STEP_FOES,
    STEP_WATER
};

static const int g_walk[ENTITY_VIEWS] = { 0, 1, 2, 3, 4 };
static const int g_idle[ENTITY_VIEWS] = { 15, 16, 17, 18, 19 };
static const int g_idle_483[ENTITY_VIEWS] = { 15, 11, 17, 18, 19 };
/* Records 10 to 14: struck (DFU's MobileUnit hurt animation). */
static const int g_hurt[ENTITY_VIEWS] = { 10, 11, 12, 13, 14 };
/* Records 5 to 9: a melee attack (its primary attack). The game steps its frames (Entity.hold). */
static const int g_attack[ENTITY_VIEWS] = { 5, 6, 7, 8, 9 };

/* ---- The game's say in who stands in a block (entbuild.h) ---- */

static Chunk *g_hook_chunk;

/* A picture a hook asks for: its slot (held by the chunk, read with its pictures); sizes are known once it is read, so the entity gets 1 and the placing step sets them. */
static int hook_slot(int file, int image, int *slot, int *w, int *h)
{
    int s;

    if (!g_hook_chunk) {
        return 0;
    }
    s = wres_slot(file, image, WRES_SPRITE);
    if (s < 0) {
        return 0;
    }
    hold(g_hook_chunk, s);
    *slot = s;
    *w = 1;
    *h = 1;
    return 1;
}

/* The n-th quest marker (199.11, or 199.18; record -1 either) of the block, in the chunk's frame. */
static int hook_marker(int record, int n, float *x, float *y, float *z)
{
    int i;

    if (!g_hook_chunk || (record >= 0 && record != QUEST_MARKER_PERSON && record != QUEST_MARKER_ITEM)) {
        return 0;
    }
    for (i = 0; i < g_nqm; i++) {
        if (g_qm[i].block == g_hook_chunk->b && (record < 0 || g_qm[i].record == record) && n-- == 0) {
            *x = g_qm[i].x;
            *y = g_qm[i].y;
            *z = g_qm[i].z;
            return 1;
        }
    }
    return 0;
}

/* Asked once per block, before its pictures are held: the block's residents (RDB flats whose action is 29) as entities, each changed or dropped by the game, then the game's own people for it. */
static void ask_people(Chunk *c)
{
    static const EntBuilder builder = { hook_slot, hook_marker };
    EntBuild b;
    int i, n, nflat_people;

    c->people = 0;
    c->npeople = 0;
    nflat_people = 0;
    for (i = 0; i < c->blk->nflat; i++) {
        nflat_people += (c->blk->flat[i].tag & FLAT_PERSON) != 0;
    }
    if (!nflat_people && !entbuild_have_hooks()) {
        return;
    }
    c->people = (Entity *)mem_alloc(CHUNK_PEOPLE * (df_u32)sizeof(Entity));
    if (!c->people) {
        return;
    }
    mem_zero(&b, sizeof(b));
    b.place = PLACE_DUNGEON;
    b.cx = g_dun->block[c->b].x;
    b.cz = g_dun->block[c->b].z;
    b.region = g_dun->region;
    b.index = g_dun->index;
    b.block = c->b;
    b.record = -1;
    b.source = ENT_SRC_PEOPLE;
    b.count = nflat_people;
    g_hook_chunk = c;
    entbuild_begin(&builder);
    n = 0;
    for (i = 0; i < c->blk->nflat && n < CHUNK_PEOPLE; i++) {
        const Flat *fl;
        int slot, w, h;
        Entity *e;

        fl = &c->blk->flat[i];
        if (!(fl->tag & FLAT_PERSON) || !hook_slot((int)fl->file, (int)fl->image, &slot, &w, &h)) {
            continue;
        }
        e = &c->people[n];
        entbuild_make_person(e, slot, 1, 1, (int)fl->tag, (int)fl->file, (int)fl->image, fl->x, fl->y, fl->z);
        /* A resident whose picture has frames moves, as a building's people do (world.c). */
        if (wres_image(slot)) { entbuild_animate(e, wres_image(slot)->frames); }
        b.nth = n;
        if (entbuild_change(&b, e)) {
            n++;
        }
    }
    b.nth = n;
    if (n < CHUNK_PEOPLE && entbuild_have_hooks()) {
        int made;

        made = entbuild_add(&b, c->people + n, CHUNK_PEOPLE - n);
        if (made > 0) {
            n += made;
        }
    }
    entbuild_end();
    g_hook_chunk = 0;
    c->npeople = n;
}

/* Step: the game's people into the slot, standing on the floor under their point (their point is the marker's centre), with their pictures' sizes now they are read. */
static void place_people(Chunk *c, StreamOut *out)
{
    int i;

    for (i = 0; i < c->npeople && out->entities_n < CAP_ENTITIES; i++) {
        Entity *e;
        float ground;
        df_u16 w, h;

        e = &out->entities[out->entities_n];
        *e = c->people[i];
        if (!size_of((int)e->pose[ENTITY_IDLE].slot[0], &w, &h)) {
            continue;
        }
        e->pose[ENTITY_IDLE].w[0] = w;
        e->pose[ENTITY_IDLE].h[0] = h;
        if (floor_under(out->models, out->models_n, e->x, e->y, e->z, &ground)) {
            e->y = ground;
        } else {
            e->y -= (float)h * 0.5f;
        }
        out->entities_n++;
    }
}

/* Step: the block's models into the slot, in its frame (an RDB block's own), their pictures held. */
static void place_models(Chunk *c, StreamOut *out)
{
    int i;
    int k;

    for (i = 0; i < c->blk->ninst && out->models_n < CAP_MODELS; i++) {
        Instance *in;

        in = &out->models[out->models_n++];
        *in = c->blk->inst[i];
        for (k = 0; k < in->mesh->nslot_keys; k++) {
            hold(c, (int)in->mesh->slot_keys[k]);
        }
    }
}

/* The game's creatures for a dungeon, or 0 (dunstream_set_foes_hook). */
static DunstreamFoesHook g_foes_hook;

void dunstream_set_foes_hook(DunstreamFoesHook hook)
{
    g_foes_hook = hook;
}

/*
 * At open: every block's markers (their bytes alone, no models), each
 * creature drawn in the blocks' order. 0 when out of memory.
 */
static int draw_creatures(void)
{
    int b;
    int n;

    g_draw = (Draw *)mem_alloc(DRAWS_MAX * (df_u32)sizeof(Draw));
    if (!g_draw) {
        return 0;
    }
    g_nqm = 0;
    n = 0;
    for (b = 0; b < g_dun->nblocks; b++) {
        const BsaRec *rec;
        const df_u8 *bytes;
        int nmark;
        int water;
        int i;

        g_draw_first[b] = n;
        rec = bsa_find_name(g_blocks, g_dun->block[b].name);
        bytes = rec ? bsa_read_scratch(g_blocks, rec, BSA_SCRATCH_BLOCK) : 0;
        nmark = bytes ? rdb_markers(bytes, rec->size, g_marks, MARKS_MAX) : 0;
        water = enemy_water(g_marks, nmark);
        for (i = 0; i < nmark && g_nqm < QUEST_MARKERS_MAX; i++) {
            if (g_marks[i].record == QUEST_MARKER_PERSON || g_marks[i].record == QUEST_MARKER_ITEM) {
                g_qm[g_nqm].x = g_marks[i].x; g_qm[g_nqm].y = g_marks[i].y; g_qm[g_nqm].z = g_marks[i].z; g_qm[g_nqm].record = g_marks[i].record; g_qm[g_nqm].block = b; g_nqm++;
            }
        }
        for (i = 0; i < nmark && n < DRAWS_MAX; i++) {
            int kind;
            int female;
            int passive;

            kind = enemy_at(&g_marks[i], water, &female, &passive);
            if (kind < 0) {
                continue;
            }
            g_draw[n].x = g_marks[i].x;
            g_draw[n].y = g_marks[i].y;
            g_draw[n].z = g_marks[i].z;
            g_draw[n].pos = g_marks[i].pos;
            g_draw[n].kind = (df_i16)kind;
            g_draw[n].female = (df_u8)female;
            g_draw[n].passive = (df_u8)passive;
            n++;
        }
    }
    g_draw_first[g_dun->nblocks] = n;
    /* A quest's creatures take the last draws, deepest in the blocks' order, as awake foes. */
    if (g_foes_hook) {
        int kinds[16];
        int k;
        int i;

        k = g_foes_hook(g_dun->region, g_dun->index, kinds, 16);
        for (i = 0; i < k && i < n; i++) {
            g_draw[n - 1 - i].kind = (df_i16)kinds[i];
            g_draw[n - 1 - i].female = 0;
            g_draw[n - 1 - i].passive = 0;
        }
    }
    return 1;
}

/* Every block's treasure, at open: its random markers' and its fixed flats'. */
static int list_treasure(void)
{
    int b;
    int n;

    g_treasure = (Treasure *)mem_alloc(TREASURES_MAX * (df_u32)sizeof(Treasure));
    if (!g_treasure) {
        return 0;
    }
    n = 0;
    for (b = 0; b < g_dun->nblocks; b++) {
        const BsaRec *rec;
        const df_u8 *bytes;
        int nmark;
        int i;

        g_treasure_first[b] = n;
        rec = bsa_find_name(g_blocks, g_dun->block[b].name);
        bytes = rec ? bsa_read_scratch(g_blocks, rec, BSA_SCRATCH_BLOCK) : 0;
        nmark = bytes ? rdb_markers(bytes, rec->size, g_marks, MARKS_MAX) : 0;
        for (i = 0; i < nmark && n < TREASURES_MAX; i++) {
            if (g_marks[i].record == RDB_MARKER_TREASURE) {
                g_treasure[n].x = g_marks[i].x;
                g_treasure[n].y = g_marks[i].y;
                g_treasure[n].z = g_marks[i].z;
                g_treasure[n].pos = g_marks[i].pos;
                /* The marker's own offset picks the picture: the same heap every time it is seen. */
                g_treasure[n].record = g_treasure_icons[(g_marks[i].pos >> 3) % (df_u32)TREASURE_ICONS];
                g_treasure[n].fixed = 0;
                n++;
            }
        }
        nmark = bytes ? rdb_treasures(bytes, rec->size, g_marks, MARKS_MAX) : 0;
        for (i = 0; i < nmark && n < TREASURES_MAX; i++) {
            g_treasure[n].x = g_marks[i].x;
            g_treasure[n].y = g_marks[i].y;
            g_treasure[n].z = g_marks[i].z;
            g_treasure[n].pos = g_marks[i].pos;
            g_treasure[n].record = g_marks[i].record;
            g_treasure[n].fixed = 1;
            n++;
        }
    }
    g_treasure_first[g_dun->nblocks] = n;
    return 1;
}

/* The picture of a block's spare thing number i: a heap, a different one for each. */
static int spare_picture(int b, int i)
{
    return g_treasure_icons[(b * DUNSTREAM_SPARES + i) % TREASURE_ICONS];
}

/* Step: the flats' and the creatures' pictures held, read in the next step (they need their sizes). */
static void hold_pictures(Chunk *c)
{
    int i;
    int k;

    for (i = g_treasure_first[c->b]; i < g_treasure_first[c->b + 1]; i++) {
        hold(c, wres_slot(RDB_TREASURE_ARCHIVE, (int)g_treasure[i].record, WRES_SPRITE));
    }
    for (i = 0; i < DUNSTREAM_SPARES; i++) {
        hold(c, wres_slot(RDB_TREASURE_ARCHIVE, spare_picture(c->b, i), WRES_SPRITE));
    }

    for (i = 0; i < c->blk->nflat; i++) {
        hold(c, wres_slot((int)c->blk->flat[i].file, (int)c->blk->flat[i].image, WRES_SPRITE));
    }
    for (i = g_draw_first[c->b]; i < g_draw_first[c->b + 1]; i++) {
        int kind;
        int female;
        int archive;

        kind = (int)g_draw[i].kind;
        female = (int)g_draw[i].female;
        archive = enemy_archive(kind, female);
        for (k = 0; k < ENTITY_VIEWS; k++) {
            hold(c, wres_slot(archive, g_walk[k], WRES_SPRITE));
            if (enemy_has_idle(kind)) {
                hold(c, wres_slot(archive, female && archive == 483 ? g_idle_483[k] : g_idle[k], WRES_SPRITE));
            }
            hold(c, wres_slot(archive, g_hurt[k], WRES_SPRITE));
            hold(c, wres_slot(archive, g_attack[k], WRES_SPRITE));
        }
        {
            const EnemyKind *ek;
            int body_archive, body_record;

            ek = enemy_kind(kind);
            if (ek) {
                hold(c, wres_slot(BLOOD_ARCHIVE, ek->blood, WRES_SPRITE));
            }
            if (enemy_corpse(kind, &body_archive, &body_record)) {
                hold(c, wres_slot(body_archive, body_record, WRES_SPRITE));
            }
        }
    }
}

/* Step, again and again: the next part of the next held picture, one a call. 1 when none is left. */
static int next_picture(Chunk *c)
{
    while (c->at < c->npics) {
        if (wres_load((int)c->pics[c->at])) {
            return 0;
        }
        c->at++;
    }
    return 1;
}

/* Step: the flats (an RDB flat's point is its centre), the lights by their flames, the sounds. */
static void place_flats(Chunk *c, StreamOut *out)
{
    int i;
    int f;

    for (i = 0; i < c->blk->nflat && out->sprites_n < CAP_SPRITES; i++) {
        Flat *fl;
        const Image *img;
        int slot;
        df_u16 w;
        df_u16 h;

        /* A treasure flat is an entity here (place_treasure), so it can be searched and go. */
        if ((int)c->blk->flat[i].file == RDB_TREASURE_ARCHIVE) {
            continue;
        }
        /* A resident (action 29) is an entity (place_people), so it can be talked to. */
        if (c->blk->flat[i].tag & FLAT_PERSON) {
            continue;
        }
        fl = &out->sprites[out->sprites_n];
        *fl = c->blk->flat[i];
        slot = wres_slot((int)fl->file, (int)fl->image, WRES_SPRITE);
        img = wres_image(slot);
        if (!img || !size_of(slot, &w, &h)) {
            continue;
        }
        fl->slot = (df_u16)slot;
        fl->w = (float)w;
        fl->h = (float)h;
        fl->rate = 0;
        fl->phase = 0;
        if (img->frames > 1) {
            fl->rate = (df_u8)(fl->file == LIGHT_FLATS ? FLAME_RATE : FLAT_RATE);
            fl->phase = (df_u8)(((unsigned int)df_iround(fl->x) * 7u + (unsigned int)df_iround(fl->z) * 13u) & 255u);
        }
        if (out->emitters_n < CAP_EMITTERS
            && sounds_flat((int)fl->file, (int)fl->image, fl->x, fl->y, fl->z, &out->emitters[out->emitters_n])) {
            out->emitters_n++;
        }
        out->sprites_n++;
    }
    /* The block's light records; one by a flaming flat flickers with it. */
    for (i = 0; i < c->blk->nlight && out->lights_n < CAP_LIGHTS; i++) {
        Light *li;
        float best;

        li = &out->lights[out->lights_n++];
        *li = c->blk->light[i];
        li->flicker = 0;
        best = FLAME_NEAR * FLAME_NEAR;
        for (f = 0; f < out->sprites_n; f++) {
            const Flat *fl;
            float dx, dy, dz, d2;

            fl = &out->sprites[f];
            if (fl->file != LIGHT_FLATS) {
                continue;
            }
            dx = fl->x - li->x;
            dy = fl->y - li->y;
            dz = fl->z - li->z;
            d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best) {
                best = d2;
                li->flicker = (df_u8)(fl->rate != 0);
            }
        }
    }
}

/* Step: the doors, levers and teleports, keyed as a whole load's are; a teleport's target on its floor. */
static void place_doors(Chunk *c, StreamOut *out)
{
    DoorBuild d;
    df_u8 *blk;
    df_u8 *mark_blk;
    MemHeap *was;
    int i;

    was = mem_heap_use(c->heap);
    blk = (df_u8 *)mem_alloc((df_u32)(out->models_n > 0 ? out->models_n : 1));
    mark_blk = (df_u8 *)mem_alloc((df_u32)(c->blk->nmarker > 0 ? c->blk->nmarker : 1));
    mem_heap_use(was);
    if (!blk || !mark_blk) {
        return;
    }
    for (i = 0; i < out->models_n; i++) {
        blk[i] = (df_u8)c->b;
    }
    for (i = 0; i < c->blk->nmarker; i++) {
        mark_blk[i] = (df_u8)c->b;
    }
    mem_zero(&d, sizeof(d));
    d.inst = out->models;
    d.act = c->blk->act;
    d.block = blk;
    d.ninst = out->models_n;
    d.flat = out->sprites;
    d.nflat = out->sprites_n;
    d.mark = c->blk->marker;
    d.mark_block = mark_blk;
    d.nmark = c->blk->nmarker;
    d.place = PLACE_DUNGEON;
    d.keep_place = g_keep_place;
    d.use = out->usables;
    d.use_cap = CAP_USABLES;
    d.mover = out->movers;
    d.mover_cap = CAP_MOVERS;
    if (!doors_build(&d)) {
        return;
    }
    for (i = 0; i < d.nmover; i++) {
        Mover *m;
        float floor_y;

        m = &out->movers[i];
        if (m->teleport && floor_under(out->models, out->models_n, m->to_x, m->to_y, m->to_z, &floor_y)) {
            m->to_y = floor_y + WALK_EYE;
        }
    }
    out->usables_n = d.nuse;
    out->movers_n = d.nmover;
}

/*
 * A creature's look for kind (ENEM's id; female for a class's woman): its walk, its standing, its
 * struck, attack and dead poses, each view's picture in the world's registry. 0 when its walk or
 * standing pictures are missing. Shared by the blocks' creatures and a conjured one (dunstream_look).
 */
static int creature_look(Entity *e, int kind, int female)
{
    int archive;
    int k;
    int whole;

    archive = enemy_archive(kind, female);
    entity_init(e);
    whole = 1;
    for (k = 0; k < ENTITY_VIEWS; k++) {
        e->pose[ENTITY_WALK].slot[k] = (df_u16)wres_slot(archive, g_walk[k], WRES_SPRITE);
        whole = whole && size_of(e->pose[ENTITY_WALK].slot[k], &e->pose[ENTITY_WALK].w[k],
                                 &e->pose[ENTITY_WALK].h[k]);
    }
    e->pose[ENTITY_WALK].rate = (df_u8)(enemy_flies(kind) ? FOE_FLY_RATE : FOE_MOVE_RATE);
    if (kind == ENEMY_GHOST || kind == ENEMY_WRAITH) {
        e->pose[ENTITY_WALK].right = 1u << 2;
    }
    if (enemy_translucent(kind)) { e->flags |= ENT_TRANSLUCENT; }
    if (enemy_has_idle(kind)) {
        for (k = 0; k < ENTITY_VIEWS; k++) {
            int rec;

            rec = female && archive == 483 ? g_idle_483[k] : g_idle[k];
            e->pose[ENTITY_IDLE].slot[k] = (df_u16)wres_slot(archive, rec, WRES_SPRITE);
            whole = whole && size_of(e->pose[ENTITY_IDLE].slot[k], &e->pose[ENTITY_IDLE].w[k],
                                     &e->pose[ENTITY_IDLE].h[k]);
        }
        e->pose[ENTITY_IDLE].rate = FOE_IDLE_RATE;
        if (kind == ENEMY_RAT) {
            e->pose[ENTITY_IDLE].right = (1u << 1) | (1u << 2) | (1u << 3);
        }
    }
    if (!whole) {
        return 0;
    }
    /*
     * The acts the game shows instead (docs/entities.md): struck, and
     * a body. Either missing leaves its pose empty, not shown; the
     * creature still stands.
     */
    {
        int body_archive, body_record;
        int got;

        got = 1;
        for (k = 0; k < ENTITY_VIEWS; k++) {
            e->pose[ENTITY_HURT].slot[k] = (df_u16)wres_slot(archive, g_hurt[k], WRES_SPRITE);
            got = got && size_of(e->pose[ENTITY_HURT].slot[k], &e->pose[ENTITY_HURT].w[k],
                                 &e->pose[ENTITY_HURT].h[k]);
        }
        if (got) {
            e->pose[ENTITY_HURT].rate = FOE_HURT_RATE;
            e->pose[ENTITY_HURT].right = e->pose[ENTITY_WALK].right;
        } else {
            mem_zero(&e->pose[ENTITY_HURT], sizeof(EntityPose));
        }
        got = 1;
        for (k = 0; k < ENTITY_VIEWS; k++) {
            e->pose[ENTITY_ATTACK].slot[k] = (df_u16)wres_slot(archive, g_attack[k], WRES_SPRITE);
            got = got && size_of(e->pose[ENTITY_ATTACK].slot[k], &e->pose[ENTITY_ATTACK].w[k],
                                 &e->pose[ENTITY_ATTACK].h[k]);
        }
        if (got) {
            e->pose[ENTITY_ATTACK].rate = FOE_HURT_RATE;
            e->pose[ENTITY_ATTACK].right = e->pose[ENTITY_WALK].right;
        } else {
            mem_zero(&e->pose[ENTITY_ATTACK], sizeof(EntityPose));
        }
        /* A body is one picture, facing every viewer (slot[1] none). */
        if (enemy_corpse(kind, &body_archive, &body_record)) {
            e->pose[ENTITY_DEAD].slot[0] = (df_u16)wres_slot(body_archive, body_record, WRES_SPRITE);
            if (!size_of(e->pose[ENTITY_DEAD].slot[0], &e->pose[ENTITY_DEAD].w[0], &e->pose[ENTITY_DEAD].h[0])) {
                mem_zero(&e->pose[ENTITY_DEAD], sizeof(EntityPose));
            }
        }
    }
    return 1;
}

int dunstream_look(Entity *e, int kind, int female)
{
    return creature_look(e, kind, female);
}

/*
 * Creatures conjured while playing (an interrupted rest's): their keys and kinds. The key is in the
 * dungeon's keep place, block CONJURED_BLOCK (no block has that number) and a serial: health, death and
 * what the body holds go by keep rows as any creature's, and dunstream_kind answers for them.
 */
#define CONJURED_BLOCK 0xFEu
#define CONJURED_MOST 32
typedef struct Conjured {
    df_u32 thing;
    df_u16 kind;
    df_u8 female;
} Conjured;
static Conjured g_conjured[CONJURED_MOST];
static df_u32 g_conjured_serial;

int dunstream_conjured_key(int kind, int female, KeepKey *key)
{
    Conjured *c;

    if (!g_open || !g_keep_place) {
        return 0;
    }
    g_conjured_serial = (g_conjured_serial + 1u) & 0xFFFFFFu;
    c = &g_conjured[g_conjured_serial % CONJURED_MOST];
    c->thing = (CONJURED_BLOCK << 24) | g_conjured_serial;
    c->kind = (df_u16)kind;
    c->female = (df_u8)(female != 0);
    key->place = g_keep_place;
    key->thing = c->thing;
    return 1;
}

/* A conjured creature's record, or 0. */
static const Conjured *conjured_of(const Entity *e)
{
    const Conjured *c;

    if (!g_open || !g_keep_place || e->key.place != g_keep_place || (e->key.thing >> 24) != CONJURED_BLOCK) {
        return 0;
    }
    c = &g_conjured[(e->key.thing & 0xFFFFFFu) % CONJURED_MOST];
    return c->thing == e->key.thing ? c : 0;
}

/* Step: the block's creatures, keyed, in their poses, standing on its floors (world.c's rules). */
static void place_foes(Chunk *c, StreamOut *out)
{
    int i;

    for (i = g_draw_first[c->b]; i < g_draw_first[c->b + 1] && out->entities_n < CAP_ENTITIES; i++) {
        const Draw *mk;
        Entity *e;
        int kind;
        int female;
        unsigned int hash;
        float ground;

        mk = &g_draw[i];
        kind = (int)mk->kind;
        female = (int)mk->female;
        e = &out->entities[out->entities_n];
        if (!creature_look(e, kind, female)) {
            continue;
        }
        e->x = mk->x;
        e->y = mk->y;
        e->z = mk->z;
        hash = (unsigned int)df_iround(mk->x) * 7u + (unsigned int)df_iround(mk->z) * 13u;
        e->yaw = (float)(int)((hash >> 3) & 7u) * (DF_TAU / 8.0f);
        e->phase = (df_u8)(hash & 255u);
        /* A marker's point is the flat's centre: a walker stands on the floor under it, a flyer hangs there. */
        if (!(enemy_flies(kind) || enemy_spectral(kind))
            && floor_under(out->models, out->models_n, e->x, e->y, e->z, &ground)) {
            e->y = ground;
        } else {
            e->y -= (float)entity_pose(e)->h[0] * 0.5f;
        }
        if (g_keep_place) {
            e->key.place = g_keep_place;
            e->key.thing = ((df_u32)c->b << 24) | (mk->pos & 0xFFFFFFu);
        }
        e->live = 1;
        out->entities_n++;
    }
}

/* One picture of TEXTURE.216 as an entity's whole look, facing every viewer. 0 when it did not read. */
static int pile_look(Entity *e, int record)
{
    int slot;

    entity_init(e);
    slot = wres_slot(RDB_TREASURE_ARCHIVE, record, WRES_SPRITE);
    e->pose[ENTITY_WALK].slot[0] = (df_u16)slot;
    return slot >= 0 && size_of(slot, &e->pose[ENTITY_WALK].w[0], &e->pose[ENTITY_WALK].h[0]);
}

/*
 * Step: the block's treasure, keyed as its creatures are, then its spare
 * things. A random marker's heap lies on the floor under it (DFU's RDBLayout);
 * a fixed flat's point is its centre, as every RDB flat's is.
 */
static void place_treasure(Chunk *c, StreamOut *out)
{
    int i;

    for (i = g_treasure_first[c->b]; i < g_treasure_first[c->b + 1] && out->entities_n < CAP_ENTITIES; i++) {
        const Treasure *t;
        Entity *e;
        float ground;

        t = &g_treasure[i];
        e = &out->entities[out->entities_n];
        if (!pile_look(e, (int)t->record)) {
            continue;
        }
        e->x = t->x;
        e->y = t->y;
        e->z = t->z;
        if (!t->fixed && floor_under(out->models, out->models_n, e->x, e->y, e->z, &ground)) {
            e->y = ground;
        } else {
            e->y -= (float)e->pose[ENTITY_WALK].h[0] * 0.5f;
        }
        if (g_keep_place) {
            e->key.place = g_keep_place;
            e->key.thing = ((df_u32)c->b << 24) | (t->pos & 0xFFFFFFu);
        }
        e->live = 1;
        out->entities_n++;
    }
    /* Not drawn until the game puts one down: they wait at the block's middle. */
    for (i = 0; i < DUNSTREAM_SPARES && g_keep_place && out->entities_n < CAP_ENTITIES; i++) {
        Entity *e;

        e = &out->entities[out->entities_n];
        if (!pile_look(e, spare_picture(c->b, i))) {
            continue;
        }
        e->x = BLOCK * 0.5f;
        e->z = BLOCK * 0.5f;
        e->key.place = g_keep_place;
        e->key.thing = ((df_u32)c->b << 24) | (SPARE_THING + (df_u32)i);
        out->entities_n++;
    }
    /* A splash's places: not drawn, no key, their pictures chosen when one is shown. */
    for (i = 0; i < DUNSTREAM_EFFECTS && g_keep_place && out->entities_n < CAP_ENTITIES; i++) {
        Entity *e;

        e = &out->entities[out->entities_n];
        entity_init(e);
        e->x = BLOCK * 0.5f;
        e->z = BLOCK * 0.5f;
        out->entities_n++;
    }
}

/* Step: the block's water: its start marker's level over its models that reach below it (world.c's). */
static void place_water(Chunk *c, StreamOut *out)
{
    df_u8 wet[WATER_CELLS][WATER_CELLS];
    float level;
    int lv;
    int i;
    int cx;
    int cz;

    lv = enemy_water(c->blk->marker, c->blk->nmarker);
    if (lv == ENEMY_DRY) {
        return;
    }
    level = (float)-lv;
    mem_zero(wet, sizeof(wet));
    for (i = 0; i < out->models_n; i++) {
        Bound bd;
        int ax, az, bx, bz;

        if (!instance_world_box(&out->models[i], &bd) || bd.cy - bd.ey >= level) {
            continue;
        }
        ax = df_ifloor((bd.cx - bd.ex) / (float)WATER_CELL);
        bx = df_ifloor((bd.cx + bd.ex) / (float)WATER_CELL);
        az = df_ifloor((bd.cz - bd.ez) / (float)WATER_CELL);
        bz = df_ifloor((bd.cz + bd.ez) / (float)WATER_CELL);
        ax = ax < 0 ? 0 : ax;
        az = az < 0 ? 0 : az;
        bx = bx >= WATER_CELLS ? WATER_CELLS - 1 : bx;
        bz = bz >= WATER_CELLS ? WATER_CELLS - 1 : bz;
        for (cz = az; cz <= bz; cz++) {
            for (cx = ax; cx <= bx; cx++) {
                wet[cz][cx] = 1;
            }
        }
    }
    for (cz = 0; cz < WATER_CELLS; cz++) {
        for (cx = 0; cx < WATER_CELLS; cx++) {
            int run;
            Water *w;

            if (!wet[cz][cx]) {
                continue;
            }
            for (run = cx; run < WATER_CELLS && wet[cz][run]; run++) {
            }
            if (out->water_n < CAP_WATER) {
                w = &out->water[out->water_n++];
                w->x0 = (float)(cx * WATER_CELL);
                w->x1 = (float)(run * WATER_CELL);
                w->z0 = (float)(cz * WATER_CELL);
                w->z1 = w->z0 + (float)WATER_CELL;
                w->y = level;
                w->color = DUNGEON_WATER;
            }
            cx = run;
        }
    }
}

/* A block's chunk, a step a call: the stream checks its budget between them. */
static int fill(void *user, int cx, int cz, StreamOut *out)
{
    Chunk *c;

    (void)user;
    if (out->step == STEP_START) {
        MemHeap *heap;
        MemHeap *was;
        int b;

        b = block_at(cx, cz);
        if (b < 0) {
            /* A place in the layout with no block: an empty chunk. */
            return 1;
        }
        heap = mem_heap_new();
        if (!heap) {
            return 1;
        }
        was = mem_heap_use(heap);
        c = (Chunk *)mem_alloc(sizeof(Chunk));
        mem_heap_use(was);
        if (!c) {
            mem_heap_delete(heap);
            return 1;
        }
        mem_zero(c, sizeof(Chunk));
        c->heap = heap;
        c->b = b;
        out->data = c;
        out->step = STEP_BLOCK;
        return 0;
    }
    c = (Chunk *)out->data;
    switch (out->step) {
    case STEP_BLOCK:
        c->blk = read_block(c->b, c->heap);
        if (!c->blk) {
            log_print(LOG_WARN, "dunstream: block %s did not read", g_dun->block[c->b].name);
            return 1;
        }
        out->step = STEP_MODELS;
        return 0;
    case STEP_MODELS:
        place_models(c, out);
        out->step = STEP_HOLD;
        return 0;
    case STEP_HOLD:
        ask_people(c);
        hold_pictures(c);
        c->at = 0;
        out->step = STEP_PICTURES;
        return 0;
    case STEP_PICTURES:
        if (next_picture(c)) {
            out->step = STEP_FLATS;
        }
        return 0;
    case STEP_FLATS:
        place_flats(c, out);
        out->step = STEP_DOORS;
        return 0;
    case STEP_DOORS:
        place_doors(c, out);
        out->step = STEP_FOES;
        return 0;
    case STEP_FOES:
        place_foes(c, out);
        place_treasure(c, out);
        place_people(c, out);
        out->step = STEP_WATER;
        return 0;
    default:
        place_water(c, out);
        return 1;
    }
}

static void drop(void *user, int cx, int cz, void *data)
{
    Chunk *c;
    int i;

    (void)user;
    (void)cx;
    (void)cz;
    c = (Chunk *)data;
    if (!c) {
        return;
    }
    for (i = 0; i < c->npics; i++) {
        wres_release((int)c->pics[i]);
    }
    mem_heap_delete(c->heap);
}

/*
 * A chunk came or went: its lights' pools (light.c), and, come, a
 * creature or a heap the stream's kept state says is dead or emptied is
 * not drawn (live is "drawn"; dead, the game's, is what keep put back),
 * and a spare thing the game has put down is.
 */
static void changed(void *user, int slot, int loaded)
{
    (void)user;
    light_stream_changed(slot, loaded);
    if (loaded) {
        Entity *e;
        int first;
        int n;
        int i;

        e = stream_slot_entities(slot, &first, &n);
        for (i = 0; e && i < n; i++) {
            if (e[i].dead) {
                e[i].live = 0;
            } else if (dunstream_spare(&e[i])) {
                const Keep *row;

                row = keep_find(e[i].key);
                e[i].live = (df_u8)(row && row->game[DUNSTREAM_SPARE_USED]);
            }
        }
    }
}

static void shift(void *user, float dx, float dz)
{
    (void)user;
    light_stream_shift(dx, dz);
}

/*
 * The start block's enter marker, else its marker 10, else its first marker,
 * else its middle: in its own frame (the stream's origin's). The height
 * returned is an eye's, over feet at the bottom of the marker: a marker's
 * point is its centre and it stands 40 tall (DFU's randomTreasureMarkerDim),
 * so the feet land within a step of the floor it stands on and the body
 * settles there, as DFU's MovePlayerToMarker snaps it down. Feet at the
 * centre are over a step up: the body's stuck search then takes the place
 * for a bad one and moves it away.
 */
static int start_point(int b, float *x, float *y, float *z)
{
    MemHeap *heap;
    Block *blk;
    int i;

    heap = mem_heap_new();
    if (!heap) {
        return 0;
    }
    blk = read_block(b, heap);
    *x = BLOCK * 0.5f;
    *y = 0.0f;
    *z = BLOCK * 0.5f;
    if (blk && blk->nmarker > 0) {
        const Marker *best;

        best = &blk->marker[0];
        for (i = 0; i < blk->nmarker; i++) {
            if ((int)blk->marker[i].record == START_RECORD) {
                best = &blk->marker[i];
                break;
            }
        }
        for (i = 0; i < blk->nmarker; i++) {
            if ((int)blk->marker[i].record == ENTER_RECORD) {
                best = &blk->marker[i];
                break;
            }
        }
        *x = best->x;
        *y = best->y - MARKER_HALF + WALK_EYE;
        *z = best->z;
    }
    mem_heap_delete(heap);
    return blk != 0;
}

/*
 * The two archives the stream reads its blocks from, closed: by
 * dunstream_close, and by an open that fails once they are open, under the
 * heap they were opened in. A failed open used to leave them pointing into
 * the temp heap travel_open then ended.
 */
static void close_archives(void)
{
    bsa_close(g_blocks);
    bsa_close(g_arch);
    g_blocks = 0;
    g_arch = 0;
}

/* What dunstream_open had begun when a later step failed, ended in the order dunstream_close ends it. */
static void undo_open(void)
{
    wres_end();
    close_archives();
}

int dunstream_open(const Dungeon *dungeon, Level *level, float *x, float *y, float *z, float *yaw, float *pitch)
{
    StreamSource src;
    const df_u8 *pal_bytes;
    df_u32 pal_size;
    int start;
    int b;

    dunstream_close();
    if (!dungeon || dungeon->nblocks < 1) {
        return 0;
    }
    start = -1;
    for (b = 0; b < dungeon->nblocks; b++) {
        if (dungeon->block[b].start) {
            start = b;
            break;
        }
    }
    if (start < 0) {
        start = 0;
    }
    g_dun = dungeon;
    dagger_bind_loaders();
    mem_zero(level, sizeof(Level));
    if (!swap_dungeon_init(&g_pics, dungeon->climate, dungeon->location_id)) {
        log_text(LOG_ERROR, "dunstream: no climate or location for the dungeon's pictures");
        return 0;
    }
    pal_bytes = vfs_read(PAL_NAME, &pal_size);
    if (!pal_bytes || !loader_call("col", PAL_NAME, pal_bytes, pal_size, &g_pal)) {
        log_text(LOG_ERROR, "dunstream: " PAL_NAME " did not read");
        return 0;
    }
    g_blocks = bsa_open("BLOCKS.BSA");
    g_arch = bsa_open("ARCH3D.BSA");
    if (!g_blocks || !g_arch) {
        log_text(LOG_ERROR, "dunstream: BLOCKS.BSA or ARCH3D.BSA did not open");
        close_archives();
        return 0;
    }
    if (!wres_begin(&g_pal, level)) {
        undo_open();
        return 0;
    }
    /* Classic's draws for the dungeon's random markers, once, by its location id and type; then every creature, in its blocks' order. */
    enemy_dungeon(dungeon->location_id, dungeon->dungeon_type, FOE_LEVEL);
    if (!draw_creatures() || !list_treasure()) {
        log_text(LOG_ERROR, "dunstream: out of memory for the creatures and the treasure");
        undo_open();
        return 0;
    }
    /* Its key's place word, as a whole load's (world.c): a dungeon, its location id. */
    g_keep_place = dungeon->location_id > 0 ? (1u << 30) | ((df_u32)dungeon->location_id & 0xFFFFFFu) : 0;
    level->palette = &g_pal;
    level->streamed = 1;
    sounds_scape(&g_scape, SCAPE_DUNGEON, dungeon->location_id);
    level->sound = &g_scape;
    g_level = level;
    if (!start_point(start, x, y, z)) {
        log_print(LOG_WARN, "dunstream: start block %s did not read", dungeon->block[start].name);
    }
    *yaw = 0.0f;
    *pitch = 0.0f;
    mem_zero(&src, sizeof(src));
    src.fill = fill;
    src.drop = drop;
    src.changed = changed;
    src.shift = shift;
    src.caps.models = CAP_MODELS;
    src.caps.sprites = CAP_SPRITES;
    src.caps.lights = CAP_LIGHTS;
    src.caps.emitters = CAP_EMITTERS;
    src.caps.usables = CAP_USABLES;
    src.caps.movers = CAP_MOVERS;
    src.caps.entities = CAP_ENTITIES;
    src.caps.water = CAP_WATER;
    /* The start block's place in the layout is the origin chunk: the start is in its frame. */
    if (!stream_open_sized(&level->scene, &src, RADIUS, dungeon->block[start].x, dungeon->block[start].z, BLOCK)) {
        undo_open();
        return 0;
    }
    if (!light_stream_begin(&level->scene)) {
        log_text(LOG_WARN, "dunstream: the dungeon's lights are unlit");
    }
    g_open = 1;
    log_print(LOG_INFO, "dunstream: %s open, %d blocks, at block %s", dungeon->title, dungeon->nblocks,
              dungeon->block[start].name);
    return 1;
}

void dunstream_fill(Camera *cam)
{
    int k;

    for (k = 0; g_open && k < 4000 && (k == 0 || stream_missing(RADIUS) > 0 || light_stream_pending() > 0); k++) {
        stream_update(cam, 50.0f);
        light_stream_service(50.0f);
    }
}

void dunstream_update(Camera *cam, float budget_ms)
{
    if (!g_open) {
        return;
    }
    stream_update(cam, budget_ms);
    light_stream_service(budget_ms);
}

void dunstream_close(void)
{
    if (!g_open) {
        return;
    }
    light_stream_end();
    stream_close();
    undo_open();
    g_open = 0;
}

int dunstream_active(void)
{
    return g_open;
}

/* The draw that made e, by its key; 0 for one the stream did not make. */
static const Draw *draw_of(const Entity *e)
{
    int b;
    int i;
    df_u32 pos;

    if (!g_open || !g_draw || !g_keep_place || e->key.place != g_keep_place) {
        return 0;
    }
    /* The key place_foes gave it: the block above, the marker's offset below. */
    b = (int)(e->key.thing >> 24);
    pos = e->key.thing & 0xFFFFFFu;
    if (b < 0 || b >= g_dun->nblocks) {
        return 0;
    }
    for (i = g_draw_first[b]; i < g_draw_first[b + 1]; i++) {
        if ((g_draw[i].pos & 0xFFFFFFu) == pos) {
            return &g_draw[i];
        }
    }
    return 0;
}

int dunstream_kind(const Entity *e, int *female)
{
    const Draw *d;

    d = draw_of(e);
    if (!d) {
        const Conjured *c;

        c = conjured_of(e);
        if (!c) {
            return -1;
        }
        if (female) {
            *female = c->female;
        }
        return c->kind;
    }
    if (female) {
        *female = d->female;
    }
    return d->kind;
}

int dunstream_treasure(const Entity *e)
{
    int b;
    int i;
    df_u32 pos;

    if (!g_open || !g_treasure || !g_keep_place || e->key.place != g_keep_place) {
        return 0;
    }
    b = (int)(e->key.thing >> 24);
    pos = e->key.thing & 0xFFFFFFu;
    if (b < 0 || b >= g_dun->nblocks) {
        return 0;
    }
    for (i = g_treasure_first[b]; i < g_treasure_first[b + 1]; i++) {
        if ((g_treasure[i].pos & 0xFFFFFFu) == pos) {
            return 1;
        }
    }
    return 0;
}

int dunstream_spare(const Entity *e)
{
    df_u32 below;

    below = e->key.thing & 0xFFFFFFu;
    return g_open && g_keep_place && e->key.place == g_keep_place && below >= SPARE_THING
           && below < SPARE_THING + DUNSTREAM_SPARES;
}

Entity *dunstream_blood(float x, float y, float z, int record)
{
    Entity *best;
    float best_at;
    df_u16 w;
    df_u16 h;
    int picture;
    int slot;

    picture = wres_slot(BLOOD_ARCHIVE, record, WRES_SPRITE);
    if (!g_open || !g_keep_place || picture < 0 || !size_of(picture, &w, &h)) {
        return 0;
    }
    best = 0;
    best_at = 0.0f;
    for (slot = 0; slot < stream_slots(); slot++) {
        Entity *ents;
        int first;
        int n;
        int i;

        ents = stream_slot_entities(slot, &first, &n);
        for (i = 0; ents && i < n; i++) {
            float dx;
            float dz;
            float at;

            /* In a keyed dungeon the only entities with no key are these. */
            if (ents[i].live || ents[i].key.place || ents[i].key.thing) {
                continue;
            }
            dx = ents[i].x - x;
            dz = ents[i].z - z;
            at = dx * dx + dz * dz;
            if (!best || at < best_at) {
                best = &ents[i];
                best_at = at;
            }
        }
    }
    if (!best) {
        return 0;
    }
    entity_init(best);
    best->pose[ENTITY_WALK].slot[0] = (df_u16)picture;
    best->pose[ENTITY_WALK].w[0] = w;
    best->pose[ENTITY_WALK].h[0] = h;
    best->pose[ENTITY_WALK].rate = BLOOD_RATE;
    best->x = x;
    best->y = y - (float)h * 0.5f;
    best->z = z;
    best->live = 1;
    return best;
}

int dunstream_dungeon_type(void)
{
    return g_open && g_dun ? g_dun->dungeon_type : -1;
}

int dunstream_passive(const Entity *e)
{
    const Draw *d;

    d = draw_of(e);
    return d ? d->passive : 0;
}

int dunstream_nearest_marker(int record, float px, float pz, float *x, float *y, float *z)
{
    int cx, cz, i, best;
    float best_distance, mx, mz, d;

    if (!g_open || !g_dun) { return 0; }
    stream_origin(&cx, &cz);
    best = -1; best_distance = 0;
    for (i = 0; i < g_nqm; i++) {
        if (record >= 0 && g_qm[i].record != record) { continue; }
        mx = g_qm[i].x + (float)(g_dun->block[g_qm[i].block].x - cx) * DUNSTREAM_BLOCK;
        mz = g_qm[i].z + (float)(g_dun->block[g_qm[i].block].z - cz) * DUNSTREAM_BLOCK;
        d = (mx-px)*(mx-px)+(mz-pz)*(mz-pz);
        if (best < 0 || d < best_distance) { best = i; best_distance = d; *x = mx; *y = g_qm[i].y; *z = mz; }
    }
    return best >= 0;
}

int dunstream_quest_marker(int n, int record, unsigned seed, float *x, float *y, float *z)
{
    int cx, cz, i, count, pick;

    if (!g_open || !g_dun) { return 0; }
    stream_origin(&cx, &cz);
    if (n >= 0) {
        /* The n-th marker of either record, from 0: the original's 0xFA01 + n. */
        if (n >= g_nqm) { return 0; }
        i = n;
    } else {
        count = 0;
        for (i = 0; i < g_nqm; i++) { if (record < 0 || g_qm[i].record == record) { count++; } }
        if (!count) { return 0; }
        pick = (int)(seed % (unsigned)count);
        for (i = 0; i < g_nqm; i++) { if ((record < 0 || g_qm[i].record == record) && pick-- == 0) { break; } }
    }
    *x = g_qm[i].x + (float)(g_dun->block[g_qm[i].block].x - cx) * DUNSTREAM_BLOCK;
    *y = g_qm[i].y;
    *z = g_qm[i].z + (float)(g_dun->block[g_qm[i].block].z - cz) * DUNSTREAM_BLOCK;
    return 1;
}
