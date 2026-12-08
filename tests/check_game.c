#include "engine/platform/fs.h"
#include "game/dagger/formats/texture.h"
#include "check_world.h"
#include "game/dagger/play/state.h"
#include "../apps/gfall/seam.h"
#include "../apps/gfall/screen/screen.h"
/*
 * GFALL slice 1. The sums and the click script do not need the hold.
 * The last part boots the seam and walks one body in Privateer's Hold
 * when ARENA2 is mounted.
 */

#include "check_util.h"
#include "check_state.h"
#include "check_standing.h"
#include "check_events.h"
#include "check_chatter.h"
#include "check_talkevents.h"
#include "check_trade.h"
#include "check_ui.h"

#include "engine/assets/level.h"
#include <stdio.h>
#include <string.h>
#include "engine/assets/vfs.h"
#include "engine/core/mem.h"
#include "engine/platform/input.h"
#include "engine/scene/body.h"
#include "engine/scene/walker.h"
#include "engine/scene/interact.h"
#include "engine/scene/stream.h"
#include "game/dagger/play/magic/magic.h"
#include "engine/ui/pic.h"
#include "game/dagger/formats/cif.h"
#include "engine/sound/sound.h"

#include "game/dagger/places/place.h"
#include "game/dagger/play/character/chargen.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/ui/ui.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/ui/screen.h"
#include "game/dagger/play/input/steer.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/character/vitals.h"
#include "check_combat.h"
#include "game/dagger/play/ui/movie.h"
#include "game/dagger/formats/vid.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/tables.h"
#include "game/dagger/tables/moons.h"
#include "game/dagger/play/moonsky.h"
#include "engine/gfx/sky.h"
#include "engine/scene/weather.h"

static int g_card_quads;
static float g_card_bottom, g_card_top, g_card_left, g_card_right;
static df_u32 g_card_handle;
void check_game_draw_reset(void) { g_card_quads = 0; }
int check_game_draw_count(void) { return g_card_quads; }
static df_u32 card_bytes(int side, int wide) { return side * side * (wide ? 2u : 1u); }
static int card_upload(const df_u8 *p, int side, int fmt, df_u32 addr, df_u32 *handle)
{
    (void)p; (void)side; (void)fmt; (void)addr;
    *handle = ++g_card_handle;
    return 1;
}
static void card_quad(df_u32 handle, float x0, float y0, float x1, float y1,
                      float s0, float t0, float s1, float t1)
{
    (void)handle; (void)x0; (void)y0; (void)x1; (void)y1;
    (void)s0; (void)t0; (void)s1; (void)t1;
    if (!g_card_quads || y1 < g_card_bottom) { g_card_bottom = y1; }
    if (!g_card_quads || y0 > g_card_top) { g_card_top = y0; }
    if (!g_card_quads || x0 < g_card_left) { g_card_left = x0; }
    if (!g_card_quads || x1 > g_card_right) { g_card_right = x1; }
    g_card_quads++;
}
static void card_release(df_u32 handle) { (void)handle; }
static void card_begin(int how, int alpha) { (void)how; (void)alpha; }
static void card_palette(int id, const df_u32 *table) { (void)id; (void)table; }
static void card_end(void) { }
static PicOps g_card = { card_bytes, card_upload, card_release, card_begin, card_palette, card_quad, card_end, 1 };

static int same(const char *a, const char *b)
{
    int i;

    if (!a || !b) {
        return 0;
    }
    for (i = 0; a[i] || b[i]; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

static void hold_down(unsigned char *held, int action)
{
    if (action >= 0 && action < ACTS) {
        held[action] = 1;
    }
}

static void check_steer(void)
{
    unsigned char held[ACTS];
    int i;
    int x;
    int y;

    for (i = 0; i < ACTS; i++) {
        held[i] = 0;
    }
    check_expect(key_region(held) == -1, "no steer key");
    hold_down(held, FORWARD);
    check_expect(key_region(held) == 1, "forward");
    hold_down(held, TURN_LEFT);
    check_expect(key_region(held) == 0, "forward left");
    held[FORWARD] = 0;
    check_expect(key_region(held) == 3, "turn left");
    hold_down(held, STRAFE);
    check_expect(key_region(held) == 6, "turn left plus strafe");
    for (i = 0; i < ACTS; i++) {
        held[i] = 0;
    }
    hold_down(held, FORWARD);
    hold_down(held, TURN_RIGHT);
    check_expect(key_region(held) == 2, "forward right");
    held[FORWARD] = 0;
    check_expect(key_region(held) == 5, "turn right");
    hold_down(held, SLIDE_RIGHT);
    check_expect(key_region(held) == 8, "slide right");
    for (i = 0; i < ACTS; i++) {
        held[i] = 0;
    }
    hold_down(held, BACK);
    check_expect(key_region(held) == 7, "back");
    held[BACK] = 0;
    hold_down(held, SLIDE_LEFT);
    check_expect(key_region(held) == 6, "slide left");

    /* Each ninth of a 320 x 200 view. Thirds are 106 and 66. */
    x = 50;
    y = 20;
    check_expect(mouse_region(x, y, 320, 200, 0, 0) == 0, "cell 0");
    check_expect(mouse_region(160, 20, 320, 200, 0, 0) == 1, "cell 1");
    check_expect(mouse_region(250, 20, 320, 200, 0, 0) == 2, "cell 2");
    check_expect(mouse_region(50, 90, 320, 200, 0, 0) == 3, "cell 3");
    check_expect(mouse_region(160, 90, 320, 200, 0, 0) == 4, "cell 4");
    check_expect(mouse_region(250, 90, 320, 200, 0, 0) == 5, "cell 5");
    check_expect(mouse_region(50, 170, 320, 200, 0, 0) == 6, "cell 6");
    check_expect(mouse_region(160, 170, 320, 200, 0, 0) == 7, "cell 7");
    check_expect(mouse_region(250, 170, 320, 200, 0, 0) == 8, "cell 8");
    for (i = 0; i < ACTS; i++) {
        held[i] = 0;
    }
    check_expect(steer_region(160, 160, 320, 200, 0, 0, held, 1) == -2, "bar suppresses the mouse");
    hold_down(held, FORWARD);
    check_expect(steer_region(160, 160, 320, 200, 0, 0, held, 1) == 1, "a steer key still wins on the bar");
    check_expect(bind_vk(INPUT_FORWARD) == KEY_UP, "forward is Up");
    check_expect(bind_vk(INPUT_FORWARD) != 'W', "forward is not W");
    check_expect(bind_vk(INPUT_TRAVEL_MAP) == 'W', "W is the travel map");
    check_expect(view_slow(11) == 4, "view key 23 halves then subtracts one");
}

static void check_hud(void)
{
    int sound;
    int which;
    int step;

    hud_reset();
    check_expect(hud_hit(5, 170) < 0, "the portrait's left edge misses");
    check_expect(hud_hit(6, 170) == 0, "just inside the portrait hits");
    check_expect(hud_hit(150, 160) == 2, "the mode button");
    hud_buttons(150, 160, 1, 0, 0, 0, &sound, &which, &step);
    check_expect(sound == 0, "a press does not fire");
    hud_buttons(150, 160, 0, 1, 0, 0, &sound, &which, &step);
    check_expect(sound == 203 && which == 2 && step == 1, "release on the same button");
    check_expect(hud_mode() == 1, "mode 0 to 1");
    hud_buttons(200, 160, 1, 0, 0, 0, &sound, &which, &step);
    hud_buttons(150, 160, 0, 1, 0, 0, &sound, &which, &step);
    check_expect(sound == 0 && hud_mode() == 1, "a release on another button does not fire");
    hud_buttons(150, 160, 2, 0, 0, 0, &sound, &which, &step);
    hud_buttons(150, 160, 0, 2, 0, 0, &sound, &which, &step);
    check_expect(step == -1 && hud_mode() == 0, "the right button steps back");
    hud_buttons(150, 160, 1, 0, 1, 0, &sound, &which, &step);
    check_expect(hud_pressed() == 255, "view mode without a cursor ignores the bar");
    check_expect(hud_overlay(5, 100, 1, 1, 1) == 2, "low health wins the overlay order");
    check_expect(hud_overlay(50, 100, 1, 1, 1) == 0, "under a spell is next");
    check_expect(hud_overlay(50, 100, 0, 1, 1) == 3, "poison before disease");
    check_expect(hud_overlay(50, 100, 0, 0, 0) == -1, "no overlay");
    check_expect(hud_compass_frame(0) == 0, "compass north");
    check_expect(hud_compass_frame(64) == 1, "compass one frame");
    check_expect(hud_blocks_mouse(154, 1, -1) == 1, "the bar blocks the mouse");
    check_expect(hud_blocks_mouse(154, 1, 1) == 0, "a steer key is not blocked");
}

static void check_vitals(void)
{
    check_expect(bar_ratio(50, 100) == 16, "half health is 16");
    check_expect(bar_ratio(0, 100) == 0, "no health draws nothing");
    check_expect(bar_ratio(10, 0) == 0, "a zero max does not divide");
    check_expect(bar_fatigue(3200, 50, 50) == 16, "half fatigue");
    check_expect(bar_fatigue(10, 0, 0) == 0, "fatigue with no attributes");
    check_expect(jump_magnitude(50, 50, 0) == 100, "jump magnitude");
    check_expect(jump_impulse(100, 1, 0) == 200, "acrobat doubles");
    check_expect(jump_impulse(100, 0, 1) == 150, "class flag adds half");
    check_expect(jump_impulse(100, 1, 1) == 150, "class flag replaces the double");
    check_expect(jump_ups(100) == 100.0f, "magnitude is world units a second");
    check_expect(fall_damage(0) == 0, "no fall");
    check_expect(fall_damage(256 * 40 * 7) == 0, "seven is the last safe step");
    check_expect(fall_damage(256 * 40 * 15) == 32, "fall damage 8 squared over 2");
    check_expect(fall_v(15.0f * 40.0f) == 256 * 40 * 15, "landing speed back into v");
    check_expect(fatigue_add(100, -11, 50, 50) == 89, "a jump spends 11");
    check_expect(fatigue_add(5, -11, 50, 50) == 0, "fatigue does not go negative");
    check_expect(ground_speed(50, 0, 0, 0, 0, 0) == 200, "standing speed");
    check_expect(ground_speed(50, 1, 0, 0, 0, 0) == 100, "crouch speed");
    check_expect(ground_speed(50, 0, 1, 0, 0, 0) == 250, "run with no skill");
    check_expect(options_mouse() == 0, "cursor mode at the start");
}

static void check_title_and_chargen(void)
{
    int i;
    CharacterState *who;

    chargen_begin();
    chargen_key('L');
    check_expect(chargen_mode() == UI_LOAD, "L opens load");
    chargen_key(27);
    check_expect(chargen_mode() == UI_TITLE, "load cancellation returns to the title");
    chargen_key('E');
    check_expect(chargen_quit(), "E quits");
    chargen_begin();
    chargen_click(90, 105, 0);
    check_expect(chargen_mode() == UI_MAP, "the start rectangle");
    chargen_key(27);
    check_expect(chargen_mode() == UI_TITLE, "escape on the map returns");
    chargen_key('S');
    chargen_click(90, 52, 1);
    who = character_state();
    check_expect(chargen_mode() == UI_RACE, "a province pixel");
    check_expect(who->race == 0 && same(race_name(0), "Breton"), "High Rock is a Breton");
    check_expect(chargen_text_id() == 2003, "the race text is 2000 plus the table byte");
    chargen_key('Y');
    chargen_key('M');
    check_expect(who->female == 0 && chargen_mode() == UI_CLASS_HOW, "male");
    chargen_click(160, 140, 0);
    check_expect(chargen_mode() == UI_QUESTIONS, "the questions button answers");
    chargen_key(27);
    chargen_click(160, 85, 0);
    chargen_click(102, 80, 0);
    chargen_click(102, 80, 0);
    check_expect(chargen_mode() == UI_CLASS_YES, "Battlemage chosen");
    chargen_key('Y');
    check_expect(who->klass == 2, "the class is Battlemage");
    chargen_click(160, 150, 0);
    check_expect(chargen_mode() == UI_BIOG, "biography is reachable");
    chargen_click(80, 80, 0);
    check_expect(chargen_question() == 1, "a biography answer advances");
    chargen_key(27);
    chargen_click(160, 85, 0);
    check_expect(who->gold >= 100 && chargen_mode() == UI_REPUTE, "background before the summary");
    chargen_key(13);
    chargen_key('a');
    chargen_key('l');
    chargen_key('d');
    chargen_key('o');
    chargen_key(13);
    check_expect(same(who->name, "aldo"), "the typed name");
    chargen_click(283, 183, 0);
    chargen_click(18, 32, 0);
    i = chargen_attr_pool();
    while (chargen_attr_pool()) { chargen_click(51, 24, 0); }
    check_expect(chargen_attr_bonus(ATTR_STR) == i, "rolled points in strength");
    chargen_click(283, 183, 0);
    for (i = 0; i < 6; i++) {
        chargen_click(236, 35, 0);
    }
    for (i = 0; i < 6; i++) {
        chargen_click(236, 84, 0);
    }
    for (i = 0; i < 6; i++) {
        chargen_click(236, 133, 0);
    }
    check_expect(chargen_skill_bonus(0) == 6 && chargen_skill_bonus(1) == 6
                 && chargen_skill_bonus(2) == 6, "six points in each skill group");
    chargen_click(283, 183, 0);
    chargen_click(283, 183, 0);
    check_expect(who->reflexes == 2, "reflexes stay average");
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_WORLD, "the summary enters the hold");
    {
        df_u32 items[SPELLBOOK_MOST];
        int count, found;
        count = inventory_rows(game_state()->inventory_id,-1,items,SPELLBOOK_MOST);
        found = 0;
        for (i = 0; i < count; i++) {
            if (object_at(items[i])->group == 3 && object_at(items[i])->index == 6) { found = 1; }
        }
        check_expect(found && !game_state()->equipped[19], "a battlemage's starting weapon is in the pack, as equip=0 requests");
    }
}

/* Mask bytes 1..8, and a Black Marsh click that leaves the map. */
static void check_races(void)
{
    static const char *const names[] = {
        "Breton", "Redguard", "Nord", "Dark Elf",
        "High Elf", "Wood Elf", "Khajiit", "Argonian"
    };
    static const int texts[] = { 2003, 2002, 2000, 2007, 2006, 2005, 2001, 2004 };
    int i;
    CharacterState *who;

    chargen_begin();
    chargen_key('S');
    chargen_click(10, 10, 0);
    check_expect(chargen_mode() == UI_MAP, "the sea stays on the map");
    chargen_click(10, 10, 9);
    check_expect(chargen_mode() == UI_MAP, "a pixel past the races stays on the map");
    for (i = 0; i < 8; i++) {
        chargen_click(0, 0, i + 1);
        who = character_state();
        check_expect(chargen_mode() == UI_RACE && who->race == i, "each province opens its race");
        check_expect(same(race_name(i), names[i]), "the race name");
        check_expect(chargen_text_id() == texts[i], "the race text id");
        chargen_key('n');
        check_expect(chargen_mode() == UI_MAP, "No returns to the map");
    }
    /* Black Marsh is pixel 8. Yes is the left button, Male the same place. */
    chargen_click(251, 117, 8);
    who = character_state();
    check_expect(chargen_mode() == UI_RACE && who->race == 7, "Black Marsh is an Argonian");
    check_expect(same(race_name(who->race), "Argonian") && chargen_text_id() == 2004,
                 "the Argonian confirm");
    chargen_key(27);
    check_expect(chargen_mode() == UI_MAP, "Escape on the confirm returns to the map");
    chargen_click(251, 117, 8);
    chargen_click(120, chargen_choice_y() + 8, 0);
    check_expect(chargen_mode() == UI_GENDER, "Yes leaves the map");
    chargen_click(120, chargen_choice_y() + 8, 0);
    check_expect(who->female == 0 && chargen_mode() == UI_CLASS_HOW, "Male continues");
    chargen_begin();
    chargen_key('S');
    chargen_click(251, 117, 8);
    chargen_key('Y');
    chargen_click(184, chargen_choice_y() + 8, 0);
    check_expect(character_state()->female == 1 && chargen_mode() == UI_CLASS_HOW,
                 "Female is the right button");
}

/* Black Marsh, the gender parchment, the class list, a class, the background, the name and the face. */
static void check_opening(void)
{
    CharacterState *who;
    PlayIn input;
    int y, on;

    chargen_begin();
    chargen_key('S');
    chargen_click(251, 117, 8);
    who = character_state();
    check_expect(chargen_mode() == UI_RACE && who->race == 7, "Black Marsh opens the confirm");
    y = chargen_choice_y();
    chargen_click(120, y + 8, 0);
    check_expect(chargen_mode() == UI_GENDER, "Yes opens gender");
    y = chargen_choice_y();
    chargen_click(184, y + 8, 0);
    check_expect(who->female == 1 && chargen_mode() == UI_CLASS_HOW, "Female continues");
    chargen_click(160, 85, 0);
    check_expect(chargen_mode() == UI_CLASS_LIST, "the class list is entered");
    chargen_click(102, 80, 0);
    check_expect(chargen_mode() == UI_CLASS_LIST && chargen_list_sel() == 2,
                 "one click highlights Battlemage");
    on = sound_on(); sound_set_on(1); sound_stop_all();
    mem_zero(&input,sizeof(input));
    input.on_picture = 1; input.cx = 102; input.cy = 80; input.mouse_pressed = 1;
    play_frame(&input,0,0);
    check_expect(chargen_mode() == UI_CLASS_YES && chargen_text_id() == 2102,
                 "the class confirm appears");
    check_expect(sound_busy() > 0,"confirming a class plays title_menu's original sound 217");
    sound_stop_all(); sound_set_on(on);
    y = chargen_choice_y();
    chargen_click(120, y + 8, 0);
    check_expect(who->klass == 2 && chargen_mode() == UI_BG_HOW, "Yes accepts the class");
    chargen_click(160, 85, 0);
    check_expect(who->gold >= 100 && chargen_mode() == UI_REPUTE, "the background click");
    chargen_click(40, 40, 0);
    check_expect(chargen_mode() == UI_NAME, "the name screen");
    chargen_key('A');
    chargen_key(13);
    check_expect(chargen_mode() == UI_FACE, "the face screen");
    chargen_click(300, 73, 0);
    check_expect(who->face == 1, "the next face");
    chargen_click(260, 73, 0);
    check_expect(who->face == 0, "the previous face");
}

/* Save the indexed surface that the real app sends to Glide. This catches blank
 * artwork screens as well as producing reviewable images in build/. */
static void screen_shot(const char *name, const char *base, int x0, int y0, int w, int h)
{
    const df_u8 *pixels;
    const df_u8 *palette;
    const df_u8 *background;
    df_u32 size;
    int x, y, changed;
    FILE *file;
    char path[96];

    seam_present();
    g_card_quads = 0;
    pic_draw(play_pic(PIC_SCREEN), 0, 200, 320, 200);
    check_expect(g_card_quads > 0, "the composed screen fits the 384 KB Voodoo picture room");
    pixels = seam_screen(&palette);
    background = vfs_read(base, &size);
    check_expect(pixels && palette && play_pic(PIC_SCREEN), "composed creation screen is published");
    if (!pixels || !palette || !background || size < 64000) { return; }
    changed = 0;
    for (y = y0; y < y0 + h; y++) {
        for (x = x0; x < x0 + w; x++) {
            changed += pixels[y * 320 + x] != background[y * 320 + x];
        }
    }
    check_expect(changed > 8, "character data is drawn over the empty artwork");
    snprintf(path, sizeof(path), "build/gfall-%s.ppm", name);
    file = fopen(path, "wb");
    if (!file) { check_expect(0, "creation screenshot opens"); return; }
    fprintf(file, "P6\n320 200\n255\n");
    for (y = 0; y < 200; y++) {
        for (x = 0; x < 320; x++) {
            fwrite(palette + pixels[y * 320 + x] * 3, 1, 3, file);
        }
    }
    fclose(file);
}

static void standard_background(int manual)
{
    chargen_begin();
    chargen_key('S');
    chargen_click(90, 52, 1);
    chargen_key('Y');
    chargen_key('M');
    chargen_click(160, 85, 0);
    chargen_click(102, 80, 0);
    chargen_click(102, 80, 0);
    chargen_key('Y');
    chargen_click(160, manual ? 150 : 85, 0);
}

static void check_creation_controls(void)
{
    CharacterState *who;
    int attr[8], pool, i, j, y, before, skill;
    int seen[40];
    int counts[3];
    unsigned char old[64000];
    const df_u8 *pixels;

    standard_background(1);
    who = character_state();
    check_expect(who->gold == 100, "gold starts at 100 before biography effects");
    screen_shot("biography", "BIOG00I0.IMG", 30, 20, 260, 30);
    before = who->skill[22];
    chargen_click(80, 80, 0);
    check_expect(chargen_question() == 1, "a real biography answer advances");
    /* Going back and regenerating must not apply the first answer twice. */
    chargen_key(27);
    chargen_click(160, 150, 0);
    check_expect(who->skill[22] == before && who->gold == 100, "returning restores the pre-background character");
    for (i = 0; i < 12; i++) { chargen_key(i == 4 ? '2' : '1'); }
    check_expect(chargen_mode() == UI_REPUTE, "all twelve biography answers finish");
    check_expect(who->gifts > 0, "background gifts survive creation");
    chargen_key(13);
    chargen_key('T'); chargen_key('e'); chargen_key('s'); chargen_key('t');
    screen_shot("name", "CHAR00I0.IMG", 80, 2, 160, 12);
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_FACE, "Name screen OK accepts the entered name");
    screen_shot("face", "CHAR01I0.IMG", 245, 14, 70, 50);
    chargen_click(283, 183, 0);
    pool = chargen_attr_pool();
    check_expect(pool >= 6 && pool <= 14, "classic rolls 6..14 attribute points");
    for (i = 0; i < 8; i++) {
        attr[i] = who->attribute[i];
        check_expect(attr[i] >= class_at(2)->attribute[i] && attr[i] <= class_at(2)->attribute[i] + 10,
                     "attributes roll from the class minimum through minimum plus ten");
    }
    screen_shot("attributes", "CHAR02I0.IMG", 10, 30, 30, 163);
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_ATTR && chargen_notice()[0], "OK refuses unspent attributes");
    chargen_key(13);
    chargen_click(180, 165, 0);
    chargen_click(283, 150, 0);
    chargen_click(180, 175, 0);
    check_expect(chargen_attr_pool() == pool, "restore returns the saved point pool");
    for (i = 0; i < 8; i++) { check_expect(who->attribute[i] == attr[i], "restore returns every saved attribute"); }
    for (i = 0; i < 8; i++) {
        y = chargen_attr_y(i);
        chargen_click(18, y + 10, 0);
        chargen_click(51, y + 4, 0);
        check_expect(who->attribute[i] == attr[i] + 1, "every attribute can receive a point");
        chargen_click(51, y + 17, 0);
        chargen_click(51, y + 17, 0);
        check_expect(who->attribute[i] == attr[i], "refund stops at the rolled minimum");
    }
    chargen_click(18, 30, 0);
    while (chargen_attr_pool()) { chargen_click(51, 24, 0); }
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_SKILL, "spent attributes allow the skill screen");
    screen_shot("skills", "CHAR03I0.IMG", 66, 31, 130, 155);
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_SKILL && chargen_notice()[0], "OK refuses unspent skills");
    chargen_key(13);
    for (i = 0; i < 12; i++) {
        y = chargen_skill_y(i);
        skill = class_skill(2, i); before = who->skill[skill];
        chargen_click(100, y + 4, 0);
        chargen_click(236, y + 4, 0);
        check_expect(who->skill[skill] == before + 1, "bonus goes to the selected skill");
        chargen_click(208, y + 4, 0);
        chargen_click(208, y + 4, 0);
        check_expect(who->skill[skill] == before, "skill refunds stop at the starting value");
    }
    for (i = 0; i < 3; i++) {
        y = chargen_skill_y(i == 0 ? 2 : (i == 1 ? 5 : 11));
        for (j = 0; j < 7; j++) { chargen_click(236, y + 4, 0); }
        check_expect(chargen_skill_bonus(i) == 6, "each group spends exactly six points");
    }
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_REFLEX, "spent skills allow reflexes");
    chargen_click(160, 152, 0);
    check_expect(who->reflexes == 0, "very high reflexes can be chosen");
    chargen_click(160, 188, 0);
    check_expect(who->reflexes == 4, "very low reflexes can be chosen");
    screen_shot("reflexes", "CHAR05I0.IMG", 127, 184, 66, 9);
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_SUMMARY, "summary follows reflexes");
    screen_shot("summary", "CHAR04I0.IMG", 66, 31, 130, 155);
    mem_copy(old, seam_screen(0), sizeof(old));
    seam_present();
    pixels = seam_screen(0);
    check_expect(!memcmp(old, pixels, sizeof(old)), "idle summary pixels are stable");
    chargen_click(279, 117, 0);
    check_expect(who->reflexes == 2, "summary edits reflexes in its shifted rows");
    chargen_click(100, 5, 0);
    chargen_key('X'); chargen_key(13);
    check_expect(chargen_mode() == UI_SUMMARY && same(who->name, "TestX"), "summary rename returns to the summary");
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_WORLD && who->health == 25 + class_at(2)->hp_per_level,
                 "completed character enters with classic starting health");
    check_expect(who->magicka == magicka_state(who->attribute[ATTR_INT], who->class_flags), "class multiplier supplies starting spell points");
    seam_present();
    check_expect(play_pic(PIC_FACE) > 0, "selected portrait reaches the dungeon HUD");

    chargen_begin(); chargen_key('S'); chargen_click(0, 0, 1); chargen_key('y'); chargen_key('m');
    chargen_click(160, 140, 0);
    screen_shot("question", "CHGN00I0.IMG", 20, 135, 290, 48);
    mem_zero(seen, sizeof(seen)); mem_zero(counts, sizeof(counts));
    for (i = 0; i < 10; i++) {
        j = chargen_question_number();
        check_expect(j >= 1 && j <= 40 && !seen[j - 1], "class questions never repeat");
        seen[j - 1] = 1;
        check_expect(question_text(j)[0], "question text is loaded from TEXT.RSC");
        counts[question_kind(j, i % 3)]++;
        chargen_key('a' + i % 3);
    }
    check_expect(chargen_mode() == UI_CLASS_YES, "ten answers offer a class");
    chargen_key('Y');
    check_expect(character_state()->klass == class_from_answers(counts), "class offer uses the classic answer table");
}

static void check_custom_class(void)
{
    int i;
    const ClassInfo *c;

    chargen_begin(); chargen_key('S'); chargen_click(0, 0, 8); chargen_key('Y'); chargen_key('F');
    chargen_click(160, 85, 0);
    for (i = 0; i < 19; i++) { chargen_key(1002); }
    chargen_key(13);
    check_expect(chargen_mode() == UI_MAKER, "Custom opens its own editor");
    chargen_click(100, 5, 0);
    chargen_key('S'); chargen_key('c'); chargen_key('o'); chargen_key('u'); chargen_key('t'); chargen_key(13);
    for (i = 0; i < 12; i++) {
        chargen_click(100, chargen_skill_y(i) + 4, 0);
        chargen_click(100, 66, 0);
    }
    c = class_at(18);
    if (!c) { check_expect(0, "custom class exists"); return; }
    check_expect(c && same(c->name, "Scout"), "custom class keeps its name");
    for (i = 0; i < 12; i++) { check_expect(class_skill(18, i) == i, "custom skills are distinct selected entries"); }
    chargen_click(255, 50, 0);
    check_expect(c->hp_per_level == 9, "custom hit points can be increased");
    chargen_click(280, 110, 0);
    chargen_click(120, 15, 0);
    chargen_click(100, 82, 0); /* Acute Hearing, kind 2 */
    check_expect(chargen_special_count(0) == 1 && (class_at(18)->flags & 1), "custom advantage sets its real class flag");
    chargen_click(40, 185, 0);
    chargen_click(280, 155, 0);
    chargen_click(44, 56, 0);
    chargen_click(77, 106, 0);
    check_expect(chargen_maker_reputation(0) == 5 && chargen_maker_reputation(1) == -5,
                 "custom reputation bars transfer a balanced five points");
    /* The overlay has a header and dimensions, unlike full-screen CHAR art. */
    seam_present();
    check_expect(play_pic(PIC_SCREEN) > 0, "reputation overlay composes");
    chargen_click(185, 177, 0);
    screen_shot("custom", "CUST00I0.IMG", 66, 31, 110, 155);
    chargen_click(283, 183, 0);
    check_expect(chargen_mode() == UI_BG_HOW && character_state()->klass == 18, "custom class is accepted");
    chargen_click(160, 85, 0);
    check_expect(chargen_mode() == UI_REPUTE && character_state()->gifts > 0, "custom class gets the nearest standard class's background");
}

static void check_place_and_screen(void)
{
    MarkInfo marks[3];
    float x;
    float y;
    float z;
    int cx;
    int cy;

    marks[0].record = 8;
    marks[0].x = 0.0f;
    marks[0].y = 0.0f;
    marks[0].z = 0.0f;
    marks[1].record = 6;
    marks[1].x = 10.0f;
    marks[1].y = 0.0f;
    marks[1].z = 0.0f;
    marks[2].record = 6;
    marks[2].x = 3.0f;
    marks[2].y = 0.0f;
    marks[2].z = 0.0f;
    x = 100.0f;
    y = 100.0f;
    z = 100.0f;
    check_expect(place_marker6(marks, 3, 0.0f, 0.0f, 0.0f, &x, &y, &z) == 1, "a 6 is chosen");
    check_expect(x == 3.0f && y == 0.0f && z == 0.0f, "the nearest 6");
    marks[1].record = 8;
    marks[2].record = 10;
    x = 5.0f;
    check_expect(place_marker6(marks, 3, 0.0f, 0.0f, 0.0f, &x, &y, &z) == 0, "no 6 keeps marker 8");
    check_expect(x == 5.0f, "the point is unchanged");
    check_expect(pointer_classic(320, 240, 640, 480, &cx, &cy) == 1, "the centre is on the picture");
    check_expect(cx == 160 && cy == 100, "640x480 centre is classic 160,100");
    check_expect(pointer_classic(10, 10, 640, 480, &cx, &cy) == 0, "the letterbox is outside");
}

static void check_view_movement(const Scene *scene)
{
    static const struct { int forward, side; } directions[] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
    };
    unsigned char held[ACTS] = {0};
    unsigned char pressed[ACTS] = {0};
    MoveIn in = {0};
    MotionState motion;
    Camera cam;
    float speed, dx, dz, scale, y, distance_60;
    int i, frame;

    in.held = held;
    in.pressed = pressed;
    in.view_mode = 1;
    in.dt = 1.0f / 60.0f;
    speed = (float)ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, 0, 0, 0);
    for (i = 0; i < (int)(sizeof(directions) / sizeof(directions[0])); i++) {
        /* At a quarter turn, forward is +X and strafe right is -Z. */
        move_place(0, WALK_EYE, 0, ANGLE_QUARTER);
        held[FORWARD] = directions[i].forward > 0;
        held[BACK] = directions[i].forward < 0;
        held[SLIDE_RIGHT] = directions[i].side > 0;
        held[SLIDE_LEFT] = directions[i].side < 0;
        for (frame = 0; frame < 12; frame++) { move_frame(scene, &in); }
        move_capture(&motion);
        scale = directions[i].forward && directions[i].side ? 0.70710678f : 1.0f;
        check_expect(check_near(motion.vx, directions[i].forward * speed * scale, 0.03f) &&
                     check_near(motion.vz, -directions[i].side * speed * scale, 0.03f),
                     "View's eight directions follow yaw at the same top speed");
    }

    mem_zero(held, sizeof(held));
    move_place(0, WALK_EYE, 0, 0);
    held[FORWARD] = held[BACK] = held[STRAFE] = held[TURN_RIGHT] = 1;
    for (frame = 0; frame < 12; frame++) { move_frame(scene, &in); }
    move_capture(&motion);
    check_expect(motion.yaw == 0 && motion.vz == 0 && check_near(motion.vx, speed, 0.03f),
                 "opposite axes cancel and the Slide modifier turns a turn key into strafe");

    mem_zero(held, sizeof(held));
    held[FORWARD] = 1;
    move_place(0, WALK_EYE, 0, 0);
    move_frame(scene, &in);
    move_capture(&motion);
    check_expect(motion.vz > 0 && motion.vz < speed * 0.5f && motion.feet[2] > 0,
                 "View starts moving immediately and accelerates to walking speed");
    for (frame = 1; frame < 18; frame++) { move_frame(scene, &in); }
    distance_60 = move_body()->feet[2];
    move_place(0, WALK_EYE, 0, 0);
    in.dt = 1.0f / 30.0f;
    for (frame = 0; frame < 9; frame++) { move_frame(scene, &in); }
    check_expect(check_near(move_body()->feet[2], distance_60, 0.03f),
                 "View covers the same ground at 30 and 60 FPS during acceleration");
    in.dt = 1.0f / 60.0f;
    held[FORWARD] = 0;
    move_frame(scene, &in);
    move_capture(&motion);
    check_expect(motion.vz > 0 && motion.vz < speed && motion.feet[2] > distance_60,
                 "releasing the movement key brakes View's momentum");
    for (frame = 0; frame < 9; frame++) { move_frame(scene, &in); }
    move_capture(&motion);
    check_expect(motion.vz == 0 && motion.feet[2] < distance_60 + speed * 0.06f,
                 "View comes to a quick full stop");

    options_set_flags(2);
    held[FORWARD] = 1;
    for (frame = 0; frame < 12; frame++) { move_frame(scene, &in); }
    move_camera(&cam);
    y = cam.y;
    check_expect(df_absf(y - move_body()->feet[1] - move_body()->eye_now) > 0.25f,
                 "View gait offsets the camera while walking");
    move_shift(20, -20);
    move_camera(&cam);
    check_expect(cam.y == y, "a streamed origin change preserves the View gait");
    pressed[JUMP] = 1;
    move_frame(scene, &in);
    pressed[JUMP] = held[FORWARD] = 0;
    move_capture(&motion);
    dz = motion.vz;
    move_frame(scene, &in);
    move_capture(&motion);
    check_expect(motion.airborne && motion.vz == dz, "releasing View controls in a jump keeps momentum");
    held[SLIDE_RIGHT] = 1;
    move_frame(scene, &in);
    move_capture(&motion);
    dx = motion.vx;
    check_expect(dx > 0 && dx < speed * 0.1f && motion.vz > speed * 0.8f,
                 "View lets the player adjust a jump without replacing takeoff speed");
    held[SLIDE_RIGHT] = 0;
    for (frame = 0; frame < 180 && move_airborne(); frame++) { move_frame(scene, &in); }
    for (frame = 0; frame < 16; frame++) { move_frame(scene, &in); }
    /* A fixed impulse makes the impact independent of the fixture's Jumping skill. */
    check_expect(body_jump(move_body(), 125.0f), "start a standing jump for the landing camera check");
    move_frame(scene, &in);
    for (frame = 0; frame < 180 && move_airborne(); frame++) { move_frame(scene, &in); }
    for (frame = 0; frame < 4; frame++) { move_frame(scene, &in); }
    move_camera(&cam);
    check_expect(!move_airborne() && cam.y < move_body()->feet[1] + move_body()->eye_now - 0.15f,
                 "View adds a short camera dip on landing");
    /* The gait has weight: it eases out over a moment rather than cutting off. */
    for (frame = 0; frame < 120; frame++) { move_frame(scene, &in); }
    move_camera(&cam);
    check_expect(check_near(cam.y, move_body()->feet[1] + move_body()->eye_now, 0.001f),
                 "View camera settles after landing and stopping");
    /* The eye sways across over two steps and is back on the body when the player stops. */
    {
        float widest = 0, side, ex, ez;

        move_place(0, WALK_EYE, 0, 0);
        held[FORWARD] = 1;
        for (frame = 0; frame < 150; frame++) {
            move_frame(scene, &in);
            move_camera(&cam);
            ex = cam.x - move_body()->feet[0]; ez = cam.z - move_body()->feet[2];
            side = df_sqrt(ex * ex + ez * ez);
            if (side > widest) { widest = side; }
        }
        check_expect(widest > 0.4f && widest < 3.0f, "View sways the eye across while walking, a little");
        held[FORWARD] = 0;
        for (frame = 0; frame < 60; frame++) { move_frame(scene, &in); }
        move_camera(&cam);
        ex = cam.x - move_body()->feet[0]; ez = cam.z - move_body()->feet[2];
        check_expect(df_sqrt(ex * ex + ez * ez) < 0.01f, "the sway ends with the walk");
    }
    /* A jump pressed just before landing is made on landing. */
    {
        int again = 0;

        move_place(0, WALK_EYE, 0, 0);
        for (frame = 0; frame < 10; frame++) { move_frame(scene, &in); }
        body_jump(move_body(), 125.0f);
        for (frame = 0; frame < 180 && !(move_body()->vy < 0 && move_body()->feet[1] < 6.0f); frame++) { move_frame(scene, &in); }
        pressed[JUMP] = 1; move_frame(scene, &in); pressed[JUMP] = 0;
        for (frame = 0; frame < 60 && !again; frame++) {
            move_frame(scene, &in);
            move_capture(&motion);
            if (motion.airborne && move_body()->vy > 0) { again = 1; }
        }
        check_expect(again, "a jump pressed just before landing was not made on landing");
    }
    options_set_flags(0);
}

/* The hands lit by the light (overlays.c): white keeps the art's palette, dark brings it to the floor, a warm light raises red over blue, and the key entry never changes. */
extern SkyBody g_host_body[SKY_BODIES];
extern int g_host_body_shown[SKY_BODIES], g_host_body_pictures[SKY_BODIES], g_host_body_w[SKY_BODIES], g_host_body_h[SKY_BODIES];

/* The moons in the sky: shown by night in clear weather, hidden by day and in rain, a new picture only when the phase moves, Masser red. */
/* How many days a test looks for a night minute with both moons high: the first night has one. */
#define MOON_SEARCH_DAYS 2u
/*
 * What the moons' schedule is for (tables/moons.h): of a clear night's minutes, at least this many in a hundred
 * have a moon in the sky, and at least this many both. The schedule gives 90 and 71; FALL.EXE's own clocks
 * gave 50 and 8, which is why the nights looked empty.
 */
#define MOON_NIGHT_SHARE 85u
#define MOON_PAIR_SHARE 65u
static void check_moon_sky(void)
{
    unsigned long day = 1820u, minute, night = 0, noon = day*MINUTES_PER_DAY+720u;
    float d[3], e[3];
    int m, before[SKY_BODIES];

    weather_force(WEATHER_SUNNY); weather_advance(100000.0f);
    /* A minute of the night when both are high. */
    for (minute = day*MINUTES_PER_DAY; minute < (day+MOON_SEARCH_DAYS)*MINUTES_PER_DAY && !night; minute += 5u) {
        if (minute%MINUTES_PER_DAY < DUSK_MINUTE+60u && minute%MINUTES_PER_DAY >= DAWN_MINUTE-60u) { continue; }
        moon_direction(MOON_MASSER,minute,d); moon_direction(MOON_SECUNDA,minute,e);
        if (d[1] > 0.7f && e[1] > 0.7f) { night = minute; }
    }
    check_expect(night != 0, "moon sky: no night minute with both moons up on the test day");
    moonsky_frame(noon);
    check_expect(!g_host_body_shown[MOON_SECUNDA] && !g_host_body_shown[MOON_MASSER], "moon sky: a moon shows by day");
    moonsky_frame(night);
    check_expect(g_host_body_shown[MOON_MASSER] && g_host_body[MOON_MASSER].alpha > 0, "moon sky: Masser high at night is not shown");
    check_expect(g_host_body_w[MOON_SECUNDA] == 36 && g_host_body_h[MOON_SECUNDA] == 28 && g_host_body_w[MOON_MASSER] == 58 && g_host_body_h[MOON_MASSER] == 46, "moon sky: the pictures are not Secunda's 36x28 and Masser's 58x46");
    check_expect(g_host_body[MOON_MASSER].width > g_host_body[MOON_SECUNDA].width*1.99f && g_host_body[MOON_MASSER].width < g_host_body[MOON_SECUNDA].width*2.01f, "moon sky: Masser is not twice Secunda's width");
    check_expect(g_host_body[MOON_MASSER].height > g_host_body[MOON_MASSER].width*0.75f && g_host_body[MOON_MASSER].height < g_host_body[MOON_MASSER].width*0.83f, "moon sky: Masser lost the shape of its picture");
    check_expect(((g_host_body[MOON_MASSER].tint >> 16) & 255u) > (g_host_body[MOON_MASSER].tint & 255u) && g_host_body[MOON_SECUNDA].tint == 0xffffffu, "moon sky: Masser is not red or Secunda is tinted");
    check_expect(g_host_body[MOON_MASSER].pitch > 0.5f, "moon sky: a moon high in the sky is not high");
    /* Low, over the painted treeline, a moon is not drawn: a minute of the same night with Masser above the horizon and under the ridge, on its way down before dawn. */
    {
        int low = 0;

        for (minute = night; minute < night+MINUTES_PER_DAY && !low; minute++) {
            moon_direction(MOON_MASSER,minute,d);
            if (d[1] > 0.1f && d[1] < 0.4f && (minute%MINUTES_PER_DAY >= (unsigned long)DUSK_MINUTE || minute%MINUTES_PER_DAY < (unsigned long)DAWN_MINUTE)) { moonsky_frame(minute); low = 1; check_expect(!g_host_body_shown[MOON_MASSER], "moon sky: Masser is drawn low over the painted land"); }
        }
        check_expect(low, "moon sky: no night minute with Masser low, to test the treeline with");
    }
    /*
     * The nights are not empty: over a whole wave of Secunda's lag, every clear night shows both moons, a moon is
     * in the sky for most of each night and both for much of it, and neither is there at the stroke of dusk or
     * of dawn, when the sky's picture changes and a moon would pop in or out.
     */
    {
        unsigned long n, with = 0, pair = 0, minutes = 0;
        int pops = 0, nights_with_both = 0;

        for (n = 0; n < SECUNDA_LAG_DAYS; n++) {
            unsigned long dusk = (day+n)*MINUTES_PER_DAY+DUSK_MINUTE, dawn = (day+n+1u)*MINUTES_PER_DAY+DAWN_MINUTE;
            int both = 0;

            for (minute = dusk; minute < dawn; minute++) {
                int secunda, masser;

                moonsky_frame(minute);
                secunda = g_host_body_shown[MOON_SECUNDA] != 0; masser = g_host_body_shown[MOON_MASSER] != 0;
                minutes++;
                if (secunda || masser) { with++; }
                if (secunda && masser) { pair++; both = 1; }
                if ((minute == dusk || minute == dawn-1u) && (secunda || masser)) { pops++; }
            }
            nights_with_both += both;
        }
        check_expect(nights_with_both == (int)SECUNDA_LAG_DAYS, "moon sky: a clear night went by without both moons");
        check_expect(with*100u >= minutes*MOON_NIGHT_SHARE, "moon sky: a moon is in the sky for too little of a clear night");
        check_expect(pair*100u >= minutes*MOON_PAIR_SHARE, "moon sky: both moons are in the sky together for too little of a clear night");
        check_expect(pops == 0, "moon sky: a moon is over the treeline at the stroke of dusk or dawn");
    }
    moonsky_frame(night);
    for (m = 0; m < SKY_BODIES; m++) { before[m] = g_host_body_pictures[m]; }
    moonsky_frame(night+1u);
    check_expect(g_host_body_pictures[MOON_MASSER] == before[MOON_MASSER] && g_host_body_pictures[MOON_SECUNDA] == before[MOON_SECUNDA], "moon sky: a picture was sent again within the same phase");
    moonsky_frame(night+MINUTES_PER_DAY);
    check_expect(g_host_body_pictures[MOON_MASSER] == before[MOON_MASSER]+1 && g_host_body_pictures[MOON_SECUNDA] == before[MOON_SECUNDA]+1, "moon sky: the next day's phase did not send one picture each");
    weather_force(WEATHER_RAIN); weather_advance(100000.0f);
    moonsky_frame(night);
    check_expect(!g_host_body_shown[MOON_MASSER], "moon sky: a moon shows in the rain");
    weather_force(WEATHER_SUNNY); weather_advance(100000.0f);
}

static void check_hand_tint(void)
{
    df_u8 art[768], out[768];
    int i;

    for (i = 0; i < 768; i++) { art[i] = 200; }
    art[0] = 7; art[1] = 8; art[2] = 9;
    gfall_hand_tint(art, 0xffffffu, out);
    check_expect(memcmp(art, out, sizeof(art)) == 0, "hand light: white did not keep the art's palette");
    gfall_hand_tint(art, 0x000000u, out);
    check_expect(out[0] == 7 && out[1] == 8 && out[2] == 9, "hand light: the key entry changed");
    check_expect(out[300] == 200 * 40 / 256 && out[301] == out[300] && out[302] == out[300], "hand light: darkness did not bring a colour to the floor");
    gfall_hand_tint(art, 0xff8040u, out);
    check_expect(out[300] > out[301] && out[301] > out[302] && out[300] == 200, "hand light: a warm light did not leave red brightest and blue dimmest");
}

static void check_sprint(const Scene *scene)
{
    unsigned char held[ACTS] = {0};
    MoveIn in = {0};
    CharacterState *who = character_state();
    MotionState motion;
    int initial_fatigue = who->fatigue;
    int strength = who->attribute[ATTR_STR], endurance = who->attribute[ATTR_END];
    int fatigue_60, fps, i;
    float walk;

    in.held = held;
    in.view_mode = 1;
    who->attribute[ATTR_STR] = who->attribute[ATTR_END] = 50;
    walk = (float)ground_speed(who->attribute[ATTR_SPD], 0, 0, 0, 0, 0);
    fatigue_60 = 0;
    for (fps = 60; fps >= 30; fps -= 30) {
        move_init();
        move_place(0, WALK_EYE, 0, 0);
        who->fatigue = 40 * FATIGUE_UNIT;
        held[SPRINT] = 1;
        held[FORWARD] = held[SLIDE_RIGHT] = 0;
        in.dt = 1.0f / (float)fps;
        for (i = 0; i < 6; i++) { move_frame(scene, &in); }
        check_expect(who->fatigue == 40 * FATIGUE_UNIT, "holding Sprint while idle uses no stamina");
        held[FORWARD] = held[SLIDE_RIGHT] = 1;
        for (i = 0; i < fps; i++) { move_frame(scene, &in); }
        move_capture(&motion);
        check_expect(check_near(motion.vx, walk * 2 * 0.70710678f, 0.03f) &&
                     check_near(motion.vz, motion.vx, 0.03f), "View sprints diagonally at twice the walk speed");
        if (fps == 60) { fatigue_60 = who->fatigue; }
        check_expect(df_absf((float)(who->fatigue - 36 * FATIGUE_UNIT)) <= 1 &&
                     df_absf((float)(who->fatigue - fatigue_60)) <= 1,
                     "sprint spends four stamina points per second at either frame rate");
    }
    who->fatigue = FATIGUE_UNIT + 1;
    for (i = 0; i < 12; i++) { move_frame(scene, &in); }
    move_capture(&motion);
    check_expect(who->fatigue == FATIGUE_UNIT && check_near(motion.vz, walk * 0.70710678f, 0.03f),
                 "sprint gives out and returns to walking before stamina reaches zero");

    who->fatigue = 40 * FATIGUE_UNIT;
    in.view_mode = 0;
    in.region = STEER_FORWARD;
    in.mouse_steer = 1;
    in.weight_up = STEER_WEIGHT_KEYS;
    check_expect(move_frame(scene, &in) && check_near(move_body()->feet[2] - motion.feet[2],
                 region_speed(STEER_FORWARD, (int)walk * 2) * in.dt, 0.03f) && who->fatigue < 40 * FATIGUE_UNIT,
                 "sprint applies to Cursor steering and draws from the same stamina");
    /* A sprint widens the view and letting go narrows it again, on top of the player's own field of view. */
    {
        float base;

        in.view_mode = 1; move_init(); base = camera_fov(); move_place(0, WALK_EYE, 0, 0);
        who->fatigue = 40 * FATIGUE_UNIT;
        held[SPRINT] = 1; held[FORWARD] = held[SLIDE_RIGHT] = 0; in.dt = 1.0f / 60.0f;
        for (i = 0; i < 6; i++) { move_frame(scene, &in); }
        held[FORWARD] = 1;
        for (i = 0; i < 90; i++) { move_frame(scene, &in); }
        check_expect(camera_fov() > base + 3.0f, "a sprint did not widen the view");
        held[SPRINT] = held[FORWARD] = 0;
        for (i = 0; i < 120; i++) { move_frame(scene, &in); }
        check_expect(check_near(camera_fov(), base, 0.2f), "the view did not come back after a sprint");
    }
    who->fatigue = initial_fatigue;
    who->attribute[ATTR_STR] = strength;
    who->attribute[ATTR_END] = endurance;
}

static void check_ride_motion(Scene *scene)
{
    unsigned char held[ACTS] = {0}, pressed[ACTS] = {0};
    MoveIn in = {0};
    MotionState motion;
    df_u32 horse, cart, seed = game_state()->random;
    int i, fatigue, outdoor = scene->outdoor;
    float walk;

    /* The movement fixtures run before the Hold creates the player's pack. */
    character_state()->klass = 0;
    character_state()->race = 0;
    if (!state_begin()) { check_expect(0, "transport: could not create the test character's pack"); return; }
    horse = item_create(game_state()->inventory_id, ITEM_GROUP_TRANSPORT, 1, 0);
    cart = item_create(game_state()->inventory_id, ITEM_GROUP_TRANSPORT, 0, 0);
    walk = (float)ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, 0, 0, 0);
    in.held = held; in.pressed = pressed; in.view_mode = 1; in.dt = 1.0f / 60.0f;
    scene->outdoor = 1;
    move_place(0, WALK_EYE, 0, 0);
    for (i = 0; i < 16 && !move_body()->grounded; i++) { move_frame(scene, &in); }
    check_expect(horse && cart && move_mount(scene, horse), "transport: the player could not mount their horse outdoors");
    fatigue = character_state()->fatigue;
    held[FORWARD] = held[RUN] = held[SPRINT] = pressed[JUMP] = pressed[CROUCH] = 1;
    for (i = 0; i < 16; i++) { move_frame(scene, &in); }
    move_capture(&motion);
    check_expect(move_mounted() && check_near(motion.vz, walk + 225.0f, 0.03f) && !motion.airborne && !motion.crouched &&
                 motion.eye > WALK_EYE + 45.0f && motion.mount == horse && character_state()->fatigue == fatigue,
                 "transport: horseback movement keeps its raised eye and riding speed even with Sprint held");
    check_expect(move_mount(scene, cart), "transport: the player could not change to their cart");
    held[RUN] = pressed[JUMP] = pressed[CROUCH] = 0;
    in.view_mode = 0; in.region = STEER_FORWARD;
    move_frame(scene, &in);
    move_capture(&motion);
    check_expect(check_near(motion.vz, (float)region_speed(STEER_FORWARD, (int)walk + 100), 0.03f) &&
                 character_state()->fatigue == fatigue, "transport: Sprint does not change cart speed or fatigue");
    check_expect(move_mount(scene, 0) && !move_mounted(), "transport: returning to foot did not dismount");
    state_clear();
    random_seed(seed);
    scene->outdoor = outdoor;
}

static void check_view_wall(const Scene *scene)
{
    unsigned char held[ACTS] = {0};
    MoveIn in = {0};
    MotionState motion;
    Camera cam;
    float x;
    int i;

    in.held = held;
    in.view_mode = 1;
    in.dt = 1.0f / 60.0f;
    options_set_flags(2);
    move_place(377, WALK_EYE, 0, 0);
    held[FORWARD] = held[SLIDE_RIGHT] = 1;
    for (i = 0; i < 20; i++) { move_frame(scene, &in); }
    move_capture(&motion);
    check_expect(motion.feet[0] < 385 && motion.feet[2] > 20 &&
                 df_absf(motion.vx) < 3 && motion.vz > 40,
                 "View slides against a wall and keeps its tangential momentum");
    held[FORWARD] = 0;
    for (i = 0; i < 28; i++) { move_frame(scene, &in); }
    move_camera(&cam);
    x = cam.x;
    check_expect(check_near(cam.y, move_body()->feet[1] + move_body()->eye_now, 0.001f),
                 "holding a movement key against a wall does not sustain View bob");
    held[SLIDE_RIGHT] = 0;
    held[SLIDE_LEFT] = 1;
    move_frame(scene, &in);
    check_expect(move_body()->feet[0] < x, "View can step away from the wall immediately");
    options_set_flags(0);
}

/* A large empty floor isolates controls from Hold walls and spawn geometry. */
static void check_movement_directions(void)
{
    static Scene scene;
    static Mesh mesh;
    static Instance instance;
    static Tri triangle[4];
    static const float x[2][3] = { {-2000, 2000, 2000}, {-2000, 2000, -2000} };
    static const float z[2][3] = { {-2000, -2000, 2000}, {-2000, 2000, 2000} };
    static const float wall_y[2][3] = { {0, 200, 200}, {0, 200, 0} };
    static const float wall_z[2][3] = { {-1000, -1000, 1000}, {-1000, 1000, 1000} };
    unsigned char held[ACTS];
    unsigned char pressed[ACTS];
    MoveIn in;
    Camera cam;
    Basis basis;
    float left_x, left_z, expected_x, expected_z, distance;
    int i, j, yaw, region;

    mem_zero(&scene, sizeof(scene));
    mem_zero(&mesh, sizeof(mesh));
    mem_zero(&instance, sizeof(instance));
    mem_zero(triangle, sizeof(triangle));
    mem_zero(held, sizeof(held));
    mem_zero(pressed, sizeof(pressed));
    mem_zero(&in, sizeof(in));
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 3; j++) {
            triangle[i].x[j] = x[i][j];
            triangle[i].z[j] = z[i][j];
        }
        triangle[i].slot = 1;
    }
    mesh.tris = triangle;
    mesh.ntris = 2;
    instance.mesh = &mesh;
    instance.m[0] = instance.m[4] = instance.m[8] = 1;
    scene.models = &instance;
    scene.nmodels = 1;
    scene.version = 1;
    move_init();
    in.held = held;
    in.pressed = pressed;
    in.dt = 0.1f;
    left_x = left_z = 0;
    for (yaw = 0; yaw < 2048; yaw += 512) {
        for (region = 0; region < 9; region++) {
            move_place(0, WALK_EYE, 0, yaw);
            in.region = region;
            move_frame(&scene, &in);
            move_camera(&cam);
            camera_basis(&cam, &basis);
            distance = (float)region_speed(region,
                ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, 0, 0, 0)) * in.dt;
            expected_x = basis.fx * distance;
            expected_z = basis.fz * distance;
            if (region == 6 || region == 8) {
                expected_x = basis.rx * distance * (region == 6 ? -1 : 1);
                expected_z = basis.rz * distance * (region == 6 ? -1 : 1);
            } else if (region == 7) {
                expected_x = -expected_x;
                expected_z = -expected_z;
            }
            check_expect(check_near(cam.x, expected_x, 0.1f) && check_near(cam.z, expected_z, 0.1f),
                         "all nine regions move in their camera-relative direction");
            if (yaw == 0 && region == 0) { left_x = cam.x; left_z = cam.z; }
            if (yaw == 0 && region == 2) {
                check_expect(left_x < 0 && cam.x > 0 && check_near(cam.x, -left_x, 0.01f) &&
                             check_near(cam.z, left_z, 0.01f), "forward-left and forward-right mirror each other");
            }
        }
    }
    move_place(0, WALK_EYE, 0, 0);
    in.region = 4;
    in.view_mode = 1;
    in.mouse_dy = -40;
    move_frame(&scene, &in);
    move_camera(&cam);
    check_expect(cam.pitch > 0, "mouse up looks upward");
    in.mouse_dy = 80;
    move_frame(&scene, &in);
    move_camera(&cam);
    check_expect(cam.pitch < 0, "mouse down looks downward");
    in.mouse_dy = -10000;
    move_frame(&scene, &in);
    move_camera(&cam);
    check_expect(check_near(cam.pitch, PITCH_LIMIT * DF_TAU / ANGLE_FULL, 0.001f), "upward look stops at PITCH_LIMIT (80 degrees)");
    in.mouse_dy = 0;
    pressed[LOOK_HOME] = 1;
    move_frame(&scene, &in);
    move_camera(&cam);
    check_expect(cam.pitch == 0, "Home centers mouse look");
    pressed[LOOK_HOME] = 0;
    for (i = 0; i < 9; i++) {
        int px, py;
        px = 53 + (i % 3) * 106;
        py = 25 + (i / 3) * 51;
        check_expect(control_region(px, py, 1, 0, 0, 0, held) == 4,
                     "hovering every cursor region leaves the player still");
        check_expect(control_region(px, py, 1, 0, 0, 1, held) == i,
                     "holding left enables the pointed cursor region");
        check_expect(control_region(px, py, 1, 1, 1, 1, held) == 4,
                     "the View-mode UI pointer never steers");
    }
    check_expect(control_region(1, 199, 1, 0, 0, 1, held) == 4, "the HUD cannot steer");
    held[FORWARD] = 1;
    check_expect(control_region(1, 199, 1, 1, 1, 0, held) == 1, "keys still move with the pointer over the HUD");
    move_place(0, WALK_EYE, 0, 0);
    options_set_flags(2);
    in.region = 1;
    in.view_mode = 0;
    in.dt = 0.45f;
    move_frame(&scene, &in);
    move_camera(&cam);
    check_expect(check_near(cam.y - move_body()->feet[1] - move_body()->eye_now, 8, 0.001f),
                 "head bobbing uses the original walking sample at 450 ms");
    options_set_flags(0);
    in.dt = 0.1f;
    move_frame(&scene, &in);
    move_camera(&cam);
    check_expect(check_near(cam.y, move_body()->feet[1] + move_body()->eye_now, 0.001f),
                 "disabling head bobbing returns the camera to the body eye");
    check_view_movement(&scene);
    check_hand_tint();
    check_moon_sky();
    check_sprint(&scene);
    check_ride_motion(&scene);
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 3; j++) {
            triangle[2+i].x[j] = 400;
            triangle[2+i].y[j] = wall_y[i][j];
            triangle[2+i].z[j] = wall_z[i][j];
        }
        triangle[2+i].slot = 1;
    }
    mesh.ntris = 4;
    scene.version++;
    check_view_wall(&scene);
    move_init();
}

static void check_hud_geometry(void)
{
    static const int dimensions[4][2] = { {640,480}, {800,600}, {512,384}, {320,240} };
    int i, x, y, sx, sy, height;

    for (i = 0; i < 4; i++) {
        int w, h;
        w = dimensions[i][0];
        h = dimensions[i][1];
        hud_screen_rect(w, h, 0, &height);
        check_expect(height == w * 46 / 320, "HUD height follows the full screen width");
        check_expect(world_pointer(0, 0, w, h, 1, &x, &y) && x == 0 && y == 199,
                     "bottom pixel hits the bottom HUD row without a letterbox");
        check_expect(world_pointer(w-1, height-1, w, h, 1, &x, &y) && x == 319 && y == 154,
                     "the HUD top edge agrees with the hit geometry");
        check_expect(world_pointer(0, height, w, h, 1, &x, &y) && y == 153,
                     "the pixel above the HUD belongs to the world");
        world_engine(200, 70, w, h, 1, &sx, &sy);
        check_expect(world_pointer(sx, sy, w, h, 1, &x, &y) &&
                     x >= 199 && x <= 200 && y >= 69 && y <= 70,
                     "pointed activation shares the world pointer transform");
        check_expect(world_pointer(w-1, 0, w, h, 0, &x, &y) && y == 199,
                     "fullscreen mode uses the entire screen for the world");
    }
}

static void check_list_scroll(void)
{
    int y, height;

    chargen_scroll_thumb(0, 0, &y, &height);
    check_expect(y == 59 && height == 81, "an empty list has a full thumb without division");
    chargen_scroll_thumb(0, 9, &y, &height);
    check_expect(height == 81, "nine entries fit the track");
    chargen_scroll_thumb(10, 19, &y, &height);
    check_expect(y == 102 && height == 37, "overflowing lists use the original thumb dimensions");
    chargen_begin();
    chargen_key('S');
    chargen_click(90, 52, 1);
    chargen_key('Y');
    chargen_key('M');
    chargen_click(160, 85, 0);
    chargen_click(243, 139, 0);
    check_expect(chargen_list_top() == 10 && chargen_list_sel() == 18,
                 "the scrollbar can reach the Custom class by mouse");
    /* The wheel (ours): the view a row a notch, held to the list; the class highlighted stays. */
    chargen_wheel(3 * UI_WHEEL_ROWS);
    check_expect(chargen_list_top() == LIST_N - LIST_VIS - 3 && chargen_list_sel() == 18, "the wheel scrolls the class list and keeps the class highlighted");
    chargen_wheel(-LIST_N);
    check_expect(chargen_list_top() == LIST_N - LIST_VIS && chargen_list_sel() == 18, "the wheel stops at the class list's last rows");
    chargen_scroll_frame(243, 139, 1, 1, 0);
    chargen_scroll_frame(40, -20, 1, 0, 0.1f);
    check_expect(chargen_list_top() == 0 && chargen_list_sel() == 0,
                 "a captured thumb drag clamps above the track");
    chargen_scroll_frame(243, 139, 0, 0, 0);
    chargen_click(243, 150, 0);
    chargen_scroll_frame(243, 150, 1, 1, 0);
    chargen_scroll_frame(243, 150, 1, 0, 0.23f);
    check_expect(chargen_list_sel() == 2, "holding a scroll arrow repeats the selection");
    chargen_scroll_frame(243, 150, 0, 0, 0);
    screen_shot("class-list", "MAP100I0.IMG", 241, 59, 5, 37);
}

static void check_hold_view_jumps(const Scene *scene)
{
    static const struct {
        float x, y, min_x, min_y;
        int fps, approach_frames;
        const char *message;
    } cases[] = {
        {1026, 512, 1044, 528, 60, 3, "View jumps up the Hold stairs and lands at 60 FPS"},
        {1061, 544, 1079, 560, 30, 3, "View jumps up the Hold stairs and lands at 30 FPS"},
        {1570, 1024, 1650, 1060, 60, 22, "View jumps onto the throne dais with forward momentum"},
        {1570, 1024, 1650, 1060, 30, 22, "View jumps onto the throne dais from its edge without climbing"},
        {1600, 1024, 1650, 1060, 10, 2, "View jumps onto the throne dais at 10 FPS"},
        {1682, 1060, 1716, 1080, 60, 10, "View jumps from the dais onto the throne seat"}
    };
    CharacterState *who = character_state();
    CharacterState before = *who;
    df_u32 jump_uses = game_state()->skill_uses[SKILL_JUMPING];
    unsigned char held[ACTS] = {0};
    unsigned char pressed[ACTS] = {0};
    MoveIn in = {0};
    MotionState motion;
    const Body *body = move_body();
    int i, frame;

    move_capture(&motion);
    who->attribute[ATTR_SPD] = who->attribute[ATTR_STR] = 50;
    who->skill[SKILL_JUMPING] = 20;
    who->class_flags = who->conditions = 0;
    in.held = held;
    in.pressed = pressed;
    in.view_mode = 1;
    for (i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        move_place(cases[i].x, cases[i].y + WALK_EYE, 1025, ANGLE_QUARTER);
        in.dt = 1.0f / (float)cases[i].fps;
        held[FORWARD] = 0;
        for (frame = 0; frame < 3; frame++) { move_frame(scene, &in); }
        held[FORWARD] = 1;
        for (frame = 0; frame < cases[i].approach_frames; frame++) { move_frame(scene, &in); }
        pressed[JUMP] = 1;
        move_frame(scene, &in);
        pressed[JUMP] = 0;
        check_expect(move_airborne(), "a View jump starts at the Hold obstacle");
        for (frame = 0; frame < 2 * cases[i].fps && move_airborne(); frame++) { move_frame(scene, &in); }
        check_expect(body->grounded && !move_climbing() && body->feet[0] > cases[i].min_x &&
                     body->feet[1] >= cases[i].min_y - 0.1f, cases[i].message);
    }
    *who = before;
    skill_add_uses(SKILL_JUMPING, (int)jump_uses - (int)game_state()->skill_uses[SKILL_JUMPING]);
    move_restore(&motion);
    state_pose(motion.feet[0], motion.feet[1] + motion.eye, motion.feet[2], motion.yaw, motion.pitch);
}

static void check_hold(const char *root)
{
    float x;
    float y;
    float z;
    float x0;
    float z0;
    int i;
    int grounded;
    CharacterState *who;
    MoveIn mv;
    unsigned char held[ACTS];
    unsigned char pressed[ACTS];
    Body *body;

    (void)root;
    check_expect(play_pic(PIC_TITLE) != 0, "PICK03I0 loaded");
    check_expect(play_pic(PIC_MAP) != 0, "MAP100I0 loaded");
    check_expect(seam_map_pixel(90, 52) == 1, "High Rock's pixel is 1");
    check_expect(seam_map_pixel(251, 117) == 8, "Black Marsh's pixel is 8");
    check_expect(seam_map_pixel(109, 55) == 2, "Hammerfell's pixel is 2");
    check_expect(seam_map_pixel(130, 30) == 3, "Skyrim's pixel is 3");
    check_expect(seam_map_pixel(249, 32) == 4, "Morrowind's pixel is 4");
    check_expect(seam_map_pixel(75, 132) == 5, "Summerset's pixel is 5");
    check_expect(seam_map_pixel(134, 119) == 6, "Valenwood's pixel is 6");
    check_expect(seam_map_pixel(156, 120) == 7, "Elsweyr's pixel is 7");
    chargen_begin();
    chargen_key('S');
    chargen_click(90, 52, seam_map_pixel(90, 52));
    check_expect(chargen_mode() == UI_RACE && character_state()->race == 0,
                 "the map's pixel selects a Breton");
    standard_background(0);
    chargen_key(13); chargen_key('A'); chargen_key(13);
    chargen_click(283, 183, 0);
    while (chargen_attr_pool()) { chargen_click(51, 24, 0); }
    chargen_click(283, 183, 0);
    for (i = 0; i < 6; i++) {
        chargen_click(236, 35, 0); chargen_click(236, 84, 0); chargen_click(236, 133, 0);
    }
    chargen_click(283, 183, 0); chargen_click(283, 183, 0);
    {
        PlayIn in;
        Camera cam;
        mem_zero(&in, sizeof(in));
        in.cx = 283; in.cy = 183; in.on_picture = 1; in.mouse_pressed = 1;
        check_expect(play_frame(&in, &cam, 0) == FRAME_ENTER, "summary OK asks the app to load Privateer's Hold");
    }
    if (!seam_open_hold(&x, &y, &z)) {
        check_expect(0, "the hold loads");
        return;
    }
    who = character_state();
    g_card_quads = 0;
    hud_blit(play_pic(PIC_BAR), 0, 154, 320, 46);
    check_expect(g_card_quads && g_card_bottom == 0 && g_card_top == 92 &&
                 g_card_left == 0 && g_card_right == 640,
                 "the actual HUD quads meet the screen bottom across its full width");
    /* The portrait's overlay is the whole panel, portrait and bars: drawn at the picture's own place and size, not squeezed into the portrait's square (the bars showed again, small, behind
     * the face of a player at low health). */
    {
        CifSet overlays;
        int k, w, h;

        mem_zero(&overlays, sizeof(overlays));
        check_expect(cif_open("MCOL00I0.CIF", &overlays), "MCOL00I0.CIF opens");
        for (k = 0; k <= PIC_OVERLAY_3 - PIC_OVERLAY; k++) {
            const CifFrame *frame = cif_frame(&overlays, k);

            check_expect(frame && frame->x == HUD_OVERLAY_X && frame->y == HUD_OVERLAY_Y && frame->w == HUD_OVERLAY_W && frame->h == HUD_OVERLAY_H &&
                         pic_size(play_pic(PIC_OVERLAY + k), &w, &h) && w == HUD_OVERLAY_W && h == HUD_OVERLAY_H,
                         "a portrait overlay is not drawn at MCOL00I0's own place and size");
        }
        cif_close(&overlays);
    }
    move_place(x, y, z, 0);
    for (i = 0; i < ACTS; i++) {
        held[i] = 0;
        pressed[i] = 0;
    }
    mem_zero(&mv, sizeof(mv));
    mv.held = held;
    mv.pressed = pressed;
    mv.region = 4;
    mv.view_mode = 0;
    mv.mouse_dx = 0;
    mv.mouse_dy = 0;
    mv.dt = 0.05f;
    mv.bar_blocks = 0;
    grounded = 0;
    for (i = 0; i < 40; i++) {
        move_frame(seam_level() ? &seam_level()->scene : 0, &mv);
        if (move_body()->grounded) {
            grounded = 1;
            break;
        }
    }
    check_expect(grounded, "the start stands on the floor");
    body = move_body();
    x0 = body->feet[0];
    z0 = body->feet[2];
    mv.region = 1;
    mv.dt = 0.25f;
    move_frame(&seam_level()->scene, &mv);
    {
        float dx;
        float dz;

        dx = body->feet[0] - x0;
        dz = body->feet[2] - z0;
        check_expect(dx * dx + dz * dz < 400.0f * 400.0f, "a short walk does not cross the hold");
    }
    pressed[JUMP] = 1;
    mv.region = 4;
    mv.dt = 0.05f;
    move_frame(&seam_level()->scene, &mv);
    check_expect(move_airborne() || !body->grounded, "a jump leaves the ground");
    check_expect(who->fatigue == ((who->attribute[ATTR_STR] + who->attribute[ATTR_END]) << 6) - 11, "the jump spent 11 fatigue");
    pressed[JUMP] = 0;
    grounded = 0;
    for (i = 0; i < 80; i++) {
        move_frame(&seam_level()->scene, &mv);
        if (body->grounded) {
            grounded = 1;
            break;
        }
    }
    check_expect(grounded, "the jump lands");
    check_hold_view_jumps(&seam_level()->scene);
}

/*
 * A movie with its sound (the logo, the opening, DAG2): the sound card is simulated by mixing the stream a wall-clock step at a time. Each must end when its frames are over (the sound is a little
 * shorter than the frames, so it must not hold the picture), show every frame, and not stall; at the frame rates a card may give. The player used to hold the clock to the sound's and stopped for good.
 */
#define MOVIE_SIM_RATE 11025
#define MOVIE_SIM_SLACK 1.05
static void movie_sound_run(const char *name, float dt)
{
    Vid v;
    short out[MOVIE_SIM_RATE * 2];
    int ticks = 0, frames, n, steps, alive, was_on;
    double wall = 0.0;
    char msg[96];

    if (!vid_open(&v, name)) { return; }
    frames = v.frames;
    while (vid_next(&v)) { ticks += v.ticks; }
    vid_close(&v);
    movie_set_enabled(1);
    was_on = sound_on();
    sound_set_mix_rate(MOVIE_SIM_RATE); sound_set_on(1); sound_stop_all();
    movie_play_file(name);
    steps = (int)((double)ticks / 60.0 / dt * 4.0);
    alive = 1;
    for (n = 0; n < steps && alive; n++) {
        int mixed = (int)(dt * MOVIE_SIM_RATE);

        alive = movie_frame(dt, 0);
        wall += dt;
        sound_mix(out, mixed);
    }
    sprintf(msg, "movie sound: %s at %.0f ms a step did not end with its frames (%.1f s of %.1f)", name, dt * 1000.0, wall, ticks / 60.0);
    check_expect(!alive && wall < ticks / 60.0 * MOVIE_SIM_SLACK + 1.0, msg);
    sprintf(msg, "movie sound: %s did not show every frame", name);
    check_expect(movie_frames_shown() == frames, msg);
    sound_stop_all(); sound_set_on(was_on);
    movie_set_enabled(0);
}

/* The movie player (play/ui/movie.c): every frame of a movie shown, one tick at a time, with no sound card (it runs on its ticks); a skip; a missing movie passed over; movies off. */
static void check_movie(void)
{
    Vid vid;
    int frames, n;

    check_expect(!movie_enabled(), "movie: movies are on in the host before a test turned them on");
    movie_play(MOVIE_DEATH);
    check_expect(!movie_active(), "movie: a movie was queued while they are off");
    movie_set_enabled(1);
    check_expect(vid_open(&vid, "ANIM0012.VID"), "movie: ANIM0012 did not open");
    frames = vid.frames;
    vid_close(&vid);
    check_expect(movie_play(9999) && movie_play(MOVIE_DEATH) && movie_active(), "movie: two movies were not queued");
    for (n = 0; n < frames * 600 && movie_frame(1.0f / 60.0f, 0); n++) { }
    check_expect(!movie_active() && movie_frames_shown() == frames, "movie: the missing one was not passed over, or the death movie did not show every frame");
    movie_play(MOVIE_DEATH);
    movie_frame(1.0f / 60.0f, 0); movie_draw();
    check_expect(movie_active() && movie_frames_shown() >= 1, "movie: the movie did not start");
    movie_frame(1.0f / 60.0f, 1);
    check_expect(!movie_active(), "movie: a skip did not end the movie");
    movie_play(MOVIE_LOGO); movie_play(MOVIE_OPENING);
    movie_frame(1.0f / 60.0f, 1);
    check_expect(movie_active(), "movie: a skip did not pass to the next queued movie");
    movie_set_enabled(0);
    check_expect(!movie_active(), "movie: turning movies off left one queued");
    /* The new game's cinematic is three movies, queued together and separate from the logo (movie_play_story). */
    movie_set_enabled(1);
    movie_play_story();
    check_expect(movie_active() && movie_frame(1.0f / 60.0f, 0) && movie_frames_shown() >= 1, "movie: the new game's cinematic did not start");
    /* A skip ends only the movie that plays; the next starts on the following call and is not skipped by the same key (so three movies take five calls). */
    {
        int skips;

        for (skips = 0; movie_active() && skips < 10; skips++) { movie_frame(1.0f / 60.0f, 1); }
        check_expect(!movie_active() && skips == 5, "movie: the cinematic was not three movies, each ended by its own skip");
    }
    movie_set_enabled(0);
    movie_sound_run("ANIM0001.VID", 1.0f / 30.0f);
    movie_sound_run("ANIM0001.VID", 1.0f / 10.0f);
    movie_sound_run("ANIM0011.VID", 1.0f / 60.0f);
    movie_sound_run("DAG2.VID", 1.0f / 30.0f);
}

/* The prince's scene: pages of four lines, a click turns them and leaves on the last, Y and N answer a question, the callback may start the next scene. */
static int g_scene_answer, g_scene_calls, g_scene_chain;
static void scene_took(int answer) { g_scene_answer = answer; g_scene_calls++; }
static void scene_chain(int answer) { g_scene_answer = answer; g_scene_calls++; if (!g_scene_chain++) { movie_scene("MALACATH.FLC", "Again.\n", 0, scene_took); } }

static void check_scene(void)
{
    static const char nine[] = "One\n two\nThree\n four\n\nFive\nsix\nseven\neight\nnine";
    int i;

    check_expect(!movie_scene("AZURA.FLC", nine, 0, scene_took), "scene: shown while movies are off");
    movie_set_enabled(1);
    check_expect(!movie_scene("NOSUCH.FLC", nine, 0, scene_took) && !movie_scene_active(), "scene: a missing file was shown");
    g_scene_calls = 0; g_scene_answer = -1;
    check_expect(movie_scene("AZURA.FLC", nine, 0, scene_took) && movie_scene_active() && movie_active(), "scene: AZURA did not start");
    check_expect(!movie_scene("HIRCINE.FLC", nine, 0, 0), "scene: a second scene started over the first");
    movie_draw();
    {
        const unsigned char *pal, *px = movie_scene_pixels(&pal);
        int ink = 0, shadow = 0;
        FILE *out;

        for (i = 320 * 150; i < 320 * 200; i++) { ink += px[i] == 145; shadow += px[i] == 156; }
        check_expect(ink > 50 && shadow > 50, "scene: the page's words are not drawn in the ink and shadow");
        out = fopen("build/scene0.ppm", "wb");
        if (out) { fprintf(out, "P6\n320 200\n255\n"); for (i = 0; i < 320 * 200; i++) { fwrite(pal + px[i] * 3, 1, 3, out); } fclose(out); }
    }
    for (i = 0; i < 40; i++) { movie_scene_frame(0.1f, 0, 0); }
    check_expect(movie_scene_active() && g_scene_calls == 0, "scene: it ended by itself");
    /* Nine lines are three pages: two clicks turn, the third leaves. */
    movie_scene_frame(0.0f, 0, 1); movie_scene_frame(0.0f, 'y', 0);
    check_expect(movie_scene_active() && g_scene_calls == 0, "scene: a Y answered a scene that asks nothing, or the page did not turn");
    movie_scene_frame(0.0f, 0, 1);
    check_expect(movie_scene_active(), "scene: it left before the last page");
    movie_scene_frame(0.0f, 0, 1);
    check_expect(!movie_scene_active() && g_scene_calls == 1 && g_scene_answer == MOVIE_ANSWER_LEFT, "scene: a click on the last page did not leave");
    /* A question waits on its last page for Y or N: a click leaves nothing. */
    check_expect(movie_scene("HIRCINE.FLC", "Shall we?\nYes?\n", 1, scene_took), "scene: the question did not start");
    movie_scene_frame(0.0f, 0, 1); movie_scene_frame(0.0f, ' ', 0); movie_scene_frame(0.0f, 'x', 0);
    check_expect(movie_scene_active(), "scene: a click answered a question");
    movie_scene_frame(0.0f, 'Y', 0);
    check_expect(!movie_scene_active() && g_scene_answer == MOVIE_ANSWER_YES, "scene: Y was not a yes");
    movie_scene("HIRCINE.FLC", "Shall we?\n", 1, scene_took); movie_scene_frame(0.0f, 'n', 0);
    check_expect(g_scene_answer == MOVIE_ANSWER_NO && !movie_scene_active(), "scene: N was not a no");
    movie_scene("HIRCINE.FLC", "Shall we?\n", 1, scene_took); movie_scene_frame(0.0f, 27, 0);
    check_expect(g_scene_answer == MOVIE_ANSWER_NO, "scene: Escape was not a no");
    /* Its own answer starts the next. */
    g_scene_chain = 0;
    movie_scene("AZURA.FLC", "Once.\n", 0, scene_chain); movie_scene_frame(0.0f, 0, 1);
    check_expect(movie_scene_active(), "scene: the callback's scene did not start");
    movie_scene_frame(0.0f, 0, 1);
    check_expect(!movie_scene_active() && g_scene_calls >= 5, "scene: the chained scene did not end");
    /* Turning movies off drops it, without the callback. */
    g_scene_calls = 0;
    movie_scene("AZURA.FLC", "Once.\n", 0, scene_took); movie_set_enabled(0);
    check_expect(!movie_scene_active() && g_scene_calls == 0, "scene: turning movies off left it up or called back");
}


/*
 * The game's suites play FALL.EXE's politics: the region events are off but in their own checks (check_events and the street's turn them on and back off), so a plague rolled in the years
 * the suites pass does not make a test's player sick, shut a shop or arm a street (docs/game-events.md 13.1). Called again after each reset of the settings (options_reset, check_ui).
 */
static void events_off(void)
{
    Config c = *game_config();

    c.flags |= CONFIG_FLAG_NO_REGION_EVENTS;
    config_set(&c);
}

/*
 * A mod's pictures (docs/extending.md, 4): a TEXTURE.### in DATA\TEXTURES beside the program is read where ARENA2 has no archive of that number, and instead of ARENA2's where
 * it has one. The folder is listed once (texture_mods_scan); with the files gone and the folder listed again ARENA2 is what it was. The suites' own folder beside the root
 * (build/gfall-suite-data), never the install's. The rat's archive stands in for a mod's file, under a number ARENA2 leaves free and over the corpses' archive.
 */
#define MOD_PICTURE_NEW 499
#define MOD_PICTURE_OVER 401
#define MOD_PICTURE_FROM 255
/* An archive number past the reader's 512. */
#define MOD_PICTURE_PAST 617
/* Room for a picture file's own name, TEXTURE.###. */
#define MOD_PICTURE_NAME 12
static int mod_picture_put(int file, const df_u8 *bytes, df_u32 n)
{
    char path[TEXTURE_PATH], name[MOD_PICTURE_NAME];

    texture_filename(file, name, (int)sizeof(name));
    snprintf(path, sizeof(path), "%s\\%s", TEXTURE_MODS_DIR, name);
    return fs_create(path) && fs_append(bytes, n) && fs_finish();
}
static void mod_picture_drop(int file)
{
    char path[TEXTURE_PATH], name[MOD_PICTURE_NAME];

    texture_filename(file, name, (int)sizeof(name));
    snprintf(path, sizeof(path), "%s\\%s", TEXTURE_MODS_DIR, name);
    fs_delete(path);
}
static void check_mod_pictures(void)
{
    const df_u8 *bytes;
    df_u32 n;
    int was_new, was_over, from, w = 0, h = 0, fw = 0, fh = 0, found;

    mod_picture_drop(MOD_PICTURE_NEW); mod_picture_drop(MOD_PICTURE_OVER);
    texture_mods_scan();
    was_new = texture_record_count(MOD_PICTURE_NEW); was_over = texture_record_count(MOD_PICTURE_OVER); from = texture_record_count(MOD_PICTURE_FROM);
    bytes = vfs_read("TEXTURE.255", &n);
    check_expect(bytes && was_new == 0 && was_over > 0 && from > 0 && from != was_over && texture_size(MOD_PICTURE_FROM, 0, &fw, &fh),
                 "mod pictures: ARENA2 is not as the check takes it (no archive 499, the rat's and the corpses' of different sizes)");
    if (!bytes) { return; }
    /* A picture no file has (a mod's item whose archive was not shipped, or a number past the reader's): no picture, and no fault. The inventory and the paper doll draw
     * an item through this call and leave the item's place empty when it answers none (apps/gfall/screen/doll.c). */
    check_expect(texture_load_frame(MOD_PICTURE_NEW, 0, 0) == 0 && texture_load_frame(MOD_PICTURE_PAST, 0, 0) == 0 && texture_record_count(MOD_PICTURE_PAST) == 0,
                 "mod pictures: a picture of an archive no file has is not simply none");
    check_expect(fs_make_dirs(TEXTURE_MODS_DIR) && mod_picture_put(MOD_PICTURE_NEW, bytes, n) && mod_picture_put(MOD_PICTURE_OVER, bytes, n),
                 "mod pictures: the files could not be written beside the suites' root");
    found = texture_mods_scan();
    check_expect(found == 2 && texture_mod(MOD_PICTURE_NEW) && texture_mod(MOD_PICTURE_OVER) && !texture_mod(MOD_PICTURE_FROM), "mod pictures: the scan did not find the two files, or found more");
    check_expect(texture_record_count(MOD_PICTURE_NEW) == from && texture_size(MOD_PICTURE_NEW, 0, &w, &h) && w == fw && h == fh,
                 "mod pictures: a mod's archive of a number ARENA2 lacks is not read");
    check_expect(texture_record_count(MOD_PICTURE_OVER) == from, "mod pictures: a mod's archive does not win over ARENA2's of its number");
    printf("mod pictures: %d files in %s, archive %d read with %d records, archive %d over ARENA2's %d\n", found, TEXTURE_MODS_DIR, MOD_PICTURE_NEW, from, MOD_PICTURE_OVER, was_over);
    mod_picture_drop(MOD_PICTURE_NEW); mod_picture_drop(MOD_PICTURE_OVER);
    fs_remove_dir(TEXTURE_MODS_DIR);
    check_expect(texture_mods_scan() == 0 && texture_record_count(MOD_PICTURE_NEW) == 0 && texture_record_count(MOD_PICTURE_OVER) == was_over,
                 "mod pictures: with the files gone ARENA2 is not what it was");
}

void check_game(const char *root)
{
    int id;
    vfs_mount(root);
    mem_init();
    pic_end();
    for (id = 1; id <= PIC_MAX; id++) { pic_free(id); }
    pic_begin(0, 384u * 1024u, &g_card);
    check_mod_pictures();
    check_movie();
    check_scene();
    check_journey();
    /* The rules on a small table first: the boot below defines the real one. */
    check_standing();
    check_trade();
    if (!seam_boot()) {
        check_expect(0, "GFALL assets and classes load");
        return;
    }
    check_standing_real();
    events_off();
    check_events();
    check_chatter();
    check_talkevents();
    chargen_seed(1);
    check_steer();
    check_hud();
    options_reset();
    events_off();
    check_vitals();
    check_title_and_chargen();
    check_races();
    check_opening();
    check_creation_controls();
    check_custom_class();
    check_place_and_screen();
    check_hud_geometry();
    check_list_scroll();
    check_movement_directions();
    check_hold(root);
    check_ui(root);
    /* check_ui writes, reads and resets the settings. */
    events_off();
    check_combat(root);
    check_world(root);
    check_state(root);
    pic_end();
}

int check_game_resume(const char *root, int slot)
{
    PlayIn input;
    Camera camera;
    float x, y, z;
    int i, opened;
    double saved_x, saved_z, world_x, world_z;

    mem_init();
    vfs_mount(root);
    pic_begin(0, 384u * 1024u, &g_card);
    if (!seam_boot()) { return 1; }
    config_read();
    mem_zero(&input, sizeof(input));
    input.ch = 'L';
    play_frame(&input, &camera, 0);
    check_expect(options_panel() == PANEL_FILES, "cold title L opens the real load browser");
    input.ch = 1002; input.key = KEY_DOWN;
    /* Scenario 7 exercises an outdoor save in the browser's sixth slot. */
    for (i = 1; i < (slot == 7 ? 6 : slot); i++) { play_frame(&input,&camera,0); }
    input.ch = 13; input.key = 0;
    check_expect(play_frame(&input, &camera, 0) == FRAME_LOAD, "cold title Enter loads the selected save");
    check_expect(slot == 7 ? !strcmp(game_state()->save_label,"World round trip") : slot == 5 ? !strcmp(game_state()->save_label,"Combat round trip") :
                 character_state()->gold == (slot == 1 ? 987 : slot == 4 ? 1087 : 1024) && !strcmp(game_state()->save_label, "Host round trip"),
                 "fresh process recovered the actual saved character");
    saved_x = game_state()->x; saved_z = game_state()->z;
    if (slot == 7) {
        saved_x += (double)world_where()->where.origin_x*STREAM_CHUNK;
        saved_z += (double)world_where()->where.origin_z*STREAM_CHUNK;
    }
    if (!seam_open_place(1,0,&x, &y, &z)) { return 1; }
    if (!seam_land(&camera,1,0)) { return 1; }
    world_x = camera.x; world_z = camera.z;
    if (slot == 7) { stream_world(camera.x,camera.z,&world_x,&world_z); }
    check_expect(check_near((float)(world_x-saved_x),0,0.1f) &&
                 check_near((float)(world_z-saved_z),0,0.1f), "cold load stands at the saved position");
    if (slot == 7) {
        check_expect(seam_level()->streamed && world_where()->where.kind == WHERE_WORLD && automap_count() > 0,
                     "cold load reopens the streamed world and restores dungeon exploration");
        check_expect(check_near(magic_state()->missile[0].x-camera.x,20,0.1f) &&
                     check_near(magic_state()->missile[0].z-camera.z,30,0.1f),
                     "cold load keeps in-flight magic beside the player after the stream origin changes");
        pic_end(); return check_failed() ? 1 : 0;
    }
    opened = 0;
    for (i = 0; i < seam_level()->scene.nmovers; i++) {
        opened += mover_at_end(&seam_level()->scene.movers[i]) != 0;
    }
    check_expect(slot == 5 || opened > 0, "cold load restores the changed door");
    if (slot == 5) { check_combat_loaded(); }
    if (slot == 6) {
        df_u32 spells[SPELLBOOK_MOST];
        const ObjectInfo *item;
        int dagger;
        dagger = 0;
        for (i = 0; i < 27; i++) {
            item = object_at(game_state()->equipped[i]);
            dagger += item && item->group == 3 && item->index == 0 && item->material == 1;
        }
        check_expect(dagger && spell_rows(inventory_book(),spells,SPELLBOOK_MOST),
                     "cold load restores actual equipment and spells owned by the book");
        check_expect(possessions_open(VIEW_INVENTORY,0), "cold-loaded inventory opens on restored item records");
        seam_present(); play_draw(); possessions_close();
    }
    if (slot == 4) {
        const ObjectInfo *item;
        int edited, arrows;
        edited = arrows = 0;
        for (i = 0; i < object_span(); i++) {
            item = object_row(i);
            if (!item->id) { continue; }
            if (item->type == RECORD_SPELL && item->parent == inventory_book() && item->index == 5) {
                edited += !strcmp(item->name,"My Lantern") && item->spell_icon == spell_def(5)->icon;
            }
            if (item->type == RECORD_ITEM && item->parent == game_state()->inventory_id && item->group == 3 && item->index == 18) {
                arrows += item->count;
            }
        }
        check_expect(edited == 1 && arrows == 199,"cold loading preserves the spell's editable name/icon and the merged arrow stack");
    }
    pic_end();
    return check_failed() ? 1 : 0;
}

#ifdef GFALL_HOST_MAIN
#include <stdio.h>

int main(int argc, char **argv)
{
    const char *root;

    if (argc == 3 && !strcmp(argv[1], "--gfall-resume")) { return check_game_resume(argv[2],1); }
    if (argc == 3 && !strcmp(argv[1], "--gfall-resume-items")) { return check_game_resume(argv[2],6); }
    if (argc == 3 && !strcmp(argv[1], "--gfall-resume-inventory")) { return check_game_resume(argv[2],4); }
    if (argc == 3 && !strcmp(argv[1], "--gfall-resume-combat")) { return check_game_resume(argv[2],5); }
    if (argc == 3 && !strcmp(argv[1], "--gfall-resume-world")) { return check_game_resume(argv[2],7); }
    root = check_own_root(argc > 1 ? argv[1] : "daggerfall/DAGGER/ARENA2");
    check_game(root);
    if (check_failed()) {
        fprintf(stderr, "gfall host failed\n");
        return 1;
    }
    printf("gfall host ok\n");
    return 0;
}
#endif
