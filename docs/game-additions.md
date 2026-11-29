# Additions of our own: ideas to make GFALL better to play (2026-11-29)

Ideas only. Nothing here is approved, scheduled or built, and none of it is FALL.EXE's: these are things the original does not have that would make the game better to play on the machine it is built for. Written for fun, after the moons were tied to the night the same day. Every number below is a proposal to tune; built, each would be a named constant in the header of the module that owns the rule. A function or file named here was checked in the tree on 2026-11-29; what could not be checked says "unverified".

The original's own missing pieces are not here: they are `docs/game-roadmap.md` and `docs/gaps-to-fix.md`. Two met on the way are at the end.

## Ground rules

Every idea below obeys these five.

1. **Classic stays whole.** An addition that changes a rule gets a switch on one "Additions" page of the options, and off is FALL.EXE's behaviour. An addition that changes only a look or a comfort needs none, unless it costs disk or frames.
2. **Only ARENA2's art and sound.** Where an idea needs a picture ARENA2 does not have, the picture is drawn by code at startup, as the built-in 8 x 8 face is, and the entry says so. An idea that needs art code cannot draw is under Considered and dropped.
3. **The 233's budget.** Nothing reads a file or walks the world in a frame (`docs/game-performance-audit.md`). Each entry states what it costs and when.
4. **No new prose.** Text comes from TEXT.RSC and the talk code. New words are short labels and notices, counted in the entry.
5. **A new schema, no migration.** New saved state bumps the save's schema; older saves are not ported.

## Already ours, and built

For the record, what the game has today that FALL.EXE does not:

- The moons drawn at all (FALL.EXE works their phases out and never draws them), Masser red and twice Secunda's width, and both rising with the night since 53ebf89 (`docs/daylight.md`, The moons).
- An arrow staying in the wall it struck for 12 seconds, with the strike's sound (`ARROW_STUCK_SECONDS`).
- The street's class folk, its riders and armoured looks, and people running from a blow (`docs/entities.md`, Class folk).
- The view looking 80 degrees up and down (the original's 45).
- The logbook's finished and notes views.
- The bank's turning ship.

## The list, ranked

Ranked by what the player gets for the work, with the user's own wishes weighed first. S is an evening, M a few days, L a week or more. "Who" is the session that would build it.

| # | Addition | What you get | Size | Who | On the 233 |
|---|---|---|---|---|---|
| 1 | Journey events | The road can waylay you; cautious and reckless trade something | M | GAME, a land point from places/ | One opening of the stream, as an arrival |
| 2 | Autosave | Three rotating saves at the moments that matter | S | GAME | Under a loading screen: a 50 to 70 ms snapshot and the write |
| 3 | Moonlight by phase | Bright nights under full moons, dark ones under new | S and one hook | GAME, ENGINE | A light table changed at most once a game minute |
| 4 | Blob shadows | People and creatures stand on the floor | M | ENGINE | Twelve small blended quads at most |
| 5 | The carried torch | A light that moves with you | M | ENGINE | `docs/torch.md` has the numbers |
| 6 | Bones | The grave of your last character, where it fell | S to M | GAME | One small file at a door |
| 7 | Timedemo | The FPS table filled by the machine itself | S to M | GAME, ENGINE | It is the measurement |
| 8 | Attract mode | A town at dusk on the screen of an idle machine | M | GAME | The stream's usual cost |
| 9 | Rumours overheard | A tavern's talk, for an hour's loitering | S | GAME | None |
| 10 | Greetings by standing | Your reputation heard in the street | S | GAME | A roll each game half hour |
| 11 | Quick slots | Keys 1 to 9 for a weapon, a potion, a spell | M | GAME | None |
| 12 | The thread | Your path and the exit on the indoor map | S on top of the new map | GAME, ENGINE | 512 points; a line while the map is up |
| 13 | Rest until dawn | One more line on the Rest screen | S | GAME | None |
| 14 | Take all | One key empties a corpse or a chest | S | GAME | None |
| 15 | The moons on the Status box | "Masser is full, Secunda waning" | S | GAME | None |
| 16 | Arrows recovered | Arrows taken back from walls and corpses | S | GAME | None |
| 17 | Campfire | A fire to rest by in the wilderness | S | GAME | One sprite |
| 18 | The chronicle | A dated record of your deeds, written by the game | M | GAME | None; 4 KB in a save |
| 19 | Another beginning | Start outside Privateer's Hold | S to M | GAME | None |
| 20 | Shelter from the rain | The street empties when the rain starts | S | GAME | None |
| 21 | Rain on the roof | The storm heard from inside | S | ENGINE | One more voice of sixteen |
| 22 | A meal worth buying | Well fed until dawn | S | GAME | None |
| 23 | The watcher's eye | Seen or unseen, on the crosshair | S | GAME | An OR at 20 a second |
| 24 | How hurt is it | A creature's state in a word | S | GAME | None |
| 25 | Water that moves | The surface drifts | S | ENGINE | Two adds a vertex on a few quads |
| 26 | Town lights from the hills | A town's glow across the dark land | M | ENGINE or places/ | A few additive quads a town in sight |
| 27 | Morale | The badly hurt may break and run | M | GAME | None |
| 28 | Recent destinations | The last eight places under Find | S | GAME | None |
| 29 | Spell light | A cast lights the corridor for a moment | S after the torch | ENGINE | The torch's |
| 30 | Compact dungeons | Smaller dungeons, less memory, shorter loads | L | ENGINE | Less than today |
| 31 | Shooting stars | A streak across a clear night | S | GAME | One quad for half a second |
| 32 | Eclipse days | Noon goes dark a few days a year | S after the light hook | GAME, ENGINE | None |
| 33 | Sun glare | 1998's lens flare | M | ENGINE | Four additive quads, one ray at 10 Hz |

## The road

### 1. Journey events

- **What you see.** A journey of several days can stop on the way. The screen that counts the days gives way to the land at the real point of the route, at that hour and in that weather: bandits or beasts round you (an ambush), a traveller's remains with something in them (a find), or a storm that makes you camp and lose half a day. When it is dealt with, the travel map goes on from where you stand. Reckless is fast and exposed, cautious slow and safe: the choice the travel map offers finally trades something.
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

- **What you see.** Nights differ. Both moons full and over the treeline: a bright night with Masser's red in it, light enough to cross the wilderness by. Both new, or behind an overcast sky: dark, the lamps and windows the only light. The light comes up as Masser clears the trees at about 18:20 and goes with Secunda before dawn.
- **How.** A moon's lit share is its distance from new, `|16 - phase| / 16` of `moon_phase` (0 full, 16 new). `play/moonsky.c` already has each moon's opacity each frame, by the treeline and the weather. Their sum scales the night's ambient and key light (proposal: 0.75 to 1.35 of today's rows), and Masser's share leans the key to red. The night's rows are the engine's (`daylight.c`); the game needs one call to scale them, made when the value changes and at most once a game minute. That call is the one thing to ask ENGINE for, and eclipse days use it too.
- **Cost.** Nothing in a frame. Whatever a change of the light's table costs (`daylight_table`), once a game minute at most: ENGINE to say.
- **Watch for.** Dungeons and interiors must not change. The lit windows and the lamps must not scale with it. The floor of 0.75 is the number to tune on the VM: a night too dark to play on a CRT in a lit room is worse than a flat one.

### 15. The moons on the Status box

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

- **What you see.** A few days a year, at noon, the light fails: for twenty game minutes the day falls to dusk's colours and comes back. The street's people run for shelter. A vampire walks unburnt until it passes.
- **How.** The decomp's `docs/moons.md` (section 3) cites the lore's solar eclipses, "several times a year"; FALL.EXE has none. The dates are a small table of our own (proposal: four). The light is moonlight's engine hook, scaling the day's rows this time. The people's run is `people_scare` over the whole street. The vampire's sun damage is gated where it is dealt.
- **Cost.** None.
- **Watch for.** The day sky is a painted picture. Unless it darkens with the light, the eclipse reads as a passing cloud and is not worth building: ask ENGINE first whether the sky can take a tint.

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

- **What you see.** When rain, thunder or snow begins, the street's people run for it, and the street stays thin until it clears. The watch stays at its post.
- **How.** The weather's change of kind (`weather.c`) sets the street running once (`people_scare`, the motor that already flees a blow), and the street's count (`people_slots` in `places/wildtown.c`) is cut while it lasts (proposal: to a quarter in rain and thunder, to a half in snow).
- **Cost.** None.

### 21. Rain on the roof

- **What you see.** Inside a building while it rains: the rain's loop, quiet, and the thunder dulled. A tavern in a storm.
- **How.** The place's sounds are decided once a frame in the engine's `ambience.c`. Indoors, with the weather outside wet, it would keep the weather's loop at the volume the engine already gives a voice behind a wall (`SOUND_MUFFLE`, 35 in a hundred). ENGINE's.
- **Cost.** One more voice of the mixer's sixteen.
- **Watch for.** Not in a dungeon: the earth is not a roof.

### 22. A meal worth buying

- **What you see.** A tavern's meal leaves you well fed: fatigue falls a quarter slower until the next dawn (proposal). Nothing is taken from a player who does not eat.
- **How.** `meal_at` (`people/lodging.c`) charges for the meal and shows its text, and that is all a meal does today. A flag and the minute it ends, in the save: a new schema.
- **Cost.** None. Hunger as a penalty is under Considered and dropped; this is its harmless half.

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

## Showing off the Voodoo

### 4. Blob shadows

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

## Considered and dropped

- **Combat music.** `music.c` turns a whole song into stream buffers when the song starts: a hitch at the first blow, the worst frame for one. And the song tables (`tables/sounds.c`) mark no song for battle.
- **Hunger, thirst and cold as penalties.** They add chores to a game that has enough. The meal above is the half worth having.
- **Companions.** Path finding for an ally through these dungeons is a research project.
- **Anything that needs art ARENA2 lacks and code cannot draw.** Guards' lanterns, chimney smoke, signposts, new poses.
- **New written quests or dialogue.** Prose is content, not a system, and rule 4 stands.
- **A light for each spell.** A place's light decals are cut at load (`docs/lighting.md`); a light that moves is the torch's problem, solved once there.
- **A minimap, quest arrows, health bars.** They break the period's look. The worded versions above (the thread, how hurt is it, the watcher's eye) do the work.

## Found on the way: the original's, not ours

These are not additions. They are candidates for `docs/game-roadmap.md`.

- **Footsteps.** No footstep sound is played: there is none in the code, and `docs/sound.md` lists them under Not done. Daggerfall Unity plays them from DAGGER.SND's clips, so they are almost certainly FALL.EXE's: a question for DOCUMENTER.
- **The automap's exit and doors.** `docs/automap.md` lists classic's marks under Not done. The thread above would draw the exit; the doors are the original's own.

## A possible order

- **An evening of small ones.** Autosave, rest until dawn, take all, the moons on the Status box, arrows recovered, rumours overheard.
- **A week.** Journey events with the campfire, quick slots, the chronicle.
- **With ENGINE.** The light hook for moonlight and eclipses, blob shadows, the torch, water that moves, rain on the roof.
- **For the shelf.** The timedemo first, since everything after it can then be measured; attract mode on its camera; bones.
