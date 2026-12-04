/* A buffer for what quest_pack makes in these tests (the save itself sizes its own). */
#define TEST_QUEST_BUFFER 65536
#include "game/dagger/play/people/guild.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include "check_quest.h"
#include "check_util.h"
#include "engine/platform/fs.h"
#include "game/dagger/formats/qbn.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/quests/internal.h"
#include "game/dagger/play/people/talk.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/formats/textrsc.h"
#include "game/dagger/play/character/curse.h"
#include "engine/core/mem.h"
#include "game/dagger/play/character/ailments.h"

static int g_said, g_asked;
static char g_text[200];

static int give_text(const char *quest, int message, int in_text_rsc, char *out, int cap)
{
    g_asked = message;
    (void)quest; (void)in_text_rsc; (void)cap;
    strcpy(out, "Well done.");
    return 10;
}

static void questor(int who) { quest_set_questor(who, 851, "Sir Test", "Wayrest"); }

static void take_say(const char *text) { g_said++; strncpy(g_text, text, sizeof(g_text) - 1); }

static int name_place(int slot, int index, int form, char *out, int cap) { (void)slot; (void)cap; strcpy(out, form >= 32 ? "Dungeon of Test" : "Test Tower"); return index + 1; }
static int name_person(int slot, int index, int form, char *out, int cap) { (void)slot; (void)cap; strcpy(out, form >= 32 ? "Wayrest" : "Sir Test"); return index + 1; }
static const char *where_now(void) { return "Testown"; }
static int g_in_rsc;
static int real_text(const char *quest, int message, int in_text_rsc, char *out, int cap)
{
    char file[16];

    g_in_rsc = in_text_rsc;
    if (in_text_rsc) { return textrsc_read(message, out, cap); }
    sprintf(file, "%s.QRC", quest);
    return textrsc_read_in(file, message, out, cap);
}

static int six_pixels(const char *text) { int n = 0; while (text[n]) { n++; } return n*6; }

/* The notes page: a copy is wrapped at 240 pixels into entries, each copy ends with a one-space entry, and a file over 32768 bytes loses its first lines. */
static void check_notes(void)
{
    static char text[200];
    int i, n, before;

    fs_delete(NOTES_FILE);
    check_expect(notes_load() == 0 && notes_entry(0)[0] == 0, "notes: a file that is not there has entries");
    for (i = 0; i < 99; i++) { text[i] = (char)('a'+i%26); if (i%9 == 8) { text[i] = ' '; } }
    text[99] = 0;
    check_expect(notes_copy(text, six_pixels), "notes: the copy was not written");
    n = notes_load();
    /* 99 characters at 6 pixels pass 240 at the 41st: a line of about 41, another of about 41 and the rest, then the one-space entry. */
    check_expect(n >= 3 && n <= 5 && notes_entry(n-1)[0] == ' ' && notes_entry(n-1)[1] == 0 && strlen(notes_entry(0)) < 60, "notes: the copy was not wrapped into lines and a separating entry");
    before = n;
    check_expect(notes_copy(text, six_pixels) && notes_load() == before*2, "notes: a second copy was not appended whole");
    for (i = 0; i < 400; i++) { notes_copy(text, six_pixels); }
    check_expect(notes_load() > 0, "notes: the file did not stay readable when it grew");
    {
        df_u32 size = 0;
        df_u8 *bytes = fs_read_beside(NOTES_FILE, &size);

        check_expect(bytes && size <= NOTES_TRIM_BYTES+300, "notes: the file was not trimmed from its front");
    }
    fs_delete(NOTES_FILE);
}

static int w_count(void) { return 5; }
static int w_location(int ordinal, LocationInfo *out)
{
    static const int type[5] = {0, 4, 10, 4, 1};
    static const char *const name[5] = {"Test Town", "Dungeon One", "Dungeon Two", "Dungeon Three", "Test Hamlet"};

    if (ordinal < 0 || ordinal > 4) { return 0; }
    memset(out, 0, sizeof(*out));
    strcpy(out->name, name[ordinal]); out->region = 17; out->index = 10 + ordinal; out->px = 100 + ordinal; out->py = 200; out->type = type[ordinal];
    return 1;
}
static void w_here(int *region, int *index, int *px, int *py) { *region = 17; *index = 10; *px = 100; *py = 200; }
static int w_region(int region, char *out, int cap) { (void)region; (void)cap; strcpy(out, "Test Province"); return 1; }
static int w_journey(int sx, int sy, int ex, int ey) { (void)sx; (void)sy; (void)ex; (void)ey; return 100; }
static int g_revealed[8], g_revealed_count;
static void w_reveal(int ordinal) { if (g_revealed_count < 8) { g_revealed[g_revealed_count++] = ordinal; } }
static int g_spawned, g_spawn_kind[16];
static df_u32 g_spawn_thing[16];
static int carried_by_player(df_u32 id)
{
    const ObjectInfo *o;

    o = object_at(id);
    return o && o->parent == game_state()->inventory_id;
}
static int g_went_region = -1, g_went_index = -1;
static int w_go(int region, int index) { g_went_region = region; g_went_index = index; return 1; }
static void w_here_out(int *region, int *index, int *px, int *py) { *region = 17; *index = 99; *px = 100; *py = 200; }
static int w_find_number(int number, int *region, int *index)
{
    /* The stub's locations: 50050 (a dungeon) lies under the outside the player is in, 50026 is the town beside it. */
    *region = 17;
    if (number == 50050) { *index = 10; return 1; }
    if (number == 50026) { *index = 11; return 1; }
    return 0;
}
static int w_pick_building(int region, int index, int type, int site, unsigned seed, int *block, int *record) { (void)region; (void)index; (void)type; (void)site; *block = 3 + (int)(seed % 2u) * 0; *record = 7; return 1; }
static int g_out;
static int w_outdoors(void) { return g_out; }
static int g_creatures;
static int g_sounds, g_sound_id;
static void count_sound(int id) { g_sounds++; g_sound_id = id; }
static GameState *game_state_edit(void) { return (GameState *)game_state(); }
static int w_creatures(void) { return g_creatures; }
static int g_site_mode = -1, g_site_value, g_site_none;
static const int a51_none[5] = {-1, -2, -2, -2, -2};
static int w_pick_site(int region, int index, int mode, int value, unsigned seed, int *block, int *record, int *faction)
{
    (void)region; (void)index; (void)seed;
    if (g_site_none) { return 0; }
    g_site_mode = mode; g_site_value = value;
    *block = 5; *record = 9; *faction = mode == 2 ? value : 4242;
    return 1;
}
static void w_person_name(int who, int faction, int female, char *out, int cap) { (void)who; (void)faction; (void)cap; strcpy(out, female ? "Lady Test" : "Sir Test"); }
static int w_marker_at(int marker, int record, unsigned seed, float *x, float *y, float *z)
{
    (void)seed;
    if (marker == 0 || (marker < 0 && record == 11)) { *x = 1000.0f; *y = 20.0f; *z = 2000.0f; return 1; }
    if (marker == 1 || (marker < 0 && record == 18)) { *x = 3000.0f; *y = 30.0f; *z = 4000.0f; return 1; }
    return 0;
}
static int g_floor, g_at_made;
static float g_at_x, g_at_z;
static df_u32 g_at_thing[8];
static int w_spawn_at(int kind, df_u32 thing, float x, float y, float z) { (void)kind; (void)y; if (!g_floor) { return 0; } g_at_x = x; g_at_z = z; if (g_at_made < 8) { g_at_thing[g_at_made] = thing; } g_at_made++; return 1; }
static df_u32 w_place_at(float x, float y, float z) { (void)x; (void)y; (void)z; return 0; }
static df_u32 g_pile_made;
static df_u32 w_place_item(void) { g_pile_made++; return 0; }
static int w_spawn(int kind, df_u32 thing) { if (g_spawned < 16) { g_spawn_kind[g_spawned] = kind; g_spawn_thing[g_spawned++] = thing; } return 1; }

static int g_rat_in_building, g_rat_clear;

static int rat_inside(int region, int index, int block, int record)
{
    return g_rat_in_building && region == 17 && index == 10 && block == 3 && record == 7;
}

static int rat_spawn(int kind, df_u32 thing)
{
    return g_rat_clear && w_spawn(kind, thing);
}

static void check_timed_rats(void)
{
    static const QuestWorld world = {
        .count = w_count, .location = w_location, .here = w_here,
        .pick_building = w_pick_building, .inside = rat_inside, .spawn_foe = rat_spawn
    };
    df_u32 minutes = game_state()->minutes;
    const QuestState *q;
    int i, slot;

    quest_reset();
    quest_set_world(&world);
    questor(5);
    g_spawned = g_rat_clear = g_rat_in_building = 0;
    slot = quest_start("M0C00Y14", 41);
    q = quest_at(slot);
    check_expect(q && !q->foe[0].placed && quest_foe_at_site(q, 0, 17, 10, 3, 7) &&
                 !quest_foe_at_site(q, 0, 17, 10, 3, 5),
                 "rat quest: reserve the timed foe's art only at the quest building");
    if (q) {
        game_state_edit()->minutes += 5;
        quest_run();
        check_expect(q->qbn.op[4].arg[4].value == 7 && !g_spawned,
                     "rat quest: the timer cannot spend an attempt outside the building");
        g_rat_in_building = 1;
        seed_stream_begin(0);
        quest_run();
        seed_stream_end();
        check_expect(q->qbn.op[4].arg[4].value == 7 && !q->foe[0].next && !g_spawned,
                     "rat quest: a blocked spawn cannot spend a wave or an actor key");
        g_rat_clear = 1;
        for (i = 0; i < 4; i++) {
            game_state_edit()->minutes += 5;
            seed_stream_begin(0);
            quest_run();
            seed_stream_end();
            check_expect(g_spawned == i + 1 && g_spawn_kind[i] == 0 &&
                         g_spawn_thing[i] == QUEST_FOE_THING(q->foe[0].number, i),
                         "rat quest: each timed wave should spawn a rat with its own key");
            quest_foe_killed(q->foe[0].number);
        }
        check_expect(q->qbn.op[4].arg[4].value == 3 && quest_state(slot, 1),
                     "rat quest: four successful kills should meet the objective");
    }
    quest_reset();
    quest_set_world(0);
    game_state_edit()->minutes = minutes;
}

static void check_timed_bats(void)
{
    static const QuestWorld world = {
        .count = w_count, .location = w_location, .here = w_here,
        .pick_building = w_pick_building, .inside = rat_inside, .spawn_foe = rat_spawn
    };
    static df_u8 saved[TEST_QUEST_BUFFER];
    const QuestState *q;
    LogSlot *entry;
    char log[768];
    df_u32 minutes = game_state()->minutes;
    int i, slot, spider_id = 0, len;

    quest_reset();
    quest_set_world(&world);
    quest_set_text(real_text);
    questor(5);
    g_spawned = g_rat_in_building = 0;
    g_rat_clear = 1;
    slot = quest_start("M0C00Y12", 41);
    if (quest_at(slot)) {
        spider_id = quest_at(slot)->qbn.id;
        quest_run();
        check_expect(!strcmp(logbook_slot(0)->name, "M0C00Y12"), "spider quest: write its own journal entry");
        quest_end(slot);
    }
    questor(5);
    slot = quest_start("M0B00Y15", 41);
    q = quest_at(slot);
    check_expect(q != 0, "bat quest: start the shipped infestation");
    if (q) {
        quest_run();
        entry = (LogSlot *)logbook_slot(0);
        check_expect(spider_id && q->qbn.id == spider_id && !strcmp(entry->name, "M0B00Y15") &&
                     logbook_text(log, sizeof(log)) > 0 && strstr(log, "rats or bats"),
                     "reusing the spider quest's id should display the active infestation entry");

        /* Reproduce the filename and a leftover entry from the previous occupant in an older save. */
        strcpy(entry->name, "M0C00Y12");
        entry->message[1] = 1010;
        entry->minutes[1] = minutes - 1;
        len = quest_pack(saved, sizeof(saved));
        check_expect(len > 0 && quest_unpack(saved, len) && quest_at(slot) &&
                     !strcmp(logbook_slot(0)->name, "M0B00Y15") && !logbook_slot(0)->message[1] &&
                     logbook_text(log, sizeof(log)) > 0 && strstr(log, "rats or bats"),
                     "older saves should recover the current journal text and discard stale entries");
        q = quest_at(slot);
    }
    if (q) {
        quest_set_state(slot, 5, 0);
        quest_set_state(slot, 6, 1); /* Choose the bat branch of this rat-or-bat quest. */
        g_rat_in_building = 1;
        for (i = 0; i < 10; i++) {
            int before = g_spawned;

            game_state_edit()->minutes += 3;
            seed_stream_begin(0);
            quest_run();
            seed_stream_end();
            if (g_spawned > before) {
                check_expect(g_spawn_kind[before] == 3, "bat quest: the bat branch spawns a giant bat");
                quest_foe_killed(q->foe[0].number);
            }
            if (i == 3) { check_expect(quest_state(slot, 1), "bat quest: four kills complete the kill objective"); }
        }
        check_expect(g_spawned == 7 && q->qbn.op[7].arg[4].value == 0 && q->qbn.foe[0].killed == 4,
                     "bat quest: the script can keep sending bats after the objective, up to seven in all");
    }
    quest_reset();
    quest_set_world(0);
    game_state_edit()->minutes = minutes;
}

static void (*g_answer)(int yes);
static int take_ask(const char *words, void (*answer)(int yes)) { g_answer = answer; strncpy(g_text, words, sizeof(g_text) - 1); return 1; }

/* A prince's scene as the game's stub: what it was shown and asked, and the answer the quest gave it. */
static char g_scene_code, g_scene_text[1024];
static int g_scene_ask, g_scene_count, g_scene_shows;
static void (*g_scene_answer)(int answer);
static int take_scene(char code, const char *words, int ask, void (*answer)(int answer))
{
    if (!g_scene_shows) { return 0; }
    g_scene_code = code; g_scene_ask = ask; g_scene_answer = answer; g_scene_count++;
    strncpy(g_scene_text, words, sizeof(g_scene_text) - 1);
    return 1;
}

static void put16(df_u8 *p, int v) { p[0] = (df_u8)v; p[1] = (df_u8)(v >> 8); }
static void put32(df_u8 *p, df_u32 v) { p[0] = (df_u8)v; p[1] = (df_u8)(v >> 8); p[2] = (df_u8)(v >> 16); p[3] = (df_u8)(v >> 24); }

/* An operand naming state n (negated or not), "always" (-1) or "none" (-2). */
static void put_arg(df_u8 *p, int value, int negate)
{
    p[0] = (df_u8)negate;
    put32(p + 1, value < 0 ? (df_u32)0x00000900u | (value == -1 ? 0xFFu : 0xFEu) : 0x900u | (df_u32)value);
    put16(p + 5, 9);
    put32(p + 7, (df_u32)value);
}

/* An operand that is a literal number. */
static void put_lit(df_u8 *p, int value)
{
    p[0] = 0; put32(p + 1, 0x12345678u); put16(p + 5, 0); put32(p + 7, (df_u32)value);
}

static void put_op(df_u8 *p, int opcode, int message, const int *args, const int *negate)
{
    int k;

    put16(p, opcode); put16(p + 81, message);
    for (k = 0; k < 5; k++) { put_arg(p + 6 + k * 15, args[k], negate ? negate[k] : 0); }
}

/* The two cure adventures, driven through the real $CUREWER and $CUREVAM files against the stub map (docs/curses.md 9.3; the decomp's curses-cures-and-dreams.md). */
static int person_who(const QuestState *q, int i) { return q->person[i].who; }
static void cure_begin(const char *name, int *slot)
{
    static const QuestWorld world = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, w_marker_at, w_spawn_at, w_place_at, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };

    quest_reset();
    quest_set_world(&world); quest_set_names(0); quest_set_text(real_text); quest_set_say(take_say); quest_set_ask(take_ask);
    g_spawned = 0; g_floor = 1;
    *slot = quest_begin(name, 0);
}

/* An item of the quest marked read, the way the pack's use of it does (flag 512). */
static void item_read(const QuestState *q, int n) { ((ObjectInfo *)object_at(q->item[n].object))->flags |= 512; }

/* Every attribute the cure tests start from. */
#define CURE_TEST_ATTRIBUTE 50

static void make_lycanthrope(void)
{
    CharacterState *who;
    int i;

    who = character_state();

    /* An empty pack and 50 gold: the earlier tests leave theirs full. */
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *o = object_row(i);
        df_u32 up;
        int hops;

        for (up = o->parent, hops = 0; o->id && up && up != game_state()->inventory_id && object_at(up) && hops < object_span(); hops++) { up = object_at(up)->parent; }
        if (o->id && up == game_state()->inventory_id && o->type == RECORD_ITEM) { inventory_unequip(o->id); object_delete(o->id); }
    }
    who->gold = 0;
    who->level = 5; who->max_health = 100; who->health = 100;
    for (i = 0; i < ATTRS; i++) { who->attribute[i] = CURE_TEST_ATTRIBUTE; state_base_attribute(i, CURE_TEST_ATTRIBUTE); }
    curse_state()->infection_kind = 0; curse_state()->disease = 0;
    curse_infect_lycanthropy(0);
    state_pass_minutes(4400);
}

/* The ops run in file order, so one event can take several runs to reach the end of its chain. */
static void settle(void) { int k; for (k = 0; k < 4; k++) { quest_run(); } }

static void check_cure_werewolf(void)
{
    const QuestState *q;
    int slot, gold, legal, region, here, px, py, strength;
    char log[2048];

    w_here(&region, &here, &px, &py);
    /* The yes road: the letter, the priest's choice, the alchemist's 1000 gold for the vial, the local, the child. */
    make_lycanthrope();
    check_expect(curse_is_lycanthrope(), "cure: no lycanthrope to cure");
    strength = CURE_TEST_ATTRIBUTE;
    cure_begin("$CUREWER", &slot);
    check_expect(slot >= 0, "cure: $CUREWER did not start");
    if (slot < 0) { return; }
    q = quest_at(slot);
    settle();
    check_expect(!(q->timer[1].flags & 64) && quest_state(slot, 9) == 0, "cure: the hunt began before the letter came");
    check_expect(inventory_transfer(q->item[0].object, game_state()->inventory_id), "cure: the letter could not go to the pack");
    settle();
    check_expect(quest_state(slot, 9) && (q->timer[1].flags & 64), "cure: the letter in the pack did not start the hunt's first timer");
    item_read(q, 0);
    settle();
    check_expect(quest_state(slot, 1) && logbook_slot(0) && logbook_slot(0)->used && logbook_slot(0)->message[0] == 1050, "cure: reading the letter did not log the hunter's threat (1050)");
    g_answer = 0;
    check_expect(quest_talk(person_who(q, 0), q->person[0].faction), "cure: the priest's talk was not taken");
    settle();
    check_expect(g_answer != 0 && quest_state(slot, 0), "cure: the priest did not ask (1030)");
    if (g_answer) { g_answer(1); }
    check_expect(quest_state(slot, 3) && !quest_state(slot, 4), "cure: yes to the priest did not set the yes state");
    settle();
    check_expect(logbook_slot(0)->message[1] == 1051, "cure: the yes road did not log 1051");
    /* The alchemist wants exactly 1000 gold: short, nothing is taken and the state is clear again; paid, the vial is given. */
    gold = character_state()->gold = 999;
    quest_talk(person_who(q, 3), q->person[3].faction);
    settle();
    check_expect(character_state()->gold == gold && !carried_by_player(q->item[1].object) && !quest_state(slot, 11) && !quest_state(slot, 12), "cure: 999 gold bought a vial, or the short state was left set");
    gold = character_state()->gold = 1000;
    quest_talk(person_who(q, 3), q->person[3].faction);
    settle();
    check_expect(character_state()->gold == 0 && carried_by_player(q->item[1].object), "cure: 1000 gold did not buy the vial of blood");
    quest_talk(person_who(q, 5), q->person[5].faction);
    settle();
    check_expect(quest_state(slot, 13) && logbook_slot(0)->message[2] == 1054, "cure: the local did not tell of the child (1054)");
    /* The blood to the child, yes: the cure, -10 legal, no reward but the words, the child hidden and a wereboar placed. */
    legal = region_legal(region);
    g_answer = 0;
    quest_talk(person_who(q, 1), q->person[1].faction);
    settle();
    check_expect(quest_state(slot, 8) && !carried_by_player(q->item[1].object) && g_answer != 0, "cure: the vial was not taken, or the child was not asked (1028)");
    check_expect(curse_is_lycanthrope(), "cure: the lycanthrope was cured before the answer");
    if (g_answer) { g_answer(1); }
    settle();
    check_expect(quest_state(slot, 14) && !curse_is_lycanthrope() && game_state()->base_attribute[ATTR_STR] == strength, "cure: yes to the child did not cure lycanthropy");
    check_expect(region_legal(region) == legal - 10, "cure: the cure did not cost 10 legal reputation");
    check_expect((q->qbn.person[1].flags & 0x800) && q->foe[1].placed, "cure: the child was not hidden or the wereboar not placed");
    check_expect(quest_at(slot) != 0 && !q->ended, "cure: the quest ended at the cure, but only the hunt's timer ends it");
    quest_foe_killed(q->foe[1].number);
    settle();
    check_expect(quest_state(slot, 17) && region_legal(region) == legal - 30, "cure: killing the wereboar did not cost another 20 legal reputation");
    /* The hunt: the first timer's end starts the second, whose end ends the quest. */
    (void)log;
    quest_reset(); quest_set_world(0);

    /* The no road: the priest's legend, the page and the map; nothing is cured. */
    make_lycanthrope();
    g_revealed_count = 0;
    cure_begin("$CUREWER", &slot);
    q = quest_at(slot);
    settle();
    inventory_transfer(q->item[0].object, game_state()->inventory_id);
    settle();
    item_read(q, 0);
    settle();
    g_answer = 0;
    quest_talk(person_who(q, 0), q->person[0].faction);
    settle();
    if (g_answer) { g_answer(0); }
    settle();
    check_expect(quest_state(slot, 4) && !quest_state(slot, 3) && logbook_slot(0)->message[1] == 1052, "cure: no to the priest did not set the no state and log 1052");
    check_expect(g_revealed_count >= 1, "cure: no to the priest did not show the hint dungeon");
    inventory_transfer(q->item[3].object, game_state()->inventory_id);
    settle();
    item_read(q, 3);
    settle();
    check_expect(quest_state(slot, 16) && logbook_slot(0)->message[2] == 1053, "cure: reading the page did not log 1053");
    check_expect(curse_is_lycanthrope(), "cure: the no road cured lycanthropy");
    quest_reset(); quest_set_world(0);
    ailments_cure(-1, 0);
    curse_cure_lycanthropy();
}


static void make_vampire(void)
{
    make_lycanthrope();
    curse_cure_lycanthropy();
    curse_infect_vampirism();
    state_pass_minutes(4400);
}

/* $CUREVAM up to the point where the player holds the token and the letter was read, the letter shown or not. */
static void vampire_to_vamp1(int *slot, int show_letter)
{
    const QuestState *q;

    make_vampire();
    cure_begin("$CUREVAM", slot);
    q = quest_at(*slot);
    if (!q) { return; }
    settle();
    inventory_transfer(q->item[0].object, game_state()->inventory_id);
    settle();
    item_read(q, 0);
    settle();
    g_answer = 0; g_revealed_count = 0;
    quest_talk(person_who(q, 0), q->person[0].faction);
    settle();
    if (show_letter) { if (g_answer) { g_answer(1); } } else if (g_answer) { g_answer(0); }
    settle();
}

static void check_cure_vampire(void)
{
    const QuestState *q;
    int slot, rep, gold_before, clan;

    /* The road to the bloodfather: the letter, vamp1 without the letter shown, the bracelet to vamp2, the bloodfather dead. */
    vampire_to_vamp1(&slot, 0);
    check_expect(slot >= 0 && curse_is_vampire(), "cure: $CUREVAM did not start for a vampire");
    if (slot < 0) { return; }
    q = quest_at(slot);
    check_expect(quest_state(slot, 3) && logbook_slot(0)->message[0] == 1050 && (q->timer[2].flags & 64), "cure: the letter did not log 1050 or start the hunt's first timer");
    check_expect(quest_state(slot, 9) && !quest_state(slot, 8), "cure: not showing the letter did not set the no state");
    check_expect(carried_by_player(q->item[1].object) && g_revealed_count >= 2 && (q->timer[0].flags & 64) && logbook_slot(0)->message[1] == 1051,
                 "cure: the bracelet was not given, both dungeons not shown, timer 0 not started or 1051 not logged");
    quest_talk(person_who(q, 1), q->person[1].faction);
    settle();
    check_expect(quest_state(slot, 16) && !carried_by_player(q->item[1].object) && logbook_slot(0)->message[2] == 1052, "cure: the bracelet to vamp2 did not take it and log 1052");
    clan = q->person[0].faction;
    rep = faction_rep(clan);
    check_expect(curse_is_vampire(), "cure: the vampire was cured before the bloodfather died");
    /* What a foe carries for its quest (op 39) is in its corpse when it dies, to be looted there; it used to be laid at the player's feet. */
    {
        QuestState *live = (QuestState *)q;
        df_u32 corpse = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1), thing = 0;
        int k;

        for (k = 0; k < q->qbn.n_item && !thing; k++) { if (q->item[k].object && object_at(q->item[k].object)) { thing = q->item[k].object; live->item[k].carrier = 1; } }
        check_expect(corpse && thing, "carried: the quest has no item to give its foe, or no corpse could be made");
        quest_foe_killed_in(q->foe[0].number, corpse);
        check_expect(!thing || (object_at(thing) && object_at(thing)->parent == corpse), "carried: what the foe carried is not in its corpse");
    }
    settle();
    check_expect(!curse_is_vampire() && faction_rep(clan) == rep - 20, "cure: the bloodfather's death did not cure vampirism and cost 20 reputation with vamp1's clan");
    check_expect(!quest_at(slot), "cure: the quest did not end with the bloodfather");
    quest_reset(); quest_set_world(0);

    /* Showing the letter to vamp1: they thank the player, hide, and there is no bracelet and no cure. */
    vampire_to_vamp1(&slot, 1);
    q = quest_at(slot);
    check_expect(q && quest_state(slot, 8) && !carried_by_player(q->item[1].object) && (q->qbn.person[0].flags & 0x800) && (q->qbn.person[1].flags & 0x800),
                 "cure: showing the letter did not hide vamp1 and vamp2 without a bracelet");
    quest_reset(); quest_set_world(0);

    /* Timer 0: if vamp2 is not reached in its 1 to 3 days, the clan is angry (-15 reputation with vamp1's clan) and they hide. */
    vampire_to_vamp1(&slot, 0);
    q = quest_at(slot);
    rep = faction_rep(q->person[0].faction);
    gold_before = character_state()->gold;
    state_pass_minutes(4300);
    settle();
    check_expect(quest_state(slot, 10) && faction_rep(q->person[0].faction) == rep - 15 && (q->qbn.person[0].flags & 0x800), "cure: timer 0 did not cost 15 reputation with vamp1's clan and hide them");
    (void)gold_before;
    quest_reset(); quest_set_world(0);
    ailments_cure(-1, 0);
    curse_cure_vampirism();
}

static void check_cures(void)
{
    check_cure_werewolf();
    check_cure_vampire();
}

/*
 * Op 72 makes the player ill (qcom.c 623: disease_infect(player_entity, ..., 1)): a quest made in memory with op 72 always on and a disease's number gives the player that
 * disease. It infected the place's first creature (target 0), or nobody; op 49's cure had the same target.
 */
#define INFECT_OP 72
#define CURE_OP 49
#define INFECT_DISEASE 3
#define INFECT_LEVEL 10
static void check_infect_op(void)
{
    static df_u8 file[1024];
    int infect[5] = {-1, 0, -2, -2, -2}, end[5] = {-1, -2, -2, -2, -2};
    int slot, level = character_state()->level, size = 0x80 + 2 * 87 + 8;

    memset(file, 0, sizeof(file));
    put16(file + 0x10 + 8 * 2, 2); put16(file + 0x10 + 9 * 2, 1);
    put16(file + 0x24 + 8 * 2, 0x80); put16(file + 0x24 + 9 * 2, 0x80 + 2 * 87);
    put16(file + 0x80 + 2 * 87, 0); put32(file + 0x80 + 2 * 87 + 4, 100u);
    put_op(file + 0x80, INFECT_OP, -1, infect, 0); put_lit(file + 0x80 + 6 + 15, INFECT_DISEASE);
    put_op(file + 0x80 + 87, 6, -1, end, 0);
    character_state()->level = INFECT_LEVEL;
    ailments_cure(-1, 0);
    quest_reset();
    slot = quest_start_bytes("TEST0072", file, size, 0);
    quest_run();
    check_expect(slot == 0 && ailments_has(-1, INFECT_DISEASE), "quest: op 72 did not make the player ill");
    /* Op 49 cures the player's diseases (qcom.c 421: spfx_cure_disease(player_entity, ...)), a pending infection with them; it cured the place's first creature. */
    quest_reset();
    memset(file, 0, sizeof(file));
    put16(file + 0x10 + 8 * 2, 2); put16(file + 0x10 + 9 * 2, 1);
    put16(file + 0x24 + 8 * 2, 0x80); put16(file + 0x24 + 9 * 2, 0x80 + 2 * 87);
    put16(file + 0x80 + 2 * 87, 0); put32(file + 0x80 + 2 * 87 + 4, 100u);
    put_op(file + 0x80, CURE_OP, -1, end, 0);
    put_op(file + 0x80 + 87, 6, -1, end, 0);
    curse_infect_vampirism();
    slot = quest_start_bytes("TEST0049", file, size, 0);
    quest_run();
    check_expect(slot == 0 && !ailments_has(-1, INFECT_DISEASE) && !curse_infected(), "quest: op 49 did not cure the player's disease and pending infection");
    ailments_cure(-1, 0);
    quest_reset();
    character_state()->level = level;
}

void check_quest(void)
{
    check_notes();
    check_infect_op();
    static Qbn q;
    static df_u8 file[4096];
    DIR *dir;
    struct dirent *entry;
    int files, bad, slot, i;
    char name[16];

    /* Every QBN in ARENA2 parses within the record tables, with the argument counts of COUNT.DAT. */
    files = 0; bad = 0;
    dir = opendir("daggerfall/DAGGER/ARENA2");
    while (dir && (entry = readdir(dir)) != 0) {
        size_t n;

        n = strlen(entry->d_name);
        if (n < 5 || strcmp(entry->d_name + n - 4, ".QBN") || n > 12) { continue; }
        memcpy(name, entry->d_name, n - 4); name[n - 4] = 0;
        files++;
        if (!qbn_load(name, &q)) { bad++; check_expect(0, name); }
    }
    if (dir) { closedir(dir); }
    check_expect(files == 232 && !bad, "quest: not every one of the 232 QBN files parsed");
    /* A quest read keeps nothing: the file is parsed by value and given back (every quest begun and every running quest of a loaded save read one, kept in the heap in use). */
    {
        df_u32 m0, t0, m1, t1;

        mem_stats(&m0, &t0);
        bad = !qbn_load("M0B00Y00", &q);
        mem_stats(&m1, &t1);
        check_expect(!bad && m1 == m0 && t1 == t0, "quest: a quest's QBN read was kept, not given back");
    }
    /* M0B00Y00 as the document decodes it: one item, one person, two places, one timer, three foes, twelve states, twenty ops. */
    check_expect(qbn_load("M0B00Y00", &q) && q.n_item == 1 && q.n_person == 1 && q.n_place == 2 && q.n_timer == 1 && q.n_foe == 3 && q.n_state == 12 && q.n_op == 20,
                 "quest: M0B00Y00 is not 1 item, 1 person, 2 places, 1 timer, 3 foes, 12 states and 20 ops");
    check_expect(q.item[0].flags == 2 && q.item[0].symbol == qbn_hash("reward") && q.person[0].kind == 21 && q.person[0].symbol == qbn_hash("questgiver") &&
                 q.place[0].scope == 2 && q.place[0].symbol == qbn_hash("mondung") && q.timer[0].flags == 0x11 && q.timer[0].type == 2 && q.timer[0].hash == qbn_hash("1stparton") &&
                 q.foe[0].type == 9 && q.foe[1].type == 14 && q.foe[2].type == 4,
                 "quest: M0B00Y00's resources are not the ones the document names");
    check_expect(q.op[0].opcode == 12 && q.op[1].opcode == 23 && q.op[1].arg[1].value == 1030 && q.op[2].opcode == 34 && q.op[18].opcode == 6 && q.op[19].opcode == 6 &&
                 qbn_hash("reward") == 6932 && qbn_hash("questgiver") == 115084 && q.state[3].hash == qbn_hash("1stparton"),
                 "quest: M0B00Y00's ops are not 12, 23, 34 ... 6, 6, or the hashes are not 6932 and 115084");
    /* A quest built in memory: S0 set by a random pick of itself, S1 = S0 and not S2, a message when S1, the end when S1. */
    memset(file, 0, sizeof(file));
    put16(file + 0x10 + 8 * 2, 4); put16(file + 0x10 + 9 * 2, 3);
    put16(file + 0x24 + 8 * 2, 0x80); put16(file + 0x24 + 9 * 2, 0x80 + 4 * 87);
    for (i = 0; i < 3; i++) { put16(file + 0x80 + 4 * 87 + i * 8, i); put32(file + 0x80 + 4 * 87 + i * 8 + 4, (df_u32)(100 + i)); }
    {
        int a34[5] = {-1, 0, 0, -2, -2}, a52[5] = {1, 0, 2, -2, -2}, n52[5] = {0, 0, 1, 0, 0}, a51[5] = {1, -2, -2, -2, -2}, a6[5] = {1, -2, -2, -2, -2};

        put_op(file + 0x80, 34, -1, a34, 0);
        put_op(file + 0x80 + 87, 52, -1, a52, n52);
        put_op(file + 0x80 + 174, 51, 1030, a51, 0);
        put_op(file + 0x80 + 261, 6, -1, a6, 0);
    }
    check_expect(qbn_parse(file, 0x80 + 4 * 87 + 3 * 8, &q) && q.n_op == 4 && q.n_state == 3 && q.op[1].argc == 5 && q.op[1].arg[2].negate == 1, "quest: the quest made in memory did not parse");
    /* Run it as a started quest: the file path needs a file, so the slot is made from the parsed bytes by writing it where qbn_load reads (a test file beside ARENA2). */
    quest_set_text(give_text); quest_set_say(take_say);
    quest_reset();
    questor(1);
    slot = quest_start("M0B00Y00", 8);
    questor(2);
    check_expect(slot == 0 && quest_at(0)->qbn.id == 1 && quest_at(0)->qbn.faction == 8 && quest_start("M0B00Y00", 8) == 1 && quest_at(1)->qbn.id == 2, "quest: started quests did not get ids 1 and 2 and the faction");
    g_said = 0;
    quest_run();
    {
        int set6, set7, set8;

        /* Op 2 picks one of S9, S10 (three times), once. */
        set6 = quest_state(0, 9) + quest_state(0, 10);
        check_expect(set6 == 1, "quest: op 34 did not set exactly one of its given states");
        set7 = quest_state(0, 9); set8 = quest_state(0, 10);
        quest_run(); quest_run();
        check_expect(quest_state(0, 9) == set7 && quest_state(0, 10) == set8, "quest: op 34 ran again after its once");
    }
    /* An op 52 with an unused operand is not held false by it; op 51 says its message once; op 6 ends the quest. */
    quest_end(1);
    quest_end(0);
    g_said = 0; g_asked = -1;
    slot = quest_start_bytes("TEST0001", file, 0x80 + 4 * 87 + 3 * 8, 0);
    check_expect(slot == 0, "quest: the quest made in memory did not start");
    quest_run();
    check_expect(g_said == 1 && g_asked == 1006 && !strcmp(g_text, "Well done.") && !quest_at(0), "quest: S1 = S0 and not S2 did not say its message once and end the quest");
    /* Step 9's first ops in a quest made in memory: 29 asks yes or no and the answer sets a state, 65 changes the region's legal reputation once when that state is set, 80 says its message
     * while its state is set, and 82 lets a person's talk pass while set. */
    {
        static df_u8 f2[4096];
        int a29[5] = {-1, 1, 2, -2, -2}, a65[5] = {1, 0, -2, -2, -2}, a80[5] = {2, -2, -2, -2, -2}, a6[5] = {1, -2, -2, -2, -2};
        int before;

        quest_end(0);
        memset(f2, 0, sizeof(f2));
        put16(f2 + 0x10 + 8 * 2, 4); put16(f2 + 0x10 + 9 * 2, 3);
        put16(f2 + 0x24 + 8 * 2, 0x80); put16(f2 + 0x24 + 9 * 2, 0x80 + 4 * 87);
        for (i = 0; i < 3; i++) { put16(f2 + 0x80 + 4 * 87 + i * 8, i); put32(f2 + 0x80 + 4 * 87 + i * 8 + 4, (df_u32)(100 + i)); }
        put_op(f2 + 0x80, 29, 1040, a29, 0);
        put_op(f2 + 0x80 + 87, 65, -1, a65, 0); put_lit(f2 + 0x80 + 87 + 6 + 15, -5);
        put_op(f2 + 0x80 + 174, 80, 1041, a80, 0);
        put_op(f2 + 0x80 + 261, 6, -1, a6, 0);
        quest_set_ask(take_ask); g_answer = 0; quest_set_world(0);
        slot = quest_start_bytes("TEST0029", f2, 0x80 + 4 * 87 + 3 * 8, 0);
        before = region_legal(0);
        quest_run();
        check_expect(slot == 0 && g_answer != 0 && quest_state(0, 1) == 0, "quest: op 29 did not open its box, or answered before it was");
        g_said = 0;
        g_answer(1);
        quest_run();
        check_expect(region_legal(0) == before - 5, "quest: yes did not set its state, or op 65 did not lower the region's legal reputation by 5");
        quest_run();
        check_expect(region_legal(0) == before - 5 && !quest_at(0), "quest: op 65 ran twice, or op 6 did not end the quest");
        quest_end(0);
        region_add_legal(0, 5);
    }
    /* Items: one made when the quest begins and hung from the quest tree; op 26 gives it (the pack's GIVE event sets op 3's state), op 70 sees it carried, op 36 deletes it, and a quest that
     * ends takes what it still holds. */
    {
        static df_u8 f3[4096];
        int a3[5] = {1, 0, -2, -2, -2}, a70[5] = {-1, 2, 0, -2, -2}, a26[5] = {0, 0, -2, -2, -2}, a36[5] = {3, 0, -2, -2, -2};
        df_u32 id;
        int saved_str;

        quest_end(0);
        memset(f3, 0, sizeof(f3));
        put16(f3 + 0x10 + 0 * 2, 1); put16(f3 + 0x24 + 0 * 2, 0x80);
        put16(f3 + 0x10 + 8 * 2, 4); put16(f3 + 0x24 + 8 * 2, 0x100);
        put16(f3 + 0x10 + 9 * 2, 4); put16(f3 + 0x24 + 9 * 2, 0x100 + 4 * 87);
        put16(f3 + 0x80 + 3, 3); put16(f3 + 0x80 + 5, 0);
        for (i = 0; i < 4; i++) { put16(f3 + 0x100 + 4 * 87 + i * 8, i); put32(f3 + 0x100 + 4 * 87 + i * 8 + 4, (df_u32)(100 + i)); }
        put_op(f3 + 0x100, 3, -1, a3, 0);
        put_op(f3 + 0x100 + 87, 70, -1, a70, 0);
        put_op(f3 + 0x100 + 174, 26, -1, a26, 0);
        put_op(f3 + 0x100 + 261, 36, -1, a36, 0);
        quest_set_world(0);
        /* The pack an earlier test filled is heavy: a strength that carries it. */
        saved_str = character_state()->attribute[ATTR_STR];
        character_state()->attribute[ATTR_STR] = 5000;
        slot = quest_start_bytes("TEST0003", f3, 0x100 + 4 * 87 + 4 * 8, 0);
        check_expect(slot == 0 && quest_at(0)->item[0].object != 0 && !carried_by_player(quest_at(0)->item[0].object), "quest: the quest's item was not made, or the player already has it");
        if (slot == 0 && quest_at(0)->item[0].object) {
            id = quest_at(0)->item[0].object;
            quest_run();
            check_expect(quest_state(0, 2) == 0 && quest_state(0, 1) == 0, "quest: op 70 saw an item the player does not have");
            quest_set_state(0, 0, 1);
            quest_run(); quest_run();
            check_expect(carried_by_player(id) && quest_state(0, 1) == 1 && quest_state(0, 2) == 1, "quest: op 26 did not give the item, or ops 3 and 70 did not see it");
            quest_set_state(0, 3, 1);
            quest_run();
            check_expect(!object_at(id) && quest_at(0)->item[0].object == 0, "quest: op 36 did not delete the item");
        }
        quest_end(0);
        slot = quest_start_bytes("TEST0003", f3, 0x100 + 4 * 87 + 4 * 8, 0);
        if (slot == 0 && quest_at(0)->item[0].object) {
            id = quest_at(0)->item[0].object;
            quest_set_state(0, 0, 1);
            quest_run();
            quest_end(0);
            check_expect(!object_at(id), "quest: a quest that ended left its item in the pack");
        }
        /* Op 57 sees an item used (flag 512), and op 1 takes the item carried from the player when its person (a faction's, here 7) is talked to. */
        {
            int b26[5] = {0, 0, -2, -2, -2}, b57[5] = {-1, 1, 0, -2, -2}, b1[5] = {2, 0, 0, -2, -2};

            quest_end(0);
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 0 * 2, 1); put16(f3 + 0x24 + 0 * 2, 0x80);
            put16(f3 + 0x10 + 3 * 2, 1); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 8 * 2, 3); put16(f3 + 0x24 + 8 * 2, 0x100);
            put16(f3 + 0x10 + 9 * 2, 3); put16(f3 + 0x24 + 9 * 2, 0x100 + 3 * 87);
            put16(f3 + 0x80 + 3, 3); put16(f3 + 0x80 + 5, 0);
            put16(f3 + 0xC0 + 4, (df_u32)-8); put16(f3 + 0xC0 + 6, 7);
            for (i = 0; i < 3; i++) { put16(f3 + 0x100 + 3 * 87 + i * 8, i); put32(f3 + 0x100 + 3 * 87 + i * 8 + 4, (df_u32)(100 + i)); }
            put_op(f3 + 0x100, 26, -1, b26, 0);
            put_op(f3 + 0x100 + 87, 57, -1, b57, 0);
            put_op(f3 + 0x100 + 174, 1, -1, b1, 0);
            slot = quest_start_bytes("TEST0057", f3, 0x100 + 3 * 87 + 3 * 8, 0);
            if (slot == 0 && quest_at(0)->item[0].object) {
                id = quest_at(0)->item[0].object;
                quest_set_state(0, 0, 1);
                quest_run();
                quest_run();
                check_expect(carried_by_player(id) && quest_state(0, 1) == 0, "quest: op 57 saw an item that was not used");
                object_edit(id)->flags |= 512;
                quest_run();
                check_expect(quest_state(0, 1) == 1, "quest: op 57 did not see the item used");
                check_expect(!quest_talk(1, 9) && object_at(id), "quest: another faction's person took the item");
                check_expect(quest_talk(1, 7) && !object_at(id) && quest_state(0, 2) == 1 && quest_at(0)->item[0].object == 0, "quest: op 1 did not take the item for the person and set its state");
            } else { check_expect(0, "quest: the item quest did not start"); }
            quest_end(0);
        }
        /* The last absent ops: 60 plays its sound on every run while its state is set, 85 and 86 are done once (the flag they set has no reader), 69 is done once (no foe of the stub is alive to be cast on),
         * and 87 places the foe again every interval minutes with its count spent one at a time, 100 in a hundred here, until the count (3) is gone. */
        {
            int e60[5] = {0, 0, -2, -2, -2}, e85[5] = {0, 0, -2, -2, -2}, e69[5] = {0, 0, 0, -2, -2}, e87[5] = {0, 0, 0, 0, 0};
            static const QuestWorld w87 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            int run, first, again;

            quest_end(0);
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 3 * 2, 1); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 7 * 2, 1); put16(f3 + 0x24 + 7 * 2, 0xE0);
            put16(f3 + 0x10 + 8 * 2, 5); put16(f3 + 0x24 + 8 * 2, 0x100);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x100 + 5 * 87);
            put16(f3 + 0xC0 + 4, (df_u32)-8); put16(f3 + 0xC0 + 6, 7);
            f3[0xE0 + 3] = 5; f3[0xE0 + 4] = 2;
            put16(f3 + 0x100 + 5 * 87, 0); put32(f3 + 0x100 + 5 * 87 + 4, 100u);
            put_op(f3 + 0x100, 60, -1, e60, 0); put_lit(f3 + 0x100 + 6 + 15, 52);
            put_op(f3 + 0x100 + 87, 85, -1, e85, 0);
            put_op(f3 + 0x100 + 174, 86, -1, e85, 0);
            put_op(f3 + 0x100 + 261, 69, -1, e69, 0); put_lit(f3 + 0x100 + 261 + 6 + 30, 17);
            put_op(f3 + 0x100 + 348, 87, -1, e87, 0);
            put_lit(f3 + 0x100 + 348 + 6 + 30, 10); put_lit(f3 + 0x100 + 348 + 6 + 45, 100); put_lit(f3 + 0x100 + 348 + 6 + 60, 3);
            quest_set_world(&w87);
            quest_set_names(0);
            g_sounds = 0; set_sound(count_sound);
            slot = quest_start_bytes("TEST0087", f3, 0x100 + 5 * 87 + 8, 0);
            check_expect(slot == 0, "quest: the quest of the last ops did not start");
            if (slot == 0) {
                quest_set_state(0, 0, 1);
                g_spawned = 0;
                game_state_edit()->minutes = 200000u;
                for (run = 0; run < 3; run++) { quest_run(); }
                check_expect(g_sounds == 3 && g_sound_id == 52, "quest: op 60 did not play its sound on every run while its state was set");
                check_expect((quest_at(0)->qbn.op[1].flags & 1) && (quest_at(0)->qbn.op[2].flags & 1) && (quest_at(0)->qbn.op[3].flags & 1), "quest: op 85, 86 or 69 was not done once");
                first = g_spawned;
                check_expect(first == 2 && quest_at(0)->qbn.op[4].arg[4].value == 2, "quest: op 87 did not place the foe's two and spend one of its count");
                game_state_edit()->minutes += 5u;
                quest_run();
                check_expect(g_spawned == first, "quest: op 87 placed the foe again before its interval");
                game_state_edit()->minutes += 10u; quest_run();
                game_state_edit()->minutes += 10u; quest_run();
                again = g_spawned;
                game_state_edit()->minutes += 10u; quest_run();
                check_expect(again == 6 && g_spawned == 6 && quest_at(0)->qbn.op[4].arg[4].value == 0, "quest: op 87 did not stop when its count of 3 was spent");
            }
            set_sound(0);
            quest_set_world(0);
            quest_end(0);
        }
        /* Op 76, the courier (func_00031658): the item comes by chance on a passing minute, out of doors in a town, by day (strictly between 06:00 and 18:00), with no creature loaded and the game
         * running in the world; never at night, indoors, with a creature about, at 06:00 sharp, or while a screen is open. */
        {
            int d76[5] = {0, 0, -2, -2, -2};
            df_u32 day = 100u * 1440u;
            int mode_was = game_state()->mode;
            ObjectInfo *carried = 0;
            int i76, got, pass;
            static const struct { const char *what; df_u32 minute; int out, creatures, mode, want; } cases[] = {
                { "by day in the streets", 10 * 60, 1, 0, GAME_WORLD, 1 },
                { "at night", 2 * 60, 1, 0, GAME_WORLD, 0 },
                { "at 06:00 sharp", 6 * 60, 1, 0, GAME_WORLD, 0 },
                { "at 18:00 sharp", 18 * 60, 1, 0, GAME_WORLD, 0 },
                { "indoors", 10 * 60, 0, 0, GAME_WORLD, 0 },
                { "with a creature loaded", 10 * 60, 1, 1, GAME_WORLD, 0 },
                { "with a screen open", 10 * 60, 1, 0, GAME_INVENTORY, 0 }
            };

            static const QuestWorld w76 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };

            (void)carried;
            quest_set_world(&w76);
            quest_end(0);
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 0 * 2, 1); put16(f3 + 0x24 + 0 * 2, 0x80);
            put16(f3 + 0x10 + 8 * 2, 1); put16(f3 + 0x24 + 8 * 2, 0x100);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x100 + 87);
            put16(f3 + 0x80 + 3, 3); put16(f3 + 0x80 + 5, 0);
            put16(f3 + 0x100 + 87, 0); put32(f3 + 0x100 + 87 + 4, 100u);
            put_op(f3 + 0x100, 76, -1, d76, 0);
            for (i76 = 0; i76 < (int)(sizeof(cases) / sizeof(cases[0])); i76++) {
                char msg[96];

                quest_set_names(0);
                slot = quest_start_bytes("TEST0076", f3, 0x100 + 87 + 8, 0);
                if (slot != 0 || !quest_at(0)->item[0].object) { check_expect(0, "quest: the courier's quest did not start"); break; }
                id = quest_at(0)->item[0].object;
                quest_set_state(0, 0, 1);
                g_out = cases[i76].out; g_creatures = cases[i76].creatures; ((GameState *)game_state())->mode = cases[i76].mode;
                got = 0;
                /* One roll a minute at one in ten: 400 minutes of a day's hour leave a miss of 1e-18. */
                for (pass = 0; pass < 400 && !got; pass++) {
                    ((GameState *)game_state())->minutes = day + cases[i76].minute + (df_u32)(pass % 5);
                    if (cases[i76].minute == 6 * 60 || cases[i76].minute == 18 * 60) { ((GameState *)game_state())->minutes = day + cases[i76].minute; }
                    quest_run_minute(1);
                    got = carried_by_player(id);
                }
                sprintf(msg, "quest: the courier %s %s", cases[i76].want ? "did not come" : "came", cases[i76].what);
                check_expect(got == cases[i76].want, msg);
                quest_end(0);
            }
            g_out = 1; g_creatures = 0; ((GameState *)game_state())->mode = mode_was;
            quest_set_world(0);
        }
        /* Topics, rumours, faces and the countdown: op 11 hides the item's topic and op 10 shows it again, op 25 counts three runs, ops 55 and 56 put a face up and take it away, and the quest's start
         * left a rumour that people tell as news. */
        {
            int c11[5] = {0, -1, -1, 0, -2}, c10[5] = {1, -1, -1, 0, -2}, c25[5] = {-1, 2, 0, -2, -2}, c55[5] = {3, 0, -2, -2, -2}, c56[5] = {4, 0, -2, -2, -2};
            char text[300], name[64];

            quest_end(0);
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 0 * 2, 1); put16(f3 + 0x24 + 0 * 2, 0x80);
            put16(f3 + 0x10 + 3 * 2, 1); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 8 * 2, 5); put16(f3 + 0x24 + 8 * 2, 0x100);
            put16(f3 + 0x10 + 9 * 2, 5); put16(f3 + 0x24 + 9 * 2, 0x100 + 5 * 87);
            put16(f3 + 0x80 + 3, 3); put16(f3 + 0x80 + 5, 0); put16(f3 + 0x80 + 15, 1050);
            put16(f3 + 0xC0 + 4, (df_u32)-8); put16(f3 + 0xC0 + 6, 7);
            for (i = 0; i < 5; i++) { put16(f3 + 0x100 + 5 * 87 + i * 8, i); put32(f3 + 0x100 + 5 * 87 + i * 8 + 4, (df_u32)(100 + i)); }
            put_op(f3 + 0x100, 11, -1, c11, 0);
            put_op(f3 + 0x100 + 87, 10, -1, c10, 0);
            put_op(f3 + 0x100 + 174, 25, -1, c25, 0); put_lit(f3 + 0x100 + 174 + 6 + 30, 3);
            put_op(f3 + 0x100 + 261, 55, -1, c55, 0);
            put_op(f3 + 0x100 + 348, 56, -1, c56, 0);
            quest_set_names(0);
            slot = quest_start_bytes("TEST0010", f3, 0x100 + 5 * 87 + 5 * 8, 0);
            check_expect(slot == 0 && quest_news(0, text, sizeof(text)) == 1, "quest: the quest's start left no rumour to tell as news");
            check_expect(quest_topic_count(0) == 1 && quest_topic_answer(0, 0, text, sizeof(text)) == 1 && text[0], "quest: the item with a message was not a topic with an answer");
            quest_run(); quest_run();
            check_expect(quest_state(0, 2) == 0, "quest: op 25 set its flag before three runs");
            quest_run();
            check_expect(quest_state(0, 2) == 1, "quest: op 25 did not set its flag at the third run");
            quest_set_state(0, 0, 1);
            quest_run();
            check_expect(quest_topic_count(0) == 0, "quest: op 11 did not hide the topic");
            quest_set_state(0, 1, 1);
            quest_run();
            check_expect(quest_topic_count(0) == 1, "quest: op 10 did not show the topic again");
            quest_set_state(0, 3, 1);
            quest_run();
            check_expect(quest_face(0) && quest_face(0)->kind == 1 && quest_face(0)->index == 0, "quest: op 55 did not put the person's face up");
            quest_set_state(0, 4, 1);
            quest_run();
            check_expect(!quest_face(0), "quest: op 56 did not take the face away");
            quest_set_state(0, 3, 1);
            quest_end(0);
            {
                int r, left;

                left = 0;
                for (r = 0; r < RUMOURS; r++) { if (rumour_at(r) && !strcmp(rumour_at(r)->name, "TEST0010")) { left++; } }
                check_expect(left == 0, "quest: a quest that never finished left its start rumour");
            }
            (void)name;
        }
        /* A letter is no topic (talk_add_quest_info_topics leaves out item group 9, index 5: its second message is the letter's own words, read out to anyone who asked about the
         * "Parchment"); the same item as a gem is one. The item's record is at 0x80: its group at +3, its index at +5, its messages at +15 and +17. */
        {
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 0 * 2, 1); put16(f3 + 0x24 + 0 * 2, 0x80);
            put16(f3 + 0x80 + 3, ITEM_GROUP_CURIO); put16(f3 + 0x80 + 5, CURIO_LETTER); put16(f3 + 0x80 + 17, 1051);
            slot = quest_start_bytes("TEST0012", f3, 0x100, 0);
            check_expect(slot == 0 && quest_topic_count(0) == 0, "quest: a letter is a topic people can be asked about");
            quest_end(0);
            put16(f3 + 0x80 + 3, ITEM_GROUP_GEM); put16(f3 + 0x80 + 5, 0);
            slot = quest_start_bytes("TEST0013", f3, 0x100, 0);
            check_expect(slot == 0 && quest_topic_count(0) == 1, "quest: an item that is no letter, with a message, is not a topic");
            quest_end(0);
        }
        /* Op 9 repeats a foe (every ten minutes, twice in all, two of them each time), op 17 grants access to a place's building, op 30 puts the questor in a place and takes the player to it,
         * op 81 marks the place and person open, op 8 starts a child quest. */
        {
            int d9[5] = {-1, 0, 0, 0, 0}, d17[5] = {1, 0, -2, -2, -2}, d30[5] = {2, 0, 0, -2, -2}, d30b[5] = {5, -1, 0, -2, -2}, d81[5] = {4, 0, 0, -2, -2}, d8[5] = {3, -2, -2, -2, -2};
            int before_spawn;

            quest_end(0);
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 3 * 2, 1); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 4 * 2, 1); put16(f3 + 0x24 + 4 * 2, 0xE0);
            put16(f3 + 0x10 + 7 * 2, 1); put16(f3 + 0x24 + 7 * 2, 0x120);
            put16(f3 + 0x10 + 8 * 2, 6); put16(f3 + 0x24 + 8 * 2, 0x140);
            put16(f3 + 0x10 + 9 * 2, 6); put16(f3 + 0x24 + 9 * 2, 0x140 + 6 * 87);
            put16(f3 + 0xC0 + 4, 21); put16(f3 + 0xC0 + 6, 7);
            f3[0xE0 + 3] = 2; put16(f3 + 0xE0 + 4, 0); put16(f3 + 0xE0 + 6, 15); put16(f3 + 0xE0 + 8, 0);
            f3[0x120 + 3] = 4; f3[0x120 + 4] = 2;
            for (i = 0; i < 6; i++) { put16(f3 + 0x140 + 6 * 87 + i * 8, i); put32(f3 + 0x140 + 6 * 87 + i * 8 + 4, (df_u32)(100 + i)); }
            put_op(f3 + 0x140, 9, -1, d9, 0);
            put_lit(f3 + 0x140 + 6 + 2 * 15, 10); put_lit(f3 + 0x140 + 6 + 3 * 15, 100); put_lit(f3 + 0x140 + 6 + 4 * 15, 2);
            put_op(f3 + 0x140 + 87, 17, -1, d17, 0);
            put_lit(f3 + 0x140 + 87 + 6 + 2 * 15, 4); put_lit(f3 + 0x140 + 87 + 6 + 3 * 15, 100);
            put_op(f3 + 0x140 + 174, 30, -1, d30, 0);
            put_op(f3 + 0x140 + 261, 30, -1, d30b, 0);
            put_op(f3 + 0x140 + 348, 81, -1, d81, 0);
            put_op(f3 + 0x140 + 435, 8, -1, d8, 0);
            put_lit(f3 + 0x140 + 435 + 6 + 1 * 15, 101); put_lit(f3 + 0x140 + 435 + 6 + 2 * 15, 101);
            {
                static const QuestWorld w9 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };

                quest_set_world(&w9);
            }
            questor(11);
            g_spawned = 0;
            slot = quest_start_bytes("TEST0009", f3, 0x140 + 6 * 87 + 6 * 8, 0);
            check_expect(slot == 0 && quest_at(0)->place[0].bound, "quest: the repeat quest did not start with its place");
            if (slot == 0) {
                quest_run();
                before_spawn = g_spawned;
                state_pass_minutes(10);
                check_expect(g_spawned == before_spawn + 2, "quest: op 9 did not place two foes after ten minutes");
                state_pass_minutes(10);
                state_pass_minutes(10);
                check_expect(g_spawned == before_spawn + 4, "quest: op 9 placed more than its two times, or fewer");
                quest_set_state(0, 1, 1);
                quest_run();
                check_expect(quest_access(0) && quest_access(0)->access == 4 && quest_access(0)->index == quest_at(0)->place[0].index && quest_access(0)->block == 3 &&
                             quest_building_access(17, quest_at(0)->place[0].index, 3, 7, game_state()->minutes) == 4 && quest_building_access(17, quest_at(0)->place[0].index, 3, 8, game_state()->minutes) == 0 &&
                             quest_building_access(17, quest_at(0)->place[0].index, 3, 7, game_state()->minutes + 200u) == 0, "quest: op 17 did not grant the building's access for its minutes");
                quest_set_state(0, 2, 1);
                quest_run();
                check_expect(quest_at(0)->person[0].at == 1, "quest: op 30 did not put the person in the place");
                quest_set_state(0, 5, 1);
                g_went_region = -1;
                quest_run();
                check_expect(g_went_region == quest_at(0)->place[0].region && g_went_index == quest_at(0)->place[0].index, "quest: op 30 did not take the player to the person's place");
                quest_set_state(0, 4, 1);
                quest_run();
                check_expect((quest_at(0)->qbn.place[0].flags & 64) && (quest_at(0)->qbn.person[0].flags & 0x4000) && quest_building_open(17, quest_at(0)->place[0].index, 3, 7) && !quest_building_open(17, quest_at(0)->place[0].index, 3, 8),
                             "quest: op 81 did not mark the place and the person, or their building is not open to the quest");
                quest_set_state(0, 3, 1);
                quest_run();
                check_expect(quest_at(1) && quest_at(1)->qbn.name[0] == 'S' && quest_at(1)->qbn.name[7] == '1', "quest: op 8 did not start the child quest S0000101");
            }
            quest_set_world(0);
            {
                int k;

                for (k = 0; k < quest_count(); k++) { quest_end(k); }
            }
        }
        /* Who offers what: a person's seed picks the same quest each time, a temple's letter picks its quests and a Julianos one the 0 file, a non-member of a temple the C quests. */
        {
            char a[9], b[9], c[9];

            check_expect(quest_pick_seeded('A', 'K', 'C', 9, 77u, a) && quest_pick_seeded('A', 'K', 'C', 9, 77u, b) && !strcmp(a, b) && (a[0] == 'A' || a[0] == 'K') && a[2] == 'C',
                         "quest: a person's seed did not pick the same commoner's quest each time");
            check_expect(quest_pick_seeded('E', 0, 'B', 0, 0u, c) && c[0] == 'E' && c[2] == 'B' && quest_pick('0', 0, 'B', 0, c) && c[0] == '0' && c[2] == 'B' && quest_pick('E', 'C', 'B', 0, c) && (c[0] == 'E' || c[0] == 'C'),
                         "quest: Arkay's member's quest is not E0B, or Julianos's not 00B");
            check_expect(quest_pick('R', 0, 'C', 9, c) && c[0] == 'R' && c[2] == 'C', "quest: a type 4 faction's person's quest is not an R quest");
        }
        /* The quests of a new game: _BRISIEN then _TUTOR__ begin at the first run, their fixed places found by the location's number (low word 2 read as the location), _BRISIEN's person made
         * (kind -1, her flags 0x101) though standing nowhere, and its ops 6 and 7, which wait while the player is in the hold (op 43 sets state 5 there), start the main story's S0000977 and S0000999 once they are out of it. */
        {
            static const QuestWorld w10 = { w_count, w_location, w_here_out, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            int k, found999, found977;

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            quest_set_world(&w10);
            quest_start_initial_later();
            quest_run(); quest_run(); quest_run();
            check_expect(quest_at(0) && !strcmp(quest_at(0)->qbn.name, "_BRISIEN") && (!quest_at(1) || strcmp(quest_at(1)->qbn.name, "_TUTOR__")), "quest: a new game did not start _BRISIEN, or started the tutorial");
            check_expect(quest_at(0) && quest_at(0)->place[0].bound && quest_at(0)->place[0].index == 10 && quest_at(0)->place[0].marker == 0xFA01 && quest_at(0)->person[0].bound && quest_at(0)->person[0].who != 0,
                         "quest: _BRISIEN's fixed place or her person did not bind");
            check_expect(quest_at(0) && quest_at(0)->place[0].marker == 0xFA01, "quest: _BRISIEN's place 0 is not the hold's first quest marker");
            found999 = 0; found977 = 0;
            for (k = 0; k < quest_count(); k++) {
                if (quest_at(k) && !strcmp(quest_at(k)->qbn.name, "S0000999")) { found999 = 1; }
                if (quest_at(k) && !strcmp(quest_at(k)->qbn.name, "S0000977")) { found977 = 1; }
            }
            check_expect(found999 && found977, "quest: _BRISIEN out of the hold did not start S0000977 and S0000999");
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            {
                /*
                 * Every slot taken (2026-12-02): a quest's own child and a guild's invitation wait for room. They were lost: the child's op was marked done with nothing started (the
                 * main story's next step, never begun), and the invitation was spent. _BRISIEN starts, the other slots are held, the game runs: neither child begins and the Thieves'
                 * invitation, due, is still owed. The slots let go, both children begin and the invitation is taken.
                 */
                int held[QUESTS], was_count = guilds_state()->thieves_count, was_out = g_out;
                df_u32 was_invite = guilds_state()->thieves_invite;

                /* Every slot but the first is held before the game runs: _BRISIEN takes the one left, and its children find none. */
                quest_start_initial_later();
                held[0] = 0;
                for (k = 1; k < QUESTS; k++) { held[k] = !quest_runtime.slots[k].used; if (held[k]) { quest_runtime.slots[k].used = 1; } }
                g_out = 1; guilds_state()->thieves_count = 0; guilds_state()->thieves_invite = 0;
                quest_run();
                check_expect(quest_at(0) && !strcmp(quest_at(0)->qbn.name, "_BRISIEN") && !quest_room(), "quest: _BRISIEN did not take the one slot left, or there is still room");
                /* The Thieves' invitation falls due with no slot free. */
                guilds_state()->thieves_invite = 1;
                quest_run(); quest_run(); quest_run();
                found999 = 0; found977 = 0;
                for (k = 0; k < quest_count(); k++) {
                    if (quest_at(k) && !held[k] && !strcmp(quest_at(k)->qbn.name, "S0000999")) { found999 = 1; }
                    if (quest_at(k) && !held[k] && !strcmp(quest_at(k)->qbn.name, "S0000977")) { found977 = 1; }
                }
                check_expect(!found999 && !found977 && guilds_state()->thieves_invite == 1 && guilds_state()->thieves_count != GUILD_INVITED,
                             "quest: with every slot taken a child quest began, or the Thieves' invitation was spent");
                for (k = 0; k < QUESTS; k++) { if (held[k]) { quest_runtime.slots[k].used = 0; } }
                quest_run(); quest_run(); quest_run();
                found999 = 0; found977 = 0;
                for (k = 0; k < quest_count(); k++) {
                    if (quest_at(k) && !strcmp(quest_at(k)->qbn.name, "S0000999")) { found999 = 1; }
                    if (quest_at(k) && !strcmp(quest_at(k)->qbn.name, "S0000977")) { found977 = 1; }
                }
                check_expect(found999 && found977 && guilds_state()->thieves_count == GUILD_INVITED,
                             "quest: with room again, the children that waited did not begin, or the invitation was not taken");
                for (k = 0; k < quest_count(); k++) { quest_end(k); }
                guilds_state()->thieves_count = was_count; guilds_state()->thieves_invite = was_invite; g_out = was_out;
            }
            quest_set_world(0);
        }
        /* A person with a body: Brisienna's kind (-1, a faction of an individual, flags 0x101: any building, a woman asked for by neither sex bit so tossed) put by op 30 in a tavern of another
         * town stands in that building (block and record) when it is entered, with her name, and her flat's tag names her. */
        {
            static const QuestWorld w11 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            int e30[5] = {-1, 0, 0, -2, -2};
            QuestHere here[4];
            int who, faction, female, tag, k;
            char name[40];

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 3 * 2, 1); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 4 * 2, 1); put16(f3 + 0x24 + 4 * 2, 0xE0);
            put16(f3 + 0x10 + 8 * 2, 1); put16(f3 + 0x24 + 8 * 2, 0x140);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x140 + 87);
            put16(f3 + 0xC0 + 2, 0x201); put16(f3 + 0xC0 + 4, (df_u32)-1); put16(f3 + 0xC0 + 6, 352);
            f3[0xE0 + 3] = 2; put16(f3 + 0xE0 + 4, 0); put16(f3 + 0xE0 + 6, 15); put16(f3 + 0xE0 + 8, 0);
            put16(f3 + 0x140 + 87, 0); put32(f3 + 0x140 + 87 + 4, 100u);
            put_op(f3 + 0x140, 30, -1, e30, 0);
            quest_set_world(&w11);
            slot = quest_start_bytes("TEST0030", f3, 0x140 + 87 + 8, 0);
            check_expect(slot == 0 && quest_at(0)->person[0].bound && quest_at(0)->person[0].female == 1 && !strcmp(quest_at(0)->person[0].name, "Lady Test") && quest_at(0)->place[0].block == 3,
                         "quest: the person (a woman, named) or the tavern's building were not bound");
            /* A building bound to a quest's place is a site in use, and its neighbour is not: the pickers leave the first out before they draw (quest_site_in_use). */
            if (slot == 0 && quest_at(0)) {
                const QuestPlace *site = &quest_at(0)->place[0];

                check_expect(quest_site_in_use(site->region, site->index, site->block, site->record) && !quest_site_in_use(site->region, site->index, site->block, site->record + 1),
                             "quest site: a bound place's building is not in use, or its neighbour is");
                /* Ours: the quest expects the player in its building, so a house's door lets them in (quest_building_expected); not while the place is hidden, and not for the
                 * Thieves Guild's or the Dark Brotherhood's quests, told by the first letter of the quest's name. */
                check_expect(quest_building_expected(site->region, site->index, site->block, site->record) && !quest_building_expected(site->region, site->index, site->block, site->record + 1) &&
                             !quest_building_open(site->region, site->index, site->block, site->record), "quest site: the quest does not expect the player in its building (or op 81 had marked it)");
                quest_runtime.slots[0].qbn.place[0].flags |= QBN_TOPIC_HIDDEN;
                check_expect(!quest_building_expected(site->region, site->index, site->block, site->record), "quest site: a hidden place's building expects the player");
                quest_runtime.slots[0].qbn.place[0].flags &= ~QBN_TOPIC_HIDDEN;
                quest_runtime.slots[0].qbn.name[0] = QUEST_FAMILY_THIEVES;
                check_expect(!quest_building_expected(site->region, site->index, site->block, site->record), "quest site: a Thieves Guild quest's building lets the thief in");
                quest_runtime.slots[0].qbn.name[0] = 'l';
                check_expect(!quest_building_expected(site->region, site->index, site->block, site->record) && quest_family_is("l0b00y00", QUEST_FAMILY_BROTHERHOOD) &&
                             !quest_family_is("M0B00Y06", QUEST_FAMILY_BROTHERHOOD) && !quest_family_is("M0B00Y06", QUEST_FAMILY_THIEVES), "quest site: a Dark Brotherhood quest's building lets the assassin in");
                quest_runtime.slots[0].qbn.name[0] = 'T';
                check_expect(quest_building_expected(site->region, site->index, site->block, site->record), "quest site: the building stopped expecting the player");
            }
            if (slot == 0) {
                check_expect(quest_people_in(17, quest_at(0)->place[0].index, 3, 7, here, 4) == 0, "quest: the person stood in the building before op 30 put her there");
                quest_run();
                check_expect(quest_people_in(17, quest_at(0)->place[0].index, 3, 7, here, 4) == 1 && here[0].slot == 0 && here[0].person == 0 && here[0].faction == 352 && here[0].female == 1,
                             "quest: op 30 did not stand the person in the building");
                check_expect(quest_people_in(17, quest_at(0)->place[0].index, 3, 8, here, 4) == 0, "quest: the person stood in another building of the town");
                tag = QUEST_PERSON_TAG(0, 0);
                check_expect(quest_person_of_tag(tag, &who, &faction, &female, name, sizeof(name)) && faction == 352 && female == 1 && !strcmp(name, "Lady Test") && who == quest_at(0)->person[0].who,
                             "quest: the person's flat tag did not name her");
            }
            {
                char surname[24];
                TalkBuilding rows[3];
                TalkTopic topics[8];
                int nt, listed, q;

                check_expect(quest_building_site(17, quest_at(0)->person[0].home_index, 3, 7, surname, sizeof(surname)) == 1 && !strcmp(surname, "Test") && quest_building_site(17, quest_at(0)->person[0].home_index, 3, 8, surname, sizeof(surname)) == 0,
                             "quest: a building a quest person stands in is not a quest site named for their surname, or another one is");
                /* The talk window lists a house that is a quest site (flag 8) under category 13, and no other house. */
                memset(rows, 0, sizeof(rows));
                rows[0].id = 1; rows[0].type = 17; rows[0].flags = 8; rows[0].distance = 10;
                rows[1].id = 2; rows[1].type = 17; rows[1].flags = 0; rows[1].distance = 20;
                rows[2].id = 3; rows[2].type = 15; rows[2].flags = 0; rows[2].distance = 30;
                nt = talk_topics(topics, 8, rows, 3);
                listed = 0;
                for (q = 0; q < nt; q++) { if (topics[q].building == 1 && topics[q].category == 13) { listed++; } if (topics[q].building == 2) { listed += 10; } }
                check_expect(listed == 1, "quest: a house that is a quest site was not listed under category 13 in Where is, or a plain house was");
            }
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            quest_set_world(0);
        }
        /* A foe on its place's quest marker: with the floor not loaded it waits (nothing made), and when it is loaded both are made on the marker with the foe's keys, once. */
        {
            static const QuestWorld w12 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, w_marker_at, w_spawn_at, w_place_at, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            int f22[5] = {-1, 0, 0, -2, -2}, calm[5] = {-1, 0, -1, -2, -2};
            int release[5] = {0, 0, -2, -2, -2}, k;

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 4 * 2, 1); put16(f3 + 0x24 + 4 * 2, 0xE0);
            put16(f3 + 0x10 + 7 * 2, 1); put16(f3 + 0x24 + 7 * 2, 0x120);
            put16(f3 + 0x10 + 8 * 2, 3); put16(f3 + 0x24 + 8 * 2, 0x140);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x140 + 3 * 87);
            f3[0xE0 + 3] = 1;
            f3[0x120 + 3] = 4; f3[0x120 + 4] = 2;
            put16(f3 + 0x140 + 3 * 87, 0); put32(f3 + 0x140 + 3 * 87 + 4, 100u);
            put_op(f3 + 0x140, 68, -1, calm, 0);
            put_op(f3 + 0x140 + 87, 22, -1, f22, 0);
            put_op(f3 + 0x140 + 2 * 87, 68, -1, release, 0);
            quest_set_world(&w12);
            g_floor = 0; g_at_made = 0; g_spawned = 0;
            slot = quest_start_bytes("TEST0022", f3, 0x140 + 3 * 87 + 8, 0);
            quest_run();
            check_expect(slot == 0 && quest_at(0)->foe[0].placed && quest_at(0)->foe[0].made == 0 && g_at_made == 0 && g_spawned == 0, "quest: a foe was made where there was no floor yet, or near the player instead of its marker");
            check_expect(quest_at(0) && quest_foe_pacified(quest_at(0)->foe[0].number),
                         "quest: op 68 can pacify a foe before its creatures are placed");
            g_floor = 1;
            quest_run(); quest_run();
            check_expect(quest_at(0)->foe[0].made == 2 && g_at_made == 2 && g_at_x == 1000.0f && g_at_z == 2000.0f && g_at_thing[0] == QUEST_FOE_THING(quest_at(0)->foe[0].number, 0) && g_at_thing[1] == QUEST_FOE_THING(quest_at(0)->foe[0].number, 1),
                         "quest: the foe's two creatures were not made on its quest marker with their keys, once");
            quest_set_state(0,0,1);
            quest_run();
            check_expect(quest_at(0) && !quest_foe_pacified(quest_at(0)->foe[0].number),
                         "quest: op 68 can release the same foe from pacification");
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            quest_set_world(0);
        }
        /* Persons that pick a site at the start: a tavern (kind 15) in the town the player is in, a person linked to it by their faction (-5, anywhere), and a faction of a type in another town (-2, low
         * byte 1): each homed in a building of the town, the second asking for buildings of the first's faction. */
        {
            static const QuestWorld w13 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            const QuestState *pq;
            int k;

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 3 * 2, 3); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 8 * 2, 1); put16(f3 + 0x24 + 8 * 2, 0x140);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x140 + 87);
            put16(f3 + 0xC0 + 2, 0); put16(f3 + 0xC0 + 4, 15); put16(f3 + 0xC0 + 6, 0);
            put16(f3 + 0xC0 + 20 + 2, 0x100); put16(f3 + 0xC0 + 20 + 4, (df_u32)-5); put16(f3 + 0xC0 + 20 + 6, 0);
            put16(f3 + 0xC0 + 40 + 2, 0x101); put16(f3 + 0xC0 + 40 + 4, (df_u32)-2); put16(f3 + 0xC0 + 40 + 6, 8);
            put16(f3 + 0x140 + 87, 0); put32(f3 + 0x140 + 87 + 4, 100u);
            put_op(f3 + 0x140, 51, -1, a51_none, 0);
            quest_set_world(&w13);
            g_site_mode = -1;
            slot = quest_start_bytes("TEST0015", f3, 0x140 + 87 + 8, 0);
            pq = quest_at(0);
            check_expect(slot == 0 && pq && pq->person[0].homed && pq->person[0].home_index == 10 && pq->person[0].home_block == 5 && pq->person[0].home_record == 9 && pq->person[0].faction == 4242,
                         "quest: a tavern person was not homed in a building of the town the player is in, with the building's faction");
            if (slot == 0 && pq) {
                check_expect(quest_site_in_use(pq->person[0].home_region, pq->person[0].home_index, pq->person[0].home_block, pq->person[0].home_record),
                             "quest site: the home of a quest's person is not in use");
            }
            check_expect(pq && pq->person[1].homed && pq->person[1].faction == 4242, "quest: the linked person (-5) did not take the first one's faction and a site");
            check_expect(pq && pq->person[2].homed && pq->person[2].home_index != 10, "quest: the person asked for in another town (low byte 1) was homed in the town the player is in");
            {
                QuestHere in[4];

                check_expect(pq && quest_people_in(17, 10, 5, 9, in, 4) == 2 && in[0].takeover == 1 && in[1].takeover == 0, "quest: the town's building 5, 9 does not hold the two persons homed there, the tavern's one taking over a person of it");
            }
            g_site_none = 1;
            check_expect(quest_start_bytes("TEST0015", f3, 0x140 + 87 + 8, 0) == -1, "quest: a quest whose person has no site anywhere was started");
            g_site_none = 0;
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            quest_set_world(0);
        }
        /* A dungeon action's global state (Mantellan Crux's sets 36): set, kept in the globals and through a pack. */
        {
            static df_u8 gb[TEST_QUEST_BUFFER];
            int len;

            quest_globals_clear();
            quest_global_set(36); quest_global_set(99);
            len = quest_pack(gb, sizeof(gb));
            quest_globals_clear();
            check_expect(quest_globals()[36] == 0 && quest_unpack(gb, len) == 1 && quest_globals()[36] == 1 && quest_globals()[35] == 0, "quest: a global state set by a dungeon action was not kept");
            quest_globals_clear();
            questor(1);
        }
        /* The guilds' invitations: a Thieves Guild invitation falling due out of doors starts O0A0AL00 (no prompt), and its op 4 joins the guild instead of rewarding. */
        {
            static const QuestWorld w14 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            int k, started;

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            guilds_clear();
            quest_set_world(&w14);
            guilds_state()->thieves_count = 6; guilds_state()->thieves_invite = game_state()->minutes - 1u;
            g_out = 0;
            quest_run();
            check_expect(!quest_at(0), "quest: an invitation came indoors");
            g_out = 1;
            quest_run();
            started = 0;
            for (k = 0; k < quest_count(); k++) { if (quest_at(k) && !strcmp(quest_at(k)->qbn.name, "O0A0AL00")) { started = 1; } }
            check_expect(started && guilds_state()->thieves_count == 100 && guilds_state()->thieves_invite == 0, "quest: the Thieves Guild's invitation quest was not started out of doors, or its counter was not closed");
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            g_out = 0;
            quest_set_world(0);
        }
        /* A reward item (op 4) goes into the pack and is the quest's no more; a letter (group 9, index 5) reads its QRC message from the quest that holds it. */
        {
            int g4[5] = {-1, 0, -2, -2, -2}, k;
            char words[300];
            df_u32 reward, letter;

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 0 * 2, 2); put16(f3 + 0x24 + 0 * 2, 0x80);
            put16(f3 + 0x10 + 8 * 2, 1); put16(f3 + 0x24 + 8 * 2, 0x140);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x140 + 87);
            put16(f3 + 0x80 + 3, 3); put16(f3 + 0x80 + 5, 0);
            put16(f3 + 0x80 + 19 + 3, 9); put16(f3 + 0x80 + 19 + 5, 5); put16(f3 + 0x80 + 19 + 17, 1020);
            put16(f3 + 0x140 + 87, 0); put32(f3 + 0x140 + 87 + 4, 100u);
            put_op(f3 + 0x140, 4, -1, g4, 0);
            slot = quest_start_bytes("TEST0004", f3, 0x140 + 87 + 8, 0);
            check_expect(slot == 0 && quest_at(0)->item[0].object && quest_at(0)->item[1].object, "quest: the reward item or the letter was not made");
            if (slot == 0) {
                reward = quest_at(0)->item[0].object; letter = quest_at(0)->item[1].object;
                check_expect(object_at(letter) && object_at(letter)->message == 1020 && quest_item_text(letter, words, sizeof(words)) == 1 && words[0] && !quest_item_text(reward, words, sizeof(words)),
                             "quest: a letter's message was not its QRC text, or a plain item had one");
                quest_run();
                check_expect(carried_by_player(reward) && quest_at(0)->item[0].object == 0 && quest_at(0)->item[1].object == letter, "quest: op 4 did not put the reward item in the pack and let the quest forget it");
            }
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
        }
        /* A quest person put in a dungeon place (op 30) stands on its quest marker: homed in the dungeon (block -2) with the marker's point. */
        {
            static const QuestWorld w15 = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, w_marker_at, w_spawn_at, w_place_at, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
            int h30[5] = {-1, 0, 0, -2, -2}, k;
            QuestHere dh[4];

            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            memset(f3, 0, sizeof(f3));
            put16(f3 + 0x10 + 3 * 2, 1); put16(f3 + 0x24 + 3 * 2, 0xC0);
            put16(f3 + 0x10 + 4 * 2, 1); put16(f3 + 0x24 + 4 * 2, 0xE0);
            put16(f3 + 0x10 + 8 * 2, 1); put16(f3 + 0x24 + 8 * 2, 0x140);
            put16(f3 + 0x10 + 9 * 2, 1); put16(f3 + 0x24 + 9 * 2, 0x140 + 87);
            put16(f3 + 0xC0 + 2, 0x100); put16(f3 + 0xC0 + 4, (df_u32)-8 & 0xffffu); put16(f3 + 0xC0 + 6, 7);
            put16(f3 + 0xC0 + 4, (df_u32)-1);
            f3[0xE0 + 3] = 2; put16(f3 + 0xE0 + 4, 1); put16(f3 + 0xE0 + 6, (df_u32)-1); put16(f3 + 0xE0 + 8, 0);
            put16(f3 + 0x140 + 87, 0); put32(f3 + 0x140 + 87 + 4, 100u);
            put_op(f3 + 0x140, 30, -1, h30, 0);
            quest_set_world(&w15);
            slot = quest_start_bytes("TEST0031", f3, 0x140 + 87 + 8, 0);
            if (slot == 0) {
                quest_run();
                check_expect(quest_people_in(17, quest_at(0)->place[0].index, -2, -1, dh, 4) == 1 && dh[0].has_point && dh[0].x == 1000.0f && dh[0].z == 2000.0f &&
                             quest_people_in(17, quest_at(0)->place[0].index, 3, 7, dh, 4) == 0,
                             "quest: a person put in a dungeon place is not homed there with their quest marker's point");
            } else { check_expect(0, "quest: the dungeon person quest did not start"); }
            for (k = 0; k < quest_count(); k++) { quest_end(k); }
            quest_set_world(0);
        }
        character_state()->attribute[ATTR_STR] = saved_str;
    }
    slot = quest_start("M0B00Y00", 8);
    check_expect(!quest_at(1) && quest_at(0), "quest: a quest ended took another with it");
    quest_reset();
    /* Choosing and offering: the name's letters and rank, a Y quest asked (1000) and answered (1002 or 1001), a no ending it, a quest not started twice. */
    quest_set_ask(take_ask);
    {
        int k;
        char picked[9];
        int low_only, high_seen;

        low_only = 1; high_seen = 0;
        for (k = 0; k < 200; k++) {
            if (!quest_pick('M', 0, 'B', 0, picked) || picked[0] != 'M' || picked[1] != '0' || picked[2] != 'B' || picked[3] != '0') { low_only = 0; }
            if (quest_pick('M', 0, 'B', 9, picked) && picked[3] > '0') { high_seen = 1; }
        }
        check_expect(low_only && high_seen, "quest: Fighters quests of rank 0 are not all M0B0, or rank 9 offers no higher one");
        check_expect(quest_pick('N', 0, 'C', 3, picked) && picked[0] == 'N' && picked[2] == 'C' && !quest_pick('Z', 0, 'Q', 0, picked), "quest: a quest for a non-member was not found, or one for no group was");
    }
    g_said = 0; g_answer = 0; g_asked = -1;
    questor(3);
    slot = quest_begin("M0B00Y00", 851);
    check_expect(slot >= 0 && quest_at(slot)->qbn.faction == 851 && g_answer && quest_begin("M0B00Y00", 851) == -1, "quest: M0B00Y00 was not started with the giver's faction and asked, or was started twice");
    g_answer(1);
    check_expect(quest_at(slot) && g_asked == 1002 && g_said == 1, "quest: yes did not keep the quest and say QRC 1002");
    quest_reset();
    questor(3);
    slot = quest_begin("M0B00Y00", 851); g_asked = -1;
    g_answer(0);
    check_expect(!quest_at(slot) && g_asked == 1001, "quest: no did not say QRC 1001 and end the quest");
    /* A prince's quest (Meridia's, 10C00Y00) is offered in his scene: 1000 asks, a yes keeps the quest and says 1002 in the scene again, a no ends it and says 1001; with no scene, the box asks. */
    quest_reset();
    quest_set_scene(take_scene);
    g_scene_shows = 1; g_scene_count = 0; g_answer = 0;
    questor(3);
    slot = quest_begin("10C00Y00", 0);
    check_expect(slot >= 0 && g_scene_count == 1 && g_scene_code == '1' && g_scene_ask == 1 && g_scene_text[0] && !g_answer, "quest: a prince's offer was not asked in his scene");
    g_scene_answer(QUEST_SCENE_YES);
    check_expect(quest_at(slot) && g_scene_count == 2 && g_scene_ask == 0 && g_scene_text[0], "quest: a yes did not keep the quest and say 1002 in the scene");
    quest_reset();
    questor(3);
    slot = quest_begin("10C00Y00", 0);
    g_scene_answer(2);
    check_expect(!quest_at(slot) && g_scene_count == 4 && g_scene_ask == 0, "quest: a no did not end the quest and say 1001 in the scene");
    quest_reset();
    g_scene_shows = 0; g_answer = 0;
    questor(3);
    slot = quest_begin("10C00Y00", 0);
    check_expect(slot >= 0 && g_answer, "quest: a scene that cannot be shown did not fall back on the box");
    quest_set_scene(0);
    quest_reset();
    /* Persons: the questor is bound to who gave the quest; they are busy until it ends, another quest is refused them, and meeting them is event 28. */
    quest_reset();
    questor(7);
    slot = quest_begin("M0B00Y00", 851);
    check_expect(slot >= 0 && quest_person_busy(7) && !quest_person_busy(8), "quest: the questgiver was not bound and busy");
    check_expect(quest_begin("M0B00Y00", 851) == -1 && !quest_talk(8, 851), "quest: a busy questor was given another quest, or a stranger's talk was taken");
    quest_end(slot);
    check_expect(!quest_person_busy(7), "quest: the questor stayed busy after the quest ended");
    quest_reset();
    check_expect(quest_begin("N0C00Y01", 0) == -1 && quest_begin("", 0) == -1, "quest: N0C00Y01 or an empty name was started");
    quest_reset();
    /* Text: symbols said by what they name (a place at form 32 is its town, a timer with = its days), %qdt and %cn, and the logbook of M0B00Y00's first entry. */
    {
        static const QuestNames names = { 0, name_place, name_person };
        char raw[1024], said[1024], log[2048];
        int s2, k;

        quest_reset();
        quest_set_world(0);
        quest_set_names(&names); quest_set_text(real_text); quest_set_say(take_say); quest_set_place(where_now);
        questor(4);
        s2 = quest_start("M0B00Y00", 851);
        check_expect(s2 == 0, "quest: M0B00Y00 did not start for the text test");
        real_text("M0B00Y00", 1002, 0, raw, sizeof(raw));
        quest_expand(s2, raw, said, sizeof(said), 0, 0);
        check_expect(strstr(said, "Dungeon of Test") != 0, "quest: ___mondung_ was not said by the place's name");
        check_expect(strstr(said, "in 0 days") != 0 && !strchr(said, '_') && !strchr(said, '='), "quest: =1stparton_ was not its days, or a symbol was left in the text");
        quest_expand(s2, "a_nosuch_b and =x", said, sizeof(said), 0, 0);
        check_expect(!strcmp(said, "ab and =x"), "quest: a symbol that names nothing was not blank, or an unfinished one was changed");
        /* %qdat is %qdt (macro_qdt_quest_date takes both; D0B00Y00's log uses %qdat). */
        {
            char dated[256];

            quest_expand(s2, "%qdt: done", dated, sizeof(dated), 0, 0);
            quest_expand(s2, "%qdat: done", said, sizeof(said), 0, 0);
            check_expect(!strstr(said, "%q") && dated[0] != ':' && !strcmp(said, dated), "quest: %qdat is not the log's date as %qdt is");
        }
        /*
         * The pronouns (quest.h): %g, %g2 and %g3 by the sex of the quest person named last before them, in the same pass as the symbols; kept into the next text; %g2self and
         * %g1 are no codes of the table and are left for the macros (where they vanish, as in FALL.EXE). M0B00Y00's person 0 is _questgiver_.
         */
        {
            QuestState *q2 = &quest_runtime.slots[s2];

            q2->person[0].female = 0; quest_set_pronoun_gender(PRONOUN_SHE);
            quest_expand(s2, "%g said _questgiver_ would pay %g2 %g3 due.", said, sizeof(said), 0, 0);
            check_expect(strncmp(said, "she said ", 9) == 0 && strstr(said, " would pay him his due.") != 0, "quest: the pronouns before a person are not the last one's, or after it not his");
            q2->person[0].female = 1;
            quest_expand(s2, "_questgiver_: %g, %g2, %g3.", said, sizeof(said), 0, 0);
            check_expect(strstr(said, ": she, her, her.") != 0 && quest_pronoun_gender() == PRONOUN_SHE, "quest: a woman's pronouns are not she, her, her");
            quest_expand(s2, "Then %g left.", said, sizeof(said), 0, 0);
            check_expect(!strcmp(said, "Then she left."), "quest: the pronoun was not kept into the next text");
            quest_expand(s2, "%g2self %g1 %gx", said, sizeof(said), 0, 0);
            check_expect(!strstr(said, "her") && !strstr(said, "she"), "quest: %g2self, %g1 or %gx was taken for a pronoun");
            /* A person bound to no one changes nothing. */
            q2->person[0].bound = 0; q2->person[0].female = 0;
            quest_expand(s2, "_questgiver_ %g", said, sizeof(said), 0, 0);
            check_expect(quest_pronoun_gender() == PRONOUN_SHE, "quest: a person bound to no one set the pronouns");
            q2->person[0].bound = 1;
            quest_set_pronoun_gender(PRONOUN_HE);
        }
        g_said = 0;
        quest_run();
        check_expect(logbook_slot(0) && logbook_slot(0)->used && logbook_slot(0)->message[0] == 1030 && !strcmp(logbook_slot(0)->place[0], "Testown"), "quest: op 23 did not write entry 0 (1030) with the place");
        k = logbook_text(log, sizeof(log));
        check_expect(k > 0 && strstr(log, "Fighters Guild of") && strstr(log, "Wayrest") && strstr(log, "Dungeon of Test") && !strstr(log, "%qdt"), "quest: the log's entry is not 1030 with its date, the town and the dungeon");
        quest_end(s2);
        check_expect(logbook_text(log, sizeof(log)) <= 0 && !logbook_slot(0)->used, "quest: the log kept the entries of a quest that ended");
        /* The finished list (ours): what the log said is kept as one entry, saved with the quests. */
        check_expect(logbook_finished_count() == 1 && logbook_finished_entry(0, log, sizeof(log)) && strstr(log, "Dungeon of Test") && strstr(log, "Wayrest"), "quest: a quest that ended left no finished entry with its log");
        {
            static df_u8 blob[70000];
            int len = quest_pack(blob, sizeof(blob));

            quest_reset();
            check_expect(len > 0 && logbook_finished_count() == 0 && quest_unpack(blob, len) && logbook_finished_count() == 1 && logbook_finished_entry(0, log, sizeof(log)) && strstr(log, "Dungeon of Test"),
                         "quest: the finished list did not survive a pack and unpack");
        }
        quest_set_text(give_text);
        quest_reset();
    }
    /* Places and timers: M0B00Y00's two dungeons bound to two different dungeons of the region other than the one the player is in, its timer's delay the travel estimate and a week
     * for the kind, doubled; op 19 shows the first on the map; at the delay the timer's state ends the quest (op 6). */
    {
        static const QuestWorld world = { w_count, w_location, w_here, w_region, w_journey, w_reveal, w_spawn, w_go, w_place_item, w_find_number, 0, 0, 0, w_pick_building, w_pick_site, w_person_name, w_outdoors, w_creatures, 0, 0, 0, 0 };
        const QuestState *q2;
        int s2, spent;

        quest_reset();
        quest_set_world(&world); quest_set_names(0); quest_set_text(real_text); quest_set_say(take_say); quest_set_ask(take_ask);
        g_revealed_count = 0;
        questor(5);
        s2 = quest_begin("M0B00Y00", 851);
        check_expect(s2 == 0, "quest: M0B00Y00 did not start against the stub map");
        q2 = quest_at(s2);
        check_expect(q2 && q2->place[0].bound && q2->place[1].bound && q2->place[0].index != 10 && q2->place[1].index != 10 && q2->place[0].index != q2->place[1].index &&
                     (q2->place[0].type == 4 || q2->place[0].type == 10) && !strcmp(q2->place[0].name, q2->place[0].index == 11 ? "Dungeon One" : q2->place[0].index == 12 ? "Dungeon Two" : "Dungeon Three"),
                     "quest: the two dungeons were not two different dungeons of the region other than the current location");
        check_expect(q2 && q2->timer[0].delay == (((100u + 2880u) * 384u >> 8) + 10080u) * 2u && !(q2->timer[0].flags & 64), "quest: the timer's delay is not the estimate, a week for the kind, doubled, or it runs before op 12");
        g_spawned = 0;
        quest_run();
        check_expect((q2->timer[0].flags & 64) && g_revealed_count == 1 && g_revealed[0] == q2->place[0].ordinal, "quest: op 12 did not start the timer or op 19 did not show the first dungeon");
        {
            char said2[1024], raw2[1024];

            real_text("M0B00Y00", 1002, 0, raw2, sizeof(raw2));
            quest_expand(s2, raw2, said2, sizeof(said2), 0, 0);
            check_expect(strstr(said2, q2->place[0].name) != 0 && strstr(said2, "in 21 days") != 0, "quest: the offer's ___mondung_ and =1stparton_ are not the dungeon's name and the days (14550 * 2 = 29100 minutes is 21 days)");
        }
        /* Foes: op 22 placed one of the three beasts in the first dungeon, not yet made; when that dungeon is loaded its creature is made with the foe's key, and its death sets the state of
         * the op that waits for it (1020 for a werebeast, 1021 for the bear). */
        {
            int f, placed, number;

            placed = -1;
            for (f = 0; f < 3; f++) { if (q2->foe[f].placed) { placed = f; } }
            check_expect(placed >= 0 && g_spawned == 0, "quest: op 22 did not place one beast, or made it before its dungeon was loaded");
            check_expect(placed >= 0 && quest_foe_at_site(q2, placed, q2->place[0].region, q2->place[0].index, -1, -1) &&
                         !quest_foe_at_site(q2, placed, q2->place[0].region, q2->place[1].index, -1, -1),
                         "quest: the placed beast's art should be needed in its own dungeon");
            quest_location_loaded(q2->place[0].region, q2->place[0].index);
            check_expect(g_spawned == 1 && g_spawn_kind[0] == q2->qbn.foe[placed].type && g_spawn_thing[0] == QUEST_FOE_THING(q2->foe[placed].number, 0), "quest: the beast was not made with its type and key when its dungeon loaded");
            quest_location_loaded(q2->place[0].region, q2->place[0].index);
            check_expect(g_spawned == 1, "quest: the beast was made twice");
            number = q2->foe[placed].number;
            g_said = 0;
            quest_foe_hit(number);
            quest_foe_killed(number);
            check_expect(quest_state(s2, 1) == 1 && q2->qbn.foe[placed].killed == 1 && g_said >= 1, "quest: the beast's death did not set S1 and say its message");
        }
        spent = 0;
        state_pass_minutes(29100);
        quest_run();
        check_expect(quest_at(s2) != 0 && !quest_state_by_hash(s2, qbn_hash("1stparton")), "quest: the timer expired at its delay, not after it");
        state_pass_minutes(2);
        quest_run();
        check_expect(!quest_at(s2), "quest: the expired timer's state did not end the quest by op 6");
        (void)spent;
        /* Won: the beast killed, the questgiver spoken to (event 28), then op 14, op 4 (+5 with the faction, the gold paid) and op 6 end it. Never rewarded costs -2 instead. */
        quest_reset();
        questor(9);
        s2 = quest_begin("M0B00Y00", 851);
        check_expect(s2 >= 0, "quest: M0B00Y00 did not start for the win");
        if (s2 >= 0) {
            int rep, gold, amount, f;

            quest_run();
            amount = quest_at(s2)->item[0].amount;
            check_expect(quest_at(s2)->item[0].gold && amount >= 1, "quest: the reward gold was not rolled");
            rep = faction_rep(851); gold = character_state()->gold;
            for (f = 0; f < 3; f++) { quest_foe_killed(quest_at(s2)->foe[f].number); }
            quest_run();
            check_expect(quest_at(s2) != 0 && character_state()->gold == gold, "quest: the reward came before the questgiver was spoken to");
            /* Saved mid-quest and read back: the quest, its rolled gold, bound places, timer, foes, states and the logbook come back, and it can still be finished. */
            {
                static df_u8 blob[TEST_QUEST_BUFFER];
                int len, s3, st1, ord0, delay;
                char log1[2048], log2[2048];

                st1 = quest_state(s2, 1); ord0 = quest_at(s2)->place[0].ordinal; delay = (int)quest_at(s2)->timer[0].delay;
                logbook_text(log1, sizeof(log1));
                len = quest_pack(blob, sizeof(blob));
                check_expect(len > 64 && len < 4096, "quest: the packed quests are not a few hundred bytes");
                quest_reset();
                check_expect(quest_unpack(blob, len) == 1, "quest: the packed quests were not read back");
                s3 = s2;
                check_expect(quest_at(s3) != 0 && !strcmp(quest_at(s3)->qbn.name, "M0B00Y00") && quest_at(s3)->qbn.faction == 851 && quest_at(s3)->item[0].amount == amount &&
                             quest_state(s3, 1) == st1 && quest_at(s3)->place[0].ordinal == ord0 && (int)quest_at(s3)->timer[0].delay == delay && quest_person_busy(9),
                             "quest: the quest read back is not the one saved");
                logbook_text(log2, sizeof(log2));
                check_expect(!strcmp(log1, log2) && log1[0], "quest: the logbook was not kept through the pack");
                check_expect(quest_unpack(blob, len - 1) == 0 && !quest_at(s3) && quest_unpack(blob, 0) == 1, "quest: damaged bytes were accepted, or no bytes left a quest running");
                quest_unpack(blob, len);
            }
            check_expect(quest_talk(9, 851), "quest: the questgiver's talk was not taken");
            quest_run();
            check_expect(!quest_at(s2) && character_state()->gold == gold + amount && faction_rep(851) > rep, "quest: the win did not pay the gold, raise the reputation and end the quest");
        }
        quest_reset();
        questor(10);
        s2 = quest_begin("M0B00Y00", 851);
        if (s2 >= 0) {
            int rep;

            quest_run();
            rep = faction_rep(851);
            state_pass_minutes(60000);
            quest_run(); quest_run();
            check_expect(!quest_at(s2) && faction_rep(851) < rep, "quest: a quest that ran out of time did not cost reputation");
        }
        quest_reset();
        quest_set_world(0);
    }
    check_cures();
    check_timed_rats();
    check_timed_bats();
}
