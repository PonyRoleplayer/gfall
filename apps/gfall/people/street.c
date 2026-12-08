#include "game/dagger/tables/settings.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/combat/foegear.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/config.h"
#include "../seam.h"
#include "../screen/screen.h"
#include "../sound.h"

#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/ui/pic.h"
#include "engine/scene/interact.h"
#include "engine/scene/spawn.h"

#include "game/dagger/places/people.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/guild.h"

#include "game/dagger/play/play.h"

#include "people.h"
#include "../world/world.h"
static int seam_guards_present(void) { return dungeon_guards(); }
static int street_actor(int kind, const Entity *e);

static int guards_count(void)
{
    int i, n = 0;

    for (i = 0; i < dungeon_count(); i++) {
        const Entity *e = dungeon_entity(i);
        if (e && e->live && !e->dead) { n++; }
    }
    return n;
}
/*
 * The street's people and the watch (people and law, the town's creatures): the dagger layer's people pool stands for the original's pedestrians. A guard is a person of archive 399; the watch
 * is those guards (and, when called, more made near the player) taken into GFALL's own creatures (kind 146, the original's stats and mind) and woken knowing where the player is. A swing's hit
 * kills whoever is within 90 units and 200 of the view (the original's pedestrian pass), the victim itself a witness; a killing seen is murder (crime 5) and brings the guards. Neither
 * the pictures nor the walking of the people are GFALL's.
 */
/* collide_line_of_sight: a ray from the person's chest to the player's eye that no wall stops. */
static int street_sees(const Entity *e, const float *eye);
int gfall_street_sees(const struct Entity *e, const float *eye) { return street_sees(e, eye); }
/* A person's chest over their feet, where the line to the player's eye starts. */
#define STREET_CHEST 40.0f
/*
 * The engine's line test (scene_line_blocked): the first wall met answers. It was the use key's cast, which walks a streamed town's 15,000 usable slots and every entity
 * after the wall, for nothing: a crime asks it of every person in the street (street_witnesses), the watch of each guard, and the street's talk four times a second.
 */
static int street_sees(const Entity *e, const float *eye)
{
    float chest[3];

    chest[0] = e->x; chest[1] = e->y + STREET_CHEST; chest[2] = e->z;
    return !scene_line_blocked(&seam_level()->scene, chest, eye, 0.0f);
}

/* people_check_witnesses: bit 0 another person, bit 1 a guard, with the player in sight; nothing in a dungeon. */
static int street_witnesses(void)
{
    Camera cam;
    float eye[3];
    int i, bits, bit;

    if (world_where()->where.kind == WHERE_DUNGEON) { return 0; }
    move_camera(&cam);
    eye[0] = cam.x; eye[1] = cam.y; eye[2] = cam.z;
    bits = 0;
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e;
        float dx, dz;

        e = people_at(i);
        /* A guard of the street is a person too, and the one whose sight brings the watch (people_check_witnesses: bit 1). */
        if (!e || !(people_is_citizen(e) || people_is_guard(e))) { continue; }
        dx = e->x - cam.x; dz = e->z - cam.z;
        if (dx * dx + dz * dz > 2048.0f * 2048.0f) { continue; }
        /* Each look is a wall cast over the whole street: one for a bit not yet set, and none once both are. */
        bit = dungeon_index(e) >= 0 || people_is_guard(e) ? 2 : 1;
        if (bits & bit) { continue; }
        if (street_sees(e, eye)) { bits |= bit; if (bits == 3) { break; } }
    }
    return bits;
}

/* A person of the street made the watch's fighter where they stand, woken: its creature index, -1 for none. Whether the street has room is the caller's (street_enlist; a load's
 * fighter is made again whatever the count, street_restore). */
static int street_make_watch(int index)
{
    Entity *e = people_at(index);
    int foe;

    if (!e || !people_hold_guard(index)) { return -1; }
    foe = dungeon_add(e, ENEMY_CITY_WATCH, 0, gfall_creature_rate(ENEMY_ARCHIVE_WATCH));
    if (foe < 0) {
        people_unhold(e);
        return -1;
    }
    /* A guard of the watch in pursuit is not talked to (the street's talk refuses the hostile). */
    people_set_hostile(e, 1);
    dungeon_loaded(foe);
    dungeon_wake(foe);
    return foe;
}

/* A pedestrian becomes a creature of the watch where they stand. */
static int street_enlist(int index)
{
    Entity *e;
    int foe;

    e = people_at(index);
    if (!e || !(people_is_guard(e) || people_is_citizen(e))) { return 0; }
    foe = dungeon_index(e);
    if (foe < 0) {
        if (guards_count() > GUARDS_CREATURES_MOST) { return 0; }
        return street_make_watch(index) >= 0;
    }
    dungeon_wake(foe);
    return 1;
}

/* guard_spawn(0): one guard near the player, out of sight where a cell allows it. */
static int street_spawn(void)
{
    Camera cam;
    int index;

    if (guards_count() > GUARDS_CREATURES_MOST) { return 0; }
    move_camera(&cam);
    index = people_spawn_guard(&cam);
    if (index < 0) { return 0; }
    if (street_enlist(index)) { return 1; }
    people_fell(people_at(index));
    return 0;
}

/* Every guard comes. A full summons also converts a quarter of the pedestrians outside the player's forward arc. */
static int street_convert(int guards_only)
{
    Camera cam;
    int i, n;

    move_camera(&cam);
    n = 0;
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e;
        float dx, dz, diff;

        e = people_at(i);
        /* people_is_citizen is false for a guard: the guards walking the street are the first the watch is made of. */
        if (!e || !(people_is_citizen(e) || people_is_guard(e))) { continue; }
        dx = e->x - cam.x; dz = e->z - cam.z;
        /* GFALL's crowd extends beyond combat range. A distant pedestrian would never start pursuit. */
        if (dx * dx + dz * dz > (float)FOE_ACTIVE_RANGE * FOE_ACTIVE_RANGE) { continue; }
        if (people_is_guard(e)) {
            n += street_enlist(i);
            continue;
        }
        if (guards_only) { continue; }
        diff = df_absf(df_atan2(dx, dz) - cam.yaw);
        while (diff > DF_TAU) { diff -= DF_TAU; }
        if (diff > DF_TAU / 2) { diff = DF_TAU - diff; }
        if (diff < 600.0f * DF_TAU / 2048.0f) { continue; }
        if (random_range(0, 32767) & 3) { continue; }
        n += street_enlist(i);
    }
    return n;
}

/* damage_spawn_splash on a person struck: a splash of blood in the people pool for a second, taken down by street_blood_tick. */
#define STREET_BLOODS 4
#define WATCH_RECOGNITION_RANGE GSF(WATCH_RECOGNITION_RANGE)
#define WATCH_RECOGNITION_INTERVAL GSF(WATCH_RECOGNITION_INTERVAL)
/* Ours (FALL.EXE's townspeople do not react to a crime or a drawn weapon): a blow struck at a person of the street, or one killed, sends the people within this far running from it for
 * this long. The watch does not run. */
#define STREET_SCARE_RADIUS GSF(STREET_SCARE_RADIUS)
#define STREET_SCARE_SECONDS GSF(STREET_SCARE_SECONDS)
static Entity *g_street_blood[STREET_BLOODS];
static float g_street_blood_left[STREET_BLOODS];
static float g_watch_recognition;

/* A close patrol can join an active pursuit or recognize a banished player.
 * The regional clock still handles the chance of a report from farther away. */
static void street_recognize(float seconds)
{
    const PlaceWhere *where = &world_where()->where;
    Camera cam;
    float eye[3];
    int i, pursuing;

    if (where->kind != WHERE_WORLD || !where->located || where->region < 0 || where->region >= REGIONS) { return; }
    g_watch_recognition -= seconds;
    if (g_watch_recognition > 0.0f) { return; }
    g_watch_recognition = WATCH_RECOGNITION_INTERVAL;
    pursuing = guards_present();
    if (!pursuing && !(law_state()->punishment[where->region] & PUNISH_BANISHED)) { return; }
    move_camera(&cam);
    eye[0] = cam.x; eye[1] = cam.y; eye[2] = cam.z;
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);
        float dx, dz;

        if (!people_is_guard(e) || people_hostile(e)) { continue; }
        dx = e->x - cam.x; dz = e->z - cam.z;
        if (dx * dx + dz * dz > WATCH_RECOGNITION_RANGE * WATCH_RECOGNITION_RANGE ||
            !street_sees(e, eye) || !street_enlist(i)) { continue; }
        if (!pursuing) { law_note(CRIME_CONSPIRACY); }
        pursuing = 1;
    }
}

static void street_blood(const Entity *e)
{
    int i;

    for (i = 0; i < STREET_BLOODS; i++) {
        if (g_street_blood_left[i] > 0.0f) { continue; }
        g_street_blood[i] = people_blood(e->x, e->y + 40.0f, e->z, 0);
        g_street_blood_left[i] = g_street_blood[i] ? 1.0f : 0.0f;
        return;
    }
}
void gfall_street_tick(float seconds)
{
    int i;

    for (i = 0; i < dungeon_count(); i++) {
        Entity *e;

        e = dungeon_entity(i);
        if (!street_actor(dungeon_kind(i), e) || e->live) { continue; }
        dungeon_release_actor(i);
        people_fell(e);
    }
    for (i = 0; i < STREET_BLOODS; i++) {
        if (g_street_blood_left[i] <= 0.0f) { continue; }
        g_street_blood_left[i] -= seconds;
        if (g_street_blood_left[i] <= 0.0f && g_street_blood[i]) { g_street_blood[i]->live = 0; g_street_blood[i] = 0; }
    }
    street_recognize(seconds);
}

/*
 * A blow and a killing in the street (docs/game-events.md 8.4: the user's rules of 2026-11-30, for every day, not behind the region events' switch). The street has civilians (the
 * townspeople, PEOPLE_CITIZEN_HP), class people (the class folk and the riders) and guards (the watch).
 *   An ASSAULT is a blow a class person or a guard lives through: only the one struck turns on the player (street_assault). Nobody else acts: the watch is not called, the street does not
 *   run. A guard struck notes the assault, the guard being both the witness and the law (so the surrender it offers leads to a court for a real charge); a class person struck notes nothing.
 *   The one exception is today's patrol (street_recognize): another guard close by who sees the player joins a guard's fight.
 *   A KILLING is a civilian struck (one hit point) or anyone of the street killed (street_killing): every class person in sight turns on the player, the street runs, and when the killing
 *   is seen the watch is called and, but for a guard killed, murder is noted.
 * At war (the town's mood armoured: a war declared, ongoing or lost; behind the region events' switch) it is the whole gang: an assault or a killing turns every guard and class person in
 * sight at once, nearest first, held to the street's most fighters; an assault is noted (the watch is in it, so its surrender leads to a court for a real charge), the watch is called and
 * the street runs.
 */
/* "In sight" of a killing (8.4): a class person this near the player with a ray to the player's eye that no wall stops (street_sees). The street's scare radius, on DOCUMENTER's proposal. */
#define STREET_SIGHT_RADIUS STREET_SCARE_RADIUS

/*
 * A class folk turns (docs/entities.md, Class folk): not killed as a citizen is (the original's pedestrians have no health, and class people walk no street of the original at all). They turn
 * into the creature of their class at the player's level where they stand, hostile, armed with the class's gear: the watch's own way of becoming a fighter. Its creature index, -1 for none
 * (not a folk, or the street already holds more than GUARDS_CREATURES_MOST fighters).
 */
static int street_make_folk(int index);
static int street_turn(int index)
{
    if (guards_count() > GUARDS_CREATURES_MOST) { return -1; }
    return street_make_folk(index);
}

/* The turning itself, whatever the street's count (a load's fighter is made again by it too, street_restore). */
static int street_make_folk(int index)
{
    Entity *e = people_at(index);
    int cls, foe;

    cls = people_folk_class(e);
    if (cls < 0 || !people_hold_folk(index)) { return -1; }
    foe = dungeon_add(e, ENEMY_FIRST_CLASS + cls, 0, gfall_creature_rate(people_archive(e)));
    if (foe < 0) {
        people_unhold(e);
        return -1;
    }
    people_set_hostile(e, 1);
    if (people_is_rider(e)) { dungeon_set_weight(foe, RIDER_WEIGHT); dungeon_set_second_swing(foe, 1); }
    dungeon_loaded(foe);
    dungeon_wake(foe);
    return foe;
}

/* At war (8.4): the mood of the town the player stands in is armoured. */
static int street_at_war(void)
{
    const PlaceWhere *w = &world_where()->where;
    TownMood mood;

    return w->kind == WHERE_WORLD && w->located && wild_mood(w->region, w->index, &mood) && mood.armoured;
}

/*
 * A killing (8.4): every class folk within STREET_SIGHT_RADIUS of the player who can see the player turns, nearest first, until the street holds its most fighters (street_turn); with gang
 * (at war) every guard of the street in sight too, as the watch's fighter (street_enlist). How many.
 */
static int street_rally(int gang)
{
    static int order[PEOPLE_MAX];
    static float distance[PEOPLE_MAX];
    Camera cam;
    float eye[3];
    int i, j, n, turned;

    move_camera(&cam);
    eye[0] = cam.x; eye[1] = cam.y; eye[2] = cam.z;
    n = 0;
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);
        float dx, dz, d;

        if (!e || !(people_is_folk(e) || (gang && people_is_guard(e))) || dungeon_index(e) >= 0) { continue; }
        dx = e->x - cam.x; dz = e->z - cam.z;
        d = dx * dx + dz * dz;
        if (d > STREET_SIGHT_RADIUS * STREET_SIGHT_RADIUS) { continue; }
        /* Kept in order of distance as they are found (an insertion sort over at most PEOPLE_MAX). */
        for (j = n; j > 0 && distance[j - 1] > d; j--) { order[j] = order[j - 1]; distance[j] = distance[j - 1]; }
        order[j] = i; distance[j] = d; n++;
    }
    turned = 0;
    /* The wall casts only for those still to be turned: none once the street is full. */
    for (i = 0; i < n && guards_count() <= GUARDS_CREATURES_MOST; i++) {
        Entity *e = people_at(order[i]);

        if (!street_sees(e, eye)) { continue; }
        if (people_is_guard(e) ? street_enlist(order[i]) : (street_turn(order[i]) >= 0)) { turned++; }
    }
    return turned;
}

/*
 * An assault (8.4): the one struck turns on the player. A class folk turns into its class; a guard becomes the watch's fighter and the assault is noted. In peace that is all; at war the
 * whole gang in sight turns, the assault is noted, the watch comes and the street runs. Its creature index, -1 for none.
 */
static int street_assault(int index)
{
    Entity *e = people_at(index);
    int foe;

    if (people_is_guard(e)) {
        if (!street_enlist(index)) { return -1; }
        foe = dungeon_index(e);
    } else {
        foe = street_turn(index);
    }
    /* A guard struck, or any blow at war, is noted: the watch is in the fight. Not over a crime the watch already pursues: a murder's charge is not lowered to an assault. */
    if (foe >= 0 && (people_is_guard(e) || street_at_war()) && !law_wanted()) { law_note(CRIME_ASSAULT); }
    if (foe >= 0 && street_at_war()) {
        street_rally(1);
        guards_summon(1);
        people_scare(e->x, e->z, STREET_SCARE_RADIUS, STREET_SCARE_SECONDS);
    }
    return foe;
}

/*
 * A killing at e (8.4), e still among the people: the witnesses are looked for first, the victim itself among them (pedestrian_killed: the original's victim always saw it). The class folk in
 * sight turn before the street is scared, so they fight rather than run; murder is noted when seen unless murder is 0 (a guard killed is no legal crime here). The witnesses back: the caller
 * calls the watch when there were any (guards_summon(1)) once the body is down, so the summons never makes a guard of the victim.
 */
static int street_killing(const Entity *e, int murder)
{
    int bits = street_witnesses();

    if (bits && murder) { law_note(CRIME_MURDER); }
    street_rally(street_at_war());
    people_scare(e->x, e->z, STREET_SCARE_RADIUS, STREET_SCARE_SECONDS);
    return bits;
}

/* A creature of the street's own (the watch, or a folk who turned) rather than a dungeon's. */
static int street_actor(int kind, const Entity *e)
{
    return people_index(e) >= 0 && (kind == ENEMY_CITY_WATCH || (kind >= ENEMY_FIRST_CLASS && kind < ENEMY_FIRST_CLASS + ENEMY_CLASS_COUNT && people_folk_class(e) >= 0));
}

/* pedestrian_killed: a citizen struck falls, a killing. */
static void street_kill(Entity *e)
{
    int bits = street_killing(e, 1);

    /* A killing seen: the town talks of its victim for three days (docs/game-street-talk-events.md 6.2); named before the body goes. */
    if (bits) { gfall_overheard_killing(e); }

    street_blood(e);
    sound_at(SOUND_DEATH,e->x,e->y,e->z);
    people_fell(e);
    if (bits) { guards_summon(1); }
    guild_count_crime(GUILD_COUNT_KILL, GUILD_KILL_TOWNSPERSON, game_state()->minutes);
}

/* A person of the street a blow can reach: a citizen, a folk or a guard that nothing has made a creature of yet. */
static int street_pedestrian(const Entity *e)
{
    return e && (people_is_citizen(e) || people_is_guard(e)) && dungeon_index(e) < 0;
}

/* The nearest such person within radius of a segment (an arrow's, a missile's) and where along it. */
static int street_ray(const float *from, const float *dir, float length, float radius, float *along)
{
    int i, best = -1;
    float best_along = length;

    if (world_where()->where.kind == WHERE_DUNGEON) { return -1; }
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);
        float dx, dy, dz, a, closest;

        if (!street_pedestrian(e)) { continue; }
        dx = e->x - from[0]; dy = e->y + 40.0f - from[1]; dz = e->z - from[2];
        a = dx * dir[0] + dy * dir[1] + dz * dir[2];
        closest = dx * dx + dy * dy + dz * dz - a * a;
        if (a < 0.0f) { continue; }
        if (closest > radius * radius) {
            /* Past the ball round their middle: through what their picture covers (dungeon.h, dungeon_picture_ray). */
            if (closest > FOE_PICTURE_MOST * FOE_PICTURE_MOST || !dungeon_picture_ray(e, from, dir, &a)) { continue; }
        } else {
            if (a > best_along + radius) { continue; }
            a -= df_sqrt(radius * radius - closest);
            if (a < 0.0f) { a = 0.0f; }
        }
        if (a <= best_along) { best_along = a; best = i; }
    }
    if (best >= 0) { *along = best_along; }
    return best;
}

/* Struck by something thrown or shot: a folk or a guard turns on the player (its creature index back, to take the blow); a citizen falls (-1). */
static int street_strike(int person)
{
    Entity *e = people_at(person);
    int foe;

    if (!street_pedestrian(e)) { return -1; }
    if (people_is_folk(e) || people_is_guard(e)) {
        foe = street_assault(person);
        /* With the street full of fighters a folk falls as a citizen does; a guard is left walking, the blow lost. */
        if (foe >= 0 || people_is_guard(e)) { return foe; }
    }
    street_kill(e);
    return -1;
}

/* A burst: each pedestrian within the radius is struck, folk and guards turned (the spell then reaches them as creatures). */
static void street_area(float x, float y, float z, float radius)
{
    int i;

    if (world_where()->where.kind == WHERE_DUNGEON) { return; }
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);
        float dx, dy, dz;

        if (!street_pedestrian(e)) { continue; }
        dx = e->x - x; dy = e->y + 40.0f - y; dz = e->z - z;
        if (dx * dx + dy * dy + dz * dz < radius * radius) { street_strike(i); }
    }
}

/* The pedestrian pass of a swing (func_000733AD.c 96..110). */
static int street_hit(const Camera *cam)
{
    int i, struck;

    if (world_where()->where.kind == WHERE_DUNGEON) { return 0; }
    struck = 0;
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e;
        float dx, dz, distance, dy;

        e = people_at(i);
        if (!street_pedestrian(e)) { continue; }
        dx = e->x - cam->x; dz = e->z - cam->z; dy = move_body()->feet[1] - e->y;
        distance = df_sqrt(dx * dx + dz * dz + dy * dy);
        /* The blow's reach and arc, as a creature's (combat.h); and, past either, what the person's picture covers (dungeon.h, dungeon_picture_half): a rider is far wider than a
         * walker, and could only be struck in the middle. */
        if (distance > MELEE_REACH || (distance > MELEE_ARC_SKIP && df_cos(df_atan2(dx, dz) - cam->yaw) <= df_cos(MELEE_ARC * DF_TAU / ANGLE_FULL))) {
            float ahead = dx * df_sin(cam->yaw) + dz * df_cos(cam->yaw), aside = dx * df_cos(cam->yaw) - dz * df_sin(cam->yaw);

            if (dy > MELEE_REACH || dy < -MELEE_REACH || ahead <= 0.0f || ahead > MELEE_REACH || aside > dungeon_picture_half(e, cam->x, cam->z) || -aside > dungeon_picture_half(e, cam->x, cam->z)) { continue; }
        }
        /* A class folk or a guard turns on the player instead of dying, and takes the blow as a creature (dungeon_turned). */
        if (people_is_folk(e) || people_is_guard(e)) {
            int foe = street_assault(i);

            if (foe >= 0) { dungeon_turned(foe); street_blood(e); sound_at(SOUND_DEATH,e->x,e->y,e->z); struck++; continue; }
            if (people_is_guard(e)) { continue; }
        }
        street_kill(e);
        struck++;
    }
    return struck;
}

/* A creature of the watch killed: the body is laid, the guard's corpse. */
static void street_died(int kind, Entity *e)
{
    if (street_actor(kind, e)) {
        /* Anyone of the street killed is a killing (8.4): the class folk in sight turn, the street runs, and the watch comes when it was seen. A folk killed is murder when seen (a witness:
         * the original's rule); killing the watch is no legal crime here, and the Brotherhood counted it at the blow (blows.c). */
        int bits = street_killing(e, kind != ENEMY_CITY_WATCH);

        if (kind != ENEMY_CITY_WATCH) { guild_count_crime(GUILD_COUNT_KILL, GUILD_KILL_TOWNSPERSON, game_state()->minutes); }
        /* A murder seen (not a guard of the watch) is talked of (6.2). */
        if (bits && kind != ENEMY_CITY_WATCH) { gfall_overheard_killing(e); }
        if (bits) { guards_summon(1); }
        if (!people_lay_corpse(e)) { e->live = 0; }
        /* The body's things lie on the ground there, a pile the use key opens from the body while it lies there (ground_cover: the street has no corpse usables). */
        {
            df_u32 pile;

            /* The watch has no loot table (class creatures carry their gear): the pile is made empty and the guard's gear made into it. */
            pile = ground_pile(e->x,e->y,e->z,dungeon_loot_list(dungeon_index(e)));
            dungeon_gear_to(dungeon_index(e),pile);
            ground_cover(pile,e);
        }
    } else if (encounter_outdoor_actor(e)) {
        df_u32 pile;
        int index, table, share;

        index = dungeon_index(e);
        table = dungeon_loot_list(index);
        /*
         * The hunter's share (ours, docs/game-additions.md 58) under the open sky: a creature here has no keys and no corpse of its own, so the
         * part goes into the ground pile its things are left in, made for a kind with a part even when it has no loot table (a bear, a rat, a
         * werewolf). The roll is the pile's own seed, as a corpse's is its keys': two of a kind slain in one of its cells (ground.c) share it.
         */
        share = additions_on() && foe_share(kind) >= 0;
        if (table < 0 && !ENEMY_IS_CLASS(kind) && !share) { return; }
        pile = ground_pile(e->x,e->y,e->z,table);
        dungeon_gear_to(index,pile);
        if (share && pile) {
            const ObjectInfo *at = object_at(pile);

            (void)foe_share_to(kind, at->place_key, at->thing_key, pile);
            /* A pile made only for the share, and the roll lost: nothing is kept for it, not an empty row in the objects (a ground pile with nothing is not shown). */
            if (!inventory_rows(pile,-1,0,0)) { object_delete(pile); pile = 0; }
        }
        /* Its corpse lies over its things: the pile is opened from the body while it lies there (ground_cover). */
        ground_cover(pile,e);
    }
}

/* court_remove_creatures: the watch is sent away. */
static void street_dismiss(void)
{
    int i;

    for (i = 0; i < dungeon_count(); i++) {
        Entity *e;

        if (dungeon_kind(i) != ENEMY_CITY_WATCH) { continue; }
        e = dungeon_entity(i);
        if (people_index(e) >= 0) {
            dungeon_release_actor(i);
            people_fell(e);
        } else {
            dungeon_remove(i);
        }
    }
}

static int guards_dungeon(void) { return world_where()->where.kind == WHERE_DUNGEON; }

/*
 * A save's rows (play/people/law.h, StreetRoll): every fighter of the street alive now, the watch's and the class people who turned, with where it stands, its health, whether it
 * still knows where the player is and the count it has left before it gives up. How many.
 */
static int street_capture(StreetRoll *rows, int most)
{
    StreetRoll *row;
    int i, n = 0;

    for (i = 0; i < dungeon_count() && n < most; i++) {
        const Entity *e = dungeon_entity(i);

        if (!e || !street_actor(dungeon_kind(i), e) || !e->live || e->dead || dungeon_health(i) <= 0) { continue; }
        row = &rows[n++];
        row->flags = STREET_BACK_USED | (dungeon_awake(i) ? STREET_BACK_AWAKE : 0);
        row->kind = dungeon_kind(i); row->archive = people_archive(e);
        row->x = e->x; row->y = e->y; row->z = e->z;
        row->health = dungeon_health(i); row->maximum = dungeon_max_health(i);
        /* Within what a save's reader takes (law_valid): a row past it would have the whole save refused. */
        if (row->health > STREET_BACK_HEALTH_MOST) { row->health = STREET_BACK_HEALTH_MOST; }
        if (row->maximum < row->health) { row->maximum = row->health; }
        if (row->maximum > STREET_BACK_HEALTH_MOST) { row->maximum = STREET_BACK_HEALTH_MOST; }
        row->give_up = dungeon_give_up(i);
    }
    return n;
}

/*
 * One of a load's rows made again: a person of its archive put where the fighter stood (on the floor there, looked for as a load's open sky creature's is: its chunk may still be
 * to come, and then the answer is 0 and the law tries again), made the fighter it was by the call that made it the first time (the watch's, or its class's, a rider with its
 * weight and second swing), then given its health, its count and its sleep back.
 */
static int street_restore(const StreetRoll *row)
{
    SpawnSpot spot;
    Camera cam;
    float x, y, z;
    int index, foe;

    if (world_where()->where.kind != WHERE_WORLD || !seam_level()->streamed) { return 0; }
    move_camera(&cam);
    mem_zero(&spot, sizeof(spot));
    spot.x = row->x; spot.y = row->y; spot.z = row->z; spot.outer = ENC_AT_OUTER; spot.climb = ENC_SLOPE_CLIMB;
    spot.radius = FOE_BODY_RADIUS; spot.height = FOE_BODY_HEIGHT_MIN; spot.flags = SPAWN_DRY; spot.allow = wild_walkable;
    if (!spawn_find(&seam_level()->scene, &cam, &spot, &x, &y, &z)) { return 0; }
    index = people_put(&cam, row->archive, row->kind - ENEMY_FIRST_CLASS, x, y, z);
    if (index < 0) { return 0; }
    foe = row->kind == ENEMY_CITY_WATCH ? street_make_watch(index) : street_make_folk(index);
    if (foe < 0) {
        people_fell(people_at(index));
        return 0;
    }
    dungeon_put_back(foe, row->health, row->maximum, (row->flags & STREET_BACK_AWAKE) != 0, row->give_up);
    return 1;
}

void gfall_street_open(void)
{
    mem_zero(g_street_blood, sizeof(g_street_blood));
    mem_zero(g_street_blood_left, sizeof(g_street_blood_left));
    g_watch_recognition = 0.0f;
}

void gfall_street_install(void)
{
    static const GuardWorld world = {
        seam_guards_present, guards_count, street_spawn, street_witnesses,
        guards_dungeon, street_dismiss, street_convert, street_capture, street_restore
    };

    dungeon_set_street(street_hit, street_died);
    dungeon_set_street_ranged(street_ray, street_strike, street_area);
    guards_set_world(&world);
}
