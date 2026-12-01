# Street talk during events: the integration (2026-11-30, built)

How the street's talk changes when something is happening: a war, a plague, a killing the town saw, the watch out hunting. It joins two systems, each documented and built on its own:

- `docs/game-events.md`: the region events (war, plague, famine, witch burnings, a crime wave, a persecuted temple);
- `docs/game-street-talk.md`: townspeople, the watch and the adventurers talking to each other, read at their sprites.

**This is built only once both are in place**, the user's word: "I'd first document the basic system, then another document for integration. Integration cannot be done until both systems are in place." Neither of the two waits for this one, and neither changes for it beyond the two small hooks in section 3.

None of it is FALL.EXE's. Every line is FALL.EXE's own TEXT.RSC; no new prose. It is the user's design, written by DOCUMENTER, built by GAME the same day, after both systems (slice 4; the build status below). Every number marked "proposal" is a starting value to tune: built, each is a named constant in the integration's header with its reason.

## Build status

| Slice | What | Status |
|---|---|---|
| 4 | `talkevents.c`: the modifiers by event (5), the killing remembered (6.2), the hunt's sight rule (6.3) | **built**, main `9a82267` (`play/people/talkevents.c`, `overheard.c`'s `mods_follow` and hunt; reviewed by DOCUMENTER). **All three designs are built.** |

**As built, 4** (GAME, `9a82267`):
- **The lines**: `chatter_say_words` says a held record with the caller's `%n`, `%fx1`, `%fx2`, `%nrn` and `%ptm` (`%reg` and `%lt1` the town's), cut from "--" on, line breaks made spaces; 1408, 1410 and 1476..1479 join the talk's held records. `%fx1` is the region's ruling faction, `%fx2` the other side's (`events_war_other`); a war line with no other side is not said. `%nrn` is the ruler's own name (`politics_ruler_name`), `%ptm` the persecuted temple's (`politics_persecuted_name`); the temple's line only when there is one. 1408 puts the winner first, swapped when this region lost. The crime wave's 1410 v2 binds `%n` to a third name from the region's bank.
- **The factors** are whole percents multiplied in order and held to 0..200: a plague at its worst with a famine is 50 × 75 / 100 = 37. `most_extra` is +1 for a war won, held by `chatter_allowed`.
- **The topics' order** when many: the killing first, then war, plague, famine, witches, crime, temple, up to `CHATTER_EXTRA_TOPICS` (4); two or three in practice.
- **When it is worked out again**: `overheard.c`'s `mods_follow` compares the region, the town, whether placed, the day, `talkevents_serial` and the switch each step, and works the modifiers out only when one moved. That covers a town's door, the day's step, a killing noted and the switch, with no hooks. **After the second review** (`29e36c4`): it also follows the towns' mood serial, so an event begun or ended in the player's region (the console's too) and the switch reach the talk at once; and the street reads its mood again whenever a place opens, so a load never keeps another game's mood. The talk's region words (`%reg`, `%lt1`) follow the region (`79321b2`).
- **The killing**: `street_kill` (when seen) and `street_died` (a folk's murder seen, not the watch's) call `gfall_overheard_killing`, which names the victim (`people_who`, `npc_name`) before the body goes; `people_who` now answers for a fallen person until the slot is reused. A second killing in the same town takes the first one's place. Forgotten on a new game or a load (`talkevents_reset`).
- **The hunt**: `guards_present() && law_wanted()`. At its first frame every talk with a guard in it ends; while it lasts each talk is checked 4 times a second by rays from both talkers to the eye and ends, with no closing line, if either sees the player. Pairing gives one pair a tick its two rays; a pair that fails is not noted, so it may talk later out of sight.
- **Tests**: `tests/check_talkevents.c` (neutral; every day of a year neutral, the holidays; the plague's edges and worst; plague × famine; a war's line naming both sides; won and lost; the temple's name; the crime lines whole; the killing named, not in another town, gone after 72 hours, the ninth town pushing out the first), `check_world` (the hunt). Checklist rows 165..171 cover the VM checks of the four slices.

## 1. In short

- **Two kinds of event.** Region-wide: the six region events. City-wide: what happens in one town, which is a killing its people saw and the watch out after the player. Holidays change nothing (6.1).
- **One way in.** Everything goes through the talk's modifiers (`docs/game-street-talk.md` 8): how likely a talk is to start, how many may run at once, and extra topics. No new path in either system.
- **A town talks about itself.** A plague town talks of the plague, a town at war of the war, a town that saw a killing of the victim, each in FALL.EXE's own words.
- **Some events quiet the street.** A plague keeps people apart. While the watch hunts the player, those who can see the player stop talking.
- **Some liven it.** A war won: more talk, more at once.

## 2. The user's words

| | 2026-11-30 |
|---|---|
| Events | "There should be modifiers during city-wide or region-wide events." |
| A killing remembered | "Yes, 3 days" |
| An assault | "No, killings only" |
| The plague | "Yes, half": half as many talks start while it is at its worst |
| The hunt | "The whole town means the people that can see you. If they're fleeing they will not talk, right?" |
| A war won | "Keep the boost": half again as much talk, one more at once |
| Holidays | "Feast days aren't positive? Why change the rate? Holidays should talk the same as usual." |
| The order | "I'd first document the basic system, then another document for integration. Integration cannot be done until both systems are in place." |

## 3. What it needs first

| From | What | Where |
|---|---|---|
| The region events, built | Which events run in a region and at which stage: `events_running(region, kind, &stage)`, 1 when running | `play/people/events.h` (`docs/game-events.md` 12) |
| The region events, built | A war's other side: `RegionEvent.other`, the region the war is with, kept in the record's spare byte (`docs/game-events.md` 10) | the same |
| Street talk, built | `ChatterMods`, `ChatterTopic`, `chatter_set_mods`; the kept records' set open to more records | `play/people/chatter.h` (`docs/game-street-talk.md` 8, 9) |
| Built today | The watch present, the player wanted: `guards_present`, `law_wanted` | `play/people/law.h` |
| Built today | A crime noted with witnesses in the street: `law_note` from `street_kill` and the assault | `apps/gfall/people/street.c` |
| Built today | A street person's name from their number: `npc_name` | `play/people/names.h` |

The two "built" rows of the events and the talk are the only things either design must provide for this one. Both designs name them.

## 4. Working the modifiers out

`play/people/talkevents.c` (new) works out the town's `ChatterMods` and gives it to the talk (`chatter_set_mods`). The app asks it again only when something changed:

- the player comes into a town, or leaves it (neutral outside);
- the day changes (the events' day step);
- the town's remembered killing is noted or forgotten (6.2);
- the watch's hunt starts or ends (6.3).

Never in a frame. The rules (the watch's hunt is not one: it is a rule of sight, pair by pair, section 6.3):

1. **The factors multiply**: `chance_percent` is 100 times every running factor, held to 0..200 (the talk's own limit).
2. **The extras add**: `most_extra` is the sum, held by the talk to `TALKS_MOST_CAP`.
3. **The topics join**: each running event's topic and the town's remembered killing, each at its weight, drawn with the basic system's three (factions' news 35, quests' news 35, gossip 30) and renormalised. A town that saw a killing during a plague talks of both, the killing more.

## 5. Region-wide: the six events

| Event and stage | Chance factor | `most_extra` | Topic (weight 50, proposal) | Why |
|---|---|---|---|---|
| War, beginning or ongoing | ×1 | 0 | 1479 variant 2 (the two sides at war, visitors searched), `%fx1` the region's ruler, `%fx2` the other side's | The street is four in five armed, the watch and the armoured folk (`docs/game-events.md` 7.2), so most talks are theirs and of the war, with no rule more |
| War won | ×1.5 | +1 | 1408 (the war won), the region's ruler first | Festive streets. Kept, the user's word, though holidays have none (6.1) |
| War lost | ×0.75 | 0 | 1408, the other side first | A defeat is talked of quietly |
| Plague, beginning or ending | ×0.75 | 0 | 1478 variant 2 (the town beset by the plague) | People keep apart |
| Plague, ongoing | ×0.5 | 0 | the same | People keep well apart. The user's choice |
| Famine | ×0.75 | 0 | 1477 variant 3 (the region beset by famine, waste flogged) | Fewer out, fewer stopping |
| Witch burnings | ×1 | 0 | 1450 (the witches: 4 variants), `%reg` the region | |
| Crime wave | ×1 | 0 | 1410 variant 1 (lock your doors) and variant 2 (someone killed in daylight, `%n` a third name drawn from the region's names) | |
| Persecuted temple | ×1 | 0 | 1476 variant 1 (the ruler has named the temple guilty), `%ptm` the persecuted temple, `%nrn` the ruler | |

- **Speech, not notices.** 1476..1479 are notice-board texts. Only the variants that read as speech are said, with the board's signature (a line starting `--`) cut off. The variants above are DOCUMENTER's first reading; the rest stay on the board. They are checked by eye when built.
- **The macros.** `%nrn` (the region's ruler) and `%reg` are filled as the notice board fills them (`politics_board`). `%ptm` is `PoliticsState.persecuted`. `%fx1` and `%fx2` are the war's two regions' rulers, from `RegionEvent.other`.
- **Several at once** follow section 4: a famine during a war lost is ×0.75 × 0.75, both topics in the draw.

## 6. City-wide

### 6.1 Holidays: no change

The user's word (2026-11-30): "Holidays should talk the same as usual." A feast day does not raise the talk, and a day of fear does not stop it: no holiday changes the modifiers.

If entry 34 of `docs/game-additions.md` (festival streets) is built and fills the street on a feast or empties it on the Day of Waiting or the Day of Shame, the talk follows the street on its own: more people out means more pairs meet, nobody out means nobody talks. That is the street's count, not a rule of the talk's.

### 6.2 A killing the town saw

When the player kills a person in a town's street and someone sees it (`street_kill` notes murder when `street_witnesses` finds a witness), the town remembers it for `TALK_CRIME_HOURS` (72 game hours, 3 days, the user's):

- **What is kept**: the town (region and index), the hour, and the victim's name, made with `npc_name` from their number at the moment they fell, so the name the town says is the one the talk window would have given.
- **The topic** (weight 60, proposal, above any event's): 1410 variant 2, someone killed in broad daylight and the guards doing nothing, with `%n` the victim's name. The line never names the killer, so the town talks of the deed, not of the player.
- **Only a killing** (the user's choice). An assault noted (`CRIME_ASSAULT`) has no line of FALL.EXE's that fits, and no new prose is written, so the town does not talk of it.
- **How many**: the last `TALK_CRIMES_KEPT` (proposal 8) towns, the oldest forgotten first. Not saved: a load forgets, as it forgets the street.

### 6.3 The watch out hunting

While the watch is after the player in this town (`guards_present` with the player wanted, `law_wanted`), **the people who can see the player** stop talking. The user's word (2026-11-30): "The whole town means the people that can see you." Those out of sight talk on.

- **No talk starts** between two people when either can see the player: a sight ray from each to the player's eye (`street_sees`'s cast), made only for a pair the street has found, twice a second at most.
- **A talk ends** when one of its talkers comes to see the player. The talk's own sight check (`docs/game-street-talk.md` 7.2, 4 times a second) is also made from each talker to the player while the hunt lasts.
- **A talk with a guard in it ends at once** when the hunt starts: the guard joins the hunt. The guards the game holds for the chase are already out of the street's pairs (`people.c`'s `held`).

Already so by the basic rules: people running from a fight do not talk, and a scare ends a talk (`docs/game-street-talk.md` 4.1, 4.4). After a killing or an assault (`people_scare`, `apps/gfall/people/street.c`), most of those who saw it are running.

But the watch also comes for crimes that scare no one:
- a pocket picked or a shop robbed (`play/people/steal.c`);
- a lock picked or a house broken into (`play/travel/doors.c`, `apps/gfall/buildings/hooks.c`);
- sleeping rough (`play/character/rest.c`);
- a beast form in town (`play/character/curse.c`);
- the law's own rolls (`play/people/law.c`).

For those, nobody runs, and this rule is what quiets the street that sees it.

When the hunt ends, the sight rule is off again.

## 7. Records added

The talk's kept set (`docs/game-street-talk.md` 9) gains 1476, 1477, 1478 and 1479, read once with the rest: a few KB. 1408, 1410 and 1450 are already in it. The variant lists of section 5 mark which of their variants may be said (the talk's own allowed-variant rule).

## 8. Modules

| File | What it gets |
|---|---|
| `play/people/talkevents.c`, `talkevents.h` (new) | Section 4's rules; the region table (5); the killings remembered (6.2); the two extra topics' callbacks (the trouble, the killing) with their macros. Plain C, host-tested |
| `play/people/events.h` | `events_running`, and the war's `other` (section 3), if the region events were built without them |
| `play/people/chatter.c` | Nothing: the modifiers and the topic list are already its own (`docs/game-street-talk.md` 8) |
| `apps/gfall/people/overheard.c` | Asks `talkevents` again on the changes of section 4 and passes the result on. While the watch hunts: drops a pair either of whom sees the player, ends a talk whose talker comes to see the player, and ends a guard's talk when the hunt starts (6.3) |
| `apps/gfall/people/street.c` | Tells `talkevents` of a witnessed killing, with the victim's name |

## 9. On the 233

Nothing in a frame but the hunt's sight rays. The modifiers are worked out at a town's door, at a day's turn, at a killing, at the hunt's start and end: a few table lookups each. While the watch hunts, a found pair costs two rays (twice a second at most), and a talk's sight check gains a ray from each talker to the player. The topics are drawn when a line starts, as the basic talk's are.

## 10. Checking it

### 10.1 Host tests (`make gfall-host`, a new `tests/check_talkevents.c`)

- Each event and stage gives section 5's factor, extra and topic; a town with no event gives the neutral modifiers.
- Several at once: factors multiply, held to 0..200; extras add, held to the cap; topics join and renormalise.
- The hunt: a pair where either sees the player is not started, a pair out of sight is; a talker who comes to see the player ends the talk; a guard's talk ends when the hunt starts; with the hunt over, nothing is dropped.
- No holiday changes the modifiers: every one of the 53 gives the same as an ordinary day.
- A killing seen is a topic for 72 hours and then not; its line names the victim and never the player; an assault adds nothing; the ninth town forgets the first.
- The war's line names both sides; the persecution's names the temple; a notice's signature is never said.

### 10.2 On the VM (`docs/playtest-checklist.html`)

- A plague town: fewer talks, and the plague in what they say.
- A town at war: guards in pairs, talking of the war.
- A killing seen, then the street a few hours later: the victim's name in a talk.
- The watch called: the talking guards break off.

### 10.3 The console

`event` (`docs/game-events.md` 13.3) and `talk` (`docs/game-street-talk.md` 13.3) are enough: start an event, start a talk, read it.

## 11. Open questions for the user

1. **The killing remembered**: answered, 3 game days, and killings only: an assault is not talked of (the user, 2026-11-30).
2. **Feast days**: answered, holidays talk the same as usual: no holiday modifier (the user, 2026-11-30).
3. **The hunt**: answered, only the people who can see the player stop talking (the user, 2026-11-30).
4. **Plague**: answered, half the talk while it is at its worst (the user, 2026-11-30).

## 12. Sources

- `docs/game-events.md` (the events, their stages, the town's mood, the state), `docs/game-street-talk.md` (the talk, its modifiers, its topics, its records).
- TEXT.RSC: 1408, 1410, 1450, 1476..1479 (paraphrased, never copied).
- GFALL (main `e59df06`): `play/people/law.h` (`guards_present`, `law_wanted`), `apps/gfall/people/street.c` (`street_kill`, `street_witnesses`), `play/people/names.h` (`npc_name`), `play/people/politics.c` (`politics_board`), `docs/game-additions.md` entry 34.
