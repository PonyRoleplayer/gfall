/*
 * PONY98.EXE, the blank game's program (docs/pony98.md): the window, the
 * card and the loop around the game proper (src/game/pony98/play). It
 * opens the plain, walks it with WASD and the mouse, and quits on Escape.
 * This is where a game's program starts: its menus, its screens and its
 * keys come here; its rules go in src/game/pony98/.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "engine/core/mem.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/gfx.h"
#include "engine/platform/input.h"
#include "engine/platform/win32.h"
#include "game/pony98/play/game.h"

#define APP_TITLE "PONY98"
/* Its files beside the program, in this folder (none yet). */
#define CONTENT_DIR "\\DATA"
/* A frame's dt at most, in ms: a stall (a window dragged, a disc spun up) is not a leap across the land. */
#define FRAME_MS_MOST 100
#define MS_A_SECOND 1000.0f

static Level g_level;

static int pony98_main(HINSTANCE instance)
{
    Camera cam;
    Input in;
    DWORD tick;

    mem_init();
    if (!win_startup(instance, CONTENT_DIR, APP_TITLE, 0)) {
        return 1;
    }
    if (!gfx_startup(win_hwnd())) {
        win_fail("The 3dfx card did not start (glide2x.dll).");
        win_shutdown();
        return 1;
    }
    if (!pony_open(&g_level, &cam) || !gfx_prepare(&g_level)) {
        win_fail("The plain did not open.");
        pony_close();
        gfx_shutdown();
        win_shutdown();
        return 1;
    }
    pony_fill(&cam);
    input_begin(win_hwnd());
    tick = GetTickCount();
    for (;;) {
        DWORD now, dt;

        win_pump();
        if (win_closed() || input_quit_requested()) {
            break;
        }
        input_read(&in);
        if (in.quit) {
            break;
        }
        now = GetTickCount();
        dt = now - tick;
        tick = now;
        if (dt > FRAME_MS_MOST) {
            dt = FRAME_MS_MOST;
        }
        if (!gfx_paused()) {
            pony_frame(&cam, &in, (float)dt / MS_A_SECOND, gfx_stream_budget(PONY_STREAM_MS));
        }
        gfx_frame(&cam, &g_level);
    }
    input_end();
    pony_close();
    gfx_shutdown();
    win_shutdown();
    mem_shutdown();
    return 0;
}

void WinMainCRTStartup(void)
{
    ExitProcess((UINT)pony98_main(GetModuleHandleA(0)));
}
