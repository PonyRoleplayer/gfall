/*
 * What console.c, concmds.c and conworld.c share (docs/console.md): the
 * includes, the camera and body the commands read, and the calls between
 * the three. Only those three include it; console.h is the console's
 * interface.
 */

#ifndef CONSOLE_INTERNAL_H
#define CONSOLE_INTERNAL_H

#include "engine/ui/console.h"

#define WINVER 0x0400
#define _WIN32_WINNT 0x0400
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "engine/core/df.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/core/prof.h"
#include "engine/platform/fs.h"
#include "engine/platform/win32.h"
#include "engine/ui/build.h"
#include "engine/ui/cmd.h"
#include "engine/ui/font.h"
#include "engine/ui/hud.h"
#include "engine/ui/shot.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/draw.h"
#include "engine/scene/entity.h"
#include "engine/gfx/gfx.h"
#include "engine/gfx/glide.h"
#include "engine/gfx/texcache.h"
#include "engine/gfx/mip.h"
#include "engine/gfx/pace.h"
#include "engine/scene/scene.h"
#include "engine/scene/light.h"
#include "engine/scene/clock.h"
#include "engine/scene/daylight.h"
#include "engine/scene/weather.h"
#include "engine/scene/walker.h"
#include "engine/scene/collide.h"
#include "engine/scene/interact.h"
#include "engine/scene/automap.h"
#include "engine/gfx/sky.h"
#include "engine/assets/loader.h"
#include "engine/sound/ambience.h"
#include "engine/sound/audio.h"
#include "engine/sound/mixer.h"
#include "engine/sound/music.h"
#include "engine/sound/sound.h"

/* What the parts share, under the part that defines it. */

/* console.c */
extern const Camera *con_cam;
extern Camera *con_player;
void con_exec_file(const char *name, int quiet);
int con_logfile_on(void);
void con_logfile_set(int on);

/* concmds.c */
int con_deg_of(float rad);
void con_commands(void);

/* conworld.c */
void con_stuck(int argc, char **argv);
void con_sndinfo(int argc, char **argv);
void con_musdev(int argc, char **argv);
void con_song(int argc, char **argv);
void con_play(int argc, char **argv);
void con_mapreveal(int argc, char **argv);
void con_uselist(int argc, char **argv);
void con_sndlist(int argc, char **argv);
int con_get_tcl(void);
void con_set_tcl(int on);
void con_pos(int argc, char **argv);
void con_setpos(int argc, char **argv);

#endif
