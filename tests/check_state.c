/* A buffer for what quest_pack makes in these tests (the save itself sizes its own). */
#define TEST_QUEST_BUFFER 65536
#include "check_state.h"
#include "check_shelf.h"
#include "check_market.h"
#include "check_bank.h"
#include "check_lodging.h"
#include "check_law.h"
#include "check_talk.h"
#include "check_steal.h"
#include "check_names.h"
#include "check_guild.h"
#include "check_potion.h"
#include "check_spellshop.h"
#include "check_magicitem.h"
#include "game/dagger/play/quests/quest.h"
#include "check_quest.h"
#include "check_entry.h"
#include "check_talkwin.h"
#include "game/dagger/play/people/standing.h"
#include "check_util.h"
#include "game/dagger/play/travel/worldstate.h"
#include "engine/core/mem.h"
#include "engine/platform/fs.h"
#include "engine/scene/clock.h"
#include "engine/scene/walker.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/shelf.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/magic/spellbook.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/magic/magicitem.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/bank.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/combat/encounter.h"
#include "engine/gfx/camera.h"
#include "engine/scene/keep.h"
#include "engine/scene/automap.h"
#include <string.h>
#include <signal.h>
#include <sys/resource.h>

/* Guards chasing in the save check. */
#define PURSUERS_TEST 3

static int copy_objects(ObjectStore *destination, const ObjectStore *source)
{
    int i;

    object_store_clear(destination);
    if (!object_store_grow(destination, source->span)) { return 0; }
    for (i = 0; i < source->span; i++) {
        *object_store_row(destination, i) = *object_store_row(source, i);
    }
    return 1;
}

void check_capture(TestSnapshot *snapshot)
{
    snapshot->state = *game_state();
    check_expect(copy_objects(&snapshot->objects, state_objects()), "capture independent object fixture");
}

void check_copy(TestSnapshot *snapshot, const TestSnapshot *source)
{
    snapshot->state = source->state;
    check_expect(copy_objects(&snapshot->objects, &source->objects), "copy independent object fixture");
}

int check_restore(const TestSnapshot *snapshot)
{
    ObjectStore objects = {0};
    int ok = copy_objects(&objects, &snapshot->objects) && state_restore(&snapshot->state, &objects);

    object_store_clear(&objects);
    return ok;
}

int check_matches(const TestSnapshot *snapshot)
{
    int i;

    if (memcmp(&snapshot->state, game_state(), sizeof(GameState)) ||
        snapshot->objects.span != object_span()) { return 0; }
    for (i = 0; i < object_span(); i++) {
        if (memcmp(object_store_row(&snapshot->objects, i), object_row(i), sizeof(ObjectInfo))) { return 0; }
    }
    return 1;
}

static TestSnapshot g_initial;
static TestSnapshot g_saved;
static TestSnapshot g_bad;
static int g_minutes_seen;
static int g_minute_order;
static df_u32 g_previous_minute;

static void observe_minute(const QuestEvent *event)
{
    if (event->kind != EVENT_MINUTE) {
        return;
    }
    if ((df_u32)event->value != g_previous_minute + 1) {
        g_minute_order = 0;
    }
    g_previous_minute = (df_u32)event->value;
    g_minutes_seen++;
}

static void check_random(void)
{
    static const int expected[] = { 16838, 5758, 10113, 17515, 31051, 5627 };
    int i;

    random_seed(1);
    for (i = 0; i < 6; i++) {
        check_expect(random_range(0, 32767) == expected[i], "Watcom rand reference sequence");
    }
    random_seed(0);
    check_expect(random_range(0, 32767) == 0, "Watcom srand accepts zero");
    check_capture(&g_saved);
    i = random_range(-5, 5);
    check_expect(check_restore(&g_saved), "restore the random stream");
    check_expect(random_range(-5, 5) == i, "restoring state replays the next random draw");
    check_restore(&g_initial);
}

static void check_objects(void)
{
    df_u32 a, b, id;
    int n;
    const ObjectInfo *held;

    check_expect(state_valid(game_state(), state_objects()), "chargen builds a valid session");
    check_expect(object_at(game_state()->eye_id)->parent == game_state()->move_id,
                 "the eye belongs to the movement record");
    a = object_new(51, game_state()->inventory_id, 9, 100);
    b = item_create(a, 3, 5, 0);
    check_expect(a && b && a != b, "objects have distinct stable IDs");
    check_expect(!object_reparent(a, b), "ownership cannot become a cycle");
    check_expect(!object_delete(a), "a container with children cannot be deleted");
    check_expect(!object_reparent(b, 999u), "an owner must exist");
    check_expect(!object_delete(game_state()->entity_id), "mandatory player records survive deletion");
    check_expect(object_reparent(b, WORLD_ROOT), "an item can leave the player's container");
    check_expect(object_delete(a), "an empty container can be deleted");
    check_expect(object_at(b)->parent == WORLD_ROOT, "moving ownership preserves the item's identity");
    check_capture(&g_saved);
    g_saved.state.next_low = 62999;
    check_expect(check_restore(&g_saved), "restore an ID counter at the wrap boundary");
    id = object_new(2, WORLD_ROOT, 0, 100);
    check_expect((id & 65535u) == 62999u, "last original low ID is 62999");
    id = object_new(2, PLAYER_ROOT, 0, 100);
    check_expect((id & 65535u) >= 10000u && id != game_state()->move_id && id != b,
                 "wrapped IDs avoid existing IDs in both roots");
    held = object_at(b);
    for (n = 0; n < 300; n++) {
        if (!object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 101)) { break; }
    }
    check_expect(n == 300 && object_at(b) == held && held->parent == WORLD_ROOT,
                 "growing several pages preserves existing object addresses and contents");
    check_restore(&g_initial);
}

static void rejects_snapshot(const char *reason)
{
    check_capture(&g_saved);
    check_expect(!check_restore(&g_bad), reason);
    check_expect(check_matches(&g_saved),
                 "an invalid snapshot leaves the live session untouched");
}

static void check_validation(void)
{
    check_copy(&g_bad, &g_initial);
    g_bad.state.version++;
    rejects_snapshot("unknown snapshot version refused");
    check_copy(&g_bad, &g_initial);
    object_store_row(&g_bad.objects, 1)->id = object_store_row(&g_bad.objects, 0)->id;
    rejects_snapshot("duplicate object ID refused");
    check_copy(&g_bad, &g_initial);
    object_store_row(&g_bad.objects, 2)->parent = 0x12345678u;
    rejects_snapshot("missing parent refused");
    check_copy(&g_bad, &g_initial);
    object_store_row(&g_bad.objects, 2)->parent = object_store_row(&g_bad.objects, 3)->id;
    rejects_snapshot("cyclic ownership refused");
    check_copy(&g_bad, &g_initial);
    g_bad.state.inventory_id = g_bad.state.eye_id;
    rejects_snapshot("an inventory ID cannot name an eye");
    check_copy(&g_bad, &g_initial);
    g_bad.state.depth = MODES + 1;
    rejects_snapshot("an oversized modal stack is refused");
}

static void check_time(void)
{
    df_u32 start;
    int i, year, month, day, weekday;

    start = game_state()->minutes;
    state_date(&year, &month, &day, &weekday);
    check_expect(year == 401 && month == 0 && day == 3 && weekday == 6,
                 "calendar derives the original epoch and continuous weekday");
    check_expect(start == 523530u, "new-game clock uses the original initial value");
    state_advance_ms(4943);
    check_expect(game_state()->minutes == start, "89 BIOS ticks do not advance a game minute");
    state_advance_ms(1);
    check_expect(game_state()->minutes == start + 1, "90 BIOS ticks advance one game minute");
    options_open();
    options_open();
    check_expect(game_state()->mode == GAME_OPTIONS && game_state()->depth == 1,
                 "opening one panel twice owns only one modal frame");
    check_capture(&g_saved);
    state_frame(0.1f);
    state_advance_ms(60000);
    check_expect(check_matches(&g_saved),
                 "menus pause minutes and their fractional tick remainder");
    options_close();
    check_expect(game_state()->mode == GAME_WORLD && !game_state()->depth,
                 "closing Options restores the prior game mode");
    for (i = 0; i < MODES; i++) {
        check_expect(state_mode_push(GAME_INVENTORY), "bounded modal stack pushes");
    }
    check_expect(!state_mode_push(GAME_SHEET), "modal stack overflow is refused");
    for (i = 0; i < MODES; i++) {
        check_expect(state_mode_pop(), "modal stack restores nested modes");
    }
    check_expect(!state_mode_pop(), "modal stack underflow is refused");
    {
        /* A mode left on the stack with no screen up would stop the clock for good: the frame's guard puts the world's mode back, once. */
        df_u32 before;

        check_expect(!state_mode_settle(), "mode guard: a clean stack was reported as a leak");
        check_expect(state_mode_push(GAME_READING) && state_mode_settle() && game_state()->mode == GAME_WORLD && !game_state()->depth && !state_mode_settle(),
                     "mode guard: a mode left on the stack was not cleared");
        before = game_state()->minutes;
        state_advance_ms(60000);
        check_expect(game_state()->minutes > before, "mode guard: the clock does not run after the guard");
    }
    {
        /* The quests run once a minute of a pass, and in strides over QUEST_PASS_RUNS runs. */
        unsigned runs = quest_minute_runs();

        state_pass_minutes(100);
        check_expect(quest_minute_runs()-runs == 100u, "a pass of 100 minutes did not run the quests 100 times");
        runs = quest_minute_runs();
        state_pass_minutes(QUEST_PASS_RUNS*3u);
        check_expect(quest_minute_runs()-runs == QUEST_PASS_RUNS, "a pass of three fortnights did not run the quests QUEST_PASS_RUNS times");
    }
    g_previous_minute = game_state()->minutes;
    g_minutes_seen = 0;
    g_minute_order = 1;
    state_observe(observe_minute);
    state_pass_minutes(61);
    check_expect(g_minute_order && g_minutes_seen == 61,
                 "elapsed-minute notifications retain chronological order");
    check_expect(clock_driven() && (int)clock_minute() == (int)(game_state()->minutes % 1440),
                 "the engine displays session time without advancing it again");
    state_observe(0);
    {
        /* The console's timescale is the game's: a minute of real time at 12 is classic's pace, 10 times that at 120, none at 0. */
        int scale = clock_scale(), i;
        df_u32 before, slow, fast, none;

        clock_set_scale(CLOCK_SCALE); before = game_state()->minutes;
        for (i = 0; i < 60; i++) { state_frame(1.0f); }
        slow = game_state()->minutes-before;
        clock_set_scale(CLOCK_SCALE*10); before = game_state()->minutes;
        for (i = 0; i < 60; i++) { state_frame(1.0f); }
        fast = game_state()->minutes-before;
        clock_set_scale(0); before = game_state()->minutes;
        for (i = 0; i < 60; i++) { state_frame(1.0f); }
        none = game_state()->minutes-before;
        check_expect(slow >= 11u && slow <= 13u && fast >= slow*10u-2u && fast <= slow*10u+2u && none == 0u, "the console's timescale does not set the game's pace");
        clock_set_scale(scale);
    }
    check_restore(&g_initial);
    state_advance_ms(10000);
    check_capture(&g_saved);
    check_restore(&g_initial);
    for (i = 0; i < 1000; i++) {
        state_advance_ms(10);
    }
    check_expect(check_matches(&g_saved),
                 "timer outcome is independent of frame partitioning");
    check_restore(&g_initial);
}

/* Independent old-wire fixtures: a 1272-byte prefix, then 256 records.
 * Version 2 used 36-byte records, version 3 used 120; current records use 124. */
static void legacy_word(df_u8 *p, df_u32 value)
{
    p[0] = (df_u8)value; p[1] = (df_u8)(value>>8); p[2] = (df_u8)(value>>16); p[3] = (df_u8)(value>>24);
}
/* The doors picked and bashed (schema 25) are kept by a save. */
static void check_entry_memory_saved(void)
{
    EntryMemory *e = entry_memory();

    entry_reset();
    entry_set_bashed(9001u);
    check_expect(e->bashed_count == 1 && entry_bashed(9001u), "a bashed door was not noted");
    e->tried_building[0] = 4242u; e->tried_skill[0] = 37; e->tried_count = 1;
    check_expect(state_capture_world() && save_write(7), "the state with a door picked did not save");
    entry_reset();
    check_expect(!entry_bashed(9001u) && entry_memory()->tried_count == 0, "entry_reset did not forget the doors");
    check_expect(save_read(7) && entry_bashed(9001u) && entry_memory()->tried_count == 1 && entry_memory()->tried_building[0] == 4242u && entry_memory()->tried_skill[0] == 37,
                 "a save did not keep the doors picked and bashed");
    entry_reset();
    /* Wanted (schema 26) is kept by a save: the watch is still after the player once the game is loaded. */
    law_state()->wanted_until = game_state()->minutes+WANTED_MINUTES;
    check_expect(law_wanted() && state_capture_world() && save_write(7), "the state with the player wanted did not save");
    law_state()->wanted_until = 0;
    check_expect(!law_wanted() && save_read(7) && law_wanted(), "a save did not keep the player wanted");
    law_state()->wanted_until = 0;
    /* A save made in a chase keeps how many guards were on the player's heels (schema 28). */
    law_state()->wanted_until = game_state()->minutes+WANTED_MINUTES; law_state()->pursuers = PURSUERS_TEST;
    check_expect(state_capture_world() && save_write(7), "the state with guards chasing did not save");
    law_state()->pursuers = 0;
    check_expect(save_read(7) && law_state()->pursuers == PURSUERS_TEST, "a save did not keep the guards chasing the player");
    guards_reset();
}

/* A shut shop's shelf opened as a plain container shows no enchanted thing (click.c 414): the lists leave the enchanted items of that one container out. */
static void check_hidden_enchanted(void)
{
    df_u32 box = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1), plain, magic, ids[4];

    plain = item_create(box, ITEM_GROUP_WEAPON, 5, 0);
    magic = magic_item_create(box, 0);
    check_expect(box && plain && magic && item_enchanted(magic) && !item_enchanted(plain), "hidden: no plain and enchanted item to test with");
    check_expect(inventory_list(box, -1, ids, 4) == 2, "hidden: the box does not list its two things");
    inventory_hide_enchanted(box);
    check_expect(inventory_list(box, -1, ids, 4) == 1 && ids[0] == plain, "hidden: an enchanted thing shows in a shut shop's shelf");
    check_expect(inventory_list(game_state()->inventory_id, -1, ids, 0) >= 0 && inventory_rows(box, -1, 0, 0) >= 1, "hidden: the other lists were disturbed");
    inventory_hide_enchanted(0);
    check_expect(inventory_list(box, -1, ids, 4) == 2, "hidden: the enchanted thing did not come back");
    shelf_discard(box);
}

static int one_witness(void) { return 1; }

/*
 * A load is a session's start (state.c, session_fresh): what the modules held of the game played before does not reach the game loaded. The readied hand is the player's entity's
 * (only a place loaded whole used to read it again, so a load into a street kept the old hand); a summons on its way and the court's grace are let go.
 */
static void check_session_start(void)
{
    GuardWorld world;
    ObjectInfo *me;

    me = object_edit(game_state()->entity_id);
    check_expect(me != 0, "session: the player has no entity to keep the hand on");
    if (!me) { return; }
    me->flags = 1;
    check_expect(state_capture_world() && save_write(7), "session: the state with the left hand readied did not save");
    object_edit(game_state()->entity_id)->flags = 0;
    weapon_reset();
    check_expect(weapon_hand() == 0, "session: the right hand was not readied to test with");
    mem_zero(&world, sizeof(world)); world.witnesses = one_witness;
    guards_set_world(&world);
    law_note(CRIME_THEFT);
    guards_summon(0);
    court_restore_vitals();
    check_expect(guards_timer() >= 0.0f && law_grace(), "session: there was no summons and no grace to test with");
    /* A rest left open with its watch for a creature come in the night, and the debt collectors' clock set by a first look (2026-12-02). */
    {
        static Scene nowhere;
        Camera here;
        int kinds[COLLECTORS_MAX];

        mem_zero(&nowhere, sizeof(nowhere)); camera_set(&here, 0, 0, 0, 0, 0);
        move_body()->grounded = 1;
        check_expect(rest_open(&nowhere, &here) && rest_state()->open && encounter_rest_watching(), "session: there was no rest open to test with");
        bank_collectors(game_state()->minutes, 0, 0, kinds);
    }
    check_expect(save_read(7) && weapon_hand() == 1, "session: a load kept the hand of the game played before");
    check_expect(guards_timer() < 0.0f && !law_grace(), "session: a load kept the summons or the grace of the game played before");
    check_expect(!rest_state()->open && !encounter_rest_watching(), "session: a load kept the rest the game played before had open, or its watch");
    {
        int kinds[COLLECTORS_MAX];
        df_u32 dice = game_state()->random;

        /* The clock starts again: the first look after a load draws for it, as the first look of all did. */
        bank_collectors(game_state()->minutes, 0, 0, kinds);
        check_expect(game_state()->random != dice, "session: a load kept the debt collectors' clock of the game played before");
        random_seed(dice);
    }
    guards_set_world(0);
    object_edit(game_state()->entity_id)->flags = 0;
    weapon_reset(); guards_reset();
}

static void check_legacy_save(const df_u8 *current, df_u32 size)
{
    static df_u8 legacy[131072];
    df_u32 from, to, hash, i;
    int row, spell_count, version, record_bytes;
    df_u32 spells[SPELLBOOK_MOST];
    /* Standing, from schema 8, sits between the magic rows and the world: ready, a count, a pair a faction and a pair a region. */
    static df_u8 quest_buf[TEST_QUEST_BUFFER];
    int quest_bytes = quest_pack(quest_buf, TEST_QUEST_BUFFER);
    const df_u32 mount_bytes = 4u;
    df_u32 stand = 8u + (game_state()->standing.ready ? (df_u32)faction_total()*8u + REGIONS*8u : 0u) + (REGIONS*16u + 16u) + (ROOMS_MOST*12u + 4u) + (4u + REGIONS*4u) + (MEMBERSHIPS*24u + 16u + 4u + 4u + 20u) + CUSTOM_SPELLS*(4u + 89u) + ENCHANTED_ITEMS*(4u + 4u + 80u) + 4u + 4u + (df_u32)quest_bytes + CURSE_WIRE_BYTES + ENTRY_WIRE_BYTES + WANTED_WIRE_BYTES + PURSUERS_WIRE_BYTES + EVENTS_WIRE_BYTES + BIO_WIRE_BYTES + 2u*BANK_PLACE_NAME + SHIP_WIRE_BYTES + (4u + (game_state()->standing.ready ? (df_u32)faction_total()*FACTION_LINKS*8u : 0u) + 4u + REGIONS*29u + REGIONS*14u + REGIONS*4u + FACTIONS_MAX + FACTIONS_MAX*4u + RUMOURS_MOST*(4u+4u+4u+3u+4u+RUMOUR_TEXT)) + 4u + 4u + 4u + (df_u32)game_state()->places * 16u + (df_u32)game_state()->world_count * 18u;
    /* This fixture needs only the original object slots, so the new suffix is an empty count. */
    check_expect(size >= 4u && !df_ru32(current+size-4u), "legacy fixture has no extra object rows");
    if (size < 4u || df_ru32(current+size-4u)) { return; }
    size -= 4u;
    check_expect(size > 24u+1272u+256u*124u && df_ru32(current+24+1272) == WORLD_ROOT,
                 "fixture locates the documented original object section");
    if (size <= 24u+1272u+256u*124u) { return; }
    for (version = 2; version <= 6; version++) {
        memcpy(legacy,current,24+1272);
        /* Old creation had no equipped items or starting spell records. */
        if (version == 2) { memset(legacy+24+1044,0,27*4); }
        from = to = 24+1272;
        record_bytes = version == 2 ? 36 : version == 3 ? 120 : 124;
        for (row = 0; row < 256; row++) {
            if (version == 2 && df_ru32(current+from+8) == 9) { memset(legacy+to,0,36); }
            else {
                memcpy(legacy+to,current+from,record_bytes);
                if (version == 3 && df_ru32(current+from+8) == 9) { memset(legacy+to+48,0,32); }
            }
            from += 124; to += record_bytes;
        }
        memcpy(legacy+to,current+from,size-from-WORLD_WIRE_BASE-game_state()->world_state.map_count*20-stand-mount_bytes-(version < 6 ? MAGIC_WIRE_BYTES : 0)-(version < 5 ? STATE5_WIRE_BYTES : 0));
        to += size-from-WORLD_WIRE_BASE-game_state()->world_state.map_count*20-stand-mount_bytes-(version < 6 ? MAGIC_WIRE_BYTES : 0)-(version < 5 ? STATE5_WIRE_BYTES : 0);
        legacy_word(legacy+8,version); legacy_word(legacy+24,version); legacy_word(legacy+12,to-24);
        hash = 2166136261u;
        for (i = 24; i < to; i++) { hash = (hash ^ legacy[i])*16777619u; }
        legacy_word(legacy+16,hash);
        check_expect(fs_create("gfall\\saves\\S0003.SAV") && fs_append(legacy,to),"write an independent version-2/version-3 save fixture");
        fs_finish();
        check_expect(save_read(3) && game_state()->version == STATE_VERSION && character_state()->gold == 731,
                     "the previous GFALL schema upgrades without losing the character");
        spell_count = spell_rows(inventory_book(),spells,SPELLBOOK_MOST);
        check_expect(game_state()->equipped[17] && spell_count > 0,
                     "upgrading materialises equipment and starting spells once");
        check_expect(save_write(3) && save_read(3) && spell_rows(inventory_book(),spells,SPELLBOOK_MOST) == spell_count,
                     "resaving an upgraded session does not duplicate spells");
        check_expect(object_at(spells[0])->name[0] && object_at(spells[0])->spell_icon >= 0 && object_at(spells[0])->spell_icon < 69,
                     "older owned spell records acquire their standard editable name and icon");
    }
}

static void check_dead_save(const df_u8 *current, df_u32 size)
{
    static df_u8 dead[131072];
    df_u32 hash, i;
    int health;
    if (size > sizeof(dead)) { return; }
    memcpy(dead,current,size);
    /* Wire header, version/ready, name, race/sex/class, attributes, skills. */
    legacy_word(dead+24+8+NAME_LEN+(3+ATTRS+SKILLS)*4,0);
    hash = 2166136261u;
    for (i = 24; i < size; i++) { hash = (hash ^ dead[i])*16777619u; }
    legacy_word(dead+16,hash);
    check_expect(fs_create("gfall\\saves\\S0003.SAV") && fs_append(dead,size),"write a checksum-valid dead save from the old writer");
    fs_finish();
    health = character_state()->health;
    check_expect(!save_read(3) && strstr(save_error(),"dead") && character_state()->health == health,
                 "old dead saves are rejected without replacing the running character");
}

/* Every row is found by its id at its own row: the id index (objects.c) agrees with the rows. */
static int object_index_agrees(void)
{
    int i;

    for (i = 0; i < object_span(); i++) {
        if (object_row(i)->id && object_at(object_row(i)->id) != object_row(i)) { return 0; }
    }
    return 1;
}

/* The id index through additions past its growth, removals from the middle of its probe chains, and a save's reload (rows written without it, then indexed at the first find). */
#define INDEX_TEST_REMOVE_EVERY 3
#define INDEX_TEST_MORE 300
/* Gold added to the purse in the pack-weight check, in weight units. */
#define PACK_TEST_GOLD_WEIGHT 4
static void check_object_index(int first, int records)
{
    static df_u32 gone[1024];
    df_u32 before, kept;
    int i, removed;

    check_expect(object_index_agrees(), "object index: a row was not found by its id after the store grew");
    removed = 0; kept = 0;
    for (i = first; i < records && removed < (int)(sizeof(gone)/sizeof(gone[0])); i += INDEX_TEST_REMOVE_EVERY) {
        df_u32 id = object_row(i)->id;

        if (!id || object_row(i)->type != RECORD_CONTAINER || inventory_rows(id, -1, 0, 0) || !object_delete(id)) { continue; }
        gone[removed++] = id;
    }
    check_expect(removed > 100, "object index: the fixture's empty containers could not be removed");
    for (i = 0; i < removed; i++) { if (object_at(gone[i])) { kept++; } }
    check_expect(!kept && object_index_agrees(), "object index: a removed id is still found, or a kept row was lost with it");
    for (i = 0; i < INDEX_TEST_MORE; i++) { if (!object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 2)) { break; } }
    check_expect(i == INDEX_TEST_MORE && object_index_agrees(), "object index: rows added into freed slots are not all found");
    before = object_serial();
    (void)object_at(object_row(0)->id);
    check_expect(object_serial() == before, "object serial: a read moved it");
    (void)object_edit(object_row(0)->id);
    check_expect(object_serial() != before, "object serial: handing a row out to be edited did not move it");
    before = object_serial();
    kept = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 2);
    check_expect(kept && object_serial() != before, "object serial: a new row did not move it");
    before = object_serial();
    check_expect(object_delete(kept) && object_serial() != before && !object_at(kept), "object serial: a removal did not move it");
    check_expect(save_write(3) && save_read(3) && object_index_agrees(), "object index: rows read from a save are not all found by id");
    {
        /* The frame's pack weight is kept between changes: it must follow a new item, the purse and a removal at once. */
        df_u32 pack = game_state()->inventory_id, item;
        int was = inventory_pack_weight(), gold = character_state()->gold;

        item = item_create(pack, ITEM_GROUP_WEAPON, 5, 0);
        check_expect(item && inventory_pack_weight() > was && inventory_pack_weight() == inventory_weight(pack), "pack weight: a new item was not weighed");
        character_state()->gold += GOLD_PER_WEIGHT * PACK_TEST_GOLD_WEIGHT;
        check_expect(inventory_pack_weight() == inventory_weight(pack) && inventory_pack_weight() > was + PACK_TEST_GOLD_WEIGHT - 1, "pack weight: the purse was not weighed");
        character_state()->gold = gold;
        check_expect(object_delete(item) && inventory_pack_weight() == was, "pack weight: a removed item is still weighed");
    }
}

static void check_object_capacity(void)
{
    const df_u32 place = 0x40004f7du, thing = 0x08003bd8u;
    const int records = 2300;
    df_u32 corpse, original, added, id;
    int i, used;

    used = 0;
    for (i = 0; i < object_span(); i++) { if (object_row(i)->id) { used++; } }
    for (i = used; i < records; i++) {
        if (!object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1)) { break; }
    }
    check_expect(i == records, "the object store grows past the former 2,048-slot limit");
    if (i != records) { return; }
    original = object_row(255)->id;
    added = object_row(records-1)->id;
    corpse = loot_container(place, thing, 0, 0, 0, 6);
    check_expect(corpse && inventory_rows(corpse, -1, 0, 0) > 0,
                 "a new corpse gets loot with thousands of objects already present");
    id = item_create(added, ITEM_GROUP_WEAPON, 5, 0);
    check_expect(save_write(3) && save_read(3) && object_at(original) &&
                 object_at(added) && object_at(id) && object_at(id)->parent == added &&
                 loot_container_find(place, thing) == corpse && inventory_rows(corpse, -1, 0, 0) > 0,
                 "a save keeps legacy slots, new object ownership and corpse loot past the old limit");
    check_object_index(used, records);
}

static void check_aimed_save(void)
{
    MoveIn input = {0};
    MotionState before;
    int sign;

    move_capture(&before);
    move_place(0, WALK_EYE, 0, 0);
    input.view_mode = 1;
    input.region = STEER_CENTRE;
    input.dt = 1.0f/60.0f;
    for (sign = -1; sign <= 1; sign += 2) {
        input.mouse_dy = sign * (game_config()->reverse_y ? 2 : -2) * PITCH_LIMIT;
        move_frame(0, &input);
        state_capture_motion();
        check_expect(game_state()->pitch == sign * PITCH_LIMIT &&
                     game_state()->motion.pitch == sign * PITCH_LIMIT,
                     "mouselook and the captured motion reach the current pitch limit");
        magic_state()->recall.valid = 1;
        magic_state()->recall.place = 0x40004f7du;
        magic_state()->recall.pitch = -sign * PITCH_LIMIT;
        check_expect(save_write(3) && save_read(3) &&
                     game_state()->pitch == sign * PITCH_LIMIT &&
                     game_state()->motion.pitch == sign * PITCH_LIMIT &&
                     magic_state()->recall.pitch == -sign * PITCH_LIMIT,
                     "steep aim and a steep Recall anchor survive saving and loading");
    }
    check_expect(save_read(1), "restore the save before testing object capacity");
    move_restore(&before);
}

static void check_disk(const char *root)
{
    FsFile *file;
    df_u32 size, id;
    int roll;
    static df_u8 data[131072];
    ClassInfo custom;

    /* The filesystem's executable directory is build/ for this test only. */
    fs_set_root("build/ARENA2");
    id = item_create(game_state()->inventory_id, 3, 17, 0);
    state_pose(12.5f, 82.0f, -400.25f, 700, -40);
    character_state()->gold = 731;
    character_state()->bio_resist_disease = -5; character_state()->bio_resist_magic = -5; character_state()->bio_to_hit_against = 5; character_state()->bio_resist_poison = -10; character_state()->bio_fatigue = 5;
    character_state()->health -= 3;
    options_set_flags(3);
    options_set_mouse(1);
    /* Standing goes through the save too: a reputation, a legal standing and a price (people and law, slice 1). */
    faction_change_reputation(faction_def(5)->id, 7);
    region_add_legal(17, -4);
    standing_state()->price[17] = 1230;
    /* A membership, a crime count and an invitation go through it too (slice 9). */
    {
        GuildStep joined;

        guilds_clear();
        guild_join(2, 41, 777u, &joined);
        guild_find_faction(41)->rank = 3;
        guilds_state()->thieves_count = 5;
        guilds_state()->brotherhood_invite = 99999u;
    }
    /* The ship's way back goes through the save too. */
    world_where()->ship.valid = 1; world_where()->ship.where.region = 17; world_where()->ship.where.index = 3; world_where()->ship.x = 12.5f; world_where()->ship.yaw = 700;
    /* The capture a save follows: the counts of the keep's and the automap's rows (the rows stay where they are and are written from there). */
    state_capture_world(); world_where()->map_count = automap_count();
    check_capture(&g_saved);
    { static df_u8 quest_bytes[TEST_QUEST_BUFFER]; g_saved.state.quest_len = quest_pack(quest_bytes, TEST_QUEST_BUFFER); }
    check_expect(save_write(1), "write an GFALL session");
    check_expect(fs_exists("gfall\\saves\\S0001.SAV"), "saves live in gfall/saves");
    check_expect(!fs_exists("saves\\S0001.SAV"), "GFALL does not use GFALL's saves folder");
    roll = random_range(0, 999);
    state_clear();
    check_expect(save_read(1), "load after clearing the live session");
    check_expect(check_matches(&g_saved),
                 "every serialized field survives a disk round trip");
    check_expect(guild_find_faction(41) && guild_find_faction(41)->rank == 3 && guilds_state()->thieves_count == 5 && guilds_state()->brotherhood_invite == 99999u,
                 "guilds: a membership and the counts survive a save");
    check_expect(options_flags() == 3 && options_mouse() == 1, "saved control and HUD settings are live after loading");
    check_expect(faction_rep(faction_def(5)->id) >= 7 && region_legal(17) == -4 && region_price(17) == 1230,
                 "standing: reputation, legal standing and prices survive a save");
    check_expect(random_range(0, 999) == roll && object_at(id),
                 "save/load retains random continuation and item identity");

    file = fs_open_beside("gfall\\saves\\S0001.SAV");
    if (file) {
        size = fs_size(file);
        check_expect(size < sizeof(data) && fs_read_at(file,0,data,size),"read the current inventory save as a legacy fixture source");
        fs_close(file);
        check_legacy_save(data,size);
        check_expect(save_read(1),"return to the unmodified current save after migration");
        check_dead_save(data,size);
    }
    check_entry_memory_saved();
    check_session_start();
    check_hidden_enchanted();

    check_expect(fs_make_dir("gfall\\saves\\S0001.TMP"), "block a temporary write with a directory");
    character_state()->gold = 1;
    check_expect(!save_write(1), "a failed temporary write is reported");
    check_expect(fs_remove_dir("gfall\\saves\\S0001.TMP"), "remove the write-failure fixture");
    check_expect(save_read(1) && character_state()->gold == 731, "a failed write preserves the previous save");

    /* A different character and custom class cannot overwrite slot one's state. */
    custom = *class_at(0);
    df_copy(custom.name, "Test Career", 16);
    custom.forbidden_materials = 0x246;
    custom.resistance = 0x55;
    class_set(18, &custom);
    character_state()->klass = 18;
    df_copy(character_state()->name, "Second Character", NAME_LEN);
    check_expect(state_begin() && save_write(2), "save an independent custom character");
    class_clear();
    check_expect(save_read(2), "a saved career does not depend on loaded class tables");
    check_expect(class_at(18) && class_at(18)->forbidden_materials == 0x246 &&
                 game_state()->career.resistance == 0x55, "custom restrictions survive loading");
    check_expect(save_read(1), "reload the first character independently");
    check_expect(check_matches(&g_saved),
                 "a second character has not changed the first save");

    file = fs_open_beside("gfall\\saves\\S0001.SAV");
    check_expect(file != 0, "open the actual save for corruption tests");
    if (file) {
        size = fs_size(file);
        check_expect(size < sizeof(data) && fs_read_at(file, 0, data, size), "read save test bytes");
        fs_close(file);
        data[size - 1] ^= 1;
        check_expect(fs_create("gfall\\saves\\S0003.SAV") && fs_append(data, size), "write damaged fixture");
        fs_finish();
        check_expect(!save_read(3), "checksum detects payload corruption");
        check_expect(check_matches(&g_saved),
                     "damaged file cannot partly replace the live session");
        data[size - 1] ^= 1;
        data[8] = STATE_VERSION + 1;
        check_expect(fs_create("gfall\\saves\\S0003.SAV") && fs_append(data, size), "write future version fixture");
        fs_finish();
        check_expect(!save_read(3), "unknown GFALL save version is explicitly rejected");
        check_expect(fs_create("gfall\\saves\\S0003.SAV") && fs_append(data, 12), "write truncated fixture");
        fs_finish();
        check_expect(!save_read(3), "truncated header is rejected");
    }
    check_expect(!save_write(0) && !save_read(10000), "save slots cannot escape their numeric names");
    check_expect(fs_move("gfall\\saves\\S0001.SAV", "gfall\\saves\\S0001.SAV.OLD"), "stage interrupted replacement");
    check_expect(save_read(1), "Win98 interrupted replacement recovers the previous save");
    check_expect(save_write(1), "replace a save with a verified new file");
    check_aimed_save();
    check_object_capacity();
    fs_delete("gfall\\saves\\S0001.SAV");
    fs_delete("gfall\\saves\\S0001.SAV.OLD");
    fs_delete("gfall\\saves\\S0002.SAV");
    fs_delete("gfall\\saves\\S0003.SAV");
    fs_remove_dir("gfall\\saves");
    fs_remove_dir("gfall");
    fs_set_root(root);
    /* Standard tables were intentionally removed above; restore only the used row. */
    class_set(g_initial.state.who.klass, &g_initial.state.career);
    check_restore(&g_initial);
}

/* A long campaign (docs/game.md, Saves): far more keep rows than the old 512 and automap rows than the old 8192 go through a save and a load, and what the quests pack takes the room it needs. */
#define LONG_KEEP_ROWS 3000
#define LONG_MAP_ROWS 20000
#define LONG_MAP_PER_PLACE 100
static void check_long_campaign(void)
{
    int i, same;
    KeepKey key;
    Keep *row;
    AutomapRow seen;

    keep_clear(); automap_clear();
    for (i = 0; i < LONG_KEEP_ROWS; i++) {
        key.place = 0x40000000u + (df_u32)i; key.thing = 1u + (df_u32)(i % 7);
        row = keep_get(key, KEEP_MOVER);
        check_expect(row != 0, "long campaign: a keep row could not be made");
        if (!row) { return; }
        row->at_end = (df_u8)(i & 1); row->lock = i;
    }
    for (i = 0; i < LONG_MAP_ROWS; i++) {
        seen.place = 1u + (df_u32)(i / LONG_MAP_PER_PLACE); seen.mesh = (df_u32)i; seen.x = i; seen.y = -i; seen.z = i * 2;
        check_expect(automap_put(&seen), "long campaign: an automap row could not be made");
    }
    state_capture_world(); world_where()->map_count = automap_count();
    check_expect(game_state()->world_count == LONG_KEEP_ROWS && world_where()->map_count == LONG_MAP_ROWS, "long campaign: the counts are not the rows held");
    check_expect(save_write(7), "long campaign: a save with many rows was refused");
    keep_clear(); automap_clear();
    check_expect(save_read(7), "long campaign: a save with many rows did not load");
    check_expect(state_restore_world(), "long campaign: the keep rows were not restored");
    world_restore();
    check_expect(keep_count() == LONG_KEEP_ROWS && automap_count() == LONG_MAP_ROWS, "long campaign: rows were lost in the save");
    same = 1;
    for (i = 0; i < LONG_KEEP_ROWS && same; i++) {
        key.place = 0x40000000u + (df_u32)i; key.thing = 1u + (df_u32)(i % 7);
        row = keep_find(key);
        same = row && row->lock == i && row->at_end == (i & 1);
    }
    check_expect(same, "long campaign: a keep row came back different");
    same = 1;
    for (i = 0; i < LONG_MAP_ROWS && same; i++) {
        /* The rows come back in the order they were made (place, then mesh). */
        const AutomapRow *got = automap_at(i);
        same = got && got->place == 1u + (df_u32)(i / LONG_MAP_PER_PLACE) && got->mesh == (df_u32)i && got->x == i && got->y == -i && got->z == i * 2;
    }
    check_expect(same, "long campaign: an automap row came back different");
    keep_clear(); automap_clear();
    state_capture_world(); world_where()->map_count = 0;
}

/* A save that cannot be finished (the host's file size limit stands for a full disk): it says so, leaves no half-written file, and the slot keeps what it had. */
#define FULL_DISK_LIMIT 50000
#define FULL_DISK_SLOT 8
static void check_full_disk(void)
{
    struct rlimit was, small;
    int before;

    character_state()->gold = 4242;
    check_expect(save_write(FULL_DISK_SLOT), "full disk: the first save was refused");
    character_state()->gold = 5151;
    getrlimit(RLIMIT_FSIZE, &was);
    small = was; small.rlim_cur = FULL_DISK_LIMIT;
    signal(SIGXFSZ, SIG_IGN);
    setrlimit(RLIMIT_FSIZE, &small);
    before = save_write(FULL_DISK_SLOT);
    setrlimit(RLIMIT_FSIZE, &was);
    check_expect(!before, "full disk: a write that could not finish was reported as saved");
    check_expect(strstr(save_error(), "disk is full") != 0, "full disk: the message does not say the disk is full");
    check_expect(!fs_exists("gfall\\saves\\S0008.TMP"), "full disk: a half-written file was left behind");
    check_expect(save_read(FULL_DISK_SLOT) && character_state()->gold == 4242, "full disk: the slot did not keep its previous save");
}

/* A pile's contents as one number, whatever the object ids: what is in it and how it is. */
static df_u32 pile_sum(df_u32 container)
{
    df_u32 sum = 0u;
    int i;

    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *o = object_row(i);

        if (o->id && o->parent == container) {
            sum = seed_mix(sum, (df_u32)(o->group * 1000 + o->index));
            sum = seed_mix(sum, (df_u32)(o->material * 100000 + o->count));
            sum = seed_mix(sum, (df_u32)(o->value + o->condition * 7 + o->color));
        }
    }
    return sum;
}

static void pile_drop(df_u32 container)
{
    int i;

    for (i = 0; i < object_span(); i++) {
        if (object_row(i)->id && object_row(i)->parent == container) { object_delete(object_row(i)->id); }
    }
    object_delete(container);
}

/* Place state (docs/gfall-place-state.md): a pile is a function of saved numbers. Opened, thrown away and opened again after the stream has moved on, it is the same pile; another thing, another place or another epoch gives another. */
#define PILE_PLACE 0x40000123u
#define PILE_THING 77u
#define PILE_TABLE 3
#define PILE_STREAM_SPENT 37
static void check_place_seeds(void)
{
    df_u32 first, again, other_thing, other_place, other_epoch, same_later, id;
    int i;

    check_restore(&g_initial); character_state()->level = 6;
    id = loot_container(PILE_PLACE, PILE_THING, 0, 0, 0, PILE_TABLE);
    check_expect(id != 0, "place seeds: a pile could not be made");
    first = pile_sum(id);
    pile_drop(id);
    for (i = 0; i < PILE_STREAM_SPENT; i++) { random_range(0, 1000); }
    id = loot_container(PILE_PLACE, PILE_THING, 0, 0, 0, PILE_TABLE);
    again = pile_sum(id);
    check_expect(first == again && first != 0u, "place seeds: a pile opened again after the stream moved on is not the same pile");
    pile_drop(id);
    id = loot_container(PILE_PLACE, PILE_THING + 1u, 0, 0, 0, PILE_TABLE); other_thing = pile_sum(id); pile_drop(id);
    id = loot_container(PILE_PLACE + 1u, PILE_THING, 0, 0, 0, PILE_TABLE); other_place = pile_sum(id); pile_drop(id);
    check_expect(other_thing != first && other_place != first, "place seeds: another thing or another place gave the same pile");
    /* A place's seeds are frozen at its first entry: an epoch later (within the grace) it is the same pile. */
    state_pass_minutes(PLACE_EPOCH_DAYS * MINUTES_PER_DAY);
    id = loot_container(PILE_PLACE, PILE_THING, 0, 0, 0, PILE_TABLE); same_later = pile_sum(id); pile_drop(id);
    check_expect(same_later == first, "place seeds: a place within its grace gave another pile");
    /* Left for more than the grace, its row is swept and the next entry is a new roll. */
    state_pass_minutes(PLACE_EPOCH_DAYS * MINUTES_PER_DAY * (PLACE_GRACE_EPOCHS + 1));
    id = loot_container(PILE_PLACE, PILE_THING, 0, 0, 0, PILE_TABLE); other_epoch = pile_sum(id); pile_drop(id);
    check_expect(other_epoch != first, "place seeds: a swept place gave the same pile");
    check_expect(seed_mix(1u, 2u) == seed_mix(1u, 2u) && seed_mix(1u, 2u) != seed_mix(2u, 1u) && seed_mix(0u, 0u) != 0u, "place seeds: the mix is not a function of its words in order");
}

/* The sweep (docs/gfall-place-state.md, 3 and 4): a place left for more than its grace is cleaned of its keep rows and piles and row, one sweep however many days pass, never the place the player is in, and a full table drops the oldest that is not. */
#define SWEEP_PLACE_A 0x40000201u
#define SWEEP_PLACE_B 0x40000202u
static int place_has_things(df_u32 place)
{
    int i, found = 0;

    for (i = 0; i < keep_count(); i++) { if (keep_at(i)->key.place == place) { found = 1; } }
    for (i = 0; i < object_span(); i++) { if (object_row(i)->id && object_row(i)->place_key == place) { found = 1; } }
    return found;
}
static void place_dirty(df_u32 place)
{
    KeepKey key;
    Keep *row;

    key.place = place; key.thing = 9u;
    row = keep_get(key, KEEP_MOVER);
    if (row) { row->at_end = 1; }
    loot_container(place, 5u, 0, 0, 0, PILE_TABLE);
}
static void check_place_sweep(void)
{
    df_u32 day = MINUTES_PER_DAY * PLACE_EPOCH_DAYS;
    int i, base;

    check_restore(&g_initial); keep_clear(); character_state()->level = 4;
    /* Other suites may have left rows; the counts below are against what is there. */
    state_pass_minutes(day * 20u);
    base = game_state()->places;
    place_dirty(SWEEP_PLACE_A);
    check_expect(place_has_things(SWEEP_PLACE_A) && game_state()->places == base + 1 && place_roll_level(SWEEP_PLACE_A) == 4, "place sweep: a place entered has no row, things or level");
    /* The level is the one it was entered at, whatever the player becomes. */
    character_state()->level = 9;
    check_expect(place_roll_level(SWEEP_PLACE_A) == 4, "place sweep: a place's roll level followed the player");
    /* Within its grace, left: it stays. */
    place_leave(SWEEP_PLACE_A);
    state_pass_minutes(day);
    check_expect(place_has_things(SWEEP_PLACE_A) && game_state()->places == base + 1, "place sweep: a place within its grace was swept");
    /* Past it, one sweep however many days a long rest spans. */
    state_pass_minutes(day * 5u);
    check_expect(!place_has_things(SWEEP_PLACE_A) && game_state()->places == base, "place sweep: a place left for more than its grace was kept");
    /* The place the player is in is not swept, however long they wait; it is stamped when they leave. */
    place_dirty(SWEEP_PLACE_B);
    object_edit(WORLD_ROOT)->place_key = SWEEP_PLACE_B;
    state_pass_minutes(day * 4u);
    check_expect(place_has_things(SWEEP_PLACE_B), "place sweep: the place the player is in was swept");
    place_leave(SWEEP_PLACE_B);
    object_edit(WORLD_ROOT)->place_key = 0;
    state_pass_minutes(day);
    check_expect(place_has_things(SWEEP_PLACE_B), "place sweep: a place just left was swept at once");
    state_pass_minutes(day * 2u);
    check_expect(!place_has_things(SWEEP_PLACE_B), "place sweep: a place left past its grace was kept");
    /* A town's piles and a shop's kept goods go with the sweep too (someone grabbed them; the shop sold them on), after their grace. */
    loot_container(0xC0000900u, 3u, 0, 0, 0, -1); loot_container(0x80000044u, 5u, 0, 0, 0, -1);
    state_pass_minutes(day);
    check_expect(loot_container_find(0xC0000900u, 3u) && loot_container_find(0x80000044u, 5u), "place sweep: a shop's goods or a ground pile went within their grace");
    state_pass_minutes(day * 3u);
    check_expect(!loot_container_find(0xC0000900u, 3u) && !loot_container_find(0x80000044u, 5u), "place sweep: a shop's goods or a ground pile outlived their grace");
    /* Never swept: what is the player's own. */
    check_expect(game_state()->inventory_id != 0 && object_at(game_state()->inventory_id) != 0, "place sweep: the player's pack was swept");
    /* A full table drops the place left longest ago, never the one the player is in. */
    keep_clear();
    place_dirty(0x40001000u);
    for (i = 1; game_state()->places < PLACE_ROWS && i < PLACE_ROWS * 2; i++) { place_roll_level(0x40001000u + (df_u32)i); state_pass_minutes(1); }
    check_expect(game_state()->places == PLACE_ROWS, "place sweep: the table did not fill");
    place_dirty(0x40009000u);
    check_expect(game_state()->places == PLACE_ROWS && place_has_things(0x40009000u), "place sweep: a full table did not take a new place");
    check_expect(!place_has_things(0x40001000u), "place sweep: a full table did not drop the oldest place");
    keep_clear();
}

/* A shop's stock (docs/gfall-place-state.md, 4): the same shelf on every visit within an epoch, a new one when the epoch turns over, a place's own whatever the stream has spent. */
#define SHOP_PLACE 0xC0000042u
#define SHOP_TYPE_ALCHEMIST 0
#define SHOP_VARIANT 3
#define SHOP_QUALITY 10
static df_u32 shelf_once(df_u32 thing)
{
    df_u32 box, sum;

    box = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
    if (!box) { return 0u; }
    seed_stream_begin(thing_seed(SHOP_PLACE, thing));
    shelf_stock(box, SHOP_VARIANT, SHOP_QUALITY, SHOP_TYPE_ALCHEMIST, 0);
    seed_stream_end();
    sum = pile_sum(box);
    pile_drop(box);
    return sum;
}
static void check_vendor_seeds(void)
{
    df_u32 first, again, later;
    int i;

    check_restore(&g_initial); character_state()->level = 6;
    first = shelf_once(1u);
    for (i = 0; i < PILE_STREAM_SPENT; i++) { random_range(0, 1000); }
    again = shelf_once(1u);
    check_expect(first != 0u && first == again, "vendor seeds: a shelf stocked again after the stream moved on is not the same shelf");
    check_expect(shelf_once(2u) != first, "vendor seeds: another shelf held the same stock");
    state_pass_minutes(PLACE_EPOCH_DAYS * MINUTES_PER_DAY);
    later = shelf_once(1u);
    check_expect(later != first, "vendor seeds: the stock did not change when the epoch turned over");
}

void check_state(const char *root)
{
    check_capture(&g_initial);
    check_random();
    check_objects();
    check_validation();
    check_time();
    check_shelf();
    check_restore(&g_initial);
    check_market();
    check_market_screen();
    check_restore(&g_initial);
    check_bank();
    check_restore(&g_initial);
    check_bank_screen();
    check_bank_loans();
    check_bank_property();
    check_restore(&g_initial);
    check_lodging();
    check_restore(&g_initial);
    check_law();
    check_restore(&g_initial);
    check_law_guards();
    check_law_time_pass_hook();
    check_restore(&g_initial);
    check_talk();
    check_steal();
    check_names();
    check_guild();
    check_potion();
    check_spellshop();
    check_magicitem();
    check_quest();
    check_entry();
    check_talkwin();
    check_restore(&g_initial);
    check_restore(&g_initial);
    check_disk(root);
    check_long_campaign();
    check_full_disk();
    check_place_seeds();
    check_place_sweep();
    check_vendor_seeds();
}
