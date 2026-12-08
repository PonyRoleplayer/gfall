#include "game/dagger/tables/settings.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/play/items/inventory.h"
#include "engine/scene/spawn.h"
#include "engine/scene/stream.h"
#include "engine/core/mem.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/places/dunstream.h"
#include "game/dagger/formats/rdb.h"
#include "game/dagger/tables/itemdefs.h"

/* The piles shown, and so the piles that can be used: the nearest GROUND_VISIBLE within GROUND_SHOW_RANGE. Twelve leave room in the engine's pool of 64 (ENT_POOL) for eight
 * creatures of the open sky, eight blood effects, eight spell missiles and Light. It was four, for a pool of 32: after a fight in the street, with the watch's ten bodies down, only
 * the four nearest heaps of their things were to be seen or picked up, and the rest came into being one by one as the player walked among them. */
#define GROUND_VISIBLE 12
/* A world map pixel is GROUND_PIXEL_CHUNKS chunks wide; a pile's row is keyed by GROUND_KEY_BIT, the pixel and a GROUND_CELL-unit cell (ours: the original keeps a
 * dropped item as a child of the place's record). Shown within GROUND_SHOW_RANGE as a GROUND_SPRITE-unit sprite, picked within GROUND_PICK_RADIUS. */
#define GROUND_PIXEL_CHUNKS 8
#define GROUND_CELL 64
#define GROUND_CELL_BITS 15
#define GROUND_CELL_MASK 32767u
#define GROUND_SHOW_RANGE GSI(GROUND_SHOW_RANGE)
#define GROUND_SPRITE 24
#define GROUND_PICK_RADIUS GSI(GROUND_PICK_RADIUS)
/* The camera's move after which the piles to show are chosen again: a tenth of the range they show in, so a pile comes into view no more than that late. */
#define GROUND_RESCAN_MOVE 32
#define PIXEL_UNITS (GROUND_PIXEL_CHUNKS*STREAM_CHUNK)
static const Scene *g_scene;
static int g_slot;
/* The picture slot and size of each treasure picture (ground_open), and which of them a new pile may be given (ground_pictures). */
static int g_slots[TREASURE_ICONS], g_w[TREASURE_ICONS], g_h[TREASURE_ICONS];
static unsigned char g_may[TREASURE_ICONS];
static int g_may_set;
static SpawnId g_picture[GROUND_VISIBLE];
static df_u32 g_container[GROUND_VISIBLE];
/*
 * The piles under a body (ground_cover): each pile and the entity of the corpse on it, GROUND_COVERS at most, the oldest given up for a new one (its pile then shows its picture
 * beside the body, as every pile did before). Twice the piles shown: a fight with the watch leaves ten bodies. Not saved: a load has no bodies. A body counts while it lies within
 * GROUND_COVER_REACH of its pile, dead and drawn (entity_pose's dead picture has a size): the registry's slot of a townsperson is used again by the next walker.
 */
#define GROUND_COVERS (2*GROUND_VISIBLE)
#define GROUND_COVER_REACH GROUND_CELL
typedef struct GroundCover { df_u32 pile; EntId corpse; } GroundCover;
static GroundCover g_cover[GROUND_COVERS];
static int g_cover_next;
/* The body each pile shown lies under, 0 for one drawn as its own picture (ground_frame). */
static EntId g_under[GROUND_VISIBLE];
/* When the piles shown were last chosen (ground_stale): the objects' serial and the camera's place then. */
static df_u32 g_chosen_serial;
static float g_chosen_at[3];
static int g_chosen_known;

df_u32 ground_pile(float x, float y, float z, int table)
{
    const PlaceWhere *where;
    df_u32 place, thing;
    int px, pz, qx, qz;
    travel_capture(); where = &world_where()->where;
    place = object_at(WORLD_ROOT)->place_key;
    if (where->kind == WHERE_WORLD) {
        /* Origin chunks are exact integers. Reduce before converting back
         * to float, keeping sub-unit precision even at the far map edge. */
        px = where->origin_x/GROUND_PIXEL_CHUNKS; pz = where->origin_z/GROUND_PIXEL_CHUNKS;
        x += (where->origin_x%GROUND_PIXEL_CHUNKS)*STREAM_CHUNK; z += (where->origin_z%GROUND_PIXEL_CHUNKS)*STREAM_CHUNK;
        qx = df_ifloor(x/PIXEL_UNITS); qz = df_ifloor(z/PIXEL_UNITS);
        px += qx; pz += qz; x -= qx*PIXEL_UNITS; z -= qz*PIXEL_UNITS;
        if (px < 0 || px >= WORLDMAP_W || pz < 0 || pz >= WORLDMAP_H) { return 0; }
        place = GROUND_KEY_BIT | (df_u32)(pz*WORLDMAP_W+px);
    }
    qx = df_ifloor(x/GROUND_CELL); qz = df_ifloor(z/GROUND_CELL);
    thing = GROUND_KEY_BIT | (((df_u32)qx & GROUND_CELL_MASK) << GROUND_CELL_BITS) | ((df_u32)qz & GROUND_CELL_MASK);
    {
        /* inventory_open's dropped pile (inven.c 357..362): its picture is one of the treasure pictures by the game's dice, drawn when the pile is made and kept on it. */
        df_u32 id = loot_container(place,thing,x,y,z,table);
        const ObjectInfo *pile = object_at(id);

        if (pile && !pile->dropped_image) {
            int choice[TREASURE_ICONS], n, count;

            /* Among the pictures the place can show (ground_pictures); all twenty where it names none. */
            for (n = count = 0; n < TREASURE_ICONS; n++) { if (!g_may_set || g_may[n]) { choice[count++] = n; } }
            n = count ? choice[random_range(0,count-1)] : random_range(0,TREASURE_ICONS-1);
            object_edit(id)->dropped_image = RDB_TREASURE_ARCHIVE*IMAGE_ARCHIVE_STRIDE+treasure_icon(n);
        }
        return id;
    }
}

int ground_picture(const ObjectInfo *container)
{
    int n, record;

    if (!container || container->dropped_image/IMAGE_ARCHIVE_STRIDE != RDB_TREASURE_ARCHIVE) { return 0; }
    record = container->dropped_image%IMAGE_ARCHIVE_STRIDE;
    for (n = 0; n < TREASURE_ICONS; n++) { if (treasure_icon(n) == record) { return n; } }
    return 0;
}
df_u32 ground_container(float x, float y, float z) { return ground_pile(x,y,z,-1); }
int ground_position(const ObjectInfo *container, float *x, float *y, float *z)
{
    const PlaceWhere *where;
    int pixel;
    where = &world_where()->where;
    if (where->kind != WHERE_WORLD || !container || container->type != RECORD_CONTAINER ||
        container->parent != WORLD_ROOT || !(container->place_key & GROUND_KEY_BIT) ||
        !GROUND_PILE_KEY(container->thing_key)) { return 0; }
    pixel = (int)(container->place_key & 0x7fffffffu);
    if (pixel >= WORLDMAP_W*WORLDMAP_H) { return 0; }
    *x = container->x+(pixel%WORLDMAP_W*GROUND_PIXEL_CHUNKS-where->origin_x)*STREAM_CHUNK;
    *y = container->y;
    *z = container->z+(pixel/WORLDMAP_W*GROUND_PIXEL_CHUNKS-where->origin_z)*STREAM_CHUNK;
    return 1;
}
/* The body pile lies under, if it still lies there: dead, drawn, within GROUND_COVER_REACH of the pile at x, z. 0 for none. */
static const Entity *cover_body(EntId id, float x, float z)
{
    const Entity *body = id ? ent_get(id) : 0;
    float dx, dz;

    if (!body || !body->live || !body->dead || !body->pose[ENTITY_DEAD].w[0] || !body->pose[ENTITY_DEAD].h[0]) { return 0; }
    dx = body->x-x; dz = body->z-z;
    return dx*dx+dz*dz <= (float)GROUND_COVER_REACH*GROUND_COVER_REACH ? body : 0;
}

void ground_cover(df_u32 pile, const Entity *corpse)
{
    EntId id = corpse ? ent_id(corpse) : 0;
    int k;

    if (!pile || !id) { return; }
    /* A second body in the pile's cell: the newer lies over it. */
    for (k = 0; k < GROUND_COVERS && g_cover[k].pile != pile; k++) { }
    if (k == GROUND_COVERS) { k = g_cover_next; g_cover_next = (g_cover_next+1)%GROUND_COVERS; }
    g_cover[k].pile = pile; g_cover[k].corpse = id;
    /* The piles shown are chosen again at the next frame. */
    g_chosen_known = 0;
}

/* The body the pile at x, z lies under (ground_cover), 0 for none. */
static EntId cover_of(df_u32 pile, float x, float z)
{
    int k;

    for (k = 0; k < GROUND_COVERS; k++) {
        if (g_cover[k].pile == pile && cover_body(g_cover[k].corpse,x,z)) { return g_cover[k].corpse; }
    }
    return 0;
}

void ground_close(void)
{
    int i;
    for (i = 0; i < GROUND_VISIBLE; i++) { if (g_picture[i]) { spawn_remove(g_picture[i]); } }
    mem_zero(g_picture,sizeof(g_picture)); mem_zero(g_container,sizeof(g_container));
    /* The place's bodies go with it. */
    mem_zero(g_cover,sizeof(g_cover)); mem_zero(g_under,sizeof(g_under)); g_cover_next = 0;
    g_scene = 0; g_slot = -1; g_chosen_known = 0; g_may_set = 0;
}
void ground_open(const Scene *scene, const int *slots, const int *w, const int *h)
{
    int n, first;

    ground_close(); g_scene = scene; g_slot = slots ? slots[0] : -1;
    for (n = 0; n < TREASURE_ICONS; n++) {
        first = !slots || slots[n] < 0;
        g_slots[n] = first ? g_slot : slots[n];
        g_w[n] = w && w[first ? 0 : n] > 0 ? w[first ? 0 : n] : GROUND_SPRITE;
        g_h[n] = h && h[first ? 0 : n] > 0 ? h[first ? 0 : n] : GROUND_SPRITE;
    }
}

void ground_pictures(const unsigned char *have)
{
    g_may_set = have != 0;
    if (have) { mem_copy(g_may,have,sizeof(g_may)); }
}
/* The piles nearest the camera that hold something, GROUND_VISIBLE at most, nearest first: a walk of every object, and of every object again for each pile in range (its rows). */
static void ground_choose(const Camera *camera, df_u32 chosen[GROUND_VISIBLE])
{
    const ObjectInfo *item;
    float x, y, z, dx, dy, dz, distance, nearest[GROUND_VISIBLE];
    int i, j, k;

    mem_zero(chosen,GROUND_VISIBLE*sizeof(chosen[0]));
    for (i = 0; i < GROUND_VISIBLE; i++) { nearest[i] = GROUND_SHOW_RANGE*GROUND_SHOW_RANGE; }
    for (i = 0; i < object_span(); i++) {
        item = object_row(i);
        if (!item->id || !ground_position(item,&x,&y,&z)) { continue; }
        dx = x-camera->x; dy = y-camera->y; dz = z-camera->z; distance = dx*dx+dy*dy+dz*dz;
        if (distance >= nearest[GROUND_VISIBLE-1] || !inventory_rows(item->id,-1,0,0)) { continue; }
        for (j = 0; j < GROUND_VISIBLE && distance >= nearest[j]; j++) { }
        for (k = GROUND_VISIBLE-1; k > j; k--) { nearest[k] = nearest[k-1]; chosen[k] = chosen[k-1]; }
        nearest[j] = distance; chosen[j] = item->id;
    }
}

/* 1 when the piles shown must be chosen again: an object may have changed (object_serial), the camera has gone GROUND_RESCAN_MOVE from where they were chosen (the stream's origin moving
 * takes it a chunk at once, and the piles' positions with it), the engine took one of their sprites back, or the body a pile lies under is gone. On every other frame nothing is walked. */
static int ground_stale(const Camera *camera)
{
    float dx, dy, dz, x, y, z;
    int i;

    if (!g_chosen_known || g_chosen_serial != object_serial()) { return 1; }
    dx = camera->x-g_chosen_at[0]; dy = camera->y-g_chosen_at[1]; dz = camera->z-g_chosen_at[2];
    if (dx*dx+dy*dy+dz*dz > GROUND_RESCAN_MOVE*GROUND_RESCAN_MOVE) { return 1; }
    for (i = 0; i < GROUND_VISIBLE; i++) {
        if (!g_container[i]) { continue; }
        if (g_under[i]) {
            if (!ground_position(object_at(g_container[i]),&x,&y,&z) || !cover_body(g_under[i],x,z)) { return 1; }
        } else if (!spawn_get(g_picture[i])) {
            return 1;
        }
    }
    return 0;
}

void ground_frame(const Camera *camera)
{
    const ObjectInfo *item;
    Entity entity, *live;
    float x, y, z;
    df_u32 chosen[GROUND_VISIBLE];
    int i;

    if (!g_scene || g_slot < 0 || !ground_stale(camera)) { return; }
    ground_choose(camera,chosen);
    g_chosen_known = 1; g_chosen_serial = object_serial();
    g_chosen_at[0] = camera->x; g_chosen_at[1] = camera->y; g_chosen_at[2] = camera->z;
    for (i = 0; i < GROUND_VISIBLE; i++) {
        live = spawn_get(g_picture[i]); g_container[i] = chosen[i]; g_under[i] = 0;
        if (chosen[i] && ground_position(object_at(chosen[i]),&x,&y,&z)) { g_under[i] = cover_of(chosen[i],x,z); }
        /* None, or one under a body: no picture of its own (the body is drawn). */
        if (!chosen[i] || g_under[i]) { if (live) { spawn_remove(g_picture[i]); } g_picture[i] = 0; continue; }
        if (!live) {
            entity_init(&entity); entity.live = 1;
            entity.pose[ENTITY_IDLE].slot[0] = (df_u16)g_slot;
            entity.pose[ENTITY_IDLE].w[0] = entity.pose[ENTITY_IDLE].h[0] = GROUND_SPRITE;
            g_picture[i] = spawn_add(g_scene,&entity,0); live = spawn_get(g_picture[i]);
            /* The engine's pool is full: the pile is not shown now, and is asked for again at the next choosing (a move, a change of the objects), not every frame (ground_stale walks
             * every object when a pile shown has no sprite). */
            if (!live) { g_container[i] = 0; }
        }
        item = object_at(chosen[i]);
        if (live) {
            int n = ground_picture(item);

            /* Its own picture at its own size: the twenty are from 25 to 92 wide and 21 to 53 high. */
            live->pose[ENTITY_IDLE].slot[0] = (df_u16)g_slots[n];
            live->pose[ENTITY_IDLE].w[0] = (df_u16)g_w[n]; live->pose[ENTITY_IDLE].h[0] = (df_u16)g_h[n];
        }
        if (live && ground_position(item,&x,&y,&z)) { live->x = x; live->y = y; live->z = z; }
    }
}
df_u32 ground_aim(float x, float y, float z, float dx, float dy, float dz, float reach, int *corpse)
{
    const Entity *entity;
    float ex, ey, ez, along, off, radius, h;
    int i, at_body = 0;
    df_u32 chosen;
    chosen = 0;
    for (i = 0; i < GROUND_VISIBLE; i++) {
        if (!g_container[i]) { continue; }
        /* One under a body is met at the body: the middle of its dead picture, as wide as half the picture (the bodies are wider than high), no less than a pile's. */
        entity = g_under[i] ? ent_get(g_under[i]) : spawn_get(g_picture[i]);
        if (!entity) { continue; }
        h = g_under[i] ? entity->pose[ENTITY_DEAD].h[0] : entity->pose[ENTITY_IDLE].h[0];
        radius = g_under[i] ? entity->pose[ENTITY_DEAD].w[0]*0.5f : GROUND_PICK_RADIUS;
        if (radius < GROUND_PICK_RADIUS) { radius = GROUND_PICK_RADIUS; }
        ex = entity->x-x; ey = entity->y+h*0.5f-y; ez = entity->z-z;
        along = ex*dx+ey*dy+ez*dz; off = ex*ex+ey*ey+ez*ez-along*along;
        if (along < 0 || off > radius*radius) { continue; }
        along -= df_sqrt(radius*radius-(off > 0 ? off : 0));
        if (along < 0) { along = 0; }
        if (along <= reach) { chosen = g_container[i]; reach = along; at_body = g_under[i] != 0; }
    }
    if (corpse) { *corpse = at_body; }
    return chosen;
}

int ground_drawn(df_u32 pile)
{
    int i;

    for (i = 0; pile && i < GROUND_VISIBLE; i++) { if (g_container[i] == pile) { return !g_under[i] && spawn_get(g_picture[i]) != 0; } }
    return 0;
}
