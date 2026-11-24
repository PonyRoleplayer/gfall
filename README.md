# gfall

A recreation of Daggerfall for Windows 98 on period hardware (a Pentium MMX 233, 64 MB, a Voodoo 1, an AWE64), drawn with Glide 2 and built from Linux. It is a from-scratch game written for the 90s, not a port of the original source: `GFALL.EXE` plays from character creation through Privateer's Hold into the streamed world, with towns and houses, combat, magic, quests, people and law, the princes, movies and saves. FALL.EXE's matching decompilation (kept apart) is the rulebook. The disc does not carry `glide2x.dll`; the guest uses the 3dfx driver already installed on the machine, and the game data (`ARENA2`) is not on the disc either: put it beside the executables.

| Program | What it is |
| --- | --- |
| `GFALL.EXE` | the game |
| `LEVELFALL.EXE` | the diagnostic viewer: every dungeon and town, and the whole streamed world |
| `RENDERFALL.EXE` | the ARCH3D model list and viewer |
| `DATFALL.EXE` | a read-only construction set for the data files (a normal window, no Glide) |
| `SPINTRI.EXE` | the Glide text demo |
| `PONY97.EXE` | a small embedded-model Glide turntable (`docs/pony97.md`) |

Where to read: `AGENTS.md` (the rules for anyone changing the code), `docs/architecture.md` (the layers), `docs/game.md` (the design), `docs/game-roadmap.md` (what is missing) and `docs/game-later.md` (known gaps, and what was closed).

## Build

From the repo root:

```
sh tools/check-deps
make
```

`make` runs that check again, runs every test and builds the discs.

| Command | Result |
| --- | --- |
| `make` / `make all` | the layer check, the dependency check, every host test, the Win98 executables and their checks, and the discs `build/spintri.iso`, `build/gfall.iso` and `build/pony97.iso`. Run it clean before a commit. |
| `make hostcheck` | the native tests only: no Windows, no Glide. Writes `build/*.ppm` and `build/*.wav`. |
| `make gfall-host` | the game's own suites alone. |
| `make gfall-check` | `build/GFALL.EXE`, cross-built and checked (PE32, only KERNEL32 and USER32 imported, no SSE). `make renderfall-check`, `levelfall-check`, `datfall-check` and `pony97-check` do the same for the others. |
| `make layers` | the layer rule alone: no file includes a layer above its own. |
| `make clean` | deletes `build/`. |

`make hostcheck` needs `gcc`, `make`, and `daggerfall/DAGGER/ARENA2`. A full `make` also needs the i686 MinGW cross compiler, `i686-w64-mingw32-objdump`, `xorriso`, and `file`. If something is missing, `sh tools/check-deps` names it and the Debian package. `sh tools/check-deps host` checks the native test only.

On Debian or Ubuntu:

```
sudo apt install build-essential file gcc-mingw-w64-i686 binutils-mingw-w64-i686 xorriso
```

## Run

Mount `build/gfall.iso` and run `D:\GFALL.EXE` (or `D:\LEVELFALL.EXE`, `D:\RENDERFALL.EXE`, `D:\DATFALL.EXE`; `build/spintri.iso` has `D:\SPINTRI.EXE`). The disc does not carry `ARENA2`: put that directory beside the exe, and the programs read it from there. Escape opens the game's menu (it quits the viewers).

**GFALL's controls** (all rebindable; `docs/input.md` has the whole table). Two schemes: *Cursor*, with a free pointer for the HUD (Tab toggles it), and *View*, the modern mouselook, where W A S D move with acceleration and wall sliding, the mouse looks, and a bow is drawn by holding the button and loosed by releasing it. Shift sprints, Space jumps, Ctrl crouches, E uses, I opens the inventory, C the character sheet, M the map, V the travel map, R rests, T mounts or dismounts, B opens the spellbook, Q readies the last spell again, H swaps hands, Alt looks freely, and the key left of 1 opens the engine console (`docs/console.md`; `stuck` moves you to the nearest free place). Saves go to `gfall\saves` beside the executable; preferences to `gfall\settings.cfg`.

`D:\RENDERFALL.EXE` sits on the same disc. It lists every record in `ARCH3D.BSA` from the `ARENA2` tree beside the exe. Enter (or a double-click) loads that one model. Faces use the texture archive and record stored on the face. A face whose texture did not load is flat magenta.

| Where | Key | Action |
| --- | --- | --- |
| List | Up / Down, Home / End | Move through the model ids. |
| List | Enter, or double-click | Open the selected model. |
| List | Esc | Quit. |
| View | Left drag, arrow keys | Pan around the centered model. Releasing them leaves it where it is. |
| View | Right drag, W / S, PgUp / PgDn | Zoom. |
| View | R | Center the camera again. |
| View | G | Show or hide the scale grid. |
| View | F | Turn distance fog on or off. |
| View | F1 | Show or hide the instruction message. |
| View | Esc | Close Glide and return to the list. |

The list line is the record id and its size in bytes. `renderfall.log` is written next to the exe. So is `renderfall.cfg`. A missing file is written with the defaults, one `key=value` per line. `background=128,128,128` tints the clear (and the fog). `grid=1` draws the scale planes, `grid=0` hides them. `fog=1` uses the distance table, `fog=0` turns it off. A line that is absent leaves that setting at its default (fog on). F changes fog until the program quits; the file is read only at startup.

`D:\LEVELFALL.EXE` indexes every indoor and outdoor place at startup (a `MAPDITEM` dungeon, or a `MAPPITEM` location of `RMB` blocks). Type in the find box; a full name selects that place. The Show box limits the list to indoors or outdoors. Enter or a double-click loads the selection. Indoors start on editor marker 10 when the entrance block has one, otherwise on the entrance block's first marker, otherwise at the center of the bounds. Outdoors start above the roofs, looking down.

| Where | Key | Action |
| --- | --- | --- |
| List | Type | Filter by name. An exact name is selected. |
| List | Up / Down | Move the selection. From the find box too. |
| List | Show | All, indoors, or outdoors. |
| List | Enter, or double-click | Open the selected place. |
| List | Esc | Clear the find box. Quit when it is already empty. |
| List | Title-bar cross | Quit. |
| View | Mouse | Look. |
| View | W / S, Up / Down | Fly along the aim, including up and down when the camera is pitched. |
| View | A / D | Strafe left and right. |
| View | Left / Right | Turn. |
| View | PgUp / PgDn | Look up toward the sky, or down, without moving. |
| View | Wheel | Forward narrows the field of view. Back widens it. |
| View | Shift | Fly faster. |
| View | F1 | Show or hide the detail card. The bars stay up. |
| View | Esc | Close Glide and return to the list. |

The columns are kind, the region file number (`017` is the file that holds Privateer's Hold and the city of Daggerfall), the name, and the block count. Click a column header to sort. `levelfall.log` is written next to the exe. So is `levelfall.cfg`, the first time the program runs, if that folder can be written. The disc does not carry a cfg. The written defaults are `background=128,128,128`, `fog=1`, and `far=8192`. `far` is how far geometry is drawn, in world units. The engine otherwise stops at 1400, and will not go past 16384. `fog 0` turns distance fog off for the next launch. A large town loads. Faces near the camera use the real texture. Faces farther than about 8192 units, or past what the 2MB texture card can hold, stay a 16 by 16 stand-in until you fly closer. While a place is open, titled panels name the place, the camera, the block under it, and what the frame is drawing. F1 adds the record, the draw state, and the keys. Format notes are in `docs/dungeons.md`, `docs/viewers.md`, and `docs/memory.md`.

Glide still has to come from the 3dfx driver already installed on the machine. If `glide2x.dll` is missing, the list still opens and the log names the failure when you press Enter; the desktop is restored. A black view with a good log line means the mesh loaded and the camera is on it: press R, or pick another id. Magenta faces are missing `TEXTURE.###` records, not a skipped polygon. Do not copy `glide2x.dll` onto either disc. The system driver is the one that draws the 3dfx splash.
