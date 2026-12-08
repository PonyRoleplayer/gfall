#ifndef GFALL_SEAM_H
#define GFALL_SEAM_H

#include "game/dagger/tables/settings.h"
#include "engine/assets/level.h"
#include "engine/gfx/camera.h"
#include "engine/scene/automap.h"

/* App interface used by the Win32 frame loop and the host game tests. */

int seam_boot(void);
void seam_title(void);
/* Marker 8 from world_start, then the nearest marker 6 when one exists. */
int seam_open_hold(float *x, float *y, float *z);
int seam_open_place(int restoring, int changing, float *x, float *y, float *z);
/* For a streamed place, the caller prepares the card before landing. */
int seam_land(Camera *camera, int restoring, int changing);
void seam_world_step(Camera *camera, float seconds);
int seam_world_needs_reload(void);
void seam_world_reload(Camera *camera);
int seam_next_world(void);
const AutomapView *seam_automap_view(void);
void seam_close_hold(void);
int seam_capture_world(void);
void seam_creatures(const Camera *cam);
/* A creature's pictures are read when it is within HOLD_ART_RADIUS of the camera (its walk and idle sheets, then its action sheets). */
#define HOLD_ART_RADIUS GSF(HOLD_ART_RADIUS)
/* Before a place's first frame: the quests' first run, the walk and idle sheets of every creature within HOLD_ART_RADIUS and the action sheets of those within HOLD_PRIME_RADIUS (the ones
 * that can reach the player first), read under the loading screen (apps/gfall/world/world.c). */
#define HOLD_PRIME_RADIUS GSF(HOLD_PRIME_RADIUS)
void seam_prime(const Camera *cam);
/* While a page or a message stops the world: creature pictures go on being read. */
void seam_idle_load(const Camera *cam);
/* The action sheets of the place's creatures still to be read (apps/gfall/world/world.c, hold_action_art_step): a test asks. */
int seam_action_art_pending(void);
/* Which of the TREASURE_ICONS treasure pictures a random treasure marker's heap shows, by its place and key (apps/gfall/world/world.c): a test asks. */
int hold_treasure_picture(df_u32 place, df_u32 key);
/* How many of the treasure pictures the place loaded whole has on its picture list (not all twenty: the card): a test asks. */
int seam_pile_pictures(void);
/* The card bytes a place loaded whole gives its pile pictures at most (padded squares with their mips), an eighth of the 2 MB card: the four spares take some 36 KB, a small picture
 * 11 KB, a wide one 43 KB. */
#define HOLD_PILE_CARD_BYTES (256u * 1024u)
df_u32 seam_pile_card_bytes(void);
/* Whether the place holds treasure picture n (0..TREASURE_ICONS-1). */
int seam_pile_has(int n);
/* Whether picture n is one of the place's own set (its spares' and its markers'), the only pictures a pile made there is given. */
int seam_pile_base(int n);
Level *seam_level(void);
/* A person of a guild hall (their own faction and the hall's) met: promotion, then the menu or talk. For the game and its tests. */
void seam_hall_enter(int person_faction, int hall_faction);
int seam_creature_archive(int index);
/* Palette index of TAMRIEL2.IMG at a classic pixel. 0 off the map. */
int seam_map_pixel(int x, int y);
const char *seam_error(void);
/* Compose the chargen picture for this frame into PIC_SCREEN. */
void seam_present(void);
/* 1 while an opaque page covers the whole screen: the frame needs no world drawn behind it. */
int seam_screen_covers(void);
/* Last composed 320 x 200 surface and its selected palette, for host QA. */
const df_u8 *seam_screen(const df_u8 **palette);
const df_u8 *seam_weapon_screen(const df_u8 **palette);

#endif
