#include "check_state.h"
#include "check_doors.h"
#include "check_actions.h"
#include "check_progress.h"
#include "check_survival.h"
#include "check_encounter.h"
#include "check_curse.h"
#include "check_magic.h"
#include "check_util.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/travel/doors.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/tables/doordefs.h"
#include "engine/core/mem.h"
#include "engine/platform/fs.h"
#include "engine/scene/interact.h"
#include <string.h>

static TestSnapshot g_before;
static Scene g_scene;
static Mover g_door;
static Usable g_use;
static Camera g_camera;

static void fixture(int lock)
{
    mem_zero(&g_scene,sizeof(g_scene));
    mem_zero(&g_door,sizeof(g_door));
    mem_zero(&g_use,sizeof(g_use));
    g_scene.movers = &g_door; g_scene.nmovers = 1;
    g_scene.usables = &g_use; g_scene.nusables = 1;
    g_use.kind = USE_MOVER; g_use.model = g_use.sprite = -1;
    g_use.mover = 0; g_use.label = "door"; g_use.reach = 128;
    g_use.cy = 60; g_use.cz = 60; g_use.nz = 1;
    g_use.hw = 40; g_use.hh = 60; g_use.hd = 2;
    g_door.door = 1; g_door.lock = lock; g_door.next = -1;
    g_door.secs = 0.5f; g_door.ry = DF_TAU/4; g_door.z0 = 60;
    g_door.key.place = 50050; g_door.key.thing = 0x1234;
    mover_init(&g_door,1);
    camera_set(&g_camera,0,60,0,0,0);
    keep_clear();
}

static void choose_roll(int low, int high, int value)
{
    df_u32 seed;
    for (seed = 1; seed < 10000; seed++) {
        random_seed(seed);
        if (random_range(low,high) == value) { random_seed(seed); return; }
    }
    check_expect(0,"a deterministic original-RNG door roll exists");
}

static void pick(void)
{
    activate(&g_scene,&g_camera,MODE_STEAL,0,0,1,160,100);
}

static void lockpicking(void)
{
    df_u32 random, uses;
    const Keep *row;

    check_expect(lock_chance(50,5,10) == 25 && lock_chance(0,1,19) == 5 &&
                 lock_chance(100,30,2) == 95 && !lock_chance(100,30,20),
                 "original dungeon picking includes level, clamps 5..95 and refuses magical locks");
    check_expect(!strcmp(lock_hint(50,10),"This lock has nothing to fear from you...") &&
                 !strcmp(lock_hint(100,3),"You see a pathetic excuse for a lock...") &&
                 !strcmp(lock_hint(500,1),"This lock is an insult to your abilities...") &&
                 !strcmp(lock_hint(100,20),"This is a magically held lock..."),
                 "lock hints use the original text, including safe boosted-skill bounds");
    fixture(10); character_state()->skill[13] = 50; character_state()->level = 5;
    random = game_state()->random; uses = game_state()->skill_uses[13];
    activate(&g_scene,&g_camera,MODE_GRAB,0,0,1,160,100);
    check_expect(!mover_at_end(&g_door) && random == game_state()->random &&
                 uses == game_state()->skill_uses[13] &&
                 !strcmp(message_line(),lock_hint(50,10)),
                 "Grab reports difficulty in the HUD feed without a lockpick roll or training");
    choose_roll(0,100,26); pick();
    check_expect(g_door.lock == 10 && !mover_at_end(&g_door) &&
                 game_state()->skill_uses[13] == uses+1,"failed picking trains once and keeps the lock shut");
    random = game_state()->random; pick();
    /* The attempt is refused without a lockpick roll; the crime roll after it is the original's (archive.c 475..477), so the stream moves. */
    check_expect(game_state()->skill_uses[13] == uses+1,
                 "a failed lock cannot be retried at the same Lockpicking skill");
    keep_save(&g_scene,0,1,0,0,0,0,0);
    row = keep_find(g_door.key);
    check_expect(row && row->lock == 10 && row->game[0],"a failed attempt keeps game bytes without unlocking the door");
    check_expect(state_capture_world() && save_write(6),"save a failed lockpick in an isolated GFALL save");
    keep_clear();
    check_expect(save_read(6) && state_restore_world(),"reload failed lockpick state from the save codec");
    mover_init(&g_door,1); keep_restore(&g_scene,0,1,0,0,0,0,0);
    random = game_state()->random; pick();
    check_expect(g_door.lock == 10,"loading cannot bypass the failed-attempt restriction");
    character_state()->skill[13]++;
    choose_roll(0,100,26); pick();
    check_expect(!g_door.lock && mover_at_end(&g_door) &&
                 !strcmp(message_line(),lock_text(LOCK_OPEN)),
                 "a changed skill permits another attempt and a boundary roll unlocks and opens");
    random = game_state()->random; pick();
    check_expect(game_state()->random == random,"using a moving door cannot consume another roll");
    mover_step(&g_scene,1); pick(); mover_step(&g_scene,1);
    check_expect(!mover_at_end(&g_door) && !g_door.lock,"a picked door can be closed without relocking");
    keep_save(&g_scene,0,1,0,0,0,0,0);
    check_expect(state_capture_world() && save_write(6),"save a picked, closed door");
    fixture(10);
    check_expect(save_read(6) && state_restore_world(),"load a picked door through the save codec");
    keep_restore(&g_scene,0,1,0,0,0,0,0);
    check_expect(!g_door.lock && !mover_at_end(&g_door),"a picked door stays unlocked even when saved closed");
    g_door.lock = 10; choose_roll(0,100,0); pick();
    check_expect(!g_door.lock && mover_at_end(&g_door),
                 "a successful pick does not count as a failed attempt if a later action relocks the door");
    fixture(20); random = game_state()->random; uses = game_state()->skill_uses[13]; pick();
    check_expect(g_door.lock == 20 && uses == game_state()->skill_uses[13],
                 "a magically held door cannot be picked or used for skill training");
}

static void bashing(void)
{
    StrikeInfo strike;
    df_u32 random, uses;
    Mesh wall;
    Tri face;
    Instance model;

    check_expect(bash_chance(2) == 18 && bash_chance(19) == 1 &&
                 !bash_chance(20) && !bash_chance(0),"original bash chance is 20 minus the lock rating");
    fixture(19); mem_zero(&strike,sizeof(strike)); strike.hand = 0;
    dungeon_open(&g_scene,0,0,0);
    uses = game_state()->skill_uses[16]; choose_roll(1,100,2);
    dungeon_strike(&g_scene,&g_camera,&strike);
    check_expect(g_door.lock == 19 && game_state()->skill_uses[16] == uses+1,
                 "a missed melee hit reaches a door and trains Stealth on a failed bash");
    choose_roll(1,100,1); dungeon_strike(&g_scene,&g_camera,&strike);
    check_expect(!g_door.lock && mover_at_end(&g_door),"the original inclusive bash roll breaks and opens a lock");
    fixture(20); random = game_state()->random;
    door_strike(&g_scene,&g_camera);
    check_expect(g_door.lock == 20 && random == game_state()->random,"magical locks cannot be bashed open");
    fixture(2); g_camera.z = -100; random = game_state()->random;
    check_expect(!door_strike(&g_scene,&g_camera) && random == game_state()->random,"bashing cannot reach a distant door");
    fixture(2); g_door.door = 0;
    check_expect(!door_use(&g_scene,0,MODE_STEAL) && !door_strike(&g_scene,&g_camera),
                 "door rules do not turn a lever or lift into a lockpick target");
    fixture(2); mem_zero(&wall,sizeof(wall)); mem_zero(&face,sizeof(face)); mem_zero(&model,sizeof(model));
    face.x[0] = -100; face.y[0] = -100; face.z[0] = 30;
    face.x[1] = 100; face.y[1] = -100; face.z[1] = 30;
    face.x[2] = 0; face.y[2] = 200; face.z[2] = 30;
    wall.tris = &face; wall.ntris = 1; wall.cz = 30; wall.ex = wall.ey = 200;
    model.mesh = &wall; model.m[0] = model.m[4] = model.m[8] = 1;
    g_scene.models = &model; g_scene.nmodels = 1; random = game_state()->random;
    check_expect(!door_strike(&g_scene,&g_camera) && random == game_state()->random,
                 "a nearer wall blocks bashing without consuming a roll");
    dungeon_close();
}

static void keys_and_relocking(void)
{
    df_u32 key, bag, uses;
    ObjectInfo *item;

    fixture(10);
    check_expect(door_lock(&g_door,17) && door_unlock(&g_door) && !g_door.lock,
                 "an action can temporarily unlock a changed lock rating");
    check_expect(state_capture_world() && save_write(6) && save_read(6) && state_restore_world(),
                 "a door's underlying rating survives the save codec while unlocked");
    check_expect(door_relock(&g_door) && g_door.lock == 17,
                 "relocking restores the last action rating rather than the file's starting lock");
    fixture(10); uses = game_state()->skill_uses[13];
    bag = object_new(RECORD_CONTAINER,game_state()->inventory_id,0,100);
    key = item_create(bag,27,3,0); item = object_edit(key);
    check_expect(item != 0,"create the original unshipped key-slot fixture inside a carried container");
    if (item) {
        item->value = 50050; item->message = 10;
        door_use(&g_scene,0,MODE_INFO);
        check_expect(!mover_at_end(&g_door) && object_at(key),
                     "matching a key's message to the lock level does not satisfy the original location check");
        item->message = 50050;
        door_use(&g_scene,0,MODE_TALK);
        check_expect(mover_at_end(&g_door) && !g_door.lock && !object_at(key) &&
                     game_state()->skill_uses[13] == uses,
                     "any non-Steal mode consumes a matching carried key without a lockpick roll");
    }
    object_delete(bag);
}

static int inside_free(void) { return 1; }

/* Inside a building that is open, and in the player's own house, a locked inner door swings open with no key and no pick (door_try_open, weapons.c 453); its lock stays as it was. */
static void inner_doors_free(void)
{
    fixture(10);
    door_use(&g_scene,0,MODE_GRAB);
    check_expect(g_door.lock == 10 && !mover_at_end(&g_door) && !mover_busy(&g_scene,0),"inner door: a locked door opened with no key where no building lets it");
    door_set_inside_free(inside_free);
    door_use(&g_scene,0,MODE_GRAB);
    mover_step(&g_scene,1);
    check_expect(g_door.lock == 10 && mover_at_end(&g_door),"inner door: a locked door of an open building did not swing open, or lost its lock");
    door_set_inside_free(0);
}

static void magical_locks(void)
{
    int level;
    level = character_state()->level;
    character_state()->level = 40; fixture(10);
    magic_apply(18,-1,-1,40,1); choose_roll(1,100,1);
    door_use(&g_scene,0,MODE_GRAB);
    check_expect(!g_door.lock && mover_at_end(&g_door) && !(character_state()->conditions & 64),
                 "Open unlocks a pointed door and consumes its one-use condition");
    mover_step(&g_scene,1);
    magic_apply(19,-1,-1,40,1); choose_roll(1,100,1);
    door_use(&g_scene,0,MODE_GRAB);
    check_expect(g_door.lock == 40 && !mover_at_end(&g_door),"Wizard Lock closes an open door and locks it at the caster's level");
    check_expect(state_capture_world() && save_write(6) && save_read(6),"magical door ratings and the remaining Lock condition survive save/load");
    magic_remove(-1,-1); character_state()->level = level;
}

void check_doors(const char *root)
{
    state_capture_world(); check_capture(&g_before);
    check_magic_prepare();
    fs_set_root("build/ARENA2");
    check_expect(fs_make_dirs("gfall-door-data"),"create an isolated door-save fixture");
    fs_set_root("build/gfall-door-data/ARENA2");
    lockpicking(); bashing(); keys_and_relocking(); magical_locks(); inner_doors_free();
    check_actions(); check_progress(); check_survival(); check_encounter(); check_magic(); check_curse();
    fs_delete("gfall\\saves\\S0006.SAV");
    fs_remove_dir("gfall\\saves"); fs_remove_dir("gfall");
    fs_set_root("build/ARENA2"); fs_remove_dir("gfall-door-data"); fs_set_root(root);
    check_restore(&g_before); state_restore_world();
}

/* These two checks surround the existing fresh-process Hold combat save.
 * Exercise actual builder keys, not only a synthetic mover's codec row. */
void check_doors_hold(const Scene *scene)
{
    Mover *door;
    int i, count, skill;

    count = 0; skill = character_state()->skill[13];
    for (i = 0; i < scene->nusables && count < 2; i++) {
        if (scene->usables[i].kind != USE_MOVER) { continue; }
        door = &scene->movers[scene->usables[i].mover];
        if (!door->door || door->teleport || mover_at_end(door)) { continue; }
        /* The Hold need not ship with locked doors. Set a runtime lock, as a
         * dungeon action would, to test its real model/key through rebuilding. */
        door->lock = 2;
        character_state()->skill[13] = 50;
        choose_roll(0,100,count ? 100 : 0);
        door_use(scene,i,MODE_STEAL);
        if (!count) {
            check_expect(!door->lock && mover_at_end(door),"a lock on an actual Hold door can be picked and opened");
        } else {
            check_expect(door->lock > 0 && !mover_at_end(door),"an actual Hold lock remembers a failed attempt");
        }
        count++;
    }
    character_state()->skill[13] = skill;
    check_expect(count == 2,"the Hold fixture exercises both a picked and a failed lock");
}

void check_doors_loaded(const Scene *scene)
{
    const Keep *row;
    const Mover *door;
    int i, picked, failed, skill;

    picked = failed = 0; skill = character_state()->skill[13];
    for (i = 0; i < scene->nusables; i++) {
        if (scene->usables[i].kind != USE_MOVER) { continue; }
        door = &scene->movers[scene->usables[i].mover]; row = keep_find(door->key);
        if (!door->door || !row || !row->game[0]) { continue; }
        if (!row->lock) {
            picked++;
            check_expect(!door->lock && mover_at_end(door),"a fresh process restores the Hold's picked-open door");
        } else {
            failed++; character_state()->skill[13] = 50;
            door_use(scene,i,MODE_STEAL);
            check_expect(door->lock == row->lock,
                         "a fresh process retains the Hold door's failed-attempt restriction");
        }
    }
    character_state()->skill[13] = skill;
    check_expect(picked == 1 && failed == 1,"fresh-process Hold load finds both persistent lock outcomes");
}
