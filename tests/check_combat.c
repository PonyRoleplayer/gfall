#include "check_state.h"
#include "check_combat.h"
#include "check_doors.h"
#include "check_magic.h"
#include "check_util.h"
#include "engine/scene/collide.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/formats/rdb.h"
#include "game/dagger/places/dunstream.h"
#include "../apps/gfall/seam.h"
#include "game/dagger/play/combat/anim.h"
#include "game/dagger/play/combat/ai.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/cheats.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/combat/dungeon_internal.h"
#include "game/dagger/play/combat/foegear.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/tables.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/gamelists.h"
#include "game/dagger/tables/lists.h"
#include "engine/ui/cmd.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/items/describe.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/magic/magicitem.h"
#include "game/dagger/play/magic/potion.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/character/chargen.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/quests/quest.h"
#include "engine/core/mem.h"
#include "engine/scene/walker.h"
#include "engine/scene/keep.h"
#include "engine/ui/pic.h"
#include "engine/ui/cmd.h"
#include "engine/sound/sound.h"
#include "engine/sound/music.h"
#include "engine/sound/ambience.h"
#include "game/dagger/formats/texture.h"
#include "engine/assets/level.h"
#include "engine/assets/vfs.h"
#include "engine/platform/fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

int seam_open_hold(float *x, float *y, float *z);
int seam_capture_world(void);
void seam_creatures(const Camera *camera);
void seam_close_hold(void);
int seam_creature_archive(int index);
Level *seam_level(void);
const df_u8 *seam_weapon_screen(const df_u8 **palette);
void check_game_draw_reset(void);
int check_game_draw_count(void);

static TestSnapshot g_before;
static Scene g_scene;
static Entity g_entity[2];
static Instance g_model[2];
static Mesh g_mesh[2];
static Tri g_tri[4];
static Camera g_cam;
static int g_arena_version;
static const int g_kind[2] = {0,0}, g_passive[2] = {1,1}, g_rate[2] = {71,71};

static void preview(const char *name)
{
    FILE *file;
    const df_u8 *pixels, *palette;
    char path[100];
    int i, opaque;
    check_game_draw_reset(); weapon_draw();
    pixels = seam_weapon_screen(&palette);
    check_expect(pixels && check_game_draw_count(),"the real CIF weapon frame fits beside the HUD on the fake Voodoo");
    if (!pixels) { return; }
    opaque = 0;
    snprintf(path,sizeof(path),"build/gfall-weapon-%s.ppm",name);
    file = fopen(path,"wb"); if (!file) { return; }
    fprintf(file,"P6\n320 200\n255\n");
    for (i = 0; i < 64000; i++) { fwrite(palette+pixels[i]*3,1,3,file); opaque += pixels[i] != 0; }
    fclose(file);
    check_expect(opaque > 100,"weapon art contains decoded sprite pixels");
}

static void arena(int wall)
{
    int i, k;
    static const float points[4][3][3] = {
        {{-1000,0,-1000},{1000,0,-1000},{1000,0,1000}},
        {{-1000,0,-1000},{1000,0,1000},{-1000,0,1000}},
        {{-100,0,30},{100,0,30},{100,200,30}},
        {{-100,0,30},{100,200,30},{-100,200,30}}
    };
    mem_zero(&g_scene,sizeof(g_scene)); mem_zero(g_mesh,sizeof(g_mesh));
    mem_zero(g_model,sizeof(g_model)); mem_zero(g_tri,sizeof(g_tri));
    for (i = 0; i < 4; i++) {
        for (k = 0; k < 3; k++) {
            g_tri[i].x[k] = points[i][k][0]; g_tri[i].y[k] = points[i][k][1]; g_tri[i].z[k] = points[i][k][2];
        }
    }
    for (i = 0; i < 2; i++) {
        g_mesh[i].tris = &g_tri[i*2]; g_mesh[i].ntris = 2;
        g_model[i].mesh = &g_mesh[i]; g_model[i].m[0] = g_model[i].m[4] = g_model[i].m[8] = 1;
        entity_init(&g_entity[i]);
        g_entity[i].live = 1; g_entity[i].radius = 12;
        g_entity[i].z = i ? 600 : 60; g_entity[i].x = i ? 600 : 0;
        g_entity[i].key.place = 0x40000001u; g_entity[i].key.thing = 0x100u+i;
        g_entity[i].pose[ENTITY_WALK].slot[0] = 0;
        g_entity[i].pose[ENTITY_WALK].w[0] = 40; g_entity[i].pose[ENTITY_WALK].h[0] = 60;
    }
    g_mesh[0].ex = g_mesh[0].ez = 1000;
    g_mesh[1].ex = g_mesh[1].ey = g_mesh[1].cy = 100; g_mesh[1].cz = 30;
    g_scene.models = g_model; g_scene.nmodels = wall ? 2 : 1;
    g_scene.entities = g_entity; g_scene.nentities = 2; g_scene.version = ++g_arena_version;
    keep_clear(); dungeon_open(&g_scene,g_kind,g_passive,g_rate);
    for (i = 0; i < 2; i++) { dungeon_loaded(i); }
    move_init(); move_place(0,WALK_EYE,0,0);
    camera_set(&g_cam,0,60,0,0,0);
}

static void rules(void)
{
    FighterInfo a, t;
    Anim anim;
    int i, strikes;
    mem_zero(&a,sizeof(a)); mem_zero(&t,sizeof(t));
    a.health = a.maximum = t.health = t.maximum = 100;
    a.level = 1; a.race = 0; t.race = 0; t.armor[0] = 30;
    for (i = 0; i < ATTRS; i++) { a.attribute[i] = t.attribute[i] = 50; }
    check_expect(attack_chance(&a,&t,50,5,0,0,0,100) == 70,
                 "original hit chance: skill + armor + 40 - 50");
    a.skill[20] = 40;
    check_expect(attack_chance(&a,&t,50,5,0,0,0,100) == 60,
                 "byte-matched attack uses the attacker's Dodging");
    t.to_hit_against = 5;
    check_expect(attack_chance(&a,&t,50,5,0,0,0,100) == 55, "the biography's TH is taken off the chance to hit the player");
    t.to_hit_against = 0;
    check_expect(attack_chance(&a,&t,1000,5,0,0,0,100) == 97 &&
                 attack_chance(&a,&t,-1000,5,0,0,0,100) == 3,"hit chance clamps to 3..97");
    check_expect(attack_damage(&a,&t,5,1,4,0,5) == 9,"a downward swing adds four damage");
    check_expect(swing_hit(weapon_sector(0,-100)) == 10 &&
                 swing_damage(weapon_sector(0,-100)) == -4 &&
                 swing_hit(weapon_sector(0,100)) == -10 &&
                 swing_damage(weapon_sector(0,100)) == 4,"up/down gestures preserve the original tradeoffs");
    check_expect(weapon_delay(50) == 195 && bow_delay(50) == 1500,"Speed controls the original melee and bow delays");
    check_expect(foe_def(0)->dice == 1 && foe_def(0)->hp_bonus == 8 &&
                 foe_def(0)->minimum[0] == 1 && foe_def(0)->maximum[0] == 4 &&
                 foe_def(2)->armor == -20,"monster data preserves d8 health, WORD damage pairs and signed armor");
    anim_start(&anim,foe_script(0),8); strikes = 0;
    for (i = 0; i < 20 && !anim.ended; i++) {
        if (anim_tick(&anim) & 1) { strikes++; check_expect(anim.frame == 3,"rat strike is attached to original ASCR frame 3"); }
    }
    check_expect(strikes == 1 && anim.ended,"rat attack script strikes once then returns to idle");
    anim_start(&anim,foe_script(9),8); strikes = 0;
    for (i = 0; i < 25 && !anim.ended; i++) { if (anim_tick(&anim) & 1) { strikes++; } }
    check_expect(strikes == 2,"werewolf ASCR retains both attack events");
}

/* A creature this far off its 64-unit corridor line (under NAV_SNAP) is snapped onto it. */
#define CENTRE_OFF 3.0f
static void ai_rules(void)
{
    static TestSnapshot before;
    MotionState motion, before_motion;
    Mind mind;
    Body body;
    Entity entity;
    float target[3];
    df_u32 uses, random;
    int i, blocked;

    check_capture(&before); move_capture(&before_motion); motion = before_motion;
    character_state()->skill[16] = 100;
    uses = game_state()->skill_uses[16];
    check_expect(!ai_stealth(0,1024,0) && game_state()->skill_uses[16] == uses+1,
                 "original stealth chance uses distance and trains once in an even game minute");
    random = game_state()->random;
    check_expect(ai_stealth(1,600,0) && game_state()->random == random &&
                 game_state()->skill_uses[16] == uses+1,"other creatures share the minute's stealth check");
    state_pass_minutes(1); random = game_state()->random;
    check_expect(!ai_stealth(0,600,0) && game_state()->random == random,
                 "quiet movement skips odd-minute stealth rolls");
    motion.vx = 200; motion.vz = 0; move_restore(&motion);
    check_expect(ai_stealth(0,600,1),"fast movement reveals an already encountered player");
    check_expect(ai_octant(1,2) == 0 && ai_octant(2,1) == 1 &&
                 ai_octant(1,-2) == 2 && ai_octant(2,-1) == 3 &&
                 ai_octant(-2,-1) == 4 && ai_octant(-1,-2) == 5 &&
                 ai_octant(-2,1) == 6 && ai_octant(-1,2) == 7,
                 "all original navigation octants preserve dominant-axis and quadrant selection");
    check_expect(ai_turn(2016,32,64) == 32 && ai_turn(0,512,64) == 64 &&
                 ai_angle(2040,8) == 16,"creatures turn gradually across the angle wrap");
    arena(1); g_scene.nentities = 0; g_scene.version = ++g_arena_version;
    mem_zero(&mind,sizeof(mind)); entity_init(&entity);
    entity.yaw = DF_TAU/2; mind.detected = 1;
    body_init(&body,12,60,12,40); body_place(&body,0,0,60);
    target[0] = 0; target[1] = 30; target[2] = -120;
    blocked = 1;
    for (i = 0; i < 120; i++) {
        ai_walk(&mind,&body,&entity,&g_scene,target,0,0,200,1.0f/60);
        if (body.feet[2] < 41 && df_absf(body.feet[0]) < 100) {
            if (blocked) { fprintf(stderr,"AI wall fixture: step %d at %.2f %.2f %.2f\n",i,body.feet[0],body.feet[1],body.feet[2]); }
            blocked = 0;
        }
    }
    check_expect(blocked,"wall-following never moves a creature through the blocking wall");
    check_expect(mind.direction == 2 || mind.direction == 4 || mind.direction == 8,
                 "a blocked creature retains a valid original navigation direction");
    /* Snapped onto its corridor line, a blocked creature tries the way ahead again (ai_center_in_corridor clears the blocked bit on a snap): it went on side-stepping instead. */
    arena(0); g_scene.nentities = 0; g_scene.version = ++g_arena_version;
    mem_zero(&mind,sizeof(mind)); entity_init(&entity);
    mind.detected = 1; mind.blocked = 1; mind.direction = NAV_DIR_AHEAD; mind.turns = NAV_TURNS;
    body_init(&body,12,60,12,40); body_place(&body,CENTRE_OFF,0,60);
    target[0] = CENTRE_OFF; target[1] = 30; target[2] = 600;
    ai_walk(&mind,&body,&entity,&g_scene,target,0,0,200,1.0f/60);
    check_expect(!(mind.blocked & 1) && df_absf(body.feet[0]) < 0.5f,"a blocked creature snapped onto its corridor line did not try the way ahead again");
    check_restore(&before); state_restore_world(); move_restore(&before_motion);
}

static void swings(df_u32 sword)
{
    PlayIn in;
    StrikeInfo strike;
    int i, hits, fatigue;
    state_equip(19,sword); state_equip(21,0); hud_reset(); hud_toggle_ready(); weapon_reset();
    mem_zero(&in,sizeof(in)); in.held[SWING_BUTTON] = 1; in.dt = 0.01f;
    weapon_frame(&in,0,&strike);
    check_expect(strike.hand < 0 && weapon_view()->group == 0,"holding attack without a gesture does not swing");
    in.mouse_dy = 120; fatigue = character_state()->fatigue;
    weapon_frame(&in,0,&strike); preview("swing"); in.mouse_dy = 0; hits = 0;
    for (i = 0; i < 150; i++) {
        weapon_frame(&in,0,&strike); if (strike.hand >= 0) { hits++; }
    }
    check_expect(hits == 1 && character_state()->fatigue == fatigue-11,"a gesture strikes once at its hit frame and spends 11 fatigue");
    in.mouse_dx = 120; weapon_frame(&in,1,&strike);
    check_expect(weapon_view()->group == 0,"HUD-owned input cannot begin a swing");
    weapon_frame(&in,0,&strike); weapon_cancel(); in.mouse_dx = 0; hits = 0;
    for (i = 0; i < 100; i++) { weapon_frame(&in,0,&strike); hits += strike.hand >= 0; }
    check_expect(!hits,"cancelling an interrupted swing discards its pending hit");
    weapon_switch();
    check_expect(weapon_hand() == 1,"S switches to an empty left hand for unarmed combat");
    weapon_frame(&in,0,&strike); preview("fist");
    in.mouse_dx = -120; in.dt = 0.001f; weapon_frame(&in,0,&strike); in.mouse_dx = 0;
    hits = 0;
    for (i = 0; i < 780; i++) {
        weapon_frame(&in,0,&strike);
        if (strike.hand >= 0) { hits++; check_expect(i >= 777,"the unarmed kick waits for script frame 4"); }
    }
    check_expect(hits == 1,"the kick script strikes once");
    weapon_cancel();
    weapon_switch();
}

static void melee(df_u32 sword)
{
    StrikeInfo s;
    int before, i;
    mem_zero(&s,sizeof(s)); s.hand = 0; s.item = sword; s.damage = 4;
    arena(1); before = dungeon_health(0);
    for (i = 0; i < 10; i++) { dungeon_strike(&g_scene,&g_cam,&s); }
    check_expect(dungeon_health(0) == before,"melee cannot damage a creature through a wall");
    {
        float from[3] = {0,40,0}, to[3] = {0,40,100};
        int visible_models[2], count, visual;
        g_scene.solid_models = 1; g_scene.version++;
        check_expect(!scene_line_blocked(&g_scene,from,to,0),"visual models do not obstruct sight rays");
        count = scene_visible_models(&g_scene,&g_cam,visible_models,2); visual = 0;
        for (i = 0; i < count; i++) { if (visible_models[i] == 1) { visual = 1; } }
        check_expect(visual,"a nonsolid model remains in the renderer's visible model list");
        for (i = 0; i < 20 && !g_entity[0].dead; i++) { dungeon_strike(&g_scene,&g_cam,&s); }
        check_expect(g_entity[0].dead,"the collision ray also ignores a visual model");
    }
    /* The court's truce: the first swing with an enemy in reach only ends it (a dud), and then blows land again. */
    arena(0); before = dungeon_health(0); court_restore_vitals();
    dungeon_strike(&g_scene,&g_cam,&s);
    check_expect(dungeon_health(0) == before && !law_grace(), "the court's truce: the first swing near an enemy was not a dud that ended it");
    arena(0); before = dungeon_health(1);
    for (i = 0; i < 30 && !g_entity[0].dead; i++) { dungeon_strike(&g_scene,&g_cam,&s); }
    check_expect(g_entity[0].dead && dungeon_health(0) == 0 && g_entity[0].act == ENTITY_DEAD && !g_entity[0].radius,
                 "lethal melee makes a nonsolid corpse");
    check_expect(dungeon_health(1) == before,"melee respects its 90-unit reach");
    /* Crouched, the eye is 32 above the floor: the blow's ray must start in the body, not 35 under the eye (in the floor). */
    {
        float standing_y;

        standing_y = g_cam.y;
        arena(0);
        g_cam.y = move_body()->feet[1] + WALK_EYE / 2;
        for (i = 0; i < 40 && !g_entity[0].dead; i++) { dungeon_strike(&g_scene,&g_cam,&s); }
        check_expect(g_entity[0].dead,"a crouched player's blows connect");
        g_cam.y = standing_y;
    }
    keep_save(&g_scene,0,0,g_entity,2,0,0,0);
    check_expect(keep_find(g_entity[0].key)->dead && keep_find(g_entity[0].key)->game[0] == 0xc1,
                 "health and corpse pose share the saved world record");
    before = dungeon_health(1);
    dungeon_close(); keep_restore(&g_scene,0,0,g_entity,2,0,0,0);
    dungeon_open(&g_scene,g_kind,g_passive,g_rate);
    check_expect(g_entity[0].dead && dungeon_health(0) == 0 && dungeon_health(1) == before,
                 "opening the dungeon again restores corpses and previously rolled health");
    check_expect(dungeon_container(0) != 0,"a dead creature has one persistent loot container");
}

/*
 * A bow's script ends on a loop that holds the standing picture; the archer stood frozen for ever after its shot. Seven spells end on a frame held for good (the stand, action 48):
 * the Ghost, the Frost Daedra, the Daedra Seducer, the Vampire Ancient, the Daedra Lord and the two Liches stood frozen after their first spell (2026-12-04, a playtest's ghost).
 * Every type's swing, shot and spell ends.
 */
static void actions_end(void)
{
    static const int actions[] = { ANIM_ACTION_ATTACK, ANIM_ACTION_SHOOT, ANIM_ACTION_CAST };
    int type, k, t;

    for (type = 0; type < 60; type++) {
        if (!foe_type_script(type) || !foe_type_script(type)->size) { continue; }
        for (k = 0; k < (int)(sizeof(actions)/sizeof(actions[0])); k++) {
            Anim a;

            anim_start(&a,foe_type_script(type),actions[k]);
            for (t = 0; t < 600 && !a.ended; t++) { anim_tick(&a); }
            if (!a.ended) { printf("actions: type %d action %d never ends (record %d frame %d)\n", type, actions[k], a.record, a.frame); }
            check_expect(a.ended,"a creature's swing, shot or spell never ends: it stands frozen in its last frame");
        }
    }
}

/*
 * A creature that shoots and cannot see its target goes after it, as one that only strikes does (ai_creature_think: the far band needs the line of sight, and without it a creature that
 * has met the player walks). The arena's wall stands between the two: in HUNT_FRAMES frames each has come HUNT_CAME nearer.
 */
#define HUNT_FRAMES 120
#define HUNT_DT (1.0f/60.0f)
#define HUNT_CAME 100.0f
#define HUNT_FROM 600.0f
static void archer_out_of_sight(void)
{
    int kinds[2], kind, archer = -1, pass, f;

    for (kind = ENEMY_FIRST_CLASS; kind < ENEMY_CITY_WATCH && archer < 0; kind++) {
        if (foe_type_flags(foe_texture_kind(kind)) & FOE_TYPE_SHOOTS) { archer = kind; }
    }
    check_expect(archer >= 0,"no class enemy shoots");
    if (archer < 0) { return; }
    for (pass = 0; pass < 2; pass++) {
        kinds[0] = pass ? archer : ENEMY_RAT; kinds[1] = ENEMY_RAT;
        arena(1); keep_clear();
        g_entity[0].x = 0; g_entity[0].z = HUNT_FROM; g_entity[0].yaw = DF_TAU/2;
        g_entity[1].live = 0;
        dungeon_open(&g_scene,kinds,g_passive,g_rate);
        dungeon_loaded(0); dungeon_set_pacified(0,0); dungeon_wake(0);
        for (f = 0; f < HUNT_FRAMES; f++) { dungeon_step(&g_scene,&g_cam,HUNT_DT); }
        check_expect(dungeon_entity(0)->z < HUNT_FROM-HUNT_CAME,pass ? "a creature that shoots stood still when its target was out of sight" : "a creature did not walk toward a target behind a wall");
    }
}

/* The frame's time the arrow tests step the dungeon by. */
#define ARROW_TEST_STEP 0.05f
static void archery(void)
{
    static const int kinds[2] = {ENEMY_GIANT_SCORPION, ENEMY_RAT};
    PlayIn in;
    StrikeInfo strike;
    Camera moved;
    df_u32 bow, arrows;
    int i, hits, before, skill;
    bow = item_create(game_state()->inventory_id,3,16,1);
    arrows = item_create(game_state()->inventory_id,3,18,0);
    object_edit(arrows)->count = 2; state_equip(19,bow); weapon_reset();
    mem_zero(&in,sizeof(in)); in.dt = 1.0f/60;
    for (i = 0; i < 10; i++) { weapon_frame(&in,0,&strike); }
    check_expect(weapon_view()->frame == 3 && arrow_count() == 2,"the drawn bow waits at frame 3 without consuming ammo");
    preview("bow");
    in.pressed[SWING_BUTTON] = 1; weapon_frame(&in,0,&strike); in.pressed[SWING_BUTTON] = 0;
    hits = 0;
    for (i = 0; i < 20; i++) { weapon_frame(&in,0,&strike); if (strike.hand >= 0) { hits++; } }
    check_expect(hits == 1 && arrow_count() == 1,"bow release fires once at frame 5 and consumes one arrow");
    mem_zero(&strike,sizeof(strike)); strike.hand = 0; strike.bow = 1; strike.item = bow;
    arena(1); before = dungeon_health(0); dungeon_strike(&g_scene,&g_cam,&strike);
    /* The player's arrow leaves from the bow, below and ahead of the eye, so it is seen leaving, not born at the eye. */
    check_expect(dungeon_arrow(0)->live && dungeon_arrow(0)->at[1] < g_cam.y - ARROW_START_DOWN * 0.5f, "an arrow was born at the eye instead of leaving the bow");
    dungeon_step(&g_scene,&g_cam,0.05f);
    check_expect(dungeon_health(0) == before && dungeon_arrow(0)->live && dungeon_arrow(0)->stuck > 0,"an arrow stops at a nearer wall before its target, and stays in it");
    /* GFALL's own (FALL.EXE frees it at once): it stays where it struck, flies no farther, and is gone when its time is up; with every place taken by arrows in walls, the bow still shoots. */
    {
        float at = dungeon_arrow(0)->at[2];
        int k, flying = 0;

        for (k = 0; k < (int)(ARROW_STUCK_SECONDS*0.5f/ARROW_TEST_STEP); k++) { dungeon_step(&g_scene,&g_cam,ARROW_TEST_STEP); }
        check_expect(dungeon_arrow(0)->live && dungeon_arrow(0)->at[2] == at,"an arrow in a wall moved, or was gone before its time");
        for (k = 1; k < ARROWS; k++) { dungeon_strike(&g_scene,&g_cam,&strike); dungeon_step(&g_scene,&g_cam,0.05f); }
        for (k = 0; k < ARROWS; k++) { if (!dungeon_arrow(k)->live || dungeon_arrow(k)->stuck <= 0) { break; } }
        check_expect(k == ARROWS,"sixteen arrows shot at a wall are not all in it");
        dungeon_strike(&g_scene,&g_cam,&strike);
        for (k = 0; k < ARROWS; k++) { flying += dungeon_arrow(k)->live && dungeon_arrow(k)->stuck <= 0; }
        check_expect(flying == 1 && dungeon_arrow(0)->stuck <= 0,"with every place taken by arrows in walls the bow did not shoot, or did not take the oldest's place");
        /* The step takes a frame's time at most: the wall's seconds pass a frame at a time. */
        for (k = 0; k < (int)((ARROW_STUCK_SECONDS+1.0f)/ARROW_TEST_STEP); k++) { dungeon_step(&g_scene,&g_cam,ARROW_TEST_STEP); }
        for (k = 0; k < ARROWS && !dungeon_arrow(k)->live; k++) { }
        check_expect(k == ARROWS,"an arrow in a wall was never taken away");
    }
    arena(0); g_entity[0].z = 300; before = dungeon_health(0);
    dungeon_strike(&g_scene,&g_cam,&strike);
    dungeon_step(&g_scene,&g_cam,0.05f);
    check_expect(dungeon_health(0) == before && dungeon_arrow(0)->live,"arrows travel through the dungeon over multiple frames");
    for (i = 0; i < 3; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
    check_expect(!dungeon_arrow(0)->live && inventory_rows(dungeon_container(0),0,0,0) > 0,
                 "a struck creature retains the recoverable arrow in its loot");
    arena(0); g_entity[0].z = -150;
    dungeon_strike(&g_scene,&g_cam,&strike);
    dungeon_step(&g_scene,&g_cam,0.05f);
    check_expect(dungeon_arrow(0)->live,"an arrow cannot hit a creature entirely behind its launch point");

    arena(0); keep_clear(); g_entity[0].z = 150;
    dungeon_open(&g_scene,kinds,g_passive,g_rate);
    for (i = 0; i < 2; i++) { dungeon_loaded(i); }
    skill = character_state()->skill[SKILL_ARCHERY];
    character_state()->skill[SKILL_ARCHERY] = 0;
    before = dungeon_health(0);
    g_entity[0].yaw = DF_TAU/2;
    seed_stream_begin(1);
    dungeon_strike(&g_scene,&g_cam,&strike);
    dungeon_step(&g_scene,&g_cam,0.1f);
    seed_stream_end();
    check_expect(!dungeon_arrow(0)->live && dungeon_health(0) == before,
                 "a frontal arrow can reach the scorpion and miss its hit roll");
    g_entity[0].yaw = 0;
    moved = g_cam; moved.z = 350;
    seed_stream_begin(1);
    dungeon_strike(&g_scene,&g_cam,&strike);
    dungeon_step(&g_scene,&moved,0.1f);
    seed_stream_end();
    check_expect(dungeon_health(0) < before,"a rear shot uses Backstabbing from the arrow's launch point");
    character_state()->skill[SKILL_ARCHERY] = skill;
    weapon_cancel(); weapon_reset(); object_edit(arrows)->count = 0;
    object_delete(arrows); weapon_frame(&in,0,&strike);
    check_expect(!hud_weapon_ready() && strike.hand < 0,"a bow without ammunition lowers without firing");
}

static int bow_frames(const PlayIn *in, int blocked, int frames)
{
    StrikeInfo strike;
    int shots = 0;

    while (frames-- > 0) {
        weapon_frame(in,blocked,&strike);
        shots += strike.hand >= 0 && strike.bow;
    }
    return shots;
}

static void draw_and_release(void)
{
    Config before = *game_config(), config = before;
    PlayIn in;
    df_u32 arrows;
    int count, fatigue, shots;

    config.mouse_mode = 1; config.bow_style = BOW_STYLE_AUTO;
    config.key[SWING_BUTTON] = 'B';
    config_set(&config);
    arrows = item_create(game_state()->inventory_id,3,18,0);
    object_edit(arrows)->count = 4;
    count = arrow_count(); fatigue = character_state()->fatigue;
    hud_toggle_ready(); weapon_reset();
    mem_zero(&in,sizeof(in)); in.dt = 1.0f/60;
    check_expect(!bow_frames(&in,0,12) && weapon_view()->visible && weapon_view()->frame == 0,
                 "a readied View bow stays lowered until the player starts drawing");
    in.mouse_pressed = 2;
    check_expect(!bow_frames(&in,0,12) && weapon_view()->frame == 0,
                 "a physical right click cannot draw the bow when attack is rebound");
    in.mouse_pressed = 0;
    in.pressed[SWING_BUTTON] = in.held[SWING_BUTTON] = 1;
    shots = bow_frames(&in,0,1);
    in.pressed[SWING_BUTTON] = 0;
    shots += bow_frames(&in,0,120);
    check_expect(!shots && weapon_view()->frame == BOW_FRAME_WAIT && arrow_count() == count &&
                 character_state()->fatigue == fatigue,"holding the attack draws without firing or spending an arrow");
    in.held[SWING_BUTTON] = 0;
    check_expect(bow_frames(&in,0,6) == 1 && arrow_count() == count-1 &&
                 character_state()->fatigue == fatigue-FATIGUE_PER_BLOW,"release fires one arrow and spends fatigue once");
    check_expect(!bow_frames(&in,0,180) && weapon_view()->visible && weapon_view()->frame == 0,
                 "the View bow returns to its lowered state after reloading");

    in.pressed[SWING_BUTTON] = 1;
    shots = bow_frames(&in,0,1);
    in.pressed[SWING_BUTTON] = 0;
    shots += bow_frames(&in,0,180);
    check_expect(shots == 1 && arrow_count() == count-2,"a quick tap finishes the draw before firing once");
    in.pressed[SWING_BUTTON] = in.held[SWING_BUTTON] = 1;
    bow_frames(&in,0,1);
    in.pressed[SWING_BUTTON] = in.held[SWING_BUTTON] = 0;
    check_expect(!bow_frames(&in,1,1) && !bow_frames(&in,0,12) && arrow_count() == count-2,
                 "opening the HUD pointer before release cancels the queued shot");
    object_delete(arrows);
    hud_toggle_ready(); weapon_reset();
    config_set(&before);
}

static void shielded_sting(void)
{
    static const int kinds[2] = {ENEMY_GIANT_SCORPION, ENEMY_RAT};
    Effect *shield = 0;
    int before, points, i;

    arena(0); keep_clear(); dungeon_open(&g_scene,kinds,g_passive,g_rate);
    dungeon_loaded(0); dungeon_set_pacified(0,0); dungeon_wake(0);
    magic_apply(17,-1,-1,40,1);
    for (i = 0; i < EFFECTS; i++) {
        if (magic_state()->effect[i].active && magic_state()->effect[i].group == GROUP_SHIELD) {
            shield = &magic_state()->effect[i];
            break;
        }
    }
    check_expect(shield && shield->magnitude > foe_def(ENEMY_GIANT_SCORPION)->maximum[0],
                 "the shield can absorb a whole scorpion sting");
    if (!shield) { return; }
    points = shield->magnitude; before = character_state()->health;
    seed_stream_begin(1);
    for (i = 0; i < 300 && shield->magnitude == points; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
    seed_stream_end();
    check_expect(shield->magnitude < points && character_state()->health == before &&
                 !(character_state()->conditions & COND_PARALYZED),
                 "a fully absorbed scorpion sting cannot paralyze the player");
    magic_remove(-1,-1);
}

/* A flyer killed in the air falls to the floor and lies there; flying bodies have no gravity, a corpse must. */
static void flyer_corpse(void)
{
    int kind[2], i;
    const FoeDef *def;

    for (i = 0; i < 43; i++) { def = foe_def(i); if (def && (def->flags & 1)) { break; } }
    if (i == 43) { return; }
    kind[0] = kind[1] = i;
    character_state()->health = character_state()->max_health = 100;
    arena(0); g_entity[0].z = 60; g_entity[0].y = 150;
    dungeon_open(&g_scene,kind,g_passive,g_rate); dungeon_loaded(0);
    for (i = 0; i < 4 && dungeon_health(0) > 0; i++) { dungeon_hurt_nearest(&g_cam,1000,100000); }
    check_expect(dungeon_health(0) <= 0 && g_entity[0].dead,"a flyer is killed in the air");
    for (i = 0; i < 100; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
    check_expect(g_entity[0].y < 5,"a flyer killed in the air falls to the floor");
}

/*
 * The hunter's share once (docs/game-additions.md 58): a quest's creature's corpse is made as it dies (its quest item goes in), and that making puts the share in
 * (dg_share_made); the death then rolled the share again from the same seed, and a quest's rat that won the roll left two small teeth (docs/fixed-bugs.md). The same rat,
 * a quest's or not, leaves the same corpse. SHARE_THING_FIRST.. are things tried for one whose roll gives the part; SHARE_QUEST_FOE is a quest foe number no quest uses.
 */
#define SHARE_THING_FIRST 0x200u
#define SHARE_THING_TRIES 400u
#define SHARE_QUEST_FOE 4095
#define SHARE_KILL 100000
static int share_count(df_u32 container, int group, int index)
{
    int i, n = 0;

    for (i = 0; container && i < object_span(); i++) {
        const ObjectInfo *o = object_row(i);

        if (o->id && o->parent == container && o->group == group && o->index == index) { n += o->count > 0 ? o->count : 1; }
    }
    return n;
}
static void drop_corpse(df_u32 container)
{
    int i;

    for (i = 0; container && i < object_span(); i++) { if (object_row(i)->id && object_row(i)->parent == container) { object_delete(object_row(i)->id); } }
    if (container) { object_delete(container); }
}
static int share_kill(int kind, df_u32 thing, int quest)
{
    const int kinds[2] = {kind, kind};
    int group, index, n;

    arena(0); g_entity[0].key.thing = thing;
    dungeon_open(&g_scene,kinds,g_passive,g_rate); dungeon_loaded(0);
    if (quest) { dungeon_set_quest(0, QUEST_FOE_THING(SHARE_QUEST_FOE, 0)); }
    dg_hit_foe(&g_scene,0,SHARE_KILL,0.0f);
    (void)dungeon_container(0);
    template_place(foe_share(kind),&group,&index);
    n = share_count(loot_container_find(g_entity[0].key.place,thing),group,index);
    drop_corpse(loot_container_find(g_entity[0].key.place,thing));
    return n;
}
/* A rat (no loot table, its corpse made when it dies or is opened) and an orc (its corpse made with its gear as it comes, before the death). */
static void hunter_share_once(void)
{
    static const int kinds[2] = {ENEMY_RAT, ENEMY_ORC};
    df_u32 scratch, thing;
    int quest, plain, k;

    for (k = 0; k < 2; k++) {
        /* One whose roll gives its part: tried on a corpse of the test's own. */
        scratch = loot_container(g_entity[0].key.place, SHARE_THING_FIRST - 1u, 0.0f, 0.0f, 0.0f, -1);
        for (thing = SHARE_THING_FIRST; thing < SHARE_THING_FIRST + SHARE_THING_TRIES && !foe_share_to(kinds[k], g_entity[0].key.place, thing, scratch); thing++) { }
        drop_corpse(scratch);
        check_expect(thing < SHARE_THING_FIRST + SHARE_THING_TRIES, "hunter's share: no creature of the tries carried its part");
        plain = share_kill(kinds[k], thing, 0);
        quest = share_kill(kinds[k], thing, 1);
        printf("hunter's share: kind %d, %d parts, %d as a quest's\n", kinds[k], plain, quest);
        check_expect(plain >= 1 && quest == plain, "hunter's share: a quest's creature carried its part twice, or one whose roll gives it had none");
    }
    dungeon_close();
}

static void marker_pacification(void)
{
    const int kinds[2] = {1,0};
    const int hostile[2] = {0,0};
    int drawn, impish;
    df_u32 uses, random;

    arena(0);
    keep_clear();
    drawn = hud_weapon_ready();
    if (drawn) { hud_toggle_ready(); }
    impish = character_state()->skill[12];
    character_state()->skill[12] = 50;
    dungeon_open(&g_scene,kinds,hostile,g_rate);
    uses = game_state()->skill_uses[12];
    random = game_state()->random;
    check_expect(dungeon_loaded_marker(0) && dungeon_is_pacified(0) &&
                 game_state()->skill_uses[12] == uses+1 && game_state()->random == random,
                 "an Imp uses the shipped Impish skill and marker seed to pacify once");
    check_expect(!dungeon_loaded_marker(0) && game_state()->skill_uses[12] == uses+1,
                 "making the same marker active again does not train Impish again");
    dungeon_open(&g_scene,kinds,hostile,g_rate);
    check_expect(dungeon_loaded_marker(0) && dungeon_is_pacified(0) &&
                 game_state()->skill_uses[12] == uses+1,"the keep row preserves the roll and its outcome");
    dungeon_enchant_damage(0,1,TARGET_PLAYER);
    check_expect(!dungeon_is_pacified(0),"a damaging hit clears marker pacification");
    dungeon_open(&g_scene,kinds,hostile,g_rate);
    dungeon_loaded_marker(0);
    check_expect(!dungeon_is_pacified(0) && game_state()->skill_uses[12] == uses+1,
                 "a revisit preserves a pacified creature's broken truce");
    keep_clear();
    hud_toggle_ready();
    dungeon_open(&g_scene,kinds,hostile,g_rate);
    check_expect(dungeon_loaded_marker(0) && !dungeon_is_pacified(0) &&
                 game_state()->skill_uses[12] == uses+2,
                 "a drawn weapon lowers the chance but a failed check still trains Impish");
    if (!drawn) { hud_toggle_ready(); }
    character_state()->skill[12] = impish;
}

/*
 * A mod's item in play (docs/extending.md, 2): a template no FALL.EXE has, listed at the next free place of men's clothing by a mod over MAIN.DAT, is made by item_create like any
 * other, named and described by its template, and worn in the slot its place gives. MAIN.DAT alone is put back after.
 */
typedef struct ModBytes { df_u8 *bytes; df_u32 n, cap; } ModBytes;
static int mod_put(void *ctx, const void *src, df_u32 n)
{
    ModBytes *m = (ModBytes *)ctx;

    if (m->n + n > m->cap) {
        m->cap = (m->n + n) * 2;
        m->bytes = (df_u8 *)realloc(m->bytes, m->cap);
    }
    if (!m->bytes) { return 0; }
    memcpy(m->bytes + m->n, src, n);
    m->n += n;
    return 1;
}
/* The mod's template: its number, weight, worth and condition. */
#define MOD_CLOTHING_TEMPLATE ITEM_TEMPLATES_BASE
#define MOD_CLOTHING_WEIGHT 2
#define MOD_CLOTHING_VALUE 45
#define MOD_CLOTHING_CONDITION 150
/* Settings tuned in the game: a chance, one past a hundred, and a time. */
#define MOD_TUNED_CHANCE 55
#define MOD_TUNED_TOO_BIG 5000
#define MOD_TUNED_MINUTES 720
/* Records edited in the game: a template's worth, a body shape's number; and by the console's words a dye chance and template 141's weight. */
#define MOD_EDIT_VALUE 77
#define MOD_EDIT_SHAPE 3
#define MOD_CONSOLE_CHANCE 33
#define MOD_CONSOLE_TEMPLATE 141
#define MOD_CONSOLE_WEIGHT 9
static void mod_clothing(void)
{
    ModBytes base, mod;
    TemplateRow tmpl;
    GroupRow place;
    const ItemDef *first;
    char text[300];
    df_u32 id;
    int mens, slot;

    memset(&base, 0, sizeof(base)); memset(&mod, 0, sizeof(mod));
    game_lists_register();
    check_expect(maindat_import(mod_put, &base), "mod clothing: MAIN.DAT was not cooked");
    maindat_reset();
    maindat_merge(base.bytes, base.n, MAINDAT_NAME);
    maindat_apply();
    mens = item_kinds(ITEM_GROUP_MENS_CLOTHING);
    first = item_def(ITEM_GROUP_MENS_CLOTHING, 0); slot = item_slot(ITEM_GROUP_MENS_CLOTHING, 0);
    check_expect(first && slot >= 0 && mens > 0, "mod clothing: men's clothing has no first kind to copy the pictures of");
    if (!first) { free(base.bytes); return; }
    /* The mod: the template, with the first kind's pictures, and its place. */
    memset(&tmpl, 0, sizeof(tmpl));
    tmpl.id = MOD_CLOTHING_TEMPLATE; df_copy(tmpl.name, "Brocade doublet", ITEM_NAME);
    tmpl.weight = MOD_CLOTHING_WEIGHT; tmpl.value = MOD_CLOTHING_VALUE; tmpl.condition = MOD_CLOTHING_CONDITION;
    tmpl.variants = first->variants; tmpl.draw_order = first->draw_order; tmpl.flags = first->flags;
    tmpl.dropped_image = first->dropped_image; tmpl.inventory_image = first->inventory_image;
    memset(&place, 0, sizeof(place));
    place.id = (df_u16)ITEM_GROUP_ID(ITEM_GROUP_MENS_CLOTHING, mens); place.template_id = MOD_CLOTHING_TEMPLATE; place.slot = (df_i16)slot;
    rec_put_begin(mod_put, &mod);
    rec_put_rows(mod_put, &mod, &template_schema, &tmpl, 1, 0, 0);
    rec_put_rows(mod_put, &mod, &item_group_schema, &place, 1, 0, 0);
    check_expect(maindat_merge(mod.bytes, mod.n, "FINERY.DAT"), "mod clothing: the mod did not merge");
    maindat_apply();

    id = item_create(game_state()->inventory_id, ITEM_GROUP_MENS_CLOTHING, mens, KIT_MATERIAL_ROLL);
    check_expect(id && object_at(id) && object_at(id)->group == ITEM_GROUP_MENS_CLOTHING && object_at(id)->index == mens, "mod clothing: a mod's kind was not made by item_create");
    if (id && object_at(id)) {
        item_name(object_at(id), text, (int)sizeof(text));
        check_expect(strstr(text, "Brocade doublet") != 0, "mod clothing: the item is not named by its template");
        item_info(id, text, (int)sizeof(text));
        check_expect(text[0] != 0, "mod clothing: the item has no description");
        check_expect(inventory_equip(id) && item_equipped(id), "mod clothing: the item is not worn in the slot its place gives");
        printf("mod clothing: \"%s\" made at place %d of men's clothing, worn in slot %d\n", item_def(ITEM_GROUP_MENS_CLOTHING, mens)->name, mens, slot);
        inventory_unequip(id);
        object_delete(id);
    }
    /*
     * Editing in the game (docs/extending.md): a setting changed live is what the rule reads at once, held to its limits; the changed settings written as a mod
     * (maindat_write_settings, the console's modsave) are a .DAT that, merged over MAIN.DAT in a program started afresh, gives the same values.
     */
    {
        df_u8 *saved;
        df_u32 saved_n = 0;
        int chance = settings_find("armor_leather_chance"), wait = settings_find("WANTED_MINUTES"), written, was_value, was_shape, first_template, body_shape_second = body_shape(1);

        maindat_reset();
        maindat_merge(base.bytes, base.n, MAINDAT_NAME);
        maindat_apply();
        check_expect(chance >= 0 && wait >= 0 && settings_find("no_such_setting") < 0, "settings: a setting is not found by its name in either case");
        settings_set(chance, (float)MOD_TUNED_CHANCE); settings_set(wait, (float)MOD_TUNED_MINUTES);
        check_expect(ARMOR_LEATHER_CHANCE == MOD_TUNED_CHANCE && WANTED_MINUTES == MOD_TUNED_MINUTES && settings_changed(chance), "settings: a value set live is not what the rule reads");
        settings_set(chance, (float)MOD_TUNED_TOO_BIG);
        check_expect(ARMOR_LEATHER_CHANCE == PERCENT, "settings: a value set live past its limit was not held");
        settings_set(chance, (float)MOD_TUNED_CHANCE);
        /* Records edited in the game: the first men's clothing's worth, and the first body shape's number (a list). Both read at once; a bad field or number is refused. */
        was_value = item_def(ITEM_GROUP_MENS_CLOTHING, 0)->value; was_shape = body_shape(0); first_template = template_index(ITEM_GROUP_MENS_CLOTHING, 0);
        check_expect(maindat_edit("template", first_template, "value", "77") && item_def(ITEM_GROUP_MENS_CLOTHING, 0)->value == MOD_EDIT_VALUE &&
                     maindat_edit("list", (df_i32)list_id("item_shape"), "value", "3") && body_shape(0) == MOD_EDIT_SHAPE && body_shape(1) == body_shape_second && maindat_edits() == 2,
                     "record edits: a field set in the game is not what the lookups read");
        check_expect(!maindat_edit("template", first_template, "no_such", "1") && !maindat_edit("template", first_template, "value", "many") &&
                     !maindat_edit("setting", 1, "value", "1") && !maindat_edit("NOPE", 1, "value", "1") && maindat_edits() == 2, "record edits: a bad edit was taken");
        /* The console's own words for the same. */
        cmd_run("setting dye_keep_chance 33");
        cmd_run("rec template 141 weight 9");
        check_expect(DYE_KEEP_CHANCE == MOD_CONSOLE_CHANCE && rec_row(template_table(), MOD_CONSOLE_TEMPLATE) &&
                     ((const TemplateRow *)rec_row(template_table(), MOD_CONSOLE_TEMPLATE))->weight == MOD_CONSOLE_WEIGHT && maindat_edits() == 3,
                     "console: setting and rec did not set what they were told");
        written = maindat_write_settings("tuned");
        saved = vfs_read_beside(MAINDAT_DIR "\\TUNED.DAT", &saved_n);
        check_expect(written == 6 && saved && saved_n > 0 && maindat_write_settings("no good") < 0 && maindat_write_settings("main") < 0, "settings: the changed settings were not written as a mod");
        /* A program started afresh: the defaults, then MAIN.DAT and the mod. */
        maindat_reset();
        maindat_merge(base.bytes, base.n, MAINDAT_NAME);
        maindat_apply();
        check_expect(ARMOR_LEATHER_CHANCE != MOD_TUNED_CHANCE && maindat_write_settings("tuned") == 0 && item_def(ITEM_GROUP_MENS_CLOTHING, 0)->value == was_value &&
                     body_shape(0) == was_shape && maindat_edits() == 0, "settings: MAIN.DAT alone did not put the settings and the records back, or a mod of nothing was written");
        check_expect(saved && maindat_merge(saved, saved_n, "TUNED.DAT"), "settings: the written mod did not merge");
        maindat_apply();
        check_expect(ARMOR_LEATHER_CHANCE == MOD_TUNED_CHANCE && WANTED_MINUTES == MOD_TUNED_MINUTES && DYE_KEEP_CHANCE == MOD_CONSOLE_CHANCE &&
                     MATERIAL_SCALE == settings_default(GS_MATERIAL_SCALE), "settings: the written mod does not give the values that were set, and those alone");
        check_expect(item_def(ITEM_GROUP_MENS_CLOTHING, 0)->value == MOD_EDIT_VALUE && body_shape(0) == MOD_EDIT_SHAPE && body_shape(1) == body_shape_second,
                     "record edits: the written mod does not give the records' edited fields");
        fs_delete(MAINDAT_DIR "\\TUNED.DAT");
    }
    /* MAIN.DAT alone again. */
    maindat_reset();
    maindat_merge(base.bytes, base.n, MAINDAT_NAME);
    maindat_apply();
    check_expect(item_kinds(ITEM_GROUP_MENS_CLOTHING) == mens, "mod clothing: MAIN.DAT alone did not put men's clothing back");
    free(base.bytes); free(mod.bytes);
}

/* The fight creature_teams watches for a creature turning from its foe: its frames, at a sixtieth of a second each. */
#define FIGHT_FRAMES 600
#define FIGHT_DT (1.0f/60.0f)
static void creature_teams(void)
{
    int i, health, first, second;
    df_u32 kill_minute;

    arena(0);
    g_entity[0].x = g_entity[1].x = 0;
    g_entity[0].z = 160; g_entity[1].z = 204;
    g_entity[0].yaw = 0; g_entity[1].yaw = DF_TAU/2;
    dungeon_open(&g_scene,g_kind,g_passive,g_rate);
    for (i = 0; i < 2; i++) {
        dungeon_loaded(i);
        dungeon_set_pacified(i,0);
        dungeon_wake(i);
    }
    move_place(0,WALK_EYE,-700,0);
    camera_set(&g_cam,0,WALK_EYE,-700,0,0);
    dungeon_step(&g_scene,&g_cam,0.05f);
    check_expect(dungeon_target(0) == TARGET_PLAYER && dungeon_target(1) == TARGET_PLAYER,
                 "hostile creatures do not select their teammates");
    dungeon_set_team(1,TEAM_PLAYER);
    dungeon_step(&g_scene,&g_cam,0.05f);
    for (i = 0; i < 12 && dungeon_target(0) != 1; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
    check_expect(dungeon_target(0) == 1 && dungeon_target(1) == 0,
                 "opposing creatures select each other, and an ally ignores the player");
    health = character_state()->health;
    first = dungeon_health(0); second = dungeon_health(1);
    kill_minute = game_state()->last_kill;
    for (i = 0; i < 190 && dungeon_health(0) == first && dungeon_health(1) == second; i++) {
        dungeon_step(&g_scene,&g_cam,0.05f);
    }
    check_expect((dungeon_health(0) < first || dungeon_health(1) < second) &&
                 character_state()->health == health && game_state()->last_kill == kill_minute,
                 "the attack animation deals damage to an opposing creature");
    /* Two creatures at each other, ten seconds of it: neither turns its back on the other between blows. One stood at its stop, a creature's reach from the other, took itself for
     * stuck against a wall and went round it (ai_walk): it faced away for a tenth of the fight. */
    {
        int f, k, away = 0;

        for (f = 0; f < FIGHT_FRAMES; f++) {
            dungeon_step(&g_scene,&g_cam,FIGHT_DT);
            if (!dungeon_entity(0)->live || dungeon_entity(0)->dead || !dungeon_entity(1)->live || dungeon_entity(1)->dead) { break; }
            for (k = 0; k < 2; k++) {
                const Entity *me = dungeon_entity(k), *it = dungeon_entity(1-k);
                float turned = me->yaw-df_atan2(it->x-me->x,it->z-me->z);

                while (turned > DF_TAU/2) { turned -= DF_TAU; }
                while (turned < -DF_TAU/2) { turned += DF_TAU; }
                away += df_absf(turned) > DF_TAU/4;
            }
        }
        check_expect(f > FIGHT_FRAMES/4 && !away,"a creature fighting another turned its back on it");
    }
    dungeon_open(&g_scene,g_kind,g_passive,g_rate);
    check_expect(dungeon_team(1) == TEAM_PLAYER,"the keep row restores the ally's team");
}

static void injuries(void)
{
    int before, i;
    arena(0); g_entity[0].z = 60;
    /* Attacking alerts the rat; it must then use its animation event. */
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(0);
    /* The arena's creatures are made passive: this one is turned hostile and alerted as a noise would (a sleeper that wakes by chance made this test depend on the dice). The tests
     * used to set "awake, not passive" in its keep row before the open; an untouched creature has no row now. */
    dungeon_set_pacified(0,0); dungeon_alert(0);
    /* A pickpocket's aim: the ray at the rat finds it, the opposite ray or a short reach does not. */
    {
        float vx = g_entity[0].x-g_cam.x, vy = g_entity[0].y+BODY_MIDDLE-g_cam.y, vz = g_entity[0].z-g_cam.z, d = df_sqrt(vx*vx+vy*vy+vz*vz);

        vx /= d; vy /= d; vz /= d;
        check_expect(dungeon_aim(g_cam.x,g_cam.y,g_cam.z,vx,vy,vz,d+10.0f) == 0 && dungeon_aim(g_cam.x,g_cam.y,g_cam.z,-vx,-vy,-vz,d+10.0f) < 0 &&
                     dungeon_aim(g_cam.x,g_cam.y,g_cam.z,vx,vy,vz,d*0.5f) < 0 && dungeon_level(0) >= 0, "dungeon aim: a creature in the ray was not found, or one behind or past reach was");
    }
    before = character_state()->health;
    check_expect(dungeon_nearby(&g_cam,1024),"an alerted hostile creature prevents resting nearby");
    for (i = 0; i < 200 && character_state()->health == before; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
    check_expect(character_state()->health < before,"an alerted creature's animated attack can injure the player");
    damage_player(10000,0);
    check_expect(!character_state()->health && combat_flash() > 0,"lethal damage clamps health to zero and produces hit feedback");
    before = dungeon_health(0); dungeon_step(&g_scene,&g_cam,1);
    check_expect(dungeon_health(0) == before,"combat stops after player death");
}

static void armor_wear(void)
{
    static const int kinds[2] = {ENEMY_ORC, ENEMY_RAT};
    static TestSnapshot before;
    MotionState motion;
    CharacterState *who = character_state();
    df_u32 cuirass, helm;
    int condition, helm_condition, i;
    char info[300];

    check_capture(&before);
    move_capture(&motion);
    arena(0);
    dungeon_open(&g_scene,kinds,g_passive,g_rate);
    dungeon_loaded(0);
    dungeon_set_pacified(0,0); dungeon_wake(0);
    who->health = who->max_health = 2000;
    cuirass = item_create(game_state()->inventory_id,ITEM_GROUP_ARMOR,ARMOR_CUIRASS,0);
    helm = item_create(game_state()->inventory_id,ITEM_GROUP_ARMOR,ARMOR_HELM,0);
    if (!cuirass || !helm || !state_equip(EQUIP_CUIRASS,cuirass) || !state_equip(EQUIP_HEAD,helm)) {
        check_expect(0,"armor wear: equip an iron cuirass and helm");
    } else {
        condition = object_at(cuirass)->condition;
        helm_condition = object_at(helm)->condition;
        damage_player(15,3);
        check_expect(who->health == 1985 && object_at(cuirass)->condition == condition-2 &&
                     object_at(helm)->condition == helm_condition,
                     "a 15-damage chest hit takes two condition from the cuirass alone");
        item_info(cuirass,info,sizeof(info));
        check_expect(strstr(info,"Condition: New") != 0,
                     "item Info still says New after the first points of armor wear");

        seed_stream_begin(1);
        for (i = 0; i < 2400 && object_at(cuirass)->condition == condition-2; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
        check_expect(object_at(cuirass)->condition < condition-2,
                     "an orc's animated attacks wear the player's cuirass during combat");
        object_edit(cuirass)->condition = 2;
        for (i = 0; i < 2400 && game_state()->equipped[EQUIP_CUIRASS]; i++) { dungeon_step(&g_scene,&g_cam,0.05f); }
        seed_stream_end();
        item_info(cuirass,info,sizeof(info));
        check_expect(object_at(cuirass)->condition == 0 && !game_state()->equipped[EQUIP_CUIRASS] &&
                     !inventory_armor(3) && strstr(info,"Condition: Broken"),
                     "repeated enemy hits break an ordinary cuirass, remove its protection and show Broken in Info");
    }
    dungeon_close();
    check_restore(&before); state_restore_world(); move_restore(&motion);
}

static void god_swing(df_u32 sword)
{
    StrikeInfo strike;
    int i, health, fatigue, magicka;
    /* The focused executable has GFALL's command table. The combined
     * hostcheck has already installed GFALL's independent tgm command. */
#ifdef GFALL_HOST_MAIN
    cmd_run("tgm");
#else
    god_set(1);
#endif
    check_expect(god_mode() && character_state()->health == character_state()->max_health,
                 "tgm toggles on and recovers a dead player");
    health = character_state()->health; fatigue = character_state()->fatigue;
    character_state()->max_magicka = character_state()->magicka = 40; magicka = 40;
    damage_player(100000,0);
    check_expect(character_state()->health == health &&
                 fatigue_add(fatigue,-100000,50,50) == fatigue &&
                 magicka_cost(100000) == 0 && magicka_spend(100000) && character_state()->magicka == magicka,
                 "god mode blocks lethal damage and fatigue and magicka debits");
    mem_zero(&strike,sizeof(strike)); strike.hand = 0; strike.item = sword;
    for (i = 0; i < 128; i++) {
        arena(0); health = dungeon_health(0);
        character_state()->skill[weapon_skill(5)] = 0;
        dungeon_strike(&g_scene,&g_cam,&strike);
        check_expect(dungeon_health(0) < health,"god mode connects every unobstructed melee attack");
    }
    arena(1); health = dungeon_health(0);
    dungeon_strike(&g_scene,&g_cam,&strike);
    check_expect(dungeon_health(0) == health,"god mode preserves walls and weapon reach");
#ifdef GFALL_HOST_MAIN
    cmd_run("tgm");
#else
    god_set(0);
#endif
    check_expect(!god_mode() && magicka_cost(9) == 9 && magicka_spend(9) &&
                 character_state()->magicka == magicka-9,"tgm toggles off and restores ordinary spell costs");
}

/* Steps stood among sleeping creatures before the keep is asked for rows, and the hurt given to one of them. */
#define UNTOUCHED_STEPS 20
#define UNTOUCHED_HURT 1

/*
 * A creature as its marker made it has no keep row. Its bytes used to be written at its build and at every step, and a row with any byte set is kept: a place entered left a row for
 * every creature in it, saved with every save until the place was swept. One hurt gets its row and is put back hurt; one untouched is the same creature at the next open, from its seed.
 */
static void untouched_rows(void)
{
    int health, i;

    arena(0);
    for (i = 0; i < UNTOUCHED_STEPS; i++) { dungeon_step(&g_scene,&g_cam,0.02f); }
    check_expect(keep_count() == 0,"untouched: creatures the player did nothing to were given keep rows");
    health = dungeon_health(1);
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(1);
    check_expect(health > 0 && dungeon_health(1) == health && keep_count() == 0,"untouched: a creature with no row was not the same creature at the next open");
    dungeon_enchant_damage(1,UNTOUCHED_HURT,-1);
    check_expect(keep_find(g_entity[1].key) != 0 && dungeon_health(1) == health-UNTOUCHED_HURT,"untouched: a hurt creature was given no row");
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(1);
    check_expect(dungeon_health(1) == health-UNTOUCHED_HURT,"untouched: a hurt creature was not put back hurt");
}

/*
 * A creature woken as the watch is (dungeon_wake) counts WATCH_GIVE_UP ticks before it gives up, past what one byte holds: its row kept 600 as 88 and it was put back about to give up.
 * The row counts in units now, so the count comes back whole; a creature's own shorter count (the hurt one's) comes back as it was too.
 */
static void give_up_kept(void)
{
    arena(0);
    /* Stored by hand: a blow would store it too, and would set the hurt creature's shorter count first. */
    dungeon_wake(1); dg_store_health(&dg_foe[1]);
    check_expect(dg_foe[1].mind.give_up == WATCH_GIVE_UP && keep_find(g_entity[1].key) != 0,"give up: a woken creature does not count the watch's ticks, or has no row");
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(1);
    check_expect(dg_foe[1].mind.give_up == WATCH_GIVE_UP,"give up: the watch's count did not come back whole from the creature's row");
    dungeon_enchant_damage(1,UNTOUCHED_HURT,-1);
    check_expect(dg_foe[1].mind.give_up == FOE_GIVE_UP_HURT,"give up: a hurt creature does not count the hurt one's ticks");
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(1);
    check_expect(dg_foe[1].mind.give_up == FOE_GIVE_UP_HURT,"give up: a hurt creature's count did not come back from its row");
}

/*
 * What a creature is besides its health comes back from its row too (2026-12-02): one an artifact summoned is summoned still (it goes when it is the last creature left; put back
 * without the flag it stayed for good), and one the Wabbajack made cannot be made over again. Neither flag was in the row. A creature made over that nothing else has touched has a
 * row for the flag alone.
 */
static void made_flags_kept(void)
{
    arena(0);
    dg_foe[1].summoned = 1; dungeon_set_team(1,TEAM_PLAYER);
    check_expect(dungeon_summoned(1) && keep_find(g_entity[1].key) != 0,"flags: a summoned ally has no row");
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(1);
    check_expect(dungeon_summoned(1) && dungeon_team(1) == TEAM_PLAYER && !dungeon_transformed(1),"flags: a summoned ally did not come back from its row summoned, the player's");
    arena(0);
    dg_foe[1].transformed = 1; dg_store_health(&dg_foe[1]);
    check_expect(keep_find(g_entity[1].key) != 0,"flags: a creature the Wabbajack made, untouched since, has no row");
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(1);
    check_expect(dungeon_transformed(1) && !dungeon_summoned(1) && dungeon_team(1) == TEAM_HOSTILE,"flags: a creature the Wabbajack made did not come back from its row as made");
}

/*
 * What a creature's picture covers can be struck (2026-12-02, the user's report: a rider's "hitbox is small and in the middle"). A rider seen side on is some 124 units across and
 * 150 high (TEXTURE.491's record 2); a blow was judged by the angle to its middle and an arrow by a ball round it. A creature stands so that its middle is outside the blow's arc
 * (WIDE_ASIDE to the side at WIDE_AHEAD ahead: 42 degrees off, the arc is 35): as wide as a walker it is not struck, as wide as a rider it is, the blow landing on the part of the
 * picture in front of the player. A ray at the rider's head, past the ball round its middle, goes through the picture; one past its end or over its top does not.
 */
#define WIDE_RIDER_W 124
#define WIDE_RIDER_H 150
#define WIDE_WALKER_W 40
#define WIDE_ASIDE 55.0f
#define WIDE_AHEAD 60.0f
/* Heights of the rays tried: through the rider's own middle, through its head, and over its top. */
#define WIDE_RAY_HEAD 130.0f
#define WIDE_RAY_OVER 170.0f
#define WIDE_SWINGS 40
static void wide_pictures(df_u32 sword)
{
    StrikeInfo s;
    float from[3] = {0, 40, 0}, dir[3], along, length;
    int before, i, pass;

    mem_zero(&s,sizeof(s)); s.hand = 0; s.item = sword; s.damage = 4;
    for (pass = 0; pass < 2; pass++) {
        arena(0);
        g_entity[0].x = WIDE_ASIDE; g_entity[0].z = WIDE_AHEAD;
        g_entity[0].pose[ENTITY_WALK].w[0] = (df_u16)(pass ? WIDE_RIDER_W : WIDE_WALKER_W); g_entity[0].pose[ENTITY_WALK].h[0] = WIDE_RIDER_H;
        before = dungeon_health(0);
        for (i = 0; i < WIDE_SWINGS && dungeon_health(0) == before; i++) { dungeon_strike(&g_scene,&g_cam,&s); }
        if (!pass) { check_expect(dungeon_health(0) == before,"wide: a creature as wide as a walker, its middle outside the blow's arc, was struck"); }
        else { check_expect(dungeon_health(0) < before,"wide: a creature as wide as a rider, its middle outside the blow's arc, cannot be struck on the part of it in front of the player"); }
    }
    check_expect(dungeon_picture_half(&g_entity[0],0,0) == WIDE_RIDER_W/2,"wide: half a rider's picture is not half its width");
    /* A rider straight ahead, whole (the blows above may have killed the other): a ray at its head, a ray past its end, a ray over its top, a ray away from it. */
    arena(0);
    g_entity[0].pose[ENTITY_WALK].w[0] = WIDE_RIDER_W; g_entity[0].pose[ENTITY_WALK].h[0] = WIDE_RIDER_H;
    g_entity[0].x = 0; g_entity[0].z = 100;
    dir[0] = WIDE_ASIDE; dir[1] = WIDE_RAY_HEAD-from[1]; dir[2] = 100; length = df_sqrt(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]);
    for (i = 0; i < 3; i++) { dir[i] /= length; }
    check_expect(dungeon_picture_ray(&g_entity[0],from,dir,&along) && check_near(along,length,1.0f),"wide: a ray at a rider's head, to one side, does not go through its picture");
    dir[0] = WIDE_RIDER_W; dir[1] = 0; dir[2] = 100; length = df_sqrt(dir[0]*dir[0]+dir[2]*dir[2]);
    for (i = 0; i < 3; i++) { dir[i] /= length; }
    check_expect(!dungeon_picture_ray(&g_entity[0],from,dir,&along),"wide: a ray past a rider's end goes through its picture");
    dir[0] = 0; dir[1] = WIDE_RAY_OVER-from[1]; dir[2] = 100; length = df_sqrt(dir[1]*dir[1]+dir[2]*dir[2]);
    for (i = 0; i < 3; i++) { dir[i] /= length; }
    check_expect(!dungeon_picture_ray(&g_entity[0],from,dir,&along),"wide: a ray over a rider's top goes through its picture");
    dir[0] = 0; dir[1] = 0; dir[2] = -1;
    check_expect(!dungeon_picture_ray(&g_entity[0],from,dir,&along),"wide: a ray away from a rider goes through its picture");
    /* The use ray (dungeon_aim) at the rider's head: past the ball round its middle, on its picture. */
    dir[0] = WIDE_ASIDE; dir[1] = WIDE_RAY_HEAD-from[1]; dir[2] = 100; length = df_sqrt(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]);
    check_expect(dungeon_aim(from[0],from[1],from[2],dir[0]/length,dir[1]/length,dir[2]/length,length+1) == 0,"wide: the use ray at a rider's head does not find the rider");
}

/* Steps a hostile creature beside the player is given to strike in, for both of a rider's blows to be seen. */
#define TWO_SWINGS_STEPS 3000
/* Ours: a creature with two ways to strike (a street rider turned) shows one or the other at each blow, the second in the pose a caster casts with; one with a single way never shows it. */
static void two_swings(void)
{
    int i, pass, first, second;

    for (pass = 0; pass < 2; pass++) {
        arena(0); g_entity[0].z = 60;
        dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(0);
        dungeon_set_pacified(0,0); dungeon_alert(0); dungeon_set_second_swing(0,pass);
        god_set(1); first = second = 0;
        for (i = 0; i < TWO_SWINGS_STEPS; i++) {
            dungeon_step(&g_scene,&g_cam,0.02f);
            first |= g_entity[0].act == ENTITY_ATTACK; second |= g_entity[0].act == ENTITY_CAST;
        }
        god_set(0);
        check_expect(first && second == pass, pass ? "two swings: a creature with two ways to strike showed only one" : "two swings: a creature with one way to strike showed a second");
    }
}

static void small_creature_floor(void)
{
    int i;
    arena(0);
    g_entity[0].x = 180; g_entity[0].z = 180;
    g_entity[0].pose[ENTITY_WALK].h[0] = 24;
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(0);
    dungeon_set_pacified(0,0); dungeon_alert(0);
    god_set(1); sound_stop_all();
    for (i = 0; i < 600; i++) {
        dungeon_step(&g_scene,&g_cam,0.02f);
        check_expect(g_entity[0].y >= -0.5f && g_entity[0].y <= 0.5f,
                     "a small creature walks, attacks and idles on its floor");
    }
    check_expect(sound_busy() > 0,"a nearby creature plays its original DAGGER.SND voice");
    god_set(0); sound_stop_all();
}

static void flying_creature_floor(void)
{
    static const int kinds[2] = {3,0};
    int i;
    arena(0); g_entity[0].z = 180; g_entity[0].pose[ENTITY_WALK].h[0] = 24;
    dungeon_open(&g_scene,kinds,g_passive,g_rate); dungeon_loaded(0);
    dungeon_set_pacified(0,0); dungeon_alert(0);
    g_cam.y = -100; god_set(1);
    for (i = 0; i < 200; i++) {
        dungeon_step(&g_scene,&g_cam,0.02f);
        check_expect(g_entity[0].y >= -0.5f,"a flying creature's vertical pursuit cannot pass through the floor");
    }
    god_set(0);
}

static void flight_stairwell(void)
{
    Body bat;
    int i;
    arena(1);
    /* Turn the second model's wall into a low ceiling. */
    g_model[1].m[4] = 0; g_model[1].m[5] = -1;
    g_model[1].m[7] = 1; g_model[1].m[8] = 0; g_model[1].y = 80;
    g_scene.version++;
    body_init(&bat,8,24,6,12); body_place(&bat,0,20,0);
    for (i = 0; i < 100; i++) { body_fly_step(&bat,&g_scene,0,2,0); }
    check_expect(bat.feet[1] < 27 && bat.feet[1] >= 20,"free flight stops below a stairwell ceiling without snapping to the floor above");
    for (i = 0; i < 100; i++) { body_fly_step(&bat,&g_scene,0,-2,0); }
    check_expect(bat.feet[1] >= -0.1f,"free flight also stops on the floor below");
}

/* The door's prime (main.c's enter_place, seam_prime): after it every creature within the picture radius of the camera stands in the place with its walking sheets, and those within the
 * prime's own radius have their attack sheet too, so the first seconds of play read nothing. */
static void door_prime(const Level *level)
{
    const Entity *e;
    float dx, dz, d;
    int i, near_art, near_prime, standing, armed;

    seam_prime(&g_cam);
    near_art = near_prime = standing = armed = 0;
    for (i = 0; i < level->scene.nentities; i++) {
        if (seam_creature_archive(i) <= 0) { continue; }
        e = &level->scene.entities[i];
        dx = e->x-g_cam.x; dz = e->z-g_cam.z; d = dx*dx+dz*dz;
        if (d < HOLD_ART_RADIUS*HOLD_ART_RADIUS) { near_art++; standing += e->live != 0; }
        if (d < HOLD_PRIME_RADIUS*HOLD_PRIME_RADIUS && e->live && e->pose[ENTITY_ATTACK].slot[0] != 0xffff) { near_prime++; armed += e->pose[ENTITY_ATTACK].w[0] > 0; }
    }
    check_expect(near_art > 0 && standing == near_art, "the door's prime leaves a creature near the camera without its walking sheets");
    check_expect(near_prime == armed, "the door's prime leaves a creature that can reach the player without its attack sheet");
}

/* A random treasure marker's heap shows one of the treasure pictures by its own seed (FALL.EXE draws one of the twenty when the heap is made): the hold's heaps show the picture the rule
 * gives, the same key gives the same picture again, and another world's seed gives the hold's heaps other pictures. */
#define TREASURE_MARKER_KEY_FIRST 0x1000000u
#define TREASURE_OTHER_WORLD 0x5eed1234u
/* The spare pile pictures a place may load beside its heaps', the height a dropped pile's point stands over the feet in a place loaded whole (the player's middle), and how far under a
 * pile the check looks for its floor. */
#define TREASURE_SPARES_MOST 4
#define TREASURE_DROP_RISE 36.0f
#define TREASURE_FLOOR_DOWN 256.0f
static void treasure_pictures(const Level *level)
{
    const Scene *scene = &level->scene;
    GameState *game = (GameState *)game_state();
    df_u32 place = object_at(WORLD_ROOT)->place_key, key, seed;
    int i, heaps, wrong, kinds, moved, seen[TREASURE_ICONS], picture;

    mem_zero(seen,sizeof(seen)); heaps = wrong = kinds = moved = 0;
    seed = game->world_seed;
    for (i = 0; i < scene->nusables; i++) {
        const Usable *u = &scene->usables[i];
        const Flat *flat;

        key = (df_u32)u->tag;
        if (u->kind != USE_OTHER || u->what < USE_TREASURE || u->sprite < 0 || u->sprite >= scene->nsprites || key < TREASURE_MARKER_KEY_FIRST || (key & GROUND_KEY_BIT)) { continue; }
        flat = &scene->sprites[u->sprite];
        if (flat->file != RDB_TREASURE_ARCHIVE) { continue; }
        picture = hold_treasure_picture(place,key);
        heaps++;
        /* Its own picture where the place holds it; where the place's share of the card had no room for it, one the place does hold. */
        if (picture != hold_treasure_picture(place,key)) { wrong++; }
        if (seam_pile_has(picture)) { if (flat->image != treasure_icon(picture)) { wrong++; } }
        else {
            int k, held = 0;

            for (k = 0; k < TREASURE_ICONS; k++) { if (seam_pile_has(k) && flat->image == treasure_icon(k)) { held = 1; } }
            if (!held) { wrong++; }
        }
        if (!seen[picture]) { seen[picture] = 1; kinds++; }
        game->world_seed = TREASURE_OTHER_WORLD; place_seeds_install();
        if (hold_treasure_picture(place,key) != picture) { moved++; }
        game->world_seed = seed; place_seeds_install();
    }
    check_expect(heaps > 3 && !wrong, "treasure pictures: a marker's heap does not show the picture its seed gives");
    check_expect(kinds > 1, "treasure pictures: every heap of the hold shows the same picture");
    check_expect(moved > 0, "treasure pictures: another world's seed gives the hold's heaps the same pictures");
    /* The place has the pictures its heaps show and a few small ones, not all twenty (padded to squares, the twenty would take some 470 KB of the card in every place). */
    check_expect(seam_pile_pictures() > 0 && seam_pile_pictures() <= kinds + TREASURE_SPARES_MOST && seam_pile_pictures() < TREASURE_ICONS && seam_pile_card_bytes() <= HOLD_PILE_CARD_BYTES,
                 "treasure pictures: the place loaded more pile pictures than its heaps and its spares need, or more than their share of the card");
    {
        /* A pile dropped here: one of the pictures the place has, drawn at that picture's own size (they are not square), its base on the floor. */
        df_u32 pile = ground_container(g_cam.x,move_body()->feet[1]+TREASURE_DROP_RISE,g_cam.z), item;
        const ObjectInfo *box;
        const Flat *flat = 0;
        float floor;

        item = pile ? item_create(pile,ITEM_GROUP_WEAPON,0,1) : 0;
        box = object_at(pile);
        state_pass_minutes(1);
        seam_creatures(&g_cam);
        for (i = 0; box && i < scene->nusables; i++) {
            const Usable *u = &scene->usables[i];

            if (u->kind == USE_OTHER && (df_u32)u->tag == box->thing_key && u->sprite >= 0 && u->sprite < scene->nsprites) { flat = &scene->sprites[u->sprite]; }
        }
        check_expect(item && flat && flat->file == RDB_TREASURE_ARCHIVE && flat->image == treasure_icon(ground_picture(box)) && flat->slot < level->nimages && level->images[flat->slot],
                     "treasure pictures: a pile dropped in the place does not show a picture the place has");
        if (flat && flat->slot < level->nimages && level->images[flat->slot]) {
            const Image *image = level->images[flat->slot];

            check_expect(flat->w == (float)texture_extent(image->width,image->xscale) && flat->h == (float)texture_extent(image->height,image->yscale) && flat->w != flat->h,
                         "treasure pictures: a dropped pile is not drawn at its picture's own size");
            check_expect(collide_floor_at(scene,flat->x,flat->z,flat->y+1,flat->y-TREASURE_FLOOR_DOWN,&floor) && check_near(flat->y-flat->h*0.5f,floor,0.5f),
                         "treasure pictures: a dropped pile does not stand on the floor");
        }
        if (item) { object_delete(item); }
        state_pass_minutes(1);
        seam_creatures(&g_cam);
    }
}

/* The heaps of a place look the same at every visit, whatever the player left lying there: the markers' pictures are read before the piles', so piles that would fill the place's
 * share of the card (the eight widest pictures, 43 KB each) take nothing from the heaps. The hold is opened, littered, opened again and compared heap by heap. */
#define TREASURE_WIDE 8
#define TREASURE_HEAPS_MOST 64
#define TREASURE_PILE_STEP 128.0f
/* Piles made while the litter lies about, to see what pictures they are given. */
#define TREASURE_NEW_DROPS 12
static int treasure_heaps(df_u32 *key, int *image)
{
    const Scene *scene = &seam_level()->scene;
    int i, n = 0;

    for (i = 0; i < scene->nusables && n < TREASURE_HEAPS_MOST; i++) {
        const Usable *u = &scene->usables[i];

        if (u->kind != USE_OTHER || u->what < USE_TREASURE || u->sprite < 0 || u->sprite >= scene->nsprites ||
            (df_u32)u->tag < TREASURE_MARKER_KEY_FIRST || ((df_u32)u->tag & GROUND_KEY_BIT) || scene->sprites[u->sprite].file != RDB_TREASURE_ARCHIVE) { continue; }
        key[n] = (df_u32)u->tag; image[n] = scene->sprites[u->sprite].image; n++;
    }
    return n;
}

static void treasure_order(float *x, float *y, float *z)
{
    static const int wide[TREASURE_WIDE] = { 24, 25, 26, 27, 28, 32, 33, 44 };
    static df_u32 key[TREASURE_HEAPS_MOST], key_after[TREASURE_HEAPS_MOST];
    static int image[TREASURE_HEAPS_MOST], image_after[TREASURE_HEAPS_MOST];
    df_u32 pile, item[TREASURE_WIDE];
    int n, after, i, k, same;

    n = treasure_heaps(key,image);
    for (k = 0; k < TREASURE_WIDE; k++) {
        pile = ground_container(*x+(float)(k+1)*TREASURE_PILE_STEP,*y,*z);
        item[k] = pile ? item_create(pile,ITEM_GROUP_WEAPON,0,1) : 0;
        if (pile) { object_edit(pile)->dropped_image = RDB_TREASURE_ARCHIVE*IMAGE_ARCHIVE_STRIDE+wide[k]; }
    }
    seam_close_hold();
    if (!seam_open_hold(x,y,z)) { check_expect(0,"treasure order: the hold did not open again"); return; }
    after = treasure_heaps(key_after,image_after);
    same = after == n;
    for (i = 0; same && i < n; i++) {
        for (k = 0; k < after && key_after[k] != key[i]; k++) { }
        if (k == after || image_after[k] != image[i]) { same = 0; }
    }
    check_expect(n > 3 && same, "treasure order: piles lying in the place changed its heaps' pictures");
    {
        /* With piles of other pictures lying about, a pile made now is still given one of the place's own set (its spares' and markers'), never one read only for those piles: it will find
         * its picture again at every visit. */
        df_u32 made;
        int outside = 0;

        for (k = 0; k < TREASURE_NEW_DROPS; k++) {
            made = ground_container(*x-(float)(k+1)*TREASURE_PILE_STEP,*y,*z);
            if (!made || !seam_pile_base(ground_picture(object_at(made)))) { outside++; }
        }
        check_expect(!outside, "treasure order: a pile made in the place was given a picture outside the place's own set");
    }
    check_expect(seam_pile_card_bytes() <= HOLD_PILE_CARD_BYTES, "treasure order: piles took the place's pile pictures past their share of the card");
    for (k = 0; k < TREASURE_WIDE; k++) { if (item[k]) { object_delete(item[k]); } }
    seam_close_hold();
    check_expect(seam_open_hold(x,y,z), "treasure order: the hold did not open after the piles were emptied");
}

/* Frames the pose check waits beside a creature for its sheets: each sheet is some steps (its file in pieces, then the picture), and a kind has about thirty. */
#define POSE_READ_FRAMES 2000
static void creature_poses(const Level *level)
{
    static const int acts[4] = {ENTITY_ATTACK,ENTITY_HURT,ENTITY_CAST,ENTITY_SHOOT};
    static const int records[4] = {5,10,20,25};
    const Entity *e;
    const Image *actual;
    Image *expected;
    int i, p, archive, slot, checked, animated;
    checked = animated = 0;
    for (i = 0; i < level->scene.nentities; i++) {
        archive = seam_creature_archive(i);
        if (archive < 475 || archive > 491) { continue; }
        e = &level->scene.entities[i];
        {
            /* The action sheets are read when a creature of the kind comes near (apps/gfall/world/art.c, hold_action_art_step), a step a frame: stand on it until its own are all in. */
            Camera beside;
            int frame, lacking;

            camera_set(&beside,e->x,e->y,e->z,0,0);
            for (frame = 0; frame < POSE_READ_FRAMES; frame++) {
                lacking = 0;
                for (p = 0; p < 4; p++) {
                    slot = e->pose[acts[p]].slot[0];
                    if (slot != 0xffff && slot < level->nimages && !level->images[slot]) { lacking = 1; }
                }
                if (!lacking && e->live) { break; }
                seam_creatures(&beside);
            }
        }
        for (p = 0; p < 4; p++) {
            slot = e->pose[acts[p]].slot[0];
            if (slot == 0xffff) { continue; }
            /* The picture as the game makes it: a sheet of its frames or a padded square. The place's copy has given its raw pixels back (texture_drop_raw), so the squares are compared. */
            expected = texture_load(archive,records[p]);
            /* texture_sheet answers 0 for a record of one frame; Image.frames is set by it alone, so asking the picture first (as the game did until 2026-12-01) padded every one. */
            if (expected && !texture_sheet(expected,archive,records[p])) { texture_pad(expected); }
            actual = slot < level->nimages ? level->images[slot] : 0;
            check_expect(expected && actual && expected->width == actual->width && expected->height == actual->height &&
                         expected->pot_w == actual->pot_w && expected->pot_h == actual->pot_h && actual->pot &&
                         !memcmp(expected->pot,actual->pot,actual->pot_w*actual->pot_h),
                         "every human hurt, attack and ranged pose uses its walking archive and sex");
            check_expect(e->pose[acts[p]].h[0] > 0,"a human combat pose has drawable dimensions");
            /* A swing and a blow taken are animations: the record's frames, all in the sheet. */
            if (actual && (acts[p] == ENTITY_ATTACK || acts[p] == ENTITY_HURT) && texture_frame_count(archive,records[p]) > 1) {
                check_expect(actual->frames == texture_frame_count(archive,records[p]) && actual->frame_cols > 0,"a human's attack or hurt pose is one still frame, not its record's animation");
                animated++;
            }
            checked++;
        }
    }
    check_expect(checked > 0,"actual Hold humanoids exercise the combat archive checks");
    check_expect(animated > 0,"no human combat pose of the Hold has several frames to check");
}

void check_combat_loaded(void)
{
    const Scene *scene;
    const Entity *corpse;
    Camera cam;
    int i, j, dead, usable;
    scene = &seam_level()->scene; dead = usable = 0;
    check_doors_loaded(scene);
    check_magic_loaded();
    for (i = 0; i < dungeon_count(); i++) {
        corpse = dungeon_entity(i);
        if (!corpse->dead) { continue; }
        dead++;
        camera_set(&cam,corpse->x,corpse->y+40,corpse->z-20,0,0);
        for (j = 0; j < 80 && !corpse->live; j++) { seam_creatures(&cam); }
        seam_creatures(&cam);
        check_expect(corpse->live && corpse->act == ENTITY_DEAD && corpse->pose[ENTITY_DEAD].w[0] > 0,
                     "reloaded Privateer's Hold actually draws its saved corpse sprite");
        check_expect(!dungeon_health(i),"reloaded corpse health remains zero");
        for (j = 0; j < scene->nusables; j++) {
            if (scene->usables[j].sprite < 0 && (df_u32)scene->usables[j].tag == corpse->key.thing &&
                scene->usables[j].label && !strcmp(scene->usables[j].label,"Corpse")) { usable++; }
        }
    }
    check_expect(dead && usable,"saved corpses remain lootable after a fresh-process load");
    for (i = 0; i < keep_count(); i++) {
        const Keep *row;
        const Entity *actor;
        row = keep_at(i);
        /* A rest encounter is a kept row (made 2, a key with the high bit): its creature is rebuilt from the key and the owner. */
        if (!row || row->made != 2 || !(row->key.thing & 0x80000000u)) { continue; }
        actor = 0;
        for (j = 0; j < dungeon_count(); j++) {
            if (dungeon_entity(j)->key.thing == row->key.thing) { actor = dungeon_entity(j); break; }
        }
        check_expect(actor && actor->live && actor->dead && actor->x == row->x &&
                     actor->y == row->y && actor->z == row->z && actor->pose[ENTITY_DEAD].w[0] > 0,
                     "a fresh process rebuilds the saved rest encounter with its corpse art and physical position");
    }
    /* The arrows are the scene's own models (Scene.extra_models), not appended to the place's: there is a slot for each, and the place's models are all solid. */
    check_expect(scene->nextra_models == ARROWS && scene->extra_models && scene->nmodels == scene_solid_models(scene),"arrow meshes are the scene's own models, one slot for each");
    check_expect(seam_capture_world(),"the reloaded corpse can be saved again");
}

static void hold_round_trip(const char *root)
{
    const char *test_root = "build/gfall-combat-data/ARENA2";
    const Scene *scene;
    const Entity *target;
    StrikeInfo strike;
    Weather weather;
    df_u32 sword;
    float x, y, z;
    int i, j, killed, status, original, spawned;
    char resolved[4096];
    pid_t child;
    check_restore(&g_before); state_restore_world();
    check_expect(realpath(root,resolved) != 0,"resolve original assets for an isolated combat save");
    fs_set_root("build/ARENA2"); fs_make_dirs("gfall-combat-data");
    unlink(test_root); check_expect(!symlink(resolved,test_root),"mount read-only assets beside the combat fixtures");
    vfs_mount(test_root);
    if (!seam_open_hold(&x,&y,&z)) { check_expect(0,"combat scenario opens the actual Hold"); vfs_mount(root); return; }
    treasure_order(&x,&y,&z);
    scene = &seam_level()->scene;
    creature_poses(seam_level());
    mem_zero(&weather,sizeof(weather));
    camera_set(&g_cam,x,y,z,0,0);
    door_prime(seam_level());
    treasure_pictures(seam_level());
    ambience_frame(seam_level(),&g_cam,&weather,0,0,0.02f);
    check_expect(music_name()[0] != 0,"the actual Hold soundscape loads a dungeon song from MIDI.BSA");
    sword = item_create(game_state()->inventory_id,3,9,9);
    character_state()->health = character_state()->max_health;
    for (i = 0; i < SKILLS; i++) { character_state()->skill[i] = 100; }
    mem_zero(&strike,sizeof(strike)); strike.hand = 0; strike.item = sword;
    killed = 0;
    for (i = 0; i < scene->nentities && !killed; i++) {
        target = &scene->entities[i];
        camera_set(&g_cam,target->x,target->y+40,target->z-20,0,0);
        for (j = 0; j < 80 && !target->live; j++) { seam_creatures(&g_cam); }
        move_place(g_cam.x,target->y+WALK_EYE,g_cam.z,0);
        for (j = 0; j < 30 && !target->dead; j++) { dungeon_strike(scene,&g_cam,&strike); }
        killed = target->dead;
    }
    check_expect(killed,"actual Hold combat can kill a loaded creature");
    original = dungeon_count(); spawned = 0;
    for (i = 0; i < original && !spawned; i++) {
        target = dungeon_entity(i);
        move_place(target->x,target->y+WALK_EYE,target->z,0);
        move_camera(&g_cam);
        spawned = encounter_try(&g_cam);
    }
    check_expect(spawned && dungeon_count() == original+1,
                 "the actual Hold can place a rest encounter with preloaded drawable resources");
    if (spawned) {
        int slot, side, health;
        target = dungeon_entity(original); slot = target->pose[ENTITY_WALK].slot[0];
        check_expect(slot < seam_level()->nimages && seam_level()->images[slot] &&
                     target->pose[ENTITY_WALK].w[0],"a real rest creature has decoded walking art before its first frame");
        /* The hidden placement can have a wall immediately on one side.
         * Find a clear strike before hammering in one direction. */
        health = dungeon_health(original);
        god_set(1);
        for (side = 0; side < 8 && dungeon_health(original) == health; side++) {
            float yaw;

            yaw = side*(DF_TAU/8.0f);
            move_place(target->x-18*df_sin(yaw),target->y+WALK_EYE,target->z-18*df_cos(yaw),side*256);
            move_camera(&g_cam);
            dungeon_strike(scene,&g_cam,&strike);
        }
        for (j = 0; j < 200 && !target->dead; j++) { dungeon_strike(scene,&g_cam,&strike); }
        god_set(0);
        check_expect(target->dead,"the actual rest encounter leaves a persistent combat corpse");
        seam_creatures(&g_cam);
    }
    check_doors_hold(scene);
    state_capture_motion(); move_camera(&g_cam);
    state_pose(g_cam.x,g_cam.y,g_cam.z,move_yaw(),0);
    state_save_label("Combat round trip");
    check_magic_hold();
    check_expect(seam_capture_world() && save_write(5),"write actual combat health and corpse state to an isolated save");
    child = fork();
    if (!child) { execl("/proc/self/exe","gfall-test","--gfall-resume-combat",test_root,(char *)0); _exit(127); }
    status = -1;
    if (child > 0) { waitpid(child,&status,0); }
    check_expect(child > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0,"a fresh process loads the combat save and its corpse art");
    seam_close_hold();
    fs_delete("gfall\\saves\\S0005.SAV"); fs_remove_dir("gfall\\saves"); fs_remove_dir("gfall");
    fs_set_root("build/ARENA2"); unlink(test_root); fs_remove_dir("gfall-combat-data"); vfs_mount(root);
    check_restore(&g_before); state_restore_world();
    check_expect(seam_open_hold(&x,&y,&z),"restore the original test session after combat");
}

/* A container and what is in it. */
static void drop_bag(df_u32 bag)
{
    int i;

    for (i = 0; i < object_span(); i++) {
        if (object_row(i)->id && object_row(i)->parent == bag) { object_delete(object_row(i)->id); }
    }
    object_delete(bag);
}

/* Poisoned weapons (monster_give_equipment): none while the player is level 1; from level 2 an assassin's weapon in about 59 in a hundred, the others' in 4, the poison one of the eight, spent by weapon_poison_spend. */
static void poisoned_weapons(void)
{
    int n, poisoned, level_one, poisons[8], i, bad;
    df_u32 bag, slots[EQUIP_SLOTS];
    FighterInfo fighter;
    int kinds[2];

    kinds[0] = ENEMY_ASSASSIN; kinds[1] = ENEMY_FIRST_CLASS;
    for (i = 0; i < 8; i++) { poisons[i] = 0; }
    level_one = 0; bad = 0;
    for (n = 0; n < 100; n++) {
        bag = object_new(RECORD_CONTAINER,WORLD_ROOT,0,1);
        foe_equipment(ENEMY_ASSASSIN,bag,slots,&fighter);
        level_one += weapon_poison(slots[EQUIP_RIGHT_HAND]) != 0;
        drop_bag(bag);
    }
    check_expect(level_one == 0, "foe gear: a weapon was poisoned while the player was level 1");
    character_state()->level = POISON_WEAPON_LEVEL;
    for (i = 0; i < 2; i++) {
        poisoned = 0;
        for (n = 0; n < 1000; n++) {
            int p;

            bag = object_new(RECORD_CONTAINER,WORLD_ROOT,0,1);
            if (!bag) { bad = 1; break; }
            foe_equipment(kinds[i],bag,slots,&fighter);
            p = weapon_poison(slots[EQUIP_RIGHT_HAND]);
            if (p) { poisoned++; if (p >= POISON_FIRST && p < POISON_FIRST+POISON_WEAPON_KINDS) { poisons[p-POISON_FIRST]++; } else { bad = 1; } weapon_poison_spend(slots[EQUIP_RIGHT_HAND]); if (weapon_poison(slots[EQUIP_RIGHT_HAND])) { bad = 1; } }
            drop_bag(bag);
        }
        check_expect(!bad && (i == 0 ? poisoned > 520 && poisoned < 660 : poisoned > 15 && poisoned < 75), i == 0 ? "foe gear: an assassin's weapon is not poisoned about 59 times in a hundred" : "foe gear: another class's weapon is not poisoned about 4 times in a hundred");
    }
    bad = 0;
    for (i = 0; i < 8; i++) { bad += poisons[i] == 0; }
    check_expect(!bad, "foe gear: a weapon's poison is not each of the eight");
    {
        char text[300];
        df_u32 sword = item_create(game_state()->inventory_id,3,5,1);

        item_info(sword,text,sizeof(text));
        check_expect(!strstr(text,"Poisoned"), "item info: a clean sword says it is poisoned");
        object_edit(sword)->flags |= WEAPON_POISONED | ((df_u32)POISON_ARSENIC << WEAPON_POISON_SHIFT);
        item_info(sword,text,sizeof(text));
        check_expect(strstr(text,"Poisoned with Arsenic") != 0, "item info: a poisoned sword (1005) does not say with what");
        weapon_poison_spend(sword);
        item_info(sword,text,sizeof(text));
        check_expect(!strstr(text,"Poisoned"), "item info: a spent poison still shows");
        /* The player's own poison: a drug's (136..139) goes on a weapon and reads back whole. */
        weapon_poison_set(sword,POISON_FIRST+DRUG_POISON_FIRST+1);
        item_info(sword,text,sizeof(text));
        check_expect(weapon_poison(sword) == POISON_FIRST+DRUG_POISON_FIRST+1 && strstr(text,"Poisoned with Sursum") != 0, "weapon poison: a drug's poison did not go on the weapon or read back");
        weapon_poison_spend(sword);
        /* An enchanted sword that is no artifact is still told by 1001 (1012 is the artifact's, with no material). */
        {
            char plain[300];
            ItemEnchant *row = item_enchant_edit(0);
            int k;

            item_info(sword,plain,sizeof(plain));
            row->item = sword; row->identified = 1;
            for (k = 0; k < 10; k++) { row->type[k] = -1; row->param[k] = -1; }
            row->type[0] = 5; row->param[0] = 0;
            item_info(sword,text,sizeof(text));
            check_expect(item_enchanted(sword) && !magic_item_artifact(sword) && strlen(text) == strlen(plain), "item info: an enchanted sword that is no artifact is not told by record 1001");
            row->item = 0;
        }
        /* A bottle with a recipe is told by 1008 with the potion's name. */
        {
            df_u32 bottle = item_create(game_state()->inventory_id,POTION_GROUP,POTION_INDEX,-1);

            if (bottle) {
                object_edit(bottle)->message = 1;
                item_info(bottle,text,sizeof(text));
                check_expect(potion_name(0)[0] && strstr(text,potion_name(0)) != 0, "item info: a potion's bottle (1008) does not name the potion");
                drop_bag(bottle);
            }
        }
        drop_bag(sword);
    }
    character_state()->level = 1;
}

/* A creature an artifact summoned, left alone, vanishes (ai_update_creatures, flag 2). */
/* The stream's origin moves the creatures' bodies whole (dungeon_shift): the last clear point with the feet, not left in the old frame. */
#define SHIFT_CHECK_X 2048.0f
#define SHIFT_CHECK_Z -4096.0f
static void origin_shift_body(void)
{
    float feet[3];
    int i;

    character_state()->health = character_state()->max_health;
    arena(0);
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(0);
    /* A body that last stood clear where it stands (a sleeper's never stepped). */
    for (i = 0; i < 3; i++) { dg_foe[0].body.safe[i] = feet[i] = dg_foe[0].body.feet[i]; }
    dg_foe[0].body.have_safe = 1;
    dungeon_shift(SHIFT_CHECK_X, SHIFT_CHECK_Z);
    check_expect(dg_foe[0].body.feet[0] == feet[0] - SHIFT_CHECK_X && dg_foe[0].body.feet[2] == feet[2] - SHIFT_CHECK_Z
                 && dg_foe[0].body.safe[0] == dg_foe[0].body.feet[0] && dg_foe[0].body.safe[1] == feet[1] && dg_foe[0].body.safe[2] == dg_foe[0].body.feet[2],
                 "the stream's origin moved a creature's feet and left its last clear point in the old frame");
}

/*
 * A dead creature's ailments end, as FALL.EXE frees them with the creature: a blade's poison on the dead was kept in the shared table for good, never ticked, and enough
 * poisoned kills filled every AILMENTS slot until the player could catch nothing.
 */
#define DEAD_AILMENTS_LEVEL 10
static void dead_ailments(void)
{
    int i, held, left, level = character_state()->level;

    character_state()->health = character_state()->max_health;
    /* Above level 1, which no poison takes. */
    character_state()->level = DEAD_AILMENTS_LEVEL;
    arena(0);
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(0);
    dg_foe[0].fighter.level = DEAD_AILMENTS_LEVEL;
    for (i = 0; i < AILMENTS; i++) { poison_apply(0,POISON_FIRST+POISON_NUX_VOMICA,1); }
    for (held = i = 0; i < AILMENTS; i++) { held += magic_state()->ailment[i].active; }
    for (i = 0; i < 4 && dungeon_health(0) > 0; i++) { dungeon_hurt_nearest(&g_cam,1000,100000); }
    state_pass_minutes(1);
    for (left = i = 0; i < AILMENTS; i++) { left += magic_state()->ailment[i].active; }
    check_expect(held == AILMENTS && dungeon_health(0) <= 0 && left == 0 && poison_apply(-1,POISON_FIRST+POISON_NUX_VOMICA,1),
                 "a dead creature's poisons kept their slots, and the player could not be poisoned");
    ailments_cure(-1,1);
    character_state()->level = level;
}

static void summoned_alone(void)
{
    character_state()->health = character_state()->max_health;
    arena(0);
    dungeon_next_summoned(1);
    dungeon_open(&g_scene,g_kind,g_passive,g_rate); dungeon_loaded(0);
    dungeon_next_summoned(0);
    g_entity[1].dead = 1;
    dungeon_step(&g_scene,&g_cam,0.05f);
    check_expect(!g_entity[0].live, "a summoned creature left alone did not vanish");
}

void check_combat(const char *root)
{
    df_u32 sword;
    int i;
    check_capture(&g_before);
    options_close(); state_clear();
    character_state()->klass = 17; character_state()->race = 0; character_state()->level = 1;
    character_state()->health = character_state()->max_health = 100;
    character_state()->fatigue = 6400; character_state()->reflexes = 2;
    df_copy(character_state()->name,"Combat test",NAME_LEN);
    for (i = 0; i < ATTRS; i++) { character_state()->attribute[i] = 50; }
    for (i = 0; i < SKILLS; i++) { character_state()->skill[i] = 100; }
    check_expect(state_begin(),"combat test creates an independent player");
    object_edit(WORLD_ROOT)->place_key = 0x40000001u;
    sword = item_create(game_state()->inventory_id,3,5,1);
    dungeon_blood(-1,-1);
    check_doors(root);
    poisoned_weapons();
    rules(); ai_rules(); swings(sword); melee(sword); wide_pictures(sword); archery(); actions_end(); draw_and_release(); shielded_sting(); marker_pacification(); creature_teams(); archer_out_of_sight(); armor_wear(); mod_clothing(); injuries(); summoned_alone(); dead_ailments(); origin_shift_body(); flyer_corpse(); hunter_share_once(); god_swing(sword);
    untouched_rows();
    give_up_kept(); made_flags_kept();
    two_swings();
    small_creature_floor(); flying_creature_floor(); flight_stairwell();
    dungeon_close(); weapon_cancel(); check_restore(&g_before); state_restore_world();
    hold_round_trip(root);
}
