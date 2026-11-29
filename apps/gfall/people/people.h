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

#endif
