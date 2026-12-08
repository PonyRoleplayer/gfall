#ifndef DAGGER_PLAY_COMBAT_DUNGEON_INTERNAL_H
#define DAGGER_PLAY_COMBAT_DUNGEON_INTERNAL_H

/*
 * What dungeon.c, blows.c and motor.c share: a creature's state, the table of them, and the few calls between the three files. Names that begin with dg_ are the dungeon module's own and
 * are used by nothing else; the module's interface is dungeon.h.
 */
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/combat/ai.h"
#include "game/dagger/play/combat/anim.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/state.h"
#include "game/dagger/tables/enemies.h"
#include "engine/scene/body.h"
#include "engine/scene/spawn.h"

typedef struct FoeState {
    Entity *entity;
    const FoeDef *def;
    FighterInfo fighter;
    Body body;
    Mind mind;
    df_u32 equipped[EQUIP_SLOTS];
    Anim anim;
    const AnimScript *script;
    int kind, type, passive, awake, rate, loaded, restored;
    /* A creature the level's markers keep standing (action byte 99: a castle's guard or courtier): idle until the player trespasses or one of them is hurt (wait_state, equip.c 946). */
    int sleeper;
    /* A creature the player summoned with an artifact (character flag 2): it takes no target under SUMMON_GIVE_UP_SCORE and vanishes when it is the only creature left (ai_pick_target, ai_update_creatures). */
    int summoned;
    /* A weight of its own for knockback, 0 for its kind's (a street rider on its horse: the original gives the rider no weight of its own and reads a rat's). */
    int weight;
    /* A creature the Wabbajack made (character flag 0x1000): another blow of it does not change it again. */
    int transformed;
    int team, target, marker_rolled;
    /* The quest's key of a creature a quest made that has no key of its own (QUEST_FOE_THING; 0 for none): one made under the open sky is an entity of the pool, never kept, so its
     * entity's key is (0, 0) and this says whose it is (dungeon_quest). */
    df_u32 quest;
    /* Whether its marker made it passive, and whether the keep holds its bytes now (dg_store_health): a creature still as its marker made it has no row. */
    int born_passive, kept;
    /* A creature with two ways to strike (ours: a street rider turned, records 5..9 and 10..14): each blow draws one, and swing_pose is the pose of the blow now on (0: the first). */
    int second_swing, swing_pose;
    float retarget, attack_wait, hurt, knock, knock_yaw, think, voice_time, swing_clock;
    /* Whether it saw its target when it last looked (FOE_SIGHT_PERIOD), whom that was, and the time until it looks again. */
    int sees, sight_target;
    float sight_wait;
} FoeState;

/* The blood splashes (ours: the decomp makes a type-42 record of each): at most SPLASHES alive, each FOE_SPLASH_SIZE across at SPLASH_RATE frames a second, for SPLASH_LIFE seconds. */
#define SPLASHES 8
#define SPLASH_SIZE 40
#define SPLASH_RATE GSI(SPLASH_RATE)
#define SPLASH_LIFE GSF(SPLASH_LIFE)

/* dungeon.c: the table. */
extern FoeState dg_foe[FOE_ACTORS];
extern ArrowInfo dg_arrow[ARROWS];
extern int dg_count, dg_allies, dg_blood[2];
extern const Scene *dg_scene;
extern SpawnId dg_splash[SPLASHES];
extern float dg_splash_time[SPLASHES];
/* The street's own answers (dungeon_set_street): what the player's swing meets there, and a creature of the street that died. */
extern int (*dg_street_hit)(const Camera *cam);
extern void (*dg_street_died)(int kind, Entity *entity);
/* The creature a street person became at this swing (dungeon_turned), -1 for none. */
extern int dg_turned;
/* The creature's bytes into its keep row, or none for one still as its marker made it. */
void dg_store_health(FoeState *f);

/* blows.c. */
/* The height of the player's chest, where creatures aim and look. */
float dg_chest(const Camera *cam);
/* Whether no wall stands between two points. */
int dg_visible(const Scene *scene, const float *from, const float *to);
void dg_wake_sleepers(void);
/* A blow of damage on creature i from source (a creature's index or TARGET_PLAYER), with its knock along yaw; dg_hit_foe is the player's. */
int dg_hit_foe_from(const Scene *scene, int i, int damage, float yaw, int source);
int dg_hit_foe(const Scene *scene, int target, int damage, float yaw);
void dg_launch_arrow(const Camera *cam, int source, df_u32 weapon, int index, int material);
void dg_arrows_step(const Scene *scene, const Camera *cam, float dt);

#endif
