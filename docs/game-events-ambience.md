# Region events in the sky and the music: a design (2026-11-30, not built)

A town in trouble should sound and look like it. Today a plague town full of bodies plays the sunny day's song, because the outdoor song follows only the weather. This design lets a town's events choose the song on a fair day, tint the light, bring fog, and add a few of FALL.EXE's own distant sounds. It is outdoors only: shops and houses stay as they are.

It joins three things that are built: the region events (`docs/game-events.md`), the outdoor music (`tables/sounds.c`, `docs/sound.md`) and the game's noises (`play/noises.c`). One part needs ENGINE: a tint the game can set (section 5). None of it is FALL.EXE's. Every song and clip is FALL.EXE's own: no new music or sound. It is the user's design of 2026-11-30, written by DOCUMENTER for GAME and ENGINE to build. Every number marked "proposal" is a starting value to tune: built, each is a named constant with its reason.

## 1. In short

- **A happy song never plays in a town in trouble.** On a fair day (sunny or cloudy), the event's song replaces the weather's: dark for a plague, tense for a famine or a war, eerie for witches. Rain, snow, overcast and night keep their own songs: they already fit.
- **A mild tint**: green in a plague, red in a war. ENGINE's part.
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

A light the game can set to multiply the outdoor light.

- **What it needs**: `daylight_set_tint(r, g, b)` (0..1 each, 1, 1, 1 none), applied where the day's key and ambient become the face table (`daylight_table`, `daylight_sprite`) and to the fog's colour (`glide.c`'s clear colour). It costs nothing a face: the faces take one colour through the constant colour register already (`daylight.h`), and the table is built once a change.
- **The sky** is a painted picture under its own palette (`sky.c`). Whether it can take the tint cheaply on the Voodoo 1 is ENGINE's question, already open in `docs/game-additions.md` (entries 32 and 54). If it cannot, the land, the people and the fog are tinted and the sky is not: still a green cast in a plague town, less so on the horizon.
- **The numbers** (proposals, to see on the VM): plague `TINT_PLAGUE` (0.90, 1.00, 0.86), a pale sickly green; war `TINT_WAR` (1.00, 0.88, 0.86), a faint red. Mild, as the user said: a cast, not a filter.
- **Eased in and out** over `TINT_EASE_SECONDS` (proposal 3 s) as the player crosses the town's edge, not snapped.
- **When**: outdoors in the town, by day and by night, in every weather (the user's choice). At night the moon's light is already dim, and the tint only shades it.

## 6. The fog (witch burnings)

The engine already holds a weather when asked: `weather_force(WEATHER_FOG)` blends to fog over `WEATHER_BLEND` (30 game minutes) and holds it, and `weather_force(-1)` gives the rolls back.

- **While the player is outdoors in a town of a region where witches burn**, the game forces fog. Leaving the town, going indoors, or the event's end gives the weather back.
- **It is the event's fog**, which the song rule knows (section 4).
- **Nothing else changes**: fog already dims the light and closes the view (`docs/weather.md`), and the stake's fire glows through it.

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
| ENGINE: `scene/daylight.c`, `gfx/glide.c`, perhaps `gfx/sky.c` | `daylight_set_tint`, the fog's colour tinted, the sky if it can be |

## 10. On the 233

| What | When | Cost |
|---|---|---|
| The song | crossing into or out of a town in trouble | a song's start, as a change of weather's |
| The tint | a change | the face table built again; one Glide call for the fog's colour |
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

- The decomp's `docs/sound-and-music.md` (the song tables 2.1, the temple's three songs 2.4, the noises 6), its `docs/ambient-clips/` (the clips heard and chosen).
- GFALL (main `3a8434a`): `tables/sounds.c` (`pick_song`, the playlists), `play/noises.h` (the clocks, `NOISE_NEAR`, `NOISE_FAR`), `engine/sound/sound.h` (`sound_play_at`'s volume), `engine/scene/weather.h` (`weather_force`, `WEATHER_BLEND`), `engine/scene/daylight.h`, `play/character/death.h` (`GCURSE`), `docs/game-events.md`.
