#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/magic/magic.h"
#include "engine/gfx/texcache.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/quests/quest.h"

#include "engine/assets/vfs.h"
#include "engine/core/mem.h"

#include "game/dagger/play/magic/magicitem.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/places/wres.h"

#include "../seam.h"
#include "world.h"
#include "internal.h"
#include "../quests/hooks.h"
/*
 * The pictures of a place's creatures (apps/gfall/world; split from world.c on 2026-11-29). A place loaded whole has its placed creatures' walk and idle sheets from the world itself
 * (places/world.c); here are the rest: their action sheets, read as a creature comes near (hold_action_art_step), the art of what may be spawned in the place (random encounters, quest
 * foes, souls and summons: hold_encounter_art), the missiles' pictures (hold_magic_art), and the streamed world's own way to a creature's pictures (hold_streamed_foe_art). Budgets and the
 * order of reading are docs/entities.md's.
 */
typedef struct EncounterArt { int kind, archive, rate; Entity entity; } EncounterArt;
static EncounterArt g_encounter_art[ENCOUNTER_ART];
static int g_encounter_art_count, g_original_entities;
static Entity *g_game_entities;
/* The world's own image list, as it was before the game's pictures were added to it: its creature slots fill as they are read, and are copied over again (hold_art_images). */
static Image *const *g_world_images;
static int g_world_image_count;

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

int seam_creature_archive(int index) { return world_entity_archive(hold_world,index); }

/*
 * A placed creature's action sheets (attack, hurt, cast and shoot in five views, and the corpse: up to HOLD_ACTION_SHEETS a kind) are not read at the door. Every kind's at once were most of a
 * castle's memory: Castle Daggerfall had 343 of them, some 15 MB of its 40, and the whole TEXTURE files they came from besides. Their slots are reserved in the poses with no size, so the engine
 * shows the walking or standing pose for an act until its sheet is there (entity_pose), and each slot's file and record wait in g_action_file and g_action_record (file 0: nothing waits).
 * hold_action_art_step reads one a frame for the creature nearest the camera that lacks any, within HOLD_ART_RADIUS, the attack first and the corpse next. The picture goes on the card by
 * distance (texcache_resident_add, as the world's own walk and idle sheets do) and its size into every entity that shows that slot. A sheet read stays until the place closes, so the place's
 * memory follows the kinds met, not the kinds it holds.
 */
#define HOLD_ACTION_POSES 5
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

void hold_creature_art(Image **images, df_u8 *cutout, int *slots)
{
    Entity *e;
    EntityPose *pose;
    int i, j, p, previous, kind, archive, file, record, slot;

    g_action_pending = 0;
    for (i = 0; i < hold_level.scene.nentities; i++) {
        e = (Entity *)&hold_level.scene.entities[i];
        kind = world_entity_kind(hold_world,i,0);
        archive = world_entity_archive(hold_world,i);
        previous = -1;
        for (j = 0; j < i; j++) {
            if (world_entity_kind(hold_world,j,0) == kind && world_entity_archive(hold_world,j) == archive) { previous = j; break; }
        }
        if (previous >= 0) {
            for (p = 0; p < HOLD_ACTION_POSES; p++) { e->pose[g_action_pose[p]] = hold_level.scene.entities[previous].pose[g_action_pose[p]]; }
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
    for (i = 0; i < hold_level.scene.nentities; i++) {
        if (hold_level.scene.entities[i].dead) { action_corpse_now(images,&hold_level.scene.entities[i]); }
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
    if (!texture_sheet(image,file,record)) { texture_pad(image); }
    /* Its square is what the card takes: the raw pixels go back to the heap (texture.h). */
    texture_drop_raw(image);
    images[slot] = image;
    w = texture_extent(image->width,image->xscale); h = texture_extent(image->height,image->yscale);
    if (on_card) { texcache_resident_add(slot,image,1,w > 0 ? (float)image->width/(float)w : 1.0f); }
    /* Every copy of the poses: the world's entities and the game's, the encounters' models, and whatever was spawned from them. */
    for (i = 0; i < world_entity_count(hold_world); i++) { action_size_put((Entity *)world_entity(hold_world,i),slot,w,h); }
    for (i = 0; i < hold_level.scene.nentities; i++) { action_size_put((Entity *)&hold_level.scene.entities[i],slot,w,h); }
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
int hold_action_art_step(const Camera *cam, float radius)
{
    Entity *e;
    float dx, dz, d, best_d;
    int i, slot, best;

    if (!g_action_pending || !g_action_file || hold_level.streamed) { return 0; }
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
    if (texture_file_step(g_action_file[slot])) { action_sheet_make((Image **)hold_level.images,slot,1); }
    return 1;
}

int hold_spawn_art(int kind, int archive, Entity *out, int *rate)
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

void hold_streamed_foe_release(const Entity *entity)
{
    int pose, view;

    for (pose = 0; pose < ENTITY_POSES; pose++) {
        for (view = 0; view < 5; view++) {
            if (entity->pose[pose].w[view]) { wres_release(entity->pose[pose].slot[view]); }
        }
    }
}

/* How many views pose p of a streamed creature has: one for its corpse, five for the rest. */
static int streamed_foe_views(int p) { return p == ENTITY_DEAD ? 1 : ENTITY_VIEWS; }

/* The streamed world's slot for one view of one pose of a creature kind in an archive: registered if new, nothing read. -1 when the registry is full. */
static int streamed_foe_slot(int kind, int archive, int p, int view)
{
    static const int first[ENTITY_POSES] = {0,15,5,10,20,25,0};
    int file, record;

    file = archive; record = first[p]+view;
    if (p == ENTITY_DEAD) { foe_corpse(kind,&file,&record); }
    if (p == ENTITY_IDLE && archive == 483 && view == 1) { record = 11; }
    return wres_slot(file,record,WRES_SPRITE);
}

/*
 * A walking encounter's pictures, a little a frame (EncounterOutdoors.art_parts; encounter.h, encounter_coming): every view of every pose of the kind is held
 * (wres_hold) and read in wres_load's parts, FOE_ART_PARTS_A_FRAME a call. hold_streamed_foe_art, called when this answers ENC_ART_READY, then finds them all
 * in memory; the encounter module lets these holds go (hold_streamed_foe_art_parts_end) once the creature holds its own.
 */
/* Parts read a frame: one, a picture's pixels (a sheet of its frames) or its chain and card copy. Up to some 30 us on the host, 1.5 to 3 ms of the 233; two a frame were twice that for half as long. */
#define FOE_ART_PARTS_A_FRAME 1
static struct { int kind, archive, n, at; int slot[ENTITY_POSES * ENTITY_VIEWS]; } g_foe_parts;

void hold_streamed_foe_art_parts_end(void)
{
    int i;

    for (i = 0; i < g_foe_parts.n; i++) { wres_release(g_foe_parts.slot[i]); }
    g_foe_parts.n = 0;
}

int hold_streamed_foe_art_parts(int kind, int archive)
{
    int p, view, slot, budget;

    /* Another kind than the one being read: that one is let go. */
    if (g_foe_parts.n && (g_foe_parts.kind != kind || g_foe_parts.archive != archive)) { hold_streamed_foe_art_parts_end(); }
    if (!g_foe_parts.n) {
        g_foe_parts.kind = kind; g_foe_parts.archive = archive; g_foe_parts.at = 0;
        for (p = 0; p < ENTITY_POSES; p++) {
            for (view = 0; view < streamed_foe_views(p); view++) {
                slot = streamed_foe_slot(kind,archive,p,view);
                if (slot >= 0) { wres_hold(slot); g_foe_parts.slot[g_foe_parts.n++] = slot; }
            }
        }
        if (!g_foe_parts.n) { return ENC_ART_FAILED; }
    }
    /* wres_load answers 0 for a picture with nothing left to read (read, or failed before): on to the next, which costs nothing. */
    for (budget = FOE_ART_PARTS_A_FRAME; budget > 0 && g_foe_parts.at < g_foe_parts.n; ) {
        if (wres_load(g_foe_parts.slot[g_foe_parts.at])) { budget--; } else { g_foe_parts.at++; }
    }
    return g_foe_parts.at < g_foe_parts.n ? ENC_ART_LOADING : ENC_ART_READY;
}

/* Each actor holds its pose slots until it is retired. */
int hold_streamed_foe_art(int kind, int archive, Entity *entity, int *rate)
{
    int p, view, slot;
    const Image *img;
    EntityPose *pose;

    entity_init(entity); *rate = gfall_creature_rate(archive);
    for (p = 0; p < ENTITY_POSES; p++) {
        pose = &entity->pose[p]; pose->rate = p == ENTITY_IDLE ? 5 : 10;
        for (view = 0; view < streamed_foe_views(p); view++) {
            slot = streamed_foe_slot(kind,archive,p,view);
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
    /* A ghost and a wraith are see-through (enemies.h, enemy_translucent). */
    if (enemy_translucent(kind)) { entity->flags |= ENT_TRANSLUCENT; }
    if (entity->pose[ENTITY_WALK].w[0]) { return 1; }
    hold_streamed_foe_release(entity);
    return 0;
}

/* Enchantment summons share a place-long cache. Random encounters use
 * the same reader but release their own references when they leave range. */
int hold_streamed_soul_art(int kind, Entity *entity, int *rate)
{
    EncounterArt *art;
    int archive;

    /* The kind's own archive (foe_archive): 255 + kind was only right for the classic creatures, and a class enemy the Skull of Corruption copied under the open sky had no pictures. */
    archive = foe_archive(kind);
    if (hold_spawn_art(kind,archive,entity,rate)) { return 1; }
    if (g_encounter_art_count >= ENCOUNTER_ART || !hold_streamed_foe_art(kind,archive,entity,rate)) { return 0; }
    art = &g_encounter_art[g_encounter_art_count++];
    art->kind = kind; art->archive = archive; art->rate = *rate; art->entity = *entity;
    return 1;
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
    for (i = 0; i < world_entity_count(hold_world); i++) {
        if (world_entity_kind(hold_world,i,0) != kind || world_entity_archive(hold_world,i) != archive) { continue; }
        existing = world_entity(hold_world,i);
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
            if (!texture_sheet(image,file,record)) { texture_pad(image); }
            texture_drop_raw(image);
            slot = (*slots)++; images[slot] = image; cutout[slot] = 1;
            pose->slot[view] = (df_u16)slot;
            pose->w[view] = (df_u16)texture_extent(image->width,image->xscale);
            pose->h[view] = (df_u16)texture_extent(image->height,image->yscale);
        }
    }
    if (kind == 0) { art->entity.pose[ENTITY_IDLE].right = 14; }
    if (kind == 18 || kind == 23) { art->entity.pose[ENTITY_WALK].right = 4; }
    if (enemy_translucent(kind)) { art->entity.flags |= ENT_TRANSLUCENT; }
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
        for (i = 0; i < world_entity_count(hold_world) && g_encounter_art_count < ENCOUNTER_ART; i++) {
            kind = world_entity_kind(hold_world,i,0);
            if (kind >= 0 && kind < 43) { prepare_encounter_art(kind,255+kind,images,cutout,slots); }
        }
    }
}

int hold_encounter_art(Image **images, df_u8 *cutout, int *slots)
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
    g_original_entities = hold_level.scene.nentities;
    g_game_entities = (Entity *)mem_alloc((g_original_entities+g_encounter_art_count+1)*sizeof(Entity));
    if (!g_game_entities) { return 0; }
    mem_copy(g_game_entities,hold_level.scene.entities,g_original_entities*sizeof(Entity));
    /* Invisible reference entities let the generic renderer budget the art
     * for future spawns as creature resources, rather than shrinking walls. */
    for (i = 0; i < g_encounter_art_count; i++) { g_game_entities[g_original_entities+i] = g_encounter_art[i].entity; }
    hold_level.scene.entities = g_game_entities;
    hold_level.scene.nentities = g_original_entities+g_encounter_art_count;
    dungeon_rebind(g_game_entities,g_original_entities);
    mem_copy(images,g_world_images,g_world_image_count*sizeof(Image *));
    return 1;
}

/* Future missile pictures are budgeted as entity art at place opening. */
int hold_magic_art(Image **images, df_u8 *cutout, int *slots)
{
    int element, pose, slot, ids[5][2];
    Image *image;
    Entity *reference;
    reference = &g_game_entities[hold_level.scene.nentities++]; entity_init(reference);
    for (element = 0; element < 5; element++) {
        for (pose = 0; pose < 2; pose++) {
            image = texture_load(375+element,pose); if (!image) { return 0; }
            if (!texture_sheet(image,375+element,pose)) { texture_pad(image); }
            slot = (*slots)++; images[slot] = image; cutout[slot] = 1; ids[element][pose] = slot;
            reference->pose[pose].slot[element] = (df_u16)slot;
            reference->pose[pose].w[element] = reference->pose[pose].h[element] = 64;
        }
    }
    image = texture_load(210,3); if (!image) { return 0; }
    if (!texture_sheet(image,210,3)) { texture_pad(image); }
    slot = (*slots)++; images[slot] = image; cutout[slot] = 1;
    reference->pose[2].slot[0] = (df_u16)slot; reference->pose[2].w[0] = reference->pose[2].h[0] = 64;
    magic_light_sprite(slot,texture_extent(image->width,image->xscale),texture_extent(image->height,image->yscale));
    magic_slots(ids); return 1;
}

/* The place is being built (hold_treasures): the action sheets' waiting list for images_max slots, and the world's own image list noted before the game's replaces it. 0 with no memory. */
int hold_art_open(int images_max)
{
    g_action_file = (df_u16 *)mem_alloc(images_max*sizeof(df_u16));
    g_action_record = (df_u16 *)mem_alloc(images_max*sizeof(df_u16));
    if (!g_action_file || !g_action_record) { return 0; }
    mem_zero(g_action_file,images_max*sizeof(df_u16)); mem_zero(g_action_record,images_max*sizeof(df_u16));
    g_world_images = hold_level.images;
    g_world_image_count = hold_level.nimages;
    return 1;
}

/* How many of the scene's entities the world placed; the ones after them are the game's (encounter models, the missiles' reference). */
int hold_art_placed(void) { return g_original_entities; }

/* A placed creature whose walk and idle sheets the world has just read: the game's copy of the entity takes them and stands in the place. */
void hold_art_adopt(void)
{
    const Entity *loaded;
    Entity *game;
    int i;

    for (i = 0; g_game_entities && i < g_original_entities; i++) {
        loaded = world_entity(hold_world,i); game = &g_game_entities[i];
        if (!game->live && loaded->live) {
            game->pose[ENTITY_WALK] = loaded->pose[ENTITY_WALK]; game->pose[ENTITY_IDLE] = loaded->pose[ENTITY_IDLE];
            game->y = loaded->y; game->live = 1;
        }
    }
}

/* The world fills reserved creature picture slots as they stream in. */
void hold_art_images(void)
{
    if (g_world_images) { mem_copy((void *)hold_level.images,g_world_images,g_world_image_count*sizeof(Image *)); }
}

void hold_art_close(void)
{
    g_game_entities = 0; g_original_entities = g_encounter_art_count = 0;
    g_action_file = g_action_record = 0; g_action_pending = 0;
    g_world_images = 0; g_world_image_count = 0;
}
