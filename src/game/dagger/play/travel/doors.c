#include "game/dagger/tables/settings.h"
#include "game/dagger/play/travel/doors.h"
#include "game/dagger/formats/sndfile.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/travel/actions.h"
#include "game/dagger/play/people/entry.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/tables/doordefs.h"
#include "engine/scene/interact.h"
#include "engine/scene/keep.h"

#define LOCK_ATTEMPT 0xd1
/* lockpick_door (archive.c 475..477), PICK_SEEN_ROLL and PICK_SEEN_BASE of entry.h: after every attempt at an inner door, a witness or a roll of 1..PICK_SEEN_ROLL under PICK_SEEN_BASE less Stealth is a crime of attempted breaking and the watch comes. */
/* A building's street door struck (weapon_melee_strike, func_000733AD.c 120..150): the game's answer (the building's bash), if it set one. */
static int (*g_street_bash)(const Usable *u);
void door_set_street_bash(int (*fn)(const Usable *u)) { g_street_bash = fn; }
/* Whether the dungeon is one of the three castles (Daggerfall, Wayrest, Sentinel: locations 50027, 50029, 50033), where bashing a door wakes the creatures the markers keep standing (monster_wake_all). */
static int (*g_in_castle)(void);
void door_set_castle(int (*fn)(void)) { g_in_castle = fn; }

static int (*g_inside_free)(void);
void door_set_inside_free(int (*fn)(void)) { g_inside_free = fn; }

static void pick_crime(void)
{
    if ((guards_witnesses() & 3) || random_range(1,PICK_SEEN_ROLL) < PICK_SEEN_BASE - character_state()->skill[SKILL_STEALTH]) {
        law_note(CRIME_ATTEMPTED_BREAKING);
        guards_summon(1);
    }
}
/* lockpick_door (archive.c:200..240): a pick succeeds with skill + (level - lock) * LOCK_PER_LEVEL held to LOCK_CHANCE_MIN..LOCK_CHANCE_MAX, rolled on 0..100; a lock of LOCK_IMPOSSIBLE
 * or more cannot be picked. Bashing opens it when 1..100 is at most BASH_BASE - lock (func_000733AD.c:136). */
#define LOCK_IMPOSSIBLE 20
#define LOCK_PER_LEVEL 5
#define LOCK_CHANCE_MIN GSI(LOCK_CHANCE_MIN)
#define LOCK_CHANCE_MAX GSI(LOCK_CHANCE_MAX)
#define BASH_BASE 20
/* The Lock and Open spells' effects, the door key (misc item 3) and the sounds of the lock opening and the bash. */
#define EFFECT_LOCK 16
#define EFFECT_OPEN 17
#define MISC_KEY 3
#define SND_LOCK_OPEN 60


int lock_chance(int skill, int level, int lock)
{
    int chance;

    if (lock <= 0 || lock >= LOCK_IMPOSSIBLE) { return 0; }
    chance = skill+(level-lock)*LOCK_PER_LEVEL;
    return chance < LOCK_CHANCE_MIN ? LOCK_CHANCE_MIN : chance > LOCK_CHANCE_MAX ? LOCK_CHANCE_MAX : chance;
}

int bash_chance(int lock)
{
    return lock > 0 && lock < LOCK_IMPOSSIBLE ? BASH_BASE-lock : 0;
}

static Mover *door_at(const Scene *scene, int usable)
{
    const Usable *u;

    if (!scene || usable < 0 || usable >= scene->nusables) { return 0; }
    u = &scene->usables[usable];
    if (u->kind != USE_MOVER || u->mover < 0 || u->mover >= scene->nmovers) { return 0; }
    return scene->movers[u->mover].door ? &scene->movers[u->mover] : 0;
}

static int tried(const Mover *door, int skill)
{
    const Keep *row;
    df_u32 previous;
    int i;

    /* Original records begin with lockpick_skill_tried == 0. */
    if (!skill) { return 1; }
    row = keep_find(door->key);
    if (!row || row->kind != KEEP_MOVER || row->game[0] != LOCK_ATTEMPT || !row->game[1]) { return 0; }
    previous = 0;
    for (i = 0; i < 4; i++) { previous |= (df_u32)row->game[i+4] << (i*8); }
    return previous == (df_u32)skill;
}

static Keep *door_state(const Mover *door)
{
    Keep *row;

    if (!door->key.place && !door->key.thing) { return 0; }
    row = keep_get(door->key,KEEP_MOVER);
    if (!row) { return 0; }
    row->lock = door->lock;
    row->at_end = (df_u8)(!door->teleport && mover_at_end(door));
    row->game[0] = LOCK_ATTEMPT;
    return row;
}

int door_lock(Mover *door, int rating)
{
    Keep *row;
    if (!door || rating < 0 || rating > 65535) { return 0; }
    row = door_state(door);
    if (!row) { return 0; }
    row->game[2] = (df_u8)rating; row->game[3] = (df_u8)(rating >> 8);
    row->lock = door->lock = rating;
    return 1;
}

int door_unlock(Mover *door)
{
    Keep *row;
    if (!door) { return 0; }
    row = door_state(door);
    if (!row) { return 0; }
    if (door->lock) {
        row->game[2] = (df_u8)door->lock; row->game[3] = (df_u8)(door->lock >> 8);
    }
    row->lock = door->lock = 0;
    return 1;
}

int door_relock(Mover *door)
{
    const Keep *row;
    int rating;
    if (!door) { return 0; }
    row = keep_find(door->key);
    rating = row && row->game[0] == LOCK_ATTEMPT ? df_ru16(row->game+2) : 0;
    if (!rating) { rating = door->lock ? door->lock : door->lock0; }
    return door_lock(door,rating);
}

static df_u32 find_key(const Mover *door)
{
    const ObjectInfo *item, *owner;
    int i, depth;
    df_u32 location;
    location = door->key.place & 65535u;
    for (i = 0; i < object_span(); i++) {
        item = object_row(i);
        /* door_key_match_cb compares both fields with the location ID.
         * Its lock-level argument is unused; 27/3 is an unshipped item slot. */
        if (!item->id || item->type != RECORD_ITEM || item->group != ITEM_GROUP_MISC || item->index != MISC_KEY ||
            item->value != (int)location || (df_u16)item->message != location) { continue; }
        owner = item;
        for (depth = 0; owner && depth < object_span(); depth++) {
            if (owner->parent == game_state()->entity_id) { return item->id; }
            owner = object_at(owner->parent);
        }
    }
    return 0;
}

int door_use(const Scene *scene, int usable, int mode)
{
    Mover *door;
    Keep *row;
    df_u32 key;
    int mover, skill, chance, i;

    if (mode < MODE_GRAB || mode > MODE_TALK) { return 0; }
    door = door_at(scene,usable);
    if (!door) { return 0; }
    mover = scene->usables[usable].mover;
    if (mover_busy(scene,mover)) { return 1; }
    if ((character_state()->conditions & COND_LOCK) && (door->lock <= 0 || mover_at_end(door))) {
        if (mover_at_end(door)) {
            if (mover_start(scene,mover) && random_range(1,100) <= magic_chance(-1,EFFECT_LOCK,-1)) {
                door_lock(door,character_state()->level);
            }
            return 1;
        }
        if (random_range(1,100) <= magic_chance(-1,EFFECT_LOCK,-1)) {
            door_lock(door,character_state()->level); return 1;
        }
    }
    if (door->lock <= 0 || mover_at_end(door) || !interact_locks()) {
        if (interact_use(scene,usable)) {
            dungeon_alert(-1);
            actions_trigger(scene,scene->usables[usable].model,LINK_EVENT_USE);
        }
        return 1;
    }
    /* door_try_open (weapons.c 453): inside a building that is open, and in the player's own house, a locked inner door swings open with no key and no pick. Its lock is as it was. */
    if (g_inside_free && g_inside_free()) {
        if (mover_start(scene,mover)) { dungeon_alert(-1); }
        return 1;
    }
    key = find_key(door);
    if (key) {
        if (mover_start(scene,mover) && door_unlock(door)) { object_delete(key); }
        return 1;
    }
    skill = character_state()->skill[SKILL_LOCKPICKING];
    if (mode != MODE_STEAL) {
        if (character_state()->conditions & COND_OPEN) {
            /* door_try_open (weapons.c 460..468): in use mode the spell's own chance is rolled on 1..100 bare (no level, no clamp, no limit of lock), so it can open a held lock. */
            chance = magic_chance(-1,EFFECT_OPEN,-1); magic_remove(-1,EFFECT_OPEN);
            if (random_range(1,100) <= chance && mover_start(scene,mover)) {
                door_unlock(door); dungeon_alert(-1);
            } else { msg_set("Spell effect failed."); }
            return 1;
        }
        msg_set(lock_hint(skill,door->lock));
        return 1;
    }
    if ((character_state()->conditions & COND_OPEN) && door->lock < LOCK_IMPOSSIBLE) {
        /* lockpick_door (steal mode, Open active): the spell's chance plus (level - lock) * 5, held to 5..95, rolled on 0..100; a lock of LOCK_IMPOSSIBLE fails first and keeps the spell. */
        chance = lock_chance(magic_chance(-1,EFFECT_OPEN,-1),character_state()->level,door->lock); magic_remove(-1,EFFECT_OPEN);
        if (random_range(0,100) <= chance && mover_start(scene,mover)) { door_unlock(door); dungeon_alert(-1); return 1; }
        msg_set(lock_text(LOCK_FAILED)); pick_crime();
        return 1;
    }
    chance = lock_chance(skill,character_state()->level,door->lock);
    if (!chance || tried(door,skill)) {
        msg_set(lock_text(LOCK_FAILED));
        if (!chance) { actions_trigger(scene,scene->usables[usable].model,LINK_EVENT_LOCK_FAIL); }
        pick_crime();
        return 1;
    }
    /* Secure the attempt before rolling, so a failed allocation cannot give
     * unlimited retries or leave a lock-changing row with an uninitialized lock. */
    row = door_state(door);
    if (!row) {
        msg_set("Cannot remember this lock.");
        return 1;
    }
    skill_use(SKILL_LOCKPICKING);
    if (random_range(0,100) <= chance) {
        door_unlock(door);
        mover_start(scene,mover);
        sound_at(SND_LOCK_OPEN,door->x0,door->y0,door->z0);
        msg_set(lock_text(LOCK_OPEN));
    } else {
        /* Only failure updates lockpick_skill_tried. A successful pick must
         * not become a failed attempt if a later action relocks the door. */
        row->game[1] = 1;
        for (i = 0; i < 4; i++) { row->game[i+4] = (df_u8)((df_u32)skill >> (i*8)); }
        msg_set(lock_text(LOCK_FAILED));
    }
    row->lock = door->lock;
    row->at_end = (df_u8)(!door->teleport && mover_at_end(door));
    /* Trigger callbacks can grow Keep: do not retain row across this call. */
    if (!door->lock) { dungeon_alert(-1); actions_trigger(scene,scene->usables[usable].model,LINK_EVENT_LOCK_PICKED); }
    else { actions_trigger(scene,scene->usables[usable].model,LINK_EVENT_LOCK_FAIL); }
    pick_crime();
    return 1;
}

int door_strike(const Scene *scene, const Camera *camera)
{
    UseHit hit;
    Mover *door;
    float dx, dz;
    int mover, chance;

    if (!camera) { return 0; }
    if (!interact_aim(scene,camera,&hit)) { return 0; }
    door = door_at(scene,hit.usable);
    if (!door) {
        const Usable *u;

        u = hit.usable >= 0 && hit.usable < scene->nusables ? &scene->usables[hit.usable] : 0;
        return u && u->kind == USE_PASSAGE && hit.dist <= STRIKE_MODEL_REACH && g_street_bash ? g_street_bash(u) : 0;
    }
    dx = door->x0-camera->x; dz = door->z0-camera->z;
    if (dx*dx+dz*dz > STRIKE_MODEL_REACH*STRIKE_MODEL_REACH) { return 0; }
    mover = scene->usables[hit.usable].mover;
    if (mover_busy(scene,mover)) { return 1; }
    if (door->lock <= 0 || mover_at_end(door)) {
        interact_use(scene,hit.usable);
        return 1;
    }
    /* weapon_melee_strike trains Stealth, even at a magically held door. */
    skill_use(SKILL_STEALTH);
    dungeon_alert(-1);
    if (g_in_castle && g_in_castle()) { dungeon_wake_sleepers(); }
    chance = bash_chance(door->lock);
    if (chance && random_range(1,100) <= chance && mover_start(scene,mover)) {
        door_unlock(door);
    }
    sound_at(SND_BASH,door->x0,door->y0,door->z0);
    return 1;
}
