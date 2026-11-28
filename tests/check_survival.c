#include "check_state.h"
#include "check_survival.h"
#include "check_util.h"
#include "game/dagger/play/character/survival.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/cheats.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/save/save.h"
#include "engine/core/mem.h"
#include "engine/scene/walker.h"

/* The pitched-roof fixture: a wall at ROOF_WALL_Z up to ROOF_WALL_TOP, and a roof rising at 45 degrees from its eave at (ROOF_EAVE_Y, ROOF_EAVE_Z), a body's radius before the wall, over ROOF_RUN. */
#define ROOF_WALL_Z 30.0f
#define ROOF_WALL_TOP 116.0f
#define ROOF_EAVE_Z (ROOF_WALL_Z - WALK_RADIUS)
#define ROOF_EAVE_Y 100.0f
#define ROOF_RUN 200.0f
/* The slip-cadence check: this many frames with this many game minutes passing in each. */
#define CLIMB_FAST_CLOCK_FRAMES 60
#define CLIMB_FAST_CLOCK_MINUTES 100
static TestSnapshot g_before;
static Scene g_scene;
static Instance g_model[3];
static Mesh g_mesh[3];
static Tri g_tri[6];
static Water g_water;

static void fixture(void)
{
    static const float point[6][3][3] = {
        {{-1000,0,-1000},{1000,0,-1000},{1000,0,1000}},
        {{-1000,0,-1000},{1000,0,1000},{-1000,0,1000}},
        {{-100,0,30},{100,0,30},{100,200,30}},
        {{-100,0,30},{100,200,30},{-100,200,30}},
        /* An eave: a slab at height 150 over the wall's foot and out beyond its top (z -60 to 120), wound as the floor is. */
        {{-100,150,-60},{100,150,-60},{100,150,120}},
        {{-100,150,-60},{100,150,120},{-100,150,120}}
    };
    int i, k;
    mem_zero(&g_scene,sizeof(g_scene)); mem_zero(g_model,sizeof(g_model));
    mem_zero(g_mesh,sizeof(g_mesh)); mem_zero(g_tri,sizeof(g_tri));
    for (i = 0; i < 6; i++) {
        for (k = 0; k < 3; k++) { g_tri[i].x[k] = point[i][k][0]; g_tri[i].y[k] = point[i][k][1]; g_tri[i].z[k] = point[i][k][2]; }
    }
    for (i = 0; i < 3; i++) {
        g_mesh[i].tris = g_tri+i*2; g_mesh[i].ntris = 2; g_model[i].mesh = &g_mesh[i];
        g_model[i].m[0] = g_model[i].m[4] = g_model[i].m[8] = 1;
    }
    g_mesh[0].ex = g_mesh[0].ez = 1000;
    g_mesh[1].ex = g_mesh[1].ey = g_mesh[1].cy = 100; g_mesh[1].cz = 30;
    g_mesh[2].ex = 100; g_mesh[2].ez = 90; g_mesh[2].cy = 150; g_mesh[2].cz = 30;
    g_scene.models = g_model; g_scene.nmodels = 1;
    mem_zero(&g_water,sizeof(g_water));
    g_water.x0 = g_water.z0 = -1000; g_water.x1 = g_water.z1 = 1000; g_water.y = 300;
    move_init(); move_place(0,WALK_EYE,0,0);
    mem_zero(survival_state(),sizeof(Survival)); dungeon_close();
}

static void movement(void)
{
    MoveIn move;
    MotionState motion;
    unsigned char held[ACTS], pressed[ACTS];
    float height;
    int i, wall;
    mem_zero(&move,sizeof(move)); mem_zero(held,sizeof(held)); mem_zero(pressed,sizeof(pressed));
    move.held = held; move.pressed = pressed; move.dt = 1.0f/60; move.region = 1;
    for (i = 0; i < 10; i++) { move_frame(&g_scene,&move); }
    check_expect(!move_climbing() && !move_body()->hit_wall,"a short ordinary walking frame cannot start climbing");
    g_scene.nmodels = 2; g_scene.version++;
    move_place(0,WALK_EYE,0,0); wall = 0;
    for (i = 0; i < 100; i++) {
        move_frame(&g_scene,&move);
        if (move_body()->hit_wall && move_body()->wall_normal[2] < -0.9f) { wall = 1; }
    }
    check_expect(wall && move_climbing() && move_body()->feet[1] > 1,
                 "the actual wall normal and original hold delay start a collision-constrained climb");
    state_capture_motion(); height = move_body()->feet[1];
    check_expect(state_capture_world() && save_write(6) && save_read(6),"save and reload an active climb");
    move_restore(&game_state()->motion);
    check_expect(move_climbing() && move_body()->feet[1] == height,"a resumed climb retains its physical height and mode");
    move_capture(&motion); motion.yaw = 1024; move_restore(&motion); move.region = 4;
    move_frame(&g_scene,&move);
    check_expect(!move_climbing(),"turning away from the wall ends a climb");
    {
        /* An eave over the wall (GFALL's overhang rule): the climber is stopped by the slab at 150 and ends up on top of it. */
        CharacterState *who = character_state();
        int was = who->conditions, f;

        who->conditions |= COND_CLIMBING;
        g_scene.nmodels = 3; g_scene.version++;
        move_place(0,WALK_EYE,0,0); held[FORWARD] = 1; move.region = 1;
        for (f = 0; f < 3000 && move_body()->feet[1] < 140; f++) { move_frame(&g_scene,&move); }
        held[FORWARD] = 0;
        check_expect(move_body()->feet[1] > 148 && !move_climbing(),"a climber under an eave goes over it, onto the roof");
        who->conditions = was; g_scene.nmodels = 1; g_scene.version++;
    }
    {
        /* A pitched roof over a wall (the house in Daggerfall a climb fell from, 2026-11-28): the wall stops at the roof, whose eave stands a body's radius out over the climber's head. The
         * bump back used to take the climber out of the wall probe's reach, so the climb ended under the eave and the body dropped, again and again. Now the feet go onto the roof. */
        static const float point[4][3][3] = {
            {{-100,0,ROOF_WALL_Z},{100,0,ROOF_WALL_Z},{100,ROOF_WALL_TOP,ROOF_WALL_Z}},
            {{-100,0,ROOF_WALL_Z},{100,ROOF_WALL_TOP,ROOF_WALL_Z},{-100,ROOF_WALL_TOP,ROOF_WALL_Z}},
            {{-100,ROOF_EAVE_Y,ROOF_EAVE_Z},{100,ROOF_EAVE_Y,ROOF_EAVE_Z},{100,ROOF_EAVE_Y+ROOF_RUN,ROOF_EAVE_Z+ROOF_RUN}},
            {{-100,ROOF_EAVE_Y,ROOF_EAVE_Z},{100,ROOF_EAVE_Y+ROOF_RUN,ROOF_EAVE_Z+ROOF_RUN},{-100,ROOF_EAVE_Y+ROOF_RUN,ROOF_EAVE_Z+ROOF_RUN}}
        };
        static Instance model[3];
        static Mesh mesh[2];
        static Tri tri[4];
        Scene roofed;
        CharacterState *who = character_state();
        int was = who->conditions, f, t, k, rose;

        mem_zero(model,sizeof(model)); mem_zero(mesh,sizeof(mesh)); mem_zero(tri,sizeof(tri));
        for (t = 0; t < 4; t++) {
            for (k = 0; k < 3; k++) { tri[t].x[k] = point[t][k][0]; tri[t].y[k] = point[t][k][1]; tri[t].z[k] = point[t][k][2]; }
        }
        model[0] = g_model[0];
        for (t = 0; t < 2; t++) {
            mesh[t].tris = tri+t*2; mesh[t].ntris = 2; model[t+1].mesh = &mesh[t];
            model[t+1].m[0] = model[t+1].m[4] = model[t+1].m[8] = 1;
        }
        mesh[0].ex = 100; mesh[0].ey = mesh[0].cy = ROOF_WALL_TOP*0.5f; mesh[0].cz = ROOF_WALL_Z;
        mesh[1].ex = 100; mesh[1].ey = mesh[1].ez = ROOF_RUN*0.5f; mesh[1].cy = ROOF_EAVE_Y+ROOF_RUN*0.5f; mesh[1].cz = ROOF_EAVE_Z+ROOF_RUN*0.5f;
        mem_zero(&roofed,sizeof(roofed)); roofed.models = model; roofed.nmodels = 3;
        who->conditions |= COND_CLIMBING;
        move_place(0,WALK_EYE,0,0); held[FORWARD] = 1; move.region = 1; rose = 0;
        for (f = 0; f < 3000 && (move_climbing() || move_body()->feet[1] < ROOF_EAVE_Y); f++) {
            move_frame(&roofed,&move);
            if (move_climbing()) { rose = 1; }
        }
        check_expect(rose && !move_climbing() && move_body()->grounded && move_body()->feet[1] >= ROOF_EAVE_Y && move_body()->feet[2] > ROOF_EAVE_Z,
                     "a climber under a pitched roof's eave ends up standing on the roof");
        for (f = 0; f < 60; f++) { move_frame(&roofed,&move); }
        check_expect(move_body()->feet[1] >= ROOF_EAVE_Y && !move_climbing(),"the climber walks on up the roof and does not drop back off the eave");
        held[FORWARD] = 0; who->conditions = was;
    }
    {
        /* The slip roll follows the climb's own seconds: a fast clock (the console's timescale, here a hundred game minutes a frame) used to roll it every frame and throw the climber off at once. */
        CharacterState *who = character_state();
        int skill = who->skill[SKILL_CLIMBING], f;

        who->skill[SKILL_CLIMBING] = 0; who->conditions &= ~COND_CLIMBING;
        g_scene.nmodels = 2; g_scene.version++;
        move_place(0,WALK_EYE,0,0); held[FORWARD] = 1; move.region = 1;
        for (f = 0; f < 200 && !move_climbing(); f++) { move_frame(&g_scene,&move); }
        check_expect(move_climbing(),"slip cadence: the climb did not start");
        for (f = 0; f < CLIMB_FAST_CLOCK_FRAMES && move_climbing(); f++) { state_pass_minutes(CLIMB_FAST_CLOCK_MINUTES); move_frame(&g_scene,&move); }
        check_expect(move_climbing(),"a fast game clock does not roll the climber's slip every frame");
        held[FORWARD] = 0; who->skill[SKILL_CLIMBING] = skill; g_scene.nmodels = 1; g_scene.version++;
    }
    g_scene.nmodels = 1; g_scene.version++; g_scene.water = &g_water; g_scene.nwater = 1;
    move_place(0,WALK_EYE,0,0); held[FLOAT_UP] = 1;
    for (i = 0; i < 60; i++) { move_frame(&g_scene,&move); }
    check_expect(move_body()->feet[1] > 78 && move_body()->feet[1] < 82,
                 "swimming float-up moves at the original 80 units per second");
    held[FLOAT_UP] = 0; held[FLOAT_DOWN] = 1;
    for (i = 0; i < 60; i++) { move_frame(&g_scene,&move); }
    check_expect(move_body()->feet[1] >= -0.1f && move_body()->feet[1] < 2,
                 "swimming downward stops on the floor rather than snapping to another storey");
    held[FLOAT_DOWN] = 0; move_place(0,100+WALK_EYE,0,0); move_set_weight(251);
    move_frame(&g_scene,&move);
    check_expect(move_body()->feet[1] < 100,"a heavily laden swimmer sinks");
}

static void breath(void)
{
    int i;
    g_scene.water = &g_water; g_scene.nwater = 1;
    move_place(0,WALK_EYE,0,0); character_state()->attribute[ATTR_END] = 2;
    character_state()->health = character_state()->max_health; character_state()->race = 0;
    mem_zero(survival_state(),sizeof(Survival));
    survival_step(&g_scene,0.05f);
    check_expect(survival_state()->breath == 1,"underwater breath begins at half Endurance");
    check_expect(state_capture_world() && save_write(6) && save_read(6) && survival_state()->breath == 1,
                 "remaining breath and its clock phase survive save/load");
    for (i = 0; i < 24; i++) { survival_step(&g_scene,0.05f); }
    check_expect(!character_state()->health,"running out of breath causes drowning");
    character_state()->health = character_state()->max_health; character_state()->race = 7;
    mem_zero(survival_state(),sizeof(Survival));
    for (i = 0; i < 24; i++) { survival_step(&g_scene,0.05f); }
    check_expect(character_state()->health && survival_state()->breath == 1,"Argonians skip the original alternating breath decrement");
    god_set(1);
    for (i = 0; i < 200; i++) { survival_step(&g_scene,0.05f); }
    check_expect(character_state()->health && survival_state()->breath == 1,"god mode cannot drown");
    god_set(0); g_scene.nwater = 0; survival_step(&g_scene,0.05f);
    check_expect(!survival_state()->breath,"surfacing clears the breath bar and resets its clock");
}

static void fatigue(void)
{
    int fatigue;
    df_u32 minute;
    move_init(); move_place(0,WALK_EYE,0,0); g_scene.nwater = 0;
    character_state()->fatigue = fatigue = 2000;
    survival_minutes(1,0,0);
    check_expect(character_state()->fatigue == fatigue-11,"ordinary game minutes spend the original 11 fatigue");
    survival_minutes(1,1,0); survival_minutes(1,0,1);
    check_expect(character_state()->fatigue == fatigue-11-88-22,"running and climbing use the original minute costs");
    god_set(1); fatigue = character_state()->fatigue; fatigue_spend(11); survival_minutes(1,1,0);
    check_expect(character_state()->fatigue == fatigue,"god mode protects both action and minute fatigue costs");
    god_set(0); character_state()->fatigue = 1; minute = game_state()->minutes;
    survival_minutes(1,0,0);
    check_expect(character_state()->fatigue > 0 && game_state()->minutes == minute+60,
                 "exhaustion without enemies passes an hour and applies original rest recovery");
}

void check_survival(void)
{
    MotionState before;
    check_capture(&g_before); move_capture(&before);
    fixture(); movement(); breath(); fatigue();
    god_set(0); check_restore(&g_before); state_restore_world(); move_restore(&before);
}
