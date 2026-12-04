#include "../apps/gfall/sound.h"
#include "game/dagger/play/character/death.h"
#include "game/dagger/play/input/move.h"
#include "check_state.h"
#include "check_ui.h"
#include "check_util.h"
#include "engine/core/mem.h"
#include "engine/assets/level.h"
#include "engine/platform/fs.h"
#include "engine/platform/input.h"
#include "engine/scene/interact.h"
#include "engine/scene/collide.h"
#include "engine/scene/walker.h"
#include "engine/sound/sound.h"
#include "engine/sound/music.h"
#include "engine/ui/pic.h"
#include "game/dagger/formats/sndfile.h"
#include "game/dagger/formats/cif.h"
#include "game/dagger/formats/smallfont.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/play/character/chargen.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/input/controls.h"
#include "game/dagger/play/save/files.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/character/kit.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/items/describe.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/magic/magicstate.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/ui/screen.h"
#include "game/dagger/play/ui/ui.h"
#include "game/dagger/play/magic/spellbook.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/character/progress.h"
#include "game/dagger/play/combat/dungeon.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

int seam_open_hold(float *x, float *y, float *z);
void seam_close_hold(void);
void seam_present(void);
void seam_creatures(const Camera *camera);
Level *seam_level(void);
const df_u8 *seam_screen(const df_u8 **palette);
void seam_title(void);
void seam_enchant_test_frame(int frame);
static TestSnapshot g_before, g_saved;
static Camera g_camera;
void check_game_draw_reset(void);
int check_game_draw_count(void);
static int g_last_quads;

static int frame(PlayIn *input)
{
    return play_frame(input, &g_camera, &seam_level()->scene);
}

static int key(int ch, int vk)
{
    PlayIn input;
    mem_zero(&input, sizeof(input));
    input.ch = ch;
    input.key = vk;
    return frame(&input);
}

static void click(int x, int y)
{
    PlayIn input;
    mem_zero(&input, sizeof(input));
    input.cx = x; input.cy = y; input.on_picture = 1;
    input.mouse_held = input.mouse_pressed = 1;
    frame(&input);
    input.mouse_held = input.mouse_pressed = 0;
    frame(&input);
}

static void screenshot(const char *name)
{
    const df_u8 *pixels, *palette;
    char path[96];
    FILE *file;
    int i, pictures, tiles;
    df_u32 used, room;

    seam_present();
    check_game_draw_reset();
    play_draw();
    g_last_quads = check_game_draw_count();
    pic_stats(&pictures, &tiles, &used, &room);
    check_expect(used <= room && used > 0 && tiles > 0, "modal pictures fit the Voodoo picture budget");
    pixels = seam_screen(&palette);
    snprintf(path, sizeof(path), "build/gfall-%s.ppm", name);
    file = fopen(path, "wb");
    check_expect(file && pixels && palette, "modal screenshot is available");
    if (!file || !pixels || !palette) { if (file) { fclose(file); } return; }
    fprintf(file, "P6\n320 200\n255\n");
    for (i = 0; i < 64000; i++) { fwrite(palette + pixels[i] * 3, 1, 3, file); }
    fclose(file);
}

static void check_key_bank(void)
{
    InputKeys bank;
    mem_zero(&bank, sizeof(bank));
    bank.count = 40;
    input_keys_fold(&bank, 37, 1, 1, 0);
    check_expect(bank.pressed[37] && bank.released[37] && !bank.held[37],
                 "a finished tap is retained beyond the engine's 32-bit action mask");
    input_keys_fold(&bank, 37, 0, 0, 1);
    input_keys_fold(&bank, 37, 1, 0, 1);
    check_expect(bank.held[37] && !bank.pressed[37], "a repeated key-down does not repeat a custom action press");
    input_keys_release(&bank);
    check_expect(!bank.held[37] && bank.released[37], "focus suppression releases a game-owned action");
    input_keys_release(&bank);
    check_expect(!bank.released[37], "focus suppression releases it only once");
}

static void check_sound_ids(void)
{
    /* Positions independently checked in DAGGER.SND's numbered directory. */
    static const int ids[4] = {203,205,237,224};
    static const int positions[4] = {360,362,384,378};
    df_i16 expected[2048], actual[2048];
    int i, volume, on;
    volume = sound_volume(); on = sound_on();
    sound_set_on(1); sound_set_volume(100); sound_set_mix_rate(11025);
    for (i = 0; i < 4; i++) {
        sound_stop_all();
        check_expect(sound_play(sndfile_clip(positions[i]),1.0f,0.0f,0) != 0,
                     "the original UI sound sample can be mixed");
        memset(expected,0,sizeof(expected));
        sound_mix(expected,1024);
        sound_stop_all();
        play_sound(ids[i]);
        memset(actual,0,sizeof(actual));
        sound_mix(actual,1024);
        check_expect(!memcmp(expected,actual,sizeof(expected)),
                     "GFALL resolves original sound IDs before mixing the actual sample");
    }
    sound_stop_all(); play_sound(999999);
    check_expect(!sound_busy(), "an unknown original sound ID stays silent");
    sound_set_volume(volume); sound_set_on(on);
}

static void weapon_mask(df_u8 *mask, int file, int record, int slot)
{
    const Image *image;
    int x, y, col, row, dx, dy, ink;
    image = texture_load(file,record);
    check_expect(image && texture_offset(file,record,&x,&y), "the original hand-specific weapon artwork loads");
    if (!image || !texture_offset(file,record,&x,&y)) { return; }
    for (row = 0; row < image->height; row++) {
        for (col = 0; col < image->width; col++) {
            dx = x+col-200; dy = y+row-8;
            ink = image->index[row*image->width+col];
            if (ink && dx >= 0 && dx < 110 && dy >= 0 && dy < 184) {
                mask[dy*110+dx] = ink == 255 ? 255 : slot;
            }
        }
    }
}

static void check_weapon_hands(void)
{
    static TestSnapshot saved, unrestricted;
    static df_u8 expected[110*184];
    df_u32 right, left, third, claymore, shield;
    int i, female, count[2], images[2];
    check_capture(&saved);
    check_copy(&unrestricted, &saved);
    unrestricted.state.career.forbidden_equipment = unrestricted.state.career.forbidden_materials = 0;
    check_expect(check_restore(&unrestricted), "prepare unrestricted hand equipment for the rendering audit");
    for (i = 0; i < 27; i++) { state_equip(i,0); }
    right = item_create(game_state()->inventory_id,3,7,1);
    left = item_create(game_state()->inventory_id,3,7,0);
    third = item_create(game_state()->inventory_id,3,7,2);
    claymore = item_create(game_state()->inventory_id,3,9,1);
    shield = item_create(game_state()->inventory_id,2,7,1);
    check_expect(inventory_equip(right) && item_equipped(right) == 19 &&
                 inventory_equip(left) && item_equipped(left) == 21,
                 "two one-handed swords occupy right and left hands separately");
    images[0] = object_at(right)->inventory_image; images[1] = object_at(left)->inventory_image;
    for (female = 0; female < 2; female++) {
        character_state()->female = female;
        possessions_open(VIEW_INVENTORY,0);
        seam_present();
        memset(expected,255,sizeof(expected));
        /* Longsword: male TEXTURE.234, female .233; right record 13, left 12.
         * The left-hand layer follows the right, including its pick mask. */
        weapon_mask(expected,female ? 233 : 234,13,19);
        weapon_mask(expected,female ? 233 : 234,12,21);
        check_expect(!memcmp(expected,doll_owners(),sizeof(expected)),
                     "both swords draw and pick through their original gender/hand-specific artwork");
        count[0] = count[1] = 0;
        for (i = 0; i < (int)sizeof(expected); i++) {
            if (doll_owners()[i] == 19) { count[0]++; }
            if (doll_owners()[i] == 21) { count[1]++; }
        }
        check_expect(count[0] > 0 && count[1] > 0, "each equipped sword is visible and independently clickable");
        screenshot(female ? "dual-swords-female" : "dual-swords-male");
        check_expect(object_at(right)->inventory_image == images[0] && object_at(left)->inventory_image == images[1],
                     "paper-doll hand variants do not mutate saved inventory pictures");
        possessions_close();
    }
    check_expect(inventory_equip(third) && item_equipped(third) == 19 && item_equipped(left) == 21 &&
                 item_equipped(right) < 0, "a third one-handed weapon replaces the right hand");
    check_expect(inventory_equip(claymore) && item_equipped(claymore) == 19 && !game_state()->equipped[21],
                 "a two-handed weapon clears the left hand");
    check_expect(inventory_equip(shield) && item_equipped(shield) == 21 && !game_state()->equipped[19],
                 "a shield removes a conflicting two-handed weapon");
    check_expect(check_restore(&saved), "restore the surrounding session after the hand audit");
    possessions_reset();
}

static void check_suit_head(void)
{
    static TestSnapshot saved, unrestricted;
    static CifSet faces;
    int female, i;

    check_capture(&saved);
    check_copy(&unrestricted, &saved);
    unrestricted.state.career.forbidden_equipment = unrestricted.state.career.forbidden_materials = 0;
    check_expect(check_restore(&unrestricted), "prepare unrestricted equipment for the suit test");
    for (female = 0; female <= 1; female++) {
        const CareerRace *race = career_race(female ? RACE_ARGONIAN : RACE_KHAJIIT);
        int group = female ? ITEM_GROUP_WOMENS_CLOTHING : ITEM_GROUP_MENS_CLOTHING;
        int kind = female ? WOMENS_KHAJIIT_SUIT : MENS_KHAJIIT_SUIT;
        const CifFrame *face;
        const Image *suit;
        const df_u8 *screen, *owners;
        df_u32 suit_id, helm_id;
        int image, x, y, row, col, suit_slot, helm_slot, overlap = 0, preserved = 0, visible = 0, covered = 0;

        for (i = 0; i < EQUIP_SLOTS; i++) { state_equip(i, 0); }
        character_state()->race = race->id - 1;
        character_state()->female = female;
        character_state()->face = female ? 2 : 1;
        suit_id = item_create(game_state()->inventory_id, group, kind, 0);
        check_expect(inventory_equip(suit_id), "equip the original Khajiit Suit");
        suit_slot = item_equipped(suit_id);
        if (suit_slot < 0) { continue; }
        image = object_at(suit_id)->inventory_image;
        suit = texture_load(image >> 7, image & 127);
        if (!suit || !texture_offset(image >> 7, image & 127, &x, &y) ||
            !cif_open(female ? race->heads_female : race->heads_male, &faces)) {
            check_expect(0, "the original suit and face art should load");
            continue;
        }
        face = cif_frame(&faces, character_state()->face);
        possessions_open(VIEW_INVENTORY, 0);
        seam_present();
        screen = seam_screen(0);
        owners = doll_owners();
        for (row = 0; face && row < face->h; row++) {
            for (col = 0; col < face->w; col++) {
                int fx = face->x + col, fy = face->y + row;
                int pixel = face->pixels[row * face->w + col];
                int sx = fx - x, sy = fy - y;

                if (!pixel || sx < 0 || sy < 0 || sx >= suit->width || sy >= suit->height ||
                    !suit->index[sy * suit->width + sx]) { continue; }
                overlap++;
                if (screen[(fy + 5) * 320 + fx - 151] == pixel && owners[(fy - 8) * 110 + fx - 200] == 255) {
                    preserved++;
                }
            }
        }
        for (i = 0; i < 110 * 184; i++) { visible += owners[i] == suit_slot; }
        check_expect(overlap > 0 && preserved == overlap && visible > 0,
                     "the suit stays clickable below the head and leaves overlapping face pixels visible");
        possessions_close();
        helm_id = item_create(game_state()->inventory_id, ITEM_GROUP_ARMOR, ARMOR_HELM, 0);
        check_expect(inventory_equip(helm_id), "equip a helm over the head and suit");
        helm_slot = item_equipped(helm_id);
        possessions_open(VIEW_INVENTORY, 0);
        seam_present();
        for (row = 0; face && row < face->h; row++) {
            for (col = 0; col < face->w; col++) {
                if (face->pixels[row * face->w + col] &&
                    owners[(face->y + row - 8) * 110 + face->x + col - 200] == helm_slot) {
                    covered++;
                }
            }
        }
        check_expect(covered > 0, "a helm still draws and can be selected over the head");
        possessions_close();
        cif_close(&faces);
    }
    check_expect(check_restore(&saved), "restore the surrounding session after the suit test");
    possessions_reset();
}

static void check_preferences(void)
{
    Config config, parsed;
    char text[CONFIG_TEXT_MOST];
    int size, vk;
    FILE *example;

    config = *game_config();
    config.key[FORWARD] = 'K';
    config.flags = 3;
    config.sound_volume = 37;
    config.music_volume = 64;
    config.mouse_mode = 1;
    config.bow_style = BOW_STYLE_CLASSIC;
    config.sensitivity_x = 4;
    config.sensitivity_y = 7;
    config.turn_rate = 3;
    config.reverse_y = 1;
    config.width = 512; config.height = 384; config.fov = 90;
    size = config_format(&config, text, sizeof(text));
    check_expect(size && config_parse(&parsed, text) && !memcmp(&parsed, &config, sizeof(config)),
                 "every preference and key binding round-trips through text");
    check_expect(strstr(text, "full_screen=on\r\nhead_bob=on") &&
                 strstr(text, "resolution=512x384") && strstr(text, "mouse=view") && strstr(text, "bow=classic") &&
                 strstr(text, "key.forward=K") && strstr(text, "key.slide_left=,") && strstr(text, "key.sprint=Shift") &&
                 strstr(text, "key.swing=Right Button") && !strstr(text, "view_flags="),
                 "written preferences use readable switches, resolution, scheme and key names");
    check_expect(config_parse(&parsed,
                 "# Hand edited settings\r\nfull_screen=YES\nhead_bob=off\nmouse=View\n"
                 "resolution=400x300\nreverse_y=on\nkey.forward=up\nkey.swing==\n"
                 "key.jump=Digit 2\nkey.slide_right=Right Shift\nkey.cast=;\n") &&
                 parsed.flags == 1 && parsed.width == 400 && parsed.height == 300 &&
                 parsed.key[FORWARD] == 38 && parsed.key[SWING_BUTTON] == 0xbb &&
                 parsed.key[JUMP] == '2' && parsed.key[CAST] == 0xba,
                 "hand edits accept names without losing punctuation or digit bindings");
    check_expect(config_parse(&parsed, "view_flags=3\nmouse_mode=1\nkey.forward=75\nkey.swing=2\n") &&
                 parsed.flags == 3 && parsed.mouse_mode == 1 && parsed.key[FORWARD] == 'K' &&
                 parsed.key[SWING_BUTTON] == 2 && parsed.bow_style == BOW_STYLE_AUTO,
                 "existing settings keep their bindings and pick bow style from the mouse mode");
    check_expect(config_parse(&parsed, "key.slide_left=Left Shift\nkey.slide_right=Right Shift\n") &&
                 parsed.key[SLIDE_LEFT] == KEY_COMMA && parsed.key[SLIDE_RIGHT] == KEY_PERIOD &&
                 parsed.key[SPRINT] == KEY_SHIFT,
                 "legacy Shift slides migrate to the new defaults and free Shift for Sprint");
    check_expect(config_parse(&parsed, "key.slide_left=Left Shift\nkey.jump=,\nkey.crouch=Right Shift\n") &&
                 parsed.key[JUMP] == KEY_COMMA && parsed.key[CROUCH] == KEY_RSHIFT &&
                 !config_key_taken(&parsed, SLIDE_LEFT, parsed.key[SLIDE_LEFT]) &&
                 !config_key_taken(&parsed, SPRINT, parsed.key[SPRINT]),
                 "migration preserves custom bindings on Sprint and Slide's new defaults");
    check_expect(config_parse(&parsed, "key.sprint=K\nkey.slide_left=Left Shift\nkey.slide_right=Right Shift\n") &&
                 parsed.key[SPRINT] == 'K' && parsed.key[SLIDE_LEFT] == KEY_LSHIFT && parsed.key[SLIDE_RIGHT] == KEY_RSHIFT &&
                 config_key_taken(&parsed, SPRINT, KEY_SHIFT),
                 "explicit Sprint settings preserve side-specific Shift keys and recognize overlap");
    check_expect(config_parse(&parsed, "skip_opening=on\n") && (parsed.flags & CONFIG_FLAG_SKIP_OPENING) && !(parsed.flags & 3) &&
                 config_format(&parsed, text, sizeof(text)) && strstr(text, "skip_opening=on") && config_parse(&parsed, text) && (parsed.flags & CONFIG_FLAG_SKIP_OPENING),
                 "skip_opening is read, written and read again, apart from the two view switches");
    check_expect(!config_parse(&parsed, "head_bob=maybe\n") &&
                 !config_parse(&parsed, "mouse=flight\n") &&
                 !config_parse(&parsed, "key.forward=Banana\n"), "unknown symbolic values are refused");
    check_expect(!config_parse(&parsed, "key.forward=27\n"), "Escape cannot replace a gameplay binding");
    check_expect(!config_parse(&parsed, "sound_volume=101\n"), "invalid volume is refused");
    check_expect(!config_parse(&parsed, "width=799\n"), "unsupported resolution is refused");
    check_expect(!config_parse(&parsed, "key.misspelled=80\n"), "unknown settings are reported");
    check_expect(!config_format(&config, text, 12), "small config output buffer is refused");
    for (vk = 1; vk <= 254; vk++) {
        if (!key_allowed(vk)) { continue; }
        config.key[FORWARD] = vk;
        check_expect(config_format(&config,text,sizeof(text)) && config_parse(&parsed,text) &&
                     parsed.key[FORWARD] == vk, "every permitted key has an unambiguous readable round trip");
    }
    config.key[FORWARD] = 'K';
    config_format(&config,text,sizeof(text));
    example = fopen("build/gfall-settings.cfg","wb");
    if (example) { fwrite(text,1,strlen(text),example); fclose(example); }
    config_set(&config);
    check_expect(config_write() && fs_exists("gfall\\settings.cfg"), "preferences use gfall/settings.cfg");
    config_defaults(&config);
    config_set(&config);
    check_expect(config_read() && game_config()->key[FORWARD] == 'K' &&
                 sound_volume() == 37 && music_volume() == 64 && options_flags() == 3,
                 "disk settings apply to live audio, HUD and key bindings");
    check_expect(fs_move("gfall\\settings.cfg", "gfall\\settings.cfg.OLD"), "stage interrupted config replacement");
    check_expect(config_read() && game_config()->sensitivity_y == 7, "an interrupted config replacement recovers .OLD");
    fs_delete("gfall\\settings.cfg.OLD");
    config_defaults(&config);
    config_set(&config);
}

static void check_options_and_controls(void)
{
    PlayIn input;
    Config config;

    key(27, 0x1b);
    check_expect(options_up() && play_paused(), "Escape opens the actual Options controller");
    click(145, 65);
    check_expect(sound_volume() > 45 && sound_volume() < 60, "Sound slider changes the engine mixer volume");
    mem_zero(&input, sizeof(input));
    input.cx = 250; input.mouse_held = 1;
    /* Begin a new capture, then drag outside its original narrow rectangle. */
    click(95, 73);
    input.cx = 250; input.cy = 73; input.on_picture = 1;
    input.mouse_pressed = 1;
    input.cx = 100;
    frame(&input);
    input.mouse_pressed = 0; input.cx = 250;
    frame(&input);
    check_expect(music_volume() == 100, "Music slider captures a held drag and clamps at full volume");
    input.mouse_held = 0; frame(&input);
    click(120, 90);
    click(180, 90);
    check_expect(options_flags() == 3, "fullscreen and head bobbing flags toggle independently");
    screenshot("options");
    click(120, 105);
    check_expect(options_panel() == PANEL_CONTROLS, "Controls opens the real binding screen");
    screenshot("controls");
    click(80, 15);
    check_expect(controls_editing() == FORWARD, "the original Forward cell captures a key");
    key(0, 'K');
    check_expect(game_config()->key[FORWARD] == 'K' && controls_editing() < 0, "captured key replaces Forward");
    click(80, 26); key(0, 'K');
    check_expect(controls_duplicate(FORWARD) && controls_duplicate(BACK), "duplicate bindings are highlighted");
    click(280, 194);
    check_expect(options_panel() == PANEL_CONTROLS && controls_notice()[0], "duplicate bindings cannot be silently committed");
    click(160, 95); /* Dismiss the notice. */
    click(80, 26); key(0, 0x28);
    click(80, 15); key(27, 0x1b);
    check_expect(game_config()->key[FORWARD] == 'K' && controls_editing() < 0, "Escape cancels a rebind without changing its key");
    click(120, 194);
    check_expect(controls_mouse(), "Mouse opens Cursor/View and sensitivity controls");
    click(200, 60);
    click(175, 110);
    click(73, 152 + MOUSE_BOW_H);
    check_expect(options_mouse() == 1 && game_config()->sensitivity_x > 1 && game_config()->reverse_y,
                 "mouse scheme, sensitivity and reverse controls change their real settings");
    check_expect(game_config()->bow_style == BOW_STYLE_AUTO && config_bow_draw(),"View defaults to draw and release");
    screenshot("mouse");
    click(160, MOUSE_BOW_Y + 5);
    check_expect(game_config()->bow_style == BOW_STYLE_CLASSIC && !config_bow_draw(),"View can use Classic bow controls");
    click(160, MOUSE_BOW_Y + 5); click(100, 60);
    check_expect(game_config()->bow_style == BOW_STYLE_DRAW && config_bow_draw(),"Cursor can use draw and release");
    click(160, MOUSE_BOW_Y + 5);
    check_expect(game_config()->bow_style == BOW_STYLE_AUTO && !config_bow_draw(),"Cursor defaults to the Classic bow");
    click(160, MOUSE_BOW_Y + 5); click(200, 60);
    click(200, 152 + MOUSE_BOW_H);
    click(200, 194);
    check_expect(game_config()->key[FORWARD] == 0x26 && game_config()->key[SPRINT] == KEY_SHIFT,
                 "Defaults restores Forward and Sprint bindings");
    click(80, 15); key(0, 'K');
    click(182, 138);
    check_expect(controls_editing() == SPRINT, "the Sprint cell captures a key");
    key(0, 'G');
    click(280, 194);
    check_expect(options_panel() == PANEL_OPTIONS && fs_exists(CONFIG_FILE), "Continue writes bindings and returns to Options");
    mem_zero(&input, sizeof(input));
    input.cx = 190; input.cy = 105; input.on_picture = 1;
    input.mouse_held = input.mouse_pressed = 1;
    frame(&input);
    check_capture(&g_saved);
    input.mouse_pressed = 0; input.cx = 315; input.cy = 5; input.dt = 0.1f;
    frame(&input);
    check_expect(check_matches(&g_saved), "holding Continue's click cannot leak into world steering");
    input.mouse_held = 0; frame(&input);
    check_expect(!options_up(), "Continue resumes play");
    config = *game_config();
    check_expect(config_read() && game_config()->key[FORWARD] == 'K' && game_config()->key[SPRINT] == 'G' &&
                 game_config()->reverse_y && game_config()->flags == config.flags &&
                 game_config()->bow_style == BOW_STYLE_CLASSIC,
                 "binding and visual changes persist after reloading settings.cfg");
    config_defaults(&config);
    config_set(&config);
}

static void check_pointer_shapes(void)
{
    PlayIn input;
    int i;

    mem_zero(&input, sizeof(input));
    input.on_picture = 1;
    for (i = 0; i < 9; i++) {
        input.cx = 53 + (i % 3) * 106;
        input.cy = 25 + (i / 3) * 51;
        frame(&input);
        check_expect(pointer_region() == i && play_pic(PIC_CURSOR0 + i),
                     "all nine PNTER.CIF cursors preview the pointed movement region");
    }
    input.cy = 170;
    frame(&input);
    check_expect(pointer_region() == -1, "the HUD uses the ordinary arrow");
    options_set_mouse(1);
    frame(&input);
    check_expect(pointer_region() == -1, "View-mode UI uses the ordinary arrow");
    options_set_mouse(0);
}

static void check_bow_aim(void)
{
    Config config = *game_config();
    MotionState motion;
    PlayIn input;
    int i, hand, ready, count;
    df_u32 equipped, bow, arrows;

    ready = hud_weapon_ready();
    weapon_reset();
    hand = weapon_hand() ? EQUIP_LEFT_HAND : EQUIP_RIGHT_HAND;
    equipped = game_state()->equipped[hand];
    bow = item_create(game_state()->inventory_id,ITEM_GROUP_WEAPON,WEAPON_SHORT_BOW,1);
    arrows = item_create(game_state()->inventory_id,ITEM_GROUP_WEAPON,WEAPON_ARROW,0);
    state_equip(hand,bow);
    count = arrow_count();
    move_capture(&motion);
    options_set_mouse(1);
    if (!ready) { hud_toggle_ready(); }
    mem_zero(&input,sizeof(input));
    input.on_picture = 1; input.cx = 160; input.cy = 75; input.dt = 1.0f/60;
    input.pressed[SWING_BUTTON] = input.held[SWING_BUTTON] = 1;
    frame(&input);
    input.pressed[SWING_BUTTON] = 0;
    input.mouse_dx = 12;
    for (i = 0; i < 5; i++) { frame(&input); }
    check_expect(move_yaw() != motion.yaw && weapon_view()->frame == BOW_FRAME_WAIT && arrow_count() == count,
                 "mouselook still aims while holding the bow fully drawn");
    input.reset = 1; input.held[SWING_BUTTON] = 0; input.mouse_dx = 0;
    frame(&input);
    input.reset = 0;
    for (i = 0; i < 8; i++) { frame(&input); }
    check_expect(weapon_view()->visible && weapon_view()->frame == 0 && arrow_count() == count,
                 "a focus reset cancels the drawn bow without firing");
    state_equip(hand,equipped);
    object_delete(bow); object_delete(arrows);
    possessions_close();
    if (!ready) { hud_toggle_ready(); }
    weapon_reset(); config_set(&config);
    move_restore(&motion); move_camera(&g_camera);
}

static void check_save_load(const char *root, const char *test_root)
{
    PlayIn input;
    Scene *scene;
    KeepKey door_key;
    SaveInfo info;
    float x, y, z;
    int i, status, empty_quads;
    pid_t child;
    static df_u16 preview[THUMB_PIXELS];

    scene = &seam_level()->scene;
    for (i = 0; i < scene->nmovers; i++) {
        if (!scene->movers[i].teleport && (scene->movers[i].key.place || scene->movers[i].key.thing)) { break; }
    }
    check_expect(i < scene->nmovers, "the Hold supplies a keyed door for the save test");
    if (i == scene->nmovers) { return; }
    door_key = scene->movers[i].key;
    mover_set_end(&scene->movers[i], 1);
    character_state()->gold = 987;
    for (i = 0; i < THUMB_PIXELS; i++) { preview[i] = (df_u16)(i * 13); }
    state_preview(preview);
    key(27, 0x1b);
    click(110, 50);
    check_expect(options_panel() == PANEL_FILES && files_saving(), "Save opens the actual six-slot browser");
    screenshot("save");
    empty_quads = g_last_quads;
    key(13, 0x0d);
    check_expect(files_editing(), "confirming a save opens its name prompt");
    for (i = 0; i < 32; i++) { key(8, 8); }
    {
        const char *name = "Host round trip";
        while (*name) { key(*name, *name); name++; }
    }
    screenshot("save-name");
    key(13, 0x0d);
    check_expect(!options_up() && fs_exists("gfall\\saves\\S0001.SAV"), "saving returns to play and creates the required file");
    check_expect(save_info(1, &info) == 1 && info.preview_valid &&
                 !strcmp(info.label, "Host round trip"), "save browser metadata and preview are stored with the session");
    check_capture(&g_saved);
    for (i = 2; i <= 6; i++) { check_expect(save_write(i), "populate all six save previews"); }
    character_state()->gold = 1;
    move_place(100, 200, 300, 1000);
    key(27, 0x1b);
    click(160, 50);
    check_expect(!files_saving(), "Load opens the same browser in load mode");
    screenshot("load");
    check_expect(g_last_quads >= empty_quads + 6, "all six RGB previews actually draw within the card budget");
    check_expect(key(13, 0x0d) == FRAME_LOAD, "loading requests reconstruction of the saved place");
    check_expect(character_state()->gold == 987 && !play_paused() && game_state()->depth == 0,
                 "loaded games resume the world rather than reopening a stale modal");
    fs_set_root(root);
    check_expect(seam_open_hold(&x, &y, &z), "a saved Hold rebuilds after its previous heap closes");
    move_restore(&game_state()->motion);
    check_expect(check_near(move_body()->feet[0], g_saved.state.motion.feet[0], 0.001f) &&
                 check_near(move_body()->feet[2], g_saved.state.motion.feet[2], 0.001f) &&
                 move_yaw() == g_saved.state.motion.yaw, "the saved player body and heading return");
    scene = &seam_level()->scene;
    for (i = 0; i < scene->nmovers; i++) {
        if (scene->movers[i].key.place == door_key.place && scene->movers[i].key.thing == door_key.thing) { break; }
    }
    check_expect(i < scene->nmovers && mover_at_end(&scene->movers[i]), "an opened door remains open after a place rebuild");
    fs_set_root(test_root);
    child = fork();
    if (child == 0) {
        execl("/proc/self/exe", "gfall-test", "--gfall-resume", test_root, (char *)0);
        _exit(127);
    }
    check_expect(child > 0, "start a fresh process for title-menu loading");
    if (child > 0) {
        waitpid(child, &status, 0);
        check_expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "a fresh process loads the saved game through the title screen");
    }
    /* A controller reset cannot finish a stale slider or move the player. */
    mem_zero(&input, sizeof(input));
    input.reset = 1;
    input.dt = 0.1f;
    input.held[FORWARD] = 1;
    check_capture(&g_saved);
    frame(&input);
    check_expect(check_matches(&g_saved), "focus reset does not move or advance the session");
}

static void check_enchant_mark(df_u32 sword, df_u32 loot)
{
    df_u8 cell[50*37];
    const df_u8 *screen;
    ItemEnchant *enchant;
    int frame, i, row, changed, different;

    for (i = 0; i < ENCHANTED_ITEMS && item_enchant_edit(i)->item; i++) { }
    enchant = item_enchant_edit(i);
    if (!enchant) { check_expect(0,"room for a magic inventory fixture"); return; }
    check_expect(texture_frame_count(380,5) == 9,"the original magic inventory mark has nine frames");
    possessions_open(VIEW_INVENTORY,loot);
    seam_enchant_test_frame(0);
    seam_present();
    screen = seam_screen(0);
    for (row = 0; row < 37; row++) { mem_copy(cell+row*50,screen+(48+row)*320+270,50); }
    possessions_close();

    enchant->item = sword;
    enchant->identified = 1;
    for (i = 0; i < 10; i++) { enchant->type[i] = enchant->param[i] = -1; }
    enchant->type[0] = 12;
    possessions_open(VIEW_INVENTORY,loot);
    seam_present();
    screen = seam_screen(0);
    changed = 0;
    for (row = 0; row < 37; row++) { changed |= memcmp(cell+row*50,screen+(48+row)*320+270,50) != 0; }
    check_expect(changed,"the enchanted mark is visible on the item in the composed inventory");
    for (row = 0; row < 37; row++) { mem_copy(cell+row*50,screen+(48+row)*320+270,50); }
    different = 0;
    for (frame = 1; frame < 9; frame++) {
        seam_enchant_test_frame(frame);
        seam_present();
        screen = seam_screen(0);
        for (row = 0; row < 37; row++) { different |= memcmp(cell+row*50,screen+(48+row)*320+270,50) != 0; }
    }
    check_expect(different,"the inventory repaints its magic mark as the animation advances without input");
    possessions_close();
    seam_enchant_test_frame(-1);
    mem_zero(enchant,sizeof(*enchant));
}

static void check_container_header(df_u32 box)
{
    const df_u8 *pixels;
    df_u8 text_pixels[59*8] = {0};
    char weight[24], label[28];
    SmallFont font;
    int row, col, ink = 0, unreadable = 0;

    if (!smallfont_load(&font, "FONT0003.FNT")) {
        check_expect(0, "loot: load the font for the weight label");
        return;
    }
    weight_text(inventory_weight(box), weight, sizeof(weight));
    snprintf(label, sizeof(label), "%s kg", weight);
    smallfont_draw(&font, text_pixels, 59, 8, 29-smallfont_width(&font, label)/2, 0, 145, -1, label);
    seam_present();
    pixels = seam_screen(0);
    if (!pixels) { check_expect(0, "loot: render the container header"); return; }
    for (row = 0; row < 8; row++) {
        for (col = 0; col < 59; col++) {
            if (!text_pixels[row*59+col]) { continue; }
            ink++;
            unreadable += pixels[(36+row)*320+261+col] != 145;
        }
    }
    check_expect(ink && !unreadable, "loot: every weight glyph should remain readable under the ground pile icon");
}

static void check_unfiltered_loot(void)
{
    df_u32 box, gold, rows[5];
    int amount = character_state()->gold;

    box = loot_container(object_at(WORLD_ROOT)->place_key,0x80007112u,0,0,0,-1);
    item_create(box,ITEM_GROUP_WEAPON,0,0);
    item_create(box,ITEM_GROUP_ARMOR,0,0);
    item_create(box,ITEM_GROUP_MENS_CLOTHING,0,0);
    item_create(box,ITEM_GROUP_TRANSPORT,0,0);
    gold = item_create(box,ITEM_GROUP_CURRENCY,0,0);
    object_edit(gold)->value = 100;
    possessions_open(VIEW_INVENTORY,box);
    check_container_header(box);
    check_expect(possessions_inventory_rows(1,0,rows,5) == 5 && rows[4] == gold,
                 "loot: a single container should list every category, including gold");
    click(265,191);
    click(290,4);
    check_expect(possessions_state()->scroll[1] == 1 && possessions_inventory_rows(1,4,rows,1) == 5 && rows[0] == gold,
                 "loot: switching to Ingredients should preserve the container's rows and scroll position");
    click(290,166);
    check_expect(!object_at(gold) && character_state()->gold == amount + 100,
                 "loot: the visible gold row should transfer on a different tab");
    possessions_close();
    object_purge(box);
}

static void check_inventory_completion(const char *test_root)
{
    static TestSnapshot saved, fixture, disk;
    df_u32 stash, loot, book, sword, arrows, incoming, excess_arrows, spell, rows[SPELLBOOK_MOST];
    const ObjectInfo *item;
    char text[2048], title[65], author[65];
    PlayIn in;
    int i, n, icon, status;
    pid_t child;

    check_capture(&saved); check_copy(&fixture, &saved);
    fixture.state.career.forbidden_equipment = fixture.state.career.forbidden_materials = 0;
    fixture.state.who.attribute[ATTR_STR] = 100;
    check_expect(check_restore(&fixture), "prepare a strong unrestricted inventory test character");
    stash = loot_container(object_at(WORLD_ROOT)->place_key,0x7110,0,0,0,-1);
    loot = loot_container(object_at(WORLD_ROOT)->place_key,0x7111,0,0,0,-1);
    n = inventory_rows(game_state()->inventory_id,-1,rows,SPELLBOOK_MOST);
    for (i = 0; i < n; i++) { check_expect(inventory_transfer(rows[i],stash), "isolate the carried pack for original inventory scenarios"); }
    sword = item_create(loot,3,0,1);
    check_enchant_mark(sword,loot);
    possessions_open(VIEW_INVENTORY,loot);
    click(290,60);
    check_expect(object_at(sword)->parent == game_state()->inventory_id && item_equipped(sword) == 19,
                 "Equip on the right-hand loot column takes and equips the selected weapon");
    check_expect(!inventory_list(game_state()->inventory_id,0,rows,SPELLBOOK_MOST) &&
                 inventory_rows(game_state()->inventory_id,0,rows,SPELLBOOK_MOST) == 1,
                 "worn weapons leave the pack list but retain ownership and weight");
    item_info(sword,text,sizeof(text));
    check_expect(strstr(text,"Steel Dagger") && strstr(text,"points of damage") && strstr(text,"Condition: New") &&
                 strstr(text,"Weight: 0.50 kilograms") && !strchr(text,'%'),
                 "weapon information expands the original material, damage, condition and quarter-kg macros");
    object_edit(sword)->condition = object_at(sword)->max_condition*40/100;
    item_info(sword,text,sizeof(text));
    check_expect(strstr(text,"Condition: Worn") != 0, "condition wording follows the original nonuniform thresholds");
    possessions_close();
    inventory_unequip(sword);
    check_expect(inventory_list(game_state()->inventory_id,0,rows,SPELLBOOK_MOST) == 1,
                 "unequipping returns the same item to the pack list");

    incoming = item_create(loot,13,0,0);
    /* Seed 2 picks painting 8 and prefix 6402, whose text contains %fn2. */
    object_edit(incoming)->message = 2;
    possessions_open(VIEW_INVENTORY,loot);
    click(200,4); click(240,42); click(290,60);
    check_expect(possessions_state()->painting == 9 && possessions_state()->notice[0] && !strchr(possessions_state()->notice,'%'),
                 "painting Info resolves its saved seed, PAINT.DAT caption and generated artist");
    screenshot("painting-info");
    {
        df_u32 seed;
        int picture;
        char again[2048];
        seed = game_state()->random; picture = possessions_state()->painting;
        check_expect(painting_info(incoming,again,sizeof(again)) == picture &&
                     !strcmp(again,possessions_state()->notice) && game_state()->random == seed,
                     "reopening painting Info is stable and does not reseed the world simulation");
    }
    key(27,27); possessions_close(); object_delete(incoming);

    arrows = item_create(game_state()->inventory_id,3,18,0); object_edit(arrows)->count = 24;
    incoming = item_create(loot,3,18,0); object_edit(incoming)->count = 15;
    check_expect(inventory_transfer(incoming,game_state()->inventory_id) && !object_at(incoming) && object_at(arrows)->count == 39,
                 "taken arrows merge into the existing carried stack and consume the source only once");
    object_edit(arrows)->count = 190;
    incoming = item_create(loot,3,18,0); object_edit(incoming)->count = 20;
    /* The carried stack holds 199; the arrows over it stay in the stack they came from (the original deleted them: docs/fixed-bugs.md). */
    check_expect(inventory_transfer(incoming,game_state()->inventory_id) && object_at(arrows)->count == 199 && object_at(incoming) && object_at(incoming)->count == 11 &&
                 object_at(incoming)->parent == loot,
                 "arrows over the carried stack's 199 were not left where they were");
    excess_arrows = incoming;
    incoming = item_create(loot,3,18,0); object_edit(incoming)->count = 1;
    check_expect(!inventory_transfer(incoming,game_state()->inventory_id) && object_at(incoming) && object_at(arrows)->count == 199,
                 "a full arrow stack took more arrows");
    object_edit(arrows)->count = 198;
    check_expect(inventory_transfer(incoming,game_state()->inventory_id) && !object_at(incoming) && object_at(arrows)->count == 199,
                 "merging arrows at the stack limit consumes the source");
    item_info(arrows,text,sizeof(text));
    check_expect(strstr(text,"Arrow") && !strstr(text,"Condition:") && strstr(text,"49.75"),
                 "arrow information uses its own record and the whole stack's weight");
    inventory_transfer(arrows,loot);
    check_expect(inventory_transfer(arrows,game_state()->inventory_id) && object_at(arrows)->count == 199,
                 "a whole arrow stack can be dropped and recovered without changing its count");
    object_delete(excess_arrows);

    book = item_create(game_state()->inventory_id,27,0,0);
    spell = spell_create(book,5);
    for (i = 1; i <= 24; i++) { if (i != 5) { spell_create(book,i); } }
    possessions_open(VIEW_SPELLS,0);
    n = spell_rows(book,rows,SPELLBOOK_MOST);
    check_expect(n > 14, "the scrollbar scenario has more than one page of real spell definitions");
    click(190,22);
    check_expect(possessions_state()->prompt == PROMPT_SPELL_NAME, "the original name strip edits the owned spell");
    for (i = 0; i < 24; i++) { key(8,8); }
    for (i = 0; "My Lantern"[i]; i++) { key("My Lantern"[i],0); }
    key(13,13);
    check_expect(!strcmp(object_at(spell)->name,"My Lantern") && !strcmp(spell_def(5)->name,"Light"),
                 "renaming changes one owned spell without changing its standard definition");
    icon = object_at(spell)->spell_icon;
    click(180,40);
    check_expect(object_at(spell)->spell_icon == (icon+1)%69, "left-click cycles the owned icon forward");
    mem_zero(&in,sizeof(in)); in.on_picture = 1; in.cx = 180; in.cy = 40; in.mouse_pressed = in.mouse_held = 2;
    frame(&in); in.mouse_held = in.mouse_pressed = 0; frame(&in);
    check_expect(object_at(spell)->spell_icon == icon, "right-click cycles the owned icon backward");
    click(220,65);
    check_expect(strstr(possessions_state()->notice,"Light") && strstr(possessions_state()->notice,"1 + 4 per 1") &&
                 !strchr(possessions_state()->notice,'%'), "effect help expands the actual spell parameters in TEXT.RSC");
    screenshot("spell-effect-help"); key(27,27);
    key(0,KEY_NEXT);
    check_expect(possessions_state()->scroll[0] == n-14, "Page Down reaches the end of a long owned-spell list");
    click(147,32);
    check_expect(possessions_state()->scroll[0] == n-15, "the spellbook up arrow moves one row");
    key(0,KEY_PRIOR);
    check_expect(!possessions_state()->scroll[0], "Page Up returns to the beginning");
    screenshot("spellbook-edited");
    click(30,48); /* Select a different row, then move it down. */
    i = possessions_state()->selected;
    incoming = rows[i];
    click(170,175);
    spell_rows(book,rows,SPELLBOOK_MOST);
    check_expect(rows[i+1] == incoming && !possessions_state()->selected && !possessions_state()->scroll[0],
                 "Down swaps neighbouring owned spells and rebuilds the list from the first row like the original");
    click(30,48); incoming = rows[2];
    click(40,175);
    check_expect(!object_at(incoming) && !possessions_state()->prompt && spell_rows(book,rows,SPELLBOOK_MOST) == n-1,
                 "the original Delete button removes the selected spell immediately and rebuilds the list");
    spell_create(book,50); /* Paralysis has a long original help record. */
    i = spell_rows(book,rows,SPELLBOOK_MOST);
    key(0,KEY_NEXT);
    click(30,32+(i-1-possessions_state()->scroll[0])*9);
    click(220,65);
    check_expect(notice_lines(possessions_state()->notice,0,0,0) <= NOTICE_LINES &&
                 strstr(possessions_state()->notice,"unless target is cured") != 0,
                 "the complete original Paralysis description fits the expanded parchment, including its last line");
    key(0,KEY_NEXT);
    check_expect(!possessions_state()->notice_page, "Page Down cannot leave the last message page");
    screenshot("spell-effect-help-long");
    key(0,KEY_PRIOR);
    check_expect(!possessions_state()->notice_page, "Page Up cannot leave the first help page");
    key(27,27);
    possessions_close();

    incoming = item_create(loot,7,0,0);
    item = object_at(incoming);
    check_expect(item_tab(item) == 2, "books belong to Clothing & Misc by the original group table");
    book_header(item->message,title,sizeof(title),author,sizeof(author));
    item_info(incoming,text,sizeof(text));
    check_expect(strstr(text,title) && strstr(text,author) && !strchr(text,'%'), "book Info displays the full title and author from its header");
    possessions_open(VIEW_INVENTORY,loot);
    click(200,4); click(240,110); click(290,60);
    check_expect(possessions_state()->page == VIEW_BOOK && object_at(incoming)->parent == loot,
                 "Use can read a book in the searched container without taking it");
    possessions_close(); possessions_close();
    for (i = 0; i < 32; i++) {
        incoming = item_create(loot,7,0,0);
        item = object_at(incoming);
        for (n = 0; n < book_count() && book_id(n) != item->message; n++) { }
        check_expect(n < book_count() && book_rarity(n) <= 0, "a common book uses its original rarity tier, independent of player level");
        object_delete(incoming);
    }
    check_unfiltered_loot();
    check_capture(&disk);
    check_expect(save_write(4) && save_read(4) && check_matches(&disk) &&
                 !strcmp(object_at(spell)->name,"My Lantern") && object_at(spell)->spell_icon == icon,
                 "owned spell names, icons and merged stacks survive an exact disk round trip");
    child = fork();
    if (child == 0) {
        execl("/proc/self/exe","gfall-test","--gfall-resume-inventory",test_root,(char *)0);
        _exit(127);
    }
    if (child > 0) {
        waitpid(child,&status,0);
        check_expect(WIFEXITED(status) && WEXITSTATUS(status) == 0,
                     "a fresh process restores edited spell instances and merged arrows through the real Load screen");
    } else { check_expect(0,"start an independent inventory-completion resume process"); }
    check_expect(check_restore(&saved), "restore the surrounding playtest after inventory completion checks");
    possessions_reset();
}

static void check_visible_pile_click(void)
{
    const Scene *scene;
    const Usable *pile;
    MotionState saved, aimed;
    float saved_x, saved_y, saved_z;
    int saved_yaw, saved_pitch;
    PlayIn in;
    Basis basis;
    UseHit hit;
    float angle, x, z, floor, dx, dy, dz, length, vx, vy, vz, sx, sy, ow, oz;
    int i, side, picked, ready, mouse;
    scene = &seam_level()->scene;
    saved_x = game_state()->x; saved_y = game_state()->eye_y; saved_z = game_state()->z;
    saved_yaw = game_state()->yaw; saved_pitch = game_state()->pitch;
    move_capture(&saved); ready = hud_weapon_ready(); mouse = options_mouse();
    if (!ready) { hud_toggle_ready(); }
    hud_set_mode(MODE_GRAB); options_set_mouse(0);
    picked = 0;
    for (i = 0; i < scene->nusables && !picked; i++) {
        pile = &scene->usables[i];
        if (pile->kind != USE_OTHER || pile->what < USE_TREASURE || pile->what >= USE_TREASURE+22) { continue; }
        for (side = 0; side < 8 && !picked; side++) {
            angle = side*DF_TAU/8; x = pile->cx+96*df_sin(angle); z = pile->cz+96*df_cos(angle);
            collide_use(scene); collide_gather(x-20,pile->cy-128,z-20,x+20,pile->cy+80,z+20);
            if (!collide_floor(x,z,pile->cy+32,pile->cy-128,&floor)) { continue; }
            move_init(); move_place(x,floor+WALK_EYE,z,0);
            body_step(move_body(),scene,0,0,0);
            move_capture(&aimed);
            dx = pile->cx-aimed.feet[0]; dy = pile->cy-(aimed.feet[1]+WALK_EYE); dz = pile->cz-aimed.feet[2];
            length = df_sqrt(dx*dx+dy*dy+dz*dz);
            if (length > 125 || length < 1) { continue; }
            aimed.yaw = df_iround(df_atan2(dx,dz)*2048/DF_TAU) & 2047;
            aimed.pitch = df_iround(df_atan2(dy,df_sqrt(dx*dx+dz*dz))*2048/DF_TAU);
            if (aimed.pitch < -256 || aimed.pitch > 256) { continue; }
            move_restore(&aimed); move_camera(&g_camera);
            if (!interact_aim_from(scene,g_camera.x,g_camera.y,g_camera.z,dx/length,dy/length,dz/length,&hit) || hit.usable != i) { continue; }
            camera_basis(&g_camera,&basis);
            camera_view(&g_camera,&basis,pile->cx,pile->cy,pile->cz,&vx,&vy,&vz);
            if (!camera_project(vx,vy,vz,&sx,&sy,&ow,&oz)) { continue; }
            mem_zero(&in,sizeof(in));
            in.on_picture = world_pointer(df_iround(sx),df_iround(sy),df_view_w(),df_view_h(),!(options_flags() & 1),&in.cx,&in.cy);
            in.cx -= 6; in.cy -= 6; in.mouse_pressed = in.mouse_held = 1;
            frame(&in);
            check_expect(possessions_state()->page == VIEW_INVENTORY && possessions_state()->remote,
                         "left-clicking the X opens a visible real Hold pile from standing height with a weapon drawn");
            if (possessions_state()->page) { possessions_close(); }
            in.mouse_pressed = in.mouse_held = 0; in.mouse_released = 1; frame(&in);
            picked = 1;
        }
    }
    check_expect(picked,"the real-pile pickup test found a reachable pile from outside its hit box");
    move_restore(&saved); move_camera(&g_camera);
    state_pose(saved_x,saved_y,saved_z,saved_yaw,saved_pitch);
    if (!ready) { hud_toggle_ready(); }
    options_set_mouse(mouse);
}

static void check_possessions(const char *test_root)
{
    static TestSnapshot before, saved;
    static BookInfo book_file;
    const ObjectInfo *item;
    const Usable *treasure;
    df_u32 rows[SPELLBOOK_MOST], spells[SPELLBOOK_MOST], id, book, container, gold, pile;
    PlayIn in;
    Camera camera;
    int i, n, count, old_gold, remaining, slot, status;
    pid_t child;
    char name[80];
    df_u32 seed, main_bytes, temp_bytes, main_after, temp_after;

    check_capture(&before);
    {
        CharacterState archer;
        int bows, arrows;
        archer = before.state.who;
        archer.klass = 13; archer.gifts = archer.arrows = 0;
        kit_give(&archer);
        { int gifts = archer.gifts; kit_give(&archer); check_expect(archer.gifts == gifts && archer.arrows == KIT_ARROWS, "a kit made twice for one character gave its gifts and arrows twice"); }
        *character_state() = archer;
        check_expect(state_begin(), "Archer starting records build from the original class kit");
        count = inventory_rows(game_state()->inventory_id,-1,rows,SPELLBOOK_MOST);
        bows = arrows = 0;
        for (i = 0; i < count; i++) {
            item = object_at(rows[i]);
            if (item->group == 3 && item->index == 17) { bows += item->count; }
            if (item->group == 3 && item->index == 18) { arrows += item->count; }
        }
        check_expect(bows == 1 && arrows == 24 && !game_state()->equipped[19],
                     "Archer receives one long bow and 24 arrows, with weapons initially in the pack");
        check_expect(check_restore(&before), "restore the character after the Archer-kit check");
    }
    check_weapon_hands();
    check_suit_head();
    sound_stop_all();
    mem_zero(&in,sizeof(in)); in.pressed[INVENTORY] = 1;
    frame(&in);
    check_expect(possessions_state()->page == VIEW_INVENTORY, "the inventory action opens the actual controller");
    check_expect(!sound_busy(), "opening inventory does not play the book-opening sound");
    seam_present(); play_draw(); screenshot("inventory");
    check_expect(play_paused() && wants_pointer() && game_state()->mode == GAME_INVENTORY,
                 "inventory pauses simulation and owns the pointer");
    count = inventory_rows(game_state()->inventory_id,-1,rows,SPELLBOOK_MOST);
    check_expect(count >= 3, "starting gifts are actual inventory records");
    check_expect(play_pic(PIC_SCREEN) != 0, "the inventory fits on the card alongside the real HUD");
    mem_stats(&main_bytes,&temp_bytes);
    mem_zero(&in,sizeof(in)); in.dt = 0.1f;
    seed = game_state()->minutes;
    for (i = 0; i < 20; i++) { frame(&in); seam_present(); }
    mem_stats(&main_after,&temp_after);
    check_expect(main_bytes == main_after && temp_bytes == temp_after && seed == game_state()->minutes,
                 "idle inventory frames allocate nothing and advance no game time");
    for (i = 0; i < count; i++) {
        item = object_at(rows[i]);
        check_expect(item->max_condition > 0 && item->inventory_image > 0, "starting items have condition and real pictures");
    }
    click(20,4); /* Weapons tab, then Info. */
    click(240,42); click(190,60);
    check_expect(possessions_state()->notice[0], "Info inspects the clicked item");
    seam_present(); screenshot("item-info"); key(27,27);
    key(27,27);
    check_expect(!possessions_state()->page && !game_state()->depth, "Escape closes inventory and balances the mode stack");

    mem_zero(&in,sizeof(in)); in.pressed[SHEET] = 1;
    sound_stop_all();
    frame(&in); seam_present(); play_draw(); screenshot("character-sheet");
    check_expect(!sound_busy(), "opening the ordinary character sheet is silent");
    check_expect(possessions_state()->page == VIEW_SHEET, "the rebound sheet action opens the real sheet");
    click(50,110); seam_present(); screenshot("primary-skills");
    check_expect(possessions_state()->skill_group == 0, "Primary Skills uses the saved career");
    key(27,27); key(27,27);
    check_expect(!possessions_state()->page, "the skill list closes before its parent sheet");

    container = loot_container(object_at(WORLD_ROOT)->place_key,0xabcdefu,12,20,30,-1);
    id = item_create(game_state()->inventory_id,3,0,1);
    check_expect(id && inventory_equip(id), "a steel dagger can be equipped");
    slot = item_equipped(id);
    check_expect(slot == 19 || slot == 21, "weapons use original hand slots");
    item_name(object_at(id),name,sizeof(name));
    check_expect(!strcmp(name,"Steel Dagger"), "item names include the original material");
    check_expect(inventory_transfer(id,container) && item_equipped(id) < 0 && object_at(id)->parent == container,
                 "dropping an equipped weapon clears its hand and preserves its ID");
    check_expect(inventory_transfer(id,game_state()->inventory_id), "the same item can be taken back");
    check_expect(inventory_equip(id) && item_equipped(id) >= 0, "a recovered weapon can be re-equipped");
    old_gold = character_state()->gold;
    gold = item_create(container,28,0,0); object_edit(gold)->value = 37;
    check_expect(inventory_transfer(gold,game_state()->inventory_id) && character_state()->gold == old_gold+37 && !object_at(gold),
                 "taking coins credits gold once and removes the item");
    id = item_create(container,2,10,0);
    object_edit(id)->weight = inventory_capacity()*4+1;
    check_expect(!inventory_transfer(id,game_state()->inventory_id) && object_at(id)->parent == container,
                 "an overweight transfer leaves ownership intact");
    object_delete(id);

    book = inventory_book();
    if (!book) { book = item_create(game_state()->inventory_id,27,0,0); }
    n = spell_rows(book,spells,SPELLBOOK_MOST);
    if (!n) {
        id = spell_create(book,8);
        check_expect(id && spell_def(8), "the known test spell is an original SPELLS.STD record");
    }
    check_expect(possessions_open(VIEW_INVENTORY,0) && possessions_use(book),
                 "Use on the spellbook item opens its owned spells");
    seam_present(); play_draw(); screenshot("spellbook");
    check_expect(possessions_state()->page == VIEW_SPELLS && game_state()->depth == 2,
                 "the spellbook is a nested screen, not a detached spell array");
    {
        const df_u8 *pixels, *palette;
        pixels = seam_screen(&palette);
        check_expect(possessions_state()->underlay == VIEW_INVENTORY && pixels[5*320+5] != 0,
                     "the spellbook retains the inventory behind its overlay");
    }
    key(27,27);
    check_expect(possessions_state()->page == VIEW_INVENTORY, "closing the spellbook returns to inventory");
    key(27,27);
    check_expect(inventory_transfer(book,container) && !inventory_book(), "the spellbook can be stored with its spells");
    n = spell_rows(book,spells,SPELLBOOK_MOST);
    check_expect(n && object_at(spells[0])->parent == book && !possessions_open(VIEW_SPELLS,0),
                 "a stored spellbook retains its children but cannot be used from the player");
    check_expect(inventory_transfer(book,game_state()->inventory_id), "taking the spellbook restores access");

    id = item_create(game_state()->inventory_id,7,0,0);
    object_edit(id)->message = 3;
    check_expect(possessions_open(VIEW_INVENTORY,0) && possessions_use(id), "Use opens the actual readable book");
    check_expect(reading_state()->pages == 3 && !strcmp(reading_state()->title,"The Wild Elves"), "book header and absolute page offsets decode");
    seam_present(); play_draw(); screenshot("book-page1");
    key(0,KEY_NEXT); seam_present(); screenshot("book-page2");
    check_expect(possessions_state()->book_page == 1 && reading_state()->page_bytes > 0, "Page Down reads another actual page");
    key(27,27);
    check_expect(possessions_state()->page == VIEW_INVENTORY && !reading_state()->file, "book closes its file and returns to the inventory");
    key(27,27);
    for (i = 0; i < book_count(); i++) {
        check_expect(book_open(&book_file,book_id(i)), "an installed book's bounded directory loads");
        for (n = 0; n < book_file.pages; n++) { check_expect(book_read(&book_file,n), "each original book page terminates inside its bounds"); }
        book_close(&book_file);
    }

    treasure = 0;
    check_visible_pile_click();
    for (i = 0; i < seam_level()->scene.nusables; i++) {
        const Usable *u;
        u = &seam_level()->scene.usables[i];
        if (u->kind == USE_OTHER && u->what >= USE_TREASURE && u->what < USE_TREASURE+22) { treasure = u; break; }
    }
    check_expect(treasure != 0, "the actual Hold exposes treasure with use geometry");
    if (treasure) {
        camera_set(&camera,treasure->cx,treasure->cy,treasure->cz,0,0);
        /* A ray from inside the use volume cannot miss this treasure or need a wall exception. */
        check_expect(activate(&seam_level()->scene,&camera,MODE_GRAB,0,0,1,160,100), "the real activation ray reaches the dungeon treasure");
        check_expect(possessions_state()->page == VIEW_INVENTORY && possessions_state()->remote,
                     "activating treasure opens the inventory's right container");
        container = possessions_state()->remote;
        seed = game_state()->random;
        remaining = inventory_rows(container,-1,rows,SPELLBOOK_MOST);
        check_expect(remaining > 0, "the source loot table generates actual dungeon items");
        seam_present(); screenshot("dungeon-loot");
        possessions_close();
        check_expect(loot_container(object_at(WORLD_ROOT)->place_key,treasure->tag,0,0,0,treasure->what-USE_TREASURE-1) == container &&
                     game_state()->random == seed && inventory_rows(container,-1,rows,SPELLBOOK_MOST) == remaining,
                     "reopening a dungeon pile neither rerolls nor duplicates its contents");
    }
    /* Exercise the visible Gold prompt and the actual dropped-pile geometry. */
    old_gold = character_state()->gold;
    possessions_open(VIEW_INVENTORY,0);
    click(240,130); key('5','5'); key(13,13);
    pile = possessions_state()->remote;
    check_expect(pile && character_state()->gold == old_gold-5, "Gold prompt deposits real coins in the ground container");
    key(27,27); seam_creatures(&g_camera);
    n = 0;
    for (i = 0; i < seam_level()->scene.nusables; i++) {
        const Usable *u;
        u = &seam_level()->scene.usables[i];
        n += u->kind == USE_OTHER && u->what == USE_TREASURE && (df_u32)u->tag == object_at(pile)->thing_key;
    }
    check_expect(n == 1, "dropped coins create one visible, usable pile in the real Hold");
    possessions_open(VIEW_INVENTORY,pile); click(200,4); click(290,60);
    check_expect(character_state()->gold == old_gold && !inventory_rows(pile,-1,rows,SPELLBOOK_MOST), "taking the dropped coins restores gold exactly once");
    key(27,27); seam_creatures(&g_camera);
    n = 0;
    for (i = 0; i < seam_level()->scene.nusables; i++) {
        const Usable *u;
        u = &seam_level()->scene.usables[i];
        n += u->kind == USE_OTHER && u->what == USE_TREASURE && (df_u32)u->tag == object_at(pile)->thing_key;
    }
    check_expect(!n, "an emptied dropped pile leaves no phantom use target");
    check_capture(&saved);
    check_expect(save_write(6), "inventory, equipment and owned spell records save");
    state_clear();
    check_expect(save_read(6) && check_matches(&saved), "all item fields, containers and equipment survive disk loading");
    child = fork();
    if (child == 0) {
        execl("/proc/self/exe","gfall-test","--gfall-resume-items",test_root,(char *)0);
        _exit(127);
    }
    if (child > 0) {
        waitpid(child,&status,0);
        check_expect(WIFEXITED(status) && WEXITSTATUS(status) == 0,
                     "a second process resumes the equipped, looted inventory through the real Load menu");
    } else { check_expect(0,"start an independent inventory resume process"); }
    check_expect(check_restore(&before), "restore the surrounding UI test session");
    possessions_reset();
}

static void check_drawn_weapon_pickup(void)
{
    Scene scene;
    Usable treasure;
    PlayIn input;
    df_u32 sword;
    int x, y, bar;
    options_close(); possessions_reset();
    if (game_state()->equipped[19]) { inventory_unequip(game_state()->equipped[19]); }
    if (game_state()->equipped[21]) { inventory_unequip(game_state()->equipped[21]); }
    sword = item_create(game_state()->inventory_id,3,5,1);
    check_expect(inventory_equip(sword),"equip a melee weapon for the pickup regression");
    weapon_reset();
    if (!hud_weapon_ready()) { hud_toggle_ready(); }
    hud_set_mode(MODE_GRAB); options_set_mouse(0);
    move_init(); move_place(0,WALK_EYE,0,0);
    mem_zero(&scene,sizeof(scene)); mem_zero(&treasure,sizeof(treasure));
    treasure.kind = USE_OTHER; treasure.model = treasure.sprite = treasure.mover = -1;
    treasure.nz = 1;
    treasure.cy = WALK_EYE; treasure.cz = 60;
    treasure.hw = treasure.hh = treasure.hd = 16; treasure.reach = 128;
    treasure.what = USE_TREASURE+1; treasure.tag = 0x123abcd;
    scene.usables = &treasure; scene.nusables = 1;
    bar = !(options_flags() & 1);
    world_pointer(df_view_cx(),df_view_cy(),df_view_w(),df_view_h(),bar,&x,&y);
    mem_zero(&input,sizeof(input)); input.on_picture = 1; input.cx = x-6; input.cy = y-6;
    input.mouse_pressed = input.mouse_held = 2; input.held[SWING_BUTTON] = 1;
    play_frame(&input,&g_camera,&scene);
    input.mouse_pressed = input.mouse_held = 0; input.held[SWING_BUTTON] = 0; input.mouse_released = 2;
    play_frame(&input,&g_camera,&scene);
    check_expect(hud_weapon_ready() && possessions_state()->page == VIEW_INVENTORY && possessions_state()->remote,
                 "a stationary right click takes treasure with a melee weapon drawn");
    possessions_close(); weapon_cancel();
}

/* One frame of the world with a key's action pressed: the use key and the Abort key reach play_frame as FALL.EXE's actions do. */
static void press_action(const Scene *scene, int action)
{
    PlayIn input;

    mem_zero(&input,sizeof(input));
    input.pressed[action] = input.held[action] = 1;
    play_frame(&input,&g_camera,scene);
}

/*
 * E at loot (2026-12-02, docs/fixed-bugs.md): FALL.EXE's keys put Activate on Space and Abort on E, and loot opened in Grab mode alone. Now the Abort key with no spell readied uses the centre,
 * a heap opens in every mode (click_loot_container) and a corpse in every mode but Info (click_corpse), and the use key puts the page away again.
 */
static void check_use_key_loot(void)
{
    Scene scene;
    Usable treasure;
    Flat heap;

    options_close(); possessions_reset();
    if (hud_weapon_ready()) { hud_toggle_ready(); }
    weapon_reset(); options_set_mouse(0);
    move_init(); move_place(0,WALK_EYE,0,0);
    mem_zero(&scene,sizeof(scene)); mem_zero(&treasure,sizeof(treasure));
    treasure.kind = USE_OTHER; treasure.model = treasure.mover = -1; treasure.sprite = 0;
    treasure.nz = 1;
    treasure.cy = WALK_EYE; treasure.cz = 60;
    treasure.hw = treasure.hh = treasure.hd = 16; treasure.reach = 128;
    treasure.what = USE_TREASURE+1; treasure.tag = 0x123abce; treasure.label = "Treasure";
    /* A heap's usable is its flat's box (interact.c): the flat stands where the usable does. */
    mem_zero(&heap,sizeof(heap));
    heap.y = WALK_EYE; heap.z = 60; heap.w = heap.h = 32;
    scene.sprites = &heap; scene.nsprites = 1;
    scene.usables = &treasure; scene.nusables = 1;
    magic_state()->ready = 0;
    hud_set_mode(MODE_TALK);
    press_action(&scene,ABORT);
    check_expect(possessions_state()->page == VIEW_INVENTORY && possessions_state()->remote,
                 "E (Abort, no spell readied) at a treasure heap opens the loot page, in Talk mode too");
    press_action(&scene,ABORT);
    check_expect(!possessions_state()->page, "E again puts the loot page away");
    hud_set_mode(MODE_INFO);
    press_action(&scene,ACTIVATE);
    check_expect(possessions_state()->page == VIEW_INVENTORY, "the centre's use key opens a heap in Info mode (click_loot_container: every mode)");
    press_action(&scene,ACTIVATE);
    check_expect(!possessions_state()->page, "the use key puts the loot page away");
    treasure.sprite = -1; treasure.label = "Corpse";
    press_action(&scene,ACTIVATE);
    check_expect(!possessions_state()->page, "a corpse is named, not opened, in Info mode (click_corpse)");
    hud_set_mode(MODE_STEAL);
    press_action(&scene,ABORT);
    check_expect(possessions_state()->page == VIEW_INVENTORY, "E opens a corpse in Steal mode");
    possessions_close();
    hud_set_mode(MODE_GRAB);
    magic_state()->ready = 1;
    press_action(&scene,ABORT);
    check_expect(!magic_state()->ready && !possessions_state()->page, "with a spell readied E aborts it and uses nothing");
    hud_set_mode(MODE_GRAB);
}

/* The arrow stack on one side of the open inventory: its row, 0 on, in that side's list (the pack's weapons tab); -1 when none. */
static int arrow_row(int remote, df_u32 *id)
{
    df_u32 rows[SPELLBOOK_MOST];
    int i, n;

    n = possessions_inventory_rows(remote,0,rows,SPELLBOOK_MOST);
    for (i = 0; i < n && i < SPELLBOOK_MOST; i++) {
        const ObjectInfo *item = object_at(rows[i]);

        if (item && item->group == ITEM_GROUP_WEAPON && item->index == WEAPON_ARROW) { *id = rows[i]; return i; }
    }
    return -1;
}

/* Clicks a side's row of the open inventory, scrolling it into view by the list's own arrows. */
static void click_row(int remote, int row)
{
    int x0 = remote ? 261 : 163, item_x = remote ? 290 : 190;

    while (row - possessions_state()->scroll[remote] > 3) {
        int before = possessions_state()->scroll[remote];

        click(x0+4,190);
        if (possessions_state()->scroll[remote] == before) { break; }
    }
    click(item_x,48+(row-possessions_state()->scroll[remote])*38+10);
}

/* Taking part of a stack (ours, docs/game.md): a stack moved either way asks how many, all by default; the part keeps weight and value per arrow, and joins a stack where one is. */
static void check_stack_part(void)
{
    df_u32 pile, stack, carried;
    int before, pile_weight, pack_weight, row;
    ObjectInfo *made;

    options_close(); possessions_reset();
    pile = ground_pile(0,0,0,-1);
    check_expect(pile != 0, "a ground pile for the stack checks");
    if (!pile) { return; }
    stack = item_create(pile,ITEM_GROUP_WEAPON,WEAPON_ARROW,0);
    made = object_edit(stack);
    check_expect(made != 0, "fifty-two arrows in the pile");
    if (!made) { return; }
    made->count = 52;
    before = arrow_count();
    pile_weight = inventory_weight(pile); pack_weight = inventory_weight(game_state()->inventory_id);
    possessions_open(VIEW_INVENTORY,pile);
    row = arrow_row(1,&carried);
    click_row(1,row);
    check_expect(possessions_state()->prompt == PROMPT_STACK && !strcmp(possessions_state()->input,"52"), "moving a stack asks how many, all of it by default");
    key('2','2'); key('0','0');
    key(0,KEY_UP); key(0,KEY_DOWN); key(0,KEY_DOWN);
    check_expect(!strcmp(possessions_state()->input,"19"), "a digit typed replaces the default; Up and Down step it");
    key(0,KEY_UP); key(13,13);
    check_expect(!possessions_state()->prompt && object_at(stack) && object_at(stack)->count == 32 && object_at(stack)->parent == pile && arrow_count() == before+20,
                 "taking 20 of 52 leaves 32 in the pile and adds 20 to the pack's arrows");
    check_expect(inventory_weight(pile) == pile_weight - 20*made->weight &&
                 inventory_weight(game_state()->inventory_id) == pack_weight + 20*made->weight,
                 "the part's weight leaves the pile and joins the pack, arrow for arrow");
    row = arrow_row(0,&carried);
    check_expect(row >= 0, "the pack lists its arrow stack");
    click(240,87); /* Remove, the third of the column's buttons (y 80..94) */
    check_expect(possessions_state()->action == ITEM_REMOVE, "the Remove button is chosen");
    click_row(0,row);
    check_expect(possessions_state()->prompt == PROMPT_STACK, "removing a stack asks how many");
    key('5','5'); key(13,13);
    check_expect(object_at(stack) && object_at(stack)->count == 37 && arrow_count() == before+15 && inventory_rows(pile,-1,0,0) == 1,
                 "five put back join the pile's stack: one stack of 37");
    click_row(1,arrow_row(1,&carried));
    key(27,27);
    check_expect(!possessions_state()->prompt && object_at(stack)->count == 37 && possessions_state()->page == VIEW_INVENTORY, "Escape moves none and keeps the page");
    possessions_close();
}

/* A frame of the mouse wheel: notches as PlayIn.wheel (above 0 rolled away from the player), the pointer at classic x, y. */
static void wheel(int notches, int x, int y)
{
    PlayIn input;

    mem_zero(&input, sizeof(input));
    input.cx = x; input.cy = y; input.on_picture = 1;
    input.wheel = notches;
    frame(&input);
}

static int g_wheel_picked, g_wheel_answered, g_wheel_bought;
static void wheel_pick(int row) { g_wheel_picked = row; }
static void wheel_answer(int yes) { g_wheel_answered = yes; }
static void wheel_buy(int id) { g_wheel_bought = id; }

/* The test's lists: WHEEL_ROWS rows in the popup, WHEEL_ITEMS long bows on each side of the inventory, the spellbook held to WHEEL_SPELLS spells or more, and WHEEL_LINES lines
 * of a notice and of a question, each longer than its page. */
#define WHEEL_ROWS 20
#define WHEEL_ITEMS 7
#define WHEEL_SPELLS (SPELL_ROWS + 4)
#define WHEEL_LINES 40

/*
 * The mouse wheel in the lists (ours: docs/game-additions.md, The wheel in lists): the helper, the list popup every service's list shares, the inventory's two columns by the
 * pointer, the spellbook, and a long notice and a long question, which it pages and never closes or answers.
 */
static void check_wheel_lists(void)
{
    static char names[LIST_MOST][LIST_NAME];
    static char words[NOTICE_MAX];
    int offered[WHEEL_SPELLS];
    df_u32 pile, book, made[WHEEL_ITEMS * 2 + WHEEL_SPELLS], rows[SPELLBOOK_MOST];
    int i, n, top, other, pack, made_count, selected, at;
    unsigned revision;

    /* The helper: above 0 toward the top, held to 0..count-shown, 1 only when it moved. */
    top = 5;
    check_expect(ui_wheel_top(&top, -2, UI_WHEEL_ROWS, WHEEL_ROWS, LIST_SHOWN) && top == 7, "the wheel rolled toward the player shows the rows below");
    check_expect(ui_wheel_top(&top, 3, UI_WHEEL_ROWS, WHEEL_ROWS, LIST_SHOWN) && top == 4, "the wheel rolled away shows the rows above");
    check_expect(ui_wheel_top(&top, -WHEEL_ROWS, UI_WHEEL_ROWS, WHEEL_ROWS, LIST_SHOWN) && top == WHEEL_ROWS - LIST_SHOWN, "the wheel stops at the list's last rows");
    check_expect(!ui_wheel_top(&top, -1, UI_WHEEL_ROWS, WHEEL_ROWS, LIST_SHOWN) && top == WHEEL_ROWS - LIST_SHOWN, "a notch past the end moves nothing and says so");
    check_expect(ui_wheel_top(&top, 1, INGREDIENT_COLS, WHEEL_ROWS, LIST_SHOWN) && top == WHEEL_ROWS - LIST_SHOWN - INGREDIENT_COLS, "a notch moves the step it is given");
    check_expect(ui_wheel_top(&top, WHEEL_ROWS, UI_WHEEL_ROWS, WHEEL_ROWS, LIST_SHOWN) && top == 0, "the wheel stops at the first row");
    top = 0;
    check_expect(!ui_wheel_top(&top, -1, UI_WHEEL_ROWS, LIST_SHOWN - 1, LIST_SHOWN) && top == 0, "a list that fits does not scroll");
    top = 2;
    check_expect(!ui_wheel_top(&top, 0, UI_WHEEL_ROWS, WHEEL_ROWS, LIST_SHOWN) && top == 2, "no notch, no move");

    /* The list popup (a tavern's food and drink, a guild's training, the identify lists, a library's shelf, ...): a row a notch, nothing picked. */
    options_close(); possessions_reset();
    for (i = 0; i < WHEEL_ROWS; i++) { snprintf(names[i], LIST_NAME, "Row %d", i); }
    g_wheel_picked = -2;
    check_expect(possessions_list((const char (*)[LIST_NAME])names, WHEEL_ROWS, wheel_pick), "a list popup of twenty rows opens over the world");
    revision = possessions_state()->revision;
    wheel(-1, POPUP_X + 10, POPUP_Y + 4);
    check_expect(possessions_state()->list_top == 1 && possessions_state()->revision != revision, "a notch toward the player scrolls the popup a row and repaints it");
    wheel(-3, POPUP_X + 10, POPUP_Y + 4);
    check_expect(possessions_state()->list_top == 4, "three notches scroll it three rows");
    wheel(-WHEEL_ROWS, POPUP_X + 10, POPUP_Y + 4);
    check_expect(possessions_state()->list_top == WHEEL_ROWS - LIST_SHOWN, "the popup stops at its last rows");
    wheel(2, POPUP_X + 10, POPUP_Y + 4);
    check_expect(possessions_state()->list_top == WHEEL_ROWS - LIST_SHOWN - 2, "notches away scroll it back up");
    check_expect(possessions_state()->prompt == PROMPT_LIST && g_wheel_picked == -2, "the wheel over the rows picks none");
    possessions_close();

    /* The inventory: the pointer picks the column; the other side's (a pile) from INVENTORY_OTHER_X, the pack's over its column and anywhere else. */
    pile = ground_pile(0,0,0,-1);
    check_expect(pile != 0, "a ground pile for the wheel checks");
    if (!pile) { return; }
    made_count = 0;
    for (i = 0; i < WHEEL_ITEMS; i++) {
        made[made_count++] = item_create(pile,ITEM_GROUP_WEAPON,WEAPON_LONG_BOW,0);
        made[made_count++] = item_create(game_state()->inventory_id,ITEM_GROUP_WEAPON,WEAPON_LONG_BOW,0);
    }
    possessions_open(VIEW_INVENTORY,pile);
    other = possessions_inventory_rows(1,0,0,0);
    pack = possessions_inventory_rows(0,0,0,0);
    check_expect(other >= WHEEL_ITEMS && pack >= WHEEL_ITEMS, "both columns have more rows than show");
    wheel(-2, INVENTORY_OTHER_X + 20, 100);
    check_expect(possessions_state()->scroll[1] == 2 && possessions_state()->scroll[0] == 0, "the wheel over the pile's column scrolls the pile's list alone");
    wheel(-1, INVENTORY_PACK_X0 + 20, 100);
    check_expect(possessions_state()->scroll[0] == 1 && possessions_state()->scroll[1] == 2, "the wheel over the pack's column scrolls the pack's list alone");
    wheel(-1, INVENTORY_PACK_X0 - 60, 100);
    check_expect(possessions_state()->scroll[0] == 2 && possessions_state()->scroll[1] == 2, "the wheel over the paper doll scrolls the pack's list");
    wheel(-other, INVENTORY_OTHER_X + 20, 100);
    check_expect(possessions_state()->scroll[1] == other - INVENTORY_ROWS, "the pile's list stops at its last four rows");
    wheel(other, INVENTORY_OTHER_X + 20, 100);
    check_expect(possessions_state()->scroll[1] == 0, "and at its first");
    check_expect(!possessions_state()->prompt && possessions_inventory_rows(1,0,0,0) == other && possessions_inventory_rows(0,0,0,0) == pack, "the wheel picks and moves nothing");
    possessions_close();

    /* The spellbook: a row a notch, and the spell selected stays selected. */
    book = inventory_book();
    if (!book) { book = made[made_count++] = item_create(game_state()->inventory_id,ITEM_GROUP_MISC,MISC_SPELLBOOK,0); }
    for (i = 1; spell_rows(book,rows,SPELLBOOK_MOST) < WHEEL_SPELLS && made_count < (int)(sizeof(made) / sizeof(made[0])); i++) { made[made_count++] = spell_create(book,i); }
    check_expect(possessions_open(VIEW_SPELLS,0), "the spellbook opens for the wheel");
    n = spell_rows(possessions_state()->book,rows,SPELLBOOK_MOST);
    check_expect(n > SPELL_ROWS, "the spellbook has more spells than show");
    selected = possessions_state()->selected;
    wheel(-1, 90, 80);
    check_expect(possessions_state()->scroll[0] == 1 && possessions_state()->selected == selected, "a notch scrolls the spellbook a row and keeps the selected spell");
    wheel(-n, 90, 80);
    check_expect(possessions_state()->scroll[0] == n - SPELL_ROWS, "the spellbook stops at its last rows");
    wheel(n, 90, 80);
    check_expect(possessions_state()->scroll[0] == 0 && possessions_state()->selected == selected, "and at its first, the spell selected the same");
    possessions_close();
    for (i = made_count - 1; i >= 0; i--) { if (made[i] && object_at(made[i])) { object_delete(made[i]); } }

    /* The spell shop: the wheel scrolls and keeps the spell selected; Up and Down move it and bring it back into sight however far the wheel took the view. */
    for (i = 0; i < WHEEL_SPELLS; i++) { offered[i] = i + 1; }
    g_wheel_bought = -1;
    check_expect(possessions_spellshop(offered, WHEEL_SPELLS, wheel_buy), "a spell shop longer than its list opens");
    wheel(-WHEEL_SPELLS, 90, 80);
    check_expect(possessions_state()->scroll[0] == WHEEL_SPELLS - SPELL_ROWS && possessions_state()->selected == 0, "the wheel takes the shop's list to its end and the first spell stays selected, out of sight");
    key(0,KEY_DOWN);
    check_expect(possessions_state()->selected == 1 && possessions_state()->scroll[0] == 1, "Down selects the second spell and brings the view back up to it, its top row");
    key(0,KEY_UP);
    check_expect(possessions_state()->selected == 0 && possessions_state()->scroll[0] == 0, "Up selects the first again and nudges the view a row with it");
    for (i = 1; i < SPELL_ROWS; i++) { key(0,KEY_DOWN); }
    check_expect(possessions_state()->selected == SPELL_ROWS - 1 && possessions_state()->scroll[0] == 0, "Down to the last row shown keeps the view");
    key(0,KEY_DOWN);
    check_expect(possessions_state()->selected == SPELL_ROWS && possessions_state()->scroll[0] == 1, "one more nudges the view a row, as FALL.EXE's list did");
    wheel(WHEEL_SPELLS, 90, 80);
    key(0,KEY_UP);
    check_expect(possessions_state()->selected == SPELL_ROWS - 1 && possessions_state()->scroll[0] == 0, "Up after the wheel took the view to the top selects the row above, in sight with the view unmoved");
    wheel(-WHEEL_SPELLS, 90, 80);
    for (i = 0; i < WHEEL_SPELLS; i++) { key(0,KEY_DOWN); }
    check_expect(possessions_state()->selected == WHEEL_SPELLS - 1 && possessions_state()->scroll[0] == WHEEL_SPELLS - SPELL_ROWS, "Down stops at the last spell, in sight");
    wheel(WHEEL_SPELLS, 90, 80);
    key(0,KEY_DOWN);
    check_expect(possessions_state()->selected == WHEEL_SPELLS - 1 && possessions_state()->scroll[0] == WHEEL_SPELLS - SPELL_ROWS, "Down on the last spell, scrolled out of sight, still brings the view back to it");
    check_expect(g_wheel_bought == -1, "neither the wheel nor the keys bought a spell");
    possessions_close();

    /* A notice longer than its page: the wheel turns the pages both ways and never takes it away; a long question the same, never answered. */
    at = 0;
    for (i = 0; i < WHEEL_LINES; i++) { at += snprintf(words + at, sizeof(words) - (size_t)at, "Line %d\n", i); }
    check_expect(possessions_message(words, 0) && possessions_state()->notice[0], "a long notice is shown");
    n = (notice_lines(possessions_state()->notice,0,0,0) + NOTICE_LINES - 1) / NOTICE_LINES;
    check_expect(n > 1, "the notice has more than one page");
    wheel(-1, 160, 100);
    check_expect(possessions_state()->notice_page == 1, "a notch turns the notice's page");
    wheel(-n, 160, 100);
    check_expect(possessions_state()->notice_page == n - 1 && possessions_state()->notice[0], "past its last page the notice stays up");
    wheel(n, 160, 100);
    check_expect(possessions_state()->notice_page == 0 && possessions_state()->notice[0], "notches away turn it back to the first page");
    key(27,27);
    possessions_close();
    g_wheel_answered = -2;
    check_expect(possessions_ask(words, wheel_answer) && possessions_parchment_ask(), "a long question is asked");
    wheel(-1, 160, 100);
    check_expect(possessions_state()->offer_page == 1 && possessions_parchment_ask() && g_wheel_answered == -2, "a notch turns the question's page and answers nothing");
    wheel(-WHEEL_LINES, 160, 100);
    check_expect(possessions_parchment_ask() && g_wheel_answered == -2, "past its last page the question still waits");
    key(27,27);
    check_expect(g_wheel_answered == 0, "Escape still answers no");
    possessions_close();
}

/*
 * One screen a frame (play.c, modal_up): Escape and the inventory's key in one slow frame open the options alone, and closing them leaves the world's mode with nothing under it. Both
 * used to open, each with its own mode pushed.
 */
static void check_one_screen_a_frame(void)
{
    PlayIn input;

    options_close(); possessions_reset(); weapon_cancel();
    state_mode_settle();
    mem_zero(&input, sizeof(input));
    input.ch = 27; input.pressed[INVENTORY] = 1; input.pressed[SHEET] = 1;
    frame(&input);
    check_expect(options_up() && !possessions_state()->page && game_state()->depth == 1, "Escape and a page's key in one frame opened two screens");
    options_close();
    check_expect(!options_up() && game_state()->mode == GAME_WORLD && !game_state()->depth, "the options closed and a mode was left on");
    possessions_reset();
}

static void check_dungeon_teleport(void)
{
    Scene scene;
    Mover portal[2];
    Usable trigger[2];
    Instance model[2];
    Bound bounds[2];
    MotionState before, motion;
    PlayIn input;
    float x, y, z, yaw;
    int i;

    move_capture(&before);
    options_close(); possessions_reset(); weapon_cancel();
    move_init(); move_place(0,WALK_EYE,0,256);
    move_capture(&motion);
    motion.crouched = 1; motion.eye = WALK_EYE/2;
    motion.pitch = 64; motion.vx = 100; motion.vy = -200;
    move_restore(&motion);
    mem_zero(&scene,sizeof(scene)); mem_zero(portal,sizeof(portal));
    mem_zero(trigger,sizeof(trigger)); mem_zero(model,sizeof(model)); mem_zero(bounds,sizeof(bounds));
    scene.movers = portal; scene.nmovers = 2; scene.usables = trigger; scene.nusables = 2;
    scene.models = model; scene.nmodels = 2; scene.bounds = bounds;
    /* Earlier engine tests can leave a consumed arrival guard. Settle it in
     * an empty scene before entering this fixture's first touch volume. */
    interact_take_use(); interact_teleport(&x,&y,&z,&yaw);
    scene.nusables = 0;
    interact_frame(&scene,&g_camera,0,0);
    scene.nusables = 2;
    for (i = 0; i < 2; i++) {
        trigger[i].kind = USE_MOVER; trigger[i].model = trigger[i].mover = i;
        trigger[i].sprite = -1; trigger[i].touch = 1;
        portal[i].teleport = 1; portal[i].next = -1;
        bounds[i].ex = bounds[i].ez = 20; bounds[i].ey = 20;
    }
    bounds[0].cy = 20;
    bounds[1].cx = portal[0].to_x = 300;
    bounds[1].cy = 260; portal[0].to_y = 240+WALK_EYE;
    bounds[1].cz = portal[0].to_z = 400;
    portal[0].to_yaw = DF_TAU/2; portal[1].to_y = WALK_EYE;
    /* The game's body, rather than a stray viewer camera, touches the pad. */
    camera_set(&g_camera,900,900,900,0,0);
    interact_frame(&scene,&g_camera,0,0);
    mem_zero(&input,sizeof(input)); input.on_picture = 1; input.cx = 160; input.cy = 80;
    play_frame(&input,&g_camera,&scene);
    play_frame(&input,&g_camera,&scene);
    check_expect(move_body()->feet[0] == 300 && move_body()->feet[1] == 240 &&
                 move_body()->feet[2] == 400 && move_crouched(),
                 "a touch teleporter moves GFALL's own crouched body to the target floor");
    move_capture(&motion);
    check_expect(motion.yaw == 256 && motion.pitch == 64 && !motion.vx && !motion.vy &&
                 !motion.have_safe && motion.top == 240,
                 "teleport retains original view angles and restarts collision/fall tracking at arrival");
    check_expect(g_camera.x == 300 && g_camera.y == 240+WALK_EYE/2 && g_camera.z == 400 &&
                 game_state()->x == 300 && game_state()->eye_y == g_camera.y,
                 "camera and save pose follow the teleported body immediately");
    interact_frame(&scene,&g_camera,0,0);
    interact_frame(&scene,&g_camera,0,0);
    check_expect(!interact_teleport(&x,&y,&z,&yaw),"a paired arrival pad cannot immediately teleport the player back");
    move_restore(&before); move_camera(&g_camera);
    state_pose(g_camera.x,g_camera.y,g_camera.z,before.yaw,before.pitch);
}

static void check_rest(void)
{
    PlayIn in;
    df_u32 minutes;
    int i, health, fatigue, magicka;
    check_capture(&g_saved);
    dungeon_open(0,0,0,0);
    move_body()->grounded = 1;
    character_state()->max_health = 100; character_state()->health = 50;
    character_state()->attribute[ATTR_END] = 50; character_state()->skill[0] = 40;
    character_state()->fatigue = 0; character_state()->max_magicka = 80; character_state()->magicka = 0;
    minutes = game_state()->minutes;
    click(249,185);
    check_expect(rest_state()->open && play_paused() && wants_pointer(),"the HUD campfire opens Rest and pauses dungeon combat");
    screenshot("rest-choice"); click(110,74); key('2','2'); key(13,13);
    check_expect(rest_state()->stage == REST_RUNNING && rest_state()->hours == 2,"timed rest accepts two hours");
    screenshot("rest-running");
    mem_zero(&in,sizeof(in)); in.dt = 0.1f;
    for (i = 0; i < 12 && rest_state()->open; i++) { frame(&in); }
    check_expect(!rest_state()->open && game_state()->minutes == minutes+120 && character_state()->health > 50 &&
                 character_state()->fatigue > 0 && character_state()->magicka == 20,"two hours of rest advance time and recover original hourly vitals");
    move_body()->grounded = 1; in.dt = 0; in.pressed[REST] = 1; frame(&in);
    check_expect(rest_state()->open,"the bound Rest key opens the same controller");
    click(205,74); key('3','3'); key(13,13);
    health = character_state()->health; fatigue = character_state()->fatigue; magicka = character_state()->magicka;
    minutes = game_state()->minutes; mem_zero(&in,sizeof(in)); in.dt = 0.1f;
    for (i = 0; i < 60 && rest_state()->open; i++) { frame(&in); }
    check_expect(!rest_state()->open && game_state()->minutes == minutes+180 && character_state()->health == health &&
                 character_state()->fatigue == fatigue && character_state()->magicka == magicka,"three hours of loitering pass time without healing");
    move_body()->grounded = 1; mem_zero(&in,sizeof(in)); in.pressed[REST] = 1; frame(&in);
    click(160,74); screenshot("rest-healing");
    mem_zero(&in,sizeof(in)); in.dt = 0.1f;
    for (i = 0; i < 100 && rest_state()->open; i++) { frame(&in); }
    check_expect(!rest_state()->open && character_state()->health == 100 && character_state()->magicka == 80,
                 "rest until healed stops when all recoverable vitals are full");
    move_body()->grounded = 1; rest_open(&seam_level()->scene,&g_camera); key(27,27);
    check_expect(!rest_state()->open && !play_paused(),"Escape cancels Rest and returns to the dungeon");
    check_expect(check_restore(&g_saved),"restore the surrounding session after the Rest test");
}

static void check_spatial_sound(void)
{
    SoundSpot near, far;
    int volume, on;
    volume = sound_volume(); on = sound_on();
    sound_set_on(1); sound_set_volume(100); sound_stop_all(); sound_listen(0,0,0,0);
    sound_at(10000,0,0,128); sound_update();
    check_expect(sound_voice_at(0,&near),"a creature's voice is positional");
    sound_stop_all(); sound_at(10000,0,0,640); sound_update();
    check_expect(sound_voice_at(0,&far) && far.gain < near.gain*0.5f && far.gain > 0,
                 "the real DAGGER.SND creature clip loses volume with distance");
    sound_stop_all(); sound_at(10000,0,0,2048);
    check_expect(sound_busy() == 0,"an out-of-range creature cannot be heard");
    sound_set_volume(volume); sound_set_on(on);
}

/* The death test's frames, the most key presses that skip the funeral, and the sounds the death plays. */
#define DEATH_TEST_STEP 0.05f
#define DEATH_TEST_SKIPS 8
#define DEATH_TEST_SOUNDS 16
static int g_death_sound[DEATH_TEST_SOUNDS], g_death_sounds;
static void death_sound(int id) { if (g_death_sounds < DEATH_TEST_SOUNDS) { g_death_sound[g_death_sounds++] = id; } }

static void check_death(void)
{
    PlayIn input;
    int health, w, h, i;
    char path[64];
    options_close(); possessions_reset();
    health = character_state()->health;
    character_state()->health = 0;
    /*
     * The death as it plays (death.h): the stagger and the fall are forced, the world shown and running, no pointer; down, the view lies a quarter turn over with the eye near
     * the floor, and the body's fall was heard; a key held back by the grace does nothing, one after it fades to black; the funeral, skipped; then the choice.
     */
    {
        float eye = move_body()->eye_now, t;
        int heard = 0, skips;

        g_death_sounds = 0;
        set_sound(death_sound);
        mem_zero(&input,sizeof(input)); input.dt = DEATH_TEST_STEP;
        /* (The pointer follows the player's mouse setting here, as anywhere in the world: no check of it.) */
        check_expect(frame(&input) == FRAME_WORLD && death_phase() == DEATH_STAGGER && !play_dead() && !play_paused(), "death: the stagger does not begin in the running world");
        for (t = 0.0f; death_phase() == DEATH_STAGGER && t < DEATH_STAGGER_SECONDS * 2.0f; t += DEATH_TEST_STEP) { frame(&input); }
        check_expect(death_phase() == DEATH_FALL && !g_death_sounds, "death: the stagger does not give way to the fall, or the body fell too soon");
        for (t = 0.0f; death_phase() == DEATH_FALL && t < DEATH_FALL_SECONDS * 2.0f; t += DEATH_TEST_STEP) { frame(&input); }
        for (heard = 0; heard < g_death_sounds; heard++) { if (g_death_sound[heard] == DEATH_BODY_FALL) { break; } }
        check_expect(death_phase() == DEATH_DOWN && heard < g_death_sounds, "death: the fall does not end down with the body's fall heard");
        check_expect(check_near(move_roll() > 0.0f ? move_roll() : -move_roll(), DEATH_ROLL_DOWN, 0.01f) && check_near(death_eye_drop(eye), eye - DEATH_EYE_FLOOR, 0.5f),
                     "death: down, the view is not a quarter turn over with the eye near the floor");
        input.ch = ' ';
        frame(&input);
        check_expect(death_phase() == DEATH_DOWN, "death: a key within the grace went on");
        input.ch = 0;
        for (t = 0.0f; t < DEATH_DOWN_GRACE; t += DEATH_TEST_STEP) { frame(&input); }
        check_expect(death_phase() == DEATH_DOWN && death_fade() == 0.0f, "death: lying there went on by itself");
        input.ch = ' '; frame(&input); input.ch = 0;
        check_expect(death_phase() == DEATH_FADE, "death: a key once down does not fade to black");
        {
            float most = 0.0f;

            for (t = 0.0f; death_phase() == DEATH_FADE && t < DEATH_FADE_SECONDS * 2.0f; t += DEATH_TEST_STEP) { frame(&input); if (death_fade() > most) { most = death_fade(); } }
            check_expect(most > 0.9f && death_fade() == 0.0f, "death: the fade does not reach black, or is still held as the funeral begins");
        }
        /* The funeral movie: skipped as a player would. */
        for (skips = 0; !play_dead() && skips < DEATH_TEST_SKIPS; skips++) { key(27,27); }
        set_sound(gfall_play_sound);
    }
    check_expect(play_dead() && !options_up() && wants_pointer(),
                 "death offers recovery choices without forcing a load");
    check_expect(!save_write(6) && strstr(save_error(),"dead"),"the save API refuses a dead character");
    options_open_files(1);
    check_expect(!options_up(),"the save menu refuses a dead character");
    screenshot("death");
    for (i = 1; i <= 6; i++) {
        snprintf(path,sizeof(path),"gfall\\saves\\S%04d.SAV",i); fs_delete(path);
    }
    key('l','L');
    check_expect(options_panel() == PANEL_FILES,"death can open the load screen");
    for (i = 0; i < 6; i++) { check_expect(!files_info(i)->status,"the death recovery test has no saved games"); }
    key(27,27);
    check_expect(!options_up() && play_dead(),"cancelled loading returns to death choices");
    check_expect(key('n','N') == FRAME_TITLE && chargen_mode() == UI_TITLE && !play_dead(),
                 "a player without saves can return to title and create a new character");
    seam_close_hold(); seam_title(); screenshot("title-after-death");
    check_expect(play_pic(PIC_TITLE) && play_pic(PIC_MAP) && play_pic(PIC_BACK) &&
                 play_pic(PIC_BUTTONS) && play_pic(PIC_YES) && play_pic(PIC_NO) &&
                 play_pic(PIC_MALE) && play_pic(PIC_FEMALE),
                 "death restores all title and creation pictures within the card budget");
    character_state()->health = health;
    w = 200; h = 100; size_fit(&w,&h,100,100);
    check_expect(w == 100 && h == 50,"inventory icons preserve their original aspect ratio");
    w = 50; h = 300; size_fit(&w,&h,100,100);
    check_expect(w == 16 && h == 100,"inventory icon fitting uses classic's fixed point rounding");
    w = 50; h = 60; size_fit(&w,&h,100,100);
    check_expect(w == 50 && h == 60,"inventory icons are never enlarged beyond their native art");
}

/* The notification feed, as the original's HUD messages: 16 slots, a message in the first free one for MSG_LIFE, rows that do not close up, a seventeenth dropped, a repeat renewing rather than stacking. */
static int tenth_width(const char *text) { return (int)strlen(text) * 10; }
static void check_feed(void)
{
    char lines[8][96];
    int alpha, i;

    msg_clear();
    msg_set("one"); msg_set("two");
    check_expect(strcmp(msg_entry(0,0),"one") == 0 && strcmp(msg_entry(1,&alpha),"two") == 0 && alpha == 255 && !msg_entry(2,0),
                 "the feed puts each message in the first free slot");
    msg_set("two");
    check_expect(msg_entry(1,0) && !msg_entry(2,0),"a line equal to the newest renews it, it is not stacked");
    msg_tick(MSG_LIFE*0.6f); msg_set("three");
    msg_tick(MSG_LIFE*0.6f);
    check_expect(!msg_entry(0,0) && !msg_entry(1,0) && msg_entry(2,0) && strcmp(msg_entry(2,0),"three") == 0,
                 "a message goes when its life is over and the rows below do not close up");
    msg_set("four");
    check_expect(msg_entry(0,0) && strcmp(msg_entry(0,0),"four") == 0, "a free slot above is taken first");
    msg_clear();
    for (i = 0; i < MSG_SLOTS+3; i++) { char line[8]; line[0] = (char)('a'+i); line[1] = 0; msg_set(line); }
    check_expect(msg_entry(MSG_SLOTS-1,0) && strcmp(msg_entry(MSG_SLOTS-1,0),"p") == 0 && strcmp(message_line(),"p") == 0, "a message past the last slot was not dropped");
    msg_clear(); msg_set("fade");
    msg_tick(MSG_LIFE-MSG_FADE/2);
    check_expect(msg_entry(0,&alpha) && alpha > 100 && alpha < 160,"a message fades over the end of its life");
    msg_tick(MSG_LIFE);
    check_expect(!msg_entry(0,0) && message_line()[0] == 0,"every message is gone after its life");
    possessions_set_measure(tenth_width);
    i = notice_lines("A line of words that is too long for one row of the parchment box.",0,lines,8);
    check_expect(i >= 2 && strlen(lines[0]) <= 25 && strlen(lines[1]) <= 25,"a notice is fitted to the parchment's pixel width");
    possessions_set_measure(0);
}

/*
 * The soak (GFALL_MONKEY=frames in the environment, GFALL_MONKEY_SEED=n for another stream, GFALL_MONKEY_FLAGS=n for the preferences' flags, GFALL_MONKEY_PLACE=name with
 * GFALL_MONKEY_TOWN for another town than Daggerfall; not part of a plain run): random keys, clicks, the wheel and screens opened for that many frames in the Hold, and after each one the
 * rule the frame relies on: with no screen up the mode is the world's with nothing under it, and a page that is up has a mode pushed for it. A screen left with a mode and no page
 * stops the game's clock (state_mode_settle). The options and the maps are closed as soon as they open (their Load and travel hand the frame to the app), and the dead are raised.
 */
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/travel/maps.h"
/* The soak's own stream (a linear congruential one, Numerical Recipes' constants), so it draws nothing from the game's. */
#define MONKEY_SEED 0x2545f491u
#define MONKEY_MUL 1664525u
#define MONKEY_ADD 1013904223u
/* A frame of the soak, in seconds; how often it tries to leave whatever is up, and in how many frames it must; the faults it stops at. */
#define MONKEY_DT 0.05f
#define MONKEY_LEAVE_EVERY 400
void seam_prime(const Camera *camera);
void seam_world_step(Camera *camera, float seconds);
int check_world_change(void);
/* The journeys the soak made (after_frame). */
static int g_soak_journeys;
#define MONKEY_LEAVE_FRAMES 60
/* Rounds of the attributes the soak goes through to spend a level's points (an attribute at its most takes none). */
#define MONKEY_SPEND_ROUNDS 8
#define MONKEY_FAULTS_MOST 5
/* The classic screen the pointer is drawn on, and the kinds of the service panel. */
#define MONKEY_SCREEN_W 320
#define MONKEY_SCREEN_H 200
#define MONKEY_SERVICES (SERVICE_COVEN - SERVICE_REPAIR + 1)
/* The wheel rolled one frame in MONKEY_WHEEL_ODDS, up to MONKEY_WHEEL_MOST notches either way (every list scrolls by it since 2026-12-04, docs/game-additions.md 81). */
#define MONKEY_WHEEL_ODDS 4
#define MONKEY_WHEEL_MOST 3
static df_u32 g_monkey = MONKEY_SEED;
static int monkey_draw(int n) { g_monkey = g_monkey * MONKEY_MUL + MONKEY_ADD; return (int)((g_monkey >> 8) % (df_u32)n); }
static void monkey_answer(int yes) { (void)yes; }
static void monkey_number(int amount) { (void)amount; }
static void monkey_pick(int row) { (void)row; }
static void monkey_choose(int option) { (void)option; }

/*
 * What main.c does with a frame's answer, for the soak and the save probes (2026-12-02): a journey asked for is made (the next place opened, the player landed), and the world
 * steps when the game is not paused. Neither was done: the first door or journey the keys took left the request standing, every frame after it returned at once (play_frame asks
 * again before it looks at a page or the world), and the rest of the run tested nothing; the creatures and the street never moved at all. 0 when the journey could not be made.
 */
static int after_frame(int asked)
{
    if (asked == FRAME_TRAVEL) {
        if (!check_world_change()) { return 0; }
        move_camera(&g_camera); seam_prime(&g_camera);
        g_soak_journeys++;
    }
    if (!play_paused()) { seam_world_step(&g_camera, MONKEY_DT); seam_creatures(&g_camera); }
    return 1;
}

static void monkey(int frames)
{
    static const int chars[] = { 27, 27, 13, ' ', 'y', 'n', '1', '5', 'a', 8 };
    static const int keys[] = { KEY_UP, KEY_DOWN, KEY_PRIOR, KEY_NEXT, KEY_LEFT, KEY_RIGHT };
    static const char names[3][LIST_NAME] = { "One", "Two", "Three" };
    PlayIn in;
    int f, bad = 0, seen_world = 0, seen_page = 0, seen_rest = 0, invalid_seen = 0;

    options_close(); possessions_reset(); weapon_cancel(); state_mode_settle();
    for (f = 0; f < frames && bad < MONKEY_FAULTS_MOST; f++) {
        const Possessions *view = possessions_state();
        int modal;

        mem_zero(&in, sizeof(in));
        in.dt = MONKEY_DT;
        in.cx = monkey_draw(MONKEY_SCREEN_W); in.cy = monkey_draw(MONKEY_SCREEN_H); in.on_picture = 1;
        if (monkey_draw(3) == 0) { in.mouse_held = in.mouse_pressed = 1 + monkey_draw(2); }
        if (monkey_draw(3) == 0) { in.ch = chars[monkey_draw((int)(sizeof(chars) / sizeof(chars[0])))]; }
        if (monkey_draw(6) == 0) { in.key = keys[monkey_draw((int)(sizeof(keys) / sizeof(keys[0])))]; }
        if (monkey_draw(3) == 0) { in.pressed[monkey_draw(ACTS)] = 1; }
        if (monkey_draw(8) == 0) { in.pressed[monkey_draw(ACTS)] = 1; }
        if (monkey_draw(4) == 0) { in.held[monkey_draw(ACTS)] = 1; }
        if (monkey_draw(MONKEY_WHEEL_ODDS) == 0) { in.wheel = monkey_draw(2 * MONKEY_WHEEL_MOST + 1) - MONKEY_WHEEL_MOST; }
        /* The screens the Hold has no door to, opened as their callers open them. */
        if (!view->page && monkey_draw(12) == 0) {
            switch (monkey_draw(10)) {
            case 0: law_note(CRIME_ATTEMPTED_BREAKING + monkey_draw(CRIME_VAGRANCY)); possessions_surrender(); break;
            case 1: law_note(CRIME_ATTEMPTED_BREAKING + monkey_draw(CRIME_VAGRANCY)); possessions_arrested(); break;
            case 2: possessions_bank(game_state()->region); break;
            case 3: possessions_potion(); break;
            case 4: possessions_message("A message of the soak.", 0); break;
            case 5: possessions_ask("A question of the soak?", monkey_answer); break;
            case 6: possessions_number("How many?", monkey_number); break;
            case 7: possessions_list(names, 3, monkey_pick); break;
            case 8: possessions_service(SERVICE_REPAIR + monkey_draw(MONKEY_SERVICES)); break;
            default: possessions_transport((1u << TRANSPORT_ON_FOOT) | (1u << TRANSPORT_RIDE_HORSE) | (1u << TRANSPORT_RIDE_CART), monkey_choose); break;
            }
        }
        if (!after_frame(frame(&in))) { printf("soak: frame %d: the journey the keys asked for could not be made\n", f); bad++; break; }
        if (options_up()) { options_close(); }
        if (maps_up()) { maps_close(); }
        if (character_state()->health <= 0) { character_state()->health = character_state()->max_health; death_reset(); }
        view = possessions_state();
        modal = options_up() || maps_up() || view->page || rest_state()->open;
        seen_world += chargen_mode() == UI_WORLD && !modal; seen_page += view->page != 0; seen_rest += rest_state()->open != 0;
        if ((!modal && (game_state()->mode != GAME_WORLD || game_state()->depth)) || (view->page && !game_state()->depth)) {
            printf("soak: frame %d, page %d prompt %d rest %d: mode %d with %d under it\n", f, view->page, view->prompt, rest_state()->open, game_state()->mode, game_state()->depth);
            bad++;
            state_mode_settle();
        }
        /* Whatever the keys did, the state is one a save takes: an invalid one is a game that cannot be saved. */
        if (!modal && !invalid_seen && state_invalid(game_state(), state_objects())) {
            printf("soak: frame %d: the state cannot be saved: %s\n", f, state_invalid(game_state(), state_objects()));
            bad++; invalid_seen = 1;
        }
        /* Every so often: Escape and Enter get out of whatever is up, the sheet's unspent points aside. */
        if (f % MONKEY_LEAVE_EVERY == MONKEY_LEAVE_EVERY - 1) {
            int k;

            /* A level gained opens the sheet, which is not left with points unspent (the original's rule): they are spent as a player spends them, a point an attribute in turn. The
             * keys only level since the world steps under them (2026-12-02): the creatures come, the player strikes. */
            if (possessions_state()->page == VIEW_SHEET && progress_state()->active) {
                for (k = 0; progress_state()->points > 0 && k < ATTRS * MONKEY_SPEND_ROUNDS; k++) { progress_adjust(k % ATTRS, 1); }
            }
            for (k = 0; k < MONKEY_LEAVE_FRAMES && (possessions_state()->page || rest_state()->open); k++) {
                mem_zero(&in, sizeof(in)); in.dt = MONKEY_DT; in.ch = (k & 1) ? 13 : 27;
                frame(&in);
                if (options_up()) { options_close(); }
            }
            if (possessions_state()->page || rest_state()->open) {
                printf("soak: frame %d, Escape and Enter do not leave page %d (prompt %d, court stage %d, notice %d, rest %d)\n", f, possessions_state()->page,
                       possessions_state()->prompt, possessions_state()->court_stage, possessions_state()->notice[0] != 0, rest_state()->open);
                bad++;
                possessions_reset(); state_mode_settle();
            }
        }
    }
    printf("soak: %d frames, %d faults; in the world %d, a page up %d, resting %d; %d journeys made\n", f, bad, seen_world, seen_page, seen_rest, g_soak_journeys);
    check_expect(!bad, "the soak left a screen's mode on, or a page that cannot be left");
}

/*
 * The saves' probes (GFALL_LOADS in the environment; not part of a plain run, and nothing runs after them), found useful on 2026-12-02:
 *   GFALL_LOADS=same   a save is loaded and LOADS_FRAMES frames of a fixed script are played, twice: once at once, once after LOADS_DIRT_FRAMES frames of the soak's random keys (with
 *                      GFALL_LOADS_TROUBLE set, after a murder and its guards in Daggerfall too). A load is a session's start: the two games must be the same byte for byte, state,
 *                      objects and the world's rows. GFALL_LOADS_TOWN=hour makes the save in Daggerfall at that hour instead of in the Hold.
 *   GFALL_LOADS=mid    the script played through, against the script saved and loaded half way: what a save and a load in the middle of play change is printed.
 *   GFALL_LOADS=fuzz   GFALL_LOADS_ROUNDS damaged copies of a save, each with its length and checksum made right again so the reader goes on to judge it: a refused one must leave the
 *                      game being played as it was, and a taken one must open its place and play. Run it under -fsanitize=address,undefined.
 * The load is play.c's Load and then main.c's enter_place, in their order.
 */
#include <stddef.h>
#include "engine/scene/keep.h"
#include "engine/core/log.h"
#include "engine/ui/cmd.h"
#include "game/dagger/play/cheats.h"
int seam_open_place(int restoring, int changing, float *x, float *y, float *z);
int seam_land(Camera *camera, int restoring, int changing);
int seam_capture_world(void);
/* The probes' own slots (the suite's are 1..9), the script's length, the random play before the second load, and the damaged saves of a plain fuzz. */
#define LOADS_SLOT 11
#define LOADS_SLOT_MID 12
#define LOADS_SLOT_BAD 13
#define LOADS_FRAMES 400
#define LOADS_DIRT_FRAMES 3000
#define LOADS_ROUNDS 300
/* The fixed script: an action pressed every LOADS_ACT_EVERY frames in turn, a swing every LOADS_SWING_EVERY, the use key every LOADS_USE_EVERY; of every LOADS_LEG frames the first
 * LOADS_WALK are walked forward and the next LOADS_TURN turned. */
#define LOADS_ACT_EVERY 40
#define LOADS_SWING_EVERY 7
#define LOADS_USE_EVERY 60
#define LOADS_LEG 100
#define LOADS_WALK 70
#define LOADS_TURN 10
/* A save's header (save.c): the length of what follows at LOADS_HEAD_SIZE, its FNV-1a sum at LOADS_HEAD_SUM, LOADS_HEAD bytes in all. */
#define LOADS_HEAD 24
#define LOADS_HEAD_SIZE 12
#define LOADS_HEAD_SUM 16
#define LOADS_FNV_BASIS 2166136261u
#define LOADS_FNV_PRIME 16777619u
typedef struct LoadShot { GameState state; int span, keeps; df_u32 objects, rows; } LoadShot;

static df_u32 loads_hash(df_u32 h, const void *p, df_u32 n) { const df_u8 *b = p; while (n-- > 0) { h = (h ^ *b++) * LOADS_FNV_PRIME; } return h; }

static int loads_save(int slot)
{
    /* The script's walk may have got the player killed: the dead are raised, since they cannot be saved. */
    if (character_state()->health <= 0) { character_state()->health = character_state()->max_health; death_reset(); }
    options_close(); possessions_reset(); weapon_cancel(); state_mode_settle();
    move_camera(&g_camera); state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
    if (seam_capture_world() && save_write(slot)) { return 1; }
    printf("loads: the save failed: %s\n", save_error());
    return 0;
}

static int loads_load(int slot)
{
    float x, y, z;

    if (!save_read(slot)) { return 0; }
    config_apply(); options_close(); chargen_resume(); msg_clear();
    hud_set_mode(game_state()->hud_mode);
    if (hud_weapon_ready() != game_state()->weapon_ready) { hud_toggle_ready(); }
    if (!(seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0))) { printf("loads: the saved place did not open\n"); return 0; }
    seam_creatures(&g_camera); seam_prime(&g_camera);
    return 1;
}

static void loads_play(int from, int to)
{
    PlayIn in;
    int f;

    for (f = from; f < to; f++) {
        mem_zero(&in, sizeof(in)); in.dt = MONKEY_DT;
        if (f % LOADS_ACT_EVERY == LOADS_ACT_EVERY / 2) { in.pressed[f / LOADS_ACT_EVERY % ACTS] = 1; }
        if (f % LOADS_SWING_EVERY == 0) { in.pressed[SWING_BUTTON] = in.held[SWING_BUTTON] = 1; }
        if (f % LOADS_USE_EVERY == 0) { in.pressed[ACTIVATE] = 1; }
        if (f % LOADS_LEG < LOADS_WALK) { in.held[FORWARD] = 1; }
        else if (f % LOADS_LEG < LOADS_WALK + LOADS_TURN) { in.held[TURN_LEFT] = 1; }
        if (!after_frame(frame(&in))) { printf("loads: frame %d: the journey the script asked for could not be made\n", f); return; }
        /* Whatever the script opened is closed: the world is what is compared. */
        if (possessions_state()->page) { mem_zero(&in, sizeof(in)); in.dt = MONKEY_DT; in.ch = 27; frame(&in); }
        if (options_up()) { options_close(); }
        if (maps_up()) { maps_close(); }
        if (rest_state()->open) { rest_close(); }
    }
}

static void loads_shot(LoadShot *shot)
{
    int i;

    shot->state = *game_state(); shot->span = object_span(); shot->keeps = keep_count();
    shot->objects = shot->rows = LOADS_FNV_BASIS;
    for (i = 0; i < object_span(); i++) { shot->objects = loads_hash(shot->objects, object_row(i), sizeof(ObjectInfo)); }
    for (i = 0; i < keep_count(); i++) { shot->rows = loads_hash(shot->rows, keep_at(i), sizeof(Keep)); }
}

/* The members of the state that differ between two shots, by name; how many bytes differ. */
static int loads_compare(const LoadShot *a, const LoadShot *b)
{
    static const struct { const char *name; size_t at; } member[] = {
#define M(f) { #f, offsetof(GameState, f) }
        M(version), M(who), M(career), M(base_attribute), M(skill_uses), M(equipped), M(random), M(next_low), M(minutes), M(world_seed), M(place), M(places), M(sweep_epoch), M(tick_fraction),
        M(ticks), M(frame_fraction), M(settings_flags), M(mouse_mode), M(mode), M(depth), M(mode_stack), M(region), M(location), M(environment), M(x), M(eye_y), M(z), M(yaw), M(pitch),
        M(move_id), M(eye_id), M(entity_id), M(inventory_id), M(motion_valid), M(motion), M(world_count), M(hud_mode), M(weapon_ready), M(cursor_active), M(save_label), M(preview_valid),
        M(preview), M(event_serial), M(last_event), M(stealth_minute), M(progress), M(survival), M(encounters), M(magic), M(world_state), M(standing), M(bank), M(lodging), M(entry), M(law),
        M(guilds), M(politics), M(events), M(curse), M(custom_spell), M(enchant), M(last_kill), M(quest_len), M(weather)
#undef M
    };
    const df_u8 *pa = (const df_u8 *)&a->state, *pb = (const df_u8 *)&b->state;
    size_t i;
    int k, last = -1, differ = 0;

    printf("loads: objects %d and %d %s, world rows %d and %d %s\n", a->span, b->span, a->objects == b->objects ? "the same" : "DIFFERENT", a->keeps, b->keeps, a->rows == b->rows ? "the same" : "DIFFERENT");
    for (i = 0; i < sizeof(GameState); i++) {
        if (pa[i] == pb[i]) { continue; }
        differ++;
        for (k = (int)(sizeof(member) / sizeof(member[0])) - 1; k > 0 && member[k].at > i; k--) { }
        if (k != last) { printf("loads: the state's %s differs (first at its byte %d: %d and %d)\n", member[k].name, (int)(i - member[k].at), pa[i], pb[i]); }
        last = k;
    }
    return differ + (a->objects != b->objects) + (a->rows != b->rows);
}

static void loads_put(df_u8 *d, df_u32 v) { d[0] = (df_u8)v; d[1] = (df_u8)(v >> 8); d[2] = (df_u8)(v >> 16); d[3] = (df_u8)(v >> 24); }

/* GFALL_LOADS=fuzz. 1 when no refused save changed the game being played. */
static int loads_fuzz(int rounds)
{
    static LoadShot before, after;
    static const df_u32 edge[] = { 0xffffffffu, 0x7fffffffu, 0x80000000u, 0x10000u, 0xffffu, 256u, 1000000u, 0u, 1u, 0xfffffffeu };
    enum { EDGES = (int)(sizeof(edge) / sizeof(edge[0])), FUZZ_KINDS = 7, FUZZ_HEAD_SPAN = 600, FUZZ_SMALL = 70000, FUZZ_PLAY = 3 };
    char good_path[64], bad_path[64];
    FsFile *f;
    df_u8 *good, *bad;
    df_u32 n, m, at;
    int it, k, refused = 0, taken = 0, changed = 0, opened = 0;

    if (!loads_load(LOADS_SLOT)) { return 0; }
    loads_play(0, LOADS_FRAMES / 2);
    if (!loads_save(LOADS_SLOT_MID)) { return 0; }
    snprintf(good_path, sizeof(good_path), SAVE_DIR "\\S%04d.SAV", LOADS_SLOT_MID); snprintf(bad_path, sizeof(bad_path), SAVE_DIR "\\S%04d.SAV", LOADS_SLOT_BAD);
    f = fs_open_beside(good_path);
    if (!f) { printf("loads: the save cannot be opened\n"); return 0; }
    n = fs_size(f); good = malloc(n); bad = malloc(n);
    if (!good || !bad || n <= LOADS_HEAD + FUZZ_HEAD_SPAN || !fs_read_at(f, 0, good, n)) { fs_close(f); printf("loads: the save cannot be read\n"); return 0; }
    fs_close(f);
    printf("loads: a save of %u bytes, %d objects, %d world rows\n", n, object_span(), keep_count());
    for (it = 0; it < rounds; it++) {
        memcpy(bad, good, n); m = n;
        switch (monkey_draw(FUZZ_KINDS)) {
        case 0: bad[LOADS_HEAD + monkey_draw((int)n - LOADS_HEAD)] = (df_u8)monkey_draw(256); break;
        case 1: at = LOADS_HEAD + (df_u32)monkey_draw((int)(n - LOADS_HEAD - 4) / 4) * 4; loads_put(bad + at, edge[monkey_draw(EDGES)]); break;
        case 2: m = LOADS_HEAD + (df_u32)monkey_draw((int)n - LOADS_HEAD); break;
        case 3: bad[LOADS_HEAD + monkey_draw((int)n - LOADS_HEAD)] ^= (df_u8)(1 << monkey_draw(8)); break;
        case 4: for (k = 2 + monkey_draw(6); k > 0; k--) { bad[LOADS_HEAD + monkey_draw((int)n - LOADS_HEAD)] = (df_u8)monkey_draw(256); } break;
        case 5: at = LOADS_HEAD + (df_u32)monkey_draw(FUZZ_HEAD_SPAN); loads_put(bad + at, edge[monkey_draw(EDGES)]); break;
        default: at = LOADS_HEAD + (df_u32)monkey_draw((int)n - LOADS_HEAD - 4); loads_put(bad + at, (df_u32)monkey_draw(FUZZ_SMALL)); break;
        }
        loads_put(bad + LOADS_HEAD_SIZE, m - LOADS_HEAD); loads_put(bad + LOADS_HEAD_SUM, loads_hash(LOADS_FNV_BASIS, bad + LOADS_HEAD, m - LOADS_HEAD));
        if (!(fs_create(bad_path) && fs_append(bad, m) && fs_finish())) { printf("loads: the damaged save cannot be written\n"); break; }
        loads_shot(&before);
        if (!save_read(LOADS_SLOT_BAD)) {
            refused++;
            loads_shot(&after);
            if (memcmp(&before.state, &after.state, sizeof(GameState)) || before.objects != after.objects || before.rows != after.rows || state_invalid(game_state(), state_objects())) {
                if (!changed++) { printf("loads: round %d: a refused save changed the game being played (%s)\n", it, state_invalid(game_state(), state_objects()) ? state_invalid(game_state(), state_objects()) : "it is still one a save takes"); }
            }
        } else {
            float x, y, z;

            taken++;
            config_apply(); options_close(); chargen_resume(); msg_clear();
            if (seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0)) { seam_creatures(&g_camera); seam_prime(&g_camera); opened++; loads_play(0, FUZZ_PLAY); }
            if (!loads_load(LOADS_SLOT_MID)) { printf("loads: the good save no longer loads: %s\n", save_error()); break; }
        }
    }
    printf("loads: %d damaged saves: %d refused, %d taken (%d opened their place), %d refusals changed the game being played\n", it, refused, taken, opened, changed);
    free(good); free(bad);
    return it == rounds && changed == 0 && opened == taken;
}

/* 1 when the probe named found nothing wrong. */
static int loads_probe(const char *which)
{
    static LoadShot a, b;
    int k;

    if (getenv("GFALL_LOADS_TOWN")) {
        cmd_run("goto Daggerfall"); check_world_change();
        state_pass_minutes((df_u32)((atoi(getenv("GFALL_LOADS_TOWN")) * 60 + MINUTES_PER_DAY - (int)(game_state()->minutes % MINUTES_PER_DAY)) % MINUTES_PER_DAY));
    } else {
        /* The Hold restored is open but nobody stands in it yet: without this the script walked off into the void under the origin (found 2026-12-02; the probes had played there). */
        if (!seam_land(&g_camera, 0, 0)) { printf("loads: the Hold could not be landed in\n"); return 0; }
        seam_creatures(&g_camera); seam_prime(&g_camera);
    }
    if (!loads_save(LOADS_SLOT)) { return 0; }
    if (!strcmp(which, "fuzz")) { return loads_fuzz(getenv("GFALL_LOADS_ROUNDS") ? atoi(getenv("GFALL_LOADS_ROUNDS")) : LOADS_ROUNDS); }
    /* Played through against saved half way: nobody dies in either run (the cheat's protection), since a death in one would be the whole difference. */
    if (!strcmp(which, "mid")) { god_set(1); }
    if (!loads_load(LOADS_SLOT)) { printf("loads: the save did not load: %s\n", save_error()); return 0; }
    loads_play(0, LOADS_FRAMES); loads_shot(&a);
    if (!strcmp(which, "mid")) {
        if (!loads_load(LOADS_SLOT)) { return 0; }
        loads_play(0, LOADS_FRAMES / 2);
        if (!loads_save(LOADS_SLOT_MID) || !loads_load(LOADS_SLOT_MID)) { return 0; }
        loads_play(LOADS_FRAMES / 2, LOADS_FRAMES); loads_shot(&b);
        /* A report, not a verdict: creatures out of the pictures' reach are not live at once after a load, so the dice differ. */
        printf("loads: played through, and saved and loaded half way: %d differences\n", loads_compare(&a, &b));
        god_set(0);
        return 1;
    }
    if (getenv("GFALL_LOADS_TROUBLE")) { cmd_run("goto Daggerfall"); check_world_change(); law_note(CRIME_MURDER); guards_summon(1); }
    monkey(LOADS_DIRT_FRAMES);
    for (k = 0; k < MONKEY_LEAVE_FRAMES && possessions_state()->page; k++) { key((k & 1) ? 13 : 27, 0); if (options_up()) { options_close(); } }
    /* Left as the keys left it but for the screens the player could not load from under: a page, and a click still held (play.c's own Load lets both go). */
    possessions_reset(); state_mode_settle();
    /* One frame with no key: a click still held is let go, and a journey the keys asked for last is made (after_frame), as the game's own loop would have made it before any load. */
    { PlayIn none; mem_zero(&none, sizeof(none)); none.dt = MONKEY_DT; after_frame(frame(&none)); after_frame(frame(&none)); }
    if (!loads_load(LOADS_SLOT)) { printf("loads: the save did not load again: %s\n", save_error()); return 0; }
    loads_play(0, LOADS_FRAMES); loads_shot(&b);
    k = loads_compare(&a, &b);
    printf("loads: the same save loaded clean and after other play: %s\n", k ? "the two games differ" : "the same game");
    return k == 0;
}

void check_ui(const char *root)
{
    Config preferences;
    char resolved[4096], save_path[64];
    int slot;
    const char *test_root = "build/gfall-ui-data/ARENA2";

    check_feed();
    preferences = *game_config();
    check_capture(&g_before);
    move_camera(&g_camera);
    fs_set_root("build/ARENA2");
    check_expect(fs_make_dirs("gfall-ui-data"), "create an isolated UI test directory");
    check_expect(realpath(root, resolved) != 0, "resolve the read-only game data");
    unlink("build/gfall-ui-data/ARENA2");
    check_expect(symlink(resolved, test_root) == 0, "link game data without copying it into saves");
    fs_set_root(test_root);
    check_sound_ids();
    check_key_bank();
    check_preferences();
    check_options_and_controls();
    check_pointer_shapes();
    check_save_load(root, test_root);
    check_bow_aim();
    check_possessions(test_root);
    check_inventory_completion(test_root);
    check_drawn_weapon_pickup();
    check_use_key_loot();
    check_stack_part();
    check_wheel_lists();
    check_one_screen_a_frame();
    check_dungeon_teleport();
    check_spatial_sound();
    check_rest();
    check_death();
    fs_delete("gfall\\settings.cfg");
    for (slot = 1; slot <= 6; slot++) {
        snprintf(save_path, sizeof(save_path), "gfall\\saves\\S%04d.SAV", slot);
        fs_delete(save_path);
    }
    fs_remove_dir("gfall\\saves");
    fs_remove_dir("gfall");
    fs_set_root("build/ARENA2");
    unlink(test_root);
    fs_remove_dir("gfall-ui-data");
    fs_set_root(root);
    check_restore(&g_before);
    config_set(&preferences);
    chargen_resume(); state_restore_world();
    {
        float x, y, z;
        check_expect(seam_open_hold(&x,&y,&z),"restore the Hold after testing the complete death/title flow");
    }
    /* The soak, in the Hold restored, and nothing after it: it leaves the game wherever its keys took it. */
    if (getenv("GFALL_LOADS")) {
        int ok;

        move_camera(&g_camera);
        ok = loads_probe(getenv("GFALL_LOADS"));
        fflush(0);
        _exit(ok ? 0 : 1);
    }
    if (getenv("GFALL_MONKEY")) {
        /* Where the keys play: the Hold, the player stood in it (it is open here, with nobody in it: the soak used to walk off into the void under the origin), or with
         * GFALL_MONKEY_TOWN=hour Daggerfall's streets at that hour. */
        if (getenv("GFALL_MONKEY_TOWN")) {
            /* GFALL_MONKEY_PLACE=name: another map location than Daggerfall, as the console's goto names it. */
            char line[96];

            log_format(line, sizeof(line), "goto %s", getenv("GFALL_MONKEY_PLACE") ? getenv("GFALL_MONKEY_PLACE") : "Daggerfall");
            cmd_run(line); check_world_change();
            state_pass_minutes((df_u32)((atoi(getenv("GFALL_MONKEY_TOWN")) * 60 + MINUTES_PER_DAY - (int)(game_state()->minutes % MINUTES_PER_DAY)) % MINUTES_PER_DAY));
        } else if (seam_land(&g_camera, 0, 0)) { seam_creatures(&g_camera); seam_prime(&g_camera); }
        move_camera(&g_camera);
        /* GFALL_MONKEY_SEED=n: another stream of keys than the soak's own (MONKEY_SEED), for many soaks side by side. */
        if (getenv("GFALL_MONKEY_SEED")) { g_monkey = (df_u32)atol(getenv("GFALL_MONKEY_SEED")); }
        /* GFALL_MONKEY_FLAGS=n: the preferences' flags set for the soak (config.h; CONFIG_FLAG_NO_ADDITIONS plays FALL.EXE's rules alone). */
        if (getenv("GFALL_MONKEY_FLAGS")) { Config flagged = *game_config(); flagged.flags |= atoi(getenv("GFALL_MONKEY_FLAGS")); config_set(&flagged); }
        printf("soak: starts in region %d, location %d\n", world_where()->where.region, world_where()->where.index);
        monkey(atoi(getenv("GFALL_MONKEY")));
        fflush(0);
        _exit(check_failed() ? 1 : 0);
    }
}
