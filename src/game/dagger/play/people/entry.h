#ifndef GFALL_ENTRY_H
#define GFALL_ENTRY_H

#include "game/dagger/tables/settings.h"
#include "engine/core/df.h"

/*
 * building_try_enter and the door's lock (maplogic.c, archive.c; inline there): a building of type BUILDING_ALWAYS_OPEN is always open, those under the first house open by the hours (with
 * BUILDING_FLAG_OPEN a shop is shut and a house open), a house by day lets in HOUSE_OPEN_CHANCE in 100 by its id (TEXT_HOUSE_OPEN), and a door's lock is DOOR_LOCK_MIN plus the sign's seed
 * mod DOOR_LOCK_SPREAD. An access level of ACCESS_OPEN opens it; a lock of LOCK_IMPOSSIBLE or more cannot be picked; a pick's chance is the skill less LOCK_PER_LEVEL a level of lock; it is seen
 * when a roll of 1..PICK_SEEN_ROLL is under PICK_SEEN_BASE less Stealth.
 */
/*
 * What the doors of the town the player is in remember (a save keeps it, schema 25): the Lockpicking skill each building's door was last tried at (a door is not tried again until the skill
 * rises: lockpick_skill_tried, kept on the door's record in the original) and the street doors bashed open (flag 16). entry_reset empties both on entering another town.
 */
#define ENTRY_MEMORY_MOST 32
typedef struct EntryMemory {
    df_u32 tried_building[ENTRY_MEMORY_MOST];
    int tried_skill[ENTRY_MEMORY_MOST];
    int tried_count;
    df_u32 bashed[ENTRY_MEMORY_MOST];
    int bashed_count;
} EntryMemory;
/* The bytes the save writes for it (schema 25): the two counts, then a building, a skill and a bashed door a row. */
#define ENTRY_WIRE_BYTES (4+4+ENTRY_MEMORY_MOST*12)
#define BUILDING_ALWAYS_OPEN 24
#define BUILDING_FLAG_OPEN 16
#define HOUSE_OPEN_CHANCE GSI(HOUSE_OPEN_CHANCE)
#define TEXT_HOUSE_OPEN 256
#define DOOR_LOCK_SPREAD GSI(DOOR_LOCK_SPREAD)
#define DOOR_LOCK_MIN GSI(DOOR_LOCK_MIN)
#define ACCESS_OPEN 10
#define LOCK_IMPOSSIBLE 20
#define LOCK_PER_LEVEL 5
#define PICK_SEEN_ROLL GSI(PICK_SEEN_ROLL)
#define PICK_SEEN_BASE 100

#include "engine/core/df.h"

/*
 * Entering a building from the street: building_try_enter (src/lifted/maplogic.c 335..367) and lockpick_action_door (src/lifted/archive.c 243..273). Part of
 * people and law, after the guilds. A building of a type under 17 is open by its hours (hours.c); otherwise the door is shut, and the way in is a spell that opens
 * locks, a guild's own door, a house by day (half of them, with record 256 said), or picking the lock in Steal mode. The lock's level is the building's name seed mod 10
 * plus 3; Lockpicking (skill 13) is used once, the chance is the skill less five a level (5..95, none at 20 or over), one try for each skill value; a door picked is a crime
 * of attempted breaking (1) if anyone saw or a roll of 1..300 is under 100 less Stealth, and is counted by the Thieves Guild (a crime of 5). Anything else shows how hard the lock is.
 */

typedef struct EntryBuilding {
    df_u32 id;
    int type, faction, name_seed;
    /* The building's flag 16 (its street door was bashed open: entry_bashed) and its access level (10 and over opens its door: only a quest's grant, op 17, reaches it). Neither is in
     * the blocks: every MAPPITEM building has them at 0, and the app fills them from the doors' memory and the quests' grants (apps/gfall/buildings/hooks.c). */
    int flags, access;
    /* A quest has marked the building open to it (op 81's place flag 64 or person flag 0x4000: quest_find_site_for_building). */
    int quest_open;
    /* Ours: a running quest expects the player in this building (quest_building_expected): a house lets them in at any hour, as op 81 would have; a shop keeps its hours. */
    int quest_expected;
} EntryBuilding;

typedef struct EntryPlayer {
    df_u32 house;
    /* The ranks of the Brotherhood's and the Thieves' memberships (-1 for none), and of the Fighters' and Mages' (their halls open to them from rank 6). */
    int brotherhood, thieves, fighters, mages;
    int daytime, steal;
    /* A spell that opens a lock was cast (conditions 0x40): its chance, and whether it is waiting. */
    int lock_spell, lock_chance;
} EntryPlayer;

typedef struct Entry {
    int allow;
    /* What to say: a TEXT.RSC record (256), or the lock's own line. */
    int text;
    const char *line;
    /* The pick's outcome: tried and worked, a crime to note (1) and the watch to call. */
    int picked, crime;
    /* The open-lock spell was spent. */
    int spent_spell;
} Entry;

/* 1 when the door lets the player in. The lock's try is remembered by building and Lockpicking value (not saved). */
int building_try_enter(const EntryBuilding *building, const EntryPlayer *player, df_u32 now, int witnessed, Entry *out);
void entry_reset(void);
/*
 * A building's street door bashed (weapon_melee_strike): a roll of 1..100 under BASH_OPEN_UNDER sets its flag 16 (open to the street: a house for good, a shop only
 * in its hours and no longer to be picked) and the player goes in; else, if 1..100 is over Stealth and no guard is about, a crime of none (0) and the watch comes (the court
 * ignores crime 0). Kept while the town stays loaded.
 */
#define BASH_OPEN_UNDER GSI(BASH_OPEN_UNDER)
/*
 * The access grant and trespass (building_enter and building_exit, maplogic.c 389..441; building_grant_access and building_access_level, run_0007E815.c; player_frame_update,
 * func_00010585.c 69..86). The player holds ACCESS_VISITOR until the building closes (a temple until 01:00 the next day), or until leaving a house that admitted them.
 * An owned house or a tavern grants ACCESS_FULL until the player leaves. Resting in a tavern still requires a room.
 * While a public building is open it permits unrestricted access. A guild member also has full access in their own hall or temple.
 * Each frame the nearest restriction point of the interior (rmb_restrictions) less the grant is the trespass: any over 0 is crime CRIME_TRESPASS the first frame and
 * CRIME_BREAKING after, and the watch is called. GFALL's tavern grant accommodates the higher restriction values at some entrances and beds.
 * Ours: a building a running quest let the player into (entry_quest_lets_in) grants ACCESS_FULL until they leave. FALL.EXE grants the visitor's 5 only until closing
 * (building_enter, maplogic.c 401: game_minutes + building_minutes_to_close, which is 0 for a shut shop), so a quest's shop entered at night by op 81's open door was
 * trespass from the first step, Breaking and Entering after, and the watch came for a player sent there.
 */
#define ACCESS_VISITOR 5
#define ACCESS_FULL 255
/* A grant with no end of its own (a house, a tavern, the owner's: building_grant_access with game_minutes + 10000000). */
#define ACCESS_NO_END 10000000u
/* A temple stays open for the visitor until 01:00 next day: 25 hours less the minute of the day. */
#define TEMPLE_GRANT_END_MINUTES (25*60)
void entry_grant(df_u32 building, int type, int level, df_u32 now);
void entry_leave(df_u32 building);
int entry_access(df_u32 building, df_u32 now);
/* 1 when a running quest lets the player through the building's door at any hour: op 81's mark (quest_open), or, ours, a house that is a quest's site (quest_expected). */
int entry_quest_lets_in(int type, int quest_open, int quest_expected);
/* quest_let_in: entry_quest_lets_in when the player came in. */
int entry_inside_access(df_u32 building, int type, int faction, int quest_let_in, df_u32 now);
/* The trespass of standing where the restriction is: 0 for none, else the crime to note; was is whether the last frame was one. */
int entry_trespass(int restriction, int access, int was);
void entry_set_bashed(df_u32 building);
int entry_bashed(df_u32 building);

#endif
