#ifndef DAGGER_PLACES_PEOPLE_INTERNAL_H
#define DAGGER_PLACES_PEOPLE_INTERNAL_H

/*
 * What people.c (the street's pool: who walks, how, their pictures, the fights) and peopletalk.c (two walkers talking, docs/game-street-talk.md 4) share. Names that begin with pp_ are
 * the pool's own; the interface is people.h.
 */
#include "game/dagger/places/people.h"
#include "engine/core/df.h"

/* Picture sets: a person's archive, its five walking records and its idle one. */
#define SETS 32
#define SET_PICTURES 6

enum {
    SEEK,
    MOVE,
    IDLE,
    /* Talking to another walker (docs/game-street-talk.md 4.2): standing, turned to the other, a walking picture held. */
    TALK,
    /* Watching the witches burn (ours, docs/game-additions.md 72): standing, turned to the stake, a walking picture held, as a talk stands. */
    WATCH
};
/* The street talk's distances and its held frame: people.h. */

typedef struct Person {
    int state;
    int dir;
    int seeks;
    int set;
    /* World centres of the cell it is on and the cell it walks to. */
    double cx;
    double cz;
    double tx;
    double tz;
    /* 1: the game's watch owns the step. The street motor does not. */
    int held;
    /* 1: hostile to the player. Talk does not open. */
    int hostile;
    /* 1: a killed guard, drawn as the city watch's corpse. */
    int corpse;
    /* 1: a blood splash, not a person. */
    int effect;
    /* A citizen's PEOPLE_CITIZEN_HP. A guard's -1 until a blow rolls it. */
    int health;
    /* A class folk's class + 1 (what it turns into when struck), 0 for anyone else. */
    int cls;
    /* 1: a folk turned on the player and held for combat (people_hold_folk). */
    int turned;
    /* Seconds it still runs from a fight (people_scare), and the world point it runs from. */
    float flee;
    double flee_x;
    double flee_z;
    /* The one it talks to (docs/game-street-talk.md 4.2), plus one; 0 for none. */
    int talk;
    /* Seconds it still watches the pyre, and whether it has (each watches once); whether it chose to go and watch (1), chose not to (-1), or has not come near (0). */
    float watch;
    int watched;
    int drawn;
} Person;

typedef struct Set {
    int archive;
    int slot[SET_PICTURES];
    int next;
    int ready;
    /* Records 5..9, the melee views, once someone of the set is called to a fight (arm_set); a rider's second swing, records 10..14, beside them. */
    int attack[5];
    int attack2[5];
    int armed;
} Set;

/* The pool: on while a place has a street; its entities and persons slot by slot; the picture sets the town's people wear. The four ways a person faces (north, south, east, west). */
extern int pp_on;
extern Entity pp_ent[PEOPLE_MAX];
extern Person pp_per[PEOPLE_MAX];
extern Set pp_set[SETS];
extern int pp_nset;
extern const float pp_dir_yaw[4];

/* A slot holds a living person (not dead, still drawn). */
int pp_living(int i);
/* The archive is a horse and rider's; a woman's outfit. */
int pp_rider(int archive);
int pp_woman(int archive);
/* The settlement the camera is near, by day: its corner, its population and its climate (people.c). */
int pp_town_near(const Camera *cam, double *x0, double *z0, int *most, int *climate, int *day);
/* A person's number (what their name is made from) and the end of a slot's talk, both partners walking on (peopletalk.c). */
unsigned pp_who(int i);
void pp_talk_end(int i);
/* A watcher of the pyre back to walking, as a talk's end lets it (people.c); nothing for one that does not watch. pp_talk_end calls it, so whatever ends a talk ends a watch. */
void pp_watch_end(int i);

#endif
