#include "game/dagger/places/people_internal.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/places/wres.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/enemies.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/scene/clock.h"
#include "engine/scene/collide.h"
#include "engine/scene/stream.h"
#include "engine/scene/weather.h"
#include "engine/scene/interact.h"

/* See people.h and docs/entities.md. */

/* The burning stake the street watches (docs/game-additions.md 72): its world point, whether there is one, and the seconds to the next ask. */
static double g_pyre_wx, g_pyre_wz;
static int g_pyre_on;
static float g_pyre_look;

/* A walking cell: 64 world units, 64 to a block's side. */
#define CELL 64.0
/* Daggerfall Unity's: 24 people for every 16 blocks, 1 to 4 of those; ticks a second for who comes and goes. */
#define PER_16_BLOCKS 24
/* A town mood's people_percent of the usual count (docs/game-events.md 7.2): the whole. */
#define PEOPLE_PERCENT_USUAL 100
/*
 * Shelter from the rain (ours, docs/game-additions.md 20, the user's note: "not disappear, but reduce to a half"): while it rains, storms or
 * snows (the weather's kind arrived or arriving), the street's count is this share of what it would be; walkers leave as they always do,
 * out of sight, and fewer come.
 */
#define PEOPLE_SHELTER_PERCENT 50
#define TICK 0.1f
/* No one appears for a camera farther than this outside a town's rectangle. */
#define TOWN_REACH 2500.0
/* Walking speed (1.3 m/s), where a person stands still for a close, still camera (2.5 m), and how still. */
#define WALK_SPEED 52.0f
/* How wide a person stands (entity_blocked, the walker's push): 0.3 m. */
#define PERSON_RADIUS 12.0f
#define IDLE_NEAR 100.0f
#define STILL_SPEED 8.0f
/* The motor's chances (MobilePersonMotor): a random turn, and taking a worse cell anyway. */
#define TURN_CHANCE 0.025f
#define DOWNGRADE_CHANCE 0.20f
/* Seeks with nowhere to go before a person is taken away. */
#define STUCK 4
/* North, south, east, west: a step in world units, and the facing yaw. */
static const int g_step_x[4] = { 0, 0, 1, -1 };
static const int g_step_z[4] = { 1, -1, 0, 0 };
const float pp_dir_yaw[4] = { 0.0f, DF_TAU * 0.5f, DF_TAU * 0.25f, DF_TAU * 0.75f };

/* How far off the line of sight a person can be and still be who the view rests on. */
#define PEOPLE_WIDTH 32.0f

int pp_on;
static struct Scene *g_scene;
Entity pp_ent[PEOPLE_MAX];
Person pp_per[PEOPLE_MAX];
Set pp_set[SETS];
int pp_nset;
static int g_corpse_slot = -1;
/* TEXTURE.380: the human blood splash. */
#define BLOOD_ARCHIVE 380
/* A corpse is put on the floor found from this far above its feet to this far below: a fall's worth. */
#define CORPSE_FLOOR_ABOVE 4.0f
#define CORPSE_FLOOR_BELOW 4096.0f
static int g_pictures;
static float g_tick;
static df_u32 g_seed = 0x6d2b79f5u;
/* The camera last frame, for how fast it moves. */
static float g_last_x;
static float g_last_z;
static int g_have_last;

static float rnd(void)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return (float)(g_seed >> 8) * (1.0f / 16777216.0f);
}

void people_seed(df_u32 seed)
{
    if (seed) { g_seed = seed; }
}

static int pick(int n)
{
    int k;

    k = (int)(rnd() * (float)n);
    return k < 0 ? 0 : (k >= n ? n - 1 : k);
}

static void town_forget(void);

void people_begin(struct Scene *scene)
{
    int i;

    people_end();
    for (i = 0; i < PEOPLE_MAX; i++) {
        mem_zero(&pp_ent[i], sizeof(Entity));
        mem_zero(&pp_per[i], sizeof(Person));
    }
    pp_nset = 0;
    g_pictures = 0;
    g_tick = 0.0f;
    g_have_last = 0;
    g_pyre_on = 0;
    g_pyre_look = 0.0f;
    /* The town's draw and mood are read again: a load or another game may stand in the same town under other events. */
    town_forget();
    g_scene = scene;
    scene->entities = pp_ent;
    scene->nentities = PEOPLE_MAX;
    pp_on = 1;
}

/* Every set's attack records, held once someone of it was called to a fight, given back. */
static void release_attack(void)
{
    int i, k;

    for (i = 0; i < pp_nset; i++) {
        if (!pp_set[i].armed) {
            continue;
        }
        for (k = 0; k < 5; k++) {
            if (pp_set[i].attack[k] >= 0) {
                wres_release(pp_set[i].attack[k]);
            }
        }
        pp_set[i].armed = 0;
    }
}

void people_end(void)
{
    if (pp_on && g_scene) {
        g_scene->entities = 0;
        g_scene->nentities = 0;
    }
    release_attack();
    wres_release(g_corpse_slot);
    g_corpse_slot = -1;
    /* The pictures are the stream's: they go with it (wres_end). */
    pp_on = 0;
    g_scene = 0;
    pp_nset = 0;
}

void people_shift(float dx, float dz)
{
    int i;

    for (i = 0; pp_on && i < PEOPLE_MAX; i++) {
        pp_ent[i].x -= dx;
        pp_ent[i].z -= dz;
    }
    g_last_x -= dx;
    g_last_z -= dz;
}

int people_count(void)
{
    int i;
    int n;

    n = 0;
    for (i = 0; pp_on && i < PEOPLE_MAX; i++) {
        n += pp_ent[i].live;
    }
    return n;
}

int people_pictures(void)
{
    return g_pictures;
}

/*
 * The archive a new person wears, as Daggerfall Unity's billboard picks
 * it: a guard one time in 32, else a man or a woman, one of four outfits
 * of the climate's people (Redguards in the desert and the rainforest,
 * Nords in the mountains, Bretons elsewhere).
 */
static const int g_breton[2][4] = { { 385, 386, 391, 394 }, { 453, 454, 455, 456 } };
static const int g_redguard[2][4] = { { 381, 382, 383, 384 }, { 395, 396, 397, 398 } };
static const int g_nord[2][4] = { { 387, 388, 389, 390 }, { 392, 393, 451, 452 } };
#define GUARD_ARCHIVE 399
/* A walker is a guard one time in PEOPLE_GUARD_ONE_IN (Daggerfall Unity's MobilePersonBillboard, pick(32) == 0), on a day with no mood (docs/game-events.md 7.2). */
#define PEOPLE_GUARD_ONE_IN 32

/*
 * The street's class folk (docs/entities.md, Class folk): a share of the pedestrians are class people (a burglar, a monk, a mage) who walk the streets in peace and turn on the player only when
 * struck (apps/gfall/people/street.c). Neither FALL.EXE nor Daggerfall Unity walks them in the street; their pictures are the class creatures'. A look is two class archives, the odd the
 * woman (432 + the class's texture kind; DFU EnemyBasics), and the classes that wear it; the riders (a creature id the shipped data never spawns, 491..495) are a horse and rider: their five
 * views of walking carry no idle, so the front view stands for it. Every folk archive's walk is records 0..4, idle record 15 (a rider's none).
 */
#define FOLK_PERCENT 20
#define FOLK_RIDER_PERCENT 15
#define FOLK_ARCHIVE_FIRST 475
#define FOLK_ARCHIVE_LAST 495
#define RIDER_ARCHIVE_FIRST 491
/* A town shows FOLK_LOOKS of the FOLK_LOOKS_ALL looks and FOLK_RIDERS of the FOLK_RIDERS_ALL riders, drawn by the town's own number (folk_of_town): its chunks hold the pictures of
 * eight folk archives, as before the armoured looks and the three other riders were added (2026-11-29), and towns differ. */
#define FOLK_LOOKS 3
#define FOLK_LOOKS_ALL 7
#define FOLK_CLASSES_MOST 4
#define FOLK_RIDERS 2
#define FOLK_RIDERS_ALL 5
/* A rider's second swing: records 10..14 of its archive, where another class creature keeps its hurt pose (the rider has none). */
#define RIDER_SECOND_SWING_RECORD 10
/* Ours: how much faster than a walk a person runs from a fight (people_scare). */
#define FLEE_SPEED_FACTOR 1.75f
/* The shift of a town's mixed number (DF_HASH_MIX) into its draw of folk. */
#define FOLK_TOWN_SHIFT 15
/* The bits of the mixed number the looks' stride and the first rider are taken from. */
#define FOLK_STRIDE_SHIFT 8
#define FOLK_RIDER_SHIFT 16
#define FOLK_IDLE_RECORD 15
/*
 * A horse's pace against a walker's, as the player's own: a ride is the walk plus HORSE_SPEED_ADD (play/input/move.h: WALK_ADD + (SPD - 50) + 225; Daggerfall Unity's PlayerSpeedChanger,
 * 150 and 150 + 225), at a neutral Speed of 50 that is (RIDER_WALK + RIDER_HORSE_ADD) / RIDER_WALK, 2.125 times a walker. (The places layer cannot include the game's move.h.)
 */
#define RIDER_WALK 200.0f
#define RIDER_HORSE_ADD 225.0f
#define RIDER_SPEED_FACTOR ((RIDER_WALK + RIDER_HORSE_ADD) / RIDER_WALK)
static const struct { int woman, man, classes, class_of[FOLK_CLASSES_MOST]; } g_folk_look[FOLK_LOOKS_ALL] = {
    { 485, 486, 2, { 0, 4, 0, 0 } },      /* Mage, Healer: robed, with a staff */
    { 483, 484, 4, { 6, 7, 9, 10 } },     /* Bard, Burglar, Acrobat, Thief: hooded, in light clothes */
    { 489, 490, 2, { 2, 5, 0, 0 } },      /* Battlemage, Nightblade: a hood and a cape over light armour */
    /* The armoured looks (texture kinds 45, 47, 49 and 55; class-folk.md): in FALL.EXE the class creatures of dungeons and the wilds alone. */
    { 477, 478, 1, { 3, 0, 0, 0 } },      /* Sorcerer */
    { 479, 480, 2, { 8, 11, 0, 0 } },     /* Rogue, Assassin: leather */
    { 481, 482, 2, { 13, 14, 0, 0 } },    /* Archer, Ranger: chain */
    { 487, 488, 4, { 12, 15, 16, 17 } }   /* Monk, Barbarian, Warrior, Knight: plate */
};
/* The two looks in plate (docs/game-events.md 7.2; the decomp's class-folk.md 1): kind 55, the Monk, Barbarian, Warrior and Knight, and kind 45, the Sorcerer. At war (TownMood.armoured)
 * they are two of the town's three looks, and the armed walkers who are not the watch wear them or ride. */
#define FOLK_LOOK_PLATE 6
#define FOLK_LOOK_SORCERER 3
/* The riders (491..495: a woman, a man, a woman, a man, a woman), warriors when they turn. */
static const int g_rider_archive[FOLK_RIDERS_ALL] = { 491, 492, 493, 494, 495 };
/* The draw of the town the camera is near, for the people made on its streets: the looks' and the riders' places in the tables above. */
static int g_town_look[FOLK_LOOKS] = { 0, 1, 2 };
static int g_town_rider[FOLK_RIDERS] = { 0, 1 };
/* The corner of the town that draw is of (pp_town_near asks the map only when it changes, when the towns' mood moved: wild_mood_serial, or when a place opens: people_begin, since a load
 * or another game may stand in the same town under other events). */
static double g_town_corner_x, g_town_corner_z;
static int g_town_corner_known;
static void town_forget(void) { g_town_corner_known = 0; }
static unsigned g_town_mood_serial;
/* The mood of that town (docs/game-events.md 7.1): zero on an ordinary day. */
static TownMood g_mood;

/* A town's own looks and riders: no look twice (7 is prime, so any stride below it visits each once), the riders two that follow each other in the table (a woman and a man, or the
 * last and the first, two women). Town 0 is the first three looks and the first two riders. armoured (a war's mood, 7.2): the two looks in plate, then the first of the town's own that is
 * neither, so its chunks hold the same number of pictures as on any day. */
static void folk_of_town(unsigned town, int armoured, int look[FOLK_LOOKS], int rider[FOLK_RIDERS])
{
    unsigned h;
    int k, own[FOLK_LOOKS];

    h = town * DF_HASH_MIX;
    h ^= h >> FOLK_TOWN_SHIFT;
    for (k = 0; k < FOLK_LOOKS; k++) { own[k] = look[k] = town ? (int)((h + (unsigned)k * (1u + (h >> FOLK_STRIDE_SHIFT) % (FOLK_LOOKS_ALL - 1))) % FOLK_LOOKS_ALL) : k; }
    for (k = 0; k < FOLK_RIDERS; k++) { rider[k] = town ? (int)(((h >> FOLK_RIDER_SHIFT) + (unsigned)k) % FOLK_RIDERS_ALL) : k; }
    if (armoured) {
        look[0] = FOLK_LOOK_PLATE; look[1] = FOLK_LOOK_SORCERER;
        for (k = 0; k < FOLK_LOOKS && (own[k] == FOLK_LOOK_PLATE || own[k] == FOLK_LOOK_SORCERER); k++) { }
        look[2] = own[k < FOLK_LOOKS ? k : 0];
    }
}

/* A town's mood by its number (PEOPLE_TOWN): zero for town 0. */
static void mood_of_town(unsigned town, TownMood *mood)
{
    if (!town) { mem_zero(mood, sizeof(*mood)); return; }
    wild_mood(PEOPLE_TOWN_REGION(town), PEOPLE_TOWN_INDEX(town), mood);
}
/* The warrior (CLASS16.CFG): FALL.EXE's rider, creature 147, is class 16 (func_00078566.c 57..60). */
#define RIDER_CLASS 16

/* The climate's people: a man's four outfits, then a woman's. */
static const int (*people_of(int climate))[4]
{
    if (climate == CLIMATE_DESERT || climate == CLIMATE_DESERT2 || climate == CLIMATE_RAINFOREST) {
        return g_redguard;
    }
    if (climate == CLIMATE_MOUNTAIN) {
        return g_nord;
    }
    return g_breton;
}

static int archive_is_folk(int archive) { return archive >= FOLK_ARCHIVE_FIRST && archive <= FOLK_ARCHIVE_LAST; }
int pp_rider(int archive) { return archive >= RIDER_ARCHIVE_FIRST && archive <= FOLK_ARCHIVE_LAST; }

/* The class a folk archive turns into when struck: a look's classes at random, a rider's the warrior; -1 for a citizen's or a guard's archive. */
static int folk_class_of(int archive)
{
    int l;

    if (pp_rider(archive)) { return RIDER_CLASS; }
    for (l = 0; l < FOLK_LOOKS_ALL; l++) {
        if (archive == g_folk_look[l].woman || archive == g_folk_look[l].man) {
            return g_folk_look[l].class_of[pick(g_folk_look[l].classes)];
        }
    }
    return -1;
}

/* The town's class folk archives in a fixed order: each of its looks' woman and man, then its riders (FOLK_ARCHIVES in all). */
#define FOLK_ARCHIVES (FOLK_LOOKS * 2 + FOLK_RIDERS)
static int folk_archive_at(const int look[FOLK_LOOKS], const int rider[FOLK_RIDERS], int a)
{
    return a < FOLK_LOOKS * 2 ? (a & 1 ? g_folk_look[look[a / 2]].man : g_folk_look[look[a / 2]].woman) : g_rider_archive[rider[a - FOLK_LOOKS * 2]];
}

/* 1 for an archive of a woman's outfit, in any climate's list; of a class folk's, the odd one. */
int pp_woman(int archive)
{
    if (archive_is_folk(archive)) {
        return archive & 1;
    }
    static const int climates[3] = { CLIMATE_DESERT, CLIMATE_MOUNTAIN, CLIMATE_WOODLANDS };
    int c;
    int outfit;

    for (c = 0; c < 3; c++) {
        for (outfit = 0; outfit < 4; outfit++) {
            if (people_of(climates[c])[1][outfit] == archive) {
                return 1;
            }
        }
    }
    return 0;
}

static int choose_archive(int climate)
{
    int woman;
    int outfit;

    /*
     * A mood with armed walkers (docs/game-events.md 7.2): armed_percent in 100 are armed, the watch watch_of_armed in 100 of them, else a rider or one of the looks in plate; the rest
     * are townspeople only, the class folk's usual share being among the armed while the mood holds.
     */
    if (g_mood.armed_percent) {
        if (pick(100) < g_mood.armed_percent) {
            if (pick(100) < g_mood.watch_of_armed) { return GUARD_ARCHIVE; }
            if (pick(100) < FOLK_RIDER_PERCENT) { return g_rider_archive[g_town_rider[pick(FOLK_RIDERS)]]; }
            woman = g_mood.armoured ? (pick(2) ? FOLK_LOOK_PLATE : FOLK_LOOK_SORCERER) : g_town_look[pick(FOLK_LOOKS)];
            return pick(2) ? g_folk_look[woman].woman : g_folk_look[woman].man;
        }
        woman = pick(2);
        outfit = pick(4);
        return people_of(climate)[woman][outfit];
    }
    if (pick(PEOPLE_GUARD_ONE_IN) == 0) {
        return GUARD_ARCHIVE;
    }
    if (pick(100) < FOLK_PERCENT) {
        if (pick(100) < FOLK_RIDER_PERCENT) { return g_rider_archive[g_town_rider[pick(FOLK_RIDERS)]]; }
        woman = g_town_look[pick(FOLK_LOOKS)];
        return pick(2) ? g_folk_look[woman].woman : g_folk_look[woman].man;
    }
    woman = pick(2);
    outfit = pick(4);
    return people_of(climate)[woman][outfit];
}

/* Record k (0..5) of a set: walking 0 to 4, then idle (the guard's 15, everyone else's 5). */
static int set_record(int archive, int k)
{
    if (k < 5) { return k; }
    if (pp_rider(archive)) { return 0; }
    return archive == GUARD_ARCHIVE || archive_is_folk(archive) ? FOLK_IDLE_RECORD : 5;
}

int people_slots(int climate, unsigned town, df_u16 *out, int cap)
{
    const int (*folk)[4];
    int n;
    int a;
    int k;
    int look[FOLK_LOOKS], rider[FOLK_RIDERS];
    TownMood mood;

    /* The chunk's own town's draw, whatever town the camera is near, under the town's mood as the chunk is built (a war's looks in plate). */
    mood_of_town(town, &mood);
    folk_of_town(town, mood.armoured, look, rider);
    folk = people_of(climate);
    n = 0;
    for (a = 0; a < 9; a++) {
        int archive;

        archive = a < 8 ? folk[a / 4][a % 4] : GUARD_ARCHIVE;
        for (k = 0; k < SET_PICTURES; k++) {
            int slot;

            slot = wres_slot(archive, set_record(archive, k), WRES_SPRITE);
            if (slot >= 0 && n < cap) {
                out[n++] = (df_u16)slot;
            }
        }
    }
    /* The class folk's looks and the riders. */
    for (a = 0; a < FOLK_ARCHIVES; a++) {
        int archive;

        archive = folk_archive_at(look, rider, a);
        for (k = 0; k < SET_PICTURES; k++) {
            int slot;

            slot = wres_slot(archive, set_record(archive, k), WRES_SPRITE);
            if (slot >= 0 && n < cap) {
                out[n++] = (df_u16)slot;
            }
        }
    }
    return n;
}

int people_settle(int type)
{
    return type == WORLDMAP_TOWN_CITY || type == WORLDMAP_TOWN_HAMLET || type == WORLDMAP_TOWN_VILLAGE;
}

/* The set of an archive's pictures, registered and held the first time it is asked. */
static int set_of(int archive)
{
    Set *s;
    int i;

    for (i = 0; i < pp_nset; i++) {
        if (pp_set[i].archive == archive) {
            return i;
        }
    }
    if (pp_nset >= SETS) {
        return -1;
    }
    s = &pp_set[pp_nset];
    s->archive = archive;
    s->next = 0;
    s->ready = 0;
    s->armed = 0;
    for (i = 0; i < SET_PICTURES; i++) {
        s->slot[i] = wres_slot(archive, set_record(archive, i), WRES_SPRITE);
        wres_hold(s->slot[i]);
    }
    return pp_nset++;
}

/*
 * One part of a picture of a set not ready yet read (wres_load: its
 * pixels, or its chain); 1 when it did one. A set is ready once all six
 * are done. A town's block chunks read them first, under the stream's
 * budget (wild.c's hold_people), so here they are mostly ready already.
 */
static int load_one(void)
{
    int i;

    for (i = 0; i < pp_nset; i++) {
        Set *s;

        s = &pp_set[i];
        while (s->next < SET_PICTURES) {
            if (wres_load(s->slot[s->next])) {
                return 1;
            }
            if (wres_image(s->slot[s->next])) {
                g_pictures++;
            }
            s->next++;
        }
        s->ready = 1;
    }
    return 0;
}

static int size_of(int slot, df_u16 *w, df_u16 *h)
{
    const Image *img;
    int pw;
    int ph;

    img = wres_image(slot);
    if (!img) {
        return 0;
    }
    pw = texture_extent(img->width, img->xscale);
    ph = texture_extent(img->height, img->yscale);
    *w = (df_u16)pw;
    *h = (df_u16)ph;
    return pw > 0 && ph > 0;
}

/* The centre of the cell of world point (wx, wz), on the grid of a town whose corner is (x0, z0). */
static void cell_centre(double x0, double z0, double wx, double wz, double *cx, double *cz)
{
    double fx;
    double fz;

    fx = (wx - x0) / CELL;
    fz = (wz - z0) / CELL;
    *cx = x0 + ((double)(int)fx + 0.5) * CELL;
    *cz = z0 + ((double)(int)fz + 0.5) * CELL;
}

/* 1 when another person stands on, or walks to, the cell at (cx, cz). */
static int taken(int self, double cx, double cz)
{
    int i;

    for (i = 0; i < PEOPLE_MAX; i++) {
        const Person *p;

        if (i == self || !pp_ent[i].live) {
            continue;
        }
        p = &pp_per[i];
        if ((p->cx == cx && p->cz == cz) || (p->tx == cx && p->tz == cz)) {
            return 1;
        }
    }
    return 0;
}

/* The camera may see this point appear or go: farther than PEOPLE_POP, or behind it. */
static int out_of_sight(const Camera *cam, float x, float z)
{
    float dx;
    float dz;

    dx = x - cam->x;
    dz = z - cam->z;
    if (dx * dx + dz * dz > PEOPLE_POP * PEOPLE_POP) {
        return 1;
    }
    return dx * df_sin(cam->yaw) + dz * df_cos(cam->yaw) < 0.0f;
}

static void set_target(int i, int dir)
{
    Person *p;

    p = &pp_per[i];
    p->dir = dir;
    p->tx = p->cx + (double)g_step_x[dir] * CELL;
    p->tz = p->cz + (double)g_step_z[dir] * CELL;
    p->state = MOVE;
    p->seeks = 0;
    pp_ent[i].yaw = pp_dir_yaw[dir];
    pp_ent[i].moving = 1;
}

/*
 * The next cell, as MobilePersonMotor seeks it: straight on when that
 * cell is as good as this one; else, most of the time, the best of the
 * others; now and then a random turn. Nowhere to go counts a seek.
 */
static void seek(int i)
{
    Person *p;
    int w[4];
    int here;
    int ahead;
    int d;

    p = &pp_per[i];
    p->seeks++;
    for (d = 0; d < 4; d++) {
        double nx;
        double nz;

        nx = p->cx + (double)g_step_x[d] * CELL;
        nz = p->cz + (double)g_step_z[d] * CELL;
        w[d] = taken(i, nx, nz) ? 0 : wild_nav(nx, nz);
    }
    if (p->flee > 0.0f) {
        /* Running from a fight: the walkable cell farthest from it, straight on when that is as far as any. */
        double farthest = -1.0;
        int best = -1;

        for (d = 0; d < 4; d++) {
            double nx, nz, away;

            if (w[d] <= 0) { continue; }
            nx = p->cx + (double)g_step_x[d] * CELL - p->flee_x;
            nz = p->cz + (double)g_step_z[d] * CELL - p->flee_z;
            away = nx * nx + nz * nz;
            if (away > farthest || (away == farthest && d == p->dir)) { farthest = away; best = d; }
        }
        if (best >= 0) { set_target(i, best); }
        return;
    }
    if (g_pyre_on && p->drawn == 1 && !p->watched) {
        /* Going to watch the burning (docs/game-additions.md 72): the walkable cell nearest the stake, or on as ever when none is nearer. */
        double nearest = (p->cx - g_pyre_wx) * (p->cx - g_pyre_wx) + (p->cz - g_pyre_wz) * (p->cz - g_pyre_wz);
        int best = -1;

        for (d = 0; d < 4; d++) {
            double nx, nz, to;

            if (w[d] <= 0) { continue; }
            nx = p->cx + (double)g_step_x[d] * CELL - g_pyre_wx;
            nz = p->cz + (double)g_step_z[d] * CELL - g_pyre_wz;
            to = nx * nx + nz * nz;
            if (to < nearest) { nearest = to; best = d; }
        }
        if (best >= 0) { set_target(i, best); return; }
        p->drawn = -1;
    }
    here = wild_nav(p->cx, p->cz);
    ahead = w[p->dir];
    if (rnd() < TURN_CHANCE) {
        ahead = 0;
    }
    if (ahead == 0) {
        d = pick(4);
        if (w[d] > 0) {
            set_target(i, d);
        }
        return;
    }
    if (ahead < here && rnd() > DOWNGRADE_CHANCE) {
        int best;
        int k;
        int start;

        best = p->dir;
        start = pick(4);
        for (k = 0; k < 4; k++) {
            d = (start + k) & 3;
            if (w[d] > w[best]) {
                best = d;
            }
        }
        set_target(i, best);
        return;
    }
    set_target(i, p->dir);
}

/* A step toward the target; there, it seeks the next. */
static void walk(int i, float secs)
{
    Person *p;
    Entity *e;
    float tx;
    float tz;
    float dx;
    float dz;
    float d;
    float step;

    p = &pp_per[i];
    e = &pp_ent[i];
    stream_local(p->tx, p->tz, &tx, &tz);
    dx = tx - e->x;
    dz = tz - e->z;
    d = df_sqrt(dx * dx + dz * dz);
    step = WALK_SPEED * secs * (pp_rider(pp_set[p->set].archive) ? RIDER_SPEED_FACTOR : 1.0f) * (p->flee > 0.0f ? FLEE_SPEED_FACTOR : 1.0f);
    if (d <= step || d < 0.5f) {
        e->x = tx;
        e->z = tz;
        p->cx = p->tx;
        p->cz = p->tz;
        p->state = SEEK;
        return;
    }
    /* The walker's body, or another person, in the way: wait for it to pass (entity_blocked). */
    if (entity_blocked(g_scene, e, e->x + dx / d * step, e->z + dz / d * step)) {
        return;
    }
    e->x += dx / d * step;
    e->z += dz / d * step;
}

/* Walking in five views, and one idle picture facing the viewer. */
static int dress(Entity *e, const Set *set)
{
    EntityPose walk = {0}, idle = {0};
    int k;

    for (k = 0; k < ENTITY_VIEWS; k++) {
        walk.slot[k] = (df_u16)set->slot[k];
        idle.slot[k] = SLOT_NONE;
        if (!size_of(set->slot[k], &walk.w[k], &walk.h[k])) {
            return 0;
        }
    }
    idle.slot[0] = (df_u16)set->slot[5];
    if (!size_of(set->slot[5], &idle.w[0], &idle.h[0])) {
        return 0;
    }
    walk.rate = 4;
    idle.rate = 1;
    e->pose[ENTITY_WALK] = walk;
    e->pose[ENTITY_IDLE] = idle;
    return 1;
}

/* Pictures on, health set: a citizen's 1, a guard's not rolled yet. */
static int embody(int slot, int set, float lx, float lz, double cx, double cz)
{
    Entity *e = &pp_ent[slot];
    Person *p = &pp_per[slot];

    entity_init(e);
    mem_zero(p, sizeof(Person));
    if (!dress(e, &pp_set[set])) {
        return 0;
    }
    e->x = lx;
    e->z = lz;
    e->y = wild_ground(cx, cz);
    e->phase = (df_u8)pick(256);
    e->moving = 1;
    e->live = 1;
    /* About a person's shoulders, as DFU's capsule: the walker and the others stop at them. */
    e->radius = PERSON_RADIUS;
    p->set = set;
    p->cx = p->tx = cx;
    p->cz = p->tz = cz;
    p->dir = pick(4);
    e->yaw = pp_dir_yaw[p->dir];
    p->state = SEEK;
    p->health = pp_set[set].archive == GUARD_ARCHIVE ? -1 : PEOPLE_CITIZEN_HP;
    p->cls = archive_is_folk(pp_set[set].archive) ? folk_class_of(pp_set[set].archive) + 1 : 0;
    return 1;
}

/*
 * A new person on a free walking cell round the camera, out of its
 * sight; anywhere round it when the frame is not up yet (people_fill).
 * 1 when one came.
 */
static int spawn(const Camera *cam, double x0, double z0, int climate, int anywhere)
{
    double cwx;
    double cwz;
    int slot;
    int attempt;
    int set;

    /* A vanishing guard's slot stays reserved until combat drops its reference. */
    for (slot = 0; slot < PEOPLE_MAX && (pp_ent[slot].live || pp_per[slot].held); slot++) {
    }
    if (slot == PEOPLE_MAX) {
        return 0;
    }
    /* Its clothes: their pictures read first, a few frames, before anyone wears them. */
    {
        int archive = choose_archive(climate);

        set = set_of(archive);
        /* An armed look of a war whose pictures are not read yet (a chunk built before the war holds the town's old looks): the watch meanwhile, whose pictures every town holds (7.2). */
        if (g_mood.armed_percent && archive_is_folk(archive) && (set < 0 || !pp_set[set].ready)) { set = set_of(GUARD_ARCHIVE); }
    }
    if (set < 0 || !pp_set[set].ready) {
        return 0;
    }
    stream_world(cam->x, cam->z, &cwx, &cwz);
    for (attempt = 0; attempt < 10; attempt++) {
        double wx;
        double wz;
        double cx;
        double cz;
        float lx;
        float lz;

        wx = cwx + (double)((rnd() * 2.0f - 1.0f) * PEOPLE_SPAWN);
        wz = cwz + (double)((rnd() * 2.0f - 1.0f) * PEOPLE_SPAWN);
        cell_centre(x0, z0, wx, wz, &cx, &cz);
        stream_local(cx, cz, &lx, &lz);
        /* Within PEOPLE_RECYCLE too: the square's corners reach past it, and one there went the next frame. */
        if ((lx - cam->x) * (lx - cam->x) + (lz - cam->z) * (lz - cam->z) > PEOPLE_RECYCLE * PEOPLE_RECYCLE
            || wild_nav(cx, cz) == 0 || taken(-1, cx, cz) || (!anywhere && !out_of_sight(cam, lx, lz))) {
            continue;
        }
        return embody(slot, set, lx, lz, cx, cz);
    }
    return 0;
}

/*
 * A settlement near, and the engine letting walkers come: a city, a
 * hamlet or a village, not a farm, a temple, a tavern, a graveyard or
 * a dungeon's entrance (docs/entities.md). Its corner, its population
 * and its climate; *day 1 from 6:00 to 18:00.
 */
int pp_town_near(const Camera *cam, double *x0, double *z0, int *most, int *climate, int *day)
{
    double cwx;
    double cwz;
    double x1;
    double z1;
    int blocks;
    int type;
    int hour;
    int minute;

    clock_hm(&hour, &minute);
    *day = hour >= 6 && hour < 18;
    stream_world(cam->x, cam->z, &cwx, &cwz);
    if (!wild_town(cwx, cwz, x0, z0, &x1, &z1, &blocks, climate, &type)
        || !people_settle(type) || !entity_population()
        || !(cwx > *x0 - TOWN_REACH && cwx < x1 + TOWN_REACH && cwz > *z0 - TOWN_REACH && cwz < z1 + TOWN_REACH)) {
        return 0;
    }
    /* The town's own folk, asked of the map only when the town changes (its corner tells it). */
    {
        double ox, oz;
        int region, index;

        if (!g_town_corner_known || g_town_corner_x != *x0 || g_town_corner_z != *z0 || g_town_mood_serial != wild_mood_serial()) {
            unsigned town;

            g_town_corner_known = 1; g_town_corner_x = *x0; g_town_corner_z = *z0; g_town_mood_serial = wild_mood_serial();
            town = wild_location_at((*x0 + x1) * 0.5, (*z0 + z1) * 0.5, &region, &index, &ox, &oz) ? PEOPLE_TOWN(region, index) : 0;
            mood_of_town(town, &g_mood);
            folk_of_town(town, g_mood.armoured, g_town_look, g_town_rider);
        }
    }
    /* Daggerfall Unity's: 24 for every 16 blocks, 1 to 4 sixteens. */
    *most = blocks / 16;
    *most = (*most < 1 ? 1 : (*most > 4 ? 4 : *most)) * PER_16_BLOCKS;
    /* The mood's share of it (7.2): past the usual only on a festive day. Walkers are not taken away when it falls: they leave as they always do, out of sight, and fewer come. */
    if (g_mood.people_percent) {
        int percent = g_mood.people_percent > PEOPLE_PERCENT_USUAL && !g_mood.festive ? PEOPLE_PERCENT_USUAL : g_mood.people_percent;

        *most = *most * percent / PEOPLE_PERCENT_USUAL;
    }
    {
        Weather w;

        weather_state(&w);
        if (people_sheltering(w.kind)) { *most = *most * PEOPLE_SHELTER_PERCENT / PEOPLE_PERCENT_USUAL; }
    }
    *most = *most > PEOPLE_MAX ? PEOPLE_MAX : *most;
    return 1;
}

int people_sheltering(int weather)
{
    return weather == WEATHER_RAIN || weather == WEATHER_THUNDER || weather == WEATHER_SNOW;
}

void people_fill(const Camera *cam)
{
    double x0, z0;
    int most;
    int climate;
    int day;
    int a;
    int k;

    if (!pp_on || !cam || !pp_town_near(cam, &x0, &z0, &most, &climate, &day) || !day) {
        return;
    }
    /* Every outfit of the climate's people and the guard's, read now (the chunks read most already). */
    for (a = 0; a < 9; a++) {
        set_of(a < 8 ? people_of(climate)[a / 4][a % 4] : GUARD_ARCHIVE);
    }
    for (a = 0; a < FOLK_ARCHIVES; a++) {
        set_of(folk_archive_at(g_town_look, g_town_rider, a));
    }
    while (load_one()) {
    }
    /* The town's people, round the camera, in sight too: nothing was seen yet. */
    for (k = 0; k < most * 8 && people_count() < most; k++) {
        spawn(cam, x0, z0, climate, 1);
    }
}

void pp_watch_end(int i)
{
    Person *p;

    if (i < 0 || i >= PEOPLE_MAX || pp_per[i].state != WATCH) { return; }
    p = &pp_per[i];
    p->watch = 0.0f;
    pp_ent[i].hold = 0;
    p->state = p->tx != p->cx || p->tz != p->cz ? MOVE : SEEK;
    pp_ent[i].moving = 1;
    pp_ent[i].yaw = pp_dir_yaw[p->dir];
}

int people_watches(int i) { return pp_on && i >= 0 && i < PEOPLE_MAX && pp_living(i) && pp_per[i].state == WATCH; }

int people_watching(void)
{
    int i, n = 0;

    for (i = 0; i < PEOPLE_MAX; i++) { n += people_watches(i); }
    return n;
}

/*
 * A walker near the stake: whether it goes to watch is chosen once as it comes within PYRE_DRAW_FAR (seek then leads it there); within PYRE_DRAW
 * it stops, not too close, while there is room in the crowd. 1 when it stopped.
 */
static int watch_pyre(int i, float px, float pz, int *watchers)
{
    Person *p = &pp_per[i];
    Entity *e = &pp_ent[i];
    double wdx = p->cx - g_pyre_wx, wdz = p->cz - g_pyre_wz;
    float dx = px - e->x, dz = pz - e->z, d2 = dx * dx + dz * dz;

    if (p->watched || p->talk || p->hostile || p->corpse || p->flee > 0.0f || pp_rider(pp_set[p->set].archive) || pp_set[p->set].archive == GUARD_ARCHIVE) { return 0; }
    if (!p->drawn && wdx * wdx + wdz * wdz < PYRE_DRAW_FAR * PYRE_DRAW_FAR) { p->drawn = pick(PYRE_WATCH_IN) < PYRE_WATCH_PERCENT ? 1 : -1; }
    if (p->drawn != 1 || d2 >= PYRE_DRAW * PYRE_DRAW) { return 0; }
    p->watched = 1;
    if (d2 <= PYRE_STAND_LEAST * PYRE_STAND_LEAST || *watchers >= PYRE_WATCHERS_MOST) { return 0; }
    p->state = WATCH;
    p->watch = PYRE_WATCH_SECONDS;
    e->yaw = df_atan2(dx, dz);
    e->moving = 1;
    e->hold = 1;
    e->frame = TALK_FRAME;
    (*watchers)++;
    return 1;
}

void people_update(const Camera *cam, float secs)
{
    double x0, z0;
    int most;
    int climate;
    int in_town;
    int day;
    int still;
    int i;
    int watchers = 0;
    float pyre_x = 0.0f, pyre_z = 0.0f;

    if (!pp_on || !cam) {
        return;
    }
    in_town = pp_town_near(cam, &x0, &z0, &most, &climate, &day);
    /* The burning stake near the camera, asked of the stream now and then; its place in the scene's frame every update, which the origin's moves shift. */
    g_pyre_look -= secs;
    if (g_pyre_look <= 0.0f) {
        double cwx, cwz;

        g_pyre_look = PYRE_LOOK_SECONDS;
        stream_world(cam->x, cam->z, &cwx, &cwz);
        g_pyre_on = in_town && wild_pyre_near(cwx, cwz, PYRE_FIND, &g_pyre_wx, &g_pyre_wz);
    }
    if (g_pyre_on) {
        stream_local(g_pyre_wx, g_pyre_wz, &pyre_x, &pyre_z);
        watchers = people_watching();
    }
    /* Still: the camera has hardly moved since the last frame. */
    still = 0;
    if (g_have_last && secs > 0.0f) {
        float dx;
        float dz;

        dx = cam->x - g_last_x;
        dz = cam->z - g_last_z;
        still = dx * dx + dz * dz < STILL_SPEED * STILL_SPEED * secs * secs;
    }
    g_last_x = cam->x;
    g_last_z = cam->z;
    g_have_last = 1;
    /*
     * Out of town and everyone gone: the clothes are let go, so the
     * stream's RAM cap (wres_trim) may free their pictures; the next town
     * asks for its own.
     */
    if (!in_town && pp_nset > 0 && people_count() == 0) {
        int s;
        int k;

        for (s = 0; s < pp_nset; s++) {
            for (k = 0; k < SET_PICTURES; k++) {
                wres_release(pp_set[s].slot[k]);
            }
        }
        release_attack();
        pp_nset = 0;
    }
    /* A picture of the clothes asked for, one a frame. */
    load_one();
    /* Who comes, ten times a second: one at most a tick, up to the town's population. */
    g_tick += secs;
    if (g_tick >= TICK) {
        g_tick = 0.0f;
        if (in_town && day && people_count() < most) {
            spawn(cam, x0, z0, climate, 0);
        }
    }
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e;
        Person *p;
        float dx;
        float dz;
        float d2;

        e = &pp_ent[i];
        p = &pp_per[i];
        if (!e->live) {
            continue;
        }
        dx = e->x - cam->x;
        dz = e->z - cam->z;
        d2 = dx * dx + dz * dz;
        if (p->effect) {
            continue;
        }
        /* A body the player is standing over stays. Far and out of sight, it goes with the street. */
        if (e->dead) {
            if (d2 > PEOPLE_RECYCLE * PEOPLE_RECYCLE && out_of_sight(cam, e->x, e->z)) {
                e->live = 0;
            }
            continue;
        }
        /*
         * Taken away far off, at dusk, out of the town, or stuck; never in sight.
         * One the game holds (a guard of the watch in pursuit, a folk turned
         * fighter) is not the street's to send home: only far off. At night
         * the watch used to vanish the moment the player's back was turned,
         * a guard made behind the player at once, so no crime after dusk was
         * ever answered.
         */
        if ((d2 > PEOPLE_RECYCLE * PEOPLE_RECYCLE || (!p->held && (!day || !in_town || p->seeks > STUCK)))
            && out_of_sight(cam, e->x, e->z)) {
            /* Recycled: its talk ends, the other walks on (4.4). */
            pp_talk_end(i);
            e->live = 0;
            continue;
        }
        if (p->held) {
            continue;
        }
        /* Watching the pyre: turned to it until the time is up, the fire out, or a scare. */
        if (p->state == WATCH) {
            p->watch -= secs;
            if (!g_pyre_on || p->flee > 0.0f || p->watch <= 0.0f) { pp_watch_end(i); }
            else { e->yaw = df_atan2(pyre_x - e->x, pyre_z - e->z); continue; }
        }
        /* Talking: standing where they met, turned to each other, the walk frame held; the close camera does not stop them. The camera far off ends it unseen, as does a partner gone. */
        if (p->state == TALK) {
            if (d2 > TALK_DROP_RANGE * TALK_DROP_RANGE || people_talking(p->talk - 1) != i) { pp_talk_end(i); }
            if (p->state == TALK) { continue; }
        }
        if (p->flee > 0.0f) { p->flee -= secs; }
        /* A close, still camera: they stop and face it. */
        /* A rider never stops (it has no idle picture: the horse would gallop in place), nor does anyone running from a fight. */
        if (still && d2 < IDLE_NEAR * IDLE_NEAR && !pp_rider(pp_set[p->set].archive) && p->flee <= 0.0f) {
            if (p->state != IDLE) {
                p->state = IDLE;
            }
            e->moving = 0;
            e->yaw = df_atan2(cam->x - e->x, cam->z - e->z);
            continue;
        }
        if (p->state == IDLE) {
            p->state = p->tx != p->cx || p->tz != p->cz ? MOVE : SEEK;
            e->moving = 1;
            e->yaw = pp_dir_yaw[p->dir];
        }
        if (g_pyre_on && (p->state == SEEK || p->state == MOVE) && watch_pyre(i, pyre_x, pyre_z, &watchers)) {
            continue;
        }
        if (p->state == SEEK) {
            seek(i);
        }
        if (p->state == MOVE) {
            walk(i, secs);
        }
    }
}

static int slot_of(const Entity *e)
{
    if (!pp_on || !e || e < pp_ent || e >= pp_ent + PEOPLE_MAX) {
        return -1;
    }
    return (int)(e - pp_ent);
}

int pp_living(int i)
{
    return i >= 0 && i < PEOPLE_MAX && pp_ent[i].live && !pp_ent[i].dead;
}

int people_scare(float x, float z, float radius, float seconds)
{
    double wx, wz;
    int i, n = 0;

    if (!pp_on) { return 0; }
    stream_world(x, z, &wx, &wz);
    for (i = 0; i < PEOPLE_MAX; i++) {
        Person *p = &pp_per[i];
        float dx, dz;

        /* The watch stands its ground, and so does whoever is held, hostile, dead or no person at all. */
        if (!pp_living(i) || p->held || p->hostile || p->corpse || p->effect || pp_set[p->set].archive == GUARD_ARCHIVE) { continue; }
        dx = pp_ent[i].x - x; dz = pp_ent[i].z - z;
        if (dx * dx + dz * dz > radius * radius) { continue; }
        /* A talk broken off: both run, or the other walks on (4.4). */
        pp_talk_end(i);
        p->flee = seconds; p->flee_x = wx; p->flee_z = wz;
        if (p->state == IDLE) { p->state = p->tx != p->cx || p->tz != p->cz ? MOVE : SEEK; pp_ent[i].moving = 1; }
        n++;
    }
    return n;
}

int people_fleeing(const Entity *e)
{
    int i = people_index(e);

    return i >= 0 && pp_per[i].flee > 0.0f;
}

Entity *people_at(int index)
{
    if (!pp_on || index < 0 || index >= PEOPLE_MAX) {
        return 0;
    }
    return &pp_ent[index];
}

int people_index(const Entity *e)
{
    return slot_of(e);
}

int people_is_guard(const Entity *e)
{
    int i;

    i = slot_of(e);
    return pp_living(i) && !pp_per[i].effect && !pp_per[i].corpse && pp_set[pp_per[i].set].archive == GUARD_ARCHIVE;
}

int people_is_citizen(const Entity *e)
{
    int i;

    i = slot_of(e);
    return pp_living(i) && !pp_per[i].effect && !pp_per[i].corpse && pp_set[pp_per[i].set].archive != GUARD_ARCHIVE;
}

int people_health(const Entity *e)
{
    int i;

    i = slot_of(e);
    if (i < 0) {
        return 0;
    }
    return pp_per[i].health;
}

void people_set_health(Entity *e, int health)
{
    int i;

    i = slot_of(e);
    if (i >= 0) {
        pp_per[i].health = health;
    }
}

int people_hostile(const Entity *e)
{
    int i;

    i = slot_of(e);
    return pp_living(i) && pp_per[i].hostile;
}

void people_set_hostile(Entity *e, int on)
{
    int i;

    i = slot_of(e);
    if (pp_living(i) && !pp_per[i].effect) {
        if (on) { pp_talk_end(i); }
        pp_per[i].hostile = on ? 1 : 0;
    }
}

void people_unhold(Entity *e)
{
    int i;

    i = slot_of(e);
    if (pp_living(i) && !pp_per[i].corpse) {
        pp_per[i].held = 0;
    }
}

void people_fell(Entity *e)
{
    int i;

    i = slot_of(e);
    if (i < 0) {
        return;
    }
    pp_talk_end(i);
    pp_ent[i].dead = 1;
    pp_ent[i].radius = 0.0f;
    pp_ent[i].live = 0;
    pp_per[i].held = 0;
    pp_per[i].hostile = 0;
}

int people_lay_corpse(Entity *e)
{
    int body_archive, body_record;
    Person *p;
    int i;
    int slot;
    float fy;

    i = slot_of(e);
    /* Its talk ends first: the corpse holds its own frame. */
    if (i >= 0) { pp_talk_end(i); }
    if (i < 0 || !e->live || pp_per[i].effect || (pp_set[pp_per[i].set].archive != GUARD_ARCHIVE && pp_per[i].cls <= 0)) {
        return 0;
    }
    if (g_corpse_slot < 0) {
        foe_corpse(ENEMY_CITY_WATCH, &body_archive, &body_record);
        slot = wres_slot(body_archive, body_record, WRES_SPRITE);
        if (!wres_acquire(slot)) {
            wres_release(slot);
            return 0;
        }
        g_corpse_slot = slot;
    }
    if (!size_of(g_corpse_slot, &e->pose[ENTITY_DEAD].w[0], &e->pose[ENTITY_DEAD].h[0])) {
        return 0;
    }
    e->pose[ENTITY_DEAD].slot[0] = (df_u16)g_corpse_slot;
    e->pose[ENTITY_DEAD].slot[1] = 0xffff;
    e->pose[ENTITY_DEAD].rate = 1;
    e->act = ENTITY_DEAD;
    e->hold = 1;
    e->frame = 0;
    e->dead = 1;
    e->moving = 0;
    e->radius = 0.0f;
    e->live = 1;
    p = &pp_per[i];
    p->held = 1;
    p->hostile = 0;
    p->corpse = 1;
    p->health = 0;
    /* Onto the floor under it, from a little above its feet down as far as a fall goes. */
    if (g_scene && collide_floor_at(g_scene, e->x, e->z, e->y + CORPSE_FLOOR_ABOVE, e->y - CORPSE_FLOOR_BELOW, &fy)) {
        e->y = fy;
    }
    return e->pose[ENTITY_DEAD].w[0] > 0;
}

int people_is_corpse(const Entity *e)
{
    int i;

    i = slot_of(e);
    return i >= 0 && pp_ent[i].live && pp_ent[i].dead && pp_per[i].corpse;
}

Entity *people_blood(float x, float y, float z, int record)
{
    Entity *e;
    int slot;
    int i;
    df_u16 w;
    df_u16 h;

    if (!pp_on) {
        return 0;
    }
    slot = wres_slot(BLOOD_ARCHIVE, record, WRES_SPRITE);
    if (slot < 0 || !wres_acquire(slot) || !size_of(slot, &w, &h)) {
        return 0;
    }
    for (i = 0; i < PEOPLE_MAX && (pp_ent[i].live || pp_per[i].held); i++) {
    }
    if (i == PEOPLE_MAX) {
        return 0;
    }
    e = &pp_ent[i];
    entity_init(e);
    mem_zero(&pp_per[i], sizeof(Person));
    e->pose[ENTITY_WALK].slot[0] = (df_u16)slot;
    e->pose[ENTITY_WALK].w[0] = w;
    e->pose[ENTITY_WALK].h[0] = h;
    e->pose[ENTITY_WALK].rate = 10;
    e->x = x;
    e->y = y - (float)h * 0.5f;
    e->z = z;
    e->moving = 1;
    e->live = 1;
    pp_per[i].effect = 1;
    return e;
}

int people_is_effect(const Entity *e)
{
    int i;

    i = slot_of(e);
    return i >= 0 && pp_ent[i].live && pp_per[i].effect;
}

int people_nearest_guard(float x, float z)
{
    int i;
    int best;
    float best_d;

    best = -1;
    best_d = 0.0f;
    for (i = 0; pp_on && i < PEOPLE_MAX; i++) {
        float dx;
        float dz;
        float d;

        if (!pp_living(i) || pp_set[pp_per[i].set].archive != GUARD_ARCHIVE) {
            continue;
        }
        dx = pp_ent[i].x - x;
        dz = pp_ent[i].z - z;
        d = dx * dx + dz * dz;
        if (best < 0 || d < best_d) {
            best = i;
            best_d = d;
        }
    }
    return best;
}

/* Records 5..9 of a person's archive, the five melee views, so the existing foe swing can play: read once per set, put on the person. */
static void arm_set(Entity *e, int set)
{
    Set *s = &pp_set[set];
    int k;

    if (!s->armed) {
        for (k = 0; k < 5; k++) {
            int spins;

            s->attack[k] = wres_slot(s->archive, 5 + k, WRES_SPRITE);
            if (s->attack[k] < 0) {
                continue;
            }
            wres_hold(s->attack[k]);
            spins = 0;
            while (wres_load(s->attack[k]) && spins < 16) {
                spins++;
            }
        }
        /* A rider strikes two ways (records 5..9 and 10..14, both weapon blows by their pictures; ASCR0145, which would say when, is not in MONSTER.BSA): the second is kept in the
         * pose a spellcaster casts with, which a rider never does, and the game draws one or the other for each blow. */
        for (k = 0; k < 5; k++) {
            int spins;

            s->attack2[k] = pp_rider(s->archive) ? wres_slot(s->archive, RIDER_SECOND_SWING_RECORD + k, WRES_SPRITE) : -1;
            if (s->attack2[k] < 0) {
                continue;
            }
            wres_hold(s->attack2[k]);
            spins = 0;
            while (wres_load(s->attack2[k]) && spins < 16) {
                spins++;
            }
        }
        s->armed = 1;
    }
    for (k = 0; k < 5; k++) {
        e->pose[ENTITY_CAST].slot[k] = s->attack2[k] >= 0 ? (df_u16)s->attack2[k] : 0xffff;
        e->pose[ENTITY_CAST].w[k] = 0;
        e->pose[ENTITY_CAST].h[k] = 0;
        if (s->attack2[k] >= 0) {
            size_of(s->attack2[k], &e->pose[ENTITY_CAST].w[k], &e->pose[ENTITY_CAST].h[k]);
        }
    }
    e->pose[ENTITY_CAST].rate = 4;
    for (k = 0; k < 5; k++) {
        e->pose[ENTITY_ATTACK].slot[k] = s->attack[k] >= 0 ? (df_u16)s->attack[k] : 0xffff;
        e->pose[ENTITY_ATTACK].w[k] = 0;
        e->pose[ENTITY_ATTACK].h[k] = 0;
        if (s->attack[k] >= 0) {
            size_of(s->attack[k], &e->pose[ENTITY_ATTACK].w[k], &e->pose[ENTITY_ATTACK].h[k]);
        }
    }
    e->pose[ENTITY_ATTACK].rate = 4;
}

/* One set's pictures read now, and no one else's: a guard needed this frame must not wait for the whole street's. */
static void load_set(int set)
{
    Set *s;

    s = &pp_set[set];
    while (s->next < SET_PICTURES) {
        if (wres_load(s->slot[s->next])) {
            continue;
        }
        if (wres_image(s->slot[s->next])) {
            g_pictures++;
        }
        s->next++;
    }
    s->ready = 1;
}

int people_hold_guard(int index)
{
    Person *p;
    Entity *e;
    int set;

    if (!pp_living(index) || pp_per[index].effect) {
        return 0;
    }
    /* Called to a fight: its talk ends (docs/game-street-talk.md 4.4). */
    pp_talk_end(index);
    p = &pp_per[index];
    e = &pp_ent[index];
    if (pp_set[p->set].archive != GUARD_ARCHIVE) {
        set = set_of(GUARD_ARCHIVE);
        if (set < 0) {
            return 0;
        }
        load_set(set);
        if (!dress(e, &pp_set[set])) {
            return 0;
        }
        p->set = set;
        p->health = -1;
    }
    arm_set(e, p->set);
    p->held = 1;
    return 1;
}

int people_is_folk(const Entity *e)
{
    int i;

    i = slot_of(e);
    return pp_living(i) && !pp_per[i].effect && !pp_per[i].corpse && pp_per[i].cls > 0;
}

int people_is_rider(const Entity *e)
{
    int i = slot_of(e);

    return i >= 0 && pp_rider(pp_set[pp_per[i].set].archive);
}

int people_archive(const Entity *e)
{
    int i;

    i = slot_of(e);
    return i >= 0 ? pp_set[pp_per[i].set].archive : -1;
}

int people_archive_folk(int archive) { return archive_is_folk(archive); }

int people_folk_class(const Entity *e)
{
    int i;

    i = slot_of(e);
    return i >= 0 && pp_per[i].cls > 0 ? pp_per[i].cls - 1 : -1;
}

int people_hold_folk(int index)
{
    Person *p;

    if (!pp_living(index) || pp_per[index].effect || pp_per[index].cls <= 0) {
        return 0;
    }
    pp_talk_end(index);
    p = &pp_per[index];
    if (!pp_set[p->set].ready) { load_set(p->set); }
    arm_set(&pp_ent[index], p->set);
    p->held = 1;
    p->turned = 1;
    p->health = -1;
    return 1;
}

/*
 * A slot for a guard: a free one, else a citizen sent away to make room (a busy street fills all
 * PEOPLE_MAX, and no guard could then come: a crime in Daggerfall brought a shout and no one). The
 * citizen is the one out of sight before the one in it, and the farthest of those; never a guard, a
 * hostile, one the watch holds, a body or a splash. -1 when there is no one to send.
 */
static int room_for_guard(const Camera *cam)
{
    int best;
    int best_hidden;
    float best_d;
    int i;

    for (i = 0; i < PEOPLE_MAX; i++) {
        if (!pp_ent[i].live && !pp_per[i].held) {
            return i;
        }
    }
    best = -1;
    best_hidden = 0;
    best_d = 0.0f;
    for (i = 0; i < PEOPLE_MAX; i++) {
        const Entity *e;
        const Person *p;
        float dx;
        float dz;
        float d;
        int hidden;

        e = &pp_ent[i];
        p = &pp_per[i];
        if (!e->live || e->dead || p->effect || p->held || p->hostile || pp_set[p->set].archive == GUARD_ARCHIVE) {
            continue;
        }
        dx = e->x - cam->x;
        dz = e->z - cam->z;
        d = dx * dx + dz * dz;
        hidden = out_of_sight(cam, e->x, e->z);
        if (best < 0 || (hidden && !best_hidden) || (hidden == best_hidden && d > best_d)) {
            best = i;
            best_d = d;
            best_hidden = hidden;
        }
    }
    if (best >= 0) {
        pp_ent[best].live = 0;
    }
    return best;
}

int people_spawn_guard(const Camera *cam)
{
    double x0;
    double z0;
    double cwx;
    double cwz;
    int most;
    int climate;
    int day;
    int set;
    int slot;
    int pass;
    int attempt;

    if (!pp_on || !cam || !pp_town_near(cam, &x0, &z0, &most, &climate, &day)) {
        return -1;
    }
    set = set_of(GUARD_ARCHIVE);
    if (set < 0) {
        return -1;
    }
    if (!pp_set[set].ready) {
        load_set(set);
    }
    slot = room_for_guard(cam);
    if (slot < 0) {
        return -1;
    }
    stream_world(cam->x, cam->z, &cwx, &cwz);
    /*
     * A ring round the player: out of sight first, as every other person appears; then any cell
     * that is merely not underfoot; then a wider ring, and anywhere not on them.
     */
    for (pass = 0; pass < 3; pass++) {
        for (attempt = 0; attempt < 24; attempt++) {
            double wx;
            double wz;
            double cx;
            double cz;
            float lx;
            float lz;
            float dx;
            float dz;
            float angle;
            float radius;

            angle = rnd() * DF_TAU;
            radius = PEOPLE_GUARD_NEAR + rnd() * (PEOPLE_GUARD_FAR - PEOPLE_GUARD_NEAR);
            if (pass == 2) {
                radius *= 2.0f;
            }
            wx = cwx + (double)(df_sin(angle) * radius);
            wz = cwz + (double)(df_cos(angle) * radius);
            cell_centre(x0, z0, wx, wz, &cx, &cz);
            stream_local(cx, cz, &lx, &lz);
            dx = lx - cam->x;
            dz = lz - cam->z;
            if (dx * dx + dz * dz > PEOPLE_RECYCLE * PEOPLE_RECYCLE || wild_nav(cx, cz) == 0 || taken(-1, cx, cz)) {
                continue;
            }
            if (pass == 0 && !out_of_sight(cam, lx, lz)) {
                continue;
            }
            if (pass > 0 && dx * dx + dz * dz < 400.0f * 400.0f) {
                continue;
            }
            if (!embody(slot, set, lx, lz, cx, cz)) {
                return -1;
            }
            return slot;
        }
    }
    return -1;
}

int people_put(const Camera *cam, int archive, int cls, float x, float y, float z)
{
    double x0, z0, wx, wz, cx, cz;
    int most, climate, day, set, slot;

    if (!pp_on || !cam || !pp_town_near(cam, &x0, &z0, &most, &climate, &day) ||
        (archive != GUARD_ARCHIVE && !(archive_is_folk(archive) && cls >= 0 && cls < ENEMY_CLASS_COUNT))) {
        return -1;
    }
    set = set_of(archive);
    if (set < 0) {
        return -1;
    }
    if (!pp_set[set].ready) {
        load_set(set);
    }
    slot = room_for_guard(cam);
    if (slot < 0) {
        return -1;
    }
    /* The cell it stands in is where its walk starts from, should the game ever let it walk again (people_unhold); it stands on the point itself. */
    stream_world(x, z, &wx, &wz);
    cell_centre(x0, z0, wx, wz, &cx, &cz);
    if (!embody(slot, set, x, z, cx, cz)) {
        return -1;
    }
    pp_ent[slot].y = y;
    /* The class it was, not a new draw among its look's (embody). */
    if (archive != GUARD_ARCHIVE) { pp_per[slot].cls = cls + 1; }
    return slot;
}

int people_in_view(const Camera *cam, float reach, int *female, unsigned *who)
{
    float along;
    int archive;

    return people_in_view_at(cam, reach, female, who, &along, &archive);
}

int people_in_view_at(const Camera *cam, float reach, int *female, unsigned *who, float *dist, int *archive)
{
    Basis b;
    float fx, fy, fz;
    float best;
    UseHit hit;
    int found;
    int i;

    if (!pp_on || !cam || reach <= 0.0f) {
        return 0;
    }
    camera_basis(cam, &b);
    fx = b.fx * b.cp;
    fy = b.sp;
    fz = b.fz * b.cp;
    /* Near-vertical rays cannot cross a standing person's facing plane.
     * Aim cameras may reach exactly +/-90 degrees, unlike drawn cameras. */
    if (b.cp < 0.0001f) {
        return 0;
    }
    found = -1;
    best = reach;
    /* One wall cast per activation, never per person or passive cursor
     * movement. Cursor rays must not talk through houses or above heads. */
    interact_cast(g_scene, cam->x, cam->y, cam->z, fx, fy, fz, reach, &hit);
    if (hit.wall < best) {
        best = hit.wall;
    }
    for (i = 0; i < PEOPLE_MAX; i++) {
        const Entity *e;
        float dx, dz, along, side, height;

        e = &pp_ent[i];
        if (!e->live || e->dead || pp_per[i].effect) {
            continue;
        }
        dx = e->x - cam->x;
        dz = e->z - cam->z;
        /* Intersect the person's vertical billboard plane, then test its
         * horizontal width and visible height. No sqrt or per-person trig. */
        along = (dx * b.fx + dz * b.fz) / b.cp;
        side = dx * b.rx + dz * b.rz;
        height = cam->y + along * fy - e->y;
        if (along > 0.0f && along < best && side > -PEOPLE_WIDTH && side < PEOPLE_WIDTH
            && height >= 0.0f && height <= entity_height(e)) {
            best = along;
            found = i;
        }
    }
    if (found < 0 || pp_per[found].hostile) {
        return 0;
    }
    *female = pp_woman(pp_set[pp_per[found].set].archive);
    *archive = pp_set[pp_per[found].set].archive;
    *who = pp_who(found);
    *dist = best;
    return 1;
}
