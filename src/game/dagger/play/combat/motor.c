#include "game/dagger/tables/magic.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/magic/enchant.h"
#include "game/dagger/play/travel/actions.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/play/combat/foegear.h"
#include "engine/scene/walker.h"
#include "engine/core/mem.h"
#include "game/dagger/play/combat/dungeon_internal.h"
/*
 * The creatures' own step (split from dungeon.c on 2026-11-29): whom each takes for its target, its blow and its swing, its voice, its walk and its fall as a corpse, and the frame's
 * walk of them all (dungeon_step). The rules it follows are ai.c's; what its blows do to a creature is blows.c's.
 */
static int target_live(int target)
{
    if (target == TARGET_PLAYER) { return character_state()->health > 0; }
    return target >= 0 && target < dg_count && dg_foe[target].entity->live && !dg_foe[target].entity->dead;
}

static void target_point(const Camera *cam, int target, float point[3])
{
    const Entity *entity;

    entity = dungeon_entity(target);
    point[0] = entity ? entity->x : cam->x;
    point[1] = entity ? entity->y+BODY_MIDDLE : dg_chest(cam);
    point[2] = entity ? entity->z : cam->z;
}

static int target_opposes(const FoeState *foe, int target)
{
    return target_live(target) && foe->team != dungeon_team(target);
}

/* Opposing actors in the active area are scored by proximity, sight, and
 * whether they already have a target. Skip rays that cannot win. */
static int pick_target(const Scene *scene, const Camera *cam, FoeState *foe)
{
    float from[3], to[3], dx, dy, dz, distance;
    int target, best, best_score, score;

    if (!dg_allies && foe->team == TEAM_HOSTILE) { return target_opposes(foe,TARGET_PLAYER) ? TARGET_PLAYER : TARGET_NONE; }
    from[0] = foe->entity->x; from[1] = foe->entity->y+FOE_CHEST_HEIGHT; from[2] = foe->entity->z;
    best = TARGET_NONE; best_score = -1;
    /* The original considers the creatures in list order, then the player. */
    for (target = 0; target <= dg_count; target++) {
        int candidate;

        candidate = target == dg_count ? TARGET_PLAYER : target;
        if (!target_opposes(foe,candidate)) { continue; }
        target_point(cam,candidate,to);
        dx = to[0]-from[0]; dy = to[1]-from[1]; dz = to[2]-from[2];
        distance = df_sqrt(dx*dx+dy*dy+dz*dz);
        if (distance > FOE_ACTIVE_RANGE) { continue; }
        score = TARGET_SCORE_BASE-(int)distance/TARGET_SCORE_DISTANCE_DIV;
        if (dungeon_target(candidate) == TARGET_NONE) { score += TARGET_SCORE_IDLE; }
        if (score+TARGET_SCORE_SEEN <= best_score) { continue; }
        if (dg_visible(scene,from,to)) { score += TARGET_SCORE_SEEN; }
        if (score > best_score) { best = candidate; best_score = score; }
    }
    if (foe->summoned && best_score < SUMMON_GIVE_UP_SCORE) { return TARGET_NONE; }
    return best;
}

/* A creature's hit effects on a creature (damage_monster_hit_effects: only the unarmed attack slots call it). */
static void creature_hit_effects(int kind, int source, int target)
{
    FoeState *victim = &dg_foe[target];

    if ((kind == ENEMY_SPIDER || kind == ENEMY_GIANT_SCORPION) && !magic_chance(target,0,-1)) { magic_apply(SPELL_CREATURE_PARALYSIS,source,target,0,0); }
    if (kind == ENEMY_NYMPH) {
        victim->fighter.fatigue -= random_range(NYMPH_FATIGUE_MIN,NYMPH_FATIGUE_MAX)*FATIGUE_UNIT;
        if (victim->fighter.fatigue < 0) { victim->fighter.fatigue = 0; }
    }
}

static void monster_strike(const Scene *scene, const Camera *cam, FoeState *foe, int target)
{
    FighterInfo player;
    const FighterInfo *victim;
    const ObjectInfo *weapon;
    float from[3], to[3], dx, dy, dz, distance, yaw;
    int i, part, chance, damage, dealt, total, skill, index, material, category, source;
    df_u32 weapon_id;

    target_point(cam,target,to);
    from[0] = foe->entity->x; from[1] = foe->entity->y+FOE_CHEST_HEIGHT; from[2] = foe->entity->z;
    dx = to[0]-from[0]; dy = to[1]-from[1]; dz = to[2]-from[2];
    distance = dx*dx+dy*dy+dz*dz;
    if (distance > MELEE_REACH*MELEE_REACH) { return; }
    yaw = df_atan2(dx,dz);
    if (distance > MELEE_ARC_SKIP*MELEE_ARC_SKIP && df_cos(yaw-foe->entity->yaw) <= df_cos(MELEE_ARC*DF_TAU/ANGLE_FULL)) { return; }
    if (!dg_visible(scene,from,to)) { return; }
    /* The court's truce (D_001962B2) is ended by the first melee strike near an enemy, anyone's, and that strike is a dud (weapon_melee_strike, func_000733AD.c 88..90). */
    if (law_grace()) { law_grace_end(); return; }
    if (target == TARGET_PLAYER) {
        fighter_player(&player); player.metal = curse_min_metal(); victim = &player;
        category = curse_beast() ? foe_category(curse_form() == CURSE_FORM_WEREWOLF ? ENEMY_WEREWOLF : ENEMY_WEREBOAR) : FOE_HUMANOID;
    } else {
        victim = &dg_foe[target].fighter;
        category = foe_enchant_category(dg_foe[target].kind);
    }
    source = (int)(foe-dg_foe);
    part = struck_part(random_range(0,BODY_PART_ROLLS-1)); total = 0;
    weapon_id = foe->equipped[EQUIP_RIGHT_HAND]; weapon = object_at(weapon_id);
    index = weapon && weapon->condition > 0 ? weapon->index : -1;
    material = index >= 0 ? weapon->material : 0; skill = weapon_skill(index);
    for (i = 0; i < (index < 0 && foe->def ? FOE_ATTACKS : 1); i++) {
        if (index < 0 && foe->def && (!foe->def->minimum[i] || random_range(0,PERCENT-1) >= FOE_ATTACK_TRY_BASE-(character_state()->reflexes-REFLEXES_NORMAL)*FOE_ATTACK_TRY_PER_REFLEX)) { continue; }
        chance = attack_chance(&foe->fighter,victim,foe->fighter.skill[skill],index,
            index >= 0 ? material_hit(material) : 0,part,0,random_range(1,100));
        if (target == TARGET_PLAYER) { skill_use(SKILL_DODGING); }
        if (random_range(0,100) > chance || (index >= 0 && material < victim->metal)) { continue; }
        damage = index >= 0 ? random_range(weapon_damage(index,0),weapon_damage(index,1)) :
            foe->def ? random_range(foe->def->minimum[i],foe->def->maximum[i]) :
            random_range(foe->fighter.skill[SKILL_HAND_TO_HAND]/HAND_DAMAGE_MIN_DIV+1,foe->fighter.skill[SKILL_HAND_TO_HAND]/HAND_DAMAGE_MAX_DIV+1);
        damage = attack_damage(&foe->fighter,victim,index,material,0,0,damage);
        if (index >= 0) {
            damage += enchant_hit_bonus_for(weapon_id,category,source,foe->fighter.level);
            if (foe->entity->dead) { break; }
        }
        if (target == TARGET_PLAYER) {
            int before;

            before = character_state()->health;
            damage_player(damage,part); dealt = before-character_state()->health;
            if (dealt > 0 && index < 0) { ailments_strike(source,foe->kind); }
        } else {
            dealt = dg_hit_foe_from(scene,target,damage,yaw,source);
            if (dealt > 0) { item_wear(dg_foe[target].equipped[armor_slot(part)],dealt); }
            /* damage_monster_hit_effects against a creature of the other team (damage.c 80): a spider's or scorpion's touch paralyses it unless it is already; a nymph drains its fatigue (the collapse that follows is the player's alone, so none here). The diseases and the curses do nothing to a creature, and lycanthropy and vampirism touch only the player. */
            if (dealt > 0 && index < 0) { creature_hit_effects(foe->kind,source,target); }
        }
        if (dealt > 0) {
            total += dealt;
            /* A poisoned weapon's first wound: the poison on the victim (it may resist), and spent. */
            if (index >= 0 && weapon_poison(weapon_id)) { poison_apply(target,weapon_poison(weapon_id),0); weapon_poison_spend(weapon_id); }
            if (index >= 0) { enchant_strike_for(weapon_id,source,target,foe->fighter.level,dealt); }
            if (target == TARGET_PLAYER) { enchant_reflect(source,foe_enchant_category(foe->kind),dealt); }
        }
        if (index >= 0 && !foe->entity->dead) { item_wear(weapon_id,dealt); }
        if (foe->entity->dead || !target_live(target)) { break; }
    }
    sound_at(total ? random_range(SOUND_CLAW_HIT_FIRST,SOUND_CLAW_HIT_FIRST+1) : SOUND_CLAW_MISS,from[0],from[1],from[2]);
}

static void monster_swing(const Scene *scene, const Camera *cam, FoeState *foe)
{
    int target, count;

    count = dg_count;

    if (dg_allies) {
        for (target = 0; target < count && !foe->entity->dead; target++) {
            if (target_opposes(foe,target)) { monster_strike(scene,cam,foe,target); }
        }
    }
    if (!foe->entity->dead && target_opposes(foe,TARGET_PLAYER)) { monster_strike(scene,cam,foe,TARGET_PLAYER); }
}

static void foe_voice(FoeState *f, int variant)
{
    int id;
    if (f->kind == ENEMY_CITY_WATCH) { id = ENEMY_VOICE_BASE+ENEMY_CITY_WATCH*ENEMY_VOICE_STRIDE+1; }
    else if (ENEMY_IS_CLASSIC(f->kind)) { id = ENEMY_VOICE_BASE+f->kind*ENEMY_VOICE_STRIDE+variant; }
    else { return; }
    sound_at(id,f->entity->x,f->entity->y+f->body.height/2,f->entity->z);
}

static void foe_move(FoeState *f, const Scene *scene, float dx, float dz, float dt)
{
    if (f->def && (f->def->flags & FOE_FLAG_FLYING)) { body_fly_step(&f->body,scene,dx,f->body.vy*dt,dz); }
    else { body_step(&f->body,scene,dx,dz,dt); }
}

/* A flyer killed in the air drops under gravity until its body lands, then lies there. The body flew with no gravity; a corpse is not flying. */
static void corpse_fall(FoeState *f, const Scene *scene, float dt)
{
    Entity *e;

    if (!f->def || !(f->def->flags & FOE_FLAG_FLYING) || f->body.grounded) { return; }
    e = f->entity;
    f->body.gravity = WALK_GRAVITY;
    body_step(&f->body,scene,0,0,dt);
    e->x = f->body.feet[0]; e->y = f->body.feet[1]; e->z = f->body.feet[2];
}

/* The Speed roll of a melee swing (see FOE_SWING_SPEED_DIV): the steps of the original that fell in this frame, each rolled; 1 when one passed. */
static int swing_roll(FoeState *f, float dt)
{
    int speed;

    speed = f->fighter.attribute[ATTR_SPD];
    f->swing_clock += dt*FOE_THINK_HZ;
    while (f->swing_clock >= 1) {
        f->swing_clock -= 1;
        if (speed <= 0 || random_range(0,RAND_MAX_WATCOM) % speed < speed/FOE_SWING_SPEED_DIV + FOE_SWING_SPEED_ADD) { f->swing_clock = 0; return 1; }
    }
    return 0;
}

/*
 * The far looks' clock (FOE_SIGHT_FAR_HZ), 0 up to FOE_SIGHT_FAR_PERIOD and round again, moved by dungeon_step: creature index looks far off in the frame
 * the clock passes its slot, (index & (FOE_RETARGET_SLOTS - 1)) eighths of the period in, so the creatures share the frames out between them. A wait counted
 * from each one's last look kept those woken together in step, and every one of them looked in the same frame (25 of the hold's 32 in its first).
 */
static float g_sight_clock;

/* 1 when the clock passed creature index's slot in the last dt seconds. */
static int far_slot_passed(int index, float dt)
{
    float at;
    float was;

    if (dt >= FOE_SIGHT_FAR_PERIOD) { return 1; }
    at = (float)(index & (FOE_RETARGET_SLOTS-1))*FOE_SIGHT_FAR_PERIOD/FOE_RETARGET_SLOTS;
    was = g_sight_clock - dt;
    if (was >= 0) { return at > was && at <= g_sight_clock; }
    /* The clock went round in this frame: from was + the period up to the end, then from 0. */
    return at > was + FOE_SIGHT_FAR_PERIOD || at <= g_sight_clock;
}

static void foe_step(const Scene *scene, const Camera *cam, int index, float dt)
{
    FoeState *f;
    Entity *e;
    float dx, dz, distance, from[3], to[3], speed, reach;
    int events, pose, stepped, sight, angle, facing, far;
    f = &dg_foe[index]; e = f->entity;
    if (!e->live) { return; }
    if (e->dead) { corpse_fall(f,scene,dt); return; }
    if (f->fighter.conditions & COND_PARALYZED) {
        foe_move(f,scene,0,0,dt);
        e->x = f->body.feet[0]; e->y = f->body.feet[1]; e->z = f->body.feet[2];
        return;
    }
    dx = cam->x-e->x; dz = cam->z-e->z; distance = df_sqrt(dx*dx+dz*dz);
    if (distance > FOE_ACTIVE_RANGE) { return; }
    stepped = 0;
    if (f->def && (f->def->flags & FOE_FLAG_FLYING)) { f->body.vy = 0; }
    f->voice_time -= dt;
    if (distance < FOE_VOICE_RANGE && f->voice_time <= 0) {
        foe_voice(f,f->awake ? (distance < FOE_VOICE_NEAR && random_range(0,3) ? 2 : 1) : 0);
        f->voice_time = (float)random_range(FOE_VOICE_MIN_MS,FOE_VOICE_MAX_MS)/1000;
    }
    if (f->passive && !(f->sleeper && actions_trespassing())) { return; }
    /* A sleeper looks only when its think timer is due: the sight ray gathers every triangle between it and the player, too much to do for each sleeper each frame. */
    if (!f->awake) {
        f->think -= dt;
        if (f->think > 0) { return; }
    }
    from[0] = e->x; from[1] = e->y+FOE_CHEST_HEIGHT; from[2] = e->z;
    f->retarget -= dt;
    if (f->retarget <= 0 || (f->target != TARGET_NONE && !target_opposes(f,f->target))) {
        f->target = pick_target(scene,cam,f);
        f->retarget = FOE_RETARGET_TIME+(float)(index & (FOE_RETARGET_SLOTS-1))*FOE_RETARGET_STAGGER;
    }
    if (f->target == TARGET_NONE) {
        e->moving = 0; e->act = 0; e->hold = 0;
        mem_zero(&f->anim,sizeof(f->anim));
        /* A walker in the air with nobody left to go for still falls (ours, 2026-11-29): one that lost its target on the way down stopped being moved, and hung where it was,
         * out of reach. Only a body off the ground pays for it. */
        if (!f->body.grounded && !(f->def && (f->def->flags & FOE_FLAG_FLYING))) {
            foe_move(f,scene,0,0,dt);
            e->x = f->body.feet[0]; e->y = f->body.feet[1]; e->z = f->body.feet[2];
            dg_store_health(f);
        }
        return;
    }
    target_point(cam,f->target,to);
    dx = to[0]-from[0]; dz = to[2]-from[2];
    distance = df_sqrt(dx*dx+dz*dz);
    reach = f->target == TARGET_PLAYER ? FOE_REACH_PLAYER : FOE_REACH_FOE;
    /* A creature awake looks FOE_THINK_HZ times a second, as the original's did at its frame rate, and remembers the answer between (each one's turn falls on a different frame, by
     * its index); one far from its target FOE_SIGHT_FAR_HZ times (FOE_SIGHT_NEAR, ours). A sleeper's look is already timed by its think clock, and a new target is looked at at once,
     * or, far off, on its slot, unseen until then. */
    f->sight_wait -= dt;
    far = f->awake && distance > FOE_SIGHT_NEAR;
    if (far) {
        /* A new target far off is unseen until its slot comes. Come near, it looks at once (a wait of nothing). */
        if (f->sight_target != f->target) { f->sees = 0; f->sight_target = f->target; }
        if (far_slot_passed(index,dt)) { f->sees = dg_visible(scene,from,to); }
        f->sight_wait = 0;
    } else if (!f->awake || f->sight_wait <= 0 || f->sight_target != f->target) {
        f->sees = dg_visible(scene,from,to); f->sight_target = f->target;
        f->sight_wait += FOE_SIGHT_PERIOD;
        if (f->sight_wait <= 0) { f->sight_wait = FOE_SIGHT_PERIOD+(float)(index & (FOE_RETARGET_SLOTS-1))*FOE_SIGHT_PERIOD/FOE_RETARGET_SLOTS; }
    }
    sight = f->sees;
    angle = df_iround(df_atan2(dx,dz)*(ANGLE_FULL/DF_TAU)) & ANGLE_MASK;
    facing = df_iround(e->yaw*(ANGLE_FULL/DF_TAU)) & ANGLE_MASK;
    if (!f->awake) {
        {
            f->think = FOE_SLEEP_LOOK_TIME;
            if (sight && (f->target != TARGET_PLAYER || (magic_sees(f->kind) && (ai_angle(facing,angle) <= FOE_SIGHT_ARC ||
                ai_stealth(f->mind.detected,df_iround(distance),f->mind.encountered))))) {
                f->awake = f->mind.detected = f->mind.encountered = 1;
                f->mind.give_up = FOE_GIVE_UP; dg_store_health(f);
            }
        }
        if (!f->awake) { return; }
    }
    if (f->mind.give_up > 0) {
        f->mind.give_up -= dt*TICKS_PER_SECOND;
        if (f->mind.give_up < 0) { f->mind.give_up = 0; }
    } else if (f->target == TARGET_PLAYER && (!magic_sees(f->kind) || ((!sight || ai_angle(facing,angle) > FOE_SIGHT_ARC) &&
               !ai_stealth(0,df_iround(distance),f->mind.encountered)))) {
        f->awake = f->mind.detected = 0; e->moving = 0; dg_store_health(f); return;
    } else { f->mind.detected = 1; f->mind.give_up = FOE_GIVE_UP; }
    f->attack_wait -= dt;
    e->moving = 0;
    if (f->hurt > 0) {
        f->hurt -= dt;
        if (f->knock > 0) {
            if (f->knock > KNOCK_SPEED_MAX) { f->knock = KNOCK_SPEED_MAX; }
            speed = f->knock > KNOCK_SPEED_MAX ? KNOCK_SPEED_MAX : f->knock;
            speed = (speed > KNOCK_STEP_MAX ? KNOCK_STEP_MAX : speed)*dt*TICKS_PER_SECOND;
            {
                float want_x = df_sin(f->knock_yaw)*speed, want_z = df_cos(f->knock_yaw)*speed, was_x = f->body.feet[0], was_z = f->body.feet[2], got_x, got_z;

                foe_move(f,scene,want_x,want_z,dt);
                got_x = f->body.feet[0]-was_x; got_z = f->body.feet[2]-was_z;
                stepped = 1;
                /* Against a wall: half the speed is the damage, and the throw is over. */
                if (got_x*got_x+got_z*got_z < KNOCK_WALL_RATIO*KNOCK_WALL_RATIO*(want_x*want_x+want_z*want_z)) {
                    int damage = (int)f->knock/2;

                    f->knock = 0;
                    e->x = f->body.feet[0]; e->y = f->body.feet[1]; e->z = f->body.feet[2];
                    dg_hit_foe_from(scene,index,damage,0,TARGET_NONE);
                    dg_store_health(f);
                    return;
                }
            }
            f->knock -= dt*KNOCK_DECAY_PER_TICK*TICKS_PER_SECOND;
            if (f->knock <= KNOCK_STOP_SPEED) { f->knock = 0; }
        }
        if (f->hurt <= 0) { f->knock = 0; mem_zero(&f->anim,sizeof(f->anim)); }
    } else if (f->anim.script && !f->anim.ended) {
        f->anim.time += dt*MS_PER_SECOND;
        while (f->anim.time >= f->rate && !f->anim.ended) {
            f->anim.time -= f->rate; events = anim_tick(&f->anim);
            if (events & 1) { monster_swing(scene,cam,f); if (e->dead) { return; } }
            if ((events & 2) && target_opposes(f,f->target)) {
                Camera shot;
                shot.x = e->x; shot.y = e->y+FOE_BOW_HEIGHT; shot.z = e->z;
                shot.yaw = df_atan2(dx,dz); shot.pitch = df_atan2(to[1]-shot.y,distance);
                sound_at(6,shot.x,shot.y,shot.z); dg_launch_arrow(&shot,index,0,16,0);
            }
        }
        pose = f->anim.record == RECORD_SHOOT_2 ? ENTITY_SHOOT : f->anim.record == RECORD_CAST ? ENTITY_CAST : f->swing_pose ? f->swing_pose : ENTITY_ATTACK;
        e->act = (df_u8)pose; e->hold = 1; e->frame = (df_u8)f->anim.frame;
    } else {
        e->hold = 0; e->act = 0;
        if (f->attack_wait <= 0 && sight && ai_angle(facing,angle) < FOE_ATTACK_ARC &&
            magic_creature_at(index,f->target,cam)) {
            anim_start(&f->anim,f->script,ANIM_ACTION_CAST); f->attack_wait = FOE_CAST_PAUSE;
            e->act = ENTITY_CAST; e->hold = 1; e->frame = 0;
        /* The far band is a shooter's only with the target in sight (ai_creature_think: flag 128, the line of sight): without it the creature walks after its target as any other
         * does. It used to stand where it lost sight of the player, bow ready, until it forgot them. */
        } else if (f->attack_wait <= 0 && (distance <= reach ||
            ((foe_type_flags(f->type) & FOE_TYPE_SHOOTS) && sight && distance > FOE_RANGED_REACH_MUL*reach))) {
            if (sight && ai_angle(facing,angle) < FOE_ATTACK_ARC && distance <= FOE_RANGED_REACH_MUL*reach && !swing_roll(f,dt)) {
                /* The roll failed: it stands this step (monster_set_action 48). */
            } else if (sight && ai_angle(facing,angle) < FOE_ATTACK_ARC) {
                anim_start(&f->anim,f->script,distance > FOE_RANGED_REACH_MUL*reach ? ANIM_ACTION_SHOOT : ANIM_ACTION_ATTACK);
                /* A creature with two ways to strike draws one for this blow. */
                f->swing_pose = f->second_swing && random_range(0,1) ? ENTITY_CAST : 0;
                if (f->voice_time < 2) { foe_voice(f,2); f->voice_time = 2; }
                /* Newly initialized monsters have reflexes zero in the original. */
                f->attack_wait = (float)(random_range(FOE_ATTACK_WAIT_MIN,FOE_ATTACK_WAIT_MAX)-(character_state()->level-FOE_ATTACK_WAIT_LEVEL_PIVOT)*FOE_ATTACK_WAIT_PER_LEVEL-REFLEXES_NORMAL*FOE_ATTACK_WAIT_PER_REFLEX)/1000;
                if (f->attack_wait < FOE_ATTACK_WAIT_FLOOR) { f->attack_wait = (float)FOE_ATTACK_WAIT_FALLBACK/1000; }
            } else if (sight) {
                e->yaw = ai_turn(facing,angle,df_iround(dt*TICKS_PER_SECOND*FOE_TURN_PER_TICK))*(DF_TAU/ANGLE_FULL);
            }
        } else if (distance > reach-FOE_CLOSE_MARGIN) {
            /* monster_move_step: SPD - 50 + D_00187CA9 (200). */
            speed = (float)(f->fighter.attribute[ATTR_SPD]+WALK_SPEED_ADD);
            ai_walk(&f->mind,&f->body,e,scene,to,sight,
                         f->def && (f->def->flags & FOE_FLAG_FLYING),speed,dt);
            stepped = 1;
            e->moving = 1;
        } else {
            e->yaw = ai_turn(facing,angle,df_iround(dt*TICKS_PER_SECOND*FOE_TURN_PER_TICK))*(DF_TAU/ANGLE_FULL);
        }
    }
    /* Gravity and floor contact also run during attack and hurt pictures. */
    if (!stepped) { foe_move(f,scene,0,0,dt); }
    e->x = f->body.feet[0]; e->y = f->body.feet[1]; e->z = f->body.feet[2];
    dg_store_health(f);
}

void dungeon_step(const Scene *scene, const Camera *cam, float dt)
{
    int i;
    /* The creatures go on round a dead player too (death.h): none takes the dead for a target (target_opposes), none strikes them. */
    if (!scene || !cam || dt <= 0) { return; }
    if (dt > 0.1f) { dt = 0.1f; }
    combat_step(dt);
    g_sight_clock += dt;
    while (g_sight_clock >= FOE_SIGHT_FAR_PERIOD) { g_sight_clock -= FOE_SIGHT_FAR_PERIOD; }
    for (i = 0; i < dg_count; i++) { foe_step(scene,cam,i,dt); }
    /* A summoned creature left alone is gone (ai_update_creatures: one creature, flag 2). */
    {
        int alive = 0, only = -1;

        for (i = 0; i < dg_count; i++) { if (dg_foe[i].entity->live && !dg_foe[i].entity->dead) { alive++; only = i; } }
        if (alive == 1 && dg_foe[only].summoned) { dungeon_remove(only); }
    }
    dg_arrows_step(scene,cam,dt);
    for (i = 0; i < SPLASHES; i++) {
        if (dg_splash_time[i] > 0) {
            dg_splash_time[i] -= dt;
            if (dg_splash_time[i] <= 0 && dg_splash[i]) { spawn_remove(dg_splash[i]); dg_splash[i] = 0; }
        }
    }
}
