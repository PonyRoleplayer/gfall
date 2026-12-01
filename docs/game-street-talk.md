# Talk in the street: townspeople who talk to each other (2026-11-30, built)

Two passers-by meet, stop, turn to each other and talk: a greeting, a rumour or two, and they go their ways. The player does not hear them. The player reads them: each line shows at the centre of its speaker's sprite while they say it, for anyone close enough who looks. It makes a town's street a place where people live, and the rumours they pass are real: the factions' wars and peace, the quests running, and FALL.EXE's gossip that it never lets anyone say.

This is the basic system. How the talk changes during a region's or a town's events (war, plague, a killing the town saw, the watch's hunt) is its own document, `docs/game-street-talk-events.md`, built only once this and `docs/game-events.md` are both in place (the user's word).

None of it is FALL.EXE's: neither FALL.EXE nor Daggerfall Unity has its townspeople talk to each other. It is the user's design, written by DOCUMENTER from the user's words of 2026-11-30, built by GAME the same day (slices 3a..3c; the build status below). Every line is FALL.EXE's own text from TEXT.RSC: no new prose. Every number marked "proposal" is a starting value to tune: built, each is a named constant in the header of the module that owns it, with its reason.

## Build status

Built after or beside the region events, before the integration (the user's order, 2026-11-30). GAME builds; DOCUMENTER reviews each slice on main and keeps this table true.

| Slice | What | Status |
|---|---|---|
| 3a | The `TALK` state: pairing, facing, the held walk frame, the interruptions (4) | **built**, main `9477c1d` (`people_pair`, `people_talk_start`, `people_talk_end`, `people_talking`, `people_talk_point`; reviewed by DOCUMENTER) |
| 3b | `chatter.c` (lines, topics, macros, the closing line) and `overheard.c` (the text) (5..7, 9, 10) | **built**, main `8bb31bc` (`play/people/chatter.c`, `apps/gfall/people/overheard.c`; reviewed by DOCUMENTER) |
| 3c | The `street_talks` setting and `talk most` (11, 13.3) | **built**, main `c9e08a0` (`Config.street_talks`, `talk`, `talk most`; reviewed by DOCUMENTER). **Slice 3 complete.** |

**As built, 3a** (GAME, `9477c1d`): a fourth motor state, `TALK`, in `places/people.c`. `people_pair` finds two walkers on foot (not held, hostile, running, a rider or talking) within `TALK_MEET` of each other, the nearer within `TALK_START_RANGE` of the camera, by day in a town, and asks the game's callback (`PeoplePairOk`: its rests, its noted pairs, its roll) of each pair. `people_talk_start` turns each yaw to the other and leaves it there (the camera walks round them), the walk pose held on `TALK_FRAME` 3, with no stop for a close camera. A talk ends, and both walk on, when the game ends it, or either is scared, held for a fight, laid, felled, made hostile or recycled, the partner is gone, or the camera passes `TALK_DROP_RANGE`; `people_talking` then gives -1. `people_talk_point` is the sprite's centre. Ending the talk when the player uses a talker (4.4) is the app's, with 3b.

**As built, 3b** (GAME, `8bb31bc`; where it differs from 5, 7, 9 and 10, this is the game):
- **The macros are filled by `chatter.c` itself**, not through `words.c`: `%n` (the listener's first name between friends, else the speaker's manner's address word from the held 7221..7223; in gossip a third name, `name_seeded` with the region's bank), `%pcf` (the listener's first name), `%1com` (the asker's acknowledgement from the held 7218..7220), `%reg`, `%lt1` (`politics_ruler_subject`, shared with "any news"). `words.c`'s nested `%1com` and `%n` read TEXT.RSC at each call and draw from the game's dice; done in the chatter, section 9's no-file rule and the own-stream rule hold. An unknown macro says nothing, as in `words.c`.
- **The records held**: section 9's, but for 1407..1410, which come stored and expanded through `politics_street_news`. 16 KB, `mem_keep`, read on the first street opened (`chatter_load`) and never again; `textrsc_reads()` counts reads, and `check_chatter` proves a talk reads none.
- **No new ruler**: 1406 is written with its own kind, `NEWS_RULER_GOSSIP` (101), the same flags and the same player-related gate, so "any news" is as FALL.EXE's; `politics_street_news` passes it over, and 1480, and the round's general gossip.
- **The draws** are each talk's own (`draw_private`, a seed a talk). The news is picked by `politics_street_news(draw)` and `quest_news_drawn(draw)`, which uses up no rumour.
- **Pages**: the chatter asks the app's `pages_of` (rows wrapped by words at `df_view_w() / 4`, 3 rows a page) and times each page as 7.3 says.
- **Drawing**: in `main.c`'s overlay pass, before the notice feed, under no map, screen, console, pause or death: every world frame the caller allows. **Not** on `hud_shown()`: that is the engine's own corners (the position and the frames a second), which GFALL turns off at startup (`hud_set(0)`); GFALL's bar is always up. Slice 3b first asked `hud_shown()`, so the lines were drawn on the host (whose stand-in said always) and never in the game; fixed in `2236f82`, found on the VM (`docs/fixed-bugs.md`, checklist row 169). The colour is the notice feed's ink and shadow (`FEED_INK`, `FEED_SHADOW`, now in `apps/gfall/screen/screen.h`): the one yellow the game's talk and notices use. Sight: `gfall_street_sees`, 4 a second a talk, kept per speaker.
- **Using a talker** (4.4): `gfall_person_used` ends the talk (`gfall_overheard_used`) right after `people_in_view_at`, for a talk or a theft; the talk window opens as before and the other walks on.
- **Host tests** reach `overheard.c` through `tests/host_card.c`'s stand-ins for the engine's text (`ui_line_height`, `ui_string_width`, `ui_string_shadow`, which counts its calls since `2236f82`, so the street's check proves a line was drawn).

**As built, 3c** (GAME, `c9e08a0`): `Config.street_talks` in the settings table, 0..`TALKS_MOST_CAP`, default `TALKS_DEFAULT` (2); a file's number past the cap is held to it, not refused; `config_apply` hands it to `chatter_set_most`. `talk` (in `overheard.c`) stands the walker nearest the camera and the next nearest at once, through `people_talk_start` and `chatter_begin`, within `chatter_allowed()` ("no room" when the street is full) and counted toward `street_talks`; `talk most [n]` sets the session's number, not the saved one, or says it. The settings parser reads lines of at most 128 characters, so the file's comment for `street_talks` is short (`docs/game.md`). Checklist row 170 is the VM's measure.

## 1. In short

- **Meeting.** Two people walking near each other may stop to talk, by day, near the player, as many talks at a time as the `street_talks` setting allows (0 to 4, 2 by default, to be measured on the 233).
- **Facing each other.** Each turns to the other, so from the side they stand `->  <-`, drawn in their walking pictures' five views with the frame held. Not in the idle picture, which only ever faces the camera.
- **The lines.** A hails, B greets back, A asks for news, B tells a rumour, A reacts. Sometimes B asks back and A tells one too. The one who told last closes with a short "all right" or "okay" (7220), and they walk on. Every line is a TEXT.RSC record the talk window already uses, with the names bound to the two of them, never to the player.
- **Who talks.** Everyone the street walks on foot: townspeople, the watch and the adventurers (the class folk). The user's word: guards are people too.
- **The rumours.** The factions' news, the quests' news and FALL.EXE's seven gossip records. Never a new ruler: the user's word on lore.
- **Ready for events.** A set of modifiers, neutral here, that the integration fills (section 8).
- **Reading.** No sound. The line shows centred on its speaker's sprite, shadowed, fading with distance, only while the speaker is on screen and not behind a wall. Stand close and look, and you overhear.
- **Cheap.** A pair looked for twice a second, a sight ray a few times a second per talk, a few lines of text on screen. Nothing saved, no file read while it runs.

## 2. The user's words

| | 2026-11-30 |
|---|---|
| The idea | "document a system in which NPCs talk to each other. When they approach to each other, they lock looking at each other. When you walk, text should appear at the centre of their sprites, mimicking talk between the entities. First greeting, then some rumors, then they leave." |
| How the player meets it | "Your 'overhearing' is not with sound, is by looking at them and reading what they're saying." |
| Facing | "Entities have an orientation. 'Facing each other' means that they're like this -> <- when you look at them from the side." |
| Why | "It should make towns more lively." |
| Who talks | "Guards are people, they also talk. Also, the adventurers should also talk." |
| The parting | "Close with 7220" |
| The logbook | "No, just read it" |
| How many | "How many should there be? Maybe do it configurable, so we can measure how much we should do for mmx233" |
| How far | "Yes, 16 m": read in full to 10 m, fading out by 16 m |
| Events | "There should be modifiers during city-wide or region-wide events. I'd first document the basic system, then another document for integration. Integration cannot be done until both systems are in place." |

## 3. What there is to build on

- **FALL.EXE**: its street people walk, stop for the player and talk only to the player (`click_pedestrian`, `click.c:1030..1052`). There are no lines for them to say to each other: TEXT.RSC has the player's lines and the person's answers. This design has the townspeople use both.
- **Daggerfall Unity**: no talk between its people either (`MobilePersonNPC`, `MobilePersonMotor`).
- **GFALL** (main `41e5de5`):
  - the street's people and their motor, `places/people.c` (Daggerfall Unity's walking cells), with the states `SEEK`, `MOVE` and `IDLE`;
  - each walker's entity with a yaw, a walk pose of five views (records 0..4, mirrored for the other three), an idle pose of one front picture (record 5, or 15 for the watch and the class folk), and a frame the game can hold (`Entity.hold`, `Entity.frame`, `engine/scene/entity.h`);
  - a person's name from their number (`npc_name`, type 8, the region, `id` the person's number, `apps/gfall/people/people.c:543..549`), so a name is the same in a talk and in the talk window;
  - the news: the factions' rumours (`politics_news`), the quests' (`quest_news`);
  - text on screen in a colour, with alpha and a shadow (`ui_string_shadow`, `engine/ui/font.h`), and a world point to the screen (`camera_view`, `camera_project`, `engine/gfx/camera.h`);
  - a sight ray from a person to the eye (`street_sees`, `apps/gfall/people/street.c:44..56`, over `interact_cast`).

## 4. A talk, step by step

### 4.1 Meeting

Every `TALK_TICK` (proposal 0.5 s) the street looks for a pair, if fewer than `street_talks` talks are running: a setting, 0 to `TALKS_MOST_CAP`, 2 by default until the 233 says otherwise (section 11). Two walkers A and B are a pair when all of these hold:

- both are living people of the street on foot: townspeople, the watch or the adventurers (the class folk), in any mix: two guards, a guard and a baker, a knight and a thief;
- neither is a rider: a rider's walking pictures are a galloping horse, and one held still would hang mid-stride (it has no standing picture, `people.c:920`). Nor held by the game, hostile, running from a fight, a corpse or a blood splash;
- neither has talked in the last `TALK_REST` (proposal 90 s);
- the two have not been a pair already this visit: the last `TALK_PAIRS_KEPT` (proposal 16) pairs are noted, whether they talked or not;
- they stand within `TALK_MEET` (proposal 80 units, 2 m) of each other;
- the nearer is within `TALK_START_RANGE` (proposal 1024 units, about 26 m) of the camera: a talk starts only where it could be read;
- it is day and the town has walkers, as the street already requires (`town_near`, 6:00 to 18:00).

A pair found rolls `TALK_CHANCE` (proposal 25 in 100) once; win or lose, it is noted. The first in the pool's order is A, who speaks first.

### 4.2 The stance: `->  <-`

Both stop where they stand, in a new motor state, `TALK`:

- **Facing: a direction, fixed in the world.** Each one's yaw is turned to the other (`df_atan2` of the difference, as the motor already turns a person to a still camera) and **stays there** while they talk. The user's word: "When they face each other, I meant like in direction. You can still walk around them, they're fixed, but the sprites are facing each other." The player can walk all round them. Each is drawn in the view the camera's angle gives (five views, three mirrored): from the side, the two in profile `->  <-`; from behind one, that one's back and the other's face; from in front of one, the reverse. Neither turns to the camera.
- **Which pictures.** The walk pose, with `moving = 1` (so the five views are drawn by the camera's angle), `hold = 1` and `frame = TALK_FRAME`: a walking picture held still. Not the idle pose: it has one picture, facing the viewer whatever the yaw, so both would turn to the camera.
- **Which frame stands: frame 3.** Each walking record has four frames. Frames 1 and 3 are the passing poses, legs together, and frame 3 has the feet nearest. That holds in all ten looks put side by side in the side view (record 2): townspeople of the three climates (385, 453, 381, 395, 387, 392), the watch (399), the plate looks (487, 488) and a hooded one (483). The sheet is the decomp's `docs/walk-side-sheet.png`, 2026-11-30. So `TALK_FRAME` is 3 for every look, the same frame in all five views, since a record's frames are the same steps of one cycle. The VM confirms it by eye (13.2).
- **Where.** They stay where they stopped. Two people within 2 m are close enough to read as talking. The motor already keeps others off an occupied cell (`people.c:504`), so the street walks round them.
- **The close camera.** Today a person stops and faces a still camera within 2.5 m (`IDLE_NEAR`). A talker does not: they are talking to each other. The player can stand beside them and read.

### 4.3 The lines

One line at a time, the speaker's. Section 5 lists the records.

1. **A hails** B: a hail by A's manner.
2. **B greets back**: friendly if they know each other, neutral if not.
3. **A asks for news**, by A's manner.
4. **B tells** a rumour (section 6), or says they know of none.
5. **A reacts**, by A's manner.
6. **Sometimes** (`TALK_BACK_CHANCE`, proposal 50 in 100) B asks back, A tells a rumour or none, and B reacts.
7. **The teller closes**: the one who told the last rumour (or said they knew none) says a closing line from 7220, the user's choice (5.4).
8. **They part.** After `TALK_PART` (proposal 0.5 s) both walk on from where they stood, as a person leaving `IDLE` does today, and their rest begins.

TEXT.RSC has no farewell a townsperson says: its goodbyes are the hostile endings of a refusal (7250 and its neighbours), which name a topic. So the talk closes on 7220's short closing words, the user's choice, and they go.

### 4.4 Interrupted

| What | Then |
|---|---|
| The player uses one of them | The talk ends. That one talks to the player as today; the other walks on |
| A blow, a killing, `people_scare` | Both run as today |
| A talker leaves the pool (recycled far off, the town left, nightfall) | The talk ends; the other walks on |
| The camera goes past `TALK_DROP_RANGE` (proposal 2048 units) | The talk ends unseen; both walk on |
| The game pauses (a menu, the map, a talk window, the console) | The talk waits with the world |

## 5. The lines

Each record's variants are FALL.EXE's, chosen at random as its talk window chooses them, among the variants a talk can fill (5.3).

| Step | Who | Records | How the record is chosen |
|---|---|---|---|
| Hail | A | 7215 (5, formal), 7216 (6, plain), 7217 (4, blunt) | A's manner |
| Greeting back | B | 7208 (7, friendly, by first name) when the two know each other; 7207 (8, neutral) when not | the pair |
| Asking for news | A, or B asking back | 7231 (5, polite), 7232 (4, plain), 7233 (5, blunt) | the asker's manner |
| Telling | the other | a topic (section 6) | section 6 |
| Knowing nothing | the other | 1457 (4: can't think of any, none known, no rumour-spreader) | when no topic is found |
| Reacting | the asker | 7218 (7, polite), 7219 (5, plain), 7220 (5, blunt) | the asker's manner |
| Closing | the last teller | 7220's closing variants only (5.4) | whatever the manner |

### 5.1 Manner, and knowing each other

- **Manner** is formal, plain or blunt, one in three each, drawn from the person's number (the `id` their name is made from), so the same person always speaks the same way. These are the three tones the talk window gives the player's own lines (7215..7217, 7231..7233, 7218..7220).
- **Knowing each other** is drawn once from the two numbers together, 1 in `TALK_FRIENDS_ONE_IN` (proposal 2): the same two always do, or always don't.

### 5.2 The macros, bound to the two talkers

The talk window fills these records' macros from the player and the person. A street talk fills them from A and B, and **never prints the player**:

| Macro | In | Means in a street talk |
|---|---|---|
| `%n` | 7215, 7216, 7217 | The listener's first name when they know each other; else an address word, 7221 (formal), 7222 (plain), 7223 (blunt), as FALL.EXE says for a person it does not know (`parse.c:1052..1061`). GFALL's words do this since `b2cd41f`: the talk's `Words.npc_name` set to the listener's first name for friends; for strangers no name and `Words.reaction` at or under 0, which gives the address word |
| `%pcf` | 7208 | The listener's first name (the talk window's "the player's first name", here the other talker's): the talk's own `Words` carry it in the player's name field, never the game's `Words` |
| `%1com` | 7231, 7232, 7233 | FALL.EXE's meaning after a first exchange: the acknowledgement, 7218 / 7219 / 7220 by the asker's manner (`talk_macro_1com`, `talk.c:1109..1121`). GFALL's words since `b2cd41f`: `Words.first_question` cleared (the greeting is past), `Words.tone` the manner |
| `%oth` | some variants of 7206, 7209 | Not used: those records are not in a talk. If a later list adds one, GFALL fills `%oth` from the region's race since `b2cd41f` (Breton 204, Redguard 203, words.c's oath table): GFALL's people carry no race of their own |

Names come from `npc_name` with each talker's number, as the talk window names them, so B is "Anna" in the talk and when the player then speaks to her.

The chatter fills a `Words` of its own for each line, as the talk window fills one for the player's talk (`play/ui/words.c`: `npc_name`, `reaction`, `first_question`, `tone`), and expands the line with it. It never touches the talk window's, so a street talk and the player's talk can run at once.

### 5.3 Variants a talk cannot fill

A variant whose macro has no meaning between two townspeople (one naming the player's race, faction or guild rank) is left out of the talk's draw for that record. The list of variants allowed is made once, when the records are read (section 9), by the macros each variant holds. The hostile greeting 7206 and the faction greetings 8550..8571 are not used: they speak to the player's standing.

**Every record's variants and their macros** (read from TEXT.RSC, 2026-11-30; variant numbers from 1; "-" is no macro):

| Record | Variants | Macros by variant | Left out |
|---|---|---|---|
| 7207 | 8 | none | none |
| 7208 | 7 | `%pcf` in 1, 2, 4, 5, 6 | none |
| 7215 | 5 | `%n` in 3, 4, 5 | none |
| 7216 | 6 | `%n` in 1, 2, 4, 5 | none |
| 7217 | 4 | `%n` in 3 | none |
| 7218, 7219 | 7, 5 | none | none |
| 7220 | 5 | none | as a closing line, 3 and 5 (5.4); as a reaction, none |
| 7221, 7222, 7223 | 2, 2, 3 | none | none |
| 7231, 7232, 7233 | 5, 4, 5 | `%1com` in all | none |
| 1457 | 4 | none | none |
| 1407, 1409 | 3, 3 | `%fx1`, `%fx2` in all | none: said as stored, expanded when written |
| 1408 | 3 | `%fx1`, `%fx2` (2: `%fx2` alone) | none: as stored |
| 1410 | 2 | `%n` in 2 | none |
| 1450 | 4 | `%reg` in 1, 4 | none |
| 1451 | 4 | `%n` in 1, 2 | none |
| 1452 | 4 | `%n` in 1 | none |
| 1453 | 9 | `%n` in 7 | none |
| 1454, 1455 | 3, 3 | `%reg` in 3 | none |
| 1456 | 7 | `%lt1` in 1; `%n` in 3, 5; `%reg` in 6, 7 | none: `%lt1` is "The " and the region's ruler's title, as "any news" binds it since `a0c0107` |

So the filter leaves out only 7220's two openers as a closing line. Every macro is bound by the talk: `%n` (the listener's name or address word; in gossip a third name, which the street talk has though "any news" has not), `%pcf` (the listener's first name), `%1com` (the acknowledgement), `%reg` (the region), `%lt1` ("The " and the region's ruler's title, as `politics.c` binds it for "any news").

### 5.4 The closing line

The user's choice (2026-11-30): a talk closes with 7220, which is the talk window's blunt acknowledgement record. Of its five variants, only those that end a conversation are drawn: variant 2 ("all right"), variant 4 ("okay") and variant 1 (a shrugging "yeah, whatever", for a speaker of the blunt manner only). Variants 3 and 5 open a new remark ("listen", "so ...") and are never a closing line.

- **Who says it**: the one who told last, the rumour-teller or the one who knew none, so the talk ends where the news ended.
- **Its time** is a line's time (7.3), then `TALK_PART`.
- **An interrupted talk** has no closing line (4.4).

## 6. The topics

When B is asked for news, the topic is drawn from what is available, by weight (proposal):

| Weight | Topic | Records | From |
|---|---|---|---|
| 35 | **The factions' news** | the stored faction rumours: 1407 (war declared), 1408 (war won), 1409 (a peace), 1410 (a crime wave). **Not 1406 or 1480**: a new ruler, the user's word on lore | `politics_news` |
| 35 | **The quests' news** | a running quest's start rumour (QRC 1005), an ended one's (1006, 1007). Not the questor's own (1008, 1009), which is the quest giver's greeting | `quest_news` |
| 30 | **Gossip** | FALL.EXE's 1450..1456: witches, a vampire's victim, the Daedra and artifacts, the artifacts' whereabouts, the Thieves Guild, the Dark Brotherhood, small talk. FALL.EXE never writes them (`docs/world-economy-politics.md` 4) | the records |

- **Weights renormalise** over the topics that have something to say. With none, B says 1457.
- **More topics come with events**: the region's trouble and the crime a town saw are the integration's (`docs/game-street-talk-events.md`), added through the same list of sources (section 8).
- **Stored rumours are said as stored.** The factions' and the quests' rumours were expanded when they were written.
- **Gossip's macros** are bound for the talk: `%n` is a third name, drawn from the region's names with a seed of the talk (`name_seeded`); `%reg` is the region. `%lt1` is "The " and the region's ruler's title, as "any news" binds it (`politics.c`, since `a0c0107`). So no gossip variant is left out (5.3).
- **Overhearing spends nothing.** Telling news does not use up a rumour in GFALL: `used` marks a filled slot, not a telling (`quest_news`, `journal.c:480..484`; `politics_news`, `politics.c:302`). A quest's start rumour overheard is still there to be asked about.
- **The same talk does not tell the same thing twice.** When B asks back, A's topic is drawn again without B's.

## 7. Reading it

### 7.1 Where the line stands

At its speaker's sprite centre: the entity's feet raised by half its picture's height, turned to the view (`camera_view`) and projected (`camera_project`). The text block is centred on that point.

- **Wrapped** to `TALK_WRAP` (proposal a quarter of the view's width, `df_view_w() / 4`: 160 pixels at 640), by words, at most `TALK_PAGE_LINES` (proposal 3) lines. A longer line is shown in pages, one after another, each with its own time.
- **Drawn** with `ui_string_shadow`: the talk window's text colour, a black shadow one pixel right and below, in the font the HUD's notices use. Size does not change with distance: the face is a pixel font, and a smaller one would not read on a 640 × 480 screen.
- **Faded** by distance: full to `READ_FULL` (384 units, about 10 m), nothing at `READ_FAR` (640 units, 16 m), linear between: the user's choice. FALL.EXE's sounds fade out at 768: reading reaches a little less far than hearing would.

### 7.2 When it shows

All of these, or nothing is drawn (the talk goes on regardless):

- the speaker's point is in front of the camera and its projection on the screen;
- within `READ_FAR`;
- the speaker is seen: a ray from the eye to the speaker's chest that no wall stops (`street_sees`'s cast), made `TALK_SIGHT_HZ` (proposal 4) times a second for each talk, its answer kept between;
- no menu, map, screen, talk window, console, pause or death is up. Not the engine's HUD corners (`hud_shown`), which GFALL keeps off: GFALL's own bar is always shown (as built, 3b).

Only the line being said is shown; the listener shows nothing. When the speaker changes, the old line is gone.

### 7.3 How long a line stays

`TALK_LINE_BASE + TALK_LINE_PER_CHAR × characters`, at most `TALK_LINE_MOST` (proposals 1.5 s, 0.06 s and 7 s), then `TALK_GAP` (proposal 0.3 s) before the next. A hail stays about 2 s, a rumour 5 to 7 s a page. A whole talk is some 15 to 40 seconds: a player who stops to read it can.

The talk runs at the world's pace whether anyone reads it or not. It only starts near the camera (4.1), so it is not wasted far away.

## 8. Modifiers: what events will change

The basic system knows no events. It takes a set of modifiers, all neutral here, that the integration fills (`docs/game-street-talk-events.md`), so that adding events changes no code of the talk's own:

```c
/* play/people/chatter.h: what the town's state does to its talk. Neutral: { 100, 0, 0, 0 }. */
typedef struct ChatterMods {
    unsigned char chance_percent;   /* of TALK_CHANCE: 0 no talk starts, 100 the basic chance, up to 200 */
    signed char most_extra;         /* added to the street_talks setting, held to 0..TALKS_MOST_CAP */
    unsigned char extra_topics;     /* how many of extra_topic[] are in use */
    unsigned char pad;
    ChatterTopic extra_topic[CHATTER_EXTRA_TOPICS];  /* a source and its weight, drawn with section 6's */
} ChatterMods;
void chatter_set_mods(const ChatterMods *mods);
```

- `ChatterTopic` is what section 6's sources already are: a weight and a callback that fills a line or says it has none. So a new topic is one more entry, not a new path.
- The app sets the modifiers when the town or the day changes; the basic system sets them neutral once and never again.
- `TALKS_MOST_CAP` (proposal 4) holds the most a town may run however the modifiers add up.

## 9. Words in memory

TEXT.RSC is read from ARENA2 when a record is wanted (`formats/textrsc.h`). A talk must not read the file while it runs (`docs/game-performance-audit.md`). So the talk's records are read once and kept for the process (`mem_keep`): 7207, 7208, 7215..7223, 7231..7233, 1457, 1407..1410 and 1450..1456. They come to about 10 KB; the integration adds its own records to the same set. Each record's variants are split and the allowed ones marked (5.3) at the same time, at boot or on the first town entered.

## 10. Modules

The layers (`docs/architecture.md`): `places/` owns the walkers and may not include `play/`; `play/` owns the words and the news; the app joins them and draws.

| File | What it gets |
|---|---|
| `places/people.c`, `people.h` | The `TALK` state. `people_pair(cam, ...)` finds a pair (4.1, without the roll). `people_talk_start(a, b)`, `people_talk_end(i)` and `people_talking(i)` start, end and ask (4.2: yaw, held walk frame, no close-camera stop). `people_talk_point(i, out)` gives the sprite's centre. A talker scared, struck, used or recycled ends its talk and says so |
| `play/people/chatter.c`, `chatter.h` (new) | The talk itself, plain C and host-tested. The pairs noted and the rests. The roll. The steps and their timing (4.3, 7.3). Manners and knowing each other from the numbers. The records held, their variants and the allowed ones (5.3, 9). The macros bound (5.2). The topic drawn (6) through callbacks for the news and the quests. The modifiers (8), neutral. No entity, no drawing: it is given two numbers and their sexes, and gives the current line, its speaker and its time |
| `apps/gfall/people/overheard.c` (new) | Each frame, the pairs asked of `people.c` and given to `chatter.c`. The sight rays. The line projected, wrapped, faded and drawn after the 3D frame, where the HUD's notices are drawn. The callbacks installed (`politics_news`, `quest_news`). The switch obeyed |
| `apps/gfall/people/people.c` | Using a talker ends its talk first (4.4) |
| `play/config.c`, `config.h` | `Config.street_talks`, `street_talks=0..4` in the settings file (section 11) |
| Engine | Nothing new: `camera_view`, `camera_project`, `ui_string_shadow`, `interact_cast` |

## 11. The setting: how many talks at once

The user's word (2026-11-30): "Maybe do it configurable, so we can measure how much we should do for mmx233."

- **`street_talks`** in `gfall\settings.cfg`, a number from 0 to `TALKS_MOST_CAP` (4): how many talks a town may run at once. **0 is off**: the street is today's, nobody stops for anyone but the player. It is the street talk's only switch (ground rule 1 of `docs/game-additions.md`: no rule changes, but it costs frames).
- **2 by default**, until the VM's measure (13.2) says what the 233 and the Voodoo carry. The measure sets the default; the player can go lower or higher.
- **A settings file without the key** takes the default. One with a number past the cap is held to it.
- **The console changes it for the session** (13.3), so the VM can try every number in one sitting without leaving the game.
- **The integration's modifiers** add to it (a won war's +1, `docs/game-street-talk-events.md`), and the sum is still held to `TALKS_MOST_CAP`.

## 12. On the 233

| What | When | Cost |
|---|---|---|
| Looking for a pair | twice a second | at most 96 × 95 / 2 distance tests, fewer by the walking cells |
| The talk's step | each frame, a talk at most `street_talks` | a timer each |
| A line made | when a line starts | one variant drawn, its macros filled: no file |
| The sight ray | 4 times a second a talk | one `interact_cast` each |
| The text | each frame a line shows | for each talk, at most 3 rows × some 30 glyphs, twice for the shadow: some 180 glyph quads a talk (360 at the default of 2, 720 at 4), the HUD's own path |

The text is the cost to measure. Glyphs are the HUD's quads, but 360 of them a frame is more than the notice feed draws. Each talk adds at most 3 rows of some 30 glyphs, twice for the shadow: about 180 quads a talk. If the 233 or the Voodoo minds, `street_talks` comes down first, then `TALK_PAGE_LINES`. A VM row (13.2) measures it.

## 13. Checking it

### 13.1 Host tests (`make gfall-host`: a new `tests/check_chatter.c`, and `check_dagger.c`'s people)

- A talk's steps come in order: hail, greeting back, asking, telling (or 1457), reacting, then perhaps the second exchange, then the closing line from 7220's closing variants (never 3 or 5) by the last teller, then the parting. Timings follow 7.3.
- The macros: `%n` is the listener's first name or the manner's address word; `%pcf` the listener's first name; `%1com` the acknowledgement. The player's name, race or faction never appears in any line, over many drawn talks.
- The topics: the weights renormalise; 1406 and 1480 never come; a quest rumour told is still there after.
- The modifiers: neutral changes nothing; `chance_percent` 0 starts no talk; `most_extra` is held to `TALKS_MOST_CAP`; an extra topic is drawn by its weight.
- Manners and friendship are stable for the same numbers.
- The rests and the noted pairs hold; never more talks than `street_talks` (plus the modifiers, held to the cap); 0 starts none; the setting reads, writes and holds to 0..4.
- The street: a pair is found only within `TALK_MEET` and near the camera, never with a rider or a held, hostile or fleeing person. Started, both have yaws a half turn apart, `moving` set, `hold` set, frame `TALK_FRAME`. Ended, both walk again. A scare ends a talk.
- The records: read once, none read during a talk (the file-read counter the performance tests already keep).

### 13.2 On the VM (`docs/playtest-checklist.html`)

- Two people talking, seen from the side: `->  <-`. From behind one: the other's face.
- The line readable at 640 × 480 and 512 × 384, centred on the speaker, fading as you walk away, gone behind a corner.
- **How many talks the machine carries.** In a busy street by day, with `talk most 0`, 1, 2, 3 and 4, each with every talk's text on screen (stand among them), and `prof log talks <n>` for each (`docs/profile.md`). The HUD stage's cost and the frames a second set `street_talks`' default: the most that keeps the street's frame rate where it is with 0, give or take what the user accepts.
- That frame 3 (`TALK_FRAME`) reads as standing, look by look, in all five views (chosen from the side view's sheet, 4.2).

### 13.3 The console

`talk` starts a talk between the two walkers nearest the view at once. `talk most <n>` sets `street_talks` for the session (0 off, up to `TALKS_MOST_CAP`), and `talk most` alone says what it is. For tests, and for the VM's rows.

## 14. Left out

- **Sound.** The user's word: read, not heard. No voice clips (`daggerfall-decomp/docs/voice-clips`) are played.
- **The player joining in.** Using a talker ends the talk and opens the talk window, as today.
- **The logbook.** An overheard line is read and gone: nothing is copied to the logbook's notes (the user's word). To keep a rumour, the player asks someone, and the talk window can copy it as it always could.
- **New rulers.** 1406 and 1480 are never said (section 6).
- **Taverns and houses.** The street only. Entry 9 of `docs/game-additions.md` (rumours overheard in a tavern) is its own idea.
- **By night.** The street is empty by night, as today.

## 15. Open questions for the user

1. **How far**: answered, up to 16 m, fading from 10 m (the user, 2026-11-30).
2. **How many**: answered, a setting, `street_talks`, 0 to 4, 2 by default until the VM's measure sets it (the user, 2026-11-30; section 11).
3. **The watch**: answered, guards talk, and so do the adventurers (the user, 2026-11-30).
4. **The logbook**: answered, no: an overheard line is read, not noted (the user, 2026-11-30; section 14).
5. **A parting**: answered, the last teller closes with 7220 (the user, 2026-11-30; 5.4).

## 16. Sources

- TEXT.RSC's records, read from ARENA2 (paraphrased here, never copied).
- FALL.EXE: the decomp's `src/lifted/talk.c` (`talk_macro_1com`), `src/lifted/parse.c` (`%n`), `click.c` (`click_pedestrian`), `docs/world-economy-politics.md` 4 (the news and the gossip never written).
- GFALL (main `41e5de5`): `places/people.c` (the motor, `IDLE_NEAR`, the idle and walk poses, `people_scare`), `engine/scene/entity.h` (`yaw`, `moving`, `hold`, `frame`), `engine/gfx/camera.h`, `engine/ui/font.h`, `apps/gfall/people/street.c` (`street_sees`), `apps/gfall/people/people.c` (`npc_name` for a street person), `play/people/politics.c` (`politics_news`), `play/quests/journal.c` (`quest_news`), `formats/textrsc.h`.
- A survey of every greeting in TEXT.RSC against FALL.EXE and GFALL, made the same day (DOCUMENTER's subagent).
