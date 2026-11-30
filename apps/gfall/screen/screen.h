#ifndef GFALL_APP_SCREEN_H
#define GFALL_APP_SCREEN_H

#include "engine/core/df.h"

const char *gfall_screen_boot(void);
void gfall_screen_load_classes(void);
void gfall_screen_enter_world(void);
void gfall_screen_leave_world(void);
void gfall_screen_draw_mount(void);
void gfall_screen_talk_name(const char *name);
/* The face the talk window shows: a FACE_FILE_* and its record (play/people/face.h chooses). */
void gfall_screen_talk_face(int file, int record);
int gfall_talk_width(const char *text);
void gfall_screen_install_draw(void);
void gfall_screen_install_maps(void);
void gfall_screen_install_background(void);

/* The art palette (768 bytes, RGB) lit by the light at the eye, 0xRRGGBB with white unlit: what a hand picture is painted with (overlays.c). Entry 0 is kept. */
void gfall_hand_tint(const df_u8 *art, df_u32 eye, df_u8 *out);

/* The game's text over the world, the notification feed and the street's overheard lines: its yellow (the parchment's, 231 231 0) over its dark brown shadow (ART_PAL's 156). The
 * engine's own text, the console and the FPS counter, stays white. */
#define FEED_INK 0xE7E700u
#define FEED_SHADOW 0x5D4E0Eu

#endif
