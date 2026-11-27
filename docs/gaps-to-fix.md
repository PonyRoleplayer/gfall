# Gaps to fix or check (2026-11-27)

One list of what is open after the sessions of 2026-11-25..27. The per-system notes stay in `docs/game-later.md`; what to try on the real machine is `docs/playtest-checklist.html` (rows 102..127, and 116b). Nothing here was run on the VM yet.

## 1. Waiting on a decision

- **Towns keeping their own changes.** A town has no place row (dungeons have: `PlaceRow`, `place_sweep`): its keep rows and ground piles are not swept and its seeds use the current epoch. Needs the user's go-ahead (a larger change: rows for towns, what to sweep, save schema).
- **The melee arc.** The player's blow lands within 56 degrees either side (`PLAYER_MELEE_ARC` 320 of 2048; the original's 35). Assumed to be what "the angle feels constrained" meant; if it was the camera's field of view, say so.
- **HUD messages.** Now the original's: 16 slots, 1.98 s, each row stays. Much shorter than the old 7 s feed; if it reads too fast, lengthen `MSG_LIFE` (`play/ui/msg.h`).
- **The lamp halo.** Built small and cheap (`lampglow` 2, `lampglowsize` 32; engine, `docs/lighting.md`). Does it read as lit, and does the Voodoo mind? Tune on the card.

## 2. Code still to do

- **Quest layer.** Magic numbers: ~270 literals left (`binding.c` 84, `journal.c` 57, `hooks.c` 41, `machine.c` 42, `resources.c` 34, `persist.c` 30, `quest.c` 23; `docs/magic-numbers-gap.md`, The quest layer). A site already in use by another quest is not redrawn; a town for a building type is drawn then checked (same towns as the original's by-service draw). `QOP_FACE_FIRST_FOE` shares the value 60 with `QOP_SOUND`.
- **Small fidelity pieces** (DOCUMENTER's tables, `game-later.md`, "Small gaps"): the guild heal's two boxes are one (350 then 403); the recipe's index as the stack count (rand % 20); the material roll's enchanted +60 (the game makes enchanted items elsewhere); the yes/no box's exact rectangles; the wall click names the nearest building, not the model's parent; "enemies nearby" for a rest or a journey is a radius of ours (the original counts every creature loaded); a rest's refusal texts and order.
- **Wanted.** The state is not saved (`law_wanted`); a second watch after loading a save is not sent until a new crime. One game day (`WANTED_MINUTES`).
- **People.** Rider's second swing (records 10..14), riders 493..495 and the armoured looks 45/47/49/55 are not in the street; no flee; dungeon residents (`dunstream.c`) are built without the animation rate (the smith's fix was for buildings only).
- **Where is.** The quests' houses are not in the Places list; the knows roll's fixed per-NPC seed is ours.
- **Logbook.** Quest entries end with their quest (FALL.EXE has no finished list); Daggerfall Unity's Finished and Notebook views and typed notes are not built. The notes file is one for every character (`gfall\COPYFILE.DAT`).
- **Bank ship preview.** The `-`/`=` zoom keys are not built; the large ship is seen from 2300 (ours).
- **Arrows and bow.** No whoosh in flight, no arrow sticking in a wall, no wall-hit sound (the original is silent; Daggerfall Unity plays one).
- **Moons.** Kept above the painted treeline (0.45 rad); a per-direction ridge (`sky_ridge`) or a mask is possible later. Masser is twice Secunda (`MASSER_SIZE_RATIO`).
- **Climbing.** The eave rule and the mantle (`CLIMB_MANTLE_RISE` 160) only reach a roof top within 160 units over the head; a steep roof may still stop the climb.
- **Interiors.** The ladder (`gfall_ladder_used`) puts the player on the marker's floor with a spawn search; a house with two ladders takes the nearest marker pair.
- **Time.** `timescale` drives the game's minutes now and the weather moves with them; nothing else was checked for what a fast clock does (quests per minute are strided over 20160 runs).
- **Sound.** No trespass-music tests on the card; the bow's creak is position 452 (a 2 s clip), unheard.

## 3. To check on the real machine (the checklist rows)

102 lamp colours (Knights of the Dragon); 103 arrows in town, wilderness and dungeon; 104 the moons (engine); 105 moon phases and the calendar; 106 the player's pain voice; 107 climbing under an eave; 108 skills only after sleep or a journey, no journey with enemies near; 109 a human archer; 110 the yellow notice feed; 111 doors solid only shut (engine); 112 wanted and the second offer to surrender; 113 the bow's crosshair; 114 a ladder; 115 the smith's animation; 116 lamp halos (engine), 116b a guild counter's purchases; 117 the logbook and Copy to logbook; 118 the vampire's doll; 119 Where is, People; 120 the bank's turning ship; 121 the Affiliations box and the status screen; 122 a wall click; 123 a promotion box over the menu; 124 recipes and the potion maker; 125 the HUD message slots; 126 the list popup; 127 the mastered-skill notice.

Also by eye, with no row yet: the letters (long text, paging), the parchment text yellow, the hurt voices of both sexes, the timescale and the weather, the lamp halo's cost (`prof`), memory with the class folk on the 233 (48 extra sprite pictures a town, unmeasured).

## 4. Rules to ask DOCUMENTER or ENGINE

- DOCUMENTER: what the original's yes/no box rectangles are (`msgbox_yes_no_rsc`); the guild menu's promotion order for a person with no service; the town's building from a wall click (the model's parent) if a cheaper way than a nearest-building search exists.
- ENGINE: measured costs for the halo and `gfx_model_view`; a way to read a streamed model's building so the wall click is exact.
