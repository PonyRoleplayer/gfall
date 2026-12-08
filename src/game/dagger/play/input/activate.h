#ifndef GFALL_ACTIVATE_H
#define GFALL_ACTIVATE_H

#include "game/dagger/tables/settings.h"
#include "engine/gfx/camera.h"
#include "engine/scene/scene.h"

/*
 * click_activate for a door, a lever, and a click that hits nothing.
 * In cursor mode the pick is six classic pixels down and right of the
 * pointer (the hotspot). The decomp writes that Y as a cast of an
 * address; this is the pixel. View mode's centre key, and a centre
 * activate, use the view centre.
 *
 * The decomp tests the right button as held, every frame, which would
 * start a door and then start it back the frame it finished. Slice 1
 * fires on the press when unarmed, or a stationary release with a melee
 * weapon readied, so a swing can finish. There is no spell missile,
 * so that fall-through is skipped.
 *
 * Info mode says the usable's label (interact_say) when it has one.
 * Steal picks a locked dungeon door; Grab reports its lock difficulty.
 * Unlocked doors and other Grab-mode movers use the engine's mover.
 */

/* Usable.what in this range is a treasure container; tag is its stable key.
 * The adapter supplies the original loot-table index in the low offset. */
#define USE_TREASURE 0x4f4700

/*
 * Which interaction modes open loot (click.c): a treasure heap or a dropped pile (heap 1, click_loot_container 1054) opens in all four, Info too; a corpse (click_corpse 998) and a house's chest
 * or cupboard (click_interior_model 953) in Grab, Steal and Talk, Info naming it instead. Until 2026-12-02 all of them opened in Grab mode alone (docs/fixed-bugs.md).
 */
int loot_opens(int mode, int heap);
/* Classic pixel of the pick. at_centre ignores x and y. */
void activate_pixel(int cursor_mode, int cursor_active, int at_centre,
                       int classic_x, int classic_y, int *px, int *py);
/* Same projection for pointed use and spell aiming. */
void activate_aim(const Camera *camera, int cursor_mode, int cursor_active,
                     int at_centre, int x, int y, Camera *aim);

/*
 * Cast and, in grab mode, request the use. Returns 1 when a usable was
 * hit. The frame after this, gfx_frame steps the mover.
 */
/* A usable of this kind (a shop's shelf) is the game's to open as a shop: what the seam knows is what, the call gets its index in the scene and its tag. */
void activate_set_shelf(int what, int (*use)(int index, int tag));
/* A house's chest or cupboard (what OTHER_CONTAINER): use(index) with the usable's index in the scene. */
void activate_set_container(int what, int (*use)(int index));
/* A dungeon model that sets a quest's global state (RDB action 31): used by hand, the game is told the state's number. */
/* How far a pickpocket reaches a creature (a townsperson's is 128 too). */
#define STEAL_CREATURE_REACH GSF(STEAL_CREATURE_REACH)
void activate_set_global(int what, void (*use)(int state));
/* A town's notice board (OTHER_NOTICE): the game shows what the region's notice board says. */
void activate_set_notice(int what, void (*use)(void));
/* A building's ladder (OTHER_LADDER): used by hand it is the game's to climb; 1 when it did. */
void activate_set_ladder(int what, int (*use)(void));
/* A click on a wall (the use ray stopped at a model that is nothing usable) in any mode and at any distance: the game says what building it is (click_town_scenery, click.c 1076..1084). x, y, z is the point the ray met. */
/* The wall's callback gets the point the ray met and the scene index of the model it hit (the stream knows its building: wild_model_building). */
void activate_set_wall(void (*use)(float x, float y, float z, int model));
/* A person in the view (not a usable): the game's to talk to, or to name in info mode. aim is the camera the pick came from. 1 when it took the use. */
void activate_set_person(int (*use)(const Camera *aim, int mode));
/* A person standing in a building (a usable of kind USE_TALK): the game's to talk to, to offer a panel for, or to name. dist is how far along the view they stand. 1 when it took the use. */
void activate_set_talk_use(int (*use)(const Usable *person, int mode, float dist, const Camera *cam));
/* A street door in Info mode: discover and display its building's name. */
void activate_set_building_info(const char *(*name)(const Usable *door));
int activate(const Scene *scene, const Camera *cam, int mode,
                int cursor_mode, int cursor_active, int at_centre,
                int classic_x, int classic_y);

#endif
