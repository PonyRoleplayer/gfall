# Sound

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

Music on the card's synthesizer, effects mixed by the CPU, and what each place sounds like. Read this before editing anything in `src/engine/sound/`, `src/engine/platform/winmm.c`, `src/game/dagger/formats/sndfile.c`, `hmi.c` or `sounds.c`, the sound call in `draw.c`, or the sound commands in `conworld.c`.

The load is split: the AWE64's EMU8000 plays the music by itself, and the CPU only mixes the effects, at 11025 Hz, a few voices at a time, with MMX.

## How Daggerfall's sound works

From Daggerfall Unity's code (`SongManager`, `AmbientEffectsPlayer`, `RDBLayout`, `GameObjectHelper`, `DaggerfallAudioSource`, `SndFile`) and ZMusic's HMI reader (`midisource_hmi.cpp`, GZDoom's player). The data agrees with both.

**DAGGER.SND** is a numbered BSA of 459 records. Each record is raw unsigned 8-bit mono at 11025 Hz, with no header. A clip is named by its position in the file, as Daggerfall Unity's `SoundClips` numbers it. The record ids are not in order, and id 220 is there twice. So by-id order would shift them, and `sndfile.c` reads the directory itself rather than through `bsa.c`, which sorts by id. RDB action records name a sound by id: `sndfile_by_id`.

**MIDI.BSA** is a named BSA of 131 songs in HMI's `HMI-MIDISONG061595` format (Human Machine Interfaces' SOS library):

| Offset | Field |
|---|---|
| 0xD4 | uint16, ticks a quarter / 4. The tempo is 4,000,000 µs a quarter, so this is ticks a second: 120 in every song. |
| 0xE4 | uint16, tracks |
| 0xE8 | uint32, offset of the track offsets |
| track + 0x57 | uint32, offset of its events from the track's start |
| track + 0x99 | uint16 × 8, the devices the track is for, 0-ended |

The events are MIDI with running status, except:
- A note-on is followed by a variable-length duration and has no note-off of its own; `hmi.c` makes one.
- 0xFE begins an HMI event of its own (loop and branch marks), skipped at ZMusic's lengths.
- SUNNYDAY's fifth track waits 1,192,560 ticks (2.8 hours) after its last note before a reverb setting and its end: the song never came round to its loop in any time a player would wait, and was silent after its first minute. Every other song ends within 200 ticks of its last note. `hmi.c` moves any event more than 960 ticks (8 s) after the last note to that note's tick (`trim_tail`), and SUNNYDAY is 57 s long. hostcheck holds every song to it.

Every Daggerfall track names General MIDI (0xA000), OPL2 (0xA002) and Gravis (0xA00A). The songs whose names end in FM are the FM arrangements.

What the songs need: at most 17 notes at once (in TAVERN, SNEAKING and the long dungeon songs), at most 11,077 events (DUNGEON.HMI), from 30 seconds to 5½ minutes long.

**When things play**, as Daggerfall Unity has it:
- **The title.** The title picture and the start menu play `05.HMI` (`05FM.HMI` on an FM device) until a place's own song replaces it. DFU's setup screen uses `song_5strong`; this `MIDI.BSA` has no `5STRONG.HMI`, and `05.HMI` is that number's stock song (`sounds_title`).
- **Songs.** A dungeon song in a dungeon. In a building, a song by what it is (a shop, a tavern, the Mages Guild, a palace, a temple, the Fighters' Guild, any other house: `sounds_house`, `docs/interact.md`). Outdoors: by day a playlist by the weather (sunny, cloudy, overcast and fog, rain and storm, snow), at night the night songs. A song loops until the playlist changes.
- **Weather.** Rain and storm loop the rain (389). A storm plays a thunder clip (348–350) after a burst of lightning flashes. A clear night loops crickets (6). A fair day calls a bird (437, 438) somewhere 10–20 m away every 4–35 s.
- **Dungeons.** Every 4–35 s, one of fourteen noises (63–76: drips, moans, wind, a far door, a grind, strumming, a roar, coins, a bird) somewhere 10–20 m away. Not in a castle's peaceful blocks: not done here, see the end.
- **Torches.** The flaming torch flats, `TEXTURE.210` records 0, 1, 6 and 16–20, loop burning (420), linear to 5 m at 0.7. Lanterns, chandeliers and lamp posts are quiet.
- **Animals.** `TEXTURE.201` flats call now and then within 768 units: a 101 in 32768 chance each sixteenth of a second, about once in 20 s. Horse 0–1, cow 3–4, pig 5–6, cat 7–8, dog 9–10.
- **Doors and other actions.** A dungeon's hinged door sounds 25 opening and 24 shutting, a house's 94 and 93. An RDB action plays its record's sound id (a `DAGGER.SND` id) each way it moves. From the model, full within 2 m, silent past 30 (`docs/interact.md`).

## The layers

| Layer | File | Job |
|---|---|---|
| Data | `engine/assets/clip.h`, `song.h`, `soundscape.h`; `Scene.emitters` | A clip, a song, a place's soundscape, sounds from points. The game fills them. |
| Game | `game/dagger/formats/sndfile.c`, `hmi.c`, `sounds.c`; `worldlights.c` (the emitters); `bind.c` | Daggerfall's files into those, its playlists and lists, an emitter per sounding flat. The `song` and `sound` loaders. |
| When | `engine/sound/ambience.c` | Once a frame: the song, the weather's loops, thunder, the odd noise, the emitters. |
| Voices | `engine/sound/sound.c` | 16 voices, flat or from a point, gains once a frame, taking the quietest. |
| Mix | `engine/sound/mixer.c` | Clips into one stereo stream, C or MMX. |
| Out | `engine/sound/audio.c` | That stream onto the card. |
| Music | `engine/sound/music.c` | A song into MIDI stream buffers, the 32-voice limit, the loop. |
| Windows | `engine/platform/winmm.c` | WINMM.DLL at runtime. DSOUND.DLL is loaded in `audio.c`. |

The programs still import only KERNEL32 and USER32. WINMM.DLL and DSOUND.DLL load at runtime as glide2x.dll does, and with neither, everything still runs, silent.

`draw_frame` calls `ambience_frame` after the hour's light and the lightning are known. So GFALL and LEVELFALL both sound, and neither knows. With the console open it calls `ambience_idle`, which only aims and refills, so the sound runs on under the console. GFALL and LEVELFALL open the card and the synthesizer once at startup (`sound_startup`, `music_startup`). LEVELFALL stops the song and the voices when it goes back to its list.

## Music: the card plays it

`music_play` turns the whole song into Windows MIDI stream events once (`music_render`): three words an event, `midiStreamOut`'s own format. It splits them into buffers of at most 32 KB (under `midiStreamOut`'s 64 KB limit) and queues all of them. The driver times and sends every note itself. The CPU's share while it plays is the driver's timer, nothing of ours.

`music_update`, once a frame, gives each finished buffer back to the stream behind the last. That is the loop: the buffers finish in order, so the first goes back in behind the last. A song is always at least two buffers, so one is queued while the other comes back. A stall shorter than what is queued, a place loading, does not stop the music.

How a buffer is known to be done matters on Windows 98. The first version opened the stream with no callback and polled each header's `MHDR_DONE`: the song played once, then never again. The headers of a 32-bit program are thunked to the 16-bit MMSYSTEM, and with `CALLBACK_NULL` the done flag was never seen to come back, so no buffer went back in. Now the stream has a callback (`on_done`, `CALLBACK_FUNCTION`) that does nothing but count MOM_DONE: a MIDI callback may call almost no system function, not `midiStreamOut`. It is the count's only writer, so it adds without a call. `music_update` queues that many buffers again, in order. Each start marks its buffers with a generation in `dwUser`, so the buffers a stop hands back are not counted. After queuing, `midiStreamRestart` wakes a stream that ran dry during a long stall; on one that is playing it does nothing. A buffer that does not go back in logs a warning, once, with its error.

The song is kept (`MUSIC_EVENTS`, 32768 events) so it can be made again: music turned back on, a new voice limit, or a volume change on a device with no volume of its own.

**The voice limit.** An AWE64 has 32 voices in hardware. Past them, its driver plays notes on the CPU. `music_render` keeps at most `music_voices` notes (default 32, `musvoices`) sounding: a note that would be one more ends the oldest first, and the oldest's own note-off is then dropped. The same key again on its channel ends the first. This is all decided when the events are made, so it costs nothing while playing. hostcheck renders all 131 songs: none needs more than 17, so none is cut. A preset layered from two samples takes two voices on the EMU8000, so a song near the limit can still pass 32; lower `musvoices` if `sndinfo` and the card disagree.

**The device.** `music_startup` scores every MIDI output:
1. The card's own synthesizer first, 4 (+2 with "AWE" in its name: "SB AWE64 MIDI Synth").
2. FM, 2.
3. A MIDI port, 1: a socket that may have nothing plugged in.

A synthesizer in software (`MOD_SWSYNTH`, or "wave synth", "sw synth", "software" in its name) scores 0 and is never chosen by itself: it is what the voice limit keeps the CPU out of. The MIDI mapper is never used, since it plays whatever the control panel says. `musdev` lists them and picks one. On FM (`music_kind`), the game reads the FM tracks and plays the FM playlists.

**Volume.** A device with its own volume (`MIDICAPS_VOLUME`) is turned down with `midiOutSetVolume`, at once. Without one, every controller 7 is scaled, each channel starts at General MIDI's 100 scaled, and the song starts again. The tempo is the stream's first event; each pass starts clean, since the song's last note-off and a no-op at its length close every pass.

Stopping resets the device (`midiOutReset`), so no note hangs.

## Effects: the CPU mixes them

**Voices.** 16 (`SOUND_VOICES`). A voice plays a clip once or looping. It is either flat (a volume and a pan) or from a point, heard full within `inner`, linearly quieter to silent at `reach`. Pan comes from the listener's right (the camera's yaw). Gains are worked out once a frame (`aim`): constant power across the pan, raised by √2 so straight ahead is full on both sides, and a point within 16 units of the head is in the middle. With every voice busy, a new sound takes the quietest voice, if it would be louder. A handle carries a serial, so one kept after its voice was taken matches nothing.

**The mix.** Clips are signed 8-bit (the game flips Daggerfall's unsigned bytes once, at load: half the memory of 16-bit). A sample s is widened to s << 8 and scaled by each side's Q15 gain, (s << 8) · g >> 16, MMX's `pmulhw`. At full gain a voice is half of full scale, so two loud voices still fit, and each voice is added with saturation, `paddsw`. The MMX loop does four frames an iteration: `movd` four bytes, `punpcklbw` against zero, `punpcklwd`/`punpckhwd` to pair left and right, `pmulhw`, `paddsw`, two `movq`. It ends in `emms` and names the x87 stack as clobbered. The C loop computes exactly the same, and hostcheck holds them to it bit for bit over looping and stopping voices. A CPU without MMX takes the C loop; `sndmmx 0` forces it. Detection now lives in `engine/core/cpu.c`, shared with mip averaging: the 32-bit EFLAGS.ID guard precedes CPUID, leaf 0 must advertise leaf 1, and leaf 1 EDX bit 23 selects MMX. Non-x86 hosts return false. The mixer keeps its existing API and independent preference (`docs/glide.md`, Runtime mip averaging).

The card runs at 11025 Hz, the clips' own rate (`sndrate` changes it). A clip at the output's rate takes the MMX loop; any other steps through it in 16.16 fixed point, nearest sample, in C.

**Onto the card.** `audio_open` tries, cheapest first:
1. **DirectSound, primary buffer written by us** (`DSSCL_WRITEPRIMARY`). The mix goes straight into the buffer the card plays; DirectSound mixes nothing. It needs 16-bit stereo and at least 200 ms of buffer.
2. **One DirectSound buffer** at the primary's own format, so DirectSound's mixer only copies.
3. **WINMM wave blocks**, 16 of a fortieth of a second, for a card with no DirectSound driver.

DirectSound on a card with no driver of its own is emulated over the wave calls, with more latency. So `AUTO` skips an emulated DirectSound (`DSCAPS_EMULDRIVER`). The structures are DirectSound 3's (`DSBUFFERDESC1`), which every DSOUND.DLL takes. `snddrv` forces a way out.

There is no thread. Each frame `audio_update` mixes up to a lead ahead of the play cursor: a frame and a half (a running average) and 40 ms, at least 60 ms, at most half the ring. Behind that, all the way round to the play cursor, it writes silence. So a stall, a place loading, runs out into quiet, not a loop of the last moment. It times itself with the performance counter. When the time since the last refill is longer than what was mixed ahead, or the write position fell inside what the card is about to play, it starts again at the write cursor. A lost buffer is restored and cleared.

The latency of a new sound is the lead: about 150 ms at 13 frames a second.

### A stream

A movie's sound comes as it is read, not as a clip loaded whole (`docs/video.md`). `sound_stream_open(rate)` gives it one of the 16 voices: unsigned 8-bit mono at its own rate (1..`SOUND_STREAM_RATE_MAX`), flat in the middle at the effects volume. `sound_stream_push` copies the bytes into a ring of `SOUND_STREAM_BYTES` (64 KB, static: about 6 s at a movie's 11 kHz), flipping each to signed as it goes. `sound_stream_queued` says how many samples are pushed and not mixed yet: what a movie reads to keep the sound ahead of the picture (it decodes frames into a ring while under a quarter second is queued) and to set its clock forward when the sound is far ahead, a lead (`audio_lead_ms`) ahead of what the speaker plays. It is no clock to hold a movie back to: a movie's sound is about 8 % shorter than its frames (`docs/video.md`). `sound_stream_close` gives the voice back. One stream at a time.

- **The mix.** The voice's clip is the whole ring, looping, so `mix_voice` wraps it and the stream mixes by the same loops as any clip: the MMX loop at the output's rate, nearest sample in C at another, bit for bit the same (hostcheck holds a stream to a clip of its samples, and C to MMX). Each mix takes only the output frames whose samples are all pushed: frame k reads sample (frac + k · step) >> 16, which must be under what is queued. The rest of the call is silence, and the voice stays open, so a push after a dry spell resumes at the next sample. A step above one (a rate above the mix's) can pass a sample or two not yet pushed; they are skipped when they come, as they would have been. `queued` counts by difference, so the counts may wrap.
- **The ring.** A push takes at most one short of the whole ring, so a full ring and an empty one never look alike, and answers the bytes it took. A movie that pushes faster than it plays sees fewer taken and holds the rest.
- **Its voice.** No effect takes it, however loud: `take` passes over it, and the stream itself takes a free voice or the quietest effect's. `sound_stop_all` (sound off, the card opened again) stops it; `queued` then answers -1, and so does a closed handle.
- **No card.** Nothing would mix it, and `queued` would never drain, so `sound_stream_open` answers 0 when no card is open, as with sound off. A movie then paces by its own clock. hostcheck has no card but mixes by hand (`sound_set_mix_rate`, then `sound_mix`), and a stream opens for it.
- **The frame.** Nothing new: the stream drains wherever the card is refilled, `ambience_frame` or `ambience_idle`, so a game's screen frame (`gfx_frame(cam, 0)`) keeps it playing with nothing else running.

## Each frame: `ambience_frame`

1. A new place (scene, soundscape, heap epoch or emitter count changed): every voice stops, the song is asked again. The count compared is the place's own, not the capped one, or a place past the cap would start again every frame.
2. **The song.** When the weather's kind or night (the street lamps' share of the hour, over a half) changes, the soundscape names a song. A different name is loaded through the game's `song` loader and played. Indoors the kind is -1. A place's first song is read before its first frame: `gfx_prime` runs this step under the hold (`docs/streaming.md`, A sharp start). A change in play is still read in its frame: about 15 ms on the 233, most of it the HMI parse. The events' sort (`song_sort`) is a natural merge, a few passes over the tracks' runs, where merging from runs of one took 14 (9 ms of it); stable, so every one of the 131 songs renders the same words as before.
3. **Beds.** Loops under everything, outdoors only, each fading at half its volume a second:
   - rain by the weather's rain;
   - wind by its snow, × 0.8;
   - the night's crickets by the night × how fair it is (1 − the larger of rain and snow), × 0.7.
4. **Thunder.** `dr_flash_tick` in `drawsky.c` raises `dr_stroke` on the frame a stroke begins. A thunder clip follows 0.3–2.5 s later (the stroke's distance), from a random side, at 0.6 + 0.4 × the storm. One at a time.
5. **The odd noise.** Every `wait_min`..`wait_max` seconds: outdoors on a fair day one of the day list, anywhere else one of the around list, from 400–800 units off in a random direction, heard full within 520.
6. **Emitters.** Each one within reach is heard. In a streamed world (`Scene.sprite_spans`) only the spans' emitter ranges are walked (`Span.efirst`, `ecount`): its 9680 slots are mostly empty, and reading every one was 390 KB a frame through a 16 KB cache. A loop is kept if it is among the six nearest (`AMBIENCE_LOOPS`); the rest stop. A loop starts where it would be by now (seconds × rate, plus its index × 7919 samples), so no two torches burn in step and one walked back to sounds as if it never stopped. A now-and-then emitter plays with a chance of secs / every each frame, once at a time.
7. **Walls.** A ray or two from the listener to the positioned voices: see Through walls, below.
8. `sound_update` aims the voices from the camera and refills the card; `music_update` gives finished buffers back.

## Through walls

A positioned voice with a model between it and the listener is heard at `sndmuffle` percent of its gain, 35 by default. It is a volume cut and nothing more: a filter on 16 voices is more than the 233 should pay. The line is straight, so a sound round a corner counts as behind a wall even when the way to it is open. A closed door blocks, since a mover counts where it stands now. Sprites and entities do not block.

`scene_line_blocked` asks the question: spans' boxes, then models' boxes, then triangles, stopping at the first triangle met. The line stops 16 units short of the sound, because a torch sits against its own wall.

**The stagger.** The ray is the one cost in the sound that grows with the place, so a frame casts few (`walls` in `ambience.c`):
- Voices no ray has answered for go first, two a frame. This runs after everything that starts a voice and before the mix, so a voice started by then is answered before its first sample unless more than two start at once. Otherwise a short grunt would be heard whole through the wall before its turn came.
- With none new, one audible voice a frame, in turn. Sixteen voices each get a fresh answer about every half second at 30 fps.
- A voice out of reach is silent either way and gets no ray. `sndmuffle 100` casts none at all.

A voice's first answer holds at once. Later ones ease over a quarter of a second (`sound_ease`), so the gain does not click as the listener passes a doorway.

**What it costs.** Counted on Privateer's Hold streamed by block, 1164 lines between torches within 1400 units (the longest a voice is likely to be heard), 86% of them blocked: 118 boxes and 73 triangles a line on average, 221 and 483 at worst. Reckoned at about 150 to 250 cycles a box and 150 a triangle, that is about 0.13 ms on the 233 on average and 0.55 ms at worst. That is an estimate from counts, not a measurement. The real figure is in `prof`'s `sound` stage, and `sndmuffle 100` takes the rays away to compare.


## Memory

Kept for the process (`mem_keep`): the voices may play after their place's heap is gone.

| What | Size |
|---|---|
| Clips, loaded on first ask | at most 3 MB (`SND_BUDGET`); a dungeon's 15 are about 300 KB, a town's 8 about 350 KB |
| DAGGER.SND directory | 9 KB |
| MIDI.BSA directory and one song's bytes | 4 KB and 64 KB |
| Song buffers: the loader's, the sort's, the kept song | 3 × 256 KB |
| The stream | 442 KB |
| Wave blocks (wave path only) | 77 KB |
| A sound stream's ring (static) | 64 KB |

On a place's heap: its emitters, 2048 at most (`MAX_EMITTERS`), 32 bytes each; a stream's are its slots', 121 × 80. `ambience.c` follows 10240 (`TRACK`, a handle each, 40 KB static); past that the rest are silent.

## Switches

| Console | Effect |
|---|---|
| `sndinfo` | The way out, its rate, ring and lead, MMX or C, voices busy, emitters heard, the song and its device, events, the most notes at once and how many the limit cut. |
| `sound 0/1`, `sndvol 0..100` | Effects off and on (off stops every voice), and their volume (80). |
| `sndrate n` | The card's rate (11025); reopens it. |
| `snddrv 0..4` | 0 chooses, 1 primary, 2 one buffer, 3 wave, 4 none; reopens it. |
| `sndmmx 0/1` | The mixer's MMX loop, or the C loop. |
| `music 0/1`, `musvol 0..100` | Music off (the song is kept) and on, and its volume (80). |
| `musvoices 1..32` | The voice limit (32). |
| `musdev [n\|auto]` | The MIDI outputs, or play on one. |
| `song [name\|stop]` | The song, or play one of MIDI.BSA's by name (`song DUNGEON5.HMI`). |
| `play n` | Play DAGGER.SND clip n. |
| `sndmuffle 0..100` | Percent of a positioned sound heard through a wall (35). 100 is no walls, and casts no rays. |
| `sndview n` | Squares, words and rings for the emitters and the positioned voices within n units of the camera (0..4096): see below. 0 (default) is off; 1 to 63 hold nothing, so they turn it on at 1024. |
| `sndlist [n]` | The place's emitters by kind ("53 fire"), then the n nearest (10, at most 64): number, word, position, distance, reach, loop or now and then, and whether it plays or is in reach. |

## Seeing the emitters

`sndview 1024` draws each emitter within 1024 units of the camera, the 64 nearest: a square at it, the game's word for it (`Emitter.label`: "fire", "horse", "cow", "pig", "cat", "dog"), and a ring as wide as its reach at its distance, where it stops being heard. A loop (a fire) is orange and a now-and-then sound (an animal) green, bright while it plays and dim while silent. So walking toward a torch shows it light up when it is among the six nearest loops, and an animal flash bright when it calls. It draws over walls, as `lightview` does, and keeps to the same limits: a square only when its centre is on the glass, a ring only when at most 480 pixels wide, so nothing reaches the SST-1's ±2048.

`sndlist` prints the same from the console, nearest first, with positions to `setpos` to. The hold has 53 fires; the Ashwing Farmstead 6 animals.

An emitter is only a place a sound may come from. A game's one-shots (`sound_play_at`: a creature's grunt, a door) have none, so `sndview` also draws every voice playing from a point within the same range, whoever started it (`draw_sound_voices`, read through `sound_voice_at`). Each gets a larger square, a ring, and what it is heard at as a percent, distance and walls included. It is cyan when clear, and magenta with "wall" beside the percent when behind one. A square with no emitter under it is a one-shot. It lasts as long as its voice, so a sound still playing after what made it has gone shows here.

## Tests

hostcheck runs everything but the card:
- **Engine:** the mixers agree bit for bit; full scale is (s << 8) · g >> 16; the mix saturates; half rate holds each sample two frames. A sound on the right is louder on the right and moves left when the listener turns; one out of reach takes no voice; a loud one takes the quietest voice and a quiet one does not. A sound stream at the output's rate, twice it and half it mixes what a clip of its samples would, bit for bit, and stops where the pushes stop; run dry it stays open and resumes at the next sample pushed; a sample the step passed is skipped when it comes; the ring takes one short of its size and gives room back as the mix takes samples; C and MMX agree on it; a louder sound takes an effect's voice, not the stream's; closed, stopped or with sound off there is none. The sort puts note-offs first at a tick; forty notes under 32 voices end the oldest eight; controller 7 is scaled; the stream opens with the tempo and ends at the song's length.
- **Dagger:** 459 clips, the rain 31346 signed samples; record id 385 at position 389. 131 songs that all read and render within 32 voices; D1.HMI is 224 s; D1FM's FM tracks read. Every playlist's songs exist. The hold has 53 sounding torches, a dungeon song, and fire beside a torch but none 5000 units off; `sndlist`'s view of them matches, and the playing torch is the one held. A farm in a thunderstorm is louder than on a sunny day.

It writes what it mixed, to listen to: `build/snd0.wav` beside a torch in the hold, `build/snd1.wav` the farm in a storm.

## On the card

Heard on the 233 with the AWE64 and a Voodoo 2 under Glide: the effects, the weather's loops and thunder, the torches and the animals, and the songs, which loop since the done callback. A good first version.

## The game's part (2026-11-30)

What FALL.EXE picks by the place, built in the game's layer on the user's choices (the decomp's `docs/sound-and-music.md` has each rule with its file line):

- **A dungeon's own song.** Nine dungeons have one, by the number of the location each lies under (`sounds_dungeon`, `tables/sounds.c`: Castle Llugwych, Shedungent, Orsinium, Woodborne Hall, Direnni Tower, Lysandus' Tomb, Castle Daggerfall, Castle Wayrest, Castle Sentinel). Ours: General MIDI plays `dN.HMI` and FM `dNFM.HMI`; FALL.EXE has the two tables the other way round. `d8` has no dungeon (FALL.EXE lists Castle Daggerfall twice).
- **A palace block.** A block whose start marker has the special flag (`enemy_block_special`, `world_block_special`) is a castle's palace inside a dungeon: while the player stands in one the song is `GPALAC` (the app's `hold_palace` gives it to `ambience_set_song`) and the dungeon's noises are silenced (`world_set_noises`); both come back outside it.
- **A temple's song by its god.** The building's faction among the eight temple orders, then among their gods: good (Arkay, Mara, Dibella), bad (Z'en, Julianos, Stendarr) or neutral (Akatosh, Kynareth); a knightly order's hall, and a faction in neither list, play `17` (`sounds_house`).
- **A dungeon's noises** are FALL.EXE's fifteen (sounds 329..343), not Daggerfall Unity's fourteen: four of the fifteen are the same gust, as in the original. The engine's timing (4 to 35 seconds) and its placing round the listener are kept.
- **Noises now and then** (`play/noises.c`): a graveyard's bird and howl, gentle water at the water's level under the player and bubbles with the head under it, a bookseller's bells, the horse's whinny, a beast form's move. FALL.EXE rolls a chance each frame; ours draws the wait round the same average (55, 33, 16, 16, 20 and 33 seconds), asks whether the noise may sound only when it is due, and places the ones that are "about" 400 to 800 units off at a drawn bearing. The draws are the module's own, not the game's stream.
- **The clop**: one loop at the listener while riding and moving, the walk's, the faster gait's past three quarters of the mount's speed, or the cart's; it stops when the mount stands. The loop was already the program's (`gfall_mount_sound`, `apps/gfall/world/transport.c`, silent under a pause and the console); its rule is `noise_clop` (`play/noises.h`) since 2026-11-30. For one day's commits `play/noises.c` started a second loop beside it: taken out.
- **A dungeon floor's own step** (2026-11-30): the footstep in a dungeon is the kind of the floor under the body (`Body.surface`, the ARCH3D plane's byte: wood on 21 models, earth on 29, stone everywhere else), `footstep_kind` in `play/input/steps.c`.

- **The death song** (2026-11-30, ours): from the first frame of a death to the choice, `GCURSE.HMI` (FM `FCURSE.HMI`, the user's choice: "it sounds pretty final"), cuts whatever plays (`death_song`, `play/character/death.h`; the program sets it after the world's step so no building or palace song overrides it). With it the body's fall (17) as the player hits the ground.
- **The guard's soft "Halt"** (2026-11-30, ours): id 46 once as the offer to surrender opens (`SOUND_HALT_WEAK`).
- **A town in trouble** (2026-11-30, ours, `docs/game-events-ambience.md` 4): outdoors in a town of a region with a plague, a famine, a war declared or ongoing, or witches burning, a fair day's song (by day, `WEATHER_SUNNY` or `WEATHER_CLOUDY`) is the event's: `GBAD`/`FBAD` for the plague, the sneaking list for a famine or a war, `GEERIE`/`FEERIE` for the witches, the first running in that order (`events_town_ambience`, `play/people/eventstown.c`). Rain, storm, snow, overcast and night keep theirs, and so does a natural fog; in the event's own fog, the one forced while witches burn (`sounds_set_event_fog`, A4), the event's song plays as on a fair day: the eerie piece, or the plague's when a plague runs too. The tables may not include the game, so the app gives the song by a setter (`sounds_set_event_song`, `tables/sounds.c`, read by `pick_song` for `SCAPE_TOWN` alone) from the town of the map pixel underfoot each world frame, after `travel_capture` moves the pixel (`gfall_event_mood_step`, `apps/gfall/world/eventmood.c`), and none in the wilds, indoors or with `region_events` off. On a change it calls `ambience_song_again`: `ambience.c` asks the soundscape for its song only when the weather's kind or the night changes, and this makes the next frame ask (the same song asked again does not restart). A song's start at the town's edge costs what a change of weather's does.
- **A town in trouble's distant noises** (2026-11-30, ours, `docs/game-events-ambience.md` 7, the user's choices): six kinds in `play/noises.c` on the same clocks as the others, outdoors in the town day and night, each somewhere about (`NOISE_NEAR`..`NOISE_FAR`) at a volume of its own: a plague's bells (376, 45 s, 0.6), the creepy bird's call in a plague or a famine (16, 40 s, 0.5), the low spooky tones in a plague, a famine or a witch burning (4 or 5 drawn each time, 60 s, 0.5), drums in a war declared or ongoing (30, 30 s, 0.5), a dimmed fanfare after a war won (345, 120 s, 0.35), the crows' laugh at a witch burning (15, 50 s, 0.25). The numbers are `NOISE_EVENT_*` proposals to tune on the VM. The volume rides `sound_at_volume` (`play.h`; `sound_at` is it at `SOUND_VOLUME_FULL`) into the program's `sound_play_at`, whose fall-off (full within 128 units, none past 1024) is on top. A war lost, a crime wave and a persecution have none; nor the wilds, indoors or the switch off. One short clip a kind now and then, no loop: at most four kinds at once in the worst town.

- **The additions of 2026-12-03** (ours, the user's choices, `docs/game-additions.md`):
  - **The hours rung** (65): each game hour the world's clock passes (not one a rest, a journey or a load skips, `noise_hour_rung`), outdoors in a town with no plague, one peal of the bells (376) from the nearest temple of the town's loaded blocks, anywhere in the stream (`wild_bell_near` over `NOISE_HOUR_BELL_SEEK`; each block's first temple is found as the stream reads its bytes). It is heard toward the temple at most `NOISE_FAR` off, 0.7 near it falling to 0.3 of that at 6144 units and staying there beyond (`NOISE_HOUR_BELL_*`). With no temple loaded (most of a big city: Daggerfall's temples were within 6144 units of only 9 of its 64 blocks), a town whose map services name a temple (`exterior_services`, `MAP_SERVICE_TEMPLES`; one read of MAPS.BSA a town, kept) is heard at 0.3 from somewhere about at `NOISE_FAR`. `noise_hour_bell` decides; `check_world.c`'s `check_hour_bell_town` tests it. The user asked for every hour, day and night.
  - **Howls in the wild** (76): out of doors at night on no location's pixel, in the woodlands, the haunted woodlands, the mountains and the mountain woods (`noise_howl_climate`), the distant howl (383) on its own clock, about every 180 seconds, at 0.5 (`NOISE_WILD_HOWL_*`).
  - **Rain on the roof** (21, the engine's `Soundscape.roof`): a house's soundscape has the rain loop and two thunders and `roof` set (`sounds_scape`, `SCAPE_HOUSE`). Indoors under a roof `ambience.c` keeps the rain bed at the weather's rain times `SOUND_MUFFLE` in `SOUND_MUFFLE_WHOLE` (35 in 100), easing as ever; a storm's thunder, with no stroke to see, comes on its own clock, every 6 to 36 seconds (`ROOF_THUNDER_LEAST` to `ROOF_THUNDER_MOST`, and up to `ROOF_THUNDER_LEAST` more; the sooner the stronger the storm), muffled the same, at the outdoor thunder's volume and pan (`THUNDER_VOLUME_LEAST`, `THUNDER_VOLUME_STORM`, `THUNDER_PAN_SPREAD`, named once for both). A dungeon has no roof: the earth is not one. One loop more of the sixteen voices while it rains. Tested in `check_sound_roof` (`check_engine.c`).
  - **The haunted nights' song** (79): while `S0000977` haunts Daggerfall (its own night, 19:01 to 04:59, `outdoors_haunted`), the town's night song is the eerie piece, `GEERIE`/`FEERIE`, in any weather (`EVENT_SONG_HAUNTED`); by day, and once Lysandus is avenged and the quest ends, the night's songs are as ever.

Kept as they were, on the user's word: the storm songs, the thunder, the wind under snow, and the engine's timed noises in three dimensions. Not decided, so untouched: the day's seed outdoors, FALL.EXE's dungeon seed, night songs in dungeon grounds by day, the court's song, and the tavern's by the day.

## Not done

- **A real muffle, by MMX (an idea, not started).** Behind a wall a voice is only quieter. A wall takes the high frequencies too, and that wants a low-pass filter on the voices marked as walled. A one-pole filter works each sample from the last result, so MMX gains little; a short moving average, four samples say, has no such chain and MMX can do four 16-bit samples at a time (`paddw`, `psraw`). If the clips are about 11 kHz, four samples cuts from about 1 kHz. It needs a C version rounding alike, as the mixer's rule is bit for bit; a few samples kept per voice; and a fade across a few milliseconds when a voice goes behind a wall or comes out, or it clicks. The cost is a guess until the sound stage measures it. Filtering a copy of each clip at load was the other way, cheaper to mix but double the memory.

- Locks, bashing and picking have their sounds in the file (316, 7), not played yet.
- Enemies' own sounds. (The player's footsteps and the splash of wading are the game's since 2026-11-29: `play/input/steps.c`, `docs/game.md`.)
- A calendar: Daggerfall seeds the playlist with the day; the place's number stands in.
