# GFALL

See [architecture.md](architecture.md) for current source ownership and paths.
The early slice plans below describe the original layout.

The current [missing-work list and target playtest checklist](game-roadmap.md#what-is-still-missing)
are recorded at the top of the full continuation plan. They distinguish the
implemented Hold slice, including combat and Rest, from the systems still to build.

A second program, `GFALL.EXE`, beside GFALL. It starts a new character through the menus FALL.EXE uses, then walks Privateer's Hold on foot with that executable's HUD, cursor, and movement rules. The byte-matched decompilation at `/home/shade/git/daggerfall-decomp` (FALL.EXE 1.07.213) is the authority for those rules, including the bugs named below. The gfall engine draws, collides, loads Glide, and reads the files. Nothing from XnGine is ported: not `src/xngine/`, `src/xngine_c/`, or `src/engine/` of the decomp.

The original slice-1 plan is retained below as history; current implementation
and verification are described in the dated status sections, through Pile clicks,
creature variants and Rest. GFALL's design stays in `docs/game.md`.

## Current layout

The play layer is grouped by gameplay responsibility. The app adapters are
split into buildings, people, quests, screen and world, with startup in
`apps/gfall/boot.c`. Host tests and the Win98 app link the same adapters.
See [architecture.md](architecture.md) for ownership and where to put constants.

## Current build and verification

Build the Windows program with `make gfall-check`, run its focused native suite
with `make gfall-host`, or build and validate all programs with `make all`.
`build/gfall.iso` contains GFALL.EXE; game data and the system Glide driver stay
on the target machine. GFALL's runtime files are `gfall/settings.cfg` and
`gfall/saves/S0001.SAV` onward beside the executable. God mode is the process-local
console command `tgm`.

The 2026-11-08 implementation passed focused GFALL tests, full hostcheck,
fresh-process save restores, layer checks, Win98/Pentium executable validation
and GFALL's stack-probe check. The user has exercised saving/loading and reported
improved audio on the target. Remaining target acceptance and full-game work are
listed in the roadmap; host results do not establish target appearance or speed.

## 1. What done means

A player can do all of this on the host tests and, for the picture and the doors, on the Win98 build:

1. Boot to the classic title. The keys are `L`, `S`, and `E` (`title_menu` in `src/hand/func_0003A3CE.c`, the key list noted there as "LSE"). `S` or a click in (74,100)–(217,112) starts a new game. `E`, Escape, or a click in (125,145)–(165,158) quits. `L` or a click in (72,46)–(217,58) opens the real six-slot GFALL load screen (see the current Options/save section below).
2. Character creation follows the path `tools/scenarios/newgame.txt` drives, and accepts the same clicks: province picked by the colour under the cursor on the map image, the race's confirm text (TEXT.RSC record `2000 + index`), gender, a class chosen from the list (the acceptance character is a male Breton Battlemage), the generated background, the reputation summary, a typed name, face OK, ten bonus points into one attribute, six bonus points in each skill group, reflexes left at average, summary OK. Escape on the province map returns to the title. Gold is set to 100 before the background, as `title_menu` does. The class questions, the class maker, and the biography questions are on those screens so the other button is not dead; the acceptance test is the list and the generated background.
3. The intro VID is not played. `newgame.txt` skips it with Escape. From the summary's OK the game grants starting equipment (`chargen_give_starting_equipment` in `src/lifted/intro.c`) and lands in Privateer's Hold.
4. The landing is the decomp's, not a cleaned one. `dungeon_load` (`src/lifted/maplogic.c`) stands on editor marker 8. `newgame_place_player` (`src/lifted/init.c`) then moves to the nearest editor marker 6 when any exist. `world_start` already returns marker 8, else 10, and is not changed. The app applies the marker-6 rule on top.
5. On foot in the hold, with the classic HUD bar up: portrait, three vital bars, compass, interaction-mode icon. The mouse is the cursor scheme (`mouse_control_mode` 0): a 3 by 3 steer grid while the left button is held, arrows doing the same regions, the arrow drawn on the bar. View mode (`mouse_control_mode` 1) is reachable from Options and looks with the mouse.
6. Doors and levers in the hold open in grab mode by the cursor ray (right button while the weapon is sheathed). The centre-activate key does the same from the crosshair. Info, steal, and talk change the mode byte, the icon, and the status line. They do not open talk, shop, or crime screens.
7. Health, fatigue, and magicka are real numbers. A jump spends 11 fatigue. A hard landing applies the classic fall-damage expression. The bars use `hud_draw`'s integer expression.
8. Options (Escape, or the options strip) shows Continue, Exit Game, the fullscreen bit, the head-bob bit (stored; the bob offset may be a later edit in the same movement file), and Cursor versus View. Continue returns to the hold with the world stilled while the screen was up.

The original slice did not include these screens. Inventory, the sheet and spellbook are now implemented below; rest, the automap, the travel map, transport, the status pop-up, combat, creature AI and the quest machine remain for later slices. A click on those buttons plays click sound 203, sets the status line where the decomp does, and leaves the world as it was. Weapon-ready flips the flag and plays the equipped weapon's sound; it does not draw a swing. Creatures are placed and their pictures load. They do not wake, chase, or strike.

`title_menu` calls `quests_start_initial` after the landing. Slice 1 does not run quests. The owner of `play/title.c` reads that function once: if it puts a message on screen before the player can walk, that one box is slice 1 and is named in the module comment; if it only sets flags, it is skipped and the comment says so.

## 2. Authority

Cite the decomp. Do not paste lifted functions into this repo. The lifter's pointer casts are not bugs to keep. One example, so it is not copied: `click_activate` in `src/lifted/intrface.c` picks at the cursor, and in cursor mode the pick is six pixels down and right of `mouse_x`/`mouse_y` (the hotspot). The Y argument is written as a cast of an address. Implement the hotspot. Do not pass a pointer as a coordinate.

| Behavior | Decomp |
| --- | --- |
| Title, race map, class list, background, name, then the dungeon | `src/hand/func_0003A3CE.c` `title_menu` |
| Where a new game stands | `src/lifted/init.c` `newgame_place_player`; `src/lifted/maplogic.c` `dungeon_load` |
| Starting items | `src/lifted/intro.c` `chargen_give_starting_equipment` |
| HUD draw, vital bars, portrait overlay | `src/hand/func_0005CE17.c` `hud_draw`; `src/hand/func_0005D151.c` `hud_draw_compass`; `src/hand/func_0005DB95.c` `hud_draw_heading_strip` |
| HUD clicks | `src/lifted/icons.c` `hud_update`, `hud_buttons_click`, `hud_portrait_overlay_index` |
| Button table | `config/names.csv` rows for `hud_buttons` (confirmed): 11 rects, strict `>` / `<` |
| Mode cycle | `src/hand/run_00042F0F.c` `interaction_mode_cycle`: `(mode + step) & 3`, then a status line |
| Steer keys and the 3 by 3 grid | `src/lifted/intrface.c` `intrface_key_region`, `intrface_set_regions`, `player_movement_update`; `docs/state.md` "Input, movement and the interface"; `docs/play.md` |
| Activate | `src/lifted/intrface.c` `click_activate` |
| Jump speed | `src/lifted/intrface.c` `player_compute_jump_velocity` |
| Options shell | `src/lifted/options.c` `options_frame`, `options_draw` |
| What the keys are by default | `docs/play.md` "Keys"; the 38-action `key_map` (`docs/state.md`, address `D_00195EB0`) |

XnGine calls in those files (`xn_draw_image`, `xn_mouse_poll_clamped`, `engine_pick_object`, `xn_render_frame`, VID playback) are replaced by the gfall calls in section 7. Do not reimplement them.

`kludge_fix_dungeon_door` runs inside the decomp's `dungeon_load`. Slice 1's doors are the ones `world_load` already builds. That kludge is not re-coded, and `doors.c` is not edited to match it. If a hold door disagrees with the decomp, write it down; do not change the shared door builder in this slice.

## 3. Ordered steps

ENGINE goes first and is short: confirm section 7, report "no engine change", and stop. GAME must not start the Makefile until that report is in, so a real gap can land before the exe is wired. The pure functions in steps 2–4 do not need the exe and can be written during the review.

1. ENGINE reads section 7 against the headers and reports to the supervisor. No source edit on a confirmation.
2. GAME: host-tested pure functions. Steer regions and key-to-region (`play/input/steer.c`). Vital-bar height, fall damage, jump speed and the 11-point fatigue cost (`play/character/vitals.c`). HUD hit tests with the strict inequalities (`play/ui/hud.c`). Title and option hit tests (`play/title.c`, `play/ui/options.c`). Marker-6 choice given a plain list of marker ids and positions (`places/place.c`).
3. GAME: character record and chargen state machine (`play/character/chargen.c`, `tables/tables.c`), driven by scripted clicks in the host test, including the Battlemage path and Escape back to the title. No pictures yet: the test feeds classic 320×200 coordinates and reads the mode and the character.
4. GAME: movement policy on top of `body` (`play/input/move.c`). Host test on a fake scene the engine's body tests already know how to build, or on the hold if `make hostcheck` can see ARENA2 (it can: hostcheck already loads the hold). Walk, stop at a wall, jump, land, crouch. Creatures are not stepped.
5. GAME, after step 1: `apps/gfall/seam.c` and `apps/gfall/main.c`, and the Makefile target in section 6. `make gfall-check` passes the PE check. `make hostcheck` still passes, including the new file.
6. GAME: draw the title, chargen, HUD, and options through `pic_*`, with the seam loading the IMG, CIF, BSS, and font bytes. Fullscreen bit hides the bar and uses the heading strip. Cursor mode and view mode both work in the hold. A door in grab mode swings.
7. Supervisor accepts slice 1 when section 1 is true. Nobody commits unless the user asks.

## 4. GAME engineer

Owns `src/game/gfall/` and `apps/gfall/`. Does not edit `src/engine/`, `src/game/dagger/`, `apps/gfall/`, or `docs/pony97.md`. Does not include a dagger header from anywhere under `src/game/gfall/`.

Fill the stubs. Do not add a second tree. `formats/formats.c` stays empty apart from its startup: slice 1 has no format parser of its own.

### Files

| File | Decomp behavior | Engine calls |
| --- | --- | --- |
| `apps/gfall/main.c` | The frame loop only. Window, `input_read`, `gfall` frame, `gfx_frame`. | Same shape as `apps/gfall/main.c` and `apps/pony97/main.c`: `WinMainCRTStartup` via `win_startup`, `mem_init`, dt from the performance counter clamped to a tenth. |
| `apps/gfall/seam.c` | The only translation unit that includes dagger. Loads the hold, pictures, classes, race text, the click sound, and editor markers. | See section 5. |
| `play/play.c` | Which screen has the input. World runs only in mode 0. | `gfx_set_pause` while a screen is up. `gfx_set_extra` draws the HUD. `hud_set(0)` so the engine's position line stays off. `gfx_set_use_key(0)` so E is not "use". |
| `play/ui/screen.c` | Classic 320×200, origin top-left, over the view. | `docs/pictures.md`: a 320×200 picture at 2× is `pic_draw(id, 0, 440, 640, 400)` on 640×480. Mouse hits divide back into classic pixels, letterbox included. |
| `play/title.c` | `title_menu` through the race map's return to the title, the load button, and exit. | `gfx_prepare(0)`, `gfx_frame(cam, 0)`, `input_set_pointer(1)`, `input_pointer`. |
| `play/character/chargen.c` | The rest of `title_menu`: gender, class list, generated background, name, face, attributes, skills, reflexes, summary. | Pictures and `smallfont` pixels handed in by the seam. Clicks are classic coordinates. |
| `tables/tables.c` | The class and race fields chargen and the jump formula read. Plain structs the seam fills. | None. |
| `play/character/kit.c` | `chargen_give_starting_equipment`. Gold is already 100. | None. No inventory screen. |
| `places/place.c` | Marker 6 after marker 8. | None. The seam passes `{record, x, y, z}`. |
| `play/ui/hud.c` | `hud_draw`, `hud_update`, `hud_buttons_click`, `hud_portrait_overlay_index`, `interaction_mode_cycle`. | `pic_draw` / `pic_draw_part` from `gfx_set_extra`. |
| `play/input/steer.c` | `intrface_set_regions`, `intrface_key_region`, the 3×3 grid in `docs/state.md`. | Reads `input_pointer` and the rebound actions. Does not look. |
| `play/input/move.c` | `player_movement_update` and `player_compute_jump_velocity`, on the engine body. | `body_init`, `body_place`, `body_step`, `body_jump`, `body_landed`, `body_set_size`, `rig_first`, `walker_set_game`. |
| `play/input/activate.c` | `click_activate` for a door, a lever, and a dungeon click that hits nothing. | `interact_request_use_from` along the ray through the hotspot or the centre. `camera_basis`, `camera_focal`, `df_view_w`, `df_view_h`. |
| `play/ui/options.c` | Continue, Exit, the two setting bits, Cursor/View. | `input_set_pointer` follows the mode. Fullscreen is `game_settings` bit 0, the same word `hud_draw` already tests. |
| `play/character/vitals.c` | The bar expression, fatigue max, fall damage, jump cost. | None. `play/ui/hud.c` and `play/input/move.c` call it. |
| `play/ui/msg.c` | The one status line `interaction_mode_cycle` and `hud_status_set` write. | `ui_string` or a `smallfont` blit into a picture. |

### HUD

`hud_buttons` is eleven rectangles on the 320×200 screen, hit with `mouse_x > x0 && mouse_x < x1 && mouse_y > y0 && mouse_y < y1`. From the confirmed names:

| Index | Rect (classic) | Click |
| --- | --- | --- |
| 0 | (5,159)–(41,194) portrait | Sheet. Slice 1: sound 203 only. |
| 1 | (83,154) spellbook | Spellbook. Sound only. |
| 2 | (131,154) mode | Left button `step +1`, right button `step -1`. `(mode + step) & 3`. Status line. |
| 3 | (178,154) inventory | Sound only. |
| 4 | (225,154) weapon | Toggle the ready flag. Play the weapon sound. No swing. |
| 5 | (83,177) magic item | Sound only. |
| 6 | (131,177) transport | Sound only. |
| 7 | (178,177) map | Left automap, right travel map. Sound only. |
| 8 | (225,177) rest | Sound only. |
| 9 | (71,154)–(82,199) options | Open options. |
| 10 | (274,154)–(319,199) status | Sound only. |

A press remembers the index. A release fires only on that same index, then plays sound 203 (`icons.c`). While the pointer is on the bar (`mouse_y >= 154`), the bar is shown, and no screen is up, steering from the mouse stops; a steer key still wins (`hud_update` returns 1 only when `steer_key_region` is −1). View mode with the cursor not active ignores bar clicks.

`hud_draw` (`src/hand/func_0005CE17.c`): with fullscreen off, blit the bar, the mode icon, the portrait overlay, the portrait centred near (23, 176), the compass. Vital bars are 4× up to 32 pixels, sitting on y 161, at x 49 / 57 / 65. Fullscreen (`view_flags` bit 0) skips the bar and the compass and draws the three bars at `x - 40`, plus `hud_draw_heading_strip`. Keep the integer expression as it associates, left to right, `<<` and `/` equal:

- health: `(((health << 8) / max_health) << 5) / 256`
- fatigue: max is `(STR + END) << 6`, then `(((fatigue << 8) / max) << 5) >> 8`
- magicka: numerator is `magicka + spell_points_bonus`, denominator is max magicka, same shape as health

The overlay is the whole panel (portrait and bars, `MCOL00I0.CIF`'s 66 x 36 at (5, 159)), drawn at its own size under the portrait and the live bars; the portrait is drawn at its own size too, never resampled (2026-12-02, `docs/fixed-bugs.md`). Portrait overlay from `hud_portrait_overlay_index`, first match: health under a tenth (frame 2), under a spell (frame 0), poisoned (frame 3), diseased (frame 1). Slice 1 has no spell, poison, or disease, so only the low-health frame can appear. Keep the order in the function anyway.

Compass frame is `(yaw & 0x7ff) >> 6` into `CMPA00I0.BSS` (`hud_draw_compass`). The weapon-ready and detect-arrow decorations are drawn when those flags are set. Detect stays clear. Ready shows its frames.

Pictures the seam should load, which this repo already reads: `TITL00I0.IMG` and the chargen screens `img_load` accepts, `MAIN00I0.IMG` / `MAIN01I0.IMG` (bar and mode icons), `MAIN03I0.IMG`–`MAIN05I0.IMG` (the three bars), `MAIN02I0.IMG` (magic-item list, unused beyond the click), `MCOL00I0.CIF` (portrait overlays), `CMPA00I0.BSS`, `COMPASS.IMG` and `COMPBOX.IMG` for the fullscreen strip, `ARROW.RAW` for the pointer. Confirm each name against the decomp's `disk_read_file` site before binding it. The decomp wins a disagreement.

### Controls

Forward, back and turn use the arrow keys. Ctrl with a turn is a slide. J jumps, D crouches, P runs, and Shift sprints. Page Up and Page Down are the float keys. Space activates the object at the centre of the view, and E aborts a spell. Ours: with no spell readied the Abort key (E) is the centre's use as well, so a player used to E for using things opens a door, a corpse or a pile with it; with a spell readied it aborts it and uses nothing (`play.c`, `abort_use`). On the loot page the use key (Activate or that Abort) puts the page away, as the Inventory key does; a shop's counter keeps Escape and Exit. A readies the weapon, and W opens the travel map. Rebind these actions on the Controls screen.

Regions, matching `intrface_key_region` and `docs/state.md`:

| Region | Cell | Keys |
| --- | --- | --- |
| 0 | forward-left | forward + turn left |
| 1 | forward | forward |
| 2 | forward-right | forward + turn right |
| 3 | turn left | turn left |
| 4 | centre | no key; the mouse stops here |
| 5 | turn right | turn right |
| 6 | slide left | slide left, or turn left + strafe |
| 7 | back | back |
| 8 | slide right | slide right, or turn right + strafe |

The grid is the 3D view, three by three (`intrface_set_regions`: width/3, height/3, plus the view's origin). The bar is not part of the grid. `hud_update` returning 1 skips the rest of `player_movement_update`, so the mouse does not also steer.

View mode uses `input_set_pointer(0)` while the cursor is inactive, so the mouse recentres and `mouse_dx` / `mouse_dy` keep coming. The game uses them for yaw and pitch, with pitch limited to ±80 degrees (`PITCH_LIMIT`). Save validation uses the same limit for the view, captured movement and Recall anchors. Forward/Reverse and Slide Left/Right combine independently. Turn Left/Right still turn, and holding the Slide modifier makes them strafe. Forward/Reverse default to Up/Down, Slide Left/Right to comma and period, and the Slide modifier to Ctrl. Rebind them on the Controls screen. Enter frees the HUD pointer and suspends mouse look while keyboard movement continues with the same controls.

Cursor mode stays on `input_set_pointer(1)` for the whole dungeon. The game draws the arrow. The engine must not also look.

### Movement

The engine body is the collider. +Y is up. Do not port `object_apply_gravity` or classic's Y sign.

`player_compute_jump_velocity`: `((SPD + STR) / 2) + 50`, then add `jumping * that / 100`. The decomp then negates and shifts left 8 because its velocity is in 1/256 and its jump is negative. Take the magnitude before that negate. Convert to engine units per second in one function in `play/input/move.c`, and host-test the integer magnitude and the conversion separately. Acrobat (`conditions` bit `0x10000`) doubles the impulse. Class flag bit 2 adds half again. Both use the integer magnitude. A jump from the ground spends 11 fatigue (`fatigue_add(-11)`) and sets airborne.

View walking accelerates toward a yaw-relative velocity, brakes on release, and turns more quickly when reversing. Diagonals share the same speed cap as straight movement. A jump carries takeoff momentum with a small amount of air steering. During ascent the body still sweeps against walls and risers, with approach momentum ready to carry it forward when it clears an edge. On the ground and during descent, View removes the inward component of velocity at wall contact so the player can keep moving along the wall. Swimming, levitation and climbing keep their own movement rules.

Hold Shift while moving on dry ground to sprint in View or Cursor mode. Sprint doubles walking speed and spends four fatigue points per second of movement. At one point of fatigue, movement returns to its regular pace. Horses and carts use their normal riding speeds. The Controls screen has a separate binding for Sprint alongside Classic Run.

Fall damage, on the classic-scaled impact speed, only when it is positive: `d = ((v / 256) / 40) - 7`, then `d * d / 2`, applied to health. Map `body_landed`'s downward speed into that `v` with the same conversion, reversed. Host-test the expression on known `v`, not by eyeballing a fall.

Other rules in `player_movement_update` that slice 1 keeps:

- Cursor mode keeps the speed from takeoff and resumes reading the steer region after landing.
- View mode, on the ground, with the decomp's key 23 held: halve that speed, then subtract one. Integer. The key is whatever action 23 is in `key_map`; bind it, do not drop the decrement.
- Crouch is `body_set_size` to half height, and the step while crouched is the smaller one (`step_size` 5 against 10 in the classic loop). Ask `body_can_stand` before standing.
- Run is the faster steer speed. The decomp's run key is P.
- Water and climbing are in the same function. The hold is dry (`dungeon_water_level` 10000 means none) and the start is a floor, so they are not acceptance tests. Still code the water enter (sound, vertical velocity cleared, sink when carried weight is over 250 and float is not held) against `scene_water_body`, so a wet block is not special-cased away. Climbing in the decomp needs a wall-hit flag the body does not report. Approximate with "asked to move, feet barely moved" (under about 5 classic units). Do not add a collide flag. If the approximation cannot see a scrape, leave climbing out of the acceptance test and say so in `play/input/move.c`.

`walker_set_game` to the player's body so the viewer's walker does not move a second body. The game calls `body_step` itself. `gfx_frame` does not.

### Activation

Grab mode, weapon sheathed, right button, or the centre-activate key: cast from the eye through the hotspot (cursor mode) or the view centre (the centre key, and view mode's centre). `interact_request_use_from` on a hit usable. Doors and levers then animate because `world_load` already built the movers and `gfx_frame` steps them. A miss does nothing. There is no spell missile in this slice, so the fall-through in `click_activate` that fires one is skipped.

Info mode uses the same ray and, for a door, the description the usable already carries (`interact_say` if that string exists). Steal and talk do not create crimes or conversations. They still change the cursor drawn for that region (`cursor_draw` in the movement function).

### Character

A small record in `tables/tables.c`: name, race, gender, the eight attributes and their bases, skills, health and max, fatigue, magicka and max, level 1, gold, reflexes (default 2, "average"), the class flags the jump reads, the equipped right-hand item the ready-sound needs. The seam copies class rows out of `classcfg` into this struct. Chargen writes it. The HUD and the jump read it. Do not lay it out as FALL.EXE's 634-byte character.

The province screen picks a race by the palette index under the cursor (`title_menu` reads the map image's pixel). That index is not a rectangle. Keep it. The picture on screen is `MAP100I0.IMG` under `MAP.PAL` (both shifted as `title_menu` shifts them), with "Please select your home province..." drawn at classic (160, 16) in inks 145 and 156. `TAMRIEL2.IMG` is only the click mask. Its pixels are 0 or a race id (1 Breton through 8 Argonian), and under `MAP.PAL` those colours are near black, so it is not drawn. A pixel 1..8 opens the race confirm over that map: TEXT.RSC `2000 + D_0017B4B8[pixel - 1]`, drawn by `msgbox_show_rsc` (kind 5) on `SPOP.RCI`'s parchment. Yes and No are `BUTTONS.RCI` frames 3 and 4 at x 112 and 176 (`msgbox_draw_buttons`). Their Y is `msgbox_render`'s, from the line count, not a fixed 153. Yes, or Y, goes to the gender box: `chargen_popup_choice(2200, 7, 8, MAP100I0, scan 50, scan 33)`, the same parchment, Male and Female frames 6 and 7, or M and F. No, N, or Escape returns to the map. Escape on the map returns to the title. Pixel 0 and anything past 8 stay on the map.

## 5. How the hold is loaded

`src/game/gfall` cannot include `src/game/dagger`. `tools/check-layers` rejects that. It allows `apps/` to include both, because the cross-game check only fires when the including file is under `src/game/<name>/`.

The smallest legal seam is `apps/gfall/seam.c`. It includes dagger. Nothing else does.

```
apps/gfall/main.c
  includes engine, game/gfall/play/play.h, apps/gfall/seam.h
apps/gfall/seam.c
  includes engine, game/dagger/formats/bind.h, game/dagger/places/world.h,
  game/dagger/formats/img.h, cif.h, smallfont.h, dungeon.h or rdb.h
  for the marker list, game/dagger/tables/maindat.h, classcfg, textrsc
  and calls world_load / world_as_level / world_start / world_creatures_step
src/game/gfall/**
  includes engine and other gfall headers only
```

`seam_open` does, in order:

1. `maindat_start`, because LEVELFALL does and the place's creatures read those tables. The cook writes `DATA\MAIN.DAT` beside the exe, the same file GFALL uses.
2. `dagger_bind_loaders` (also called inside `world_load`).
3. `world_load`, which is Privateer's Hold: `dungeon_load` reads `MAPDITEM.017` and the place named Privateer's Hold (`src/game/dagger/formats/dungeon.c`).
4. `world_as_level` into the `Level` the frame draws. `world_start` for marker 8 else 10. Then the marker-6 override from editor markers, passed into `gfall` as plain numbers.
5. Load the HUD and menu pictures and copy the bytes `pic_load` needs. Install `FONT0003` (and any other face chargen uses) through `smallfont_load`, which is plain C. `fnt_install` is Win32 and stays out of hostcheck; the seam may call it on the target for the engine's `ui_string` face.
6. Resolve sound 203 and the weapon-ready sound to `SoundClip` pointers and hand those pointers to play. Play calls `sound_play`. It does not include `sndfile.h`.

Each dungeon frame, before `gfx_frame`, the seam calls `world_creatures_step` so creature pictures load. Play does not call it and does not step creature AI.

Do not move `src/game/dagger/formats` in this slice. A shared lower layer would rewrite every dagger include and the Makefile groups. That is a later decision, and it belongs to the supervisor. Do not copy IMG or BSA parsers into `gfall/formats`.

Link `DAGGER_SRC` (formats, tables, places) and not `PLAY_SRC`. Places do not include play, so this link is legal. The exe carries town and stream code it does not call. Leave `DAGGER_SRC` whole rather than splitting it.

`world_load` also builds doors, lights, water, and creature entities. Slice 1 uses those. It does not call anything in `src/game/dagger/play/`.

## 6. ENGINE engineer

Slice 1 needs no new engine call. Confirm the list, tell the supervisor, and stop. Do not add a HUD, a menu, a player, a classic integrator, an unproject, a message box, or a climb flag "to make the port cleaner".

Already there, so an engine change is forbidden:

| Need | Call |
| --- | --- |
| Window, loop, ARENA2 beside the exe | `win_startup` |
| Menu before any place | `gfx_prepare(0)`, `gfx_frame(cam, 0)`, `pic_set_room`, `pic_load`, `pic_draw`, `pic_draw_part`, `pic_update` |
| Hold on the card | `gfx_prepare(level)`, `gfx_prime`, `gfx_fade_in`, `gfx_hold` |
| HUD over the view, engine position line off | `gfx_set_extra`, `hud_set(0)` |
| World still under a screen | `gfx_set_pause` |
| Classic activate, not E | `gfx_set_use_key(0)`, `interact_request_use_from`, `interact_aim_from` |
| Doors already in the level | movers stepped inside `gfx_frame` |
| Walk | `body_*`, `rig_first`, `walker_set_game` |
| Cursor versus look | `input_set_pointer`, `input_pointer`, `mouse_dx` / `mouse_dy`, `input_bind` |
| Status text | `ui_string`, or glyphs into a picture via `smallfont` (dagger, through the seam) and `pic_update` |
| Click and weapon sounds | `sound_play` on a clip the seam resolved |
| Creature pictures | `world_creatures_step` from the seam |
| Water depth | `scene_water_body` |

A ray through a screen point is `camera_basis` plus `camera_focal` and the view size. That is game arithmetic in `play/input/activate.c`.

Coloured classic text is a blit into an indexed picture (`smallfont_draw` already takes an ink index). Do not add `ui_string` colours.

If a picture `img_load` cannot read is on the acceptance path, that is a dagger format limit (uncompressed IMG only, `src/game/dagger/formats/img.h`), not an engine gap. Stop and tell the supervisor before editing `img.c`. GFALL shares that file.

If the review finds a real hole, the change has to be something play cannot do above the engine: a missing Glide state, a body result the game cannot measure, or a picture the card cannot show. Sketch it as one function next to the existing header, with a host test, and wait. Do not land it in the same edit as game code.

## 7. Layer diagram

```
apps/gfall/main.c          window, loop
apps/gfall/seam.c          only file that includes both games
        |                           |
        v                           v
src/game/gfall/play/       HUD, menus, movement policy, character
src/game/gfall/places/     marker-6 choice on plain numbers
src/game/gfall/tables/     class and race rows the seam filled
src/game/gfall/formats/    empty. no parser
        |
        v
src/engine/                 gfx, input, pic, font, body, interact, sound

src/game/dagger/places/world.c     linked, called only from seam.c
src/game/dagger/formats + tables   linked, called only from seam.c
src/game/dagger/play/              not linked. not included.
```

A file includes its own layer and below. `gfall/play` may include `gfall/places`, `gfall/tables`, `gfall/formats`, and `engine`. It may not include `apps` or `game/dagger`. `seam.c` is an app, so it may include both games and the engine.

## 8. Shared files

Tell the supervisor before editing any of these. Another session may have them open.

| File | Who | Rule |
| --- | --- | --- |
| `Makefile` | GAME, after ENGINE's "no change" report | Add `GFALL_SRC`, `build/GFALL.EXE`, `gfall-check` using the existing `pe_check`. Sources: `apps/gfall/main.c`, `apps/gfall/seam.c`, `src/game/gfall/**/*.c`, `$(ENGINE_SRC)`, `$(DAGGER_SRC)`. Not `$(PLAY_SRC)`. Hostcheck gains `tests/check_gfall.c` and the gfall objects, the same way play tests are linked, and still excludes `fnt.c`. Do not retarget `all` until the supervisor agrees; `gfall-check` can be a named target first. |
| `tests/check_gfall.c` | GAME | New file. Do not edit `check_play.c` or `check_dagger.c`. |
| `AGENTS.md` | GAME, one line, when the exe exists | The layout list gains GFALL as a program. Not in the planning pass. Not `docs/game.md`. |
| `docs/game.md` | Whoever changes slice-1 behavior | This plan. Say so first. |
| `docs/game.md` | Nobody this slice | GFALL's design. |
| `docs/pony97.md` | Nobody | Dirty on `GFALL`. Do not revert it, stage it, or reformat it. |
| `src/engine/**`, `src/game/dagger/**` | ENGINE only if section 7's review finds a hole; otherwise nobody | Supervisor first. GAME never. |
| `tools/check-layers` | Nobody | The rule already allows a second game and an app seam. |

## 9. Host tests and the target

Host (`make hostcheck`, plain C, no Glide, no `windows.h` under `src/game/`):

- Steer: each key combination in section 4 maps to the region number. A point in each ninth of a 320×200 view maps to that cell. `mouse_y >= 154` with no steer key suppresses the mouse region.
- HUD: the eleven rects. A press on 2 and a release on 2 cycles `0 → 1`. A release on a different index does not. The edge pixel (`x == x0`) misses, because the test is strict.
- Bars: the three integer expressions, including a zero max (the decomp draws nothing when the numerator is not positive; do not divide by zero, match that skip).
- Fall damage and jump magnitude on hand values. Fatigue 11. Acrobat doubles. Class flag bit 2 adds half.
- View-mode key 23: halve, then subtract one.
- Title hits: S, L, E, and the three rectangles. Province pixel index selects the race. Escape returns.
- Chargen: the `newgame.txt` click sequence yields a male Breton Battlemage, gold 100, the bonus points where they were clicked, reflexes 2.
- Marker 6: a list with a 6 picks the nearest 6; a list without one keeps marker 8.
- One body step in the hold: the start is on the floor, a short walk does not pass a wall, a jump leaves the ground and `body_landed` fires.

Target only (`make gfall-check`, then the exe on the machine): PE32, 80386, subsystem 4.0, KERNEL32 and USER32 only, `glide2x.dll` not imported, no SSE. The title picture, the HUD on the glass, a door swinging, click sound 203, the compass frame tracking yaw. Host tests do not see Glide.

`src/game/gfall` stays gnu90, no SSE, no CRT calls, no `windows.h`. The app file holds the Win32 entry, as GFALL's `main.c` does.

## 10. Later slices

Name them so slice 1 does not grow into them:

1. Combat. `weapons.c`, `damage.c`, `monster.c`, the swing CIF, creatures waking. The ready flag and its sound already exist.
2. Inventory and the sheet. `inven.c`, `sheet.c`. The items and the numbers already exist.
3. Rest, automap, travel map, transport, status, magic-item list. Each is the button that slice 1 only clicks.
4. Spellbook and cast. `spells.c`, `pickbook.c`, `runspell.c`. The missile fall-through in `click_activate` belongs here.
5. Saves. The title's Load button gets real slots. `loadsave.c`.
6. Quests, if `quests_start_initial` was the flag-only kind. `quests.c`.
7. Leaving the hold. `maplogic.c` transitions, the exit door's other side. Slice 1 stays inside the one `world_load`.

## 11. Risks

- Branch `GFALL` in `/home/shade/git/gfall` is the working tree. `docs/pony97.md` is modified and is not this work. Do not revert it. Do not stage it. Do not commit anything from this plan unless the user asks.
- Stay on `GFALL`; commit and push only when requested by the user. Do not rebase or reset `main`.
- Other sessions use other worktrees. Do not edit those checkouts. Stage by name if a later commit is requested. Never `git add -A`.
- `world_load` is GFALL's place builder. Geometry, doors, and creature placement follow it. Player rules, HUD, and menus follow the decomp. Where those disagree (the dungeon-door kludge, climbing flags), record the disagreement. Do not "fix" either side in slice 1.
- Linking all of `DAGGER_SRC` pulls town and stream objects into `GFALL.EXE`. They must have no missing symbols without `PLAY_SRC`. If a place file calls a play symbol, stop and tell the supervisor. Do not satisfy it by linking `PLAY_SRC` and do not satisfy it by including dagger from `gfall`.
- `maindat_start` shares `DATA\MAIN.DAT` with GFALL when both run beside the same tree. That is the same cook, not a second format.
- The engine's default bindings are WASD and E-to-use. Forgetting `input_bind` and `gfx_set_use_key(0)` would ship GFALL's keys under a classic HUD. The host test should fail if forward is still W.
- Compressed IMG. If a title or chargen screen fails `img_load`, stop. Do not write a second decoder under `gfall/formats`.
- Marker 6 may or may not exist in the hold. The choice function covers both. Do not change `world_start`.

## Current implementation and verification

GFALL is a playable second program built by `make gfall-check`. The existing
Makefile also includes it in `all` and `build/gfall.iso`. `make hostcheck` runs
its tests alongside GFALL's; `make gfall-host` runs the GFALL checks alone.
Nothing under `src/engine` or `src/game/dagger` was changed for this continuation.

The creation route is title -> province -> race confirmation -> gender -> class
list or ten class questions -> generated or answered background -> reputation
summary -> name -> face -> attributes -> skills -> reflexes -> editable summary
-> Privateer's Hold. Every creation screen paints live values onto classic's
indexed artwork. `TAMRIEL2.IMG` is only the province mask; `MAP100I0.IMG` is drawn.

`chargen.c` follows `title_menu`, `generate.c`, `run_0009169B.c`,
`func_0009063D.c`, `func_0009190C.c`, and `generate_00091B80.c` in the local
byte-matched decomp. The 40 button rectangles were checked against the relocated
`chargen_buttons` table at 0x18801C in FALL.EXE 1.07.213.

Attributes roll inclusively from the class minimum through minimum+10, capped
at 100; the pool rolls 6..14. This replaces the earlier fixed ten-point mock.
Each of eight rows can be selected; its diamond allocates or refunds points down
to the rolled minimum. Save Roll, Load Roll and Reroll work. OK requires the
pool to be empty. The saved Watcom-compatible random stream gives these inclusive ranges; see
the persistent-state section below for its verified multiplier and mask.

Skills receive 3..6 only when biography left them at zero, then the classic
25/15/10 primary/major/minor additions. Each group has six allocation points.
Any of its rows can receive points and refund only its allocated bonus. OK
requires all three groups to be spent. The final summary lets the player move
those bonuses, rename, change the face and reflexes, or restart at the map.
Starting health is 25+HP/level and spell points use init.c's integer multiplier
table (D_001788D3), rather than simply copying Intelligence. Names hold 31
characters; the app accepts spaces and preserves Shift/Caps Lock letter case.

The class questionnaire reads all forty texts from TEXT.RSC 9000, chooses ten
without repetition, counts A/B/C through the biased answer-kind table
(0x18520C), and offers the class determined by CLASSES.DAT and class_result_ids.
A/B/C answers; the strip at y=135..182 scrolls with the keyboard arrows or by
clicking just above/below it. The original animated scroll and answer cels are
not played.

The custom editor uses CUST00I0, CUST01I0/CUST02I0, CUST03I0, CUST08I0 and
CUST09I0. It accepts a 14-character class name, twelve distinct skills,
attributes balanced around 400 (10..75 each), HP/level (1..30), up to seven
advantages and seven disadvantages with their subchoices, and five balanced
reputations. Its 16.16 costs, special flags, conflicts between resistance or
immunity and weakness/tolerance, and advancement dagger follow custom.c and
run_000553B2.c. Specials can be removed by clicking their listed entry. Class
names/costs are verified values from 0x18084E/0x18092E and the pointer tables at
0x185370/0x1853A0/0x18549C/0x1854C8. The custom class remains in memory; no class
file is written. Its background uses career_nearest_class's weighted skill match.

BIOG questions now apply the shared reader's skill, gold, item, social reputation
and reaction effects. Generated backgrounds apply twelve random answers;
manual backgrounds reject empty answer boxes. Returning to the choice restores
the pre-background character before another run. Gold begins at 100 **before**
these effects and can therefore be greater at the summary. Background gifts are
retained as group/index/material rows. The starting kit adds the classic
sex-specific clothes, the class weapon (custom included), the Archer's bow and
24 arrows, and a spellbook item. Gifts now become live inventory records and
the book receives the class's starting spells (see the inventory section).
Faction changes and written biography text remain for subsequent slices. The HUD face is now the chosen character portrait.

The intro videos are skipped. Summary OK emits exactly the app's enter-world
request, and the app loads the existing Privateer's Hold Level: world_start's
marker 8 (else 10), then the nearest marker 6 if present. The created character
is retained through loading. The engine handles drawing, collision and doors.
Quests and creature AI are not started. Other HUD screens, combat and leaving the Hold retain the slice-1 limits
described above; saves and Options are now implemented as documented below.

Menus reserve 384 KB of picture room. HUD pictures are loaded only on entering
the Hold; title/map/choice and composition pictures are freed first. Only one
palette-specific composition occupies the card at once. An input revision lets
idle creation frames reuse that picture without recomposing 64,000 pixels;
`pic_update` sends only changed tiles. Menu data is process-lived. The host's
fake P_8 card checks that the composed screens actually draw in this budget.

`tests/check_gfall.c` covers province selection, the standard path, all eight
attribute and twelve skill selections, bonus refunds and OK gates, saved rolls,
manual biography effects and restarting it, the ten distinct class questions,
custom class selection/skills/specials/reputations, summary rename/reflexes,
starting vitals, and summary -> app enter request -> actual Hold floor -> jump
(11 fatigue) -> landing. It exports the actual composed indexed surfaces as
`build/gfall-{biography,name,face,attributes,skills,reflexes,summary,question,custom}.ppm`.
The screenshots are host composition checks; Glide output, pointer feel, audio,
and speed on the Pentium/Voodoo hardware still require a target playtest.

### Windows 98 stack growth

The target fault at `004037AA` matched the first call in `seam_present` in the
2026-11-07 build: its prologue subtracted `0x3CDC` bytes from ESP without a
probe. GCC had inlined the question screen's 15,360-byte automatic strip into
that function, so even the title's early return entered with this large frame.
The PE commits only 4 KB of its reserved stack initially. Skipping the guard
page left the call's return-address push on an uncommitted page. Linux host
tests do not exercise Windows stack growth. The marker-6 loader also has a
21 KB frame, so moving only the strip would leave a later instance of the bug.

GFALL now overrides the common `-mno-stack-arg-probe` with
`-mstack-arg-probe`. Its statically linked libgcc `___chkstk_ms` helper touches
each intervening page before reserving a large frame. This adds no DLL import
or CRT startup; the same Pentium-MMX and Win98 PE checks apply. The question
strip also uses static process-lived scratch to avoid a large per-frame stack
allocation. Other programs retain their existing build flags.

`make gfall-check` runs `tools/check-stack-probes` against the final executable's
disassembly. It rejects page-sized immediate reservations such as those in the
crashing build; probed frames call the helper before subtracting EAX from ESP.
Negative immediates that release space are excluded. The executable depends
on the Makefile as well as its sources so this target's compiler-flag changes
trigger a relink.

## Target feedback fixes and the first persistent-state slice

Implemented on 2026-11-07; host-tested, with the new Win98/Voodoo playtest still
pending. The earlier slice specification above describes the starting scope.

The class and custom-picker lists now draw the original five-pixel beveled
thumb at x=241, following `picklist.c`'s track and thumb sums. Track clicks,
clamped dragging, held-arrow repeat and release cancellation share the same
list state. TEXT.RSC 307's reflex help uses the existing SPOP parchment composer,
with `generate.c`'s kind-4 positioning (bottom anchor 125), instead of painting
words over the province map.

The HUD has its own full-width, bottom-anchored transform. At 640x480 the
320x46 bar occupies y=0..91, with no lower letterbox; creation menus keep their
centered picture transform. World-pointer conversion and pointed activation
use the world/HUD boundary from the same geometry. The fake-card test measures
the actual HUD quads, as well as pointer round trips at four resolutions.

`intrface_steer` in `src/lifted/intrface_00081EF4.c` requires the left button
for Cursor-mode mouse steering. Hovering is now passive. Held steering uses
the within-cell weights; keyboard regions retain full weight. View mode's UI
pointer cannot steer. Regions 2/5 turn right, independently of 0/3 turning
left. Downward-positive input is subtracted from upward-positive pitch; Home
centers it and `PITCH_LIMIT` bounds the view. Native floor-scene checks
exercise all nine regions at four headings, mirrored forward turns, vertical
look, limits and Home. Input reset cancels captured scrollbar input and skips
the discontinuity frame. The app skips gameplay while the console owns input;
focus restoration contributes no paused wall time.

### Session ownership

`play/state.c` now owns the live `CharacterState`; tables own only class/rule rows.
`GameState` contains no pointers: the character, copied career (including custom
restrictions), base attributes, skill-use counters, equipment IDs, control/HUD
settings, RNG, game time, modal stack, place identity and player pose. Summary
OK starts this session after granting the kit. The Hold adapter supplies its
actual region/location index, and movement updates the session pose.

The object store adds 64-record pages as needed. It reuses emptied slots and
leaves existing records at their original addresses as it grows. Its original record-kind numbers
and parent relationships follow `init_player_records` in `src/lifted/init.c`:
local-world and nonworld roots, movement, eye, player entity, inventory/storage
containers and quest/options/logbook/bank roots. Starting gifts receive item
IDs under the inventory. Item statistics, equipping, books and loot now use
these records; bank contents, quests and their consumers remain later work. An engine
entity/usable slot or texture handle is never a saved game ID.

A row is found by its id through a hash index inside the store (`objects.c`, 2026-11-28): `object_at` no
longer walks the rows. The index is kept as rows are added and removed (`object_store_add`,
`object_store_remove`) and made again at the first find after rows were written by hand
(`object_store_grow`: a load, the tests). Never write a row's `id` any other way. `object_serial()`
moves at every change to the live rows (a row added, removed or handed out by `object_edit`, a new
game, a load): a sum over the rows that a frame needs is kept until it moves, as the pack's weight is
(`inventory_pack_weight`). On the host, with 1,600 objects, `object_at` went from 78 ns (1,445 ns for
an id not there) to 3 ns, and the pack's weight from 974 µs to 18 µs a sum, now made only on a change
where it was made every eighth frame.

`object_new_id` in `src/lifted/object.c` supplies the ID convention: a high
16-bit group with low IDs 10000..62999, wrapping and skipping live IDs in both
roots. Reparenting rejects missing owners and cycles; deletion rejects occupied
containers, equipped items and mandatory session records. An allocation failure
leaves existing rows intact. Loading validates the complete ownership
graph and all required references before replacing the session.

The random stream now matches the Watcom routine at code VA 0x0009DC25,
verified from FALL.EXE's instructions: `seed = seed * 1103515245 + 12345`, then
`(seed >> 16) & 0x7fff`. Seed zero is valid. Creation and gameplay share this
saved stream, as the original does. The former chargen generator omitted the
15-bit mask, so a previous seed can produce different creation rolls now.

### A session's start (2026-11-29)

A new game and a load are the two doors into a session, and a module may hold nothing of the game played before once either is passed. A save keeps `GameState` and the objects; what a module keeps in statics between frames is not in it and must be put back to its start, or told again from the state.

- **The game's modules:** `session_fresh` in `state.c`, called by `state_clear` (a new game) and `state_restore` (a load), after the state is in place. Today: `law_fresh` (a summons counting down, the offer made, the penalty taken, the court's grace), `magic_fresh` (the spell an item readied is known again by lying in the pack and not in the book; the recast), `weapon_reset` (the readied hand is the player's entity's flag) and `combat_reset`; since 2026-12-02 also `rest_reset` with `encounter_rest_watch(0)` (a rest panel left open, and its watch for a creature come in the night, which left on refuses every encounter and quest creature after the first) and `bank_fresh` (the debt collectors' clock, so the first look after a load draws for it whatever was played before), and `encounter_fresh` (the old place's close lets its open-sky creatures go without telling the quests, which by then are the new game's). After it a load owes two things to the place it opens: `law_restored` (the guards of a chase) and `encounter_restored` (the creatures that stood under the open sky; What a load puts back, below).
- **The app's adapters:** `seam_open_place`, when the place is not a change of place, before the old place is closed: `gfall_people_session` (the shelves' boxes, the pockets tried) and `gfall_building_session` (the town the doors' memory is of, told from where the save stands). Closing the old place acts on remembered ids, and by then the objects under those ids are the new game's: the ids are dropped first, untouched.
- **Never hold an object id across a session.** An id of this session's objects names another object, or none, in the game loaded: ids are handed out from `next_low`, which a load puts back. What must be found again after a load is found by a key: a shelf's box carries its building's key and `SHELF_THING_BASE` + its shelf from the moment it is made, the sell counter `SELL_COUNTER_PLACE`/`SELL_COUNTER_THING`.
- **Dice of a module's own** are a static like any other: `places/people.c`'s (the crowd) are started from the game's saved dice each time the streets open (`people_seed`, `seam_world_art`), so a load's street depends on the save alone. The engine's weather has dice of its own too; its kind is in the save (`GameState.weather`) and its next roll is not.
- **What needs no reset:** a cache that is a function of where the game stands and nothing else. The one such today is the town's draw of class folk in `places/people.c` (`g_town_look`, `g_town_rider`, kept by the town's corner): the town a loaded game stands in gives the same draw whether it is asked again or not. A cache of that kind says so in its comment.
- **A new static in the game layer** that changes what the player can do gets a line in one of the two places above, and a test that sets it, loads a save and finds it gone (`check_session_start` in `check_state.c` is the pattern).
- **The soak** (`GFALL_MONKEY=frames`, `check_ui.c`): random keys through `play_frame` with `main.c`'s answer to each frame (`after_frame`: a journey asked for is made, the world steps when the game is not paused), in the Hold, or in Daggerfall's streets at an hour with `GFALL_MONKEY_TOWN=hour`; the mouse wheel among the keys since 2026-12-04, `GFALL_MONKEY_SEED=n` for another stream of them, `GFALL_MONKEY_FLAGS=n` for the preferences' flags (64, `CONFIG_FLAG_NO_ADDITIONS`, plays FALL.EXE's rules alone) and `GFALL_MONKEY_PLACE=name` with `GFALL_MONKEY_TOWN` for another town than Daggerfall (soaks side by side each run in a folder of their own with `daggerfall` linked into it, since the suite's saves are written under the working folder's `build/` and the quest suite lists `daggerfall/DAGGER/ARENA2` from it). It fails on a mode left on, a page Escape and Enter do not leave, a state that cannot be saved, a journey that cannot be made. Until 2026-12-02 it made no journey and stepped no world, so it stood still after the first door: a run of it before that date proves little.
- **The probes** (`check_ui.c`, opt-in beside the soak; 2026-12-02): `GFALL_LOADS=same ./build/hostcheck --gfall-suite <ARENA2>` loads one save twice, clean and after 3,000 frames of random keys (`GFALL_LOADS_TROUBLE=1`: after a murder and its guards in Daggerfall too; `GFALL_LOADS_TOWN=23`: the save made in Daggerfall at that hour; by day, 9 or 12, the street is full and the crowd's dice are in the comparison: run both), plays the same 400-frame script after each and fails if the two games differ in one byte of the state, the objects or the world's rows: any module's static that reaches a loaded game shows as a difference, by the name of the state's member. `GFALL_LOADS=mid` reports what a save and a load half way through the script change against playing through (expected: the dice, since creatures beyond the pictures' reach are not live at once after a load). `GFALL_LOADS=fuzz` (`GFALL_LOADS_ROUNDS=n`) reads damaged copies of a save with the length and the checksum made right again: a refused one must leave the game being played untouched, a taken one must open its place and play; run it on a build with `-fsanitize=address,undefined`. All were clean on 2026-12-02 (2,500 damaged saves under the sanitizers; and 1,500 more that claimed an older version, each refused, before the old versions were taken out of the reader the same day).

A shop's shelves, as built now: a box is made and keyed when its shelf is first used; when the building is left the boxes nothing was bought from are let go (stocked again from the seed at the next visit, so the same until the epoch turns), the others stay until the sweep; a game saved and loaded in the shop finds the same boxes. A building's place key is `town_building_key` everywhere (the keep, the chests, the piles, the map, the seed, the shop, the doors, the bank): `docs/interact.md`, Keys.

### Time, modes and notifications

`time_update_realtime` and `time_pass_minutes` in `src/lifted/tamriel.c` are the
reference. The session counts BIOS ticks at 1193182/65536 per second, with 90
ticks to a game minute; integer remainders survive frame boundaries. Modal
screens pause time and discard the unfinished minute when opened, matching the
original's paused BIOS-clock baseline. Explicit elapsed-time requests are
separate from realtime frames. The console's `timescale` is the game's pace too: `state_frame` multiplies its real seconds by `clock_scale() / CLOCK_SCALE` (12 is classic's pace, 0 stops game time, `CLOCK_SCALE_MAX` is the most), so quests, hunger, the moons and the weather all follow it. The engine's clock is driven (`clock_set_driven(1)` in `state_calendar`): the frame does not advance it, it reports the minutes the game moved it, which is what moves the weather. A request above 200000 minutes becomes one,
as in the original. The initial 523530 minutes comes from `func_0004ED36`,
not `game_reset`'s different debug/reset value.

`state_date` derives the original 3E 400 epoch, 360-day year and continuous
weekday directly. The engine receives the date and time with its automatic
scale set to zero, avoiding double advancement. Its absolute-year weekday
index has a different epoch; GFALL calendar UI must use `state_date`.
Weather decisions and time-driven gameplay maintenance are not implemented by
this foundation; those systems must consume session time when introduced.

The bounded modal stack uses the original game mode values. Options owns one
push/pop even if asked to open twice. A world frame opens one screen at most
(`modal_up` in `play.c`): a slow frame can carry a HUD click and a key, or two
keys, and a second screen opened over the first pushed its own mode, so a page
under the options, the rest or the map came back once when it was closed. Notifications use original quest event
numbers where defined; elapsed-minute (256) and place-change (257) are GFALL
notifications. One synchronous observer lives outside saved state; the last
event and serial live inside it. Minute notifications are chronological and
see the final destination clock, as original elapsed-time maintenance does.
This is the event contract, not an implemented quest interpreter or a claim
that every original maintenance handler already runs.

### The hands' light (2026-11-24)
The weapon and casting hands are tinted by the light around the player (ours: FALL.EXE draws a hand at its palette's full brightness). The engine's `gfx_eye_light()` is the colour a sprite standing at the camera got last frame, eased over 0.2 s, white when unlit (`docs/lighting.md`, The eye's light). `overlays.c` (`hands_lit`, `gfall_hand_tint`) paints the two hand pictures' palettes once a frame as the art palette scaled, per channel, from `HAND_LIGHT_FLOOR` (40 of 256: a hand in the dark is dim, never black) up to full by that channel of the eye colour, with entry 0, the cutout's key, untouched: the tint cannot be a per-draw colour because the Voodoo's chroma key would be scaled too (`docs/pictures.md`). The colour is held to steps of 8 so a palette is resent only when it visibly moves. Cost: under 0.1 ms a frame, no extra fill. `hand_light=off` in `settings.cfg` (`CONFIG_FLAG_NO_HAND_LIGHT`) gives the original's look; on by default. Tested in `check_hand_tint`. A carried torch (docs/game-later.md) would feed the same colour.

### Saves, streamed (2026-11-20)
The wire layout of schema 22 is unchanged; what changed is how it moves. `save.c` keeps a 64 KiB window (`Wire`): writing is two passes over the same state, the first only counting (the header holds the size and the checksum, which come before the bytes), the second filling the window and appending it to a temporary file; reading checks the header and the checksum over the file a window at a time, then parses through the window. No buffer holds the file, so nothing caps its size.

Schema 28 added the count of guards chasing the player; version 31 replaced it with a row for each fighter of the street (`LawState.street`, `StreetRoll`, after the wanted minute). Schema 27 stores slots past the original 256 after the existing save data. The reader checks that the count fits the remaining file and stages those pages before replacing the live store. Saves through schema 26 load their original 256 slots. Enemy gear shares the table with the player's items and world loot. A visit to Edworyan Laboratory filled the old table before the player could open an unsearched corpse. Lookups scan only through the last occupied slot, and the inventory displays request only the visible rows.

The keep rows (`world_count`) and the automap rows (`map_count`) are not copied into `GameState`: `GameState` holds the counts, `save_write` sets them from the live keep and automap and writes the rows from there, and a read stages them in a heap of its own (`state_stage_keep`, `state_stage_map`, with the quests' bytes in `state_stage_quest`), judged (`state_keep_row_valid`, `world_map_row_valid`) before anything is taken. `state_restore` unpacks the quests, `state_restore_world` and `world_restore` fill the keep and the automap, and the heap goes when all three are consumed. A place change no longer copies the keep out and back; a new game or a clear empties it. The quests' bytes are packed into a buffer doubled until they fit (`pack_quests`).

Before a byte is written the free space of the drive is compared with the counted size (`save_room`; "Not enough disk space to save: N KB needed, M KB free."). A write that fails says why from `fs_last_error` (`save_failure`): "The disk is full: the game was not saved. Free some space and save again." for a full drive (including a flush or close that fails, which is where a full Windows 98 disk shows), or that the save folder cannot be written; the temporary file is deleted and the slot keeps what it had (`check_full_disk` in `check_state.c`). A write goes to `S####.TMP`, is read back whole and its checksum compared, and only then replaces the slot (`fs_move`, which keeps the old file under `.OLD` until the new one is in place): a failed or interrupted write never damages the previous save.

### Place state (2026-11-20; design: daggerfall-decomp/docs/gfall-place-state.md)
A place's contents are derived from saved numbers, never from the live stream. `world_seed` is made at a new game and saved (schema 23); `place_seed = seed_mix(seed_mix(world_seed, place key), epoch)`; `thing_seed = seed_mix(place_seed, thing key)` (`state.c`; the mix is two Murmur3 finaliser rounds, integer only). The epoch is the game day / `PLACE_EPOCH_DAYS` (3), counted by the clock, so it turns over at 00:00. A pile is rolled when first opened, under `seed_stream_begin(thing_seed)` and `seed_stream_end`, which put the game's own stream back exactly: opening a pile, reloading and opening it again gives the same pile (`check_place_seeds`). A place left for more than `PLACE_GRACE_EPOCHS` (1) epochs is to be swept (the user chose one epoch of grace: a place survives 3 to 6 days after the player leaves; 0 is the plain rule). Built so far: the world seed, the mix and the seeded piles (and a dead creature's pile: its key is its marker's) (phase 1); a creature's health and its gear and gold from its marker's thing seed (`dungeon_add`), a dungeon's 256-kind creature tables and a rest's encounter table from the place seed (`enemy_set_seeder`, installed by `state_begin` and `state_restore`; classic seeds with the location id, which is what a dungeon gets with no seeder) (phase 2). The place rows and the sweep (phase 3): a dungeon the player enters gets a `PlaceRow` (the first time anything asks for its seed; at most `PLACE_ROWS` 64, saved in schema 23) holding the epoch its seeds come from (frozen at entry, so what was rolled stays what it was while the place is kept: seeds use the row's epoch, not the clock's), the epoch it was last in use (`place_leave` stamps it when the player goes) and the player's level at entry (`place_roll_level`: its piles and class creatures are rolled at that level, however the player levels). `place_sweep` runs on the day tick that changes the epoch (`state_pass_minutes`, once however many days passed) and when a row is made: every place with `last_epoch + PLACE_GRACE_EPOCHS < epoch` that is not the one the player is in loses its keep rows, its piles (and what is in them) and its row (`place_purge`). A full table drops the place left longest ago that is not the active one. Not swept: the pack, the house, the ship and everything else that is not a dungeon's container or keep row. A place that is not a dungeon (town, building, ground piles of the world) has no row yet: its seeds use the current epoch. Vendors (phase 4): a shop's shelves, a house's or shop's chests, and a guild hall's counter (potions, magic items, soul gems) are stocked under `seed_stream_begin(thing_seed(building key, shelf or service))`, so a shop shows the same stock on every visit and reload within an epoch (a building key has no row: the current epoch, which turns the stock over by itself at 00:00 of the third day), instead of rolling afresh from the live stream on every visit. What the player does at a shop is kept (`market.h`, Kept): what is sold goes to the shop's own container (`SHOP_SOLD_THING` under the building's key) and is put on the next shelf opened, to be bought back at the shop's price; a shelf something was bought from (`BOX_MODIFIED`) is kept as it is under the building's key and the shelf's number (`forget_shelves`) and found there on the next visit. A world container (a town's or the open country's ground pile, a shop's kept shelf or sold goods) holds in its `message` field the epoch it was made in (`loot_container`, `place_container_stamp`), and `place_sweep` takes the ones made more than `PLACE_GRACE_EPOCHS` epochs ago (someone grabbed the pile; the shop sold the goods on), never a house, a ship or a room still rented (`bank_owns_place`, `room_rented`). The stamp is the making, not the use, so a shop visited every day still turns over. A container with no stamp is stamped when first seen and kept that time.

### GFALL's save format and location

`play/save/save.c` writes **`gfall/saves/S0001.SAV`** through `S9999.SAV`, relative
to the executable directory. It never writes GFALL's `saves` folder. These
are GFALL saves; DOS Daggerfall import/export compatibility is out of scope.
Future GFALL versions may explicitly reject incompatible files.

**What a load puts back, and what it does not (2026-12-02; looked at with a probe that lists what stands round the player before a save and after its load).**
- **Back as it was:** the player (place, motion, vitals, effects, the hand and the HUD); a dungeon's or a building's creatures, each from its keep row (where it stands, dead or not, health, awake, at peace, whose side, summoned, made by the Wabbajack, its navigation and what it knows of the player); movers and doors, a chain half run; the player's spell missiles in flight; piles on the ground and what is in them; the quests; the clock, the region events, the law.
- **Back as it was, made again (version 30):** the creatures under the open sky. They are entities of the pool with no key, so no keep row can hold them (`docs/spawn.md`): a save holds a row for each one alive (`EncounterRoll`, `play/combat/encounter.h`; the table of eight in `EncounterState` that older formats filled for dungeons): kind, picture archive, feet in the scene's frame, health and its most, flags (the player's ally, summoned, made over, at peace, awake), the ticks it had left before it gives up (version 31, `dungeon_give_up`) and its quest's key. `encounter_capture` writes them, `encounter_restored` (a load) owes them, `encounter_open_outdoors` takes them, and `encounter_update` makes each again where it stood once a floor is there, every `ENC_BACK_EVERY` frames for `ENC_BACK_TRIES` frames; one that cannot be made is its quest's again (`quest_foe_left`) or gone. The rows move with the stream's origin (`encounter_shift`, beside `magic_shift`). A soul let out, an artifact's ally and the Wabbajack's creature made outdoors join them (`encounter_adopt`, `apps/gfall/world/summon.c`), and like them are gone past `ENC_OUTDOOR_RETIRE`. A row must pass `encounters_valid` or the save is refused, so `encounter_capture` holds the health within `ENC_BACK_HEALTH_MOST`.
- **Back as it was, made again (version 31; the user's order of 2026-12-02):** the street's fighters, which are persons of the street's pool made creatures where they stand, with no key: a guard of the watch in pursuit, a person the watch took in, a class person or a rider a blow or a killing turned on the player. A save holds a row for each one alive (`StreetRoll` in `LawState.street`, `play/people/law.h`, at most `STREET_ROWS` 16): its creature kind (the watch, or the class it was: a look is worn by several classes and the person's was rolled when it came), the archive it walked as, its feet in the scene's frame, its health and its most, whether it was awake and the ticks it had left before it gives up. `law_capture` (from `seam_capture_world`, beside `encounter_capture`) asks the street for them (`GuardWorld.capture`: `street_capture`, `apps/gfall/people/street.c`), `law_restored` (a load) owes them, and `guards_tick` asks the street to make each again (`GuardWorld.restore`: `street_restore`) every `STREET_RESUME_EVERY` (0.25 s) for `STREET_RESUME_SECONDS` (10 s): a floor is looked for where it stood (as an open sky's creature's, `ENC_AT_OUTER`), a person of its archive and class is put there (`people_put`, `places/people.c`), it is made the fighter it was by the call that made it the first time (`street_make_watch`, `street_make_folk`: the same hold, pictures, hostility, a rider's weight and second swing), then given its health, its count and its sleep back (`dungeon_put_back`). The rows still owed move with the stream's origin (`law_shift`, beside `encounter_shift`) and are written again by a save made before they are back. While any is owed a wanted player is not set on by a fresh guard. Rules a later edit must keep: `law_valid` must take every row `street_capture` writes or the whole save is refused; a new way of making a street fighter goes through the two `street_make_` calls so a load can make it again; the row holds no gear because a creature with no key is given its gear when it dies (`dungeon_gear_to`). Until version 31 a count of guards was kept and that many fresh ones were made near the player at full health with the watch's whole count; a class person's fight was lost. Tests: `check_law.c` (street rows), `check_state.c` (the save's round trip), `check_world.c` (street save: Daggerfall's street, a wounded guard and a turned class person).
- **Back in kind, not the same:** the weather (its kind; a change half blended lands whole and the next roll is drawn again).
- **Not kept (a load draws them again, or they are gone):** the street's own crowd (who walks where and what they look like, the two who talk, those who run; the crowd a load draws is the same for the same save, its dice started from the game's own by `people_seed`, but it is not the one the save was made among); a body lying in the street (its things stay, as a pile); arrows in flight, blood, a spell's light; a creature's swing half made. (How long a creature has left before it gives up the hunt is kept since version 31: in the keep row for a dungeon's, `EncounterRoll.give_up` for the open sky's, `StreetRoll.give_up` for the street's.) `docs/game-later.md`, A load.
- **A new thing that stands in the world while playing** is either a keep row (keyed), an object, or a row of a table in the state with a test that saves among them and loads (`check_open_sky_save` is the pattern): never a static alone.

**One format is read (2026-12-02, the user's rule: no older save is carried forward).** `save.c` reads the version this build writes (`STATE_VERSION`) and no other: a save whose header says another version, older or newer, is refused with `SAVE_OTHER_VERSION` ("This save was made by another version of GFALL and cannot be loaded."), the slot list shows it as unreadable, and the game being played is not touched. The codec has no version tests and no upgrade steps: a change to the format raises `STATE_VERSION` and replaces what was there, and nothing is added to read the format before it. Everything below and in the milestone notes that speaks of upgrading versions 2 to 28 (the wire sizes of old records, the standing's defaults for old saves, the world seed given to a save from before it, `inventory_upgrade`, `spell_upgrade`) is history: that code was removed on 2026-12-02. `tests/check_state.c` (`check_other_version_save`).

The current version 3 has a 24-byte header: eight-byte `OGSAVE\r\n` magic, little-endian
32-bit version, payload length, FNV-1a payload checksum and a reserved zero.
The payload serializes named fields explicitly as little-endian 32-bit
integers, fixed character arrays and IEEE-754 binary32 positions/fractions.
It does not dump native structs, pointer values or compiler padding. Readers
bound the file to 128 KB, require exact length, check the version/checksum,
validate the candidate session, then replace the live state atomically.

A write goes to a same-directory `.TMP`, closes it, rereads and validates it,
then uses the engine's Win98-safe replacing rename. An interrupted replacement
with a missing `.SAV` can recover its `.SAV.OLD`. A failed temporary write
preserves the old save. This is error-safe replacement, not a guarantee against
power loss or storage-controller caching.

The initial state APIs are now connected to the title/Options menus and Hold
reconstruction described below. Version 3 adds item statistics, names, pictures,
container keys/positions and owned spell records. Version 2 saves were upgraded
and their starting clothing and spell contents materialised once (until 2026-12-02: one format is read, above). Effects,
factions and quest state will extend the schema as their systems are built.

`tests/check_state.c` verifies ownership/cycle/reference validation, bounded
IDs and wrap, RNG reference values and continuation, modal pause/resume,
frame-independent timer accumulation, chronological minute events, two
independent characters, custom career preservation, settings and pose, disk
round trips at the required path, failed writes, corrupted/truncated/future
files and interrupted-rename recovery. Tests use `build/gfall/saves` and clean
their fixtures; they never touch player saves. `make hostcheck` includes these
checks along with the existing GFALL suite.

## Options, controls and resuming the Hold

Implemented and host-tested on 2026-11-07; acceptance on Win98/Voodoo is pending.
The Name screen now sends a click on its visible OK button through the same
validation/transition as Enter, including renaming from the summary.

Options uses OPTN00I0's original hit rectangles and draws its live checkbox and
slider values. Sound and Music change the engine's effect and MIDI volumes
immediately; held drags stay captured outside the three-pixel track and clamp
at either end. Detail retains its value and indicator without changing renderer
detail, as requested. Full Screen hides the stone HUD and draws the original
COMPASS/COMPBOX heading strip; F10 also toggles it. Head Bobbing affects the
camera only. Cursor uses the original **int32** samples at FALL.EXE 0x18767C:
`0,2,4,6,8,6,4,2,0,0` over the 1000-tick walking cycle. View uses a smooth
cycle driven by distance traveled on the ground, with less movement at lower
speeds and while crouching. It eases out when stopped or airborne and adds a
brief dip on landing. Both use the same Head Bobbing switch.

CONTROLS opens CNFG00I0 with its 38 original key cells, four bottom buttons and
GFALL's Sprint cell. Defaults use Windows virtual keys, including F5/F6 for the
sheet and inventory, with comma and period for direct slides to free Shift for
Sprint. Click a cell, release the opening mouse button, then press a key or
mouse button. Escape cancels capture. Duplicate bindings are red and prevent
Continue until resolved. Defaults restores keys only. Unsupported joystick input
has an explicit notice. A capture cannot reinterpret its own mouse press as a
second grid click.

MOUSE opens CNFG01I0 with the original bounds at 0x17BA0C: Cursor/View, horizontal
and vertical sensitivity, turn rate and reverse vertical. The selected scheme
and sensitivity affect actual movement/look, not only the labels. The native
CNFG00I1 overlay is used for View-mode labels on the key screen. A menu's closing
click must be released before it can steer or activate in the world. Console
and focus resets cancel pending captures and contribute no simulation delta.

### Preferences

`play/config.c` owns **`gfall/settings.cfg`**, beside the executable and outside
ARENA2. Like GFALL's config, it has comment headings and readable `name=value`
lines: `resolution=640x480`, `fov=75`, `full_screen=off`, `head_bob=on`,
`skip_opening=off` (on: no logo or opening movies at start), `mouse=cursor` (or `view`), `reverse_y=off`, audio volumes in percent,
`detail` (0..127, stored only), `sensitivity_x`/`sensitivity_y` (1..15), and
`turn_rate` (0..15). The Bow setting in Controls → Mouse is saved as `bow=auto`,
`bow=classic` or `bow=draw`. Auto selects draw and release in View mode and
Classic in Cursor mode. Switches also accept yes/no or 1/0. Keys use the names
shown by the controls: `key.forward=Up`, `key.jump=K`,
`key.slide_left=,`, `key.sprint=Shift`, `key.swing=Right Button`. Names are case insensitive.
`Digit 2` distinguishes the keyboard's 2 from an old numeric VK code.
Older settings with the stock Shift bindings for Slide Left/Right get new slide keys.
If a custom action already uses Shift, Sprint gets a free key.
The previous numeric format (including `view_flags`, `mouse_mode`, `width`,
`height` and numeric bindings) is still read and rewritten in the readable form
on Continue. CRLF output opens cleanly in Windows 98 Notepad. Supported resolution pairs
are 320x240, 400x300, 512x384, 640x480 and 800x600; the engine can refuse an
unsupported card mode and fall back. Resolution changes in this file take effect
at startup. The Options panel does not claim a resolution selector it lacks.

Missing keys keep their defaults. CRLF, surrounding whitespace, blank lines and
whole-line `#`/`;` comments are accepted. Malformed/unknown entries and invalid
ranges reject the whole candidate, retaining defaults with an explicit log
message. Continue writes a temporary file, verifies it and uses the engine's
Win98 replacing rename; a missing CFG can recover its `.OLD`. Write failures
are reported without trapping the player in Options. Global preferences are
reapplied after loading a character, so an older save does not replace current
bindings or visual/audio choices. Escape, F10 and the console retain UI ownership.

### Save/load screens and reconstruction

The title's L/Load and Options Load open LOAD00I0's six real slots. Options Save
adds SAVE00I0's header. Click a slot to select it, then the header action or Enter;
a second click within 350 ms also confirms. Tab and arrows move the selection.
Saving opens a 31-character label prompt with working Accept/Reject buttons.
Cancel/Escape returns to Options or the title, as appropriate; Escape in a label
prompt first cancels editing. Empty, damaged and unsupported saves are identified
without replacing the current session. Every valid slot has its label and an
80x50 RGB565 preview when available. The app captures the world before opening
Options, keeping the panel itself out of the preview.

The UI uses `gfall/saves/S0001.SAV` through `S0006.SAV`. The numeric codec API
still permits 1..9999; the classic screen intentionally exposes six. **Version
3** retains the label/preview, pointer-free body/motion snapshot, HUD state and
up to 512 keyed world-change rows, and adds inventory/container details. Its
maximum file size is 128 KB. A file of any other version than the build's is
explicitly rejected (2026-12-02; version 2 was upgraded until then); DOS save
compatibility remains out of scope. The writer normalizes transient modal state
so a load resumes the world.

Before a save, `seam_capture_world` calls the existing world's keep adapter;
GFALL copies stable keys, door endpoints/locks and entity changes into its
session, with an explicit capacity failure. Motion includes feet, safe position,
vertical/horizontal velocity, crouch, ground/air state, heading/pitch, eye easing
and bob phase. On load the app releases graphics references, closes the old
place's temporary heap and texture cache, installs the saved keep, rebuilds the
Hold and restores the body/camera. UI assets are read before the place heap and
pictures retain their own copies, so they survive repeated loads. The departed
world is not saved over the incoming keep. Inventory and book screens now use
that state; combat, quests and the remaining rules are outside this slice.

The compact compass now keeps one BSS frame on the card and updates it only
when heading changes. This replaces 32 resident copies and makes room for all
six RGB previews within the existing 384 KB picture allocation. Closed previews
and the Mouse panel are freed. These are no longer needed when walking.

`tests/check_ui.c` drives the real controller: Name OK, both audio sliders and
a captured drag, fullscreen/bobbing indicators, key capture/cancel/duplicates,
Cursor/View/sensitivity/reverse, defaults/config round trips, all nine native
PNTER.CIF arrows/X, save naming, six previews actually drawn on the fake card,
and a saved door/player restored after rebuilding the Hold. It also execs a
fresh host process that loads through the title and checks character, position
and door state. Fixtures live under `build/gfall-ui-data` and are removed.
The compositor exports `build/gfall-{options,controls,mouse,save,save-name,load}.ppm`.
Binary checks still require the Win98 subsystem/import/CPU restrictions and
GFALL's stack probes; native tests do not certify target pointer feel or speed.


## Inventory, sheet, spellbook and books

The CFG writer now emits comments, named keys and on/off switches, as described
under Preferences. `build/gfall-settings.cfg` is a host-generated example.
Old numeric preferences are retained when read and rewritten on Continue.

### Source and ownership

`tables/itemdefs.c` and its generated `itemdata.h` supply all 288 original item
templates, group/index maps, clothing slot/style/dye tables, material modifiers,
body-part/shield rules, starting-spell IDs, effect names and loot matrices.
`tools/gfall-data.py` reproduces the data from FALL.EXE using the reference
checkout's LE reader; it is an authoring tool, not a build dependency. Runtime
GFALL reads ARENA2 in place and does not require the decomp checkout.

The behavior is translated from the reference's `src/hand/func_0005DE74.c`
(item construction), `src/hand/run_00095F82.c` and `src/lifted/inven.c`
(equipment and inventory), `src/lifted/equip.c` and `equip_0005FA0E.c`
(materials and loot), `src/lifted/kludge.c` (starting gear/spells),
`src/hand/func_0003B6CF.c` and `src/lifted/sheet.c` (sheet),
`src/lifted/pickbook*.c` (spellbook), and `src/lifted/book*.c` (books).
The imported original data is separate from GFALL's rules and tables.

`play/items/inventory.c` operates on stable object IDs. Item records retain group,
index, name, material, current/max condition, quantity, quarter-kilogram weight,
value, inventory/dropped picture, armor type, dye and book ID. Equipment uses
the original 27 slot numbers, including paired accessories, clothing layers,
two weapon hands and shields. A two-handed weapon clears the other hand;
class restrictions and broken equipment are checked. Taking an overweight item
leaves ownership intact. Gold transfers into the character's gold exactly once.
Removing an equipped item clears its slot before reparenting. The body receives
the actual carried weight for its water/movement rules.

Starting clothing is worn, while weapons begin in the pack, matching
`starting_equipment_give`'s equip argument. The Archer receives one long bow,
an iron battle axe and a separate stack of 24 arrows: index 17 is the bow,
18 is arrows. The class weapon's original fixed starting value is retained.
Clothing styles and dyes and metal recolouring use original lookup data.

A spellbook is a real group-27/index-0 item. Its type-9 spell records are its
children, seeded from `starting_spells_give`, including the custom-class magic
skill check. Moving the book moves access to its spells without copying them.
A stored book keeps its contents; the player's spellbook screen cannot use it.
Nothing recreates or rerolls those contents on an ordinary save/load.

### Screens and input

`play/items/possessions/` owns input and transient screen state. F6/the pack button
opens the four-tab inventory on INVE00/01, with the paper doll, twelve accessory
slots, live armor values, two scrolling item columns, Info/Equip/Remove/Use and
the Gold prompt. The right column is the searched container or a dropped pile.
Info displays the item's actual weight, condition, value and quantity. Use on
clothing changes its style; Use on the spellbook or a readable book opens that
screen. A paper-doll click uses the owner of the actual composed pixel.

F5/the portrait opens INFO00's sheet: name, race, saved career, level, gold,
fatigue, health, encumbrance and attributes. The four skill buttons use the
saved career, including custom classes; miscellaneous skills scroll. Rename,
attribute/vital inspection and the inventory/spellbook links work. Affiliations
and log currently report their empty state; History shows creation/reputation
information, not a reconstructed written biography. Level advancement and guild
membership systems remain later work.

Backspace/the spell HUD button, the sheet's Spellbook button or Use on the item
opens SPBK00. It lists the book's actual spells from SPELLS.STD, their icons,
elements, targets and effect names. Selection, scrolling, moving up/down and
deletion update the persistent records. The original SORT artwork
has no handler in the reference's nine-button table; this slice preserves that.
Casting/effect simulation, spell making and enchantments are not part of this
inventory slice.

`formats/book.c` owns a bounded file reader for BOOKS/BOKnnnnn.TXT: a 234-byte
header, page count and absolute offsets. The reader checks page count, offsets,
file size and token operands. The original reads up to 16000 bytes from a page
offset until token 246; some shipped books continue beyond the following page
index, so that offset is not used as an artificial terminator. The renderer
honors line/font/color/centering/x-position/picture tokens, with the original
font-slot mapping (slot 4 = FONT0003) and each font's own space width. Page
arrows, Page Up/Down, Go To Page and Exit work on BOOK00's parchment. Exit closes
the file and returns to inventory.

All these screens pause simulation and use classic menu pointer coordinates,
including the app's native input path. Nested books/spells balance the mode
stack and return to their parent. Escape first dismisses a prompt or popup.
Closing a modal consumes its mouse click until release. Status text from the
world cannot draw over a book. Book opening/page turns and button clicks use
the original sound IDs.

The adapter composes one 320x200 picture on revision changes. Idle frames do
not allocate, reread artwork or decode item pictures. A short-lived composition
heap owns decoded body/item pictures; uncapped archives newly read there are
forgotten before that heap is deleted. Fonts, interface artwork and the
container-icon CIF are read before the Hold's temporary heap. The composed
picture remains within the existing 384 KB card allocation, alongside the HUD.
The world's reserved creature-image slots are still synchronised when their
pictures stream in; adding treasure does not freeze the copied image table.

### Dungeon loot and persistence

Which modes open loot follow `click.c` (`loot_opens`, `play/input/activate.h`): a treasure heap or a dropped pile (`click_loot_container`) opens in all four modes, Info too; a corpse (`click_corpse`) and a house's chest or cupboard (`click_interior_model`) in Grab, Steal and Talk, Info naming it. A corpse's usable is told from a heap's by having no sprite of its own (its creature's entity is drawn). Until 2026-12-02 every one of them opened in Grab mode alone. Under the open sky a slain creature's things lie in a ground pile under its body: while the body lies there the pile is not drawn and is a corpse to the use key (`ground_aim`'s corpse), and once the body is gone it is a dropped pile again (`ground_cover`, `docs/entities.md`).

#### Taking part of a stack (ours)

FALL.EXE always moves a stack whole: a stack of arrows taken joins the pack's (`inv_merge_arrows`, held to 199), and its one number box (`inpstr_begin_number`) is the Gold button's. Arrows are the only items with a count, in FALL.EXE and here. Ours: a stack of more than one moved either way on the inventory page (taken from the right, or Removed from the pack) asks "How many? (1 to N)" first (`PROMPT_STACK`, `possessions_stack_frame`), on the same parchment as the gold's. The whole count is typed in, so Enter alone moves it all as FALL.EXE does; a digit typed first replaces it, Backspace takes one off, Up and Down or the wheel step it by one, and it is held to 1..N; Escape or Reject moves none. `inventory_transfer_part` (`play/items/inventory.c`) makes the part a new item of the stack's record (its fields, the high word of its id) with that count and leaves the rest: weight and value are per arrow, so both sides stay right. Into the pack the part joins the carried stack as a whole move does (what a full stack cannot take goes back to the stack it came from); into a pile or chest it joins a stack of arrows there when the two fit under `STACK_MAX`. A shop's counter is not touched: its stacks stay whole to be priced. Tested in `tests/check_ui.c` (`check_stack_part`).

The Hold adapter adds activation bounds for authored TEXTURE.216 flats and
random-treasure marker 199/19. Random markers settle onto the floor and currently
use the common 216/0 pile picture; fixed flats retain their own art. Grab mode's
normal activation ray opens the pile through the same wall/reach checks as
other usables. Info mode names it. Each pile has a stable place/thing key and
one persistent container record, including when emptied. Reopening cannot
reroll its contents or duplicate taken items.

The dungeon's original one-based table selector is converted to a zero-based
loot matrix. Generation retains the gold-by-level rule, the original `<=`
chance test, level scaling only for categories 2..5, and halving repeats.
Implemented mundane groups use the original templates/materials; books use the
installed catalogue. MAGIC.DEF enchanted loot, potion/recipe treasure and the
full book rarity selection remain for the magic/loot continuation. Empty first
rolls are retried up to 32 times; object capacity stays bounded. Corpse loot
will connect when GFALL combat and corpse ownership are implemented.

Remove/Gold creates a keyed ground container near the player. The adapter draws
one usable pile while it holds items; taking the last item removes that drawn
pile without discarding its saved ownership key. Piles and contents, equipment,
styles/dyes, gold, names, and spell ordering/deletions are version-3 saved state.
The schema remains GFALL's own, under `gfall/saves`.

### Verification

The host suite exercises all readable key names and old numeric preferences;
actual inventory/sheet/spellbook/book clicks; card picture allocation; idle
allocation/time stability; Archer bow/arrow quantities; equipment and drop/take
identity; carry rejection and single gold credit; storing/recovering a spellbook;
all installed book pages; real Hold treasure activation; no reroll on reopen;
visible dropped-pile creation/removal; exact disk round trips; and a fresh process
loading an equipped, looted character through the actual title menu. A version-2
wire fixture verifies upgrading and resaving without duplicating starting spells.
The host writes `build/gfall-*.ppm` for visual inspection. Win98/Glide playtest
acceptance remains necessary; host images are the composed indexed surfaces.

### Target follow-up: sound IDs and the two hands

The 2026-11-07 target report found grunts on UI clicks, a whoosh when opening
inventory/the sheet, and two equipped swords with only one visible on the doll.
These were adapter/presentation defects, not a rule limiting the player to one
one-handed weapon.

`sound_play` in the reference's `src/lifted/sound.c` loads a DAGGER.SND **record
ID**. The shared reader's `sndfile_clip` takes a **directory position** instead.
The seam must translate with `sndfile_by_id` first, for every GFALL sound.
For example, click ID 203 is position 360; position 203 is monster record 10292.
OpenBook ID 237 is position 384; position 237 is monster record 10410. Unknown
IDs stay silent. Do not change the reader's positional API: GFALL's soundscape
uses those positions deliberately.

The previous controller also played OpenBook on every possessions screen.
`inventory_open` in `src/lifted/inven.c` and ordinary `sheet_open` in
`src/lifted/sheet_0003B1F3.c` do not play an entry sound. Preserve that silence
for F6/F5; HUD clicks still play their normal click. The spellbook and readable
book play ID 237, and a book page turn plays 205. A future level-up sheet has a
separate sound in the reference, not an ordinary-open sound.

`inv_equip_item` in `src/hand/run_00095F82.c` and `inv_equip_in_slot_pair` in
`src/lifted/inven.c` put the first one-handed weapon in slot 19 (right), the
second in 21 (left), and replace the right when both are occupied. Two-handed
weapons clear the left; a shield in the left removes a conflicting two-handed
weapon. GFALL's existing slot rules already follow these cases.

The missing drawing rules are in `src/hand/func_0005978F.c`,
`paperdoll_add_item`: weapons use the female archive one below the male archive
(except shared bow archives 432/433); a right-hand one-handed weapon uses the
next image record; the left-hand one-handed weapon gets five added to its draw
layer. Both hands must be drawn and written into the pick mask. Apply these
changes to presentation values only, preserving the saved inventory image.
Equal draw layers are inserted before existing entries, as in the original.

Host regression checks compare the seam's actual mixed PCM with independently
identified archive entries, check silent ordinary screen entry, render/pick both
Longsword variants for both genders, preserve saved image IDs, and exercise
third-weapon, two-handed and shield replacement. The host emits
`build/gfall-dual-swords-male.ppm` and `build/gfall-dual-swords-female.ppm`.
The corrected sounds and hand artwork still need target listening/playtesting.

## Inventory completion — 2026-11-08

The ordinary inventory and spellbook-item continuation is implemented. Combat,
casting/effects, enchanted-object generation, potion/recipe systems, commerce,
wagon access, skill advancement and quests remain their respective roadmap
systems; inventory does not fabricate their records or effects.

### Rules and descriptions

`play/items/describe.c` expands the original TEXT.RSC item records rather than a
generic stats box: 1000 armor, 1001 weapons, 1003 miscellaneous items, 1004
empty soul traps, 1007 letters of credit, 1009 book title/author and 1011 arrows.
Material, armor modifier, weapon damage, condition, worth and quarter-kilogram
weight follow `inv_item_info` and the named `parse.c` macros. The condition
thresholds are 1/5/15/40/60/75/91/101, not equal fifths. Helm/shield material
text is empty in the original. Magical powers, filled traps, poisons, potions,
recipes, quest letters and property descriptions will use their corresponding
record types when those systems are added.

Book rarity follows `item_init_book(item, index)` and `book_pick_random`:
the item's tier 0..3 filters the installed books by the signed header value
at offset 228 minus one. It does not use player level. The authoring extractor
retains that metadata alongside book IDs; the book reader supplies full title
and author for Info without opening a reading screen.

Painting Info reproduces `item_info_painting`: a saved seed chooses one of 180
PAINT.DAT entries, its four ten-byte lists choose TEXT.RSC 6100/6200/6300/6400
phrases, and record 250 supplies the caption pattern. `formats/lore.c` bounds
those reads and NAMEGEN.DAT's set directory. The artist follows the original
first/surname rules for banks 0..7, including Redguard suffixes and Nord `sen`.
The original instructions confirm that `%an` draws gender before bank.
The selected `APAINT.CIF`..`WPAINT.CIF` frame is decoded only when composing
the changed screen and freed afterward. Inspection uses a local Watcom RNG
seed, giving stable art/captions without reseeding the live world simulation.

### Pack, equipment and transfers

The original group-to-tab table places books, gold, jewellery and ordinary
miscellaneous items under Clothing & Misc; gems and ingredients use their
original Ingredients tab. The tabs select the pack category. The right-hand
container keeps its full list and scroll position, as in `inv_select_tab` and
`inv_list_right_item`. `inventory_rows` still queries all ownership;
`inventory_list` hides worn items from the player's list while preserving
their weight and ownership. The doll/accessory slots remain their access path.
Info/Equip/Remove/Use follow `inven_000945C0.c` and `inven_000946D4.c` on either
column: Equip on loot takes and equips it, Remove takes it, and Use reads a
ground book or changes a clothing style without taking it. Book contents remain
available only while the spellbook is carried. The small inventory arrows use
their actual 48..63 / 184..199 button rows; the stone between is inert.
The right header centres the container icon above its weight readout.

`inv_merge_arrows` has no general quantity prompt. Dropping moves the complete
stack; taking merges into one carried stack and clamps it to **199**, deleting
the incoming stack including overflow. That original loss of excess arrows is
preserved deliberately. The carried stack can be updated even when the object
pool is full. Gold's amount prompt, carry checks, stable item identity, empty
container persistence and dropped-pile removal remain in place.

Equipment sounds use the original per-weapon table and armor/clothing/jewellery
IDs. Weapon-ready sound follows the equipped weapon's index. Cloaks now add the
first style as a back layer at order zero, matching `paperdoll_draw`, while
retaining their front style and owner mask. The Khajiit Suit leaves the
head's opaque pixels visible where its collar overlaps. Cycling a clothing style rewinds
within its contiguous original style range. Neither layering nor hand-specific
art changes the saved inventory picture.

### Owned spells and UI

An owned type-9 record stores its editable name and icon; its index refers to
immutable SPELLS.STD effect parameters. The header strip edits at most 24 name
characters. Left/right icon clicks move forward/backward through 69 icons.
Subtype names come from the original tables. The three effect boxes show the
correct 1200+ help record, expanded with that effect's duration, chance and
magnitude parameters. Long descriptions page on parchment with Page Up/Down,
Enter/Space or a click; Escape dismisses the popup before its parent screen.

The scrollbar supports dragging, track paging, arrow repetition and Page Up/Down
with shared drawn/hit geometry, and the mouse wheel a row a notch (ours: every
list has it, `docs/game-additions.md` entry 81). Up/Down exchange adjacent owned spells and
rebuild from the first row, as `spellbook_build_list` does. Delete is immediate
in the original; the earlier confirmation prompt has been removed. SORT is
still artwork without an original button-table entry. Creating a spell compacts
old order gaps before appending and respects the original 128-spell limit.
No idle screen rereads artwork or allocates picture data.

### Save and verification boundary

Schema **4** adds an explicit spell-icon field to each object record and uses
the existing name field for owned spells. Version-2/3 saves are decoded with
their original wire sizes and upgraded before validation; existing spell
definitions seed their editable name/icon once. A later schema-4 load preserves
edits, ordering and deletions. Saves remain under `gfall/saves` and preferences
under `gfall/settings.cfg`, with no DOS-save compatibility requirement.

Host tests cover original description macros/thresholds, painting stability,
Take-and-Equip and worn-list filtering, common-book rarity and ground reading,
whole-stack transfers/merge overflow and a full object pool, actual spell-name
and icon clicks, reordering/deletion, complete Paralysis help and page bounds, exact save
round trips, independent version-2/3 wire fixtures, and a fresh process loading
edited spells and 199 arrows through the actual title Load screen. Screenshots
include `build/gfall-{item-info,painting-info,spellbook-edited,spell-effect-help,spell-effect-help-long}.ppm`.
These checks establish host behavior and composition; Win98/Glide appearance,
sound, input and performance still need the target playtest.

## Weapons and dungeon combat — 2026-11-08

`weapon.c` owns active hand, right-button gestures, the five-frame melee clock,
and bow draw/release/reload. `combat.c` owns hit chance, damage, equipment wear
and injury feedback; `dungeon.c` owns creature combat, health and swept arrows.
`anim.c` interprets the original ASCR frame, branch, wait, record and event
opcodes used by MONSTER.BSA. An action ends where FALL.EXE hands the monster
back to its think: a jump back to the walk loop, a bow's loop on its standing
picture, or a frame held for good (op 3 with a wait of 0, `ANIM_WAIT_HOLD`),
which seven spells end on: the Ghost's, the Frost Daedra's, the Daedra
Seducer's, the Vampire Ancient's, the Daedra Lord's and the two Liches' (until
2026-12-04 those stood frozen after their first spell). `foegear.c` builds `monster_give_equipment`'s three
tiers as persistent items on each eventual corpse. No GFALL combat code is
linked into GFALL.

The reference is the byte-matched `/home/shade/git/daggerfall-decomp`, especially
`weapon_start_swing`, `weapon_player_update` (0x72E85), `weapon_bow_update`,
`weapon_melee_strike` (0x733AD), `weapon_arrow_update`, `damage_resolve_attack`,
`damage_roll_to_hit`, `item_wear_from_hit`, `monster_init` (0x78566),
`monster_give_equipment`, `ai_creature_think` and XnGine's ASCR interpreter
(0xC013B onward). `tools/gfall-data.py` verifies FALL.EXE's reference checksum
and extracts the weapon CIF/skill/swing tables, body-part distribution, monster
stats, signed armor bytes, WORD damage pairs, corpse pictures and original
animation scripts into `tables/combatdata.h`. The authoring tool is not a build
or runtime dependency.

Controls use the configured actions: **A** readies/lowers, **S** switches hands,
and holding the right button while making a deliberate mouse stroke swings.
Motion belongs to the weapon during that gesture, so View mode does not turn
the camera with the stroke. A quiet held button does not swing. Normal swings
strike at frame 2; the unarmed kick's script strikes at frame 4. One strike
spends 11 fatigue. Swing frames wait `(115 - SPD) * 3` milliseconds. The original
16 sectors select six swing groups and the original hit/damage modifiers.
An upward thrust is +10 to hit/-4 damage; a downward chop is -10/+4.

A readied bow with Classic controls draws to frame 3 and waits for a right-button
press. With draw-and-release controls it stays lowered until the attack button
is held. Mouselook can aim during the draw. Releasing the button fires once the
bow reaches full draw, and a menu or focus reset cancels the draw. The arrow
fires at frame 5, consumes one carried arrow and spends 11 fatigue. Reload is
`(100 - SPD) * 10 + 1000` milliseconds. Empty bows lower with a message. The
render-dependent original bow/arrow steps use a 60 Hz time base here: arrows
travel 40 units per tick, at most 2048 units from launch. Segment sweeps resolve
the nearer wall or target, so a long render frame cannot tunnel through walls.
Arrows hitting a creature are retained in its loot; incoming arrows enter the
player's inventory. Recovery respects the original 199-arrow merge cap.
Incoming damage is attributed to the shooter; the original `weapon_arrow_update`
passes the player as both participants for a hostile arrow. That original
self-attack bug is not reproduced.

The app adapter decodes WEAPON##.CIF, mirrors the active left hand and applies
GFALL's extracted item-color remap. It keeps one mutable 320x200 cutout on the
card, updating changed tiles only; no per-frame CIF allocations. Weapon art is
anchored immediately above the HUD, or at the bottom in full screen. Creature
attack, hurt, ranged and corpse pictures are supplied alongside walking art.
The original ARCH3D **99800** arrow mesh has 16 reserved transient draw slots.
The engine's optional `Scene.solid_models` prefix excludes them from physical,
activation and sight rays while retaining them in normal textured rendering.

Health is rolled once using each monster's original dice and bonus. Skill,
material, proficiency, race, body-part armor, backstab, critical-strike and swing
terms feed the damage path. Hit chance is clamped to 3..97; deliberately retain
the original attacker's-Dodging term. Mundane armor protects its body parts,
and shields add defense to their listed parts. A hit that deals health damage
wears the struck armor piece by a tenth of the damage, rounded to the nearest
point. When that rounds to zero, rolls 1 through 19 out of 100 wear it by one.
An iron cuirass starts at 4,096 condition, and Info still says “New” at 92%
condition or above. Broken player gear is unequipped. Creatures react to hits, become
hostile, can pursue and strike, show hurt/blood and leave nonsolid lootable
corpses. Player damage updates live health bars and a red hit flash. Death stops
play and offers Load, return to title, or Quit. Cancelling Load returns to those
choices; an empty save directory cannot strand the player.

**A death as it plays (2026-11-30, ours, the user's design; `play/character/death.h`).** FALL.EXE gives a dead player a second in which the view
sinks to the floor while the world runs, then fades to black, plays the funeral and returns to the title. Ours: the player reels (forced, the view
rolling left and right, growing, 0.6 s), then falls (the eye drops to 20 units over the feet as a body falls and the view rolls a quarter turn onto
its side, 0.8 s; the body's fall, DAGGER.SND 17, as it lands), then lies there: free to look about with the mouse, nothing else, while the world
goes on (the creatures, which take no dead player for a target, the street, the clock). After a short grace a key or a button fades the frame to
black (1 s), the funeral plays (ANIM0012), and the choice screen follows. The weapon's hand and the crosshair go from the first frame. The music
is cut and the death song plays from the first frame through the choice (`GCURSE.HMI`, FM `FCURSE.HMI`: the user's choice, "it sounds
pretty final"; ours, as FALL.EXE has none). `play_dead()` is the choice screen only; `death_dying()` the sequence before it. The roll
goes to the engine through `move_roll` and `gfx_set_roll` (a true roll of the view since ENGINE's 8bf45e6: the world, the sky and the sprites roll,
the HUD does not); the fade through `death_fade` and `gfx_set_fade`, set every frame (the engine holds it), 0 again from the funeral on.

Schema **4** remains sufficient. Entity `Keep.game` bytes carry a combat marker,
alert flag and current/max health. Engine keep fields carry position and corpse
pose; corpse containers and enemy gear are ordinary owned objects. The player
entity record's flag stores the active hand. Transient swings, arrows and blood
are cleared on load. Save remains `gfall/saves`; settings remain
`gfall/settings.cfg`. The app saves entity state directly with `keep_save`:
`world_keep_save` would overwrite an GFALL kill from the borrowed builder's
private loading-state array. During reload the builder sees live entities first,
then GFALL restores its own health/death state, allowing corpse art to load.

Host checks cover original data/formula cases, ASCR strike events (including a
werewolf's two), swing/kick hit timing, fatigue, hands, bow ammunition, projectile
flight and wall blocking, nonblocking visual meshes, injury and death. A fresh
process loads a save made after killing a real Hold creature through the actual
title Load screen, verifies its visible corpse and loot usable, and captures it
again. Fake-card previews are `build/gfall-weapon-{swing,fist,bow}.ppm`.

This completes the first weapon/combat slice, not every creature behavior.
Remaining here: original wall-following/sensing/fleeing and inter-creature teams,
creature spellcasting and disease/poison/curse hit effects, enchantment/artifact
strike effects, collision damage from knockback, exact human/guard special
initialization, the original death movie, rest encounters and full dungeon survival.
The motor currently uses engine bodies and direct pursuit; bow and arrow timing
has the explicit time-base adaptation above. Target appearance, sound and
crowded-combat performance still require the Win98/MMX233/Voodoo playtest.

## Combat playtest repairs — 2026-11-08

A stationary right click can activate treasure with a melee weapon drawn.
Mouse motion belongs to the swing; a readied bow keeps its release click.
The configured Activate Cursor key also picks in Cursor mode. Corpse use boxes
have a real horizontal basis, avoiding an infinite horizontal pick volume.

Small creatures' step height is bounded by a quarter of their height, keeping
their upper collision ellipsoid nonzero. Flying pursuit passes its vertical
velocity through the body's sweep instead of changing feet coordinates outside
collision. Floor contact and gravity continue during attack and hurt poses.

GFALL opens and closes the MIDI player alongside sound effects. The Hold's
existing soundscape chooses its dungeon music from MIDI.BSA. Creature voices
use `monster_ambient_sound` (0x6310D) and `monster_play_sound` (0x633BC): numbered
DAGGER.SND records `10000 + mobile_id*10`, with the idle/pursuit/close variants
and guard record 11461. Voices are positional within 1024 units. The current
motor spaces them with a 2–6 second timer rather than a render-frame random
trial; attack calls have a two-second minimum spacing. Class confirmation plays
`title_menu`'s record 217. Device output still needs target testing.

The death screen restores retained title/menu pictures before starting again.
The Save menu and save writer reject a dead character. The reader rejects older,
checksum-valid dead saves with an explanation, leaving the current state intact.
No save schema change is needed; saves stay under `gfall/saves`.

The spellbook retains the inventory or character sheet underneath it. Opened
from the HUD, its outside pixels are transparent over the world. Inventory item
images use `size_fit` (0x7D19B) and `inv_draw_item_image`'s inset, including the
original fixed-point rounding and shrink-only rule. Container header art also
fits its header cell, instead of spilling into the item list.

`tgm` toggles GFALL's process-local god mode; `tgm on/off` also work. It restores
health, stamina and magicka, blocks player damage (including falls), suppresses
stamina debits, and makes reachable, unobstructed player attacks connect despite
hit rolls or material immunity. Arrows are still consumed and walls still block
attacks. `magicka_cost`/`magicka_spend` provide the zero-cost protected path
for casting; actual spellcasting and drowning/breath simulation remain future
work. God mode is not serialized or written to settings.

Regression checks cover drawn-weapon pickups, nested spellbook backgrounds,
class confirmation sound, the Hold's dungeon song, small-creature floor contact,
flying pursuit into a floor, empty-save death recovery, old dead saves, icon
fitting, god-mode resource protection and repeated certain hits. UI previews
include `build/gfall-{spellbook,death,title-after-death,dungeon-loot}.ppm`.

## Pile clicks, creature variants and Rest — 2026-11-08

`intrface.c`'s `steer_center` calls `click_activate` for a left click in the centre
X region. That path now works with a drawn weapon. The arrow regions continue
to steer; right-click activation and View mode retain their existing routes.
The regression places the player at standing height outside a real Hold pile's
hit box, projects the pile onto the screen and drives its left click through
`play_frame`, rather than testing a ray whose origin is already inside the pile.

The walking archive is also the source for a creature's attack, hurt and ranged
pictures and its ASCR variant (`monster_init`, 0x78566). Combat art is shared by
kind **and** archive. Ranged records 20 and 25 are both loaded. Thus a male rogue
does not become female when struck, and a shooting creature keeps its proper
animation. Classic's template flags intentionally allow ranged attacks on
several humanoid classes even though their generated loot includes a melee
weapon; this capability remains. The adapter reads animation timing from the
same selected archive.

Flying creatures use `body_fly_step`, a full-body three-axis sweep without the
walker's floor search or stair snapping. Pursuit, knockback and idle contact use
that same path. Enemy impacts, misses/parries, body falls and arrow releases
are positional sounds, just like voices; they no longer use the flat UI path.
Initial voice timers are staggered. A real DAGGER.SND clip is tested at near,
middle and out-of-range distances; the engine's attenuation formula is unchanged.

`rest.c` owns Rest's input and hourly recovery. The campfire and Rest key open
REST00I0; timed rest and loitering use REST02I0, until healed uses REST01I0.
For a while accepts 1–99 hours; loitering accepts 1–3. Escape or Stop cancels.
Each hour passes 60 game minutes; loitering does not heal. `rest_recover`
(0x71606) supplies Medical/Endurance health recovery, one eighth of base fatigue,
one eighth of maximum magicka unless the class forbids recovery, and a Medical
use. Rest is refused in water, off the ground or with hostile creatures nearby.
Running rest checks that enemy condition again. Its interface is a keyed overlay
over the world and HUD; previews are `build/gfall-rest-{choice,running,healing}.ppm`.
Random rest encounters, disease/curse updates and six-hour skill advancement are
still pending alongside their respective systems. No save-format change is needed.

## Dungeon locks and teleport arrivals — 2026-11-08

`play/travel/doors.c` owns ordinary dungeon lock rules. Grab activation reports the
original difficulty message; Steal activation picks the lock. The source is
`lockpick_door` (0x1345E), `lock_show_difficulty` (0x138E4) and `door_try_open`
(0x7425E). For ratings 1–19, the pick chance is Lockpicking +
(character level − lock rating) × 5, clamped to 5–95, tested against an inclusive
0–100 roll. Each real attempt trains Lockpicking once. A failure remembers the
skill value and prevents another roll until that value changes, including after
a save/restart. Success unlocks and opens the door with sound 60. Ratings 20 and
above resist ordinary picking and do not train the skill. Original difficulty,
failure and success text is extracted into `tables/doordata.h` by the existing
authoring tool; boosted skill hints are bounded to the last valid table entry.

When a melee hit frame strikes no creature, the centre ray can strike a door,
as `weapon_melee_strike` (0x733AD) does. The door must be within 100 horizontal
world units, reachable by the ray and unobstructed by a nearer wall. Unlocked
doors open or close. Bashing a locked door trains Stealth, sounds PlayerDoorBash
(9) at the door and tests `roll(1,100) <= 20 − lock rating`; ratings 20 and above
cannot break. Bow attacks stay on the projectile path. Levers and lifts are not
lockpick/bash targets. Doors and their chains refuse another use while moving.

A keyed mover's game bytes use marker `0xd1`, byte 1 for a recorded failure,
bytes 2–3 for the underlying lock rating, and little-endian bytes 4–7 for the failed Lockpicking value. Successful attempts
do not overwrite the last failed value. The existing `Keep.lock` and `at_end`
retain unlocked/open/closed states. Schema 4 already carries these fields and
game bytes; no format change or DOS-save compatibility is needed. All saves
remain under `gfall/saves`.

GFALL now takes the engine's pending teleport into its own body, camera and
saved pose before movement, combat or a newly opened modal. Original link action
14 (`run_0006480F.c`) preserves the player's yaw and pitch; GFALL therefore
ignores the borrowed builder's target-facing value. The builder supplies a
standing-eye target over its selected floor. Arrival preserves crouch and uses
that floor, resets movement/fall tracking and clears the previous safe position.
The actual game body is registered for touch triggers, including its crouched
height. The engine's arrival guard prevents immediate return through a paired
pad. Closing a place discards an unconsumed arrival.

The only engine change is generic persistence: teleport movers retain changed
locks and game bytes, while their motion endpoints remain ignored. The engine
contains no lockpicking, bashing, character, skill or original-action rules.

Tests cover probability boundaries, skill training, blocked/out-of-range rays,
magical locks, retry suppression, saving a picked door while closed, and paired
touch teleports with a crouched body and retained view angles. The fresh-process
Hold combat round trip additionally locks two real Hold doors in its fixture,
picks one and fails the other, then checks both outcomes after rebuilding the
place. The unmodified Hold is not assumed to contain two naturally locked doors.
Generic engine tests cover a teleport lock, retained game bytes and removal of
unchanged rows.

The following gameplay slice adds trigger dispatch, ordinary traps and
non-motion effects, creature alert reactions and original motion timing, below.
Secret-door activation and magical Open/Lock spells remain.
The teleport path is host-tested with synthetic paired pads; target acceptance
in a dungeon containing portals remains.

Verification: `make gfall-host` and `make -j2 all` pass, including the full
engine/game host suite, fresh-process Hold reload, Win98 PE/CPU validation and
GFALL stack-probe checks. `build/gfall.iso` contains the rebuilt GFALL.EXE.
The full-suite teleport fixture explicitly settles arrival state left by prior
engine tests before entering its first pad; no target playtest is claimed.


## Dungeon gameplay systems — 2026-11-09

This extends the playable Hold; it does not complete every dungeon system.
Rules stay in `src/game/dagger/play/`. The place adapter exposes raw
model actions and supplies geometry, keys and art. It does not decide GFALL's
skill, encounter, trap or survival rules.

### Sensing and navigation

`ai.c` translates `ai_stealth_check` (`monster_0006328F.c`),
`ai_move_toward_target`, its octant lookup and corridor centering (`monster.c`).
Detection shares the original once-per-game-minute Stealth roll, distance limit,
momentum and odd-minute checks. Attacks and successful door use/picking or
bashing alert creatures. The attacked source wakes regardless of its check.
Awake enemies turn gradually, pursue through collision bodies, try the original
axis directions and corridor grid when blocked, and run the give-up check.
Ranged enemies turn into their firing arc instead of stalling while misaligned.

Three rules of it a later edit has to keep (2026-12-02, `docs/fixed-bugs.md`):
a step no longer than what counts as having moved is "arrived", never "stuck"
(a creature at its stop, `WALK_STOP_SHORT` from its target, must not start a
detour); a creature snapped onto its 64-unit corridor line is unblocked and
tries the way ahead again (`func_00063ED8`); and a shooter has its far band only
with the target in sight, walking after it otherwise (`ai_creature_think`, flag
128). In Privateer's Hold 78 of 80 chases from a place with a clear line reach
the player; the two that do not are a creature penned behind a 33-unit rise, the
original's limit.

Creature health Keep rows marked `0xc1` now also hold blocked/direction/turn
state, give-up, stuck, detected and previously encountered flags. The give-up
byte counts units of four ticks, rounded up (`FOE_ROW_GIVE_UP_UNIT`): the
watch's count of 600 (`WATCH_GIVE_UP`) is past a plain byte. Earlier health
rows remain readable. Navigation still uses the engine's collision solver and
frame-time movement rather than importing XnGine. It is not a pathfinder:
original axis navigation can oscillate against an isolated wall. Fleeing, teams,
inter-creature targets, illusion effects and complete human/guard initialization
remain. Movement around real stairs and crowded rooms needs target acceptance.

### Action chains

`actions.c` owns original link dispatch from `run_0006480F.c`. Triggers 1–7
match their event; 8 accepts use/touch/melee/projectile (2/3/5/6), and 9 accepts
use/touch (2/3). Door pick success/failure emit 7/4, melee misses and arrow wall
impacts reach action models, and touch callbacks retain their provenance.
Linked ordinary actions start concurrently. A riddle defers its following chain
until a case-insensitive accepted answer; cancellation/wrong answers stop it.

Implemented actions are motion 1–8, no-ops 10/13/29, text 11, riddle 12,
teleport 14, lock/open/unlock/close 15–20, pulsed damage 21, elemental direct
damage 22–25, magicka drain 28 and sound 30. Text uses TEXT.RSC 8600+parameter;
riddles use 5400+parameter and answers 5656+parameter. The answer is bounded to
16 characters. Both use the existing parchment composition over the world.
Doors retain their underlying rating through unlock/relock, including an action
changing that rating before a save. Grab/Info/Talk use the same ordinary door
path; Steal picks. The original recursive key check is implemented too: the
unshipped item slot 27/3 must have both value and message matching the location
ID (the callback ignores lock level); a successful opening consumes it. Shipped
Daggerfall does not generate this unused key slot.
Damage actions call the original direct-damage path, which does not perform the
spell bundle's separate resistance roll. `tgm` protects damage and magicka.

Motion duration uses the original BIOS clock (18.2065 Hz); directional actions
2–7 use 50 ticks. Geometry and collision still move through generic movers.
Keep game bytes 8–15, marked `0xa2`, save the link's active/reverse/begun flags,
elapsed BIOS ticks, remaining pulse milliseconds and normalized motion fraction.
Partial movers resume without replaying start sounds or starting their chain.
Pulse clocks are per link here; the original shares a damage/poison/disease timer.

Kinds 31 (quest flag), 99 (special) and 129/130 (combination) remain explicit
logged gaps. Kinds 9 and 26/27 and magical Open/Lock are now connected by the
magic batch below. Secret-door-specific rules remain. This interpreter does not yet
cover arbitrary flat actions or all original object flags.

### Progression and survival

`progress.c` follows `rest_close`, `raise_skills`, `skill_ready_to_advance`,
`level_skill_sum` and the sheet's level-up code. Rest checks skill uses only
when more than 360 game minutes have passed. Thresholds include original skill
factors, the class's 16.16 advancement multiplier, reflex adjustment and
1.04 raised to the current level. Each eligible skill rises at most once per
check, with the original mastery cap. The career sum selects a level change;
a gain adds the original random health/Endurance amount and 4–6 attribute points.
The sheet allocates/refunds points above its saved opening floors, refuses to
discard unspent points, and highlights raised skills. Intelligence updates the
stored magicka ceiling. Allocations, skill highlights and the baseline survive
save/load. Guild training and affliction-related skill adjustments remain.

`survival.c` and `move.c` follow `fatigue_update`, `breath_update` and
`player_movement_update`. Ordinary/running/climbing minutes cost 11/88/22
fatigue; a non-Argonian's failed Swimming check costs 44 instead of 11.
Exhaustion near an enemy is fatal; otherwise it passes an hour and applies
rest recovery. Action fatigue also respects `tgm`.

Swimming and levitation use collision-constrained free movement; up/down moves
at 80 world units per second. Heavy swimmers sink. Underwater breath starts at
half Endurance, capped at 50, and uses the BIOS timer; Argonians skip alternating
decrements. Water Breathing and god mode protect against drowning. Remaining
breath draws in the original right-edge bar and persists with its clock phase.

Wading (2026-11-29; FALL.EXE's `D_001962A0`, `collide_step_player`): out of doors, with the body on the land itself and the ground tile under it water (`wild_tile`
0, FALL.EXE's `ground_tile_at`: the sea, a lake, a town's pond or canal), the player wades. The ground there is no lower; the view sinks 50 (`WADE_EYE_DROP`), the walk is
the swimmer's quarter speed unless water-walking, running and the crouch key do nothing, no rest is allowed, no creature comes and the step is a splash (`move_wading`,
`play/input/move.h`). Ours: the view eases down and up and never sinks under the ground. Kept as the original has it: a water-walker still sinks and splashes. The view
sways too (2026-11-30): wading or swimming, a slow roll of about a degree and a quarter either way, there and back in four seconds, and for the swimmer the eye's
bob, from FALL.EXE's two tables taken smoothly between their steps (`move_roll`; the program gives it to the engine's `gfx_set_roll` each frame). The tile under the feet is looked up when they come onto another tile, every frame only while it is water.

A creature with no floor (2026-11-29, ours): a walker in the air with no target left still falls (`combat/motor.c`), and a kept creature with no floor within `ENC_FLOOR_DOWN` under it is put on the nearest floor over it when its place comes back (`settle`, `combat/encounter.c`); flyers, swimmers and corpses are left as they are.

Footsteps (2026-11-29; `footstep_sounds`, `play/input/steps.c`): a step sounds each `FOOTSTEP_STRIDE` 100 units walked on the ground, never mounted, from six pairs of
clips taken in turn (`footstep_sound_ids`): the land's out of doors (the snow's while it snows), the wooden floor's in a building, the stone's in a dungeon (shallow
water's with the feet in its water, the splash swimming at the surface, none with the head under), and the splash when wading. In a dungeon the step is the floor's own
kind (2026-11-30: the body's `surface`, the ARCH3D plane's byte: wood and earth on a few models, stone on the rest). Test: `check_wading` (`check_world.c`), on Daggerfall's pond.

Climbing requires an actual near-head-on wall contact and the original hold
delay, rather than mistaking a short ordinary walking step for a blocked move.
It trains Climbing, moves at one-third speed, checks failure by the original
minute/race rules, and stops when facing away or clearing the wall at foot
height. Saved climbing state restores with the physical body. Guild breath
bonuses, broader condition effects and exact ledge handling on the target remain.

### Rest encounters and persistence

`encounter.c` follows `mplace.c`'s table windows, rolled land slots 1–6,
12-minute rest checks, 1-in-36 interruption roll and hidden 384–768-unit spawn
ring. Loitering does not roll encounters. Table preparation seeds from the
location ID and restores the original saved `rand()` result; it does not consume
hundreds of gameplay rolls. Encounter tables and navigation/skill constants are
extracted from the verified FALL.EXE by `tools/gfall-data.py`.

The adapter prepares encounter art before the card opens the place. Matching
combat poses are shared; absent walk/idle pictures are decoded into separate
slots without activating distant placed enemies. Invisible resource references
let the existing renderer budget those slots. No image decode/upload is added
to an encounter frame. Live actors use the engine spawn pool and join the same
GFALL AI, combat, equipment and corpse-loot loops as placed creatures.

Eight persistent encounter records retain unique keys, kind, walking archive
(including humanoid sex) and initial position. Their Keep rows retain movement,
health, death and AI. Failed placement creates no saved actor; failure to restore
a saved actor fails place opening. Schema 5 explicitly serializes progression,
survival, stealth time and encounters (348 added wire bytes), validates their
ranges/identities/archives and upgrades schemas 2–4. Saves remain GFALL's own
files under `gfall/saves`.

Adaptations: encounter capacity is eight; no dead-slot reclamation is implemented.
The engine's floor/visibility search replaces XnGine's search. Failed placement
currently happens before rolling combat stats, unlike the original. Rest still
advances/recoveries by whole hours, stopping on its first successful encounter.
Other places and their encounter tables/actors await travel integration.

### Verification and acceptance

`make -j2 all` passes: full engine/game host checks, generated-data checks,
layer checks, Win98 PE/import/CPU restrictions, stack-probe validation and ISO
packaging. `make gfall-host` also passes. `build/gfall.iso` contains GFALL.EXE.
Host cases cover trigger matrices, concurrent chains, trap/mover phase reload,
right/wrong riddles, touch provenance, six-hour thresholds, saved level points,
wall contact/climbing, swimming, breath/drowning, fatigue collapse and encounter
placement/combat/codec validation. A fresh process loads an actual Hold save with
both a killed placed creature and a killed rest encounter, checking physical
positions, corpse art and loot usables. Painting captions now expand their nested
male/female name macros while keeping inspection's RNG local.

No new target run is claimed. On the MMX233/Voodoo1, accept wall navigation and
climbing/ledge behavior, underwater controls/breath, rest interruption and
save/restart, traps/riddle input, level allocation, and the extra art's RAM/VRAM
and frame-time cost. The magic batch below adds creature spells and ordinary
poison/disease. Curse systems, enchantment strike effects, knockback collision
damage, the special actions listed above,
the original death movie and the wider world are still unfinished.

## Magic and ailments — 2026-11-09

GFALL now casts its owned standard spells. The Cast key/HUD opens selection;
inventory Use of the spellbook keeps its editor. Selecting a spell closes the
book before payment/casting, so Recall and Dispel can open their own modal.
Self spells apply immediately; touch/ranged/area spells wait for a mouse press.
Recast and Abort are connected. Abort does not refund. Status (key or HUD)
shows active effects and ailments. Each cast trains its effect schools and
raises original event 73. Dead characters cannot cast through the console.

### Rules and source

The reference is the byte-matched `/home/shade/git/daggerfall-decomp` and the
verified `FALL.EXE`, not GFALL's rules. `tools/gfall-magic-data.py` verifies the
executable SHA-1 against `config/fall.sha1`, then extracts the effect metadata,
43 cost rows, schools/formulas/target multipliers, element bits and sound IDs,
12 poison timing rows, 17 disease records, creature spell/disease lists and
undead/daedra categories into `tables/magicdata.h`. Runtime needs only ARENA2.
Regenerate with:

```
python3 tools/gfall-magic-data.py /home/shade/git/daggerfall-decomp daggerfall/DAGGER/FALL.EXE
```

`magic.c` follows `spells.c:spell_cost`, the seven cost formula functions at
0x3937B–0x3988A, `runspell.c:cast_spell_on`, `spell_resist_check`,
`spell_compute_values`, and the effect/end handlers in `spfx.c`, `maplogic.c`
and `hand/run_0008A550.c`. Preserve integer division order, signed 16-bit cost
subtotals, five-point minimum cost, chance byte wrapping and 16-bit durations.
Resistance returns a damage percentage in 5% steps, including class flags,
Breton/Nord bonuses, caster level and elemental protection. Absorption,
reflection and Spell Resistance precede the elemental roll.

Effects include damage/continuous damage, healing, attribute drain/transfer and
fortification with exact applied-delta undo, paralysis/Free Action, cures,
regeneration, elemental resistance, Shield's consumable point pool, illusion
conditions, pacify/charm, disintegration, banishment, Soul Trap, dispels and
movement conditions. Matching group/subtype/target extends duration without
applying the bonus twice. A zero-round effect ends on the following minute,
as `book.c:spell_tick_spell` does. Spell and ailment ticks are interleaved by
minute during time passage. Normal invisibility/chameleon/shadow break on a
hostile act; the original undead/daedra list and 4%/8% detection rolls remain.

Open is consumed by an attempted non-Steal activation of a locked door. Wizard
Lock closes an open door and gives it the caster's level as its lock rating.
Their original condition bits and saved chance are represented by effect rows.
Recall sets or consumes a saved anchor with position and view; it currently
returns only within the loaded place. Dispel lists spell bundles and removes
the selected bundle, with the original self-cast exemption and level chance.
Soul Trap creates an owned type-20 soul child in an empty carried gem on death;
Info expands TEXT.RSC's `%hs` to the trapped creature's name.

`casting.c` follows `pickbook.c`'s payment/bonus/recast behavior, `runspell.c`'s
launch/area rules, `hand/func_0005C448.c`'s 400-unit/sec flight and 2048-unit
camera leash, and `monster.c`/`equip.c` for creature spell selection and casting.
Missiles sweep their initial 110-unit advance and subsequent segments against
walls and creatures. Cursor aiming shares activation's projection; touch uses
the pointed direction within 160 units. Casting consumes its click, preventing
a simultaneous door/loot activation. Creature lists use original level tiers,
spell schools at 80, initial magicka `level*10+100`, cast poses and costs.
Dungeon actions 9, 26 and 27 now emit spells, poisons and diseases at their
one-second pulse cadence (`hand/run_0006480F.c`).

### Sprites, sound and budgets

The adapter decodes all five elements' six `*00C6.CIF` casting frames once at
startup, draws both mirrored hands at their stored offsets, and shifts them
46 pixels for the HUD bar. Casting/weapon pictures release each other's card
allocation. Missile and impact art comes from TEXTURE.375–379 records 0/1,
prepared with the place before play; firing decodes no pictures. Cast and
impact IDs come from the executable's `spell_cast_sounds` and
`spell_impact_sounds`, played through the existing spatial sound hook.
Active-effect icons use ICON00I0, expire with the effects and blink near their
end; hostile spells sit above the HUD or at y=177 in fullscreen. MCOL00I0's
four portrait overlays now reflect low health, magic and symptomatic ailments,
in original priority order.

The generic engine adds only `Entity.glow` (full-bright drawing, no gameplay)
and increases the fixed spawn pool from 16 to 32. GFALL bounds active effects
at 96, ailments at 32, magical actors at 64 and missiles/bursts at eight. The HUD
shows at most 24 distinct spell bundles. Encounter/blood/missile pools and the
Light candle fit without per-frame allocation. Light uses the original candle
sprite 192 units ahead; illumination is currently an ambient lift, restored on
expiry/close, because the renderer bakes static light decals. This is explicitly
a rendering adaptation, not an exact moving local light.

### Poison, disease and persistence

`ailments.c` follows `disease.c:disease_infect`, `poison_apply`, `poison_tick`,
`spfx.c:spfx_disease_daily`, recovery/cure handlers and
`damage.c:damage_monster_hit_effects`. All twelve poisons have their original
onset/course, stat combinations and beneficial side effects. Ordinary diseases
roll their original affected-stat damage once at a day boundary; reversible
attribute losses are tracked separately. Recovery restores tracked attributes;
Cure Disease/Poison clears the matching records. Group-0 inventory drugs consume
the whole item into poison types 136–139 (`inven.c:inv_use_item`). Rats, bats,
mummies and vampires transmit ordinary diseases from the original lists;
spider/scorpion strikes cast the original paralysis spell. Level-one protection
and player class immunities apply even when a debug command skips resistance.

FALL.EXE's `disease_infect` and `poison_apply` reject a resistance result of
**100**, the result ordinary spell bundles read as full effect, so an immune
target was always infected and a fragile one never; ours takes the infection
on that result (`vulnerable`, ailments.c), the inversion chosen and kept.
Adaptations:
ailment stat changes affect their actual victim instead of the original global
player pointer, and Transfer restores its actual caster; tracked drain is the actual applied change, preventing recovery
overshoot at the attribute floor. Beneficial poison changes recover by their
tracked sign. The biography's disease and poison resistances apply to the roll
(`bio_resist_disease`, `bio_resist_poison`); vampirism and lycanthropy are
`curse.c` (the decomp's `docs/curses.md`). God mode prevents health/fatigue/magicka loss through these paths.
Rest stops after a fatal tick and cannot revive the player with hourly recovery.

Since 2026-12-04 (docs/fixed-bugs.md): days served in prison stop the player's
ailments and spells, as FALL.EXE's clock does under its sentence flag (a
creature's run on); a dead creature's ailments end at the next tick, and a
creature let go or a town's actor at the place's end takes its own with it, so
the 32 slots never fill with the dead; the status names a disease whose symptoms
have begun by its TEXT.RSC record (100 plus its id), any poison begun once by
record 117, and nothing latent (`health_status_add`); a curse's cure holds an
attribute to 1, as a drain does.

Schema 6 appends 11,368 explicit wire bytes for magic, ailments, in-flight
missiles, spent actor vitals and the Recall anchor. No pointers or SpawnIds are
saved. Versions 2–5 upgrade with empty magic state. Validation covers ranges,
known spell/ailment IDs, owned ready/last spell references, unique actor keys,
finite missile/anchor positions and directions. Deleting a book spell clears
ready/recast references. Loading reconstructs visuals and creature modifiers
without paying, training or applying player buffs again. Saves stay under
`gfall/saves`; preferences stay in `gfall/settings.cfg`.

Console testing: `learn 7` adds Wizard's Fire, `cast 7` pays/readies it normally;
`learn 64`/`cast 64` exercises healing. `poison 128` or `disease 0` applies an
ailment without its resistance roll but retains immunity/level-one protection.
Use a level-two-or-higher character when testing infection. `tgm` keeps its
existing resource protections and zero player spell cost.

### Verification and remaining work

`make hostcheck`, `make gfall-host` and `make -j2 all` pass. The full native
suite reports `hostcheck ok`; the cross-build passes every PE/import/CPU check
and GFALL stack-probe validation without compiler warnings. The ISO is
`build/gfall.iso`. `make all` packages and checks the programs; the native
suites above are run explicitly.

The focused host suite covers golden costs, duration extension/expiry, buffs
across saves, resistance, shields, reflection/absorption, paralysis and racial
immunity, illusion visibility, Dispel, Open/Lock, Recall, Soul Trap descriptions,
all twelve poison outcomes, drug use, disease day ticks, cures, fatal Rest,
creature casting/magicka persistence and malformed-save rejection. A fresh
process restores actual Hold magic and latent poison. Art checks decode all five
casting animations and resolve original cast/impact sound IDs. The fire-frame
preview is `build/gfall-casting-fire.ppm` (transparent regions shown black).

Sequencing decision: spell making/purchasing, enchantments/magical items and
potion systems are deferred until people and guild services are implemented.
Integrate them through their NPC providers and membership/rank restrictions
(roadmap milestone 7); they are not the next dungeon magic tasks.

No target run is claimed. Still missing: those deferred systems,
artifacts (including Azura's Star), special vampirism and
lycanthropy infections/transformations, cross-place Recall, Detect/Identify's
world/inventory integration, owned spell name/icon propagation into active
instances, biography modifiers, exact original collision shapes and moving
local lighting. Nonfunctional original handlers (including wall spells and
several unused effects) remain stubs. Tongues and similar condition bits await
their dialogue/world systems. Test all five elements, aiming, walls/area damage,
mobility, monster casts, cures, interrupted Rest and save/restart on the target,
including audio balance, RAM/VRAM use and frame times.

## Opening the world — 2026-11-09

The Hold's actual exit now opens the streamed wilderness. Towns, dungeon
exteriors and building interiors use the existing placement/stream APIs; building
exits return to the door entered, with its facing and a walkable landing.
`goto Daggerfall`, `goto Sentinel`, or `goto <region> <location>` changes place
without spending time or gold. Name lookup is case-insensitive, preferring exact
matches; an ambiguous name lists numbered choices. `where` prints place identity,
map pixel and stream origin. Close other game screens before using `goto`.
The catalogue contains the 15,251 real map locations, including taverns.

M/HUD Map opens the indoor or town automap; in wilderness it opens the travel
map. W/HUD Travel opens the world/province maps outdoors. The rebound travel key
also works from the town map. Map input pauses simulation, consumes closing
clicks, and does not leak into attacks. Indoor geometry uses `gfx_automap` and
engine seen-model rows, with the chrome's transparent window fitted to GFALL's
letterboxed coordinates. Town maps use the RMB cells; both show a player arrow.
Find, ambiguous results, province pages, location filters, confirmation, travel
options and the day countdown are connected. The optional illness confirmation
uses TEXT.RSC 1010; declining preserves options, money and time.

### Boundaries and engine use

`play/travel/travel.c`, `journey.c`, `maps.c`, `ground.c` and `worldstate.h` own GFALL's
rules and saved data. The app adapters under `apps/gfall/` include the existing dagger
builders and map presenters. The map's callbacks supply GFALL money, discovery,
question text and journey planning; no GFALL player or save is constructed.
GFALL's original map entry delegates to `travelmap_player.c`, retaining its
own atlas, ride, bank and journey behavior. GFALL's executable links the
presenters, canvas and widgets, rather than GFALL's gameplay implementation.

The travel map follows `travel_map_open`: no fast travel by day for a vampire
or a sun-hurt class, then no map at all while a creature of any side is alive
about (`dungeon_alive`, FALL.EXE's `creature_count`), with FALL.EXE's line
"You cannot travel with enemies nearby." (`TRAVEL_FOES_TEXT`); `journey_begin`
asks the same again. When the count of days ends the trip is begun, and the
map closes whether it was made or refused, a refusal saying why (`frame_maps`).
Until 2026-12-05 a refused trip left the map on its finished count, asking
again every frame with the world stopped behind it: the game locked.

The placement adapter adds an opt-in whole-dungeon policy, leaving GFALL's
streamed-dungeon default unchanged. GFALL currently retains its whole-place
creature/action pipeline indoors; outdoors it uses `wild`/`stream` and `wres`.
Townspeople stay in the existing pedestrian pool and are not reinterpreted as
GFALL dungeon enemies. They walk through the builder's motor. Outdoor far clip
is 4096 units with radius one, a 2 ms streaming budget, and the engine's texture
residency/terrain/sky/weather/audio paths. Seasonal and mesh-budget reloads run
under the loading hold and prime resources before resuming.

A place change releases graphics references before ending the old heap.
Persistent keep rows are captured before closing; missiles are place-bound and
cleared on departure. Reopening reconstructs the place, creatures, actions and
pictures before restoring the walking body. Stream origin changes shift the
body, safe point, saved pose, arrows and spell missiles exactly once; engine
spawns shift through `spawn_shift`. This avoids saving an old local position
against a new origin, including when a menu is opened immediately afterward.
Recall saves the place descriptor, return door and origin with its anchor;
cross-place and rebased outdoor returns use the same queued exact-pose landing.
An old anchor without sufficient place identity is refused instead of opening
the wrong place.

The outdoor Transport chooser follows `transport_menu` and `transport_choose`.
It draws `MOVE00I0.IMG` over the world and uses the matching strip of
`MOVE01I0.IMG` for each unavailable option.
Horses and carts must be owned, raise the eye 50 units, add 225 and 100 units
per second respectively, and require dismounting before entering buildings
or dungeons. The ride uses GFALL's body with additional headroom. The two
MRED CFA files provide the view of the mount, paired with the original riding
sound loops. Saves from schema 24 remember the mounted item by ID.

Outdoor drops are keyed by map pixel and quantized position inside it, with
small saved coordinates. This avoids float precision loss and key collisions
between separate stream origins. Four nearest nonempty piles within 320 units
use the existing spawn pool and acquired TEXTURE.216/0 art. Picking uses the
pointed ray within 128 units, bounded by walls and nearer usables. Empty piles
stop drawing. Items survive unloading, travel and saves; no SpawnId is saved.
Four piles plus eight encounters, eight blood effects, eight missiles and Light
fit the existing 32-slot budget. No engine-specific Daggerfall logic was added.

### Original journey rules

Reference: byte-matched decomp `src/hand/func_0009CEC4.c` (`travel_route`),
`func_0009C3E7.c` (`travel_begin_trip`), `src/lifted/travel.c` and
`src/hand/func_0003C610.c` (`health_status_add`).
`tools/gfall-world-data.py` verifies FALL.EXE's SHA-1 before extracting terrain
modifiers and climate categories into `tables/traveldata.h`:

```
python3 tools/gfall-world-data.py /home/shade/git/daggerfall-decomp daggerfall/DAGGER/FALL.EXE
```

Preserve the original strict-greater minor-axis route step, including its
diagonal endpoint quirk. Foot/horse/cart transport factors are 256/128/192;
truncate `factor*102/256` before multiplying by `512-terrain_modifier` and
then dividing by 256. Sea pixels take 51 minutes by ship or 255 without it.
Camping multiplies each pixel by 300/256. Reckless travel halves total time
before both the displayed estimate and pricing. Inn costs use
`5*((ceil(minutes/60)-sea_pixels)/24)+5`; ship fares use
`25*(sea_pixels/24+1)`. These are the original integer sums, including the
unusual subtraction of sea pixels from hours, rather than GFALL's DFU sums.
Inventory horse/cart records supply the transport modifier in original scan
order. Travel advances GFALL time and ailment/effect ticks, spends gold, applies
cautious recovery or retains reckless fatigue, and performs skill advancement.
A cautious ordinary arrival waits to 06:10 if it is night; daylight-damaged
classes wait to 18:10 when necessary. A fatal journey remains fatal.
City arrivals use the street marker nearest the journey's approach edge,
facing into town. The stream fills around the selected gate before play resumes.

Schema 7 appends two explicit 48-byte place descriptors (current and Recall),
map pixel, 2048 discovery bytes, a count and up to 8192 seen-model rows at 20
bytes each. The fixed world suffix is 2156 bytes before its variable map rows;
the codec's bounded buffer is 512 KiB. Schemas 2–6 upgrade to empty world/map
state and the original Hold default. Saves remain `gfall/saves`; no DOS
compatibility is required. (Superseded 2026-11-20: the codec's buffer, the 8192
map rows and the 512 keep rows are gone; saves stream and the rows live in the
engine's keep and automap. See Saves, streamed. The object store grows on
demand and saves its extra slots from schema 27.)

### Verification and remaining scope

Native coverage includes fixed original journey sums (terrain, horse/cart,
camping, reckless, ocean fare and diagonal stepping), actual Hold exits,
Daggerfall/tavern lookup, building doors both ways, indoor seen polygons,
Find/confirm/options/Begin, illness cancellation, time advancement, outdoor
save/load in a fresh process, real stream-origin changes, cross-place/outdoor
Recall, and outdoor dropped-item activation/revisit/persistence, and fresh-process missile
restoration under a changed origin. Composed map
pictures are written under `build/gfall-*-map.ppm` and
`build/gfall-travel-*.ppm`. The combined host runner launches GFALL's suite in
a fresh process: GFALL and GFALL are separate executables and must not share
command registrations or gameplay globals during tests.

This opens the world; it does not complete every world system. Remaining work
includes original map notes/markings and exact indoor camera controls, streamed
large-dungeon population support, outdoor combat/encounters, and wagon
storage, owned ships/guild travel privileges, NPC services/law/quests and an
audit of world terrain/climate/population decisions against the decomp. Ground
shape and pedestrian presentation currently follow GFALL's efficient builders.
Outdoor arrow motion/collision works, but its 3D mesh still needs a dynamic-model
rendering path compatible with streamed scene storage. Spell making/buying,
enchantments and potions remain deferred until people/guild services. Target
appearance, frame time, memory and the complete travel loop still require the
Win98/233/Voodoo playtest.

Final verification for this batch: `make gfall-host`, `make hostcheck` and
`make -j2 all` pass without compiler warnings, including every PE/import/CPU
check and GFALL stack probes. The rebuilt ISO is `build/gfall.iso`; target
hardware acceptance remains separate.


## Standing: factions, reputation and regions (2026-11-10)

People and law, slice 1 ([game-people.md](game-people.md)). `play/people/standing.c`,
plain C, no Daggerfall headers, host-tested in `tests/check_standing.c`.

Source: `faction_add_reputation`, `faction_change_reputation`,
`faction_add_reputation_r`, `faction_propagate_reputation` (`src/lifted/talk.c`
1734..1800), `reputation_decay` (`src/lifted/tamriel.c` 392..417) and
`faction_find_type_in_region` (names.csv); the notes are `docs/ai-social-math.md`,
"Faction reputation".

- **The table** is static data: `FACTION.TXT`'s 366 records, handed in by the seam
  (`load_factions`) as `FactionDef`, linked into the original's tree (children in
  file order, siblings by `next`). Only reputation and power change while playing, in
  `StandingState` inside the saved state, with each region's legal reputation and price
  adjustment.
- **A reputation** is a sum held in -100..100 (the original stores a short: past 100 it
  stops, below -100 it is 65436, which is -100).
- **A change** goes to the faction's root (or to faction 108's own line: the walk up stops
  there), then down the root's whole subtree, the faction itself in full and every other
  node at half by an arithmetic shift (-5 halves to -3); faction 844 and a temple (id 240)
  follow the player's membership by guild bits 64 and 128; then each ally takes half and
  each enemy minus half. Memberships come with the guilds slice (`standing_set_membership`).
- **Decay** is one point toward zero for every region's legal reputation (not while a court
  is open) and every faction's reputation; a value under -100 is set to 100 first and comes
  out at 99, as the original does. Nothing calls it yet: `time_pass` does it each 161280
  game minutes (`DECAY_MINUTES`), to be wired when the clock hooks are.
- **Adaptations and limits.** Regions start at 1000 (normal prices) and no legal standing:
  the original's start values are not in the C. The politics tick (powers, alliances, war,
  regional prices by `region_update_prices`) is not implemented; it needs the extern tables
  its notes list. `faction_find_type_in_region` is the first of a type in the region, else
  the first of the type with no region.
- **Saves** are schema 8: standing is written before the world state (ready, the table's
  count, a reputation and power per faction, a legal reputation and price per region).
  Schemas 2..7 load with the defaults.


## Trade: the price chain (2026-11-10)

People and law, slice 2, first part. `play/people/trade.c`, plain integer C, host-tested in
`tests/check_trade.c` against numbers worked by hand from the decomp's notes.

Source: `trade_region_price`, `trade_base_price`, `trade_adjust_price`, `trade_total_buy`,
`trade_total_sell`, `trade_total_repair`, `trade_make_offer` (`src/lifted/inven.c` 1054..1345),
`trade_add_buy_price`, `trade_add_repair_cost` (`src/lifted/generate.c` 264..304) and
`trade_steal_button`; notes in `docs/economy-math.md`.

- A shop is `ShopState`: the region's price adjustment (from standing), the building's quality
  and type, today's holiday and the guild scale. A basket is the sum of its lines: a thing is
  its value, a stack of arrows its value times its count, and the weaponsmith's holiday 49
  (weapons) or a temple's 29 halve a line by a shift.
- The chain is the region's adjustment, the quality's, doubled (`trade_base_price`), then
  the buyer's side by Mercantile (skill 14) and Personality, and for buying and repair the
  guild scale out of 256. Selling takes the other side of the adjustment with no scale.
  A neutral shop (quality 10, region 1000, both at 50) quotes 112 to buy and 100 to sell for
  goods worth 100.
- Repair is a tenth of an item's value (three quarters if enchanted), at least 1, an empty
  sum 1; identification at the Mages Guild is `(value * 25) >> 8` with no skill; the offer box
  picks TEXT.RSC 260..262 (263..265 selling) by how the price compares with the total.
- Not built yet: the shelves' stock (`shop_generate_stock` reads group tables by building type
  that are extern in the C and must be read from FALL.EXE), buildings' identity and
  `holiday_today`, the haggling window (its constants are extern doubles and no caller exists
  in the decomp), and the screen.


## Trade: the shelves (2026-11-10)

Slice 2, second part. `play/people/shelf.c`, with `tables/shopdefs.c` generated from FALL.EXE
(`tools/gfall-data.py` writes `shopdata.h`: the five group lists at 0x186639, 0x186678,
0x186774, 0x186870 and 0x1868D9, 21 building types each). Source: `shop_generate_stock`
(`src/lifted/equip.c` 755), `interior_stock_shelves` and `furniture_is_container`
(`src/lifted/engsupp.c`), `building_load_interior` (`src/lifted/maplogic.c` 372).

- **Two rules, since 2026-12-02.** What follows is FALL.EXE's rule for furniture that holds things (a house's
  cupboard, a shop's chest): `shelf_stock`. A shop's shelf of goods is not stocked this way: it rolls the
  shop's own list of groups and chances when first opened (`shelf_stock_shop`, from `shelf_open_stock` and
  `shelf_stock_items`; `docs/fixed-bugs.md`). Until then both used the rule below, and shops sold the wrong goods.
- **Which models are shelves:** interior model 418, or 410 when its variant is a container
  (3, 4, 7, 8, 50, 51 or 32..38).
- **A shelf** draws its groups from the building type's list, whose width and entries depend on the
  shelf's variant (0..1: 3 groups, 2..3 and 4..10: 12, 11..14: 5, 15 and up: 11). One group is
  picked a shelf, then an item of it, then more while a chance that starts at 100 and halves each
  time keeps coming up (`rand() % 100 > chance` ends it): about 1.6 items a shelf, 100 shelves of a
  general store made 164 in the host test. Clothing is the player's sex's group; a book's rarity
  is `(quality + 3) / 5`. The items are made by the same routine as loot (`item_create`, a
  random kind and material by the player's level).
- **Restocked at every entry:** the original clears the shop's container and stocks all its
  shelves again each time the building is entered, so nothing is kept between visits.
- **Not built:** magic items (group 4), artifacts (5) and group 11 wait for the magic-item and
  enchantment systems; the enchanted and soul-trap shelves of the Mages Guild and the potions
  shelf (`shop_stock_magic`, `shop_stock_potions`) are separate callers and wait too. The shop
  container itself and its owner flag are made when the trade screen is.


## Trade: a shop session and the holidays (2026-11-10)

Slice 2, third part. `play/people/market.c` (the session), `tables/holidaydefs.c` (generated from
FALL.EXE: `holiday_days` at 0x17CA24 and `holiday_regions` at 0x17CA8E, 53 holidays), tested in
`tests/check_market.c` on a live session. Source: `inventory_frame` and `inventory_close`
(`src/lifted/inven.c` 386..500), `trade_settle_offer`, `trade_make_offer`, `inv_claim_items`,
`holiday_today` (`src/lifted/parse.c` 1920).

- **A session** is one of buy, sell or repair, with the shop's `ShopState` and a container: the shelves
  when buying, the empty counter otherwise. Buying moves a clicked shelf item into the pack marked
  unpaid (record flag 32); the basket is every unpaid item carried. Selling puts a pack item on the
  counter. Pay asks for the offer text (260..262, 263..265 selling) and the price does not change
  with the answer; a yes takes or gives the gold, marks the basket as theirs or frees the counter,
  uses Mercantile once and plays 204; a yes without the gold is refused with text 454. Leaving
  returns the unpaid to the shelves and the counter to the pack.
- **`holiday_today`** is a year of 518400 minutes (360 days), the last five days having none; a
  holiday is for a region when its table byte is 255 or the region + 1. It comes from the 53-entry
  tables, not GFALL's sixteen.
- A holiday announcement on arrival uses the full TEXT.RSC entry in a parchment, with the town,
  settlement type, province and ruler title filled in. Rented-room reminders use the HUD feed.
- **Adaptations and limits:** an arrow stack is priced by its count (the original keeps the count
  in the condition field). Repair has no enchanted-item case yet, as there are no enchantments. The
  session does not draw anything and is not wired to a screen: the inventory's shop layout
  (INVE08/10/12 columns), the building's quality, type and the holiday from the town (the seam's
  `travel_building`), the offer box and the haggling are the next part. Nothing here is saved:
  an open shop is a screen, not a state.


## Trade: the shop screen (2026-11-10)

Slice 2, fourth part. The inventory as a shop: `possessions_trade` (`play/items/possessions/inventory.c`), the seam's
painting and shelf hook (`apps/gfall/screen/possessions.c` and `apps/gfall/people/people.c`), tested by
scripted clicks in `check_market_screen`, which also writes `build/gfall-shop-basket.ppm` and
`build/gfall-shop-offer.ppm`.

Source: `inventory_draw` (`src/hand/func_00092ED8.c`), `inventory_load_images` and `inventory_frame`
(`src/lifted/inven.c`), and the original's `inv_mode_buttons` table, read out of FALL.EXE at 0x188281
(five modes of seven rects and handlers).

- **The column.** A shop uses `INVE08I0.IMG` (buy), `INVE10I0` (sell) or `INVE12I0` (repair) over the
  inventory at the picture's own place, with `INVE09/11/13` for the lit button and `SHOP00I0.IMG` as the
  cost panel. Its buttons, strictly inside x 226..256: Wagon 14, Info 36, Select 58, Steal 112 (buying
  only), Buy / Sell / Repair 134, Clear 156, Exit 182 (selling and repair have no Steal, so theirs are
  one up the column as in the table). The panel shows the base total (not the price) at (77,15) and the
  gold at (107,15).
- **Clicks.** Info says what an item is. Select moves it: buying takes a shelf item into the pack unpaid
  and puts an unpaid one back; selling puts a pack item on the counter and takes one off it. Buy asks the
  offer: a yes-or-no box with the shopkeeper's words and Accept and Reject (Enter and Escape too); Accept
  pays, and without the gold shows TEXT.RSC 454. Clear returns the basket or the counter; Exit (or the
  inventory key) leaves and returns everything unpaid. The Small Cart uses the wagon frame from
  `INVE16I0.CIF`, as in `inv_draw_item_cell`. Horses and carts bypass the carry limit and
  add no pack weight. Shop arrow stacks stay separate from owned arrows until they are claimed.
- **The coin mark** uses `TEXTURE.380` record 6 behind merchandise and unpaid selections. It clears
  from the pack item when the purchase is paid.
- **The offer's words** are TEXT.RSC 260..265, one variant picked at random, its macros filled in by the
  dagger reader: `%a` the price, `%cn` the town. `%cpn` (the shop's name, `building_name` in the
  decomp's names.c) is not built, so a shop is "This shop". The original draws its variant with one
  `rand()` only when a record has several; this uses the reader's own draw, so the random stream differs.
- **Shelves in the world.** A shelf usable from the dagger interior (DFU's shelf list; its variant is the
  model number's last two digits, now carried in the usable's tag) opens a buy session over that shelf's
  stock, made the first time it is used in a visit and discarded with the visit. Adaptation: the decomp
  stocks the models whose id is 418, or 410 with a container variant (`interior_stock_shelves`), which is
  not the dagger's shelf list; the two should be reconciled when interior models are read from the RMB
  blocks directly. A building's quality and type come from the town (`travel_building`), the price from
  the region's standing, the holiday from the clock. A shop's shelf rolls its building type's own list (`shelf_stock_shop`, 2026-12-02), arrows among the weapons. Opening
  hours and a closed shop are left to the door.
- **Not done:** the haggling window; Steal; selling and repair are reachable by the session API but no
  shopkeeper opens them yet (that is talk, slice 6); a save made inside a shop would leave the shelf
  containers behind as objects.


## The bank (2026-11-10)

People and law, slice 3. Rules in `play/people/bank.c`, tested in `tests/check_bank.c`; the screen is a page of
the possessions controller (`possessions_bank`) painted by the seam (`paint_bank`); the console's
`bank [region]` opens it until bankers talk. Saves are schema 9 (an account a region, the house and the ship).

Source: `bank_deposit_gold`, `bank_withdraw_gold`, `bank_deposit_letter`, `bank_withdraw_letter_of_credit`,
`bank_borrow`, `bank_sell_house`, `bank_sell_ship` (`src/lifted/bank.c` 218..410), `bank_repay_loan`
(`src/hand/func_0006BF30.c`), `bank_draw` (`src/hand/func_0006BA50.c`), `gold_can_carry`
(`src/lifted/support.c` 900), `macro_dat_date` (`src/lifted/parse.c` 448); the notes are
`docs/economy-math.md` ("Bank, houses, ships, loans"); the button rectangles (`bank_buttons`, 0x186E24) and
the date's names (`tables/datedefs.c`, generated) are read out of FALL.EXE.

- **Accounts** are a region's balance, loan owed, due minute and flags. A deposit moves gold 1:1 (454 if the
  gold is not carried); a withdrawal over the balance asks (290) and takes what there is, then must fit the
  carry limit (a hundredth of the gold in weight against four times the capacity: "You cannot carry so much
  gold."). A letter of credit (item group 27, index 2) is at least 100, costs its value and a fee of
  value / 100 + 1 (293, 292 when short), and depositing every letter asks (291).
- **Loans:** at least 100, at most 50000 a level (296, 295), one at a time (289), a tenth added at once to
  what is owed, due in 518400 game minutes; repayment is trimmed to what is owed (294), takes the balance
  first and then the gold carried, and clears the due day when it reaches nothing. Selling a house or a ship
  asks (298, 299) and pays the price less 15% into the account.
- **The screen:** `BANK00I0.IMG` over the world with the balance at (197,19), the gold (coins and letters) at
  (203,29), a loan's amount at (143,39) and due date at (119,49) ("Turdas the 4th of Morning Star"), the typed
  amount at (157,152). The buttons are the original's, strictly inside their rectangles. An amount is typed
  and Enter makes it; a question is the same Accept/Reject box as a shop's offer.
- **Not built:** buying a house or a ship (their lists come from the town's blocks and the port, with the
  wider world: for now Buy says there is none, or that one is owned); the world's effects of a loan overdue
  (`loan_due_penalty`, `loan_collectors_update`, whose notes say they only ever read the first account, and
  whose collector monster table is extern); a banker to talk to. The 10% is all there is: the decomp has no
  later interest.


## Lodging: rooms, meals and where rest is allowed (2026-11-10)

People and law, slice 4. `play/people/lodging.c`, tested in `tests/check_lodging.c` against numbers worked by
hand; saves are schema 10 (rooms held, the last meal). Source: `tavern_room_offer`, `tavern_room_pay`,
`tavern_rent`, `tavern_extend_room`, `tavern_room_rented`, `tavern_room_days_left`, `tavern_buy_food`,
`tavern_food_button` (`src/lifted/tavern.c`), `rest_allowed`, `rest_room_expired` (`src/lifted/rest.c`
197..244) and `rest_update` (`src/hand/func_0007193D.c`); the food list, its prices and the original's own
lines are read out of FALL.EXE (`tables/lodgingdata.h`, generated).

- **A room** is the building's, rented by the day: 7 gold a day through the buyer's side of the price
  adjustment alone (no region, base or scale term: a neutral buyer pays 3 a night). A stay across day 46
  (Heart's Day) loses a night, a single night there is free ("Room is free due to Heart's Day."), a local
  knight stays free ("The room is free for a knight such as you."), and a room cannot be kept past 350 days
  (record 16). Paying takes the gold alone (454 when short); asking again adds the days to the room held
  (`tavern_extend_room`), else it is rented from now. A room's days left are rounded up; past its time it
  is expired and a sleeper in it is woken with "Your time for this room has expired."
- **Meals:** eleven, priced 1 to 3 gold, each giving twice its price in health; Sun's Rest (holiday 37)
  halves the price (at least 1), holiday 1 is free; none within 240 minutes of the last ("You are not
  hungry.").
- **Where a bed is allowed** (`rest_allowed`): the dungeon and the wilds always; in a town's streets only
  where its location kind lets a sleeper be (the original refuses sleep as vagrancy otherwise: crime 8, the
  watch and record 17); inside, a tavern needs a rented room ("You have not rented a room here."), the
  knights' hall (faction 41) a member, a house the player's own, anything else is trespass (crime 8). The
  seam fills the place (`rest_site`); the rest screen asks when the first or second button is pressed
  (`rest_set_site`, `may_sleep`), as `rest_update` does, and checks a tavern room's expiry each frame.
- **A journey ends a rest (ours, 2026-12-04):** the court can open over the rest screen (the watch about beyond
  `ENEMIES_NEAR`, and a poison's or the sun's tick under the rest's hours offers surrender), and its release or the
  prison days ask a journey; `play_frame` closes the rest then, when no page is up, so it does not go on in the next
  place (docs/fixed-bugs.md).
- **Not built:** crime 8 and the watch (the law slice), moving the sleeper to their room's marker (the
  building's interior markers), the knights' membership, a ship berth, the tavern's menu screen and room
  dialogue (talk), and an outdoor location's kind: the dagger's location records do not carry it, so every
  town counts as a town and a keep or a ruin refuses a sleeper that the original lets be.


## Law: crimes and the court (2026-11-10)

People and law, slice 5, the rules. `play/people/law.c`, tested in `tests/check_law.c`; saves are schema 11 (the crime
noted and each region's punishment flags). The crime table is read out of FALL.EXE (`tables/lawdata.h`, generated:
`crime_reputation_loss` 0x179EAC, `crime_fine_table` 0x179EE0, `crime_names` 0x184229). Source:
`crime_reputation_penalty`, `court_reputation_restore`, `court_restore_vitals`, `court_frame` (`src/lifted/crime.c`),
`court_open` (`src/hand/func_00020C87.c`), `prison_serve_sentence` (`src/lifted/crime_000217E7.c`), `gold_spend`,
`gold_total`, `gold_can_afford` (`src/lifted/support.c`), `reputation_decay` (`src/lifted/tamriel.c`); notes in
`docs/ai-social-math.md` ("Crime, fine, jail, legal reputation").

- **A fine** is the crime's row `{multiplier, base, least, most}` taken at the region's legal standing: base minus
  standing times multiplier when the standing is below nothing, plus it when above (both raise it), held between
  least and most (smuggling and piracy have a most of 0, so they fine nothing). Each forty of it is a coin: 40 gold
  or 3 days of prison. Short of gold, the days take what the gold cannot.
- **Severity:** a bad standing (below nothing) makes a banishment likelier: two rolls of 1..100 against half the
  standing's size and against its size, each up to 75; assault at -100 is a banishment seven times in eight. Else the
  usual fine and days.
- **The court** is a state machine (`court_open`, `court_accept`, `court_plead`) that says what the original
  says (TEXT.RSC 8050 the question, 8064 the plea, 8052, 8055, 8060, 8062, 8063) and what to do to the world. Guilty:
  half the fine and half the days; paid from coins and letters (`gold_spend`: a letter that covers it is lessened,
  else the letters in order, then the coins); a short purse gives up everything and adds a day for each forty short
  and one. A banishment or a death sentence sets the region's flag and puts the player in the street or past it (marker
  kinds 8 and 4). A plea is Personality and the skill over two plus the standing, 5 to 95: success is an acquittal
  (marker 12); a failure is the sentence with the fine halved above a roll of 75 and doubled below 25 (and, as the
  original does, not charged: only its days are served). A sentence given restores the standing a quarter of the
  loss less a point (assault gives back 3), and the original does it a second time when prison days are served. The
  Dark Brotherhood (crimes 4 and 5) and the Thieves Guild (crimes 1..3 and 12) clear a case at once when their rank is
  at least a roll of 0..19 (the decomp's code, which reads the other way round in its own notes).
- **Reputation:** a guard's blow costs the crime's loss off the standing and half of it off the region's people
  (`crime_penalty`); the legal standing and every faction drift a point toward nothing each 161280 game minutes
  (`standing_decay`, now called from the clock), not while a sentence is being served (`law_serving`).
  Resting where it is vagrancy or trespass notes crime 8.
- **Not built:** the guards (`guards_summon`, `people_check_witnesses`, their team and level, the line-of-sight
  witnesses) and what calls the court (a guard's arrest, `crime_guards_or_court`'s health-to-1 and surrender); the
  court's and prison's screens (`COURT00I0`, `PRIS00I0`, "N days until freedom") and the marker moves; the crimes'
  callers (a witnessed pickpocketing, lockpicking, a theft: with steal, slice 7); the legal standing's words
  (`legal_reputation_ranges`, with the character sheet). Playing the court needs the guards first.


## Law: the guards, the arrest and the court screen (2026-11-10)

People and law, slice 5, the play. `play/people/law.c` (guards and arrest), the court as a page of the possessions
controller (`possessions_surrender`, `possessions_arrested`), painted by the seam, tested in
`check_law_guards` (it writes `build/gfall-court-surrender.ppm`, `-ask.ppm`, `-plea.ppm`, `-sentence.ppm`). Source:
`guards_summon` (`src/hand/func_00040C87.c`), `guards_timer_tick`, `guards_are_present` (`src/lifted/text.c`
758..826), `damage_apply` (`src/lifted/qkey.c` 527..589), `crime_guards_or_court`
(`src/hand/func_00040FC1.c`), `court_open` and `court_frame`; the court's words are TEXT.RSC 15 and 8050..8064.

- **Summoning:** immediate makes two to five guards near the player (`rand_range(2, 5)`); deferred lets a guard who
  saw it call the watch at once, and anyone else who saw it start a timer of five to ten seconds. Nothing in a
  dungeon, and nothing once there are more than ten creatures. Vagrancy and trespass at rest call it.
- **The blow:** with guards about, the first blow at the player takes the crime's loss off the standing and shows the offer
  to surrender (record 15) on parchment with Yes and No buttons over the world.
  It is asked once until the guards are gone. A blow that brings the
  player to nothing among the guards is `crime_guards_or_court(0)`: below -20 it is death, between -20 and 0 a coin's
  toss, else the court. Yes to the offer is the court with `surrendered` (no death).
- **The screen:** the court sits over `CORT01I0.IMG`. The accusation (8050) and plea (8064) use parchment
  anchored at y=194 with the original `BUTTONS.RCI` pictures (one-based IDs 16–19). The accusation asks Guilty or Not guilty. Guilty is the
  sentence (half the fine and days, the purse spent), Not guilty the plea (8064): the first button argues with
  Etiquette, the second with Streetwise (one use of the skill, then the roll). The records follow, a click at a time
  (8052, 8055, 8060, 8062, 8063 or a guild's 550 and 551), then the days pass one at a time (the standing does not
  drift while they do), 240 minutes more as `court_close` does with the fatigue kept, and the player is put out.
- **Adaptations and limits:** no guard is made in a town yet: the streets' creature art and AI are the engine's
  dungeon ones and are not prepared for the watch, so the spawn hook says none and a summons makes nobody (the
  rules, the timer and the court are all tested with a fake world). A guard seen by a person is not
  modelled (`people_check_witnesses` needs the pedestrians' lines of sight). The held-back first blow is lost
  rather than dealt after a No. A street release picks one of the town's kind 8 street markers when present
  (editor record 10), including when the arrest started outdoors. Banishment sets a regional flag and releases the
  player in the current town, often by a gate. The prison's screen (`PRIS00I0`, "N days until
  freedom") is not drawn: the days pass at once. `%prn` says "the prison" or a variant of record 8100.


## Talk: who talks and how they greet (2026-11-10)

People and law, slice 6, the rules. `play/people/talk.c` and the faction relation in `play/people/standing.c`, tested in
`tests/check_talk.c` on FACTION.TXT's real factions. The greetings' records (9 relations of three), the chance
to know (8 kinds of question by 5 speech styles) and the attitude each kind adds are read out of FALL.EXE
(`tables/talkdata.h`, generated). Source: `talk_start` (`src/lifted/talk.c` 356), `talk_open`
(`src/hand/func_00014AE8.c`), `talk_faction_greeting`, `talk_roll_attitude`, `talk_roll_knows` (talk.c 1378..1457),
`talk_faction_relation` (`src/hand/func_00018BDC.c`), `faction_has_ally`; notes in `docs/ai-social-math.md`
("Dialogue disposition").

- **Who talks:** a thing is "not a person" (7204); a person flagged not to talk, or with a disposition under -20,
  refuses (7205). The disposition is the reputation of the faction that speaks for them (the first of type 2, 7 or 9
  up the tree from their own), a local temple's rank, and the player's reputation with that group's social class (the
  equipment's reaction enchantments are not there yet).
- **The greeting** is by the faction (its own for a regional person or a ruler's, else the group's) and the player's
  relation to it: 0 the same faction, 1 a shared parent, 2 an ally, 3 an enemy, 4 a shared enemy, 5 a shared ally,
  6 and 7 the allies and enemies of those, 8 none. The score is the relation's (+15, +10, 20, +5, +5, -5, -5) plus the
  faction's reputation and the player's with its social class; against a roll of -10..5 it is the allied greeting when
  the reputation is 30 or more, the ordinary one, or the hostile one, which closes the talk (a group at -15 always
  greets hostile). A person of no faction's greeting says a word by the disposition (7206 under 0, 7207 under 10, 7208
  under 30, 7209 more). FALL.EXE's crime of speaking to the underworld (social group 4) in a guard's sight is not kept
  (the user's word, 2026-11-30: nothing marks them to the eye, and it never fired; `docs/game-later.md`).
- **Attitude** (cold, plain, warm) rolls Etiquette for the polite tone or Streetwise for the blunt, 10 on a success and
  -5 else, plus the question's kind and Personality / 5, against 0..20, cached per tone; the skill is used the first time
  the tone is rolled. Two quirks of the original are kept: the blunt tone tests the neutral tone's cache for that first
  use, and the third cache is not cleared between conversations. **Knowing** is a roll seeded by the person and the
  row, 1..20 against the table's number plus 10 for their speech style (a commoner and a merchant swapped); factions 806
  and 842 always know.
- **Not built:** the window itself (`CHAT00I0`-like pictures and the question lists: places by category, people,
  things, work, news; the answers' wording and directions; quest topics; copying to the logbook), a rumour's first
  words (`rumor_pick_news`), the prostitute's offer, creatures' talk by language, and the guild memberships and
  equipment enchantments that feed the relation and the reaction. A person's own faction comes from the town's people
  (`pedestrian_*` and the building keepers), which the world side does not give GFALL yet.

## People and law, slice 7: steal (rules)

`play/people/steal.c` is `pickpocket_attempt`, `trade_steal_button` and the shelf click's alarm roll (decomp `steal.c`, `inven.c`,
`click.c` 975), with the original's own lines read out of FALL.EXE into `tables/stealdata.h`.

- A pocket (`steal_pocket`): Pickpocket (15), a creature's level against the player's at five a level, held 5..95, so
  even a master is seen one try in twenty. Seen: crime 12 and the watch; a townsperson is not tried again, a creature's company
  wakes. Else a third of the time there is nothing (TEXT.RSC 8999), else 1 to 5 gold. One use of the skill each try.
- The shop (`market_steal`, the Steal button in Buy): Pickpocket less a 32nd of the basket's base total and a quarter of
  the pack's weight, with no floor, so a heavy pack always fails. Seen: a use of Stealth (16), crime 13, the watch, and the
  screen closes with the goods back on the shelves. Else the basket is the player's, unpaid and unflagged.
- A shelf (`steal_shelf`): after record 37's yes, seen when a roll of 0..255 reaches 108 less Pickpocket. The original
  has it this way round (a higher skill is seen more); it is kept. Crime 13 and the watch.

Not wired: GFALL's shelf still opens a buying session directly (an adaptation: the original buys through the shopkeeper's
panel, which comes with talk), so record 37's question and the alarm roll wait for that panel and for the person to
steal from. `tests/check_steal.c` holds the chances, the crimes and the kept goods.

## People and law, slice 6 (continued): the window's answers

`play/people/talk.c` now holds what `talk_button_okay` decides, over a world the caller describes:

- Topics: `talk_category` is `building_category` (the bank's type 3 is "Banks", an unlisted type "General", a house only when
  it is a quest site); `talk_topics` is `talk_build_place_topics` (houses and types past 16 out, nearest first by the original's
  bubble sort, the "Regional" entry last and outside the sort); `talk_has_category` is `town_has_category`.
- The answer (`talk_answer`): "tell me about" gives the news once a conversation, except for factions 806 and 842, whose person
  is asked again and again (record 1457 once it was given; no knowing roll is made then). Work answers by attitude (8075..8077) or
  8078 when there is none to give. "Regional" is record 28. Everything else is the answer table's record by knowing, speech style
  and attitude (`tables/talkdata.h`, from FALL.EXE).
- The directions (`talk_hint`, `talk_hint_text_id`): records 10 and 11 for a regional topic, 7332 (and the building goes on the
  town map) when it is within 2048 units or a one-in-four recall while out in the streets, else 7333.

Not built: the window's screen, `rumor_pick_news` (it reads a rumour file the original's region events write, which GFALL has no
world to produce, so there is no news yet), the quest topics, and the people to talk to (slice 8). Tests are in `tests/check_talk.c`.

## People and law, slice 8 (first part): names

`play/people/names.c` is the original's name generator and signs, over NAMEGEN.DAT bytes the seam loads at start (`names_set_data`) and the
words in `tables/namedata.h` (from FALL.EXE):

- `name_generate` / `name_seeded`: `name_generate` by bank. Banks 1, 8, 9 and 10 have a given name alone, the Nords (2) two pieces
  and "sen", the rest a given name and a surname (pieces 4 and 5); the male and female forms differ as `name_generate_first` has them,
  each with the original's own chance rolls (`rand() % 100 < 75`, `% 50 < 25`). Seeding keeps the stream's next value, seeds, and
  seeds again with the kept value (`name_generate_seeded`), so naming leaves the stream advanced by exactly one draw.
- `region_bank`: the bank each of the 62 regions names its people from (the table at FALL.EXE 0x1841E3).
- `npc_name` (`npc_display_name`): an individual faction's own name, else a generated one seeded by the person's record id (a twin by its
  name seed and own sex bit).
- `building_name` (`building_name`): shops by type ("%s %s" of a first and a last word list), taverns, "The Bank of <region>", the palace,
  the city wall, a guild's hall (or the Brotherhood's and the Thieves' once joined), a quest site's "The <resident> Residence", else
  "Residence". The shop and tavern words carry macros (`%ef`, `%cn`), which the game's expander says (`names_set_expand`); with none
  they stay raw.

Not built: the person in the view (`people_in_view` gives an id and a sex), the town's building list with each building's name seed (the RMB
building record's first word, not yet read by `rmb.c`), the person's faction and schedule, the portrait and the talk screen on top.
Tests are in `tests/check_names.c`; the names themselves are not checked against the original's output, only their shapes and seeding.

## People and law, slice 8 (continued): the person in the view

`activate_set_person` hands the game a use that found no usable: `gfall_person_used` in `apps/gfall/people/people.c` asks the dagger layer who stands
in the view (`people_in_view_at`, a number and a sex, within `TALK_REACH`), and the people of the region are that region's faction of type 15.
By the hud's mode:

- Info: the person's generated name (`npc_name`, the region's bank, their number as the seed).
- Talk: `talk_start` and `talk_open` (who talks, the greeting by faction relation or the mood's word), the greeting said in a message page.
  The window itself (the lists, the answers) is the next part. No guild memberships are passed yet, so no player belongs to a faction.
- Steal: a pocket within 128 units (`steal_pocket`), once a person: a failed try puts the number on a short list and that person is not tried again.

`TownBuilding` now carries each building's `name_seed` (`rmb_building_seed`, the first word of the 26-byte record), so `building_name`
has what it needs. The test is in `tests/check_world.c` (Daggerfall's streets: info, then talk opening a message page).

## People and law: the talk window and the shopkeeper's panels

`play/people/talkwin.c` is the window's behaviour (`talk_update`, `talk_draw`, `talk_buttons` at FALL.EXE 0x179B78) without drawing; the seam paints it
(`paint_talk`) on TALK01I0.IMG, with TALK02I0 (the tabs greyed) and TALK03I0 (the two lit ways of asking) as the original layers them. A page of its
own (`VIEW_TALK`) routes the keys and clicks to `talkwin_click` and `talkwin_key`; Goodbye, or Escape on the categories, ends it.

- The face (2026-11-29, `play/people/face.c`): FALL.EXE's order. A person of a named faction (type 4) shows its FACTION.TXT face, a record of FACES.CIF, or at 1000 and over a child's of CHLD00I0.RCI (`talk_load_face`); anyone else, seeded by the person's id (`npc_load_face`), one of 24 faces of their archive when it is one of the 24 the streets walk, else the face FLATS.CFG gives, else one of 10 of a townsperson of the region's people by climate and sex. A street person passes the archive they walk as (`people_in_view_at`). Only FLATS.CFG was read before, and every flat it does not name (a castle's whole court, archive 346) showed record 410, the artist's note. Test: `check_court_faces` (`check_maps.c`).

- The conversation: the tone (polite, normal, blunt) chooses the question's record (7225 + tone for a place, 7231 + tone for the news,
  7212 + tone for a topic, 7211 for work); the question is wrapped to 111 pixels and OKAY logs it (marked, in the dull colour) and then says the
  answer, the log wrapped to 112 and scrolled to its end. A person asked for news is told once (1457 after), except factions 806 and 842.
- Where is: the categories the town has (a category picked by Enter or OKAY, even one the town lacks), then the places of that category nearest first by
  their sign (`building_name`), "Previous List" as the first row; "Regional" lists the temples, orders, guilds and shops asked after in other towns
  (the original's 28, the orders only in their own region). Tell me about: "Any news?" then the 34 organisations. People and Things stay empty (no quests).
- The world the window asks for (`TalkWinWorld`): the town's buildings and their distances (the original's `xn_math_approx_dist2d` is not in the tree:
  the longer side and half the shorter), the sign over a door, the words said with %key, %loc, %di and %hnt, and the font's width.

Met people follow `click_pedestrian` and `click_npc` (not what I first wrote): in the street, Steal tries a pocket (the person is marked before the try,
so each is tried once, win or lose) and every other mode, info too, talks. A person standing in a building: info names them; within 256 units the rest
offer a shopkeeper's panel or talk. A panel is `REPR01I0.IMG` (Repair item, Talk, Sell, Exit) for armorers, weaponsmiths and general stores, or `GNRC01I0.IMG`
(Talk, the service row, Exit) for banks ("Banking" opens the bank) and for alchemists, bookstores, clothing and gem stores and pawn shops ("Sell"). Sell and
Repair open the inventory in its trade mode over a fresh counter (`possessions_trade`). The armorer and the general store test the faction number's bit 8
where the others test the person's flag, as the decomp has it (`npc_click_service`).

Shop shelves, corrected: in the original a shelf (`shelf_open_stock`) opens the buying screen when the shop is open and a plain container (everything
free to take, so theft) when it is closed. Record 37, "private property", with its alarm roll, belongs to the furniture in other people's houses
(models 418 and 410), not to a shop's shelves. Neither the closed shop nor the house furniture is built yet.

Repair, the rest of it (2026-11-29): a thing paid for stays on the shop's own pile (`SHOP_REPAIR_THING` under the building's key), in repair (`ITEM_IN_REPAIR`, its due minute in the item's `thing_key`), is not given back before its due, and comes back whole when taken after it; the cell shows the days left or DONE. A guild's hall takes a day and a little, by the member's rank (`ShopState.rank`); a shop a day and the damage's share, longer for several things. The sweep keeps a pile while a thing waits; a thing left 180 days past its due is lost. `people/market.h` has the rule and the numbers.

A recipe for sale (2026-11-29, ours): Info on a recipe still the shop's names its potion and gives no list of ingredients (`market_for_sale`); FALL.EXE shows it whole to anyone.

What a shop buys (2026-11-29): while selling, the player's side of the screen lists only the things the shop buys, and nothing else can go on the
counter (`market_buys`, `market_take`; FALL.EXE's `inv_list_left_item` and `trade_shop_takes_group`). A shop buys the item groups of its building
type's stock list (`shop_takes_group`, `tables/shopdefs.h` has the lists by type: a pawn shop the most, none everything); the Thieves Guild's fence
buys enchanted things only, of any group (`ShopState.fence`). Buying and repair are not cut by it.

Not built: guild halls and temples (`guild_service_dispatch`),
the tavern's panel (`tavern_open`), the quest people, `rumor_pick_news`, the
copy to the logbook, and the list's horizontal scroll (kept in the state, not painted). Tests: `tests/check_talkwin.c` over a stand-in town, and
`tests/check_world.c` in Daggerfall's streets (a person met, the window's buttons, the panels), writing `build/gfall-talk0..2.ppm` and `service0..1.ppm`.

The regional search (2026-12-01; `talk_find_regional`, talk.c 1163, `location_pick_random_with_service`, `location_has_service`): the answer to a Regional row is record 28, which is only
`%hnt`; the hint is record 10 ("I think they have one in %fcn.") when a location elsewhere in the region has the row's service, else record 11. Each of the 28 rows has a service kind of
FALL.EXE's beside its id (`g_regional_service`, generated; `TALK_SERVICE_*`), which `talk_regional_services` turns into a bit of the region's map table (`MAP_SERVICE_*`,
`formats/dungeon.h`: a temple by its god, one bit for every knightly order, the two guilds, the shops); `talk_regional_pick` counts the locations with the bit and draws one with the
game's dice. The app (`talk_regional_found`) reads the map table once, when the question is asked, never a frame, and names the location from the world map; `%fcn` is `Words.far_town`.
Ours: the town the player is in is never the answer, and the armourer's bit is read (FALL.EXE has no case for its kind 4). The quests draw a town for a building by the same bits
(`QUEST_SERVICE_BITS`). Tests: `check_talkwin.c` (a region of three locations), `check_world.c` (every row of Daggerfall's Regional list).

### The shopkeeper's flag

`formats/interior.c` reads a block's inside itself (`interior_people`; the decomp's `rmb_add_people` and `block_flat`): a person's picture, faction and
flag byte. Bit 4 of the block's flag is the record's bit 8, the shopkeeper (`interior_shopkeeper`). The dagger layer keeps the picture and faction
but drops the flags, and GFALL does not take its reading of a block: the only thing taken from it is the block's bytes (`town_block_bytes`, a copy of
one RMB). The seam finds the person met among the building's by picture and faction. Checked on Daggerfall: 647 buildings, 682 people, every
bank, alchemist, armorer and weaponsmith with a shopkeeper, no house with one.

## People and law, slice 9: guilds

`play/people/guild.c` is the membership model (schema 12: `GuildsState`, eight memberships, the Thieves' and the Brotherhood's crime counts and invitations) and its rules,
from `guild_join_or_promote`, `guild_join_check`, `guild_rank_for_skills`, `guild_count_crime`, `guild_check_invitations` and `guild_kind_of_faction`; the messages, the skills that
rank each guild and the steps come from FALL.EXE (`tables/guilddata.h`).

- A guild has a kind: 0 the Dark Brotherhood, 1 the Mages, 2 the Fighters, 3 the Thieves, 64 | k an order (68..77), 128 | k a temple (142..149); the table has 22 guilds (kind & 63).
  An empty slot is `used == 0`, since a cleared state would otherwise be a Brotherhood member (kind 0).
- Joining wants the hall's reputation not negative (record 1 of the guild if it is), the best of its skills at 22 and the next at 4 (record 0), and then asks (record 2); the yes
  makes a rank-0 member and says the first rank's line. A knight cannot join a second order, nor a temple member a second temple.
- The rank is the lesser of a tenth of the hall's reputation, the step the best skill reaches (22, 30, 38 .. 94) and the step the next best reaches (4, 8 .. 40), at most 9. It is
  looked at on each visit, at most once in 28 days: up is the next rank's line, a negative reputation is expulsion (record 668, the membership gone, the guild's count back to nothing).
- The Thieves count a pocket that paid (wired in `steal.c`), the Brotherhood a kill (the kill is not wired); at 6 and 15 an invitation falls due three days on, taken outdoors
  (`guild_invitation`; delivering the letter is not built).
- Memberships feed the rest: the talk rules get the factions the player belongs to and a local temple's rank, the court the ranks that free a Brotherhood or Thieves member from a crime,
  a local knight rests free in an order's rooms, and the standing rules find the player's temple (`standing_set_membership`).
- Conversations fill `%fnpc` from the faction the NPC speaks for. Open public buildings allow visitors through their interior restriction points. Members can move freely inside their own halls and temples, including after closing. A building a running quest let the player into (op 81's open door, or our quest house) is open to them until they leave (`entry_quest_lets_in`), not trespass once it has shut. Street doors still use the regular opening hours and guild rank rules.

The hall (`hall_enter` in the seam): npc_click_service sends the Thieves' and the Brotherhood's people to their guild when the player is a member (a Brotherhood stranger only
talks) and every person of a guild hall (type 11) or temple (14) to the menu. The menu is `GILD00I0.IMG` for a stranger and `GILD01I0.IMG` for a member, with Join (shut to a member), Talk,
the person's service label (159,71) and Exit. `guild_service` is the original's gating by guild, the person's own faction and the rank: the rank refusal (record 3100),
"reserved for members only", the temple's healing (from a rank each, Akatosh and Zenithar always), the Mages' restore of a caster's magicka, a stranger's training, donation, blessing,
cure and quest. Built: Talk, a donation (a number, a chance of one point of the hall's reputation, records 702 and 703), the Fighters' repairs at a member's price, the Thieves' fence
(a sale at half). Everything else answers "That service is not built yet." A promotion's message is shown in place of the menu (the original shows it, then the menu).

Two small controls came with it: a yes or no over the world (`possessions_ask`) and a typed number (`possessions_number`), both on the message page.

Not built: training, buying and making potions, soul gems, spells and magic items, the Daedra, teleporting, blessings, cures, the temples' quests, the knights' armour and house,
the Brotherhood's and Thieves' invitation letters, the guild healing's attribute restore and disease cleanup, and the rank-4 knights' effects beyond rooms. Tests: `tests/check_guild.c`
(the rules, through a save in `check_state.c`) and the menu, the yes or no and the number in `tests/check_world.c`, writing `build/gfall-guild0..1.ppm`.

### Guild services: training, cures, blessings, healing

`guild.c` holds the rules, the seam the flows (`hall_*`):

- **Training** (`training_offer`, `training_update`): a trainer's skills by their faction (the twelve lists are in `tables/guilddata.h`), refused within 720 minutes of the last
  lesson (record 4023); the price is the level times 100, four times for a stranger, asked in record 8; a list of the skills; over 50 is refused (4022); else the gold is spent,
  10 to 20 times the skill's advance (`skill_advance_multipliers`) uses are added (`skill_add_uses`, held 0..20000), record 5221 is said and 180 minutes pass.
- **Cure** (`guild_cure_diseases`): 250 gold a disease (record 30 if there is none); Akatosh's members pay (10 - rank) / 10; the price goes through the shop's chain and the offer's words.
- **Blessing** (`guild_buy_blessing`): none at Akatosh's, one at a time (the original answers 454, "no gold", when one is held), 100 gold through the chain, rank + 10 points of the
  temple's skill, attribute or the region's legal standing for rank + 4 days. The points added are held at 100 but the amount kept is the whole, and the legal gift is taken back from
  region 0 (the record never names a region), as the decomp has it. An old one ends when time passes (`blessing_expire` in `state_pass_minutes`).
- **Heal** (`guild_heal`): health to the most; if an attribute is down the offer (403) to put them back, the conditions cleared and the ailments cured. The spells' effects on
  the player (the original's type 9 children) are not cleared. When a question is up the service waits for its answer.
- A watchman killed in a dungeon is counted by the Brotherhood (`guild_count_crime(6, 1)`); a pedestrian's death (6, 5) comes with the streets' people being fought.

Controls on the message page grew a list popup (`possessions_list`) and up to four queued messages. Tests: `tests/check_guild.c` (training, blessings) and the Fighters'
trainer driven by clicks to a lesson in `tests/check_world.c`. Cure and blessing through the shop's chain need a building to stand in and are not driven by the tests.

### The tavern, the knights' gifts and opening hours

- **The innkeeper** (`inn_act`, `TVRN00I0.IMG`: Room, Talk, Food and drinks, Goodbye at x 99..220, y 51, 60, 69, 78): a person of a tavern who keeps it (the block's shopkeeper flag) offers it.
  Room asks the days (record 5102, or 5100 with the hours left, `%dwr` = minutes left / 60), then `room_offer`'s rules (record 16 past 350 days, free to a local knight and on Heart's
  Day, else 7 gold a day through the buyer's skills with the offer's words) and `room_take`. Food is a list of eleven,
  refused within 240 minutes of the last meal.
- **Knights' gifts** (`knight_armor`, `knight_house_allowed`): one piece of plate a rank, a random one of seven, in the metal the rank names (rank 0 wraps the byte and gets 2),
  records 461 and 463. The house waits until the towns' houses are GFALL's own (their price is five times the largest model's radius, which the model layer holds).
- **Opening hours** (`play/people/hours.c`, from `building_is_open`): a type opens and shuts by FALL.EXE's table; a guild's own members enter their hall at any hour (the Fighters and Mages from
  rank 6). A shop's shelves sell when it is open and open as a plain container, the goods free to take, when it is shut (`shelf_open_stock`). Ordinary palace buildings open from 10:00 to 16:00. The entrances to the castle dungeons in Daggerfall, Wayrest and Sentinel load the dungeon directly at any hour, as in FALL.EXE's `click_world_face`.

### Potions and soul traps

`play/magic/potion.c` and `tables/potiondata.h`, `souldata.h` (from FALL.EXE):

- The twenty recipes (`potion_recipes`, 109 bytes each: ingredients, value, the potion's own 89-byte spell). Each spell is registered with the spell table (`spell_register`,
  under `1000 + recipe`), so a potion is cast like any spell of the caster. Stamina is 25 gold, Purification 500; Healing's spell is group 10, sub 8 and heals on drinking.
- A potion is a glass bottle (group 1, index 1) priced at its recipe's value, named "Potion of ...", with the recipe (one more than its number) in the item's message field.
  Using a bottle in the pack drinks it (inven.c 900): the spell lands on the player at the player's own level and the bottle is gone.
- `guild_buy_potions` (a hall's potion seller, a stranger's too where the original lets them): the counter is emptied, stocked with quality + 1 bottles of random recipes
  (`shop_stock_potions`) and opened for buying. The soul-gem seller is the same with `shop_stock_soul_traps`: quality / 2 + 1 traps at 5000, a quarter holding a soul of a random kind
  that has a value (the 43 values are FALL.EXE's), added to the price.
- Not built: the potion maker (`potionmaker_mix`: the cauldron, ingredients matched to a recipe by `potion_match_recipe` or an unknown brew made into a spell by
  `potion_mix_unknown`, which wants the ingredients' potency from `item_make`'s side effects and the spell maker's tables), the alchemists' own shelves of potions, magic items
  (`shop_stock_magic`, the enchantment tables), the spell shop's window, the Daedra and teleporting. Tests: `tests/check_potion.c`.

### The potion maker and the alchemists' shelves

- **Ingredients** are the pack's items whose template has bit 0 of its flags (`ingredient_at`). Each lends, from its template: a key (`variants`) the recipes match by, a potency (`rarity`,
  +0x28, now read into `g_rarity`), and, to an unknown brew, an effect (`draw_order`) and a subtype (`capacity`, +0x1E, only for an ingredient). The cauldron (`Cauldron`) holds eight, no two of a kind.
- **Mixing** (`brew_state`): the twenty recipes in order; a recipe matches when each ingredient of it is matched by key and the potency (the matched cauldron ingredients' added, the others taken off,
  less the recipe's own, halved, plus 5) is at least 1; the first match makes its potion, worth its recipe's value. Failing them, `potion_mix_unknown`: the effects the ingredients lend
  sorted largest first, merged by effect (potencies added as bytes), sorted by potency, the weakest dropped (those past three added to a pool, and a second that is under half the first, a
  third under half the second) and any at or below the pool; no effect left makes nothing. The brew is a spell of "Unknown Powers", element magic, on the caster, each effect's duration,
  chance and magnitude from its settings (duration 1+1/level, chance 70+1/level, magnitude 10..1 plus 1 a level; the rest of the original's spell maker record, which it left as it was, is
  nothing). The bottle remembers the effects (a message with bit 30 set and ten bits an effect) and a drink makes the spell fresh (id 2999) and casts it.
- **Quirk kept:** using the ingredients up empties the cauldron's cells but not its keys (only taking one out by hand sets its key to 254), so a second Mix at once matches the same recipe
  with nothing in the pot; opening the maker again clears it. The test holds it.
- **Recipes** are items (group 27, index 4) holding a recipe (`rand() % 20` when made, `item_create` now does it); Recipes in the window loads the pack's ingredients for a known recipe
  into the cauldron, or says "You do not have the ingredients required." (the cauldron's cells emptied first, its keys not, as above), or lists them if there are several.
- **The window** (`MASK00I0.IMG`, `VIEW_POTION`): the pack's ingredients three across from x 16 (twelve from the scroll, three at a time), the cauldron two across from x 221, Recipes
  (169,26), Mix (169,42), scrolls (6,30) and (6,156), Exit (290,178). A guild's potion maker opens it (record 34 if the player has no ingredients).
- **Alchemists' shelves:** the original stocks them from the ordinary group tables (ingredients and bottles); a potion is never on them. What it adds is a quarter chance of a recipe item
  (`item_add_to_container(27, 4)`) when a shelf is first opened, and a horse and a cart (group 23, 1 and 0) on each general store shelf; both are now added.

### The Mages Guild's spell shop

`play/magic/spellshop.c`, `VIEW_SPELLSHOP` (SPBK01I0.IMG): a stranger or a member at the Mages' spell seller (person 60) is offered some of the standard spells. For each of SPELLS.STD's
89 (the unnamed and those named with "!" left out) the spell's magicka cost, held under 96 by halving, is taken from the hall's quality times 5 plus 30 (at least 5), and the spell is
offered when a roll of 1..50 is below that; the whole table is gone through again while the list is empty. The rolls are on the stream started at the person's number (the original uses the high
word of their record id) and put back after, so the same person offers the same spells. A spell costs four times its cost in gold (half on the holiday 43) through the hall's price chain;
Buy asks the offer, 454 says no gold, and the spell goes into the spellbook (the page stays open). Enter buys the selected spell and leaves; Escape and Exit leave. Effects can be clicked
for their help text. The player must have a spellbook (an empty list is not made without one, and the shop does not open).
Controls grew a message that can be shown over any window that is up. Tests: `tests/check_spellshop.c`, and the window driven by clicks in `tests/check_world.c`
(`build/gfall-spellshop0.ppm`).

### Magic items

`play/magic/magicitem.c`, `tables/enchantdata.h` (from FALL.EXE) and MAGIC.DEF (read at start by the seam): 59 entries of 62 bytes (a name, an artifact flag, the group of base item and its index,
ten enchantments of a type and a parameter, a condition, a value, a material), 23 of them artifacts. A shop's magic item (`item_make_magic(-1)`) is a random entry that is no artifact, made on a random
item of the kinds its group allows (group 0: armour, weapons, clothes of the player's sex, 10, 14 or 25; group 1: armour, weapons, clothes, 12/6 or 25; group 2: a weapon; arrows are drawn again),
named for the entry (the macro `%it` in a name says what it is made on and is expanded when the name is shown), its condition and material the entry's. Its price is `enchant_item_value`: each
enchantment under type 16 adds its cost by the cost code of its type (a spell's cost for a spell-casting enchantment, costed for a character with every skill at 50 and ten times over; a fixed
cost by code; or a cost by the parameter), the base item's own price being forgotten. The item keeps only which entry it is, in its message field: what an enchantment does when it is worn or
strikes is not built, and neither are the artifacts or the item maker.

The shop (`guild_buy_magic_items`): quality / 2 + 1 magic items and a spellbook, and, for a member of rank 4 and over, as many soul traps; the stock is drawn on the stream started at the building's number, so
a hall holds the same stock every visit; the festival 38 halves the prices. The Mages (65) from rank 3 and the Dibella-like temples that have a seller open it; a stranger is refused.
Tests: `tests/check_magicitem.c`.

### Teleporting and the Daedra

- **Teleportation** (`guild_teleport`; the Mages' person 62, rank 8): the world map opened in the original's mode 100 (`maps_open(100)`) from wherever the player stands (the original makes the
  environment outdoors first), a place chosen on it is arrived at by `teleport`: no gold, no time, no rest, as `travel_begin_trip` has it for mode 100. The map's popup is the ordinary journey
  popup (the original's own is a small yes/no picture, TELE00I0.IMG, which is not drawn); a place that is not on the map is refused.
- **Daedra summoning** (`daedra_summon`; the Mages' rank 6, the temples' summoners from ranks 6 to 8): `daedra_offer` and `daedra_summon` in `guild.c` carry the original's sums. Sixteen days of the
  year each belong to a prince (his faction number is the entry + 1; the fourth entry is no day at all): other days answer record 480. A temple does not call its own enemy (a line). The price is
  (100 - the hall's reputation) * 1000 + 100000, held within 0..200000 and asked in record 481; the gold is spent before the roll. The chance is 30 and the prince's reputation, plus 30 when the prince's
  weather (most like any) is the weather; a roll of 0..100 at most 5 (15 in weather 6) calls the ninth prince instead. Failure is record 484. A first success marks the prince met (`daedra_met`, saved)
  and begins his quest; a later one summons a creature of one of five kinds (26, 25, 27, 29 or 31) as an ally. Neither is built: the quest waits for the quest machine, the ally for friendly creatures; the weather
  is not passed (the climate's weather byte is not kept), so a prince's liking for weather counts only when he likes any. Tests: `tests/check_guild.c`, and `tests/check_world.c` for the teleport.

### Doors keep hours; a house door can be picked

`play/people/entry.c` is `building_try_enter` and `lockpick_action_door`; the seam's `passage_gate` puts it in front of a street door (a passage in a town) before `travel_use`.

- Open: the player's own house; the city wall (24); a building of a type under 17 within its hours (`hours.c`); an open-lock spell (conditions 0x40, spent); a guild's own door (the Brotherhood's 108 and the Thieves' 42
  for members); a house (17..20) by day when its number mod 100 is under 50 (record 256 said).
- Shut: the way in is picking, in Steal mode, else only the lock's hint. The level is the building's name seed mod 10 plus 3. Lockpicking (13) is used once; the chance is the skill less five a level (5..95); one
  try for each Lockpicking value (kept by building, not saved); a pick counts for the Thieves (`guild_count_crime(5, 1)`), and is a crime of attempted breaking (1, the watch called) when someone saw (`guards_witnesses`)
  or a roll of 1..300 is under 100 less Stealth. The building's own flag 16 and access level are not read from the blocks (0).
- The Thieves' pick count that was missing from `docs/game-later.md` is now wired; so are the hours for doors. The witnesses hook is the street people's (see the town guards).

### Tavern beds

A tavern's inside has beds: editor markers of record 4 (`world_marker_nth`, a small accessor in the dagger layer over the place's kept markers, in file order). Renting a room draws a bed at random (`rand() % how many`, `tavern_rent`) and keeps its
number as the room. Sleeping in a rented room or a knight's hall (room 0 unless one was rented) looks for a clear standing point near its bed marker. The player arrives with their feet supported and their falling state cleared. If there is no clear point, they rest from their current position.

### The watch and the street

The decomp's rules (`guards_summon`, `guard_spawn`, `people_check_witnesses`, `pedestrian_killed`, the pedestrian pass of a swing in `func_000733AD.c`) over the dagger layer's people pool, through hooks in `GuardWorld`:

- **Witnesses** (`street_witnesses`): a citizen in the pool, up to 4096 units off with a ray from their chest to the player's eye that no wall stops, is bit 0; a guard is bit 1; none in a dungeon.
- **A swing in a town** (`dungeon_set_street`): its hit frame kills every person within 90 units and 200 of the view (distance counts height), with none of a creature's rolls. The victim is still among the people, so a killing in sight is
  always witnessed: murder (crime 5) and `guards_summon(1)`; the Brotherhood counts it (`guild_count_crime(6, 5)`).
- **The watch** (`street_convert`, `street_spawn`): guards within combat range become creatures of kind 146 (`dungeon_add` on their entity, so the original's stats and mind apply), woken knowing the player with a
  give-up three times a creature's (`dungeon_wake`). A full summons also turns a quarter of nearby civilians outside the player's forward arc (at least 600 of 2048 round from where the player faces) into armored guards where they stand. If none came, two to five are made near.
  A guard witness brings only the guards. A killed guard shows the human corpse and leaves loot (`people_lay_corpse`); the court sends the watch away (`dungeon_release_actor`, `people_fell`). A streamed town opens GFALL's creatures
  with none of its own (`dungeon_open_street`), and their bodies move with the stream's origin (`dungeon_shift`).
- **Banishment** keeps Classic's timed chance of a report within the region. In GFALL, a nearby patrol can also recognize a banished player within line of sight or join a pursuit already underway. No service refuses a banished player, as in FALL.EXE (the user's word, 2026-12-05; `docs/gaps-to-fix.md` 1).
- Tests: `tests/check_world.c`, `street_checks` (the last test of that file).

Fixed: a guard taken from the street's people has no keep key (0, 0), and `store_health` wrote a keep row for it all the same (`keep_get` does not refuse an unkeyed key); the row was
captured with the world and could never be put back (`keep_put` refuses it), so the next place change failed with "No memory for the saved place". `store_health` now skips an unkeyed entity.
`street_checks` runs before the teleport and the origin moves to keep it so.

### The spell maker (milestone 7)

The Mages Guild's Make Spells (`SVC_SPELL_MAKER`, rank-gated by the guild table) opens `VIEW_MAKER`: INFO01I0.IMG, and MASK05I0.IMG for an effect's numbers, from the decomp's `spellmaker_update` (func_00037014), `spellmaker_settings_update` (func_00038911), `spellmaker_add_effect` and `spellmaker_pick_effect_cb` (func_000383CC, func_00038228) and spells.c. The rules are `play/magic/spellmaker.c` (host-tested in `check_spellshop.c`); the clicks `maker_click` in `possessions.c`; the painting `paint_maker` in `apps/gfall/screen/possessions.c`.

- **The spell** is the 89-byte SPELLS.STD record: effect type and subtype pairs, element (6), target (7), three stored effect costs (shorts at 8), durations, chances, magnitudes, the name (47) and the icon (72). `spellmaker_new` fills it with 1, the effects 255, the element 4 (magic), the target 0.
- **Effects** are listed for the targets they allow (`spell_effect_target_class`: 0 caster only, 1 touch and beyond, 2 any); picking one puts it in the first free slot and sets the element (magic unless an effect has an elemental level, `D_0017A8B2`) and the target. An effect with subtypes asks for one first; Escape on that list takes the effect out again. The tables are generated by `tools/gfall-magic-data.py` (`g_target_class`, `g_element_level`, `g_effect_sub_name`).
- **The numbers** (`spell_effect_settings` bits: 1 duration, 2 chance, 4 magnitude) through eleven spinners with the original's limits (60, 60, 20; 100, 100, 20; magnitudes 100 with a low never above its high, per level 20) and the original's own test of which answer (`r < 3 && bit 1 || r < 6 && bit 2 || bit 4`: a chance bit also admits the duration spinners). The up and down regions are the rows 11..32 of `spellmaker_setting_buttons`, their x strictly between 64 and 87 and so on.
- **Costs**: the stored cost of an effect is `effect_cost_raw` (`spell_cost_formula_dispatch`: the group's formula over the cost record and the effect's numbers, no skill, no target). Kept as the original has it: the record used is the last effect's in the spell (the casting cost line leaves it behind), so an earlier effect of a spell of several is priced by a later one's record; a kind-0 effect has no cost stored until its row is clicked. The price is `(sum of stored costs) * target factor * 2` gold; the window's number is `((sum * factor) >> 1) << 2`; the casting cost line is `spell_cost`.
- **Buying** (`spellmaker_buy`): an empty spell, an unnamed one (TEXT.RSC 1704), too little gold (1702), no spellbook ("You do not have a spellbook!"), more than 128 spells or no room for another of our own (1709); else the gold is spent, the record is kept in the state (`custom_spell`, 32, schema 13) and registered as definition `CUSTOM_SPELL_ID + slot` (3000+; the original's lowest free id is a byte, ours only needs to be unique), the spell is in the book (`spell_create`), sound 206, the text 1705, and the maker begins again. `spells_sync_custom` puts the registry to match a state; it is called before a state or a save is judged (a spell object's definition must exist).
- **Not built**: the right-click help texts (1200 + effect, 1801..1814), the number boxes' mouse drag, the effect rows' choice buttons' pictures (a list of Edit and Delete stands in, Escape cancels), the original's cheat-flag editing of SPELLS.STD, and the hover labels. The icon's previous arrow wraps (the original's byte goes to 255). The list popup (`possessions_list`) now holds 64 rows, 20 shown, scrolled by the arrow and page keys.

### The quest machine, step 1 (load and run)

From the decomp's `docs/quest-machine.md` (sections 1.2 and 2.9..2.10); the plan and the bugs fixed are `docs/game-quests.md`. GFALL reads the quest files in place (`vfs_read`, never copied) and keeps no pointers.

- **`formats/qbn.c`**: the 60-byte header, the section tables (items 19 bytes, persons 20, places 24, timers 33, foes 14, ops 87, states 8, the text variables 27), COUNT.DAT's argument counts, `string_hash` (`qbn_hash`, hash * 2 + byte), an operand as a literal, "always" (-1), "none" (-2) or a record of a section. All 232 QBN files parse; M0B00Y00 is the document's one item, one person, two places, one timer, three foes, twelve states and twenty ops, its hashes 6932 and 115084.
- **`play/quests/quest.c`**: up to 32 quests with ids 1..255; `quest_run` runs every quest's ops in file order, once each, from the state's frame (the world only: the inventory suspends them) and from each passing minute (not while a sentence is served). States are bytes (a global one is a byte of the 64 shared); `quest_arg_state` and `quest_set_state` honour the negate bit, -1 is always true. Done: ops 6 (the end), 7 (clear), 16, 31 (the minute of the day, wrapping), 34 (one given state at random, once), 35, 51 (say, once), 52 (all given states set the state, never cleared: 7.9 kept; an unused operand is ignored), 53 (any), 77 (level). The others are inert and land with the steps: each keeps its place in the one switch of `run_op`.
- **The words**: an op's message is a QRC id of the quest's own file, or a TEXT.RSC id when bit 15 is set; `apps/gfall/quests/hooks.c` reads it with the dagger layer's TEXT.RSC reader and shows it in the message box. Symbols and macros (`%qdt`, `___questgiver_`) are step 3.
- Test: `tests/check_quest.c` (every QBN parses, M0B00Y00's tables, a quest built in memory running to its end saying its message once, ids and the faction of started quests).
- Not yet: the resources (people, places, items, foes), timers, the logbook, starting and offering, rewards and saving.

### The quest machine, step 2 (choosing, starting and offering)

- **The list** (`tables/questdata.h`, generated by `tools/gfall-data.py` from the names of ARENA2's `.QBN` files; the files themselves are read in place): `quest_pick` is `quest_pick_file`: the names whose first letter is the guild's (or a second), then '0', then the membership letter ('B' members only, 'C' anyone), whose rank digit is at most the rank, one at random. DAGGER.GRD's hiding of X quests is not read (the file is not there).
- **Starting** (`quest_begin`, `quest_start` and `quest_offer_prompt`): an empty name, `N0C00Y01` and a quest of that name already running are refused; the quest's faction is the giver's when its sixth letter is `Y`, else none; a name that is not an `S` quest and is a `Y` quest or a Daedra's (T..Z, 1..9) asks yes or no with the QRC's message 1000, answers 1002 or 1001, and a no ends it; anything else is accepted silently. A prince's quest is offered in his FLC scene (`movie_scene`, docs/video.md). Binding the resources, the timers, the logbook and the rumour 1005 are the later steps.
- **Get Quest** (`hall_quest` in `apps/gfall/people/services.c`, from the guild menu's `SVC_QUEST`): L for the Dark Brotherhood, N for the Mages (rank: the player's level), M for the Fighters, O for the Thieves, B for the knightly orders (the level); 'B' for a member and 'C' for anyone else, a non-member's rank 0 (7.3 fixed). None to offer leaves the person talking. The person already having a quest (the click then talks, step 6) and the temples' and commoners' quests are later steps.
- Tests: `check_quest.c` (the picks, the offer answered yes and no, the refusals) and `check_world.c` (a Fighters member asking for a quest by clicks).

### The quest machine, step 3 (text and the logbook)

- **Symbols** (`quest_expand`, `parse_expand` and `quest_symbol_text`, 3.2): `_name_` (each extra leading `_` adds 16 to the form), `=name_` (each extra `=` adds 1), and `_a`b_` (the second timer's delay added to the first's); the hash is `string_hash` of the name. A hash is looked up in the items, the places, the persons, the foes and the timers, the first match winning (7.2 kept). A foe says its creature's name, a timer `=` its days `(delay + 1439) / 1440` and `_` its minutes; the items', places' and persons' words are the game's (`QuestNames`: forms 0, 16, 32, 48 of a place or person are its name, its building, its town, its region), blank until the steps that bind them. A symbol that names nothing is blank. Then `%qdt` (the entry's date, `date_text`) and `%cn` (a log entry's own place), then the game's TEXT.RSC macros (`quest_macros` in `apps/gfall/quests/hooks.c`: the player's name and race, the town, the region). Messages and the offer are all said through it.
- **The logbook** (`logbook_*`, logbook.c, 3.4): 32 slots of ten entries, each an entry's QRC message, the minute and the place it was written (the town or the region); op 23 writes entry `index % 10` of the quest's slot (the first free, after clearing the slots of quests that have ended), op 24 clears one. A full log writes nothing and the quest goes on (7.7 fixed). `logbook_text` is `logbook_build_entries`: every entry of the quests that are running in order, each expanded with its own date and place.
- **The Log button** on the character sheet opens the entries on the parchment (paged with PgUp and PgDn); the original's own page with its previous and next buttons and the notes page (`COPYFILE.DAT`, `logbook_copy_text`) are not built. "Your quest log is empty." when there is none.
- Test: `check_quest.c` (the symbols with stub names, a symbol that names nothing, the unfinished `=x`, op 23 writing 1030 with the place, the log's text with the town, the dungeon and the date, a quest that ended leaving no entries).
- Not yet: the resources' own names (steps 4 to 7), the timers' delays (step 4), the notes page, and the log saved (step 8; the log is lost with the game).

### The quest machine, step 4 (places and timers)

- **Places** (`bind_place`, quest_init_place and quest_pick_location, 2.4 and `quests-math.md`): a place with scope 1 or below is the location the player is in; scope 2 and up is a location of the kind (`p1`: 0 a town, types 0..2; 1 a dungeon, types 4, 7, 10, 12, 13) in the player's region other than the one they are in, drawn at random and drawn again (up to 100 times) when another quest, or another place of this quest, holds it. The map comes through `QuestWorld` (`apps/gfall/quests/hooks.c`: the travel list's locations, `travel_region`, the world state's pixel, the province's name, the journey estimate, the map's discovery). A place that cannot be bound ends the quest and says TEXT.RSC 600. A symbol on a bound place says the location's name (forms 0, 16, 32; the document's town and building names are the location here) or its region's (48).
- **Timers** (`timer_start`, `timers_run`, 2.8): the delay by type (0 a random in the range, 1 the minimum, 2 and 4 the journey to the first place, 3 between the two, 5 both), the journey being the quests' estimate (`journey_plan` with the ship's sea pixels at 51) plus two days, `* 384 >> 8`, a week more for each place of a kind 4, 7, 10, 12 or 14, doubled with bit 4. A running timer past its delay (unsigned, strictly) is expired: latched or pulsed with bits 0 or 1, toggled with bit 2 (else nothing: 7.15 kept), started again with bit 3 or stopped; the state whose hash is the timer's takes the expired bit; a pulse's lasts one run. Op 12 starts a timer that is not running, op 13 stops one. `=timer_` in text is the days.
- **Ops 19, 20 and 27** show a location on the map (`travel_discover`): the place bound to the symbol (7.12 fixed), or the region and index given.
- Test: `check_quest.c` with a stub map of five locations: M0B00Y00's dungeons are two different ones of the region other than the current, the delay is `(100 + 2880) * 384 / 256 + 10080` doubled, op 12 starts the timer, op 19 shows the first dungeon, the offer says its name and "21 days", and at the delay the timer's state ends the quest by op 6.
- Not yet: places by their sub-kind (the dungeon's type `p2`) or by a town's building types (`p1` 0 with `p2`), fixed places (scope 0, the main story's), timers linked to a person (flags 0x100, 0x200), and the building or door a place is (steps 5, 6 and 9).

### The quest machine, step 5 (foes and kills)

- **Foes** (quest_init_foe, 2.6): each foe of a quest takes the next number of one counter (the original's `D_00178A10`), and the number is the creature's identity. Its type is the creature id (GFALL's kinds 0..42, 128..146) and its count how many of it there are.
- **Op 22** (once, 2.10; 33 the same): the foe is placed in a place of the quest or, with none, near the player. It is made now when the player is in that dungeon, else when the dungeon loads (`quest_location_loaded`, called by `seam_open_place` after the dungeon's encounters are opened; a foe is made once). The creatures go through the dungeon's actor slots (`encounter_place`: the rest encounters' spawn, unseen 384 to 768 units from the player where there is floor, a keep row each, the same eight slots), keyed `0xE0000000 | number << 4 | copy` (`QUEST_FOE_THING`; the rest's keys are `0x80000000 | serial`, a dungeon's own `block << 24 | position`).
- **Events** (2.11): a creature of a quest dying raises event 2 (`hit_foe`), the player's blow on one event 21 (`resolve_player`); both read the foe's number from the key. An op 2 counts a kill to its number (`killed` on the foe, shared by its ops) and, at the count, sets its state and says its message (1020 and 1021 of M0B00Y00); an op 21 sets its state. Their state is read by the run after.
- Test: `check_quest.c`: M0B00Y00's op 22 places one of its three beasts in the first dungeon and it is made with its type and key when that dungeon loads, once; a hit and a kill set S1 and say the message.
- Not yet (documented): the quest markers a dungeon places a foe at (RDB's editor markers of the archive 199: records 11, 17, 18 and 20 are in the blocks besides the creatures' 15 and 16, which one is the quest's is not settled, so the foe is placed near the player), the door kind `p3`, the foe's gear (op 22's "then give it its gear"), the respawning ops 9 and 87 and the pacify and spell ops 68 and 69 (step 9), foes of more than the eight actor slots, and quest creatures that wait in the dungeon through a save (step 8).

### The quest machine, step 6 (persons and talk)

- **The questor** (`quest_set_questor`): the person a guild's Get Quest was asked of (`hall_quest` in `apps/gfall/people/services.c`: who, faction, name, town). A person of kind 21 binds to them as a live copy, or the quest does not start; a kind -8 person is a faction alone. A questor already giving a quest is *busy* (`quest_person_busy`): they are not asked for another, they talk, and their quest's events run there.
- **Talk events** (`quest_talk`, called first in `start_talk`): meeting a quest's person sets event 28's result (the click is consumed unless the person's flag 0x2000 lets the talk pass), op 71 takes its price or fails, op 78 is a faction's talk. A consumed click opens no talk window; the quest's own message answers.
- Test: `check_quest.c` (a questor bound and busy, a second quest refused them, a stranger's talk not taken, freed when the quest ends); the Fighters' Get Quest by click in `check_world.c` still starts one quest.
- Not yet: rewards and the return to the questgiver finishing M0B00Y00 (step 7).

### The quest machine, step 7 (rewards)

- **Gold** (`roll_gold`, quests-math.md): an item with flag 2 is rolled when the quest starts: index..group, or with index -1 scaled by the player's level (the guild's rank + 1 when a member of the quest's faction), the faction's power and the region's prices; at least 1. `QuestItem` keeps it.
- **Op 4** (once): `rewarded` set, +5 reputation with the quest's faction (spread to allies and enemies by `faction_change_reputation`), each item arg's gold paid. Deliberate simplification: the original's reward box opens the inventory on the coins and op 6 waits for it to empty; gold goes straight to the purse, so the box is always empty. A given item is passed over (7.4 fixed).
- **Op 6**: when set, ends the quest; one never rewarded costs -2 with the faction. Rumours (1006..1009) are step 9.
- Test: `check_quest.c`: M0B00Y00 won (beasts killed, questgiver talked to, gold and +reputation, ended) and lost to the timer (-2).
- Not yet: reward items other than gold, op 76 delivery, the Brotherhood's and Thieves' joining quests (step 9); saving the quest's items (step 8).

### The quest machine, step 8 (save and load)

- **Schema 16**: `GameState` gains `quest_len` and `quest_blob` (24576 bytes). A save write fills them with `quest_pack` (the failure "Too many quests to save" if they do not fit); a restore reads them with `quest_unpack`. Older saves carry none, so loading one leaves no quest running.
- **What is kept**: the 64 global states, the foe counter, the logbook's used slots, and for each running quest its slot, name, id and faction and only what changed since its QBN was read: local states, ops done and their last minute, foes killed and their numbers, timers, items (rolled gold, given), and the bound places and persons (the original unlinks object pointers to ids; ours never held pointers). A quest comes back by reading its QBN again, so a quest started from bytes (a test's) cannot be restored.
- Bytes that do not read back leave no quest running (`quest_unpack` returns 0 after a reset), not half of one.
- Not kept yet: faces (step 9), the questor in the middle of an offer.
- Test: `check_quest.c` packs M0B00Y00 mid-quest, resets, unpacks, compares, refuses a damaged blob and then finishes the quest; `check_state.c`'s fixture counts the new length.

### The quest machine, step 9a (the first of the rest: ops on the player and the world's standing)

Step 9 is a long tail; it lands in slices. This one:
- **Op 29** a yes/no box with the op's QRC message; the answer sets its yes (arg 1) or no (arg 2) state and finishes the op. One box at a time; a box open at a save is asked again after the load.
- **Op 37** (every run while its gate holds; arg 0 gate, arg 1 result, arg 2 person, arg 3 value): the person's faction reputation, plus the player's reputation of the faction's social group when it is under 5, is at least the value. (The document's table lists it with the result first; qmisc.c's `qaction_op37_repute_exceeds` reads the result from arg 1.)
- **Op 61** the person's faction's reputation changes by the amount. **Op 65** the region's legal reputation changes, clamped to -100..100. **Op 49** cures the player's diseases (`ailments_cure`). **Op 72** infects with a disease with no saving throw. **Op 79** once a game minute (`quest_run_minute`), while its state is clear: set when the faction's reputation reaches the value. **Op 80** says its message while set. **Op 82** the person's talk passes through (flag 0x2000, saved with the quest) while set.
- Not yet: ops 58 and 59 (the cures of vampirism and lycanthropy: the curses are not built), 25, 44, 46, 48 (people hidden or deleted: no quest people are in the world yet), and the item, delivery, topic, face, child-quest, building-access and S-quest parts of step 9.
- Test: `check_quest.c` runs a quest made in memory with ops 29, 65 and 6.

### The quest machine, step 9b (items)

- **Making** (`make_item`, 2.5): an item that is not gold is made with the quest (`item_create`): a group below 0 drawn among the groups that have items, an index below 0 among the group's; a template from the parent quest (group 100) is not made; a letter (group 9, index 5) carries its QRC message. It hangs from the quest tree (the `RECORD_QUESTS` record), not from the player: `carried` walks to the pack. `QuestItem` keeps the object id, the place of op 0, whether it was laid and the foe (+1) that carries it; all saved with the quest.
- **Ops**: 26 gives it to the player (a pack with no room tries again), 36 deletes it, 54 forgets it (it stays in the world, no longer the quest's), 70 sets its result when every item named is carried, 57 when the item has been used (a used item gets flag 512 in `possessions_use`), 43 the result is whether the player is in the place (`in_place`: the place's region and location are the player's). 0 sets the item down in its place: at the player's feet (`QuestWorld.place_item`, a pile) when that is the location the player is in, else when it is loaded (`lay_items`); 39 gives it to a foe, set down where the player is when the foe dies (the corpse's position is not known to the quests: documented shortcut). 76 is handed over by a 10% chance on a passing minute by day in a town; the original also wants no creature near and the street rather than a building.
- **Events** (`quest_event`, called from `state_event`): the pack taking an item sets op 3's state; an item put down in a place of op 5 sets that op's; a spell cast sets op 73's result (arg 1) when its id is the op's. Op 1 runs in `quest_talk`: the carried item is taken (unequipped, deleted, forgotten) and the state set when the person is talked to.
- **The end** (`quest_end`): every item the quest still holds is deleted, the pack's too (the quest's id is on them in the original).
- Not yet: the letter's text on reading, op 75, where a placed item stands in a dungeon (it lies where the player is: the quest markers are unsettled), the person-held items.
- Test: `check_quest.c`: an item made, given, seen by ops 3 and 70, deleted by 36, taken by the quest's end; op 57 and op 1 by talk.

### The quest machine, step 9c (topics, rumours, faces, hiding)

- **Topics**: op 11 hides (place and item flag 128, person 0x8000) and op 10 shows. "Tell me about" lists every item, person and place of a running quest that is not hidden and has a message, between the news and the organisations (value 1000 + n in `talkwin.c`); asking answers with the QRC message (`messages[1]` when set, else `messages[0]`; the document's "second variant" is not built). The Where-is lists need the quests' buildings in a town and wait for them.
- **Rumours** (`rumour_add`): a quest adds 1005 at its start (flag 4), 1006 or 1007 at its end (flag 8) and 1008 or 1009 for its questor (flag 2, target the person), expanded as the quest's text, 30 days (180 for the questor's). People tell the news kinds (flags 4 and 8) in "Tell me about > news" (`quest_news` through the talk world's `news`), and the questor greets with theirs (`rumour_for`). A quest that ends without ending by op 6 (an offer refused) takes its start rumour with it. Saved with the quests.
- **Op 25** counts its third argument down while the gate holds and the flag is clear; the count is saved. **Ops 44, 46, 48** unbind, hide (flags 0xA00) or show a person: no quest person stands in the world yet, so the flags only record it. **Ops 55, 56, 63, 64** keep the faces (ten slots, saved); nothing paints them yet.
- Not yet: painting the faces, quest people and buildings in Where-is and People, the Where-is category for a quest's building.
- Test: `check_quest.c` (topics hidden and shown, the countdown, faces, the rumour; start rumour taken with an unfinished quest).

### The quest machine, step 9d (child quests, repeats, access, travel)

- **Op 8** (once, not in region 31): another quest, `S` and seven digits drawn between the two numbers, started by `quest_start` (no offer; one already running is not started twice). **Op 75** names up to four items as the templates of the quest op 8 starts in the same run: a child's item of group 100 takes the group and index of template `index` (`g_tpl_*`, cleared after each quest's run).
- **Op 9**: every `interval` minutes (from the op's `last_minutes`, now set to the quest's start for every op) with a chance in a hundred, the foe is placed `count` more times near the player (copies numbered on from the foe's `next`), and the op's repeat count (arg 4, -1 for ever) goes down; the count and `next` are saved.
- **Op 17** grants a place's building an access kind until the minutes are up (`QuestAccess`, 16 slots, saved) and **op 81** marks the place (flag 64) and person (0x4000). Nothing reads either yet: the quests' buildings do not stand in towns.
- **Op 30** puts a person (not a faction-only one) in a place (`QuestPerson.at`), or with no person named takes the player to the place of the person of the next argument through `QuestWorld.go` (the Mages Guild's teleport, `teleport`). **Op 83** takes the player to the dungeon of the region whose map pixel (row * 1000 + column) is the op's number; the original also stands the player at the place's live copy, which is not built.
- Test: `check_quest.c` (op 9 twice and no more, op 17, op 30 both ways, op 81, op 8 starting S0000101).
- Not yet: the main story's start and its global states (the S quests read them; nothing sets them but the quests), the Daedra, temple and noble quest letters, the guild invitation letters, the letter's text on reading.

### The quest machine, step 9e (who offers quests)

- **Temples** (`hall_quest`): the Get Quest of a temple's person picks the temple's letter or any C quest (`quest_pick(letter, 'C', 'B' or 'C', rank or level)`): Akatosh D, Arkay E, Dibella F, Julianos 0, Kynareth G, Mara H, Stendarr I, Zen J, by the temple's place in the table (the document lists the letters by god in a different order and says Julianos has none; ARENA2 has `00B00Y00` for it). The old test `kind >= 4 && kind <= 13` for the knightly orders never matched (their kinds are 68..77): fixed.
- **Commoners** (`street_quest`, 3.7): a person of a type 2, 12 or 4 faction outside the four guild trees is a giver by a roll of the day and the person's id (the original reseeds `rand` with the day; ours hashes, which gives the same each time): half of type 4, a quarter of the others, not in a building of type 16 and over or the general store. Clicking one offers the quest their id picks (`quest_pick_seeded`): `R` for a type 4 faction other than 407, else `A` or `K`, `0`, `C`, at the player's level; a person already giving one talks instead.
- Not built, and why: the **noble's** `R`+letter quests need each region's 29 flags (not in the data we have); **initial quests** `_BRISIEN` and `_TUTOR__` start with a new game but use fixed places (scope 0: a location id and a marker, `(p1<<16)|p2`) and a person of kind -1 that nothing here binds yet, so they would only start prompts that wait on places; the **main story** (`S00..`) is started by those and by a faction-510 person's click naming a quest in an extern string, and its global states by dungeon action records; the **P** cure quests are for later; the **work** button's potential questor (`%pqn`) and the invitation letters read nothing of quests.
- Test: `check_quest.c` (a person's seed picks the same quest, the temple letters, Julianos's 00B, the R quests).

### The quest machine, step 9f (fixed places, persons of any kind, the new game's quests)

From DOCUMENTER's `daggerfall-decomp/docs/quest-places-and-start.md`.
- **Fixed places** (scope 0): `p1` is the location's number (an outside's, its dungeon's one more: MAPS' `LOC_ID`), `p2`'s low word the object in it (1 the location, 0xFA01.. its quest markers). `bind_place` asks the world (`QuestWorld.find_number`, the seam reading each region's outside list and then the dungeon list once and keeping the answer) for the outside's region and index, and binds the travel list's location of it; the place keeps `marker`. Low word 2 names no object in the original (bug 7.1: `_TUTOR__`'s step on Daggerfall could never run); it is read as 1, the location itself, as Daggerfall Unity does. Ops 43, 17, 83 and the foes use the location; no marker has a position yet (which marker is which in a dungeon waits for the RDB counters of the document's 1).
- **The player's place** (`quest_outside`): the index of the outside the player is in or under. A dungeon's index in `where` is its own record's, which the places (the travel list's) never matched: quests placed in a dungeon other than the Hold were never loaded; `quest_here` and the location-loaded call use the outside's now.
- **A quest's creature under the open sky** (`encounter_place` with the streamed world open; `outdoor_place`, `encounter.c`): op 9, op 87 and a foe placed with no marker call `quest_world->spawn_foe`, and out of doors that makes no kept creature (there is no place loaded whole to keep it in) but an encounter of the streamed world carrying the quest's key: `ENC_QUEST_INNER` to `ENC_QUEST_OUTER` (512 to 1024, qinit.c 299) from the player and unseen in a town, ahead in the wilds; in a town only where its map is clear and its ground is no water (`EncounterOutdoors.walkable`, the app's `wild_walkable`: FALL.EXE's `spawn_point_town` takes only a spot `pedestrian_spawn_spot_ok` passes), as the street's own creatures, a soul let out and a load's fighters are (2026-12-05: 3 in 7 had stood inside a building or on a prop). Rules a later edit must keep: (1) its entity has key (0, 0) and no `ENT_KEPT`, so nothing may read a quest's creature from `entity->key.thing`: ask `dungeon_quest(index)`, which answers for both kinds; (2) `encounter_place` answering 1 means made or on its way (its pictures are read a part a frame, in the line `g_coming`; never a kind's 30 pictures in one frame), and anything asked for that does not come, or is let go alive, is reported with `quest_foe_left`; (3) it holds one of the eight outdoor slots (`ENCOUNTERS`) and gives it back when it is retired, removed or its entity is gone; (4) the keep never holds it (no row, no `ENT_KEPT`), and a save writes it as a row of `EncounterState.actor` with the quest's key (`EncounterRoll`, version 30), made again by `encounter_update` after the load, the quest told (`quest_foe_left`) if it cannot be; (5) every `encounter_place` that places one, indoors or out, raises the rest's flag (`encounter_rest_watch`, `encounter_rest_came`): a rest or a wait ends at its next hour with TEXT.RSC 354, and no second one is placed in that hour.
- **Lysandus's cry** (`S0000977`) runs on Daggerfall's streets at night, and its wraith and ghost come there (op 9: the wraith every 21 minutes, the ghost every 31, each 50 in a hundred, without end while it is night in Daggerfall). Fixed place checks use the actual exterior or dungeon location number. Timed quest sounds play during the live clock. Waiting and other time skips still advance the quest without playing the sounds from skipped minutes.
- **Gold in quest text** comes from the reward amount rolled when the quest starts. The offer and the payment use the same value.
- **Persons**: any kind but 21 and -8 is bound with an id of its own and no body: a kind -1 person of a faction (no 0x100) is the named individual of that faction, and an event matches by faction; the others (Brisienna: kind -1, 0x101) stand nowhere until op 30 puts them in a place. The high nibble of a person's flags is cleared at the start.
- **The new game** (`quest_start_initial_later`, called when creation ends; run at the first frame in the world): `_BRISIEN` then `_TUTOR__`, no offer. `_BRISIEN`'s ops 6 and 7 start the main story's `S0000977` and `S0000999` while its state 5 is *clear*: op 43 sets state 5 while the player is in the Hold, so they start when the player leaves it (the document says "at once"; the ops' negated gate says otherwise, and the test checks it). `S0000999` starts `S0000001` on the first talk with a person of faction 382 at level 5 and reputation 0 (event 78 reads the faction of whoever the talk window opens on).
- Not yet (the two global-state actions are hooked since step 14): the markers' positions (ops 0, 22, 30, 83 stand things where the player is), a person's body in a town (the towns' people are not made from the quests), the tavern of Brisienna, the letters of op 76 as items read in the game.
- Test: `check_quest.c` (the new game's two quests, the places' numbers, Brisienna bound, the main story's start outside the Hold).

### The quest machine, step 10 (people with bodies)

How a quest person gets a body in a building, and what the layers say to each other:
- **Engine / places → game** (`world_set_people_hook`, already there for GFALL's quests): as a building's inside is built the world calls the game's hook with the town, the building (block, record) and the flats its blocks put there; the hook writes flats of its own. New: while it runs, `world_building_marker_nth(record, n, ...)` answers where the building's editor markers are, so the hook stands a quest person on a quest marker (199.11) rather than beside the first person; with no marker they stand beside the first person flat, as GFALL's do.
- **Game → quests** (entity callbacks in `apps/gfall/quests/hooks.c`): asks `quest_people_in(region, index, block, record)` which persons of running quests are in that building and puts each there as their faction's flat for their sex (else the region's people's), the flat's tag `QUEST_PERSON_TAG(slot, person)` (0x7000 + slot * 16 + person, under FLAT_PERSON).
- **Quests → game**: a building place (`p1 0`, a type in `p2`) now has a building: `QuestWorld.pick_building` picks one of the town's buildings of the type (any house for 17..20, any shop-like one for below 0) by a seed (`town_buildings`); the place keeps `block` and `record`. Op 30 puts a person in such a place; a person is bound at the start with a sex (flag 0x200 woman, 0x400 man, else a toss) and a name (`QuestWorld.person_name`, the town's naming by id, sex and faction), and stands in the building only once op 30 put them there. Questors, faction-only persons (-8) and hidden persons (0xA00) stand in no building.
- **Using them** (`talk_used`): a flat tagged as a quest person is the quest's: `g_met` takes their id, faction and name, so the talk window, event 28, ops 1 and 71 and the rest meet them as the quest names them.
- Saved: the place's building, the person's sex.
- Not yet: persons of kinds that pick a site at the start without op 30 (a building type, any shop, the named individuals standing already in a town: kind -1 with no 0x100 should take over that individual's own flat), people in streets, a marker for each quest in dungeons (the foes and items), hiding a person whose op 46 says so while they stand in a building already drawn.
- Test: `check_quest.c` (Brisienna's kind put in a tavern by op 30: her building, her sex and name, in that building and no other, and her flat's tag). The hook itself and the markers are not host-tested: the seam is Glide's.

### The quest machine, step 11 (dungeon markers)

- **The markers as the original numbers them** (`dunstream_quest_marker`, `places/dunstream.c`): at open every block's editor markers are read in the blocks' order and those of record 11 (a person's or foe's) and 18 (an item's) are kept, numbered from 0 (the original's 0xFA01 + n). `n >= 0` is the n-th; `n < 0` picks one of the record by a seed, the same each time. The point is in the stream's frame (the block's place against the origin chunk). The hold's two are as the document has them: 0xFA01 the person marker at (645, 41, 1585) and 0xFA02 the item marker at (1428, 1824, 1699) (RDB's y is negated), checked in `check_dagger.c`.
- **Quests → game** (`QuestWorld`): `marker_at` (a fixed place names its 0xFA0n, any other picks by a seed of the quest id, place and thing, so a quest's place keeps its marker), `spawn_foe_at` (`encounter_place_at`: the creature on the floor within 192 units of the point, a free actor slot, not unseen) and `place_item_at` (a pile at the point). Without a marker (a dungeon with none of the record, or no dungeon open) a foe is made near the player and an item at their feet, as before.
- **Foes**: op 22 places a foe; its creatures are made when the player is in its place and its floor is loaded: a floor not there yet (the marker is in a chunk the stream has not made) makes none and the next frame tries again (`made` counts how many of its count were put in, saved; a death does not make another). The player's place is the outside the dungeon lies under, the same as the place's (see step 9f); the location loaded sets it for its own call.
- **Items** op 0 lays an item on the item marker of its place (record 18), when the player is in that dungeon, else when it loads (`lay_items`).
- Not yet: quest people standing at dungeon markers (op 30 into a dungeon place makes no body: bodies are in buildings), the item markers in towns' buildings, the quest marker flats' own height (a marker is a flat's centre; the floor is found under it), and a foe that was leashed or whose slot was freed before it died is not made again.
- Test: `check_quest.c` (a foe waits for its floor and is made on the marker with its keys once), `check_dagger.c` (the hold's two markers, by number, by record and by seed).

### The quest machine, step 12 (persons that pick a site)

- **Kinds** (`bind_persons`, 2.3 of `quest-places-and-start.md`): a person of a building type (11 only a Mages Guild, 17..20 any house; 40 none) or -6 (any shop-like building) stands in a building of the town; -1 with a faction asks for a building of that faction, -2 for a faction of a type (picked from the faction table; type 10 one of the ten orders) then as -1; -5 takes the linked person's faction, -4 and -3 an enemy or an ally of it (none: 510), -7 their sex then -6 (a link that never resolves in 21 passes leaves the person standing nowhere). A kind -1 person of a faction of type 4 without 0x100 is the named individual of that faction, found by their faction as the town loads (nothing is made for them).
- **Where**: the low byte of the person's flags is the town: 0 the one the player is in (when it is a town), 255 a toss between that and another, anything else another town of the region (`random_town`, up to 50 tries, then any shop-like building); sex by 0x200 and 0x400, else a toss. The person's faction is the building's (or the asked one) and their name by the town's naming. The site is a building (`QuestWorld.pick_site`, over `town_buildings`): `QuestPerson.home*` keeps its town, block and record, and op 30 sets the same from the place it moves them to; `quest_people_in` reads it, so the engine's people hook (step 10) stands them in it.
- **A difference we keep**: the original picks among the town's quest sites (the 6-byte list of its MAPS record: an NPC flat inside a building, or a quest marker 199.11) and a person standing at an NPC's flat is that NPC. We pick among the buildings and the hook stands the person on a marker of the building or beside its first person, a second person beside the NPC of a site that had one; the sites' list is not read. The original fails the quest when the current town has no site for a person (7.6: its fallback to any building never runs). Ours runs the fallback (any shop-like building, then other towns), and only when no site exists anywhere does the quest fail to start (TEXT.RSC 600, nothing begun): a person with no body would make an unwinnable quest that only its timer ends. A person asked for "anywhere" (0x100) takes any building.
- Saved: the person's home.
- Test: `check_quest.c` (a tavern person homed in the player's town with the building's faction, a -5 person linked to them, a -2 person in another town, both in the town's building 5, 9).

### The quest machine, step 13 (building access)

- The tutorial `_TUTOR__` is left out of the new game on purpose (a design choice); `_BRISIEN` alone starts, and starts the main story.
- **Op 81** (a place's flag 64, a person's 0x4000) and a quest person's building make a building *open to the quest* (`quest_building_open`, 2.7's `quest_find_site_for_building`): `building_try_enter` lets the player in after its own checks (hours of a shop, a guild's own door, a house by day, `EntryBuilding.quest_open`, `entry.c`). **Op 17** grants a building an access level for minutes (`QuestAccess` now has the building's block and record; it needs a place that is a building): `quest_building_access` feeds `EntryBuilding.access`, where 10 and over opens a lockpicker's door (the original's `building_access_level`; its other reader, the trespass check on resting, is not built). The seam asks both at the door (`passage_gate`).
- Test: `check_quest.c` (op 17 by building and for its minutes, op 81's place and person), `check_entry.c` (a shut shop at night lets a quest in).
- **A quest's text codes (2026-11-30).** `quest_expand` says the symbols and the pronouns `%g`, `%g2`, `%g3` in one pass, each pronoun by the sex of the quest person named last before it and kept into the next text (`quest.h`, `PRONOUN_*`; FALL.EXE's `text_macro_gender`); `%qdt` and `%cn` after; then the app's `quest_macros` gives the TEXT.RSC codes their values: the player's, the town and region, the ruler's title, the date, the local god (`politics_region_temple`), the vampire clan, the knightly order, a joke. Codes FALL.EXE's table lacks (`%g2self`, `%g1`, `%nam`) vanish, as there.
- **Where a quest's place is drawn (2026-11-29).** A remote dungeon place takes only a dungeon whose site list in the map has a quest marker of the place's door kind (`QuestWorld.dungeon_has_site`; 776 dungeons have none, the cemeteries), and a kind of dungeon asked for is found by the map table's kind column by location index (`region_table`), falling back to any when the region has none. A remote building place of a type draws among the towns whose service bit for the type is set (`QUEST_SERVICE_BITS`, `quests/internal.h`), the site checked after the draw. A location's index is its outside's: never read a dungeon record by it.
- **A quest's house, ours (2026-11-29).** Most quest files never run op 81 on their building (102 of 120 building places), so a quest that draws a house not open by day left the player at a locked door. A house (type 17 and up) that is a place of a running quest or the home of one of its people, not hidden by the quest, lets the player in at any hour: `quest_building_expected` fills `EntryBuilding.quest_expected`, and `building_try_enter` takes it right after op 81's mark. A shop-like site keeps its hours, and the Thieves Guild's and the Dark Brotherhood's quests (`QUEST_FAMILY_THIEVES`, `QUEST_FAMILY_BROTHERHOOD`: the first letter of the quest's name) keep the original's locked door. Tests: `check_entry.c`, `check_quest.c` (quest site).

### The quest machine, step 14 (global states from dungeon actions)

- RDB action 31 (`link_step`, `run_0006480F.c:338`) sets quest global state `axis`: exactly two exist in the game's blocks, both clickable models (Mantellan Crux's `S0000005.RDB` sets 36, read by `S0000009`, `S0000016` and `S0000988`; Lysandus' Tomb's `S0000140.RDB` sets 43, read by `S0000022`). In `places/doors.c` a dungeon model whose action is 31 is a usable of its own (`OTHER_GLOBAL`, tag the axis, no motion); `activate_set_global` tells the game, which sets the state (`quest_global_set`), kept with the globals in a save. A flat's version (the original also reads a flat's magnitude byte) is not made: no block has one.
- Not host-tested at the door (the two blocks are far dungeons); the state and its save are (`check_quest.c`).

### The quest machine, step 15 (invitations, faces, letters, rewards, Work)

From `daggerfall-decomp/docs/quest-hooks.md`.
- **Invitations** (`invitations`, 5): the counters were kept (`guild_count_crime`) but nothing ever called `guild_invitation`. Each frame, out of doors (`QuestWorld.outdoors`: the streamed world, not a building or a dungeon), a due invitation starts `O0A0AL00` (Thieves, a courier's letter) or `L0A01L00` (Brotherhood, a letter at once), no prompt, faction 0. Their op 4 joins the guild at rank 0 (`guild_join`: faction 42 kind 3, faction 108 kind 0), gives nothing and no reputation (the names, case blind).
- **Faces** (2, `quest_faces_draw` in `apps/gfall/screen/possessions.c`): each face keeps the original's byte (bit 7 woman, bit 6 the region's name bank, bit 4 a child of faction 514, low bits the picture, a random 0..9; the bank regions are 0, 1, 7, 8, 10, 11, 14, 20, 22, 25, 28, 29, 43..56 and 61); saved. Drawn with the world's HUD (so under no menu) at x = 32 n + 8, y = 36 of classic's screen from `FACE{sex}{bank}I0.CIF` (`KIDS00I0.CIF` for a child), colour 0 clear. Op 64 removes the foe's face (the original's removes by a different id and never finds it, 8.4: fixed).
- **Letters** (3.1): a letter (group 9 index 5) holds its QRC message; using it in the pack shows that message with the quest's names filled in (`quest_item_text`, `possessions_set_letter`). The name-only path for a letter whose quest ended is not built: a quest deletes its items when it ends.
- **Reward items** (3.3): op 4 puts each non-gold item arg into the pack (at the player's feet when it is full) and the quest forgets it: the original opens the inventory on a reward box with them and turns them into ordinary items when it closes (what is left behind is lost, 8.6); we never lose one.
- **Marking and Work** (4): a giver is marked per building and day (a person in a building of a type other than 1, 11, 14, 16 up, of a faction of type 2, 12 or 4 outside the guilds' trees; 51% type 4, 26% the others; the original rolls each person from `rand` seeded by the day, ours rolls the building so the Work answer can name it). Clicking a person: the quest events first (28, 71, 1, 78), then a marked person's offer, then talk; the click clears the building's mark for the day, a quest or not. The Work button answers 8078 in a dungeon or when nothing is marked, else 8075..8077 with `%pqn` (a name from the town's naming, not the exact person: we do not enumerate a building's people) and `%pqp` (the building's name) (new macros in `words.c`).
- **Nobles** (6): not built, on purpose. Every R file is `R0C`, so the original's noble pick (`R` plus the region's flag letter) never finds a file (8.9); classic's `R0C` quests come from marked persons of a type 4 faction, which the marking above gives. The regions' event flags (wars, plagues, famines) need the politics simulation, and only a new `RxC` quest set would read them.
- Not yet: the engine's closed-building rule that hides a closed building's people but not a quest's, quest buildings under "Where is" and a quest residence named for its person, the marking in the three castles (Daggerfall, Wayrest, Sentinel dungeons: any NPC may be marked), persons at dungeon markers, the site list.
- Test: `check_quest.c` (the Thieves' invitation out of doors, a reward item and a letter's text); the faces, the Work answer and the click order are the seam's and not host-tested.

### The quest machine, step 16 (persons take over NPCs; the site list)

From section 8 of `quest-places-and-start.md`.
- **What the original does**: a person of a building type (kinds 0 and up) or -6 picks a site of the town's MAPS list (`dungeon_sites` / `exterior_sites` read it: a building's index in the location's own list of kept buildings, flags 0x2000 an interior *people* record, 0x4000 / 0x1000 an interior marker 199.11 / 199.18, low word the object's id); at an NPC site the NPC itself becomes the quest person (flag 128, name changed, faction kept, picture replaced). The faction bits of every site are 0, so kind -1 persons in towns never take an NPC site and use the 199.11 markers. The list is partial (in Daggerfall 69 buildings with candidates have none listed).
- **What we do**: the same takeover without the list. A person of kind 0+ or -6 (without 0x100) is `takeover`: when its building is entered one of the building's own people (picked by the quest's seed, not one already taken) is changed in place by the engine's people hook (`flats` may now be changed: `WorldPeopleHook` takes `Flat *`) to the quest person's picture and tag, standing where the NPC stood; a building with no person gets an added one on a marker, as for the others (kind -1 with 0x100, op 30 placements: markers). The building is any building of the town of the type, not only those the list names.
- **Why not the list**: the exact site needs the town's object numbers replayed (blocks in order; each building's exterior and interior subrecord with markers, people and doors counted; the kept-building roll of the houses; two counters), which `dungeon_sites` plus the document's section 8 allow and which was checked there against four towns. It buys which exact NPC and which buildings, nothing the player could tell apart; the engine's flat order would also have to be matched to the RMB's people records. If a later change wants it, the reader is done and tested (the Hold's two sites, `check_dagger.c`).
- Test: `check_quest.c` (the tavern person is a takeover, the linked and op 30 persons are not). The hook is the seam's and not host-tested.

### The quest machine, step 17 (quest buildings in Where is)

- `quest_building_site` (`quest_find_site_for_building`, `quest-hooks.md` 1.3): a building is a quest building when a running quest has a place that is it (bound, not hidden by op 11) or a person standing in it. The talk window gives every quest building of the town flag 8 (`talk_buildings`); `talk_topics` lists a house with the flag (the original skips houses, but files a quest house under category 13 by `building_category`) in "Where is"; and a residence that is a quest building is named "The *Surname* Residence" (`building_name`, `BuildingName.resident`: the quest person's last name, or one made from the building when it is a place).
- The shop-like quest buildings (type under 17) are listed as before; the original adds the quest's own answer to their topic (3.5 of `quest-machine.md`), not built. The People list of Where is (every quest person not hidden, not the one talked to) is not built either: a quest person is asked after by their building only.
- The closed-building rule (a closed building hides its people but not a quest's) has nothing to do here: nothing in GFALL hides the people of a closed building, so a quest's are never hidden either.
- Test: `check_quest.c` (the building of a quest person is a site named by their surname, another is not; a quest house is listed under category 13, a plain house is not).

### The quest machine, step 18 (persons in dungeons, the castles)

With the entity plan's step 7 (docs/entities.md, Dungeon people):
- **Quest persons in a dungeon**: op 30 on a place that is a dungeon (a location, not a building) homes the person in it (`home_block` -2): `quest_people_in(region, index, -2, -1)` lists them with the point of their quest marker (record 11, the place's own 0xFA0n or one picked by a seed), in the game's frame; the seam's add hook (`quest_dungeon_people`) makes their body in the block that holds the marker, on the floor under it, as an entity to talk to (their quest tag as for a building's). The outside's index is the place's (`quest_outside`).
- **Castle residents**: talking to one reaches the quest machine as any person (their faction and flat). In Daggerfall's, Wayrest's and Sentinel's castles (locations 50027, 50029, 50033) a resident of a type 4 faction (not 407) not under the guilds' trees is marked for the day by a roll (51%) and clicking them offers an R quest by level (`castle_quest`): in a dungeon the original offers nothing else.
- Not yet: a resident's faction 0 is 510 and their picture's face may be missing (FLATS.CFG may not know archive 334 or 346); wildtown.c's town chunks (step 10).
- Test: `check_quest.c` (a person put in a dungeon place has their marker's point).

### Rest encounters and quest foes as kept entities (entity plan step 9)

See docs/entities.md, GFALL's encounters. The saved actor table is replaced by keep rows (schema 17); a rest encounter or quest foe is a pool entity that is written to its row when the place is left or saved and made again from it when the place is opened, then given its mind. `encounter_capture` is the one call before leaving or saving. An older save's actor table is read and ignored: its creatures are not restored (no old-format migration).
Not changed: the dungeons are loaded whole in GFALL (`travel_set_dungeon_streaming(0)`), so the kept rows are filed under the place (made 2), never under a chunk. The quest markers of steps 11 and 18 were first only dunstream's, which answers in a streamed dungeon: GFALL's whole dungeons got none (foes and items near the player, no persons). `world_quest_marker` (`places/world.c`) numbers a whole dungeon's markers in the blocks' order exactly as `dunstream_quest_marker` does (checked on the hold: 0xFA01, 0xFA02), the seam's `quest_marker_at` asks it when no stream is open, and a whole dungeon's add hook stands its people on the floor under the marker (`quest_dungeon_people`, the world's frame).

### Frame costs on the 233 — 2026-11-12

The host is 100 to 150 times faster than the Pentium MMX 233, and its page cache makes a file read look free. A question the game asks every frame or every game minute (about 4.9 real seconds) must not read a file or walk the world's lists: ask once when the place opens, and keep the answer. Where the answer comes from a reader, the reader keeps it (`dungeon_outside`, docs/dungeons.md, The other half; `worldmap_pixel_of`, docs/streaming.md). The game's own frame is `PROF_PLAY` in the profile.
- **No world behind a page that covers the screen.** The inventory, the sheet, a book, a service, an open court and the spellbook on its underlay fill the 320 × 200 with no clear texel (`publish_surface` with cutout 0), so `seam_screen_covers` is 1 and `main.c` draws the frame with no place, as behind a map. The engine's screen frame keeps the sound going (`ambience_idle`). At 640 × 480 the strips above and below the page are black. A cutout page (talk, bank, the message, rest, death) keeps the world. Before, the world behind cost about 10 ms a frame on the 233.
- Measured on the host with the real draw path on a counting card (no file read in a frame of play, no picture sent again while a page stands still).

## Vampirism and lycanthropy (2026-11-14)

Built from the decomp's `docs/curses.md` (DOCUMENTER; section numbers below are its) in `play/character/curse.c`, with its state in `GameState.curse` (schema 18, `CURSE_WIRE_BYTES`).

- **The form is not the race.** The original stores the current form in `race` (8 vampire, 9 werewolf, 10 wereboar). GFALL keeps the chosen race in `CharacterState.race` for good (a dozen tables are indexed by it) and the form in `CurseState.form`: `curse_form()` is the original's `race > 7`, `curse_race()` the number its rules read. The player's race gifts (Argonian water, Khajiit climbing, the elements' modifiers, Nord resistance) and the fighter's race for combat read `curse_race()`.
- **Infection** (2): a damaging blow of a werewolf (9), wereboar (14) or vampire (28, 30) rolls 400 in 32768 (`ailments_strike`, `curse_blow`); refused at level 1 and for form > 7; three days; a second infection overwrites; Cure Disease clears it, and a pending one counts as a disease for the temple. The tick runs at the end of every `state_pass_minutes`, not in prison. The status (`magic_status`) says nothing of a pending infection, as FALL.EXE does (the user's word, 2026-12-04); it names "Vampirism" or "Lycanthropy" once the curse has taken (ours). The dream's video is not played (`curse_dream` only spends the flag).
- **No overlap** (3): the tick clears the time before the curse is tried, so a lycanthrope in human form infected with vampirism loses the infection silently.
- **Vampire** (4, 5): TEXT.RSC 401, 21 days, a random crypt of the region (`CurseWorld.haunt`, `curse_haunt` in the seam: dungeon type 0 through `dungeon_load_at`, then `teleport`), clan by the province's `vampire` faction or 153, +20 to every attribute but Intelligence, +30 to six skills, the class's immunity 0x41 and flags 0x30 (`career_edit`), spells 4, 90, 91 and the clan's (marked by `ObjectInfo.message == CURSE_SPELL_MARK`, the original's `$`), guild memberships suspended (`curse_suspended`, found by no `guild_find_*`). Sunlight and temples take 12 a four-minute step (`enchant_minutes`, class flags 16 and 32: a custom class with those disadvantages now burns too). No rest, and no healing by rest, 960 minutes after the last kill (`curse_hungry`, `last_kill`); no fast travel by day (`maps_open`); a courier comes by night (op 76).
- **Lycanthrope** (6, 7): +40 to Strength, Endurance, Agility and Speed, +30 to seven skills, immunity 64, Shapechange (spell 92, free, cast at once through `ready()`), the moons (days 0 and 28 mod 32 force the beast at every clock call), a change into the beast once in 20 hours, hands emptied, reputation -100 in the five groups, claws (WEAPON11.CIF), no inventory, the guards called every half hour in a beast form, hunger (14 days since an innocent was killed, then the maximum health shrinks, compounding: `health_base` keeps the true maximum, fed by `curse_level_up`; fed again by a killed city guard). A killed townsperson does not feed it yet (the street's murder code has no hook).
- **Cures** (9): quest ops 58 and 59 (`$CUREVAM`, `$CUREWER`), which restore attributes, skills, the saved class (`CurseState.saved_class`), spells and maximum health. They are offered on their schedules (`curse_schedule`: every 84 days 22% or 29%; a vampire's clan quests P0A/P0B every 266 days). A cure in beast form gives the reputation back (the original forgets, 12.2).
- **Console**: `curse vampire|werewolf|wereboar` infects, `curse now` lets the three days pass, `curse shape`, `curse cure`; `curse` alone shows the state. Tests: `tests/check_curse.c`.
- **Fixed on the way:** `enchant_minutes` kept a stale stamp when a load put the clock back, so no step ran until it caught up.
- **Also built:** the portrait of the bar (VAMP00I0.CIF's frame by sex and race, WERE01I0.IMG or WERE00I0.IMG for a beast: `selected_hud_face`) and a beast's paperdoll (WOLF00I0.IMG, BOAR00I0.IMG, nothing worn: `paint_doll`); the growl (clip 10090, 50 in 32768 each 1/18 s) and the towns emptied of new people while a beast (`curse_frame`, the engine's `entity_set_population`); a weapon below silver does not hurt a vampire or a beast (`curse_min_metal`, `monster_strike`); Hircine's ring (a worn item whose first enchantment is type 26, parameter 3: no moons, no hunger, no wait); Shapechange from an item (`magic_cast_item`); a killed townsperson or city guard feeds a lycanthrope (`guild_count_crime`, crime 6).
- **Built since** (checked 2026-12-04): standing on the quest marker nearest the crypt's start on arrival (`travel_go_into_dungeon`'s `at_marker`), and the infection's dream movies on resting (`rest_set_dream`, ANIM0002 and ANIM0004). **Not FALL.EXE's**, so not to build: the player's race picking a creature's hit effect (docs/curses.md 11 and 12.9 say so, but `damage_resolve_attack` calls `damage_monster_hit_effects` only for a creature's unarmed blow, qkey.c 320..354; docs/gaps-to-fix.md 4, for DOCUMENTER). The crypt is chosen from the region's lists read once (`exterior_numbers`, `exterior_table`, `dungeon_ref_kind`), not by loading every dungeon of the region.

### Creature teams and marker pacification

FALL.EXE uses team 0 for the player and allied summons and team 1 for
marker creatures, quest enemies and the watch. GFALL stores the team on the
combat actor. Creature targets score 20 for clear sight, up to 30 for distance,
and 5 for an unengaged target, following `ai_pick_target` in the decompilation's
`src/lifted/equip.c`. GFALL uses the active combat radius and its own 3D distance
and wall test. It refreshes targets on staggered timers and replaces an invalid
target on the next think. The common case with only hostile creatures skips
the creature-to-creature scan. Friendly melee and aimed projectiles skip their
own team. Area spells still affect creatures inside the blast. A creature kill
does not count as the player's kill.

`dungeon_loaded_marker` runs when a file-placed creature first becomes live.
The marker's stable place and object key seed a single 1–200 roll. The chance
starts at 10 with the weapon put away or −25 with it ready, plus Personality / 5.
Class creatures add Etiquette / 10. Other creatures add their language skill and
the active Comprehend Languages chance. A listed language gains one use per
roll. `tools/gfall-data.py` extracts the 43 language entries from the matching
FALL.EXE. Direct summons, guards and random rest encounters use their own spawn
paths and do not roll. Quest opcode 68 can pacify or release a scripted foe and
its copies. Calm and marker pacification both end on a damaging hit.

Team and marker-roll state use spare bits in the existing creature keep row.
The quest save records the scripted pacification bit in the foe placement word.
Older rows default to hostile and preserve saved pacification for already
placed creatures. Targets are selected again after load. Sanguine Rose and
Skull of Corruption use the ally team. Dungeon summons use the kept encounter
pool. Summons elsewhere share the place's transient entity pool. Summoning
requires room, valid floor and available creature art. The Skull currently
copies non-class creatures and uses preloaded art in whole places.

`check_combat.c` covers a one-time Impish roll, persistence, removal on damage,
opposing target selection, melee damage between creatures and team restoration.
Target-hardware cost remains unmeasured.

### Random encounters while walking or resting

`encounter_tick` in the FALL.EXE decompilation's `src/lifted/mplace.c`
checks game-minute multiples of 12. GFALL calls it from ordinary walking
time and the rest controller. Loitering, fast travel, ocean pixels and ordinary
building interiors skip the rolls. Dungeon checks run during rest only.
A successful rest spawn wakes the player after that hour's recovery.

Outdoor wilderness rolls are 1 in 36 by day and 1 in 24 before 06:00 or
after 18:00. Outdoor settlements use the nighttime roll inside the location's
bounds and have no daytime roll. The climate selects the shipped encounter
table. A successful wilderness roll looks for clear ground near the point
1,024 units ahead. Settlement and dungeon rolls look for a hidden position
384–768 units from the player. A roll with no safe floor makes no creature.

Outdoor encounters use a roster of eight transient actors. They pass through
ordinary combat and leave their loot on the ground. After the player gets
3,072 units away, an actor releases its combat slot and references to its
streamed textures. Dungeon encounters retain their world rows and unlooted
corpses through saves. Once the dungeon pool is full, a searched and emptied
generated corpse can give up its slot for a new encounter. Quest foes and
unsearched corpses retain their slots. Buildings use their existing rest and
trespass rules.

Host scenarios cover dungeon rest scheduling and save restoration, outdoor
suppression rules, nighttime hidden placement, wilderness placement ahead of
the player and reuse of released actor and texture references. Spawn-time art
decoding and the outdoor roster still need a performance check on the 233.

The bow's crosshair (2026-11-26, ours): while a bow is ready (`hud_weapon_ready` and `weapon_hold_to_draw`) and no map or full screen covers the view, a plain plus stands at the view's centre (`crosshair` in `apps/gfall/main.c`), in the feed's yellow over a one pixel brown shadow. It is an 11 x 11 cutout picture (`pic_load`, an arm of 4 pixels, one thick), drawn at twice its size from 640 wide; it was a font glyph until 2026-11-27, and the serif face's plus looked wrong. The player's arrow flies to that point (`launch_arrow`), so it lands on the cross at the distance of the first wall or its range. `crosshair=off` in `gfall\settings.cfg` (`CONFIG_FLAG_NO_CROSSHAIR`) hides it; on by default.

## The logbook (2026-11-26)

FALL.EXE's logbook (`logbook_open`, `logbook_update`, `logbook_draw`, from DOCUMENTER's notes) is built as it is: `LGBK00I0.IMG` is the whole screen (`VIEW_LOGBOOK`, `possessions/logbook.c`; painted by `paint_logbook`, `apps/gfall/screen/possessions.c`). The Log button of the sheet and the Logbook key (L) open it on the running quests' entries, the Notebook key (N) on the notes page. The entries are the quests' logged messages in slot order (the order the quests first logged, freed slots reused), each expanded with its quest's names, its place (%cn) and its minute (%qdt) (`logbook_entry`, `logbook_entries`, journal.c), drawn in font 4 from x 30, y 25 to y 160, wrapped to 240 pixels, the default colour 146, a blank line after each. The controls are four strict rectangles: the arrows (181,188)-(193,195) and (209,188)-(222,195) move the first entry shown by ONE entry (sound 205), the dialog button (33,187)-(99,195) flips between the quests and the notes (sound 237), the right button (278,187)-(307,195) and Escape leave the notes for the quests and then close. No key pages it, nothing is typed or deleted, as the original; the mouse wheel moves the first entry as the arrows do (ours, `docs/game-additions.md` entry 81). The notes page is what the talk window's Copy to logbook button copied: the person's LAST answer only (never the question; nothing before an answer is said), each press appends again with no sound (`notes_copy`, notes.c): wrapped at 240 pixels, each line an entry, then a one-space entry. The file is `gfall\COPYFILE.DAT` beside the program, one for every character and save (the original's `ARENA2\COPYFILE.DAT`: ours never writes into ARENA2); a file over 32768 bytes before an append loses whole lines from its front, at most 35000 bytes are read. Quest entries are not kept once the quest has ended (FALL.EXE has no finished-quests list; Daggerfall Unity has Finished and Notebook views and typed notes per character: not built here). With no file the notes page is empty (the original shows the quests rebuilt: a quirk not kept). Tests: `check_notes` (`check_quest.c`). VM check row 117.

## Where is, People (2026-11-26)

The People tab of the talk window's Where is lists the running quests' people (`talk_add_quest_topics(5)`, talk.c 986..1090; DOCUMENTER): in quest order, then the QBN's order, no sort and no distance, those standing in a building of the town the player is in (`QuestPerson.homed`), not hidden (the topic flag 0x8000) and not the person being talked to (`quest_where_count`, `quest_where_person`, journal.c). Choosing one asks as a building is asked (TEXT 7225 + tone for the question) and the answer names the building they stand in with a compass direction or a mark on the town map (`talk_hint`: 7332 or 7333), never the person's own words: a quest's own words are in Tell me about. A person who stands in no building gets the regional "no idea" (TEXT 11): the original asked for a regional place for them, which means nothing. The original wrote these rows over the town's own list (a quest person's building could then be named in a wrong category after the People tab was opened); ours is a list of its own. THINGS is empty in Where is, as the original's and Daggerfall Unity's. A quest Place in a shop or temple adds no row (the original appended a ghost row from scratch memory). Not built: the quests' houses in the Places list (the places whose building is a house, type 1 or 17 and up, in the matching category by distance), the knows roll's per-NPC fixed seed (ours is the talk window's own). Tests: `check_talkwin.c`. VM check row 119.

## The bank's turning ship (2026-11-27)

The Buy Ship list is the original's screen now (bank_draw_ship_list, bank_draw_preview, bank.c; DOCUMENTER): `BANK01I0.IMG` (225 x 129 at 48,15) over `BANK00I0`, the two prices at x 52 and seven pixels a row from y 38, the row under the pointer outlined, and in a window at the right the ship of that row turning: ARCH3D 41506 (the small ship) and 41511 (the large; the original also loads 41508 and never shows it). The window is the classic rectangle 165..267 x 27..117; the eye is 100 up and 1500 back looking along +z (ours 2300 for the large ship, which overflows the window end-on at 1500: Daggerfall Unity sets the distance by ship, the original has '-' and '=' keys, not built); flat light, no fog; the yaw comes from the BIOS clock, 2048 units in 128 ticks of 18.2065 a second (7.03 s a turn), a step set from the clock (`apps/gfall/screen/ship.c`, `gfx_model_view`: the engine draws a model into a screen rectangle, `docs/pictures.md`, A model in a screen). The ship's pictures are loaded as pics of the game's own room (a square each, freed when the list goes). A click on a row buys that ship as before; Escape none. VM check row 120.

The logbook's finished list (2026-11-27, ours; FALL.EXE has none, Daggerfall Unity has a Finished view): when a quest ends, what its log said, each message expanded as it was written (its names, place and date), is kept as one entry (`logbook_finish`, journal.c; `FINISHED_MOST` 24, the oldest goes; a quest that logged nothing leaves none), saved at the end of the quests' bytes (`persist.c`; an older save's bytes end before it and load without one). The logbook's dialog button cycles the quests, the finished quests and the notes (`LOGBOOK_QUESTS`, `LOGBOOK_FINISHED`, `LOGBOOK_NOTES`); the right button and Escape go back to the quests, then close. VM check row 129.

## Region events, the clock (2026-11-30)

The user's design (`docs/game-events.md`, slice 2a): war, plague, famine, witch burnings, a crime wave and a persecuted temple last days. `play/people/events.c` (the clock, the roll, the console; what the towns show, the mood, the props' counts, shut shops, the Plague and the crime wave's night, is `eventstown.c`, sharing `events_internal.h`) keeps each region's six (`EventsState`, saved from schema 29, `EVENTS_WIRE_BYTES`), behind `region_events` (`CONFIG_FLAG_NO_REGION_EVENTS`, on by default).

- **The day** (`events_day`, from `politics_minute` at each day's minute): a running event takes a day off and at 0 moves on through `region_flag_set` (the plague and the famine through their three flags, their whole length 5..30 cut in quarters; a war declared, ongoing, then `politics_battle`: a rout is won and lost, else a truce); one that ends drops its rumours (`politics_news_drop`) and rests `EVENTS_REST_DAYS`. A flag with no length (FALL.EXE's twelve rounds at a new game, a game played with the switch off) is given one; a record whose flag went quietly ends.
- **The month** (`EVENTS_ROLL_DAYS`): part D's rolls for each region with a ruler, with `EVENTS_GATE` (plague, famine), `EVENTS_TROUBLE_BONUS` (the rest) and the chains (`events_chance`); bordering rulers already enemies start a war 1 in `EVENTS_WAR_ONE_IN`. Tuned on the host to the user's 1 town in 10: `check_events` plays 30 years with the rounds among them and prints the share (99 in 1000 region-days at gate 15, bonus 4, war 1 in 8).
- **Under the switch** `politics_round` skips part D and the war steps B 1 and B 5, makes B 6's war through `events_war_declared`, and its purge keeps an event's rumour while its flags are set. `politics_start`'s rounds stay FALL.EXE's. Off, nothing of this runs (`check_standing`'s politics run with it off, unchanged).
- **Draws**: the events' own (`EventsState.draw` through `draw_private`, the helper the noises and `words_any` now share); where a politics call draws from the game's stream (a countdown, a battle, a rumour's words) the stream is lent a seed and given back, so the events never move what a blow or a quest draws.
- **Console**: `event <war|plague|famine|witches|crime|temple> [days]`, `event clear`, `events`.
- **The street's mood (2b)**: `events_town_mood` gives each running event's row of `MOOD_*` (7.2: war declared 40 armed, ongoing the user's 80, lost 60 people and 40 armed, all half the watch and in plate; won 125 people, festive; plague 70/40/70, famine 60), combined as 7.1 says, and the persecuted temple's faction. The app installs it (`wild_set_mood` in `apps/gfall/world/hooks.c`) and tells the street when the player's region changed (`events_set_changed`, `wild_mood_changed`). `places/people.c` applies it (`docs/entities.md`, A town's mood).
- **The props (2c)**: `events_town_mood` gives `TownMood.props`, how many of each `PROPS_*` set the events' stages show (7.3's counts, `g_props` in `events.c`), and the props' seed from the town and the events' start days; `places/props.c` places them in each block's chunk (`docs/streaming.md`, `STEP_FLATS`). The square's sets stand only in the town's middle block, the temple's only in the block whose building record is the persecuted temple (a town without it shows none: knowing it would read every block in a chunk step). A cage hangs where a vertical ray up the gate's middle meets a face over `PROPS_CAGE_CLEAR` (128): unverified, a VM check. Tested in `check_streetlife.c` `street_props_check`.
- **The rules (2d)**: while a plague is ongoing, 1 shop in `EVENTS_SHUT_ONE_IN` (3) is shut all day, by its key and the plague's start (`events_building_shut`, asked inside `building_open`, so the door says what it says out of hours); each game hour outdoors in a town of a plague region, `EVENTS_PLAGUE_CATCH` (2) in 100 for the Plague (`events_hour` from `politics_minute`, resisted, never at level 1, not while the player has it: `ailments_has`; only while the world runs, `GAME_WORLD`, so not through a journey's or a rest's hours); a crime wave's night in a settlement draws a Thief, a Burglar or a Rogue (`CLASS_*` in `tables.h`) at `ENC_CRIME_TIMES` the night's chance (`encounter.c`); at war the street's gang (`apps/gfall/people/street.c`, `docs/entities.md` Class folk). An assault is noted only when the player is not already wanted: a struck guard does not lower a murder's charge. The thieves' pictures are read when one comes, as any outdoor encounter's (`hold_streamed_foe_art`), not at the arrival yet.
- **The suites** play FALL.EXE's politics: `check_game.c` turns `region_events` off after each reset of the settings (`events_off`), and the events' own checks turn it on and back (`check_events`, `street_plague_check`); the street's mood, props and gang are checked through a test hook (`wild_set_mood`). The new street checks keep the game's stream as it was when they leave (`seed_stream_begin`/`end`).
- **The words (2e)**: on arrival in a town of a region with an event, the board's lines of its events (`politics_events_board`) are said as a notice after the holiday's, once a visit, whether by a passage, a journey or on foot from the wilds (`announce_events`, `apps/gfall/world/world.c`, from the place's opening and each world frame). The town is the one of the map pixel underfoot: `where.located` only means a place with map numbers, and `where.index` keeps the last town out in the wilds. A visit ends out of a town and at a session's start. A crime wave's thieves are held there each time the street opens: every pose of both archives of the Thief, the Burglar and the Rogue (`hold_streamed_foe_art`, `encounter_crime_kind`), read under the arrival and let go when the place closes, so the first that comes reads nothing. "Any news" says the general gossip (1450..1456) fresh for the player's region: always with no faction news, else 1 time in `EVENTS_GOSSIP_ONE_IN` (4); the round's written gossip is not told; `%reg` the province, `%lt1` "The" and the region's simulated title, a variant with `%n` passed over (`words_say_plain`). A crime wave's own news (1410) is faction news, not a board line, so it has no arrival notice.
- **The song (ambience A1, `docs/game-events-ambience.md` 4)**: `events_town_ambience` gives a region's song, the first running of plague (`EVENT_SONG_PLAGUE`), famine or a war declared or ongoing (`EVENT_SONG_TENSE`) and witches (`EVENT_SONG_WITCHES`); a war won or lost, a crime wave and a persecution none. The app (`gfall_event_mood_step`, `apps/gfall/world/eventmood.c`, from `seam_world_step` after `travel_capture`) follows the town of the map pixel underfoot, as `announce_events` does, sets `sounds_set_event_song` on a change and asks the engine for the song again (`ambience_song_again`); `pick_song` plays it on a fair day in a town (`docs/sound.md`). Tests: `check_events` (the songs by weather and night, a dungeon untouched, the order), `street_arrival_check` (set, cleared with the plague, in the wilds and with the switch off, back on walking in).
- **The noises (ambience A2, `docs/game-events-ambience.md` 7)**: `TownAmbience` also says which events run for the noises (`plague`, `famine`, `war` declared or ongoing, `war_won`, `witches`), and `NoisePlace.town` takes it outdoors in the town (`noises_place`); the six `NOISE_EVENT_*` kinds follow it (`docs/sound.md`). `events_town_underfoot` is the one rule for "outdoors in the town underfoot" that the arrival's words, the Plague caught, the song and the noises share. Tests: `check_noise_rules` in `check_world.c` (each kind by its events, the clips in DAGGER.SND, the volumes), `check_events` (a war won's fanfare, a war lost none, the switch off), `street_arrival_check` (the bells in the streets, none in the wilds).
- **The tint and the fog (ambience A4, `docs/game-events-ambience.md` 5, 6)**: `TownAmbience` gains the tint (`TOWN_TINT_PLAGUE` else `TOWN_TINT_WAR`, half at a plague's beginning and ending and a war declared, full at a plague's worst and a war ongoing, `TINT_STAGE_*`) and the fog while witches burn; `events_town_tint` turns it into the engine's `DaylightTint` (the land 1 - s (1 - colour) day and night, the day's sky at `TINT_SKY_SHARE` of s, the night's sky and fog the night colour, `TINT_PLAGUE`, `TINT_WAR` and their `_NIGHT`; the pyre smoke `FOG_PYRE_DAY`/`_NIGHT` as the fog's own colour, the land keeping the plague's or war's tint under it). `apps/gfall/world/eventmood.c` hands each on only when it changes: the tint eased over `TINT_EASE_SECONDS` (3 real seconds) at the town's edge and doors, over `TINT_STAGE_MINUTES` (60 game minutes) for a stage in the same town; the fog forced (`weather_force(WEATHER_FOG)`) and the weather held before given back after; `sounds_set_event_fog` so the event's own fog gives the event's song (the plague's over witches too). Tests: `check_events` (`check_tints`: each stage's strength, one tint at a time, the layers' arithmetic, the smoke), `street_tint_check` (the tint and the fog in the streets, none in the wilds, the console's weather given back, the burning's end, the switch off; it puts back the events, the politics, the factions' power and the weather it moved, which the quest sweep after it reads).

## Talk in the street (2026-11-30)

The user's design (`docs/game-street-talk.md`, slices 3a, 3b): two walkers stop, turn to each other and talk; the player reads the lines over their sprites.

- **The stance** is `places/people.c`'s `TALK` state (`docs/entities.md`, Talking to each other).
- **The talk** is `play/people/chatter.c`, plain C: the steps (hail, greeting back, asking, telling, reacting, perhaps the second exchange, the last teller's closing line from 7220's ending variants, the parting) and their times (`TALK_LINE_*`, `TALK_GAP`, `TALK_PART`); manners and friendships from the people's numbers (`chatter_manner`, `chatter_friends`); the rests (`TALK_REST`), the last `TALK_PAIRS_KEPT` pairs noted, the roll (`TALK_CHANCE`); the topics by weight (`TOPIC_WEIGHT_*`: the factions' news through `politics_street_news`, never a new ruler, 1406 now kind `NEWS_RULER_GOSSIP`; the quests' through `quest_news_drawn`; the gossip 1450..1456; the modifiers' extras), renormalised over those that have something, 1457 with none. Its records are held for the process (`chatter_load`, `mem_keep`, 22 records); it fills its five macros itself (`%n` the listener's first name between friends else the speaker's manner's address word, or a third name in gossip by `name_seeded`; `%pcf` the listener's first name; `%1com` the asker's acknowledgement; `%reg`; `%lt1` from `politics_ruler_subject`), so a running talk reads no file (`textrsc_reads` counts) and draws only from its own stream (`draw_private`). The modifiers (`ChatterMods`) are neutral.
- **The app** is `apps/gfall/people/overheard.c`: opened with the street (`gfall_overheard_open`), stepped each world frame (`gfall_overheard_step`: the talks stepped, broken ones ended, done ones let walk, a pair looked for every `TALK_TICK` through `people_pair` and `chatter_pair_ok`, the speakers' sight rays `TALK_SIGHT_HZ` a second), drawn after the 3D frame (`gfall_overheard_draw` from `main.c`'s `extra`, not under a menu, the map, a screen, the console, a pause or a death): each page at the speaker's sprite centre, wrapped to a quarter of the view (`pages_of`), `TALK_PAGE_LINES` rows, `ui_string_shadow` in the feed's colours (`FEED_INK` now in `screen/screen.h`), faded from `READ_FULL` (384) to `READ_FAR` (640). Using a talker ends its talk first (`gfall_overheard_used` in `gfall_person_used`).
- **Host**: `tests/host_card.c` stands in for the engine's text (8-pixel glyphs, nothing drawn). Tests: `tests/check_chatter.c` (the steps, the words over 200 talks, the macros, new rulers never told, manners, rests, pairs, the modifiers, the cap, no file read), `check_streetlife.c` `street_talk_check` (the street's side and the app's).
- **The setting (3c)**: `street_talks` in the settings file (`Config.street_talks`, 0 off to `TALKS_MOST_CAP` 4, `TALKS_DEFAULT` 2; a file's number past the cap is held to it; `config_apply` gives it to `chatter_set_most`). The console: `talk` stands the two walkers nearest the view to talk at once (`overheard.c`), `talk most [n]` sets `street_talks` for the session or says it. Its comment line is short: the settings parser reads lines of at most 128 characters.
- **During events (slice 4, `docs/game-street-talk-events.md`)**: `play/people/talkevents.c` works out the town's `ChatterMods` (the factors multiply, `TALK_FACTOR_*`: a war won 150 and one more talk, a war lost, a famine and a plague's edges 75, a plague at its worst 50; the topics join at `TALK_EVENT_WEIGHT` 50: 1479's second variant naming both sides of a war (`events_war_other`), 1408 the winner first, 1478's second, 1477's third, 1450, 1410's two, 1476's first naming the temple; each notice's "--" signature cut and its breaks made spaces by `chatter_say_words`). A killing the town saw (`street_kill`, a folk's murder in `street_died`) is remembered `TALK_CRIME_HOURS` (72) in the last `TALK_CRIMES_KEPT` (8) towns and talked of at `TALK_CRIME_WEIGHT` 60 with the victim's name (1410's second); not saved (`talkevents_reset` in `gfall_people_session`). Holidays change nothing. `overheard.c` asks again only when the town, the day, the killings, the switch or the towns' mood serial moved (`mods_follow`: an event begun or ended in the player's region, the console's too, moves it, and so does the switch through `config_apply`); the street re-reads its town's mood whenever a place opens (`people_begin`), so a load or a building left never keeps another game's; while the watch hunts (`guards_present` and `law_wanted`) a pair either of whom sees the player is not started (one pair a tick looked at), a talker who comes to see the player ends the talk (4 checks a second), and a guard's talk ends when the hunt starts. `politics_ruler_faction_name`, `politics_ruler_name` and `politics_persecuted_name` give the notices' names. Tests: `tests/check_talkevents.c`, `check_streetlife.c` (the hunt).

## Additions of our own (2026-12-03)

The user chose sixteen of `docs/game-additions.md`'s ideas to build; each entry there says how it was built. What the game layer keeps for them:

- **The switch.** `additions` in the settings file (`CONFIG_FLAG_NO_ADDITIONS`, `additions_on`, on by default): off, the additions that change a rule are FALL.EXE's again: a bandage has no use, a corpse holds no part of its own, a graveyard rolls as the wilds do, an eclipse does not keep the sun off a vampire. The looks and sounds (the moonlight, the tints, the bells, the howls, the mist, the street's shelter and its crowd at the pyre) need none. A settings line is at most 127 characters (`config_parse`), and the file's text at most `CONFIG_TEXT_MOST`.
- **The outdoors** (`play/outdoors.c`, `play/moonsky.c`, `apps/gfall/world/eventmood.c`): one tint composed from a town's events, the haunted nights, the desert's sand, an eclipse and the moonlight, and one forced fog for the witches or the morning mist (`docs/daylight.md`, `docs/weather.md`).
- **Bandages** (42): `possessions_use` on the curio bandage (`CURIO_BANDAGE`) heals `bandage_heal` (`play/character/vitals.h`: 5 and a fifth of Medical), counts a use of Medical, and spends it; at full health it is kept.
- **The hunter's share** (58): `foe_share` and `foe_share_to` (`play/combat/foegear.c`) put a creature's own part in its corpse a quarter of the time, rolled from the corpse's seed salted (`HUNTER_SHARE_SALT`), so it is the same however often the place is entered. The corpse's container is made when it is first opened, as before; `loot_set_made` (`play/items/inventory.h`) tells the combat module then, and it puts the share in for the dead creature of those keys (`dg_share_made`). It is told of every container made afresh, a loot table or none: nine of the share's kinds have no loot (a rat, a spider, a bear), and until 2026-12-04 their corpses never had their part; a quest's creature, whose corpse is made as it dies, has it put in once (`docs/fixed-bugs.md`). A container already made for the creature's gear (an orc, a class enemy) has it put in at the death. A creature slain under the open sky has no keys and no corpse: `street_died` (`apps/gfall/people/street.c`) rolls the share into the ground pile its things go to, from the pile's keys, making the pile for a kind with a part and no loot table and letting it go again when the roll is lost (tested in `check_world.c`, `check_open_sky_share`).
- **Graveyards by night** (41): `EncounterOutdoors.graveyard` (the app's `hold_outdoor_graveyard`) says the camera is on a graveyard's pixel; at night, under the switch, with no running quest bound there (`quest_location_in_use`), the roll is three times the night's and draws the crypt's undead (`ENC_TABLE_GRAVEYARD`), placed unseen round the player as a settlement's are; inside the graveyard's own blocks too, where the site says settlement (until 2026-12-04 the roll asked for none there, and the stones had the settlement's night instead).
- **The console's `wait`** (`play/cheats.c`, `docs/console.md`) passes the game's time to an hour or a day of the year, for the playtest of the mornings, the haunted nights and the eclipses.

