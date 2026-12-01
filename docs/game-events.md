# Region events in the towns: the design, built (2026-11-30)

War, plague, famine, witch burnings, crime waves and persecuted temples, seen and lived in the towns. FALL.EXE rolls them for every region and only writes about them: a line on a notice board, a piece of news. This design makes them visible in the streets, makes each last days, not years, and makes them come often enough to be met.

None of it is FALL.EXE's. It is built on FALL.EXE's own region flags, odds, durations and texts, which GFALL already has (`play/people/politics.c`). It is the user's design, written by DOCUMENTER from the user's choices of 2026-11-30, and built by GAME the same day (slices 1 and 2a..2e; the build status below, with what the game does where it differs). It replaces entry 40 of `docs/game-additions.md`, "The news in the streets". How the street's talk (`docs/game-street-talk.md`) changes during these events is `docs/game-street-talk-events.md`, built only once both systems are in place. How a town's music, light, weather and distant sounds follow its events is `docs/game-events-ambience.md`. Every number marked "proposal" is a starting value to tune: built, each is a named constant in `play/people/events.h` with this comment's reason.

## Build status

The user's word (2026-11-30): build everything documented, the standalone systems first, then the integration. GAME builds; DOCUMENTER reviews each slice on main and keeps this table true.

| Slice | What | Status |
|---|---|---|
| 1 | The street's blows in peace (8.4, the peace column) | **built**, main `47805ae` (`street_assault`, `street_rally`, `street_killing`; reviewed by DOCUMENTER) |
| 2a | The clock, the roll, the chains, the switch, the save, the console, the board kept true; `events_running`, `RegionEvent.other` | **built**, main `0fce34a` (`play/people/events.c`; reviewed by DOCUMENTER) |
| 2b | The mood and who walks (7.1, 7.2) | **built**, main `1697de8` (`TownMood` in `places/wild.h`, `events_town_mood`, `people.c`; reviewed by DOCUMENTER) |
| 2c | The props (7.3, 7.4) | **built**, main `2cb3e4e` (`places/props.c`, `wildtown.c`'s steps; reviewed by DOCUMENTER) |
| 2d | The rules: shut shops, the Plague, night thieves, the war's gang (8) | **built**, main `7fb2948` (`events_building_shut`, `events_hour`, the encounter's crime list, `street_at_war`; reviewed by DOCUMENTER) |
| 2e | The arrival line and the gossip (9) | **built**, main `a0c0107` (`announce_events`, `politics_events_board`, the gossip in `politics_news`, the thieves held on arrival; reviewed by DOCUMENTER). **Slice 2 complete.** |

**As built, 2a** (GAME, `0fce34a`; where it differs from the text below, this is what the game does):
- **The constants tuned to the user's 1 town in 10**: `EVENTS_GATE` 15, `EVENTS_TROUBLE_BONUS` 4, `EVENTS_WAR_ONE_IN` 8. `tests/check_events.c` plays 30 years of the minute's step, rounds included, over the ruled regions: 99 region-days in 1000 have an event, in an accepted band of 70..135. The first guess, 10 / 2 / 12, gave 66.
- **A war's other side** is kept as region + 1 (0 is none, since region 0 is a real one), read through `events_war_other()`, which gives -1 for none.
- **`events_running`** is true only while the event has days left and its flags are set. **A single-flag event's stage** is the middle for the first half of its days and the end after, so the witch's stake burns, then stands in ash. **`EVENT_LOST`** stays on a lost war through its rest, for the famine's chain.
- **Own draws**: every roll and length comes from the events' own generator (`EventsState.draw`, saved). Where a politics call draws from the game's stream (a flag's countdown, a battle, a rumour's words), that stream is lent a seed and given back, so the events never move what quests, blows or seeded places draw. FALL.EXE's part D used its one shared `rand`.
- **The board's line is written once**, at the event's start: part D wrote one at each stage step. Under the switch the round's purge keeps a running event's regional rumour and drops it when the event clears.
- **Power costs** as part D takes them: at a start, the plague (ruler and temple, and again at each stage step), the crime wave (ruler), the witches (coven), the persecution (temple, and the outlawing). A held event costs again at each month's roll: persecution the temple 1, a crime wave the ruler 1, witch burnings the coven 1.
- **Part B 6's new bordering enemies** start a war under the switch only when both regions are at peace and not resting (`events_war_declared`). The battle writes 1407 (a truce) or 1408 (a rout), as part B 5.
- **The save** is schema 29: section 10's block plus the generator's 4 bytes.

**As built, 2b** (GAME, `1697de8`):
- `TownMood`, `wild_set_mood`, `wild_mood`, `wild_mood_changed` in `places/wild.h`; the street sees a change through `wild_mood_serial()`. The game's rows are `MOOD_*` in `events.h`, combined as 7.1 says, festive only when it is the one event. `events_set_changed` tells the street only for the player's region.
- An armed walker is the watch `watch_of_armed` in 100, else a rider (`FOLK_RIDER_PERCENT`, 15 in 100) or one of the two plate looks; an unarmed walker is a townsperson. An armed look whose pictures are not read yet walks as the watch.
- `armoured` puts the plate look (487/488) and the sorcerer's (477/478) in place of two of the town's three looks, keeping one of its own; `people_slots` asks the chunk's own town's mood, so a war's chunks hold the plate pictures. **The kept third look is held but not worn** while the war lasts: the armed are plate or riders, the unarmed townspeople, as "20 in 100 civilians" says.
- Measured on Daggerfall under a war's mood: 768 walkers, 623 armed (81 in 100), 321 of those the watch (52 in 100), no folk out of plate. `pick(32)` is `PEOPLE_GUARD_ONE_IN`.

**As built, 2c** (GAME, `2cb3e4e`; where it differs from 7.1, 7.3 and 7.4, this is the game):
- **`TownMood.props`** is `unsigned char props[PROPS_SETS]`, a count for each set, in place of 7.1's bits and `stage`: the game owns the counts (7.3's table by stage, `g_props` in `events.c`) and places only places them. With several events at once each set takes its largest count. **14 sets**: the plague's dead, heaps, fires, ash and carts; the famine's carts (with the sacks, 2 / 3 / 2) and pens; graves; crosses; the stake burning and the stake in ash; the gate's heads; the stocks; the temple's crosses.
- **The seed** hashes the town's region and index with every running event's start day.
- **Street cells**: walkable, with every cell within `PROPS_CLEAR` (2) walkable too, a 5 × 5 window. It stands for "not within two cells of a door" without reading `town_buildings`, which reads every block of the town.
- **Outside**: a cell of an outside tile whose four neighbouring tiles are outside too, which keeps graves off the wall's footing. An edge block with no outside tiles uses its outer `PROPS_RING` (4) cells.
- **The gate**: two heads on the walkable cells nearest an outside tile, within 8 cells of the gate model's middle and at least 3 apart. The cage hangs where a ray straight up the gate's middle meets the lowest face more than `PROPS_CAGE_CLEAR` (128) above the gate's base; no such face, no cage (to see on the VM, checklist row 166).
- **The square**: in the middle block, the open cell with the most walkable cells within 3. The stocks stand at the next best cell at least 4 away. The stake's woodpile and fire stand on opposite sides of the cross, `PROPS_BESIDE` (32) each.
- **The persecuted temple**: props only in the block whose building record (`rmb_building_at`, read with the block's own bytes) has that temple's faction. **A town without that temple shows none**, not the square's fallback 7.4 gave: knowing a town has no such temple would mean reading every block in a chunk step. Accepted: a persecution with no temple of its in town has nothing to show.
- **Graves**: the shovel stands beside the first grave of each outer block.
- **Measured in Daggerfall** from the gate: 42 props over the blocks in range, none off the walkable ground or outside the walls, the same after a rebuild; the stake with its fire and the stocks in the middle block.
- `engine/core/df.h` gains `df_draw`, the one private generator that the events' and the props' draws share.

**As built, 2d** (GAME, `7fb2948`):
- **Shut shops**: `events_building_shut(region, key, type)` is asked inside `building_open` itself, by the player's region (the building's own), so every door, Info and shelf path agrees. Only the plague's middle stage, and only the nine shop types; the library stays open.
- **The Plague**: `events_hour()` runs from `politics_minute` at each hour's minute under the switch: outdoors (the world, placed) in a city, hamlet or village (`people_settle` of the pixel's type), in the plague's middle stage. The 2 in 100 is the events' own draw; `disease_infect` draws on the lent stream. Never twice (`ailments_has`, new); level 1 is protected by `disease_infect` itself.
- **Night thieves**: under a crime wave a settlement's night roll is 1 in 12, `(ENC_CHANCE_NIGHT + 1) / ENC_CRIME_TIMES − 1`, twice the night's 1 in 24, and draws the Thief, the Burglar or the Rogue evenly (`CLASS_THIEF` 10, `CLASS_BURGLAR` 7, `CLASS_ROGUE` 8 in `tables.h`). They are class creatures and scale with the player as any class creature does. **Their pictures** are held when one appears, as every outdoor encounter's are (`hold_streamed_foe_art`, under the stream's budget); 8.3 asked for them at the town's arrival, which GAME adds with 2e's arrival line.
- **The war's gang**: `street_at_war()` reads the player's town's mood (`armoured`: a war declared, ongoing or lost, not won). At war an assault notes `CRIME_ASSAULT` even for a class person, since the watch is in the fight and its surrender offer needs a charge; then `street_rally(1)` turns every guard (as the watch) and class person in sight, the watch is called and the street runs. A killing at war rallies the guards too. The same cap.
- **The suites** play FALL.EXE's politics: `check_game.c` turns the switch off after each settings reset, and the events' own checks turn it on and off again, since a rolled plague had made a test's player sick. With FALL.EXE's rounds, quest `K0C01Y00`'s victim falls into the known blank of a person whose faction has no flat (`docs/game-later.md`, Quest text): the sweep's known blanks are 11.

**As built, 2e** (GAME, `a0c0107`):
- **The arrival line**: `announce_events` (`apps/gfall/world/world.c`), after the holiday's, both queued through `possessions_message`, so the holiday comes first. It says `politics_events_board(region)`: the board's lines of the region's own events (war, plague, famine, witches, temple), not the alliances' or enemies'. In a city, hamlet or village; once a visit (the town is remembered until the player stands in the world outside any location). A crime wave has no arrival line: its 1410 is a faction's news, told in "any news", not on the board.
- **The thieves held on arrival** (8.3): each time a crime-wave town's street opens (arriving, or out of a building), every pose of both sexes of the Thief, the Burglar and the Rogue is held (`hold_streamed_foe_art`: 6 entities, some 31 pictures each), released in `seam_close_hold`. About 180 small sprites more in memory while in such a town: a VM row to watch.
- **The gossip**: under the switch `politics_news` says 1450..1456 fresh, the region the player's province: always with no faction news, else 1 in `EVENTS_GOSSIP_ONE_IN` (4). The round's pre-written general gossip is skipped under the switch. `%reg` is the province's name. A variant with `%n` is passed over in "any news" (`words_say_plain` refuses `%n` in a rumour: there is no stranger to name). `%lt1`, whose one use opens 1456's first variant, is "The " and the region's simulated ruler's title (`name_ruler_title(region % 12 + 1)`, as `rumour_add` does).

**After the reviews** (GAME, `79321b2` and `29e36c4`, at the user's asking; `docs/fixed-bugs.md` and `docs/game.md` have each):
- **8.2, the Plague** is rolled only while the world runs (`GAME_WORLD`), not through a journey's or a rest's hours. A journey passes its minutes with the place still the town left behind, so ten days out of a plague town were all but a sure infection.
- **8.4, the assault noted** for a guard struck or a blow at war is noted only when the player is not already wanted. Before, a murder under pursuit could be lowered to an assault in court.
- **9, the arrival line** also comes when walking into a town from the wilds, looked for each world frame. The visit is the town of the pixel underfoot: `where.located` means only that the place has map numbers, and `where.index` keeps the last town when out in the wilds. A visit ends outside a town, and when a game is started or loaded. The thieves are still held only when the street opens (a change of place), never in the middle of the stream.
- **A war's two sides** keep their own rest. **A block holds only the prop sets it can place.**
- **The files**: `play/people/eventstown.c` split out of `events.c` (the town's side: the mood and the props' counts, shut shops, the Plague's hour, the crime wave asked by the encounters); `places/peopletalk.c` and `places/people_internal.h` out of `places/people.c` (the talk's state); `tests/check_streetlife.c` out of `tests/check_world.c`.

## 1. In short

- **Six events**: war, plague, famine, witch burnings, a crime wave and a persecuted temple. They are FALL.EXE's region flags (`REGION_*` in `politics.h`), set and cleared through `region_flag_set` and `region_flag_clear`, so the notice board, `%prg`/`%ptm`, the factions' powers and the prices go on reading the same flags.
- **Days, not years.** An event lasts the countdown FALL.EXE writes for its flag and never reads, taken as days and capped at 30. Each day takes a day off. At 0 it moves to its next stage or ends.
- **Often enough to be met.** Each region rolls for new events once a month, with FALL.EXE's own odds (a few raised), and one event can lead to another: famine to plague, plague to its neighbours, plague and famine to scapegoats and thieves.
- **In the streets.** Each event gives the town a mood: how many people walk, how many of them are armed (the watch and the armoured folk), and a set of props from ARENA2's flats (the dead, fires, carts, crosses, graves, heads on pikes, a stake in the square), placed where they belong and the same on every visit while the event lasts.
- **A few rules**, all behind one switch: some shops shut in a plague, the Plague can be caught there, thieves walk by night in a crime wave, and at war, any assault or killing brings every guard and class person in sight down on you (8.4, with the peace rules beside it).
- **No new prose.** The words are FALL.EXE's notice texts and its seven gossip records that it never writes.
- **Not the new rulers.** The user's word: a ruler's death or fall in the streets would break the lore of the courts. FALL.EXE's own ruler news stays as it is, text only.

## 2. The user's decisions

| Asked | The user's words (2026-11-30) |
|---|---|
| A plague's look | "reducing the amount of inhabitants outdoor, closed stores, and adding props like cut heads or stuff on cities" |
| A war's look | "War could spawn crosses outside, and change the proportion of guards to 80/20 to make it look like a warzone." |
| Striking the armed at war | "The regular folk will die as always with one blow. HOWEVER, if you strike someone with armour, you will get ganged by guards and armoured foes, all at the same time. If you're lucky, the guards allow you to surrender and escape. Otherwise, you'll most likely die if you are slow." |
| A civilian killed at war | "Wait, if you kill a civilian during a war or something, the others should also gang up on you" |
| Peace and war | "Assaulting someone during war should get the whole gang against you. Killing someone should get civilians to run, class humans turn hostile, guards chase after you. Assaulting someone during peace will only get that someone to strike back. If you kill him, civilians flee, you get attacked by others, guard chase you" |
| The 80/20 at war | "Yes, percentage wise ofc. From that 80%, there should be a mix of watch and armoured. 20% civilians." |
| How often | "1 in 10 should have an event. Sounds good." |
| How long | "Ingame YEARS? No way, maybe 30 days at most lol. Same with plagues, if it takes too much time it gets boring." |
| How many | "There are SO many events, none of them were implemented? Those would make cities more fun" |
| Shut shops (8.1) | "Yes, 1 in 3": a third of a plague town's shops shut while the plague is ongoing |
| Catching the Plague (8.2) | "Yes, keep it": 2 in 100 each game hour outdoors in a plague town |
| The system | "Document a WELL DOCUMENTED system for all of this, making it dynamic and good. Don't do the new ruler ones since they will break lore probably. The others are probably good." |

The others the user called good were DOCUMENTER's proposals of the same day: famine's empty carts, the witch burnings' stake, the crime wave's heads at the gate, the persecuted temple's gallows, festive streets after a war won, the gossip in "any news", and the monthly roll.

## 3. What FALL.EXE does, and what GFALL has

From the decomp (`docs/world-economy-politics.md`, `docs/quest-hooks.md` 6):

| Event | FALL.EXE's flags | How it comes | How long | What the player gets |
|---|---|---|---|---|
| War | 0 beginning, 1 ongoing, 2 won, 3 lost (group 0) | Two bordering regional rulers become enemies; then a battle a round until a rout, or 5 in 100 it fizzles | Rounds of 266 days: years | Board 1479; news 1407, 1408; powers |
| Plague | 4, 5, 6 (group 1) | 2 in 100 a round, then a roll against the ruler's politics factor and allies | At least 3 rounds: 2 to 3 years | Board 1478; the ruler and the region's temple lose power |
| Famine | 7, 8, 9 (group 2) | As the plague | As the plague | Board 1477; The Merchants lose power |
| Witch burnings | 10 (group 6) | A coven in the region out-powers the ruler | Re-rolled each round | Board 1475 |
| Crime wave | 11 (group 7) | The Thieves Guild and the Dark Brotherhood out-power the ruler | Re-rolled each round | News 1410; the two guilds gain power |
| Persecuted temple | 18 (group 10) | The ruler turns on the region's temple | Re-rolled each round | Board 1476; the temple loses power; `%ptm` |

- **The round** is `faction_politics_update(2)`, every 383,040 minutes (266 days), and twelve rounds before a new game starts. Its part D is the regional events, its part B the wars.
- **The countdown nobody reads.** `region_flag_set` writes `values[flag] = rand_range(min, max)` from the table at `0x178EAF`, and nothing counts it down or reads it. Its ranges are what this design uses: war 5..10, plague and famine 5..30, witch burnings 5..10, crime wave 1..10, persecution 10..100.
- **Nothing in the streets.** The flags reach the player only as notice boards (model 417 variant 39), news when asked, the persecuted temple's name in quest texts, and prices.

GFALL has all of the above built (`play/people/politics.c`, main `7ce319c`), without FALL.EXE's bugs that `politics.h` lists, and it keeps no `values` (it saves the flags, groups, persecuted temples, factors, seeds and rumours, schema 20).

## 4. The switch

One switch, `region_events` in `gfall\settings.cfg`, on by default (Config flag `CONFIG_FLAG_NO_REGION_EVENTS`, bit 5: set means off, so an older settings file keeps it on). Ground rule 1 of `docs/game-additions.md`: it changes rules, so off must be FALL.EXE's behaviour.

- **Off**: FALL.EXE exactly, as GFALL plays it today. The round's part D and its wars set and clear the flags; nothing shows in the streets; no shop shuts; no gossip.
- **On**: everything below. The round still runs every 266 days for the factions' drift, alliances, enmities and rulers (parts A, B 2..4 and 6, C, E); its part D and its war steps (B 1 and 5) are left to the monthly roll and the day's countdown (section 6).
- **Switched off in play**: the events in progress keep their flags; FALL.EXE's next round decides them, as it would have.
- **Switched on in play**, or a game whose flags FALL.EXE's rounds set: the next day, every set flag with no length is given one (section 6.1), so it ends within 30 days.

When an Additions page of the options exists (`docs/game-additions.md`, ground rule 1), the switch moves there.

## 5. The events

| Event | Flags used | Stages and their days (proposal, from FALL.EXE's ranges) | The street | Rules | Words |
|---|---|---|---|---|---|
| **War** | 0, 1, 2, 3 on both regions | Beginning 5..10, ongoing 5..10, then won or lost 5..10: 15..30 in all | Beginning: 40 in 100 of the walkers armed. Ongoing: 80 in 100 armed, a mix of the watch and the armoured folk, 20 civilians (the user's 80/20), crosses and graves outside the walls. Won: festive streets, the crosses stay. Lost: thin streets, more graves | The battle at the end of the ongoing stage (6.2). An assault or a killing brings every guard and class person in sight on you (8.4) | 1479 on both boards; 1407, 1408 as FALL.EXE writes them |
| **Plague** | 4, 5, 6 | 5..30 in all: the first quarter beginning, the middle half ongoing, the last quarter ending | Thin streets. Bodies, heaps of the dead, fires burning them, burial carts; ash and fresh graves as it ends | Some shops shut while ongoing; the Plague can be caught (8.2) | 1478 |
| **Famine** | 7, 8, 9 | 5..30, split as the plague | Thin streets; empty carts, sacks and pens | None | 1477 |
| **Witch burnings** | 10 | 5..10 | A stake in the square: burning for the first half of the days, ash below an empty cross after | None | 1475 |
| **Crime wave** | 11 | 1..10 | Heads on pikes and hanging cages at the gates, the stocks in the square | Thieves walk by night (8.3) | 1410 |
| **Persecuted temple** | 18 | 10..30 (FALL.EXE's 10..100, capped) | A body on a cross and the stocks by the persecuted temple's door. The temple stays open | None | 1476 |

Prices high and low (19, 20) stay FALL.EXE's daily drift, unchanged.

## 6. The clock

All of it runs from `politics_minute`, which already sees every game minute that passes, rest and travel included. It is cheap: at most 62 regions times six events, once a day.

### 6.1 The day

At each day's minute (`minute % MINUTES_PER_DAY == 0`, beside `politics_prices`), for each region and each of the six events:

1. A flag set with no length (from FALL.EXE's twelve rounds at a new game, or from before the switch was on) is given one: its stage's days drawn from section 5, as if it began today.
2. A running event takes one day off.
3. At 0 it moves on: beginning to ongoing to ending to clear for the plague and the famine; beginning to ongoing, then the battle, for a war; the others clear. Each step goes through `region_flag_set`, so FALL.EXE's groups clear the stage before.
4. An event that clears starts its rest: the same event cannot start again in that region for `EVENTS_REST_DAYS` (proposal 30).
5. If the player's region changed state, the street is told (7.1).

How long each stage is, for the plague and the famine: the event's whole length is drawn once (5..30), then cut in quarters: a quarter beginning (at least 1 day), half ongoing, the rest ending. So a 5-day plague is 1, 3 and 1 days; a 30-day plague is 7, 15 and 8.

### 6.2 The month's roll

Every `EVENTS_ROLL_DAYS` (proposal 30) days, at the day's minute, each region with a regional ruler (a type 7 faction, as FALL.EXE's part D asks) rolls for each event that is not running and not resting. The rolls are FALL.EXE's part D (GFALL's `events` in `politics.c`), with these changes:

| Event | FALL.EXE's start | Ours |
|---|---|---|
| Plague, famine | `rand_range(1, 100) <= 2`, then `rand_range(0, 100) > politics factor + allies` | The first gate is `EVENTS_GATE` (proposal 10) in 100, plus the chains (6.3). The second roll is FALL.EXE's |
| Witch burnings | with a coven, `rand_range(0, 100) < (coven power − ruler power + 5) / 5` | The same, plus `EVENTS_TROUBLE_BONUS` (proposal 2) and the chains |
| Crime wave | `rand_range(0, 100) < (thieves' and Brotherhood's mean power − ruler power + 5) / 5` | The same, plus `EVENTS_TROUBLE_BONUS` and the chains |
| Persecuted temple | with a temple, `rand_range(0, 100) < (temple power − ruler power + 5) / 5` and the temple under twice the ruler's power | The same, plus `EVENTS_TROUBLE_BONUS` and the chains |
| War | when two bordering regional rulers newly become enemies (part B 6) | Also: two bordering regional rulers who are already enemies (FALL.EXE's relations, `standing.h`), both at peace and not resting, start a war 1 in `EVENTS_WAR_ONE_IN` (proposal 12) a month |

- **Power changes stay FALL.EXE's**: a plague's start and each of its stages takes 1 power from the ruler and the region's temple, a persecution 1 from the temple each roll it holds, a crime wave 1 from the ruler, witch burnings 1 from the coven, as part D does. So the events still move the politics.
- **The battle.** When a war's ongoing stage ends, one battle is fought with FALL.EXE's formula (part B 5, GFALL's code in `politics.c`): the strengths, the losses, and a rout if the gap passes the weaker side's strength. A rout sets won and lost and writes 1408. No rout writes 1407 and the war ends in a truce: both regions' war flags clear, the enmity stays, and both rest. FALL.EXE's 5 in 100 fizzle is part of the truce.
- **Why these odds.** With FALL.EXE's 2 in 100 once in 266 days, a region sees a plague about once in 70 years. With 10 in 100 a month and the second roll passing about half the time, a region starts one about every 20 months. Over the six events, by this estimate a town is in some trouble about one visit in ten, more where the chains run: met, not always.
- **The target, the user's** (2026-11-30): **1 town in 10 has an event**. The odds above are where to start. A host test runs years of rolls over the 62 regions and counts the region-days in trouble (13.1), and `EVENTS_GATE`, `EVENTS_TROUBLE_BONUS` and `EVENTS_WAR_ONE_IN` are tuned until that share is about one in ten, the chains included. The target is what the constants serve; their values follow from it.

### 6.3 The chains (ours)

One trouble feeds another. Each is a named constant added to a roll in section 6.2, all proposals:

| While | Then | Added |
|---|---|---|
| Famine ongoing in the region | Plague's gate | `EVENTS_CHAIN_FAMINE_PLAGUE` +10 |
| Plague ongoing in a bordering region (`regions_border`) | Plague's gate | `EVENTS_CHAIN_SPREAD` +5 for each such region |
| War lost by the region, until its rest ends | Famine's gate | `EVENTS_CHAIN_WAR_FAMINE` +10 |
| Plague or famine in the region | Witch burnings and persecution | `EVENTS_CHAIN_SCAPEGOAT` +3 |
| Famine in the region | Crime wave | `EVENTS_CHAIN_HUNGER_CRIME` +3 |

These are ours, not FALL.EXE's or the lore's. They are what makes the map move: a plague crosses borders, a lost war is followed by hunger, and a frightened town looks for someone to blame.

### 6.4 A new game, a load, a death

- **A new game**: FALL.EXE's twelve rounds run as today. Under the switch, the next day's step gives every flag they left a length (6.1), and the first monthly roll comes `EVENTS_ROLL_DAYS` after the start.
- **A load**: the events' state comes from the save (section 10).
- **A death**: as FALL.EXE, `game_reset` leaves the regions as they were (`docs/quest-hooks.md` 8.8).

## 7. The street

### 7.1 The mood, and the layer rule

The flags live in `play/`; the street and the town's blocks in `places/`, which may not include `play/` (`docs/architecture.md`). So `places/` asks through a hook the app installs, as the engine does:

```c
/* places/wild.h: what a town shows of its region's events. 0 for an ordinary day. */
typedef struct TownMood {
    unsigned char people_percent;  /* of the town's usual day count (people.c's most) */
    unsigned char armed_percent;   /* of the walkers drawn, how many are armed: the watch or the armoured folk (0: FALL.EXE's 1 in 32 guards, no more) */
    unsigned char watch_of_armed;  /* of the armed, how many in 100 are the watch; the rest the armoured folk and the riders */
    unsigned char armoured;        /* 1: the town's looks of class folk draw the armoured ones (7.2) */
    unsigned char festive;         /* 1: the count may pass the usual, up to PEOPLE_MAX */
    unsigned short props;          /* PROPS_* bits: which prop sets the town's blocks place */
    unsigned char stage;           /* 0 beginning, 1 middle, 2 end: how many props of each set */
    df_u32 seed;                   /* the props' places: from the location and the event's start day */
    short temple_faction;          /* the persecuted temple's faction, 0 for none */
} TownMood;
typedef int (*TownMoodFn)(int region, int index, TownMood *out);
void wild_set_mood(TownMoodFn fn);
void wild_mood_changed(void);   /* the day changed a region's events: the people re-read it now */
```

- `play/people/events.c` answers `events_town_mood(region, index, &mood)`. The app installs it at boot (`apps/gfall/world/`), and calls `wild_mood_changed()` when the day's step changed the player's region.
- When the switch is off, or the region has no event, the answer is 0 and every caller does exactly what it does today.
- Several events at once combine: the smallest `people_percent`, the largest `armed_percent` with its `watch_of_armed`, `armoured` if any sets it, every prop set, festive only with nothing else.

### 7.2 Who walks

In `places/people.c`:

- **How many.** `town_near` works out `most`, Daggerfall Unity's 24 for every 16 blocks (1 to 4 sixteens, at most `PEOPLE_MAX`). The mood scales it by `people_percent`. When it falls, walkers are not removed: they leave as they always do, out of sight, and fewer come.
- **Who.** `choose_archive` makes 1 in 32 a guard (`pick(32) == 0`, to be named `PEOPLE_GUARD_ONE_IN` on the way). With a mood, a walker is first drawn armed `armed_percent` in 100. An armed walker is the watch `watch_of_armed` in 100, else one of the armoured folk or a rider. An unarmed walker is a civilian: a townsperson. The class folk's usual share (`FOLK_PERCENT`) is part of the armed while the mood holds, so the 20 in 100 are townspeople only.
- **The armoured folk** are the class looks in plate (`docs/entities.md`, Class folk; the decomp's `docs/class-folk.md` section 1): kind 55, archives 487 and 488 (Monk, Barbarian, Warrior, Knight: steel or horned plate, axe or mace), and kind 45, archives 477 and 478 (Sorcerer: horned black plate, warhammer), with the town's two riders (491..495). A town shows three of the seven looks (`folk_of_town`), and its chunks hold the pictures of those only. So with `armoured` set, the town's draw of looks puts the two plate looks among its three, beside one of its own. The chunks hold the same number of pictures as on any day, and the plate looks are among them.
- **Pictures already held.** The guard's (archive 399) are always held by a town's chunks. The plate looks are held by the chunks built under the war's mood. A chunk built before the war began keeps its looks until it is built again, as the props do (7.4), and its armed walkers are the watch meanwhile.
- **The numbers** (proposals):

| Mood | `people_percent` | `armed_percent` | `watch_of_armed` | `armoured` |
|---|---|---|---|---|
| War beginning | 100 | 40 | 50 | 1 |
| War ongoing | 100 | 80, the user's: the rest, 20, civilians | 50 (a mix, the user's; the half is a proposal) | 1 |
| War won | 125, festive | FALL.EXE's | | 0 |
| War lost | 60 | 40 | 50 | 1 |
| Plague beginning, ending | 70 | FALL.EXE's | | 0 |
| Plague ongoing | 40 | FALL.EXE's | | 0 |
| Famine | 60 | FALL.EXE's | | 0 |
| Witch burnings, crime wave, persecution | 100 | FALL.EXE's | | 0 |

- **The armoured fight as their class.** Struck, one of them turns into its class as any class folk does (`people_folk_class`, `apps/gfall/people/street.c`): a knight or a warrior, not a townsperson. A war is no time to pick a fight in the street.
- **What follows on its own.** More watch in the street means a crime is seen by a guard more often and the watch is nearer, with no rule changed (`apps/gfall/people/street.c`, `play/people/law.c`). A war is a bad time to steal.
- **By night** nothing changes for the townspeople: the street is empty after 18:00 as today. The crime wave's thieves are creatures, not townspeople (8.3).

### 7.3 The props

ARENA2's flats only (ground rule 2). The sets, by stage: beginning / middle / end. "Block" is per town block with room; "town" is once for the town. The pictures are in `daggerfall-decomp/docs/plague-props-sheet.png`.

| Set (`PROPS_*`) | Pictures (TEXTURE.archive / record) | Where | How many (proposal) |
|---|---|---|---|
| `PROPS_PLAGUE_DEAD` | 400/0, 400/6, 206/14, 206/35 | street | per block 1 / 3 / 1 |
| `PROPS_PLAGUE_HEAPS` | 206/22, 206/23, 206/24, 206/25 | street | per block 0 / 1 / 0 |
| `PROPS_PLAGUE_FIRES` | 210/1 (a fire ring) with 212/11 or 212/12 (woodpiles) beside it | street | per block 0 / 1 / 1 |
| `PROPS_PLAGUE_ASH` | 212/7, 200/17 | street | per block 0 / 0 / 2 |
| `PROPS_CARTS` | 205/27, 205/28 | street | per block 1 / 1 / 1 (plague); 2 / 3 / 2 with 205/19, 205/20 (sacks) for a famine |
| `PROPS_PENS` | 212/15, 212/16 (empty pens) | street | per block 1 / 1 / 1, famine |
| `PROPS_GRAVES` | 206/19, 206/20, 206/21, and 214/0 (a shovel) by one | outside | per outer block 0 / 2 / 4 (plague); war: 0 / 2 / 2 won, 4 lost |
| `PROPS_CROSSES` | 211/32 (empty), 206/15, 206/16 (bodies) | outside | per outer block, war: 0 / 2 / 1 won, 3 lost |
| `PROPS_STAKE` | 211/32 with 212/11 and 210/1 beside it; after half its days, 212/7 beside the empty 211/32 | square | town: 1 |
| `PROPS_GATE_HEADS` | 206/7, 206/9, 206/2, 206/17, 206/18 (heads on pikes, standing); 206/26, 211/34 (hanging cages, hung from the gate's arch) | gate | per gate: 2 heads, and 1 cage where there is an arch |
| `PROPS_STOCKS` | 211/18 | square | town: 1 |
| `PROPS_TEMPLE_CROSSES` | 206/15 or 206/16 (a body on a cross), 211/18 (the stocks) | temple | town: 1 each |

- The witch's stake corrects `docs/game-additions.md`'s "Considered and dropped", which left the pyre out for want of art: the cross, the woodpiles, the fire and the ash are all in ARENA2.
- 206/10 (a standing skeleton) and 206/8 (bones) are left out: they read as a dungeon's, not a town's.
- **Things that hang** (checked 2026-11-30): the cages 206/26 and 211/34, the hanged figure 206/36 and the noose 211/22 are drawn hanging from their top edge. In an open street they would float. So the cages hang only from a gate's arch: their top at the arch's underside, from the gate model's box. A gate with no arch, or no gate, gets the heads alone. The figure and the noose are not used. The persecuted temple's set is the standing art instead: a body on a cross and the stocks. The user's "gallows by the temple" keeps its meaning: a punishment shown at the temple's door.
- **Two flats never share a point.** Two billboards at one place fight for depth, as both face the camera at the same distance. A fire and its woodpile, or the stake and its fire, stand side by side, `PROPS_BESIDE` (proposal 32 units) apart, in a direction drawn from the seed.
- **The pictures** (TEXTURE.archive/record: width × height, frames; read 2026-11-30, all present):

| Picture | Size | | Picture | Size | | Picture | Size |
|---|---|---|---|---|---|---|---|
| 400/0 | 94 × 44 | | 212/12 | 65 × 36 | | 206/15, 206/16 | 87 × 144 |
| 400/6 | 86 × 43 | | 212/7 | 87 × 43 | | 211/32 | 87 × 144 |
| 206/14 | 87 × 40 | | 200/17 | 83 × 35 | | 206/7 | 48 × 79 |
| 206/35 | 68 × 38 | | 205/27 | 66 × 35 | | 206/9 | 20 × 72 |
| 206/22 | 156 × 91 | | 205/28 | 68 × 37 | | 206/2 | 20 × 77 |
| 206/23 | 150 × 96 | | 205/19 | 31 × 33 | | 206/17 | 43 × 87 |
| 206/24, 206/25 | 122 × 76 | | 205/20 | 27 × 27 | | 206/18 | 45 × 89 |
| 210/1 | 48 × 49, 4 frames, a flame (glows, crackles) | | 212/15 | 126 × 112 | | 206/26 | 72 × 141 |
| 212/11 | 65 × 36 | | 212/16 | 127 × 169 | | 211/34 | 54 × 138 |
| 206/19 | 49 × 74 | | 206/20 | 48 × 57 | | 211/18 | 48 × 32 |
| 206/21 | 62 × 57 | | 214/0 | 40 × 17 | | | |

### 7.4 Where they stand

A prop is a `Flat` like the block's own, added by the town's chunk steps in `places/wildtown.c` (`wl_hold_flats`, `wl_place_flats`), with its point at its base (`docs/sprites.md`). The places:

- **Street**: a walkable cell of the block's `nav` (64 × 64 cells of 64 units, weight above 0) whose eight neighbours are walkable too, so open ground, not a lane, and not where something stands. Not within two cells of a building's door (`town_buildings` gives each building's place; unverified that it is the door's).
- **Outside**: a point in one of the block's `outside` tiles (16 × 16 tiles of 256 units, the wilderness inside the block beyond the walls), at the town's level, which the land under a town is flattened to (`places/terrain.c`). A town without walls has no such tiles: there, the outer ring of cells of its edge blocks.
- **Gate**: either side of a gate model of the block (`wl_gate_mesh_id`), on walkable cells. Which side is outside is unverified: the cells nearest an `outside` tile. A town without gates uses its edge blocks' outer cells where a street meets them.
- **Square**: in the town's middle block, the walkable cell with the most walkable cells round it.
- **Temple**: the building of `temple_faction` in `town_buildings`, two cells from its place on open ground. A town without that temple puts the cross and the stocks in the square.

**The same every visit.** Each choice draws from the mood's `seed`, the location's region and index and the event's start day hashed, with a generator of its own (not the game's `random_range`, which saves and quests share). A block comes in range, leaves and comes back: the same props in the same places. The event ends: they are gone the next time the block comes in.

**The budget.** A chunk holds at most `CAP_SPRITES` (272) flats. The props come after the block's own and stop at the cap. The pictures are held by the chunk (`wl_hold`) and read under the stream's budget when the block first comes in range (`docs/streaming.md`), at most 30 records over 8 archives for every set together.

**Mid-visit.** The chunks in range keep the props they were built with. A change made by the day's step shows in the people at once (`wild_mood_changed`) and in the props as blocks come in again. Nobody watches a body appear.

### 7.5 Light and sound

Nothing new: a prop is a flat, so a fire from TEXTURE.210 glows (`rmb.c` sets `glow` for archive 210) and crackles (`sounds_flat`) as the town's own fires do. Its light is counted in the chunk's `CAP_LIGHTS`. Props are not solid and not usable, as a town's flats are not.

## 8. The rules (behind the switch)

### 8.1 Shut shops in a plague (the user's choice: 1 in 3)

While a plague is ongoing in the region, 1 in `EVENTS_SHUT_ONE_IN` (3, the user's) of the town's shops is shut, all day. The choice is by the building's key and the plague's start day, so the same shops stay shut for the stage.

- **Which can shut**: the shops (the alchemist, the armourer, the bookseller, the clothier, the gem seller, the general store, the pawnshop, the weaponsmith, the furniture store). Never a temple, a tavern, a bank, a guild hall, a palace or a house: the sick need the temple, the traveller a bed.
- **How**: the play side answers `events_building_shut(region, key, type)`, and `building_open` (`play/people/hours.h`) is asked through it, so the door says what it says for a shop out of hours, and the shelves are not for sale.
- The persecuted temple does not shut: `docs/game-additions.md` dropped that as a rule too many, and this design keeps it out.

### 8.2 Catching the Plague (the user's choice: kept)

While a plague is ongoing, each game hour outdoors in a town of the region rolls `EVENTS_PLAGUE_CATCH` (2, the user's) in 100 for the disease Plague (`DISEASE_PLAGUE`, `disease_infect` with resistance). Never at level 1 (`AILMENT_PROTECTED_LEVEL`). The temples already cure it.

It makes the plague a danger, not a picture. The user kept it, at 2 in 100 an hour (2026-11-30: "Yes, keep it").

### 8.3 Thieves by night in a crime wave

While a crime wave holds, the outdoor encounter roll in a settlement by night (`combat/encounter.c`, `EncounterOutdoors.site`) draws from the Thief (138), the Burglar (135) and the Rogue (136) in the player's level band, at twice the night's chance (`ENC_CHANCE_NIGHT`, proposal ×2). It is entry 35's hook of `docs/game-additions.md` with another list. Their pictures are read when the player arrives in the town, never when one appears.

### 8.4 A blow and a killing in the street, at war and in peace

The user's words (2026-11-30):

> "The regular folk will die as always with one blow. HOWEVER, if you strike someone with armour, you will get ganged by guards and armoured foes, all at the same time. If you're lucky, the guards allow you to surrender and escape. Otherwise, you'll most likely die if you are slow."
>
> "During ordinary days, you have civilians, class humans and guards. Assaulting someone during war should get the whole gang against you. Killing someone should get civilians to run, class humans turn hostile, guards chase after you. Assaulting someone during peace will only get that someone to strike back. If you kill him, civilians flee, you get attacked by others, guard chase you."

The street has three kinds of people: **civilians** (the townspeople), **class people** (the class folk and riders; at war, the armoured looks, 7.2) and **guards** (the watch). An **assault** is a blow that does not kill: a class person or a guard struck, who fights on. A civilian has one hit point (`PEOPLE_CITIZEN_HP`), so a blow on a civilian is always a **killing**.

| What the player does | In peace | At war (the mood's `armoured`, 7.2) |
|---|---|---|
| **Assault**: a class person or a guard struck, alive | **Only the one struck strikes back.** It turns on the player (a class person into its class, `street_turn`; a guard into the watch's fighter). Nobody else acts: the watch is not called, the street does not run | **The whole gang.** Every guard and class person within `EVENTS_GANG_RADIUS` who can see the player turns on the player at once, nearest first. The watch is called (`guards_summon`), the civilians run (`people_scare`) |
| **Killing**: a civilian struck, or anyone killed | **Civilians in sight run** (`people_scare`). **Class people in sight turn hostile**, each into its class. **The guards chase** (`guards_summon`, which raises the watch from the street as today). Murder is noted when seen, as today | **The same**: the civilians run, the class people and the guards all come. At war that is the whole gang, since most of the street is armed |

- **"In sight"** is within `EVENTS_GANG_RADIUS` (proposal: the street's scare radius, `STREET_SCARE_RADIUS`, 1536 units, about 38 m), with a ray to the player's eye that no wall stops (`street_sees`). Nearest first.
- **How many** turn at most: the street's cap on fighters, `GUARDS_CREATURES_MOST` (10, `play/people/law.h`), the struck one counted. Past it, the farthest are left walking.
- **The surrender** is FALL.EXE's offer, unchanged (`law_blow`, `combat/combat.c:119`; the decomp's `qkey.c:535..544`). The first blow that lands on the player while the watch is present puts the question (record 15), once until the street is clear, with the quiet Halt (`SOUND_HALT_WEAK`). Yes is the court (`law_guards_or_court`, surrendered), and the player lives to stand before it. That is the luck in the user's words: a fight with no guard in it, class people alone, never offers. Without the offer, or after a no, the fight goes on, and a player brought down faces the law's own end (`law_guards_or_court`, not surrendered: death under −20, a coin's toss to 0, else the court).

**The street before slice 1, and what changed** (`apps/gfall/people/street.c`; "Today" below is main `8dd02bb`, before `47805ae` built the peace column):

| | Today | The user's peace | The user's war |
|---|---|---|---|
| A class person struck | It turns; assault noted; the watch called; the street runs (`street_turn`) | It turns; nobody else acts | The whole gang |
| A civilian killed | The street runs; murder noted and the watch called when seen (`street_kill`) | The same, and the class people in sight turn hostile | The same: the whole gang |
| A class person killed | Murder noted and the watch called when seen; the street runs (`street_died`) | The same, and the class people in sight turn hostile | The same: the whole gang |

- **The peace column changes today's street** and needs nothing of the region events: it can be built now, in `street.c`, and `docs/entities.md` (Class folk) says it then. It is a rule the user chose for every day, not an event's, so it is not behind the region events' switch.
- **The war column** needs the region events' mood, and is behind their switch (section 4).
- **Decided with GAME** (2026-11-30, building slice 1):
  - **A class person struck in peace** notes nothing and calls no watch: the user's "will only get that someone to strike back" read literally.
  - **A guard struck in peace** becomes the watch's fighter and the blow lands. Until now a street guard could not be struck at all: the street's blows skipped archive 399. It notes an assault (`CRIME_ASSAULT`), since the guard is both witness and law, but calls nobody (no `guards_summon`, no scare). So the surrender offer its first blow puts (a guard is present) leads to a court for a real charge, not a trial for nothing.
  - **The one exception to "only the one struck"**: the street's patrol rule (`street_recognize`, every 0.25 s) has any other guard within 512 units (about 13 m) who sees the player join a fight the watch is in. Strike a guard with another beside him and both answer. It is today's code, kept as reading right: the law answers an attack on the law. A class person struck brings no one, since no watch is fighting.
  - **A killing calls the watch only when seen** (`street_witnesses`), as murder is noted only when seen. The class people who turn are, by their sight check, witnesses. An unseen killing scares the street and calls nobody.

No new art and no new creature: every fighter is one the street already turns.

## 9. The words

No new prose (ground rule 4). Only:

- **The notice board**: FALL.EXE's regional rumours, as `politics_board` shows them now. Under the switch, the event writes its text when it starts (the same records part D writes: 1475..1479), and **its rumour goes when it clears**, so the board never tells of a plague that ended last week. FALL.EXE keeps a regional rumour until the next round's purge; with events of days, that would be wrong.
- **On arrival**: when the player comes into a town of a region with an event, the board's line is said as a notice, as `apps/gfall/world/world.c` says the holiday's (after it, when both). Once a visit.
- **"Any news?"**: FALL.EXE's seven gossip records, 1450..1456 (witches, vampires, Daedra, artifacts, the Thieves Guild, the Brotherhood, small talk), which it never writes because they name no faction (`docs/world-economy-politics.md` 4). Under the switch, `politics_news` answers one of them when it has no faction news to tell, and 1 time in 4 when it has. Their macros are to be checked against `words.c` before they are said.
- **Labels**: `region_events` in the settings file. Nothing else.

## 10. The save

A new block of the save, and a schema bump (ground rule 5; no older save is ported):

```c
typedef struct RegionEvent {
    df_u32 start_day;      /* the day it began: the props' seed */
    unsigned char days;    /* days left in the stage; 0 not running */
    unsigned char total;   /* the whole length drawn (plague, famine), for the quarters */
    unsigned char stage;   /* 0 beginning, 1 middle, 2 end */
    unsigned char other;   /* a war: the region it is with (both sides keep it); else 0 */
    df_u32 rest_until;     /* the day it may start again */
} RegionEvent;            /* 12 bytes */
typedef struct EventsState {
    df_u32 last_roll;      /* the day of the last month's roll */
    RegionEvent ev[REGIONS][EVENTS_KINDS];
} EventsState;            /* 4 + 62 * 6 * 12 = 4468 bytes */
```

The flags themselves stay where they are, in `PoliticsState`. A save's events with no flag set are cleared on load (`events_valid`), as `politics_valid` checks its own.

## 11. On the 233

| What | When | Cost |
|---|---|---|
| The day's step | once a game day | 62 × 6 small records |
| The month's roll | once a game month | part D's rolls for 62 regions |
| The mood | when a town's corner changes (`town_near` already caches it), when a block's chunk is planned | one call, no file |
| The props | in the chunk's own steps, under the stream's budget | up to some 30 more flats a block; their pictures held as the block's |
| Shut shops | at a door | one hash |
| The Plague | once a game hour outdoors | one roll |
| The thieves | the night's encounter roll | a list swapped |

Nothing reads a file or walks the world in a frame (`docs/game-performance-audit.md`). What a town full of props costs the card and the frame is a VM check: the checklist gains a row (13.2).

## 12. Modules

| File | What it gets |
|---|---|
| `play/people/events.c`, `events.h` (new) | The clock (6.1), the roll (6.2), the chains (6.3), the stages, the mood (`events_town_mood`), shut shops (`events_building_shut`), the Plague's roll, the rumours added and removed, the state and its constants. `events_running(region, kind, &stage)` and a war's `other`, which the street talk's integration reads (`docs/game-street-talk-events.md` 3) |
| `play/people/politics.c` | Under the switch, `politics_round` skips part D and the war steps; `politics_minute` calls the day's step; `politics_news` adds the gossip; a rumour can be removed by its flag and region; the war's battle callable alone |
| `play/config.c`, `config.h` | `CONFIG_FLAG_NO_REGION_EVENTS`, `region_events=off` |
| `play/save/save.c` | The events' block, the schema bump |
| `play/combat/encounter.c` | The crime wave's night list |
| `play/people/hours.c`, its callers | `building_open` asked through `events_building_shut` |
| `places/wild.h`, `wild.c` | `TownMood`, `wild_set_mood`, `wild_mood_changed` |
| `places/people.c` | `most` scaled, the guard's share, festive; `pick(32)` named |
| `places/wildtown.c`, `places/props.c` (new) | The prop sets as a table, their pictures held and placed (7.3, 7.4) |
| `apps/gfall/world/` | The hook installed; the arrival line; `wild_mood_changed` when the player's region changed |
| `apps/gfall/people/street.c` | 8.4: in peace, an assault turns only the one struck, a killing turns the class people in sight and calls the watch (buildable now); at war, the gang, held to `GUARDS_CREATURES_MOST` |
| `play/cheats.c` | The console command (13.3) |

## 13. Checking it

### 13.1 Host tests (`make gfall-host`, a new `tests/check_events.c`)

- A plague of 5 days is 1, 3 and 1; of 30 days 7, 15 and 8; every event ends within 30 days of its start; persecution's 10..100 is held to 30.
- The month's roll with a fixed seed starts the same events; the chains raise exactly their constants; a resting event does not start.
- A war's battle: a rout sets won and lost on the two regions; no rout clears both and both rest.
- A flag with no length gets one the next day; with the switch off, the day's step and the roll do nothing and `politics_round` is today's (the politics tests pass unchanged).
- The board: an event's rumour is there while it runs and gone the day it clears.
- The mood: each event's numbers (7.2); events at once combine as 7.1 says. Over many draws at war, about 80 in 100 armed, half of them the watch, the rest townspeople; with `armoured`, the town's three looks include both plate looks.
- The props: the same seed places the same props; every one on a walkable cell or an outside tile of its block; none past `CAP_SPRITES`; none with the switch off.
- Shut shops: only the shop types, 1 in 3 over many keys, none outside a plague.
- The street's blows (8.4): in peace, an assault turns only the one struck and calls no watch; a killing makes the civilians in sight run, turns the class people in sight and calls the watch; at war, an assault or a killing turns every guard and class person in sight; all held to the cap, nearest first; the offer to surrender comes once at the first blow with a guard present, never from a fight with none.
- How often: years of month's rolls over the 62 regions, the share of region-days with an event printed and held near the user's target, 1 in 10 (6.2), within a tolerance the test names.
- The save: a round trip keeps every field; a save's event with no flag is cleared.

### 13.2 On the VM (`docs/playtest-checklist.html`)

- A plague town by day: the props, the thin street, a shut shop's door, the FPS against the same town on an ordinary day.
- A war town: the watch in the street, the crosses outside the walls. Strike a knight, or kill a passer-by in front of a guard: the street's armed come all at once; the frame rate with ten fighters on the 233.
- A stake burning in the square, its light and its sound.

### 13.3 The console

`event <war|plague|famine|witches|crime|temple> [days]` starts one in the player's region (a war with the first bordering region that has a ruler), `event clear` ends them, `events` lists the region's with their days left. For tests and the VM: the month's roll is too slow to wait for.

## 14. Left out

- **New rulers.** The user's word. FALL.EXE's news of them (1406, 1480) is untouched.
- **Alliances and outlawed enemies** (1481, 1482): text only, nothing to show.
- **The noble quests by event.** FALL.EXE asks for `R` + a letter for the event + `C` and no such quest ships (`docs/quest-hooks.md` 6.3). They would be new quests, new prose.
- **The 16 flags FALL.EXE never sets** (12..17, 21..28): they have groups and countdowns and no setter or text. What they were for is lost.
- **Prices.** FALL.EXE's daily drift and flags 19 and 20 already change them; an event does not.
- **A persecuted temple's shut doors**: `docs/game-additions.md` dropped it, a rule too many.

## 15. Open questions for the user

1. **Catching the Plague** in a plague town (8.2): answered, kept at 2 in 100 an hour (the user, 2026-11-30).
2. **Shut shops** (8.1): answered, 1 shop in 3 while the plague is ongoing (the user, 2026-11-30).
3. **80/20**: answered, 80 walkers in 100 armed, a mix of the watch and the armoured folk, and 20 civilians (the user, 2026-11-30; 7.2). The half and half within the 80 is a proposal.
4. **How often**: answered, 1 town in 10 has an event; the odds are tuned to it (the user, 2026-11-30; 6.2).
5. **Festive streets after a war won** (ours): kept, as the user kept the war's talk boost ("Keep the boost", `docs/game-street-talk-events.md`); decided for the build, 2026-11-30.

## 16. Sources

- FALL.EXE: the decomp's `docs/world-economy-politics.md` (the round, part D, the tables, the board, the gossip), `docs/quest-hooks.md` 6 (the region record, the flags, `values`, noble quests), `docs/class-folk.md` (the street's looks), `docs/plague-props-sheet.png` (the props).
- GFALL (main `764fba9`): `play/people/politics.c` and `.h`, `places/people.c` (`choose_archive`, `town_near`), `places/wildtown.c` and `wild_internal.h` (`nav`, `outside`, `CAP_SPRITES`, `wl_place_flats`), `places/town.h` (`town_buildings`), `play/people/hours.h`, `play/character/ailments.h`, `play/combat/encounter.h`, `apps/gfall/world/world.c` (the holiday's arrival line), `play/config.h`.
- Daggerfall Unity: the street's count (`PopulationManager`), as `people.c` already follows it.
