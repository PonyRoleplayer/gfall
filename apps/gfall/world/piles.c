#include "game/dagger/tables/settings.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/places/dunstream.h"
#include "../seam.h"

#include "engine/core/mem.h"
#include "engine/scene/collide.h"

#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/travel.h"

#include "internal.h"
/*
 * A place loaded whole: its treasure heaps, its corpses' usables and the piles dropped in it (apps/gfall/world; split from world.c on 2026-11-29). hold_treasures builds them as the place
 * opens, with the place's extra pictures and flats (the creatures' and the missiles' through art.c, the arrow's through arrows.c); hold_dropped_piles makes them again when the game's
 * events moved. Which treasure picture a heap or a pile shows, and the card budget for them, are docs/game-later.md's (Treasure pictures).
 */
#define HOLD_TREASURES 128
/* A loaded actor can add four five-view poses and one corpse. A
 * prepared spawn can also add its walk and idle poses. */
#define HOLD_EXTRA_IMAGES (ENCOUNTER_ART * 31 + HOLD_TREASURES + TREASURE_ICONS + 16)
static Flat *g_hold_flats;
static Usable *g_hold_usables;
static MemHeap *g_hold_pile_heap;
static int g_hold_flat_base, g_hold_use_base, g_hold_flat_limit, g_hold_use_limit, g_hold_pile_capacity;
static int g_hold_loot_table, g_hold_pile_slot;
/* The image slot of each treasure picture in a place loaded whole (treasure_icon(n), dunstream.h); g_hold_pile_slot is the first's. */
static int g_hold_pile_slots[TREASURE_ICONS];
/* What the place's pile pictures take of the card so far (hold_pile_cost), held under HOLD_PILE_CARD_BYTES. */
static df_u32 g_hold_pile_bytes;
/* The pictures the place has from its spares and its markers alone (hold_pile_stand_in), once the marker loop is done. */
static unsigned char g_hold_pile_base[TREASURE_ICONS];
static int g_hold_pile_based;
static df_u32 g_hold_pile_serial;

static void treasure_usable(Usable *out, const Flat *flat, int sprite, df_u32 key, int table)
{
    mem_zero(out,sizeof(*out));
    out->kind = USE_OTHER; out->model = -1; out->sprite = sprite; out->mover = -1;
    out->nz = 1;
    out->cx = flat->x; out->cy = flat->y; out->cz = flat->z;
    out->hw = flat->w / 2; out->hh = flat->h / 2; out->hd = 12;
    if (out->hw < 12) { out->hw = 12; }
    if (out->hh < 12) { out->hh = 12; }
    out->reach = 128;
    out->what = USE_TREASURE + table + 1;
    out->tag = (int)key;
    out->label = "Treasure";
}

/*
 * This place's loot containers and how many items each holds, gathered in two walks of the objects (hold_boxes_collect) when the piles are refreshed. Each treasure, each corpse and each dropped
 * pile then asks "is its container there, is it empty" of this table; asking the object table each time walked every object twice a question, some hundred questions a refresh, which is a
 * hitch at every kill and every game minute once a save holds a few thousand objects. More containers than HOLD_BOXES in one place and the table is not used (the old walks answer).
 */
#define HOLD_BOXES 512
typedef struct HoldBox {
    df_u32 id, thing;
    int items;
} HoldBox;
static HoldBox g_hold_box[HOLD_BOXES];
static int g_hold_boxes, g_hold_boxes_whole;

static void hold_boxes_collect(void)
{
    const ObjectInfo *object, *owner;
    df_u32 place = object_at(WORLD_ROOT)->place_key;
    int i, k, end = object_span();

    g_hold_boxes = 0; g_hold_boxes_whole = 1;
    for (i = 0; i < end; i++) {
        object = object_row(i);
        if (!object->id || object->type != RECORD_CONTAINER || object->parent != WORLD_ROOT || object->place_key != place) { continue; }
        if (g_hold_boxes == HOLD_BOXES) { g_hold_boxes_whole = 0; return; }
        g_hold_box[g_hold_boxes].id = object->id; g_hold_box[g_hold_boxes].thing = object->thing_key; g_hold_box[g_hold_boxes].items = 0;
        g_hold_boxes++;
    }
    for (i = 0; g_hold_boxes && i < end; i++) {
        object = object_row(i);
        if (!object->id || object->type != RECORD_ITEM) { continue; }
        owner = object_at(object->parent);
        if (!owner || owner->type != RECORD_CONTAINER || owner->parent != WORLD_ROOT || owner->place_key != place) { continue; }
        for (k = 0; k < g_hold_boxes && g_hold_box[k].id != object->parent; k++) { }
        if (k < g_hold_boxes) { g_hold_box[k].items++; }
    }
}

/* An emptied container stays in the state with no rows; a pile or corpse whose container is that is gone from the view and from the use key. */
static int container_emptied(df_u32 thing)
{
    df_u32 id;
    int k;

    if (!thing) { return 0; }
    if (g_hold_boxes_whole) {
        /* The first of that key, as loot_container_find takes it. */
        for (k = 0; k < g_hold_boxes && g_hold_box[k].thing != thing; k++) { }
        return k < g_hold_boxes && !g_hold_box[k].items;
    }
    id = loot_container_find(object_at(WORLD_ROOT)->place_key, thing);
    return id && !inventory_rows(id,-1,0,0);
}

/* A corpse's usable stands HOLD_CORPSE_RISE over where the creature fell, HOLD_CORPSE_W by HOLD_CORPSE_H; a dropped pile is TEXTURE.HOLD_PILE_ARCHIVE's first picture, HOLD_PILE_SIDE a side. */
#define HOLD_CORPSE_RISE GSI(HOLD_CORPSE_RISE)
#define HOLD_CORPSE_W 64
#define HOLD_CORPSE_H 32
#define HOLD_PILE_SIDE 24
/* Mixed into a treasure marker's seed for its picture (hold_treasure_picture), so the picture is not the first draw of the heap's loot, which is rolled from the same seed. */
#define HOLD_TREASURE_PICTURE_SALT 0x50494c45u
/* The treasure usables are USE_TREASURE and the next HOLD_TREASURE_KINDS - 1 (one for each picture of the treasure archive). */
#define HOLD_TREASURE_KINDS 22

static int hold_pile_reserve(int flats, int uses)
{
    Flat *new_flats;
    Usable *new_usables;
    MemHeap *before;
    int capacity = g_hold_pile_capacity ? 2*g_hold_pile_capacity : 16;

    before = mem_heap_use(g_hold_pile_heap);
    new_flats = (Flat *)mem_alloc((g_hold_flat_limit+capacity)*sizeof(*new_flats));
    new_usables = (Usable *)mem_alloc((g_hold_use_limit+capacity)*sizeof(*new_usables));
    mem_heap_use(before);
    if (!new_flats || !new_usables) {
        if (new_flats) { mem_heap_free(g_hold_pile_heap,new_flats); }
        if (new_usables) { mem_heap_free(g_hold_pile_heap,new_usables); }
        return 0;
    }
    if (g_hold_flats) {
        mem_copy(new_flats,g_hold_flats,flats*sizeof(*new_flats));
        mem_copy(new_usables,g_hold_usables,uses*sizeof(*new_usables));
        hold_level.scene.sprites = new_flats;
        hold_level.scene.usables = new_usables;
        mem_heap_free(g_hold_pile_heap,g_hold_flats);
        mem_heap_free(g_hold_pile_heap,g_hold_usables);
    }
    g_hold_flats = new_flats; g_hold_usables = new_usables;
    g_hold_pile_capacity = capacity;
    return 1;
}

/* Which treasure picture (0..TREASURE_ICONS-1) the heap of a random treasure marker shows: by its place and key, apart from its loot's roll. */
int hold_treasure_picture(df_u32 place, df_u32 key)
{
    return (int)(seed_mix(thing_seed(place,key),HOLD_TREASURE_PICTURE_SALT) % TREASURE_ICONS);
}

static int hold_pile_stand_in(df_u32 place, df_u32 key);

/* The floor under each dropped pile, found once (a pile does not move): the container's id and the floor's height, HOLD_PILE_FLOORS of them, the oldest replaced. */
#define HOLD_PILE_FLOORS 64
/* The floor is looked for from this far over the pile's point to this far under it (a pile is dropped at the player's middle). */
#define HOLD_PILE_FLOOR_UP GSF(HOLD_PILE_FLOOR_UP)
#define HOLD_PILE_FLOOR_DOWN GSF(HOLD_PILE_FLOOR_DOWN)
static df_u32 g_pile_floor_id[HOLD_PILE_FLOORS];
static float g_pile_floor_y[HOLD_PILE_FLOORS];
static int g_pile_floors, g_pile_floor_next;

static float hold_pile_floor(df_u32 id, float x, float y, float z)
{
    float floor;
    int i;

    for (i = 0; i < g_pile_floors; i++) { if (g_pile_floor_id[i] == id) { return g_pile_floor_y[i]; } }
    if (!collide_floor_at(&hold_level.scene,x,z,y+HOLD_PILE_FLOOR_UP,y-HOLD_PILE_FLOOR_DOWN,&floor)) { floor = y; }
    if (g_pile_floors < HOLD_PILE_FLOORS) { i = g_pile_floors++; }
    else { i = g_pile_floor_next; g_pile_floor_next = (g_pile_floor_next+1) % HOLD_PILE_FLOORS; }
    g_pile_floor_id[i] = id; g_pile_floor_y[i] = floor;
    return floor;
}

/* One dropped pile's flat and usable, the n-th flat: its own picture at its picture's size (the twenty are not square), its base on the floor under it. 1 when it differs from what the
 * scene showed. */
static int hold_pile_put(int n, int uses, const ObjectInfo *container)
{
    Flat *flat = &g_hold_flats[n];
    const Image *image;
    float w, h, y;
    int changed, slot, picture;

    picture = ground_picture(container);
    /* Its own picture where the place has it; else a stand-in by the pile's own key, and the flat says which picture it really shows. */
    if (g_hold_pile_slots[picture] < 0) { picture = hold_pile_stand_in(object_at(WORLD_ROOT)->place_key,container->thing_key); }
    slot = g_hold_pile_slots[picture] >= 0 ? g_hold_pile_slots[picture] : g_hold_pile_slot;
    image = hold_level.images[slot];
    w = image ? (float)texture_extent(image->width,image->xscale) : HOLD_PILE_SIDE;
    h = image ? (float)texture_extent(image->height,image->yscale) : HOLD_PILE_SIDE;
    y = hold_pile_floor(container->id,container->x,container->y,container->z)+h*0.5f;
    changed = n >= hold_level.scene.nsprites || flat->x != container->x || flat->y != y || flat->z != container->z || flat->w != w || flat->h != h ||
              flat->slot != (df_u16)slot || (df_u32)g_hold_usables[uses].tag != container->thing_key;
    mem_zero(flat,sizeof(*flat));
    flat->x = container->x; flat->y = y; flat->z = container->z;
    flat->w = w; flat->h = h; flat->file = HOLD_PILE_ARCHIVE; flat->image = (df_u16)treasure_icon(picture);
    flat->slot = (df_u16)slot;
    treasure_usable(&g_hold_usables[uses],flat,n,container->thing_key,-1);
    return changed;
}

/* The piles of a place loaded whole, made again when the game's events moved (a kill, a drop, a minute): the treasures whose containers were emptied go, each corpse that still holds
 * something gets its usable, and each dropped pile its flat. */
void hold_dropped_piles(void)
{
    const ObjectInfo *container;
    int i, n, uses, changed;
    if (!hold_world || !g_hold_flats || g_hold_pile_serial == game_state()->event_serial) { return; }
    g_hold_pile_serial = game_state()->event_serial;
    hold_boxes_collect();
    n = g_hold_flat_base; uses = g_hold_use_base; changed = 0;
    for (i = 0; i < g_hold_use_base; i++) {
        Usable *u;

        u = &g_hold_usables[i];
        if (u->kind != USE_OTHER || u->what < USE_TREASURE || u->what >= USE_TREASURE+HOLD_TREASURE_KINDS || u->sprite < 0 || u->sprite >= g_hold_flat_base) { continue; }
        if (g_hold_flats[u->sprite].w > 0 && container_emptied((df_u32)u->tag)) {
            g_hold_flats[u->sprite].w = g_hold_flats[u->sprite].h = 0;
            u->reach = 0; u->hw = u->hh = u->hd = 0;
            changed = 1;
        }
    }
    for (i = 0; i < dungeon_count(); i++) {
        const Entity *e;
        Flat corpse;
        e = dungeon_entity(i);
        if (!e->dead || !e->live || container_emptied(e->key.thing)) { continue; }
        mem_zero(&corpse,sizeof(corpse));
        corpse.x = e->x; corpse.y = e->y+HOLD_CORPSE_RISE; corpse.z = e->z;
        corpse.w = HOLD_CORPSE_W; corpse.h = HOLD_CORPSE_H;
        treasure_usable(&g_hold_usables[uses],&corpse,-1,e->key.thing,dungeon_loot_list(i));
        g_hold_usables[uses++].label = "Corpse";
    }
    if (g_hold_pile_slot >= 0 && g_hold_boxes_whole) {
        /* The table is in the objects' order, so the piles keep the order the walk below gave them. */
        for (i = 0; i < g_hold_boxes; i++) {
            if (!GROUND_PILE_KEY(g_hold_box[i].thing) || !g_hold_box[i].items) { continue; }
            if (n == g_hold_flat_limit+g_hold_pile_capacity && !hold_pile_reserve(n,uses)) { break; }
            container = object_at(g_hold_box[i].id);
            changed |= hold_pile_put(n,uses++,container);
            n++;
        }
    } else {
        for (i = 0; i < object_span() && g_hold_pile_slot >= 0; i++) {
            container = object_row(i);
            if (!container->id || container->type != RECORD_CONTAINER || container->parent != WORLD_ROOT ||
                container->place_key != object_at(WORLD_ROOT)->place_key || !GROUND_PILE_KEY(container->thing_key) ||
                !inventory_rows(container->id,-1,0,0)) { continue; }
            if (n == g_hold_flat_limit+g_hold_pile_capacity && !hold_pile_reserve(n,uses)) { break; }
            changed |= hold_pile_put(n,uses++,container);
            n++;
        }
    }
    if (changed || n != hold_level.scene.nsprites || uses != hold_level.scene.nusables) { hold_level.scene.version++; }
    hold_level.scene.nsprites = n; hold_level.scene.nusables = uses;
}

/* The treasure pictures every place loaded whole has for the piles dropped in it, the smallest of the twenty (TEXTURE.216 records 0, 30, 31 and 46: 39 x 26, 25 x 28, 35 x 29 and
 * 36 x 34, squares of 64 and 32 on the card): their places in treasure_icon's order. */
#define HOLD_PILE_SPARES 4
static const int g_hold_pile_spare[HOLD_PILE_SPARES] = { 0, 10, 11, 18 };

/* What treasure picture n takes of the card: its padded square (the next power of two over its longer side) at HOLD_PILE_TEXEL_BYTES a texel, and a third more for its mips. */
#define HOLD_PILE_TEXEL_BYTES 2u
static df_u32 hold_pile_cost(int n)
{
    df_u32 side, bytes;
    int w, h;

    if (!texture_size(HOLD_PILE_ARCHIVE,treasure_icon(n),&w,&h)) { return 0; }
    for (side = 1; (int)side < w || (int)side < h; side <<= 1) { }
    bytes = side*side*HOLD_PILE_TEXEL_BYTES;
    return bytes+bytes/3u;
}

/* The image slot of treasure picture n in the place being opened, read now if the place has not got it; -1 when it does not read or the place's pile pictures would pass
 * HOLD_PILE_CARD_BYTES of the card with it (seam.h). */
static int hold_pile_picture(Image **images, df_u8 *cutout, int *slots, int n)
{
    Image *image;
    df_u32 cost;

    if (g_hold_pile_slots[n] >= 0) { return g_hold_pile_slots[n]; }
    cost = hold_pile_cost(n);
    if (!cost || g_hold_pile_bytes+cost > HOLD_PILE_CARD_BYTES) { return -1; }
    image = texture_load(HOLD_PILE_ARCHIVE,treasure_icon(n));
    if (!image) { return -1; }
    texture_pad(image);
    images[*slots] = image; cutout[*slots] = 1;
    g_hold_pile_slots[n] = (*slots)++;
    g_hold_pile_bytes += cost;
    return g_hold_pile_slots[n];
}

/* A heap or pile whose own picture the place has no room for: one of the pictures it has, by the same seed (the place always has its spares). During the marker loop that is what is
 * read so far; after it, the spares' and markers' set (g_hold_pile_base), which no pile lying in the place can change, so the choice is the same at every visit. */
static int hold_pile_stand_in(df_u32 place, df_u32 key)
{
    int have[TREASURE_ICONS], k, count;

    for (k = count = 0; k < TREASURE_ICONS; k++) { if (g_hold_pile_based ? g_hold_pile_base[k] : g_hold_pile_slots[k] >= 0) { have[count++] = k; } }
    return count ? have[seed_mix(thing_seed(place,key),HOLD_TREASURE_PICTURE_SALT) % (df_u32)count] : 0;
}

df_u32 seam_pile_card_bytes(void) { return g_hold_pile_bytes; }
int seam_pile_has(int n) { return n >= 0 && n < TREASURE_ICONS && g_hold_pile_slots[n] >= 0; }
int seam_pile_base(int n) { return n >= 0 && n < TREASURE_ICONS && g_hold_pile_based && g_hold_pile_base[n]; }

int seam_pile_pictures(void)
{
    int k, n;

    for (k = n = 0; k < TREASURE_ICONS; k++) { n += g_hold_pile_slots[k] >= 0; }
    return n;
}

int hold_treasures(void)
{
    Dungeon hold;
    Bsa *blocks;
    const BsaRec *rec;
    const df_u8 *bytes;
    Marker marks[128];
    Image **images;
    df_u8 *cutout, *glass;
    Image *image;
    int i, b, k, count, uses, slot, images_max;
    hold = hold_data;
    object_edit(WORLD_ROOT)->place_key = travel_place_key();
    if (world_where()->where.kind == WHERE_DUNGEON) {
        encounter_prepare(object_at(WORLD_ROOT)->place_key,hold.dungeon_type);
    } else {
        encounter_state()->place = object_at(WORLD_ROOT)->place_key;
    }
    g_hold_loot_table = dungeon_loot_kind(hold.dungeon_type);
    g_hold_flat_limit = hold_level.scene.nsprites + HOLD_TREASURES;
    g_hold_use_limit = hold_level.scene.nusables + g_hold_flat_limit + FOES;
    g_hold_pile_heap = mem_heap_new();
    if (!g_hold_pile_heap || !hold_pile_reserve(0,0)) { return 0; }
    images_max = hold_level.nimages + hold_level.scene.nentities*HOLD_ACTION_SHEETS + HOLD_EXTRA_IMAGES;
    images = (Image **)mem_alloc(images_max*sizeof(Image *));
    cutout = (df_u8 *)mem_alloc(images_max);
    glass = (df_u8 *)mem_alloc(images_max);
    if (!g_hold_flats || !g_hold_usables || !images || !cutout || !glass || !hold_art_open(images_max)) { return 0; }
    mem_zero(images,images_max*sizeof(Image *));
    count = hold_level.scene.nsprites; uses = hold_level.scene.nusables;
    mem_copy(g_hold_flats,hold_level.scene.sprites,count*sizeof(Flat));
    mem_copy(g_hold_usables,hold_level.scene.usables,uses*sizeof(Usable));
    mem_copy(images,hold_level.images,hold_level.nimages*sizeof(Image *));
    mem_copy(cutout,hold_level.cutout,hold_level.nimages);
    mem_zero(glass,images_max);
    if (hold_level.glass) { mem_copy(glass,hold_level.glass,hold_level.nimages); }
    g_hold_pile_slot = -1; g_hold_pile_bytes = 0;
    for (k = 0; k < TREASURE_ICONS; k++) { g_hold_pile_slots[k] = -1; }
    for (i = 0; i < count; i++) {
        if (g_hold_flats[i].file != HOLD_PILE_ARCHIVE) { continue; }
        treasure_usable(&g_hold_usables[uses++],&g_hold_flats[i],i,0x100000u+i,g_hold_loot_table);
        /* A treasure picture the place's own heaps already show is used from there. */
        for (k = 0; k < TREASURE_ICONS; k++) { if (g_hold_flats[i].image == treasure_icon(k)) { g_hold_pile_slots[k] = g_hold_flats[i].slot; } }
    }
    g_hold_pile_slot = g_hold_pile_slots[0];
    slot = hold_level.nimages;
    hold_creature_art(images,cutout,&slot);
    if (!hold_encounter_art(images,cutout,&slot) || !hold_magic_art(images,cutout,&slot)) { return 0; }
    hold_arrow_model(images,cutout,&slot);
    /* Not all twenty treasure pictures: padded to squares they would take some 470 KB of the card with their mips (eight of them are 128 a side), in every place. A place has the
     * HOLD_PILE_SPARES smallest for the piles dropped later, which are given one of what the place has (ground_pictures), then the ones its markers' heaps show (read in the marker loop
     * below), then the ones the piles already lying in it were given, all under HOLD_PILE_CARD_BYTES of the card: a dungeon of forty markers would else draw nearly all twenty. The order
     * matters: the markers come before the piles, so what the player dropped or killed on an earlier visit never changes which heaps get their own picture, and the heaps look the same at
     * every visit. A heap or pile whose picture finds no room shows one of the spares' and markers' pictures (hold_pile_stand_in). */
    g_hold_pile_based = 0;
    for (k = 0; k < HOLD_PILE_SPARES; k++) { hold_pile_picture(images,cutout,&slot,g_hold_pile_spare[k]); }
    g_hold_pile_slot = g_hold_pile_slots[0];
    {
        int blood[2];
        for (i = 0; i < 2; i++) {
            blood[i] = -1; image = texture_load(380,i ? 2 : 0);
            if (image) { texture_pad(image); blood[i] = slot; images[slot] = image; cutout[slot++] = 1; }
        }
        dungeon_blood(blood[0],blood[1]);
    }
    blocks = bsa_open("BLOCKS.BSA");
    if (!blocks) { return 0; }
    collide_use(&hold_level.scene);
    for (b = 0; world_where()->where.kind == WHERE_DUNGEON && b < hold.nblocks && count < g_hold_flat_limit; b++) {
        rec = bsa_find_name(blocks,hold.block[b].name);
        bytes = rec ? bsa_read_scratch(blocks,rec,BSA_SCRATCH_BLOCK) : 0;
        k = bytes ? rdb_markers(bytes,rec->size,marks,128) : 0;
        for (i = 0; i < k && count < g_hold_flat_limit; i++) {
            Flat *flat;
            if (marks[i].record != RDB_MARKER_TREASURE || g_hold_pile_slot < 0) { continue; }
            flat = &g_hold_flats[count]; mem_zero(flat,sizeof(*flat));
            flat->x = marks[i].x + hold.block[b].x*TILE;
            flat->y = marks[i].y; flat->z = marks[i].z + hold.block[b].z*TILE;
            {
                /* marker_make_loot_pile (objlib.c 486..499): one of the treasure pictures by a draw. FALL.EXE's is the game's dice when the heap is first met and kept on it; ours is the
                 * marker's own seed (the world's seed and the place's frozen epoch), so it is a new game's own, the same at every visit and load, and new again after the place is swept. */
                df_u32 marker_key = ((df_u32)(b+1)<<24)|marks[i].pos;
                int picture = hold_treasure_picture(object_at(WORLD_ROOT)->place_key,marker_key);

                if (hold_pile_picture(images,cutout,&slot,picture) < 0) { picture = hold_pile_stand_in(object_at(WORLD_ROOT)->place_key,marker_key); }
                flat->file = HOLD_PILE_ARCHIVE; flat->image = (df_u16)treasure_icon(picture); flat->slot = (df_u16)g_hold_pile_slots[picture];
            }
            image = images[flat->slot];
            flat->w = (float)texture_extent(image->width,image->xscale);
            flat->h = (float)texture_extent(image->height,image->yscale);
            {
                float floor;
                /* The floor under the marker: a little above it, down two blocks. */
                if (collide_floor_at(&hold_level.scene,flat->x,flat->z,flat->y+16,flat->y-2048,&floor)) {
                    flat->y = floor + flat->h/2;
                }
            }
            treasure_usable(&g_hold_usables[uses++],flat,count,((df_u32)(b+1)<<24)|marks[i].pos,g_hold_loot_table);
            count++;
        }
    }
    bsa_close(blocks);
    /* The spares' and the markers' pictures are the place's own set, the same at every visit: a stand-in is drawn from it. The piles lying here come after and take what room is left. */
    for (k = 0; k < TREASURE_ICONS; k++) { g_hold_pile_base[k] = g_hold_pile_slots[k] >= 0; }
    g_hold_pile_based = 1;
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *pile = object_row(i);

        /* A pile emptied stays as a container with no rows and shows nothing: only one that holds something needs its picture. */
        if (pile->id && pile->type == RECORD_CONTAINER && pile->parent == WORLD_ROOT && pile->place_key == object_at(WORLD_ROOT)->place_key && GROUND_PILE_KEY(pile->thing_key) &&
            inventory_rows(pile->id,-1,0,0)) {
            hold_pile_picture(images,cutout,&slot,ground_picture(pile));
        }
    }
    /* What a new pile here may be given: the spares' and markers' pictures only, not one read just for a pile lying here. That set is the same while the place keeps its epoch, so a
     * pile made here always finds its own picture again and never changes its look; the walk above is then only a safety net (a pile from before this rule, or from another game's set). */
    ground_pictures(g_hold_pile_base);
    g_pile_floors = g_pile_floor_next = 0;
    hold_level.images = images; hold_level.cutout = cutout; hold_level.glass = glass; hold_level.nimages = slot;
    hold_level.scene.sprites = g_hold_flats; hold_level.scene.usables = g_hold_usables;
    /* Appended sprites have no block spans: use the engine's whole-list path. */
    hold_level.scene.sprite_spans = 0;
    g_hold_flat_base = count; g_hold_use_base = uses;
    g_hold_pile_serial = game_state()->event_serial-1;
    hold_dropped_piles();
    return 1;
}

/* A creature's corpse has just come into the place (its pictures read): the piles are made again at the next look. */
void hold_piles_stale(void) { g_hold_pile_serial--; }

void hold_piles_close(void)
{
    g_hold_flats = 0; g_hold_usables = 0;
    if (g_hold_pile_heap) { mem_heap_delete(g_hold_pile_heap); g_hold_pile_heap = 0; }
    g_hold_pile_capacity = 0;
}
