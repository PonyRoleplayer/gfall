# Console

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

The console is three files:

| File | Holds | Builds |
|---|---|---|
| `src/engine/core/log.c` | The log: levels, the line ring, the `printf` subset, the file sink. | Every exe and hostcheck. |
| `src/engine/ui/cmd.c` | The command table, variables, parsing, the typed line, history, Tab completion, and the built-in commands that need nothing from the engine. | Every exe and hostcheck. |
| `src/engine/ui/console.c` | Win32 and Glide: the panel, its keys, `exec`, `logfile`. | The three exes. |
| `src/engine/ui/concmds.c` | The engine's command table (`con_commands`, registered at the first `console_pump`) and the commands that read or set the view, the clock, the weather, the profile, memory and the card. | The three exes. |
| `src/engine/ui/conworld.c` | The commands that look into the world: `pos`, `setpos`, `tcl`, `stuck`, `uselist`, `mapreveal`, and the sound's (`sndinfo`, `musdev`, `song`, `play`, `sndlist`). | The three exes. |

The three share `console_internal.h`, which no other file includes.

Screenshots are `src/engine/ui/shot.c`. The console calls `shot_save` and `shot_pump`. It does not read the frame buffer or write the file. `GFALL.EXE`, `RENDERFALL.EXE`, and `LEVELFALL.EXE` all get the console, because `draw_frame` presents it, `input_read` / `input_look` pump it, and `win_pump` hands it the keys. A game does not install it. A game may add commands with `cmd_add` or `cmd_var`.

## Panel

The key immediately left of 1 toggles it. That is scan code `0x29`, so the physical key is the same on a US or an ABNT board. The panel slides down from the top over about 200 ms and covers half the screen, whatever the mode (`CON_H`). It slides back up when toggled again. Escape closes it and does not quit. An Escape that closed it is ignored until the key comes up, so a held Escape does not also leave the view. `input_read` and the window's `WM_KEYDOWN` both ask `console_take_escape` before they quit.

While the panel is on screen, including during the slide, the world is not drawn. The frame that was already on the front buffer is copied once, through `grLfbReadRegion`, and written back to the back buffer each console frame. The 3D pass, the HUD, and texture uploads do not run. The camera does not move: `input_read` and `input_look` report no motion, and the viewer loops skip their own keys. Rendering resumes on the first frame after the panel has shut. A command changes engine state immediately. The picture shows that change when the console closes.

The background is a black wash at alpha 88, so the grabbed frame stays visible. Text uses the engine face, the 8x8 Terminal strike, unless a game installed its own sheet. The newest log line is just above the prompt and older lines go up. When the view is scrolled back, the bottom line is a row of `^` marks, and new lines do not move the view.

## Keys

Keys arrive as window messages, not polled. `win_pump` gives every message to `console_message` before `TranslateMessage`. With the console open, an editing key is kept, any other key is translated into `WM_CHAR` and not delivered, and the character is typed. So the keyboard layout, Shift, and the keyboard's own repeat all work, and a key pressed and released between two slow frames is not lost. The toggle key is kept untranslated, so it never types a character or starts a dead key. Alt combinations are never kept. The console takes keys only while some frame loop has pumped it in the last 500 ms. The viewers' lists use their own message loops and never reach it.

| Key | Effect |
|---|---|
| Characters | Typed at the cursor. Printable ASCII only. |
| Enter | Runs the line. It is logged as `> line` and kept in the history. |
| Up / Down | Walk the history, newest first. Down past the newest gives back the line you were typing. |
| Tab | Completes the command name at the cursor, or the name after `help` or `toggle`. Several matches extend to their common start, then list. |
| Left / Right, Home / End | Move the cursor. |
| Backspace / Delete | Remove before / at the cursor. |
| Ctrl+U | Empty the line. |
| Ctrl+L | Empty the log. |
| PgUp / PgDn | Scroll the log half a panel. Ctrl+Home goes to the oldest line, Ctrl+End to the newest. |
| Escape | Close. The line is kept for next time. |

The history keeps 32 lines of up to 95 characters, for the process. A line equal to the newest entry is not added again.

## Commands

A line is a command name and its arguments, separated by spaces. Double quotes keep spaces inside one argument. `;` separates commands on one line. `//` starts a comment, and so does a `#` at the start of a command. Names are not case sensitive. `help` lists every name. `help name` explains one. `find word` searches names and help text.

A variable prints its value when typed alone, and takes a new one as an argument. A number is clamped to the range. An on/off switch takes `on`, `off`, `1`, `0`, `yes`, `no`, or `toggle`, and `toggle name` does the same. Every variable prints what it holds after the change.

| Variable | Range | Effect |
|---|---|---|
| `tcl` | 0/1 | Collision. 1: the camera is a body that walks on floors, stops at walls, climbs stairs and falls under gravity; Q and E do nothing. 0 (default): it flies free. `tcl` alone flips it, as Quake's `noclip` does (`cmd_toggles`); every other switch alone says what it is. Only where the program gave the console its camera (GFALL, LEVELFALL's view). See `docs/collision.md`. |
| `population` | 0/1 | Walkers come and go on their own (a settlement's people, `docs/entities.md`). 1 (default); 0: none come, and those about go once out of sight. `population` alone flips it. |
| `spritepoint` | 0/1 | Sprites (flats, people, flora) point sampled: crisp texels, as Daggerfall drew them. 1 (default); 0 bilinear, as walls are. See `docs/entities.md`. |
| `fpu24` | 0/1 | The render passes at the x87's 24-bit precision: faster divides, the same pictures. 1 (default); 0 to compare in the profile panel. See `docs/glide.md`, The FPU. |
| `flatlean` | 0/1 | Flats tilt with the view looking up or down, up to 50 degrees, about their centre: their bottoms leave the floor and their tops go into what stands behind. Off (default), they stand upright facing the camera's yaw (`docs/sprites.md`, Upright). `flatlean` alone flips it. |
| `flora` | 0/1 | A streamed world's trees and rocks (the flats with a sight, `Flat.sight`). `flora` alone flips it. Default on. |
| `floradensity` | 0..100 | The percent of the flora that stood drawn, by each one's rank (`Flat.thin`); no reload. Whole within 1024 of the camera, falling to a third of it at the flora's sight (`docs/streaming.md`, Flora). 60 (default); 100 all that stood within 1024, at Daggerfall Unity's chances up to 192 a chunk. |
| `florasight` | 0..far max | Units across the ground the flora is drawn within. 0 (default): each place's own, 3072. |
| `fov` | 45..120 | Horizontal field of view. Default 75. |
| `far` | 16..16384 | Far clip in world units. Default 1400. LEVELFALL starts at 8192. |
| `fog` | on/off | Distance fog. |
| `cull` | on/off | Off lists every model and sprite. |
| `occlude` | on/off | Off keeps the frustum and skips the occlusion step, to compare a frame. Default on. See `docs/culling.md`. |
| `occrest` | on/off | On, the occlusion cells are built only one frame in 8 once 16 built frames in a row hid fewer faces than were written into them, and every frame again when one pays; never while the automap marks what is seen. Off builds them every frame. Default on. See `docs/culling.md`, When occlusion does not pay. |
| `covers` | on/off | Washes the occlusion cells of the last frame green. A model or sprite whose box lands only on green, and is behind it, was not drawn. Default off. |
| `faces` | on/off | Off draws ARCH3D faces the normal would drop. |
| `vertcache` | on/off | On (default) turns each corner of a model to the view once, however many faces share it; off works every face's corners out again, the same picture (`docs/glide.md`, Corners once a model). |
| `nearfirst` | on/off | On (default) draws the frame's models nearest first and the ground last, so hidden pixels fail the depth test; off draws in the place's order (`docs/culling.md`, The order they are drawn in). |
| `vsync` | on/off | On waits for the retrace on each swap. Default on. |
| `wbuffer` | on/off | On is the W-buffer, depth from 1/w. Off is the 16-bit Z-buffer, to compare. Default on. See `docs/glide.md`. |
| `texcap` | 0..16384 | Debug only. TMU0 holds at most this many KB, as a smaller card would: `texcap 2048` shows on a 4 MB card what a 2 MB Voodoo 1 gets. A change sends the level again. `texmem` says when it is on. Default 0, the card's own. See `docs/memory.md`. |
| `mipmap` | on/off | On uploads mip chains, off single levels. Both are budgeted to fit the card. A change sends the level again on the next frame. Default on. See `docs/glide.md`. |
| `texdetail` | 0..2 | Walls' and the land's pictures (opaque): 0 Low, a quarter of the side; 1 Medium, half; 2 High, full size (default). A floor on the mip chain; the smaller levels stay. Shows on the next frame: a place loaded whole is sent again, a stream's pictures made again in place. See `docs/memory.md`, Detail. |
| `spritedetail` | 0..2 | The same for sprites (cutouts): flats, creatures, people, flora. The weapon, the HUD and the screens (`pic.c`) never change. Default 2. |
| `mipmmx` | 0/1 | Optional original-MMX mip averaging for later builds. Default 1 when supported; 0 forces C. Reports 0 without MMX. Stored chains are kept; toggle `mipmap` across frames to rebuild a whole place for comparison. See `docs/glide.md`, Runtime mip averaging. |
| `mippackmmx` | 0/1 | Optional original-MMX RGBA-to-1555 cutout packing for later builds, independent of `mipmmx`. Default 1 when supported; 0 forces C. Reports 0 without MMX. Stored pictures are kept; the full-level indexed palette shortcut stays in use. See `docs/glide.md`, Runtime cutout packing. |
| `mipboxmmx` | 0/1 | Optional original-MMX indexed block sums, independent of averaging/packing switches. Default 1 when supported; 0 forces C. Affects newly reduced, uncached ground tiles; stored tiles/pictures remain. Tiny boxes stay scalar. See `docs/streaming.md`, Indexed block averaging. |
| `lights` | on/off | Dungeon lights: ambient tint and light decals. Off draws every place full bright. Default on. See `docs/lighting.md`. |
| `ambient` | 0..255 | Brightness away from lights in a lit place. Default 112. |
| `lightrange` | 1..8 | How many times its radius a light reaches. Cuts the decals again. Default 3. |
| `timescale` | 0..2000 | Game seconds a real second. Default 12; 0 stops the clock. A game that drives the clock (`clock_set_driven`) reads it to pace its own time. |
| `sky` | on/off | The sky behind an outdoor place. Off draws on the viewer's background. Default on. |
| `weathersim` | on/off | Outdoors the weather sets the far clip and the fog: a long hazy view on a clear day, a short one in rain, snow or fog, shorter at night. `far` becomes the ceiling. Default off. See `docs/weather.md`. |
| `daylight` | on/off | Sun and moon light outdoors, and the street lamps. Off draws outdoors full bright. Default on. |
| `lightshadow` | 0, 1 | A light does not reach through a floor or a wall (`docs/lighting.md`). Cuts the decals again. Default 1. |
| `lightview` | 0..2048 | Squares and rings for the lights within this many units of the camera, the 64 nearest: yellow when its decals were drawn, orange when not. 0 (default) is off; 1 to 63 hold nothing, so they turn it on at 512. |
| `planar` | on/off | On sends each face as one planar polygon, when `glide2x.dll` has `grDrawPlanarPolygonVertexList`. Off sends its triangles. Reads off when the DLL lacks it. Default on. |
| `hud` | on/off | GFALL's position and fps corners. LEVELFALL draws its own panels and turns this off in the view. |
| `hudfps` | on/off | The HUD's fps corner alone, drawn while `hud` is on. F3 flips it too. Default on. |
| `fps` | on/off | The fps counter, drawn with the HUD off and over a game's menu too, in the same box as the HUD's corner (once when both are on). A game turns it on itself (`gfx_set_fps_counter`, GFALL's Gameplay tab). Default off. See `docs/glide.md`, The frame's pace. |
| `swapahead` | 0..3 | Swaps the card may hold queued after one is sent. 1 (default) lets the CPU make one frame while the card draws the last; 0 waits for each; 3 is the driver's own depth. See `docs/glide.md`, Frames queued. |
| `fps_limit` | 0..240 | Frames a second at most, the swap waiting asleep for its time. 0 (default) is off; 1 to 19 are held to 20, as the sound is refilled from the frame. With vsync on, a limit at or above the refresh waits for nothing. |
| `logfile` | on/off | Copies the log to `console.log` beside the program. See Log. |

`vsync` matters when reading the fps. The card runs at 60 Hz with two colour buffers. A third does not fit in a Voodoo 1's 2 MB frame buffer at 640x480 with depth. With vsync on, a frame that takes 17 ms waits for the next retrace and shows at 30 fps, so the counter's half-second average reads values such as 35 or 45 when frames alternate between one and two retraces. With vsync off the swap is immediate, the picture tears, and the counter reads what the scene costs. Use `vsync off` and `stats` to time a view.

| Command | Effect |
|---|---|
| `quit`, `qqq`, `exit` | Leave the program, as the title-bar cross does. In RENDERFALL and LEVELFALL this leaves from the view too, not just back to the list. |
| `stats` | Frame time: mean and worst over the last whole second of world frames, swap to swap, with the vsync state. Then models, sprites, and faces drawn on the last world frame, faces turned away, the occlusion counts (`occluders`, faces written into the cells, and the boxes they hid), the lights, outdoors the hour and how lit the lamps are, and the view variables. |
| `pos` | Camera position, and yaw and pitch in degrees. |
| `stuck` | With collision on, moves the body to the nearest free place with a floor, or back to where it last stood. See `docs/collision.md`. |
| `weather [kind|auto|on|off]` | The weather now, where it is coming from, the next roll, and its values. A kind (`sunny`, `cloudy`, `overcast`, `fog`, `rain`, `thunder`, `snow`) holds it, blending to it; `auto` gives it back to the odds; `off` draws clear weather. See `docs/weather.md`. |
| `time [hh:mm]` | The world clock and its timescale; with an hour, sets it: `time 21`, `time 6:45`. The clock runs only while the world draws, so it stops while the console is open. See `docs/daylight.md`. |
| `setpos x y z [yaw [pitch]]` | Moves the camera. Whole world units and degrees. Works where the program gave the console its camera: GFALL and LEVELFALL's view. RENDERFALL orbits a model and offers none. |
| `screenshot [name]` | Writes the current picture as a 24-bit BMP beside the program, not inside `ARENA2`. `.bmp` is added when it is missing. A file of that name is replaced. No name uses the F12 name. |
| `exec file` | Runs the commands in a file beside the program, as if typed, without echoing them. `.cfg` is added when the name has no dot. A file may exec another, four deep. Up to 4095 bytes are read. |
| `glinfo` | The `glide2x.dll` path and export spelling, the board, the frame buffer and TMU sizes and revisions, the mode (depth buffer, vsync, planar polygons), and the texture room. |
| `texmem` | Pictures on the card, their bytes, how many did not fit, whether they are chains, how many the budget shrank, and the TMU room left. |
| `mem` | Bytes allocated on the engine's main and temp heaps, and the machine's free physical memory. |
| `log [error|warn|info|debug]` | How much the engine logs. Default `info`. |
| `version [on|off]` | Prints the compile stamp, `build YYYY-MM-DDTHH:MM:SS`, the local time of the link. on/off sets whether it is drawn in the bottom left. Default on. |
| `echo text` | Prints the text. |
| `history` | The lines typed, oldest first. |
| `clear` | Empties the log. |
| `help [name]`, `find word` | See above. |
| `sndinfo`, `sndlist`, `sndview`, `song`, `play`, `musdev`, `sound`, `sndvol`, `sndmuffle`, `sndrate`, `snddrv`, `sndmmx`, `music`, `musvol`, `musvoices` | The sound and the music: see `docs/sound.md`. |
| `prof [log [label]]` | Where the frame's time goes, by stage: see `docs/profile.md`. `log` writes the table, with the mode, vsync, the frames a second and where the camera stands, to a file of its own beside the program, `prof_YYYY-MM-DDTHHMMSS[_label].log` (the stamp as screenshots have it). |
| `date`, `season` | The calendar and the season a town is drawn in: see `docs/daylight.md`. |
| `mapreveal` | Every model of the place on its automap, as if walked: see `docs/automap.md`. |
| `useview`, `uselist`, `locks` | What can be used, and the doors' locks: see `docs/interact.md`. |
| `water` | Water's surface drawn, and the eye under it in its colour (on; alone it flips); 0 draws a place as if dry. See `docs/water.md`. |
| `trigview` | The triggers within this many units (0 off, 1 is 512): how each goes off, what it does, a teleport's target, the game's numbers. See `docs/interact.md`. |

`autoexec.cfg` beside the program runs on the first frame, when the device is open, if it exists. A missing file is silent, except for a debug line. For example:

```
// timing a view on the 233
vsync off; far 2800
logfile on
```

## Log

`log_print(level, fmt, ...)` and `log_text(level, s)` append one line. A line at `LOG_PRINT` is a console reply and is always kept. `LOG_ERROR`, `LOG_WARN`, `LOG_INFO`, and `LOG_DEBUG` are kept only up to the level `log` chose. A line above the level costs one compare, so a debug line need not be guarded. Error and warning lines start with `error: ` and `warning: `. The formatter is a `printf` subset: `%d %i %u %x %c %s %f %%`, `-` and `0` flags, a width, and a precision. `%f` takes at most four decimals. It is not used per frame.

The ring is 256 lines of 95 characters, static. Past that, the oldest line is dropped. A longer line is cut, not wrapped. Tabs and newlines inside a line become spaces. Write one line per call. Do not log from a per-frame loop except on a change of state, as the draw cap warning does.

What the engine logs:

| Level | When |
|---|---|
| error | `glide2x.dll` missing, an entry point missing, no board, `grSstWinOpen` failed, the palette or texture count rejected, an allocation that failed (with its size and heap), `logfile` unable to write. |
| warn | Pictures that did not fit on the card. A visible list that reached `DRAW_VIS_MAX`: once when it does, again only after it drops below. An `exec` file cut at 4095 bytes or nested too deep. |
| info | The `glide2x.dll` path and export spelling, the board, the mode and texture room when the device opens. Each level's models, blocks, sprites, and pictures, and how many pictures went on the card. Each `exec`. |
| debug | A world frame that took over 100 ms, at most once a second. A missing `autoexec.cfg`. |

`logfile on` writes `console.log` beside the program. It replaces the old file, writes the compile stamp, then every line already in the ring, oldest first, so the Glide start-up is in the file even when `autoexec.cfg` turns it on. From then on every kept line is written as it is logged. There is no flush per line: Windows keeps written data when the program dies, and a flush is a disk wait on Windows 98. LEVELFALL and RENDERFALL also keep their own `levelfall.log` and `renderfall.log`. Those are the viewers' records, not this log.

The grab is one 640 by 480 picture, 16 bits per pixel, allocated on the main heap the first time the console opens and kept. See `docs/memory.md`.

## Screenshots

F12 takes the same picture as `screenshot` without opening the console. The file is `screenshot_YYYY-MM-DDTHHMMSS.bmp`, 24-hour local time, year through second. A second press in that same second replaces the file.

The name is drawn at the top right as `name taken...`. It stays solid for about 700 ms, then fades out over about 1.2 s. The saved BMP is the frame that was already on screen, so the note itself is not in that file.

The read is one 640 by 480 picture at 16 bits, allocated with `mem_keep` on the first shot and kept, so it outlives a viewer's temp heap. The buffer's first row is the top of the glass. The BMP stores the bottom row first, so the file is written from the last row upward. Rows are expanded to 24-bit as they are written. The note's plate uses the same box as the glyphs: `ui_string` takes the top of the line, and the plate's bottom is one line below that. See `docs/memory.md`.

LEVELFALL also flips `cull`, `occlude`, `covers`, `faces`, and `fog` with F5 to F9, without opening the console, so the frame changes as you watch, and its `draw` panel uses these command names. Its F12 also writes a bookmark to `levelfall.log`. See `docs/viewers.md`.

`fov`, `cull` and `occlude` change the cull in `docs/culling.md`. Pictures are one full image each. See `docs/memory.md`.

## The world stands still

While the console is open `draw_frame` runs none of the world: the clock, the weather, the walker, the doors and levers, the flames' frames. `gfx_paused` says so to the game, whose own simulation (LEVELFALL's townspeople, `docs/entities.md`) skips its step too. A game's screens have a pause of their own, `gfx_set_pause(1)`: the same stillness, `gfx_paused` saying so, but the frame still drawn under the screen and the keys still reaching `input_read` (`docs/input.md`). Loading (the stream) does not stand still: it changes nothing the player sees until the console shuts.

## Game commands added 2026-11-27

`gold <amount>` adds that much gold to the player (a negative amount takes it, to 0; the total stops at 100,000,000, what a save accepts). Registered with the other cheats (`tgm`) in `play/cheats.c`.

`waterdrift 0/1` (on by default) draws the water's surface with its drifting ripple (`docs/water.md`, Water that moves) or flat; `shadows 0/1` (on by default) draws the entities' blob shadows (`docs/sprites.md`, Blob shadows). Both are engine switches in `concmds.c`.

`wait hh:mm [day month]` passes the game's time to the next such hour, or that hour of a day of the year (day 1..30, month 1..12; this year or the next), as a rest passes it (`state_pass_minutes`: the quests, the weather, the region's days). At most a year; the clock never goes back. A time it cannot read (no `:`, an hour past 23 or a minute past 59, anything after the minutes) passes nothing and prints the usage. The engine's `time` and `date` set the engine's clock, which GFALL drives from its own minutes, so they do not move the game. For the playtest's mornings, haunted nights and eclipse days (`docs/game-additions.md`), in `play/cheats.c`.
