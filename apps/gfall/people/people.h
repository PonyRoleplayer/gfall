#ifndef GFALL_APP_PEOPLE_H
#define GFALL_APP_PEOPLE_H

#include "engine/gfx/camera.h"

int gfall_people_load_factions(void);
void gfall_people_set_camera(const Camera *camera);
/* The building is left: its shelves nothing was bought from are let go (people.c, forget_shelves). */
void gfall_shelves_left(void);
/* A session begins (a new game or a load): the object ids people.c holds are forgotten untouched. */
void gfall_people_session(void);
void gfall_people_install(void);
void gfall_street_open(void);
void gfall_street_tick(float seconds);
void gfall_street_install(void);
/* A ray from a person of the street's chest to the eye that no wall stops (the street's witnesses, the overheard lines). */
struct Entity;
int gfall_street_sees(const struct Entity *e, const float *eye);
/*
 * Talk in the street (docs/game-street-talk.md; overheard.c): the street opens (a town's streamed world), each world frame the talks are stepped and paired, and after the 3D frame their
 * lines are drawn over the speakers' sprites. gfall_overheard_used: the player used a person of the street (who, people_in_view_at's number): their talk ends first (4.4).
 */
void gfall_overheard_open(void);
void gfall_overheard_step(const Camera *camera, float seconds);
void gfall_overheard_draw(void);
void gfall_overheard_used(unsigned who);
/* A killing the town saw (docs/game-street-talk-events.md 6.2): the victim, still in the street's pool, named and remembered by talkevents. */
void gfall_overheard_killing(const struct Entity *victim);
/* The console's talk and talk most (13.3). */
void gfall_overheard_install(void);

#endif
