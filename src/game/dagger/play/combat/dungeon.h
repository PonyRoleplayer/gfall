#ifndef GFALL_DUNGEON_H
#define GFALL_DUNGEON_H

/* GFALL's creature combat and swept arrows. Entity pictures and collision
 * belong to the engine; all combat decisions are here. See docs/game.md. */
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/combat/weapon.h"
#include "engine/scene/entity.h"

/*
 * A creature's reach and senses (ai_creature_think, equip.c). It reaches FOE_REACH_PLAYER at the player and FOE_REACH_FOE at another creature, and shoots from FOE_RANGED_REACH_MUL times
 * that when it can; it swings, shoots or casts facing within FOE_ATTACK_ARC; nothing beyond FOE_ACTIVE_RANGE is thought of. Its voice is heard within FOE_VOICE_RANGE and, closer than
 * FOE_VOICE_NEAR, is the attack's three times in four. Between swings it waits FOE_ATTACK_WAIT_MIN..MAX milliseconds, less FOE_ATTACK_WAIT_PER_LEVEL for each of the player's levels over
 * FOE_ATTACK_WAIT_LEVEL_PIVOT, a fresh creature having reflexes 0 (FOE_ATTACK_WAIT_PER_REFLEX each below normal), and FOE_ATTACK_WAIT_FALLBACK when that comes to nothing.
 * Ours, not the decomp's: the body and its clamp to the picture, the chest and the bow above the feet, the stop FOE_CLOSE_MARGIN short of the reach, the voice timer, the retarget and
 * sleeper-look timers, the hurt time, and the watch's longer memory.
 */
#define FOE_REACH_PLAYER GSI(FOE_REACH_PLAYER)
#define FOE_REACH_FOE GSI(FOE_REACH_FOE)
#define FOE_RANGED_REACH_MUL GSI(FOE_RANGED_REACH_MUL)
#define FOE_ATTACK_ARC GSI(FOE_ATTACK_ARC)
/* A creature's picture types are 0..FOE_TYPES - 1 (dungeon_variant); its speed rate is a percent, FOE_RATE_NORMAL unless a place gives one. */
#define FOE_TYPES 60
#define FOE_RATE_NORMAL GSI(FOE_RATE_NORMAL)
#define FOE_ACTIVE_RANGE GSI(FOE_ACTIVE_RANGE)
#define FOE_VOICE_RANGE GSI(FOE_VOICE_RANGE)
#define FOE_VOICE_NEAR GSI(FOE_VOICE_NEAR)
#define FOE_ATTACK_WAIT_MIN GSI(FOE_ATTACK_WAIT_MIN)
#define FOE_ATTACK_WAIT_MAX GSI(FOE_ATTACK_WAIT_MAX)
#define FOE_ATTACK_WAIT_LEVEL_PIVOT GSI(FOE_ATTACK_WAIT_LEVEL_PIVOT)
#define FOE_ATTACK_WAIT_PER_LEVEL GSI(FOE_ATTACK_WAIT_PER_LEVEL)
#define FOE_ATTACK_WAIT_PER_REFLEX GSI(FOE_ATTACK_WAIT_PER_REFLEX)
#define FOE_ATTACK_WAIT_FALLBACK GSI(FOE_ATTACK_WAIT_FALLBACK)
#define FOE_BODY_RADIUS GSI(FOE_BODY_RADIUS)
#define FOE_BODY_HEIGHT 80
#define FOE_BODY_STEP 24
#define FOE_BODY_EYE 60
#define FOE_BODY_HEIGHT_MIN 24
#define FOE_BODY_HEIGHT_MAX 128
#define FOE_BODY_STEP_DIV GSI(FOE_BODY_STEP_DIV)
#define FOE_CHEST_HEIGHT 40
#define FOE_BOW_HEIGHT 50
#define FOE_CLOSE_MARGIN 20
#define FOE_VOICE_STAGGER_MS GSI(FOE_VOICE_STAGGER_MS)
#define FOE_VOICE_MIN_MS GSI(FOE_VOICE_MIN_MS)
#define FOE_VOICE_MAX_MS GSI(FOE_VOICE_MAX_MS)
#define FOE_RETARGET_TIME GSF(FOE_RETARGET_TIME)
#define FOE_RETARGET_STAGGER GSF(FOE_RETARGET_STAGGER)
#define FOE_RETARGET_SLOTS 8
#define FOE_SLEEP_LOOK_TIME GSF(FOE_SLEEP_LOOK_TIME)
#define FOE_HURT_TIME GSF(FOE_HURT_TIME)
/* A setting (tables/settings.def: 600 ticks, three times a creature's; docs/extending.md, 1). */
#define WATCH_GIVE_UP GSI(WATCH_GIVE_UP)
/* The longest count before giving up any creature can be given, whatever a mod sets the three counts to (the settings' own most): what a save's row may hold. */
#define FOE_GIVE_UP_MOST GS_GIVE_UP_LIMIT
#define FOE_ANIM_DEFAULT_MS GSI(FOE_ANIM_DEFAULT_MS)
/* The animation scripts' actions and the pictures they use (monster_set_action). */
#define ANIM_ACTION_ATTACK 8
#define ANIM_ACTION_SHOOT 24
#define ANIM_ACTION_CAST 32
#define RECORD_CAST 20
#define RECORD_SHOOT_2 25
#define FOE_CAST_PAUSE GSF(FOE_CAST_PAUSE)
#define FOE_ATTACK_WAIT_FLOOR GSF(FOE_ATTACK_WAIT_FLOOR)
/* A creature in reach also needs rand() % SPD < SPD / FOE_SWING_SPEED_DIV + FOE_SWING_SPEED_ADD to swing (ai_creature_think, equip.c 996), rolled once a frame of the original, which we take as
 * FOE_THINK_HZ a second (its frame rate was not fixed; a Pentium 90 ran the game at some ten to twenty): a speed of 50 swings on one step in four. */
#define FOE_SWING_SPEED_DIV GSI(FOE_SWING_SPEED_DIV)
#define FOE_SWING_SPEED_ADD GSI(FOE_SWING_SPEED_ADD)
#define FOE_THINK_HZ GSI(FOE_THINK_HZ)
/* How often a creature awake casts its sight ray at its target (ours: once a think of the original, not once a frame of ours). */
#define FOE_SIGHT_PERIOD (1.0f / FOE_THINK_HZ)
/*
 * Ours, for the 233: an awake creature farther than FOE_SIGHT_NEAR from its target looks FOE_SIGHT_FAR_HZ times a second, each on its own slot of the period
 * (by its index), and a new target that far is first looked at on that slot, unseen until then. A blow on a sleeper wakes every creature of the place
 * (monster_wake_all): each took a new target in the same frame and looked at once, and every frame after, 29 sight lines a frame in the hold, 0.35 ms on the
 * host and some 20 to 35 ms of the 233 for as long as they hunted. Far off, sight decides only whether an archer shoots and whether one that has given up
 * goes back to sleep; a quarter of a second does not show. Near ones, those that swing, look as before.
 */
#define FOE_SIGHT_NEAR GSF(FOE_SIGHT_NEAR)
#define FOE_SIGHT_FAR_HZ GSI(FOE_SIGHT_FAR_HZ)
#define FOE_SIGHT_FAR_PERIOD (1.0f / FOE_SIGHT_FAR_HZ)

/* The creatures of a place the game looks after. The most any of the 4,232 dungeons has is 180 (region 1, index 223; 42 dungeons have more than 128, the castles of Sentinel and Daggerfall
 * among them: counted on the host by loading each, 2026-11-28). A place's creatures past FOES would stand as pictures that nothing can hit or wake. */
#define FOES 192
#define FOE_ACTORS (FOES + 16)
#define ARROWS 16
typedef struct ArrowInfo {
    int live, source;
    df_u32 weapon;
    float at[3], direction[3], distance;
    int index, material;
    /* Seconds left in the wall it struck (ARROW_STUCK_SECONDS), 0 in flight: it is still live, and drawn, but flies no more. */
    float stuck;
} ArrowInfo;

void dungeon_open(const Scene *scene, const int *kinds, const int *passive, const int *rates);
void dungeon_close(void);
/* A town streamed round the player: no creature is the scene's own (its entities are the street's people, not foes), but the watch may be made of them. */
void dungeon_open_street(const Scene *scene);
void dungeon_step(const Scene *scene, const Camera *cam, float dt);
void dungeon_strike(const Scene *scene, const Camera *cam, const StrikeInfo *strike);
int dungeon_health(int index);
int dungeon_loot_list(int index);
df_u32 dungeon_container(int index);
void dungeon_gear_to(int index, df_u32 container);
/* The creatures round a point for the enchantments' ticks: the nearest's distance (-1 for none), one of a category within reach, and a hurt to the nearest within reach. */
int dungeon_nearest_distance(const Camera *cam);
int dungeon_category_within(const Camera *cam, int category, int reach);
int dungeon_hurt_nearest(const Camera *cam, float reach, int damage);
const ArrowInfo *dungeon_arrow(int index);
void dungeon_shift(float dx, float dz);
/* Sprite slots, loaded by the adapter with the place. */
void dungeon_blood(int red_slot, int green_slot);
int dungeon_loaded(int index);
int dungeon_loaded_marker(int index);

enum { TEAM_PLAYER, TEAM_HOSTILE };
enum { TARGET_NONE = -2, TARGET_PLAYER = -1 };
int dungeon_team(int index);
void dungeon_set_team(int index, int team);
int dungeon_target(int index);
/* What a save keeps of a creature that has no keep row (encounter.c, the open sky's creatures): whether it is awake, whether an artifact summoned it (dungeon_next_summoned), and
 * dungeon_put_back for one made again from its saved row: the health and the most it had, and awake as it was (knowing where the player is, with the ticks it had left before it
 * gives up: dungeon_give_up, whole ticks rounded up, at most FOE_GIVE_UP_MOST) or asleep as it was (one that had given up). */
int dungeon_awake(int index);
int dungeon_summoned(int index);
int dungeon_give_up(int index);
void dungeon_put_back(int index, int health, int maximum, int awake, int give_up);
int dungeon_is_pacified(int index);
void dungeon_set_pacified(int index, int passive);
/* Same human variant as the walking art; no sprite pointers enter saves. */
void dungeon_variant(int index, int texture_kind);
int dungeon_nearby(const Camera *camera, float reach);
/* How many creatures are loaded and alive, of any team and temper: the original's creature_count, which a quest's courier (op 76) waits on. */
int dungeon_alive(void);
/* A creature thrown (damage_knockback) by force and amount the way yaw points, and hurt: an area spell's (radius * AREA_KNOCKBACK_MUL, radius). */
/* monster_wake_all: every creature the markers keep standing is awake and acts. */
void dungeon_wake_sleepers(void);
/* The creatures added from now are summoned by an artifact (until it is called with 0): they give up a target scoring under SUMMON_GIVE_UP_SCORE and vanish when alone. */
#define SUMMON_GIVE_UP_SCORE 8
void dungeon_next_summoned(int on);
/* A creature's own knockback weight (0 goes back to its kind's). */
void dungeon_set_weight(int index, int weight);
/* A creature that strikes two ways: its second blow's pictures are in the pose a caster casts with (ENTITY_CAST), and each blow draws which is shown. Ours, for the street's riders. */
void dungeon_set_second_swing(int index, int on);
/* A street person became creature index at the swing that is being resolved: it takes that blow too (dungeon_strike). */
void dungeon_turned(int index);
/* The Wabbajack: creatures added from now are its work (not changed again); whether one is, and a creature's most health. */
void dungeon_next_transformed(int on);
int dungeon_transformed(int index);
int dungeon_max_health(int index);
/* The index of the creature added last (the one a summon or a placement made). */
int dungeon_last_added(void);
/* The nearest live creature the ray (from a point, along a unit direction) passes within AIM_RADIUS_MIN (or its own radius) of, within reach; -1 for none. A pickpocket's target (click_creature). */
#define AIM_RADIUS_MIN GSF(AIM_RADIUS_MIN)
/*
 * What a creature's picture covers (ours, 2026-12-02; the user's report from the VM: "the hitbox of mounted npcs. They're big, yet I have this feeling that the hitbox is small and
 * in the middle"). A blow was judged by the angle to the creature's middle, an arrow, a spell and the use key by a ball round it, whatever its picture: a rider seen side on is some
 * 124 units across and 150 high (TEXTURE.491's record 2), and only its middle could be struck. What the picture covers can be struck too: these only add to the old tests.
 * dungeon_picture_half: half the width of the picture e shows to a viewer at x, z (0 with no picture). dungeon_picture_ray: whether a ray from from along the unit vector dir
 * passes through that picture, standing upright across the line from the ray's start to e, between its feet and its top; how far along the ray in *along. A creature further from
 * the ray than FOE_PICTURE_MOST is not asked (no picture of ARENA2's reaches so far from its creature's middle: the widest is 220 across, the tallest 232).
 */
#define FOE_PICTURE_MOST 256.0f
float dungeon_picture_half(const Entity *e, float x, float z);
int dungeon_picture_ray(const Entity *e, const float *from, const float *dir, float *along);
int dungeon_aim(float x, float y, float z, float dx, float dy, float dz, float reach);
/* A creature's level (a pickpocket weighs it against the player's). */
int dungeon_level(int index);
void dungeon_knockback(int index, int force, int amount, float yaw);
/* Source is a struck creature index, or -1 for a door/noise. */
void dungeon_alert(int source);
int dungeon_count(void);
/* 1 when entity is one of the dungeon's creatures (it has a mind). */
int dungeon_has(const Entity *entity);
/* guards_are_present: a living guard of the City Watch (kind 146) in the place. */
int dungeon_guards(void);
Entity *dungeon_entity(int index);
/* Attach a creature whose Entity remains valid until release or place close. */
int dungeon_add(Entity *entity, int kind, int passive, int rate);
/*
 * A quest's creature: its quest key (QUEST_FOE_THING, the foe's number and the copy), 0 when the creature is no quest's. A kept creature (a dungeon's, a building's) has it as its
 * entity's key; one made under the open sky has no key (it is never kept: a row for it could not be put back) and is given it here by dungeon_set_quest. Every reader of "whose
 * creature is this" asks dungeon_quest, not the entity's key.
 */
void dungeon_set_quest(int index, df_u32 thing);
df_u32 dungeon_quest(int index);
void dungeon_rebind(Entity *entities, int count);
int dungeon_kind(int index);
void dungeon_enchant_damage(int index, int damage, int source);
int dungeon_enchant_heal(int index, int amount);
int dungeon_spell_target(int index, CharacterState *who, ClassInfo *career, int *base);
void dungeon_spell_commit(int index, const CharacterState *who, int caster);
void dungeon_pacify(int index);
/* A creature made awake, knowing where the player is: the City Watch called in a town (a give-up three times a creature's). */
void dungeon_wake(int index);
/* The index of the creature on this entity, -1 for none. */
int dungeon_index(const Entity *e);
/* A creature taken out of the place (a court sent the watch away): not live, no health, not counted. */
void dungeon_remove(int index);
/* Forget a pool actor before the owner frees its Entity. */
void dungeon_release_actor(int index);
/*
 * The street (src/hand/func_000733AD.c 96..110): a swing's hit frame in a town also strikes the people of the street, none of the rolls of a creature: whoever stands within 90 units
 * and 200 of the view is killed. The game does it (hit(cam) returns how many it struck); a creature's death is told to the game (died(kind, entity)) so it can lay the body.
 */
void dungeon_set_street(int (*hit)(const Camera *cam), void (*died)(int kind, Entity *entity));
/*
 * What an arrow, a spell's missile and a burst do to the street's people (ours: in FALL.EXE only a melee swing reaches a pedestrian; here anything that hurts counts, the user's rule).
 * ray: the nearest living pedestrian within radius of the segment from from along dir for length, its place in *along, else -1; strike: that person struck, a creature of the street
 * (a folk turned on the player: its creature index) or -1 when it died (a citizen); area: every pedestrian within radius of the point struck, folk turned. The game installs them.
 */
void dungeon_set_street_ranged(int (*ray)(const float *from, const float *dir, float length, float radius, float *along), int (*strike)(int person), void (*area)(float x, float y, float z, float radius));
int dungeon_street_ray(const float *from, const float *dir, float length, float radius, float *along);
int dungeon_street_strike(int person);
void dungeon_street_area(float x, float y, float z, float radius);

#endif
