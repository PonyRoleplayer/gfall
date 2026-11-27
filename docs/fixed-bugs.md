# Fixed bugs

Bugs found while building the game and fixed rather than kept, whether they were FALL.EXE's or ours. Each line says what was wrong, what we do now, and where it is tested. Behaviour the original has on purpose (quirks we keep) is in `game-later.md`, "Original behaviour kept on purpose". Add to this list whenever a bug is fixed.

## FALL.EXE's, not kept
| what the original does | what we do | tested in |
| --- | --- | --- |
| Quest op 29 (ask yes or no) has its question's QRC id in operand 3, but the old reading took it from the message field, so no real quest's question was asked | `QOP_ASK_MESSAGE_ARG` | `check_quest.c` cure quests |
| Disease and poison are refused when the resist roll gives 100, which means "not resisted": an immune target is always infected and a fragile one never | taken on `RESIST_FULL` | `check_magic.c`, items doc 4.4 |
| Mehrunes' Razor kills when its resist roll is not 100: the immune always die | kills on `RESIST_FULL` | enchant.c |
| Wabbajack wears by the change in most health: a loss adds condition | the size of the change | `check_magicitem.c` |
| `faction_shared_relations` returns a stale scratch word, so every alliance and enmity roll used a wrong number | the count of what two factions share | `check_standing.c` |
| `faction_tree_relation`'s 3 can never be returned (it searches a faction's own subtree for itself) | 3 is "under it" | politics.c |
| A battle can draw `rand(1, 0)` and take a power under 0 | at least 1, held to the floor 1 | politics.c |
| `region_flag_set(18)` overwrites the temple that out-powered the noble with a random god | the temple stays | politics.c |
| Region 17's "temple" is a Daedra prince | no temple there | politicsdata.h |
| The neighbours' zero padding counts as region 0, so short rows border it | a 0 counts only when region 0 lists the region | `check_standing.c` |
| War, famine and the rest read `regions[]` for factions with no region (past the array) | only nobles have a region's flags | politics.c |
| War "beginning to ongoing" sets the flags directly, with no group, so the Merchants miss those regions | the group is set | politics.c |
| News is told for 266 days: `expires` is checked only at the purge | news ends at its time | politics.c |
| The Seneschal's house keeps the previous owner's price, so its sale offers 85 % of a stale one | its list price | `check_bank.c` |
| A sold house's and ship's contents stay in the store, against texts 298 and 299 | the chests are emptied | bank.c |
| Open in use mode: the level term, clamp and lock-20 limit belong to picking only | bare roll in use mode, the rest in Steal mode (ours had them in both) | doors.c |
| A street door forced and unseen is crime 0, which the court ignores: the player is left at 1 health with the guards about | crime 1 | hooks.c |
| `entry_reset` (a town's bashed and tried flags) had no caller: flags outlived the town | cleared on entering a building of another town | `check_entry.c` |
| Hurting a castle's sleeper wakes only that one (the original's `monster_wake_all` wakes all) | all | dungeon.c |
| The mastered-skill notice (4020) is unreachable code | not built | game-later.md |
| Item flag 2048 read as "enchanted" (ours): it is the artifact flag | 1012 and 1014 for artifacts only | `check_magicitem.c` |
| The Skull of Corruption takes the first creature of the list, any team | the nearest living hostile one | enchant.c |
| An Identify price in gold for the spell; the original charges the cast cost per item | the cast cost in magicka, up front and per item | services.c |
| The beast-form guard check ran in dungeons and inside buildings | only out of doors in a town | curse.c |
| No damage was possible after a court (`D_001962B2`): never cleared by anything but a melee swing | kept as the original (it is the rule, not a bug) | `check_law.c` |

## Ours
| what was wrong | the fix | tested in |
| --- | --- | --- |
| A box left open by an old game blocked the next quest's yes-or-no | `quest_reset` clears it | `check_quest.c` |
| Brisienna's letter (op 76) came in buildings, in sleep, with creatures about, and at 06:00 sharp | outdoors in a town by day, none alive, the world running | `check_quest.c` |
| A quest's Daedra prince could be offered with no animation; the summoning's texts named nobody (`%dae`, `%dat` said blank) | the scene and the words | `check_game.c`, `check_quest.c` |
| Rumour expansion left the words' macro pointer on a dead stack frame | `words_use(0)` after saying | politics.c |
| The "alerted rat" test passed only when a stealth roll woke the rat | the rat is alerted directly | `check_combat.c` |
| A foe's knockback never hurt on a wall and never ended at speed 5 | half the speed as damage, ended at 5 | combat.h |
| A creature swung with no Speed roll | the original's roll, once per frame of the original (assumed 20 a second) | dungeon.c |
| The watch had the player's level | the player's plus 3 to 6 | enemies.h |
| A wielded weapon's poison could not be put on by the player | a drug may be put on the weapon in hand (a later addition: FALL.EXE has no way) | `check_combat.c` |
| A building's key (its chests' place key) was its record number alone, so every building of a town in another block shared the chests of the building with the same record, and a house's chests could be another house's | one key from the town's place, block and record (`town_building_key`), the same number for the bank's house, the entry's building and the things' place | `check_world.c`, `check_bank.c` |
| The bank's house was a different number from the building's place key, so the player's own house was never recognised: its chests asked leave, its bed was not free, and a sold house's chests were never emptied | `bank_owns_place`, one key | `check_bank.c` |
| The ship's cabin was never the player's: its chests asked leave and a sold ship kept its contents | the cabin's keys come from the map (`bank_set_ship_places`), a sale empties them | `check_bank.c` |
| Two tables gave a creature's corpse picture and the CFG-derived one was used, wrong for kinds 29 and 39 | `enemy_corpse` takes FALL.EXE's `monster_corpse_textures` for classic kinds | `check_dagger.c` `check_corpses` |
| The surrender flag stayed set while any creature was left in the place | it clears when no creature is alive (`law_calm`) | `check_law.c` |
| The ship's arrival stood in the street, not on the deck | lands on editor marker 8 of the ship's block | `check_dagger.c` `check_ship_marker` |
| A spell missile fired a link meant for a click (trigger 6), and sound 108 was played as itself | the load rewrite of the original: trigger 6 becomes 2, sound 108 becomes 100 (`rdb_resolve_act`) | `check_dagger.c` |
| The archer's long bow was always iron | the ordinary material roll the original makes | the new-game suites run it; the roll itself is not asserted |
| The Identify spell charged its cast at the open, so casting and closing cost magicka, and said "The spell failed to reveal its powers." which the original never says | the cast nets zero; a press charges the fee and the item; the original's two literals (`TEXT_IDENTIFY_SHORT`, `TEXT_IDENTIFY_COUNT`) | `check_magic.c` (the effect's refund); the list is the app's |
| A drug used at player level 1 was deleted while its poison was refused before it was made | the drug stays in the pack ("Nothing happens; you keep it.") | `check_magic.c` |
| Reading a file past 2 GB failed on Windows (`SetFilePointer` given no high word takes the offset as signed), and the host would not open a file over 2 GB | the high words asked for and given: files to 4 GB - 1, FAT32's largest (`docs/files.md`) | `check_engine.c` `check_fs_writes`, a 2.5 GB sparse file (host) |
| Every lamp inside a building reached 480 units at full strength, ignoring the light its flat's file gives: a hall of lamps was one even wash, no lamp a source | each lamp's own intensity and radius (FALL.EXE's interior rule), its colour from its picture, a default light where the file gives none (as in Daggerfall Unity, where every lamp lights) (`docs/lighting.md`, A building's inside) | `check_dagger.c` `check_lamp_colours` (the Knights of the Dragon's hall) |
| A black slit full height beside the hold's first stair: model 61218's treads and risers stop 2 units short of its own side walls, and 827 models have faces like them | a face that stops 0.25 to 3 units short of a face of its model it meets square closes onto it at load (`slit_find`, `docs/culling.md`, Slits): 11,597 faces | `check_dagger.c` `check_stair_slits` |
| The hold's 69-degree cave slope could not be walked up: a floor was a face of up to 45 degrees, and a steeper slope the upper body met was slid back off | a floor up to FALL.EXE's 74 degrees (its player's middle probe sphere, 41 up radius 11, meets a plane through the feet at a normal of 11/41), and a slope that holds the upper body up is walked (`docs/collision.md`, Slopes) | `check_engine.c` `check_body_slopes`; `check_dagger.c` `check_hold_slope` |
| After that, every lamp inside a building looked dull and the Knights' turquoise lamp a murky grey: a lamp's strength was its intensity over FALL.EXE's 32, and the city's lamps are 8 to 20 | the typical lamp (14, the city's mean) drawn at full strength, a dimmer one less (`docs/lighting.md`, A building's inside) | `check_dagger.c` `check_lamp_colours`: the turquoise lamp at full |
| Then the Knights' turquoise lamp cast a nearly white pool (aef3ff) and flames came out paler than the torch: a lamp's colour was the plain mean of its picture's brightest texels, glass and flame with their white highlights | the mean pushed from its own grey by `LAMP_SATURATION` (1.8): the turquoise lamp 7bebff, flames orange (`docs/lighting.md`, A building's inside) | `check_dagger.c` `check_lamp_colours`: blue and green at 1.8 times red for the turquoise lamp, blue under 0.65 of red for the brazier and the torch |
| Flats leaned with a pitched view about their centre: looking down, the top went into the wall behind and the feet rose off the floor | upright, facing the camera's yaw only, as Daggerfall's; the lean behind `flatlean` (`docs/sprites.md`, Upright) | `check_engine.c` `check_flat_anchor` |
| `fs_finish` closed a file unchecked, so a save that Windows 98 found would not fit only at the flush or the close was taken as written | `fs_finish` flushes and closes, both checked, and answers 0; `fs_last_error` says why (`docs/files.md`) | `check_engine.c` `check_fs_writes` |
| A save that failed on a full disk said only "Cannot write GFALL save", and a flush or close that failed on Win98 was not noticed | the free space is checked first, `fs_finish` is checked, and the message says the disk is full | `check_state.c` `check_full_disk` |
| A pile's contents came from the stream the frame loop spends, so save, open, reload, open could be repeated until a good item came up (FALL.EXE rolls unseeded on first click and has the same exploit) | a pile is rolled from its own seed (`world_seed`, place, epoch, thing), so every opening of it is the same pile | `check_state.c` `check_place_seeds` |
| Knockback weights for creature kinds 40..42 were pointers read past FALL.EXE's table (18164, 23, 18183), and a class creature weighed 80 | real weights (400, 600, 400) and 350 for class creatures and the watch | `check_combat.c` |
| The court's truce only stopped the player's damage, and any swing near nothing ended it | it stops every source's damage to creatures too, and ends with the first melee swing near an enemy, which is a dud | `check_combat.c` |
| The inventory's paper doll drew the race's body twice, the unclothed picture and then the clothed one over it | the body is drawn once (the first picture), then the head and what is worn, in Daggerfall's layer order | `apps/gfall/screen/possessions.c` `paint_doll` (the picture is the target's; checked on the VM) |
| The movie player held its clock to the sound and a movie stopped for good: the logo stayed on its last frame, the opening slowed and crackled, a third stopped after a second (sound is 8 % shorter than the frames, and nothing was decoded ahead, so nothing was pushed once the clock waited) | the wall clock leads, set forward only to the sound; frames are decoded ahead into a ring so the sound is ahead; the movie ends when its frames are shown and its sound has drained | `check_game.c` `movie_sound_run` |
| A character made again in one run kept its earlier gifts (kit_give appended): an archer had a stack of 24 arrows, a bow and clothes for each time (over 200 arrows) | `kit_give` starts from no gifts and no arrows | `check_ui.c` |
| Picking up arrows past the carried stack's 199 deleted the excess (FALL.EXE's inv_merge_arrows deletes the incoming stack whole) | the stack fills to 199 and the rest stay in the container they came from ("You cannot carry any more arrows.") | `check_ui.c` |
| The player's arrow was born at the eye and flew down the view at 2400 units a second: a speck behind the near plane that no one ever saw | it leaves from the bow (ahead, right, below the eye) at DFU's 1400 | `check_combat.c` |

- (2026-11-25, VM playtest) A quest's letter or message showed every variant of its TEXT.RSC/QRC record run together (a courier, a page, a stranger, all at once), too long for the letter to be read. One variant is chosen, stable for the character, quest and message (`quest_text`, `apps/gfall/quests/hooks.c`).
- (2026-11-25) Waiting (loiter) and opening the rest screen and closing it raised skills; only a night's sleep and a journey do now (`rest_close`: an hour slept, not loitering).
- (2026-11-25) A journey could be begun with creatures near; it is refused, as a rest is, within ENEMIES_NEAR (`journey_begin`).
- (2026-11-25) An archer froze for ever after its first shot: the bow scripts (ASCR, action 24) end on a loop that holds the standing picture, which the interpreter never took for the end. A backward jump to a "record 15" loop ends the action (`anim_tick`; tested for every shooting type). Shooting creatures also carry arrows, a stack in the pack that a corpse's pile gives (the original gives none; `foe_equipment`).
- (2026-11-25, undone 2026-11-27) The player's blow was made more open (PLAYER_MELEE_ARC 320 of 2048, 56 degrees) on a misreading of "the angle feels constrained": the player meant how far the view looks up and down. The blow's arc is the original's again (MELEE_ARC 200, 35 degrees) and the view looks up and down 80 degrees (PITCH_LIMIT 455) instead of the original's 45.

- (2026-11-25, VM playtest) A quest's letter used from the inventory showed nothing: the letter's words went through `possessions_message`, which refuses while another page (the pack) is up, and the use said it had worked. They are put in the page's notice now, drawn over any page (`inventory.c`), at the notice's size (the old 800-character buffer also cut Brisienna's 806-character letter). Tested with the real `_BRISIEN` letter (`check_world.c`).

- (2026-11-25) A long quest message or letter was cut off: the notice held 2048 characters, the quest's text buffers 2048 and the logbook's and the letter's reader 1024, and the longest quest record (S0000011.QRC 1010) is 5628 (ten are over 1023, two over 2047). `NOTICE_MAX` and `QUEST_DIALOG_CAP` are 6144; the notice pages 16 lines at a time as before (PgUp/PgDn). Tested against the longest record (`check_world.c`).

- (2026-11-26, VM playtest) The smith at his anvil, and every other animated person in a building (TEXTURE.176, 177, 181, 182: 12 frames, a record's sheet), stood on his first frame: the person was made an entity with only a standing picture and the sheet's rate and phase were left on the flat it came from. The standing pose now carries them (`world.c`, the person's branch of the flat loop); the entity's flat takes `rate` and `phase` as any flat does (`entity_flat`). Dungeon residents (`dunstream.c`) are still built without them.

- (2026-11-27, VM playtest) The status screen (I) never said "You are healthy." when there was nothing to list: the test compared the text's length against 26, one short of its header's (27). It compares against the header now (`magic_status`, TEXT 18), and a vampire, a werewolf or wereboar form and an infection not yet broken out are listed as ailments, so "healthy" is only said when no illness or curse is on the player.
- **The Load screen's art missing after a death (2026-11-27, ours).** Back at the title the HUD's pictures (bar, modes, bars, compass, overlay, options) stayed on the card's 384 KB of picture room, so the menus' 320 x 200 screen did not fit (`pictures: 320 x 200 is not on the card`) and the Load screen showed only its thumbnails. `seam_title` now frees them (`drop_hud_pictures`) and `gfall_screen_enter_world` sends them again from the data it kept (`kept_img`, no second read). VM checklist: die, Load game.
