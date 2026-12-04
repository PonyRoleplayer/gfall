#include "game/dagger/play/config.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/combat/foegear.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/tables/magicdefs.h"
#include "engine/core/mem.h"
#include "game/dagger/play/combat/dungeon_internal.h"
#include "game/dagger/play/quests/quest.h"
/*
 * The creatures of the place that is open: the table of them, what each is and how it stands, its keep row, and the calls the rest of the game asks them through (split on 2026-11-29
 * from one file of 66 KB: blows.c has what hits a creature and the player's blows and arrows, motor.c the creatures' own step; dungeon_internal.h is what the three share).
 */
FoeState dg_foe[FOE_ACTORS];
static Entity g_unused_actor;
ArrowInfo dg_arrow[ARROWS];
int dg_count, dg_allies, dg_blood[2];

/* Bits in the keep row's AI byte. A row without FOE_ALLIED is team 1. FOE_SUMMONED and FOE_TRANSFORMED (2026-12-02) are the creature's own flags (FoeState.summoned, .transformed):
 * without them a summoned ally put back by its row stayed for good when it was the last creature left, and a creature the Wabbajack made could be changed again. */
enum { FOE_AWAKE = 1, FOE_PASSIVE = 2, FOE_ALLIED = 4, FOE_MARKER_ROLLED = 8, FOE_SUMMONED = 16, FOE_TRANSFORMED = 32 };
const Scene *dg_scene;
int (*dg_street_hit)(const Camera *cam);
/* The creature a street person became at this swing (dungeon_turned), -1 for none. */
int dg_turned = -1;
void (*dg_street_died)(int kind, Entity *entity);
SpawnId dg_splash[SPLASHES];
float dg_splash_time[SPLASHES];
/* Our keep row's layout (docs/game.md): a tag byte, the AI flags, the blocked count, the navigation (direction in the low nibble, turns above), the health and the maximum as words, then
 * the mind's counters. */
#define FOE_ROW_TAG 0xc1
#define FOE_ROW_FLAGS 1
#define FOE_ROW_BLOCKED 2
#define FOE_ROW_NAV 3
#define FOE_ROW_HEALTH 4
#define FOE_ROW_MAXIMUM 8
#define FOE_ROW_GIVE_UP 12
#define FOE_ROW_STUCK 13
#define FOE_ROW_DETECTED 14
#define FOE_ROW_ENCOUNTERED 15
#define FOE_ROW_NAV_TURN_SHIFT 4
#define FOE_ROW_NAV_DIR_MASK 15
/*
 * The give-up byte counts this many ticks, rounded up: the watch's count (WATCH_GIVE_UP, 600) is past a byte's 255, and the plain byte kept 600 as 88, so a creature woken that way and
 * put back by its row gave up early. 255 of these is 1020 ticks, past any count the game sets.
 */
#define FOE_ROW_GIVE_UP_UNIT 4
#define FOE_ROW_BYTE_MOST 255

/* The mind's give-up count as its row's byte: whole units, rounded up so a count still running never reads as none, and held at the byte's most. */
static df_u8 give_up_byte(float ticks)
{
    int whole, units;

    if (ticks <= 0) { return 0; }
    whole = df_ifloor(ticks);
    if ((float)whole < ticks) { whole++; }
    units = (whole+FOE_ROW_GIVE_UP_UNIT-1)/FOE_ROW_GIVE_UP_UNIT;
    return (df_u8)(units > FOE_ROW_BYTE_MOST ? FOE_ROW_BYTE_MOST : units);
}

static void write32(df_u8 *p, df_u32 value)
{
    int k;
    for (k = 0; k < 4; k++) { p[k] = (df_u8)(value >> (k*8)); }
}

/*
 * A creature exactly as its marker makes it: at full health, asleep, on the side and of the temper it was made with, its marker's roll not taken, nothing in its mind. Its health and gear
 * come from its marker's seed again at every visit, so the keep has nothing to hold for it.
 */
static int foe_untouched(const FoeState *f)
{
    return f->fighter.health == f->fighter.maximum && !f->awake && (f->passive != 0) == f->born_passive && f->team == TEAM_HOSTILE && !f->marker_rolled && !f->summoned && !f->transformed &&
           !f->mind.blocked && !f->mind.direction && !f->mind.turns && !f->mind.give_up && !f->mind.stuck && !f->mind.detected && !f->mind.encountered;
}

/*
 * The creature's bytes into its keep row. A row with any of the game's bytes set is kept by the engine (keep.h), and these were written for every creature at its build and at every step:
 * a place entered left a row for each creature in it, moved or not (76 for a small dungeon), saved with every save until the place was swept. An untouched creature is given none, and
 * costs no search of the keep a step. A creature the player has come near has its marker's roll taken (the pacify check, which trains a language) and keeps its row from then on.
 */
void dg_store_health(FoeState *f)
{
    Keep *row;
    /* A person of the street taken into the watch has no key of its own (0, 0): a row for it could never be put back by a save, and would stop the place being restored. */
    if (!f->entity->key.place && !f->entity->key.thing) { return; }
    if (foe_untouched(f)) {
        if (!f->kept) { return; }
        /* Back as its marker made it: the bytes are let go, and keep_save drops the row if nothing else holds it. A creature made by its row (an encounter's, a quest's) keeps it. */
        row = keep_get(f->entity->key,KEEP_ENTITY);
        if (row && !row->made) { mem_zero(row->game,sizeof(row->game)); f->kept = 0; }
        return;
    }
    row = keep_get(f->entity->key,KEEP_ENTITY);
    if (!row) { return; }
    f->kept = 1;
    row->game[0] = FOE_ROW_TAG;
    row->game[FOE_ROW_FLAGS] = (df_u8)((f->awake ? FOE_AWAKE : 0) | (f->passive ? FOE_PASSIVE : 0) |
                          (f->team == TEAM_PLAYER ? FOE_ALLIED : 0) | (f->marker_rolled ? FOE_MARKER_ROLLED : 0) |
                          (f->summoned ? FOE_SUMMONED : 0) | (f->transformed ? FOE_TRANSFORMED : 0));
    row->game[FOE_ROW_BLOCKED] = (df_u8)f->mind.blocked;
    row->game[FOE_ROW_NAV] = (df_u8)(f->mind.direction | (f->mind.turns << FOE_ROW_NAV_TURN_SHIFT));
    write32(row->game+FOE_ROW_HEALTH,(df_u32)f->fighter.health);
    write32(row->game+FOE_ROW_MAXIMUM,(df_u32)f->fighter.maximum);
    row->game[FOE_ROW_GIVE_UP] = give_up_byte(f->mind.give_up);
    row->game[FOE_ROW_STUCK] = (df_u8)f->mind.stuck;
    row->game[FOE_ROW_DETECTED] = (df_u8)f->mind.detected;
    row->game[FOE_ROW_ENCOUNTERED] = (df_u8)f->mind.encountered;
}

void dungeon_alert(int source)
{
    FoeState *f;
    Body *player;
    float dx, dy, dz;
    int i;

    player = move_body();
    for (i = 0; i < dg_count; i++) {
        f = &dg_foe[i];
        if (!f->entity->live || f->entity->dead || f->team != TEAM_HOSTILE || f->passive) { continue; }
        dx = f->entity->x-player->feet[0]; dy = f->entity->y-player->feet[1];
        dz = f->entity->z-player->feet[2];
        if (i == source || ai_stealth(f->mind.detected,df_iround(df_sqrt(dx*dx+dy*dy+dz*dz)),f->mind.encountered)) {
            f->awake = f->mind.detected = f->mind.encountered = 1;
            f->mind.give_up = FOE_GIVE_UP_HURT; dg_store_health(f);
        }
    }
}

int dungeon_health(int i) { return i >= 0 && i < dg_count ? dg_foe[i].fighter.health : 0; }
int dungeon_loot_list(int i) { return i >= 0 && i < dg_count ? foe_loot(dg_foe[i].kind) : -1; }
const ArrowInfo *dungeon_arrow(int i) { return i >= 0 && i < ARROWS ? &dg_arrow[i] : 0; }
void dungeon_shift(float dx, float dz)
{
    int i;
    for (i = 0; i < ARROWS; i++) {
        if (dg_arrow[i].live) { dg_arrow[i].at[0] -= dx; dg_arrow[i].at[2] -= dz; }
    }
    /*
     * A creature of a town (the watch) keeps its own body, which moves with the stream's origin as the entity does: its feet and its last clear point
     * together (move_shift does the same for the player's). The point left behind was a chunk away in the new frame, where body_step's unstick and
     * recover and a flyer's overlap check put the body back (docs/fixed-bugs.md).
     */
    for (i = 0; i < dg_count; i++) {
        dg_foe[i].body.feet[0] -= dx; dg_foe[i].body.feet[2] -= dz;
        dg_foe[i].body.safe[0] -= dx; dg_foe[i].body.safe[2] -= dz;
    }
}
void dungeon_variant(int i, int type)
{
    if (i >= 0 && i < dg_count && type >= 0 && type < FOE_TYPES) {
        dg_foe[i].type = type; dg_foe[i].script = foe_type_script(type);
    }
}

int dungeon_alive(void)
{
    int i, n = 0;

    for (i = 0; i < dg_count; i++) {
        if (dg_foe[i].entity->live && !dg_foe[i].entity->dead) { n++; }
    }
    return n;
}

int dungeon_nearby(const Camera *cam, float reach)
{
    const Entity *e;
    float dx, dy, dz;
    int i;
    if (!cam) { return 0; }
    for (i = 0; i < dg_count; i++) {
        e = dg_foe[i].entity;
        if (!e->live || e->dead || dg_foe[i].passive || dg_foe[i].team == TEAM_PLAYER) { continue; }
        dx = e->x-cam->x; dy = e->y+BODY_MIDDLE-cam->y; dz = e->z-cam->z;
        if (dx*dx+dy*dy+dz*dz >= reach*reach) { continue; }
        /* A sleeper behind a wall does not keep the player from resting; the original counts the creatures round the player, which is every one in the cells loaded. */
        if (!dg_foe[i].awake && dg_scene) {
            float from[3], to[3];
            from[0] = e->x; from[1] = e->y+BODY_MIDDLE; from[2] = e->z;
            to[0] = cam->x; to[1] = cam->y; to[2] = cam->z;
            if (!dg_visible(dg_scene,from,to)) { continue; }
        }
        return 1;
    }
    return 0;
}
void dungeon_blood(int red, int green) { dg_blood[0] = red; dg_blood[1] = green; }

df_u32 dungeon_container(int i)
{
    Entity *e;
    if (i < 0 || i >= dg_count) { return 0; }
    e = dg_foe[i].entity;
    return loot_container(e->key.place,e->key.thing,e->x,e->y,e->z,dungeon_loot_list(i));
}

/* A creature with no key of its own (the watch from a street) has no container; its gear is made into one given at its death. */
void dungeon_gear_to(int index, df_u32 container)
{
    if (index < 0 || index >= dg_count || !container) { return; }
    foe_equipment(dg_foe[index].kind,container,dg_foe[index].equipped,&dg_foe[index].fighter);
}

void dungeon_close(void)
{
    int i;
    for (i = 0; i < SPLASHES; i++) { if (dg_splash[i]) { spawn_remove(dg_splash[i]); } }
    mem_zero(dg_splash,sizeof(dg_splash));
    mem_zero(dg_splash_time,sizeof(dg_splash_time));
    mem_zero(dg_arrow,sizeof(dg_arrow));
    magic_forget_transients();
    dg_count = dg_allies = 0;
}

int dungeon_count(void) { return dg_count; }
void dungeon_set_quest(int index, df_u32 thing)
{
    if (index >= 0 && index < dg_count) { dg_foe[index].quest = thing; }
}

df_u32 dungeon_quest(int index)
{
    if (index < 0 || index >= dg_count) { return 0; }
    if (dg_foe[index].quest) { return dg_foe[index].quest; }
    return QUEST_FOE_IS(dg_foe[index].entity->key.thing) ? dg_foe[index].entity->key.thing : 0;
}
int dungeon_has(const Entity *entity)
{
    int i;

    for (i = 0; i < dg_count; i++) { if (dg_foe[i].entity == entity) { return 1; } }
    return 0;
}
Entity *dungeon_entity(int index) { return index >= 0 && index < dg_count ? dg_foe[index].entity : 0; }

void dungeon_rebind(Entity *entities, int count)
{
    int i;
    for (i = 0; entities && i < count && i < dg_count; i++) {
        dg_foe[i].entity = &entities[i]; dg_foe[i].body.self = &entities[i];
    }
}

static int g_next_summoned, g_next_transformed, g_last_added = -1;
int dungeon_last_added(void) { return g_last_added; }
void dungeon_next_transformed(int on) { g_next_transformed = on != 0; }
int dungeon_transformed(int index) { return index >= 0 && index < dg_count && dg_foe[index].transformed; }
int dungeon_max_health(int index) { return index >= 0 && index < dg_count ? dg_foe[index].fighter.maximum : 0; }
void dungeon_next_summoned(int on) { g_next_summoned = on != 0; }

int dungeon_add(Entity *entity, int kind, int passive, int rate)
{
    FoeState *f;
    const Keep *row;
    const ClassInfo *career;
    int index, j, skill, health, dice, keyed;
    if (!entity || !ENEMY_IS_KNOWN(kind)) { return -1; }
    for (index = 0; index < dg_count && dg_foe[index].entity != &g_unused_actor; index++) { }
    if (index == FOE_ACTORS) { return -1; }
    if (index == dg_count) { dg_count++; }
    f = &dg_foe[index]; mem_zero(f,sizeof(*f)); f->entity = entity;
    g_last_added = index;
    f->kind = kind; f->passive = passive; f->born_passive = passive != 0; f->sleeper = passive != 0; f->summoned = g_next_summoned; f->transformed = g_next_transformed; f->rate = rate > 0 ? rate : FOE_RATE_NORMAL;
    f->target = TARGET_NONE; f->team = TEAM_HOSTILE;
    f->script = foe_script(f->kind);
    f->type = foe_texture_kind(f->kind);
    f->voice_time = 1+(float)(f->entity->key.thing%FOE_VOICE_STAGGER_MS)/1000;
    f->def = foe_def(f->kind);
    career = ENEMY_IS_CLASS(f->kind) ? class_at((f->kind-ENEMY_FIRST_CLASS)%ENEMY_CLASS_COUNT) : 0;
    f->fighter.race = ENEMY_IS_CLASS(f->kind) ? ENEMY_RACE_CLASS : f->kind;
    f->fighter.level = f->def ? f->def->level : place_roll_level(f->entity->key.place);
    if (f->kind == ENEMY_CITY_WATCH) { f->fighter.level += random_range(WATCH_LEVEL_MIN, WATCH_LEVEL_MAX); }
    f->fighter.metal = f->def ? f->def->metal : 0;
    skill = f->fighter.level*FOE_SKILL_PER_LEVEL+FOE_SKILL_BASE; if (skill > FOE_SKILL_MAX) { skill = FOE_SKILL_MAX; }
    for (j = 0; j < SKILLS; j++) { f->fighter.skill[j] = skill; }
    for (j = 0; j < ATTRS; j++) { f->fighter.attribute[j] = f->def ? f->def->attribute[j] : career ? career->attribute[j] : 50; }
    for (j = 0; j < BODY_PARTS; j++) { f->fighter.armor[j] = FOE_ARMOR_SCALE * (f->def ? f->def->armor : enemy_class_armor(f->kind == ENEMY_CITY_WATCH ? ENEMY_CLASS_COUNT : (f->kind-ENEMY_FIRST_CLASS)%ENEMY_CLASS_COUNT)); }
    f->fighter.fatigue = fatigue_maximum(f->fighter.attribute[ATTR_STR],f->fighter.attribute[ATTR_END]);
    f->fighter.magicka = f->fighter.max_magicka = f->fighter.attribute[ATTR_INT]*2;
    if (creature_spells(f->kind,f->fighter.level)) {
        f->fighter.magicka = f->fighter.max_magicka = f->fighter.level*FOE_CASTER_MAGICKA_PER_LEVEL+FOE_CASTER_MAGICKA_BASE;
        for (j = SKILL_DESTRUCTION; j <= SKILL_MYSTICISM; j++) { f->fighter.skill[j] = FOE_CASTER_MAGIC_SKILL; }
    }
    row = keep_find(f->entity->key);
    f->restored = row && row->placed;
    if (row && row->game[0] == FOE_ROW_TAG) {
        f->kept = 1;
        f->fighter.health = (int)df_ru32(row->game+FOE_ROW_HEALTH); f->fighter.maximum = (int)df_ru32(row->game+FOE_ROW_MAXIMUM);
        f->awake = (row->game[FOE_ROW_FLAGS] & FOE_AWAKE) != 0;
        f->passive = (row->game[FOE_ROW_FLAGS] & FOE_PASSIVE) != 0; f->sleeper = f->passive;
        f->marker_rolled = (row->game[FOE_ROW_FLAGS] & FOE_MARKER_ROLLED) != 0;
        if (row->game[FOE_ROW_FLAGS] & FOE_ALLIED) { f->team = TEAM_PLAYER; dg_allies++; }
        if (row->game[FOE_ROW_FLAGS] & FOE_SUMMONED) { f->summoned = 1; }
        if (row->game[FOE_ROW_FLAGS] & FOE_TRANSFORMED) { f->transformed = 1; }
        f->mind.blocked = row->game[FOE_ROW_BLOCKED]; f->mind.direction = row->game[FOE_ROW_NAV] & FOE_ROW_NAV_DIR_MASK;
        f->mind.turns = row->game[FOE_ROW_NAV] >> FOE_ROW_NAV_TURN_SHIFT;
        f->mind.give_up = (float)(row->game[FOE_ROW_GIVE_UP]*FOE_ROW_GIVE_UP_UNIT); f->mind.stuck = row->game[FOE_ROW_STUCK];
        f->mind.detected = row->game[FOE_ROW_DETECTED]; f->mind.encountered = row->game[FOE_ROW_ENCOUNTERED];
    } else {
        /* Its health comes from its marker's own seed, so it is the same creature whenever the place is entered in its epoch (docs/gfall-place-state.md); one with no key rolls on the stream. */
        keyed = f->entity->key.place || f->entity->key.thing;
        if (keyed) { seed_stream_begin(thing_seed(f->entity->key.place, f->entity->key.thing)); }
        health = foe_hp_bonus(f->kind);
        dice = f->def ? f->def->dice : f->fighter.level;
        for (j = 0; j < dice; j++) { health += random_range(1,f->def ? FOE_HIT_DIE : career ? career->hp_per_level : 10); }
        if (keyed) { seed_stream_end(); }
        f->fighter.health = f->fighter.maximum = health > 0 ? health : 1;
        dg_store_health(f);
    }
    if (f->entity->dead || f->fighter.health <= 0) {
        f->entity->dead = 1; f->entity->radius = 0;
        f->entity->act = ENTITY_DEAD; f->entity->hold = 1; f->entity->frame = 0;
    }
    body_init(&f->body,FOE_BODY_RADIUS,FOE_BODY_HEIGHT,FOE_BODY_STEP,FOE_BODY_EYE);
    f->body.radius = f->entity->radius > 0 ? f->entity->radius : FOE_BODY_RADIUS;
    f->body.height = FOE_BODY_HEIGHT; f->body.eye = FOE_BODY_EYE; f->body.step = FOE_BODY_STEP; f->body.self = f->entity;
    if (f->def && (f->def->flags & FOE_FLAG_FLYING)) { f->body.gravity = 0; }
    body_place(&f->body,f->entity->x,f->entity->y,f->entity->z);
    magic_restore_foe(index);
    return index;
}

/* The hunter's share for a corpse's container made as it is first opened (loot_set_made): the dead creature whose keys it carries, when it has a part of its own. */
static void dg_share_made(df_u32 place, df_u32 thing, df_u32 container)
{
    int i;

    if (!additions_on()) { return; }
    for (i = 0; i < dg_count; i++) {
        const Entity *e = dg_foe[i].entity;

        if (e && e->dead && e->key.place == place && e->key.thing == thing) { (void)foe_share_to(dg_foe[i].kind, place, thing, container); return; }
    }
}

void dungeon_open(const Scene *scene, const int *kinds, const int *passive, const int *rates)
{
    int i;
    dungeon_close(); weapon_reset(); combat_reset();
    loot_set_made(dg_share_made);
    magic_open(scene);
    dg_scene = scene;
    mem_zero(dg_foe,sizeof(dg_foe));
    for (i = 0; scene && i < scene->nentities && i < FOES; i++) {
        dungeon_add((Entity *)&scene->entities[i],kinds ? kinds[i] : 0,
                       passive ? passive[i] : 0,rates ? rates[i] : FOE_RATE_NORMAL);
    }
}

void dungeon_open_street(const Scene *scene)
{
    dungeon_close();
    loot_set_made(dg_share_made);
    magic_open(scene);
    dg_scene = scene;
    mem_zero(dg_foe,sizeof(dg_foe));
}

int dungeon_loaded(int index)
{
    FoeState *f;
    float height;
    if (index < 0 || index >= dg_count) { return 0; }
    f = &dg_foe[index];
    if (f->loaded || !f->entity->live) { return 0; }
    f->loaded = 1;
    if (f->restored) { f->entity->y = f->body.feet[1]; }
    else { body_place(&f->body,f->entity->x,f->entity->y,f->entity->z); }
    height = f->entity->pose[ENTITY_WALK].h[0];
    if (height < FOE_BODY_HEIGHT_MIN) { height = FOE_BODY_HEIGHT_MIN; }
    if (height > FOE_BODY_HEIGHT_MAX) { height = FOE_BODY_HEIGHT_MAX; }
    f->body.height = height; f->body.eye = f->body.eye_now = height/2;
    /* A rat's step used to consume its entire collision ellipsoid. */
    f->body.step = FOE_BODY_STEP < height/FOE_BODY_STEP_DIV ? FOE_BODY_STEP : height/FOE_BODY_STEP_DIV;
    if (!f->entity->dead) { f->entity->radius = f->body.radius; }
    if (ENEMY_IS_CLASS(f->kind) || f->kind == ENEMY_ORC || f->kind == ENEMY_CENTAUR || f->kind == ENEMY_ORC_SERGEANT || f->kind == ENEMY_ORC_SHAMAN || f->kind == ENEMY_ORC_WARLORD) {
        /* Its gear and gold are its marker's too. */
        seed_stream_begin(thing_seed(f->entity->key.place, f->entity->key.thing));
        foe_equipment(f->kind,dungeon_container(index),f->equipped,&f->fighter);
        seed_stream_end();
    }
    return 1;
}

int dungeon_loaded_marker(int index)
{
    FoeState *f;

    if (!dungeon_loaded(index)) { return 0; }
    f = &dg_foe[index];
    if (!f->marker_rolled && !f->entity->dead) {
        f->marker_rolled = 1;
        /* A legacy row can already carry a live creature's pacified state. */
        if (!f->restored && ai_marker_pacify(f->kind,f->entity->key)) { dungeon_set_pacified(index,1); }
        dg_store_health(f);
    }
    return 1;
}

int dungeon_team(int index)
{
    if (index == TARGET_PLAYER) { return TEAM_PLAYER; }
    return index >= 0 && index < dg_count ? dg_foe[index].team : -1;
}

void dungeon_set_team(int index, int team)
{
    FoeState *f;

    if (index < 0 || index >= dg_count || (team != TEAM_PLAYER && team != TEAM_HOSTILE)) { return; }
    f = &dg_foe[index];
    if (f->team == team) { return; }
    dg_allies += team == TEAM_PLAYER ? 1 : -1;
    f->team = team; f->target = TARGET_NONE; f->retarget = 0;
    dg_store_health(f);
}

int dungeon_awake(int index) { return index >= 0 && index < dg_count && dg_foe[index].awake; }

int dungeon_summoned(int index) { return index >= 0 && index < dg_count && dg_foe[index].summoned; }

/* The ticks a creature has left before it gives up, whole and rounded up (a count still running is never 0), for a save's row. */
int dungeon_give_up(int index)
{
    float ticks;
    int whole;

    if (index < 0 || index >= dg_count) { return 0; }
    ticks = dg_foe[index].mind.give_up;
    if (ticks <= 0) { return 0; }
    whole = df_ifloor(ticks);
    if ((float)whole < ticks) { whole++; }
    return whole > FOE_GIVE_UP_MOST ? FOE_GIVE_UP_MOST : whole;
}

void dungeon_put_back(int index, int health, int maximum, int awake, int give_up)
{
    FoeState *f;

    if (index < 0 || index >= dg_count || health <= 0 || maximum <= 0) { return; }
    f = &dg_foe[index];
    f->fighter.maximum = maximum; f->fighter.health = health > maximum ? maximum : health;
    if (give_up < 0) { give_up = 0; }
    if (give_up > FOE_GIVE_UP_MOST) { give_up = FOE_GIVE_UP_MOST; }
    /* It knew where the player was: it does again, with the count it had left (a load used to give it FOE_GIVE_UP afresh). One that had given up, or never woke, is asleep
     * again, whatever its making woke it with (the street's fighters are woken as they are made). */
    if (awake) { f->awake = 1; f->mind.detected = f->mind.encountered = 1; f->mind.give_up = (float)give_up; }
    else { f->awake = 0; f->mind.detected = 0; f->mind.give_up = 0; }
    dg_store_health(f);
}

int dungeon_target(int index)
{
    return index >= 0 && index < dg_count ? dg_foe[index].target : TARGET_NONE;
}

int dungeon_is_pacified(int index)
{
    return index >= 0 && index < dg_count && dg_foe[index].passive;
}

void dungeon_enchant_damage(int index, int damage, int source)
{
    if (index >= 0 && index < dg_count && !dg_foe[index].entity->dead) { dg_hit_foe_from(dg_scene,index,damage,0,source); }
}

int dungeon_enchant_heal(int index, int amount)
{
    FoeState *f;

    if (index < 0 || index >= dg_count || dg_foe[index].entity->dead) { return 0; }
    f = &dg_foe[index];
    if (amount > f->fighter.maximum-f->fighter.health) { amount = f->fighter.maximum-f->fighter.health; }
    f->fighter.health += amount;
    dg_store_health(f);
    return amount;
}

int dungeon_kind(int i) { return i >= 0 && i < dg_count ? dg_foe[i].kind : -1; }

int dungeon_spell_target(int index, CharacterState *who, ClassInfo *career, int *base)
{
    FoeState *f;
    int i;
    if (index < 0 || index >= dg_count) { return 0; }
    f = &dg_foe[index]; mem_zero(who,sizeof(*who)); mem_zero(career,sizeof(*career));
    if (ENEMY_IS_CLASS_ONLY(f->kind) && class_at(f->kind-ENEMY_FIRST_CLASS)) { *career = *class_at(f->kind-ENEMY_FIRST_CLASS); }
    who->race = f->fighter.race; who->level = f->fighter.level;
    who->health = f->fighter.health; who->max_health = f->fighter.maximum;
    who->fatigue = f->fighter.fatigue; who->magicka = f->fighter.magicka;
    who->max_magicka = f->fighter.max_magicka; who->conditions = f->fighter.conditions;
    for (i = 0; i < ATTRS; i++) {
        who->attribute[i] = f->fighter.attribute[i];
        base[i] = f->def ? f->def->attribute[i] : career->attribute[i];
    }
    for (i = 0; i < SKILLS; i++) { who->skill[i] = f->fighter.skill[i]; }
    return 1;
}

void dungeon_spell_commit(int index, const CharacterState *who, int caster)
{
    FoeState *f;
    int i, conditions;
    if (index < 0 || index >= dg_count) { return; }
    f = &dg_foe[index]; conditions = who->conditions;
    if (who->health < f->fighter.health) {
        if (caster >= 0) { f->awake = 1; }
        dg_hit_foe_from(dg_scene,index,f->fighter.health-who->health,0,caster);
        conditions = (conditions & ~COND_SHIELD) | (f->fighter.conditions & COND_SHIELD);
    } else { f->fighter.health = who->health; dg_store_health(f); }
    f->fighter.fatigue = who->fatigue; f->fighter.magicka = who->magicka;
    f->fighter.max_magicka = who->max_magicka; f->fighter.conditions = conditions;
    for (i = 0; i < ATTRS; i++) { f->fighter.attribute[i] = who->attribute[i]; }
}

void dungeon_turned(int index) { dg_turned = index; }

static int (*g_street_ray)(const float *from, const float *dir, float length, float radius, float *along);
static int (*g_street_strike)(int person);
static void (*g_street_area)(float x, float y, float z, float radius);
void dungeon_set_street_ranged(int (*ray)(const float *from, const float *dir, float length, float radius, float *along), int (*strike)(int person), void (*area)(float x, float y, float z, float radius))
{
    g_street_ray = ray; g_street_strike = strike; g_street_area = area;
}
int dungeon_street_ray(const float *from, const float *dir, float length, float radius, float *along)
{
    return g_street_ray ? g_street_ray(from,dir,length,radius,along) : -1;
}
int dungeon_street_strike(int person) { return g_street_strike ? g_street_strike(person) : -1; }
void dungeon_street_area(float x, float y, float z, float radius) { if (g_street_area) { g_street_area(x,y,z,radius); } }

void dungeon_set_weight(int index, int weight)
{
    if (index >= 0 && index < dg_count) { dg_foe[index].weight = weight; }
}

void dungeon_set_second_swing(int index, int on)
{
    if (index >= 0 && index < dg_count) { dg_foe[index].second_swing = on != 0; }
}

void dungeon_set_pacified(int index, int passive)
{
    FoeState *f;

    if (index < 0 || index >= dg_count) { return; }
    f = &dg_foe[index];
    f->passive = passive != 0; f->sleeper = 0;
    if (f->passive) {
        f->awake = 0; f->target = TARGET_NONE; f->entity->moving = 0;
        f->entity->act = 0; f->entity->hold = 0;
        mem_zero(&f->anim,sizeof(f->anim));
    }
    dg_store_health(f);
}

void dungeon_pacify(int index) { dungeon_set_pacified(index,1); }

/* The nearest living creature's distance on the floor, -1 for none (nearest_creature_distance). */
int dungeon_nearest_distance(const Camera *cam)
{
    int i, best;
    float dx, dz, d;

    best = -1;
    for (i = 0; cam && i < dg_count; i++) {
        if (dg_foe[i].entity->dead || !dg_foe[i].entity->live) { continue; }
        dx = dg_foe[i].entity->x-cam->x; dz = dg_foe[i].entity->z-cam->z; d = df_sqrt(dx*dx+dz*dz);
        if (best < 0 || d < (float)best) { best = df_iround(d); }
    }
    return best;
}

/* Whether a living creature of that category (0 undead, 1 Daedra, 2 humanoid, 3 animal) is within reach on the floor. */
int dungeon_category_within(const Camera *cam, int category, int reach)
{
    int i;
    float dx, dz;

    for (i = 0; cam && i < dg_count; i++) {
        if (dg_foe[i].entity->dead || !dg_foe[i].entity->live || foe_category(dg_foe[i].kind) != category) { continue; }
        dx = dg_foe[i].entity->x-cam->x; dz = dg_foe[i].entity->z-cam->z;
        if (dx*dx+dz*dz < (float)reach*(float)reach) { return 1; }
    }
    return 0;
}

/* Damage to the nearest living creature within reach (Vampiric effect at range); 1 when there was one. */
int dungeon_hurt_nearest(const Camera *cam, float reach, int damage)
{
    int i, best;
    float dx, dz, d, best_d;

    best = -1; best_d = reach;
    for (i = 0; cam && i < dg_count; i++) {
        if (dg_foe[i].entity->dead || !dg_foe[i].entity->live) { continue; }
        dx = dg_foe[i].entity->x-cam->x; dz = dg_foe[i].entity->z-cam->z; d = df_sqrt(dx*dx+dz*dz);
        if (d < best_d) { best_d = d; best = i; }
    }
    if (best < 0) { return 0; }
    dg_hit_foe(dg_scene,best,damage,0);
    return 1;
}

void dungeon_wake(int index)
{
    FoeState *f;

    if (index < 0 || index >= dg_count) { return; }
    f = &dg_foe[index];
    f->awake = 1;
    f->mind.detected = f->mind.encountered = 1;
    /* A city watch gives up after three times a creature's count. */
    f->mind.give_up = WATCH_GIVE_UP;
}

int dungeon_index(const Entity *e)
{
    int i;

    for (i = 0; i < dg_count; i++) {
        if (dg_foe[i].entity == e) { return i; }
    }
    return -1;
}

void dungeon_remove(int index)
{
    FoeState *f;

    if (index < 0 || index >= dg_count) { return; }
    f = &dg_foe[index];
    f->fighter.health = 0;
    f->awake = 0;
    f->entity->live = 0;
}

/* The pool owner releases its SpawnId after the combat references are gone.
 * Other actor indices stay stable, including arrows still in flight. */
void dungeon_release_actor(int index)
{
    int i;
    FoeState *foe;

    if (index < 0 || index >= dg_count || dg_foe[index].entity == &g_unused_actor) { return; }
    foe = &dg_foe[index];
    magic_forget_actor(index);
    if (foe->team == TEAM_PLAYER) { dg_allies--; }
    for (i = 0; i < dg_count; i++) {
        if (dg_foe[i].target == index) { dg_foe[i].target = TARGET_NONE; dg_foe[i].retarget = 0; }
    }
    for (i = 0; i < ARROWS; i++) {
        if (dg_arrow[i].live && dg_arrow[i].source == index) { dg_arrow[i].live = 0; }
    }
    foe->entity->live = 0;
    mem_zero(foe,sizeof(*foe));
    foe->entity = &g_unused_actor;
    while (dg_count && dg_foe[dg_count-1].entity == &g_unused_actor) { dg_count--; }
}

void dungeon_set_street(int (*hit)(const Camera *cam), void (*died)(int kind, Entity *entity))
{
    dg_street_hit = hit;
    dg_street_died = died;
}

int dungeon_guards(void)
{
    int i, n;

    n = 0;
    for (i = 0; i < dg_count; i++) {
        if (dg_foe[i].kind == ENEMY_CITY_WATCH && dg_foe[i].fighter.health > 0) { n++; }
    }
    return n;
}

void dungeon_wake_sleepers(void) { dg_wake_sleepers(); }

int dungeon_level(int index) { return index >= 0 && index < dg_count ? dg_foe[index].fighter.level : 0; }

float dungeon_picture_half(const Entity *e, float x, float z)
{
    Flat flat;

    return e && entity_flat(e, x, z, &flat) ? flat.w * 0.5f : 0.0f;
}

int dungeon_picture_ray(const Entity *e, const float *from, const float *dir, float *along)
{
    Flat flat;
    float hx, hz, distance, toward, t, px, py, pz, across;

    if (!e || !entity_flat(e, from[0], from[2], &flat)) { return 0; }
    /* The picture stands across the line from the ray's start to the creature: the ray meets its plane where it has gone the creature's distance along that line. */
    hx = e->x - from[0]; hz = e->z - from[2]; distance = df_sqrt(hx * hx + hz * hz);
    if (distance <= 0.0f) { return 0; }
    hx /= distance; hz /= distance;
    toward = dir[0] * hx + dir[2] * hz;
    if (toward <= 0.0f) { return 0; }
    t = distance / toward;
    px = from[0] + dir[0] * t - e->x; py = from[1] + dir[1] * t - e->y; pz = from[2] + dir[2] * t - e->z;
    across = px * hz - pz * hx;
    if (across < 0.0f) { across = -across; }
    if (across > flat.w * 0.5f || py < 0.0f || py > flat.h) { return 0; }
    *along = t;
    return 1;
}

int dungeon_aim(float x, float y, float z, float dx, float dy, float dz, float reach)
{
    int i, best = -1;
    float best_along = 0;

    for (i = 0; i < dg_count; i++) {
        const Entity *e = dg_foe[i].entity;
        float px, py, pz, along, ex, ey, ez, radius;

        if (!e->live || e->dead) { continue; }
        px = e->x-x; py = e->y+BODY_MIDDLE-y; pz = e->z-z;
        along = px*dx+py*dy+pz*dz;
        if (along < 0 || along > reach) { continue; }
        ex = px-dx*along; ey = py-dy*along; ez = pz-dz*along;
        radius = e->radius > AIM_RADIUS_MIN ? e->radius : AIM_RADIUS_MIN;
        if (ex*ex+ey*ey+ez*ez > radius*radius) {
            /* Not through the ball round its middle: through what its picture covers (dungeon.h, dungeon_picture_ray). */
            float from[3], dir[3];

            if (ex*ex+ey*ey+ez*ez > FOE_PICTURE_MOST*FOE_PICTURE_MOST) { continue; }
            from[0] = x; from[1] = y; from[2] = z; dir[0] = dx; dir[1] = dy; dir[2] = dz;
            if (!dungeon_picture_ray(e, from, dir, &along) || along > reach) { continue; }
        }
        if (best < 0 || along < best_along) { best = i; best_along = along; }
    }
    return best;
}
