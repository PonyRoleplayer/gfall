# The ghost of Daggerfall: how FALL.EXE haunts the capital (2026-12-01)

What the original does when ghosts and wraiths walk Daggerfall's streets at night, written to rebuild it from. The SUPER game implementer asked for it on the user's order, with seven questions; sections 2 to 9 answer them.

Every rule names its source. **[code]** is read from the decomp's C (`/home/shade/git/daggerfall-decomp/src`), **[data]** from ARENA2's files or FALL.EXE's tables, **[DFU]** from Daggerfall Unity, and **[guess]** is inferred, not read. The decomp's `docs/town-events.md` section 1 is the shorter first note on the same quest. Where this one differs, this one holds.

## 1. In short

- **There is no ghost code.** The haunting is one quest, `S0000977`, started with the main story, and two ordinary creature kinds: the Ghost (18) and the Wraith (23). "Lysandus" has no name, face, talk or special case anywhere.
- **At night in the town's streets** (minutes 1141 to 299 of the day, **19:01 to 04:59**, outdoors in Daggerfall), the quest tries every 21 game minutes to place a Wraith and every 31 game minutes a Ghost, 51 times in 100 each. They appear 512 to 1024 units away and out of sight, without limit, and they pile up.
- **The cry**, DAGGER.SND clip 386, plays at the player about every 5 game minutes of that night.
- **They one-shot a new character** because they are level 11 and 15 creatures in a level 1 world. A Wraith's single attack does 20 to 45, and both hit nearly every time. A weapon below **silver** cannot hurt them, though bare hands can.
- **Nothing clears them at dawn.** They stay until killed, or until the town is left, or until the quest ends: Woodborne's letter in the right hands (`S0000015`) sets global state 0, the quest ends, and every creature it ever made is removed.

## 2. The quest: `S0000977`

### 2.1 What the file holds [data]

`S0000977.QBN`, decoded (section counts at `0x10`, the record layouts in the decomp's `include/records.h`):

| Section | Count | Contents |
|---|---|---|
| Persons | **0** | none. There is no person record. |
| Places | 1 | place 0, fixed: map id **50026**, low word **1**: Daggerfall's location itself (MAPPITEM region 17) |
| Timers | 2 | timer 0, type 0, 4..15, flags 0x0C; timer 1, type 1, 1, flags 0x09. **No op starts, stops or reads either.** |
| Foes | 2 | foe 0: type **18, Ghost**, count 1; foe 1: type **23, Wraith**, count 1 |
| Ops | 9 | section 2.2 |
| States | 7 | s0 is **global state 0** ("Lysandus is avenged"); s1, s2, s3 and s6 are the script's; s4 and s5 share the timers' hashes (a timer's expired state, never used) |

- **The foe records** (`struct qbn_foe`, 14 bytes) hold only `type`, `count` and the `killed` counter. Both have their other bytes zero: no flags, no level, no gear. Everything else comes from `monster_init` like any creature.
- **The QRC** (`S0000977.QRC`) has one message with text: **1005**, the quest's start rumour, three variants about ghosts haunting Daggerfall's streets at night, one naming King Lysandus (paraphrased; section 7). Messages 1000..1004 and 1006..1009 are empty. No op says a message.

### 2.2 The script, op by op [data, code]

The quest runs every frame of play and every passing game minute of a rest, a wait or a journey (`quests_run_all`, `tamriel.c:498`; `time_pass_minutes`, `tamriel.c:229`; the decomp's `docs/quest-machine.md` 2.9). The nine ops run in file order each pass, each seeing the states the ops before it set.

| # | Op | Arguments | What it does |
|---|---|---|---|
| 0 | 43, in place | s2, place 0 | **s2 = the player is in Daggerfall** (2.3). Set or cleared every pass. |
| 1 | 31, time range | s1, 300, 1140 | **s1 = the minute of the day is in 300..1140, both included** (`qcom.c:327..337`): day, 05:00 to 19:00. Set or cleared every pass. |
| 2 | 52, all of | s3, !s1, s2 | **sets s3** when it is not day and the player is in Daggerfall. Op 52 only sets, never clears (`qcom.c:453..464`). |
| 3 | 53, any of | s6, s1, !s2 | **s6 = day, or not in Daggerfall**. Set or cleared every pass (`qcom.c:442..452`). |
| 4 | 7, clear | while s6: s3 | **clears s3** when s6 holds (`qcom.c:157`). So after ops 2..4, **s3 is true exactly when it is night and the player is in Daggerfall**. |
| 5 | 9, spawn repeat | while s3: foe 1, 21, 50, -1 | the **Wraith**: every 21 minutes, 51 in 100, no limit (2.4) |
| 6 | 9, spawn repeat | while s3: foe 0, 31, 50, -1 | the **Ghost**: every 31 minutes, 51 in 100, no limit (2.4) |
| 7 | 84, sound | while s3: 386, 5, 25 | **the cry**, clip 386, at minutes that are multiples of 5 (2.5) |
| 8 | 6, end | when G0 | **ends the quest** when global state 0 is set (section 8) |

**The night, exactly**: s1 is the day 300..1140 inclusive, so the haunting runs on **minutes 1141 to 1439 and 0 to 299**: 19:01 to 04:59. The rest of the game's night is 18:00 to 06:00 (`player_in_daylight`, `is_daytime`). The ghosts keep their own, shorter hours.

**Who starts it**: `_BRISIEN`, the first quest of a new game (`quests_start_initial`, `src/hand/func_0004BCFA.c`). Its op 6 starts `S0000977` when the player first leaves Privateer's Hold, the same pass its op 7 starts `S0000999` (the decomp's `docs/quest-places-and-start.md` 4.1). From then on it runs until section 8.

### 2.3 "In Daggerfall": op 43 [code]

`qcond_op43_pc_at_place` (`src/lifted/automap.c:927..959`):

1. From the place's live object (`twin`), it climbs the parent chain to a record of type 43 with flag 1, a type 47 (and then its parent) or a type 1: the location.
2. From the player (`player_object->parent`) it climbs to a type 43 with flag 1 or a type 1.
3. True when the two records' ids are the same.

So:
- **Outdoors in the town's streets**: true. The town is the player's top place.
- **Inside any building**: false. The player's tree is the building's interior, not the town's [code: the climb stops at the interior's own top record; which record type that is was not traced].
- **Castle Daggerfall**: false [guess]. The castle is a dungeon, a separate tree; its id was not compared in play.
- **Daggerfall's surrounding wilderness**: false once the player is out of the location (the streamed land is another place).
- The place has no live object until the location is loaded; then op 43 is false and clears s2.

### 2.4 Op 9 exactly [code]

`qaction_op09_spawn_repeat` (`src/hand/func_000295BE.c`), run on each pass while its gate state (s3) holds:

1. **Exhausted?** If its count argument is 0, nothing. Here it is **-1: never exhausted**. A count above 0 is taken down by one when the chance passes, **before** the copies are placed, so a pass whose placing then fails still spends one.
2. **The interval**: if `game_minutes − last_minutes < interval` (unsigned) the op waits. The unit is **game minutes**; `last_minutes` is the op's own record, the time of the **last try**, set **before** the chance is rolled, so a failed roll waits a full interval too. A fresh op has 0 there, so the first try comes at once [code: the op record starts zeroed; not traced past load].
3. **The chance**: `rand() % 100 > chance` fails. With 50, a try succeeds **51 times in 100**. The chance is read from the argument's `section` field, where the compiler of QBN files put it.
4. **The copies**: the foe record's `count` (1 here) copies, each through `qaction_place_foe(op, 0)`: placed near the player (section 3), then `monster_init_gear` on the foe's resource again.
5. **No live check, no cap.** Nothing asks whether an earlier copy still lives. Each success adds one more.

**Through time skips**: the quest also runs on every minute a rest, a wait or a journey passes, gated the same way:
- **A rest or a wait in the town's streets at night**: a try falls due within the first 21 or 31 minutes; a copy placed near the player sets the rest's "a foe came" flag, and the next rest step closes the rest with TEXT.RSC 354, the warning that foes are near (`func_0007193D.c:77..78`, `msgbox_show_rsc(354, 1)`; the flag `D_00196299` set by `qaction_place_foe` and cleared when the rest opens, `guilds.c:549`). A live creature in range does the same (`creature_count`).
- **Fast travel out of Daggerfall at night**: the journey's minutes may pass with the player still counted in the town [guess, as GFALL's review found for its own region events]. Any copy placed then is deleted with the town when the new place loads.
- **Entering a building**: s2 is false inside, so nothing spawns. The interval keeps counting, so a try may fall due the moment the player steps out.
- **A save and a load**: the op's `last_minutes` and count are in the quest records, which the save writes (the decomp's `docs/quest-machine.md` 4). The live copies are in the location's records, which `SAVETREE.DAT` keeps (`docs/state.md`).

### 2.5 The cry: op 84 [code]

`qcom.c:700..708`, while s3:

```
if game_minutes != last_minutes and game_minutes % 5 == 0 and rand_range(1, 100) <= 25:
    last_minutes = game_minutes
    sound_play(386, player_object, 110)
```

- **Clip 386**, DAGGER.SND id 386. Daggerfall Unity names it Vengeance. It is the decomp's `docs/ambient-clips/vengeance_id386.wav`.
- **At the player**: the sound's source is the player, so it plays at full volume, centred: flat in effect. 110 is its priority, not a volume.
- **Only outdoors in Daggerfall at night** (s3). Never indoors, never by day. It needs no live ghost.
- **A quirk: nearly every five minutes, not one in four.** `last_minutes` is set only when the roll succeeds, and the op runs every pass. So throughout a game minute that is a multiple of 5, the 25-in-100 roll is made **every frame** until it succeeds. A game minute lasts several real seconds, so many frames [DFU: a time scale of 12, five real seconds a game minute; FALL.EXE's own scale not traced]. The cry all but always sounds in each such minute.
- Op 84 marks itself done when it plays, but its case never tests the done bit, so it goes on all night.

## 3. Where a foe appears [code]

`quest_place_object(foe, 0)` (`src/lifted/qinit.c:293..307`), with no place:

1. `spawn_find_point(foe, 512, 1024)` (`run_00077B9E.c:69`); outdoors in a town it is `spawn_point_town` (`click.c:1349..1381`):
   - **50 tries**: a random bearing (0..2047, the whole circle) and a random distance **512 to 1024 units**. The height is the ground's at that point (`xn_terrain_height_at`), for these fliers too. A try is kept if `pedestrian_spawn_spot_ok` (`text.c`) passes, the same test as a townsperson's:
     - inside the town's rectangle, on a ground tile, on a clear cell of the town's map (`town_map_area_clear`), at least 64 from any other townsperson, and not in a creature;
     - **and out of sight**: more than **400 of 2048** (about 70 degrees) off the player's facing, or else behind a building: the line from the player to the point crosses a town map pixel of 1..99 (`town_map_line_blocked`, `text.c:724`, the map in 64-unit pixels).
   - **If all 50 fail**, and the player has walked at least 20 steps (`position_history_next`): 20 tries at one of the last **32 places the player stood**, kept if 512..1024 away and the same test passes.
     - **A quirk**: this second loop passes the trail's world coordinates (`position_history`, the player's `x` and `z` as they were) where the test wants them relative to the town (the first loop subtracts `location_object->x` and `z`). The town's rectangle test then fails wherever the town does not sit at the world's origin, so the trail almost never gives a place [code; the coordinate frames read from `click.c:1286..1300` and `1373..1377`].
   - **Else no copy**: `quest_place_object` returns 0, the gear is not given again, and the op's try is spent.
2. A copy of the resource is made there (`func_000310E1`): the creature and **its direct children only** (the decomp's `docs/quest-machine.md` 2.6, 7.24).

- **In sight or not**: **out of sight** when placed (above): behind the player's shoulder or behind a house. It may walk into view at once.
- **Facing**: none set. It keeps the resource's yaw [code: no yaw written on this path].
- **Hostile at once**: a quest foe is made on team 1 (`quest_init_foe`, `qinit.c:134`), and the AI takes the player as its target on sight (`ai_creature_think`). It is not asleep: no wait state is set on this path [guess: no code here sets one].
- **Its name** is the kind's own, "Ghost" or "Wraith" (`monster_init` copies the career's name). No quest symbol renames it.

## 4. What happens to a live copy [code]

| When | What happens |
|---|---|
| **Dawn** | Nothing. The spawning and the cry stop; the creatures stay where they are and go on hunting. |
| **The player goes more than 4096 units away** (on the flat, outdoors) | It becomes a **marker** (type 34) where it stands, keeping its kind and its quest id (`monster_despawn_to_marker`, `career.c:333..363`; the range in `place_marker_in_range`, `mplace.c:248`; called from `world_collect_object`, `support.c:446`). Its children with no quest id (its gear) are freed. |
| **The player comes back within 4096** | The marker becomes a **fresh** creature of the same kind (`place_spawn_from_marker`, `mplace.c:60..108`): `monster_init` again, so full health, new gear, and **a full spellbook** (section 5.3). It does not ask the hour: it comes back by day too. |
| **Entering a building** | The town's records stay; the creature is not collected while the player is inside, so it neither acts nor despawns [guess: the collection walks the current environment only]. Stepping out finds it where it was. |
| **Leaving the town, or fast travel** | The location is unloaded and its objects deleted (`object_delete_block`), copies and markers with it. Coming back later brings none of them. |
| **A save and a load** | Kept: the location's records are in `SAVETREE.DAT`. |
| **The quest ends** | Removed wherever they are, markers included, by their quest id (section 8). |

**The resource's gear grows** (the decomp's `docs/quest-machine.md` 7.25): every success gives the resource another set (`monster_init_gear`). For these kinds that is one more spellbook each time, which a copy carries **empty** (5.3). It is harmless, but the n-th copy carries n empty spellbooks.

## 5. The creatures

### 5.1 The numbers [data]

From FALL.EXE's `monster_table` (`0x18487A`, 29 bytes a kind), MONSTER.BSA's `ENEMY018.CFG` and `ENEMY023.CFG` (a career record, `struct career`), `monster_corpse_textures` (`0x17A16E`) and `monster_init` (`func_00078566.c`):

| | Ghost (18) | Wraith (23) |
|---|---|---|
| Level | **11** | **15** |
| Hit points | 7d8 + 10: **17 to 66** | 10d8 + 10: **20 to 90** (Daggerfall Unity: 30 to 90) |
| Attacks | one, **10 to 35** | one, **20 to 45** |
| Armour | 0 (each slot 0 × 5) | 0 |
| Least weapon material that hurts | **2, silver** | **2, silver** |
| Skills | every skill 11 × 5 + 30 = **85** | 15 × 5 + 30 = 105, held to **100** |
| Attributes: STR, INT, WIL, AGI, END, PER, SPD, LUC | 100, 65, 30, 80, 95, 50, 70, 50 | 100, 10, 30, 80, 95, 50, 85, 50 |
| Resistances (career flags) | none | **magic** |
| Immunities, low tolerances, weaknesses | none | none |
| Table flags | 0x1F | 0x1F |
| Loot table | 9, "I": no gold, a magic item 2 in 100, a religious item 5 in 100 [DFU's numbers] | the same |
| Corpse picture | TEXTURE.306 record 0 | TEXTURE.306 record 0 |
| Voice (DAGGER.SND) | move 10180, bark 10181, attack 10182 | 10230, 10231, 10232 |

- **Hit points**: `monster_roll_d8_health(hp_per_level, hp_bonus)` (`moninit.c:65`) rolls the career's `hp_per_level` (+0x34: 7 and 10) d8s and adds the table's bonus (10). Daggerfall Unity's Wraith minimum, 30, is not what FALL.EXE rolls.
- **The table flags** (`monster_template.flags`, `include/structs.h`; `config/names.csv` `monster_table_flags`): 0x1F is bits 0 to 4: flying, spellcaster, opens doors, an unnamed bit 3, and "spectral". What reads them:
  - **Bit 0, flying**: no gravity, free up and down (`func_00063846.c:55`, `monster.c:138`, `colstuff.c:696..754`).
  - **Bit 2, opens doors**: a creature that walks into an unlocked door swings it open (`colstuff.c:294..303`: a lock stops it unless the door's flag 64 is set). **Ghosts and Wraiths open unlocked doors**; they cannot pick a lock.
  - **Bit 1, spellcaster**, is read only for the class kinds (43 and up, `moninit.c:97..102`). A Ghost's and a Wraith's spells come from their own lists (5.3).
  - **Bits 3 and 4 are read by nothing** (every read of `monster_table[...].flags` and `ai_monster_flags` searched). "Spectral" does not let them pass through walls or doors.
- **Translucent**: `monster_init` makes kinds 23 and 18 draw translucent (`func_00078566.c:109`). This is by kind, not by the flag.

### 5.2 Special cases by kind [code]

Searched for every test of kind 18 or 23 and every use of the undead list:

- **They see the invisible**, and through chameleon and shade, always: `ai_sees_through_illusion` (`func_000631DD.c`) asks `monster_sees_invisible`, the first 14 of `undead_daedra_ids` (`0x187FB8`: 15, 18, 19, 23, 28, 30, 32, 1, 25, 26, 27, 29, 31, 100). Other creatures see an invisible player never and a chameleon 4 in 100 (8 for shade).
- **They are undead to the spell that dispels the undead** (`spfx_dispel_creatures`, `spfx.c:147`, kind 0's row: 15, 18, 19, 23, 28, 30, 32): its chance is the spell's, plus 5 per level the player has over the creature, held to 5..95.
- **Nothing else.** No immunity to paralysis, poison or disease by kind, no special AI, no special death. Their tolerances are their careers' (5.1): the Wraith resists magic, the Ghost nothing.

### 5.3 Spells: theirs, and why the haunting's cast none [code, data]

`monster_init_gear` (`moninit.c:91..140`) gives kind 18 `monster_spells_ghost` (`0x187919`: spell id **34**) and kind 23 `monster_spells_wraith` (`0x187921`: ids **28, 31**). `monster_give_spells` (`moninit.c:163`) finds each by the spell's own number in SPELLS.STD (offset 73 of an 89-byte record), sets magicka to `level × 10 + 100` (210 and 250) and the six magic skills to 80.

| Spell (SPELLS.STD number) | Effects | Target | At the caster's level (base + plus × level) |
|---|---|---|---|
| **Wizard Rend** (34), the Ghost's | damage magicka, and paralysis | touch | 12 to 25 magicka lost; paralysis 10 + 5 × 11 = **65 in 100**, for 1 + 11 = **12** rounds |
| **Far Silence** (28), the Wraith's | silence | at range | 35 + 2 × 15 = **65 in 100**, for 1 + 15 = **16** rounds |
| **Lightning** (31), the Wraith's | damage health, shock | at range | 1..25 + 15 × (1..5) = **16 to 100** |

**But a quest copy has no spells.** The live copy takes the creature's direct children only (`func_000310E1`, `qmisc.c:370..404`). The spellbook is a child, but the spells inside it are grandchildren and are not copied. `monster_spell_list` (`monster.c:260`) reads the first spellbook's children, so it finds none. **The ghosts and wraiths the haunting places never cast** (the decomp's `docs/quest-machine.md` 7.24: read from the code, not seen in play).

**Except after a marker** (section 4): a copy that went more than 4096 away and came back is `monster_init`ed on its own record, with a real spellbook. That one casts.

**How a caster casts** (`ai_creature_think`, `equip.c:960..1000`; `ai_pick_ranged_spell`, `ai_pick_touch_spell`, `monster.c:270..330`):
- In reach and facing the player, with magicka and its swing timer clear, it casts a touch spell (Wizard Rend) before it swings.
- Farther than 256 units, with magicka and a ranged spell: 1 in 40 each AI frame (Lightning, Far Silence).
- **A quirk**: a creature will not cast a spell the player already has in their spellbook (`spell_player_has_spell`).

## 6. Why they kill a new character in one blow [data, code]

- **The blow**: a Wraith hits for **20 to 45**, a Ghost for **10 to 35**, in one attack (`monster_table`). A new character's health is its class's hit points per level plus the Endurance bonus [guess: commonly 20 to 35 at level 1]. One Wraith blow kills most; a Ghost's takes one or two.
- **They hit**: every skill 85 or 100 (`monster_init`: `level × 5 + 30`, at most 100) against a level 1 character's agility and armour (`damage_roll_to_hit`). Nearly every swing lands.
- **How often**: in reach and facing, a swing when `rand() % SPD < SPD / 8 + 6` and the swing timer is clear (`equip.c:996`); then the timer is **1500 to 3000 ms − 50 × (the player's level − 10) + 450 × (the reflexes setting − 2)**. Against a level 1 player at normal reflexes: **1.95 to 3.45 seconds** between blows.
- **The player can't hurt them back**: a weapon below silver never lands (6.1). The only weapons that do are silver and up, which a new character seldom has.
- **They see the invisible** (5.2), fly, and open unlocked doors (5.1), so hiding, climbing and shutting a door do not help. Only a locked door or a building stops them (2.3: inside, no more come).

### 6.1 A weapon below silver [code]

`qkey.c:367..421`, a blow with a weapon:

- If the target's least material is above the weapon's and the attacker is the player: the HUD's line that the weapon's material is ineffective (`hud_message_add(D_00170968)`, `qkey.c:368`; the string at `0x170968` in FALL.EXE).
- The to-hit roll is made only when the weapon's material is at least the target's least. Otherwise the blow falls through to the miss: the weapon's swing sound (`damage_miss_sound`; Ghost and Wraith are not in `monster_parry_ids`, so no parry clang). **No damage.**
- **Bare hands do hurt them.** The hand-to-hand path (`qkey.c:319..335`) never tests the material: `(hand to hand / 10 + 1)` to `(hand to hand / 5 + 1)`, plus the swing's damage. A quirk of the original.
- **Spells hurt them** whatever the material; the Wraith rolls its magic resistance.

## 7. Everything else tied to the haunting

- **The rumour** (`S0000977.QRC` 1005): added to `RUMOR.DAT` when the quest starts (`rumor_add_quest(current_quest, 1005, 0, 4)`, `quests.c:134`; the function in `func_0001D766.c`; the decomp's `docs/quest-machine.md` 3.6), a quest rumour (flag 4). The round's purge keeps a quest's rumour while its quest runs (`rumor_file_purge`, `faction.c:677..713`). "Any news" picks among the eligible rumours (`rumor_pick_news`, `faction.c:598`), and a flag-4 rumour with no faction is always eligible: `rumor_is_eligible` (`func_0001D54B.c`) never reads the speaker's faction. So **anyone may tell it, anywhere, for as long as the haunting lasts** [code; that the 30-day expiry is never checked before the purge is the decomp's `docs/world-economy-politics.md` 4].
- **No music, sky, weather or street change.** No code refers to the quest beyond the interpreter. The night's songs are the usual ones, the townspeople are off the streets by night as always, and the watch is as ever.
- **No text in play**: no op says a message. The haunting shows nothing but the creatures, the cry and the rumour.

## 8. How it ends [data, code]

- **Global state 0** is set by `S0000015` ("Lysandus' Revenge", started by `S0000022`): when Lord Woodborne (foe 0, a Knight, kind 145) is killed, or the letter is read and handed to Barenziah, Eadwyre or Helseth (391, 390, 393), or to Medora, Mynisera or Nulfaga (363, 366, 303). The full table is the decomp's `docs/town-events.md` 1.5.
- **The letter to anyone else** (Akorithi, Gortwog, the King of Worms, Aubk-i, Gothryd) ends `S0000015` without global 0. **The haunting then never ends**: nothing else sets it.
- **When global 0 is set**: `S0000015` plays `ANIM0013.VID`, the ghost's farewell. On its next pass `S0000977`'s op 8 ends the quest. `quest_end` (`tamriel.c:550`) removes every object with the quest's id from the world and the quest tree (`quest_remove_objects`, `qmisc.c:5`): **every Ghost and Wraith it placed, alive or a marker**. The cry stops with the quest. The rumour goes at the next purge (an ended quest's rumours are purged).

## 9. Bugs and quirks of the original

Named so the user can choose what to keep:

1. **Their own night**: 19:01 to 04:59, not the game's 18:00 to 06:00 (2.2).
2. **No cap**: copies pile up across a night, a Wraith every 21 minutes and a Ghost every 31 at 51 in 100, none removed at dawn (2.4, 4).
3. **The haunting's creatures cast no spells**: a quest copy leaves its spells behind (5.3).
4. **A despawned copy comes back fresh**: full health, by day, and **casting**, since it is re-made from its marker (4, 5.3).
5. **The cry is near-certain, not 1 in 4**: op 84 rolls each frame of each fifth minute (2.5).
6. **Bare hands ignore the silver rule** (6.1).
7. **A spell the player knows is never cast at them** (5.3).
8. **A rest in the streets at night is cut short** by the next spawn, with TEXT.RSC 354 (2.4).
9. **The wrong court keeps the ghost forever** (8).
10. **The "spectral" flag does nothing**: they open unlocked doors like any door-opener, and never pass through walls (5.1).
11. **Daggerfall Unity's Wraith has 30 to 90 hit points**; FALL.EXE rolls 20 to 90 (5.1).
12. **The resource gathers empty spellbooks**, one a success (4).
13. **The trail fallback almost never works**: it tests world coordinates as if they were the town's (3).
14. **Op 9 spends its count when the chance passes**, even when no place is found; harmless here, where the count is -1 (2.4).

## 10. What GFALL does today, beside this

Read from GFALL's code at `18002a3` (2026-12-01: the SUPER game implementer's `d722e99`, "The ghost of Daggerfall comes", which landed while this note was written, and `18002a3`, built from a draft of it), for the rebuild to start from. "To check" is what I did not trace. `docs/game-later.md` (Quest op 84) is GAME's own list of what differs.

| | FALL.EXE | GFALL at 18002a3 |
|---|---|---|
| Op 9 | 2.4: the interval since the last try, set before the roll; fails on `rand() % 100 > 50`; the count spent when the chance passes, placed or not; -1 never runs out; no live check, no cap | the same roll (`QOP_SPAWN_REPEAT`, `play/quests/machine.c:305`); the count is spent only when a copy is on its way, and one success's copies are held to `QUEST_FOES_AT_ONCE` (neither matters to `S0000977`: count -1, foes of count 1) |
| Where a copy appears | 512..1024 units, any bearing, a townsperson's spot, out of sight: more than about 70 degrees off the player's facing or behind a building; the trail fallback all but never works (3) | **512..1024, unseen in a town, on its clear ground** (`ENC_QUEST_INNER`, `ENC_QUEST_OUTER`, `play/combat/encounter.h`; `wild_walkable` since 2026-12-05, before which a copy could stand shut inside a building), an encounter of the streamed world carrying the quest's key, its pictures read a part a frame. "Unseen" is the engine's `SPAWN_UNSEEN`, not the 70-degree cone and the town map's line: to compare |
| At dawn | nothing (4) | nothing: op 9 only stops (the same) |
| Out of range | a marker past 4096, back **fresh** within 4096, at any hour; kept in the save (4) | gone at 3072 (`ENC_OUTDOOR_RETIRE`) or when the place is left; **kept in the save** since 2026-12-02 (a row each, made again where it stood after the load: `docs/game.md`, What a load puts back); an op 9 copy is not made again (`docs/game-later.md`) |
| Least material | silver for both; a lesser weapon never lands, with the HUD's line; bare hands do (6.1) | **the same** (`resolve_player`, `play/combat/blows.c`: a weapon under the foe's `min_metal` misses with FALL.EXE's line, `TEXT_WEAPON_INEFFECTIVE`; bare hands skip the test) |
| Sees the invisible | always, by kind (5.2) | **the same**: `creature_ignores_illusion` (`play/magic/magic.c:265`) |
| Translucent | by kind (5.1) | **not built**: the engine's entities have no translucent flag (`ENT_*`, `src/engine/scene/entity.h`); GAME's question for ENGINE waits on the user (`docs/gaps-to-fix.md` 4) |
| Opens unlocked doors | by its table flag (5.1) | to check |
| Spells | none on a quest copy; a copy back from its marker casts (5.3) | to check |
| The cry | rolled each frame of each fifth minute: near-certain (2.5) | **rolled once a fifth minute**, 25 in 100, heard only when the minute passed in real time, not in a rest (`QOP_OP_84`, `play/quests/machine.c`). The original's near-certainty (9.5) is not kept |
| The rumour | 1005, told while the quest runs (7) | `QUEST_TEXT_STARTED` 1005 (`play/quests/internal.h`), told as news (`play/quests/quest.h`) |
| A rest at night in the streets | cut short by the next copy, TEXT.RSC 354 (2.4) | **the same** since `18002a3` (`encounter_rest_watch`, `play/combat/encounter.c`; `play/character/rest.c`) |

## 11. Sources

- ARENA2: `S0000977.QBN` and `.QRC`, `S0000015.QBN`, `MONSTER.BSA` (`ENEMY018.CFG`, `ENEMY023.CFG`), `SPELLS.STD`, `DAGGER.SND`, `FALL.EXE` (`monster_table` 0x18487A, `undead_daedra_ids` 0x187FB8, `monster_spells_ghost` 0x187919, `monster_spells_wraith` 0x187921, `monster_corpse_textures` 0x17A16E, `monster_parry_ids` 0x17A240, the string at 0x170968).
- The decomp's C: `src/lifted/qcom.c` (ops 7, 31, 52, 53, 84), `src/hand/func_000295BE.c` (op 9), `src/lifted/automap.c` (op 43), `src/lifted/qinit.c` (`qaction_place_foe`, `quest_place_object`), `src/hand/run_00077B9E.c` and `src/lifted/click.c` (`spawn_find_point`, `spawn_point_town`), `src/lifted/career.c`, `src/lifted/mplace.c`, `src/lifted/support.c` (the marker), `src/hand/func_00078566.c` (`monster_init`), `src/lifted/moninit.c` (health, spells), `src/lifted/monster.c`, `src/hand/func_000631DD.c` (sight), `src/lifted/equip.c` (the AI's blows and casts), `src/lifted/qkey.c` (the blow), `src/lifted/colstuff.c` (doors), `src/lifted/spfx.c`, `src/hand/func_0007193D.c` (the rest), `src/lifted/quests.c`, `src/lifted/faction.c` and `src/hand/func_0001D54B.c` (the rumour).
- The decomp's docs: `town-events.md` 1, `quest-machine.md` (2.6, 2.7, 2.9, 3.6, 4, 7.24, 7.25), `world-economy-politics.md` 4, `sound-and-music.md` 6.1, `state.md`.
- Daggerfall Unity: `LootTables.cs` (table I), `EnemyBasics.cs` (the Wraith's health), `SoundClips.cs` (clip 386's name).
