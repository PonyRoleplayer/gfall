#include "game/dagger/play/state.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/travel/actions.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/ui/words.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/items/ground.h"
#include "engine/gfx/texcache.h"
#include "game/dagger/places/dunstream.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/combatdefs.h"
#include "../seam.h"
#include "../screen/screen.h"
#include "../sound.h"

#include "engine/scene/spawn.h"
#include "engine/assets/vfs.h"
#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/sound/sound.h"
#include "engine/ui/pic.h"
#include "engine/scene/collide.h"
#include "engine/scene/interact.h"
#include "engine/scene/light.h"
#include "engine/scene/stream.h"

#include "game/dagger/play/magic/magicitem.h"
#include "game/dagger/formats/arch3d.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/formats/rdb.h"
#include "game/dagger/formats/sndfile.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/holidaydefs.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/places/wres.h"
#include "game/dagger/formats/worldmap.h"

#include "game/dagger/places/place.h"

#include "world.h"
#include "../buildings/buildings.h"
#include "../people/people.h"
#include "../quests/hooks.h"
#include "../error.h"
/*
 * doors.c's kludge_fix_dungeon_door is not re-coded. The hold's doors
 * are the ones world_load already built. A disagreement with the decomp
 * stays a disagreement for this slice.
 *
 * quests_start_initial is not called. See play/character/chargen.h.
 */

#define MARKS 1024
#define TILE 2048

static World *g_world;
static int g_place_open;
static Dungeon g_place_data;
static PlaceWhere g_saved_where;
static Level g_level;
static void magic_lighting(int enabled);
static int seam_world_art(void);
#define ENCOUNTER_ART 20
typedef struct EncounterArt { int kind, archive, rate; Entity entity; } EncounterArt;
static EncounterArt g_encounter_art[ENCOUNTER_ART];
static int g_encounter_art_count, g_original_entities;
static Entity *g_game_entities;
static void marker6(float *x, float *y, float *z)
{
    Dungeon hold;
    Bsa *blocks;
    MarkInfo marks[MARKS];
    int n;
    int b;
    float nx;
    float ny;
    float nz;

    n = 0;
    hold = g_place_data;
    blocks = bsa_open("BLOCKS.BSA");
    if (!blocks) {
        return;
    }
    for (b = 0; b < hold.nblocks; b++) {
        const BsaRec *rec;
        df_u8 *bytes;
        Marker tmp[128];
        int k;
        int i;

        rec = bsa_find_name(blocks, hold.block[b].name);
        if (!rec) {
            continue;
        }
        bytes = bsa_read_scratch(blocks, rec, BSA_SCRATCH_BLOCK);
        if (!bytes) {
            continue;
        }
        k = rdb_markers(bytes, rec->size, tmp, 128);
        for (i = 0; i < k && n < MARKS; i++) {
            marks[n].record = tmp[i].record;
            marks[n].x = tmp[i].x + (float)(hold.block[b].x * TILE);
            marks[n].y = tmp[i].y;
            marks[n].z = tmp[i].z + (float)(hold.block[b].z * TILE);
            n++;
        }
    }
    bsa_close(blocks);
    if (place_marker6(marks, n, *x, *y, *z, &nx, &ny, &nz)) {
        *x = nx;
        *y = ny;
        *z = nz;
    }
}

#define HOLD_TREASURES 128
/* The TEXTURE files a place loaded whole keeps read at once: twice the largest (961 KB) and room for a few of the usual 35 KB, so the kind whose sheets are being read is not given back
 * mid-way (ENGINE's sizing, 2026-11-28). */
#define HOLD_TEXTURE_FILE_BYTES (2u * 1024u * 1024u)
/* A loaded actor can add four five-view poses and one corpse. A
 * prepared spawn can also add its walk and idle poses. */
#define HOLD_EXTRA_IMAGES (ENCOUNTER_ART * 31 + HOLD_TREASURES + TREASURE_ICONS + 16)
/* The entity rows lifted out of the keep for a place change, put back once the place is built: as many as the keep held (grown, never capped). */
static Keep *g_entity_keeps;
/* Its own heap (grown by doubling, the old block freed) and its first size in rows. */
static MemHeap *g_entity_keep_heap;
#define ENTITY_KEEPS_FIRST 256
static int g_entity_keep_cap;
static int g_entity_keep_count;
static Image *const *g_world_images;
static int g_world_image_count;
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
/* The arrow's mesh (ARCH3D 99800) and the scene's own models for the arrows in flight: placed every frame from dungeon_arrow(i), in any place (Scene.extra_models, docs/culling.md). */
static Mesh *g_arrow_mesh;
static Instance g_arrow_inst[ARROWS];

static void hold_arrow_model(Image **images, df_u8 *cutout, int *slots)
{
    Bsa *archive;
    const BsaRec *record;
    const df_u8 *bytes;
    Tri *tri;
    Image *image;
    int i, j, slot;
    g_arrow_mesh = 0;
    archive = bsa_open("ARCH3D.BSA");
    if (!archive) { return; }
    record = bsa_find_id(archive,99800);
    bytes = record ? bsa_read_scratch(archive,record,BSA_SCRATCH_MODEL) : 0;
    if (bytes) { g_arrow_mesh = arch3d_load(bytes,record->size,99800); }
    bsa_close(archive);
    if (!g_arrow_mesh) { return; }
    for (i = 0; i < g_arrow_mesh->ntris; i++) {
        tri = &g_arrow_mesh->tris[i]; slot = -1;
        for (j = 0; j < i; j++) {
            if (g_arrow_mesh->tris[j].tex_file == tri->tex_file && g_arrow_mesh->tris[j].tex_image == tri->tex_image) {
                slot = g_arrow_mesh->tris[j].slot; break;
            }
        }
        if (slot < 0) {
            image = texture_load(tri->tex_file,tri->tex_image);
            if (image) { slot = (*slots)++; images[slot] = image; cutout[slot] = 0; }
        }
        tri->slot = slot >= 0 ? (df_u16)slot : 0xffff;
    }
    g_level.scene.extra_models = g_arrow_inst; g_level.scene.nextra_models = ARROWS;
}

/* Every frame, in any place: each arrow in flight is placed and turned along its flight; the rest have no mesh and are skipped. */
static void hold_arrows(void)
{
    const ArrowInfo *arrow;
    Instance *model;
    float horizontal;
    int i;

    if (!g_arrow_mesh) { return; }
    for (i = 0; i < ARROWS; i++) {
        arrow = dungeon_arrow(i); model = &g_arrow_inst[i];
        model->mesh = arrow->live ? g_arrow_mesh : 0;
        if (!arrow->live) { continue; }
        model->x = arrow->at[0]; model->y = arrow->at[1]; model->z = arrow->at[2];
        horizontal = df_sqrt(arrow->direction[0]*arrow->direction[0]+arrow->direction[2]*arrow->direction[2]);
        instance_set_rotation(model,-df_atan2(arrow->direction[1],horizontal),df_atan2(arrow->direction[0],arrow->direction[2]),0);
    }
}

/* Original TEXTURE record header +22 is the ASCR step divisor in ms. */
int gfall_creature_rate(int archive)
{
    VfsFile *file;
    char name[16];
    df_u8 bytes[4];
    df_u32 record;
    int rate;
    texture_filename(archive,name,sizeof(name));
    file = vfs_open(name); rate = 100;
    if (file) {
        if (vfs_read_at(file,26+5*20+2,bytes,4)) {
            record = df_ru32(bytes);
            if (vfs_read_at(file,record+22,bytes,2) && df_ru16(bytes)) { rate = df_ru16(bytes); }
        }
        vfs_close(file);
    }
    return rate;
}

int seam_creature_archive(int index) { return world_entity_archive(g_world,index); }

/*
 * A placed creature's action sheets (attack, hurt, cast and shoot in five views, and the corpse: up to HOLD_ACTION_SHEETS a kind) are not read at the door. Every kind's at once were most of a
 * castle's memory: Castle Daggerfall had 343 of them, some 15 MB of its 40, and the whole TEXTURE files they came from besides. Their slots are reserved in the poses with no size, so the engine
 * shows the walking or standing pose for an act until its sheet is there (entity_pose), and each slot's file and record wait in g_action_file and g_action_record (file 0: nothing waits).
 * hold_action_art_step reads one a frame for the creature nearest the camera that lacks any, within HOLD_ART_RADIUS, the attack first and the corpse next. The picture goes on the card by
 * distance (texcache_resident_add, as the world's own walk and idle sheets do) and its size into every entity that shows that slot. A sheet read stays until the place closes, so the place's
 * memory follows the kinds met, not the kinds it holds.
 */
#define HOLD_ACTION_POSES 5
#define HOLD_ACTION_SHEETS 21
/* HOLD_ART_RADIUS (seam.h): a creature's pictures are read when it is within it of the camera; the world's own walk and idle sheets under this budget of milliseconds a frame. */
#define HOLD_ART_BUDGET_MS 2.0f
/* The action poses in the order their sheets are read: what a fight shows first. */
static const int g_action_pose[HOLD_ACTION_POSES] = { ENTITY_ATTACK, ENTITY_DEAD, ENTITY_HURT, ENTITY_CAST, ENTITY_SHOOT };
static df_u16 *g_action_file, *g_action_record;
static int g_action_pending;

int seam_action_art_pending(void) { return g_action_pending; }

/* The first record of each action pose in a creature's archive (the corpse's file and record are foe_corpse's). */
static int action_first_record(int pose)
{
    return pose == ENTITY_ATTACK ? 5 : pose == ENTITY_HURT ? 10 : pose == ENTITY_CAST ? 20 : pose == ENTITY_SHOOT ? 25 : 0;
}

static void action_corpse_now(Image **images, const Entity *e);

static void hold_creature_art(Image **images, df_u8 *cutout, int *slots)
{
    Entity *e;
    EntityPose *pose;
    int i, j, p, previous, kind, archive, file, record, slot;

    g_action_pending = 0;
    for (i = 0; i < g_level.scene.nentities; i++) {
        e = (Entity *)&g_level.scene.entities[i];
        kind = world_entity_kind(g_world,i,0);
        archive = world_entity_archive(g_world,i);
        previous = -1;
        for (j = 0; j < i; j++) {
            if (world_entity_kind(g_world,j,0) == kind && world_entity_archive(g_world,j) == archive) { previous = j; break; }
        }
        if (previous >= 0) {
            for (p = 0; p < HOLD_ACTION_POSES; p++) { e->pose[g_action_pose[p]] = g_level.scene.entities[previous].pose[g_action_pose[p]]; }
            continue;
        }
        for (p = 0; p < HOLD_ACTION_POSES; p++) {
            pose = &e->pose[g_action_pose[p]]; pose->rate = 10;
            for (j = 0; j < (g_action_pose[p] == ENTITY_DEAD ? 1 : ENTITY_VIEWS); j++) {
                file = archive; record = action_first_record(g_action_pose[p])+j;
                if (g_action_pose[p] == ENTITY_DEAD) { foe_corpse(kind,&file,&record); }
                /* A record the archive does not have gets no slot (a creature that neither casts nor shoots). */
                if (record >= texture_record_count(file)) { continue; }
                slot = (*slots)++; cutout[slot] = 1;
                g_action_file[slot] = (df_u16)file; g_action_record[slot] = (df_u16)record; g_action_pending++;
                pose->slot[j] = (df_u16)slot;
            }
        }
    }
    for (i = 0; i < g_level.scene.nentities; i++) {
        if (g_level.scene.entities[i].dead) { action_corpse_now(images,&g_level.scene.entities[i]); }
    }
}

/* The slot of e's next action sheet still to read, in g_action_pose's order (a dead one's corpse before all); -1 when it lacks none. */
static int action_slot_waiting(const Entity *e)
{
    int p, j, slot;

    slot = e->pose[ENTITY_DEAD].slot[0];
    if (e->dead && slot != SLOT_NONE && g_action_file[slot]) { return slot; }
    for (p = 0; p < HOLD_ACTION_POSES; p++) {
        for (j = 0; j < ENTITY_VIEWS; j++) {
            slot = e->pose[g_action_pose[p]].slot[j];
            if (slot != SLOT_NONE && g_action_file[slot]) { return slot; }
        }
    }
    return -1;
}

/* A sheet's size into the poses of e that show slot. */
static void action_size_put(Entity *e, int slot, int w, int h)
{
    int p, j;

    for (p = 0; p < HOLD_ACTION_POSES; p++) {
        for (j = 0; j < ENTITY_VIEWS; j++) {
            if (e->pose[g_action_pose[p]].slot[j] == slot) { e->pose[g_action_pose[p]].w[j] = (df_u16)w; e->pose[g_action_pose[p]].h[j] = (df_u16)h; }
        }
    }
}

/* The sheet waiting in slot read, laid out and put in images, its size into every copy of the poses that show it; on the card by distance when the place is already prepared (on_card). */
static void action_sheet_make(Image **images, int slot, int on_card)
{
    Image *image;
    int i, file, record, w, h;

    file = g_action_file[slot]; record = g_action_record[slot];
    g_action_file[slot] = 0; g_action_pending--;
    image = texture_load(file,record);
    if (!image) { return; }
    if (image->frames <= 1 || !texture_sheet(image,file,record)) { texture_pad(image); }
    /* Its square is what the card takes: the raw pixels go back to the heap (texture.h). */
    texture_drop_raw(image);
    images[slot] = image;
    w = texture_extent(image->width,image->xscale); h = texture_extent(image->height,image->yscale);
    if (on_card) { texcache_resident_add(slot,image,1,w > 0 ? (float)image->width/(float)w : 1.0f); }
    /* Every copy of the poses: the world's entities and the game's, the encounters' models, and whatever was spawned from them. */
    for (i = 0; i < world_entity_count(g_world); i++) { action_size_put((Entity *)world_entity(g_world,i),slot,w,h); }
    for (i = 0; i < g_level.scene.nentities; i++) { action_size_put((Entity *)&g_level.scene.entities[i],slot,w,h); }
    for (i = 0; i < g_encounter_art_count; i++) { action_size_put(&g_encounter_art[i].entity,slot,w,h); }
    for (i = 0; i < dungeon_count(); i++) { action_size_put(dungeon_entity(i),slot,w,h); }
}

/* A corpse that is there when the place opens has its sheet read then: it must not stand as a living creature until the camera's turn comes. */
static void action_corpse_now(Image **images, const Entity *e)
{
    int slot = e->pose[ENTITY_DEAD].slot[0];

    if (g_action_file && slot != SLOT_NONE && g_action_file[slot]) { action_sheet_make(images,slot,0); }
}

/* One step of reading action sheets (above) for the creatures within radius: a piece of the file, or one picture made and handed to the card and to the entities. 0 when none of them lacks a
 * sheet. */
static int hold_action_art_step(const Camera *cam, float radius)
{
    Entity *e;
    float dx, dz, d, best_d;
    int i, slot, best;

    if (!g_action_pending || !g_action_file || g_level.streamed) { return 0; }
    best = -1; best_d = radius*radius;
    for (i = 0; i < dungeon_count(); i++) {
        e = dungeon_entity(i);
        if (!e->live) { continue; }
        dx = e->x-cam->x; dz = e->z-cam->z; d = dx*dx+dz*dz;
        if (d >= best_d || action_slot_waiting(e) < 0) { continue; }
        best = i; best_d = d;
    }
    if (best < 0) { return 0; }
    slot = action_slot_waiting(dungeon_entity(best));
    /* The file comes a piece a frame (texture_file_step), never the whole of it in one. */
    if (texture_file_step(g_action_file[slot])) { action_sheet_make((Image **)g_level.images,slot,1); }
    return 1;
}

static int encounter_art(int kind, int archive, Entity *out, int *rate)
{
    int i;
    for (i = 0; i < g_encounter_art_count; i++) {
        if (g_encounter_art[i].kind == kind && g_encounter_art[i].archive == archive) {
            *out = g_encounter_art[i].entity; *rate = g_encounter_art[i].rate;
            return out->pose[ENTITY_WALK].w[0] != 0;
        }
    }
    return 0;
}

static void streamed_foe_release(const Entity *entity)
{
    int pose, view;

    for (pose = 0; pose < ENTITY_POSES; pose++) {
        for (view = 0; view < 5; view++) {
            if (entity->pose[pose].w[view]) { wres_release(entity->pose[pose].slot[view]); }
        }
    }
}

/* Each actor holds its pose slots until it is retired. */
static int streamed_foe_art(int kind, int archive, Entity *entity, int *rate)
{
    static const int first[ENTITY_POSES] = {0,15,5,10,20,25,0};
    int p, view, file, record, slot;
    const Image *img;
    EntityPose *pose;

    entity_init(entity); *rate = gfall_creature_rate(archive);
    for (p = 0; p < ENTITY_POSES; p++) {
        pose = &entity->pose[p]; pose->rate = p == ENTITY_IDLE ? 5 : 10;
        for (view = 0; view < (p == ENTITY_DEAD ? 1 : 5); view++) {
            file = archive; record = first[p]+view;
            if (p == ENTITY_DEAD) { foe_corpse(kind,&file,&record); }
            if (p == ENTITY_IDLE && archive == 483 && view == 1) { record = 11; }
            slot = wres_slot(file,record,WRES_SPRITE);
            if (slot < 0 || !wres_acquire(slot)) {
                wres_release(slot);
                continue;
            }
            img = wres_image(slot);
            pose->slot[view] = (df_u16)slot;
            pose->w[view] = (df_u16)texture_extent(img->width,img->xscale);
            pose->h[view] = (df_u16)texture_extent(img->height,img->yscale);
        }
    }
    if (kind == 0) { entity->pose[ENTITY_IDLE].right = 14; }
    if (kind == 18 || kind == 23) { entity->pose[ENTITY_WALK].right = 4; }
    if (entity->pose[ENTITY_WALK].w[0]) { return 1; }
    streamed_foe_release(entity);
    return 0;
}

/* Enchantment summons share a place-long cache. Random encounters use
 * the same reader but release their own references when they leave range. */
static int streamed_soul_art(int kind, Entity *entity, int *rate)
{
    EncounterArt *art;
    int archive;

    archive = 255+kind;
    if (encounter_art(kind,archive,entity,rate)) { return 1; }
    if (g_encounter_art_count >= ENCOUNTER_ART || !streamed_foe_art(kind,archive,entity,rate)) { return 0; }
    art = &g_encounter_art[g_encounter_art_count++];
    art->kind = kind; art->archive = archive; art->rate = *rate; art->entity = *entity;
    return 1;
}

static int outdoor_encounter_site(const Camera *camera, int *settlement)
{
    double wx, wz, x0, z0, x1, z1;
    int px, py, blocks, climate, type;

    wild_here(camera,&px,&py);
    stream_world(camera->x,camera->z,&wx,&wz);
    *settlement = wild_town(wx,wz,&x0,&z0,&x1,&z1,&blocks,&climate,&type) &&
                  wx >= x0 && wx < x1 && wz >= z0 && wz < z1;
    return worldmap_climate(px,py);
}

static int ench_spawn_at(int kind, int team, const float *at)
{
    Camera cam;
    SpawnSpot spot;
    Entity entity, *live;
    Body *body;
    SpawnId id;
    int rate, foe;

    /* Any kind the game knows: the classic creatures and the class enemies and the watch (the Skull of Corruption copies whoever is nearest, monster_summon_near_player(creature_list[0] mobile id)). */
    if (!g_place_open || !ENEMY_IS_KNOWN(kind)) { return 0; }
    move_camera(&cam);
    if (world_where()->where.kind == WHERE_DUNGEON) {
        return encounter_summon(&cam,kind,team);
    }
    if (g_level.streamed ? !streamed_soul_art(kind,&entity,&rate) :
        !encounter_art(kind,foe_archive(kind),&entity,&rate)) { return 0; }
    if (!entity.pose[ENTITY_WALK].w[0]) { return 0; }
    mem_zero(&spot,sizeof(spot));
    body = move_body();
    spot.x = at ? at[0] : body->feet[0]; spot.y = at ? at[1] : body->feet[1]; spot.z = at ? at[2] : body->feet[2];
    spot.inner = at ? 0 : 128; spot.outer = 512; spot.climb = 128;
    spot.height = entity.pose[ENTITY_WALK].h[0];
    if (spot.height < 24) { spot.height = 24; }
    if (spot.height > 128) { spot.height = 128; }
    spot.radius = 12; spot.flags = SPAWN_DRY;
    if (!spawn_find(&g_level.scene,&cam,&spot,&entity.x,&entity.y,&entity.z)) { return 0; }
    entity.live = 1; entity.flags |= ENT_MOVES;
    id = spawn_add(&g_level.scene,&entity,0);
    live = spawn_get(id);
    if (!live) { return 0; }
    foe = dungeon_add(live,kind,0,rate);
    if (foe < 0) { spawn_remove(id); return 0; }
    dungeon_loaded(foe);
    dungeon_set_team(foe,team);
    dungeon_wake(foe);
    return 1;
}

static int ench_spawn_creature(int kind, int team) { return ench_spawn_at(kind,team,0); }

/* transport_toggle_ship (inven.c 1582..1603): on land with a ship owned, the place and the feet are kept and the player goes aboard (region SHIP_REGION, location 1 for the small ship, 2 for the large); aboard, back to where they stood. */
static void transport_ship(void)
{
    ShipBack *back = &world_where()->ship;
    const PlaceWhere *here = &world_where()->where;
    MotionState motion;

    if (back->valid && here->kind == WHERE_WORLD && here->located && here->region == SHIP_REGION) {
        if (travel_return(&back->where,back->x,back->y,back->z,back->yaw,back->pitch)) { back->valid = 0; msg_set("You go ashore."); }
        else { msg_set("Your ship's shore is unavailable."); }
        return;
    }
    if (!bank_state()->ship) { msg_set("You have no ship."); return; }
    if (here->kind != WHERE_WORLD || !g_place_open) { msg_set("You can only board your ship from outside."); return; }
    travel_capture();
    back->where = world_where()->where;
    move_capture(&motion);
    back->x = motion.feet[0]; back->y = motion.feet[1] + (motion.mount ? WALK_EYE : motion.eye); back->z = motion.feet[2];
    back->yaw = motion.yaw; back->pitch = motion.pitch;
    if (travel_go_aboard(SHIP_REGION,bank_state()->ship == SHIP_LARGE ? 2 : 1)) { move_mount(0, 0); back->valid = 1; msg_set("You board your ship."); }
    else { msg_set("Your ship is not at anchor."); }
}

static df_u32 g_transport_items[TRANSPORT_EXIT];

static void transport_chosen(int row)
{
    if (row == TRANSPORT_BOARD_SHIP) {
        transport_ship();
    } else if (move_mount(&g_level.scene, g_transport_items[row])) {
        msg_set(row == TRANSPORT_ON_FOOT ? "You are on foot." :
                row == TRANSPORT_RIDE_HORSE ? "You mount your horse." : "You hitch up your cart.");
    } else {
        msg_set("You need clear ground to mount here.");
    }
}

void gfall_transport(void)
{
    const PlaceWhere *here = &world_where()->where;
    unsigned enabled = 0;
    int i, aboard;

    if (!g_place_open || here->kind != WHERE_WORLD) { msg_set("You cannot change transportation indoors."); return; }
    mem_zero(g_transport_items, sizeof(g_transport_items));
    aboard = world_where()->ship.valid && here->located && here->region == SHIP_REGION;
    if (!aboard) { enabled |= 1u << TRANSPORT_ON_FOOT; }
    if (aboard || bank_state()->ship) { enabled |= 1u << TRANSPORT_BOARD_SHIP; }
    for (i = 0; !aboard && i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);

        if (item->id && item->type == RECORD_ITEM && item->parent == game_state()->inventory_id &&
            item->group == ITEM_GROUP_TRANSPORT && !(item->flags & ITEM_UNPAID)) {
            if (item->index == 1) { g_transport_items[TRANSPORT_RIDE_HORSE] = item->id; }
            if (item->index == 0) { g_transport_items[TRANSPORT_RIDE_CART] = item->id; }
        }
    }
    if (g_transport_items[TRANSPORT_RIDE_HORSE]) { enabled |= 1u << TRANSPORT_RIDE_HORSE; }
    if (g_transport_items[TRANSPORT_RIDE_CART]) { enabled |= 1u << TRANSPORT_RIDE_CART; }
    possessions_transport(enabled, transport_chosen);
}

void gfall_mount_sound(int active)
{
    enum { HORSE_WALK_SOUND = 365, HORSE_TROT_SOUND = 366, CART_SOUND = 372 };
    static int handle, playing;
    float speed = active ? move_mount_speed() : 0;
    int sound = 0;

    if (speed > 2) {
        if (move_mounted() == MOUNT_CART) { sound = CART_SOUND; }
        else {
            int walk = ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, 0, 0, 0);

            sound = speed > (walk + HORSE_SPEED_ADD) * 0.75f ? HORSE_TROT_SOUND : HORSE_WALK_SOUND;
        }
    }
    if (sound != playing) { sound_stop(handle); handle = 0; playing = sound; }
    if (sound && !sound_playing(handle)) {
        handle = sound_play(sndfile_clip(sndfile_by_id((df_u32)sound)), 1, 0, SOUND_LOOP);
    }
}

/* The Wabbajack: the creature becomes another of the kind where it stands (a dungeon's; the place's art decides), and is gone itself. */
int gfall_transform(int victim, int kind)
{
    Camera cam;
    const Entity *old;
    int before, ok;

    if (!g_place_open || !ENEMY_IS_KNOWN(kind)) { return -1; }
    old = dungeon_entity(victim);
    if (!old || !old->live || old->dead) { return -1; }
    before = dungeon_max_health(victim);
    move_camera(&cam);
    dungeon_next_transformed(1);
    if (world_where()->where.kind == WHERE_DUNGEON) { ok = encounter_place_at(&cam,kind,0,old->x,old->y,old->z,ENC_AT_CLIMB); }
    else { float at[3]; at[0] = old->x; at[1] = old->y; at[2] = old->z; ok = ench_spawn_at(kind,TEAM_HOSTILE,at); }
    dungeon_next_transformed(0);
    if (!ok) { return -1; }
    dungeon_remove(victim);
    ok = dungeon_max_health(dungeon_last_added())-before;
    return ok < 0 ? -ok : ok;
}

void gfall_release_soul(int kind) { ench_spawn_creature(kind,TEAM_HOSTILE); }
int gfall_summon_ally(int kind)
{
    int ok;

    dungeon_next_summoned(1);
    ok = ench_spawn_creature(kind,TEAM_PLAYER);
    dungeon_next_summoned(0);
    return ok;
}

static int prepare_encounter_art(int kind, int archive, Image **images, df_u8 *cutout, int *slots)
{
    static const int first[ENTITY_POSES] = {0,15,5,10,20,25,0};
    EncounterArt *art;
    const Entity *existing;
    EntityPose *pose;
    Image *image;
    int i, p, view, file, record, slot;

    for (i = 0; i < g_encounter_art_count; i++) {
        if (g_encounter_art[i].kind == kind && g_encounter_art[i].archive == archive) { return 1; }
    }
    if (g_encounter_art_count == ENCOUNTER_ART) { return 0; }
    art = &g_encounter_art[g_encounter_art_count++];
    mem_zero(art,sizeof(*art)); art->kind = kind; art->archive = archive; art->rate = gfall_creature_rate(archive);
    entity_init(&art->entity);
    for (i = 0; i < world_entity_count(g_world); i++) {
        if (world_entity_kind(g_world,i,0) != kind || world_entity_archive(g_world,i) != archive) { continue; }
        existing = world_entity(g_world,i);
        for (p = 0; p < ENTITY_POSES; p++) { art->entity.pose[p] = existing->pose[p]; }
        break;
    }
    /* Reuse decoded poses without activating a distant placed creature.
     * Missing walk/idle art gets its own slots: the world's reserved slots
     * still belong to its lazy loader. Prepare everything before gfx_prepare. */
    for (p = 0; p < ENTITY_POSES; p++) {
        pose = &art->entity.pose[p]; pose->rate = p == ENTITY_IDLE ? 5 : 10;
        for (view = 0; view < (p == ENTITY_DEAD ? 1 : 5); view++) {
            if (pose->w[view]) { continue; }
            /* An action sheet a placed creature of the kind already has a slot for is read with its (hold_action_art_step), not twice. */
            if (p >= ENTITY_ATTACK && g_action_file && pose->slot[view] != SLOT_NONE && g_action_file[pose->slot[view]]) { continue; }
            file = archive; record = first[p]+view;
            if (p == ENTITY_DEAD) { foe_corpse(kind,&file,&record); }
            if (p == ENTITY_IDLE && archive == 483 && view == 1) { record = 11; }
            image = texture_load(file,record);
            if (!image) { continue; }
            if (image->frames <= 1 || !texture_sheet(image,file,record)) { texture_pad(image); }
            texture_drop_raw(image);
            slot = (*slots)++; images[slot] = image; cutout[slot] = 1;
            pose->slot[view] = (df_u16)slot;
            pose->w[view] = (df_u16)texture_extent(image->width,image->xscale);
            pose->h[view] = (df_u16)texture_extent(image->height,image->yscale);
        }
    }
    if (kind == 0) { art->entity.pose[ENTITY_IDLE].right = 14; }
    if (kind == 18 || kind == 23) { art->entity.pose[ENTITY_WALK].right = 4; }
    return art->entity.pose[ENTITY_WALK].w[0] > 0;
}

/* Kept dungeon souls use encounter art. Prime it from bound items and from
 * captured souls the player can bind at this place, within the encounter budget. */
static void prepare_soul_art(Image **images, df_u8 *cutout, int *slots)
{
    const ObjectInfo *item;
    int i, k, type, kind, skull;

    skull = 0;

    for (i = 0; i < object_span() && g_encounter_art_count < ENCOUNTER_ART; i++) {
        item = object_row(i);
        if (!item->id) { continue; }
        if (item->parent == game_state()->inventory_id) {
            if (magic_artifact_power(item->id) == 4) { prepare_encounter_art(27,282,images,cutout,slots); }
            if (magic_artifact_power(item->id) == 8) { skull = 1; }
        }
        if (item->type == RECORD_SOUL && item->index >= 0 && item->index < 43) {
            prepare_encounter_art(item->index,255+item->index,images,cutout,slots);
        }
        for (k = 0; g_encounter_art_count < ENCOUNTER_ART && item_enchantment(item->id,k,&type,&kind); k++) {
            if (type == 15 && kind >= 0 && kind < 43) { prepare_encounter_art(kind,255+kind,images,cutout,slots); }
        }
    }
    if (skull) {
        for (i = 0; i < world_entity_count(g_world) && g_encounter_art_count < ENCOUNTER_ART; i++) {
            kind = world_entity_kind(g_world,i,0);
            if (kind >= 0 && kind < 43) { prepare_encounter_art(kind,255+kind,images,cutout,slots); }
        }
    }
}

static int hold_encounter_art(Image **images, df_u8 *cutout, int *slots)
{
    const PlaceWhere *where = &world_where()->where;
    EncounterState *state;
    int i, s, f, kind, archive, variants, index, block, record;

    g_encounter_art_count = 0; state = encounter_state();
    if (where->kind == WHERE_DUNGEON) {
        for (i = 0; i < 6; i++) {
            kind = state->choices[i]; archive = foe_archive(kind);
            variants = kind >= 128 && kind < 146 ? 2 : 1;
            if (!prepare_encounter_art(kind,archive,images,cutout,slots)) { return 0; }
            if (variants == 2 && !prepare_encounter_art(kind,archive+1,images,cutout,slots)) { return 0; }
        }
    }
    /* The creatures of earlier visits and saves are kept rows (made 2) of this place: their art, by the kind and archive their owner says (encounter.c). */
    for (i = 0; i < keep_count(); i++) {
        const Keep *row;

        row = keep_at(i);
        if (row && row->made == 2 && row->key.place == state->place && (row->key.thing & 0x80000000u)) {
            int kept_kind = (int)(row->owner & 255u), kept_archive = (int)((row->owner >> 8) & 4095u), k;

            if (!prepare_encounter_art(kept_kind,kept_archive,images,cutout,slots)) { return 0; }
            /* It may lie dead where it was left: its corpse is read with the place, as a placed creature's is. */
            for (k = 0; k < g_encounter_art_count; k++) {
                if (g_encounter_art[k].kind == kept_kind && g_encounter_art[k].archive == kept_archive) { action_corpse_now(images,&g_encounter_art[k].entity); }
            }
        }
    }
    if (where->kind == WHERE_INSIDE || where->kind == WHERE_DUNGEON) {
        index = gfall_quest_outside();
        block = where->kind == WHERE_INSIDE ? where->block : -1;
        record = where->kind == WHERE_INSIDE ? where->record : -1;
        for (s = 0; s < quest_count(); s++) {
            const QuestState *q = quest_at(s);

            if (!q) { continue; }
            for (f = 0; f < q->qbn.n_foe; f++) {
                if (!quest_foe_at_site(q, f, where->region, index, block, record)) { continue; }
                kind = q->qbn.foe[f].type; archive = foe_archive(kind);
                if (prepare_encounter_art(kind,archive,images,cutout,slots) && kind >= 128 && kind < 146) {
                    prepare_encounter_art(kind,archive+1,images,cutout,slots);
                }
            }
        }
    }
    prepare_soul_art(images,cutout,slots);
    g_original_entities = g_level.scene.nentities;
    g_game_entities = (Entity *)mem_alloc((g_original_entities+g_encounter_art_count+1)*sizeof(Entity));
    if (!g_game_entities) { return 0; }
    mem_copy(g_game_entities,g_level.scene.entities,g_original_entities*sizeof(Entity));
    /* Invisible reference entities let the generic renderer budget the art
     * for future spawns as creature resources, rather than shrinking walls. */
    for (i = 0; i < g_encounter_art_count; i++) { g_game_entities[g_original_entities+i] = g_encounter_art[i].entity; }
    g_level.scene.entities = g_game_entities;
    g_level.scene.nentities = g_original_entities+g_encounter_art_count;
    dungeon_rebind(g_game_entities,g_original_entities);
    mem_copy(images,g_world_images,g_world_image_count*sizeof(Image *));
    return 1;
}

/* Future missile pictures are budgeted as entity art at place opening. */
static int hold_magic_art(Image **images, df_u8 *cutout, int *slots)
{
    int element, pose, slot, ids[5][2];
    Image *image;
    Entity *reference;
    reference = &g_game_entities[g_level.scene.nentities++]; entity_init(reference);
    for (element = 0; element < 5; element++) {
        for (pose = 0; pose < 2; pose++) {
            image = texture_load(375+element,pose); if (!image) { return 0; }
            if (image->frames <= 1 || !texture_sheet(image,375+element,pose)) { texture_pad(image); }
            slot = (*slots)++; images[slot] = image; cutout[slot] = 1; ids[element][pose] = slot;
            reference->pose[pose].slot[element] = (df_u16)slot;
            reference->pose[pose].w[element] = reference->pose[pose].h[element] = 64;
        }
    }
    image = texture_load(210,3); if (!image) { return 0; }
    if (image->frames <= 1 || !texture_sheet(image,210,3)) { texture_pad(image); }
    slot = (*slots)++; images[slot] = image; cutout[slot] = 1;
    reference->pose[2].slot[0] = (df_u16)slot; reference->pose[2].w[0] = reference->pose[2].h[0] = 64;
    magic_light_sprite(slot,texture_extent(image->width,image->xscale),texture_extent(image->height,image->yscale));
    magic_slots(ids); return 1;
}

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
#define HOLD_CORPSE_RISE 12
#define HOLD_CORPSE_W 64
#define HOLD_CORPSE_H 32
#define HOLD_PILE_ARCHIVE RDB_TREASURE_ARCHIVE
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
        g_level.scene.sprites = new_flats;
        g_level.scene.usables = new_usables;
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
#define HOLD_PILE_FLOOR_UP 16.0f
#define HOLD_PILE_FLOOR_DOWN 256.0f
static df_u32 g_pile_floor_id[HOLD_PILE_FLOORS];
static float g_pile_floor_y[HOLD_PILE_FLOORS];
static int g_pile_floors, g_pile_floor_next;

static float hold_pile_floor(df_u32 id, float x, float y, float z)
{
    float floor;
    int i;

    for (i = 0; i < g_pile_floors; i++) { if (g_pile_floor_id[i] == id) { return g_pile_floor_y[i]; } }
    if (!collide_floor_at(&g_level.scene,x,z,y+HOLD_PILE_FLOOR_UP,y-HOLD_PILE_FLOOR_DOWN,&floor)) { floor = y; }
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
    image = g_level.images[slot];
    w = image ? (float)texture_extent(image->width,image->xscale) : HOLD_PILE_SIDE;
    h = image ? (float)texture_extent(image->height,image->yscale) : HOLD_PILE_SIDE;
    y = hold_pile_floor(container->id,container->x,container->y,container->z)+h*0.5f;
    changed = n >= g_level.scene.nsprites || flat->x != container->x || flat->y != y || flat->z != container->z || flat->w != w || flat->h != h ||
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
static void hold_dropped_piles(void)
{
    const ObjectInfo *container;
    int i, n, uses, changed;
    if (!g_world || !g_hold_flats || g_hold_pile_serial == game_state()->event_serial) { return; }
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
            if (!(g_hold_box[i].thing & GROUND_KEY_BIT) || !g_hold_box[i].items) { continue; }
            if (n == g_hold_flat_limit+g_hold_pile_capacity && !hold_pile_reserve(n,uses)) { break; }
            container = object_at(g_hold_box[i].id);
            changed |= hold_pile_put(n,uses++,container);
            n++;
        }
    } else {
        for (i = 0; i < object_span() && g_hold_pile_slot >= 0; i++) {
            container = object_row(i);
            if (!container->id || container->type != RECORD_CONTAINER || container->parent != WORLD_ROOT ||
                container->place_key != object_at(WORLD_ROOT)->place_key || !(container->thing_key & GROUND_KEY_BIT) ||
                !inventory_rows(container->id,-1,0,0)) { continue; }
            if (n == g_hold_flat_limit+g_hold_pile_capacity && !hold_pile_reserve(n,uses)) { break; }
            changed |= hold_pile_put(n,uses++,container);
            n++;
        }
    }
    if (changed || n != g_level.scene.nsprites || uses != g_level.scene.nusables) { g_level.scene.version++; }
    g_level.scene.nsprites = n; g_level.scene.nusables = uses;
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

static int hold_treasures(void)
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
    hold = g_place_data;
    object_edit(WORLD_ROOT)->place_key = travel_place_key();
    if (world_where()->where.kind == WHERE_DUNGEON) {
        encounter_prepare(object_at(WORLD_ROOT)->place_key,hold.dungeon_type);
    } else {
        encounter_state()->place = object_at(WORLD_ROOT)->place_key;
    }
    g_hold_loot_table = dungeon_loot_kind(hold.dungeon_type);
    g_hold_flat_limit = g_level.scene.nsprites + HOLD_TREASURES;
    g_hold_use_limit = g_level.scene.nusables + g_hold_flat_limit + FOES;
    g_hold_pile_heap = mem_heap_new();
    if (!g_hold_pile_heap || !hold_pile_reserve(0,0)) { return 0; }
    images_max = g_level.nimages + g_level.scene.nentities*21 + HOLD_EXTRA_IMAGES;
    images = (Image **)mem_alloc(images_max*sizeof(Image *));
    cutout = (df_u8 *)mem_alloc(images_max);
    glass = (df_u8 *)mem_alloc(images_max);
    g_action_file = (df_u16 *)mem_alloc(images_max*sizeof(df_u16));
    g_action_record = (df_u16 *)mem_alloc(images_max*sizeof(df_u16));
    if (!g_hold_flats || !g_hold_usables || !images || !cutout || !glass || !g_action_file || !g_action_record) { return 0; }
    mem_zero(images,images_max*sizeof(Image *));
    mem_zero(g_action_file,images_max*sizeof(df_u16)); mem_zero(g_action_record,images_max*sizeof(df_u16));
    count = g_level.scene.nsprites; uses = g_level.scene.nusables;
    mem_copy(g_hold_flats,g_level.scene.sprites,count*sizeof(Flat));
    mem_copy(g_hold_usables,g_level.scene.usables,uses*sizeof(Usable));
    mem_copy(images,g_level.images,g_level.nimages*sizeof(Image *));
    mem_copy(cutout,g_level.cutout,g_level.nimages);
    mem_zero(glass,images_max);
    if (g_level.glass) { mem_copy(glass,g_level.glass,g_level.nimages); }
    g_hold_pile_slot = -1; g_hold_pile_bytes = 0;
    for (k = 0; k < TREASURE_ICONS; k++) { g_hold_pile_slots[k] = -1; }
    for (i = 0; i < count; i++) {
        if (g_hold_flats[i].file != HOLD_PILE_ARCHIVE) { continue; }
        treasure_usable(&g_hold_usables[uses++],&g_hold_flats[i],i,0x100000u+i,g_hold_loot_table);
        /* A treasure picture the place's own heaps already show is used from there. */
        for (k = 0; k < TREASURE_ICONS; k++) { if (g_hold_flats[i].image == treasure_icon(k)) { g_hold_pile_slots[k] = g_hold_flats[i].slot; } }
    }
    g_hold_pile_slot = g_hold_pile_slots[0];
    g_world_images = g_level.images;
    g_world_image_count = g_level.nimages;
    slot = g_level.nimages;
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
    collide_use(&g_level.scene);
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
                if (collide_floor_at(&g_level.scene,flat->x,flat->z,flat->y+16,flat->y-2048,&floor)) {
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
        if (pile->id && pile->type == RECORD_CONTAINER && pile->parent == WORLD_ROOT && pile->place_key == object_at(WORLD_ROOT)->place_key && (pile->thing_key & GROUND_KEY_BIT) &&
            inventory_rows(pile->id,-1,0,0)) {
            hold_pile_picture(images,cutout,&slot,ground_picture(pile));
        }
    }
    /* What a new pile here may be given: the spares' and markers' pictures only, not one read just for a pile lying here. That set is the same while the place keeps its epoch, so a
     * pile made here always finds its own picture again and never changes its look; the walk above is then only a safety net (a pile from before this rule, or from another game's set). */
    ground_pictures(g_hold_pile_base);
    g_pile_floors = g_pile_floor_next = 0;
    g_level.images = images; g_level.cutout = cutout; g_level.glass = glass; g_level.nimages = slot;
    g_level.scene.sprites = g_hold_flats; g_level.scene.usables = g_hold_usables;
    /* Appended sprites have no block spans: use the engine's whole-list path. */
    g_level.scene.sprite_spans = 0;
    g_hold_flat_base = count; g_hold_use_base = uses;
    g_hold_pile_serial = game_state()->event_serial-1;
    hold_dropped_piles();
    return 1;
}

static int hold_actions(void)
{
    static ActionInfo actions[ACTIONS];
    static int next[ACTIONS];
    const ModelAct *raw;
    ActionInfo *out;
    int i, j, count, block;

    count = 0;
    for (i = 0; i < world_model_count(g_world); i++) {
        raw = world_model_action(g_world,i,&block);
        if (!raw || !raw->flags) { continue; }
        if (count == ACTIONS) { gfall_error("Too many dungeon actions"); return 0; }
        out = &actions[count]; mem_zero(out,sizeof(*out));
        out->model = i; out->mover = out->next = -1;
        out->key.place = object_at(WORLD_ROOT)->place_key;
        out->key.thing = ((df_u32)block << 24) | raw->pos;
        out->trigger = raw->trigger & 15; out->kind = raw->flags;
        out->axis = raw->axis; out->duration = raw->duration;
        out->magnitude = raw->magnitude; out->sound = raw->sound;
        next[count++] = raw->next;
        for (j = 0; j < g_level.scene.nmovers; j++) {
            if (g_level.scene.movers[j].model == i) { out->mover = j; out->key = g_level.scene.movers[j].key; break; }
        }
    }
    for (i = 0; i < count; i++) {
        if (next[i] < 0) { continue; }
        for (j = 0; j < count; j++) {
            if ((actions[i].key.thing >> 24) == (actions[j].key.thing >> 24) &&
                (actions[j].key.thing & 0xffffffu) == (df_u32)next[i]) { actions[i].next = j; break; }
        }
    }
    return actions_open(&g_level.scene,actions,count);
}

int seam_open_place(int restoring, int changing, float *x, float *y, float *z)
{
    float sx;
    float sy;
    float sz;
    float yaw;
    float pitch;

    gfall_screen_enter_world();
    /* A session begins (a new game or a load): what the app's modules remember by object id is the game played before's. It is let go before the old place closes, since closing acts
     * on those ids and the objects under them are already the new game's. */
    if (!changing) { gfall_people_session(); gfall_building_session(restoring); }
    if (changing && g_place_open) {
        Camera from;
        place_leave(object_at(WORLD_ROOT)->place_key);
        move_camera(&from); travel_came_from(&from);
        if (!seam_capture_world()) { gfall_error(state_error()); return 0; }
        mem_zero(magic_state()->missile,sizeof(magic_state()->missile));
    }
    seam_close_hold();
    if (!state_restore_world()) {
        gfall_error("No memory for the saved place");
        return 0;
    }
    /* The borrowed builder suppresses dead mobiles. GFALL keeps their bodies
     * drawable, so restore entity state after it has built every sprite slot. */
    {
        int i;
        g_entity_keep_count = 0;
        if (keep_count() > g_entity_keep_cap) {
            /* Doubled in a heap of its own, the old rows given back. It was made again from the kept heap at its exact size at every new high of the keep, each older one left behind for
             * good: a leak that grew with every place visited (a sweep of a thousand dungeons on the host reached 2.7 GB). */
            MemHeap *was;
            Keep *rows;
            int cap = g_entity_keep_cap ? g_entity_keep_cap : ENTITY_KEEPS_FIRST;

            while (cap < keep_count()) { cap *= 2; }
            if (!g_entity_keep_heap) { g_entity_keep_heap = mem_heap_new(); }
            rows = 0;
            if (g_entity_keep_heap) {
                was = mem_heap_use(g_entity_keep_heap);
                rows = (Keep *)mem_alloc((df_u32)cap * (df_u32)sizeof(Keep));
                mem_heap_use(was);
            }
            if (rows) {
                if (g_entity_keeps) { mem_heap_free(g_entity_keep_heap, g_entity_keeps); }
                g_entity_keeps = rows; g_entity_keep_cap = cap;
            }
        }
        /* With no room for them all (memory out), none is lifted: the rows stay in the keep. */
        for (i = keep_count()-1; g_entity_keeps && g_entity_keep_cap >= keep_count() && i >= 0; i--) {
            if (keep_at(i)->kind == KEEP_ENTITY) {
                g_entity_keeps[g_entity_keep_count] = *keep_at(i);
                keep_forget(g_entity_keeps[g_entity_keep_count++].key);
            }
        }
    }
    if (restoring) {
        TravelWhere where;
        const PlaceWhere *saved;
        int origin[2];
        float feet[3];
        g_saved_where = world_where()->where; saved = &g_saved_where; mem_zero(&where,sizeof(where));
        where.kind = saved->kind; where.located = saved->located; where.region = saved->region; where.index = saved->index;
        where.block = saved->block; where.record = saved->record; where.has_back = saved->has_back;
        where.back_x = saved->back_x; where.back_z = saved->back_z; where.back_yaw = saved->back_yaw*(DF_TAU/2048);
        origin[0] = saved->origin_x; origin[1] = saved->origin_z;
        feet[0] = game_state()->x; feet[1] = game_state()->eye_y-WALK_EYE; feet[2] = game_state()->z;
        travel_from_save(&where,feet,origin,game_state()->yaw*(DF_TAU/2048),game_state()->pitch*(DF_TAU/2048));
    } else if (!changing) { travel_start_game(); }
    travel_set_dungeon_streaming(0);
    /* A place loaded whole kept every TEXTURE file it read until it closed; under this cap the files sit in the texture cache's own heap, the least recently read given back first, and the
     * place keeps only its decoded pictures. The streamed world sets its own cap as it opens (wild.c). */
    if (!travel_next_is_world()) { texture_cache_limit(HOLD_TEXTURE_FILE_BYTES); }
    g_place_open = travel_open(&g_level,1);
    g_world = travel_whole_world();
    {
        int i;
        for (i = 0; i < g_entity_keep_count; i++) { keep_put(&g_entity_keeps[i]); }
    }
    if (!g_place_open) { gfall_error(travel_error()); return 0; }
    world_restore(); travel_capture();
    if (!g_world) {
        if (x) { *x = 0; } if (y) { *y = WALK_EYE; } if (z) { *z = 0; }
        actions_open(&g_level.scene,0,0);
        return 1;
    }
    g_place_data = *travel_place_data();
    keep_restore(&g_level.scene,0,0,(Entity *)g_level.scene.entities,g_level.scene.nentities,0,0,0);
    {
        int kind[FOES], passive[FOES], rates[FOES], i;
        for (i = 0; i < g_level.scene.nentities && i < FOES; i++) {
            kind[i] = world_entity_kind(g_world,i,&passive[i]);
            rates[i] = gfall_creature_rate(world_entity_archive(g_world,i));
        }
        dungeon_open(&g_level.scene,kind,passive,rates);
        for (i = 0; i < g_level.scene.nentities && i < FOES; i++) {
            if (kind[i] >= 128 && kind[i] < 146) {
                dungeon_variant(i,world_entity_archive(g_world,i)-432);
            }
        }
    }
    if (!hold_treasures()) { gfall_error("Cannot build the Hold treasure containers"); return 0; }
    if (!hold_actions()) { return 0; }
    if (!encounter_open(&g_level.scene,encounter_art,world_where()->where.kind == WHERE_DUNGEON)) {
        gfall_error("Cannot restore encounters"); return 0;
    }
    /* A dungeon loaded: the foes of the quests placed in it are made (func_0004C759 links them as a location loads). */
    if (world_where()->where.kind == WHERE_DUNGEON) { quest_location_loaded(world_where()->where.region, gfall_quest_outside()); }
    world_start(g_world, &sx, &sy, &sz, &yaw, &pitch);
    if (!restoring && !changing && world_where()->where.kind == WHERE_DUNGEON) { marker6(&sx,&sy,&sz); }
    if (x) {
        *x = sx;
    }
    if (y) {
        *y = sy;
    }
    if (z) {
        *z = sz;
    }
    return 1;
}

int seam_open_hold(float *x, float *y, float *z) { return seam_open_place(0,0,x,y,z); }

/* holiday_announce (tamriel.c): a settlement's full TEXT.RSC entry in a parchment. */
static void announce_holiday(const WorldState *world)
{
    static const char *const types[] = {
        "Town", "Village", "Community", "Farm", "Dungeon Entrance",
        "Temple", "Tavern", "Castle", "Manor", "Shrine"
    };
    const Faction *province, *ruler;
    Words words = {0};
    char text[1024];
    int holiday, kind;

    holiday = holiday_today(game_state()->minutes, world->where.region);
    if (!holiday) { return; }
    kind = worldmap_location_type(world->px, world->py);
    if (kind < 0 || kind == WORLDMAP_DUNGEON_LABYRINTH || kind >= (int)(sizeof(types) / sizeof(types[0]))) { return; }

    province = faction_province_of(world->where.region);
    ruler = province && !province->ruler ? faction_find(province->parent) : province;
    words.region = province ? province->name : "";
    words.city = worldmap_location_name(worldmap_location_id(world->px, world->py));
    words.location_type = types[kind];
    words.ruler_title = name_ruler_title(ruler ? ruler->ruler : 0);
    words_use(&words);
    words_expand(words_state(TEXT_HOLIDAY_FIRST + holiday), text, sizeof(text));
    words_use(0);
    possessions_message(text, 0);
}

int seam_land(Camera *camera, int restoring, int changing)
{
    TravelPose at;
    MotionState motion;
    int ox, oz, sx, sz;

    /* gfx_prepare has now opened the streamed texture cache for these uploads. */
    if (!g_world && !seam_world_art()) {
        gfall_error("Cannot prepare world gameplay pictures");
        return 0;
    }
    travel_land(&g_level,camera,WALK_EYE,&at);
    if (restoring && world_where()->where.kind == WHERE_WORLD) {
        stream_origin(&ox,&oz);
        magic_shift((ox-g_saved_where.origin_x)*STREAM_CHUNK,(oz-g_saved_where.origin_z)*STREAM_CHUNK);
    }
    if (!restoring && !changing && g_world && world_where()->where.kind == WHERE_DUNGEON) { marker6(&at.x,&at.y,&at.z); }
    if (!(restoring && game_state()->motion_valid)) {
        /* A start marker is where the original's eye stood, some 46 units over the floor; our eye is WALK_EYE over the feet, so the feet came out up to 36 units under the floor: the body
         * was caught there, low and not on the ground (no rest, no jump), until the first step lifted it out. That was the arrival in 126 of the 4,232 dungeons (a sweep of them all,
         * 2026-11-29). The feet go on the floor that lies between the marker and where they would have been. */
        float feet = at.y-WALK_EYE, floor;

        if (collide_floor_at(&g_level.scene,at.x,at.z,at.y,feet-WALK_STEP,&floor) && floor > feet) { at.y = floor+WALK_EYE; }
    }
    if (restoring && game_state()->motion_valid) {
        motion = game_state()->motion; stream_origin(&ox,&oz);
        sx = g_saved_where.origin_x-ox; sz = g_saved_where.origin_z-oz;
        if (world_where()->where.kind == WHERE_WORLD) {
            motion.feet[0] += sx*STREAM_CHUNK; motion.safe[0] += sx*STREAM_CHUNK;
            motion.feet[2] += sz*STREAM_CHUNK; motion.safe[2] += sz*STREAM_CHUNK;
        }
        move_restore(&motion);
    } else {
        move_init(); move_place(at.x,at.y,at.z,df_iround(at.yaw*2048/DF_TAU));
        move_capture(&motion); motion.pitch = df_iround(at.pitch*2048/DF_TAU); move_restore(&motion);
    }
    move_camera(camera);
    state_pose(camera->x,move_body()->feet[1]+move_body()->eye_now,camera->z,motion.yaw,motion.pitch);
    travel_capture();
    {
        const char *said;
        said = travel_said(); if (said) { msg_set(said); }
    }
    /* Intentional departure from FALL.EXE: show the building's name on entry.
     * The original shows the name when the player inspects the building from outside. */
    if (world_where()->where.kind == WHERE_INSIDE) {
        quest_location_loaded(world_where()->where.region, world_where()->where.index);
        gfall_building_visit(&world_where()->where);
        gfall_building_entered(&world_where()->where, restoring);
        gfall_building_frame();
    }
    if (changing && !restoring && travel_entered_building()) {
        gfall_building_announce(&world_where()->where);
    }
    /* arrival_room_messages (support.c 1135..1160) also reminds the player about rented rooms. */
    if (changing && world_where()->where.kind == WHERE_WORLD && world_where()->where.located && !travel_entered_building()) {
        announce_holiday(world_where());
        gfall_building_room_lines(&world_where()->where);
    }
    return 1;
}

void seam_close_hold(void)
{
    float x, y, z, yaw;

    if (!g_place_open) { return; }
    gfall_building_left();
    gfall_shelves_left();
    maps_close();
    ground_close();
    magic_lighting(0);
    magic_close();
    encounter_close(); g_game_entities = 0; g_original_entities = g_encounter_art_count = 0;
    g_action_file = g_action_record = 0; g_action_pending = 0;
    actions_close();
    /* No queued arrival may carry a position into a newly loaded place. */
    interact_teleport(&x,&y,&z,&yaw);
    interact_set_body(0);
    dungeon_close();
    g_arrow_mesh = 0;
    weapon_cancel();
    gfall_screen_leave_world();
    sound_stop_all();
    texture_cache_clear();
    g_world = 0; g_place_open = 0;
    g_hold_flats = 0; g_hold_usables = 0;
    if (g_hold_pile_heap) { mem_heap_delete(g_hold_pile_heap); g_hold_pile_heap = 0; }
    g_hold_pile_capacity = 0;
    travel_drop();
    mem_zero(&g_level, sizeof(g_level));
}

int seam_capture_world(void)
{
    if (!g_place_open) { return 0; }
    world_capture();
    actions_capture();
    encounter_capture();
    travel_keep_now();
    keep_save(&g_level.scene,0,g_level.scene.nmovers,g_level.scene.entities,g_level.scene.nentities,0,0,0);
    return state_capture_world();
}

void seam_creatures(const Camera *cam)
{
    ground_frame(cam);
    hold_arrows();
    if (!g_world) {
        return;
    }
    hold_dropped_piles();
    magic_lighting((character_state()->conditions & 16) != 0);
    /* The world's walk and idle sheets first; a frame it reads none for, the action sheets get their step. */
    if (!world_creatures_step(g_world, cam, HOLD_ART_RADIUS, HOLD_ART_BUDGET_MS)) { hold_action_art_step(cam, HOLD_ART_RADIUS); }
    {
        const Entity *loaded;
        Entity *game;
        int i;
        for (i = 0; g_game_entities && i < g_original_entities; i++) {
            loaded = world_entity(g_world,i); game = &g_game_entities[i];
            if (!game->live && loaded->live) {
                game->pose[ENTITY_WALK] = loaded->pose[ENTITY_WALK]; game->pose[ENTITY_IDLE] = loaded->pose[ENTITY_IDLE];
                game->y = loaded->y; game->live = 1;
            }
        }
    }
    {
        int i;
        for (i = 0; i < dungeon_count(); i++) {
            if ((i < g_original_entities ? dungeon_loaded_marker(i) : dungeon_loaded(i)) && dungeon_entity(i)->dead) { g_hold_pile_serial--; }
        }
    }
    hold_dropped_piles();
    /* The world fills reserved creature picture slots as they stream in. */
    if (g_world_images) { mem_copy((void *)g_level.images,g_world_images,g_world_image_count*sizeof(Image *)); }
}

/*
 * Before a place's first frame, under the loading screen (main.c, enter_place): what play would otherwise do in its first seconds, a frame at a time and felt as hitching. The quests run once
 * (a new game's first quest is read from its files then), every creature within HOLD_ART_RADIUS has its walk and idle sheets read and stands in the place, and those within
 * HOLD_PRIME_RADIUS, the ones that can reach the player first, have their action sheets too. The rest are read as play goes (seam_creatures) and while a page or a message is up
 * (seam_idle_load).
 */
/* A bound on the steps of that reading: far more than the pictures a radius holds, there for a file that never comes whole. */
#define HOLD_PRIME_STEPS 8192
void seam_prime(const Camera *cam)
{
    int step;

    quest_run();
    if (!g_world || g_level.streamed) { return; }
    world_creatures_step(g_world, cam, HOLD_ART_RADIUS, 0.0f);
    seam_creatures(cam);
    for (step = 0; step < HOLD_PRIME_STEPS && hold_action_art_step(cam, HOLD_PRIME_RADIUS); step++) { }
}

/* A page or a message is up and the world stands still: the time goes to reading creature pictures, so they are in when play goes on. */
void seam_idle_load(const Camera *cam)
{
    if (!g_world || g_level.streamed) { return; }
    if (!world_creatures_step(g_world, cam, HOLD_ART_RADIUS, HOLD_ART_BUDGET_MS)) { hold_action_art_step(cam, HOLD_ART_RADIUS); }
}

Level *seam_level(void)
{
    return g_place_open ? &g_level : 0;
}

/* The original moving Light spell is a candle ahead of the player.
 * The current static-decal renderer uses an ambient lift for its light. */
static void magic_lighting(int enabled)
{
    static int active, base, applied;
    int current;
    current = light_ambient();
    if (active && current != applied) { base = current; }
    if (enabled) {
        if (!active) { base = current; }
        applied = base+64; if (applied > 255) { applied = 255; }
        light_set_ambient(applied); active = 1;
    } else if (active) { light_set_ambient(base); active = 0; }
}

/* The paint rule for the arrow's faces: each shows the archive it names. */
static int arrow_same_archive(void *user, int archive, int record) { (void)user; (void)record; return archive; }

/* The arrow's mesh in a streamed place: loaded into the place's heap, its faces given the stream's pictures (held for the place's life, so the draw may note them), and the scene's own models put on. */
static void stream_arrow_model(void)
{
    Bsa *archive;
    const BsaRec *record;
    const df_u8 *bytes;
    int k;

    g_arrow_mesh = 0;
    archive = bsa_open("ARCH3D.BSA");
    if (!archive) { return; }
    record = bsa_find_id(archive,99800);
    bytes = record ? bsa_read_scratch(archive,record,BSA_SCRATCH_MODEL) : 0;
    if (bytes) { g_arrow_mesh = arch3d_load(bytes,record->size,99800); }
    bsa_close(archive);
    if (!g_arrow_mesh) { return; }
    wres_paint_by(g_arrow_mesh,arrow_same_archive,0);
    for (k = 0; k < g_arrow_mesh->nslot_keys; k++) { wres_acquire(g_arrow_mesh->slot_keys[k]); }
    g_level.scene.extra_models = g_arrow_inst; g_level.scene.nextra_models = ARROWS;
}

static int seam_world_art(void)
{
    static const EncounterOutdoors outdoors = { outdoor_encounter_site, streamed_foe_art, streamed_foe_release };
    int element, frame, slots[5][2], slot;
    const Image *image;
    for (element = 0; element < 5; element++) {
        for (frame = 0; frame < 2; frame++) {
            slot = wres_slot(375+element,frame,WRES_SPRITE);
            if (slot < 0 || !wres_acquire(slot)) { return 0; }
            slots[element][frame] = slot;
        }
    }
    magic_slots(slots); slot = wres_slot(210,3,WRES_SPRITE);
    if (slot < 0 || !wres_acquire(slot)) { return 0; }
    image = wres_image(slot);
    magic_light_sprite(slot,texture_extent(image->width,image->xscale),texture_extent(image->height,image->yscale));
    {
        /* A slot for each treasure picture: a pile on the ground shows the one it was given when it was dropped. The first must be had; another that cannot be is shown as the first. */
        int piles[TREASURE_ICONS], wide[TREASURE_ICONS], high[TREASURE_ICONS], k;

        for (k = 0; k < TREASURE_ICONS; k++) {
            piles[k] = wres_slot(HOLD_PILE_ARCHIVE,treasure_icon(k),WRES_SPRITE);
            if (piles[k] >= 0 && !wres_acquire(piles[k])) { piles[k] = -1; }
            wide[k] = high[k] = 0;
            if (piles[k] >= 0) {
                image = wres_image(piles[k]);
                wide[k] = texture_extent(image->width,image->xscale); high[k] = texture_extent(image->height,image->yscale);
            }
        }
        if (piles[0] < 0) { return 0; }
        ground_open(&g_level.scene,piles,wide,high);
    }
    object_edit(WORLD_ROOT)->place_key = GROUND_KEY_BIT;
    gfall_street_open();
    dungeon_open_street(&g_level.scene); dungeon_blood(-1,-1);
    encounter_open_outdoors(&g_level.scene,&outdoors);
    stream_arrow_model();
    return 1;
}
int seam_next_world(void) { return travel_next_is_world(); }
void seam_world_step(Camera *camera, float seconds)
{
    float dx, dz;

    gfall_people_set_camera(camera);
    gfall_street_tick(seconds);
    gfall_building_frame();
    if (!g_place_open || !g_level.streamed) { return; }
    travel_update(camera,1,2,seconds,&dx,&dz);
    if (dx || dz) {
        move_shift(dx,dz); dungeon_shift(dx,dz);
        magic_shift(dx,dz);
    }
    travel_capture();
}
int seam_world_needs_reload(void) { return g_place_open && travel_must_reload(); }
void seam_world_reload(Camera *camera) { if (seam_world_needs_reload()) { travel_reload(camera); } }
