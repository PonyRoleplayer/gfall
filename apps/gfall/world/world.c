#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/moonsky.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/travel/actions.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/ui/words.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/places/dunstream.h"
#include "game/dagger/play/quests/quest.h"
#include "../seam.h"
#include "../screen/screen.h"

#include "engine/core/mem.h"
#include "engine/sound/sound.h"
#include "engine/sound/ambience.h"
#include "game/dagger/tables/sounds.h"
#include "engine/scene/collide.h"
#include "engine/scene/light.h"
#include "engine/scene/stream.h"

#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/tables/holidaydefs.h"
#include "game/dagger/places/wres.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/formats/worldmap.h"

#include "game/dagger/places/place.h"

#include "world.h"
#include "internal.h"
#include "../buildings/buildings.h"
#include "../people/people.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/places/people.h"
#include "../quests/hooks.h"
#include "../error.h"
/*
 * doors.c's kludge_fix_dungeon_door is not re-coded. The hold's doors
 * are the ones world_load already built. A disagreement with the decomp
 * stays a disagreement for this slice.
 *
 * quests_start_initial is not called. See play/character/chargen.h.
 */
/*
 * The place that is open (split on 2026-11-29: this file opens, lands in, steps and closes it; art.c has its creatures' pictures, piles.c its treasures and piles, arrows.c the arrows in
 * flight, summon.c the creatures made while playing, transport.c the mounts and the ship; internal.h is what they share).
 */
#define MARKS 1024

World *hold_world;
int hold_open;
Dungeon hold_data;
Level hold_level;
static PlaceWhere g_saved_where;
static void magic_lighting(int enabled);
static int seam_world_art(void);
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
    hold = hold_data;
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

/* The TEXTURE files a place loaded whole keeps read at once: twice the largest (961 KB) and room for a few of the usual 35 KB, so the kind whose sheets are being read is not given back
 * mid-way (ENGINE's sizing, 2026-11-28). */
#define HOLD_TEXTURE_FILE_BYTES (2u * 1024u * 1024u)
/* The entity rows lifted out of the keep for a place change, put back once the place is built: as many as the keep held (grown, never capped). */
static Keep *g_entity_keeps;
/* Its own heap (grown by doubling, the old block freed) and its first size in rows. */
static MemHeap *g_entity_keep_heap;
#define ENTITY_KEEPS_FIRST 256
static int g_entity_keep_cap;
static int g_entity_keep_count;
/* HOLD_ART_RADIUS (seam.h): a creature's pictures are read when it is within it of the camera; the world's own walk and idle sheets under this budget of milliseconds a frame. */
#define HOLD_ART_BUDGET_MS 2.0f

static int hold_actions(void)
{
    static ActionInfo actions[ACTIONS];
    static int next[ACTIONS];
    const ModelAct *raw;
    ActionInfo *out;
    int i, j, count, block;

    count = 0;
    for (i = 0; i < world_model_count(hold_world); i++) {
        raw = world_model_action(hold_world,i,&block);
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
        for (j = 0; j < hold_level.scene.nmovers; j++) {
            if (hold_level.scene.movers[j].model == i) { out->mover = j; out->key = hold_level.scene.movers[j].key; break; }
        }
    }
    for (i = 0; i < count; i++) {
        if (next[i] < 0) { continue; }
        for (j = 0; j < count; j++) {
            if ((actions[i].key.thing >> 24) == (actions[j].key.thing >> 24) &&
                (actions[j].key.thing & 0xffffffu) == (df_u32)next[i]) { actions[i].next = j; break; }
        }
    }
    return actions_open(&hold_level.scene,actions,count);
}

/* 1 while the player stands in a dungeon's palace block (hold_palace, below). */
static int g_palace;

/* The town of the region events' last arrival line (announce_events): -1 for none, out of a town or at a session's start. */
static int g_events_region = -1, g_events_index = -1;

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
    if (!changing) { gfall_people_session(); gfall_building_session(restoring); g_events_region = g_events_index = -1; }
    /* The place before's palace song goes with it. */
    if (g_palace) { g_palace = 0; ambience_set_song(0); }
    if (changing && hold_open) {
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
    hold_open = travel_open(&hold_level,1);
    hold_world = travel_whole_world();
    {
        int i;
        for (i = 0; i < g_entity_keep_count; i++) { keep_put(&g_entity_keeps[i]); }
    }
    if (!hold_open) { gfall_error(travel_error()); return 0; }
    world_restore(); travel_capture();
    if (!hold_world) {
        if (x) { *x = 0; } if (y) { *y = WALK_EYE; } if (z) { *z = 0; }
        actions_open(&hold_level.scene,0,0);
        return 1;
    }
    hold_data = *travel_place_data();
    keep_restore(&hold_level.scene,0,0,(Entity *)hold_level.scene.entities,hold_level.scene.nentities,0,0,0);
    {
        int kind[FOES], passive[FOES], rates[FOES], i;
        for (i = 0; i < hold_level.scene.nentities && i < FOES; i++) {
            kind[i] = world_entity_kind(hold_world,i,&passive[i]);
            rates[i] = gfall_creature_rate(world_entity_archive(hold_world,i));
        }
        dungeon_open(&hold_level.scene,kind,passive,rates);
        for (i = 0; i < hold_level.scene.nentities && i < FOES; i++) {
            if (kind[i] >= 128 && kind[i] < 146) {
                dungeon_variant(i,world_entity_archive(hold_world,i)-432);
            }
        }
    }
    if (!hold_treasures()) { gfall_error("Cannot build the Hold treasure containers"); return 0; }
    if (!hold_actions()) { return 0; }
    if (!encounter_open(&hold_level.scene,hold_spawn_art,world_where()->where.kind == WHERE_DUNGEON)) {
        gfall_error("Cannot restore encounters"); return 0;
    }
    /* A dungeon loaded: the foes of the quests placed in it are made (func_0004C759 links them as a location loads). */
    if (world_where()->where.kind == WHERE_DUNGEON) { quest_location_loaded(world_where()->where.region, gfall_quest_outside()); }
    world_start(hold_world, &sx, &sy, &sz, &yaw, &pitch);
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
    const Faction *province;
    Words words = {0};
    char text[1024];
    int holiday, kind;

    holiday = holiday_today(game_state()->minutes, world->where.region);
    if (!holiday) { return; }
    kind = worldmap_location_type(world->px, world->py);
    if (kind < 0 || kind == WORLDMAP_DUNGEON_LABYRINTH || kind >= (int)(sizeof(types) / sizeof(types[0]))) { return; }

    province = faction_province_of(world->where.region);
    words.region = province ? province->name : "";
    words.city = worldmap_location_name(worldmap_location_id(world->px, world->py));
    words.location_type = types[kind];
    words.ruler_title = gfall_region_ruler_title(world->where.region);
    words_use(&words);
    words_expand(words_state(TEXT_HOLIDAY_FIRST + holiday), text, sizeof(text));
    words_use(0);
    possessions_message(text, 0);
}

/*
 * The region's events on arrival (docs/game-events.md 9): the board's lines of its events said as a notice, after the holiday's when both; once a visit, whether the player came by a passage,
 * a journey or on foot from the wilds (each world frame looks), a visit ending when the player is out of a town or a session begins. And a crime wave's thieves held while the player is in
 * its town (8.3): every pose of both archives of the Thief, the Burglar and the Rogue, read when the street opens, under its loading, so the first that comes reads nothing; let go when the
 * place closes. Walked into from the wilds, the thieves are read when one comes, as any encounter's: a stream's frame takes no such read.
 */
#define CRIME_ARCHIVES (ENC_CRIME_KINDS * 2)
static Entity g_thief_art[CRIME_ARCHIVES];
static int g_thief_held;

static void thieves_release(void)
{
    int i;

    for (i = 0; i < g_thief_held; i++) { hold_streamed_foe_release(&g_thief_art[i]); }
    g_thief_held = 0;
}

static void thieves_hold(void)
{
    int k, gender, rate;

    thieves_release();
    for (k = 0; k < ENC_CRIME_KINDS; k++) {
        for (gender = 0; gender < 2; gender++) {
            int kind = encounter_crime_kind(k);

            if (hold_streamed_foe_art(kind, foe_archive(kind) + gender, &g_thief_art[g_thief_held], &rate)) { g_thief_held++; }
        }
    }
}

int gfall_thieves_held(void) { return g_thief_held; }

/* opened: the street has just opened (a passage, a journey, a building left), the thieves may be read. */
static void announce_events(int opened)
{
    char text[RUMOUR_TEXT * 4];
    int visit, region, index;

    /* In a town now: the town of the map pixel the player stands on. */
    if (!events_town_underfoot(&region, &index)) {
        g_events_region = g_events_index = -1;
        return;
    }
    visit = region != g_events_region || index != g_events_index;
    g_events_region = region; g_events_index = index;
    if (!events_on()) { return; }
    if (visit && politics_events_board(region, text, (int)sizeof(text)) > 0) { possessions_message(text, 0); }
    if (opened && events_crime_wave(region)) { thieves_hold(); }
}

int seam_land(Camera *camera, int restoring, int changing)
{
    TravelPose at;
    MotionState motion;
    int ox, oz, sx, sz;

    /* gfx_prepare has now opened the streamed texture cache for these uploads. */
    if (!hold_world && !seam_world_art()) {
        gfall_error("Cannot prepare world gameplay pictures");
        return 0;
    }
    travel_land(&hold_level,camera,WALK_EYE,&at);
    if (restoring && world_where()->where.kind == WHERE_WORLD) {
        stream_origin(&ox,&oz);
        magic_shift((ox-g_saved_where.origin_x)*STREAM_CHUNK,(oz-g_saved_where.origin_z)*STREAM_CHUNK);
        /* The creatures the load owes the open sky stood in the save's frame too (encounter.h, EncounterRoll). */
        encounter_shift((ox-g_saved_where.origin_x)*STREAM_CHUNK,(oz-g_saved_where.origin_z)*STREAM_CHUNK);
        /* And the street's fighters it owes (law.h, StreetRoll). */
        law_shift((ox-g_saved_where.origin_x)*STREAM_CHUNK,(oz-g_saved_where.origin_z)*STREAM_CHUNK);
    }
    if (!restoring && !changing && hold_world && world_where()->where.kind == WHERE_DUNGEON) { marker6(&at.x,&at.y,&at.z); }
    if (!(restoring && game_state()->motion_valid)) {
        /* A start marker is where the original's eye stood, some 46 units over the floor; our eye is WALK_EYE over the feet, so the feet came out up to 36 units under the floor: the body
         * was caught there, low and not on the ground (no rest, no jump), until the first step lifted it out. That was the arrival in 126 of the 4,232 dungeons (a sweep of them all,
         * 2026-11-29). The feet go on the floor that lies between the marker and where they would have been. */
        float feet = at.y-WALK_EYE, floor;

        if (collide_floor_at(&hold_level.scene,at.x,at.z,at.y,feet-WALK_STEP,&floor) && floor > feet) { at.y = floor+WALK_EYE; }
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
    /*
     * A load arrives at the weather its save was made in, at once (GameState.weather, the odds' kind and never the event mood's own fog). The fog this game held is let go
     * first (gfall_event_mood_forget): the event mood forces it again on the next frame where the loaded game has its reason (the witches' burning, the morning mist).
     */
    if (restoring) { gfall_event_mood_forget(); weather_set(game_state()->weather); }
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
        announce_events(1);
        gfall_building_room_lines(&world_where()->where);
    }
    return 1;
}

void seam_close_hold(void)
{
    float x, y, z, yaw;

    if (!hold_open) { return; }
    gfall_building_left();
    gfall_shelves_left();
    maps_close();
    ground_close();
    magic_lighting(0);
    magic_close();
    encounter_close();
    thieves_release();
    hold_art_close();
    actions_close();
    /* No queued arrival may carry a position into a newly loaded place. */
    interact_teleport(&x,&y,&z,&yaw);
    interact_set_body(0);
    dungeon_close();
    hold_arrows_close();
    weapon_cancel();
    gfall_screen_leave_world();
    sound_stop_all();
    texture_cache_clear();
    hold_world = 0; hold_open = 0;
    hold_piles_close();
    travel_drop();
    mem_zero(&hold_level, sizeof(hold_level));
}

int seam_capture_world(void)
{
    if (!hold_open) { return 0; }
    world_capture();
    actions_capture();
    encounter_capture();
    /* The street's fighters, the watch and the class people who turned (law.h, StreetRoll). */
    law_capture();
    travel_keep_now();
    keep_save(&hold_level.scene,0,hold_level.scene.nmovers,hold_level.scene.entities,hold_level.scene.nentities,0,0,0);
    return state_capture_world();
}

void seam_creatures(const Camera *cam)
{
    ground_frame(cam);
    hold_arrows();
    if (!hold_world) {
        return;
    }
    hold_dropped_piles();
    magic_lighting((character_state()->conditions & 16) != 0);
    /* The world's walk and idle sheets first; a frame it reads none for, the action sheets get their step. */
    if (!world_creatures_step(hold_world, cam, HOLD_ART_RADIUS, HOLD_ART_BUDGET_MS)) { hold_action_art_step(cam, HOLD_ART_RADIUS); }
    hold_art_adopt();
    {
        int i;
        for (i = 0; i < dungeon_count(); i++) {
            if ((i < hold_art_placed() ? dungeon_loaded_marker(i) : dungeon_loaded(i)) && dungeon_entity(i)->dead) { hold_piles_stale(); }
        }
    }
    hold_dropped_piles();
    hold_art_images();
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
    /* The moons' pictures, if this place has a sky, before night needs them in a frame of play. */
    moonsky_place(hold_open && hold_level.sky != 0);
    if (!hold_world || hold_level.streamed) { return; }
    world_creatures_step(hold_world, cam, HOLD_ART_RADIUS, 0.0f);
    seam_creatures(cam);
    for (step = 0; step < HOLD_PRIME_STEPS && hold_action_art_step(cam, HOLD_PRIME_RADIUS); step++) { }
}

/* A page or a message is up and the world stands still: the time goes to reading creature pictures, so they are in when play goes on. */
void seam_idle_load(const Camera *cam)
{
    if (!hold_world || hold_level.streamed) { return; }
    if (!world_creatures_step(hold_world, cam, HOLD_ART_RADIUS, HOLD_ART_BUDGET_MS)) { hold_action_art_step(cam, HOLD_ART_RADIUS); }
}

Level *seam_level(void)
{
    return hold_open ? &hold_level : 0;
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

static int seam_world_art(void)
{
    static const EncounterOutdoors outdoors = { hold_outdoor_site, hold_streamed_foe_art, hold_streamed_foe_release,
                                                hold_streamed_foe_art_parts, hold_streamed_foe_art_parts_end, hold_outdoor_graveyard, wild_walkable };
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
        ground_open(&hold_level.scene,piles,wide,high);
    }
    object_edit(WORLD_ROOT)->place_key = GROUND_KEY_BIT;
    /* The crowd's dice start from the game's own, which a save holds: the street a load draws is the save's, whatever was played before (people.h, people_seed). */
    people_seed(game_state()->random);
    gfall_street_open();
    gfall_overheard_open();
    dungeon_open_street(&hold_level.scene); dungeon_blood(-1,-1);
    encounter_open_outdoors(&hold_level.scene,&outdoors);
    hold_arrow_model_stream();
    return 1;
}
int seam_next_world(void) { return travel_next_is_world(); }
/*
 * A castle's palace block inside a dungeon (world_block_special): while the player stands in one the song is the palace's and the dungeon's noises are not heard, as FALL.EXE has it
 * (run_00077B9E.c 136, click.c 1228); out of it the dungeon's own song and noises come back.
 */
static void hold_palace(void)
{
    int in = hold_open && world_where()->where.kind == WHERE_DUNGEON && world_block_special(hold_world, move_body()->feet[0], move_body()->feet[2]) != 0;

    if (in == g_palace) { return; }
    g_palace = in;
    ambience_set_song(in ? sounds_palace() : 0);
    world_set_noises(hold_world, !in);
}

void seam_world_step(Camera *camera, float seconds)
{
    float dx, dz;

    gfall_people_set_camera(camera);
    gfall_street_tick(seconds);
    gfall_overheard_step(camera, seconds);
    gfall_building_frame();
    hold_palace();
    /* The town's song follows the map pixel, which travel_capture moves: after it outdoors, at once indoors. */
    if (!hold_open || !hold_level.streamed) { gfall_event_mood_step(); return; }
    travel_update(camera,1,2,seconds,&dx,&dz);
    if (dx || dz) {
        move_shift(dx,dz); dungeon_shift(dx,dz);
        magic_shift(dx,dz); encounter_shift(dx,dz); law_shift(dx,dz);
    }
    travel_capture();
    gfall_event_mood_step();
    /* Into a town on foot is an arrival too; out of one ends the visit. */
    announce_events(0);
}
int seam_world_needs_reload(void) { return hold_open && travel_must_reload(); }
void seam_world_reload(Camera *camera) { if (seam_world_needs_reload()) { travel_reload(camera); } }
