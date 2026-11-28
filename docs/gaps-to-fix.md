# Gaps to fix or check (2026-11-27)

One list of what is open after the sessions of 2026-11-25..27. The per-system notes stay in `docs/game-later.md`; what to try on the real machine is `docs/playtest-checklist.html` (rows 102..127, and 116b). Nothing here was run on the VM yet.

## 1. Decided (2026-11-27)

- **Towns keeping their own changes: not wanted.** A town has no place row and its keep rows and ground piles are not swept; the user does not need it. Dropped from the roadmap.
- **The view's vertical range** was what "the angle feels constrained" meant, not the melee blow: the view looks up and down 80 degrees (`PITCH_LIMIT` 455, the original's was 45) and the blow's arc is the original's again.
- **HUD messages** (16 slots, 1.98 s, each row stays): good as they are.
- **The lamp halo: removed** (the light's source sits in the middle of the sprite, as in the original; ENGINE took it out in 090b772 and the lamp colours stay). Ask before adding a glow again.

## 2. Code still to do

- **Quest layer.** Magic numbers: ~270 literals left (`binding.c` 84, `journal.c` 57, `hooks.c` 41, `machine.c` 42, `resources.c` 34, `persist.c` 30, `quest.c` 23; `docs/magic-numbers-gap.md`, The quest layer). A site already in use by another quest is not redrawn; a town for a building type is drawn then checked (same towns as the original's by-service draw). `QOP_FACE_FIRST_FOE` shares the value 60 with `QOP_SOUND`.
- **Small fidelity pieces: all done 2026-11-27** (the guild heal's two boxes, a rest's refusals, the enchanted +60, the yes/no box, the wall click's real building). Kept as ours: "enemies nearby" is a radius (`ENEMIES_NEAR`; the original's any-creature-loaded rule was tried and taken out the same day, it made the streamed hold unrestable), and a recipe's index stays `message` 1..20 (the stack count also scales weight here).
- **A guild person with no service (open, small).** FALL.EXE (`guild_service_dispatch`, hand/run_0006DC35.c 203..217; DOCUMENTER 2026-11-28): the promotion, demotion or expulsion box shows first, then `npc_talk` opens the talk window at once, with no guild menu. Ours shows the box alone and the person has to be clicked again to talk (`gfall_hall_enter`, `apps/gfall/people/services.c`). With a service ours is already the original's: the box, then the menu.
- **Wanted: done.** Saved from schema 26 (`LawState.wanted_until`); one game day (`WANTED_MINUTES`). A chase is kept too (schema 28, `LawState.pursuers`): the guards on the player's heels at the save are made again near the player after the load (`law_restored`, `pursuit_resume`), outdoors, within `PURSUIT_RESUME_SECONDS` of the street filling. Where they stood is not kept.
- **People.** Rider's second swing (records 10..14), riders 493..495 and the armoured looks 45/47/49/55 are not in the street; no flee. Dungeon residents with many-frame pictures used to stand on their first frame; `entbuild_animate` now sets their rate (done).
- **Where is: nothing open.** The quests' houses are in the "Quest Sites" category and the knows roll is seeded per NPC (`talk_knows`); the older note was stale.
- **Logbook.** The finished list is built (a third view, 24 ended quests kept and saved). Typed notes are the Notes view. The notes file is one for every character (`gfall\COPYFILE.DAT`).
- **Bank ship preview (later, the user's word).** A mouse-wheel zoom; the large ship is seen from 2300 (ours).
- **Arrows and bow.** The whoosh at the arrow's start is built (`SND_ARROW_WHOOSH`); no arrow sticking in a wall, no wall-hit sound.
- **Moons.** Kept above the painted treeline (0.45 rad); the user likes this cheap solution: no mask. Masser is twice Secunda (`MASSER_SIZE_RATIO`).
- **Climbing.** The mantle (`CLIMB_MANTLE_RISE` 160) is tried first now and only where a body fits; it reaches a top within 160 units over the head. A narrow eave no longer drops the climber (2026-11-28, checklist row 131). A cornice too narrow to stand on is stepped round by the bumps, untested on real buildings.
- **Interiors.** The ladder (`gfall_ladder_used`) puts the player on the marker's floor with a spawn search; a house with two ladders takes the nearest marker pair.
- **The clock stopped after a court case (VM, 2026-11-28; not reproduced on the host).** Minutes pass in the world's mode only, so a screen mode left on the stack stops them for good. Cause not found. A guard in the frame (`state_mode_settle`, where no screen is up) puts the world's mode back and logs `state: mode N was left on...`: if the line shows in the console, send it: the number names the screen that leaked.
- **Memory in the places loaded whole (2026-11-28, host numbers; VM row 132).** The creatures' action sheets are read on demand (`hold_action_art_step`, docs/entities.md), a sheet's frames and a sprite's raw pixels are given back once its square exists (ENGINE, `texture_drop_raw`), and the TEXTURE files kept are capped at 2 MB (`HOLD_TEXTURE_FILE_BYTES`). Place heap at the door: Castle Daggerfall 40.1 to 11.8 MB, Wayrest's palace 32.6 to 11.0, Sentinel's 33.9 to 10.9, Privateer's Hold 29.8 to 9.5, the dungeon with the most creatures (region 1, index 223) 45.6 to 8.9; about 10 MB more is kept outside the place. It grows again with the kinds met and falls only when the place closes. Still open: the encounter kinds no placed creature shares are read whole at the door; streaming dungeons by block stays the fallback if the VM still pages.
- **Time.** `timescale` drives the game's minutes now and the weather moves with them; nothing else was checked for what a fast clock does (quests per minute are strided over 20160 runs).
- **Sound.** No trespass-music tests on the card; the bow's creak is position 452 (a 2 s clip), unheard.

## 3. To check on the real machine (the checklist rows)

102 lamp colours (Knights of the Dragon); 103 arrows in town, wilderness and dungeon; 104 the moons (engine); 105 moon phases and the calendar; 106 the player's pain voice; 107 climbing under an eave; 108 skills only after sleep or a journey, no journey with enemies near; 109 a human archer; 110 the yellow notice feed; 111 doors solid only shut (engine); 112 wanted and the second offer to surrender; 113 the bow's crosshair; 114 a ladder; 115 the smith's animation; 116b a guild counter's purchases (116, the halo, is gone with it); 117 the logbook and Copy to logbook; 118 the vampire's doll; 119 Where is, People; 120 the bank's turning ship; 121 the Affiliations box and the status screen; 122 a wall click; 123 a promotion box over the menu; 124 recipes and the potion maker; 125 the HUD message slots; 126 the list popup; 127 the mastered-skill notice.

Also by eye, with no row yet: the letters (long text, paging), the parchment text yellow, the hurt voices of both sexes, the timescale and the weather, memory with the class folk on the 233 (48 extra sprite pictures a town, unmeasured).

## 4. Rules to ask DOCUMENTER or ENGINE

- DOCUMENTER: nothing open. Answered: the yes/no box (2026-11-27: no fixed rectangle, sized to its text and centred at 160,100 in 22 x 22 SPOP.RCI tiles, YES at x 112 and NO at x 176 four pixels under the text; built) and the promotion order for a person with no service (2026-11-28: section 2, not built yet).
- ENGINE: a measured cost for `gfx_model_view`.
