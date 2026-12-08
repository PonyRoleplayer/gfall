#ifndef GFALL_MOVE_H
#define GFALL_MOVE_H

#include "game/dagger/tables/settings.h"
#include "game/dagger/play/input/steer.h"

#include "engine/gfx/camera.h"
#include "engine/scene/body.h"

/*
 * player_movement_update on the engine body. +Y is up. Classic's
 * gravity matches the body's (392 world units a second squared, the
 * << 8 integrator's 100352/256). The jump's magnitude is converted
 * in jump_ups.
 *
 * Climbing uses the body's actual wall contact and normal, the original
 * approach angle, hold delay and skill/fall checks. Swimming, levitation
 * and climbing use full-body sweeps without the walker's floor snapping.
 *
 * View combines independent movement axes with acceleration and air control.
 * Cursor uses the original regions and keeps takeoff velocity in the air.
 * Head bobbing uses view-flags bit 1 and affects the camera only. Motion
 * snapshots carry the Cursor sample phase. View bob eases in after a load.
 *
 * Classic's step of 5 or 10 is how far one collide call slides, and
 * body_step covers the whole wish in one sweep, gravity included.
 * Calling it twice a frame would fall twice. Crouch still halves
 * the height and uses the slower speed (SPD + 50 against SPD + 150).
 */

typedef struct MoveIn {
    const unsigned char *held;
    const unsigned char *pressed;
    int region;
    int view_mode; /* Selected scheme, including View with its HUD pointer up. */
    int mouse_dx;
    int mouse_dy;
    float dt;
    int bar_blocks;
    /* Cursor-held steering fractions from intrface_steer; keys use 255. */
    int mouse_steer;
    int weight_left, weight_right, weight_up, weight_down;
} MoveIn;

/* Portable motion state; Body's scene/entity pointers never enter a save. */
typedef struct MotionState {
    float feet[3], safe[3];
    float eye, vy, top, vx, vz, bob_ms;
    int yaw, pitch, airborne, crouched, water, weight, grounded, have_safe;
    df_u32 mount;
} MotionState;
void move_capture(MotionState *out);
void move_restore(const MotionState *motion);

/*
 * The walk (func_00010585.c). Standing speed is WALK_ADD + (SPD - ATTRIBUTE_NEUTRAL), WALK_ADD being the initial value of FALL.EXE's D_00187CA9, so it is SPD + WALK_SPEED_ADD
 * (150): a creature's chase speed and the stealth momentum are that same sum. Crouched it is SPD + CROUCH_SPEED_ADD. Running scales it by (RUN_BASE + running skill * 256 / RUN_SKILL_DIVISOR)
 * over 256, and in water a quarter of it plus the swimming skill's share.
 */
/* Classic angles: ANGLE_FULL to a turn (the compass, the view's yaw, a creature's facing), with its half and quarter and the mask that wraps one. */
#define MS_PER_SECOND 1000.0f
#define ANGLE_FULL 2048
#define ANGLE_HALF 1024
#define ANGLE_QUARTER 512
#define ANGLE_MASK (ANGLE_FULL - 1)
/*
 * The classic steering grid is nine regions, three by three (intrface.c): the forward cell's speed is scaled by weight over STEER_FORWARD_DIV (a little faster than straight), the others over
 * STEER_DIV; the keys give every weight STEER_WEIGHT_KEYS. A slide turns the heading by a quarter turn, the back by a half. Climbing: a wall probe ours (CLIMB_PROBE_PAD past the body), the
 * player standing nearly still (moved under CLIMB_MOVED_MAX), facing the wall within CLIMB_COS_MIN/256, CLIMB_DELAY_TICKS of BIOS ticks (BIOS_TICKS_PER_SECOND) against it, then rising at
 * 1/CLIMB_SPEED_DIV of the speed; a Khajiit has KHAJIIT_CLIMB_BONUS more skill and a climber may slip when two rolls pass CLIMB_SLIP_ROLL and the skill, once in CLIMB_SLIP_MINUTES game minutes
 * of the classic clock, counted in the climb's own seconds (CLIMB_SLIP_SECONDS) so the console's timescale does not throw a climber off the wall every frame. A jump costs JUMP_FATIGUE,
 * floating FLOAT_SPEED a second, and a swimmer over SWIM_SINK_WEIGHT carried sinks at FLOAT_SPEED unless levitating or water-walking. Ours: the slowfall cap SLOWFALL_SPEED, the crouch's
 * CROUCH_SCALE, the view's pitch limit and key speed.
 */
enum { STEER_FORWARD_LEFT, STEER_FORWARD, STEER_FORWARD_RIGHT, STEER_TURN_LEFT, STEER_CENTRE, STEER_TURN_RIGHT, STEER_SLIDE_LEFT, STEER_BACK, STEER_SLIDE_RIGHT };
#define STEER_WEIGHT_KEYS 255
#define STEER_FORWARD_DIV GSI(STEER_FORWARD_DIV)
#define STEER_DIV GSI(STEER_DIV)
#define CLIMB_PROBE_PAD 8
#define CLIMB_MOVED_MAX GSI(CLIMB_MOVED_MAX)
#define CLIMB_COS_MIN GSI(CLIMB_COS_MIN)
#define CLIMB_DELAY_TICKS GSI(CLIMB_DELAY_TICKS)
#define BIOS_TICKS_PER_SECOND 18.2065f
#define CLIMB_SPEED_DIV GSI(CLIMB_SPEED_DIV)
#define KHAJIIT_CLIMB_BONUS GSI(KHAJIIT_CLIMB_BONUS)
#define CLIMB_SLIP_MINUTES GSI(CLIMB_SLIP_MINUTES)
#define CLIMB_SLIP_SECONDS ((float)(CLIMB_SLIP_MINUTES * GAME_MINUTE_TICKS) / BIOS_TICKS_PER_SECOND)
/*
 * An eave over the climb (GFALL's addition, Daggerfall Unity's ClimbingMotor overhang bump; FALL.EXE hangs there pressing against the ceiling): when the rise is stopped above, a ray up from the
 * front of the head (CLIMB_FRONT_REACH of the radius out) over half the height and CLIMB_BUMP_FRONT more, if clear, steps CLIMB_BUMP_AWAY back from the wall; else a ray up from just behind the
 * centre (CLIMB_BACK_REACH of the radius back) over half the height and CLIMB_BUMP_BACK_RAY, if clear, steps CLIMB_BUMP_BACK back and CLIMB_BUMP_UP up. The climb goes on up the eave's outer face.
 * A rise under CLIMB_BLOCKED_RATIO of what was asked is stopped. Units: Daggerfall Unity's 0.1, 0.3, 0.4 and 0.5 m of 0.025 m a unit.
 */
#define CLIMB_FRONT_REACH GSF(CLIMB_FRONT_REACH)
#define CLIMB_BACK_REACH GSF(CLIMB_BACK_REACH)
#define CLIMB_BUMP_FRONT GSF(CLIMB_BUMP_FRONT)
#define CLIMB_BUMP_AWAY GSF(CLIMB_BUMP_AWAY)
#define CLIMB_BUMP_BACK_RAY GSF(CLIMB_BUMP_BACK_RAY)
#define CLIMB_BUMP_BACK GSF(CLIMB_BUMP_BACK)
#define CLIMB_BUMP_UP GSF(CLIMB_BUMP_UP)
#define CLIMB_BLOCKED_RATIO GSF(CLIMB_BLOCKED_RATIO)
/*
 * First of all, before either bump (GFALL's own: the player reaches the top of the building; FALL.EXE hangs under it): the climber goes over what stops the rise when there is a top to stand on. A
 * ray down from CLIMB_MANTLE_RISE above the head, a body's radius out toward the wall, finds the top face; if that is above the middle of the body and a body fits there (the upper body, a step
 * above the feet, touches nothing: body_can_stand asked for CLIMB_FIT_SLACK more than the height, since it answers yes without looking for a body no taller), the feet are put CLIMB_MANTLE_LIFT
 * over it and the climb ends. CLIMB_MANTLE_SPOTS places are tried: that one, then straight up from where the climber is, then a radius back from the wall. A pitched roof's eave over the wall, a
 * slab the wall goes on through, a parapet's top are all taken this way; a cornice too narrow to stand on is stepped round by the bumps.
 * The bumps take the climber away from the wall: the wall probe reaches that much further (up to CLIMB_AWAY_MOST) until the climb ends, or stepping round an eave would read as the wall's end and
 * drop the climber (it did: a loop of rising 50 units and falling under every eave narrower than the body).
 */
#define CLIMB_MANTLE_RISE GSF(CLIMB_MANTLE_RISE)
#define CLIMB_MANTLE_LIFT GSF(CLIMB_MANTLE_LIFT)
#define CLIMB_FIT_SLACK GSF(CLIMB_FIT_SLACK)
#define CLIMB_MANTLE_SPOTS 3
#define CLIMB_AWAY_MOST 48.0f
#define CLIMB_SLIP_ROLL GSI(CLIMB_SLIP_ROLL)
#define JUMP_FATIGUE GSI(JUMP_FATIGUE)
#define FLOAT_SPEED GSI(FLOAT_SPEED)
#define SWIM_SINK_WEIGHT GSI(SWIM_SINK_WEIGHT)
#define SLOWFALL_SPEED GSI(SLOWFALL_SPEED)
#define CROUCH_SCALE GSF(CROUCH_SCALE)
/* How far the view looks up or down, in 2048ths of a turn: 455 is 80 degrees (Daggerfall Unity's limit). FALL.EXE's is 256, 45 degrees (player_mouse_look, func_00081096.c), which the player found too little. */
#define PITCH_LIMIT 455
#define LOOK_KEY_SPEED 160.0f
#define WALK_ADD GSI(WALK_ADD)
#define ATTRIBUTE_NEUTRAL GSI(ATTRIBUTE_NEUTRAL)
#define WALK_SPEED_ADD (WALK_ADD - ATTRIBUTE_NEUTRAL)
#define CROUCH_SPEED_ADD GSI(CROUCH_SPEED_ADD)
#define RUN_BASE 320
#define RUN_SKILL_DIVISOR GSI(RUN_SKILL_DIVISOR)
#define WATER_SPEED_SHIFT 2

/* Standing speed in world units a second, before the steer weight. */
int ground_speed(int spd, int crouched, int running, int run_skill, int in_water, int swim_skill);
/* The steer region's scale of that speed. 0 for a turn in place. */
int region_speed(int region, int base);

void move_init(void);
Body *move_body(void);
/* Mount a carried horse or cart outdoors, or return to foot with item 0. */
int move_mount(const Scene *scene, df_u32 item);
enum { MOUNT_FOOT, MOUNT_HORSE, MOUNT_CART };
int move_mounted(void);
float move_mount_speed(void);
#define RIDE_EYE_ADD GSF(RIDE_EYE_ADD)
#define HORSE_SPEED_ADD GSI(HORSE_SPEED_ADD)
#define CART_SPEED_ADD GSI(CART_SPEED_ADD)
/* A streamed place moved its local origin; motion and saved pose move once. */
void move_shift(float dx, float dz);
void move_place(float x, float eye_y, float z, int classic_yaw);
/* Consume an engine teleport arrival, keeping the original view angles and
 * crouch. The builder's target Y is a standing eye, not a foot position. */
int move_take_teleport(void);
int move_yaw(void);
int move_airborne(void);
int move_crouched(void);
int move_in_water(void);
/* How deep the body stands in a place's water this frame (the engine's WATER_DRY, WATER_FEET, WATER_WAIST, WATER_HEAD): a dungeon's, not the land's tiles. */
int move_water_depth(void);
/*
 * Wading: FALL.EXE's D_001962A0 (collide_step_player, colstuff.c 348..353). Out of doors, with the body on the land itself (not on a pier, a bridge or a roof over it) and the ground
 * tile under its feet water (ground_tile_at 0: the sea, a lake, a town's pond or canal), the player is in outdoor water. The ground there is as flat as beside it; what changes is the
 * player: the view sinks WADE_EYE_DROP (main.c 316..327: xn_cam_y += 50), the walk is the swimmer's quarter speed unless water-walking (func_00010585.c 104), running and the crouch key
 * do nothing (run_00042F0F.c 174, 217), the footstep is a splash (steps.h), no rest is allowed (guilds.c 531) and no creature comes (mplace.c 382). A rider's horse wades at its own
 * speed. Kept as the original has it: a water-walker still sinks and splashes, only the speed is spared.
 *
 * Ours: the view eases down and up at WADE_EYE_SPEED (the original jumps), and never sinks under WADE_EYE_LEAST above the ground (the original puts a croucher's view under it).
 */
#define WADE_EYE_DROP GSF(WADE_EYE_DROP)
#define WADE_EYE_SPEED GSF(WADE_EYE_SPEED)
#define WADE_EYE_LEAST 12.0f
/* The feet are on the land when no higher over its level than this (a float's noise; a pier stands far over it). */
#define WADE_GROUND_REACH GSF(WADE_GROUND_REACH)
int move_wading(void);
/*
 * The sway of the view in water (main.c 331..338): wading in the land's water or swimming in a dungeon's, a clock runs SWAY_PER_SECOND a second round SWAY_TURN, and its SWAY_STEPS
 * steps give the view's roll from one table (a slow rock of SWAY_ROLL_MOST classic angle units either way, about a degree and a quarter, there and back in four seconds) and, for the
 * swimmer alone, the eye's bob from another (the table's entry doubled, less SWAY_BOB_DOWN, in classic's units down). move_roll is the roll now in radians, 0 out of the water: the
 * program gives it to the engine each frame (gfx_set_roll). Ours: the value is taken between two steps of the table, so it does not jump eight times a second.
 */
#define SWAY_PER_SECOND GSF(SWAY_PER_SECOND)
#define SWAY_TURN GSF(SWAY_TURN)
#define SWAY_STEPS 32
#define SWAY_ROLL_MOST 7
#define SWAY_BOB_DOWN 3.0f
float move_roll(void);
/* 1 on the frame the body enters water. Sound 86. */
int move_splashed(void);
/* Carried weight. Over 250 sinks unless float-down is held. */
void move_set_weight(int weight);
int move_climbing(void);

/* One frame. Returns true when the player moved under sprint power. */
int move_frame(const Scene *scene, const MoveIn *in);
/* The camera on the body's eye, plus the classic pitch. */
void move_camera(Camera *cam);

#endif
