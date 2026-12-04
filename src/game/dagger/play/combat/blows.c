#include "game/dagger/formats/sndfile.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/magic/enchant.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/travel/doors.h"
#include "game/dagger/play/travel/actions.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/play/cheats.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/combat/foegear.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/ui/msg.h"
#include "engine/scene/collide.h"
#include "engine/scene/interact.h"
#include "engine/core/mem.h"
#include "game/dagger/play/combat/dungeon_internal.h"
/*
 * What hits a creature, and the player's blows and arrows (split from dungeon.c on 2026-11-29): the ray to a wall and whether a point is seen, the splash of blood, the knock and the
 * hurt a blow gives, the player's swing resolved against what stands before it, an arrow let fly and the arrows' flight.
 */
static float minimum(float a, float b) { return a < b ? a : b; }
static float maximum(float a, float b) { return a > b ? a : b; }

/* A long ray is gathered in stretches: one box the length of the ray holds more triangles than the set, and the ones dropped are walls the ray would pass through, so far sleepers saw the player through the rock and woke. */
#define RAY_STRETCH 384.0f
static int wall_distance(const Scene *scene, const float *from, const float *dir, float length, float *hit)
{
    float start, stretch, a[3], b[3], origin[3], at;
    int k;
    if (!scene || !collide_use(scene)) { return 0; }
    collide_quiet(1);
    for (start = 0; start < length; start += RAY_STRETCH) {
        stretch = length-start < RAY_STRETCH ? length-start : RAY_STRETCH;
        for (k = 0; k < 3; k++) { a[k] = from[k]+dir[k]*start; b[k] = a[k]+dir[k]*stretch; origin[k] = a[k]; }
        collide_gather(minimum(a[0],b[0])-1,minimum(a[1],b[1])-1,minimum(a[2],b[2])-1,
                       maximum(a[0],b[0])+1,maximum(a[1],b[1])+1,maximum(a[2],b[2])+1);
        if (collide_ray(origin,dir,stretch,&at)) { *hit = start+at; collide_quiet(0); return 1; }
    }
    collide_quiet(0);
    return 0;
}

/* The middle of the player's body: half way from the floor to the eye, so a crouch (an eye 32 up) has it 16 up, not in the floor. */
float dg_chest(const Camera *cam)
{
    float feet;

    feet = move_body()->feet[1];
    return feet+(cam->y-feet)*0.5f;
}

/* A sight line stops this short of the point looked at, which may stand against its own wall. */
#define SIGHT_STOP_SHORT 1.0f
/*
 * 1 when nothing of the place stands between the two points. The engine's own line test (scene_line_blocked): the spans' boxes, the models' boxes, then each
 * model's triangles in its own frame, the first one met answering. It was a triangle gather every RAY_STRETCH of the line and a ray through what was gathered
 * (wall_distance, still the arrows' way: they need how far): the same answers (312 of 312 lines in the hold, 88 of 88 in Daggerfall's streets), 0.63 us a line
 * in a town on the host against 0.12, and no gather's limit for a long line to lose walls past. Asked for every creature awake, FOE_THINK_HZ times a second.
 */
int dg_visible(const Scene *scene, const float *from, const float *to)
{
    return !scene_line_blocked(scene, from, to, SIGHT_STOP_SHORT);
}

static void splash(const Scene *scene, const Entity *target, int green)
{
    Entity e;
    int i;
    if (dg_blood[green] < 0) { return; }
    for (i = 0; i < SPLASHES; i++) {
        if (dg_splash_time[i] > 0) { continue; }
        entity_init(&e); e.live = 1; e.x = target->x; e.y = target->y+FOE_CHEST_HEIGHT; e.z = target->z;
        e.pose[ENTITY_IDLE].slot[0] = (df_u16)dg_blood[green];
        e.pose[ENTITY_IDLE].w[0] = e.pose[ENTITY_IDLE].h[0] = SPLASH_SIZE;
        e.pose[ENTITY_IDLE].rate = SPLASH_RATE;
        dg_splash[i] = spawn_add(scene,&e,0); dg_splash_time[i] = SPLASH_LIFE;
        return;
    }
}

/* damage_knockback (damage.c 205): the throw of force and amount (a blow's are damage * KNOCK_FORCE_PER_DAMAGE and * KNOCK_AMOUNT_PER_DAMAGE) against the creature's weight, thrown the way yaw points; a throw already going is not
 * changed, and one under KNOCK_SPEED_MIN is that. */
static void foe_knock(FoeState *f, int force, int amount, float yaw)
{
    int weight, absorbed;

    weight = f->weight ? f->weight : foe_weight(f->kind);
    if (!weight || f->knock) { return; }
    absorbed = (amount*((force-weight)*256/(force+weight)))/256;
    f->knock = (float)((force/weight)*(amount-absorbed));
    if (f->knock < KNOCK_SPEED_MIN) { f->knock = KNOCK_SPEED_MIN; }
    f->knock_yaw = yaw;
}

void dungeon_knockback(int index, int force, int amount, float yaw)
{
    FoeState *f;

    if (index < 0 || index >= dg_count || dg_foe[index].entity->dead || !dg_foe[index].entity->live) { return; }
    f = &dg_foe[index];
    foe_knock(f,force,amount,yaw);
    f->hurt = FOE_HURT_TIME; f->entity->act = ENTITY_HURT; f->entity->hold = 1; f->entity->frame = 0;
}

void dungeon_wake_sleepers(void);
void dg_wake_sleepers(void)
{
    int k;

    for (k = 0; k < dg_count; k++) {
        if (dg_foe[k].sleeper && !dg_foe[k].entity->dead) { dg_foe[k].passive = 0; dg_foe[k].awake = 1; dg_foe[k].sleeper = 0; }
    }
}

int dg_hit_foe_from(const Scene *scene, int i, int damage, float yaw, int source)
{
    FoeState *f;
    Entity *e;
    df_u32 attacker, corpse;

    /* damage_apply returns 0 for any target from any source while the court's truce stands (qkey.c 545). */
    if (damage <= 0 || law_grace()) { return 0; }
    f = &dg_foe[i]; e = f->entity;
    damage = magic_absorb(i,damage); if (!damage) { return 0; }
    f->fighter.health -= damage; f->awake = 1; f->passive = 0;
    /* monster_wake_all: a sleeper hurt wakes every one in the place (the original; ours woke only the one). */
    if (f->sleeper) { dg_wake_sleepers(); }
    f->mind.detected = f->mind.encountered = 1; f->mind.give_up = FOE_GIVE_UP_HURT;
    attacker = source == TARGET_PLAYER ? game_state()->entity_id : 0;
    /* damage_spawn_splash: the second blood picture is the undead's, the others bleed the first. */
    splash(scene,e,foe_category(f->kind) == FOE_UNDEAD && !ENEMY_IS_CLASS(f->kind));
    if (f->fighter.health <= 0) {
        f->fighter.health = 0; e->dead = 1; e->radius = 0;
        e->act = ENTITY_DEAD; e->hold = 1; e->frame = 0; e->moving = 0;
        if (source == TARGET_PLAYER) { magic_soul_capture(i); }
        sound_at(SOUND_DEATH,e->x,e->y,e->z);
        state_event(EVENT_KILL,e->key.thing,attacker,damage);
        /* The corpse's container as it was before the death: a quest's creature has one made just below, and that making puts the hunter's share in (dg_share_made). */
        corpse = e->key.place || e->key.thing ? loot_container_find(e->key.place, e->key.thing) : 0;
        /* Event 2 of the quests: a creature a quest placed died. */
        /* What it carried for the quest goes into its corpse; one with no key of its own (made under the open sky) has no corpse container, and the item is set down. */
        if (dungeon_quest(i)) { quest_foe_killed_in(QUEST_FOE_NUMBER(dungeon_quest(i)), e->key.place || e->key.thing ? dungeon_container(i) : 0); }
        /*
         * The hunter's share (ours, docs/game-additions.md 58): a corpse's container is made when it is first opened, and the share is put in then (dg_share_made). One already
         * made before the death, for the creature's gear (an orc's, a class enemy's: dungeon_loaded), has it put in now. Not one the quest's corpse made just above: its making
         * put the share in already, and a second roll from the same seed gave a quest's creature its part twice (docs/fixed-bugs.md).
         */
        if (additions_on() && corpse && foe_share(f->kind) >= 0) {
            (void)foe_share_to(f->kind, e->key.place, e->key.thing, corpse);
        }
        if (dg_street_died) { dg_street_died(f->kind,e); }
        /* damage_creature_death: a watchman killed is counted by the Brotherhood (guild_count_crime(6, 1)). */
        if (source == TARGET_PLAYER && f->kind == ENEMY_CITY_WATCH) { guild_count_crime(GUILD_COUNT_KILL, GUILD_KILL_WATCH, game_state()->minutes); }
    } else {
        foe_knock(f,damage*KNOCK_FORCE_PER_DAMAGE,damage*KNOCK_AMOUNT_PER_DAMAGE,yaw);
        f->hurt = FOE_HURT_TIME; e->act = ENTITY_HURT; e->hold = 1; e->frame = 0;
        state_event(EVENT_HURT,e->key.thing,attacker,damage);
    }
    dg_store_health(f);
    return damage;
}

int dg_hit_foe(const Scene *scene, int target, int damage, float yaw)
{
    return dg_hit_foe_from(scene,target,damage,yaw,TARGET_PLAYER);
}

static int miss_sound(int weapon, int kind)
{
    if (weapon >= 0 && foe_parries(kind)) {
        /* Watcom rand() < 32768 always succeeds; retain that original check. */
        random_range(0,RAND_MAX_WATCOM); return random_range(SOUND_PARRY_FIRST,SOUND_PARRY_LAST);
    }
    return swing_sound(weapon);
}

static void resolve_player(const Scene *scene, const Camera *cam, int target, const StrikeInfo *s, int index, int material)
{
    FighterInfo a;
    FoeState *f;
    int skill, part, chance, base, damage, expert, backstab;
    float toward;
    f = &dg_foe[target];
    fighter_player(&a);
    part = struck_part(random_range(0,BODY_PART_ROLLS-1));
    skill = weapon_skill(index);
    expert = index >= 0 && (weapon_proficiency(index) & game_state()->career.expert);
    chance = a.skill[skill] + (expert ? a.level : 0);
    toward = df_atan2(cam->x-f->entity->x,cam->z-f->entity->z)-f->entity->yaw;
    backstab = df_cos(toward) < df_cos(BACKSTAB_ARC*DF_TAU/ANGLE_FULL) ? a.skill[SKILL_BACKSTABBING] : 0;
    chance += backstab;
    skill_use(skill); skill_use(SKILL_CRITICAL_STRIKE); if (backstab) { skill_use(SKILL_BACKSTABBING); }
    if (!god_mode() && index >= 0 && material < f->fighter.metal) {
        f->awake = 1; dg_store_health(f);
        msg_set(TEXT_WEAPON_INEFFECTIVE);
        sound_at(miss_sound(index,f->kind),f->entity->x,f->entity->y+FOE_CHEST_HEIGHT,f->entity->z); return;
    }
    chance = attack_chance(&a,&f->fighter,chance,index,index >= 0 ? material_hit(material) : 0,
                              part,s->hit,random_range(1,100));
    f->awake = 1;
    if (!god_mode() && random_range(0,100) > chance) {
        sound_at(miss_sound(index,f->kind),f->entity->x,f->entity->y+FOE_CHEST_HEIGHT,f->entity->z);
        dg_store_health(f); return;
    }
    base = index >= 0 ? random_range(weapon_damage(index,0),weapon_damage(index,1)) :
        random_range(a.skill[SKILL_HAND_TO_HAND]/HAND_DAMAGE_MIN_DIV+1,a.skill[SKILL_HAND_TO_HAND]/HAND_DAMAGE_MAX_DIV+1);
    damage = attack_damage(&a,&f->fighter,index,material,s->damage,expert,base);
    /* damage_bonus_vs_target: a creature of a class is a humanoid. */
    if (index >= 0 && s->item) { damage += enchant_hit_bonus(s->item, foe_enchant_category(f->kind)); if (damage < 0) { damage = 0; } }
    if (god_mode() && damage < 1) { damage = 1; }
    if (backstab && random_range(1,100) <= backstab) { damage *= BACKSTAB_MULTIPLIER; msg_set("Backstab!"); }
    /* Event 21: the player hit a creature of a quest. */
    if (damage && dungeon_quest(target)) { quest_foe_hit(QUEST_FOE_NUMBER(dungeon_quest(target))); }
    damage = dg_hit_foe(scene,target,damage,cam->yaw);
    /* A weapon the player poisoned: the first blow that wounds puts the poison on the creature (which may resist) and is spent (qkey.c 403..408). */
    if (damage && s->item && weapon_poison(s->item)) { poison_apply(target,weapon_poison(s->item),0); weapon_poison_spend(s->item); }
    if (damage && index >= 0 && s->item) { enchant_strike(s->item, target, damage); }
    if (damage) {
        sound_at(random_range(SOUND_HIT_FIRST,SOUND_HIT_FIRST+SOUND_HIT_COUNT-1),f->entity->x,f->entity->y+FOE_CHEST_HEIGHT,f->entity->z); item_wear(s->item,damage);
        item_wear(f->equipped[armor_slot(part)],damage);
    }
}

void dg_launch_arrow(const Camera *cam, int source, df_u32 weapon, int index, int material)
{
    ArrowInfo *arrow;
    Basis b;
    int i, slot = -1;
    /* A free place, or with none free the arrow that has been longest in a wall gives up its own. */
    for (i = 0; i < ARROWS; i++) {
        if (!dg_arrow[i].live) { slot = i; break; }
        if (dg_arrow[i].stuck > 0 && (slot < 0 || dg_arrow[i].stuck < dg_arrow[slot].stuck)) { slot = i; }
    }
    for (i = slot; i >= 0 && i == slot; i++) {
        arrow = &dg_arrow[i];
        mem_zero(arrow,sizeof(*arrow)); arrow->live = 1; arrow->source = source;
        arrow->weapon = weapon; arrow->index = index; arrow->material = material;
        camera_basis(cam,&b);
        arrow->direction[0] = b.fx*b.cp; arrow->direction[1] = b.sp; arrow->direction[2] = b.fz*b.cp;
        arrow->at[0] = cam->x; arrow->at[1] = cam->y; arrow->at[2] = cam->z;
        if (source < 0) {
            /* The player's arrow leaves from the bow (ARROW_START_*), not from the eye. */
            arrow->at[0] += arrow->direction[0]*ARROW_START_FORWARD + b.rx*ARROW_START_RIGHT;
            arrow->at[1] += arrow->direction[1]*ARROW_START_FORWARD - ARROW_START_DOWN;
            arrow->at[2] += arrow->direction[2]*ARROW_START_FORWARD + b.rz*ARROW_START_RIGHT;
            /*
             * The bow is low and to the right of the eye, so an arrow flown parallel to the view would hit that far
             * under and beside the crosshair, and cross the screen near the bottom corner. It flies instead toward
             * where the crosshair rests: the first wall on the view's ray, or the arrow's range.
             */
            {
                float aim[3], reach, length;
                int k;

                reach = ARROW_RANGE;
                if (wall_distance(dg_scene,&cam->x,arrow->direction,ARROW_RANGE,&length)) { reach = length; }
                if (reach < ARROW_CONVERGE_MIN) { reach = ARROW_CONVERGE_MIN; }
                for (k = 0; k < 3; k++) { aim[k] = (&cam->x)[k]+arrow->direction[k]*reach-arrow->at[k]; }
                length = df_sqrt(aim[0]*aim[0]+aim[1]*aim[1]+aim[2]*aim[2]);
                if (length > 0) { for (k = 0; k < 3; k++) { arrow->direction[k] = aim[k]/length; } }
            }
        }
        /* The whoosh of an arrow leaving, the player's or a creature's (GFALL's own). */
        sound_at(SND_ARROW_WHOOSH,arrow->at[0],arrow->at[1],arrow->at[2]);
        return;
    }
}

void dungeon_strike(const Scene *scene, const Camera *cam, const StrikeInfo *s)
{
    const ObjectInfo *item;
    Entity *e;
    float dx, dz, distance, point[3], from[3], facing;
    int i, hits, index, material;
    if (!s || s->hand < 0 || !cam) { return; }
    magic_hostile();
    item = object_at(s->item); index = item ? item->index : -1; material = item ? item->material : 0;
    if (s->bow) { dg_launch_arrow(cam,-1,s->item,index,material); return; }
    hits = 0;
    /* While the court's truce stands, the first swing with an enemy in reach only ends it: nothing is hit, nothing opens, nothing is heard (weapon_melee_strike, func_000733AD.c 88..90). */
    if (law_grace()) {
        for (i = 0; i < dg_count; i++) {
            e = dg_foe[i].entity;
            if (e->dead || !e->live || dungeon_team(i) == TEAM_PLAYER) { continue; }
            dx = e->x-cam->x; dz = e->z-cam->z;
            if (df_sqrt(dx*dx+dz*dz) <= MELEE_REACH && df_absf(e->y-move_body()->feet[1]) <= MELEE_REACH) { law_grace_end(); return; }
        }
    }
    /* The ray of a blow starts at the middle of the body, not a fixed 35 under the eye: crouched, the eye is 32 above the floor and 35 under it is in the floor, where no blow would ever be seen to connect. */
    from[0] = cam->x; from[1] = dg_chest(cam); from[2] = cam->z;
    for (i = 0; i < dg_count; i++) {
        e = dg_foe[i].entity;
        if (e->dead || !e->live || dungeon_team(i) == TEAM_PLAYER) { continue; }
        dx = e->x-cam->x; dz = e->z-cam->z;
        distance = df_sqrt(dx*dx+dz*dz);
        if (df_absf(e->y-move_body()->feet[1]) > MELEE_REACH) { continue; }
        facing = df_cos(df_atan2(dx,dz)-cam->yaw);
        if (distance > MELEE_REACH || (distance > MELEE_ARC_SKIP && facing <= df_cos(MELEE_ARC*DF_TAU/ANGLE_FULL))) {
            /* Its middle is out of the blow's reach or arc: the blow still lands on what its picture covers (dungeon.h, dungeon_picture_half), the picture standing across the
             * player's view within the reach ahead. */
            float ahead = dx*df_sin(cam->yaw)+dz*df_cos(cam->yaw), aside = dx*df_cos(cam->yaw)-dz*df_sin(cam->yaw);

            if (ahead <= 0 || ahead > MELEE_REACH || df_absf(aside) > dungeon_picture_half(e,cam->x,cam->z)) { continue; }
        }
        point[0] = e->x; point[1] = e->y+FOE_CHEST_HEIGHT; point[2] = e->z;
        if (!dg_visible(scene,from,point)) { continue; }
        dungeon_alert(i);
        resolve_player(scene,cam,i,s,index,material); hits++;
    }
    dg_turned = -1;
    if (dg_street_hit) { hits += dg_street_hit(cam); }
    /* A folk that turned at this swing takes the blow like any creature (the swing that turned it is not free). */
    if (dg_turned >= 0 && dg_turned < dg_count && !dg_foe[dg_turned].entity->dead) { resolve_player(scene,cam,dg_turned,s,index,material); }
    dg_turned = -1;
    if (!hits) {
        play_sound(swing_sound(index));
        actions_strike(scene,cam,5);
        door_strike(scene,cam);
    }
}

static void recover_to(df_u32 container)
{
    df_u32 arrow;
    int i;
    if (!container) { return; }
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *o;
        o = object_row(i);
        if (o->id && o->parent == container && o->type == RECORD_ITEM && o->group == ITEM_GROUP_WEAPON && o->index == WEAPON_ARROW) {
            if (o->count < 199) { object_edit(o->id)->count++; }
            return;
        }
    }
    arrow = item_create(container,ITEM_GROUP_WEAPON,WEAPON_ARROW,0);
    if (arrow) { object_edit(arrow)->count = 1; }
}

void dg_arrows_step(const Scene *scene, const Camera *cam, float dt)
{
    ArrowInfo *a;
    StrikeInfo s;
    Camera aim;
    float wall, length, nearest, along, dx, dy, dz, r, closest, half, centre[3];
    Entity *e;
    int i, j, target, blocked, k, pedestrian;
    for (i = 0; i < ARROWS; i++) {
        a = &dg_arrow[i]; if (!a->live) { continue; }
        /* In a wall: it stays where it struck until its time is up. */
        if (a->stuck > 0) {
            a->stuck -= dt;
            if (a->stuck <= 0) { a->stuck = 0; a->live = 0; }
            continue;
        }
        length = ARROW_SPEED*dt; if (length > ARROW_RANGE-a->distance) { length = ARROW_RANGE-a->distance; }
        wall = length; blocked = wall_distance(scene,a->at,a->direction,length,&wall);
        nearest = blocked ? wall : length; target = -2;
        for (j = a->source >= 0 && !dg_allies ? dg_count : 0; j <= dg_count; j++) {
            if (j == dg_count) {
                if (dungeon_team(a->source) == TEAM_PLAYER) { continue; }
                dx = cam->x-a->at[0]; dy = dg_chest(cam)-a->at[1]; dz = cam->z-a->at[2]; r = 30; e = 0;
            } else {
                e = dg_foe[j].entity; if (e->dead || !e->live || dungeon_team(j) == dungeon_team(a->source)) { continue; }
                dx = e->x-a->at[0]; dy = e->y+BODY_MIDDLE-a->at[1]; dz = e->z-a->at[2];
                r = e->radius > 20 ? e->radius : 20; r += 20;
            }
            along = dx*a->direction[0]+dy*a->direction[1]+dz*a->direction[2];
            closest = dx*dx+dy*dy+dz*dz-along*along;
            if (closest > r*r) {
                /* Past the ball round its middle: through what a creature's picture covers (dungeon.h, dungeon_picture_ray). */
                if (j == dg_count || closest > FOE_PICTURE_MOST*FOE_PICTURE_MOST || !dungeon_picture_ray(e,a->at,a->direction,&along)) { continue; }
            } else {
                half = df_sqrt(r*r-closest);
                if (along+half < 0) { continue; }
                along -= half;
                if (along < 0) { along = 0; }
            }
            if (along <= nearest) {
                centre[0] = a->at[0]+dx; centre[1] = a->at[1]+dy; centre[2] = a->at[2]+dz;
                if (dg_visible(scene,a->at,centre)) { nearest = along; target = j; }
            }
        }
        /* The player's arrow also meets the street's people (a folk turns on the player, a citizen falls). */
        pedestrian = -1;
        if (a->source < 0) {
            float d;

            pedestrian = dungeon_street_ray(a->at,a->direction,nearest,ARROW_STREET_RADIUS,&d);
            if (pedestrian >= 0) { nearest = d; target = -3; }
        }
        for (k = 0; k < 3; k++) { a->at[k] += a->direction[k]*nearest; }
        a->distance += nearest;
        if (target == -3) {
            sound_at(SND_ARROW_STRIKE,a->at[0],a->at[1],a->at[2]);
            target = dungeon_street_strike(pedestrian);
            if (target < 0) { a->live = 0; continue; }
        }
        if (target >= 0) {
            sound_at(SND_ARROW_STRIKE,a->at[0],a->at[1],a->at[2]);
            if (a->source < 0) {
                mem_zero(&s,sizeof(s)); s.hand = 0; s.bow = 1; s.item = a->weapon;
                /* Use the shot's origin to judge the angle even if the player moved before impact. */
                aim = *cam;
                aim.x = a->at[0]-a->distance*a->direction[0];
                aim.z = a->at[2]-a->distance*a->direction[2];
                aim.yaw = df_atan2(a->direction[0],a->direction[2]);
                resolve_player(scene,&aim,target,&s,a->index,a->material); recover_to(dungeon_container(target));
            } else {
                FighterInfo player;
                const FighterInfo *victim;
                FoeState *archer;
                int chance, part, damage, before, hit_player;

                archer = &dg_foe[a->source];
                hit_player = target == dg_count;
                if (hit_player) { fighter_player(&player); victim = &player; }
                else { victim = &dg_foe[target].fighter; }
                part = struck_part(random_range(0,BODY_PART_ROLLS-1));
                chance = attack_chance(&archer->fighter,victim,archer->fighter.skill[SKILL_ARCHERY],16,0,part,0,random_range(1,100));
                if (hit_player) { skill_use(SKILL_DODGING); }
                if (random_range(0,100) <= chance) {
                    damage = random_range(weapon_damage(16,0),weapon_damage(16,1));
                    if (hit_player) {
                        before = character_state()->health;
                        damage_player(damage,part);
                        enchant_reflect(a->source,foe_enchant_category(archer->kind),before-character_state()->health);
                    } else { dg_hit_foe_from(scene,target,damage,df_atan2(a->direction[0],a->direction[2]),a->source); }
                }
                recover_to(hit_player ? game_state()->inventory_id : dungeon_container(target));
            }
            a->live = 0;
        } else if (blocked || a->distance >= ARROW_RANGE) {
            if (blocked) {
                UseHit hit;
                interact_cast(scene,a->at[0]-a->direction[0]*(nearest+1),
                    a->at[1]-a->direction[1]*(nearest+1),a->at[2]-a->direction[2]*(nearest+1),
                    a->direction[0],a->direction[1],a->direction[2],nearest+2,&hit);
                if (hit.model >= 0) { actions_trigger(scene,hit.model,LINK_EVENT_STRIKE); }
                /* GFALL's own: the arrow stays in the wall for a while, with the sound of its strike. FALL.EXE frees it there at once and in silence (bow-and-arrow.md); an arrow at the
                 * end of its range still goes so. */
                a->stuck = ARROW_STUCK_SECONDS;
                sound_at(SND_ARROW_STRIKE,a->at[0],a->at[1],a->at[2]);
                continue;
            }
            a->live = 0;
        }
    }
}
