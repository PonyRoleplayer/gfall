#include "internal.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/places/dunstream.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/guild.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/people/law.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

static struct { int set, who, faction; char name[40], town[33]; } g_questor;

/* ---- Place selection and binding ---- */

/* The kinds of location: towns 0..2, the dungeons 4, 7, 10, 12 and 13. */
static int is_town(int type) { return type >= 0 && type <= 2; }
/* The candidates of a place of the region (bind_place), in the map's order. */
#define QUEST_CANDIDATES_MOST 4096
static int g_candidate[QUEST_CANDIDATES_MOST];

/* The dungeon kinds of the region a place is being bound in, by location index (QuestWorld.dungeon_kinds), and how many are known. A location's index is its outside's, which is not its
 * dungeon record's: until 2026-11-29 the kind was read from the dungeon record of that index, another dungeon's or none, so a place asking for a kind of dungeon got any. */
static unsigned char g_kind[QUEST_CANDIDATES_MOST];
/* The towns' services beside them (internal.h, QUEST_SERVICE_BITS). */
static df_u32 g_service[QUEST_CANDIDATES_MOST];
static int g_kinds;

static int dungeon_kind(const LocationInfo *lo)
{
    return lo->index >= 0 && lo->index < g_kinds && lo->index < QUEST_CANDIDATES_MOST ? (int)g_kind[lo->index] : DUN_TYPE_NONE;
}

int quest_location_is_dungeon(int type) { return type == WORLDMAP_DUNGEON_LABYRINTH || type == WORLDMAP_DUNGEON_KEEP || type == WORLDMAP_DUNGEON_RUIN || type == WORLDMAP_GRAVEYARD || type == WORLDMAP_COVEN; }

static int location_used(int slot, int place, int region, int index)
{
    int k, i;

    for (k = 0; k < QUESTS; k++) {
        if (!quest_runtime.slots[k].used) { continue; }
        for (i = 0; i < QBN_PLACES; i++) { if (!(k == slot && i == place) && quest_runtime.slots[k].place[i].bound && quest_runtime.slots[k].place[i].region == region && quest_runtime.slots[k].place[i].index == index) { return 1; } }
    }
    return 0;
}

/*
 * Whether a building is already a quest's site: the building of a bound place, or the home of a bound person, of any running quest (quest_object_in_use: the location and the door,
 * against every bound place and person of every quest, the earlier resources of the one being started among them). The app's two pickers leave such a building out before they draw
 * (Daggerfall Unity's way, Place.cs; FALL.EXE draws first and, on a site in use, falls to the current town or binds a dead place: quest-places-and-start.md 7.11..7.13).
 */
int quest_site_in_use(int region, int index, int block, int record)
{
    int k, i;

    for (k = 0; k < QUESTS; k++) {
        const QuestState *q = &quest_runtime.slots[k];

        if (!q->used) { continue; }
        for (i = 0; i < QBN_PLACES; i++) {
            if (q->place[i].bound && q->place[i].block >= 0 && q->place[i].region == region && q->place[i].index == index && q->place[i].block == block && q->place[i].record == record) { return 1; }
        }
        for (i = 0; i < QBN_PERSONS; i++) {
            if (q->person[i].bound && q->person[i].homed && q->person[i].home_region == region && q->person[i].home_index == index && q->person[i].home_block == block && q->person[i].home_record == record) { return 1; }
        }
    }
    return 0;
}

static void place_from(QuestPlace *place, int ordinal, const LocationInfo *lo)
{
    place->block = -1; place->record = -1;
    place->bound = 1; place->ordinal = ordinal; place->region = lo->region; place->index = lo->index; place->type = lo->type;
    place->px = lo->px; place->py = lo->py;
    log_format(place->name, sizeof(place->name), "%s", lo->name);
}

static int bind_building(QuestState *q, int i, unsigned seed)
{
    QuestPlace *place = &q->place[i];
    const QbnPlace *pl = &q->qbn.place[i];
    return !quest_world->pick_building ||
        quest_world->pick_building(place->region, place->index, pl->p2, pl->p3, seed, &place->block, &place->record);
}

/* Earlier saves of a local building quest kept the town but omitted the building. */
void quest_repair_places(QuestState *q)
{
    int i;

    if (!quest_world || !quest_world->pick_building) { return; }
    for (i = 0; i < q->qbn.n_place; i++) {
        if (q->place[i].bound && q->place[i].block < 0 && q->qbn.place[i].scope == 1 && q->qbn.place[i].p1 == 0) {
            bind_building(q, i, seed_mix((unsigned)q->qbn.id, (unsigned)i));
        }
    }
}

/* quest_init_place for a place that is a location: a fixed one (scope 0) waits for the steps that read the world's records; scope 1 or below is where the player is; scope 2 and up a location
 * of the kind (p1: 0 a town, 1 a dungeon) in the player's region, other than the one they are in. A dungeon another quest uses is drawn again and a town with no free building of the kind too, up to QUEST_PLACE_PASSES times (the original's 100 empty passes); then the quest fails at its start. */
static int bind_place(int slot, int i)
{
    QuestState *q;
    const QbnPlace *pl;
    LocationInfo lo;
    int region, here, px, py, count, n, tries, k, ordinal;

    q = &quest_runtime.slots[slot]; pl = &q->qbn.place[i];
    if (!quest_world || !quest_world->count || !quest_world->location || !quest_world->here) { return 1; }
    if (pl->scope == 0) {
        /* A fixed place: (p1 << 16) | p2, the location's number and the low word of an object in it. Low word 2 names no object in the original (7.1: its tutorial step could never run); it is read as 1,
         * the location itself, as Daggerfall Unity does. The place has the location's bounds and no point of its own. */
        if (!quest_world->find_number || !quest_world->find_number(pl->p1, &region, &here)) { return 1; }
        for (k = 0; k < quest_world->count(); k++) {
            if (quest_world->location(k, &lo) && lo.region == region && lo.index == here) { place_from(&q->place[i], k, &lo); q->place[i].marker = (pl->p2 & QBN_PLACE_P2_WORD) == 2 ? 1 : (pl->p2 & QBN_PLACE_P2_WORD); return 1; }
        }
        return 1;
    }
    quest_world->here(&region, &here, &px, &py);
    count = quest_world->count();
    if (pl->scope <= 1) {
        for (k = 0; k < count; k++) {
            if (quest_world->location(k, &lo) && lo.region == region && lo.index == here) {
                place_from(&q->place[i], k, &lo);
                return pl->p1 != 0 || bind_building(q, i, (unsigned)random_range(0, RAND_MAX_WATCOM));
            }
        }
        return 0;
    }
    /*
     * The candidates once, in the map's order: the locations of the region of the kind (a town, a dungeon), other than the one the player is in. A dungeon of a type (p2, the dungeon's kind) is
     * drawn from the dungeons of that type when the region has some (Daggerfall Unity's rule: FALL.EXE's `location_load_nth_dungeon_of_type` loads the n-th dungeon whatever its type, a bug not
     * kept); with none of the type any dungeon will do, as the original's fallback.
     */
    n = 0;
    for (k = 0; k < count && n < QUEST_CANDIDATES_MOST; k++) {
        if (!quest_world->location(k, &lo) || lo.region != region || lo.index == here) { continue; }
        if (pl->p1 == 1 ? !quest_location_is_dungeon(lo.type) : pl->p1 == 0 ? !is_town(lo.type) : 1) { continue; }
        g_candidate[n++] = k;
    }
    if (!n) { return 0; }
    if (pl->p1 == 1 && pl->p2 >= 0) {
        int typed;

        g_kinds = quest_world->region_table ? quest_world->region_table(region, g_kind, g_service, QUEST_CANDIDATES_MOST) : 0;
        for (typed = 0, k = 0; k < n; k++) { if (quest_world->location(g_candidate[k], &lo) && dungeon_kind(&lo) == pl->p2) { g_candidate[typed++] = g_candidate[k]; } }
        if (typed) { n = typed; }
    }
    /* A building of a type: the towns that have one, by the map's service bits, as the original draws them; the site is still checked after the draw (an empty pass draws again). With no
     * such town, or no bit for the type, every town of the region stays a candidate. */
    if (pl->p1 == 0 && pl->p2 >= 0 && pl->p2 < QUEST_SERVICE_TYPES) {
        static const df_u32 bit[QUEST_SERVICE_TYPES] = QUEST_SERVICE_BITS;
        int served;

        g_kinds = bit[pl->p2] && quest_world->region_table ? quest_world->region_table(region, g_kind, g_service, QUEST_CANDIDATES_MOST) : 0;
        for (served = 0, k = 0; k < n && g_kinds; k++) {
            if (quest_world->location(g_candidate[k], &lo) && lo.index >= 0 && lo.index < g_kinds && lo.index < QUEST_CANDIDATES_MOST && (g_service[lo.index] & bit[pl->p2])) { g_candidate[served++] = g_candidate[k]; }
        }
        if (served) { n = served; }
    }
    for (tries = 0; tries < QUEST_PLACE_PASSES; tries++) {
        ordinal = g_candidate[random_range(0, n - 1)];
        if (!quest_world->location(ordinal, &lo)) { return 0; }
        /* A dungeon another quest uses is drawn again. A town is not left out for that: there it is the building that may not be shared, and the picker leaves out the ones in use
         * (quest_site_in_use); a town with no free building of the kind is an empty pass, and another is drawn. */
        if (pl->p1 != 0 && location_used(slot, i, lo.region, lo.index)) { continue; }
        /* A dungeon with no quest site of the door kind is an empty pass, as in FALL.EXE (quests-math.md, the candidate filter): a cemetery has none. */
        if (pl->p1 != 0 && quest_world->dungeon_has_site && !quest_world->dungeon_has_site(lo.region, lo.index, pl->p3)) { continue; }
        place_from(&q->place[i], ordinal, &lo);
        if (pl->p1 != 0 || bind_building(q, i, (unsigned)random_range(0, RAND_MAX_WATCOM))) { return 1; }
    }
    return 0;
}

/* quest_init_resources, the places and the timers of this step: a place that cannot be bound ends the quest (TEXT.RSC 600). */
/* quest_init_item's gold (quests-math.md): index and group are the least and most; index -1 scales by level (the guild's rank + 1 when the player is of the faction, else half the level + 1,
 * at most 10), the faction's power and the region's prices. At least 1. */
static int roll_gold(const QuestState *q, const QbnItem *it)
{
    int gold, level, power, adj, region, here, px, py;

    if (it->index != -1) { gold = random_range(it->index, it->group); }
    else {
        Membership *m;

        m = q->qbn.faction ? guild_find_faction(q->qbn.faction) : 0;
        level = m ? m->rank + 1 : character_state()->level / 2 + 1;
        if (level > QUEST_GOLD_LEVEL_MOST) { level = QUEST_GOLD_LEVEL_MOST; }
        power = q->qbn.faction ? faction_power(q->qbn.faction) : QUEST_GOLD_POWER_PLAIN;
        region = 0;
        if (quest_world && quest_world->here) { quest_world->here(&region, &here, &px, &py); }
        adj = region_price(region) / 2 + QUEST_GOLD_PRICE_ADD;
        gold = ((power + QUEST_GOLD_POWER_ADD) * ((adj * random_range(level * QUEST_GOLD_LEVEL_LOW, level * QUEST_GOLD_LEVEL_HIGH)) / QUEST_GOLD_PRICE_DIV)) / PERCENT;
    }
    return gold < 1 ? 1 : gold;
}

/* A town of the player's region, other than the one they are in, picked by the seed: its region and index; 0 when the region has none. */
static int random_town(unsigned seed, int *region, int *index)
{
    LocationInfo lo;
    int r, here, px, py, k, n, pick;

    if (!quest_world || !quest_world->count || !quest_world->location || !quest_world->here) { return 0; }
    quest_world->here(&r, &here, &px, &py);
    n = 0;
    for (k = 0; k < quest_world->count(); k++) { if (quest_world->location(k, &lo) && lo.region == r && lo.index != here && is_town(lo.type)) { n++; } }
    if (!n) { return 0; }
    pick = (int)(seed % (unsigned)n);
    for (k = 0; k < quest_world->count(); k++) {
        if (quest_world->location(k, &lo) && lo.region == r && lo.index != here && is_town(lo.type) && pick-- == 0) { *region = lo.region; *index = lo.index; return 1; }
    }
    return 0;
}

/* The town the person is made in (3.1: low byte 0 here, 255 a toss between here and elsewhere, else elsewhere): here when it is a town. */
static int person_town(const QuestState *q, int i, unsigned seed, int *region, int *index)
{
    LocationInfo lo;
    int here_region, here, px, py, k, want_here;
    int low;

    low = q->qbn.person[i].flags & QBN_PERSON_TOWN;
    want_here = low == 0 || (low == QBN_PERSON_TOWN_EITHER && (seed & 1u));
    if (!quest_world || !quest_world->here) { return 0; }
    if (want_here) {
        quest_world->here(&here_region, &here, &px, &py);
        for (k = 0; quest_world->count && quest_world->location && k < quest_world->count(); k++) {
            if (quest_world->location(k, &lo) && lo.region == here_region && lo.index == here && is_town(lo.type)) { *region = here_region; *index = here; return 1; }
        }
    }
    return random_town(seed / 2u, region, index);
}

/* A faction of the type, picked by the seed (type 10: one of the knightly orders); 0 for none. */
static int random_faction_of_type(int type, unsigned seed)
{
    static const short orders[10] = { 368, 408, 409, 410, 411, 413, 414, 415, 416, 417 };
    int k, n, pick;

    if (type == 10) { return orders[seed % 10u]; }
    n = 0;
    for (k = 0; k < faction_total(); k++) { if (faction_def(k) && faction_def(k)->type == type) { n++; } }
    if (!n) { return 0; }
    pick = (int)(seed % (unsigned)n);
    for (k = 0; k < faction_total(); k++) { if (faction_def(k) && faction_def(k)->type == type && pick-- == 0) { return faction_def(k)->id; } }
    return 0;
}

/* quest_init_person (2.3) for the kinds that stand in a building: the site (a building of a town of the region: the original picks among a location's quest sites, markers and people; we pick among
 * its buildings and the engine stands the person on a marker or beside the first person), the faction, the sex and the name. Persons linked to another (-3, -4, -5, -7) wait for it, up to 21 passes.
 * A person whose site cannot be found stands nowhere (the original fails the whole quest: 7.6). */
static int bind_persons(int slot)
{
    QuestState *q;
    int pass, i, pending, progress;
    unsigned char done_flag[QBN_PERSONS];

    q = &quest_runtime.slots[slot];
    for (i = 0; i < QBN_PERSONS; i++) { done_flag[i] = 1; }
    for (i = 0; i < q->qbn.n_person; i++) { done_flag[i] = (q->qbn.person[i].kind == QBN_PERSON_KIND_QUESTOR || q->qbn.person[i].kind == QBN_PERSON_KIND_FACTION) ? 1 : 0; }
    for (pass = 0; pass < QUEST_PERSON_PASSES; pass++) {
        pending = 0; progress = 0;
        for (i = 0; i < q->qbn.n_person; i++) {
            const QbnPerson *pe;
            QuestPerson *p;
            int kind, faction, mode, value, link, tries, region = 0, index = 0, block = 0, record = 0, bfaction, found;
            unsigned seed;

            if (done_flag[i]) { continue; }
            pe = &q->qbn.person[i]; p = &q->person[i];
            kind = pe->kind; faction = pe->faction;
            seed = (unsigned)(q->qbn.id * QUEST_SEED_PER_QUEST + i * QUEST_SEED_PER_PERSON) + (unsigned)random_range(0, RAND_MAX_WATCOM);
            p->female = (pe->flags & QBN_PERSON_FEMALE) ? 1 : (pe->flags & QBN_PERSON_MALE) ? 0 : (int)(seed >> 3 & 1u);
            link = -1;
            if (kind == QBN_PERSON_KIND_LIKE_GENDER || kind == QBN_PERSON_KIND_LIKE_FACTION || kind == QBN_PERSON_KIND_ENEMY || kind == QBN_PERSON_KIND_ALLY) {
                if (kind == QBN_PERSON_KIND_ENEMY && faction == QBN_FACTION_DISLIKED) { kind = QBN_PERSON_KIND_ANYONE; }
                else {
                    link = faction;
                    if (link < 0 || link >= q->qbn.n_person || link == i) { kind = QBN_PERSON_KIND_ANYONE; link = -1; }
                    else if (!done_flag[link]) { pending++; continue; }
                }
            }
            if (link >= 0) {
                const QuestPerson *other = &q->person[link];
                const FactionDef *fd = other->faction ? faction_def(faction_index(other->faction)) : 0;

                if (kind == QBN_PERSON_KIND_LIKE_GENDER) { p->female = other->female; kind = QBN_PERSON_KIND_ANYONE; }
                else if (kind == QBN_PERSON_KIND_LIKE_FACTION) { faction = other->faction; kind = QBN_PERSON_KIND_OF_FACTION; }
                else {
                    int k, n, pick, list[3];

                    n = 0;
                    for (k = 0; fd && k < FACTION_LINKS; k++) { int id = kind == QBN_PERSON_KIND_ENEMY ? fd->enemy[k] : fd->ally[k]; if (id) { list[n++] = id; } }
                    faction = n ? list[(int)(seed % (unsigned)n)] : FACTION_MERCHANTS;
                    pick = 0; (void)pick;
                    kind = -1;
                }
            }
            if (kind == -2) { faction = random_faction_of_type(faction, seed); kind = -1; }
            /* The person's faction and their kind of site. */
            mode = -1; value = 0; bfaction = faction;
            if (kind == -1) {
                const FactionDef *fd = faction ? faction_def(faction_index(faction)) : 0;

                /* A named individual (a faction of type 4, no 0x100) is the person already standing in a town of their own: found by their faction as the town loads. */
                if (!(pe->flags & QBN_PERSON_FACTION_ONLY) && fd && fd->type == FACTION_INDIVIDUAL) { p->faction = faction; p->bound = 1; done_flag[i] = 1; progress++; }
                else if (pe->flags & QBN_PERSON_FACTION_ONLY) { mode = 1; }   /* any building: a person asked for anywhere takes any site (kind -1 accepts any marker) */
                else { mode = 2; value = faction; }
            } else if (kind == QBN_PERSON_KIND_ANYONE) { mode = 1; }
            else if (kind >= 0 && kind != QBN_PERSON_KIND_NEVER) { mode = 0; value = kind; }
            if (!done_flag[i]) {
                found = 0;
                if (mode >= 0 && quest_world && quest_world->pick_site) {
                    for (tries = 0; tries < QUEST_PERSON_TRIES && !found; tries++) {
                        if (!person_town(q, i, seed + (unsigned)tries * QUEST_SEED_PER_TRY, &region, &index)) { break; }
                        found = quest_world->pick_site(region, index, mode, value, seed + (unsigned)tries, &block, &record, &bfaction);
                        if (!found && mode != 1 && tries == QUEST_PERSON_TRIES - 1) { mode = 1; tries = 0; }
                    }
                }
                /* A person who should stand in a building and has no site anywhere fails the quest (the original does, by accident of its code, 7.6: its fallback to any building never ran; ours runs it above): the offer is not made and nothing is started. */
                if (mode >= 0 && quest_world && quest_world->pick_site && !found) { return 0; }
                p->bound = 1;
                p->faction = kind == -1 ? faction : (found && bfaction ? bfaction : faction);
                if (found) { p->homed = 1; p->home_region = region; p->home_index = index; p->home_block = block; p->home_record = record; p->takeover = (kind == QBN_PERSON_KIND_ANYONE || kind >= 0) && !(pe->flags & QBN_PERSON_FACTION_ONLY) ? 1 : 0; }
                done_flag[i] = 1; progress++;
            }
            p->who = (int)(QUEST_PERSON_WHO | (unsigned)(slot << QUEST_PERSON_WHO_SLOT) | (unsigned)i);
            if (quest_world && quest_world->person_name) { quest_world->person_name(p->who, p->faction, p->female, p->name, (int)sizeof(p->name)); }
        }
        if (!pending) { break; }
        if (!progress) {
            /* A link that never resolves: those persons stand nowhere. */
            for (i = 0; i < q->qbn.n_person; i++) {
                if (!done_flag[i]) { q->person[i].bound = 1; q->person[i].who = (int)(QUEST_PERSON_WHO | (unsigned)(slot << QUEST_PERSON_WHO_SLOT) | (unsigned)i); done_flag[i] = 1; }
            }
            break;
        }
    }
    return 1;
}

int quest_bind_resources(int slot)
{
    QuestState *q;
    int i;

    q = &quest_runtime.slots[slot];
    for (i = 0; i < q->qbn.n_timer; i++) { q->timer[i].flags = q->qbn.timer[i].flags & ~(QTIMER_EXPIRED | QTIMER_FILE_BIT_10); }
    for (i = 0; i < q->qbn.n_place; i++) {
        if (!bind_place(slot, i)) { log_print(LOG_WARN, "quest: %s cannot bind place %d (scope %d)", q->qbn.name, i, q->qbn.place[i].scope); return 0; }
    }
    /* quest_init_person (2.3), the kinds of this step: the questor, and a person that is only a faction. */
    for (i = 0; i < q->qbn.n_person; i++) {
        const QbnPerson *pe;

        pe = &q->qbn.person[i];
        q->qbn.person[i].flags &= QBN_PERSON_FLAGS_KEPT;
        if (pe->kind == QBN_PERSON_KIND_QUESTOR) {
            if (!g_questor.set || quest_person_busy(g_questor.who)) {
                log_print(LOG_WARN, "quest: %s has no questor for person %d (%s)", q->qbn.name, i, g_questor.set ? "busy" : "none set");
                return 0;
            }
            q->person[i].bound = 1; q->person[i].who = g_questor.who; q->person[i].faction = g_questor.faction;
            log_format(q->person[i].name, sizeof(q->person[i].name), "%s", g_questor.name);
            log_format(q->person[i].town, sizeof(q->person[i].town), "%s", g_questor.town);
        } else if (pe->kind == QBN_PERSON_KIND_FACTION) {
            q->person[i].bound = 1; q->person[i].who = 0; q->person[i].faction = pe->faction;
        }
    }
    if (!bind_persons(slot)) { log_print(LOG_WARN, "quest: %s cannot bind its persons", q->qbn.name); return 0; }
    for (i = 0; i < q->qbn.n_op; i++) { q->qbn.op[i].last_minutes = game_state()->minutes; }
    for (i = 0; i < q->qbn.n_item; i++) {
        if (q->qbn.item[i].flags & 2) { q->item[i].gold = 1; q->item[i].amount = roll_gold(q, &q->qbn.item[i]); }
        else { quest_make_item(q, i); }
        q->item[i].place = -1;
    }
    /* quest_init_foe: each foe takes the next number of the counter. */
    for (i = 0; i < q->qbn.n_foe; i++) { q->foe[i].number = quest_foe_counter++; q->foe[i].place = -1; }
    for (i = 0; i < q->qbn.n_timer; i++) { quest_timer_start(q, i); }
    return 1;
}

/* ---- Persons and talk ---- */

void quest_set_questor(int who, int faction, const char *name, const char *town)
{
    g_questor.set = 1; g_questor.who = who; g_questor.faction = faction;
    log_format(g_questor.name, sizeof(g_questor.name), "%s", name ? name : "");
    log_format(g_questor.town, sizeof(g_questor.town), "%s", town ? town : "");
}

int quest_person_busy(int who)
{
    int s, i;

    for (s = 0; s < QUESTS; s++) {
        if (!quest_runtime.slots[s].used) { continue; }
        for (i = 0; i < quest_runtime.slots[s].qbn.n_person; i++) { if (quest_runtime.slots[s].person[i].bound && quest_runtime.slots[s].qbn.person[i].kind == QBN_PERSON_KIND_QUESTOR && quest_runtime.slots[s].person[i].who == who) { return 1; } }
    }
    return 0;
}

int quest_people_in(int region, int index, int block, int record, QuestHere *out, int cap)
{
    int s, i, n;

    n = 0;
    for (s = 0; s < QUESTS; s++) {
        const QuestState *q;

        q = &quest_runtime.slots[s];
        if (!q->used) { continue; }
        for (i = 0; i < q->qbn.n_person && n < cap; i++) {
            const QuestPerson *p;

            p = &q->person[i];
            if (!p->bound || !p->homed || q->qbn.person[i].kind == QBN_PERSON_KIND_FACTION || q->qbn.person[i].kind == QBN_PERSON_KIND_QUESTOR || (q->qbn.person[i].flags & QBN_PERSON_OFF_STAGE) == QBN_PERSON_OFF_STAGE) { continue; }
            if (p->home_region != region || p->home_index != index || p->home_block != block || p->home_record != record || (block < 0 && block != -2)) { continue; }
            out[n].has_point = 0;
            if (block == -2 && p->at > 0) { out[n].has_point = quest_marker_point(q, p->at - 1, QUEST_MARKER_PERSON, QUEST_SEED_PERSON_MARKER + i, &out[n].x, &out[n].y, &out[n].z); }
            out[n].slot = s; out[n].person = i; out[n].female = p->female; out[n].faction = p->faction; out[n].takeover = p->takeover; out[n].seed = (unsigned)(q->qbn.id * QUEST_SEED_PER_QUEST + i * QUEST_SEED_PER_PERSON);
            n++;
        }
    }
    return n;
}

int quest_person_of_tag(int tag, int *who, int *faction, int *female, char *name, int cap)
{
    int s, i;

    if (tag < QUEST_PERSON_MARK) { return 0; }
    s = (tag - QUEST_PERSON_MARK) / QBN_PERSONS; i = (tag - QUEST_PERSON_MARK) % QBN_PERSONS;
    if (s < 0 || s >= QUESTS || !quest_runtime.slots[s].used || i >= quest_runtime.slots[s].qbn.n_person || !quest_runtime.slots[s].person[i].bound) { return 0; }
    *who = quest_runtime.slots[s].person[i].who; *faction = quest_runtime.slots[s].person[i].faction; *female = quest_runtime.slots[s].person[i].female;
    log_format(name, cap, "%s", quest_runtime.slots[s].person[i].name);
    return 1;
}


void quest_reset_questor(void)
{
    mem_zero(&g_questor, sizeof(g_questor));
}
