# Gaps to fix or check (2026-11-27)

One list of what is open after the sessions of 2026-11-25..27. The per-system notes stay in `docs/game-later.md`; what to try on the real machine is `docs/playtest-checklist.html` (rows 102..127, and 116b). Nothing here was run on the VM yet.

## 1. Decided (2026-11-27)

- **Towns keeping their own changes: not wanted.** A town has no place row and its keep rows and ground piles are not swept; the user does not need it. Dropped from the roadmap.
- **The view's vertical range** was what "the angle feels constrained" meant, not the melee blow: the view looks up and down 80 degrees (`PITCH_LIMIT` 455, the original's was 45) and the blow's arc is the original's again.
- **HUD messages** (16 slots, 1.98 s, each row stays): good as they are.
- **The lamp halo: removed** (the light's source sits in the middle of the sprite, as in the original; ENGINE took it out in 090b772 and the lamp colours stay). Ask before adding a glow again.

## 2. Code still to do

- **Quest layer.** Magic numbers: ~270 literals left (`binding.c` 84, `journal.c` 57, `hooks.c` 41, `machine.c` 42, `resources.c` 34, `persist.c` 30, `quest.c` 23; `docs/magic-numbers-gap.md`, The quest layer). A site already in use by another quest is not redrawn; a town for a building type is drawn then checked (same towns as the original's by-service draw). `QOP_FACE_FIRST_FOE` shares the value 60 with `QOP_SOUND`.
- **Small fidelity pieces, still open:** only the wall click's real building (asked of ENGINE; the click names the nearest building). Done 2026-11-27: the guild heal's two boxes, a rest's refusals (354, 355, silent airborne), the enchanted +60 material term, any loaded hostile creature refuses a rest or journey, the yes/no box as `msgbox_render` makes it (sized to its text, centred, buttons 32 x 16 at x 112 and 176 four below the text, strict hit test: `box_button_y`). Kept: a recipe's index stays `message` 1..20, the same rand % 20 draw; the original keeps it in the stack count, which here also scales an item's weight (`describe.c`), so moving it would change weights for nothing.
- **Wanted: done.** Saved from schema 26 (`LawState.wanted_until`); a loaded game is still pursued. One game day (`WANTED_MINUTES`).
- **People.** Rider's second swing (records 10..14), riders 493..495 and the armoured looks 45/47/49/55 are not in the street; no flee. Dungeon residents with many-frame pictures used to stand on their first frame; `entbuild_animate` now sets their rate (done).
- **Where is: nothing open.** The quests' houses are in the "Quest Sites" category and the knows roll is seeded per NPC (`talk_knows`); the older note was stale.
- **Logbook.** The finished list is built (a third view, 24 ended quests kept and saved). Typed notes are the Notes view. The notes file is one for every character (`gfall\COPYFILE.DAT`).
- **Bank ship preview (later, the user's word).** A mouse-wheel zoom; the large ship is seen from 2300 (ours).
- **Arrows and bow.** The whoosh at the arrow's start is built (`SND_ARROW_WHOOSH`); no arrow sticking in a wall, no wall-hit sound.
- **Moons.** Kept above the painted treeline (0.45 rad); the user likes this cheap solution: no mask. Masser is twice Secunda (`MASSER_SIZE_RATIO`).
- **Climbing.** The eave rule and the mantle (`CLIMB_MANTLE_RISE` 160) only reach a roof top within 160 units over the head; a steep roof may still stop the climb.
- **Interiors.** The ladder (`gfall_ladder_used`) puts the player on the marker's floor with a spawn search; a house with two ladders takes the nearest marker pair.
- **Time.** `timescale` drives the game's minutes now and the weather moves with them; nothing else was checked for what a fast clock does (quests per minute are strided over 20160 runs).
- **Sound.** No trespass-music tests on the card; the bow's creak is position 452 (a 2 s clip), unheard.

## 3. To check on the real machine (the checklist rows)

102 lamp colours (Knights of the Dragon); 103 arrows in town, wilderness and dungeon; 104 the moons (engine); 105 moon phases and the calendar; 106 the player's pain voice; 107 climbing under an eave; 108 skills only after sleep or a journey, no journey with enemies near; 109 a human archer; 110 the yellow notice feed; 111 doors solid only shut (engine); 112 wanted and the second offer to surrender; 113 the bow's crosshair; 114 a ladder; 115 the smith's animation; 116b a guild counter's purchases (116, the halo, is gone with it); 117 the logbook and Copy to logbook; 118 the vampire's doll; 119 Where is, People; 120 the bank's turning ship; 121 the Affiliations box and the status screen; 122 a wall click; 123 a promotion box over the menu; 124 recipes and the potion maker; 125 the HUD message slots; 126 the list popup; 127 the mastered-skill notice.

Also by eye, with no row yet: the letters (long text, paging), the parchment text yellow, the hurt voices of both sexes, the timescale and the weather, memory with the class folk on the 233 (48 extra sprite pictures a town, unmeasured).

## 4. Rules to ask DOCUMENTER or ENGINE

- DOCUMENTER: what the original's yes/no box rectangles are (`msgbox_yes_no_rsc`); the guild menu's promotion order for a person with no service; the town's building from a wall click (the model's parent) if a cheaper way than a nearest-building search exists.
- ENGINE: a measured cost for `gfx_model_view`; a way to read a streamed model's building so the wall click is exact.
