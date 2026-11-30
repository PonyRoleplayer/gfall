#ifndef CHECK_STREETLIFE_H
#define CHECK_STREETLIFE_H

#include "engine/gfx/camera.h"

/* The street under the region events and the street's talk, run by check_world in Daggerfall's streets. */
void check_street_life(void);
/* check_world.c's own camera and place change, for the suites split from it. */
Camera *check_world_camera(void);
int check_world_change(void);

#endif
