# Street talk during events: the integration (2026-11-30, not built)

How the street's talk changes when something is happening: a war, a plague, a holiday, a killing the town saw, the watch out hunting. It joins two systems, each documented and built on its own:

- `docs/game-events.md`: the region events (war, plague, famine, witch burnings, a crime wave, a persecuted temple);
- `docs/game-street-talk.md`: townspeople, the watch and the adventurers talking to each other, read at their sprites.

**This is built only once both are in place**, the user's word: "I'd first document the basic system, then another document for integration. Integration cannot be done until both systems are in place." Neither of the two waits for this one, and neither changes for it beyond the two small hooks in section 3.

None of it is FALL.EXE's. Every line is FALL.EXE's own TEXT.RSC; no new prose. It is the user's design, written by DOCUMENTER, for GAME to build. Every number marked "proposal" is a starting value to tune: built, each is a named constant in the integration's header with its reason.

## 1. In short

- **Two kinds of event.** Region-wide: the six region events. City-wide: what happens in one town, which is the day's holiday there, a killing its people saw, and the watch out after the player.
- **One way in.** Everything goes through the talk's modifiers (`docs/game-street-talk.md` 8): how likely a talk is to start, how many may run at once, and extra topics. No new path in either system.
- **A town talks about itself.** A plague town talks of the plague, a town at war of the war, a town that saw a killing of the victim, each in FALL.EXE's own words.
- **Some events quiet the street.** A plague keeps people apart. A day of fear keeps them indoors. The watch's hunt stops new talk.
- **Some liven it.** A war won, a feast day: more talk, more at once.

## 2. The user's words

| | 2026-11-30 |
|---|---|
| Events | "There should be modifiers during city-wide or region-wide events." |
| A killing remembered | "Yes, 3 days" |
| An assault | "No, killings only" |
| The order | "I'd first document the basic system, then another document for integration. Integration cannot be done until both systems are in place." |

## 3. What it needs first

| From | What | Where |
|---|---|---|
| The region events, built | Which events run in a region and at which stage: `events_running(region, kind, &stage)`, 1 when running | `play/people/events.h` (`docs/game-events.md` 12) |
| The region events, built | A war's other side: `RegionEvent.other`, the region the war is with, kept in the record's spare byte (`docs/game-events.md` 10) | the same |
| Street talk, built | `ChatterMods`, `ChatterTopic`, `chatter_set_mods`; the kept records' set open to more records | `play/people/chatter.h` (`docs/game-street-talk.md` 8, 9) |
| Built today | The day's holiday in a region, `holiday_today` | `tables/holidaydefs.h` |
| Built today | The watch present, the player wanted: `guards_present`, `law_wanted` | `play/people/law.h` |
| Built today | A crime noted with witnesses in the street: `law_note` from `street_kill` and the assault | `apps/gfall/people/street.c` |
| Built today | A street person's name from their number: `npc_name` | `play/people/names.h` |

The two "built" rows of the events and the talk are the only things either design must provide for this one. Both designs name them.

## 4. Working the modifiers out

`play/people/talkevents.c` (new) works out the town's `ChatterMods` and gives it to the talk (`chatter_set_mods`). The app asks it again only when something changed:

- the player comes into a town, or leaves it (neutral outside);
- the day changes (the events' day step, the holiday);
- the town's remembered killing is noted or forgotten (6.2);
- the watch's hunt starts or ends (6.3).

Never in a frame. The rules, in order:

1. **A stop wins.** The watch hunting the player, or a day people keep indoors (6.1): `chance_percent` 0. No talk starts.
2. **Otherwise the factors multiply**: `chance_percent` is 100 times every running factor, held to 0..200 (the talk's own limit).
3. **The extras add**: `most_extra` is the sum, held by the talk to `TALKS_MOST_CAP`.
4. **The topics join**: each running event's topic and the town's remembered killing, each at its weight, drawn with the basic system's three (factions' news 35, quests' news 35, gossip 30) and renormalised. A town that saw a killing during a plague talks of both, the killing more.

## 5. Region-wide: the six events

| Event and stage | Chance factor | `most_extra` | Topic (weight 50, proposal) | Why |
|---|---|---|---|---|
| War, beginning or ongoing | ×1 | 0 | 1479 variant 2 (the two sides at war, visitors searched), `%fx1` the region's ruler, `%fx2` the other side's | The street is four in five the watch (`docs/game-events.md` 7.2), so most talks are guards' and of the war, with no rule more |
| War won | ×1.5 | +1 | 1408 (the war won), the region's ruler first | Festive streets |
| War lost | ×0.75 | 0 | 1408, the other side first | A defeat is talked of quietly |
| Plague, beginning or ending | ×0.75 | 0 | 1478 variant 2 (the town beset by the plague) | People keep apart |
| Plague, ongoing | ×0.5 | 0 | the same | People keep well apart |
| Famine | ×0.75 | 0 | 1477 variant 3 (the region beset by famine, waste flogged) | Fewer out, fewer stopping |
| Witch burnings | ×1 | 0 | 1450 (the witches: 4 variants), `%reg` the region | |
| Crime wave | ×1 | 0 | 1410 variant 1 (lock your doors) and variant 2 (someone killed in daylight, `%n` a third name drawn from the region's names) | |
| Persecuted temple | ×1 | 0 | 1476 variant 1 (the ruler has named the temple guilty), `%ptm` the persecuted temple, `%nrn` the ruler | |

- **Speech, not notices.** 1476..1479 are notice-board texts. Only the variants that read as speech are said, with the board's signature (a line starting `--`) cut off. The variants above are DOCUMENTER's first reading; the rest stay on the board. They are checked by eye when built.
- **The macros.** `%nrn` (the region's ruler) and `%reg` are filled as the notice board fills them (`politics_board`). `%ptm` is `PoliticsState.persecuted`. `%fx1` and `%fx2` are the war's two regions' rulers, from `RegionEvent.other`.
- **Several at once** follow section 4: a famine during a war lost is ×0.75 × 0.75, both topics in the draw.

## 6. City-wide

### 6.1 The day's holiday

FALL.EXE keeps 53 holidays, by region (`holiday_today`, built; its number is TEXT.RSC 8349 + the holiday). Each is given one of three moods, in **one table shared with entry 34 of `docs/game-additions.md`** (festival streets) if that is built, so the two never disagree:

| Mood | Chance factor | `most_extra` | Holidays (TEXT.RSC of the day) |
|---|---|---|---|
| Festive | ×1.5 | +1 | New Life (8350), Harvest's End, and the regional parties entry 34 names: Othroktide in Dwynnen, Dancing Day in Daggerfall, the Fire Festival in Northmoor, Tibedetha in Alcaire and the rest, picked from their texts when the table is made |
| Indoors | stop | | The Day of Waiting (8363), the Day of Shame (8368): their texts say no one goes out |
| Ordinary | ×1 | 0 | The rest, the solemn and the holy among them: a full temple cannot be shown |

No topic: the holidays' texts describe the day; nobody says them. The arrival line already tells the player what day it is.

### 6.2 A killing the town saw

When the player kills a person in a town's street and someone sees it (`street_kill` notes murder when `street_witnesses` finds a witness), the town remembers it for `TALK_CRIME_HOURS` (72 game hours, 3 days, the user's):

- **What is kept**: the town (region and index), the hour, and the victim's name, made with `npc_name` from their number at the moment they fell, so the name the town says is the one the talk window would have given.
- **The topic** (weight 60, proposal, above any event's): 1410 variant 2, someone killed in broad daylight and the guards doing nothing, with `%n` the victim's name. The line never names the killer, so the town talks of the deed, not of the player.
- **Only a killing** (the user's choice). An assault noted (`CRIME_ASSAULT`) has no line of FALL.EXE's that fits, and no new prose is written, so the town does not talk of it.
- **How many**: the last `TALK_CRIMES_KEPT` (proposal 8) towns, the oldest forgotten first. Not saved: a load forgets, as it forgets the street.

### 6.3 The watch out hunting

While the watch is after the player in this town (`guards_present` with the player wanted, `law_wanted`):

- no new talk starts (a stop, section 4);
- a talk with a guard in it ends at once: the guard has somewhere to be (`people_talk_end`);
- the other talks finish their lines.

When the hunt ends, the modifiers are worked out again.

## 7. Records added

The talk's kept set (`docs/game-street-talk.md` 9) gains 1476, 1477, 1478 and 1479, read once with the rest: a few KB. 1408, 1410 and 1450 are already in it. The variant lists of section 5 mark which of their variants may be said (the talk's own allowed-variant rule).

## 8. Modules

| File | What it gets |
|---|---|
| `play/people/talkevents.c`, `talkevents.h` (new) | Section 4's rules; the region and city tables (5, 6.1); the killings remembered (6.2); the two extra topics' callbacks (the trouble, the killing) with their macros. Plain C, host-tested |
| `play/people/events.h` | `events_running`, and the war's `other` (section 3), if the region events were built without them |
| `play/people/chatter.c` | Nothing: the modifiers and the topic list are already its own (`docs/game-street-talk.md` 8) |
| `apps/gfall/people/overheard.c` | Asks `talkevents` again on the changes of section 4 and passes the result on; ends a guard's talk when the hunt starts |
| `apps/gfall/people/street.c` | Tells `talkevents` of a witnessed killing, with the victim's name |
| Shared with `docs/game-additions.md` entry 34 | The holidays' moods, one table (6.1) |

## 9. On the 233

Nothing in a frame. The modifiers are worked out at a town's door, at a day's turn, at a killing, at the hunt's start and end: a few table lookups each. The topics are drawn when a line starts, as the basic talk's are.

## 10. Checking it

### 10.1 Host tests (`make gfall-host`, a new `tests/check_talkevents.c`)

- Each event and stage gives section 5's factor, extra and topic; a town with no event gives the neutral modifiers.
- Several at once: factors multiply, held to 0..200; extras add, held to the cap; topics join and renormalise.
- A stop wins: an indoors holiday and the hunt both give 0, whatever else runs.
- A killing seen is a topic for 72 hours and then not; its line names the victim and never the player; an assault adds nothing; the ninth town forgets the first.
- The war's line names both sides; the persecution's names the temple; a notice's signature is never said.
- The holiday table: entry 34's moods and these are the same table.

### 10.2 On the VM (`docs/playtest-checklist.html`)

- A plague town: fewer talks, and the plague in what they say.
- A town at war: guards in pairs, talking of the war.
- A killing seen, then the street a few hours later: the victim's name in a talk.
- The watch called: the talking guards break off.

### 10.3 The console

`event` (`docs/game-events.md` 13.3) and `talk` (`docs/game-street-talk.md` 13.3) are enough: start an event, start a talk, read it.

## 11. Open questions for the user

1. **The killing remembered**: answered, 3 game days, and killings only: an assault is not talked of (the user, 2026-11-30).
2. **Feast days**: half again as much talk, one more at once?
3. **The hunt**: stop all new talk in the town, or only near the player?
4. **Plague**: half the talk while it is at its worst?

## 12. Sources

- `docs/game-events.md` (the events, their stages, the town's mood, the state), `docs/game-street-talk.md` (the talk, its modifiers, its topics, its records).
- TEXT.RSC: 1408, 1410, 1450, 1476..1479 (paraphrased, never copied); the holidays' texts 8350..8402.
- GFALL (main `e59df06`): `tables/holidaydefs.h` (`holiday_today`), `play/people/law.h` (`guards_present`, `law_wanted`), `apps/gfall/people/street.c` (`street_kill`, `street_witnesses`), `play/people/names.h` (`npc_name`), `play/people/politics.c` (`politics_board`), `docs/game-additions.md` entry 34.
