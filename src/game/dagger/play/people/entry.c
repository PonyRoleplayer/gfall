#include "game/dagger/play/people/entry.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/hours.h"
#include "game/dagger/play/people/guild.h"
#include "game/dagger/play/travel/doors.h"
#include "game/dagger/tables/doordefs.h"
#include "engine/core/mem.h"

/* See entry.h. */

#define TRIED_MOST ENTRY_MEMORY_MOST

/* lockpick_skill_tried is kept on the building's door record in the original; here by building, in the saved state (EntryMemory). A street door bashed open (flag 16) is kept for the visit to the town, as the original keeps it until the town reloads. */
static struct { df_u32 building, expires; int level, used; } g_grant[TRIED_MOST];

void entry_reset(void)
{
    int i;

    for (i = 0; i < TRIED_MOST; i++) { g_grant[i].used = 0; }
    mem_zero(entry_memory(), sizeof(EntryMemory));
}

void entry_grant(df_u32 building, int type, int level, df_u32 now)
{
    int i, slot = -1;
    df_u32 ends;

    /* Tavern restriction points above visitor level include entrances and beds. */
    if (type == BUILDING_TAVERN) { level = ACCESS_FULL; }
    ends = level == ACCESS_FULL || type >= BUILDING_HOUSE1 ? now + ACCESS_NO_END :
           type == BUILDING_TEMPLE ? now + (df_u32)(TEMPLE_GRANT_END_MINUTES - (int)(now % MINUTES_PER_DAY)) : now + (df_u32)building_minutes_to_close(type, now);
    for (i = 0; i < TRIED_MOST; i++) {
        if (g_grant[i].used && g_grant[i].building == building) { slot = i; break; }
        if (!g_grant[i].used && slot < 0) { slot = i; }
    }
    if (slot < 0) { return; }
    g_grant[slot].used = 1; g_grant[slot].building = building; g_grant[slot].level = level; g_grant[slot].expires = ends;
}

void entry_leave(df_u32 building)
{
    int i;

    for (i = 0; i < TRIED_MOST; i++) { if (g_grant[i].used && g_grant[i].building == building) { g_grant[i].used = 0; } }
}

int entry_access(df_u32 building, df_u32 now)
{
    int i;

    for (i = 0; i < TRIED_MOST; i++) {
        if (g_grant[i].used && g_grant[i].building == building && g_grant[i].expires > now) { return g_grant[i].level; }
    }
    return 0;
}

int entry_quest_lets_in(int type, int quest_open, int quest_expected)
{
    /* Op 81's mark lets any building in. Ours: a house that is a running quest's site too, the quest files' missing op 81 (entry.h, quest_building_expected); under the first house the hours answer. */
    return quest_open || (quest_expected && type >= BUILDING_HOUSE1);
}

int entry_inside_access(df_u32 building, int type, int faction, int quest_let_in, df_u32 now)
{
    if (type == BUILDING_ALWAYS_OPEN || building_minutes_to_close(type, now) > 0) { return ACCESS_FULL; }
    /* Ours: a building a quest let the player into is open to them while they are in it (entry.h, the access grant). */
    if (quest_let_in) { return ACCESS_FULL; }
    if (type == BUILDING_GUILD_HALL || type == BUILDING_TEMPLE) {
        int kind = guild_kind_of_faction(faction);

        if (kind >= 0 && guild_find_kind(kind)) { return ACCESS_FULL; }
    }
    return entry_access(building, now);
}

int entry_trespass(int restriction, int access, int was)
{
    if (restriction - access <= 0) { return 0; }
    return was ? CRIME_BREAKING : CRIME_TRESPASS;
}

void entry_set_bashed(df_u32 building)
{
    if (!entry_bashed(building) && entry_memory()->bashed_count < TRIED_MOST) { entry_memory()->bashed[entry_memory()->bashed_count++] = building; }
}

int entry_bashed(df_u32 building)
{
    int i;

    for (i = 0; i < entry_memory()->bashed_count; i++) { if (entry_memory()->bashed[i] == building) { return 1; } }
    return 0;
}

static int was_tried(df_u32 building, int skill)
{
    int i;

    for (i = 0; i < entry_memory()->tried_count; i++) {
        if (entry_memory()->tried_building[i] == building && entry_memory()->tried_skill[i] == skill) {
            return 1;
        }
    }
    return 0;
}

static void note_tried(df_u32 building, int skill)
{
    int i;

    EntryMemory *memory = entry_memory();

    for (i = 0; i < memory->tried_count; i++) {
        if (memory->tried_building[i] == building) {
            memory->tried_skill[i] = skill;
            return;
        }
    }
    if (memory->tried_count < TRIED_MOST) {
        memory->tried_building[memory->tried_count] = building;
        memory->tried_skill[memory->tried_count++] = skill;
    }
}

int building_try_enter(const EntryBuilding *b, const EntryPlayer *p, df_u32 now, int witnessed, Entry *out)
{
    HoursPlayer hours;
    int lock, skill, chance;

    mem_zero(out, sizeof(*out));
    if (b->id && b->id == p->house) { out->allow = 1; return 1; }
    if (b->type == BUILDING_ALWAYS_OPEN) { out->allow = 1; return 1; }
    hours.brotherhood = p->brotherhood; hours.thieves = p->thieves; hours.fighters = p->fighters; hours.mages = p->mages;
    if (b->type < BUILDING_HOUSE1 && building_open(b->type, b->faction, b->id, now, p->daytime, &hours)) { out->allow = 1; return 1; }
    if (b->type < BUILDING_HOUSE1 && (b->flags & BUILDING_FLAG_OPEN)) { return 0; }
    if (b->flags & BUILDING_FLAG_OPEN) { out->allow = 1; return 1; }
    if (entry_quest_lets_in(b->type, b->quest_open, b->quest_expected)) { out->allow = 1; return 1; }
    if (p->lock_spell) {
        out->spent_spell = 1;
        out->allow = 1;
        return 1;
    }
    if (b->faction == FACTION_DARK_BROTHERHOOD && p->brotherhood >= 0) { out->allow = 1; return 1; }
    if (b->faction == FACTION_THIEVES_GUILD && p->thieves >= 0) { out->allow = 1; return 1; }
    if (b->type >= BUILDING_HOUSE1 && b->type <= BUILDING_HOUSE4 && p->daytime && (b->id & 65535u) % (unsigned)PERCENT < (unsigned)HOUSE_OPEN_CHANCE) {
        out->text = TEXT_HOUSE_OPEN;
        out->allow = 1;
        return 1;
    }
    lock = b->name_seed % DOOR_LOCK_SPREAD + DOOR_LOCK_MIN;
    if (p->steal) {
        /* lockpick_action_door */
        if (b->access >= ACCESS_OPEN) {
            out->allow = 1;
            return 1;
        }
        skill = character_state()->skill[SKILL_LOCKPICKING];
        if (was_tried(b->id, skill)) {
            return 0;
        }
        if (lock >= LOCK_IMPOSSIBLE) {
            out->line = lock_text(LOCK_FAILED);
            return 0;
        }
        skill_use(SKILL_LOCKPICKING);
        chance = skill - lock * LOCK_PER_LEVEL;
        chance = chance < CHANCE_MIN ? CHANCE_MIN : chance > CHANCE_MAX ? CHANCE_MAX : chance;
        if (random_range(0, PERCENT) <= chance) {
            out->line = lock_text(LOCK_OPEN);
            out->picked = 1;
            guild_count_crime(GUILD_COUNT_THIEF, 1, now);
            if (witnessed || random_range(1, PICK_SEEN_ROLL) < PICK_SEEN_BASE - character_state()->skill[SKILL_STEALTH]) {
                out->crime = 1;
            }
            out->allow = 1;
            return 1;
        }
        note_tried(b->id, skill);
        out->line = lock_text(LOCK_FAILED);
        return 0;
    }
    /* lock_show_difficulty */
    out->line = lock_hint(character_state()->skill[SKILL_LOCKPICKING], lock);
    return 0;
}
