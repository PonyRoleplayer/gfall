#include "game/dagger/formats/sndfile.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/moonsky.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/play.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/cheats.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/people/bank.h"
#include "game/dagger/play/people/guild.h"
#include "game/dagger/play/ui/movie.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/play/travel/actions.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/tables/itemdefs.h"

#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/character/chargen.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/input/steps.h"
#include "game/dagger/play/noises.h"
#include "game/dagger/formats/textrsc.h"
#include "game/dagger/play/character/death.h"
#include "engine/core/mem.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/input/controls.h"
#include "game/dagger/play/save/files.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/ui/screen.h"
#include "game/dagger/tables/tables.h"

#include "engine/core/df.h"
#include "engine/ui/pic.h"

static int g_pic[PIC_COUNT];
static int g_comp_pic[32];
static int g_comp_w;
static int g_comp_h;
static int g_comp_n;
static int g_preview_pic[6];
static void (*g_sound)(int id);
static void (*g_sound_at)(int id, float x, float y, float z, float volume);
static int (*g_words)(int id, char *dst, int cap);
static int (*g_word_variants)(int id, int variant, char *dst, int cap);
static int g_words_id;
static int g_words_variant;
static char g_words_buf[2048];
static int g_cursor_active;
static int g_world;
static int g_mouse_prev;
static int g_wait_buttons;
static int g_attack_motion, g_attack_click;
static int g_px;
static int g_py;
static int g_pointer_x, g_pointer_y, g_on_picture;
static int (*g_capture)(void);

void set_sound_at(void (*fn)(int, float, float, float, float)) { g_sound_at = fn; }
void sound_at(int id, float x, float y, float z) { sound_at_volume(id, x, y, z, SOUND_VOLUME_FULL); }
void sound_at_volume(int id, float x, float y, float z, float volume)
{
    if (g_sound_at) { g_sound_at(id,x,y,z,volume); }
    else { play_sound(id); }
}
/* The choice screen after a death (death.h: DEATH_CHOICE); while the death plays the world is shown and runs. */
int play_dead(void) { return g_world && character_state()->health <= 0 && death_phase() == DEATH_CHOICE; }

void play_sound(int id)
{
    if (id > 0 && g_sound) {
        g_sound(id);
    }
}

/* An infection's dream (rest_close). */
static void dream_movie(int number) { movie_play(number); }

void gfall_play_startup(void)
{
    int i;

    for (i = 0; i < PIC_COUNT; i++) {
        g_pic[i] = 0;
    }
    g_comp_w = 0;
    g_comp_h = 0;
    g_comp_n = 0;
    for (i = 0; i < 32; i++) {
        g_comp_pic[i] = 0;
    }
    g_sound = 0;
    g_sound_at = 0;
    cheats_startup();
    travel_commands();
    g_capture = 0;
    g_words = 0;
    g_word_variants = 0;
    g_words_id = 0;
    g_words_buf[0] = 0;
    g_cursor_active = 0;
    g_world = 0;
    g_mouse_prev = 0;
    g_wait_buttons = 0;
    g_attack_motion = g_attack_click = 0;
    possessions_reset();
    rest_reset();
    hud_reset();
    options_reset();
    msg_clear();
    chargen_begin();
    move_init();
    weapon_reset(); combat_reset();
    /* At start only the publisher's logo plays (intro_play_logo, main, func_00010010.c 97). The cinematic is the new game's, after the character is made (chargen.c, movie_play_story); a loaded game and a restart after a death play none. A key or a click skips each one. */
    if (!(game_config()->flags & CONFIG_FLAG_SKIP_OPENING)) {
        movie_play(MOVIE_LOGO);
    }
    rest_set_dream(dream_movie);
}

void gfall_play_shutdown(void)
{
    possessions_reset();
}

void set_save_capture(int (*fn)(void))
{
    g_capture = fn;
}

int pointer_region(void)
{
    int bar;
    bar = !(options_flags() & 1);
    if (play_paused() || options_mouse() || !g_on_picture || (bar && g_pointer_y >= 154)) { return -1; }
    return mouse_region(g_pointer_x, g_pointer_y, 320, bar ? 154 : 200, 0, 0);
}

static void (*g_transport)(void);
void play_set_transport(void (*go)(void)) { g_transport = go; }
static void (*g_identify)(int chance);
void play_set_identify(void (*open)(int chance)) { g_identify = open; }

void set_sound(void (*fn)(int id))
{
    g_sound = fn;
}

void set_words(int (*fn)(int id, char *dst, int cap))
{
    g_words = fn;
    g_words_id = 0;
    g_words_buf[0] = 0;
}

void set_word_variants(int (*fn)(int id, int variant, char *dst, int cap))
{
    g_word_variants = fn; g_words_id = 0;
}

const char *words_variant(int id, int variant)
{
    if (id <= 0) {
        return "";
    }
    if (id == g_words_id && variant == g_words_variant) {
        return g_words_buf;
    }
    g_words_id = id;
    g_words_variant = variant;
    g_words_buf[0] = 0;
    if ((g_word_variants ? g_word_variants(id,variant,g_words_buf,sizeof(g_words_buf)) :
         g_words ? g_words(id,g_words_buf,sizeof(g_words_buf)) : -1) < 0) {
        g_words_buf[0] = 0;
    }
    return g_words_buf;
}

const char *words_state(int id)
{
    return words_variant(id,0);
}

/* draw_private: the engine's df_draw. */
int draw_private(df_u32 *state, int least, int most)
{
    return df_draw(state, least, most);
}

static df_u32 g_words_draw = 1u;

const char *words_any(int id)
{
    int n = textrsc_variants(id);

    return words_variant(id, draw_private(&g_words_draw, 0, n > 1 ? n - 1 : 0));
}

void pic_set(int slot, int id)
{
    if (slot >= 0 && slot < PIC_COUNT) {
        g_pic[slot] = id;
    }
}

int play_pic(int slot)
{
    if (slot < 0 || slot >= PIC_COUNT) {
        return 0;
    }
    return g_pic[slot];
}

void preview_pic_set(int slot, int pic)
{
    if (slot >= 0 && slot < 6) { g_preview_pic[slot] = pic; }
}

static void files_draw_previews(void)
{
    int i;
    if (options_panel() != PANEL_FILES || files_editing() || files_error()[0]) { return; }
    for (i = 0; i < 6; i++) {
        if (g_preview_pic[i]) { blit(g_preview_pic[i], i < 3 ? 40 : 200, (i % 3) * 65 + 4, 80, 50); }
    }
}

void compass_set(int frame, int pic, int w, int h)
{
    if (frame < 0 || frame >= 32) {
        return;
    }
    g_comp_pic[frame] = pic;
    g_comp_w = w;
    g_comp_h = h;
    if (frame + 1 > g_comp_n) {
        g_comp_n = frame + 1;
    }
}

/* 1 while a screen that takes the frame is up: the map, the options, a page or the rest. */
static int modal_up(void)
{
    return maps_up() || options_up() || possessions_state()->page || rest_state()->open;
}

int play_paused(void)
{
    return movie_active() || !g_world || maps_up() || options_up() || possessions_state()->page || rest_state()->open ||
        play_dead() || chargen_mode() != UI_WORLD;
}

int cursor_free(void) { return g_cursor_active; }

int wants_pointer(void)
{
    if (play_paused() && chargen_mode() != UI_WORLD) {
        return 1;
    }
    if (maps_up() || options_up() || possessions_state()->page || rest_state()->open || play_dead()) {
        return 1;
    }
    if (options_mouse() == 0) {
        return 1;
    }
    return g_cursor_active;
}

void point_at(int x, int y)
{
    g_px = x;
    g_py = y;
}

static int (*g_status_intro)(char *dst, int cap);
void set_status_intro(int (*fn)(char *dst, int cap)) { g_status_intro = fn; }
int status_intro(char *dst, int cap) { return g_status_intro ? g_status_intro(dst,cap) : 0; }

const char *status_line(void)
{
    if (chargen_mode() != UI_WORLD) {
        return chargen_caption();
    }
    return possessions_state()->page ? "" : message_line();
}

static void mode_line(int step)
{
    char line[MESSAGE_LEN];

    hud_cycle(step, line, MESSAGE_LEN);
    msg_set(line);
}

static void ready_weapon(void)
{
    const ObjectInfo *item;
    weapon_cancel();
    if (hud_weapon_ready()) {
        item = object_at(game_state()->equipped[weapon_hand() ? EQUIP_LEFT_HAND : EQUIP_RIGHT_HAND]);
        if (item && item->group == ITEM_GROUP_WEAPON) { play_sound(weapon_sound(item->index)); }
    }
}

/* The parchment's line count, so a click hits the buttons the picture drew. */
static void sync_lines(void)
{
    int mode;
    int id;
    const char *text;

    mode = chargen_mode();
    id = 0;
    if (mode == UI_RACE || mode == UI_CLASS_YES) {
        id = chargen_text_id();
    } else if (mode == UI_GENDER) {
        id = 2200;
    }
    if (id <= 0) {
        return;
    }
    text = words_state(id);
    if (text && text[0]) {
        chargen_set_lines(chargen_count_lines(text));
    }
}

static void screen_keys(const PlayIn *in)
{
    int was;
    int race;

    sync_lines();
    was = chargen_mode();
    if (in->ch) {
        chargen_key(in->ch);
    }
    if ((in->mouse_pressed & 1) && in->on_picture) {
        chargen_click(in->cx, in->cy, in->pixel);
    }
    chargen_scroll_frame(in->cx, in->cy, in->mouse_held, in->mouse_pressed, in->dt);
    if (in->wheel) { chargen_wheel(in->wheel); }
    sync_lines();
    /* title_menu plays pick + 208 as the confirm opens. pick is race + 1. */
    if (was == UI_MAP && chargen_mode() == UI_RACE) {
        race = character_state()->race;
        if (race >= 0 && race < 8) {
            play_sound(SND_RACE_VOICE + race);
        }
    }
    if (was == UI_CLASS_LIST && chargen_mode() == UI_CLASS_YES) { play_sound(SND_CLASS_CONFIRM); }
}

/* Position within one ninth's row or column; the last cell has spare pixels. */
static int cell_offset(int position, int cell_size)
{
    int offset;

    if (position < cell_size) {
        offset = position;
    } else if (position < cell_size * 2) {
        offset = position - cell_size;
    } else {
        offset = position - cell_size * 2;
    }
    if (offset < 0) {
        return 0;
    }
    return offset > cell_size ? cell_size : offset;
}

static void cursor_weights(MoveIn *move, int x, int y, int bar)
{
    int cell_width, cell_height;
    int offset_x, offset_y;

    cell_width = 320 / 3;
    cell_height = (bar ? 154 : 200) / 3;
    offset_x = cell_offset(x, cell_width);
    offset_y = cell_offset(y, cell_height);
    move->weight_left = (cell_width - offset_x) * 256 / cell_width;
    move->weight_right = offset_x * 256 / cell_width;
    move->weight_up = (cell_height - offset_y) * 256 / cell_height;
    move->weight_down = offset_y * 256 / cell_height;
}

static int modal_frame(const PlayIn *input)
{
    int result, sound, quit;

    if (options_panel() == PANEL_CONTROLS) {
        result = controls_editing();
        if (input->key && controls_key(input->key)) { options_back(); return FRAME_MENU; }
        if (result < 0 && (input->mouse_pressed & 1) && input->on_picture && controls_editing() < 0) {
            play_sound(SND_CLICK);
            if (controls_click(input->cx, input->cy)) { options_back(); }
        }
        controls_drag(input->cx, input->cy, input->mouse_held);
        return FRAME_MENU;
    }
    if (options_panel() == PANEL_FILES) {
        result = files_frame(input);
        if (result == FILES_CANCEL) {
            if (play_dead()) { options_close(); }
            else if (g_world) { options_back(); }
            else { options_close(); chargen_key(27); }
        } else if (result == FILES_SAVE) {
            if (g_capture && !g_capture()) {
                files_failed("Cannot capture the current place.");
                return FRAME_MENU;
            }
            state_capture_motion();
            state_ui(hud_mode(), hud_weapon_ready(), g_cursor_active);
            state_save_label(files_name());
            if (!save_write(files_selected() + 1)) {
                files_failed(save_error());
            } else {
                options_close();
                msg_set("Game saved.");
            }
        } else if (result == FILES_LOAD) {
            if (!save_read(files_selected() + 1)) {
                files_failed(save_error());
                return FRAME_MENU;
            }
            /* Preferences are global, not replaced by an older character's. */
            config_apply();
            options_close();
            chargen_resume();
            g_world = 1;
            g_cursor_active = game_state()->cursor_active;
            hud_set_mode(game_state()->hud_mode);
            if (hud_weapon_ready() != game_state()->weapon_ready) { hud_toggle_ready(); }
            msg_clear();
            return FRAME_LOAD;
        }
        return FRAME_MENU;
    }
    if (input->ch == 27) { options_commit(); return FRAME_MENU; }
    if ((input->mouse_pressed & 1) && input->on_picture) {
        if (options_click(input->cx, input->cy, &sound, &quit)) {
            play_sound(sound);
            if (quit) { return FRAME_QUIT; }
        }
    }
    options_drag(input->cx, input->mouse_held);
    return FRAME_MENU;
}

/* The funeral movie of this death has been started. */
/*
 * A frame of the death as it plays (death.h): the player reels and falls without control, then lies there able only to look about, while the world runs on: the body under
 * gravity, the clock, the creatures (who have no target in the dead), the street. Any key or button counts once the player is down.
 */
static int dying_frame(const PlayIn *in, Camera *cam, const Scene *scene)
{
    static const unsigned char none[ACTS];
    MoveIn mv;
    int pressed = in->ch != 0 || (in->mouse_pressed & 3) != 0, k;

    for (k = 0; k < ACTS && !pressed; k++) { pressed = in->pressed[k] != 0; }
    weapon_cancel();
    death_step(in->dt, pressed);
    mem_zero(&mv, sizeof(mv));
    mv.held = none; mv.pressed = none; mv.region = -1; mv.dt = in->dt;
    mv.view_mode = 1;
    if (death_may_look()) { mv.mouse_dx = in->mouse_dx; mv.mouse_dy = in->mouse_dy; }
    move_frame(scene, &mv);
    state_frame(in->dt);
    noises_frame(in->dt);
    if (cam) {
        move_camera(cam);
        encounter_update(scene, cam);
        dungeon_step(scene, cam, in->dt);
        guards_tick(in->dt);
    }
    g_mouse_prev = in->mouse_held;
    return FRAME_WORLD;
}

int play_frame(const PlayIn *in, Camera *cam, const Scene *scene)
{
    int bar;
    int region;
    int sound;
    int which;
    int step;
    int blocks;
    int result;
    int casting;
    int draw_bow;
    int sprinting;
    int abort_use;
    df_u32 minute;
    MoveIn mv;

    if (!in) {
        return FRAME_MENU;
    }
    /* Real seconds, so the feed fades behind a page and under the pause too. */
    msg_tick(in->dt);
    /* Before any screen takes the frame: the sky behind the rest and wait screens, and the pause, still shows the moons where the game's minutes put them. */
    moonsky_frame(game_state()->minutes);
    curse_frame(in->dt);
    god_protect();
    g_pointer_x = in->cx;
    g_pointer_y = in->cy;
    g_on_picture = in->on_picture;
    if (in->reset) {
        g_attack_click = 0;
        g_mouse_prev = in->mouse_held;
        weapon_cancel();
        chargen_scroll_frame(0, 0, 0, 0, 0);
        options_cancel_drag();
        return play_paused() ? FRAME_MENU : FRAME_WORLD;
    }
    if (chargen_quit()) {
        return FRAME_QUIT;
    }
    /* A prince's scene (his animation with the words under it) owns the screen the same way; Y and N, a click and Enter answer it. */
    if (movie_scene_active()) {
        movie_scene_frame(in->dt, in->ch, in->mouse_pressed & 1);
        g_mouse_prev = in->mouse_held;
        if (!movie_scene_active()) { g_wait_buttons = (in->mouse_held & 3) != 0; }
        return FRAME_MENU;
    }
    /* A movie owns the screen: nothing else moves. A key, Space, Enter, Escape or a click ends it, and its closing click is waited out. */
    if (movie_active()) {
        movie_frame(in->dt, in->ch == 27 || in->ch == 13 || in->ch == ' ' || (in->mouse_pressed & 1));
        g_mouse_prev = in->mouse_held;
        if (!movie_active()) { g_wait_buttons = (in->mouse_held & 3) != 0; }
        return FRAME_MENU;
    }
    /* A death (death.h): it begins the first frame the player's health is 0 and ends when they live again (a load, a new game). After the fade, the funeral movie once
     * (damage.c play_death_video), then the choice screen. */
    if (g_world && character_state()->health <= 0) {
        if (death_phase() == DEATH_NONE) { death_begin(); }
    } else if (death_phase() != DEATH_NONE) { death_reset(); }
    if (death_phase() == DEATH_FUNERAL) { death_step(0.0f, 0); movie_play(MOVIE_DEATH); g_wait_buttons = 1; return FRAME_MENU; }
    if (maps_up()) {
        maps_frame(in); g_mouse_prev = in->mouse_held;
        if (!maps_up()) { g_wait_buttons = (in->mouse_held & 3) != 0; }
        return FRAME_MENU;
    }
    /*
     * A journey ends a rest (ours): a court opened over the rest screen (a poison's tick or a vampire's sun under it with the watch about, damage_player's offer to surrender)
     * releases the player to the street or serves the days in prison, and the rest went on in the next place, its hours counted on after the sentence. Its own mode is the top
     * one here, the court's page closed before its journey (court_finish); with a page still up the rest is left alone, so its close never pops the page's mode.
     */
    if (play_travel_asked()) {
        if (rest_state()->open && !possessions_state()->page) { rest_close(); }
        return FRAME_TRAVEL;
    }
    if (possessions_state()->page) {
        possessions_frame(in);
        g_mouse_prev = in->mouse_held;
        if (!possessions_state()->page) { g_wait_buttons = (in->mouse_held & 3) != 0; }
        return FRAME_MENU;
    }
    if (options_up()) {
        g_mouse_prev = in->mouse_held;
        result = modal_frame(in);
        if (!options_up()) { g_wait_buttons = (in->mouse_held & 3) != 0; }
        return result;
    }
    if (rest_state()->open) {
        rest_frame(in,cam);
        g_mouse_prev = in->mouse_held;
        if (!rest_state()->open) { g_wait_buttons = (in->mouse_held & 3) != 0; }
        return FRAME_MENU;
    }
    if (play_dead()) {
        weapon_cancel();
        if (in->ch == 'l' || in->ch == 'L' || in->ch == 13 ||
            ((in->mouse_pressed & 1) && in->on_picture && in->cx >= 75 && in->cx <= 245 && in->cy >= 86 && in->cy < 106)) {
            options_open_files(0);
        } else if (in->ch == 27 || in->ch == 'n' || in->ch == 'N' ||
            ((in->mouse_pressed & 1) && in->on_picture && in->cx >= 75 && in->cx <= 245 && in->cy >= 110 && in->cy < 130)) {
            options_close(); possessions_reset();
            chargen_begin(); g_world = 0; g_wait_buttons = 0;
            return FRAME_TITLE;
        } else if (in->ch == 'q' || in->ch == 'Q' ||
            ((in->mouse_pressed & 1) && in->on_picture && in->cx >= 75 && in->cx <= 245 && in->cy >= 134 && in->cy < 154)) {
            return FRAME_QUIT;
        }
        return FRAME_MENU;
    }
    /* A modal's closing click must be released before it can steer or use. */
    if (g_wait_buttons) {
        if (!(in->mouse_held & 3)) { g_wait_buttons = 0; g_mouse_prev = 0; }
        return FRAME_WORLD;
    }
    if (chargen_mode() != UI_WORLD) {
        screen_keys(in);
        if (chargen_mode() == UI_LOAD) { options_open_files(0); }
        if (chargen_quit()) {
            return FRAME_QUIT;
        }
        if (chargen_mode() == UI_WORLD) {
            g_world = 1;
            return FRAME_ENTER;
        }
        g_mouse_prev = in->mouse_held;
        return FRAME_MENU;
    }
    /* No screen is up here: a mode left on the stack would stop the clock for good (state.h). */
    state_mode_settle();
    /* The renderer steps triggers after our frame. Apply its pending arrival
     * before this frame's movement, combat, or opening a save/options screen. */
    if (move_take_teleport()) {
        weapon_cancel();
        move_camera(cam);
    }
    actions_step(in->dt);
    if (death_dying() && !possessions_state()->page) { return dying_frame(in, cam, scene); }
    if (possessions_state()->page || play_dead()) { weapon_cancel(); return FRAME_MENU; }
    if (progress_state()->active && !dungeon_nearby(cam,ENEMIES_NEAR)) {
        weapon_cancel();
        possessions_open(VIEW_SHEET,0);
        return FRAME_MENU;
    }
    if (in->toggle_fullscreen) {
        options_set_flags(options_flags() ^ 1);
        config_write();
    }
    if (options_mouse() == 0) {
        g_cursor_active = 0;
    } else if (in->pressed[CURSOR_KEY]) {
        g_cursor_active = g_cursor_active ? 0 : 1;
    }
    if (in->pressed[KEY_STEAL]) {
        hud_set_mode(MODE_STEAL);
        mode_line(0);
    } else if (in->pressed[KEY_GRAB]) {
        hud_set_mode(MODE_GRAB);
        mode_line(0);
    } else if (in->pressed[KEY_INFO]) {
        hud_set_mode(MODE_INFO);
        mode_line(0);
    } else if (in->pressed[KEY_TALK]) {
        hud_set_mode(MODE_TALK);
        mode_line(0);
    }
    if (in->pressed[READY]) {
        hud_toggle_ready();
        ready_weapon();
    }
    if (in->pressed[SWITCH]) { weapon_switch(); }
    bar = (options_flags() & 1) == 0;
    blocks = 0;
    if (bar && in->on_picture && in->cy >= HUD_BAR_Y) {
        hud_buttons(in->cx, in->cy, in->mouse_held, g_mouse_prev,
                       options_mouse(), g_cursor_active, &sound, &which, &step);
        if (sound) {
            play_sound(sound);
        }
        if (which == HUD_MODE) {
            mode_line(0);
        } else if (which == HUD_WEAPON) {
            ready_weapon();
        } else if (which == HUD_OPTIONS) {
            options_open();
        } else if (which == HUD_SHEET) { possessions_open(VIEW_SHEET,0); }
        else if (which == HUD_PACK) { possessions_open(VIEW_INVENTORY,0); }
        else if (which == HUD_SPELL) { possessions_cast(); }
        else if (which == HUD_MAP) { maps_open(0); }
        else if (which == HUD_TRAVEL) { maps_open(1); }
        else if (which == HUD_REST) { rest_open(scene,cam); }
        else if (which == HUD_STATUS) { magic_status(); }
        blocks = hud_blocks_mouse(in->cy, 1, key_region(in->held));
    }
    /*
     * One screen a frame (modal_up): a slow frame can carry a HUD click and a key, or two keys, and each screen pushes its own mode. A page opened under the options, the rest or
     * the map came back once when it was closed (its close takes the mode above it for its own), and two screens lay one over the other.
     */
    if (in->ch == 27 && !modal_up()) {
        options_open();
    }
    if (in->pressed[REST] && !modal_up()) { rest_open(scene,cam); }
    if (in->pressed[AUTOMAP] && !modal_up()) { maps_open(0); }
    if (in->pressed[TRAVEL] && !modal_up()) { maps_open(1); }
    if (in->pressed[TRANSPORT] || in->pressed[MAGIC_ITEM]) {
        play_sound(SND_CLICK);
    }
    if (in->pressed[TRANSPORT] && g_transport && !modal_up()) { g_transport(); }
    if (in->pressed[MAGIC_ITEM] && !modal_up()) { possessions_magic_items(); }
    if (!modal_up()) {
        if (in->pressed[LOG]) { possessions_logbook_open(0); }
        else if (in->pressed[NOTE]) { possessions_logbook_open(1); }
        else if (in->pressed[SHEET]) { possessions_open(VIEW_SHEET,0); }
        else if (in->pressed[INVENTORY]) { possessions_open(VIEW_INVENTORY,0); }
        else if (in->pressed[CAST]) { possessions_cast(); }
    }
    if (in->pressed[RECAST]) { magic_recast(); }
    /* Ours: FALL.EXE's keys keep Activate on Space and Abort on E, and a player used to E for using things pressed it at a pile and nothing happened. With no spell readied to abort,
     * the Abort key is the centre's use as well (docs/game.md, Controls); with one readied it aborts it, as before. */
    abort_use = 0;
    if (in->pressed[ABORT]) { if (magic_pending()) { magic_abort(); } else { abort_use = 1; } }
    if (in->pressed[STATUS_KEY]) { magic_status(); }
    region = control_region(in->on_picture ? in->cx : 160, in->on_picture ? in->cy : 77,
                               bar, options_mouse(), g_cursor_active,
                               in->on_picture && !blocks ? in->mouse_held : 0, in->held);
    /* A newly opened modal consumes this frame too. */
    if (modal_up()) {
        weapon_cancel();
        g_mouse_prev = in->mouse_held;
        return FRAME_MENU;
    }
    mv.held = in->held;
    mv.pressed = in->pressed;
    mv.region = region;
    mv.view_mode = options_mouse() == 1;
    mv.mouse_dx = in->mouse_dx;
    mv.mouse_dy = in->mouse_dy;
    draw_bow = (g_cursor_active || in->held[SWING_BUTTON]) && hud_weapon_ready() && weapon_hold_to_draw();
    /* The HUD pointer and a held swing can take the mouse without changing the walk. */
    if (g_cursor_active || (mv.view_mode && in->pressed[CURSOR_KEY]) ||
        (hud_weapon_ready() && in->held[SWING_BUTTON] && !draw_bow)) {
        mv.mouse_dx = 0; mv.mouse_dy = 0;
    }
    mv.dt = in->dt;
    mv.bar_blocks = blocks;
    mv.mouse_steer = key_region(in->held) < 0 && region != 4;
    cursor_weights(&mv, in->cx, in->cy, bar);
    /* The pack's weight for the walk's speed: summed again only when an object or the purse changed (inventory_pack_weight). */
    move_set_weight(inventory_pack_weight());
    sprinting = move_frame(scene, &mv);
    minute = game_state()->minutes;
    state_frame(in->dt);
    survival_minutes((int)(game_state()->minutes-minute),in->held[RUN] && !sprinting && !move_mounted(),move_climbing());
    survival_step(scene,in->dt);
    if (move_splashed()) {
        play_sound(86);
    }
    /* footstep_sounds: the player's steps, and the splash of wading (steps.h). */
    footsteps_frame();
    /* The game's noises now and then (noises.h). */
    noises_frame(in->dt);
    if (cam) {
        move_camera(cam);
        if (possessions_state()->page) {
            weapon_cancel();
            g_mouse_prev = in->mouse_held;
            return FRAME_MENU;
        }
        encounter_update(scene,cam);
        {
            int kinds[COLLECTORS_MAX], n, k;

            /* A late loan's collectors (bank_collectors): class creatures, hidden and hostile. */
            n = character_state()->health > 0 && game_state()->mode == GAME_WORLD ? bank_collectors(game_state()->minutes, travel_region(), world_where()->where.kind == WHERE_DUNGEON, kinds) : 0;
            for (k = 0; k < n; k++) { encounter_summon(cam, kinds[k], TEAM_HOSTILE); }
        }
        {
            int servant = daedra_servant_take();

            /* A Daedra prince's angry servant (daedra_summon's repeat call): a foe beside the player. */
            if (servant >= 0) { encounter_summon(cam, servant, TEAM_HOSTILE); }
        }
        if (game_state()->minutes > minute && character_state()->health > 0) {
            df_u32 elapsed;

            for (elapsed = minute+1; elapsed <= game_state()->minutes; elapsed++) {
                encounter_minute(scene,cam,elapsed,ENCOUNTER_WALK);
            }
        }
        casting = magic_visible();
        {
            StrikeInfo strike;
            if (!casting) {
                weapon_frame(in,blocks || (g_cursor_active && draw_bow),&strike);
                dungeon_strike(scene,cam,&strike);
            } else if (hud_weapon_ready() && weapon_hold_to_draw()) { weapon_cancel(); }
            magic_frame(scene,cam,in,blocks);
            /* An Identify spell cast: the game opens the items to choose from (spfx_identify opens the inventory in identify mode). */
            { int chance = magic_identify_take(); if (chance && g_identify) { g_identify(chance); } }
            dungeon_step(scene,cam,in->dt);
            guards_tick(in->dt);
            law_calm();
        }
        if (casting || magic_visible()) {
            g_mouse_prev = in->mouse_held;
            return FRAME_WORLD;
        }
    }
    {
        int centre;
        int grab_click;
        int view_click;

        centre = in->pressed[ACTIVATE] || abort_use;
        if (in->mouse_pressed & 2) { g_attack_motion = 0; g_attack_click = 1; }
        if ((in->mouse_held | in->mouse_released) & 2) {
            g_attack_motion += (in->mouse_dx < 0 ? -in->mouse_dx : in->mouse_dx)
                             + (in->mouse_dy < 0 ? -in->mouse_dy : in->mouse_dy);
        }
        grab_click = ((in->mouse_pressed & 2) && !hud_weapon_ready())
            && options_mouse() == 0 && !blocks;
        /* intrface.c steer_center: left-clicking the X uses the pointed
         * object, even with a weapon drawn. The arrow regions still steer. */
        if ((in->mouse_pressed & 1) && in->on_picture && !blocks && options_mouse() == 0 &&
            mouse_region(in->cx,in->cy,320,bar ? 154 : 200,0,0) == 4) { grab_click = 1; }
        /* A stationary click still uses things with a melee weapon drawn.
         * A drag belongs to combat, and a bow's click always releases it. */
        if ((in->mouse_released & 2) && g_attack_click) {
            const ObjectInfo *weapon;
            weapon = object_at(game_state()->equipped[weapon_hand() ? EQUIP_LEFT_HAND : EQUIP_RIGHT_HAND]);
            if (hud_weapon_ready() && options_mouse() == 0 && !blocks &&
                g_attack_motion <= 4 && (!weapon || weapon->group != ITEM_GROUP_WEAPON || weapon->index < WEAPON_SHORT_BOW)) {
                grab_click = 1;
            }
            g_attack_click = 0;
        }
        if (in->pressed[CURSOR_KEY] && options_mouse() == 0 && !blocks) { grab_click = 1; }
        view_click = options_mouse() == 1 && g_cursor_active && (in->mouse_pressed & 1) && !blocks;
        if ((centre || grab_click || view_click) && cam) {
            activate(scene, cam, hud_mode(), options_mouse() == 0, g_cursor_active,
                        centre, in->cx, in->cy);
        }
    }
    g_mouse_prev = in->mouse_held;
    if (options_up() || possessions_state()->page) {
        weapon_cancel();
        return FRAME_MENU;
    }
    return FRAME_WORLD;
}

static void bar_at(int pic, int full, int x, int height)
{
    int y;

    if (pic <= 0 || height <= 0) {
        return;
    }
    if (height > 32) {
        height = 32;
    }
    y = 161 + (32 - height);
    hud_blit_part(pic, 0, 32 - height, 4, height, full ? x - 40 : x, y, 4, height);
}

static void draw_pointer(void)
{
    int region, id, w, h;
    if (!wants_pointer()) { return; }
    region = pointer_region();
    id = region >= 0 ? g_pic[PIC_CURSOR0 + region] : g_pic[PIC_ARROW];
    if (!id) { id = g_pic[PIC_ARROW]; }
    if (pic_size(id, &w, &h)) {
        pic_draw(id, g_px, g_py, w * df_view_w() / 320, h * df_view_w() / 320);
    }
}

void play_draw(void)
{
    int mode;
    int bar;
    int overlay;
    int height;
    int row;
    CharacterState *who;
    /* MAIN01I0's rows are steal, talk, grab, info. */
    static const int mode_row[4] = { 2, 3, 0, 1 };

    mode = chargen_mode();
    if (movie_active()) { movie_draw(); return; }
    if (maps_up()) {
        blit(g_pic[PIC_SCREEN],0,0,320,200); maps_overlay(); draw_pointer(); return;
    }
    if (play_dead() && !options_up()) {
        blit(g_pic[PIC_SCREEN],0,0,320,200);
        draw_pointer();
        return;
    }
    if (possessions_state()->page && possessions_state()->page != VIEW_MESSAGE && possessions_state()->page != VIEW_TRANSPORT) {
        blit(g_pic[PIC_SCREEN],0,0,320,200);
        draw_pointer();
        return;
    }
    if (mode == UI_TITLE && g_pic[PIC_TITLE]) {
        blit(g_pic[PIC_TITLE], 0, 0, 320, 200);
    } else if (mode == UI_MAP) {
        /* The composed MAP100I0, or the plain one if the sentence did not fit. */
        blit(g_pic[PIC_MAP] ? g_pic[PIC_MAP] : g_pic[PIC_BACK], 0, 0, 320, 200);
    } else if (mode == UI_CLASS_HOW) {
        /* BUTN01I0.IMG at (68, 28), the two choices title_menu blits. */
        blit(g_pic[PIC_BACK], 0, 0, 320, 200);
        blit(g_pic[PIC_BUTTONS], 68, 28, 184, 144);
    } else if (mode != UI_WORLD) {
        if (g_pic[PIC_SCREEN]) {
            blit(g_pic[PIC_SCREEN], 0, 0, 320, 200);
        } else {
            blit(g_pic[PIC_BACK], 0, 0, 320, 200);
        }
    }
    if (mode != UI_WORLD || options_up()) {
        if (options_up()) {
            if (options_panel() == PANEL_OPTIONS) {
                blit(g_pic[PIC_OPTIONS], 85, 40, 150, 84);
            } else if (options_panel() == PANEL_CONTROLS && controls_mouse()) {
                blit(g_pic[PIC_MOUSE], MOUSE_PANEL_X, MOUSE_PANEL_Y, MOUSE_PANEL_W, MOUSE_PANEL_H);
            } else {
                blit(g_pic[PIC_SCREEN], 0, 0, 320, 200);
                files_draw_previews();
            }
        }
        draw_pointer();
        return;
    }
    who = character_state();
    bar = (options_flags() & 1) == 0;
    /* The weapon's hand is gone from the first frame of a death (death.h). */
    if (!magic_visible() && !death_dying()) { weapon_draw(); }
    magic_draw();
    if (bar) {
        hud_blit(g_pic[PIC_BAR], 0, 154, 320, 46);
        row = mode_row[hud_mode() & 3];
        hud_blit_part(g_pic[PIC_MODES], 0, row * 23, 47, 23, 131, 154, 47, 23);
        overlay = magic_indicators();
        overlay = hud_overlay(who->health,who->max_health,overlay & 1,overlay & 2,overlay & 4);
        if (overlay >= 0) {
            /* The whole panel, portrait and bars, at its own size: squeezed into the portrait's square it showed the three bars again, small, behind the face. */
            hud_blit(g_pic[PIC_OVERLAY+overlay], HUD_OVERLAY_X, HUD_OVERLAY_Y, HUD_OVERLAY_W, HUD_OVERLAY_H);
        }
        {
            /* hud_draw: the portrait at its own size, centred on HUD_FACE_X, HUD_FACE_Y; what falls under the screen's last row is not drawn. */
            int face_w, face_h, face_y, shown;

            if (pic_size(g_pic[PIC_FACE], &face_w, &face_h)) {
                face_y = HUD_FACE_Y - face_h / 2;
                shown = face_y + face_h > HUD_SCREEN_H ? HUD_SCREEN_H - face_y : face_h;
                hud_blit_part(g_pic[PIC_FACE], 0, 0, face_w, shown, HUD_FACE_X - face_w / 2, face_y, face_w, shown);
            }
        }
        if (g_comp_n > 0) {
            int frame;

            frame = hud_compass_frame(move_yaw());
            if (frame < 0 || frame >= g_comp_n) {
                frame = 0;
            }
            hud_blit(g_comp_pic[frame], 272, 157, g_comp_w, g_comp_h);
        }
    }
    height = hud_bar(0, who->health, who->max_health, who->fatigue, who->attribute[ATTR_STR],
                        who->attribute[ATTR_END], who->magicka, who->spell_points_bonus, who->max_magicka);
    bar_at(g_pic[PIC_HEALTH], !bar, 49, height);
    height = hud_bar(1, who->health, who->max_health, who->fatigue, who->attribute[ATTR_STR],
                        who->attribute[ATTR_END], who->magicka, who->spell_points_bonus, who->max_magicka);
    bar_at(g_pic[PIC_FATIGUE], !bar, 57, height);
    height = hud_bar(2, who->health, who->max_health, who->fatigue, who->attribute[ATTR_STR],
                        who->attribute[ATTR_END], who->magicka, who->spell_points_bonus, who->max_magicka);
    bar_at(g_pic[PIC_MAGICKA], !bar, 65, height);
    if (!bar) {
        hud_blit(g_pic[PIC_COMPBOX], 251, 183, 69, 17);
        hud_blit_part(g_pic[PIC_COMPASS_WIDE], (move_yaw() & 2047) / 8, 0, 65, 13,
                         253, 185, 65, 13);
    }
    if (rest_state()->open || possessions_state()->page == VIEW_MESSAGE || possessions_state()->page == VIEW_TRANSPORT) {
        blit(g_pic[PIC_SCREEN],0,0,320,200);
    }
    if (survival_state()->breath > 0) {
        int remaining, id;
        remaining = survival_state()->breath;
        id = remaining < character_state()->attribute[ATTR_END]/8+4 ? PIC_BREATH_LOW : PIC_BREATH;
        blit(g_pic[id],310,120-remaining*2,6,remaining*2);
    }
    draw_pointer();
}
