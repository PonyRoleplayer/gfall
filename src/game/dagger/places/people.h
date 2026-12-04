#ifndef DF_PEOPLE_H
#define DF_PEOPLE_H

#include "engine/gfx/camera.h"
#include "engine/scene/entity.h"

/*
 * Townspeople walking a streamed town's streets, as Daggerfall Unity's
 * PopulationManager and MobilePersonMotor have them. Read
 * docs/entities.md before editing.
 *
 * In a town, by day, up to 24 people for every 16 of its blocks (96 at
 * most) come and go round the camera: each appears on a free walking
 * cell (wild_nav) within PEOPLE_SPAWN of it, and goes past PEOPLE_RECYCLE,
 * at dusk, or stuck; but never in sight within PEOPLE_POP (behind the
 * camera, or farther). Each walks cell to cell, 64 units, north, south,
 * east or west, liking roads, then grass, dirt, stone, and stops to face
 * the camera when it stands close and still. A guard one time in 32;
 * else a man or a woman in one of four outfits of the climate's people.
 *
 * The people are entities (engine/scene/entity.h) in a pool of
 * PEOPLE_MAX, which the scene reads to draw (Scene.entities). Their
 * pictures are the stream's (wres), read one a call before anyone wears
 * them. Plain C: hostcheck runs it.
 */

#define PEOPLE_MAX 96
/* World units: where they appear round the camera, where they go, the range they may pop in sight. */
#define PEOPLE_SPAWN 6144.0f
#define PEOPLE_RECYCLE 6000.0f
/*
 * A guard spawned for a crime (people_spawn_guard) comes into being this far from the player, out of
 * sight if a cell there allows: near enough to be on them in a few seconds, as DFU's are, not the
 * whole street's width away.
 */
#define PEOPLE_GUARD_NEAR 700.0f
#define PEOPLE_GUARD_FAR 1600.0f
#define PEOPLE_POP 4800.0f
/* A street citizen's health. A guard's is the city watch's, rolled when struck. */
#define PEOPLE_CITIZEN_HP 1

/*
 * Whoever the view from cam rests on within reach, drawn and in front of it:
 * *female and a number for who they are. 0 for no one. A person in the street
 * talks, and the game asks this when the use key finds no usable. Pitch,
 * visible height and the nearest model wall are respected, including a
 * cursor-derived aim camera. One cast per use, none for passive pointing.
 */
int people_in_view(const Camera *cam, float reach, int *female, unsigned *who);
/* The same, and in *dist how far along the view they stand (one cast serves a nearer reach and a farther), and in *archive the archive they walk as. */
int people_in_view_at(const Camera *cam, float reach, int *female, unsigned *who, float *dist, int *archive);

/* The stream is open: its scene draws the people. */
void people_begin(struct Scene *scene);
/*
 * The crowd's own dice (who comes, where, what they look like, which way they turn) start from seed; 0 leaves them as they are. They ran on from the program's start, so the crowd
 * a load drew depended on everything played before it: one save loaded twice gave two streets. A game gives a seed of its own after people_begin and before the first people_fill,
 * each time it opens the streets (GFALL: its saved dice, apps/gfall/world/world.c). The viewers never call it.
 */
void people_seed(df_u32 seed);
void people_end(void);
/* Once a frame, before it draws: who comes and goes, and everyone's step, secs since the last. */
void people_update(const Camera *cam, float secs);
/*
 * Before the first frame (a stream opened, a door back out): in a town
 * by day, every outfit of its people read and its whole population out
 * round the camera, as if they had been walking all along, not coming
 * one a tick and their pictures one a frame after it shows.
 */
void people_fill(const Camera *cam);
/*
 * The picture slots a settlement's people of climate wear (every outfit
 * and the guard's, walking and idle: 54), registered, into out; how
 * many (54 for the citizens and the guard, then the class folk's 8 archives of 6: 102; a rider's idle is its front view, counted twice). A town's block chunk holds them, so they are read under the
 * stream's budget when the town first comes in range (wild.c).
 */
#define PEOPLE_SLOTS 102
int people_slots(int climate, unsigned town, df_u16 *out, int cap);
/* A town's number for its own draw of class folk (which three looks of seven, which two riders of five): from its region and its index in the region; 0 is no town's. */
#define PEOPLE_TOWN_STRIDE 65536u
#define PEOPLE_TOWN(region, index) ((unsigned)(region) * PEOPLE_TOWN_STRIDE + (unsigned)(index) + 1u)
/* The region and the index back from a town's number (town not 0). */
#define PEOPLE_TOWN_REGION(town) ((int)(((town) - 1u) / PEOPLE_TOWN_STRIDE))
#define PEOPLE_TOWN_INDEX(town) ((int)(((town) - 1u) % PEOPLE_TOWN_STRIDE))
/* 1 for a location type (WORLDMAP_*) whose streets have walkers: a city, a hamlet, a village. */
int people_settle(int type);
/* The origin moved (the stream's rebase): everyone moves back with it. */
void people_shift(float dx, float dz);
/* People walking now, and the pictures of them read so far. */
int people_count(void);
int people_pictures(void);

/* The pool entry, or 0. A dead one is still the same pointer until the slot is reused. */
Entity *people_at(int index);
int people_index(const Entity *e);
/* people_is_citizen: 1 for a living person of the street who is not a guard (the townspeople and the class folk); people_is_guard: 1 for a living guard (archive 399). */
int people_is_citizen(const Entity *e);
int people_is_guard(const Entity *e);
/* A citizen's is PEOPLE_CITIZEN_HP. A guard's is -1 until a blow rolls the city watch's. */
int people_health(const Entity *e);
void people_set_health(Entity *e, int health);
/* 1 when the watch has marked this living person hostile to the player. */
int people_hostile(const Entity *e);
void people_set_hostile(Entity *e, int on);
/* The street motor walks them again. A corpse stays held. */
void people_unhold(Entity *e);
/* Dead, and gone: a citizen has no corpse picture. */
void people_fell(Entity *e);
/*
 * A killed guard stays, drawn as the city watch's corpse (ENEM 146,
 * TEXTURE.380 record 1). 1 when that picture is on them.
 */
int people_lay_corpse(Entity *e);
/* 1 for a guard's body still in the pool. */
int people_is_corpse(const Entity *e);
/*
 * One blood splash at the body's middle: record of TEXTURE.380, a billboard
 * in a free slot, 10 frames a second. Not a person. 0 with no slot or picture.
 */
Entity *people_blood(float x, float y, float z, int record);
/* 1 for that splash. */
int people_is_effect(const Entity *e);
/* The nearest living guard, or -1. The pool is the town round the camera. */
int people_nearest_guard(float x, float z);
/*
 * One guard on a walking cell round cam, out of sight when a cell allows it.
 * The same pictures the population already wears (archive 399). -1 when the
 * town has no free slot or no cell. Does not start them chasing: the game does.
 */
int people_spawn_guard(const Camera *cam);
/* Dress a living pedestrian as the watch in place, give it attack poses and hold its slot for combat. */
int people_hold_guard(int index);
/*
 * The class folk (docs/entities.md, Class folk): about 1 pedestrian in 5 is a class person or a rider (FOLK_PERCENT) who walks in peace. 1 for one such living person; the class
 * they turn into when struck (an index 0..17 into the classes, what ENEMY_FIRST_CLASS adds to), -1 for anyone else. people_hold_folk arms the person for combat in place, as
 * people_hold_guard does for a watchman, and keeps its own pictures; the game then makes it a creature of that class.
 */
/*
 * Fleeing (ours: neither FALL.EXE nor Daggerfall Unity has its townspeople run). The people of the street within radius of a point, the watch and whoever fights aside, run from it for
 * seconds: at each cell they take the walkable one farthest from the point, faster than a walk (FLEE_SPEED_FACTOR), and do not stop to face the player. How many were scared;
 * people_fleeing says whether one still runs.
 */
int people_scare(float x, float z, float radius, float seconds);
/* 1 for a weather (engine/scene/weather.h) the street shelters from: rain, a storm or snow halve its count (ours, docs/game-additions.md 20). */
int people_sheltering(int weather);
/*
 * The crowd at the pyre (ours, docs/game-additions.md 72): while a loaded block's witches' stake burns within PYRE_FIND of the camera
 * (wild_pyre_near, asked every PYRE_LOOK_SECONDS), a walker of the street who comes within PYRE_DRAW_FAR of it chooses, once, whether to
 * go and watch: PYRE_WATCH_PERCENT in a hundred (PYRE_WATCH_IN) turn off their way, each step to the walkable cell nearest the stake, and
 * within PYRE_DRAW stop, turned to it, their walk pose held as a talk holds it (TALK_FRAME), for PYRE_WATCH_SECONDS, then walk on. Never
 * within PYRE_STAND_LEAST of the fire, at most PYRE_WATCHERS_MOST at a time (one who comes to a full crowd walks on). The watch, riders,
 * the hostile and anyone running do not go; whatever ends a talk ends a watch.
 */
#define PYRE_FIND 6144.0
#define PYRE_LOOK_SECONDS 1.0f
#define PYRE_DRAW_FAR 3072.0
#define PYRE_DRAW 640.0f
#define PYRE_STAND_LEAST 160.0f
#define PYRE_WATCH_SECONDS 30.0f
#define PYRE_WATCH_PERCENT 60
#define PYRE_WATCH_IN 100
#define PYRE_WATCHERS_MOST 6
/* How many of the street watch the pyre now; and whether slot i does. */
int people_watching(void);
int people_watches(int i);
int people_fleeing(const Entity *e);
int people_is_folk(const Entity *e);
int people_folk_class(const Entity *e);
/* The picture archive a person wears, -1 for no person of the pool. */
int people_archive(const Entity *e);
/* 1 for an archive a class person or a rider walks as (FOLK_ARCHIVE_FIRST..FOLK_ARCHIVE_LAST): what a save's reader asks of a street fighter's row (play/people/law.h, StreetRoll). */
int people_archive_folk(int archive);
/*
 * A person of the given archive standing at a point of the scene's frame: a load's street fighter put back where it stood (play/people/law.h, StreetRoll), for the game to arm
 * as it arms any (people_hold_guard, people_hold_folk). The watch's archive (cls unread) or a class person's with the class it was (0..17: a look is worn by several classes, and
 * a person's is rolled when it comes); its pictures are read now (once, at a load). In a free slot, or a citizen's sent away for it as a called guard's is. Its pool index; -1
 * with the street closed, no settlement near, another archive, no such class, no slot or no pictures.
 */
int people_put(const Camera *cam, int archive, int cls, float x, float y, float z);
/* 1 for a horse and rider (archives 491..495). */
int people_is_rider(const Entity *e);
int people_hold_folk(int index);

/*
 * Talk in the street (docs/game-street-talk.md 4): two walkers who stop and talk to each other. people_pair finds two that may (on foot, not held, hostile, running or a rider, not
 * talking already; within TALK_MEET of each other, the nearer within TALK_START_RANGE of the camera, by day in a town), asking ok of each pair the street allows (the game's rests, its
 * pairs noted and its roll); 1 and the two pool indices when one passes. people_talk_start stands them turned to each other, their walk pose held on TALK_FRAME; people_talk_end lets both
 * walk on. A talk ends by itself when either is scared, called to a fight, killed, recycled, made hostile, or the camera goes past TALK_DROP_RANGE: people_talking then says -1.
 * people_talk_point is the sprite's centre, where its line is read.
 */
/*
 * Proposals (4.1, 4.2): 2 m between the two, about 26 m from the camera to start, 51 m to end unseen. A talker stands in its walk pose (its five views by the camera's angle) held on
 * TALK_FRAME, frame 3 of every look's walking records: the passing pose with the feet nearest (DOCUMENTER, from the side views of ten looks, the decomp's docs/walk-side-sheet.png).
 */
#define TALK_MEET 80.0f
#define TALK_START_RANGE 1024.0f
#define TALK_DROP_RANGE 2048.0f
#define TALK_FRAME 3
typedef int (*PeoplePairOk)(int a, int b, void *user);
int people_pair(const Camera *cam, PeoplePairOk ok, void *user, int *a, int *b);
int people_talk_start(int a, int b);
void people_talk_end(int i);
/* A person of the pool's number (people_in_view_at's who, what the name is made from) and sex; 0 for no person. */
int people_who(int i, unsigned *who, int *female);
/* The talk of the person with that number ends (the player used them, 4.4). */
void people_talk_end_who(unsigned who);
/* The one i talks to, -1 for none. */
int people_talking(int i);
int people_talk_point(int i, float *out);

#endif
