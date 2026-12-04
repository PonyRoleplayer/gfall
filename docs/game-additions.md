# Additions of our own: ideas to make GFALL better to play (2026-11-29)

Ideas only. Nothing here is approved, scheduled or built, and none of it is FALL.EXE's: these are things the original does not have that would make the game better to play on the machine it is built for. Written for fun, after the moons were tied to the night the same day. Every number below is a proposal to tune; built, each would be a named constant in the header of the module that owns the rule. A function or file named here was checked in the tree on 2026-11-29; what could not be checked says "unverified".

Entries 1 to 33 were the first pass. Entries 34 to 62 were added later the same day at the user's word ("go wild, keep it lore accurate, think in things that are actually achievable"), most of them from what FALL.EXE ships and never uses: holiday customs its texts describe and its world does not show, letters that promise what no code delivers, items with no use, crimes nothing charges. Entry 63 was added on 2026-11-30 at the user's word, from DOCUMENTER's account of a fight's sounds; what it names was checked that day. Entry 64, the same day, points to the user's design of talk in the street, `docs/game-street-talk.md`. Entries 40 and 64 were built that day, with their designs' integration (`docs/game-street-talk-events.md`); the rest remain ideas. Entries 65 to 80 were added on 2026-12-03 at the user's word, after the events' sky and music were built, and the whole list was ranked again by what it adds to the world and how easy it is. Entry 81, the mouse wheel in every list, was added and built on 2026-12-04 at the user's word ("Yes, build it"), after a survey found that no list read the wheel. An entry keeps its number for good; the tables give the rank.

The original's own missing pieces are not here: they are `docs/game-roadmap.md` and `docs/gaps-to-fix.md`. Those met on the way are at the end.

## The user's choices (2026-12-03)

The user went through the list on 2026-12-03 and chose. Build was built the same day, all sixteen; each entry's section says how. Later stays an idea. No is dropped, and kept below only for its number.

- **Build (16).** 3 Moonlight by phase; 4 Blob shadows; 15 The moons on the Status box; 20 Shelter from the rain; 21 Rain on the roof; 25 Water that moves; 32 Eclipse days; 41 Graveyards by night; 42 Bandages; 54 Sand in the Alik'r; 58 The hunter's share; 65 The hours rung; 66 Morning mist; 72 The crowd at the pyre; 76 Howls in the wild; 79 The haunted nights.
- **Later (54).** 1, 2, 5, 7, 8, 11, 12, 13, 14, 17, 18, 22, 23, 24, 26, 27, 28, 29, 30, 31, 33, 34, 35, 36, 37, 38, 39, 43, 44, 45, 47, 48, 49, 50, 51, 52, 53, 55, 56, 57, 59, 60, 61, 62, 63, 67, 68, 70, 71, 73, 74, 77, 78, 80.
- **No (8).** 6 Bones; 9 Rumours overheard; 10 Greetings by standing; 16 Arrows recovered; 19 Another beginning; 46 The telescope; 69 An omen in the sky; 75 Seasons in the street.

The user's notes, which change the entries they name:

- **20.** The street does not empty in the rain: it falls to half its people.
- **21.** Yes to the muffled rain indoors.
- **42.** A bandage heals a little when used, by the Medical skill; using one trains Medical and spends the bandage.
- **43** (Later). Holy water is a poison for the undead: it coats the weapon for a number of hits.
- **65.** The bell rings every hour, not three times a day.
- **79.** When the quests that lay the ghost are done, the haunting stops, and its tint and song with it.

## Ground rules

Every idea below obeys these six.

1. **Classic stays whole.** An addition that changes a rule gets a switch on one "Additions" page of the options, and off is FALL.EXE's behaviour. Built as one line of the settings file, `additions` (`CONFIG_FLAG_NO_ADDITIONS`, 2026-12-03), as `region_events` is; no page of the options yet. An addition that changes only a look or a comfort needs none, unless it costs disk or frames.
2. **Only ARENA2's art and sound.** Where an idea needs a picture ARENA2 does not have, the picture is drawn by code at startup, as the built-in 8 x 8 face is, and the entry says so. An idea that needs art code cannot draw is under Considered and dropped.
3. **The 233's budget.** Nothing reads a file or walks the world in a frame (`docs/game-performance-audit.md`). Each entry states what it costs and when.
4. **No new prose.** Text comes from TEXT.RSC and the talk code. New words are short labels and notices, counted in the entry.
5. **A new schema, no migration.** New saved state bumps the save's schema; older saves are not ported.
6. **The lore is Daggerfall's.** The world is the Iliac Bay in 3E 405. A claim about it comes from the game's own texts first (TEXT.RSC by record number, the 91 books of `ARENA2\BOOKS` by title), the UESP second, and the entry names the source. What only later games established is marked "later canon" and used only where Daggerfall does not contradict it. What we make up is called ours, never lore.

## Already ours, and built

For the record, what the game has today that FALL.EXE does not:

- The moons drawn at all (FALL.EXE works their phases out and never draws them), Masser red and twice Secunda's width, and both rising with the night since 53ebf89 (`docs/daylight.md`, The moons).
- An arrow staying in the wall it struck for 12 seconds, with the strike's sound (`ARROW_STUCK_SECONDS`).
- The street's class folk, its riders and armoured looks, and people running from a blow (`docs/entities.md`, Class folk).
- The view looking 80 degrees up and down (the original's 45).
- The logbook's finished and notes views.
- The bank's turning ship.
- A house that is a running quest's site lets the player in, the Thieves Guild's and the Dark Brotherhood's quests aside (807aa1f).
- The deed of a bought house in the pack: FALL.EXE has the item and its text and never makes one (`play/people/bank.h`).
- The region's events in its towns, their streets, props, sky, music and distant sounds (entry 40, `docs/game-events.md`, `docs/game-events-ambience.md`), and passers-by who stop and talk (entry 64, `docs/game-street-talk.md`).
- The player's own cries when hurt (`PAIN_*`, `combat/combat.h`; FALL.EXE plays none).
- E as the use key when no spell is readied, and part of a stack of arrows moved by "How many?" (9def2a4).
- The mouse wheel in every list and paged text: the menus' lists, the spellbook, the talk window, books, notices and long questions (entry 81).

## The list, ranked

Re-ranked on 2026-12-03, at the user's word, by two things only: how much an entry adds to the world, and how easy it is. Two tables, because a comfort is not a world: the first is what makes the Iliac Bay feel more alive, the second is what makes the game kinder to play or the machine easier to measure. Within each, an entry that adds much and costs an evening comes first. Where two add the same, the easier is first. Where an entry must wait for another (the torch, the light hook, the new indoor map), it is ranked as if that work were part of it.

Columns: the rank, then #, the entry's number, which never changes. The sixteen the user chose on 2026-12-03 are marked built and the eight the user said no to are marked dropped; the rest wait as Later (The user's choices, above). **Adds** is what the world or the player gets: High, Med or Low. **Size**: S is an evening, M a few days, L a week or more. **Who** is the session that would build it. Entries 40, 64 and 81 are built and ranked no more.

### The world

| Rank | # | Addition | What you get | Adds | Size | Who | On the 233 |
|---|---|---|---|---|---|---|---|
| 1 | 66 | Morning mist | A low fog on a woodland or marsh dawn, burnt off by eight (**built**) | High | S | GAME | Cheaper: fog culls |
| 2 | 65 | The hours rung | A town with a temple rings dawn, noon and dusk (**built**) | High | S | GAME | One sound at an hour |
| 3 | 79 | The haunted nights | Daggerfall's streets cold and eerie while its ghost walks (**built**) | High | S | GAME | None: the events' path |
| 4 | 34 | Festival streets | The street full on a feast, empty on a day of fear | High | S | GAME | None |
| 5 | 63 | Voices in a fight | A cry when a foe is near death; the street gasps and screams | High | S | GAME | One sound at a blow |
| 6 | 3 | Moonlight by phase | Bright nights under full moons, dark ones under new (**built**) | High | S and one hook | GAME, ENGINE | A light table changed once a game minute at most |
| 7 | 35 | The night the dead walk | The dead in the streets on Tales and Tallows | High | S to M | GAME | The undead's pictures, read at arrival |
| 8 | 76 | Howls in the wild | Wolves far off on a wilderness night (**built**) | Med | S | GAME | One sound every few minutes |
| 9 | 73 | Overheard, written down | A rumour heard in the street lands in the notes | Med | S | GAME | None |
| 10 | 69 | An omen in the sky | A comet over a region that has just gone to war or caught plague (dropped) | Med | S | GAME | One sky body |
| 11 | 75 | Seasons in the street | Winter's streets thin, summer's evenings late (dropped) | Med | S | GAME | None |
| 12 | 20 | Shelter from the rain | The street empties when the rain starts (**built**) | Med | S | GAME | None |
| 13 | 10 | Greetings by standing | Your reputation heard in the street (dropped) | Med | S | GAME | A roll each game half hour |
| 14 | 9 | Rumours overheard | A tavern's talk, for an hour's loitering (dropped) | Med | S | GAME | None |
| 15 | 21 | Rain on the roof | The storm heard from inside (**built**) | Med | S | ENGINE | One more voice of sixteen |
| 16 | 62 | Regional menaces | Harpies round Lainlyn, the dead in Dwynnen | Med | S | GAME | None |
| 17 | 36 | The Witches' Festival in the wilds | Sorcerers and what they summon, abroad for a night | Med | S | GAME | As 35 |
| 18 | 71 | Lights in the northern sky | A green shimmer on a clear mountain night in winter | Med | S | GAME | None: a tint |
| 19 | 54 | Sand in the Alik'r | A tawny haze for the desert's fog (**built**) | Med | S | GAME | None: a tint |
| 20 | 58 | The hunter's share | A creature's own part in its corpse (**built**) | Med | S | GAME | None |
| 21 | 56 | The change at moonrise | The beast comes with the moon, not with the date | Med | S | GAME | None |
| 22 | 17 | Campfire | A fire to rest by in the wilderness | Med | S | GAME | One sprite |
| 23 | 25 | Water that moves | The surface drifts (**built**) | Med | S | ENGINE | Two adds a vertex on a few quads |
| 24 | 32 | Eclipse days | Noon goes dark a few days a year (**built**) | Med | S after the light hook | GAME, ENGINE | None |
| 25 | 1 | Journey events | The road can waylay you; cautious and reckless trade something | High | M | GAME, a land point from places/ | One opening of the stream, as an arrival |
| 26 | 72 | The crowd at the pyre | Townsfolk stop and watch a witch burn (**built**) | High | M | GAME, places/ | A target point a walker |
| 27 | 4 | Blob shadows | People and creatures stand on the floor (**built**) | High | M | ENGINE | Twelve small blended quads at most |
| 28 | 5 | The carried torch | A light that moves with you | High | M | ENGINE | `docs/torch.md` has the numbers |
| 29 | 41 | Graveyards by night | The dead above their crypt after dusk (**built**) | Med | S to M | GAME | As 35 |
| 30 | 53 | A word from the pacified | A calmed creature points the way | Med | S to M | GAME | None |
| 31 | 51 | The bounty hunter and the sister bank | Two bank lines FALL.EXE never says, said | Med | S to M | GAME | One creature |
| 32 | 67 | Lamps lit one by one | Dusk lights a town lamp by lamp, not all at once | Med | S to M | ENGINE | A compare a lamp |
| 33 | 70 | A rainbow after rain | An arc opposite the sun when a shower ends | Med | S to M | GAME | One or two sky bodies |
| 34 | 37 | Jester's Day and the Warriors Festival | Watched pockets; brawls in the street | Med | S and M | GAME | None |
| 35 | 77 | Echoes under the earth | A dungeon's sounds come back off its walls | Med | M | ENGINE | A delay line in the mixer: measure |
| 36 | 74 | A lighter purse | In a crime wave, a cutpurse tries you, and runs | Med | M | GAME | None |
| 37 | 55 | A dungeon's own light | Each kind of dungeon lit its own way | Med | S, a floor until the torch | GAME, ENGINE for colour | None |
| 38 | 45 | Lantern, torch, candle and oil | The light as a thing carried and spent | Med | S after the torch | GAME | The torch's |
| 39 | 27 | Morale | The badly hurt may break and run | Med | M | GAME | None |
| 40 | 57 | Wild harvest | Ingredients picked from the land | Med | M | GAME, ENGINE | A ray at a use |
| 41 | 26 | Town lights from the hills | A town's glow across the dark land | Med | M | ENGINE or places/ | A few additive quads a town in sight |
| 42 | 52 | Events at sea | Storms and boarders on a voyage | Med | M after 1 | GAME | One opening of the ship |
| 43 | 47 | The Brotherhood keeps its word | Poison vials, as its letters promise | Med | M, ask DOCUMENTER | GAME | None |
| 44 | 80 | Your name in the street | The town's talk turns to you once you are known | Med | M, ask DOCUMENTER | GAME | None |
| 45 | 24 | How hurt is it | A creature's state in a word | Low | S | GAME | None |
| 46 | 23 | The watcher's eye | Seen or unseen, on the crosshair | Low | S | GAME | An OR at 20 a second |
| 47 | 15 | The moons on the Status box | "Masser is full, Secunda waning" (**built**) | Low | S | GAME | None |
| 48 | 16 | Arrows recovered | Arrows taken back from walls and corpses (dropped) | Low | S | GAME | None |
| 49 | 46 | The telescope | A magnified view (dropped) | Low | S | GAME | None; a narrower view draws less |
| 50 | 42 | Bandages | A use for Medical outside a bed (**built**) | Low | S | GAME | None |
| 51 | 43 | Holy water | A weapon against the undead, a quiet rest | Low | S | GAME | One walk of the creatures at a use |
| 52 | 44 | Offerings in kind | Religious things given at the temple | Low | S | GAME | None |
| 53 | 22 | A meal worth buying | Well fed until dawn | Low | S | GAME | None |
| 54 | 48 | A seller for the drugs | The four drugs bought, and Smuggling charged | Low | S | GAME | None |
| 55 | 50 | Casing a house | Streetwise tells who is home | Low | S | GAME | None |
| 56 | 31 | Shooting stars | A streak across a clear night | Low | S | GAME | One quad for half a second |
| 57 | 38 | The dragon of the Day of Waiting | The legend comes for the wicked | Low | S | GAME | One creature a year |
| 58 | 29 | Spell light | A cast lights the corridor for a moment | Low | S after the torch | ENGINE | The torch's |
| 59 | 49 | Keys | A door once picked stays yours | Low | S to M | GAME | None |
| 60 | 39 | The Crimson Ship | A red ship off the coast for a day | Low | M | ENGINE or places/ | One model in view |
| 61 | 60 | Books that teach | A first reading raises a skill | Low | M | GAME | None |
| 62 | 33 | Sun glare | 1998's lens flare | Low | M | ENGINE | Four additive quads, one ray at 10 Hz |
| 63 | 30 | Compact dungeons | Smaller dungeons, less memory, shorter loads | Low | L | ENGINE | Less than today |

### Comfort and the machine

| Rank | # | Addition | What you get | Adds | Size | Who | On the 233 |
|---|---|---|---|---|---|---|---|
| 1 | 68 | Brightness | A gamma setting for the CRT in a lit room | High | S | ENGINE | None: the card's table |
| 2 | 2 | Autosave | Three rotating saves at the moments that matter | High | S | GAME | Under a loading screen: a 50 to 70 ms snapshot and the write |
| 3 | 78 | Days left | A running quest's time left beside it in the logbook | High | S | GAME | None |
| 4 | 14 | Take all | One key empties a corpse or a chest | Med | S | GAME | None |
| 5 | 13 | Rest until dawn | One more line on the Rest screen | Med | S | GAME | None |
| 6 | 28 | Recent destinations | The last eight places under Find | Med | S | GAME | None |
| 7 | 7 | Timedemo | The FPS table filled by the machine itself | High | S to M | GAME, ENGINE | It is the measurement |
| 8 | 12 | The thread | Your path and the exit on the indoor map | High | S on top of the new map | GAME, ENGINE | 512 points; a line while the map is up |
| 9 | 19 | Another beginning | Start outside Privateer's Hold (dropped) | Med | S to M | GAME | None |
| 10 | 59 | The library in the logbook | Books read, kept to read again | Med | S to M | GAME | A file read when a book is opened |
| 11 | 6 | Bones | The grave of your last character, where it fell (dropped) | Med | S to M | GAME | One small file at a door |
| 12 | 11 | Quick slots | Keys 1 to 9 for a weapon, a potion, a spell | High | M | GAME | None |
| 13 | 18 | The chronicle | A dated record of your deeds, written by the game | Med | M | GAME | None; 4 KB in a save |
| 14 | 61 | The nearest of its kind | Find the nearest bank, temple or guild | Med | M, ask DOCUMENTER | GAME, formats/ | One walk of a table at a key press |
| 15 | 8 | Attract mode | A town at dusk on the screen of an idle machine | Low | M | GAME | The stream's usual cost |

## The road

### 1. Journey events

- **What you see.** A journey of several days can stop on the way. The screen that counts the days gives way to the land at the real point of the route, at that hour and in that weather: bandits or beasts round you (an ambush), a traveller's remains with something in them (a find), or a storm that makes you camp and lose half a day. When it is dealt with, the travel map goes on from where you stand. Reckless is fast and exposed, cautious slow and safe: the choice the travel map offers finally trades something.
- **The lore.** The game's own book The Real Barenziah (Part II) has a caravan keep to the side roads, which "exposed them to the hazards of robber barons, both human and orcish, and roving bands of brigands".
- **The original.** FALL.EXE never interrupts a journey. Cautious and reckless change the time, the cost and the hour of arrival and nothing else (`docs/game.md`: reckless halves the time, a cautious arrival waits for 06:10). The user expected to be waylaid, which is the case for building it.
- **How.** `play/travel/journey.c` already walks the route's pixels for the time. One roll for each day of travel (proposal: 6 in a hundred reckless, 2 cautious, doubled for the night leg of a reckless day, none aboard a ship, none on a journey of one day). An event takes the point of the route the days gone have reached, moves the clock there, and `travel_to_pose` (`places/travel.h`) stands the player on the land at that world point. An ambush is the wilderness draw a rest's encounter makes (`encounter_open_outdoors`, `encounter_place`: the climate's table by day or by night, at the player's level). A find is `ground_pile` with a treasure table. A storm camp is time and fatigue alone, with the day's weather forced to the storm.
- **Cost.** Nothing in a frame. One opening of the stream, under the loading screen an arrival shows anyway.
- **Watch for.** A sea or lake pixel on the route: refuse it by its climate id and take the next land pixel along. A slope with no floor for the body: `spawn_find`'s ring test finds the stand point, as it does for a spawned creature. A quest with a deadline: an event costs hours, never days. The switch is this list's most important one: off, a journey is the original's.

### 17. Campfire

- **What you see.** "Make camp" on the Rest screen, outdoors and outside a town. The campfire of Privateer's Hold stands by you while you rest and for an hour after. A rest by a fire is half as likely to be broken (proposal).
- **How.** The hold's campfire flat, the one whose use opens Rest (`docs/game.md`), spawned through the transient pool (`spawn.c`: 64 entities, never kept, gone by leash when the player walks off). `play/character/rest.c` owns the screen; the chance it halves is the rest's roll in `combat/encounter.h`. Whether a spawned flat can carry the flame's sound emitter is unverified.
- **Cost.** One sprite.
- **Watch for.** No fire indoors or in a dungeon. It pairs with journey events: a storm camp is a camp with a fire.

### 28. Recent destinations

- **What you see.** Under the travel map's Find: the places the active quests name, then the last eight travelled to.
- **How.** `play/travel/travelmap.c`. Eight region and index pairs in the save, a new schema. The quests' places are the ones the logbook already names.
- **Cost.** None.
- **Watch for.** A place a quest has not revealed yet must not show before the quest reveals it.

## The night and the sky

### 3. Moonlight by phase

- **Built (2026-12-03).** `play/moonsky.c` `moonsky_light` and `play/outdoors.c` `outdoors_moonlight`: the night's land light 0.75 to 1.35 of the rows by the moons' lit share over the treeline, Masser leaning it red, through the engine's tint, whose land layer may now brighten (`DAYLIGHT_TINT_LAND_MOST`). `docs/daylight.md`, Moonlight by phase.
- **What you see.** Nights differ. Both moons full and over the treeline: a bright night with Masser's red in it, light enough to cross the wilderness by. Both new, or behind an overcast sky: dark, the lamps and windows the only light. The light comes up as Masser clears the trees at about 18:20 and goes with Secunda before dawn.
- **How.** A moon's lit share is its distance from new, `|16 - phase| / 16` of `moon_phase` (0 full, 16 new). `play/moonsky.c` already has each moon's opacity each frame, by the treeline and the weather. Their sum scales the night's ambient and key light (proposal: 0.75 to 1.35 of today's rows), and Masser's share leans the key to red. The night's rows are the engine's (`daylight.c`); the game needs one call to scale them, made when the value changes and at most once a game minute. That call is the one thing to ask ENGINE for, and eclipse days use it too.
- **Cost.** Nothing in a frame. Whatever a change of the light's table costs (`daylight_table`), once a game minute at most: ENGINE to say.
- **Watch for.** Dungeons and interiors must not change. The lit windows and the lamps must not scale with it. The floor of 0.75 is the number to tune on the VM: a night too dark to play on a CRT in a lit room is worse than a flat one.

### 15. The moons on the Status box

- **Built (2026-12-03).** `moonsky_status` (`play/moonsky.c`) adds "Masser is full, Secunda waning." under TEXT.RSC 22 in the Status box (`seam_status_intro`, `apps/gfall/boot.c`).
- **What you see.** The Status key's first box (TEXT.RSC 22: the town, the time, the date, the region, the law's opinion) gains a line: "Masser is full, Secunda waning."
- **How.** `set_status_intro` (`play/play.h`) fills that box; `moon_phase` gives the word. A lycanthrope reads their night in it.
- **Cost.** None. New words: full, waning, new, waxing.

### 26. Town lights from the hills

- **What you see.** By night a town within sight shows as a few warm points on the dark land, more for a city than for a hamlet. Walking toward them, they give way to the town's own windows and lamps. It is also how to find a town at night without the map.
- **How.** Every location's pixel is in `formats/worldmap.c`, and the far ground is baked a chunk at a time (`places/wildland.c`). For each town in the far ring, a handful of small additive quads at its place, under the state the lit windows already use (`glide_glow`), their strength the lamps value `daylight.c` gives for the hour. ENGINE's, or places/.
- **Cost.** A few quads for each town in sight; eight towns would be a crowded horizon.
- **Watch for.** A light past the fog must fade with it. A light must not shine through a hill: depth-tested against the far ground. A town the stream has loaded draws its own lights, so the far points stop where the chunks begin.

### 31. Shooting stars

- **What you see.** On a clear night, every few minutes, a streak crosses a piece of the sky in half a second.
- **How.** The sky holds four bodies (`SKY_BODIES`) and the moons use two. A third takes a streak drawn by code into its 64 x 64 cutout once (rule 2), shown at a random place above the treeline, faded by its alpha over some thirty frames, then hidden. It lives beside the moons in `play/moonsky.c`.
- **Cost.** One quad for half a second.
- **Watch for.** A body has a place, a size, a tint and an alpha, and no turn: the streak's slant is in its picture. Decoration only; no rule hangs on it.

### 32. Eclipse days (a wild card)

- **Built (2026-12-03).** `outdoors_eclipse` (`play/outdoors.c`): on days 44, 134, 224 and 314 of the year, dark for 20 minutes round noon and fading over 15 either side, the day's land and sky taken toward dusk's colours; the street runs as it begins (`people_scare`); a sun-hurt character is unburnt while it is half dark or more (`outdoors_unburnt`, `ench_daylight`).
- **What you see.** A few days a year, at noon, the light fails: for twenty game minutes the day falls to dusk's colours and comes back. The street's people run for shelter. A vampire walks unburnt until it passes.
- **How.** The decomp's `docs/moons.md` (section 3) cites the lore's solar eclipses, "several times a year"; FALL.EXE has none. The dates are a small table of our own (proposal: four). The light is moonlight's engine hook, scaling the day's rows this time. The people's run is `people_scare` over the whole street. The vampire's sun damage is gated where it is dealt.
- **Cost.** None.
- **Watch for.** The day sky is a painted picture. Unless it darkens with the light, the eclipse reads as a passing cloud and is not worth building. **Answered (2026-11-30, ENGINE `643bc6c`)**: the sky takes a tint through the card's constant colour at no cost (`daylight_set_tint`, `docs/daylight.md`, A game's tint), so a darkened noon is within reach.

## Dungeons

### 12. The thread

- **What you see.** On the indoor map, a thin line where you have walked since the door, and the exit marked. Daggerfall's dungeons are its fame and its pain; the thread turns an hour lost into a way back.
- **How.** A point for every 256 units walked, in a ring of 512 (some 6 KB, for the place the player is in only), drawn as a line through the map's own view. It belongs to the modern indoor map the user wants next, and the exit's mark is one of classic's that `docs/automap.md` lists as not done. The engine's part is a line of points in `gfx_automap`: ENGINE.
- **Cost.** Nothing while the map is shut. 511 short lines while it is up.
- **Watch for.** A teleport breaks the line: start a new stroke there. Keeping the thread across a save is 3 KB more and a new schema; dropping it at the save is free.

### 16. Arrows recovered

- **What you see.** An arrow standing in a wall can be taken back with the use key. An arrow that struck a creature may be found in its corpse. Half break (proposal).
- **How.** A stuck arrow is already a thing with a timer (`ArrowInfo.stuck` in `combat/dungeon.h`, `ARROW_STUCK_SECONDS`): give it a usable that returns one arrow to the pack's stack. `combat/blows.c` counts the arrows that struck each creature and puts the whole ones into its corpse when it dies.
- **Cost.** None.
- **Watch for.** The arrow returned must be the make that was shot: the shot has to remember its template.

### 23. The watcher's eye

- **What you see.** The crosshair dims while no creature that is awake has seen you. It says seen or unseen, never from where.
- **How.** Each creature already keeps its sight's answer between thinks (`FOE_SIGHT_PERIOD`, 20 a second, `combat/motor.c`). The HUD reads "any awake creature sees me" from those: no new ray.
- **Cost.** An OR over the place's creatures 20 times a second, on a walk that happens anyway.
- **Watch for.** With the crosshair off there is nowhere to show it; where else the HUD could carry a mark is unverified. It must not betray a creature the player has not noticed: one bit, no direction.

### 24. How hurt is it

- **What you see.** Info mode on a creature gives its name and its state in a word: unhurt, wounded, badly wounded, near death (quarters of its health).
- **How.** The Info click through the use key's ray (`docs/interact.md`). What Info says of a creature today is unverified. Four new words.
- **Cost.** None. It is the worded answer to a health bar, which would break the period's look.

### 27. Morale

- **What you see.** A human enemy or an animal under a quarter of its health may break and run, then turn at bay. The undead, daedra and atronachs never do.
- **The original.** FALL.EXE has no fleeing, for people or for creatures (DOCUMENTER, 2026-11-29). The street's people already run in ours; creatures do not.
- **How.** A flee state in the creatures' step (`combat/motor.c`): away from the player for 6 seconds at most (proposal), once for each creature, then the fight again. The roll is made when a blow takes it under the quarter, by the levels' difference.
- **Cost.** None.
- **Watch for.** A chase through a maze is a chore: the 6 seconds and the once are the guard against it. A fleeing enemy shows its back, which the original's backstab already rewards.

### 30. Compact dungeons

- **What you see.** An option: a dungeon that is not the story's is built from fewer blocks. Shorter loads, shorter crawls.
- **How.** As I remember it, Daggerfall Unity's "smaller dungeons" keeps a dungeon's main block and its border; that rule is unverified here and is to be read from its documents before it is relied on. On this machine it is a memory feature as much as a taste: a place's heap at the door is 9 to 12 MB of the 64 (`docs/game-performance-audit.md`), and it grows with the blocks. The block list is assembled in places/ (`world.c`, `dunstream.c`): ENGINE's.
- **Cost.** Less than today, in memory and in loading.
- **Watch for.** A quest puts its target on a marker of some block: the quest's draw must be made among the blocks kept. A save made with the option on must say so, or its place rows name blocks that are gone. The largest item on this list; worth it only if the VM says memory hurts.

## Towns and people

### 9. Rumours overheard

- **What you see.** An hour loitered in a tavern gives one rumour, as a notice: three a visit at most. The region's politics and news reach the player without asking twenty people.
- **How.** `play/character/rest.c` knows an hour of loitering has passed and where. The rumour comes from the talk window's own sources (`rumour_for` and `rumor_pick_news`, `people/talkwin.h`), asked for one of the tavern's own people so the faction is right.
- **Cost.** None.
- **Watch for.** A quest's rumour must not be spent by being overheard: the talk code decides what an asking uses up, and overhearing must not count as an asking.

### 10. Greetings by standing

- **What you see.** Walking a street by day, now and then a passer-by speaks first: the talk window's own friendly, neutral or hostile greeting, in the notice feed, by your reputation with their class and by the law. A hero is hailed; a wanted player hears what the town thinks.
- **How.** The talk window already picks a greeting for a person (`people/talkwin.h`: the greeting is the first line said, a hostile one is shown as a message). The same pick, made for the nearest walker within a few steps, one each game half hour at most (proposal), none at night when the street is empty.
- **Cost.** A roll each game half hour.
- **Watch for.** The notice feed holds 16 rows for some two seconds each: a greeting must not push a combat or quest line out. No new prose: every line is one the talk window can already say.

### 20. Shelter from the rain

- **Built (2026-12-03).** `people_sheltering` and `PEOPLE_SHELTER_PERCENT` (`places/people.c`): rain, a storm or snow fill the street to half, the user's choice; nobody vanishes, fewer come. `docs/entities.md`, Townspeople.
- **What you see.** When rain, thunder or snow begins, the street's people run for it, and the street stays thin until it clears. The watch stays at its post.
- **How.** The weather's change of kind (`weather.c`) sets the street running once (`people_scare`, the motor that already flees a blow), and the street's count (`people_slots` in `places/wildtown.c`) is cut while it lasts (proposal: to a quarter in rain and thunder, to a half in snow).
- **Cost.** None.

### 21. Rain on the roof

- **Built (2026-12-03).** The engine's `Soundscape.roof` (`ambience.c`), set for a house's soundscape: the rain at 35 in 100 and a storm's thunder on its own clock, muffled; none in a dungeon. `docs/sound.md`.
- **What you see.** Inside a building while it rains: the rain's loop, quiet, and the thunder dulled. A tavern in a storm.
- **How.** The place's sounds are decided once a frame in the engine's `ambience.c`. Indoors, with the weather outside wet, it would keep the weather's loop at the volume the engine already gives a voice behind a wall (`SOUND_MUFFLE`, 35 in a hundred). ENGINE's.
- **Cost.** One more voice of the mixer's sixteen.
- **Watch for.** Not in a dungeon: the earth is not a roof.

### 22. A meal worth buying

- **What you see.** A tavern's meal leaves you well fed: fatigue falls a quarter slower until the next dawn (proposal). Nothing is taken from a player who does not eat.
- **How.** `meal_at` (`people/lodging.c`) charges for the meal, shows its text and restores health, twice the price, as FALL.EXE's `tavern_buy_food` does. Ours adds a flag and the minute it ends, in the save: a new schema.
- **Cost.** None. Hunger as a penalty is under Considered and dropped; this is its harmless half.

### 64. Talk in the street (built)

- **What you see.** Two passers-by stop facing each other and talk. Their lines show at each one's sprite to be read, not heard: a greeting, a rumour, and they walk on.
- **The design** is its own document, the user's of 2026-11-30: `docs/game-street-talk.md`. Townspeople, the watch and the adventurers all talk. Every line is FALL.EXE's own TEXT.RSC, the rumours are the factions' and the quests' news and FALL.EXE's gossip it never says, and there is no new prose. How it changes during the region's events and a town's (a killing seen, the watch's hunt) is `docs/game-street-talk-events.md`, built after both.
- **Cost.** A pair looked for twice a second, a sight ray a few times a second per talk, a few lines of text a frame: a VM check.
- **Watch for.** Entry 9 (rumours overheard in a tavern) and entry 10 (greetings by standing) are near it and stay their own ideas.

## Comfort

### 2. Autosave

- **What you see.** Three saves named for it, the oldest replaced in turn, written when a journey starts, at a dungeon's door, and before a rest of several hours.
- **How.** `save_write` (`play/save/save.c`) into three slots kept for it. Never on a timer while playing: the save's snapshot reads the frame back from the card (`gfx_thumbnail`, 50 to 70 ms in the VM's log), and the three moments chosen all sit behind a loading screen or the Rest screen.
- **Cost.** The snapshot and the write, where nobody sees them.
- **Watch for.** The writer refuses a dead character and any state it cannot check: a refused autosave is skipped and logged, never a message box. The disk can be full (`fs_free_bytes`, `docs/files.md`). A switch, for whoever wants no writes of their own.
- **Why now.** Two reports were never reproduced: the clock that stopped after a court case, and a crash entering a second building during a pursuit. Each would have left a save from minutes before it.

### 11. Quick slots

- **What you see.** Keys 1 to 9 hold an item or a spell. A weapon is made ready, a potion drunk, a spell readied as Recast readies the last. No bar on the HUD: a notice names what was readied.
- **How.** Nine actions more in `play/config.c`'s table, rebindable like the rest. Assigned in the inventory or the spellbook by resting the pointer on a row and pressing the digit. Saved as an item's id or a spell's number, a new schema, and found again by that id at load and checked, as every reference across a session is.
- **Cost.** None.
- **Watch for.** A slot whose item was sold or broke says so in a notice and empties. A stack of potions holds its slot until the last is drunk.

### 14. Take all

- **What you see.** In a corpse, a pile or a chest, one key takes everything the pack can carry.
- **How.** The two-list inventory page (`apps/gfall/screen/packpages.c`) and the moves it already makes one at a time. No such key exists today.
- **Cost.** None.
- **Watch for.** A quest's item taken this way must fire what taking it by hand fires.

### 13. Rest until dawn

- **What you see.** A third way to rest: until 06:00.
- **How.** `play/character/rest.c` has "for a while" (1 to 99 hours) and "until healed". This is the first, with the hours worked out to `DAWN_MINUTE`.
- **Cost.** None.

### 18. The chronicle

- **What you see.** A fourth view of the logbook, written by the game: dated lines for a first arrival in a town, a level gained, a quest done or failed, a rank in a guild, a day in court, a disease caught or cured, a house or a ship bought, a kind of creature slain for the first time. After it, a page of deeds: days on the road, dungeons entered, the kinds most slain.
- **How.** An event is a day, a kind and two numbers: 8 bytes. The line is composed when the page is shown, from names the tables already hold, so no text is saved. 512 events are 4 KB in a save, a new schema. The logbook's views are in `apps/gfall/screen/bookpages.c`.
- **Cost.** None.
- **Watch for.** New words: one short pattern for each kind of event, a dozen in all. The oldest events drop when the ring is full; the firsts (a town, a kind) are kept as counted bits apart.

### 19. Another beginning

- **What you see.** At the end of character creation, a choice of where the story starts: in Privateer's Hold, as ever, or outside it with the starting gear.
- **How.** The game already knows how to stand the player outside the hold: a dungeon's outside is landed on by its way down, as the hold first left is (`travel_go_to_place`, `places/travel.h`). The story's timers start the same either way. What the hold's own treasure is worth to a new character is not given: the choice costs that, and says so.
- **Cost.** None.
- **Watch for.** It also saves a tester the hold on every new character, which has been every build.

### 81. The wheel in lists (built)

- **What you see.** The mouse wheel scrolls every list the player can move through, as its arrows do, and turns the pages of paged text. FALL.EXE read no wheel. Until this, GFALL's only uses of it were the town and dungeon maps' zoom and the "How many?" box.
- **Where.** In character creation: the class list, the custom class's three pickers (skills, the special advantages and disadvantages, their choices), and a class question's words. In play: the inventory's two columns (the pack, and a pile, chest, corpse or shop); the list popup every service shares (a tavern's food and drink, a guild's training and identify, the Identify spell, a library's shelf, houses for sale, the magic items key, the spellmaker's and item maker's pickers, potion recipes); the spellbook and the Mages Guild's spell shop; the character sheet's skill list; the logbook; a book; a notice longer than its page; a question longer than its page (quest offers); the potion maker's ingredients; the item maker's items; the talk window's list and its answers.
- **How.** The window already counts the wheel's notches into `PlayIn.wheel` on every screen (`docs/input.md`). One helper, `ui_wheel_top` (`play/ui/ui.c`), moves a list's first row shown by the notches and holds it to the list. Each list's frame calls it: `possessions_frame` (`play/items/possessions/possessions.c`) reaches every page of the possessions and its popups, and `screen_keys` (`play/play.c`) calls `chargen_wheel` for character creation. A notch is a row of a list (`UI_WHEEL_ROWS`), a row of three for the potion maker's ingredients (`INGREDIENT_COLS`), a page of paged text and an entry of the logbook (`UI_WHEEL_PAGES`). Rolled away from the player shows what is above. Tested in `tests/check_ui.c` (`check_wheel_lists`: the helper, the popup, the inventory's columns, the spellbook, a long notice and a long question), `tests/check_game.c` (the class list) and `tests/check_talkwin.c` (the list and the answers).
- **Rules a later edit keeps.** The wheel moves the view, never a selection: the class highlighted for Enter, the spell selected in the spellbook or the spell shop, and the row picked in a popup stay as they were, and a click still picks. It never closes a notice, never answers a question, never picks a row and never turns past the last page. Where a screen has two lists, the pointer picks: on the inventory, the other side's column (from `INVENTORY_OTHER_X`) scrolls under the pointer and the pack's anywhere else; in the talk window, the answers scroll right of the list's arrows and the list anywhere else. A page repaints on the wheel (`possessions_frame` counts it as it counts a key, and `chargen_wheel` moves the chargen revision). A screen that returns early when no key or button is down lets the wheel through (the spellbook's scroll, the logbook, a long question's pages). In the spell shop, Up and Down bring the view back to the selection however far the wheel (or the scroll arrows) took it, then nudge it a row as FALL.EXE's list did (`spellshop_show_selected`), so the spell a key moves to is always in sight.
- **Cost.** None: a few comparisons on the frame a notch comes, and the page's usual repaint.
- **No switch.** It changes no rule, only a comfort (ground rule 1).

## Showing off the Voodoo

### 4. Blob shadows

- **Built (2026-12-03).** `draw_entity_shadows` (`engine/gfx/drawflat.c`): the nearest twelve, a disc made by code multiplied onto the floor under each, the floor cached a quarter second, none on a hillside; `shadows` in the console. `docs/sprites.md`, Blob shadows.
- **What you see.** A soft dark disc under each person and creature near you. The sprites stop sliding over the floor and stand on it.
- **How.** One 16 x 16 alpha picture drawn by code (rule 2). In the entity pass (`drawflat.c`), a floor quad under each of the nearest twelve. A walker's feet are known. A flyer needs the floor under it, which the collision already answers (`collide_floor_at`), asked a few times a second for each, or it gets none. ENGINE's.
- **Cost.** Twelve small blended quads. A blended pixel reads the frame buffer, the card's dearest kind (`docs/torch.md`), but the area is a few hundred pixels each.
- **Watch for.** Outdoors on a slope a flat disc cuts into the hill: tilt it to the land's normal or draw none past a slope. No shadow in the dark: scale it by the place's light.

### 5. The carried torch

- **What you see.** The dungeon near you is brighter than the dungeon far from you, and the light moves as you do.
- **How.** Designed and costed in `docs/torch.md`, not built: the torch lives in the card's fog table, the ambient raised near the eye, the place exactly as today past its reach. A Light spell and a torch among the items would use it.
- **Cost.** The doc's own numbers.
- **Watch for.** Its limits are in the doc: one colour, and depth rather than distance.

### 29. Spell light

- **What you see.** A cast, or a spell bursting on a wall, lifts the light near you for a fraction of a second.
- **How.** The torch's own mechanism, pulsed: nothing to build before the torch is. Brightness only, since the fog table has one colour.
- **Cost.** The torch's.

### 25. Water that moves

- **Built (2026-12-03).** A 32 × 32 ripple made by code (`engine/gfx/drawpics.c`) on the surface, texture times the water's colour, drifting with real time (`glide_water_tex`); `waterdrift` in the console. The picture tiles by construction. `docs/water.md`, Water that moves.
- **What you see.** A dungeon's water drifts instead of lying like glass.
- **How.** The surface is a few translucent rectangles (`docs/water.md`); nothing animates it today. Its texture coordinates take a slow offset each frame. ENGINE's.
- **Cost.** Two adds a vertex on a handful of quads.
- **Watch for.** The water's picture has to tile for the drift to be seamless: unverified.

### 33. Sun glare (a wild card)

- **What you see.** Look toward the sun and a row of pale discs strings across the screen, as every 3dfx demo of 1998 had.
- **How.** The sun's direction is the day's key light (`daylight.c`). While it is in view and one ray, ten times a second, finds nothing between, three or four additive discs drawn by code lie along the line through the screen's centre. ENGINE's.
- **Cost.** Four additive quads and a ray at 10 Hz.
- **Watch for.** The day sky is a painted picture, and its painted sun may not stand where the light's vector says: if they disagree the flare hangs from nothing. Look at the sky files before anything else.

## For the machine on the shelf

### 7. Timedemo

- **What you see.** A console command that flies fixed paths through a handful of places, thirty seconds each, and writes the least, mean and most frames a second and the profile's stages for each to a log beside the program.
- **How.** The frames are `pace.c`'s count and the stages are what `prof log` already writes (`docs/profile.md`). A path is a few dozen poses, taken by a second command while a tester walks, and played back with the input off. The game's console commands are added in `play/cheats.c` (`cmd_add`).
- **Cost.** It is the measurement.
- **Watch for.** Two runs must be the same run: the hour, the weather and the random stream forced, loading timed apart from playing. It fills the checklist's FPS table (`docs/playtest-checklist.html`) by itself and makes any change measurable on the real 233, before and after.

### 8. Attract mode

- **What you see.** Left alone at the title for a minute, the game circles slowly over a town from dusk into night: the moons rising, the windows lighting, people in the streets, the title's song. Any key returns.
- **How.** The stream already follows a flying camera (LEVELFALL's Stream World), and the path is the timedemo's code with a circle for a path. No HUD. Where the title's idle time is counted is unverified.
- **Cost.** The stream's usual cost; nobody is playing.
- **Watch for.** It opens a place, so it needs the heap a place needs, and the title must come back clean: the session's fresh start (`docs/game.md`, A session's start) is the test.

### 6. Bones

- **What you see.** A new character, in the dungeon where the last one died, finds a pile where it fell. Info reads who it was, of what level, on what day, and what killed it. A few of its plain things are in the pile.
- **How.** A record of the place's key, the spot, the name, the level, the date, the killer's kind and a few item templates, in a file beside the program (`docs/files.md`), sixteen graves at most and the oldest replaced. It is not in a save: it passes between characters by design. The pile is `ground_container` and the place's own pile art.
- **Cost.** One small file read at a door.
- **Watch for.** A reload must not double the dead character's gear. The grave is therefore written only when the character is given up: when, after the death, a new character is made with no save loaded between. Plain items only, none enchanted, none a quest's. NetHack has done this since 1987, which suits the period.

## The calendar alive

FALL.EXE has 53 holidays. On arrival in a town it says one text for the day (TEXT.RSC 8350 to 8402, `TEXT_HOLIDAY_FIRST`) and applies a handful of prices and free things (`HOLIDAY_*`, built). The texts describe far more than the game shows. These entries show it. The original's prices are untouched by all of them.

### 34. Festival streets

- **What you see.** On a feast the street is full, and on a night feast it stays peopled after dark, under the moons. On a day of fear it is empty: doors shut, nobody out.
- **The lore.** The game's own texts. Full: New Life, Harvest's End, and the regional parties (Othroktide in Dwynnen, Dancing Day in Daggerfall, the Fire Festival in Northmoor, Tibedetha in Alcaire, and the rest). By night: the Moon Festival of Glenumbra Moors, "in honor of Secunda, goddess of the moon ... a time of feasting and merriment" (8396). Empty: the Day of Shame, when "no one leaves their houses" (8368), and the Day of Waiting, when "everyone locks himself up inside" (8363). The book Holidays of the Iliac Bay tells the same days.
- **How.** `holiday_today` (`tables/holidaydefs.h`) gives the day's number for the region. A table of our own gives each of the 53 one of four moods: ordinary, festive, night feast, shut in. The mood is read where the street's count and its emptying at night are decided (`people_slots` in `places/wildtown.c`, the street in `apps/gfall/people/street.c`).
- **Cost.** None.
- **Watch for.** Where a text says only "holy" or "solemn" (Ovank'a, the Day of Lights, Koomu Alezer'i) the mood is ordinary: a full temple cannot be shown. The mood of a day whose text does not say is ours. It shares its hook with entry 40: build them together.

### 35. The night the dead walk

- **What you see.** On the night of Tales and Tallows (3 Hearthfire, everywhere) and, in Daggerfall's own region, of the Day of the Dead (13 Rain's Hand), the street empties at dusk and the dead come: skeletal warriors, zombies, now and then a ghost, until dawn. Indoors is safe.
- **The lore.** TEXT.RSC 8387: "even the most lighthearted avoid the dark streets ... for everyone knows the dead do walk tonight." 8367: "The superstitious say that the dead rise on this holiday to wreak vengeance on the living. It is a fact that King Lysandus' spectre began its haunting on the Day of the Dead, 3E 404." Holidays of the Iliac Bay ties the Day of the Dead to the Bretons' old ancestor worship.
- **How.** The outdoor encounters already tell a settlement from the wilds (`EncounterOutdoors.site`) and roll more often by night (`combat/encounter.h`). On these nights, inside a settlement, the roll draws from the table of the undead (the cemetery's, `DUN_TYPE_CEMETERY`, `tables/enemies.c`) in the player's level band, and more often (proposal: 1 in 8 a roll). The street's people are shut in by entry 34.
- **Cost.** The undead's pictures are a file read (`EncounterOutdoors.art`). Read them when the player arrives in a town on that day, or at dusk before the first is placed: never at the moment one appears.
- **Watch for.** A weak character must be able to sit the night out: the dead keep to the streets and break no door. Lysandus's own ghost and his cry in Daggerfall are the original's quest (`S0000977`), running today and not touched.

### 36. The Witches' Festival in the wilds

- **What you see.** On the night of 13 Frostfall the wilderness is busy: mages, sorcerers, nightblades and battlemages, a lamia, and for a strong character what they have summoned. The towns are as ever.
- **The lore.** TEXT.RSC 8392: "Demonologists, conjurors, lamias, warlocks, and thaumaturgists meet in the wilderness outside %cn, and the creatures created or summoned there may plague Tamriel for eons. Most wise men choose not to wander this night." The UESP (Lore:Witches Festival) notes the day is also Mephala's summoning day, which the summoning calendar already has.
- **How.** That night, outside a settlement, the wilderness draw (`combat/encounter.c`) takes its kinds from a list of our own of FALL.EXE's creatures: Mage, Sorcerer, Battlemage, Nightblade, the Lamia, and a Daedra Seducer above a level to be chosen. Twice the usual chance.
- **Cost.** As entry 35.
- **Watch for.** Which kinds stand for a "demonologist" or a "thaumaturgist" is ours. The Mages Guild's prices that day are the original's.

### 37. Jester's Day and the Warriors Festival

- **What you see.** On Jester's Day (28 Rain's Hand) pockets are watched: picking one is half as likely to succeed (proposal). On the Warriors Festival (20 Sun's Dusk) two of the street's armed folk square off here and there, and stop at first blood.
- **The lore.** TEXT.RSC 8369: "The Thieves Guild finds particular attention as everyone looks for pickpockets in particular." 8398: "the low prices also tempt many an untrained boy to buy his first sword and the normally quiet %cn streets ring with amateur skirmishes."
- **How.** `steal_pocket` (`people/steal.c`) is given the day. A skirmish makes two of the street's class folk opposed for a bout: creatures of opposed sides already fight (`docs/game-roadmap.md`), and the bout ends when one is under half its health.
- **Cost.** None.
- **Watch for.** A bout is nobody's crime and calls no watch. Nothing is to be looted from a fight the player did not join. The pickpocket's half is S; the skirmish is M.

### 38. The dragon of the Day of Waiting (a wild card)

- **What you see.** On 9 First Seed, in the region that keeps the day, the streets are empty (entry 34). A player the law of that region thinks wicked, out in the open, meets a dragonling come in from the desert. An honest player sees an empty day.
- **The lore.** TEXT.RSC 8363: "Every year at that time, a dragon is supposed to come out of the desert and devour the wicked, so everyone locks himself up inside."
- **How.** One `encounter_place` of the Dragonling, FALL.EXE's only dragon, in the first outdoor hour of that day there, when the region's legal reputation is under the mark the law already uses for bad standing (`LAW_BAD_STANDING`, `people/law.h`). Once a year.
- **Cost.** One creature.
- **Watch for.** That the legend is true is ours: the text says "supposed to".

### 39. The Crimson Ship (a wild card)

- **What you see.** On the Day of Shame, from the shore, a ship stands far out on the water, dark red. No one is on the street to see it with you. It is gone the next morning.
- **The lore.** TEXT.RSC 8368: "It is said that the Crimson Ship, a vessel filled with victims of the Knahaten Plague who were refused refuge hundreds of years ago, will return on this day."
- **How.** One of ARCH3D's ship models, the ones the bank sells and turns in its preview, placed for the day beyond the nearest sea off a coastal town of the region, with no collision and no way aboard. ENGINE's or places/. Whether a placed model can be drawn under a tint is unverified; without one it is a ship, not a crimson one.
- **Cost.** One model in view, near the far clip.
- **Watch for.** The far clip and the fog may take it before the eye does: try the distance first. FALL.EXE's table keeps the day to one region, though the text says "all along the seaside of Hammerfell".

## The world's troubles

### 40. The news in the streets (built)

- **Superseded and built** (2026-11-30) by `docs/game-events.md`, the user's design of the whole system: the events last days, come monthly, and show as a town's mood and props, with the plague's shut shops and the war's 80/20 watch. What follows is the first idea, kept for the record.

- **What you see.** A region's troubles show in its towns. At war: more of the street's folk are the armoured looks and the riders. In plague or famine: the streets are thin. In a crime wave: thieves and burglars are abroad in its towns by night. On arrival, one line of the region's notice board is said as a notice, so the player knows why.
- **The lore.** The game's own. FALL.EXE rolls war, plague, famine, witch burnings, crime waves and persecuted temples for each region and tells them only as rumours and on notice boards (`play/people/politics.c`; the decomp's `docs/world-economy-politics.md`).
- **How.** `region_flag` reads `REGION_WAR_ONGOING`, `REGION_PLAGUE_ONGOING`, `REGION_FAMINE_ONGOING` and `REGION_CRIME_WAVE`. The flags live in play/ and the street in places/, so the app passes a mood down, the same hook as entry 34. The street's looks are drawn in `places/people.c` (`folk_of_town`); a war leans the draw to the armoured ones. The thieves are the night roll of entry 35 with Thief, Burglar and Rogue. The line is `politics_board`'s first.
- **Cost.** None.
- **Watch for.** Nothing here changes a price or shuts a door: prices already move with the region (`REGION_PRICES_HIGH`). A persecuted temple shutting its doors would be a rule, and is left out.

### 41. Graveyards by night

- **Built (2026-12-03).** In `encounter_minute` (`play/combat/encounter.c`): at night on a graveyard's pixel no running quest names, three times the night's roll from the crypt's table, the undead alone, placed unseen round the player rather than at the graves (where the stones stand is not known to the encounters). Inside the graveyard's own blocks as well as on the rest of its pixel: the site calls the blocks a settlement, and until 2026-12-04 the roll asked for no settlement, so the stones themselves had none (`docs/fixed-bugs.md`). Under the `additions` switch.
- **What you see.** A graveyard after dusk is not empty. The dead of its crypt walk among the stones until dawn; by day it is a quiet place.
- **The lore.** Ours, in the spirit of the texts of entry 35. Graveyards are places of FALL.EXE's map with a crypt beneath. Their howl and creepy bird are FALL.EXE's noises and play today (`play/noises.c`).
- **How.** The location's type at the player's pixel (`WORLDMAP_GRAVEYARD`, `formats/worldmap.h`), the night's outdoor roll with the cemetery's table, the creature placed near the graves (`encounter_place_at`) and not round the player.
- **Cost.** As entry 35.
- **Watch for.** Quests send players to graveyards by night, the Dark Brotherhood's letters among them (TEXT.RSC 6611). No dead walk at a graveyard that is a running quest's site (`quest_site_in_use`).

### 62. Regional menaces

- **What you see.** Some regions have a danger of their own in the wilds: harpies round Lainlyn, the undead in Dwynnen, vampires on Betony by night, orcs in the Orsinium Area.
- **The lore.** The book Ghraewaj: "Harpies are indeed a common nuisance in the Iliac Bay, particularly around Lainlyn." TEXT.RSC 8357: Baron Othrok "took Dwynnen from the undead forces who claimed it in the Battle of Wightmoor." 8390: the children of Betony "stolen from their homes by vampires one night". Wayrest, Jewel of the Bay: "the orc capitol Orsinium had grown like a poison weed to the north"; the Orsinium Area is a region of FALL.EXE's map.
- **How.** The wilderness draw gets one more entry by the region at the player's pixel, tried first one time in four (proposal). A small table of our own: region, kind, and night only or not.
- **Cost.** None.
- **Watch for.** The level band still rules: no vampire for a level 2 character, the entry is passed over. That a text about the past means a danger today is ours.

## Things in the pack that do nothing

FALL.EXE sells and drops these, and using one says "You cannot use this." (UESP, Daggerfall:Miscellaneous Items). Each gets its plain purpose, as ours, behind the switch.

### 42. Bandages

- **Built (2026-12-03).** In `possessions_use` (`play/items/possessions/inventory.c`): 5 and a fifth of the Medical skill at once, a use of Medical counted, the bandage spent, as the user designed it; kept at full health; under the `additions` switch.
- **What you see.** A bandage used binds your wounds: health returns over the next game hour, more for a better Medical skill (proposal: 5 points and a fifth of the skill), one bandage at a time. The bandage is spent.
- **The original.** Item 249, worth 2 gold. "Medical skill is automatically checked whenever one rests" (TEXT.RSC 1384): in FALL.EXE the skill works in a bed and nowhere else.
- **How.** The use path (`item_use`, `magic/enchant.h`) by the item's template, and a timed gain in the minutes that pass. One timer in the save: a new schema.
- **Cost.** None.
- **Watch for.** Slow and small, so a potion and the Restoration school keep their worth. An old UESP hints page (1996) says a bandage carried is gone after a sleep; whether FALL.EXE does that is unverified, and a question for DOCUMENTER.

### 43. Holy water

- **What you see.** Used in a fight, it burns the undead within a few steps (proposal: 10 to 30 points) and they hold back some seconds. Poured before a rest in a dungeon, no undead breaks that rest.
- **The original.** Item 262, worth 100 gold, with no use. What it does is ours.
- **How.** At the use, one walk of the place's creatures within reach; those of the undead group (`enemy_group`, `tables/enemies.h`) take the damage through the blow's own path (`combat/blows.c`). The rest's encounter roll reads a flag that ends with the rest.
- **Cost.** One walk of the creatures at a use.
- **Watch for.** At 100 gold it is dear already. A vampire player should not be able to use it.

### 44. Offerings in kind

- **What you see.** At a temple's donation, a religious thing from the pack can be given in place of gold and counts at its worth: prayer beads, a common or a rare symbol, an icon, a holy candle, a holy tome, a holy dagger, a bell, a talisman, a scarab, a small statue.
- **The original.** Items 258 to 271, priced from 4 to 2500 gold, of no use but to sell. Donating gold to a temple is FALL.EXE's (`SVC_DONATE`).
- **How.** The donation's sum takes the item's value; the item is removed.
- **Cost.** None.
- **Watch for.** Never a quest's item.

### 45. Lantern, torch, candle and oil

- **What you see.** Once the carried torch exists (entry 5), the light is a thing carried and spent. A torch burns down and is gone. A lantern burns oil, a flask at a time. A candle is weak and lasts.
- **The original.** Items 247 (torch), 248 (lantern), 252 (oil), 253 (candle) and 269 (holy candle) are in its tables, and useless. Oil and the holy candle are sold; a torch, a lantern and a candle are never made at all: `item_init_from_template` turns each into a bandage (and a holy dagger into a holy candle; func_0005DE74.c 46..49). Ours makes them, and keeps doing so on the user's word (2026-12-01, `docs/gaps-to-fix.md`), for this entry. Their condition numbers are FALL.EXE's (torch 50, lantern 100, oil 10, candle 4) and would serve as the fuel.
- **How.** The torch's reach and brightness come from the item that is lit; its condition falls with the game's minutes, as a weapon's falls with blows.
- **Cost.** The torch's.
- **Watch for.** Nothing to build before entry 5. Off, the torch needs no item.

### 46. The telescope

- **What you see.** Hold the use key with a telescope: the view narrows to a quarter (proposal). Read a far town's shape, find a dungeon's mound, watch the moons.
- **The original.** Item 254, worth 300 gold, with no use.
- **How.** `camera_set_fov` (`engine/gfx/camera.h`); the projection and the cull already share it. Put back on release.
- **Cost.** None: a narrower view draws less.
- **Watch for.** It sees larger, not further: the far clip and the fog end the world where they did. A far sprite magnified shows its small copy until the card is sent a sharper one (`docs/streaming.md`, the card's residency).

## What FALL.EXE ships and never uses

### 47. The Brotherhood keeps its word

- **What you see.** From the rank whose letter says so, the Dark Brotherhood's chemists sell poisons: vials of the eight a creature's weapon can carry. A vial used on a readied weapon poisons its next blows.
- **The original.** TEXT.RSC 6611, the rank's letter: "Our chemists have been instructed that you are permitted to buy potions and poisons from their wares." 6612: "you have access to our cauldron. There are a number of very clever poisons that have come from that tub." FALL.EXE sells potions only (the decomp's `docs/drugs-group0.md`, section 4). TEXT.RSC 1006, an item "Containing: %wpn", is a vial's own text and is never reached. The eight poisons, Nux Vomica to Thyrwort, are FALL.EXE's (`character/ailments.c`).
- **How.** The hall's Buy Potions stock (`guild_buy_potions`, `apps/gfall/people/services.c`) gains vials in a Brotherhood hall. A vial holds a poison as a creature's poisoned weapon does (`combat/foegear.c`); using it moves the poison to the weapon. `docs/game-roadmap.md` already names poison vials as later.
- **Cost.** None.
- **Watch for.** FALL.EXE's poisons are written for the player: attributes drained over days. What `poison_apply` does to a creature in a fight is a question for DOCUMENTER before anything is built. The prices are ours: no table has them.

### 48. A seller for the drugs

- **What you see.** Indulcet, Sursum, Quaesto Vil and Aegrotat can be bought, quietly, where the Brotherhood sells its poisons. Using one does what FALL.EXE has it do. Arrested with one in the pack, the charge gains Smuggling.
- **The original.** Items 78 to 81, worth 5, 8, 25 and 55 gold, each with a working effect (Sursum gives Strength and takes Intelligence, and so on: built). Eight quests hand one out and nothing else does. A shelf list that stocks them exists for a kind of building no town has, type 4 (`docs/drugs-group0.md`, section 3). A rumour has someone "smuggling some Aegrotat into the village" (TEXT.RSC 4569). The book Legal Basics defines smuggling, and crime 9, Smuggling, is in the crime table with nothing to charge it.
- **How.** The unreached list's drugs on the chemists' counter of entry 47. `law_note(CRIME_SMUGGLING)` at an arrest with a drug carried.
- **Cost.** None.
- **Watch for.** Who sells them is ours: FALL.EXE's list has no building. A level 1 character's drug is spent for nothing, as in the original (`AILMENT_PROTECTED_LEVEL`). Addiction is under Considered and dropped.

### 49. Keys

- **What you see.** A door picked by a skilled hand can be learned: a key for it goes into the pack, and that door opens to its holder afterwards without the pick.
- **The original.** FALL.EXE can open a door with a key and never makes one. Its `door_find_key` accepts a misc item, the group's empty slot, whose value and message both equal the door's number, and a save edited to hold such an item opened its door (the decomp's `docs/world-economy-access.md`). GFALL has the match (`play/travel/doors.c`).
- **How.** On a pick that succeeds, a roll on Lockpicking (proposal: the skill less 50, in a hundred) makes the item for that door.
- **Cost.** None.
- **Watch for.** A key is no right: inside out of hours is still trespass. The slot has no name: "Key" is one new word.

### 51. The bounty hunter and the sister bank

- **What you see.** A loan left unpaid is not over with the collectors. A hunter finds the player in a town: "I claim bounty for the bank of %reg! You have defaulted on your loan and must now pay the penalty!" And a deposit at another region's bank is kept: "We were warned about you %pcn. You defaulted on a loan to one of our sister banks. This money will be used to repay that bad debt."
- **The original.** Both lines are FALL.EXE's, TEXT.RSC 297 and 360, and no code refers to either (the decomp's `docs/world-economy-loans.md`). Its collectors are built (`docs/game-later.md`).
- **How.** In the bank's due check (`play/people/bank.c`): after the collectors, once for each default, one armed class foe placed near the player in a town (`encounter_place`) with 297 as its hail; and a deposit made in another region while a default stands goes to the debt with 360.
- **Cost.** One creature.
- **Watch for.** Which regions' loans FALL.EXE ever checks is a quirk of its own (`docs/game-later.md`, the loans); the hunter follows whatever GFALL's collectors follow.

### 61. The nearest of its kind

- **What you see.** The travel map's Find takes a service as well as a name: the nearest bank, temple, Mages Guild or armourer, listed by days of travel.
- **The original.** FALL.EXE keeps a byte of service bits for every town in MAPTABLE and reads it to choose a quest's town (`location_has_service`); the armourer's bit is set in 766 towns and nothing reads it (the decomp's `docs/quests-math.md`). The player is never shown any of it.
- **How.** `formats/worldmap.c` already reads each region's MAPTABLE for a location's type; the service byte is beside it. One walk of the 15,251 places when Find is confirmed, sorted by the journey's own days (`play/travel/journey.c`).
- **Cost.** One walk of a table at a key press, never in a frame.
- **Watch for.** The byte's layout is to be had from DOCUMENTER first. A bit says a temple, not whose: the god needs the town's buildings (`places/town.c`), asked only for the few towns listed.

### 63. Voices in a fight

- **What you hear.** A foe cries out once, when a blow leaves it near death: a man's or a woman's cry from a human foe, its own bark from a creature. The sound comes to mean one or two blows more. In a street, the people running from a blow gasp as they go, the one struck cries out, and a killing seen draws a scream.
- **The original.** DAGGER.SND ships 48 pain cries, three for each race and sex (ids 243 to 290), a man's and a woman's gasp (239, 240), a high scream (80) and a groan (10212). FALL.EXE plays one of them: the player's death cry, a Wood Elf man's for everyone through a bug (GFALL plays the player's own, `combat/combat.c`). Its human foes have voices of their own in the file, ids 11280 to 11452, and for every class, man or woman, they are two of a Breton man's cries; FALL.EXE skips them (`monster_ambient_sound`), and Daggerfall Unity mutes them as too poor. In FALL.EXE a hit is a thud, a death the body's fall (17), and no one cries out. The decomp's `docs/sound-and-music.md` has it all (6.1, 6.2), and its `docs/voice-clips` has the clips to listen to. Daggerfall Unity's combat voices are another rule: a cry on 40 hits in 100 and a grunt on 20 blows in 100, at random, its heavy cry for a big blow and not for what is left.
- **How.**
  - **Foes**, in the blow (`play/combat/`, beside `foe_voice` in `combat/motor.c`): when a hit takes a foe from a quarter of its health or more to under it, once for each foe (proposal: the quarter is entry 24's "near death" and entry 27's). A class foe cries the heavy cry of its sex and of a race from the region's people. The sex is its picture's (the woman's archive is the odd one). The race is Nord, Breton or Redguard, the townspeople's group for the climate (the decomp's `docs/class-folk.md`, section 4), so the voice fits the face. The player's own cries already take the third clip as the heavy one (`PAIN_PER_RACE`, `combat/combat.h`). A creature gives its bark, `ENEMY_VOICE_BASE + kind * ENEMY_VOICE_STRIDE + 1`.
  - **The street**, where `people_scare` starts a flight (`apps/gfall/people/street.c`, at an assault and at a killing): the person struck cries one of the first two cries of their race and sex, both read from their picture (`archive_is_woman` in `places/people.c`; the archive's group gives the race). Up to two of the runners gasp, a man's or a woman's. A killing with witnesses (`street_witnesses`) draws one scream. At most one street voice a second (proposal), so a crowd does not take the mixer's sixteen.
  - **A switch** on the Additions page: the near-death cry tells the player something FALL.EXE never does.
- **Cost.** One sound at a blow or at a flight's start. Clips load on first ask (`formats/sndfile.h`), 4 to 14 KB each from DAGGER.SND, so the few used here are asked for when a place opens: the region's race's six cries, the two gasps, the scream and the barks of the place's creatures. No blow reads the file.
- **Watch for.**
  - The cry must mean one thing: near death, never an ordinary hit, or it is noise. Daggerfall Unity's random cries are the reverse.
  - Some clips are poor or shared. Daggerfall Unity swaps the High Elf man's for a Wood Elf's, as it sounds wrong from others. Two pairs are one recording: a Redguard woman's second cry is a Breton woman's first, and a Nord woman's first is a Redguard woman's first.
  - No Khajiit or Argonian voice: the region's people are human, and no picture in ARENA2 shows a beast-race foe or townsperson (the decomp's `docs/class-folk.md`, section 1).
  - The watch's quiet "Halt" (id 46, unused by FALL.EXE) as the offer to surrender opens is not here: the user sent it to GAME on its own.

## More for the classes

### 50. Casing a house

- **What you see.** Info mode on a house's door, for a character with Streetwise: "Someone is home." or "The house looks empty." A poor skill gets no answer.
- **The original.** Which houses are open by day and when their people are in are FALL.EXE's rules (`docs/gaps-to-fix.md`, section 4; built in `play/people/entry.c` and `hours.c`). Streetwise is its skill, used in talk only.
- **How.** The wall click already finds the real building. A roll on the skill, then the two answers the entry rules already hold.
- **Cost.** None. Two new lines.

### 53. A word from the pacified

- **What you see.** A creature calmed by its own tongue can be asked once, in Talk mode. It answers with a gesture toward what you seek in this place: the quest's target if a quest has one here, else the way out. "The orc points down, and to the east."
- **The lore.** FALL.EXE's skills speak: "Giantish is a language skill checked whenever one attempts to speak with a Giant" (TEXT.RSC 1376; 1365 for Centaurian, 1380 for Impish). The book Ghraewaj says of the harpies: "They do have their own tongue, and the few who have mastered it and not been devoured by their interviewees ..." A Scholar's Guide to Nymphs is a scholar learning "the language of the nymphs". In FALL.EXE the talk ends at peace (`monster_pacify_check`).
- **How.** The calmed state exists (`combat/ai.h`, `PACIFY_*`). The target is the quest's marker in this dungeon (`world_quest_marker`, `places/world.h`, and the streamed dungeon's twin) or the exit. The answer is composed from the two points: a compass word, and up or down.
- **Cost.** None.
- **Watch for.** Only the kinds the nine tongues name. A direction and never a distance, so the quest keeps its walk. A second roll on the skill decides whether the answer is true or a shrug. Some ten new words.

### 56. The change at moonrise

- **What you see.** A lycanthrope's forced change comes when the full moon clears the trees, at about 18:20 for Masser and between 18:40 and 19:40 for Secunda, and holds until dawn. The day before it is the player's own.
- **The original.** FALL.EXE forces beast form on the two days of every 32 when a moon is full, at every tick of the clock and at any hour (the decomp's `docs/curses.md`, 7.1; built in `character/curse.c`, `MOON_PERIOD`, `MOON_GAP`). It never drew its moons, so it had no moonrise to wait for. The moons' hours are ours since 53ebf89 (`tables/moons.h`).
- **How.** The same two days. `curse_shapechange(1)` when the schedule's moon is over the treeline, and no force after dawn.
- **Cost.** None.
- **Watch for.** It is kinder than the original, which is why it is a switch. The change does not wait for a clear sky: the moon rises behind the clouds. Hircine's ring is as it was.

## The land and the sea

### 52. Events at sea

- **What you see.** A voyage has journey events of its own (entry 1): a storm that costs a day, and pirates who board. With a ship of your own the fight is on its deck.
- **The lore.** The game's books. The War of Betony: Lysandus "knew that if someone did not help Betony, it would fall to the pirates." The Epic of the Grey Falcon is a warship hunting a pirate "that had been looting the coast". Wayrest, Jewel of the Bay remembers when "the Akaviri pirates and raiders crowded the islands to the west".
- **How.** `play/travel/journey.c` already counts a route's sea (`sea_pixels`). One roll for each day at sea. The deck is the player's ship as a place (`travel_go_aboard`, `places/travel.h`); the boarders are two or three class foes placed on it (`encounter_place`). On a hired passage, the storm alone.
- **Cost.** One opening of the ship.
- **Watch for.** The deck is small. After the fight the voyage goes on by the days left, since the ship is no point of the route. Piracy, crime 10, is in the table and uncharged; nothing here charges it.

### 54. Sand in the Alik'r

- **Built (2026-12-03).** `outdoors_sandy` (`play/outdoors.c`): the desert climates' overcast and fog take the sand's colour as the fog's own, and a little of it on the sky and the land; the witches' pyre smoke wins over it.
- **What you see.** In the desert the weather's fog is a haze of sand: tawny, not grey.
- **The lore.** The Alik'r Desert is a region of the game, and the book The Alik'r calls it "the tractless, formless, changeless and changeable land". That its fog is sand is ours.
- **How.** A kind of weather's look is data (`WeatherLook`, `engine/scene/weather.h`; the odds by climate in `tables/forecast.c`): cloud, fog distance, rain, snow, storm, sky. It has no colour, because the fog takes the sky's horizon colour so that a far house meets the sky (`docs/weather.md`). A tint by climate needs a colour in the look and the sky's bottom rows to follow it. ENGINE's.
- **Cost.** None in a frame.
- **Watch for.** Tint the fog and the sky's foot together or a seam shows along the horizon. **Answered (2026-11-30, ENGINE `643bc6c`)**: `daylight_set_tint` tints the land, the sky and the fog together and keeps the horizon seamless; a tint by climate could use it, which makes this GAME's and an evening.

### 55. A dungeon's own light

- **What you see.** A crypt is colder and darker than a mine. Volcanic caves glow. Each of FALL.EXE's 19 kinds of dungeon has its own level of light.
- **The lore.** The kinds are the game's (`DUN_TYPE_*`, `formats/dungeon.h`). The look of each is ours.
- **How.** `light_set_ambient` (`engine/scene/light.h`, 112 today) set at the door from a table by kind. A colour as well as a level is the ambient tint of `docs/lighting.md`; whether a game may set its colour is unverified.
- **Cost.** None.
- **Watch for.** A dark kind is playable only with the torch (entry 5): until then the table needs a floor. Privateer's Hold stays as its test has it.

### 57. Wild harvest

- **What you see.** Plants of the wilds can be picked: a pine gives a pine branch, a cactus a cactus, a palm a palm, flowers their flowers. In rain, an hour's rest outdoors fills a flask of rain water.
- **The lore.** FALL.EXE's 25 plant ingredients (items 8 to 32, Twigs to Cactus) and Rain water (item 60) are sold by alchemists and grow nowhere. The book Special Flora of Tamriel: "Poppies, both black and white, can be found growing wild in the mountains of Hammerfell. Their succulent pods are often the only nourishment of adventurers who find themselves in the wilderness without rations."
- **How.** The land's plants are billboards the stream places by climate (`places/wildflora.c`). The use key's ray would have to reach one (`docs/interact.md`): whether it can is ENGINE's to say. Which picture is which plant is a table made by eye in DATFALL's Pictures tab. A plant gives again after some days by its place's seed and the epoch, as a place's state does (`docs/game.md`, Place state), so nothing is saved.
- **Cost.** A ray against the plants near the player, at a use only.
- **Watch for.** One thing a plant, sometimes none, or the alchemists lose their trade. The table of pictures is the real work.

### 58. The hunter's share

- **Built (2026-12-03).** `foe_share` and `foe_share_to` (`play/combat/foegear.c`): a quarter of the time, from the corpse's own seed, put in as its container is first made (`loot_set_made`, told of every container made afresh, a loot table or none: nine of the kinds have no table, and until 2026-12-04 they never had their part, `docs/fixed-bugs.md`); bears and sabretooths a big tooth and rats a small one beside the entry's twelve. Under the `additions` switch. Under the open sky (2026-12-04) a creature has no keys and no corpse of its own (an encounter in the wilds or a town): its part goes into the ground pile its things are left in, made for a kind with a part even when it has no loot table, the roll from the pile's own keys; a pile made only for the share and lost is not kept (`apps/gfall/people/street.c`, `street_died`).
- **What you see.** A slain creature may carry its own part: a spider its venom, a giant scorpion its stinger, a werewolf its blood, a wraith its essence, a ghost its ectoplasm, a mummy its wrappings, a lich its dust, an orc its blood, a giant its blood, a nymph her hair, a dragonling its scales, a daedra its heart.
- **The original.** All are FALL.EXE's ingredients (items 33 to 61), named for these very creatures. Its loot draws ingredients by a table and never by the kind that died (`docs/drugs-group0.md`, section 2).
- **How.** At the corpse's fill (`play/items/inventory.c`), a chance (proposal: one in four) of the kind's own part, from a table of kind and item that the names write by themselves.
- **Cost.** None.
- **Watch for.** No part for a class enemy. Check that no quest counts on one of these being rare.

## Books

### 59. The library in the logbook

- **What you see.** A book once read is listed in the logbook and can be read again from there, without carrying it.
- **The original.** The 91 books of `ARENA2\BOOKS`, read from the pack.
- **How.** A bit for each book, 12 bytes in the save, a new schema. A view beside the chronicle (entry 18). Reading opens the same reader (`play/items/possessions/reading.c`).
- **Cost.** The book's file is read when it is opened, as today.

### 60. Books that teach (later canon)

- **What you see.** The first reading of some books leaves a little skill behind: Mysticism for Mysticism, Etiquette With Rulers for Etiquette, The Healer's Tale for Medical, A Scholar's Guide to Nymphs for Nymph, Ghraewaj for Harpy, Confessions of a Thief for a thief's skill.
- **The lore.** Later canon: books that teach a skill are Morrowind's and after. Nothing in Daggerfall contradicts it; its books are for reading only. The pairs are ours, from each book's own subject.
- **How.** A table of book and skill. The bit of entry 59 says a reading is the first. The gain is a number of uses in the skill's tally, so it counts at the next sleep as every gain does.
- **Cost.** None.
- **Watch for.** Perhaps fifteen of the 91 teach. Uses toward a skill, never a level outright.

## The second pass (2026-12-03)

Entries 65 to 80, added at the user's word after the region events, the street's talk and their sky and music were built (`docs/game-events.md`, `docs/game-street-talk.md`, `docs/game-events-ambience.md`). Most lean on what those built: `events_town_underfoot`, `TownAmbience`, the witches' fog that keeps and gives back the held weather (`apps/gfall/world/eventmood.c`), the distant noises (`play/noises.c`), the engine's tint (`daylight_set_tint`) and the sky's bodies (`SKY_BODIES`, 4, the moons using two). What each names was checked in the tree that day; what could not be says "unverified".

### 65. The hours rung

- **Built (2026-12-03).** Every game hour, as the user asked, not three times a day: one peal from the nearest temple of the town's loaded blocks (`wild_bell_near`, `noise_hour_bell` in `play/noises.c`), none in a plague, none for hours a rest skips. Heard anywhere in the town since 2026-12-04: a big city's temples may all stand in blocks the stream has not loaded (in Daggerfall a temple was within the first reach of only 9 of 64 blocks, BUGFIXER's walk), so the nearest loaded temple is looked for in the whole stream, and with none loaded a town whose map services name a temple (`exterior_services`, `MAP_SERVICE_TEMPLES`, read once a town) is heard faint from somewhere about.
- **What you hear.** In a town with a temple, by day, a bell rings out at dawn, at noon and at dusk, somewhere about. The day has a shape you can hear from the street.
- **The lore.** Ours. Every town of the Bay has its temples (`places/town.c` reads them from its blocks), and the clip is FALL.EXE's own bells.
- **How.** The bells are a clip `play/noises.c` already plays (`NOISE_ID_BELLS`, 376, a bookseller's and a plague's). At the minute the clock passes 06:00, 12:00 or 18:00, outdoors in a town (`events_town_underfoot`) whose buildings hold a temple, one stroke placed somewhere about, as the noises place theirs. Whether the town has a temple is asked once at arrival, never at the hour.
- **Cost.** One sound three times a day.
- **Watch for.** In a plague the bells already toll for the dead: the hour is not rung then, or the two mean nothing. Not at night, not indoors, not in a hamlet with no temple. One stroke, not twelve: the clip is a peal, and the mixer has sixteen voices.

### 66. Morning mist

- **Built (2026-12-03).** `outdoors_misty` (`play/outdoors.c`), held by the app's one forced fog beside the witches' (`apps/gfall/world/eventmood.c`); `docs/weather.md`, Fogs the game forces.
- **What you see.** Some mornings in the woods, the marshes and the rainforest, the land wakes under a low fog that thins and is gone by eight. A town seen through it at dawn is the Bay at its most Breton.
- **The lore.** Ours.
- **How.** The witches' fog already forces the weather and gives the held one back (`follow_fog`, `eventmood.c`). The same, on a morning roll by climate and season (proposal: one dawn in four in woodland, marsh and rainforest, autumn and spring; one in eight otherwise; never in the desert), from 05:00 to 08:00, `weather_force(WEATHER_FOG)`, the weather the day rolled given back after. Only on a day whose weather is fair: a rainy morning keeps its rain.
- **Cost.** None, and a little less: the fog brings the far clip in and the cull draws less.
- **Watch for.** One keeper of the forced weather, not two: the witches' fog, the Daedra's storm and a quest's weather win over the mist, and the mist must give back what was held before it, not what it found. The mist and the witches' fog should share `eventmood.c`'s keeper.

### 67. Lamps lit one by one

- **What you see.** At dusk the street lamps come on one at a time across a quarter of an hour, not all at once at the same minute; at dawn they go out the same way.
- **The lore.** Ours.
- **How.** The lamps' strength is `daylight.c`'s value for the hour, one for every lamp. Each lamp would take a minute of its own in the spread, by a hash of its position, and light when the clock passes it. The street lamps are lights of `TEXTURE.210` flats (`places/worldlights.c`), cut per chunk in a stream (`lightstream.c`); whether one lamp's light can differ from its neighbour's without cutting the chunk again is ENGINE's to say. The windows are a picture's glow, one for all, and stay as they are.
- **Cost.** A compare for each lamp when the hour's value moves, if a lamp can be lit alone.
- **Watch for.** A chunk's lights recut each minute would be a cost on the 233 every dusk: no recut, or no entry.

### 68. Brightness

- **What you see.** A Brightness line on the options: the whole picture lifted or lowered, the darks first, for a CRT in a lit room.
- **The original.** FALL.EXE has a brightness setting of its own for its software palette; ours has none.
- **How.** Glide 2's `grGammaCorrectionValue` (`third_party/glide2/include/glide.h`, 1115) sets the card's gamma table: the frame costs nothing more. It is loaded by name as every Glide call is; whether the Voodoo 1's driver of the period exports it is unverified, and if it does not the line is not shown. Saved in `settings.cfg`. ENGINE's.
- **Cost.** None in a frame.
- **Watch for.** The gamma is the card's, and the desktop's on Alt-Tab is Windows'; it must be set again when the monitor comes back (`win_focus_hook`, `docs/glide.md`). It is also moonlight's (3) and the dark dungeons' (55) safety net: a night too dark on a CRT is fixed here, not in the light tables.

### 69. An omen in the sky

- **What you see.** When a region goes to war or a plague breaks out in it, a comet stands in its night sky for the event's first days, low over the horizon, a little higher each night.
- **The lore.** Ours. A portent in the sky is old in every Tamrielic tale, and the region's events are FALL.EXE's.
- **How.** A third sky body beside the moons in `play/moonsky.c`, its 64 x 64 cutout drawn once by code (rule 2): a bright head and a tail along the picture's diagonal. Shown while `events_town_ambience` gives the plague or the war in its first stage, outdoors in the region, on a clear night.
- **Cost.** One sky body; nothing while it is not shown.
- **Watch for.** A body has no turn, so the tail's slant is in the picture. Shooting stars (31) need the fourth body: the two fit together, and no more.

### 70. A rainbow after rain

- **What you see.** When a shower ends by day and the sun is low behind you, an arc stands on the sky opposite it for some minutes and fades.
- **The lore.** Ours.
- **How.** The weather's change from rain to a fair kind (`weather.c`) shows one or two sky bodies drawn by code, additive, faint, placed opposite the day's key light (`daylight.c`), faded over ten game minutes. In `play/moonsky.c`, after the omen and the stars are placed.
- **Cost.** One or two sky bodies.
- **Watch for.** A 64 x 64 room makes a coarse arc across a quarter of the sky: two bodies side by side, or the arc kept small. Only before ten and after four, when the sun is low; never at noon. It takes a body the omen or the stars may want.

### 71. Lights in the northern sky (later canon)

- **What you see.** On a clear winter night in the mountains, the dark sky drifts slowly green and violet for an hour, and goes.
- **The lore.** Later canon: the aurora is Skyrim's. Nothing in Daggerfall contradicts it, and the Wrothgarian Mountains are the Bay's north.
- **How.** `daylight_set_tint` on the sky alone (`DAYLIGHT_SKY`), eased over game minutes (`DAYLIGHT_EASE_MINUTES`), a colour of our own between two, on a roll each clear winter night in the mountain climate. The land and the fog are not touched.
- **Cost.** None: the tint is the card's constant colour.
- **Watch for.** One tint at a time: a town's event tint wins, and the aurora is outside the towns anyway. The night sky is a painted picture: tinted green it must still read as night, which only the VM can say.

### 72. The crowd at the pyre

- **Built (2026-12-03).** The `WATCH` state of the street's motor (`places/people.c`): walkers near the burning stake choose once to go and watch, step toward it, and stand turned to it for half a minute, six at most. `docs/entities.md`, Townspeople.
- **What you see.** While a witch burns in a town, some of the passers-by turn off their way, stand facing the pyre a while, and walk on.
- **The lore.** The witch burnings are FALL.EXE's region events, and their pyre is ARENA2's art (`docs/game-events.md`, 7.3). The watching crowd is ours.
- **How.** The pyre's place is known where its props are placed (`places/props.c`). A walker that comes within some steps of it may stop and face it, the walk pose held as the street's talk holds it (`places/peopletalk.c`), for a time, then go on. In `places/people.c`'s motor, beside the talk's own stop.
- **Cost.** A target point for a few walkers; no ray.
- **Watch for.** A crowd that never leaves blocks the street: a limit to how many stand, and each stands once. A talk and a watch must not take the same walker.

### 73. Overheard, written down

- **What you see.** A rumour two passers-by say about a quest or a faction is written into the logbook's notes, dated, once. The street's talk becomes something to use, not only to read.
- **The lore.** The lines are FALL.EXE's own (`docs/game-street-talk.md`).
- **How.** The talk knows which of its lines is a quest's or a faction's rumour. The notes take a copied line already (`notes_copy`, `play/quests/quest.h`). Once for each rumour: the talk's own record of what it said.
- **Cost.** None.
- **Watch for.** As with entry 9: overhearing must not spend the rumour an asking would give. The notes grow in the save: a limit, the oldest overheard line dropped first. A switch, since the notes are the player's.

### 74. A lighter purse

- **What you see.** In a region in a crime wave, now and then in a busy street by day, someone brushes past: "Your purse feels lighter." A passer-by runs. Catch and strike them and the gold is back.
- **The lore.** The crime wave is FALL.EXE's region event, told in its rumours. The cutpurse is ours.
- **How.** A roll in a crowded street (`people_count`, `places/people.h`), against the player's Streetwise: lose a small share of the gold carried (proposal: a tenth, at most a hundred). The thief is the nearest walker, set running as a blow sets the street running (`people_scare`). Struck before it leaves the view, it drops the gold.
- **Cost.** None.
- **Watch for.** Striking a walker is assault in FALL.EXE's law: striking the thief must not be. A rule, so a switch. One new line.

### 75. Seasons in the street

- **What you see.** A winter street is thin and empties early; a summer evening keeps its people out an hour later.
- **The lore.** Ours.
- **How.** A town's street is set by its mood, the hook the region events built (`wild_set_mood`, `places/wild.h`: how many walk, how many are armed), and festival streets (34) would use the same. Whether the mood also moves the minute the street empties at night is unverified. The season is the clock's (`clock.c`). A factor for each season (proposal: winter three quarters, summer the hour later).
- **Cost.** None.
- **Watch for.** It multiplies with the events and the holidays: a floor, so a winter plague's street is not empty by accident.

### 76. Howls in the wild

- **Built (2026-12-03).** `NOISE_WILD_HOWL` in `play/noises.c`: the woods and the mountains at night, on no location's pixel.
- **What you hear.** On a wilderness night in the woods or the mountains, a wolf howls far off, now and then.
- **The lore.** Ours; the wolves are in the game's tables.
- **How.** `play/noises.c` plays a distant howl at a graveyard already (`NOISE_ID_DISTANT_HOWL`, 383). The same, outdoors outside a settlement at night in the woodland and mountain climates, on a clock of its own (proposal: some three minutes).
- **Cost.** One sound every few minutes.
- **Watch for.** Never in a town, the desert or by day. The noise means nothing: no wolf comes of it, so it stays rare.

### 77. Echoes under the earth

- **What you hear.** In a dungeon a blow, a door and a cry come back faintly off the walls.
- **The lore.** Ours.
- **How.** One delayed copy of the effects' mix, quieter (proposal: 120 ms, a quarter), added in the mixer (`mixer.c`) while the place is a dungeon; the C path and the MMX path bit for bit the same, as the mixer's test holds them. The music is the card's synthesizer and is not touched. ENGINE's.
- **Cost.** A delay line of a few KB and an add for each sample: to be measured on the 233 before anything else.
- **Watch for.** A cave and a crypt sound alike: one delay for all, or a delay by the dungeon's kind from a small table. Off outdoors and in buildings.

### 78. Days left

- **What you see.** In the logbook, beside a running quest, "about 6 days left" when the quest has a deadline.
- **The original.** FALL.EXE tells the deadline in the quest's text and then never again. Its timers are the quest's own (`quests` in the console shows them).
- **How.** The quest's timers are known to `play/quests/`. The deadline is the timer the quest's text names in days; the logbook's view adds the line when it is drawn (`apps/gfall/screen/bookpages.c`).
- **Cost.** None.
- **Watch for.** Which timer is the deadline is the hard part: a quest has several, some secret (a letter's delay, an ambush). Show only the one the offer named, or the line lies. New words: one pattern.

### 79. The haunted nights

- **Built (2026-12-03).** `outdoors_haunted` (`play/outdoors.c`): while `S0000977` runs, in its place, at its night; a cold cast at night and the eerie song in any weather (`EVENT_SONG_HAUNTED`). Lysandus avenged ends the quest, and the cast and the song end with it, as its ghosts stop coming.
- **What you see.** In Daggerfall, on the nights its dead king walks, the streets are cold: a blue cast on the light and the fog, the eerie song in place of the night's, until he is laid to rest.
- **The lore.** TEXT.RSC 8367: King Lysandus' spectre "began its haunting on the Day of the Dead, 3E 404". The haunting is the original's quest (`S0000977`, 19:01 to 04:59, outdoors in the town; `docs/game-ghost.md`).
- **How.** The events' ambience path is built for this: `TownAmbience` takes a haunting as it takes a plague, while the quest runs and the player is outdoors in Daggerfall (`events_town_underfoot`). A tint of our own, cold, at night only (`daylight_set_tint`), and the eerie song (`g_eerie`, `tables/sounds.c`) on the night's song. When `S0000015` ends the haunting, the nights are ordinary.
- **Cost.** None: the path already runs each world frame.
- **Watch for.** We only read whether the quest runs; we change nothing in it. A region event in Daggerfall's region (a plague) and the haunting at once: the plague's tint wins by day, the haunting's by night.

### 80. Your name in the street

- **What you see.** Once the town knows you, a hero or a villain, now and then two passers-by talk about you.
- **The lore.** FALL.EXE's talk has lines bound to the player's name and standing (the talk window says them to the player). Whether TEXT.RSC has a line about the player said to a third party is unverified: a question for DOCUMENTER, and without such lines there is no entry (rule 4).
- **How.** The street's talk draws its rumour from sources (`docs/game-street-talk.md`); the player's standing with the town (`play/people/standing.c`) past a mark adds one more.
- **Cost.** None.
- **Watch for.** It must be rare to mean anything. A wanted player's name in the street is the watch's business: it must not call the watch.

## Considered and dropped

- **Combat music.** `music.c` turns a whole song into stream buffers when the song starts: a hitch at the first blow, the worst frame for one. And the song tables (`tables/sounds.c`) mark no song for battle.
- **Hunger, thirst and cold as penalties.** They add chores to a game that has enough. The meal above is the half worth having.
- **Companions.** Path finding for an ally through these dungeons is a research project.
- **Anything that needs art ARENA2 lacks and code cannot draw.** Guards' lanterns, chimney smoke, signposts, new poses.
- **New written quests or dialogue.** Prose is content, not a system, and rule 4 stands.
- **A light for each spell.** A place's light decals are cut at load (`docs/lighting.md`); a light that moves is the torch's problem, solved once there.
- **A minimap, quest arrows, health bars.** They break the period's look. The worded versions above (the thread, how hurt is it, the watcher's eye) do the work.
- **Addiction to the drugs.** The quests' texts speak of addicts, but FALL.EXE's drugs have no such effect, and a craving is a penalty system of the kind dropped above.
- **The Emperor's Birthday carnival and the Goblin Chase.** The day's own text says the traditions "have fallen into neglect" (TEXT.RSC 8394): in 3E 405 there is nothing to show.
- **A persecuted temple's shut doors.** It denies services, a rule too many. (The pyre for the witch burnings, once here for want of art, has its art after all: a cross, the woodpiles, a fire and the ash, `docs/game-events.md` 7.3.)
- **Your horse waiting at a dungeon's mouth.** It needs a standing horse's picture, and which ARENA2 file has one was not verified.
- **The moons called Jone and Jode in Hammerfell.** The book The Alik'r names them so, but which is which is later canon; left out.

## Found on the way: the original's, not ours

These are not additions. They are candidates for `docs/game-roadmap.md`.

- **Footsteps and wading: built 2026-11-29.** FALL.EXE's `footstep_sounds` (six pairs of clips, a step each 100 units) and its outdoor water (the view sunk, the swimmer's walk, the splash) are in `play/input/steps.c` and `move.c` (`docs/game.md`, Wading and Footsteps). Left: a dungeon floor's own sound, a byte of the ARCH3D plane our meshes do not keep (`docs/gaps-to-fix.md`).
- **The automap's exit and doors.** `docs/automap.md` lists classic's marks under Not done. The thread above would draw the exit; the doors are the original's own.
- **Lysandus's ghost: checked, and there.** The haunting of Daggerfall by night is the original's quest `S0000977`; it runs, with its cry (`docs/game.md`). Nothing to add.
- **Four crimes nothing charges.** Tax Evasion, Smuggling, Piracy and High Treason are in the crime table with their penalties, and FALL.EXE sets none of them (the decomp's `docs/class-folk.md`, the crime table). Entry 48 uses one. The other three are the original's loose ends, not gaps of ours.

## A possible order

The tables above are the order by worth and ease. Grouped by the hook they share, the work falls into these pieces:

- **An evening of sound and air.** The hours rung, howls in the wild, morning mist, the haunted nights: all four on hooks the events built (`play/noises.c`, `eventmood.c`'s kept weather, `TownAmbience`). Then the omen and the northern lights on the sky bodies and the tint.
- **An evening of small ones.** Brightness (ENGINE), autosave, days left, take all, rest until dawn, the moons on the Status box, arrows recovered, overheard written down, the hunter's share.
- **The street's mood, in one piece of work.** Festival streets, seasons in the street and shelter from the rain all go through `wild_set_mood`. Then the crowd at the pyre and the cutpurse on the street's motor.
- **The calendar's creatures.** The night the dead walk, the Witches' Festival, graveyards by night and regional menaces share a table of kinds chosen by the occasion.
- **A week.** Journey events with the campfire and the events at sea, quick slots, the chronicle with the library.
- **What FALL.EXE left unsaid.** Voices in a fight, the bounty hunter and the sister bank, keys, a word from the pacified, the change at moonrise. Then, after DOCUMENTER's answers, the Brotherhood's poisons with the drugs, the nearest of its kind, and your name in the street.
- **With ENGINE.** Brightness, the light hook for moonlight and eclipses, blob shadows, the torch and with it the lantern's oil and a dungeon's own light, water that moves, rain on the roof, lamps lit one by one, echoes under the earth, the ray for the wild harvest.
- **For the shelf.** The timedemo first, since everything after it can then be measured; attract mode on its camera; bones.
- **Questions to ask before building.** DOCUMENTER: what a poison does to a creature (47), the layout of MAPTABLE's service byte (61), whether a carried bandage is spent by a sleep (42), whether TEXT.RSC has lines about the player for a third party (80). ENGINE: whether a placed model can take a tint (39), whether the use ray can reach a plant (57), whether a game may set the ambient's colour (55), whether one street lamp can be lit apart from its chunk (67), what an echo costs the mixer on the 233 (77), whether the period's Voodoo 1 driver exports `grGammaCorrectionValue` (68).
