# Daylight

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

Outdoor places have a clock and a calendar, a sky, light by the hour (the sun by day, the moon by night, street lamps and lit windows after dark), and the season's pictures. Read this before editing `src/engine/scene/clock.c`, `daylight.c`, `src/engine/gfx/sky.c`, the sky pass (`drawsky.c`), the window pass (`drawmodel.c`) or the outdoor lighting in `draw.c` and `drawmodel.c`, `glide_sky` or `glide_glow` in `glidedraw.c`, `MIP_GLASS` in `mip.c` or `texture_smooth`, `src/game/dagger/formats/skyfile.c`, `swaps.c`, or the lamps in `worldlights.c` and the windows in `worldpics.c`. Dungeon lights are `docs/lighting.md`.

## The clock

`clock.c` keeps minutes since midnight, 0 to 1440, and starts at noon. `draw_frame` advances it by each frame's real time, from the performance counter, times `timescale` game seconds a real second: 12 by default, Daggerfall's. A frame that spans the console panel is not counted, and neither is one over a second (a load, a stall), so the clock stops while the console is open and the sky never jumps. `timescale 0` stops it. `time 21:30` sets it.

A game that keeps its own time (GFALL counts minutes in its state) calls `clock_set_driven(1)` and moves the clock itself with `clock_set_day` and `clock_set_minute`. The frame then moves nothing: `clock_advance` returns the game minutes the clock was moved since the frame before, whatever the frame's seconds, so the weather follows the game's time (a rest or a journey lands as one jump; a clock set back, an earlier save, as nothing). The scale stays the engine's number: `timescale` sets it, and the game reads it with `clock_scale` to pace its own minutes, so the console speeds up the game's time and not only the sky's. Saying driven again while driven changes nothing, so a game may say it with every pass of its minutes.

Indoors nothing is drawn by the clock; the weather still follows it, unseen (`docs/weather.md`).

## The calendar and the seasons

The clock also keeps the date. The engine counts days; the months, the week and the start are a `Calendar` a game installs whole (`clock_set_calendar`), up to 16 months of 1 to 400 days, each with its name and one of the engine's four seasons, a week of up to 10 named days, an era for display and a start date. Installing one puts the clock on its start date and keeps the time of day, so a game installs its calendar at start and a save's day goes in after it (`clock_set_day`). A calendar that breaks a limit is refused whole and nothing changes; a null one puts the default back.

The default, until a game installs its own, is Tamriel's as Daggerfall keeps it (Daggerfall Unity's `DaggerfallDateTime`): 12 months of 30 days, a year of 360, a week of 7 days that starts again on Sundas each month (`week_restarts`; 0 lets the week run on across months), era 3E, starting on the 1st of Midyear, 3E 405, Daggerfall Unity's start. `clock_calendar_default` gives it exactly, for a game to check its own data against. Running past midnight turns the day; setting the hour (`time`) never moves the date. `clock_day` is the date as one number, days since the 1st of the first month, year 0; `clock_day_of` and `clock_date_of` convert without the clock. Nothing else in the engine reads the year's length: there are no moon phases or sky by day of year yet, and any that come follow `clock_year_days()`, not 360.

The season is the month's, on whole months: in Tamriel's, as Daggerfall Unity has it, winter Evening Star, Morning Star and Sun's Dawn; spring First Seed to Second Seed; summer Midyear to Last Seed; fall Hearthfire to Sun's Dusk. `clock_set_season` goes to the first day of the year's first month of that season (winter is Morning Star), and does nothing when no month has it. `CLOCK_FALL`..`CLOCK_WINTER` are in Daggerfall's order, the one the sky files and the weather odds use.

A town is drawn in the season of the day it loads (`World.season`):

- **Its pictures.** A model names its pictures in whatever climate it was drawn in, so before this a town showed a mix: Daggerfall, a woodland city, drew walls from the desert, mountain and woodland sets side by side. `swaps.c` is Daggerfall Unity's `ClimateSwaps`, rule for rule: the set is the archive's last two digits, the place's climate family replaces the hundreds, and in winter an outside set that has a snowy one takes it (+1: Castle 9 to 10, Farm 26 to 27, the ground 302 to 303). Inside sets (a house's) take the family and never snow; doors take the family; the desert never snows; the sets Daggerfall Unity knows to have no snowy picture keep theirs; a swapped archive without the face's record keeps the original. Daggerfall now draws 216 pictures where it drew 235, all woodland, and in winter 318 walls, 370 roofs and 303 ground. Dungeons keep their own table (`docs/dungeons.md`).
- **Its sky** (`skyfile_open`) and **its weather odds** (`forecast_set`), by the season, as before by the climate.

A season that turns while a town is shown (a `date`, a `season`, or a fast `timescale`) does not change its pictures under it: they are on the card. LEVELFALL builds the town again where the camera stands, under its "Loading..." frame (`docs/viewers.md`). Nature (the trees of a block's ground, archives 500 and up) has winter pictures too; the ground's scenery is not drawn yet.

## Windows

Exterior window glass is palette index 255 (`MIP_GLASS`), black in `ART_PAL.COL`, as index 0 is. Which pictures are windows is Daggerfall Unity's `IsExteriorWindow` (`swap_window`): record 3 of the general sets, the gables 75 to 77, records 0 and 2 of the city specials 79 and 80, record 0 of 82 and 83, and a few named ones. 98 of the 308 such pictures have glass. The gables in many climates have none. The pass runs outdoors.

197 other pictures use index 255 as black. At load they give it up: an opaque picture with no window glass has its 255s turned to index 0, the same black (`texture_no_glass`; `worldpics.c`'s `wld_mark_glass` for a town loaded whole, `wres.c` for the stream's walls). So on the card index 255 is only glass.

- **By day** the glass is a muted blue-grey (52, 69, 82), the level palette's own entry 255 (`glide_glass`, set each frame from `draw_frame`, sent to the card only when it changes). The walls' own pass shows it, shaded and fogged with its wall, and no pass of its own is drawn. It fades as the lamps come on, and is black indoors and in any place with no glass.
- **After dark** (the lamps past `WINDOW_LAMPS_ON`, 0.02) `draw_windows` (`drawmodel.c`) redraws the visible window faces after the walls and the lamp decals, through a palette with colour only at entry 255 (`glide_glow`). The depth test passes on equal, and the pass adds Daggerfall Unity's warm window colour (204, 146, 45) times the lamps, at full strength however dark the night has made the wall. Each model's glass fades from the fog's start to its end by hand, since the fog does not touch an added pass. Meshes without window pictures skip the pass by their slot keys. The pass downloads and restores the palette once a frame with visible windows.
- **Why by the palette.** From 2026-11-28 the blue-grey was added by the same pass all day, so every frame of daylight re-sent every visible window face and filled its pixels again, blended: in Daggerfall's middle 1,578 of 16,168 faces are window pictures, on 225 models. The palette entry costs one download at dusk and none by day.
- **Test.** `check_dagger.c`: in the farm (both seasons) and in Daggerfall's stream, no opaque picture without glass keeps index 255, and the windows keep theirs (`glass_index_count`).

Filtering would lose the glass: a smaller level, or a wall stretched smoothly to a power of two, maps each colour back to the nearest palette entry, and black comes back as 0. So the mips carry how much of each texel is glass in the alpha byte an 8-bit picture does not use, and a texel at least half glass is 255 (`mip.c`); `texture_smooth` keeps 255 where at least half the bilinear weight was. The nearest search never answers 255, so no other picture gains glass.

## Axes

+x is east, +y up, +z north. Yaw 0 looks north and grows to the east. The sun and the sky pictures are placed by these, so a change to the world's axes moves the sunrise.

## The sky

### The files

`SKY00.DAT` to `SKY31.DAT`, each 7758080 bytes:

| Offset | Size | What |
|---|---|---|
| 0 | 32 × 776 | Palettes, one per frame: 8 bytes of header, then 256 entries of 8-bit RGB. Entry 0 is not a key colour (frame 20 of `SKY18` has it dark blue). |
| 24832 | 32 × 16384 | Colour maps. Not read. |
| 549120 | 64 × 112640 | Pictures, 512 × 220, one byte a pixel, row 0 the top. Pictures 0..31 are record 0, frames 0..31; 32..63 are record 1. |

Record 1 is the half from north through east to south, record 0 the half from south through west to north. Frame 0 is dawn and frame 31 noon. The afternoon runs the same frames back with the halves swapped, so the glow that was east in the morning is west at dusk. That is how Daggerfall Unity reads them (`SkyFile.cs`, `DaggerfallSky.cs`), and the files agree: frame 8 of `SKY18` has its sun at column 250 of 1024, due east.

The file is the climate's sky base plus the season, from Daggerfall Unity's climate table:

| Climate | Base |
|---|---|
| Mountain (226) | 0 |
| Desert (224, 225) | 8 |
| Mountain woods, woodlands, haunted woodlands (230..232), and anything else | 16 |
| Ocean, rainforest, swamp, subtropical (223, 227..229) | 24 |

Season: fall 0, spring 1, summer 2, winter 3. The woodland four show it: `SKY19` is an overcast grey, `SKY18` a blue sky with cloud. Places load summer (`SEASON_SUMMER` in `world.c`); nothing changes the season yet.

From 06:00 to 18:00 the frame follows the hour on a curve: fast from six to eight, slow around noon, fast from four to six. Hours after dawn against frame: 0→0, 1→12, 2→20, 4→28, 6→32, 8→36, 10→44, 11→52, 12→64. Frames 32..63 are frames 31..0 with the halves swapped.

From 18:00 to 06:00 the sky is one of `NITE00I0.IMG` to `NITE03I0.IMG`: 512 × 219, no header, palette `NIGHTSKY.COL`, the same picture on both halves. Sky files 0..7 take night 3, 8..15 night 1, 16..23 night 2, 24..31 night 0. Stars are dropped on as Daggerfall Unity does: 4 in 1000 pixels of clear sky (index 17..31) become index 16, 32, 74, 105, 112 or 120, scattered again each night. The right column is a copy of its neighbour, because the picture's two ends do not meet.

`skyfile.c` reads a picture only when asked, opening the file for it: a frame is 225 KB read from two places in the file.

### How it is drawn

The game hands the engine a `Sky` (`engine/assets/sky.h`): a `pick` from the minute and the weather's sky (`docs/weather.md`) to a key, and a `read` from a key to the whole circle, 1024 × 220 pixels with column 0 north and the columns running clockwise seen from above, plus its palette. `Level.sky` is 0 indoors.

`gfx_prepare` sends the circle as four P_8 squares of 256 (`sky.c`): 64 KB each, 256 KB on TMU0, and the dome (below), 32 KB, before the light falloff and the level's pictures, so the texture budget sees the room left. Rows 220..255 repeat the horizon row. Each frame `sky_update` asks for the key; when it changes, the new picture comes in over frames, not in one: a piece a frame read (`Sky.read_part`: its palette, then each half in four bands of 55 rows, 28 KB; a night picture in four bands, then its stars), then a tile a frame cut and sent to its place (`glide_replace`), each tile drawn under the palette of the picture it shows (`sky_tile_palette`: the sky pass sends a palette again only when the next tile's differs), then the dome made again and the horizon's and zenith's colours, about 14 frames in all. A change runs to its end before the next key is asked. That is one frame change every 11 game minutes or so, about once a minute at timescale 12; read and sent in one frame it was 224 KB of the 233's disk and 256 KB to the card. `gfx_prepare` still reads the first picture at once, under the hold. With no room on the card, the place draws on the viewer's background, as before. A streamed world changes its sky in place when the camera walks into another climate: the game fills its `Sky` again and adds one to `Level.sky_serial`; the frame sees the serial move and calls `sky_change`, and the next `sky_update` sends the new sky's picture to the same tiles whatever its key (`docs/streaming.md`). A `sky_change` that lands while a picture is still coming in waits for it (`g_sky_wait`): the picture ends under the sky it began with, then the new sky is read. Swapped in at once, the pieces still to read came from the new climate's file and the ones already read from the old one's, and the mixed sky stayed until the hour changed.

The sky is drawn first, after the clear (`draw_sky`): 32 flat panels round the camera, each a column of 32 sky pixels, and a fan from their tops to the zenith. A row is as tall as it is wide, so the 220 rows reach 1.35 radii up the panels, about 53 degrees, which is how Daggerfall Unity scales them on the glass. The panels run from just below the horizon to the picture's top row, and clamped addressing holds the horizon row below it.

The pictures stop at 53 degrees; Daggerfall Unity never shows above them. The fan above is the dome, a 128 × 128 RGB 565 picture made from the sky each time it changes (`make_cap`). Its first row is the picture's top two rows, averaged 8 columns at a time. Each row up blurs that ring a texel wider on each side, and fades to the top rows' mean colour by row 48, which is the zenith. The first version stretched the top row up to the zenith; on the Voodoo that drew the top row's clouds as rays meeting overhead. They sit 16 units out, less with a short far clip, because depth is neither read nor written: the world draws over them. The panels go through the same clip as every polygon, so nothing reaches the card past the SST-1's ±2048.

`glide_sky(1, palette, tint)` downloads the sky's palette, turns off depth and fog, clamps, and draws the texture times `tint` (white: as painted; a game's tint, below); `glide_sky(0, 0, 0xffffff)` downloads the level's palette again (kept from `glide_palette`) and puts the state back. Two palette downloads a frame.

The clear and the fog take the mean colour of the picture's bottom six rows (`glide_sky_color`), so a far house fades into the bottom of the sky, white at noon and black at night. The viewer's own background comes back for a place without a sky.

### Bodies on the sky

A game can put up to four pictures on the dome, `SKY_BODIES`: the moons Masser and Secunda, from `MOON00I0.CFA` and `MOON01I0.CFA`, with their phases. The engine draws them. Which picture shows, where it stands and how bright it is are the game's (`sky.h`):

- `sky_body_picture(slot, pixels, w, h, rgb)` gives a body its picture: w by h indices, each side at most `SKY_BODY_SIDE` (64), index 0 clear, under its own 768-byte palette. The moons' frames fit: Secunda's (`MOON00I0.CFA`) are 36 × 28 and Masser's (`MOON01I0.CFA`) 58 × 46. The engine pads the picture into the top-left of a 64 × 64 square, clear round it, and keeps a copy. If the sky is on the card, the copy is sent now: `mip_build` makes it ARGB 1555, a cutout whose clear texels take their neighbours' colour, and `glide_replace` sends it into the body's room. Either way it goes again with every place.
  - A phase is a new picture, one 8 KB send. The game gives it when the phase changes, once a game day, never every frame. Keeping all 32 frames of both moons on the card would have cost 512 KB of TMU0, a quarter of the card, for a picture that changes once a day.
- `sky_set_body(slot, &body)` places it, and `sky_set_body(slot, 0)` hides it. A `SkyBody` is:
  - a direction, `yaw` (the camera's: 0 toward world +Z, positive toward +X; north is +Z in Daggerfall's frame) and `pitch` (up from the horizon);
  - its angular `width` and `height`, radians across, each at most `SKY_BODY_ARC_MAX` (1.5). Two numbers, so the game can keep Daggerfall's 320 × 200 pixels round;
  - a `tint` (0xRRGGBB times the picture, white as it is);
  - an `alpha`, 0..255, times the sky's own fade.

  The four corners are worked out here, once (`sky_body_corners` in `skybody.h`), so the frame does only the projection. Call it every frame or when the minute changes; it costs four sines and cosines and a few multiplications. `sky_clear_bodies` hides every body and forgets its picture.
- **The room on the card.** At `sky_prepare`, right after the sky's tiles and dome and before the falloff, the font and the place's pictures, each body gets a room of its own: 64 × 64 in ARGB 1555, 8 KB, 32 KB for the four, whether or not a picture is set yet (it is clear until then). So the place's texture budget, or a stream's residency, sees the room left, as for the sky. With no room the sky draws without its bodies, and the log says so. A place with no sky (indoors) sends none.
- **How they are drawn** (`draw_sky_bodies`, in the sky pass after the dome). Each is one quad, at the panels' radius out from the eye along its direction, facing the eye: its right axis level, its up axis upward, so the picture stands upright on the horizon at any height. The state is the sky's: no depth read or written, no fog, clamped. They are cutouts (`glide_sprite_alpha`), tinted with the constant colour, and blended at their alpha times the sky's while either fades. The world draws over them, as over the sky.
  - They turn with the camera's yaw and pitch and never move with its position: the corners are offsets from the eye.
  - They are drawn only when the sky is (`sky && sky_alpha > 8`), so thick fog, the eye under water, `sky 0` or a place with no sky hides them, and they fade as the sky fades into a closing fog.
  - Whether a moon shows through cloud or rain, by day, or below the horizon is the game's call: it sets the alpha or hides the body.
- **Cost.**
  - On the 233: per body, a frame, four `camera_view` and one quad through the clipper.
  - On the Voodoo: a bind, a constant and a quad of fill, a few hundred pixels for a moon a few degrees across. A blended (fading) body also reads the frame buffer under it.
  - On a phase change: one 8 KB send.
  - Memory: four 4 KB padded pictures, their palettes and one 8 KB send buffer, static (about 27 KB).
- **Tests.** `check_sky_bodies` (`check_engine.c`) covers: the quad a unit out and centred on its direction; subtending its angles; upright and facing the eye high in the sky; not mirrored through a camera looking at it; unmoved by where the camera stands; the width clamped; the picture at its room's top-left with clear round it, cut out by `mip_build`. What the card draws is a target check (checklist row 104).

## The moons

The two CFA pictures are read when a place with a sky is entered, under its loading screen (`moonsky_place`, from `seam_prime`), not in the frame night falls: that frame read two files and decoded them, 0.18 ms on the host, 10 to 20 ms of the 233 and the disk's wait. A place with no sky (a dungeon, a house) reads none and places no moon. Where each moon stands is worked out once a game minute and kept between; only the fade follows the frame.

Masser and Secunda are drawn in an outdoor place's night sky. FALL.EXE works out their phases and positions (`sky.c`: `sky_update_moons`, `sky_orbit_direction`) and never draws them; the numbers below are its own, the drawing is ours (the engine's side is Bodies on the sky). `tables/moons.c` holds the rules as pure functions and `play/moonsky.c` feeds the engine once a frame.

- **Pictures.** `MOON00I0.CFA` is Secunda (36 × 28, 32 frames, grey-white) and `MOON01I0.CFA` Masser (58 × 46, 32 frames, blue-white, cracked): Masser is the larger by the lore. Every frame is the whole disc, its unlit part opaque dark grey (it hides the stars) and colour 0 around it clear. Frame 8 is the full disc, 24 the new moon, 0 and 16 the half moons.
- **Phase.** From the game day (minutes / 1440, day 0 = 1 Morning Star 3E 400): Secunda is `day & 31`, Masser `(day + 4) & 31`. 0 is full, 16 new, 1..15 waning, 17..31 waxing. Full on days 1820 (Masser) and 1824 (Secunda), the UESP calendar's 21 and 25 Morning Star 3E 405; Daggerfall Unity's formula gives the same, and lycanthropy (`curse.c`) and Extra Spell Points (`enchant.c`) rest on the same phases. The frame to draw is `(phase + 8) & 31`, since the art's full disc is frame 8 (`moon_frame`).
- **Position.** Ours, tied to the night (2026-11-29, the user's wish: an empty night sky is not impressive, and the later games show their moons every night). Each moon makes one turn a game day in the sun's vertical plane, 7 degrees to one side of it (Secunda one side, Masser the other: 1000 of 8192, FALL.EXE's z): slowly across the sky, east horizon to west horizon in `MASSER_UP_MINUTES` 1150 or `SECUNDA_UP_MINUTES` 900, and quickly under the land by day, where nobody sees it. Masser stands highest at 23:00 (`MASSER_HIGH_MINUTE`) of every day. Secunda follows it by a lag that goes from 30 to 110 minutes and back in 5 days (`SECUNDA_LAG_LEAST`, `SECUNDA_LAG_MOST`, `SECUNDA_LAG_DAYS`; a triangle of the minute, so no step at any hour), so two nights are not alike; being the faster it catches Masser up through the night and on a night of little lag passes over it (their paths are 14 degrees apart, more than the two half heights, so one passes over the other without covering it; low in the west, where the paths lean, the rims can touch). The plane is the sun's: the light's noon vector (`daylight_at`) and the east-west axis, so a moon crosses the sky the way the sun does, east, high, west.
  - **What it gives.** The numbers are set against the treeline a moon must clear (When, below): Masser clears it about 18:18 and sinks under it about 03:42 (its path is the lower one, so it is given the longer time up); Secunda clears it between 18:40 and 19:42 and sinks between 04:34 and 05:39. Of a clear night's 720 minutes a moon is in the sky for 90 in a hundred and both for 71; the first minutes after dusk and the last hour before dawn have stars alone. Neither is over the treeline at 18:00 or 06:00, when the sky's picture changes, so none pops in or out: each rises and sets through the fade.
  - **What FALL.EXE has, and why not.** Its moons turn on clocks of their own, Secunda in 2500 minutes and Masser in 3500 (`sky_orbit_direction`), up half of each turn whether it is night or day, and it never draws them; nothing in its rules reads where a moon stands (the phases are what lycanthropy and the item powers read, and those are unchanged). Drawn by those clocks, with the treeline hiding the low third to half of each arc, a moon was in the sky for 50 in a hundred of the night's minutes and both for 8, and 77 nights of 360 had none at any hour (measured 2026-11-29). FALL.EXE's moons also cross the other way round; ours follow the sun, to match the lore.
- **When.** Only by night (the 18:00..06:00 sky, `DUSK_MINUTE`..`DAWN_MINUTE`) and under a sunny or cloudy sky; overcast, fog, rain, thunder and snow hide them, as FALL.EXE's `weather > 1` branch does. The weather blend fades them across a change. The night pictures paint a treeline and hills along their bottom rows (palette indices 0..15; the highest land of NITE00..03 is 0.4414 rad, NITE03), and the engine draws the moons over the picture with no depth, so a moon is kept above it: its bottom edge must clear `MOON_RIDGE` (0.45 rad, about 26 degrees) and it fades in over the next 0.1 rad (`rise_alpha`). So a moon hangs in the sky and never sets behind the hills; it vanishes as it comes down. The engine already hides them with the sky (fog, under water, indoors). A per-direction ridge (`sky_ridge(yaw)`, one byte a column from the index-under-16 rule) would let a moon hang lower where the hills are low; the engine offers it if wanted.
- **Looks.** Masser is tinted red (the lore: Masser reddish, Secunda greyish; the art is blue-white), by the body's tint (0xff6650: the art's blue-white comes out about 0.8 0.39 0.31), so no second set of pictures. A picture pixel is `MOON_ARC_PER_PIXEL` radians across (the original's 320 columns over a quarter turn), so Secunda is about 10 degrees across; Masser is drawn twice Secunda's width (`MASSER_SIZE_RATIO`, the lore's "well over twice"; the art is 1.6 times), about 20 degrees, keeping its picture's shape. They are drawn after the sky's night picture and before the world; if they cross, the later slot (Masser, slot 1) is over Secunda.
- **Cost.** Nothing per frame but two direction sums and the placement of two bodies. A phase is one picture sent to the engine's body room (about 8 KB), once a game day each; the two CFA files (118 KB read, 117 KB of frames) are read the first time a night frame runs, again only if the heap they were read into is gone (`mem_epoch`).
- **Tests.** `check_moons` (`check_dagger.c`: the phases on the UESP days, the frame of each phase, the path's sides and arc, Masser's rise, high minute and set and the same place every day, under the land at noon, Secunda's lag between its least and its most and no step between two minutes, the weather rule) and `check_moon_sky` (`check_game.c`: by day none, by night both with the right pictures, Masser red and larger, none low over the treeline, one picture a day, none in rain; and over five clear nights, the lag's whole wave: both moons every night, a moon for at least 85 in a hundred of the night's minutes and both for 65, `MOON_NIGHT_SHARE` and `MOON_PAIR_SHARE`, none at the stroke of dusk or dawn). What the card draws is the VM check (checklist rows 104 and 147).

### Moonlight by phase (2026-12-03, ours)

The night's land light follows the moons (`docs/game-additions.md` 3). `moonsky_light` gives how lit the night is, 0..1: each moon's lit share of its disc (1 full, 0 new, by its distance from new), times how far it has cleared the treeline (`rise_alpha`, the sky's own fade) and the weather lets it show (`sky_visible`), weighted 0.6 for Masser and 0.4 for Secunda by their size (`MOON_LIGHT_MASSER`, `MOON_LIGHT_SECUNDA`). It is worked out whatever the place, so a house's door opens on the night already lit. `outdoors_moonlight` turns it into the night's land multiplier, from `MOONLIGHT_DARKEST` 0.75 (both new, low or clouded) to `MOONLIGHT_BRIGHTEST` 1.35 (both full and clear), cut to 16 steps so the tint is set only when the light moves a step, with Masser's part taking up to `MOONLIGHT_RED_LEAN` (0.12) off the green and blue. It is the tint's night value on the land alone, from 17:00 to 07:00 (`MOONLIGHT_FROM`, `MOONLIGHT_UNTIL`, outside the hours the lamps are lit by the rows): the day's tint stays none. The lamps, the windows, the flames and the moons themselves are never tinted. The floor of 0.75 is the number to try on the VM's CRT first.

## The light

`daylight.c` has one row of colours for each moment of the day: ambient RGB, key RGB, and how lit the lamps are. Between rows they blend in a straight line, and the last row runs into the first across midnight.

| Time | Ambient | Key | Lamps |
|---|---|---|---|
| 00:00..04:30 | 0.18 0.20 0.32 | moon 0.20 0.23 0.34 | 1 |
| 05:30 | 0.22 0.21 0.32 | 0.04 | 1 |
| 06:00 | 0.30 0.26 0.34 | sun 0.22 0.10 0.04 | 0.7 |
| 06:45 | 0.38 0.33 0.40 | 0.95 0.55 0.30 | 0 |
| 08:00 | 0.45 0.45 0.53 | 0.95 0.80 0.62 | 0 |
| 10:00..14:00 | 0.50..0.52 0.53..0.55 0.62..0.64 | 0.95 0.92 0.84 | 0 |
| 16:00 | 0.45 0.44 0.52 | 0.95 0.78 0.58 | 0 |
| 17:15 | 0.38 0.32 0.38 | 1.00 0.55 0.28 | 0 |
| 18:00 | 0.30 0.25 0.34 | 0.25 0.10 0.05 | 0.6 |
| 18:30 | 0.22 0.21 0.32 | 0.04 | 1 |
| 19:30.. | 0.18 0.20 0.32 | moon 0.20 0.23 0.34 | 1 |

The key is the sun from 05:45 to 18:15 and the moon the rest of the night. At both switches its colour is almost nothing, so nothing jumps. The sun runs on a circle from east at six to west at eighteen through the south, tipped 30 degrees from the zenith: 60 degrees up at noon. The moon runs the same way from eighteen to six, tipped 40.

A face takes `ambient + key × max(0, n · k)`, clipped at 1, as one colour in Glide's constant colour (`glide_tint`): texture times that colour, no colour per vertex, so a lit town sends the card the same triangles as an unlit one. Per frame `draw_frame` fills a table of 33 colours by angle (`daylight_table`). Per model it turns the key into the mesh's frame (`m` transposed), so a face is one dot product with its stored normal, a `df_iround`, and a look-up. `glide_tint` sends nothing when the colour is the one already set, as on a run of ground faces. ARCH3D face normals are made unit length at load (`push_face` in `arch3d.c`) for this; the rest of the engine reads only their sign or normalises them again. A lone triangle is drawn from both sides and lit from either. A model with no faces takes the half-lit colour.

The sun at its brightest leaves a texture as painted: a face toward the sun is its texture, a face away about half of it in a cool blue. The low sun is orange on a dull ambient, so an hour after dawn the east fronts of a street burn while the street is in shade. No shadows: one building does not shade another, and the Pentium has no time for it.

Flats turn to the camera, so they share one normal, the view's horizontal backwards. They take `ambient + key × f`, where f is half plus half the sun's side of the flat. A flat with the sun behind it still gets half, and a high sun lights a standing flat less (`daylight_sprite`).

## The lamps

RMB blocks have no light records. Outdoors `worldlights.c` makes one `Light` for each `TEXTURE.210` flat, the lamp posts, braziers and fires. It sits a quarter of the flat's height above its centre, where the flame is, with a radius of 160: at `lightrange 3` it reaches 480. In Daggerfall's 155 flats, 133 are lamp posts (image 29), 20 image 28, and 2 image 20. `Scene.outdoor` marks the place.

They use the same decals as a dungeon's lights (`docs/lighting.md`), cut at load, with three differences:

- They are drawn only while `daylight` says the lamps are lit: off by day, fading in from 17:15 to 18:30 and out from 05:30 to 06:45. `light_set_lamps` takes the level each frame.
- The decal pass is texture times the constant colour: the lamps' level times an oil flame's colour, 255 200 120, redder than the torch colour in the falloff pictures. A pool reads warm against the blue night, not white.
- It is two layers deep (`LAMP_PASSES`). One layer at most doubles a pixel, and a moonlit street starts at about a third of its texture; two take the ground under a lamp to most of its colour. It was two passes of every decal; it is one now, with a picture that holds both layers and a small core decal over the pool's middle, less than half the blended fill for the same pool (`docs/lighting.md`, The lamps in one pass). Three layers were tried first: a little brighter, but on the Voodoo a near pool's third layer of blended fill cost more than it showed.
- A lamp fades out between 2048 and 3072 units from the camera (`LAMP_FADE_NEAR`, `LAMP_FADE_FAR`), through its tint, and is not drawn past that. In Daggerfall at far 8192, 9 of 16 lamps on the glass were past 2500, half the polygons of the lamp pass, for pools a few pixels deep in the fog.

Open ground is one flat face per patch of tiles, two triangles a tile, so a lamp's square on it took about 32 decals. When the triangles of a flat face cover the whole of the square inside the face's outline, `merge_face` in `lightcut.c` cuts that rectangle as one decal instead; a face with a hole there (a tile left out), or one that is not flat, is still cut triangle by triangle. Daggerfall went from 9857 decals to 5880, and the far view on the Voodoo from 518 decals a frame to 219. Dungeon faces are fans, so the dungeons are unchanged.

A lamp whose flat is a moving flame (a brazier, a fire) flickers; a lantern on its post burns steady (`docs/lighting.md`).

Sprites near a lamp take the sum of the lamps on them, times the passes, on top of their daylight colour (`light_sprite_over`). A flat that gives light is drawn white.

## A game's tint

A game can tint the outdoor light: a plague's sickly green, a war's smoky red (the game's own design, `docs/game-events-ambience.md` section 5). The game decides every number: whether there is a tint, its colours, how strong for each stage, a fog colour of its own, and how long a change takes. The engine applies them and eases from one to the next (`daylight_set_tint` in `daylight.h`, 2026-11-30).

- **A multiplier per channel, 1, 1, 1 none, on three layers**, each with a day and a night value (`DaylightTint.day`, `.night`), blended by `Daylight.lamps`, so dusk and dawn move between them with the lamps and nothing switches at an hour:
  - `DAYLIGHT_LAND`: the key and the ambient (`daylight_tint_light`), after the weather's clouds and before lightning's lift (`dr_flash_light`). A face is `ambient + key × f` per channel, so scaling the two scales every entry of the 33-colour table and the sprites' colour: still one constant colour, nothing per face.
  - `DAYLIGHT_SKY`: the painted sky. The sky's tiles are drawn texture times the constant colour, the walls' own combine, so `glide_sky` takes the tint and the card pays nothing more; white keeps the plain texture path, exact. The moons after the dome keep their own colours.
  - `DAYLIGHT_FOG`: the horizon's colour, which the clear and the fog take (`daylight_tint_fog`). Or a colour of its own (`fog_own`, `fog_day`, `fog_night`, 0..255), for a smoke that is not the sky's.
- **The fog meets the sky with no seam.** As much as the sky shows over the fog (its opacity, which falls as the weather's fog closes in), the fog takes the sky's tint instead of its own; where the sky has faded out it takes its own tint or its own colour in full. So a clear day keeps the bottom of the sky and a fogged house the same colour, and a thick fog shows the fog's cast. With no sky (`sky off`, or not read yet) the clear stays the background, untinted.
- **Eased, never snapped.** `daylight_set_tint(tint, ease, unit)` eases from the tint shown now, wherever an earlier ease had got to, over `ease` real seconds (`DAYLIGHT_EASE_SECONDS`: a town's edge, a door) or game minutes (`DAYLIGHT_EASE_MINUTES`: a stage; a rest passes it, and a clock set back ends it). 0 is at once; a null tint is none, eased away the same. `draw_frame` steps it once a frame (`daylight_tint_step`), indoors too, so a door's ease is done by the time the street is seen; the game's pause stops a seconds ease.
- **Only lit outdoor frames take it.** `daylight off` and indoors draw as before. With no tint set or eased away (`daylight_tinted` 0), every call returns before touching the light: the frame is exactly as untinted.
- **GFALL's use** (`docs/game-events-ambience.md` 5, A4): `events_town_tint` (`play/people/eventstown.c`) fills the layers from the town's events, the plague's tint else the war's at its stage's strength, the pyre smoke as the fog's own colour while witches burn; the app (`apps/gfall/world/eventmood.c`) calls `daylight_set_tint` only when the town's tint changes, over `TINT_EASE_SECONDS` at an edge or a door and `TINT_STAGE_MINUTES` for a stage in the same town.
- **Never tinted**: the lamps' decals and the flames' sprites (their own light, `light_sprite_over`), the lit windows (`glide_glass`, `MIP_GLASS`), the moons, lightning's lift and the fog's whitening by a stroke, and everything after the 3D (the HUD, the game's pictures, text, the console).
- **The land may brighten** (2026-12-03): its multiplier is held to `DAYLIGHT_TINT_LAND_MOST` (2.0), so a moonlit night can be brighter than the hour's rows; the 33-colour table and the sprites' colour clamp each channel as ever. The sky's and the fog's stay at most 1, since the card's constant colour and the horizon's bytes cannot pass white.
- **GFALL's composed tint** (2026-12-03, `play/outdoors.c`, the user's choices of `docs/game-additions.md`): the app sets one tint, every reason multiplied together (`outdoors_tint`): a town's events (above); the haunted nights (79), a cold cast at night on Daggerfall's streets while `S0000977` runs, gone with the quest; sand in the Alik'r (54), the desert's overcast and fog its own tawny colour (`fog_own`, the pyre's winning over it) with a little of it on the sky and the land; eclipse days (32), four noons a year (`ECLIPSE_DAYS`) the day's land and sky taken toward dusk's colours for 20 minutes, fading over 15 either side; moonlight by phase (3), below. A change the town brings keeps its ease; one the clock or the weather brings eases over `OUTDOORS_EASE_MINUTES` (2) game minutes.

The host tests (`check_daylight_tint` in `tests/check_engine.c`) check none as exactly none, the land by day and night on the key and ambient, the sky's constant colour, the fog under no sky and under the whole sky, a fog colour of its own by day and night, a seconds ease half way and done, a change half way, an ease away to none, a game-minutes ease across midnight that frame seconds do not move, and a clock set back.

## Switches

| Console | Default | Effect |
|---|---|---|
| `time` | 12:00 | Prints the clock, or sets it: `time 21`, `time 6:45`. |
| `timescale` | 12 | Game seconds a real second, 0..2000. 0 stops the clock. |
| `date` | 1 6 405 | Prints the date (`Sundas, 1st of Midyear, 3E 405, summer`), or sets it: `date 15 12 405` (day, month, year, from 1; the day within its month in the calendar installed). |
| `season` | summer | Prints the date, or goes to the first day of a season this year: `season winter`. |
| `sky` | on | Off draws outdoor places on the viewer's background, as before. |
| `daylight` | on | Off draws outdoor places full bright, as before, with no lamps. |
| `lights` | on | Off also turns off the lamps. |

`stats` outdoors adds the hour, the switches, and the lamps' level.

## Cost

Per frame, outdoors:

- The sky: 64 polygons, most cut away by the clip, and its fill: about half the screen looking level, a little over 3 ms at the Voodoo's 45 Mpixels a second. Two palette downloads.
- The light: a 33-entry table, three dot products a model, one dot product a face, a constant colour write when the colour changes.
- A game's tint: six multiplies on the light, three for the sky's constant colour and a few for the fog's, once a frame; nothing per face, nothing more on the card (the sky's tint is the constant colour its combine already reads).
- After dark, the visible window faces, added with two palette downloads; by day nothing (the glass is the palette's entry 255). At night the pass for lamp decals within 3072 units also runs.

Measured on the Voodoo 1 and the 233 before the lamp changes, LEVELFALL at 640 × 480: the Daggerfall square at far 4096 ran 35 fps by day and 29 at night; a street at far 8192, 16 fps by day and 9 at night (16 with `lights off`). Sentinel at far 8192, 19 fps by day and 16 at night. After the merge, the fade and two passes, the same street at night runs 13 fps with the lamps and 14 without: the lamps went from about 50 ms to about 5.

On a key change: 225 KB read from the sky file, the dome made again, and 288 KB sent to the card, a few tens of milliseconds on the 233.

At load: the lamps' decals. Daggerfall 155 lamps, 5880 decals, 774 KB, cut in 6 ms on the host; Wayrest 110 lamps, 4705 decals, 615 KB; Sentinel 7 lamps, 235 decals.

Memory: `sky.c` keeps the circle (220 KB), one tile (64 KB), the dome (32 KB) and the bodies' pictures (about 27 KB) static, and `skyfile.c` one half picture (112 KB). None is on a heap, because the viewers' temp heap dies with each place. `sky.c` also keeps its own copy of the place's `Sky`, not a pointer into the place. 320 KB of TMU0: 288 KB for the sky, 32 KB for the bodies' rooms.

## Not done

- The rain pictures: Daggerfall Unity draws the ground wet (302 + 2) while it rains; a town loads dry.
- Holidays, and Daggerfall's season turning part way through a month's last days.
- The moons do not light the ground by their phase: the key light's night colour is the same on every night (a full moon is no brighter than a new one).
- No shadows from the sun, no flicker of the lamps.
- The night picture comes in at 18:00 and goes at 06:00 in one step, as in Daggerfall Unity.
