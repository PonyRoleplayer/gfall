# GFALL: from Privateer's Hold to the full game

Status as of 2026-11-24. GFALL.EXE plays from character creation through
Privateer's Hold into the streamed world. It includes combat, magic and
crafting, towns and guild services, law, travel, curses, the quest machine,
property (houses, the ship), politics and news, the movies and the princes'
scenes, and saves that stream world state to disk. Schema 24 remembers the
mounted item. Place state is derived from seeds and swept every three
days (docs/game.md, Place state). See [game.md](game.md) for implementation
notes and [game-later.md](game-later.md) for specific gaps and what was
closed. The first-generation player was retired on 2026-11-12 at tag
`before-gfall-retire`.

**Still missing for a full game (2026-11-27):** the main story's checkpoints
(the royal audiences, the later dungeon stages and every ending have never been
played end to end: this is the biggest open risk); joystick and the moving local light; playtesting View movement in dungeon
corridors; and everything that only the 233 can say (stability, memory, frame
rate: the sessions of 2026-11-25..27 added moons, arrows in every
place, class folk, a model view in the bank and a logbook, none tried on the
card yet). The one list of what is open, with the checklist rows to try, is
[gaps-to-fix.md](gaps-to-fix.md). Deliberately later: the tutorial, EAX, a
modern indoor map, Pony97, poison vials, worn underwear in its own slot.
The lists below were written on 2026-11-16 and are partly out of date: where
they disagree, game-later.md wins.

## November 23–24 playtest

- View movement gained acceleration, normalized diagonals, air steering, wall sliding and smoother head bob. Shift sprints on foot in either control scheme. View defaults to hold and release for bows.
- Horse and cart purchases bypass pack weight, and the Transport menu supports both. Shops stock arrows and keep them separate from the player's stacks until purchase.
- Building signs and local directions use the destination's own name. Visits and NPC directions persist on the town map. Guards can pursue wanted players, and a rented-room arrival sets the player's feet on a clear floor.
- Quest fixes cover long offers, local foe placement, journal entries attached to reused quest IDs and turn-in confirmation. The travel map's Find prompt and holiday notices use parchment. Fast travel uses city gate markers, which the tester confirmed in-game.
- The tester reported mostly 60 FPS on the emulated Pentium MMX 233 and Voodoo 1 setup. Denser wilderness scenery is the next comparison. See [Flora](streaming.md#flora).

## What is still missing

### Main story and quests

- The story starts after the Hold. Both dungeon actions that set global story
  states are wired. The royal audiences, later dungeon stages and every ending
  still need checkpointed playthroughs.
- The installed 232 QBN files use 69 opcode IDs across 5,655 records. GFALL
  dispatches all of them that act in FALL.EXE: the last six (50 movie, 60
  sound, 69 cast on a foe, 85 and 86 a faction flag nothing reads, 87 respawn)
  are in. Op 38 is absent and does nothing in FALL.EXE. GFALL still skips
  unknown frame ops silently. Handler presence measures static coverage.
  Branch reachability and parity require playthroughs.
- Quest foes can persist through saves, and op 68 can pacify or release them.
  A quest foe's gear and what it carries (op 39, in its corpse) and the site selection
  (sites in use left out before the draw) were closed on 2026-11-29.
  The Where-is menu lacks its People list and some quest-specific answers.
- Letters and guild invitations are wired. The courier (op 76, Brisienna's
  letter) follows the original: in a town's streets by day, no creature alive,
  while the world runs; rest and fast travel do not deliver. The quest-minute
  pass runs once a minute of an advance (2026-11-26, `quests_for_pass`), in
  strides of minutes over QUEST_PASS_RUNS (20160) runs. The saved log has entries on parchment. The
  the logbook has its own screen, controls and copied notes page since 2026-11-26.
- Vampirism and lycanthropy have scheduled cure quests, cure opcodes and
  end-to-end tests of both adventures; the infection dreams and the crypt
  arrival are in, on the kind-9 marker nearest the start marker (2026-11-29, in a
  dungeon loaded whole too). (Racial hit effects are a creature's attacks, never the player's: built,
  also against a creature of the other team.)

### Combat, magic, and world systems

- Opposing creatures can fight, marker pacification survives reload and ends
  on damage, and random encounters cover outdoor walking or rest and dungeon
  rest. Knockback damage, the watch's recurring checks, the court's truce and
  overdue-loan penalties with collectors are built (docs/game-later.md, Combat and
  world gaps, closed).
- Equipment wear, strike enchantments, soul release, guild Identify and the
  animated inventory magic mark are in use. The Identify spell (the original's
  texts and charges) and every artifact power the decomp reads are built; the
  Skull of Corruption copies any creature. Creatures can use enchanted weapons.
  Standard creature gear is plain, as in the original.
- Daedra summoning is whole: the day's prince, the weather with the storm
  mark, the prince's quest in his FLC scene, the hostile servant on a repeat,
  the covens and their menu (ChildGard aside). Region politics, events, prices
  and news are built (play/people/politics.c; the notice boards; the rulers).
  Installed noble work already includes ordinary R0C quests from marked nobles.
- Banks have accounts and loans. Houses and ships can be bought and used (chests,
  the cabin, resting aboard, landing on the ship's marker); the bank's turning ship
  preview is built (2026-11-27). Building access follows the original's
  rules since 2026-11-29 (people by the hours, inner doors, the shut shop's shelves;
  docs/game-later.md), with the departures entry.h names; lockpick memory is saved. Street people still use the
  places layer's pool.
- The opening, death, infection and scripted movies and the princes' FLC
  scenes play (`skip_opening` in settings.cfg turns the opening off; untested on
  the 233). Joystick and the moving local light remain open. Detail currently controls texture and
  sprite quality.

### Deferred save work and target acceptance

- Saves are streamed and have no row limits (2026-11-20; docs/game.md, Saves, streamed).
  Paging other places' changes from disk instead of holding them in memory is still
  open, and matters only if a campaign outgrows the 64 MB RAM budget.
- Host tests and Win98 binary checks pass. Full-game stability, peak RAM/VRAM,
  frame pacing, outdoor encounter art loads and animated panel repaints still
  need measurement on the MMX 233/Voodoo 1. Dungeons load whole, and streaming
  them remains measured-first work. The reported crash when entering a second
  building during a watch pursuit still needs a target reproduction.
- Deliberately deferred work includes the original tutorial, P13, EAX, a modern
  indoor map and further work on Pony97.

### Target playtest still needed

Target reports drove corrections to UI sound IDs, hand-specific equipment,
pile activation, humanoid combat variants, bat flight and positional sounds.
The latest audio was reported as improved; continue verifying the complete
new-game-to-death/save/load loop on the target. See the dated follow-up sections
in [the implementation notes](game.md).

Use `build/gfall.iso` and run GFALL.EXE. The latest `make all`, host suite,
fresh-process restore and Win98 binary/stack-probe checks pass, but composed
host images do not establish Glide appearance, input behavior or target speed.

- [ ] World: leave the Hold, enter/leave a tavern, return to a changed dungeon;
      use `goto Daggerfall`, `goto Sentinel` and numeric ambiguous-name results.
- [ ] Maps/travel: M and W, town-to-travel shortcut after rebinding, markers,
      Find, filters, cautious/reckless, camping/inns, ship/foot, gold and dates;
      decline and accept the illness warning.
- [ ] Persistence: save outdoors, exit/restart/load, cross a stream-origin
      change, revisit dropped items, Recall into a dungeon and back outside.
- [ ] Creation: class scrollbar, reflex-help parchment, typed name and OK.
- [ ] Movement/HUD: bottom alignment, original direction cursors, passive hover,
      left-button steering, forward-right, vertical look, Cursor/View changes.
- [ ] Options: volume, head bob, fullscreen/HUD, binding changes and persistence
      after exiting and restarting. Inspect the readable settings file.
- [ ] Inventory: F6/HUD pack, tabs, scrolling, paper-doll selection, equip/remove,
      clothing styles, item information, gold amount and carry-limit rejection.
- [ ] Completion: worn items leave the pack list, Equip takes and equips loot,
      books can be read in the searched container, paintings show their image
      and caption, cloaks draw behind the body, arrows merge up to 199.
- [ ] Follow-up: UI clicks sound like clicks; F5/F6 open silently; books retain
      their opening/page sounds. Two one-handed swords appear in separate hands
      and each can be clicked off; a two-handed weapon clears the other hand.
- [ ] Sheet: F5/portrait, name, attributes, all four skill groups and scrolling.
- [ ] Spellbook: open through Use and its shortcuts, reorder/delete, store the
      book and recover it; contents must remain attached to that same book.
- [ ] Spellbook completion: rename, left/right icon cycling, effect/subtype
      help and its Page Up/Down, dragging/repeating scrollbar controls, and
      edited names/icons after a restart. Delete is immediate in the original.
- [ ] Books: multiple titles, page arrows, Page Up/Down, Go To Page, sound and
      returning to inventory; check text clipping and parchment on the card.
- [ ] Treasure: activate within reach, reject through-wall activation, empty and
      reopen without a reroll, drop/take items and gold, remove an emptied pile.
- [ ] Combat: both hands, six swing directions, bows/ammunition, damage and
      equipment wear; humanoids retain their sex through hurt and shooting poses.
- [ ] Flight/audio: bats stay on the correct storey around stairs; voices, hits,
      arrows and corpse falls attenuate with distance and walls.
- [ ] Rest: campfire and key, timed rest, until healed, loiter, Stop/Escape,
      nearby-enemy rejection, recovery totals and saved elapsed game time.
- [ ] Doors: Grab difficulty message, Steal picking, a failed attempt refusing
      retries at the same skill, melee bashing, magical-lock refusal, and picked
      doors remaining unlocked after closing, saving and restarting.
- [ ] Teleporters: touch and by-hand arrivals, crouch, retained facing/look,
      paired-pad arrival guard, save pose and no arrival leaking across a load.
- [ ] Encounters and teams: wilderness and settlement spawns, dungeon rest
      interruption, loot and slot reuse, allied combat, and pacification across
      damage and a reload.
- [ ] Enchanting: animated marks in both inventory columns and worn accessory
      slots, paid guild identification, and hostile soul release after a break.
- [ ] Story: leave the Hold, receive Brisienna's letter, run the royal audiences
      and both dungeon switches, and checkpoint each ending route.
- [ ] Death: Load, cancel loading, return to title/new game with no saves, Quit;
      dead saves cannot be written and older dead saves fail with an explanation.
- [ ] Save/restart/load: preserve equipment, styles, names, quantities, gold,
      spell order/deletions, emptied treasure, dropped piles, position and doors.
- [ ] Repeated screen changes, saves/loads, focus changes and a longer session:
      no stuck input, crashes, growing memory use or degraded frame rate.

Measure RAM/VRAM use, loading time and frame rate on the MMX 233/Voodoo 1 as
content grows. Full-game performance and long-session stability remain open.
Prioritize story progression and reproducible target regressions. Run the new
encounter and enchanting paths alongside the main-story checkpoints. When
the deferred save work resumes, address the world capture failure first.

### Engineering follow-up

- Split the large app adapter and character-creation controller by responsibility
  while preserving their source-derived behavior and existing interaction tests.
- Reduce remaining duplicate selections between the borrowed place builder and
  GFALL rules; sprite variants now have one source, the selected walking archive.
- Measure RAM/VRAM, loading and crowded combat on the target before increasing
  object limits, place size or eager combat-art loading.
- Extend the save schema and fresh-process tests with each new persistent system.

## Objective and authority

Reproduce Daggerfall 1.07.213's game behavior on the existing Win98/Glide engine,
using `/home/shade/git/daggerfall-decomp` as the source for original rules,
control flow, UI geometry, data layout and event order. Its byte-matched output
is a much stronger reference than a second implementation. This does not make
GFALL a byte-matched executable or make the translated C pointer casts portable.

Use `src/hand` and `src/lifted` together, resolving names through `config/names.csv`
and `config/symbols.txt`. When a lifted expression, sign, pointer or unit is
ambiguous, check the matching original instruction and run the original game.
Do not use the older `daggerfall/decompiled` tree as authority. DFU-derived
shared readers are useful infrastructure; their gameplay interpretations do not
settle disagreements with FALL.EXE.

Keep the engine responsible for Glide, platform input, generic collision,
geometry, sound output and resource budgets. GFALL owns the player, time-driven
rules, objects, screens, interactions and quests. Adapt XnGine calls at that
boundary; do not import XnGine's renderer or DOS platform implementation.

## Milestone 0 — correct the baseline reported on the target

All five reports are release blockers for this milestone. Preserve the HUD's
working art and fix its placement and input geometry.

1. **Class-list scrollbar.** `paint_class_list` currently paints the window and
   rows without a movable thumb. Reproduce `support.c`'s `list_popup_open` and
   `picklist.c`'s track/thumb calculation, arrows, held repeat, page clicks and
   dragging. Give the custom-class skill/special pickers the same list widget.
   Check empty/short/exactly-full/overflowing lists, first and last rows, and
   double-click acceptance. Acceptance: reach Custom by mouse, drag back to Mage,
   and see the highlight, thumb and selected class agree.
2. **Parchment behind reflex help.** `paint_reflex` currently draws TEXT.RSC 307
   directly over the map. Reproduce the message-box border style, wrapping,
   background, placement flags and lifetime used by `generate.c` and
   `msgbox_render` (`src/hand/func_0003DCF4.c`, `src/lifted/text.c`). This is a
   reusable message-box primitive, including the original positioning around
   the reflex selector. Acceptance: readable text entirely on the correct
   parchment; no overlap with the selector or OK; screenshot compared to FALL.EXE.
3. **HUD and mouse schemes.** The HUD currently uses the menu's centered
   320x200 letterbox transform, leaving a gap below the bar. Establish separate
   menu, world-view and bottom-anchored HUD rectangles. Use the same geometry
   for drawing, pointer conversion, hit testing, steering cells and activation
   rays. Audit `hud_draw`, `hud_update`, `intrface_set_regions`,
   `player_mouse_look` and the Cursor/View option before choosing defaults.
   Cursor mode requires the left mouse button for steering; hovering is passive.
   View mode has its own freelook/cursor activation behavior. Reproduce each scheme and its
   transitions rather than treating all edge steering as correct or deleting
   it globally. Acceptance: the intended scheme feels right on the target,
   the bar meets its intended screen edge, and hovering/clicking the HUD never
   moves the player. Verify both schemes, fullscreen/HUD toggles and focus loss.
4. **Forward-right goes left.** Confirmed in `move_frame`: regions 0 and 2
   take the same negative-turn branch. Separate the right-hand branch and
   compare every steering handler with `intrface.c` and the named hand units.
   Acceptance: all nine regions, key combinations and strafes give the right
   displacement and heading; left/right cases mirror each other at several yaws.
5. **Vertical mouse look is inverted.** The current movement code adds the
   platform's downward-positive delta to the engine's upward-positive pitch.
   Translate signs at the boundary and audit horizontal look, recentering,
   limits and Home as well. Acceptance: mouse up looks up, down looks down,
   and toggling schemes does not jump or reverse the camera.

Tests must exercise actual movement/camera results and rendered geometry, not
just return the expected region numbers. Use a flat test scene to isolate sign
errors from dungeon collision. Add hit-test/ray checks at HUD and viewport
boundaries. Capture 640x480 target screenshots and a short repeatable input
sequence for comparison with the original. Keep the existing stack-probe check.

## Dependency order

```mermaid
flowchart TD
    A[0: Correct creation UI, HUD and controls] --> B[1: Persistent game state and event contracts]
    B --> C[2: Inventory, character sheet and saves]
    C --> D[3: Combat, creatures and dungeon survival]
    D --> E[4: Spellbook, casting and effects]
    E --> F[5: Leave the Hold, world and travel]
    F --> G[6: People, commerce and law]
    G --> H[7: Guilds, progression and afflictions]
    H --> I[8: Quest interpreter and generated quests]
    I --> J[9: Main quest and story branches]
    J --> K[10: Remaining systems and presentation]
    K --> L[11: Full-game target acceptance]
```

Each milestone should be split into small changes with a playable scenario.
The contracts and test harness begin early; the diagram orders the playable
milestones, not a requirement to postpone all quest design until milestone 8.
No calendar estimate is assigned before the first few target-accepted slices.

## 1 — establish the game state that later features can keep

Source entry points: `main.c`, `init.c`, `object.c`, `objcode.c`, `objlib.c`,
`keys.c`, `support.c`, `options.c`, `char.c`; `include/records.h` and `docs/state.md`.

- Expand the current small `CharacterState` into the state original gameplay needs:
  base/current attributes, skill values and uses, class restrictions/specials,
  equipment, vitals, identity, reputations, affiliations, effects and conditions.
- Introduce stable object identities and ownership/container relationships.
  Explicitly map original record IDs to engine entities/usables; never persist
  engine pointers or make a texture/entity slot serve as a game identity.
- Define place identity, global and local clocks, timer units, pause behavior,
  mode/modal ownership, and explicit random-generator state. Separate UI random
  draws from simulations only if the original does; allow recording and replay.
- Establish events for activation, item transfer, hit/kill, elapsed game time,
  NPC meeting, faction contact and spell use, with order checked against callers.
- Finish creation's remaining semantics: racial/class traits, all biography
  effects and history, custom restrictions/costs, real starting inventory and
  spell contents. Do not lose unimplemented fields at the boundary.
- Restore the full original key-action set and saved controls, including F5/F6,
  instead of permanently borrowing unrelated engine actions for GFALL keys.
  Request a generic engine input addition only if the current API cannot carry it.

Acceptance: two independently created characters retain their complete state;
recorded input and random state replay the same rules outcomes; modal screens
and focus loss do not advance the world or leak input.

## 2 — inventory, character sheet and durable saves

Source entry points: `inven.c` and companion units, `equip.c`, `char.c`, `sheet.c`,
`book.c`, `loadsave.c`, `options.c`, `parse.c`, `kludge.c` starting equipment.

- Build real item/container records: material, condition, weight, stack counts,
  clothing variants, gold, letters of credit, equipment restrictions and slots.
- Implement the original inventory, paper doll, info text, equipping/removing,
  dropping and taking items, corpses/containers, gold transfer and readable books.
- Implement the sheet, skill groups, affiliations/history access and text macros
  needed by these screens. Shared list/message-box primitives come from milestone 0.
- Make title and Options Save/Load functional. Persist IDs, ownership, player,
  place changes, random/time state and movers; restore references after loading.
  Use GFALL's own versioned saves under `gfall/saves`, with explicit rejection
  of unsupported versions. DOS Daggerfall save compatibility is out of scope.
- Add each later system to save round trips when introduced, not at the end.

Acceptance: create, equip, move an item to a container, save, quit the process,
reload, and recover identical possessions, vitals, position and opened doors.
A failed write preserves the previous save. No active placeholders on these screens.

## 3 — combat, creatures and a survivable dungeon

Source entry points: `weapons.c`, `damage.c` and companion units, `monster.c`,
`moninit.c`, `click.c`, `steal.c`, `rest.c`, `links.c` and named hand functions.

Built and host-tested on 2026-11-08: active hands and original CIF art,
directional melee/unarmed gestures, hit frames, Speed timing, bows, carried
ammunition, swept/visible arrows, original to-hit/damage/material/armor rules,
weapon and armor wear, creature ASCR attack events, hurt/blood, basic pursuit,
player damage/death recovery and persistent, lootable corpses. Armed creatures
carry the original equipment tiers. A fresh-process title Load test preserves
a real Hold kill and its visible corpse. See docs/game.md, Weapons and dungeon
combat, for source functions, timing adaptations and explicit boundaries.
Target pointer/sprite/sound/performance acceptance remains pending.

The follow-up playtest repairs add drawn-weapon pickups, creature floor/sweep
fixes, positional creature voices, MIDI startup, class confirmation sound,
spellbook underlays and correctly fitted inventory icons. Death offers Load,
title/new game and Quit, with dead saves refused. `tgm` protects vitals and gives
certain reachable hits. Breath simulation is now implemented; spellcasting remains.

- Original sensing, turning and wall navigation now run on engine bodies with
  ASCR strike events. Creature casting and ordinary disease hit effects are
  connected. Complete curse hit effects.
- Finish enchantment/artifact strike effects, collision damage from knockback,
  original human/guard special initialization and the original death movie.
- Lockpicking/bashing, teleport arrivals, ordinary action triggers/effects,
  concurrent motion chains and alert reactions are host-tested. Keys follow the
  original unused-slot check. Magical Open/Lock and spell/poison/disease traps
  are connected. Finish secret doors, combination actions and quest effects.
- Rest encounters, six-hour skill advancement/level allocation, minute fatigue,
  wall-contact climbing and swimming/breath/drowning are built and host-tested.
  Complete curse updates and other condition/guild effects; accept
  climbing ledges and survival controls on the target.

Acceptance: a new martial character fights, loots, rests, dies/reloads and
reaches the Hold exit. Re-entering or reloading cannot resurrect kills or
regenerate opened treasure accidentally. Compare deterministic combat cases
with original function results and target-test crowded combat.

## 4 — magic and active effects

Built and host-tested: original cost formulas, up-front payment, school use,
ready/cast/recast/abort; self, touch, ranged and area targets; six-frame hands,
elemental missiles/bursts and spatial sounds; damage/heal/attribute effects,
resistance, shields, reflection/absorption, paralysis/cures, invisibility,
regeneration, mobility flags, pacification, Soul Trap, dispels, Open/Lock and
same-place Recall. Creature spell lists, costs and cast poses are connected.
Timed effects, missiles, spent creature magicka and the Recall anchor survive
save/load. The ordinary 17 diseases and 12 poisons use extracted original data,
minute/day ticks, onset, drain, recovery and cures. Inventory drugs use their
original poison types. See [source details and limits](game.md#magic-and-ailments--2026-11-09).

Deferred to milestone 7, after people and guild services: spell making/buying,
enchantments/magical items, artifacts and potions/recipes. Do not build these
as standalone services during dungeon magic work.

Remaining here: Detect/Identify presentation; special curse infection/transformation systems;
cross-place Recall; original moving local lighting instead of the ambient
adaptation. Several spell handlers are stubs in the original itself; do not
invent behavior for them. Owned spell icon/name propagation into active spell
instances still needs completion.

Acceptance on the target: exercise each element's hands/missile/burst/audio,
touch aiming, area damage and walls, mobility spells, timed buffs/cures, monster
casts, Open/Lock, Recall and interrupted Rest. Check RAM/VRAM and crowded-combat
frame times on the MMX233. No target acceptance is claimed by host checks.

## 5 — the Hold exit, other places and the wider world

Source entry points: `maplogic.c`, `maploads.c`, `tamriel.c`, `travel.c`,
`region.c`, `mplace.c`, `automap.c`, `sky.c` and their companion/hand units.

First slice implemented: passages, world streaming, building return positions,
`goto`/`where`, map presentation and discovery, original ordinary-journey sums,
outdoor saved places/drops and cross-place Recall. The items below remain the
full milestone's acceptance scope, rather than a claim that all world systems
are finished.

- Implement dungeon/outdoor/building transitions and return positions, then
  persistent per-place changes and world coordinates across stream-origin moves.
- Audit shared RDB/RMB placement, doors, encounter draws, climates and terrain
  against the original. Preserve the existing efficient builders where they
  match; record differences and resolve them at the smallest legal layer.
- Implement dungeon and town automaps, discovered geometry, player markers,
  labels, notes and map interactions; then the province/world travel maps.
- Add travel modes, time, costs, encounters and interruption; horses, carts,
  the wagon and ship travel/access rules. Streamed unloading must preserve
  game objects, quest bindings and dropped/stored items without pointer leaks.
- Match calendar, daylight, weather and music decisions while the engine owns
  their display/output. Verify long journeys and rest use the same time rules.

Acceptance: leave the Hold, reach a town, enter a building, return, travel to a
second region and revisit the first place with its state intact after a reload.
Measure town/dungeon transitions and world memory on the 64 MB machine.

## 6 — people, commerce and law

Source entry points: `people.c`, `talk.c` and companions, `rumor.c`, `click.c`,
`trade.c`, `bank.c`, `tavern.c`, `crime.c`, `steal.c`, `faction.c`, `parse.c`.

- Add pedestrians and standing NPC roles, identities, schedules/access rules,
  portraits, dialogue tones, topics, directions and copied dialogue notes.
- Implement building services, shops/shelves, stock generation, haggling,
  sale, repairs, theft, fencing, food, drink and tavern room rental/expiry.
- Implement regional banks, deposits, loans, repayment/default and letters of
  credit; distinguish coins, total spendable wealth and carried weight.
- Add witnessed crimes, guard alarms/pursuit, surrender, trials, penalties and
  prison; preserve legal/social/faction reputations and invitations separately.

Acceptance: obtain directions, buy and sell through original screens, rent a
room, use a bank in two regions, and follow both a successful theft and an
arrest/trial through save/load. Verify NPC behavior and nearby guards on target.

## 7 — progression, guilds and afflictions

Source entry points: `sheet.c`, `char.c`, `guilds.c`, `faction.c`, `disease.c`,
`rest.c`, `runspell.c`, skill advancement hand functions and the calendar callers.

- Add skill-use accumulation, advancement checks, level-up and derived vitals,
  preserving reflex/class modifiers and the distinction between base and buffs.
- Implement guild joining, eligibility, ranks, training, reputation changes,
  faction relations and member services, including temple healing/cures.
- Implement poison, disease, vampirism and both lycanthropy forms, their
  incubation, calendars, immunities, transformations, feeding, sunlight and cures.
- Connect legal rest, holidays, service availability, travel and timed conditions.
- After people, dialogue/service dispatch and guild membership/rank permissions
  work, implement spell making/buying, enchanting and potion systems through
  their original providers. Include magical-item effects, potion use, recipes,
  ingredients and brewing in this integration, with the original service
  restrictions, prices and save coverage. These systems are deferred here by
  the user; they are not prerequisites for completing dungeon spellcasting.

Acceptance: advance a character by actual uses, join/rank in a guild, contract
and cure an illness, and replay transformation/sunlight cases with controlled
calendar time. Once guild providers are available, exercise spell making,
enchanting and potion services through actual NPC interactions. Conditions,
memberships and crafted items survive a process restart.

## 8 — quest interpreter and generated quests

Source entry points: `quests.c`, `qinit.c`, `qcom.c`, `qkey.c`, `qmisc.c`,
`logbook.c`, `parse.c`, faction/region/NPC event callers and named hand dispatchers.

- Inventory every opcode, condition and event present in the shipped QBN/QRC
  corpus. Track implemented and exercised coverage; report unsupported commands
  explicitly instead of silently treating them as successful no-ops.
- Implement quest resources, variables, clocks, random choices, messages,
  spawning/binding, placement, objective state, rewards, failure and cleanup.
- Bind quest ownership to stable game object IDs and place identities. Objects
  and deadlines must survive unloading, travel, rest and save/load.
- Add the real logbook and text-macro expansion, guild/NPC quest selection,
  offers, directions, quest items and delivery/kill/escort interactions.
- Enable `quests_start_initial` and the Hold/tutorial/initial quest chain once
  their required actions work. Introduce delivery, kill, timed and multi-place
  guild quests as progressively broader end-to-end tests.

Acceptance: finish and fail representative quests from each supported family,
including a save midway and a deadline crossed while traveling. Clean up all
owned objects and dialogue when a quest ends. Corpus coverage is auditable.

## 9 — the main quest and story branches

Use the same quest interpreter as generated quests; do not hardcode a second
story engine. Trace the shipped initial/main-quest files, quest selection and
story callbacks through original source and original-game snapshots.

- Implement the letters, audiences, faction/political prerequisites, unique
  NPCs, artifacts, staged dungeons and timed story events.
- Audit all branch prerequisites, mutually exclusive states and endings.
- Add story/location-specific actions only after identifying the original call
  or opcode that owns them. Recheck quest placement in large special dungeons.

Acceptance: complete the main quest through each ending path with checkpoint
saves, then verify representative optional/main-quest interactions and failures.
Original-game ending snapshots are reference cases, not proof of the entire path.

## 10 — close the remaining game and presentation surface

Source entry points include `potions.c`, `itemmakr.c`, `spells.c`, `pickbook.c`,
`guilds.c`, `inven.c`, `loadsave.c`, `intro.c`, `pflc.c` and relevant hand units.

- Audit the spell making, enchantment and potion systems implemented after
  people/guilds in milestone 7; finish repairs and remaining service restrictions.
- Finish owned houses and ships, stored contents, transport/wagon edge cases,
  books, histories, affiliations, remaining menus and full saved configuration.
- Add the opening/book/emperor sequences, videos/animation, dialogue/audio and
  ending presentation through format readers and engine frame/audio output.
- Complete GFALL save coverage for every implemented system, including failure
  recovery and explicit rejection of unsupported versions. Preserve named schema
  fields; no DOS save-layout or import/export contract is required.
- Audit every reachable original gameplay entry against the feature inventory.
  Classify dead code and unsupported hardware drivers separately from missing
  gameplay. Add absent features discovered by that audit to named slices.

Acceptance: crafting and ownership loops work across travel and GFALL saves;
no promised menu remains a stub. Deliberate gameplay deviations are documented
with their source references.

## 11 — full-game acceptance on the intended machine

Testing and performance checks run throughout the milestones, not only here.
This is the final combined gate:

- Run complete new-game, dungeon, town, travel, social, guild, crafting,
  transformation, side-quest and main-quest scenarios on Win98/86Box and the
  intended hardware where available. Check prolonged play and repeated loads.
- Keep PE32/80386/subsystem/import/no-SSE checks, runtime Glide loading and the
  final-binary stack-probe regression check. Native tests cannot certify this.
- Measure peak RAM, texture residency, load times, frame pacing and worst
  combat/town/quest scenes on the Pentium MMX 233, 64 MB, Voodoo 1 and AWE64.
  Establish measured budgets early; do not claim performance from host results.
- Bound caches/object counts, stagger distant simulation and background uploads,
  and avoid per-frame allocation. Optimizations must preserve tested rules and
  event ordering. Fix leaks and save corruption before cosmetic optimization.
- Ship a reproducible ISO, configuration/data instructions, save-compatibility
  statement and explicit remaining deviations. Never package glide2x.dll.

## Working method and repository boundaries

For each slice: identify original entry points and data; capture a small
reference scenario; define game state and engine calls; implement; run meaningful
native tests; cross-build and inspect the final PE; compare composed screens;
then target-test the behavior before marking it target-accepted.

Keep an evidence note linking source functions/addresses, a saved state or seed,
input sequence, expected result and actual GFALL result. Original-game scenarios
can use the decomp's `tools/fallplay.py`, `tools/fallemu.py` and
`tools/scenarios/newgame.txt`; they run in that checkout without editing it.
Compare fixed-step/deterministic rule results rather than assuming both engines
consume wall-clock frames or random numbers identically.

Keep Daggerfall's rules in `src/game/dagger/` under the existing layer
boundaries. The subsystem adapters in `apps/gfall/` connect the app to the
game. Reuse existing readers. Put original-derived data in the owning table
with source addresses and typed schemas where the record system is used.

Use existing engine facilities first. If a capability is truly missing (for
example a world viewport or collision observation), specify the smallest generic
API and its test in a separate change. No game rules enter the engine. Leave
GFALL, viewers, PONY97 and other checkouts alone unless a shared fix is separately
necessary. Do not commit or push this roadmap or implementation without a request.

Continue the remaining dungeon/combat work and **milestone 4** magic integrations,
while resolving new target regressions first. Spell making/buying, enchantments
and potion systems must wait for people and guild services in milestone 7. Session saves,
inventory/equipment, the sheet, spellbook items, readable books, Hold/corpse loot,
basic melee/ranged combat, Rest and death recovery are implemented and
host-tested, with fresh-process restore coverage. Target-test the latest pile
clicks, humanoid poses, bat flight, audio and Rest before treating them as
accepted. Magic/enchantment/potion integrations, curses, biography, maps and
the wider world, people/services/law, guilds and quests remain. Keep the opening
missing-work list current as each system lands. None of this marks the full game
complete.
