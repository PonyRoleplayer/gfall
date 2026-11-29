#include "game/dagger/play/config.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/input/controls.h"
#include "game/dagger/play/save/files.h"
#include "internal.h"
#include "game/dagger/play/ui/canvas.h"

#include "engine/ui/pic.h"

#include "game/dagger/play/play.h"

#ifndef DF_HOST
#endif

#include "screenparts.h"
/*
 * The options' panels (split from screen.c on 2026-11-29): options, controls, the mouse, and the save and load files with their snapshots.
 */
static int g_preview[6];
static unsigned g_panel_revision;

/* A bounded message over a panel; controls consume the next click to dismiss. */
static void panel_notice(const char *message)
{
    char lines[8][96];
    char wrapped[512];
    int i, col, last_space, n, x, y, cols, rows, ty;

    i = col = 0;
    last_space = -1;
    while (*message && i < (int)sizeof(wrapped)-2) {
        wrapped[i] = *message++;
        if (wrapped[i] == ' ') { last_space = i; }
        if (++col >= 40 && last_space >= 0) {
            wrapped[last_space] = '\n';
            col = i - last_space;
            last_space = -1;
        }
        i++;
    }
    wrapped[i] = 0;
    n = scr_take_lines(wrapped, lines, 8);
    gfall_screen_paper_box(lines, n, 0, &x, &y, &cols, &rows, &ty);
    gfall_screen_lay_paper(x, y, cols, rows);
    gfall_screen_paint_lines(lines, n, 1, x, ty, 146);
}

static void paint_options(void)
{
    static df_u8 pixels[150 * 84];
    const Config *config;
    int i, x, y, id;

    config = game_config();
    gfall_screen_cover_screen(0, 0, 0);
    gfall_screen_blit_ix(85, 40, scr_options_art.pixels, scr_options_art.width, scr_options_art.height, 0);
    for (i = 0; i < 2; i++) {
        if (options_flags() & (1 << i)) { gfall_screen_fill_box(i ? 225 : 154, 90, 3, 3, 246); }
    }
    gfall_screen_fill_box(91, 64, config->sound_volume * 107 / 100, 3, 246);
    gfall_screen_fill_box(91, 72, config->music_volume * 107 / 100, 3, 246);
    gfall_screen_fill_box(91, 80, config->detail * 108 / 128, 3, 246);
    for (y = 0; y < 84; y++) {
        for (x = 0; x < 150; x++) { pixels[y * 150 + x] = scr_buf[(40 + y) * 320 + 85 + x]; }
    }
    id = play_pic(PIC_OPTIONS);
    if (id) { pic_update(id, pixels); }
    else { pic_set(PIC_OPTIONS, pic_load(pixels, 150, 84, scr_art_rgb, 0)); }
    pic_set(PIC_SCREEN, 0);
    scr_screen_kind = 1;
}

static void paint_controls(void)
{
    const ControlRect *rect;
    char name[32];
    int i, ink;

    gfall_screen_cover_screen(scr_controls_art.pixels, scr_controls_art.width, scr_controls_art.height);
    if (options_mouse()) {
        gfall_screen_blit_ix(scr_controls_view.x, scr_controls_view.y, scr_controls_view.pixels,
                scr_controls_view.width, scr_controls_view.height, 0);
    }
    rect = control_rect(SPRINT);
    gfall_screen_fill_box(rect->x0, rect->y0, rect->x1 - rect->x0 + 1, rect->y1 - rect->y0 + 1, 93);
    gfall_screen_outline(rect->x0, rect->y0, rect->x1 - rect->x0 + 1, rect->y1 - rect->y0 + 1, 120);
    gfall_screen_centered_text((rect->x0 + rect->x1) / 2, rect->y0 - 9, "SPRINT", 146);
    for (i = 0; i < ACTS; i++) {
        rect = control_rect(i);
        if (i == controls_editing()) { df_copy(name, "Press key", sizeof(name)); ink = 246; }
        else { control_key_name(i, name, sizeof(name)); ink = controls_duplicate(i) ? 244 : 146; }
        gfall_screen_centered_text((rect->x0 + rect->x1) / 2, rect->y0 + 2, name, ink);
    }
    if (controls_notice()[0]) { panel_notice(controls_notice()); }
    scr_publish(1);
}

static void paint_mouse(void)
{
    static df_u8 pixels[MOUSE_PANEL_W * MOUSE_PANEL_H];
    const Config *config;
    const char *bow;
    int i, x, y, id, split;

    config = game_config();
    gfall_screen_cover_screen(0, 0, 0);
    split = MOUSE_BOW_Y - scr_mouse_art.y;
    if (scr_mouse_art.pixels && split > 0 && split < scr_mouse_art.height) {
        gfall_screen_blit_ix(scr_mouse_art.x, scr_mouse_art.y, scr_mouse_art.pixels, scr_mouse_art.width, split, 0);
        gfall_screen_blit_ix(scr_mouse_art.x, MOUSE_BOW_Y + MOUSE_BOW_H, scr_mouse_art.pixels + split * scr_mouse_art.width,
                            scr_mouse_art.width, scr_mouse_art.height - split, 0);
    }
    gfall_screen_fill_box(MOUSE_PANEL_X, MOUSE_BOW_Y, MOUSE_PANEL_W, MOUSE_BOW_H, 122);
    gfall_screen_fill_box(72, MOUSE_BOW_Y + 1, 176, MOUSE_BOW_H - 2, 93);
    gfall_screen_outline(72, MOUSE_BOW_Y + 1, 176, MOUSE_BOW_H - 2, 120);
    if (config->bow_style == BOW_STYLE_AUTO) {
        bow = config_bow_draw() ? "Bow: Auto (Draw and release)" : "Bow: Auto (Classic)";
    } else {
        bow = config_bow_draw() ? "Bow: Draw and release" : "Bow: Classic";
    }
    gfall_screen_centered_text(160, MOUSE_BOW_Y + 4, bow, 146);
    gfall_screen_fill_box(config->mouse_mode ? 220 : 134, 47, 5, 5, 246);
    for (i = 0; i < config->sensitivity_x; i++) { gfall_screen_fill_box(139 + i * 7, 108, 5, 6, 246); }
    for (i = 0; i < config->sensitivity_y; i++) { gfall_screen_fill_box(139 + i * 7, 121, 5, 6, 246); }
    for (i = 0; i < config->turn_rate; i++) { gfall_screen_fill_box(139 + i * 7, 134, 5, 6, 246); }
    if (config->reverse_y) { gfall_screen_outline(72, 147 + MOUSE_BOW_H, 76, 15, 246); }
    for (y = 0; y < MOUSE_PANEL_H; y++) {
        for (x = 0; x < MOUSE_PANEL_W; x++) {
            pixels[y * MOUSE_PANEL_W + x] = scr_buf[(MOUSE_PANEL_Y + y) * 320 + MOUSE_PANEL_X + x];
        }
    }
    id = play_pic(PIC_MOUSE);
    if (id) { pic_update(id, pixels); }
    else { pic_set(PIC_MOUSE, pic_load(pixels, MOUSE_PANEL_W, MOUSE_PANEL_H, scr_art_rgb, 0)); }
    pic_set(PIC_SCREEN, 0);
    scr_screen_kind = 1;
}

void scr_free_previews(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        if (g_preview[i]) { pic_free(g_preview[i]); g_preview[i] = 0; }
        preview_pic_set(i, 0);
    }
    scr_preview_generation = 0;
}

static void prepare_previews(void)
{
    const SaveInfo *info;
    int i;
    if (scr_preview_generation == files_generation()) { return; }
    scr_free_previews();
    for (i = 0; i < 6; i++) {
        info = files_info(i);
        if (info->status == 1 && info->preview_valid) {
            g_preview[i] = pic_load_565(info->preview, THUMB_W, THUMB_H);
            preview_pic_set(i, g_preview[i]);
        }
    }
    scr_preview_generation = files_generation();
}

static void paint_files(void)
{
    const SaveInfo *info;
    char text[64];
    int i, x, y;

    gfall_screen_cover_screen(scr_files_art.pixels, scr_files_art.width, scr_files_art.height);
    if (files_saving()) {
        gfall_screen_blit_ix(scr_save_label_art.x, scr_save_label_art.y, scr_save_label_art.pixels,
                scr_save_label_art.width, scr_save_label_art.height, 0);
    }
    for (i = 0; i < 6; i++) {
        x = i < 3 ? 80 : 240;
        y = (i % 3) * 65;
        info = files_info(i);
        if (info->status == 1) {
            /* Names are clipped to each slot's label strip. */
            df_copy(text, info->label, sizeof(text));
            while (smallfont_width(&scr_font, text) > 112) {
                int n;
                n = 0; while (text[n]) { n++; }
                if (!n) { break; }
                text[n-1] = 0;
            }
            gfall_screen_centered_text(x, y + 57, text, 145);
            if (!info->preview_valid) { gfall_screen_centered_text(x, y + 23, info->character, 145); }
        } else {
            gfall_screen_centered_text(x, y + 57, info->status < 0 ? "Damaged save" : "Empty slot", info->status < 0 ? 244 : 146);
        }
        if (i == files_selected()) { gfall_screen_outline(x - 41, y + 3, 82, 52, 146); }
    }
    if (files_error()[0]) { panel_notice(files_error()); }
    if (files_editing()) {
        gfall_screen_lay_paper(28, 66, 12, 4);
        gfall_screen_centered_text(160, 82, "Name this saved game:", 146);
        gfall_screen_centered_text(160, 101, files_name(), 146);
        gfall_screen_lay_button(0, FILE_ACCEPT_X, FILE_BUTTON_Y);
        gfall_screen_lay_button(1, FILE_REJECT_X, FILE_BUTTON_Y);
    }
    scr_publish(1);
}

int scr_present_panel(void)
{
    unsigned revision;
    int panel;

    panel = options_panel();
    if ((panel != PANEL_CONTROLS || !controls_mouse()) && play_pic(PIC_MOUSE)) {
        pic_free(play_pic(PIC_MOUSE));
        pic_set(PIC_MOUSE, 0);
    }
    if (panel == PANEL_FILES) { prepare_previews(); }
    else if (scr_preview_generation) { scr_free_previews(); }
    revision = options_revision();
    if (panel == PANEL_CONTROLS) { revision += controls_revision(); }
    if (panel == PANEL_FILES) { revision += files_revision(); }
    if (scr_last_panel == panel && g_panel_revision == revision) { return 1; }
    scr_last_panel = panel;
    g_panel_revision = revision;
    if (!scr_buf) { scr_buf = (df_u8 *)mem_keep(CANVAS_BYTES); }
    if (!scr_buf) { return 1; }
    if (panel == PANEL_OPTIONS) { paint_options(); }
    else if (panel == PANEL_FILES) { paint_files(); }
    else if (controls_mouse()) { paint_mouse(); }
    else { paint_controls(); }
    return 1;
}
