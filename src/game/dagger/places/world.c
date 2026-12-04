#include "game/dagger/places/world_internal.h"
#include "game/dagger/tables/traveldefs.h"
#include "game/dagger/tables/buildingtypes.h"

/*
 * Privateer's Hold. MAPDITEM.017 places S0000999.RDB on the origin
 * tile and four border blocks around it. A tile is 2048 units. Model
 * and sprite positions in the RDB are relative to that tile. The camera
 * sits on editor marker 8, the new-game start. File height is
 * mirrored so larger Y is up, matching the camera.
 */
static char g_why[96];
static char g_title[40];

void wld_why(const char *text)
{
    df_copy(g_why, text, (int)sizeof(g_why));
}

void wld_why_tex(int file, int image)
{
    char name[16];
    int n;

    texture_filename(file, name, (int)sizeof(name));
    n = 0;
    while (name[n] && n < 60) {
        g_why[n] = name[n];
        n++;
    }
    g_why[n++] = ' ';
    g_why[n++] = 'r';
    g_why[n++] = 'e';
    g_why[n++] = 'c';
    g_why[n++] = ' ';
    if (image >= 100) {
        g_why[n++] = (char)('0' + (image / 100) % 10);
    }
    if (image >= 10) {
        g_why[n++] = (char)('0' + (image / 10) % 10);
    }
    g_why[n++] = (char)('0' + image % 10);
    g_why[n] = 0;
}

/*
 * The last load's stages in cycles (world_load_times): each lap adds the
 * cycles since the one before to its stage. LEVELFALL logs them.
 */
static WorldLoadTimes g_times;
static df_u32 g_lap;

static void lap(df_u32 *stage)
{
    df_u32 now;

    now = prof_now();
    *stage += now - g_lap;
    g_lap = now;
}

void world_load_times(WorldLoadTimes *out)
{
    *out = g_times;
}

/*
 * A place's key word (docs/interact.md, State that outlives a load): its kind in the top 2 bits (1 a dungeon, 2 a town, 3 a building's inside). A dungeon's and a town's hold their
 * location's id in the low 24 bits. A building's inside is town_building_key: its town, its block and its record mixed, the one key the shops, the bank and the player's own house
 * already went by. 0, keeping nothing, without an id.
 *
 * A building's used to be the town's id and the record alone, with no block: two buildings of one town with the same record number in different blocks had one key between them (in
 * Daggerfall the alchemist of block 10 and the bank of block 9), and with it one keep, one set of chests, one map and one seed. It also never equalled the key the player's house is
 * owned under, so the things left in that house were swept like any other's.
 */
static df_u32 keep_place(const Dungeon *hold, int place, int inside_block, int inside_record)
{
    if (hold->location_id <= 0) {
        return 0;
    }
    if (place == PLACE_INSIDE) { return town_building_key(hold->region, hold->index, inside_block, inside_record); }
    return ((place == PLACE_DUNGEON ? 1u : 2u) << 30) | ((df_u32)hold->location_id & 0xFFFFFFu);
}

/* The place's movers as a scene of their own, for keep.c. */
static void keep_scene(World *world, Scene *scene)
{
    mem_zero(scene, sizeof(*scene));
    scene->movers = world->mover;
    scene->nmovers = world->nmover;
}

void world_keep_restore(World *world)
{
    Scene scene;
    int i;

    if (!world->keep_place) {
        return;
    }
    keep_scene(world, &scene);
    keep_restore(&scene, 0, world->nmover, world->ent, world->nent, 0.0f, 0.0f, 0.0f);
    /*
     * The engine's live is "drawn". A creature kept dead (Entity.dead)
     * stays so; any other waits for its pictures to be read
     * (world_creatures_step).
     */
    for (i = 0; i < world->nent; i++) {
        if (world->ent[i].dead) {
            world->ent_state[i] = FOE_DEAD;
        }
        world->ent[i].live = 0;
    }
}

void world_keep_save(World *world)
{
    Scene scene;
    int i;

    if (!world->keep_place) {
        return;
    }
    keep_scene(world, &scene);
    /* Killed is the game's Entity.dead, kept; live is only "drawn", and one not read yet is not dead. */
    for (i = 0; i < world->nent; i++) {
        world->ent[i].dead = (df_u8)(world->ent_state[i] == FOE_DEAD);
    }
    keep_save(&scene, 0, world->nmover, world->ent, world->nent, 0.0f, 0.0f, 0.0f);
}

static World *assemble(const Dungeon *hold, int require_start, int inside_block, int inside_record)
{
    World *world;
    Bsa *arch;
    Bsa *blocks;
    ArchEnt *cache;
    int ncache;
    int b;
    int tile;

    wld_why("load failed");
    mem_zero(&g_times, sizeof(g_times));
    g_lap = prof_now();
    dagger_bind_loaders();
    if (!hold || hold->nblocks < 1) {
        wld_why("dungeon");
        return 0;
    }
    df_copy(g_title, hold->title, (int)sizeof(g_title));
    world = (World *)mem_alloc(sizeof(World));
    if (!world) {
        wld_why("out of memory");
        return 0;
    }
    mem_zero(world, sizeof(World));
    world->place = inside_block >= 0 ? PLACE_INSIDE
        : (hold->outdoor ? PLACE_TOWN : PLACE_DUNGEON);
    world->season = clock_season();
    world->outdoor = world->place == PLACE_TOWN;
    world->keep_place = keep_place(hold, world->place, inside_block, inside_record);
    world->in_block = inside_block;
    world->in_record = inside_record;
    world->in_region = hold->region;
    world->in_index = hold->index;
    /* Set now: paint places flats by it. */
    world->base_flats = hold->outdoor;
    world->inst = (Instance *)mem_alloc(MAX_MODELS * (df_u32)sizeof(Instance));
    world->bounds = (Bound *)mem_alloc(MAX_MODELS * (df_u32)sizeof(Bound));
    world->spans = (Span *)mem_alloc(DUN_MAX_BLOCKS * (df_u32)sizeof(Span));
    world->flat = (Flat *)mem_alloc(MAX_FLATS * (df_u32)sizeof(Flat));
    world->light = (Light *)mem_alloc(MAX_LIGHTS * (df_u32)sizeof(Light));
    world->act = (ModelAct *)mem_alloc(MAX_MODELS * (df_u32)sizeof(ModelAct));
    world->blk = (df_u8 *)mem_alloc(MAX_MODELS);
    if (!world->inst || !world->bounds || !world->spans || !world->flat || !world->light
        || !world->act || !world->blk) {
        wld_why("out of memory");
        return 0;
    }
    tile = hold->outdoor ? RMB_TILE : TILE;
    arch = bsa_open("ARCH3D.BSA");
    if (!arch) {
        wld_why("ARCH3D.BSA");
        return 0;
    }
    blocks = bsa_open("BLOCKS.BSA");
    if (!blocks) {
        wld_why("BLOCKS.BSA");
        bsa_close(arch);
        return 0;
    }
    cache = (ArchEnt *)mem_alloc((df_u32)ARCH_CACHE * (df_u32)sizeof(ArchEnt));
    if (!cache) {
        wld_why("out of memory");
        bsa_close(blocks);
        bsa_close(arch);
        return 0;
    }
    ncache = 0;
    if (world->place == PLACE_DUNGEON) {
        /* Classic's draws for the random markers, before any block is read. */
        enemy_dungeon(hold->location_id, hold->dungeon_type, FOE_LEVEL);
    }
    for (b = 0; b < hold->nblocks; b++) {
        const BsaRec *rec;
        df_u8 *rdb_bytes;
        Block *block;

        if (inside_block >= 0 && b != inside_block) {
            continue;
        }
        rec = bsa_find_name(blocks, hold->block[b].name);
        if (!rec) {
            wld_why(hold->block[b].name);
            bsa_close(blocks);
            bsa_close(arch);
            return 0;
        }
        rdb_bytes = bsa_read_scratch(blocks, rec, BSA_SCRATCH_BLOCK);
        if (!rdb_bytes) {
            wld_why(hold->block[b].name);
            bsa_close(blocks);
            bsa_close(arch);
            return 0;
        }
        if (inside_block >= 0) {
            block = rmb_load_interior(rdb_bytes, rec->size, arch, inside_record, cache, &ncache);
            world->restriction = (RmbRestriction *)mem_alloc(RMB_RESTRICTIONS_MAX * sizeof(RmbRestriction));
            if (world->restriction) {
                world->nrestriction = rmb_restrictions(rdb_bytes, rec->size, inside_record, world->restriction, RMB_RESTRICTIONS_MAX);
            }
            if (!rmb_building(rdb_bytes, rec->size, inside_record,
                              &world->building, &world->faction)) {
                world->building = -1;
                world->faction = 0;
            } else if (!world->faction && world->building != BUILDING_PALACE) {
                /* rmb_set_building_factions: a building of no faction is its region's, as town.c gives the town's list. */
                world->faction = region_building_faction(hold->region);
            }
        } else if (hold->outdoor) {
            /* With the block's own trees and rocks, of the climate's nature archive in the season: plain flats, drawn at any distance (no flora here to match). */
            block = rmb_load(rdb_bytes, rec->size, arch,
                             climate_family(hold->climate) + TEX_SET_GROUND,
                             climate_nature(hold->climate, world->season == CLOCK_WINTER),
                             cache, &ncache);
        } else {
            block = rdb_load(rdb_bytes, rec->size, arch, cache, &ncache);
        }
        if (!block) {
            wld_why(hold->block[b].name);
            bsa_close(blocks);
            bsa_close(arch);
            return 0;
        }
        wld_shift_block(block, hold->block[b].x, hold->block[b].z, tile);
        if (inside_block >= 0) {
            int i;

            world->mark = block->marker;
            world->nmark = block->nmarker;
            for (i = 0; i < world->nrestriction; i++) {
                world->restriction[i].x += (float)(hold->block[b].x * tile);
                world->restriction[i].z += (float)(hold->block[b].z * tile);
            }
        }
        if (world->place == PLACE_DUNGEON) {
            int level;

            /* Its start marker's water: classic's height, down positive, so the world's y is its negative. */
            level = enemy_water(block->marker, block->nmarker);
            world->block_wet[b] = (df_u8)(level != ENEMY_DRY);
            world->block_water[b] = (float)-level;
            world->block_special[b] = (df_u8)enemy_block_special(block->marker, block->nmarker);
            if (b >= world->block_count) { world->block_count = b + 1; }
            world->block_gx[b] = hold->block[b].x;
            world->block_gz[b] = hold->block[b].z;
        }
        if (world->place == PLACE_DUNGEON && (!wld_note_foes(world, block, b) || !wld_note_marks(world, block, b))) {
            bsa_close(blocks);
            bsa_close(arch);
            return 0;
        }
        if (hold->block[b].start) {
            wld_note_start(world, block);
            if (!world->have_start) {
                wld_note_fall(world, block);
            }
        }
        if (!wld_append_block(world, block, b)) {
            bsa_close(blocks);
            bsa_close(arch);
            return 0;
        }
    }
    bsa_close(blocks);
    bsa_close(arch);
    lap(&g_times.blocks);
    if (world->ninst < 1 || world->ntris < 1) {
        wld_why("dungeon has no models");
        return 0;
    }
    if (world->place == PLACE_INSIDE) {
        wld_note_inside_start(world);
    }
    if (!world->have_start) {
        if (require_start) {
            wld_why("start marker");
            return 0;
        }
        if (world->have_fall) {
            world->start_x = world->fall_x;
            world->start_y = world->fall_y;
            world->start_z = world->fall_z;
            world->start_yaw = 0.0f;
            world->start_pitch = 0.0f;
            world->have_start = 1;
        }
    }
    lap(&g_times.rest);
    if (!wld_build_tex_table(world, hold)) {
        return 0;
    }
    if (!wld_paint(world)) {
        return 0;
    }
    lap(&g_times.pictures);
    if (!wld_add_foes(world)) {
        return 0;
    }
    lap(&g_times.creatures);
    if (world->place == PLACE_DUNGEON && !wld_add_water(world, hold->nblocks)) {
        return 0;
    }
    lap(&g_times.water);
    wld_measure(world);
    if (world->maxx <= world->minx || world->maxy <= world->miny) {
        wld_why("dungeon has no extent");
        return 0;
    }
    if (!world->have_start) {
        world->start_x = (world->minx + world->maxx) * 0.5f;
        world->start_y = (world->miny + world->maxy) * 0.5f;
        world->start_z = (world->minz + world->maxz) * 0.5f;
        world->start_yaw = 0.0f;
        world->start_pitch = 0.0f;
        world->have_start = 1;
    }
    /* Above the roofs, looking down, so a town opens as a map rather than a wall. */
    if (world->place == PLACE_TOWN) {
        world->start_x = (world->minx + world->maxx) * 0.5f;
        world->start_y = world->maxy + 256.0f;
        world->start_z = (world->minz + world->maxz) * 0.5f;
        world->start_yaw = 0.0f;
        world->start_pitch = -0.6f;
        world->have_start = 1;
    }
    {
        df_u8 *pal_bytes;
        df_u32 pal_size;

        pal_bytes = vfs_read(PAL_NAME, &pal_size);
        if (!pal_bytes || !loader_call("col", PAL_NAME, pal_bytes, pal_size, &world->pal)) {
            wld_why(PAL_NAME);
            return 0;
        }
    }
    lap(&g_times.rest);
    wld_finish_images(world);
    lap(&g_times.pictures);
    wld_flame_lights(world);
    wld_add_emitters(world);
    lap(&g_times.rest);
    if (!wld_add_doors(world)) {
        return 0;
    }
    lap(&g_times.doors);
    if (world->place == PLACE_INSIDE) {
        sounds_house(&world->scape, world->building, world->faction, hold->location_id);
        /* Indoors, so always lit; a house has no light records, only its candles. */
        wld_add_lamps(world);
    } else {
        if (hold->outdoor) { sounds_scape(&world->scape, SCAPE_TOWN, hold->location_id); }
        else { sounds_dungeon(&world->scape, hold->location_id, hold->exterior_id); }
        world->noises = world->scape.naround;
    }
    if (world->place == PLACE_TOWN) {
        /* The clock's season: CLOCK_* and SEASON_* are Daggerfall's one order. */
        skyfile_open(hold->climate, world->season, &world->sky);
        /* The climate's odds; the engine's weather rolls them. */
        forecast_set(hold->climate, world->season);
        wld_add_lamps(world);
        wld_mark_glass(world);
    }
    /* What the player changed here before, put back before it shows (docs/interact.md). */
    world_keep_restore(world);
    lap(&g_times.rest);
    wld_why("");
    return world;
}

World *world_load(void)
{
    Dungeon hold;

    if (!dungeon_load(&hold)) {
        wld_why(dungeon_error());
        return 0;
    }
    return assemble(&hold, 1, -1, -1);
}

World *world_load_dungeon(const Dungeon *dungeon)
{
    return assemble(dungeon, 0, -1, -1);
}

World *world_load_inside(const Dungeon *town, int block, int record)
{
    if (!town || !town->outdoor || block < 0 || block >= town->nblocks || record < 0) {
        wld_why("no such building");
        return 0;
    }
    return assemble(town, 0, block, record);
}

const char *world_error(void)
{
    return g_why;
}

const char *world_block_name(void)
{
    return g_title[0] ? g_title : "Privateer's Hold";
}

int world_model_count(const World *world)
{
    return world ? world->ninst : 0;
}

int world_triangle_count(const World *world)
{
    return world ? world->ntris : 0;
}

const Instance *world_instance(const World *world, int index)
{
    if (!world || index < 0 || index >= world->ninst) {
        return 0;
    }
    return &world->inst[index];
}

const ModelAct *world_model_action(const World *world, int index, int *block)
{
    if (!world || index < 0 || index >= world->ninst) { return 0; }
    if (block) { *block = world->blk[index]; }
    return &world->act[index];
}

int world_marker_nth(const World *world, int record, int n, float *x, float *y, float *z)
{
    int i;

    if (!world || n < 0) {
        return 0;
    }
    for (i = 0; i < world->nmark; i++) {
        if (world->mark[i].record == record && n-- == 0) {
            *x = world->mark[i].x;
            *y = world->mark[i].y;
            *z = world->mark[i].z;
            return 1;
        }
    }
    return 0;
}

int world_flat_count(const World *world)
{
    return world ? world->nflat : 0;
}

int world_editor_count(const World *world)
{
    return world ? world->neditor : 0;
}

const Flat *world_flat(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nflat) {
        return 0;
    }
    return &world->flat[index];
}

int world_image_count(const World *world)
{
    return world ? world->nimages : 0;
}

int world_entity_archive(const World *world, int index)
{
    int slot;
    if (!world || index < 0 || index >= world->nent) { return -1; }
    slot = world->ent[index].pose[ENTITY_WALK].slot[0];
    return slot < world->nimages ? world->key_file[slot] : -1;
}

const Image *world_image(const World *world, int slot)
{
    if (!world || slot < 0 || slot >= world->nimages) {
        return 0;
    }
    return world->images[slot];
}

int world_image_cutout(const World *world, int slot)
{
    if (!world || slot < 0 || slot >= world->nimages) {
        return 0;
    }
    return world->cutout[slot] ? 1 : 0;
}

const Palette *world_palette(const World *world)
{
    return world ? &world->pal : 0;
}

void world_start(const World *world, float *x, float *y, float *z, float *yaw, float *pitch)
{
    *x = world->start_x;
    *y = world->start_y;
    *z = world->start_z;
    *yaw = world->start_yaw;
    *pitch = world->start_pitch;
}

void world_bounds(const World *world,
                  float *minx, float *miny, float *minz,
                  float *maxx, float *maxy, float *maxz)
{
    *minx = world->minx;
    *miny = world->miny;
    *minz = world->minz;
    *maxx = world->maxx;
    *maxy = world->maxy;
    *maxz = world->maxz;
}

int world_texture_file_count(const World *world)
{
    return world ? world->nfiles : 0;
}

int world_texture_file(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nfiles) {
        return -1;
    }
    return world->files[index];
}

void world_as_level(const World *world, Level *level)
{
    /* Every field, those added since too (a stream's sprite_spans, sky_serial): 0 unless set here. */
    mem_zero(level, sizeof(Level));
    if (!world) {
        return;
    }
    level->images = world->images;
    level->cutout = world->cutout;
    level->glass = world->nglass > 0 ? world->glass : 0;
    level->nimages = world->nimages;
    level->palette = &world->pal;
    level->scene.models = world->inst;
    level->scene.bounds = world->bounds;
    level->scene.nmodels = world->ninst;
    level->scene.spans = world->spans;
    level->scene.nspans = world->nspans;
    level->scene.sprites = world->flat;
    level->scene.nsprites = world->nflat;
    level->scene.lights = world->light;
    level->scene.nlights = world->nlight;
    level->scene.outdoor = world->outdoor;
    level->sky = world->outdoor ? &world->sky : 0;
    level->scene.emitters = world->emit;
    level->scene.nemitters = world->nemit;
    level->scene.usables = world->use;
    level->scene.nusables = world->nuse;
    level->scene.movers = world->mover;
    level->scene.nmovers = world->nmover;
    level->sound = &world->scape;
    level->scene.entities = world->nent > 0 ? world->ent : 0;
    level->scene.nentities = world->nent;
    /* A building's people are a range beside the scene's own (they are not in Scene.entities, which are the creatures). */
    if (world->npers > 0) {
        ent_unregister_range((Entity *)world->pers);
        ent_register_range(&level->scene, (Entity *)world->pers, world->npers, ENT_HOME_PLACE);
    }
    level->scene.water = world->nwater > 0 ? world->water : 0;
    level->scene.nwater = world->nwater;
}

int world_water_count(const World *world)
{
    return world ? world->nwater : 0;
}

const Water *world_water(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nwater) {
        return 0;
    }
    return &world->water[index];
}

int world_dungeon_marker(const World *world, int record, int n, float *x, float *y, float *z)
{
    int i;

    if (!world || n < 0) { return 0; }
    for (i = 0; i < world->ndmark; i++) {
        if ((int)world->dmark[i].record == record && n-- == 0) {
            *x = world->dmark[i].x; *y = world->dmark[i].y; *z = world->dmark[i].z;
            return 1;
        }
    }
    return 0;
}

int world_quest_marker(const World *world, int n, int record, unsigned seed, float *x, float *y, float *z)
{
    int i, count, pick;

    if (!world || world->place != PLACE_DUNGEON) { return 0; }
    count = 0;
    for (i = 0; i < world->ndmark; i++) {
        if ((world->dmark[i].record == 11 || world->dmark[i].record == 18) && (n >= 0 || record < 0 || (int)world->dmark[i].record == record)) { count++; }
    }
    if (!count || n >= count) { return 0; }
    pick = n >= 0 ? n : (int)(seed % (unsigned)count);
    for (i = 0; i < world->ndmark; i++) {
        if ((world->dmark[i].record == 11 || world->dmark[i].record == 18) && (n >= 0 || record < 0 || (int)world->dmark[i].record == record) && pick-- == 0) {
            *x = world->dmark[i].x; *y = world->dmark[i].y; *z = world->dmark[i].z;
            return 1;
        }
    }
    return 0;
}

int world_people_count(const World *world)
{
    return world ? world->npers : 0;
}

int world_entity_count(const World *world)
{
    return world ? world->nent : 0;
}

const Entity *world_entity(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nent) {
        return 0;
    }
    return &world->ent[index];
}

int world_entity_kind(const World *world, int index, int *passive)
{
    if (!world || index < 0 || index >= world->nent) {
        return -1;
    }
    if (passive) {
        *passive = world->ent_passive[index];
    }
    return (int)world->ent_kind[index];
}

int world_season(const World *world)
{
    return world ? world->season : CLOCK_SUMMER;
}

int world_glass_count(const World *world)
{
    return world ? world->nglass : 0;
}

int world_place(const World *world)
{
    return world ? world->place : PLACE_DUNGEON;
}

int world_usable_count(const World *world)
{
    return world ? world->nuse : 0;
}

const Usable *world_usable(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nuse) {
        return 0;
    }
    return &world->use[index];
}

int world_mover_count(const World *world)
{
    return world ? world->nmover : 0;
}

const Mover *world_mover(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nmover) {
        return 0;
    }
    return &world->mover[index];
}

int world_passage(const World *world, int what, float x, float y, float z)
{
    float best;
    int pick;
    int i;

    pick = -1;
    best = 0.0f;
    for (i = 0; world && i < world->nuse; i++) {
        const Usable *u;
        float dx, dy, dz, d2;

        u = &world->use[i];
        if (u->kind != USE_PASSAGE || u->what != what) {
            continue;
        }
        dx = u->cx - x;
        dy = u->cy - y;
        dz = u->cz - z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (pick < 0 || d2 < best) {
            pick = i;
            best = d2;
        }
    }
    return pick;
}

int world_building(const World *world, int *faction)
{
    if (faction) {
        *faction = world ? world->faction : 0;
    }
    return world && world->place == PLACE_INSIDE ? world->building : -1;
}

/* The block of a dungeon a point stands in, -1 for none: blocks are TILE squares on the grid the dungeon's record gives. */
static int block_at(const World *world, float x, float z)
{
    int gx, gz, b;

    if (!world || world->place != PLACE_DUNGEON) { return -1; }
    gx = df_ifloor(x / (float)TILE); gz = df_ifloor(z / (float)TILE);
    for (b = 0; b < world->block_count; b++) {
        if (world->block_gx[b] == gx && world->block_gz[b] == gz) { return b; }
    }
    return -1;
}

int world_block_special(const World *world, float x, float z)
{
    int b = block_at(world, x, z);

    return b >= 0 ? world->block_special[b] : 0;
}

int world_block_water(const World *world, float x, float z, float *level)
{
    int b = block_at(world, x, z);

    if (b < 0 || !world->block_wet[b]) { return 0; }
    *level = world->block_water[b];
    return 1;
}

void world_set_noises(World *world, int on)
{
    if (world && world->place == PLACE_DUNGEON) { world->scape.naround = on ? world->noises : 0; }
}

int world_restriction_at(const World *world, const float feet[3])
{
    int i, nearest = -1;
    float best = 0.0f;

    for (i = 0; world && i < world->nrestriction; i++) {
        const RmbRestriction *point = &world->restriction[i];
        float x = point->x - feet[0], y = point->y - feet[1], z = point->z - feet[2];
        float distance = x*x + y*y + z*z;

        if (nearest < 0 || distance < best) { nearest = i; best = distance; }
    }
    return nearest >= 0 ? world->restriction[nearest].level : 0;
}

int world_emitter_count(const World *world)
{
    return world ? world->nemit : 0;
}

const Emitter *world_emitter_at(const World *world, int index)
{
    if (!world || index < 0 || index >= world->nemit) {
        return 0;
    }
    return &world->emit[index];
}

const Soundscape *world_soundscape(const World *world)
{
    return world ? &world->scape : 0;
}

int world_light_count(const World *world)
{
    return world ? world->nlight : 0;
}

int world_outdoor(const World *world)
{
    return world ? world->outdoor : 0;
}

const Sky *world_sky(const World *world)
{
    return world && world->outdoor ? &world->sky : 0;
}
