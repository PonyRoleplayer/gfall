#ifndef GFALL_ENCOUNTER_H
#define GFALL_ENCOUNTER_H

/* Original dungeon rest encounters. Live actors are kept entities of the engine's pool (docs/entities.md, Kept): the rolled six choices are saved here, the creatures themselves
 * (what they are, where they stand, health and AI) in their keyed Keep rows. See docs/game.md. */
#include "game/dagger/tables/settings.h"
#include "engine/scene/spawn.h"
#include "engine/scene/entity.h"
#include "engine/gfx/camera.h"
#include "game/dagger/formats/dungeon.h"
#define ENCOUNTERS 8
/*
 * encounter_pick_monster (mplace.c): the level band of a pick: ENC_BAND_NEAR_CHANCE percent level +- ENC_BAND_NEAR, ENC_BAND_LOW_CHANCE percent up to level + ENC_BAND_LOW_HIGH, else up to the
 * top of the table when the level is over ENC_BAND_WIDE_LEVEL (level + ENC_BAND_WIDE_LOW_HIGH if not); a low under 0 gives 0..ENC_TABLE_FLOOR_HIGH, a high over ENC_TABLE_LAST gives
 * ENC_TABLE_CEIL_LOW..ENC_TABLE_LAST. The land table has ENC_TABLE_SIZE entries, seeded by the place seed (the world seed, the place and the epoch: docs/gfall-place-state.md), and a rest takes
 * ENC_REST_CHOICES of them from ENC_REST_FIRST. A roll is made every ENC_ROLL_MINUTES minutes and succeeds 1 in 36 by day (the roll's top ENC_CHANCE_DAY) and 1 in 24 by night
 * (ENC_CHANCE_NIGHT). The wilderness table of a climate is its base plus ENC_TABLE_DAY by day and ENC_TABLE_NIGHT by night.
 */
#define ENC_BAND_NEAR_CHANCE GSI(ENC_BAND_NEAR_CHANCE)
#define ENC_BAND_LOW_CHANCE GSI(ENC_BAND_LOW_CHANCE)
#define ENC_BAND_NEAR GSI(ENC_BAND_NEAR)
#define ENC_BAND_LOW_HIGH 1
#define ENC_BAND_WIDE_LEVEL GSI(ENC_BAND_WIDE_LEVEL)
#define ENC_BAND_WIDE_LOW_HIGH 2
#define ENC_TABLE_LAST 19
#define ENC_TABLE_FLOOR_HIGH 5
#define ENC_TABLE_CEIL_LOW 14
#define ENC_TABLE_SIZE 256
#define ENC_REST_FIRST 1
#define ENC_REST_CHOICES 6
#define ENC_ROLL_MINUTES GSI(ENC_ROLL_MINUTES)
#define ENC_CHANCE_DAY GSI(ENC_CHANCE_DAY)
#define ENC_CHANCE_NIGHT GSI(ENC_CHANCE_NIGHT)
/* A crime wave's night in a settlement (docs/game-events.md 8.3, the region events): the roll ENC_CRIME_TIMES as likely as the night's, and its creature one of the three classes of thieves. */
#define ENC_CRIME_TIMES GSI(ENC_CRIME_TIMES)
#define ENC_CRIME_KINDS 3
/* The k-th of the crime wave's thieves (0..ENC_CRIME_KINDS - 1): the Thief, the Burglar, the Rogue. */
int encounter_crime_kind(int k);
/*
 * Graveyards by night (ours, docs/game-additions.md 41): under the switch (additions_on), at night out of doors on a graveyard's pixel that no
 * running quest names (quest_location_in_use), the roll is ENC_GRAVEYARD_TIMES as likely as the night's and draws from the crypt's table
 * (ENC_TABLE_GRAVEYARD, the dead of the crypt beneath), the undead alone (rerolled up to ENC_DAY_REROLLS times), put unseen among the stones as
 * a settlement's are (ENC_HIDDEN_INNER..ENC_HIDDEN_OUTER): inside the graveyard's blocks, where the site calls it a settlement, and on the rest
 * of its pixel alike. By day the graveyard is a quiet place, its roll what it was before (none inside its blocks, the wilderness's outside).
 */
#define ENC_GRAVEYARD_TIMES GSI(ENC_GRAVEYARD_TIMES)
#define ENC_TABLE_GRAVEYARD DUN_TYPE_CRYPT
/* The wilderness tables by climate (FALL.EXE's climate_categories): where each climate's three (day, night, and the base) begin. The swamp has no day or night table. */
#define ENC_TABLE_DESERT 20
#define ENC_TABLE_MOUNTAIN 23
#define ENC_TABLE_RAINFOREST 26
#define ENC_TABLE_SWAMP 3
#define ENC_TABLE_SUBTROPICAL 29
#define ENC_TABLE_WOODS 32
#define ENC_TABLE_HAUNTED 35
#define ENC_TABLE_DAY 1
#define ENC_TABLE_NIGHT 2
/* Ours: by day outdoors a ghost or a wraith is rerolled up to ENC_DAY_REROLLS times; a creature further than ENC_OUTDOOR_RETIRE is retired; where a creature is put (distances from the player,
 * and how far up to look for a floor): a quest foe on a marker, a summoned one (mplace.c: 96..300), a hidden one (384..768), and one ENC_AHEAD in front of the player (1024). */
#define ENC_DAY_REROLLS 32
/* The thing key of a creature an encounter makes: these two bits over its serial (24 bits). The second bit keeps it apart from a dropped pile's key (ground.h, GROUND_PILE_KEY); a
 * quest foe's has the third too (QUEST_FOE_KEY). It was the first bit alone until 2026-11-30: a creature made
 * before that, kept in a save, still has the old key, and ENCOUNTER_THING_IS knows both (the bit between is not looked at; a quest foe's third bit is). */
#define ENCOUNTER_THING 0xC0000000u
#define ENCOUNTER_THING_MASK 0xbf000000u
#define ENCOUNTER_THING_IS(thing) (((thing) & ENCOUNTER_THING_MASK) == 0x80000000u)
/* A creature made round the player (a rest's encounter, a summons) is looked for on the player's own level first: a floor within ENC_LEVEL_CLIMB of the feet, then within
 * ENC_SLOPE_CLIMB (a ramp, a stair). Only under the open sky away from a settlement is the full climb then tried (hills). The search takes the highest floor in its band, and with the
 * full climb at once that was the top of the ceiling over the player, or a roof: every rest encounter at the start of Privateer's Hold stood 256 or 384 over the player's feet. */
#define ENC_LEVEL_CLIMB GSI(ENC_LEVEL_CLIMB)
#define ENC_SLOPE_CLIMB GSI(ENC_SLOPE_CLIMB)
#define ENC_OUTDOOR_RETIRE GSI(ENC_OUTDOOR_RETIRE)
#define ENC_AT_OUTER GSI(ENC_AT_OUTER)
#define ENC_AT_CLIMB GSI(ENC_AT_CLIMB)
#define SUMMON_INNER GSI(SUMMON_INNER)
#define SUMMON_OUTER GSI(SUMMON_OUTER)
#define SUMMON_CLIMB GSI(SUMMON_CLIMB)
#define ENC_HIDDEN_INNER GSI(ENC_HIDDEN_INNER)
#define ENC_HIDDEN_OUTER GSI(ENC_HIDDEN_OUTER)
/* A quest's creature with no place of its own, put near the player in a town (quest_place_object, qinit.c 299: spawn_find_point(object, 512, 1024)). */
#define ENC_QUEST_INNER GSI(ENC_QUEST_INNER)
#define ENC_QUEST_OUTER GSI(ENC_QUEST_OUTER)
#define ENC_HIDDEN_CLIMB GSI(ENC_HIDDEN_CLIMB)
#define ENC_AHEAD GSI(ENC_AHEAD)
#define ENC_AHEAD_RING GSI(ENC_AHEAD_RING)
#define ENC_AHEAD_CLIMB GSI(ENC_AHEAD_CLIMB)
/*
 * The creatures under the open sky as a save keeps them (ours, 2026-12-02; FALL.EXE keeps a location's records in SAVETREE.DAT, its creatures among them). Such a creature is an
 * entity of the pool with no key and no keep row, and a save held none: one of the wilds or of a town's night that hunted the player was gone at the load, an ally an artifact
 * summoned and a soul let out of its gem too, and a quest's creature for good, since its quest had counted it made. encounter_capture writes a row for each one alive (a dungeon's
 * creatures are keep rows: there the table is empty). A load owes the rows to the open sky (encounter_restored); encounter_update makes each again where it stood, as it was, once
 * its floor is loaded, trying ENC_BACK_TRIES frames, after which a quest's creature is handed back to its quest (quest_foe_left) and another is let go. A corpse has no row: its
 * things already lie in a pile, which the objects keep. The street's own fighters (the watch, a class person turned on the player) are persons of the street, not these: their rows are the law's (law.h, StreetRoll). Not kept: the crowd.
 */
/* EncounterRoll.flags: the row holds a creature; it fights for the player; an artifact summoned it; the Wabbajack made it; it is at peace with the player; it was awake; it was a
 * quest's creature still waiting for its pictures (encounter_coming: no place and no health yet, it takes its place in the line again). */
#define ENC_BACK_USED 1
#define ENC_BACK_ALLY 2
#define ENC_BACK_SUMMONED 4
#define ENC_BACK_TRANSFORMED 8
#define ENC_BACK_PACIFIED 16
#define ENC_BACK_AWAKE 32
#define ENC_BACK_COMING 64
#define ENC_BACK_FLAGS 127
/* Ours: the frames a load's creature is tried for (some 20 seconds at 30 frames a second; the chunks round the player are loaded in a few). */
#define ENC_BACK_TRIES 600
/* Ours: the most health a saved row may claim (a save's reader refuses more; the strongest creature of the tables has some hundreds). */
#define ENC_BACK_HEALTH_MOST 100000
typedef struct EncounterRoll {
    /* key.thing: the quest's key of a quest's creature (QUEST_FOE_THING, dungeon_quest), 0 for any other. key.place: 0. */
    KeepKey key;
    int kind, archive;
    /* Its feet in the scene's frame at the save; a streamed world's origin may be another at the load and move after it (encounter_shift). */
    float x, y, z;
    int health, maximum;
    int flags;
    /* The ticks it had left before it gives up (dungeon_give_up; version 31), 0..FOE_GIVE_UP_MOST: an awake creature goes on with them after the load. */
    int give_up;
} EncounterRoll;
typedef struct EncounterState {
    df_u32 place, serial;
    int choices[6];
    EncounterRoll actor[ENCOUNTERS];
} EncounterState;
EncounterState *encounter_state(void);
/* Per-place resource preparation, before the card sees the Level. */
void encounter_prepare(df_u32 place, int dungeon_type);
int encounter_open(const Scene *scene, int (*art)(int kind, int archive, Entity *out, int *rate), int rest_encounters);
/* What EncounterOutdoors.art_parts answers: more of the kind's pictures to read, all of them in memory, or none to be had. */
enum { ENC_ART_LOADING, ENC_ART_READY, ENC_ART_FAILED };
typedef struct EncounterOutdoors {
    /* Climate at the camera, including ocean, and whether it is inside a settlement. */
    int (*site)(const Camera *camera, int *settlement);
    int (*art)(int kind, int archive, Entity *out, int *rate);
    void (*release_art)(const Entity *entity);
    /*
     * Optional, both or neither. A kind's pictures read a little a call, for an encounter that comes while the player walks (encounter_coming): called once a frame
     * until it answers ENC_ART_READY (art will then find every picture in memory, and reads nothing) or ENC_ART_FAILED. art_parts_end lets go of what it read, once
     * the creature is made or will not be. Without them a walking encounter is made at once, as a rest's always is.
     */
    int (*art_parts)(int kind, int archive);
    void (*art_parts_end)(void);
    /* Optional (graveyards by night, ours): 1 when the camera stands on a graveyard's pixel, its region and index; 0 elsewhere. */
    int (*graveyard)(const Camera *camera, int *region, int *index);
    /* Optional: whether a creature may be put at scene point x, z (SpawnSpot.allow; a town's walking cells, as FALL.EXE's spawn_point_town). 0: anywhere it fits. */
    int (*walkable)(float x, float z);
} EncounterOutdoors;
void encounter_open_outdoors(const Scene *scene, const EncounterOutdoors *world);
/* A session's start (state.c, session_fresh): the open sky's creatures of the game played before are let go at the place's close without a word to the quests, which by then are the
 * new game's (a quest's creature alive in the old street took one off the loaded quest's count of those made), and nothing is owed. */
void encounter_fresh(void);
/* A load (state.c, after session_fresh): the saved rows are owed to the open sky when it opens. */
void encounter_restored(void);
/* The streamed world's origin moved by dx, dz: the rows still owed move with it, as the pool's entities do. */
void encounter_shift(float dx, float dz);
/* How many saved rows are still to be made (a test's, and the console's). */
int encounter_owed(void);
/*
 * A creature made under the open sky by something other than an encounter (apps/gfall/world/summon.c: a soul let out, an artifact's ally, the Wabbajack's) joins the open sky's own:
 * saved with them, gone past ENC_OUTDOOR_RETIRE as they are. Its pictures stay its maker's (they are not released with it). 0 when there is no room: not kept, and the maker takes it
 * away again (summon.c), since one not among them would never go.
 */
int encounter_adopt(SpawnId id, int foe, int kind, int archive);
void encounter_update(const Scene *scene, const Camera *camera);
int encounter_outdoor_actor(const Entity *entity);
void encounter_close(void);
int encounter_try(const Camera *camera);
/* A creature of a kind placed in the dungeon by something other than the rest's chance (a quest's foe): it takes a free actor slot like a rest encounter, with this key thing, unseen 384 to 768 units
 * from the camera where there is floor. 0 when there is no room or no floor. */
/*
 * Ours: a kept creature that is to walk and has no floor under it (within ENC_FLOOR_DOWN under its feet) is put on the nearest floor over it, looked for ENC_RESCUE_REACH up in bands
 * of ENC_RESCUE_BAND, when it comes back with its place (adopt) or is made again from a kept row. One kept where nothing holds it up never wakes, since it sees nobody through the
 * floor, and a sleeper is not moved by gravity: it hung there out of reach for good (the VM's report of 2026-11-29: a quest's bear 367 units under a cemetery's floor). Flyers and
 * swimmers need no floor, and a corpse is left where it lies.
 */
#define ENC_FLOOR_UP GSF(ENC_FLOOR_UP)
#define ENC_FLOOR_DOWN GSF(ENC_FLOOR_DOWN)
#define ENC_RESCUE_BAND GSF(ENC_RESCUE_BAND)
#define ENC_RESCUE_REACH GSF(ENC_RESCUE_REACH)
/* Under the open sky (the streamed world) it is no kept creature but an encounter of the street or the wilds with the quest's key (dungeon_quest), ENC_QUEST_INNER to
 * ENC_QUEST_OUTER from the player and unseen in a town, ahead of the player in the wilds; 1 there also when it is on its way, its pictures being read (encounter_coming). */
int encounter_place(const Camera *camera, int kind, df_u32 thing);
/*
 * A quest's creature placed near the player ends a rest or a wait: qaction_place_foe with no place sets a flag (D_00196299, qinit.c 264) that the rest clears when it opens
 * (guilds.c 549) and reads at each step, closing with TEXT.RSC 354 (func_0007193D.c 77). The rest turns the watch on when it opens and off when it closes; encounter_rest_came
 * is 1 once encounter_place has placed one while it was on. Ours: the rest's hour passes whole before it is read, so no second one is placed in that hour. Without it a wait
 * of three hours in Daggerfall's streets at night ended with every spectre of those hours standing round the player at once.
 */
void encounter_rest_watch(int on);
int encounter_rest_came(void);
/* 1 while the watch is on. A load or a new game turns it off (state.c, session_fresh): left on by a rest the old game had open, it would refuse every creature after the first. */
int encounter_rest_watching(void);
/* The same on the floor near a point (a quest marker's), not unseen; 0 while the point has no floor loaded, to be tried again. */
int encounter_place_at(const Camera *camera, int kind, df_u32 thing, float x, float y, float z, float climb);
int encounter_summon(const Camera *camera, int kind, int team);
int encounter_release_soul(const Camera *camera, int kind);
void encounter_capture(void);
enum { ENCOUNTER_REST, ENCOUNTER_LOITER, ENCOUNTER_WALK };
/* Returns true only when an actor was successfully placed. A walking encounter out of doors may come a moment later instead (encounter_coming): 0 then. */
int encounter_minute(const Scene *scene, const Camera *camera, df_u32 minute, int activity);
/*
 * 1 while an encounter rolled as the player walked is waiting for its pictures (ours). Its kind's 30 pictures read in the frame of the roll were 0.9 ms on the host,
 * 50 to 90 ms of the 233 with the disk's wait on top, in the street at night: they are read a part a frame (EncounterOutdoors.art_parts, from encounter_update) and
 * the creature is let in when they are in memory, a second or two after its roll, where the player is by then. One at a time: a roll while one waits is lost. A quest's
 * creatures under the open sky (encounter_place) come the same way and wait in a line behind it, one read at a time.
 */
int encounter_coming(void);
int encounter_pick(int dungeon_type, int level);

#endif
