#include "game/dagger/tables/settings.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/config.h"
#include "engine/core/log.h"
#include "engine/scene/collide.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/tables/tables.h"
#include "game/dagger/tables/combatdefs.h"
#include "engine/scene/keep.h"
#include "engine/scene/spawn.h"
#include "engine/scene/ent.h"
#include "engine/core/mem.h"

/* Ours: what an owner word packs (a kept creature's kind, picture archive and frame rate). */
#define OWNER_KIND_MASK 0xffu
#define OWNER_ARCHIVE_SHIFT 8
#define OWNER_ARCHIVE_MASK 0xfffu
#define OWNER_RATE_SHIFT 20
#define OWNER_RATE_MASK 0xfffu

static const Scene *g_scene;
static int (*g_art)(int, int, Entity *, int *);
static int g_rest_encounters;

/* A creature under the open sky: its entity of the pool and its mind, what it is (for its saved row), and whether its pictures are its maker's to let go (encounter_adopt). */
typedef struct OutdoorActor {
    SpawnId id;
    int foe;
    int kind, archive, borrowed;
} OutdoorActor;

static const EncounterOutdoors *g_outdoors;
static OutdoorActor g_outdoor_actor[ENCOUNTERS];
/*
 * The encounters waiting for their pictures (encounter_coming), the first of them being read: each one's kind, the archive drawn for it at the roll, whether a settlement was
 * round the player then, and the quest's key when a quest asked for it (0: the street's or the wilds' own). The street's own roll waits only alone (a roll while one waits is
 * lost); a quest's creatures wait in a line, since a quest may ask for two kinds in one minute (S0000977's wraith and ghost) or several of one (op 9 with a count).
 */
typedef struct Coming { int kind, archive, settlement; df_u32 thing; } Coming;
static Coming g_coming[ENCOUNTERS];
static int g_coming_n;
static int outdoor_spawn(const Camera *camera, int kind, int archive, int settlement, df_u32 thing, const EncounterRoll *back);
static int outdoor_place(const Camera *camera, int kind, df_u32 thing);
/*
 * A load's creatures still to be made (encounter.h, EncounterRoll): the saved rows, taken from the state when the open sky opens after a load (g_back_owed, encounter_restored) and
 * tried every ENC_BACK_EVERY frames, g_back_tries times in all. g_quiet: the place's next close is a session's end, of which the quests are told nothing (encounter_fresh).
 */
#define ENC_BACK_EVERY GSI(ENC_BACK_EVERY)
static EncounterRoll g_back[ENCOUNTERS];
static int g_back_n, g_back_tries, g_back_wait, g_back_owed, g_quiet;

static int archive_for(int kind)
{
    return foe_archive(kind) + (ENEMY_IS_CLASSIC(kind) || kind == ENEMY_CITY_WATCH ? 0 : random_range(0,1));
}

int encounter_pick(int type, int level)
{
    int roll, low, high;
    roll = random_range(1,PERCENT);
    if (roll <= ENC_BAND_NEAR_CHANCE) { low = level-ENC_BAND_NEAR; high = level+ENC_BAND_NEAR; }
    else if (roll <= ENC_BAND_LOW_CHANCE) { low = 0; high = level+ENC_BAND_LOW_HIGH; }
    else { low = 0; high = level > ENC_BAND_WIDE_LEVEL ? ENC_TABLE_LAST : level+ENC_BAND_WIDE_LOW_HIGH; }
    if (low < 0) { low = 0; high = ENC_TABLE_FLOOR_HIGH; }
    if (high > ENC_TABLE_LAST) { low = ENC_TABLE_CEIL_LOW; high = ENC_TABLE_LAST; }
    return foe_encounter(type,random_range(low,high));
}

void encounter_prepare(df_u32 place, int type)
{
    EncounterState *state;
    int i, kind, saved_seed;
    state = encounter_state();
    if (state->place == place) { return; }
    state->place = place;
    saved_seed = random_range(0,RAND_MAX_WATCOM);
    random_seed(place_seed(place));
    /* dungeon_roll_monster_tables rolls the whole land table. Rest takes
     * slots 1..6, not six fresh table draws on every attempted interruption. */
    for (i = 0; i < ENC_TABLE_SIZE; i++) {
        kind = encounter_pick(type,character_state()->level);
        if (i >= ENC_REST_FIRST && i < ENC_REST_FIRST+ENC_REST_CHOICES) { state->choices[i-ENC_REST_FIRST] = kind; }
    }
    /* Original saves rand()'s result, not the generator's internal state.
     * Its unused water table does not affect the restored gameplay stream. */
    random_seed((df_u32)saved_seed);
}

/* What an entity of the dungeon the game made is, packed in its owner: its kind, its picture archive and its frame rate (docs/entities.md, Kept: a row is the whole entity, its look rebuilt from the
 * key and the owner by the revive hook). */
static df_u32 owner_of(int kind, int archive, int rate)
{
    return (df_u32)(kind & OWNER_KIND_MASK) | ((df_u32)(archive & OWNER_ARCHIVE_MASK) << OWNER_ARCHIVE_SHIFT) | ((df_u32)(rate & OWNER_RATE_MASK) << OWNER_RATE_SHIFT);
}

/* How many of the place's kept creatures stand (the original's room for eight at once, now only a cap on them). */
static int kept_here(void)
{
    Entity *pool;
    int n, i, count;

    pool = ent_pool(g_scene, &n);
    count = 0;
    for (i = 0; pool && i < n; i++) {
        if (pool[i].key.thing && (pool[i].flags & ENT_KEPT) && pool[i].key.place == encounter_state()->place) { count++; }
    }
    return count;
}

/* Leave unsearched and nonempty corpses available for looting. Only
 * generated actors have these keys, so quest foes are never reclaimed. */
static int retire_looted(void)
{
    Entity *pool, *corpse;
    df_u32 container;
    int n, i, foe;

    pool = ent_pool(g_scene,&n);
    for (i = 0; pool && i < n; i++) {
        corpse = &pool[i];
        if (!corpse->dead || !(corpse->flags & ENT_KEPT) || corpse->key.place != encounter_state()->place ||
            !ENCOUNTER_THING_IS(corpse->key.thing)) { continue; }
        container = loot_container_find(corpse->key.place,corpse->key.thing);
        if (!container || inventory_rows(container,-1,0,0)) { continue; }
        foe = dungeon_index(corpse);
        if (foe < 0) { continue; }
        dungeon_release_actor(foe);
        keep_forget(corpse->key);
        object_delete(container);
        ent_remove(ent_id(corpse));
        return 1;
    }
    return 0;
}

/* A creature of the place a kept row names, made again: its pictures from the game's art, its key and owner as they were. The engine puts it where it stood, as it was. */
static int revive(const Keep *row, Entity *out)
{
    int kind, archive, rate;

    if (!g_scene || !g_art || !encounter_state()->place || row->key.place != encounter_state()->place || !(row->key.thing & 0x80000000u)) { return 0; }
    kind = (int)(row->owner & OWNER_KIND_MASK); archive = (int)((row->owner >> OWNER_ARCHIVE_SHIFT) & OWNER_ARCHIVE_MASK); rate = (int)((row->owner >> OWNER_RATE_SHIFT) & OWNER_RATE_MASK);
    if (!g_art(kind,archive,out,&rate)) { return 0; }
    out->key = row->key; out->live = 1; out->homed = 0;
    out->flags |= ENT_KEPT | ENT_MOVES; out->residence = ENT_HOME_PLACE; out->owner = row->owner;
    return 1;
}

/* 1 when a walking creature of kind has a floor to stand on at the entity's place, or needs none (encounter.h). */
static int floored(const Entity *e, int kind)
{
    float y;

    return (foe_flags(kind) & FOE_FLAGS_NO_FLOOR) || e->dead || collide_floor_at(g_scene, e->x, e->z, e->y+ENC_FLOOR_UP, e->y-ENC_FLOOR_DOWN, &y);
}

/* A creature with no floor under it is put on the nearest one over it (encounter.h): the column over it band by band, the lowest first. */
static void settle(Entity *e, int kind)
{
    float from, y;

    if (!g_scene || floored(e, kind)) { return; }
    for (from = e->y+ENC_FLOOR_UP; from < e->y+ENC_RESCUE_REACH; from += ENC_RESCUE_BAND) {
        if (collide_floor_at(g_scene, e->x, e->z, from+ENC_RESCUE_BAND, from, &y)) {
            log_print(LOG_INFO, "encounter: a creature with no floor under it (kind %d, y %d) was put on the floor over it (y %d)", kind, (int)e->y, (int)y);
            e->y = y;
            return;
        }
    }
}

/* A kept creature of the place that has no mind yet (just revived, or just made): it joins the dungeon's combat. */
static int adopt(Entity *e)
{
    int kind, archive, rate, foe;

    kind = (int)(e->owner & OWNER_KIND_MASK);
    archive = (int)((e->owner >> OWNER_ARCHIVE_SHIFT) & OWNER_ARCHIVE_MASK); rate = (int)((e->owner >> OWNER_RATE_SHIFT) & OWNER_RATE_MASK);
    settle(e, kind);
    foe = dungeon_add(e,kind,0,rate);
    if (foe < 0) { ent_remove(ent_id(e)); return -1; }
    if (ENEMY_IS_CLASS_ONLY(kind)) { dungeon_variant(foe,archive-ENEMY_ARCHIVE_CLASS); }
    dungeon_loaded(foe);
    return foe;
}

static void adopt_all(void)
{
    Entity *pool;
    int n, i;

    pool = ent_pool(g_scene,&n);
    for (i = 0; pool && i < n; i++) {
        if (pool[i].key.thing && (pool[i].flags & ENT_KEPT) && pool[i].key.place == encounter_state()->place && !dungeon_has(&pool[i])) { adopt(&pool[i]); }
    }
}

static void outdoor_retire(OutdoorActor *actor)
{
    Entity *entity;

    entity = spawn_get(actor->id);
    if (entity) {
        /* A quest's creature let go alive (the leash, the place left) is the quest's to make again (quest_foe_left); one taken out by the quest itself is not live any more. */
        if (!g_quiet && entity->live && !entity->dead && dungeon_quest(actor->foe)) { quest_foe_left(dungeon_quest(actor->foe)); }
        if (!actor->borrowed && g_outdoors->release_art) { g_outdoors->release_art(entity); }
        dungeon_release_actor(actor->foe);
        spawn_remove(actor->id);
    }
    actor->id = 0;
}

/* A load's rows, each made again where it stood once its floor is there (encounter.h, EncounterRoll); those that cannot be within the tries are the quest's to make again, or gone. */
static void back_step(const Camera *camera)
{
    int i, n;

    if (g_back_wait > 0) { g_back_wait--; return; }
    g_back_wait = ENC_BACK_EVERY-1;
    for (i = 0, n = 0; i < g_back_n; i++) {
        /* One that had no place yet at the save takes its place in the line again. */
        if (g_back[i].flags & ENC_BACK_COMING ? !outdoor_place(camera,g_back[i].kind,g_back[i].key.thing) :
                                               !outdoor_spawn(camera,g_back[i].kind,g_back[i].archive,0,g_back[i].key.thing,&g_back[i])) { g_back[n++] = g_back[i]; }
    }
    g_back_n = n;
    if (g_back_n && --g_back_tries <= 0) {
        for (i = 0; i < g_back_n; i++) { quest_foe_left(g_back[i].key.thing); }
        g_back_n = 0;
    }
}

void encounter_fresh(void)
{
    g_quiet = 1; g_back_n = 0; g_back_owed = 0;
}

void encounter_restored(void) { g_back_owed = 1; }

int encounter_owed(void) { return g_back_n; }

void encounter_shift(float dx, float dz)
{
    int i;

    for (i = 0; i < g_back_n; i++) { g_back[i].x -= dx; g_back[i].z -= dz; }
}

int encounter_adopt(SpawnId id, int foe, int kind, int archive)
{
    OutdoorActor *actor;
    int i;

    if (!g_outdoors || !id || foe < 0) { return 0; }
    for (i = 0; i < ENCOUNTERS && g_outdoor_actor[i].id; i++) { }
    if (i == ENCOUNTERS) { return 0; }
    actor = &g_outdoor_actor[i];
    actor->id = id; actor->foe = foe; actor->kind = kind; actor->archive = archive; actor->borrowed = 1;
    return 1;
}

void encounter_update(const Scene *scene, const Camera *camera)
{
    const Entity *entity;
    float dx, dz;
    int i;

    if (!g_outdoors || scene != g_scene || !camera) { return; }
    if (g_back_n) { back_step(camera); }
    /* The one that is coming: a little more of its pictures, and in when they are all there. Then the next in the line. */
    if (g_coming_n) {
        int state = g_outdoors->art_parts(g_coming[0].kind,g_coming[0].archive);

        if (state != ENC_ART_LOADING) {
            /* One a quest asked for that cannot be made after all (no pictures, no spot out of sight) is the quest's to ask for again. */
            if (state != ENC_ART_READY || !outdoor_spawn(camera,g_coming[0].kind,g_coming[0].archive,g_coming[0].settlement,g_coming[0].thing,0)) { quest_foe_left(g_coming[0].thing); }
            g_outdoors->art_parts_end();
            g_coming_n--;
            for (i = 0; i < g_coming_n; i++) { g_coming[i] = g_coming[i+1]; }
        }
    }
    for (i = 0; i < ENCOUNTERS; i++) {
        if (!g_outdoor_actor[i].id) { continue; }
        entity = spawn_get(g_outdoor_actor[i].id);
        /* One the pool no longer has, or one taken out of the world (a quest that ended, its foe placed again: dungeon_remove): its slot is free again. It held the slot for good,
         * and eight of them left no room for any encounter until the place was left. */
        if (!entity) { g_outdoor_actor[i].id = 0; continue; }
        if (!entity->live) { outdoor_retire(&g_outdoor_actor[i]); continue; }
        dx = entity->x-camera->x; dz = entity->z-camera->z;
        if (dx*dx+dz*dz > (float)ENC_OUTDOOR_RETIRE*ENC_OUTDOOR_RETIRE) { outdoor_retire(&g_outdoor_actor[i]); }
    }
}

int encounter_outdoor_actor(const Entity *entity)
{
    int i;

    if (entity && g_outdoors) {
        for (i = 0; i < ENCOUNTERS; i++) {
            if (g_outdoor_actor[i].id && spawn_get(g_outdoor_actor[i].id) == entity) { return 1; }
        }
    }
    return 0;
}

void encounter_close(void)
{
    Entity *pool;
    int n, i;

    if (g_outdoors) {
        /* One still waiting for its pictures does not come: what was read for it is let go while the place's pictures still stand. */
        if (g_coming_n) { g_outdoors->art_parts_end(); }
        /* One a quest asked for that never came (its pictures still being read, or a load's row not made yet) is the quest's to ask for again; not at a session's end (g_quiet). */
        for (i = 0; i < g_coming_n && !g_quiet; i++) { quest_foe_left(g_coming[i].thing); }
        for (i = 0; i < g_back_n && !g_quiet; i++) { quest_foe_left(g_back[i].key.thing); }
        for (i = 0; i < ENCOUNTERS; i++) { if (g_outdoor_actor[i].id) { outdoor_retire(&g_outdoor_actor[i]); } }
        g_outdoors = 0;
    }
    g_coming_n = 0; g_back_n = 0; g_quiet = 0;
    pool = g_scene && g_art ? ent_pool(g_scene,&n) : 0;
    for (i = 0; pool && i < n; i++) {
        if (pool[i].key.thing && (pool[i].flags & ENT_KEPT)) { ent_remove(ent_id(&pool[i])); }
    }
    g_scene = 0; g_art = 0;
}

int encounter_open(const Scene *scene, int (*art)(int, int, Entity *, int *), int rest_encounters)
{
    encounter_close(); g_scene = scene; g_art = art;
    g_rest_encounters = rest_encounters;
    /* A save made here has no creatures of the open sky. */
    g_back_owed = 0;
    if (scene) {
        ent_set_revive_hook(revive);
        ent_place(scene);
        ent_revive_place(scene,0,0,0);
        adopt_all();
    }
    return 1;
}

void encounter_open_outdoors(const Scene *scene, const EncounterOutdoors *world)
{
    int i;

    encounter_close();
    g_scene = scene; g_outdoors = world;
    /* A load's creatures (encounter.h, EncounterRoll): owed once, to the open sky the load opens. */
    if (g_back_owed) {
        for (i = 0; i < ENCOUNTERS; i++) { if (encounter_state()->actor[i].flags & ENC_BACK_USED) { g_back[g_back_n++] = encounter_state()->actor[i]; } }
        g_back_tries = ENC_BACK_TRIES/ENC_BACK_EVERY; g_back_wait = 0;
    }
    g_back_owed = 0;
}

/* A creature put in the dungeon by something other than a rest's table (a quest's foe) or by it: near the player and unseen, or (at != 0) on the floor near a point, where a quest's marker is. It is a kept
 * entity of the place (ENT_KEPT, its key and owner say what it is), a mind joins it to the dungeon's combat. 0 when there is no room or no floor there yet (the chunk is not loaded): the caller tries again. */
/* spawn_find for a creature made round the player: its own level first, then a slope's reach, and the full climb only where there is nothing overhead to land on (ENC_LEVEL_CLIMB). */
static int find_near_player(const Camera *camera, SpawnSpot *want, int open_sky, float *x, float *y, float *z)
{
    float climb = want->climb;
    int found = 0;

    if (climb > ENC_LEVEL_CLIMB) { want->climb = ENC_LEVEL_CLIMB; found = spawn_find(g_scene,camera,want,x,y,z); }
    if (!found && climb > ENC_SLOPE_CLIMB) { want->climb = ENC_SLOPE_CLIMB; found = spawn_find(g_scene,camera,want,x,y,z); }
    want->climb = climb;
    if (!found && (open_sky || climb <= ENC_SLOPE_CLIMB)) { found = spawn_find(g_scene,camera,want,x,y,z); }
    return found;
}

static int place_actor(const Camera *camera, int kind, df_u32 thing, const float *at, float at_climb, int generated, int summoned, int team)
{
    Entity entity, *live;
    SpawnSpot want;
    Body *player;
    int archive, rate;
    float x, y, z;

    if (!g_scene || !g_art || !camera) { return 0; }
    if (generated && encounter_state()->serial >= 0xffffffu) { return 0; }
    archive = archive_for(kind);
    if (!g_art(kind,archive,&entity,&rate)) { return 0; }
    player = move_body(); mem_zero(&want,sizeof(want));
    want.x = at ? at[0] : player->feet[0]; want.y = at ? at[1] : player->feet[1]; want.z = at ? at[2] : player->feet[2];
    if (at) { want.inner = 0; want.outer = ENC_AT_OUTER; want.climb = at_climb; }
    else if (summoned) { want.inner = SUMMON_INNER; want.outer = SUMMON_OUTER; want.climb = SUMMON_CLIMB; }
    else { want.inner = ENC_HIDDEN_INNER; want.outer = ENC_HIDDEN_OUTER; want.climb = ENC_HIDDEN_CLIMB; }
    want.radius = FOE_BODY_RADIUS; want.height = entity.pose[ENTITY_WALK].h[0];
    if (want.height < FOE_BODY_HEIGHT_MIN) { want.height = FOE_BODY_HEIGHT_MIN; }
    if (want.height > FOE_BODY_HEIGHT_MAX) { want.height = FOE_BODY_HEIGHT_MAX; }
    want.flags = (at || summoned ? 0 : SPAWN_UNSEEN) | ((foe_flags(kind) & FOE_FLAGS_NO_FLOOR) ? 0 : SPAWN_DRY);
    /* On a marker the floor is the marker's; round the player it is the player's own level (find_near_player). */
    if (at ? !spawn_find(g_scene,camera,&want,&x,&y,&z) : !find_near_player(camera,&want,0,&x,&y,&z)) { return 0; }
    if (kept_here() >= ENCOUNTERS && !retire_looted()) { return 0; }
    if (generated) { thing = ENCOUNTER_THING | ++encounter_state()->serial; }
    entity.key.place = encounter_state()->place; entity.key.thing = thing;
    entity.x = x; entity.y = y; entity.z = z;
    entity.live = 1; entity.homed = 0;
    entity.flags |= ENT_KEPT | ENT_MOVES; entity.residence = ENT_HOME_PLACE; entity.owner = owner_of(kind,archive,rate);
    keep_restore((Scene *)g_scene,0,0,&entity,1,0,0,0);
    /* A kept row may put it back where nothing holds it up (encounter.h): the spot just found is taken instead. */
    if (!floored(&entity, kind)) { entity.x = x; entity.y = y; entity.z = z; }
    live = spawn_get(spawn_add(g_scene,&entity,0));
    if (!live) { return 0; }
    rate = adopt(live);
    if (rate < 0) { return 0; }
    if (summoned) { dungeon_set_team(rate,team); dungeon_wake(rate); }
    else if (QUEST_FOE_IS(thing) &&
        quest_foe_pacified(QUEST_FOE_NUMBER(thing))) { dungeon_set_pacified(rate,1); }
    return 1;
}

int encounter_try(const Camera *camera)
{
    if (!g_scene || !g_art || !camera) { return 0; }
    return place_actor(camera, encounter_state()->choices[random_range(0,ENC_REST_CHOICES-1)], 0, 0, 0, 1, 0, TEAM_HOSTILE);
}

/* How many more creatures of its own the streamed world has room for. */
static int outdoor_room(void)
{
    int i, room;

    for (i = 0, room = 0; i < ENCOUNTERS; i++) { if (!g_outdoor_actor[i].id) { room++; } }
    return room;
}

/*
 * A quest's creature under the open sky (quest_place_object with no place, qinit.c 293: spawn_find_point(object, 512, 1024), which out of doors is spawn_point_town or
 * spawn_point_wilderness). place_actor makes a kept creature of a place loaded whole and answered 0 here, where there is none: no quest's foe ever came on a street or in
 * the wilds (the ghost and the wraith of S0000977 on Daggerfall's streets, every ambush of op 9). It is an encounter of the streamed world with the quest's key: never in the keep,
 * gone past its leash and with the place, and written by a save with the others (EncounterRoll). Its pictures are read a part a frame where the place can (encounter_coming); 1 then means it is on its way, in the line of those
 * that wait, and 0 that there is no room for it, for the quest to try again.
 */
static int outdoor_place(const Camera *camera, int kind, df_u32 thing)
{
    Coming *coming;
    int settlement;

    if (!g_scene || !camera || !g_outdoors->site || !g_outdoors->art || g_coming_n >= outdoor_room()) { return 0; }
    g_outdoors->site(camera,&settlement);
    if (!g_outdoors->art_parts || !g_outdoors->art_parts_end) { return outdoor_spawn(camera,kind,archive_for(kind),settlement,thing,0); }
    coming = &g_coming[g_coming_n++];
    coming->kind = kind; coming->archive = archive_for(kind); coming->settlement = settlement; coming->thing = thing;
    return 1;
}

/* The rest's "a foe came" flag (encounter.h, encounter_rest_watch). */
static int g_rest_watch, g_rest_came;

void encounter_rest_watch(int on) { g_rest_watch = on != 0; g_rest_came = 0; }
int encounter_rest_came(void) { return g_rest_watch && g_rest_came; }
int encounter_rest_watching(void) { return g_rest_watch; }

int encounter_place(const Camera *camera, int kind, df_u32 thing)
{
    int placed;

    /* The rest is over at its next step: none comes after the first while its hour runs out. */
    if (g_rest_watch && g_rest_came) { return 0; }
    placed = g_outdoors ? outdoor_place(camera, kind, thing) : place_actor(camera, kind, thing, 0, 0, 0, 0, TEAM_HOSTILE);
    if (placed) { g_rest_came = 1; }
    return placed;
}

int encounter_place_at(const Camera *camera, int kind, df_u32 thing, float x, float y, float z, float climb)
{
    float at[3];

    at[0] = x; at[1] = y; at[2] = z;
    return place_actor(camera, kind, thing, at, climb, 0, 0, TEAM_HOSTILE);
}

int encounter_summon(const Camera *camera, int kind, int team)
{
    return place_actor(camera,kind,0,0,0,1,1,team);
}

int encounter_release_soul(const Camera *camera, int kind)
{
    return encounter_summon(camera,kind,TEAM_HOSTILE);
}

/* FALL.EXE climate_categories at 0x179D74 for climates 224–232.
 * The original switch leaves swamp category 3 as the table index. */
static int outdoor_table(int climate, int settlement, int night)
{
    static const df_u8 base[] = {ENC_TABLE_DESERT,ENC_TABLE_DESERT,ENC_TABLE_MOUNTAIN,ENC_TABLE_RAINFOREST,ENC_TABLE_SWAMP,ENC_TABLE_SUBTROPICAL,ENC_TABLE_WOODS,ENC_TABLE_WOODS,ENC_TABLE_HAUNTED};
    int table;

    if (climate < CLIMATE_DESERT || climate > CLIMATE_HAUNTED) { return -1; }
    table = base[climate-CLIMATE_DESERT];
    if (climate == CLIMATE_SWAMP || settlement) { return table; }
    return table + (night ? ENC_TABLE_NIGHT : ENC_TABLE_DAY);
}

int encounter_coming(void) { return g_coming_n != 0; }

/* An encounter of a kind out of doors: made now, or, rolled while walking where the place reads pictures in parts, a moment later (encounter_coming). 1 when it was made. */
static int outdoor_come(const Camera *camera, int kind, int settlement, int activity)
{
    int archive;

    archive = archive_for(kind);
    if (activity != ENCOUNTER_WALK || !g_outdoors->art_parts || !g_outdoors->art_parts_end) { return outdoor_spawn(camera,kind,archive,settlement,0,0); }
    if (!g_coming_n) { g_coming_n = 1; g_coming[0].kind = kind; g_coming[0].archive = archive; g_coming[0].settlement = settlement; g_coming[0].thing = 0; }
    return 0;
}

/* back: a load's row (encounter.h, EncounterRoll), the creature made again where it stood and as it was; 0 for one that comes new. */
static int outdoor_spawn(const Camera *camera, int kind, int archive, int settlement, df_u32 thing, const EncounterRoll *back)
{
    OutdoorActor *actor;
    Entity entity, *live;
    SpawnSpot spot;
    Body *player;
    int i, foe, rate, found = 0;
    float bx = 0, by = 0, bz = 0;

    for (i = 0; i < ENCOUNTERS && g_outdoor_actor[i].id; i++) { }
    if (i == ENCOUNTERS) { return 0; }
    actor = &g_outdoor_actor[i];
    if (back) {
        /* Its place is looked for before its pictures are read: a chunk still to come costs no file. One that needs no floor is put where it was; another on the floor it stood on. */
        bx = back->x; by = back->y; bz = back->z;
        if (!(foe_flags(kind) & FOE_FLAGS_NO_FLOOR)) {
            mem_zero(&spot,sizeof(spot));
            spot.x = back->x; spot.y = back->y; spot.z = back->z; spot.outer = ENC_AT_OUTER; spot.climb = ENC_SLOPE_CLIMB;
            spot.radius = FOE_BODY_RADIUS; spot.height = FOE_BODY_HEIGHT_MIN; spot.flags = SPAWN_DRY; spot.allow = g_outdoors->walkable;
            if (!spawn_find(g_scene,camera,&spot,&bx,&by,&bz)) { return 0; }
        }
    }
    if (!g_outdoors->art(kind,archive,&entity,&rate)) { return 0; }

    player = move_body(); mem_zero(&spot,sizeof(spot));
    spot.x = player->feet[0]; spot.y = player->feet[1]; spot.z = player->feet[2];
    spot.radius = FOE_BODY_RADIUS; spot.height = entity.pose[ENTITY_WALK].h[0];
    if (spot.height < FOE_BODY_HEIGHT_MIN) { spot.height = FOE_BODY_HEIGHT_MIN; }
    if (spot.height > FOE_BODY_HEIGHT_MAX) { spot.height = FOE_BODY_HEIGHT_MAX; }
    spot.flags = (foe_flags(kind) & FOE_FLAGS_NO_FLOOR) ? 0 : SPAWN_DRY;
    /* In a town only on its walking cells, as FALL.EXE's spawn_point_town: a building's shell is free floor out of sight, and one put there was shut in. */
    spot.allow = g_outdoors->walkable;
    if (back) {
        entity.x = bx; entity.y = by; entity.z = bz; found = 1;
    } else if (settlement) {
        /* spawn_point_town: out of the player's sight, the street's own within 384..768 (mplace.c 423), a quest's within 512..1024 (qinit.c 299). */
        spot.inner = thing ? ENC_QUEST_INNER : ENC_HIDDEN_INNER; spot.outer = thing ? ENC_QUEST_OUTER : ENC_HIDDEN_OUTER; spot.climb = ENC_HIDDEN_CLIMB;
        spot.flags |= SPAWN_UNSEEN;
    } else {
        spot.x += ENC_AHEAD*df_sin(camera->yaw); spot.z += ENC_AHEAD*df_cos(camera->yaw);
        spot.outer = ENC_AHEAD_RING; spot.climb = ENC_AHEAD_CLIMB;
    }
    /* In a settlement a roof is overhead; in the wilds the land may rise as far as the full climb. */
    if (!back) { found = find_near_player(camera,&spot,!settlement,&entity.x,&entity.y,&entity.z); }
    if (found) {
        entity.live = 1; entity.flags |= ENT_MOVES;
        actor->id = spawn_add(g_scene,&entity,0);
        live = spawn_get(actor->id);
        if (live) {
            if (back) { dungeon_next_summoned(back->flags & ENC_BACK_SUMMONED); dungeon_next_transformed(back->flags & ENC_BACK_TRANSFORMED); }
            foe = dungeon_add(live,kind,0,rate);
            if (back) { dungeon_next_summoned(0); dungeon_next_transformed(0); }
            if (foe >= 0) {
                actor->foe = foe; actor->kind = kind; actor->archive = archive; actor->borrowed = 0;
                if (ENEMY_IS_CLASS_ONLY(kind)) { dungeon_variant(foe,archive-ENEMY_ARCHIVE_CLASS); }
                dungeon_loaded(foe);
                /* The quest's own: its kills and blows are the quest's events, and a foe the quest made peaceful stays so. */
                if (thing) { dungeon_set_quest(foe,thing); }
                if (back ? (back->flags & ENC_BACK_PACIFIED) != 0 : thing && quest_foe_pacified(QUEST_FOE_NUMBER(thing))) { dungeon_set_pacified(foe,1); }
                if (back) {
                    if (back->flags & ENC_BACK_ALLY) { dungeon_set_team(foe,TEAM_PLAYER); }
                    dungeon_put_back(foe,back->health,back->maximum,(back->flags & ENC_BACK_AWAKE) != 0,back->give_up);
                }
                return 1;
            }
            spawn_remove(actor->id);
            actor->id = 0;
        }
    }
    if (g_outdoors->release_art) { g_outdoors->release_art(&entity); }
    return 0;
}

int encounter_crime_kind(int k)
{
    static const int thieves[ENC_CRIME_KINDS] = { ENEMY_FIRST_CLASS + CLASS_THIEF, ENEMY_FIRST_CLASS + CLASS_BURGLAR, ENEMY_FIRST_CLASS + CLASS_ROGUE };

    return k >= 0 && k < ENC_CRIME_KINDS ? thieves[k] : thieves[0];
}

int encounter_minute(const Scene *scene, const Camera *camera, df_u32 minute, int activity)
{
    int climate, night, settlement, table, kind, tries;

    if (!g_scene || scene != g_scene || !camera || activity == ENCOUNTER_LOITER || minute%ENC_ROLL_MINUTES) { return 0; }
    if (!g_outdoors) {
        return g_rest_encounters && activity == ENCOUNTER_REST && random_range(0,ENC_CHANCE_DAY) == 0 && encounter_try(camera);
    }
    if (!g_outdoors->site || !g_outdoors->art) { return 0; }
    /* encounter_tick: none comes while the player stands in the land's water (D_001962A0, mplace.c 382). */
    if (move_wading()) { return 0; }
    climate = g_outdoors->site(camera,&settlement);
    minute %= MINUTES_PER_DAY;
    night = minute < (df_u32)DAWN_MINUTE || minute > (df_u32)DUSK_MINUTE;
    if (climate == CLIMATE_OCEAN || (settlement && !night)) { return 0; }
    /*
     * Graveyards by night (encounter.h, ours): the crypt's dead among the stones, three times as often. Inside the graveyard's own blocks the
     * site says settlement (every location with blocks is one to hold_outdoor_site), so the settlement's own roll is not asked first: a
     * test for !settlement here left the stones themselves without their dead (docs/fixed-bugs.md).
     */
    if (night && g_outdoors->graveyard && additions_on()) {
        int region, index;

        if (g_outdoors->graveyard(camera,&region,&index) && !quest_location_in_use(region,index)) {
            if (random_range(0,(ENC_CHANCE_NIGHT + 1) / ENC_GRAVEYARD_TIMES - 1) != 0) { return 0; }
            for (tries = 0; tries < ENC_DAY_REROLLS; tries++) {
                kind = encounter_pick(ENC_TABLE_GRAVEYARD,character_state()->level);
                /* Placed as a settlement's are: unseen, round the player, on the ground's own level. */
                if (!ENEMY_IS_CLASS(kind) && foe_category(kind) == FOE_UNDEAD) { return outdoor_come(camera,kind,1,activity); }
            }
            return 0;
        }
    }
    /* A crime wave holds in the region: the night's settlement draws thieves, twice as often (docs/game-events.md 8.3). */
    if (settlement && night && events_crime_wave(game_state()->region)) {
        if (random_range(0,(ENC_CHANCE_NIGHT + 1) / ENC_CRIME_TIMES - 1) != 0) { return 0; }
        return outdoor_come(camera,encounter_crime_kind(random_range(0,ENC_CRIME_KINDS - 1)),settlement,activity);
    }
    table = outdoor_table(climate,settlement,night);
    if (table < 0 || random_range(0,night ? ENC_CHANCE_NIGHT : ENC_CHANCE_DAY) != 0) { return 0; }
    for (tries = 0; tries < ENC_DAY_REROLLS; tries++) {
        kind = encounter_pick(table,character_state()->level);
        if (night || (kind != ENEMY_GHOST && kind != ENEMY_WRAITH)) { return outdoor_come(camera,kind,settlement,activity); }
    }
    return 0;
}

/* Before the place is left or a save is written: every kept creature into the keep table (rows made 2, filed under the place), which a save holds. */
void encounter_capture(void)
{
    EncounterRoll *row, *table = encounter_state()->actor;
    const Entity *entity;
    int i, n, foe;

    if (g_scene && g_art) { ent_keep_now((Scene *)g_scene,0,0,0,0); }
    /* The open sky's creatures (encounter.h, EncounterRoll): a row for each one alive, then those a load still owes, then a quest's still waiting for its pictures. */
    mem_zero(table,sizeof(encounter_state()->actor));
    if (!g_outdoors) { return; }
    for (i = 0, n = 0; i < ENCOUNTERS && n < ENCOUNTERS; i++) {
        entity = g_outdoor_actor[i].id ? spawn_get(g_outdoor_actor[i].id) : 0;
        foe = g_outdoor_actor[i].foe;
        if (!entity || !entity->live || entity->dead || dungeon_health(foe) <= 0) { continue; }
        row = &table[n++];
        row->key.thing = dungeon_quest(foe); row->kind = g_outdoor_actor[i].kind; row->archive = g_outdoor_actor[i].archive;
        row->x = entity->x; row->y = entity->y; row->z = entity->z;
        row->health = dungeon_health(foe); row->maximum = dungeon_max_health(foe);
        /* Within what a save's reader takes (state.c, encounters_valid): a row past it would have the whole save refused. */
        if (row->health > ENC_BACK_HEALTH_MOST) { row->health = ENC_BACK_HEALTH_MOST; }
        if (row->maximum < row->health) { row->maximum = row->health; }
        if (row->maximum > ENC_BACK_HEALTH_MOST) { row->maximum = ENC_BACK_HEALTH_MOST; }
        row->flags = ENC_BACK_USED | (dungeon_team(foe) == TEAM_PLAYER ? ENC_BACK_ALLY : 0) | (dungeon_summoned(foe) ? ENC_BACK_SUMMONED : 0) |
                     (dungeon_transformed(foe) ? ENC_BACK_TRANSFORMED : 0) | (dungeon_is_pacified(foe) ? ENC_BACK_PACIFIED : 0) | (dungeon_awake(foe) ? ENC_BACK_AWAKE : 0);
        row->give_up = dungeon_give_up(foe);
    }
    for (i = 0; i < g_back_n && n < ENCOUNTERS; i++) { table[n++] = g_back[i]; }
    for (i = 0; i < g_coming_n && n < ENCOUNTERS; i++) {
        if (!g_coming[i].thing) { continue; }
        row = &table[n++];
        row->key.thing = g_coming[i].thing; row->kind = g_coming[i].kind; row->archive = g_coming[i].archive; row->flags = ENC_BACK_USED | ENC_BACK_COMING;
    }
}
