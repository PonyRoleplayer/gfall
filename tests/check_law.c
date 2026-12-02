#include "../apps/gfall/sound.h"
#include "game/dagger/play/play.h"
#include "check_law.h"
#include "check_util.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/play/character/chargen.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/people/bank.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/formats/img.h"
#include "engine/assets/vfs.h"
#include "engine/scene/clock.h"
#include "engine/core/mem.h"
#include "../apps/gfall/seam.h"
#include <stdio.h>
#include <string.h>

static void set_legal(int region, int legal)
{
    region_add_legal(region, legal - region_legal(region));
}

static df_u32 letter(int value)
{
    df_u32 id;

    id = item_create(game_state()->inventory_id, 27, 2, 0);
    object_edit(id)->value = value;
    return id;
}

void check_law(void)
{
    Court court;
    CourtStep step;
    CourtGuilds none;
    CourtGuilds guilds;
    int i, ok, severe, before, region = 17;

    none.brotherhood_rank = none.thieves_rank = -1;
    guilds.brotherhood_rank = guilds.thieves_rank = 19;

    /* FALL.EXE's tables: the losses by crime id, a fine row's four numbers, the names. */
    check_expect(crime_loss(4) == 8 && crime_loss(5) == 20 && crime_loss(11) == 75 && crime_loss(0) == 0, "law: the reputation losses are not FALL.EXE's");
    check_expect(!strcmp(crime_name(4), "Assault") && !strcmp(crime_name(5), "Murder") && !strcmp(crime_name(1), "Attempted Breaking and Entering"), "law: the crime names");

    /* Assault at no standing: the fine row 6 x 1000, 10..1500, so 1000 and 25 coins each of 40 gold or 3 days; the sums hold. */
    character_state()->gold = 100000;
    set_legal(region, 0);
    ok = 1;
    for (i = 0; i < 60; i++) {
        court_open(&court, CRIME_ASSAULT, region, &none, &step);
        ok = ok && court.severity == 2 && court.fine % 40 == 0 && court.days % 3 == 0 && court.fine / 40 + court.days / 3 == 25 && step.text[0] == TEXT_COURT_ASK;
    }
    check_expect(ok, "law: an assault at no standing is not 25 coins of 40 gold or 3 days");
    /* The standing raises the fine either way: -50 is 1000 + 50 * 6 = 1300 (32 coins); +20 is 1120 (28 coins). Murder is 10000 (250 coins). */
    set_legal(region, -50);
    court_open(&court, CRIME_ASSAULT, region, &none, &step);
    check_expect(court.fine / 40 + court.days / 3 == 32, "law: an assault at -50 is not a fine of 1300");
    set_legal(region, 20);
    court_open(&court, CRIME_ASSAULT, region, &none, &step);
    check_expect(court.fine / 40 + court.days / 3 == 28, "law: an assault at +20 is not a fine of 1120");
    set_legal(region, 0);
    court_open(&court, CRIME_MURDER, region, &none, &step);
    check_expect(court.fine / 40 + court.days / 3 == 250, "law: murder is not a fine of 10000");
    /* Smuggling's row has a most of 0: it is no fine at all (the table's own clamp). */
    court_open(&court, CRIME_SMUGGLING, region, &none, &step);
    check_expect(court.fine == 0 && court.days == 0, "law: smuggling's row does not clamp to nothing");
    check_expect(!court_open(&court, 0, region, &none, &step), "law: no crime opened a court");

    /* Short of gold: what cannot be paid is a day for each forty, and the fine is what there is. */
    character_state()->gold = 200;
    set_legal(region, 0);
    court_open(&court, CRIME_ASSAULT, region, &none, &step);
    check_expect(court.fine <= 200 && court.fine / 40 + court.days / 3 >= 0 && court.fine == (court.fine > 200 ? 200 : court.fine), "law: a short purse was not the fine");
    check_expect(court.fine == 200 || court.fine % 40 == 0, "law: a short purse's fine");

    /* The harsher the standing the likelier a banishment (severity 0): at -100 it is seven in eight. */
    character_state()->gold = 100000;
    set_legal(region, -100);
    severe = 0;
    for (i = 0; i < 400; i++) {
        court_open(&court, CRIME_ASSAULT, region, &none, &step);
        severe += court.severity == 0;
    }
    check_expect(severe > 300 && severe < 390, "law: at -100 a banishment is not about seven times in eight");
    set_legal(region, 0);

    /* Accepting a sentence of severity 2: half the fine and the days; the gold is taken and the sentence's reputation given back (3 for assault). */
    court_open(&court, CRIME_ASSAULT, region, &none, &step);
    {
        int fine, days, gold;

        fine = court.fine >> 1;
        days = court.days >> 1;
        gold = character_state()->gold;
        court_accept(&court, &step);
        check_expect(step.gold_taken == fine && character_state()->gold == gold - fine, "law: accepting did not take half the fine");
        check_expect(step.serve_days == days && step.release == RELEASE_STREET && step.done && !court.open, "law: accepting did not serve half the days and set free in the street");
        check_expect(region_legal(region) == 3 + (days ? 3 : 0), "law: the sentence did not give back 3 (twice, when days are served: the original's state 3 restores again)");
    }
    set_legal(region, 0);
    /* Not enough gold to pay: every coin and letter goes, days are added, texts 8052 then 8055. */
    character_state()->gold = 10;
    letter(5);
    court.open = 1;
    court.region = region;
    court.crime = 3;
    court.change = 4;
    court.severity = 2;
    court.fine = 400;
    court.days = 6;
    court_accept(&court, &step);
    check_expect(gold_total() == 0 && step.text[0] == TEXT_COURT_SHORT && step.text[1] == TEXT_COURT_SENTENCE && step.serve_days == 3 + ((200 - 15) / 40 + 1),
                 "law: an unpayable fine did not take everything and add a day for each forty short");

    /* Severity 0 and 1: the punishment flags and where they are put. */
    set_legal(region, 0);
    court.open = 1; court.region = region; court.severity = 0; court.fine = 40; court.days = 3; court.change = 4;
    court_accept(&court, &step);
    check_expect(step.text[0] == TEXT_COURT_BANISHED && step.flag == 1 && (law_state()->punishment[region] & 1) && step.release == RELEASE_STREET, "law: a banishment");
    court.open = 1; court.severity = 1;
    court_accept(&court, &step);
    check_expect(step.text[0] == TEXT_COURT_DEATH && step.flag == 2 && (law_state()->punishment[region] & 2) && step.release == RELEASE_BANISHED, "law: a death sentence");

    /* A plea: Personality and the skill over two, plus the standing, 5 to 95; the best plea at no standing is acquitted nine times in ten. */
    ok = 0;
    for (i = 0; i < 200; i++) {
        character_state()->gold = 100000;
        set_legal(region, 0);
        court_open(&court, CRIME_ASSAULT, region, &none, &step);
        court_plead(&court, 0, 100, 100, &step);
        ok += step.text[0] == TEXT_COURT_ACQUITTED && step.release == RELEASE_ACQUITTED;
    }
    check_expect(ok > 170 && ok < 200, "law: a plea of 100 and 100 was not acquitted about nineteen in twenty");
    ok = 0;
    for (i = 0; i < 200; i++) {
        set_legal(region, 0);
        court_open(&court, CRIME_ASSAULT, region, &none, &step);
        court_plead(&court, 1, 0, 0, &step);
        ok += step.text[0] == TEXT_COURT_ACQUITTED;
    }
    check_expect(ok < 40, "law: a plea of 0 and 0 was acquitted too often");

    /* A guild may clear it at once: the Dark Brotherhood murder and assault, the Thieves Guild breaking, trespass and pickpocketing. */
    court_open(&court, CRIME_MURDER, region, &guilds, &step);
    check_expect(step.done && step.text[0] == TEXT_GUILD_BROTHERHOOD && !court.open, "law: the Brotherhood did not clear a murder");
    court_open(&court, CRIME_PICKPOCKETING, region, &guilds, &step);
    check_expect(step.done && step.text[0] == TEXT_GUILD_THIEVES, "law: the Thieves Guild did not clear a pickpocketing");
    court_open(&court, CRIME_THEFT, region, &guilds, &step);
    check_expect(!step.done && step.text[0] == TEXT_COURT_ASK, "law: a guild cleared a theft");

    /* The penalty when a guard strikes: the loss off the standing. */
    set_legal(region, 0);
    crime_penalty(region, CRIME_ASSAULT);
    check_expect(region_legal(region) == -8, "law: a guard's blow for assault did not cost 8");
    set_legal(region, 0);

    /* The purse: a letter that covers it is lessened; else the letters in order, then the coins. */
    {
        df_u32 a, b;

        character_state()->gold = 50;
        a = letter(100);
        b = letter(30);
        before = gold_total();
        check_expect(before == 180, "law: the purse's total");
        gold_spend(120);
        check_expect(gold_total() == 60 && !object_at(a) && object_at(b) && object_at(b)->value == 10 && character_state()->gold == 50,
                     "law: 120 from letters of 100 and 30 did not use up the first and lessen the second");
        gold_spend(40);
        check_expect(character_state()->gold == 10 && object_at(b)->value == 10, "law: coins cover a spend first");
    }
    /* The decay at each 161280 minutes (not while a sentence is served), the crime noted by a caller. */
    set_legal(region, 5);
    state_pass_minutes(161280u - game_state()->minutes % 161280u);
    check_expect(region_legal(region) == 4, "law: the legal standing did not drift one point at 161280 minutes");
    law_serving(1);
    state_pass_minutes(161280u);
    law_serving(0);
    check_expect(region_legal(region) == 4, "law: the legal standing drifted while a sentence was served");
    law_note(CRIME_VAGRANCY);
    check_expect(law_state()->crime == CRIME_VAGRANCY, "law: the crime was not noted");
    check_expect(law_valid(law_state()), "law: the state is not valid after use");
}

/* ---- Guards, the arrest and the court screen ---- */
static int g_present, g_spawned, g_dungeon, g_bits, g_count, g_released;

static int fake_present(void) { return g_present; }
static int fake_count(void) { return g_count; }
static int fake_spawn(void) { g_spawned++; return 1; }
static int g_converted;
/* Only a guard's sight is counted: a full summons (0) converts nobody here, so the world's spawn makes the guards as before. */
static int fake_convert(int guards_only) { if (!guards_only) { return 0; } g_converted++; return 1; }
static int fake_witnesses(void) { return g_bits; }
static int fake_dungeon(void) { return g_dungeon; }
static void fake_release(int where) { g_released = where; }
/*
 * The street's fighters for the law's rows (law.h, StreetRoll): what the fake street holds at a save (two: a wounded guard of the watch still counting, and a class person who
 * gave up), and what a load asked it to make again.
 */
#define STREET_TEST_ROWS 2
#define STREET_TEST_FOLK_ARCHIVE 485
#define STREET_TEST_FOLK_CLASS 4
#define STREET_TEST_HEALTH 7
#define STREET_TEST_MAXIMUM 30
#define STREET_TEST_GIVE_UP 123
#define STREET_TEST_SHIFT 4096.0f
static const StreetRoll g_street_rows[STREET_TEST_ROWS] = {
    { STREET_BACK_USED | STREET_BACK_AWAKE, ENEMY_CITY_WATCH, ENEMY_ARCHIVE_WATCH, 100.0f, 8.0f, -200.0f, STREET_TEST_HEALTH, STREET_TEST_MAXIMUM, STREET_TEST_GIVE_UP },
    { STREET_BACK_USED, ENEMY_FIRST_CLASS + STREET_TEST_FOLK_CLASS, STREET_TEST_FOLK_ARCHIVE, -300.0f, 0.0f, 400.0f, STREET_TEST_MAXIMUM, STREET_TEST_MAXIMUM, 0 }
};
static StreetRoll g_street_made[STREET_ROWS];
static int g_street_here, g_street_ready, g_street_asked, g_street_made_n;
static int fake_capture(StreetRoll *rows, int most)
{
    int i;

    for (i = 0; i < g_street_here && i < most; i++) { rows[i] = g_street_rows[i]; }
    return i;
}
static int fake_restore(const StreetRoll *row)
{
    g_street_asked++;
    if (!g_street_ready || g_street_made_n >= STREET_ROWS) { return 0; }
    g_street_made[g_street_made_n++] = *row;
    return 1;
}
static int street_row_same(const StreetRoll *a, const StreetRoll *b)
{
    return a->flags == b->flags && a->kind == b->kind && a->archive == b->archive && a->x == b->x && a->y == b->y && a->z == b->z && a->health == b->health && a->maximum == b->maximum &&
           a->give_up == b->give_up;
}

static void shot(const char *name)
{
    const df_u8 *pixels, *palette;
    char path[96];
    FILE *file;
    int i;

    seam_present();
    pixels = seam_screen(&palette);
    snprintf(path, sizeof(path), "build/gfall-%s.ppm", name);
    file = fopen(path, "wb");
    if (!file || !pixels || !palette) {
        if (file) {
            fclose(file);
        }
        return;
    }
    fprintf(file, "P6\n320 200\n255\n");
    for (i = 0; i < 64000; i++) {
        fwrite(palette + pixels[i] * 3, 1, 3, file);
    }
    fclose(file);
}

static void click(int cx, int cy)
{
    PlayIn in;

    mem_zero(&in, sizeof(in));
    in.cx = cx;
    in.cy = cy;
    in.on_picture = 1;
    in.mouse_pressed = 1;
    possessions_frame(&in);
}

static int court_button_y(void)
{
    int lines = possessions_ask_lines();

    return box_button_y(lines) + possessions_ask_offset(lines);
}

/* The sounds a blow plays: how many times the guard's soft halt was heard. */
static int g_halt_heard;
static void halt_heard(int id) { if (id == SOUND_HALT_WEAK) { g_halt_heard++; } }

static void check_court_buttons(int first_frame)
{
    const df_u8 *pixels = seam_screen(0);
    const df_u8 *art;
    df_u32 size;
    ImgPicture court;
    int y = court_button_y();
    int row, side, match = 1;

    art = vfs_read("BUTTONS.RCI", &size);
    if (!pixels || !art || size < (df_u32)(first_frame+2)*CHOICE_W*CHOICE_H ||
        !img_load("CORT01I0.IMG", &court) || y < 134 || y+CHOICE_H > 194) {
        check_expect(0, "court: themed buttons, background or layout are unavailable");
        return;
    }
    for (side = 0; side < 2; side++) {
        int x = side ? CHOICE_X1 : CHOICE_X0;
        const df_u8 *button = art + (first_frame+side)*CHOICE_W*CHOICE_H;

        for (row = 0; row < CHOICE_H; row++) {
            match &= !memcmp(pixels + (y+row)*320+x, button+row*CHOICE_W, CHOICE_W);
        }
    }
    check_expect(match && !memcmp(pixels+court.y*320+court.x, court.pixels, court.width),
                 "court: the original buttons should appear on the parchment over the courtroom");
}

/* The watch's roll for a pass of time: only a region under -10 or banished rolls, at 4 % and 9 %, and a hit is Criminal Conspiracy. */
void check_law_time_pass_hook(void)
{
    int i, hits, region = 17;

    region_add_legal(region, -region_legal(region));
    law_state()->punishment[region] = 0;
    hits = 0;
    for (i = 0; i < 300; i++) { law_state()->crime = 0; law_time_pass(region); hits += law_state()->crime == CRIME_CONSPIRACY; }
    check_expect(hits == 0, "law: a region of good standing rolled the watch");
    region_add_legal(region, -30);
    hits = 0;
    for (i = 0; i < 2000; i++) { law_state()->crime = 0; law_time_pass(region); hits += law_state()->crime == CRIME_CONSPIRACY; }
    check_expect(hits > 30 && hits < 140, "law: the roll under -10 is not about 4 in 100");
    region_add_legal(region, 30);
    law_state()->punishment[region] = PUNISH_BANISHED;
    hits = 0;
    for (i = 0; i < 2000; i++) { law_state()->crime = 0; law_time_pass(region); hits += law_state()->crime == CRIME_CONSPIRACY; }
    check_expect(hits > 120 && hits < 260, "law: the banished roll is not about 9 in 100");
    law_state()->punishment[region] = 0;
    law_state()->crime = 0;
}

void check_law_guards(void)
{
    static const GuardWorld world = { fake_present, fake_count, fake_spawn, fake_witnesses, fake_dungeon, 0, fake_convert, fake_capture, fake_restore };
    const Possessions *view;
    Court court;
    CourtStep step;
    CourtGuilds none;
    const int region = 17;
    int made, i, gold, steps;
    int season, scale;
    df_u32 minutes;

    none.brotherhood_rank = none.thieves_rank = -1;
    guards_set_world(&world);
    guards_reset();

    /* Summoning: 2 to 5 guards made at once; nothing in a dungeon or past ten creatures; a witness starts a timer of 5 to 10 seconds. */
    g_present = g_dungeon = g_bits = g_count = g_spawned = 0;
    made = guards_summon(1);
    check_expect(made >= 2 && made <= 5 && g_spawned == made, "guards: summoning did not make two to five");
    g_spawned = 0;
    g_dungeon = 1;
    check_expect(guards_summon(1) == 0 && g_spawned == 0, "guards: the watch came in a dungeon");
    g_dungeon = 0;
    g_count = 11;
    check_expect(guards_summon(1) == 0, "guards: the watch came past ten creatures");
    g_count = 0;
    g_bits = 0;
    guards_summon(0);
    check_expect(guards_timer() < 0.0f, "guards: a crime no one saw started the timer");
    g_bits = 1;
    guards_summon(0);
    check_expect(guards_timer() >= 5.0f && guards_timer() <= 10.0f, "guards: a witness did not start a timer of 5 to 10 seconds");
    g_spawned = 0;
    for (i = 0; i < 12 && guards_timer() >= 0.0f; i++) {
        guards_tick(1.0f);
    }
    check_expect(guards_timer() < 0.0f && g_spawned >= 2, "guards: the timer ran out and brought no watch");
    g_bits = 2;
    g_spawned = 0; g_converted = 0;
    guards_summon(0);
    check_expect(g_converted == 1, "guards: a guard's witness did not call the watch at once");

    /* The first blow with guards about is the offer to surrender, once; the crime's loss is taken then. */
    law_note(CRIME_ASSAULT);
    set_legal(region, 0);
    g_present = 1;
    check_expect(law_blow(region) == BLOW_ASK && region_legal(region) == -8, "guards: the first blow did not ask, at a cost of 8");
    check_expect(law_blow(region) == BLOW_FREE, "guards: a second blow asked again");
    g_present = 0;
    law_calm();
    g_present = 1;
    check_expect(law_blow(region) == BLOW_ASK, "guards: the question did not come again after the guards were gone");
    check_expect(region_legal(region) == -8, "guards: the crime's penalty was taken again at the second offer");
    law_calm();

    /* Wanted (GFALL's): the watch called for a crime, lost; a guard that sees the player sets on them, and not once the court sat. */
    guards_reset(); law_note(CRIME_ASSAULT); g_present = 1; g_bits = 2; g_converted = 0;
    guards_summon(0);
    check_expect(law_wanted(), "guards: calling the watch for a crime did not make the player wanted");
    g_converted = 0; g_present = 1;
    guards_tick(WANTED_LOOK_SECONDS+0.1f);
    check_expect(g_converted == 0, "guards: a pursued player was set on again");
    g_present = 0; g_bits = 0;
    guards_tick(WANTED_LOOK_SECONDS+0.1f);
    check_expect(g_converted == 0, "guards: a guard that did not see the player set on them");
    g_bits = 2;
    guards_tick(WANTED_LOOK_SECONDS+0.1f);
    check_expect(g_converted == 1, "guards: a wanted player in a guard's sight was not set on");
    set_legal(region, 5);
    law_guards_or_court(0, region, &none, &court, &step);
    check_expect(!law_wanted(), "guards: an arrest left the player wanted");
    guards_reset(); law_note(CRIME_ASSAULT); g_bits = 2;
    guards_summon(0);
    check_expect(law_wanted(), "guards: a second call did not make the player wanted");
    state_pass_minutes(WANTED_MINUTES+1);
    check_expect(!law_wanted(), "guards: the player stayed wanted for ever");
    g_bits = 0; g_present = 0;
    guards_reset();

    /*
     * The street's fighters are kept (GFALL's; law.h, StreetRoll): a save writes a row for each as the street has it, a loaded state owes them, and the street makes each again as
     * it was, once, when it can; a save made before they are back still holds them. Until version 31 a count of guards was kept and that many fresh ones were made near the player.
     */
    {
        LawState bad;
        int tick;

        g_street_here = STREET_TEST_ROWS; g_street_ready = 0; g_street_asked = g_street_made_n = 0;
        law_capture();
        check_expect(street_row_same(&law_state()->street[0], &g_street_rows[0]) && street_row_same(&law_state()->street[1], &g_street_rows[1]) &&
                     !law_state()->street[STREET_TEST_ROWS].flags && law_valid(law_state()), "street rows: a save did not take the street's fighters as the street gave them");
        g_street_here = 0;
        law_fresh(); law_restored();
        check_expect(law_owed() == STREET_TEST_ROWS, "street rows: a loaded state does not owe the street its fighters");
        guards_tick(0.1f);
        check_expect(g_street_asked == STREET_TEST_ROWS && g_street_made_n == 0 && law_owed() == STREET_TEST_ROWS, "street rows: a street not ready was not asked, or lost its fighters");
        /* Not asked again every frame: each try is a search for floor. */
        guards_tick(STREET_RESUME_EVERY/4);
        check_expect(g_street_asked == STREET_TEST_ROWS, "street rows: the street was asked again before the wait was over");
        /* Saved before they are back: the rows are still the save's. */
        law_capture();
        check_expect(street_row_same(&law_state()->street[0], &g_street_rows[0]) && street_row_same(&law_state()->street[1], &g_street_rows[1]),
                     "street rows: a save made before the load's fighters were back lost them");
        /* The stream's origin moves under them. */
        law_shift(STREET_TEST_SHIFT, -STREET_TEST_SHIFT);
        g_street_ready = 1;
        guards_tick(STREET_RESUME_EVERY);
        check_expect(g_street_made_n == STREET_TEST_ROWS && law_owed() == 0 &&
                     g_street_made[0].x == g_street_rows[0].x - STREET_TEST_SHIFT && g_street_made[0].z == g_street_rows[0].z + STREET_TEST_SHIFT &&
                     g_street_made[0].health == STREET_TEST_HEALTH && g_street_made[0].give_up == STREET_TEST_GIVE_UP && (g_street_made[0].flags & STREET_BACK_AWAKE) &&
                     g_street_made[1].archive == STREET_TEST_FOLK_ARCHIVE && g_street_made[1].kind == ENEMY_FIRST_CLASS + STREET_TEST_FOLK_CLASS &&
                     !(g_street_made[1].flags & STREET_BACK_AWAKE),
                     "street rows: the load's fighters were not made again as they were, moved with the origin");
        guards_tick(STREET_RESUME_EVERY);
        check_expect(g_street_made_n == STREET_TEST_ROWS, "street rows: the fighters were made a second time");
        /* A street that never takes them is let go of after a while; a dungeon is no street at all. */
        g_street_ready = 0; g_street_made_n = 0;
        law_restored();
        for (tick = 0; tick < (int)(STREET_RESUME_SECONDS/STREET_RESUME_EVERY) + 1; tick++) { guards_tick(STREET_RESUME_EVERY); }
        check_expect(law_owed() == 0 && g_street_made_n == 0, "street rows: fighters no street took were owed for ever");
        law_restored(); g_dungeon = 1;
        guards_tick(0.1f);
        g_dungeon = 0;
        check_expect(law_owed() == 0, "street rows: a dungeon was owed the street's fighters");
        /* A new game owes nothing of the game before. */
        law_restored(); law_fresh();
        check_expect(law_owed() == 0, "street rows: a session's start left the last game's fighters owed");
        /* What a save's reader refuses: a row of another archive, dead, healthier than its most, counting longer than any creature, or with a flag no build writes. */
        bad = *law_state(); bad.street[0].archive = ENEMY_ARCHIVE_CLASSIC;
        check_expect(!law_valid(&bad), "street rows: a row of a creature's archive was taken");
        bad = *law_state(); bad.street[1].kind = ENEMY_CITY_WATCH;
        check_expect(!law_valid(&bad), "street rows: a guard of the watch in a class person's archive was taken");
        bad = *law_state(); bad.street[1].kind = ENEMY_FIRST_CLASS + ENEMY_CLASS_COUNT;
        check_expect(!law_valid(&bad), "street rows: a class past the last was taken");
        bad = *law_state(); bad.street[0].health = 0;
        check_expect(!law_valid(&bad), "street rows: a dead fighter's row was taken");
        bad = *law_state(); bad.street[0].health = STREET_TEST_MAXIMUM + 1;
        check_expect(!law_valid(&bad), "street rows: a row healthier than its most was taken");
        bad = *law_state(); bad.street[0].give_up = FOE_GIVE_UP_MOST + 1;
        check_expect(!law_valid(&bad), "street rows: a row counting longer than the watch was taken");
        bad = *law_state(); bad.street[0].flags |= STREET_BACK_FLAGS + 1;
        check_expect(!law_valid(&bad), "street rows: a row with an unknown flag was taken");
        mem_zero(law_state()->street, sizeof(law_state()->street));
    }
    g_bits = 0; g_present = 0;
    guards_reset();

    /* A session's start (a new game, a load) forgets what the law held between frames: a summons counting down and the court's grace belong to the game played before. */
    law_note(CRIME_ASSAULT); g_bits = 1;
    guards_summon(0);
    court_restore_vitals();
    check_expect(guards_timer() >= 0.0f && law_grace(), "session: there was no summons on its way and no grace to test with");
    law_fresh();
    g_spawned = 0; g_converted = 0;
    guards_tick((float)GUARDS_DELAY_MAX+1.0f);
    check_expect(guards_timer() < 0.0f && g_spawned == 0 && g_converted == 0, "session: a summons of the game before brought the watch to this one");
    check_expect(!law_grace(), "session: the court's grace of the game before was left on");
    g_bits = 0; g_present = 0;
    guards_reset();

    /* Brought down or surrendered: below -20 and not surrendered is death; surrendered is the court. */
    set_legal(region, -50);
    check_expect(law_guards_or_court(0, region, &none, &court, &step) == ARREST_DEATH && character_state()->health == 1, "guards: -50 and no surrender was not death at health 1");
    check_expect(law_guards_or_court(1, region, &none, &court, &step) == ARREST_COURT && court.open, "guards: a surrender at -50 did not open the court");
    set_legal(region, 5);
    check_expect(law_guards_or_court(0, region, &none, &court, &step) == ARREST_COURT, "guards: a good standing was not tried");

    /* The screen: a blow asks, Yes sits the court, Guilty is accepted through its messages, and the court sets the player free. */
    possessions_reset();
    possessions_set_court(0, fake_release);
    guards_reset();
    set_legal(region, 0);
    law_note(CRIME_ASSAULT);
    character_state()->gold = 5000;
    character_state()->max_health = 30;
    character_state()->health = 30;
    g_present = 1;
    law_grace_end();
    view = possessions_state();
    g_halt_heard = 0; set_sound(halt_heard);
    damage_player(5, -1);
    set_sound(gfall_play_sound);
    check_expect(view->page == VIEW_COURT && view->prompt == PROMPT_ASK && character_state()->health == 30 && view->offer[0], "court: the first blow did not ask to surrender, holding the blow back");
    /* The guard's soft "Halt" as the offer opens, once (ours, SOUND_HALT_WEAK). */
    check_expect(g_halt_heard == 1, "court: the guard's soft halt was not heard once as the offer opened");
    shot("court-surrender");
    {
        const df_u8 *pixels = seam_screen(0);
        int y = court_button_y();

        check_expect(pixels && !pixels[10*320+50] && pixels[(y+3)*320+CHOICE_X0+3],
                     "court: the surrender question should use parchment and the themed button over the world");
        click(CHOICE_X0 + CHOICE_W/2, y + CHOICE_H/2);
    }
    check_expect(view->court.open && view->prompt == PROMPT_ASK, "court: surrendering did not put the question of guilt");
    shot("court-ask");
    check_court_buttons(15);
    /* A 33-day sentence starting on the last day of winter. */
    ((GameState *)game_state())->minutes = 59u * MINUTES_PER_DAY + 720u;
    state_calendar();
    season = clock_season();
    ((Possessions *)view)->court.severity = 2;
    ((Possessions *)view)->court.fine = 80;
    ((Possessions *)view)->court.days = 66;
    gold = character_state()->gold;
    minutes = game_state()->minutes;
    click(117, 125);
    check_expect(view->court.open && view->prompt == PROMPT_ASK, "court: clicking the old button position should leave the accusation up");
    click(CHOICE_X0 + CHOICE_W/2, court_button_y() + CHOICE_H/2);
    /* Messages follow: a click goes on through each; the court ends by setting the player free and the page closed. */
    for (steps = 0; steps < 8 && view->page == VIEW_COURT; steps++) {
        if (steps == 0) { shot("court-sentence"); }
        click(160, 100);
    }
    check_expect(view->page == VIEW_NONE && g_released == RELEASE_STREET, "court: the sentence did not end with the player set free in the street");
    check_expect(character_state()->gold < gold && character_state()->health == character_state()->max_health, "court: the fine was not taken, or vitals not restored");
    check_expect(game_state()->minutes == minutes + 33 * MINUTES_PER_DAY + COURT_CLOSE_MINUTES &&
                 clock_season() != season && !law_is_serving(), "court: a 33-day term should finish in the next season");
    check_expect(law_grace(), "court: no grace after the sentence");
    law_grace_end();

    law_note(CRIME_ASSAULT);
    set_legal(region, 0);
    check_expect(possessions_surrender(), "court: the second case should offer surrender");
    click(CHOICE_X0 + CHOICE_W/2, court_button_y() + CHOICE_H/2);
    click(CHOICE_X1 + CHOICE_W/2, court_button_y() + CHOICE_H/2);
    shot("court-plea");
    check_court_buttons(17);
    random_seed(0);
    click(CHOICE_X0 + CHOICE_W/2, court_button_y() + CHOICE_H/2);
    minutes = game_state()->minutes;
    click(160, 100);
    check_expect(view->page == VIEW_NONE && g_released == RELEASE_ACQUITTED &&
                 game_state()->minutes == minutes + COURT_CLOSE_MINUTES,
                 "court: the next case should acquit and return the player to the world");
    minutes = game_state()->minutes;
    scale = clock_scale();
    clock_set_scale(CLOCK_SCALE_MAX);
    state_frame(0.1f);
    clock_set_scale(scale);
    check_expect(game_state()->mode == GAME_WORLD && !game_state()->depth &&
                 game_state()->minutes > minutes, "court: live time should run again after prison and acquittal");
    guards_set_world(0);
    guards_reset();
    possessions_set_court(0, 0);
    law_grace_end();
}
