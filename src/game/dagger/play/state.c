#include "game/dagger/play/ui/msg.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/combat/dungeon.h"
#include "engine/scene/weather.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/market.h"
#include "game/dagger/play/noises.h"
#include "game/dagger/play/character/death.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/enemies.h"
#include "engine/core/mem.h"
#include "engine/core/log.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/magic/enchant.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/tables/combatdefs.h"
#include "engine/scene/clock.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/bank.h"
#include "game/dagger/play/people/lodging.h"

static GameState g_state;
static ObjectStore g_objects;
/* object_serial: bumped at every change to g_objects, the store's replacement included. */
static df_u32 g_object_serial;
WorldState *world_where(void) { return &g_state.world_state; }
static void (*g_observer)(const QuestEvent *event);
static const char *g_error = "";

/* What a save read holds until the world is rebuilt: three arrays in one heap of their own, freed together by state_stage_drop (the pieces a restore has consumed just stop pointing in). */
static MemHeap *g_stage_heap;
static Keep *g_stage_keep;
static int g_stage_keep_count;
static AutomapRow *g_stage_map;
static int g_stage_map_count;
static df_u8 *g_stage_quest;
/* A keep that a new game or a clear leaves to be emptied by the next restore. */
static int g_keep_reset;

void state_stage_drop(void)
{
    if (g_stage_heap) { mem_heap_delete(g_stage_heap); g_stage_heap = 0; }
    g_stage_keep = 0; g_stage_keep_count = 0; g_stage_map = 0; g_stage_map_count = 0; g_stage_quest = 0;
}

/* The heap goes when nothing in it is waiting to be taken. */
static void stage_release(void)
{
    if (!g_stage_keep && !g_stage_map && !g_stage_quest) { state_stage_drop(); }
}

/* count items of size bytes each, from the stage's heap (made on the first call after a drop); 0 when they do not fit (the sum is checked against 32 bits, not wrapped). */
static void *stage_alloc(df_u32 count, df_u32 size)
{
    MemHeap *before;
    void *p;

    if (count && size > 0xFFFFFFFFu / count) { return 0; }
    if (!g_stage_heap) { g_stage_heap = mem_heap_new(); }
    if (!g_stage_heap) { return 0; }
    before = mem_heap_use(g_stage_heap);
    p = mem_alloc(count * size + 1u);
    mem_heap_use(before);
    return p;
}

Keep *state_stage_keep(int count)
{
    if (count < 0) { return 0; }
    g_stage_keep = (Keep *)stage_alloc((df_u32)count, (df_u32)sizeof(Keep));
    g_stage_keep_count = g_stage_keep ? count : 0;
    return g_stage_keep;
}

AutomapRow *state_stage_map(int count)
{
    if (count < 0) { return 0; }
    g_stage_map = (AutomapRow *)stage_alloc((df_u32)count, (df_u32)sizeof(AutomapRow));
    g_stage_map_count = g_stage_map ? count : 0;
    return g_stage_map;
}

df_u8 *state_stage_quest(int len)
{
    if (len < 0) { return 0; }
    g_stage_quest = (df_u8 *)stage_alloc((df_u32)len, 1u);
    return g_stage_quest;
}

const AutomapRow *state_staged_map(int *count)
{
    *count = g_stage_map_count;
    return g_stage_map;
}

void state_stage_map_done(void) { g_stage_map = 0; g_stage_map_count = 0; stage_release(); }

MagicState *magic_state(void) { return &g_state.magic; }

void state_stealth_checked(void) { g_state.stealth_minute = g_state.minutes; }
ProgressState *progress_state(void) { return &g_state.progress; }
Survival *survival_state(void) { return &g_state.survival; }
EncounterState *encounter_state(void) { return &g_state.encounters; }
void state_clear_skill_uses(int skill)
{
    if (skill >= 0 && skill < SKILLS) { g_state.skill_uses[skill] = 0; }
}
void state_base_attribute(int attribute, int value)
{
    if (attribute >= 0 && attribute < ATTRS && value >= 0 && value <= 100) { g_state.base_attribute[attribute] = value; }
}

CharacterState *character_state(void)
{
    return &g_state.who;
}

const GameState *game_state(void)
{
    return &g_state;
}

StandingState *standing_state(void)
{
    return &g_state.standing;
}

BankState *bank_state(void)
{
    return &g_state.bank;
}

CustomSpell *custom_spell_edit(int slot)
{
    return slot >= 0 && slot < CUSTOM_SPELLS ? &g_state.custom_spell[slot] : 0;
}

ItemEnchant *item_enchant_edit(int slot)
{
    return slot >= 0 && slot < ENCHANTED_ITEMS ? &g_state.enchant[slot] : 0;
}

GuildsState *guilds_state(void)
{
    return &g_state.guilds;
}

PoliticsState *politics_state(void)
{
    return &g_state.politics;
}

EventsState *events_state(void)
{
    return &g_state.events;
}

CurseState *curse_state(void)
{
    return &g_state.curse;
}

/* The live class, which a curse changes (its immunities, its flags) and the cure puts back. */
ClassInfo *career_edit(void)
{
    return &g_state.career;
}

EntryMemory *entry_memory(void) { return &g_state.entry; }

LodgingState *lodging_state(void)
{
    return &g_state.lodging;
}

LawState *law_state(void)
{
    return &g_state.law;
}

void skill_add_uses(int skill, int n)
{
    long uses;

    if (skill < 0 || skill >= SKILLS) { return; }
    uses = (long)g_state.skill_uses[skill] + n;
    g_state.skill_uses[skill] = uses < 0 ? 0 : uses > SKILL_USES_MOST ? SKILL_USES_MOST : (df_u32)uses;
}

void skill_use(int skill)
{
    if (skill >= 0 && skill < SKILLS && g_state.skill_uses[skill] != 0xffffffffu) {
        g_state.skill_uses[skill]++;
    }
}

const char *state_error(void)
{
    return g_error;
}

void character_clear(void)
{
    mem_zero(&g_state.who, sizeof(g_state.who));
    g_state.who.reflexes = 2;
    g_state.who.level = 1;
    g_state.who.klass = -1;
    g_state.who.race = -1;
}

/*
 * A session begins: a new game (state_clear) or a load (state_restore). What a module holds in statics between frames and no save keeps is put back to its start here, in the one place both
 * pass through, so nothing of the game played before leaks into this one. Each line was a bug found on 2026-11-29 (docs/fixed-bugs.md): the law's summons and grace, an item's readied
 * spell, and the readied hand, which only a place loaded whole read again (a load into a street kept the hand of the game before).
 */
static void session_fresh(void)
{
    law_fresh();
    magic_fresh();
    weapon_reset();
    combat_reset();
    noises_reset();
    death_reset();
    /* A rest panel left open by the old game is not the new one's: the world would stand still behind it, and its watch for a creature come in the night (encounter_rest_watch) would
     * refuse every encounter and quest creature after the first. */
    rest_reset();
    encounter_rest_watch(0);
    /* The open sky's creatures of the game before are let go without a word to this game's quests, and none is owed (a load then owes its own: encounter_restored). */
    encounter_fresh();
    /* The debt collectors' clock starts again, so a load draws for it the same whatever was played before. */
    bank_fresh();
}

void state_clear(void)
{
    df_u32 seed;
    int flags, mouse;
    seed = g_state.random;
    flags = g_state.settings_flags;
    mouse = g_state.mouse_mode;
    mem_zero(&g_state, sizeof(g_state));
    object_store_clear(&g_objects);
    g_object_serial++;
    state_stage_drop();
    g_keep_reset = 1;
    g_state.version = STATE_VERSION;
    g_state.random = seed;
    g_state.settings_flags = flags;
    g_state.mouse_mode = mouse;
    g_state.next_low = OBJECT_ID_FIRST;
    g_state.region = g_state.location = -1;
    spells_sync_custom(&g_state);
    quest_reset();
    character_clear();
    session_fresh();
}

void random_seed(df_u32 seed)
{
    g_state.random = seed;
}

static df_u32 seed_fmix(df_u32 h)
{
    h ^= h >> 16; h *= SEED_FMIX_1; h ^= h >> 13; h *= SEED_FMIX_2; h ^= h >> 16;
    return h;
}

df_u32 seed_mix(df_u32 a, df_u32 b)
{
    return seed_fmix(seed_fmix(a + SEED_GOLDEN) ^ b);
}

df_u32 place_epoch(void) { return g_state.minutes / (MINUTES_PER_DAY * PLACE_EPOCH_DAYS); }

/* A dungeon's key has these top bits (PLACE_KEY_DUNGEON); only those places keep a row. */
#define PLACE_KEY_KIND_SHIFT 30
#define PLACE_KEY_KIND_DUNGEON 1u

static int place_is_dungeon(df_u32 place) { return (place >> PLACE_KEY_KIND_SHIFT) == PLACE_KEY_KIND_DUNGEON; }

static PlaceRow *place_find(df_u32 place)
{
    int i;

    for (i = 0; i < g_state.places; i++) { if (g_state.place[i].place == place) { return &g_state.place[i]; } }
    return 0;
}

static void place_purge(df_u32 place);

/* The place the player is in now, 0 for none. */
static df_u32 place_active(void) { return object_at(WORLD_ROOT) ? object_at(WORLD_ROOT)->place_key : 0u; }

/* The row of a dungeon, made if there is none (the player has just come into it): at the current epoch and the player's level. A full table drops the place left longest ago that is not the one the player is in. */
static PlaceRow *place_row(df_u32 place)
{
    PlaceRow *row;
    int i, oldest;

    if (!place_is_dungeon(place)) { return 0; }
    row = place_find(place);
    if (!row) { place_sweep(); }
    if (row) { return row; }
    if (g_state.places >= PLACE_ROWS) {
        oldest = -1;
        for (i = 0; i < g_state.places; i++) {
            if (g_state.place[i].place == place_active()) { continue; }
            if (oldest < 0 || g_state.place[i].last_epoch < g_state.place[oldest].last_epoch) { oldest = i; }
        }
        if (oldest < 0) { return 0; }
        place_purge(g_state.place[oldest].place);
    }
    row = &g_state.place[g_state.places++];
    row->place = place; row->seed_epoch = row->last_epoch = place_epoch();
    row->roll_level = character_state()->level;
    return row;
}

df_u32 place_seed(df_u32 place)
{
    PlaceRow *row = place_row(place);

    if (row) { row->last_epoch = place_epoch(); }
    return seed_mix(seed_mix(g_state.world_seed, place), row ? row->seed_epoch : place_epoch());
}

void place_leave(df_u32 place)
{
    PlaceRow *row = place_is_dungeon(place) ? place_find(place) : 0;

    if (row) { row->last_epoch = place_epoch(); }
}

int place_roll_level(df_u32 place)
{
    PlaceRow *row = place_row(place);

    return row ? row->roll_level : character_state()->level;
}

/* An object and everything under it, deleted. */
void object_purge(df_u32 id)
{
    int i;

    for (i = 0; i < g_objects.span; i++) {
        const ObjectInfo *child = object_row(i);

        if (child->id && child->parent == id) { object_purge(child->id); }
    }
    object_delete(id);
}

/* Everything a place has kept: its keep rows (doors, creatures, the dead), its piles and what was dropped in it, and its row. */
static void place_purge(df_u32 place)
{
    int i;

    for (i = keep_count() - 1; i >= 0; i--) {
        const Keep *row = keep_at(i);

        if (row && row->key.place == place) { keep_forget(row->key); }
    }
    for (i = 0; i < g_objects.span; i++) {
        const ObjectInfo *o = object_row(i);

        if (o->id && o->type == RECORD_CONTAINER && o->parent == WORLD_ROOT && o->place_key == place) { object_purge(o->id); }
    }
    for (i = 0; i < g_state.places; i++) {
        if (g_state.place[i].place == place) { g_state.place[i] = g_state.place[--g_state.places]; mem_zero(&g_state.place[g_state.places], sizeof(PlaceRow)); break; }
    }
}

/* A world container's place key is of a ground pile (top bits 10) or a building (11): what the sweep may take when old (a dungeon's, 01, goes with its row). */
#define PLACE_KEY_KIND_GROUND 2u
#define PLACE_KEY_KIND_BUILDING 3u

void place_container_stamp(df_u32 container)
{
    ObjectInfo *o = object_edit(container);

    if (o) { o->message = (int)place_epoch(); }
}

static void place_sweep_containers(df_u32 epoch)
{
    int i;

    for (i = 0; i < g_objects.span; i++) {
        const ObjectInfo *o = object_row(i);
        df_u32 kind;

        if (!o->id || o->type != RECORD_CONTAINER || o->parent != WORLD_ROOT || !o->place_key || !o->thing_key) { continue; }
        kind = o->place_key >> PLACE_KEY_KIND_SHIFT;
        if (kind != PLACE_KEY_KIND_GROUND && kind != PLACE_KEY_KIND_BUILDING) { continue; }
        /* The player's own: the house, the ship, a room still rented. */
        if (bank_owns_place(o->place_key) || room_rented(o->place_key, g_state.minutes)) { continue; }
        /* A shop's pile with a thing still in repair, or done and not yet lost (market.h, Repair). */
        if (o->thing_key == SHOP_REPAIR_THING && market_repairs_waiting(o->id)) { continue; }
        /* One with no stamp (made before it was kept, or by another way) is stamped now and kept this time. */
        if (!o->message) { object_edit(o->id)->message = (int)epoch; continue; }
        if ((df_u32)o->message + PLACE_GRACE_EPOCHS < epoch) { object_purge(o->id); }
    }
}

int place_sweep(void)
{
    df_u32 epoch, active;
    int i, swept;

    epoch = place_epoch();
    if (epoch == g_state.sweep_epoch) { return 0; }
    g_state.sweep_epoch = epoch;
    active = place_active();
    swept = 0;
    place_sweep_containers(epoch);
    for (i = g_state.places - 1; i >= 0; i--) {
        if (i >= g_state.places) { continue; }
        if (g_state.place[i].place != active && g_state.place[i].last_epoch + PLACE_GRACE_EPOCHS < epoch) {
            place_purge(g_state.place[i].place);
            swept++;
        }
    }
    return swept;
}

df_u32 thing_seed(df_u32 place, df_u32 thing) { return seed_mix(place_seed(place), thing); }

/* What a dungeon's creature table starts from: the place seed of its key. */
static df_u32 dungeon_table_seed(df_u32 location_id) { return place_seed(PLACE_KEY_DUNGEON(location_id)); }
void place_seeds_install(void) { enemy_set_seeder(dungeon_table_seed); }

/* The streams seed_stream_begin has set aside, innermost last. */
#define SEED_NEST 4
static df_u32 g_seed_saved[SEED_NEST];
static int g_seed_depth;

void seed_stream_begin(df_u32 seed)
{
    if (g_seed_depth < SEED_NEST) { g_seed_saved[g_seed_depth] = g_state.random; }
    g_seed_depth++;
    g_state.random = seed;
}

void seed_stream_end(void)
{
    if (g_seed_depth <= 0) { return; }
    g_seed_depth--;
    if (g_seed_depth < SEED_NEST) { g_state.random = g_seed_saved[g_seed_depth]; }
}

int random_range(int low, int high)
{
    if (high < low || ((df_u32)high - (df_u32)low + 1u) == 0) {
        return low;
    }
    /* Watcom rand at code VA 0009DC25, verified against FALL.EXE bytes.
     * Seed zero is valid. One stream is shared by creation and gameplay. */
    return low + (int)(watcom_next(&g_state.random) % ((df_u32)high - (df_u32)low + 1u));
}

const ObjectStore *state_objects(void) { return &g_objects; }
int object_span(void) { return g_objects.span; }
const ObjectInfo *object_row(int slot) { return object_store_row(&g_objects, slot); }

const ObjectInfo *object_at(df_u32 id)
{
    return object_store_find(&g_objects, id);
}

ObjectInfo *object_edit(df_u32 id)
{
    ObjectInfo *object = (ObjectInfo *)object_at(id);

    /* Whoever asks for a row to write may change it: what was summed over the rows is stale (object_serial). */
    if (object) { g_object_serial++; }
    return object;
}

df_u32 object_serial(void) { return g_object_serial; }

int state_equip(int slot, df_u32 id)
{
    const ObjectInfo *item;
    if (slot < 0 || slot >= EQUIP_SLOTS) { return 0; }
    item = object_at(id);
    if (id && (!item || item->type != RECORD_ITEM || item->parent != g_state.inventory_id)) { return 0; }
    /* item_remove_equip_effects, then the slot, then item_apply_equip_effects: the one place an item goes into or out of a slot, so every path of the original (and the ones it forgot) applies and removes. */
    if (g_state.equipped[slot] == id) { return 1; }
    if (g_state.equipped[slot]) { enchant_unequip(g_state.equipped[slot], slot); }
    g_state.equipped[slot] = id;
    if (id) { enchant_equip(id, slot); }
    return 1;
}

static ObjectInfo *make_object(df_u32 id, int type, df_u32 parent, int index)
{
    ObjectInfo *o;

    o = object_store_add(&g_objects, id);
    if (!o) {
        g_error = "Not enough memory for another GFALL object";
        return 0;
    }
    g_object_serial++;
    o->type = type;
    o->parent = parent;
    o->index = index;
    o->count = 1;
    return o;
}

df_u32 object_new(int type, df_u32 parent, int index, unsigned high)
{
    df_u32 id;
    int i;

    if (!object_at(parent) || type <= 0 || high > 65535u) {
        return 0;
    }
    /* object_new_id: low IDs 10000..62999, then wrap, checking both roots. */
    for (i = 0; i < (int)OBJECT_ID_SPAN; i++) {
        if (g_state.next_low >= OBJECT_ID_END) {
            g_state.next_low = OBJECT_ID_FIRST;
        }
        id = ((df_u32)high << 16) | g_state.next_low++;
        if (!object_at(id)) {
            return make_object(id, type, parent, index) ? id : 0;
        }
    }
    return 0;
}

static int protected_id(df_u32 id)
{
    const ObjectInfo *o;
    o = object_at(id);
    if (!o) {
        return 0;
    }
    return id == WORLD_ROOT || id == PLAYER_ROOT ||
        id == g_state.entity_id || id == g_state.move_id || id == g_state.eye_id ||
        (o->parent == g_state.entity_id &&
         (o->type == RECORD_CONTAINER || o->type == RECORD_QUESTS ||
          o->type == RECORD_OPTIONS || o->type == RECORD_LOGBOOK || o->type == RECORD_BANK));
}

int object_reparent(df_u32 id, df_u32 parent)
{
    ObjectInfo *object;
    int i;
    df_u32 p;
    object = object_edit(id);
    if (!object || !object_at(parent) || protected_id(id)) {
        return 0;
    }
    for (i = 0; i < EQUIP_SLOTS; i++) { if (g_state.equipped[i] == id) { return 0; } }
    p = parent;
    for (i = 0; p && i < g_objects.span; i++) {
        if (p == id) {
            return 0;
        }
        p = object_at(p)->parent;
    }
    if (p) {
        return 0;
    }
    object->parent = parent;
    return 1;
}

int object_delete(df_u32 id)
{
    ObjectInfo *object;
    int i;
    object = object_edit(id);
    if (!object || protected_id(id)) {
        return 0;
    }
    for (i = 0; i < g_objects.span; i++) {
        if (object_row(i)->id && object_row(i)->parent == id) {
            return 0;
        }
    }
    for (i = 0; i < EQUIP_SLOTS; i++) {
        if (g_state.equipped[i] == id) {
            return 0;
        }
    }
    if (g_state.magic.ready == id) { g_state.magic.ready = 0; }
    if (g_state.magic.last == id) { g_state.magic.last = 0; g_state.magic.paid = 0; }
    g_object_serial++;
    return object_store_remove(&g_objects, id);
}

void state_observe(void (*fn)(const QuestEvent *event))
{
    g_observer = fn;
}

void state_event(int kind, df_u32 subject, df_u32 other, int value)
{
    QuestEvent e;
    e.kind = kind;
    e.subject = subject;
    e.other = other;
    e.value = value;
    g_state.last_event = e;
    g_state.event_serial++;
    /*
     * Any creature's death starts the clock of the last kill again (damage_creature_death, func_0002ECBE.c 91: whoever killed it), a vampire's hunger and Health leech's
     * read it; the player's own death (EVENT_KILL of the player) does not, nor a townsperson's (theirs is no creature's death). It counted the player's kills alone, so a
     * summoned ally's kill left a vampire hungry (docs/fixed-bugs.md).
     */
    if (kind == EVENT_KILL && subject != g_state.entity_id) { g_state.last_kill = g_state.minutes; }
    quest_event(kind, subject, other);
    if (g_observer) {
        g_observer(&e);
    }
}

int state_begin(void)
{
    CharacterState who;
    const ClassInfo *career;
    df_u32 id;
    int i;
    who = g_state.who;
    career = class_at(who.klass);
    if (!career || who.race < 0 || who.race > 7) {
        return 0;
    }
    state_clear();
    place_seeds_install();
    /* The world's seed: two draws of the stream the app seeded from the clock, so each new game is its own world. */
    g_state.world_seed = seed_mix((df_u32)random_range(0, RAND_MAX_WATCOM), (df_u32)random_range(0, RAND_MAX_WATCOM));
    standing_defaults(&g_state.standing);
    g_state.who = who;
    g_state.who.weapon = g_state.who.weapon_sound = 0;
    g_state.career = *career;
    for (i = 0; i < ATTRS; i++) {
        g_state.base_attribute[i] = who.attribute[i];
    }
    /* init_player_records, original type numbers; no engine slot identities. */
    if (!make_object(WORLD_ROOT, RECORD_WORLD, 0, 0) ||
        !make_object(PLAYER_ROOT, RECORD_NONWORLD, 0, 0)) { return 0; }
    g_state.move_id = object_new(RECORD_MOVE, PLAYER_ROOT, 0, 100);
    g_state.eye_id = object_new(RECORD_EYE, g_state.move_id, 0, 100);
    g_state.entity_id = object_new(RECORD_ENTITY, g_state.move_id, 0, 100);
    for (i = 0; i < PLAYER_CONTAINERS; i++) {
        /* Wagon exists only when owned. */
        if (i == CONTAINER_WAGON) {
            continue;
        }
        id = object_new(RECORD_CONTAINER, g_state.entity_id, i, 100);
        if (i == 0) {
            g_state.inventory_id = id;
        }
    }
    object_new(RECORD_QUESTS, g_state.entity_id, 0, 100);
    object_new(RECORD_OPTIONS, g_state.entity_id, 0, 100);
    object_new(RECORD_LOGBOOK, g_state.entity_id, 0, 100);
    object_new(RECORD_BANK, g_state.entity_id, 0, 100);
    for (i = 0; i < who.gifts && i < KIT_GIFTS_MOST; i++) {
        id = item_create(g_state.inventory_id, who.gift[i].group,
                            who.gift[i].index, who.gift[i].material);
        if (!id) { return 0; }
        if (who.gift[i].group == ITEM_GROUP_WEAPON && who.gift[i].index == WEAPON_ARROW) {
            object_edit(id)->count = who.arrows ? who.arrows : KIT_ARROWS;
        }
        if (who.gift[i].group == ITEM_GROUP_MISC && who.gift[i].index == MISC_SPELLBOOK) { inventory_start_spells(id); }
        if (i == who.gifts-2 && who.klass != CLASS_ARCHER && who.gift[i].group == ITEM_GROUP_WEAPON) {
            /* starting_equipment_give fixes a standard class weapon's value. */
            object_edit(id)->value = KIT_WEAPON_VALUE;
        }
        if (who.gift[i].group == ITEM_GROUP_MENS_CLOTHING || who.gift[i].group == ITEM_GROUP_WOMENS_CLOTHING) {
            inventory_equip(id);
        }
    }
    g_state.minutes = NEW_GAME_MINUTES; /* Initial value, func_0004ED36; game_reset differs. */
    g_state.sweep_epoch = place_epoch();
    g_state.ready = 1;
    /* init_game_data: the factions' politics, twelve rounds, before the title (main, func_00010010.c 98..102). */
    politics_start(g_state.minutes);
    events_start(g_state.minutes / MINUTES_PER_DAY);
    progress_begin();
    automap_clear();
    state_calendar();
    return 1;
}

void state_settings(int flags, int mouse_mode)
{
    g_state.settings_flags = flags & 3;
    g_state.mouse_mode = mouse_mode ? 1 : 0;
}

int state_mode_push(int mode)
{
    if (!g_state.ready || mode < 0 || mode > 19 || g_state.depth >= MODES) {
        return 0;
    }
    if (g_state.mode == GAME_WORLD) {
        g_state.ticks = 0;
        g_state.tick_fraction = 0;
        g_state.frame_fraction = 0;
    }
    g_state.mode_stack[g_state.depth++] = g_state.mode;
    g_state.mode = mode;
    return 1;
}

int state_mode_pop(void)
{
    if (!g_state.depth) {
        return 0;
    }
    g_state.mode = g_state.mode_stack[--g_state.depth];
    g_state.mode_stack[g_state.depth] = 0;
    return 1;
}

int state_mode_settle(void)
{
    if (!g_state.ready || (g_state.mode == GAME_WORLD && !g_state.depth)) {
        return 0;
    }
    log_print(LOG_WARN, "state: mode %d was left on with %d under it and no screen up; back to the world's", g_state.mode, g_state.depth);
    g_state.mode = GAME_WORLD;
    g_state.depth = 0;
    mem_zero(g_state.mode_stack, sizeof(g_state.mode_stack));
    return 1;
}

void state_set_place(int region, int location, int environment)
{
    if (!g_state.ready) {
        return;
    }
    g_state.region = region;
    g_state.location = location;
    g_state.environment = environment;
    state_event(EVENT_PLACE, 0, 0, location);
}

void state_pose(float x, float eye_y, float z, int yaw, int pitch)
{
    if (!g_state.ready) {
        return;
    }
    g_state.x = x;
    g_state.eye_y = eye_y;
    g_state.z = z;
    g_state.yaw = yaw & 2047;
    g_state.pitch = pitch;
}

void state_date(int *year, int *month, int *day, int *weekday)
{
    df_u32 days;

    days = g_state.minutes / MINUTES_PER_DAY;
    if (year) {
        *year = YEAR_FIRST + (int)(days / DAYS_PER_YEAR);
    }
    if (month) {
        *month = (int)((days % DAYS_PER_YEAR) / DAYS_PER_MONTH);
    }
    if (day) {
        *day = (int)(days % DAYS_PER_MONTH);
    }
    if (weekday) {
        *weekday = (int)(days % DAYS_PER_WEEK);
    }
}

void state_calendar(void)
{
    Calendar c;
    clock_calendar_default(&c);
    c.week_restarts = 0;
    c.start_year = YEAR_FIRST;
    c.start_month = c.start_day = 0;
    clock_set_calendar(&c);
    /* GFALL owns time: the frame does not advance the clock again, it reports the minutes this moves it (weather follows). */
    clock_set_driven(1);
    clock_set_day(YEAR_FIRST * DAYS_PER_YEAR + (int)(g_state.minutes / MINUTES_PER_DAY));
    clock_set_minute((float)(g_state.minutes % MINUTES_PER_DAY));
}

/* The quests for the minutes of a pass (quest.h, QUEST_PASS_RUNS): g_state.minutes is each minute in turn, then the pass's end. */
static void quests_for_pass(df_u32 start, df_u32 minutes, int realtime)
{
    df_u32 stride, at, end;

    stride = (minutes+QUEST_PASS_RUNS-1)/QUEST_PASS_RUNS;
    end = start+minutes;
    for (at = start+stride; at < end; at += stride) {
        g_state.minutes = at;
        quest_run_minute(realtime);
    }
    g_state.minutes = end;
    quest_run_minute(realtime);
}

static void pass_minutes(df_u32 minutes, int realtime)
{
    df_u32 i, start;
    if (!g_state.ready) {
        return;
    }
    /* time_pass_minutes treats even a negative (unsigned) request as one. */
    if (minutes > 200000u) {
        minutes = 1;
    }
    start = g_state.minutes;
    if (start > 0x7fffffffu - minutes) {
        return;
    }
    g_state.minutes += minutes;
    magic_minutes(start,minutes);
    enchant_minutes();
    /* quests_run_all for each passing minute, unless a sentence is being served. */
    if (!law_is_serving()) { quests_for_pass(start, minutes, realtime); }
    for (i = 0; i < minutes; i++) {
        state_event(EVENT_MINUTE, 0, 0, (int)(start + i + 1));
        /* time_pass: each 161280 minutes the standings drift one point toward nothing (reputation_decay). */
        politics_minute(start + i + 1);
        if ((start + i + 1) % DECAY_MINUTES == 0) {
            standing_decay(law_is_serving());
        }
    }
    blessing_expire(g_state.minutes);
    /* One sweep when the epoch has turned over, once however many days passed. */
    place_sweep();
    /* The watch's roll comes once for the pass, and only while the world runs (not in court, prison or a menu). */
    bank_loans_due(start, g_state.minutes);
    if (g_state.mode == GAME_WORLD) { law_time_pass(travel_region()); }
    state_calendar();
    /* time_pass_minutes ends with the lycanthrope's tick and the infection that takes (docs/curses.md 2.4). */
    curse_tick();
    curse_schedule(start, minutes);
}

void state_pass_minutes(df_u32 minutes)
{
    pass_minutes(minutes, 0);
}

void state_advance_ms(df_u32 milliseconds)
{
    df_u32 step, fraction, ticks;
    if (!g_state.ready || g_state.mode != GAME_WORLD || g_state.depth) {
        return;
    }
    /* PIT_HZ / PIT_TICK_COUNTS BIOS ticks a second, GAME_MINUTE_TICKS ticks a game minute (state.h).
     * Bounded multiplies keep the period CPU on 32-bit integer arithmetic. */
    while (milliseconds) {
        step = milliseconds > 1000u ? 1000u : milliseconds;
        milliseconds -= step;
        fraction = g_state.tick_fraction + step * PIT_HZ;
        ticks = g_state.ticks + fraction / PIT_TICK_MS_COUNTS;
        g_state.tick_fraction = fraction % PIT_TICK_MS_COUNTS;
        g_state.ticks = ticks % GAME_MINUTE_TICKS;
        if (ticks >= GAME_MINUTE_TICKS) {
            pass_minutes(ticks / GAME_MINUTE_TICKS, 1);
        }
    }
}

void state_frame(float seconds)
{
    float total;
    df_u32 ms;
    if (!g_state.ready || g_state.mode != GAME_WORLD || g_state.depth ||
        !(seconds > 0.0f && seconds <= 1.0f)) { return; }
    /* The console's timescale: CLOCK_SCALE (12) is classic's pace, 0 stops game time, more runs it faster. */
    total = g_state.frame_fraction + seconds * (float)clock_scale() / (float)CLOCK_SCALE * 1000.0f;
    ms = (df_u32)df_ifloor(total);
    g_state.frame_fraction = total - (float)ms;
    state_advance_ms(ms);
    enchant_frame();
    /* quests_run_all, every frame of play (the state's frame runs in the world only: the inventory suspends them). */
    quest_run();
}

static int character_valid(const GameState *state)
{
    const CharacterState *who;
    const ClassInfo *career;
    int i;

    who = &state->who;
    career = &state->career;
    if (who->race < 0 || who->race > 7 || who->female < 0 || who->female > 1 ||
        who->klass < 0 || who->klass >= CLASSES || who->name[NAME_LEN - 1] ||
        who->gifts < 0 || who->gifts > KIT_GIFTS_MOST || who->reflexes < 0 || who->reflexes > 4 ||
        who->gold < 0 || who->gold > 100000000 || who->level < 1 || who->max_health < 1 || who->max_health > 1000000 ||
        who->health < 0 || who->health > who->max_health ||
        who->max_magicka < 0 || who->max_magicka > 1000000 ||
        who->magicka < 0 || who->magicka > who->max_magicka ||
        who->fatigue < 0 || who->fatigue > 1000000 || career->name[15]) {
        return 0;
    }
    /* Generous bounds allow later buffs without permitting arithmetic overflow. */
    for (i = 0; i < ATTRS; i++) {
        if (who->attribute[i] < 0 || who->attribute[i] > 1000 ||
            state->base_attribute[i] < 0 || state->base_attribute[i] > 1000) {
            return 0;
        }
    }
    for (i = 0; i < SKILLS; i++) {
        if (who->skill[i] < 0 || who->skill[i] > 1000) {
            return 0;
        }
    }
    for (i = 0; i < 3; i++) {
        if (career->primary[i] < 0 || career->primary[i] >= SKILLS ||
            career->major[i] < 0 || career->major[i] >= SKILLS) {
            return 0;
        }
    }
    for (i = 0; i < 6; i++) {
        if (career->minor[i] < 0 || career->minor[i] >= SKILLS) {
            return 0;
        }
    }
    return 1;
}

static int record_matches(const ObjectStore *objects, df_u32 id, int type, df_u32 parent)
{
    const ObjectInfo *object = object_store_find(objects, id);

    return object && object->type == type && object->parent == parent;
}

static int objects_valid(const GameState *state, const ObjectStore *objects)
{
    const ObjectInfo *object, *owner;
    df_u32 parent;
    int i, j, depth, end;

    if (!record_matches(objects, WORLD_ROOT, RECORD_WORLD, 0) ||
        !record_matches(objects, PLAYER_ROOT, RECORD_NONWORLD, 0) ||
        !record_matches(objects, state->move_id, RECORD_MOVE, PLAYER_ROOT) ||
        !record_matches(objects, state->eye_id, RECORD_EYE, state->move_id) ||
        !record_matches(objects, state->entity_id, RECORD_ENTITY, state->move_id) ||
        !record_matches(objects, state->inventory_id, RECORD_CONTAINER, state->entity_id)) {
        return 0;
    }
    end = objects->span;
    for (i = 0; i < end; i++) {
        object = object_store_row(objects, i);
        if (!object->id) {
            continue;
        }
        if (object->type <= 0 || object->count < 0 ||
            !(object->x >= -100000000 && object->x <= 100000000) ||
            !(object->y >= -100000000 && object->y <= 100000000) ||
            !(object->z >= -100000000 && object->z <= 100000000)) {
            return 0;
        }
        for (j = i + 1; j < end; j++) {
            if (object_store_row(objects, j)->id == object->id) {
                return 0;
            }
        }
        if (!object->parent && object->id != WORLD_ROOT && object->id != PLAYER_ROOT) {
            return 0;
        }
        parent = object->parent;
        for (depth = 0; parent && depth < end; depth++) {
            owner = object_store_find(objects, parent);
            if (parent == object->id || !owner) {
                return 0;
            }
            parent = owner->parent;
        }
        if (parent) {
            return 0;
        }
    }
    for (i = 0; i < EQUIP_SLOTS; i++) {
        object = object_store_find(objects, state->equipped[i]);
        if (state->equipped[i] && (!object || object->type != RECORD_ITEM)) {
            return 0;
        }
    }
    return 1;
}

static int clock_and_view_valid(const GameState *state)
{
    int i;
    if (state->progress.checked > state->minutes || state->progress.points < 0 || state->progress.points > OGHMA_POINTS ||
        state->progress.active < 0 || state->progress.active > 1 ||
        (!state->progress.active && state->progress.points) ||
        state->progress.base_sum < -1500 || state->progress.base_sum > 600 || state->progress.raised_hi > 7) { return 0; }
    if (state->survival.breath < 0 || state->survival.breath > BREATH_SAVE_MOST ||
        !(state->survival.fraction >= 0 && state->survival.fraction < 1) ||
        !(state->survival.climb_time >= 0 && state->survival.climb_time <= 1) ||
        state->survival.climb_minute > state->minutes || state->survival.climbing < 0 ||
        state->survival.climbing > 1 || state->survival.climb_failed < 0 || state->survival.climb_failed > 1) { return 0; }
    for (i = 0; i < ATTRS; i++) {
        if (state->progress.floor[i] < 0 || state->progress.floor[i] > 100) { return 0; }
    }

    if (state->next_low < OBJECT_ID_FIRST || state->next_low > OBJECT_ID_END ||
        state->minutes > 0x7fffffffu || state->stealth_minute > state->minutes ||
        state->ticks >= GAME_MINUTE_TICKS || state->tick_fraction >= PIT_TICK_MS_COUNTS ||
        !(state->frame_fraction >= 0 && state->frame_fraction < 1) ||
        state->settings_flags < 0 || state->settings_flags > 3 ||
        state->mouse_mode < 0 || state->mouse_mode > 1 ||
        state->depth < 0 || state->depth > MODES || state->mode < 0 || state->mode > 19 ||
        state->yaw < 0 || state->yaw >= 2048 || state->pitch < -PITCH_LIMIT || state->pitch > PITCH_LIMIT ||
        !(state->x >= -100000000 && state->x <= 100000000) ||
        !(state->eye_y >= -100000000 && state->eye_y <= 100000000) ||
        !(state->z >= -100000000 && state->z <= 100000000)) {
        return 0;
    }
    for (i = 0; i < state->depth; i++) {
        if (state->mode_stack[i] < 0 || state->mode_stack[i] > 19) {
            return 0;
        }
    }
    return 1;
}

static int position_valid(float value)
{
    return value >= -100000000 && value <= 100000000;
}

static int encounter_kind_valid(int kind)
{
    return ENEMY_IS_KNOWN(kind);
}

static int encounters_valid(const EncounterState *state)
{
    const EncounterRoll *actor;
    int i, archive;

    if (state->serial > 0xffffffu) { return 0; }
    for (i = 0; i < 6; i++) { if (!encounter_kind_valid(state->choices[i])) { return 0; } }
    /* The open sky's creatures (encounter.h, EncounterRoll): a row in use names a kind of the tables with a picture archive of its own, stands somewhere, is alive (but one still
     * waiting for its pictures, which has no health yet), and is a quest's or nobody's. */
    for (i = 0; i < ENCOUNTERS; i++) {
        actor = &state->actor[i];
        if (!(actor->flags & ENC_BACK_USED)) { continue; }
        if ((actor->flags & ~ENC_BACK_FLAGS) || actor->key.place || (actor->key.thing && !QUEST_FOE_IS(actor->key.thing)) || !encounter_kind_valid(actor->kind) ||
            !position_valid(actor->x) || !position_valid(actor->y) || !position_valid(actor->z)) { return 0; }
        if (!(actor->flags & ENC_BACK_COMING) && (actor->health <= 0 || actor->maximum < actor->health || actor->maximum > ENC_BACK_HEALTH_MOST)) { return 0; }
        if (actor->give_up < 0 || actor->give_up > FOE_GIVE_UP_MOST) { return 0; }
        archive = foe_archive(actor->kind);
        if (actor->archive != archive &&
            !(ENEMY_IS_CLASS_ONLY(actor->kind) && actor->archive == archive+1)) { return 0; }
    }
    return 1;
}

/* A kept creature's row (docs/entities.md, Kept): flagged kept, a rest or quest key, and an owner that names a kind of the tables with its own picture archive. */
static int kept_row_valid(const Keep *row)
{
    int kind, archive, expect;

    kind = (int)(row->owner & 255u); archive = (int)((row->owner >> 8) & 4095u);
    expect = foe_archive(kind);
    return (row->flags & ENT_KEPT) && (row->key.thing & 0x80000000u) && row->made == 2 && encounter_kind_valid(kind) &&
           (archive == expect || (ENEMY_IS_CLASS_ONLY(kind) && archive == expect+1));
}

int state_keep_row_valid(const Keep *row)
{
    return (row->key.place || row->key.thing) &&
        (row->kind == KEEP_MOVER || row->kind == KEEP_ENTITY) && row->at_end <= 1 &&
        row->dead <= 1 && row->moving <= 1 && row->placed <= 1 && row->hold <= 1 &&
        row->made <= 2 && row->residence <= ENT_HOME_ROAM && (!row->made || kept_row_valid(row)) &&
        row->act < ENTITY_POSES && position_valid(row->x) && position_valid(row->y) &&
        position_valid(row->z) && row->yaw >= 0 && row->yaw < DF_TAU;
}

static int saved_world_valid(const GameState *state, const ObjectStore *objects)
{
    const MotionState *motion;
    int i;

    if (state->world_count < 0 || state->quest_len < 0 ||
        state->save_label[31] || state->preview_valid < 0 || state->preview_valid > 1 ||
        state->motion_valid < 0 || state->motion_valid > 1 ||
        state->hud_mode < 0 || state->hud_mode > 3 ||
        state->weapon_ready < 0 || state->weapon_ready > 1 ||
        state->cursor_active < 0 || state->cursor_active > 1) { return 0; }
    motion = &state->motion;
    if (state->motion_valid) {
        if (motion->mount) {
            const ObjectInfo *item = object_store_find(objects, motion->mount);

            if (!item || state->world_state.where.kind != WHERE_WORLD || motion->crouched || item->type != RECORD_ITEM ||
                item->group != ITEM_GROUP_TRANSPORT || item->index < 0 || item->index > 1 ||
                item->parent != state->inventory_id || (item->flags & ITEM_UNPAID)) { return 0; }
        }
        if (motion->yaw < 0 || motion->yaw >= 2048 || motion->pitch < -PITCH_LIMIT || motion->pitch > PITCH_LIMIT ||
            !(motion->eye > 0 && motion->eye <= (motion->mount ? WALK_EYE + RIDE_EYE_ADD : 100.0f)) ||
            !(motion->bob_ms >= 0 && motion->bob_ms < 1000) ||
            !(motion->vy >= -4000 && motion->vy <= 4000) ||
            !(motion->vx >= -10000 && motion->vx <= 10000) ||
            !(motion->vz >= -10000 && motion->vz <= 10000) ||
            !position_valid(motion->top) ||
            motion->airborne < 0 || motion->airborne > 1 ||
            motion->crouched < 0 || motion->crouched > 1 ||
            motion->water < 0 || motion->water > 1 || motion->weight < 0 || motion->weight > 100000 ||
            motion->grounded < 0 || motion->grounded > 1 ||
            motion->have_safe < 0 || motion->have_safe > 1) { return 0; }
        for (i = 0; i < 3; i++) {
            if (!position_valid(motion->feet[i]) || !position_valid(motion->safe[i])) { return 0; }
        }
    }
    return 1;
}

static int magic_references_valid(const GameState *state, const ObjectStore *objects)
{
    const ObjectInfo *spell, *book;
    df_u32 ids[2];
    int i;
    ids[0] = state->magic.ready; ids[1] = state->magic.last;
    for (i = 0; i < 2; i++) {
        if (!ids[i]) { continue; }
        spell = object_store_find(objects, ids[i]);
        if (!spell) { return 0; }
        /* The readied spell may be one an item made (magic_cast_item): a spell object in the pack itself, not in the book. Only the book's were let through, so with an item's spell
         * ready the game could not be saved ("No valid GFALL session to save"). */
        if (i == 0 && spell->type == RECORD_SPELL && spell->parent == state->inventory_id) { continue; }
        book = object_store_find(objects, spell->parent);
        if (!book) { return 0; }
        if (spell->type != RECORD_SPELL || book->type != RECORD_ITEM ||
            book->group != ITEM_GROUP_MISC || book->index != MISC_SPELLBOOK) { return 0; }
    }
    return 1;
}

const char *state_invalid(const GameState *snapshot, const ObjectStore *objects)
{
    if (!snapshot || snapshot->version != STATE_VERSION || snapshot->ready != 1) { return "no session"; }
    if (!character_valid(snapshot)) { return "the character"; }
    if (!clock_and_view_valid(snapshot)) { return "the clock or the view"; }
    if (!objects_valid(snapshot, objects)) { return "the objects"; }
    if (!saved_world_valid(snapshot, objects)) { return "the saved world"; }
    if (!encounters_valid(&snapshot->encounters)) { return "the encounters"; }
    if (!magic_valid(&snapshot->magic)) { return "the magic"; }
    if (!world_valid(&snapshot->world_state)) { return "the world state"; }
    if (!magic_references_valid(snapshot, objects)) { return "the magic's objects"; }
    if (!inventory_valid(snapshot, objects)) { return "the inventory"; }
    if (snapshot->standing.ready && !standing_valid(&snapshot->standing)) { return "the standing"; }
    if (!bank_valid(&snapshot->bank)) { return "the bank"; }
    if (!lodging_valid(&snapshot->lodging)) { return "the lodging"; }
    if (!law_valid(&snapshot->law)) { return "the law"; }
    if (!guilds_valid(&snapshot->guilds)) { return "the guilds"; }
    if (!politics_valid(&snapshot->politics)) { return "the politics"; }
    if (!events_valid(&snapshot->events)) { return "the events"; }
    if (!curse_valid(&snapshot->curse)) { return "the curse"; }
    if (snapshot->weather < 0 || snapshot->weather >= WEATHER_KINDS) { return "the weather"; }
    return 0;
}

int state_valid(const GameState *snapshot, const ObjectStore *objects)
{
    return state_invalid(snapshot, objects) == 0;
}

int state_restore(const GameState *snapshot, ObjectStore *objects)
{
    /* A spell the player made is a spell object's definition: the registry holds it before the state is judged. */
    spells_sync_custom(snapshot);
    if (!state_valid(snapshot, objects)) {
        spells_sync_custom(&g_state);
        g_error = "Invalid GFALL session";
        return 0;
    }
    object_store_clear(&g_objects);
    g_objects = *objects;
    g_object_serial++;
    mem_zero(objects, sizeof(*objects));
    g_state = *snapshot;
    session_fresh();
    /* A chase the save was made in is owed its guards, and the open sky the creatures that stood under it. */
    law_restored();
    encounter_restored();
    /* Saved with other mods than are merged now: said once, and the game goes on. */
    if (state_mods_differ()) { msg_set(STATE_MODS_WARNING); }
    place_seeds_install();
    /* The quests come back by reading their files again; bytes that cannot be read leave none running. */
    (void)quest_unpack(g_stage_quest, g_stage_quest ? g_state.quest_len : 0);
    g_stage_quest = 0;
    stage_release();
    spells_sync_custom(&g_state);
    if (g_state.who.klass == CLASS_CUSTOM) {
        class_set(18, &g_state.career);
    }
    state_calendar();
    g_error = "";
    return 1;
}


static int (*g_weather_saved)(int kind);
void state_set_weather_saved(int (*saved)(int kind)) { g_weather_saved = saved; }

/* The mods merged over MAIN.DAT now, in order, into a save's list: names past its room are left out, the rest of the list zeros. */
static void mods_now(char list[STATE_MODS][STATE_MOD_NAME])
{
    int i, n = 0;

    mem_zero(list, STATE_MODS * STATE_MOD_NAME);
    for (i = 0; i < maindat_merged() && n < STATE_MODS; i++) {
        if (df_eq(maindat_merged_name(i), MAINDAT_NAME)) { continue; }
        df_copy(list[n++], maindat_merged_name(i), STATE_MOD_NAME);
    }
}

int state_capture_world(void)
{
    Weather weather;

    g_state.world_count = keep_count();
    /* The weather is the engine's: its kind goes into the save, and a load arrives at it (GameState.weather); a fog the app forced is not it (state_set_weather_saved). */
    weather_state(&weather); g_state.weather = g_weather_saved ? g_weather_saved(weather.kind) : weather.kind;
    /* The mods the game is played with go into the save (GameState.mods). */
    mods_now(g_state.mods);
    return 1;
}

int state_mods_differ(void)
{
    char now[STATE_MODS][STATE_MOD_NAME];

    mods_now(now);
    return !mem_same(now, g_state.mods, sizeof(now));
}

int state_restore_world(void)
{
    int i;

    if (g_stage_keep) {
        keep_clear();
        for (i = 0; i < g_stage_keep_count; i++) {
            if (!keep_put(&g_stage_keep[i])) { g_error = "No memory to restore world changes"; return 0; }
        }
        quest_prune_foes();
        g_state.world_count = keep_count();
        g_stage_keep = 0; g_stage_keep_count = 0;
        stage_release();
    } else if (g_keep_reset) {
        keep_clear();
    }
    g_keep_reset = 0;
    return 1;
}

void state_capture_motion(void)
{
    move_capture(&g_state.motion);
    g_state.motion_valid = 1;
}

void state_ui(int mode, int weapon_ready, int cursor_active)
{
    g_state.hud_mode = mode;
    g_state.weapon_ready = weapon_ready;
    g_state.cursor_active = cursor_active;
}

void state_save_label(const char *label)
{
    df_copy(g_state.save_label, label, sizeof(g_state.save_label));
}

void state_preview(const df_u16 *pixels)
{
    if (!pixels) { g_state.preview_valid = 0; return; }
    mem_copy(g_state.preview, pixels, sizeof(g_state.preview));
    g_state.preview_valid = 1;
}
