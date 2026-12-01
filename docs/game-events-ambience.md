# Region events in the sky and the music: the design, built (2026-11-30)

A town in trouble should sound and look like it. Today a plague town full of bodies plays the sunny day's song, because the outdoor song follows only the weather. This design lets a town's events choose the song on a fair day, tint the light, bring fog, and add a few of FALL.EXE's own distant sounds. It is outdoors only: shops and houses stay as they are.

It joins three things that are built: the region events (`docs/game-events.md`), the outdoor music (`tables/sounds.c`, `docs/sound.md`) and the game's noises (`play/noises.c`). One part needs ENGINE: a tint the game can set (section 5). None of it is FALL.EXE's. Every song and clip is FALL.EXE's own: no new music or sound. It is the user's design of 2026-11-30, written by DOCUMENTER for GAME and ENGINE to build. Every number marked "proposal" is a starting value to tune: built, each is a named constant with its reason.

## Build status

The user's word (2026-11-30): "Send to build". GAME builds the songs, the sounds, the fog and the tint's wiring; ENGINE builds the tint itself. DOCUMENTER reviews each slice on main and keeps this table true.

| Slice | Who | What | Status |
|---|---|---|---|
| A1 | GAME | The song: `sounds_set_event_song`, `pick_song`'s rule (4), the mood's song, the app following the town | **built**, main `1175dff` (reviewed by DOCUMENTER) |
| A2 | GAME | The sounds: the six kinds of section 7, `sound_at` with a volume | **built**, main `40599c1` (reviewed by DOCUMENTER) |
| A3 | ENGINE | The tint: `daylight_set_tint` (5.7): the land, the night colour on the sky and the fog, the dusk blend, the easing, the fog's colour replaced, the sky if it can be; never the glowing paths | **built**, main `643bc6c` (`engine/scene/daylight.c`, `drawsky.c`; reviewed by DOCUMENTER). **The sky can take it.** |
| A4 | GAME | The tint and the fog wired: the mood's tint and strength by stage (5.2), the witches' fog forced and its pyre-smoke colour (6), eased in and out at the town's edge and doors; after A3 | **built**, main `bf5b873` (reviewed by DOCUMENTER). **Every slice is built.** |

**As built, A1** (GAME, `1175dff`): `sounds_set_event_song(EVENT_SONG_NONE / PLAGUE / TENSE / WITCHES)` in `tables/sounds.c`; `pick_song` gives the event's playlist only for `SCAPE_TOWN`, by day, in sunny or cloudy weather, or in fog when the song is the witches'. The town's song comes from `events_town_ambience` (`play/people/eventstown.c`, a `TownAmbience` beside the street's `TownMood`, so the street's mood serial does not move on it; A4 adds the tint and the fog to it), in the order plague, famine, war (declared or ongoing), witches. `apps/gfall/world/eventmood.c` follows **the town of the map pixel underfoot**, as the arrival line does (not `town_near`), so the song and the notice agree at the edge: none in the wilds, indoors, or with the switch off. On a change it calls a new engine call, `ambience_song_again()`: the ambience asks the soundscape again the next frame (it otherwise asks only when the weather or the night changes), and the same song asked again does not restart. The FM twins are not tested on the host, which has no MIDI device.

**As built, A3** (ENGINE, `643bc6c`; it answers 5.3's and 5.7's open points): `daylight_set_tint(tint, ease, unit)` with a `DaylightTint` of three layers, `DAYLIGHT_LAND`, `DAYLIGHT_SKY` and `DAYLIGHT_FOG`, each a multiplier per channel by day and at night, blended by `Daylight.lamps`, or a fog colour of its own (`fog_own`, `fog_day`, `fog_night`). The game fills the layers from 5.2 and 5.3: the land at the stage's strength both by day and at night; the sky at half the strength by day and at the night colour after dark; the fog at the land's tint by day and the night colour after dark, or the witches' pyre smoke as its own colour. The ease is counted in real seconds (a town's edge, a door) or game minutes (a stage, which a rest passes), from wherever the shown tint has got to; a null tint eases away. `daylight_tint_step` runs once a frame, indoors too. **The sky takes the tint** as `glide_sky`'s constant colour, the walls' own combine, at no cost on the card; the moons keep their colours. The fog: the horizon's colour times the fog's tint, or its own, and where the sky shows over the weather's fog it takes the sky's tint, so the sky's foot and a fogged house meet with no seam. With no tint set, every call returns before touching the light. `docs/daylight.md` (A game's tint), `glide.md`, `weather.md`.

**As built, A2** (GAME, `40599c1`): six kinds in `play/noises.c`, `NOISE_EVENT_BELLS`, `_CREEPY_CALL`, `_SPOOKY` (4 or 5 drawn), `_DRUMS`, `_FANFARE`, `_CROWS`, with section 7's clocks and volumes as named constants (`NOISE_EVENT_*_EVERY`, `NOISE_EVENT_*_VOLUME`), played through `sound_at_volume` (the program's `sound_play_at` with its volume). `NoisePlace.town` is the `TownAmbience`, which now says which events run: the war's flag is a war declared or ongoing, the fanfare's a war won, so a war lost sounds nothing. One rule, `events_town_underfoot`, now says "outdoors in the town underfoot" for the arrival's words, the Plague caught, the song and the noises alike.
The volumes are the table's times the program's own fall-off (full within 128 units, silent past 1024), so at 400..800 units the noises sound at about a quarter to seven tenths of their numbers, as the other noises "somewhere about" already do; the VM says whether to raise them.

**As built, A4** (GAME, `bf5b873`): `TownAmbience` gains the tint (`TOWN_TINT_PLAGUE`, else `TOWN_TINT_WAR`), its strength in hundredths (`TINT_STAGE_HALF` 50 at a plague's edges and a war declared, `TINT_STAGE_FULL` 100 at its worst and a war ongoing; none for a war won or lost) and the witches' fog. `events_town_tint` fills ENGINE's `DaylightTint` as 5.3 says: the land `1 − s (1 − colour)` by day and night, the day's sky at `TINT_SKY_SHARE` (50) hundredths of *s*, the night's sky and fog at the night colour; while witches burn, the fog's own colour is the pyre smoke (`FOG_PYRE_DAY`, `FOG_PYRE_NIGHT`; the overcast shade left out, since the call has day and night), the land keeping a plague's or war's tint under it. The colours are `TINT_PLAGUE`, `TINT_PLAGUE_NIGHT`, `TINT_WAR`, `TINT_WAR_NIGHT` in `events.h`. `eventmood.c` hands each on only when it changes: eased over `TINT_EASE_SECONDS` (3 s) when the town changes (its edge, a door, the switch), over `TINT_STAGE_MINUTES` (60 game minutes) when it changes in the same town (a stage, an event begun or ended there). The fog is `weather_force(WEATHER_FOG)`, the weather held before (a console's kind, or none) given back on leaving, going in or the burning's end. **One change to A1's rule**: the event's own forced fog now gives whichever event's song wins (`sounds_set_event_fog`), so a plague with witches burning plays the plague's song in the smoke, by section 3's order; a natural fog still keeps the overcast list. The street's check puts back every event, power and weather it moves: a plague's beginning costs the ruler and the temple power, which a quest reads.

**The VM's rows** (`docs/playtest-checklist.html`): 172 (the song), 173 (the sounds), 174 (the tint and the fog, with ENGINE's checks).

## 1. In short

- **A happy song never plays in a town in trouble.** On a fair day (sunny or cloudy), the event's song replaces the weather's: dark for a plague, tense for a famine or a war, eerie for witches. Rain, snow, overcast and night keep their own songs: they already fit.
- **A mild tint**: a sickly green in a plague, a smoky red in a war, coming on with the event's stage. Stronger on the sky and fog at night, so it still reads in the dark. Never on fire, lamps, lit windows or the text. ENGINE's part (section 5).
- **Fog** while witches burn.
- **Distant sounds** from DAGGER.SND, nearly all never played by FALL.EXE: plague bells, creepy birds, low spooky tones, war drums, a dimmed fanfare after a war is won, and the crows' laugh, very low, at a witch burning.
- **Regular** for a war won (but its fanfare), a war lost, a persecuted temple, a holiday and a crime wave.
- **Outdoors, in the town**: walking out of the town's streets, or into a building, takes it all away.

## 2. The user's words (2026-11-30)

| | |
|---|---|
| What was wrong | "I triggered a plague, there's now lots of bodies in town, people is sparse and all... But the sunny sound was playing." |
| The idea | "Inside the city, the weathers shift depending on what is happening. You have a plague? Then during sunny weather there's a mild green tint and unhappy song plays with bells and all. You have a war? A mild red tint appears and unhappy song plays. You have won a war? Regular music. You have a festivity? Regular music. You have crime wave? Regular music. You have witches? Unhappy music and fog I imagine? Since it's not going to be nice." |
| Where | "Just outdoor, inside of stores stay the same." |
| Which songs give way | "I'd say only event, rain songs are pretty cool. Same with nights. I just don't want a happy sunny day song playing." |
| The last songs | "persecuted temple gets regular music. lost war gets regular music, no fanfare tho. famine, something tense too" |
| The tint at night | "Day and night" |
| Sounds | "creepy_bird_laughs_id15.wav should play really low when there are witch hunts. creepy_bird_call_id16.wav should play in the distance too when there's famines/plagues." |
| | "drums_id30.wav in the distance during war. spooky_mid_id4.wav and spooky_low_id5.wav could play in the distance during plague, famine and witch hunts. spooky_high2_id2.wav and spooky_high_id3.wav are too high, don't use them because the tone is not good. fanfare_solo_id345.wav in the distance, dimmed, when war was won. The others aren't that good." |

The clips are in the decomp's `docs/ambient-clips/`, with a README of each and whether FALL.EXE plays it.

## 3. The table

| Event (`docs/game-events.md`) | The song on a fair day | Tint | Weather | Distant sounds |
|---|---|---|---|---|
| **Plague** | `GBAD` / `FBAD` (the temple's dark song: timpani and tubular bells) | mild green | | bells (376), the creepy bird's call (16), the low spooky tones (4, 5) |
| **Famine** | the sneaking list (tense, the user's) | none | | the creepy bird's call (16), the low spooky tones (4, 5) |
| **War** (declared, ongoing) | the sneaking list (tense) | mild red | | drums (30) |
| **War lost** | regular (the user's) | none | | none: no drums, no fanfare |
| **War won** | regular | none | | the fanfare (345), dimmed |
| **Witch burnings** | `GEERIE` / `FEERIE` (the night table's eerie piece) | none | fog | the crows' laugh (15), very low; the low spooky tones (4, 5) |
| **Crime wave** | regular | none | | none |
| **Persecuted temple** | regular (the user's) | none | | none |
| A holiday | regular | none | | none |

- **`GCURSE` is not used**: it is the death song now (`play/character/death.h`).
- **Several events at once**: the song of the first running that has one, in the order plague, famine, war, witches; the tint of the first that has one (plague, then war); fog if witches burn; every event's sounds, each on its own clock.

## 4. The song

`pick_song` (`tables/sounds.c`) chooses the outdoor song from the weather and the night. The streamed world's one town soundscape (`SCAPE_TOWN`, `places/wild.c`) asks it.

- **The event's song** is given to `tables/sounds.c` by a setter, since the tables may not include the game (`docs/architecture.md`): `sounds_set_event_song(EVENT_SONG_*)`, where `EVENT_SONG_NONE` is regular. The app sets it from the town's mood when the player's town or its mood changes, and sets it back to none outside a town or indoors.
- **It replaces only a fair day's song**: by day, with the weather `WEATHER_SUNNY` or `WEATHER_CLOUDY`. Overcast, rain, thunder, snow and every night keep their songs (the user's word).
- **The witches' fog** is the event's own weather (section 6). In that fog the eerie song plays, not the overcast list, since the fog is the event's. A natural fog in a town at peace keeps the overcast list.
- **The FM tables** have each song's twin: `FBAD`, `FEERIE`, the FM sneaking and overcast lists, as `pick_song` already chooses by `music_kind()`.
- **A song starts as the player crosses into the town**, as a change of weather starts one today. `music.c` turns the song into its buffers then (`docs/sound.md`): the same cost as a weather's change, at the town's edge.

## 5. The tint (ENGINE)

A colour the game sets that multiplies the town's outdoor light. Refined on the user's word ("Refine a bit more the tints and nuances", 2026-11-30) with a preview rendered from ARENA2's own pictures: the decomp's `docs/event-tints-sheet.png`.

### 5.1 What a tint can be on this card

The Voodoo 1 has no colour per vertex. Every face takes one colour, the day's key and ambient, through Glide's constant colour register (`daylight.h`), and the sprites take one each (`daylight_sprite`). A tint is a **multiplier per channel** on those, so:

- **It costs nothing per face**: the face table (`daylight_table`) is built again when the tint changes, as it is when the hour changes.
- **It can only multiply.** It cannot desaturate or brighten, so the scene never gets brighter than FALL.EXE's light, only shifted and a little darker. At full strength the plague's green takes about a tenth off the scene's brightness. That is part of the mood, not a fault.

### 5.2 The colours, and how strong by stage

Each tint has a full colour. A stage gives a strength *s* from 0 to 1, and the multiplier is `1 − s × (1 − colour)` per channel.

| Tint | Full colour (r, g, b) | Its name | Strength by stage |
|---|---|---|---|
| **Plague** | 0.86, 1.00, 0.80 | miasma: a pale, sickly green | beginning 0.5, at its worst 1.0, ending 0.5 |
| **War** | 1.00, 0.84, 0.80 | ember: a warm, smoky red | declared 0.5, ongoing 1.0; won and lost 0 |

`TINT_PLAGUE`, `TINT_WAR`, `TINT_STAGE_HALF` (0.5), all proposals until the VM has seen them. So a plague comes on mild, deepens at its worst and fades as it ends, and a war's cast grows from its declaration to its battles.

### 5.3 Three layers: the land, the sky, the fog

| Layer | By day | At night |
|---|---|---|
| **The land and the people** (faces and sprites) | the tint at its strength | the same tint: under the moon's dim light it only shades |
| **The sky** | half the strength (`TINT_SKY_SHARE`, 0.5): the painted sky is large and bright, and a full tint there reads as a filter | the **night colour** at the stage's strength |
| **The fog's colour** (the engine's clear colour) | the tint at its strength | the **night colour** at the stage's strength |

- **The night colour** is stronger, for the sky and the fog only, so the cast still reads in the dark: plague (0.70, 1.00, 0.60), war (1.00, 0.66, 0.58), `TINT_PLAGUE_NIGHT` and `TINT_WAR_NIGHT`. The sheet's night column shows why: with the land's tint alone a plague night is all but unchanged; with the night colour on the sky and the fog, it is a sickly green-black, a war's a smoky maroon.
- **Dusk and dawn** blend the day's and the night's colours by the daylight's own lamps factor (`Daylight.lamps`, 0 by day, 1 at night), so nothing switches at an hour.
- **The sky takes the tint** (ENGINE's answer, `643bc6c`): `glide_sky` puts it in the card's constant colour, the same texture-times-constant combine the walls use, so the card does no more work; white is the plain path. It answers `docs/game-additions.md`'s question of entries 32 and 54.
- **The fog on a clear day** (as built, ENGINE's no-seam rule): as much as the sky shows over the weather's fog, the fog takes the sky's tint, not its own, so the sky's foot and a fogged house meet with no seam at the horizon. As the weather's fog closes in, the fog's own tint, or its own colour, takes over in full: under the witches' forced fog the pyre smoke is outright.

### 5.4 What is never tinted

Anything drawn full bright keeps its own colour:
- the flames (TEXTURE.210, the plague's pyres and the witch's stake among them);
- the street lamps' light and the lit windows (`glow`, `MIP_GLASS`);
- the moons;
- a spell's light;
- a lightning flash;
- the HUD, the notices and the street talk's lines.

So a plague's fires burn warm orange against the green, which the sheet shows to be the strongest thing in the scene. That is right for a street where the dead are burned.

### 5.5 With the weather

The tint applies under every weather: the weather's own greying (`WeatherLook.cloud`) and the tint are both multipliers, so their order does not matter. An overcast plague is grey-green and a rainy war a dull red-grey, as the sheet's overcast column shows. Only the witches' fog has a colour of its own (section 6).

### 5.6 Several events, and easing

- **One tint at a time**: the plague's, else the war's. The witches' fog keeps its own colour for the fog, and the land keeps the plague's or the war's tint under it.
- **Eased, never snapped**: over `TINT_EASE_SECONDS` (proposal 3 s) as the player crosses the town's edge or goes in and out of doors, and over `TINT_STAGE_MINUTES` (proposal 60 game minutes) when a stage changes the strength. The game gives the target; the engine eases toward it, rebuilding the face table a few times a second while it eases (a table of a few dozen entries).

### 5.7 What ENGINE is asked for

One call, its shape ENGINE's to choose. For example:

```c
/* engine/scene/daylight.h: a game's tint on the outdoor light; land and night are multipliers, 1, 1, 1 none. fog, when not 0, replaces the fog's colour (the witches' smoke). */
typedef struct DaylightTint { float land[3]; float night[3]; float strength; float sky_share; const df_u8 *fog_day, *fog_night; float ease_seconds; } DaylightTint;
void daylight_set_tint(const DaylightTint *tint);   /* 0: none, eased away */
```

It touches `daylight_table` and `daylight_sprite` (the land), `glide.c`'s clear colour (the fog), and `sky.c` or `glide_sky` (the sky, if it can). Every glowing path of 5.4 already bypasses the daylight, and stays so.

**As built** (`643bc6c`, the user's word to ENGINE): the engine takes only final multipliers, a day and a night value for each of three layers (land, sky, fog) and a fog colour of its own; the strength, the sky's share and the night colours are the game's arithmetic (A4). The engine blends day to night by `Daylight.lamps`, eases, and keeps the horizon seamless (5.3). Lightning's lift comes after the tint, so a flash stays white.

### 5.8 The preview

The decomp's `docs/event-tints-sheet.png` renders a town street from ARENA2's pictures under each tint, by day, overcast and night: the stone wall (TEXTURE.151), the street (302), two townspeople (385, 453), a body (400/0), a cart (205/27), the fire (210/1). The sky is a gradient standing in for the painted one, and the light and fog numbers are close to the engine's, not its own, so it shows the tints' balance, not the game's exact frame. The VM is the judge, and the numbers above are named constants to tune there.

## 6. The fog (witch burnings)

The engine already holds a weather when asked: `weather_force(WEATHER_FOG)` blends to fog over `WEATHER_BLEND` (30 game minutes) and holds it, and `weather_force(-1)` gives the rolls back.

- **While the player is outdoors in a town of a region where witches burn**, the game forces fog. Leaving the town, going indoors, or the event's end gives the weather back.
- **It is the event's fog**, which the song rule knows (section 4).
- **Its colour is pyre smoke**, a warm ash grey, not the weather's blue-grey: day (122, 116, 110), overcast (112, 108, 104), night (34, 32, 32), `FOG_PYRE_DAY` and its siblings, given through the tint's fog colour (5.7). The sheet's last row shows it.
- **Nothing else changes**: fog already dims the light and closes the view (`docs/weather.md`), and the stake's fire glows through it, untinted (5.4).

## 7. The sounds

New kinds for `play/noises.c`, beside the graveyard's and the bookseller's, on the same clocks: each due `EVERY` seconds apart on average, every wait drawn between half and one and a half times that, placed round the listener at a bearing drawn each time (`NOISE_NEAR`..`NOISE_FAR`, 400..800 units), played at a volume of their own through the engine's `sound_play_at` (which takes one). The game's `sound_at` gains a volume for it.

| Kind | Clip (DAGGER.SND id) | When, outdoors in the town | Every (s, proposal) | Volume (proposal) |
|---|---|---|---|---|
| `NOISE_EVENT_BELLS` | 376, Bells (FALL.EXE's bookseller's) | plague | 45 | 0.6, "in the distance" |
| `NOISE_EVENT_CREEPY_CALL` | 16, AmbientCreepyBirdCall (FALL.EXE's graveyard call) | plague, famine | 40 | 0.5, "in the distance" |
| `NOISE_EVENT_SPOOKY` | 4, SpookyMid, or 5, SpookyLow, one drawn each time | plague, famine, witch burnings | 60 | 0.5, "in the distance" |
| `NOISE_EVENT_DRUMS` | 30, AmbientDrums | war (declared, ongoing; not lost) | 30 | 0.5, "in the distance" |
| `NOISE_EVENT_FANFARE` | 345, FanfareSolo | war won | 120 | 0.35, "in the distance, dimmed" |
| `NOISE_EVENT_CROWS` | 15, AmbientCreepyBirdLaughs | witch burnings | 50 | 0.25, "really low" |

- **Not used**, the user's word: the high spooky tones (2, 3; "the tone is not good"), and the rest of the clips heard (the groan, the wail, the scream, Arena's "stop thief", the crowd voices, the lute, "Vengeance").
- **Day and night**: the sounds run at both. The birds and the tones are as eerie by night.
- **Never played by FALL.EXE**: 15, 4, 5, 30 and 345. 16 and 376 are its own, given here to new places.
- **The mixer's sixteen voices**: one short clip now and then from each kind, at most four kinds at once in the worst town. No loops.

## 8. Where it applies

- **Outdoors in a town of the region with the event**: the town round the camera (`town_near`'s rule in `places/people.c`, the same the street uses), by its region's events (`events_running`, `events_town_mood`).
- **Not indoors**: a building has its own music already (`sounds_house`) and no outdoor light. Going in sets the song back to none, takes the tint and the fog away, and stops the event's noises.
- **Not in the wilds**: the countryside of a plague region is as ever. Only the town is touched.
- **Under the region events' switch** (`region_events`): off, nothing of this happens.

## 9. Modules

| File | What it gets |
|---|---|
| `tables/sounds.c`, `sounds.h` | `EVENT_SONG_*` and `sounds_set_event_song`; `pick_song` gives the event's song for `SCAPE_TOWN` on a fair day, or in the event's fog |
| `play/people/eventstown.c` | The town's mood gains its song, its tint and whether it wants fog (`TownMood`'s fields, or a sibling the app reads), by section 3's table and order |
| `play/noises.c`, `noises.h` | The six kinds of section 7, `NoisePlace` gaining the town's events, a volume per kind |
| `play/play.c` | `sound_at` with a volume |
| `apps/gfall/world/` | Following the player's town and mood (as `overheard.c`'s `mods_follow` does): on a change, the event song set, the tint set or eased away, the fog forced or given back |
| ENGINE: `scene/daylight.c`, `gfx/glide.c`, perhaps `gfx/sky.c` | `daylight_set_tint` (5.7): the land's multiplier, the night colour on the sky and the fog, the dusk blend by `lamps`, the easing, the fog's colour replaced for the witches' smoke, the sky if it can be; the glowing paths untouched |

## 10. On the 233

| What | When | Cost |
|---|---|---|
| The song | crossing into or out of a town in trouble | a song's start, as a change of weather's |
| The tint | a change, and while it eases (3 s, or a stage's hour) | the face table built again a few times a second; one Glide call for the fog's colour |
| The fog | a change | the weather's blend, as any weather |
| The sounds | now and then | one short clip a kind, no loop |

Nothing a frame. The VM confirms the song's start at a town's edge does not stutter more than a change of weather does today.

## 11. Checking it

- **Host tests**: `pick_song` with an event song gives it on a sunny or cloudy day and the weather's song in overcast, rain, snow and at night; in the witches' fog the eerie song; the FM twin under FM. Each event's noises allowed only outdoors in its town; the volumes and clips of section 7; none with the switch off. The mood's song, tint and fog by section 3's order with several events at once.
- **The VM** (`docs/playtest-checklist.html`): `event plague` in a town on a sunny day: `GBAD`, a green cast, bells and birds far off; walk out of town and back; go into a shop and out. `event war`: drums, a red cast. `event witches`: fog coming in, the eerie song, the crows' laugh, low. A war won: the fanfare now and then, faint. And whether the sky takes the tint.

## 12. Open questions for the user

1. **Famine's song**: answered, tense too: the sneaking list (the user, 2026-11-30).
2. **A persecuted temple's song**: answered, regular (the user).
3. **A war lost**: answered, regular music, no fanfare: no tint and no drums either, as the war is over (the user).
4. **The tint at night**: answered, by day and by night (the user, 2026-11-30).

Every question is answered.

## 13. Sources

- The decomp's `docs/sound-and-music.md` (the song tables 2.1, the temple's three songs 2.4, the noises 6), its `docs/ambient-clips/` (the clips heard and chosen), its `docs/event-tints-sheet.png` (the tints rendered from ARENA2's pictures).
- GFALL (main `3a8434a`): `tables/sounds.c` (`pick_song`, the playlists), `play/noises.h` (the clocks, `NOISE_NEAR`, `NOISE_FAR`), `engine/sound/sound.h` (`sound_play_at`'s volume), `engine/scene/weather.h` (`weather_force`, `WEATHER_BLEND`), `engine/scene/daylight.h`, `play/character/death.h` (`GCURSE`), `docs/game-events.md`.
