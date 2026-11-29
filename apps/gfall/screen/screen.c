#include "game/dagger/play/ui/movie.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/ui/options.h"
#include "game/dagger/play/character/rest.h"
#include "internal.h"
#include "game/dagger/play/ui/canvas.h"

#include "engine/core/log.h"
#include "engine/ui/pic.h"

#include "game/dagger/play/character/chargen.h"

#ifndef DF_HOST
#endif

#include "screenparts.h"
/*
 * The classic 320 x 200 screen (split on 2026-11-29: this file owns the canvas, its primitives and the presenter that decides what is on it each frame; screenart.c reads the art,
 * chargenpages.c paints character creation, panels.c the options, controls and files panels; screenparts.h is what the four share).
 */
static int g_comp[3];
static int g_comp_cutout[3];
static unsigned g_revision;
static int g_face_index = -1;
static int g_hud_race = -1, g_hud_sex = -1;
static ImgPicture g_rest_art[3];

void gfall_screen_put_px(int x, int y, int colour)
{
    if (!scr_buf || x < 0 || y < 0 || x >= 320 || y >= 200) {
        return;
    }
    scr_buf[y * 320 + x] = (df_u8)colour;
}

void gfall_screen_blit_ix(int dx, int dy, const df_u8 *src, int sw, int sh, int key)
{
    int row;
    int col;

    if (!src || sw < 1 || sh < 1) {
        return;
    }
    /* An opaque picture wholly on the canvas goes a row at a time: the panels and the paper doll are most of a page's pixels. */
    if (!key && scr_buf && dx >= 0 && dy >= 0 && dx + sw <= CANVAS_W && dy + sh <= CANVAS_H) {
        for (row = 0; row < sh; row++) {
            mem_copy(scr_buf + (dy + row) * CANVAS_W + dx, src + row * sw, (df_u32)sw);
        }
        return;
    }
    for (row = 0; row < sh; row++) {
        for (col = 0; col < sw; col++) {
            int colour;

            colour = src[row * sw + col];
            if (key && colour == 0) {
                continue;
            }
            gfall_screen_put_px(dx + col, dy + row, colour);
        }
    }
}

void gfall_screen_cover_screen(const df_u8 *src, int w, int h)
{
    if (!scr_buf) {
        return;
    }
    if (src && w == 320 && h == 200) {
        mem_copy(scr_buf, src, CANVAS_BYTES);
        return;
    }
    mem_zero(scr_buf, CANVAS_BYTES);
    if (src) {
        gfall_screen_blit_ix(0, 0, src, w, h, 0);
    }
}

void scr_lay_map(void)
{
    gfall_screen_cover_screen(scr_land, scr_land_w, scr_land_h);
}

/* SPOP.RCI's nine 22 x 22 tiles, the same corners msgbox_render uses. */
void gfall_screen_lay_paper(int x0, int y0, int cols, int rows)
{
    int row;
    int col;

    if (!scr_spop || cols < 2 || rows < 2) {
        return;
    }
    for (row = 0; row < rows; row++) {
        int piece_row;

        piece_row = row == 0 ? 0 : (row == rows - 1 ? 2 : 1);
        for (col = 0; col < cols; col++) {
            int piece_col;
            int piece;

            piece_col = col == 0 ? 0 : (col == cols - 1 ? 2 : 1);
            piece = piece_row * 3 + piece_col;
            gfall_screen_blit_ix(x0 + col * 22, y0 + row * 22, scr_spop + piece * 22 * 22, 22, 22, 1);
        }
    }
}

int gfall_screen_lay_button(int frame, int x, int y)
{
    if (frame < 0 || frame >= scr_button_count) {
        return 0;
    }
    gfall_screen_blit_ix(x, y, scr_buttons + frame * 32 * 16, 32, 16, 0);
    return 1;
}

int scr_take_lines(const char *text, char lines[][96], int cap)
{
    int n;
    int i;

    n = 0;
    i = 0;
    if (!text) {
        return 0;
    }
    while (text[i] && n < cap) {
        int k;

        k = 0;
        while (text[i] && text[i] != '\n' && k < 95) {
            lines[n][k] = text[i];
            k++;
            i++;
        }
        lines[n][k] = 0;
        if (text[i] == '\n') {
            i++;
        }
        if (k > 0) {
            n++;
        }
    }
    return n;
}

/*
 * msgbox_render's tile box. buttons is kind 5 (the +20). The button row
 * then sits at box_button_y, which is text_y + lines * 7 + 4.
 */
void gfall_screen_paper_box(char lines[][96], int n, int buttons, int *x0, int *y0, int *cols, int *rows, int *text_y)
{
    int i;
    int wide;
    int mh;
    int mw;
    int ww;
    int hh;
    int c;
    int r;
    int boxw;
    int boxh;

    wide = 0;
    for (i = 0; i < n; i++) {
        int w;

        w = smallfont_width(&scr_font, lines[i]);
        if (w > wide) {
            wide = w;
        }
    }
    mh = n * 7 + 10;
    mw = wide + 10;
    if (buttons) {
        mh += 20;
    }
    ww = mw + 10;
    c = (ww + 21) / 22;
    if (c < 2) {
        c = 2;
    }
    hh = mh + 10;
    r = (hh + 21) / 22;
    if (r < 2) {
        r = 2;
    }
    boxw = c * 22;
    boxh = r * 22;
    *cols = c;
    *rows = r;
    *x0 = 160 - (boxw >> 1);
    *y0 = 100 - (boxh >> 1);
    *text_y = *y0 + 5 + ((boxh - hh + 10) >> 1);
}

void gfall_screen_paint_lines(char lines[][96], int n, int centered, int x0, int text_y, int ink)
{
    int i;
    int y;

    y = text_y;
    for (i = 0; i < n; i++) {
        int x;

        x = centered ? 160 - smallfont_width(&scr_font, lines[i]) / 2 : x0 + 8;
        smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, x, y, ink, 156, lines[i]);
        y += 7;
    }
}

void gfall_screen_text_at(int x, int y, const char *text)
{
    smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, x, y, 145, 141, text);
}

void gfall_screen_number_at(int x, int y, int value, int centered, int sign)
{
    char text[20];

    log_format(text, sizeof(text), sign && value > 0 ? "+%d" : "%d", value);
    if (centered) { x -= smallfont_width(&scr_font, text) / 2; }
    gfall_screen_text_at(x, y, text);
}

/* Snapshot is the actual indexed surface uploaded by scr_publish, useful for host QA. */
const df_u8 *seam_screen(const df_u8 **palette)
{
    if (palette) {
        *palette = maps_up() ? gfall_screen_map_palette() : scr_screen_kind == 2 ? scr_chgn_rgb : (scr_screen_kind == 1 ? scr_art_rgb : scr_map_rgb);
    }
    return scr_buf;
}

static int g_hud_form = -1;

/* The 32 x 32 portrait of the bar: the race's face, a vampire's VAMP00I0.CIF frame (the sex's eight, the race's), a beast's WERE01I0.IMG (werewolf) or WERE00I0.IMG (wereboar) (docs/curses.md 5.1, 7.3). */
static void selected_hud_face(void)
{
    const CifFrame *frame;
    const df_u8 *source;
    CifSet vampire;
    ImgPicture beast;
    df_u8 pixels[32 * 32];
    int x;
    int y;
    int sx;
    int sy;
    int sw;
    int sh;
    int id;
    int form;
    int opened;
    CharacterState *who;

    who = character_state();
    form = curse_form();
    opened = 0;
    if (g_face_index == who->face && g_hud_race == who->race && g_hud_sex == who->female && g_hud_form == form) { return; }
    source = 0; sw = sh = 0; frame = 0;
    if (form > 8 && img_load(form == 9 ? "WERE01I0.IMG" : "WERE00I0.IMG", &beast) && beast.width > 0 && beast.height > 0) {
        source = beast.pixels; sw = beast.width; sh = beast.height;
    } else if (form == 8 && cif_open("VAMP00I0.CIF", &vampire)) {
        opened = 1;
        frame = cif_frame(&vampire, (who->female ? 0 : 8) + who->race);
        if (frame) { source = frame->pixels; sw = frame->w; sh = frame->h; }
    } else {
        scr_ensure_faces(who->race, who->female);
        frame = scr_faces_open ? cif_frame(&scr_faceset, who->face) : 0;
        if (frame) { source = frame->pixels; sw = frame->w; sh = frame->h; }
    }
    if (source) {
        mem_zero(pixels, sizeof(pixels));
        for (y = 0; y < 32; y++) {
            sy = y * sh / 32;
            for (x = 0; x < 32; x++) {
                sx = x * sw / 32;
                pixels[y * 32 + x] = source[sy * sw + sx];
            }
        }
        id = play_pic(PIC_FACE);
        if (id) { pic_free(id); }
        pic_set(PIC_FACE, pic_load(pixels, 32, 32, scr_art_rgb, 1));
        g_face_index = who->face;
        g_hud_race = who->race;
        g_hud_sex = who->female;
        g_hud_form = form;
    }
    if (opened) { cif_close(&vampire); }
}

static int screen_kind(int mode)
{
    if (mode == UI_QUESTIONS) {
        return 2;
    }
    if (mode == UI_MAKER || mode == UI_NAME || mode == UI_FACE || mode == UI_ATTR || mode == UI_SKILL
        || mode == UI_REFLEX || mode == UI_SUMMARY) {
        return 1;
    }
    return 0;
}

void gfall_screen_publish_surface(int kind, int cutout)
{
    df_u8 *pal;
    int i;

    for (i = 0; i < 3; i++) {
        if (i != kind && g_comp[i]) { pic_free(g_comp[i]); g_comp[i] = 0; }
    }

    if (kind == 2 && scr_have_chgn_rgb) {
        pal = scr_chgn_rgb;
    } else if (kind == 1 && scr_have_art_rgb) {
        pal = scr_art_rgb;
    } else if (scr_have_map_rgb) {
        pal = scr_map_rgb;
    } else if (scr_have_art_rgb) {
        pal = scr_art_rgb;
    } else {
        pic_set(PIC_SCREEN, 0);
        return;
    }
    if (g_comp[kind] && g_comp_cutout[kind] != cutout) { pic_free(g_comp[kind]); g_comp[kind] = 0; }
    g_comp_cutout[kind] = cutout;
    if (!g_comp[kind]) {
        g_comp[kind] = pic_load(scr_buf, CANVAS_W, CANVAS_H, pal, cutout);
    } else {
        pic_update(g_comp[kind], scr_buf);
    }
    scr_screen_kind = kind;
    pic_set(PIC_SCREEN, g_comp[kind]);
}

/*
 * A page fills the whole 320 x 200 with no clear texel (inventory, sheet,
 * book, service, an open court, the spellbook on its underlay): nothing
 * of the world shows, so the app draws the frame with no place. On the
 * 233 the world behind cost about 10 ms a frame that nobody saw. A
 * cutout page (talk, bank, the message, rest, death) keeps the world.
 */
int seam_screen_covers(void)
{
    int page;

    /* A movie or a prince's scene is the whole picture (movie.h): no world is drawn behind it, so DAG2's side bars and the letterbox are black. */
    if (movie_active()) { return 1; }
    page = possessions_state()->page;
    if (!page || page == VIEW_MESSAGE || maps_up() || options_up() || !g_comp[scr_screen_kind]) {
        return 0;
    }
    return play_pic(PIC_SCREEN) == g_comp[scr_screen_kind] && !g_comp_cutout[scr_screen_kind];
}

void scr_publish(int kind) { gfall_screen_publish_surface(kind,0); }

void gfall_screen_fill_box(int x, int y, int w, int h, int color)
{
    int row, col;
    for (row = 0; row < h; row++) {
        for (col = 0; col < w; col++) { gfall_screen_put_px(x + col, y + row, color); }
    }
}

void gfall_screen_outline(int x, int y, int w, int h, int color)
{
    gfall_screen_fill_box(x, y, w, 1, color);
    gfall_screen_fill_box(x, y + h - 1, w, 1, color);
    gfall_screen_fill_box(x, y, 1, h, color);
    gfall_screen_fill_box(x + w - 1, y, 1, h, color);
}

void gfall_screen_centered_text(int x, int y, const char *text, int ink)
{
    smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, x - smallfont_width(&scr_font, text)/2, y, ink, -1, text);
}

void seam_present(void)
{
    int mode;
    int kind;
    CharacterState *who;
    const char *text;
    static int death_present;
    static int rest_present;
    static unsigned rest_revision;

    if (maps_up()) { gfall_screen_present_maps(); return; }
    mode = chargen_mode();
    if (mode == UI_WORLD) { selected_hud_face(); scr_update_compass(); }
    if (options_up()) { death_present = 0; scr_present_panel(); return; }
    if (rest_state()->open) {
        if (!rest_present || rest_revision != rest_state()->revision) {
            const RestState *rest;
            const ImgPicture *art;
            char line[48];
            rest = rest_state();
            if (!scr_buf) { scr_buf = (df_u8 *)mem_keep(CANVAS_BYTES); }
            if (!scr_buf) { return; }
            gfall_screen_cover_screen(0,0,0);
            art = &g_rest_art[rest->stage == REST_CHOOSE ? 0 : rest->until_healed ? 1 : 2];
            gfall_screen_blit_ix(art->x,art->y,art->pixels,art->width,art->height,0);
            if (rest->stage == REST_HOURS) {
                gfall_screen_lay_paper(72,96,8,3);
                gfall_screen_centered_text(160,105,rest->loiter ? "Loiter how many hours? (1-3)" : "Rest how many hours? (1-99)",146);
                log_format(line,sizeof(line),"%s_  Enter to accept",rest->input); gfall_screen_centered_text(160,121,line,146);
            } else if (rest->stage == REST_RUNNING) {
                log_format(line,sizeof(line),"%d",rest->until_healed ? rest->elapsed : rest->hours-rest->elapsed);
                gfall_screen_centered_text(118,62,line,146);
            }
            gfall_screen_publish_surface(1,1); rest_revision = rest->revision; rest_present = 1;
        }
        return;
    }
    rest_present = 0;
    if (play_dead()) {
        if (!death_present) {
            if (!scr_buf) { scr_buf = (df_u8 *)mem_keep(CANVAS_BYTES); }
            if (scr_buf) {
                gfall_screen_cover_screen(0,0,0);
                gfall_screen_lay_paper(50,45,10,6);
                gfall_screen_centered_text(160,64,"Thy life has ended.",146);
                gfall_screen_centered_text(160,90,"Load game (L)",146);
                gfall_screen_centered_text(160,114,"Return to title (N)",146);
                gfall_screen_centered_text(160,138,"Quit (Q)",146);
                gfall_screen_publish_surface(1,1); death_present = 1;
            }
        }
        return;
    }
    death_present = 0;
    if (gfall_screen_present_possessions()) { return; }
    if (scr_preview_generation) { scr_free_previews(); }
    if (mode == UI_WORLD && scr_last_panel >= 0) {
        if (g_comp[1]) { pic_free(g_comp[1]); g_comp[1] = 0; }
        if (play_pic(PIC_MOUSE)) { pic_free(play_pic(PIC_MOUSE)); pic_set(PIC_MOUSE, 0); }
    }
    scr_last_panel = -1;
    if (mode == UI_TITLE || mode == UI_MAP || mode == UI_CLASS_HOW
        || mode == UI_WORLD) {
        pic_set(PIC_SCREEN, 0);
        return;
    }
    if (scr_present_mode == mode && g_revision == chargen_revision() && play_pic(PIC_SCREEN)) {
        return;
    }
    scr_present_mode = mode;
    g_revision = chargen_revision();
    if (!scr_buf) {
        scr_buf = (df_u8 *)mem_keep(CANVAS_BYTES);
    }
    if (!scr_buf) {
        return;
    }
    who = character_state();
    if (mode == UI_LOAD) {
        gfall_screen_cover_screen(scr_files_art.pixels, scr_files_art.width, scr_files_art.height);
    } else if (mode == UI_RACE) {
        text = words_state(chargen_text_id());
        scr_paint_parchment(text, 1, 1, 3, 4);
    } else if (mode == UI_GENDER) {
        text = words_state(2200);
        scr_paint_parchment(text, 1, 1, 6, 7);
    } else if (mode == UI_CLASS_LIST) {
        scr_paint_class_list();
    } else if (mode == UI_CLASS_YES) {
        text = words_state(chargen_text_id());
        scr_paint_parchment(text, 1, 1, 3, 4);
    } else if (mode == UI_QUESTIONS) {
        if (scr_have_chgn) {
            gfall_screen_cover_screen(scr_chgn.pixels, scr_chgn.width, scr_chgn.height);
        } else {
            scr_lay_map();
        }
        scr_paint_question();
    } else if (mode == UI_MAKER) {
        scr_paint_custom();
    } else if (mode == UI_BG_HOW) {
        scr_lay_map();
        if (scr_have_butn2) {
            gfall_screen_blit_ix(scr_butn2.x, scr_butn2.y, scr_butn2.pixels, scr_butn2.width, scr_butn2.height, 0);
        }
    } else if (mode == UI_BIOG) {
        scr_paint_biography();
    } else if (mode == UI_REPUTE) {
        char plain[512];
        log_format(plain, sizeof(plain),
            "Your reputation has changed as follows:\nCommoners: %d\nMerchants: %d\nScholars: %d\nNobility: %d\nUnderworld: %d",
            who->reputation[0], who->reputation[1], who->reputation[2], who->reputation[3], who->reputation[4]);
        scr_paint_parchment(plain, 0, 0, 0, 0);
    } else if (mode == UI_NAME) {
        scr_paint_sheet(0);
        gfall_screen_text_at(80, 5, who->name);
        gfall_screen_text_at(80 + smallfont_width(&scr_font, who->name), 5, "_");
    } else if (mode == UI_FACE) {
        scr_paint_sheet(1);
        scr_ensure_faces(who->race, who->female);
        scr_paint_portrait(who->face);
    } else if (mode == UI_ATTR) {
        scr_paint_sheet(2);
        scr_paint_attributes(0);
    } else if (mode == UI_SKILL) {
        scr_paint_sheet(3);
        scr_paint_skills();
    } else if (mode == UI_SUMMARY) {
        scr_paint_sheet(4);
        scr_ensure_faces(who->race, who->female);
        scr_paint_portrait(who->face);
        gfall_screen_text_at(80, 5, who->name);
        scr_paint_attributes(1);
        scr_paint_skills();
        scr_paint_reflex(1);
    } else if (mode == UI_REFLEX) {
        scr_paint_sheet(5);
        scr_paint_reflex(0);
    } else {
        scr_lay_map();
    }
    if (chargen_notice()[0]) {
        char lines[16][96];
        int n, x, y, cols, rows, ty;
        n = scr_take_lines(chargen_notice(), lines, 16);
        gfall_screen_paper_box(lines, n, 0, &x, &y, &cols, &rows, &ty);
        gfall_screen_lay_paper(x, y, cols, rows);
        gfall_screen_paint_lines(lines, n, 1, x, ty, 146);
    }
    kind = screen_kind(mode);
    scr_publish(kind);
}

int gfall_talk_width(const char *text)
{
    return smallfont_width(&scr_font, text);
}

int gfall_text_width(const char *text)
{
    int n;

    if (scr_font.bytes) { return gfall_talk_width(text); }
    for (n = 0; text[n]; n++) { }
    return n * 6;
}

df_u8 *gfall_screen_pixels(void) { return scr_buf; }
const SmallFont *gfall_screen_font(void) { return &scr_font; }
const df_u8 *gfall_screen_art_palette(void) { return scr_art_rgb; }
int gfall_screen_have_art_palette(void) { return scr_have_art_rgb; }
int gfall_screen_paper_ready(void) { return scr_spop && scr_buttons; }

int gfall_screen_prepare_pixels(void)
{
    if (!scr_buf) { scr_buf = (df_u8 *)mem_keep(CANVAS_BYTES); }
    return scr_buf != 0;
}

void gfall_screen_clear_composition(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        if (g_comp[i]) { pic_free(g_comp[i]); g_comp[i] = 0; }
    }
}

void gfall_screen_copy_map(const df_u8 *pixels)
{
    if (gfall_screen_prepare_pixels()) { mem_copy(scr_buf, pixels, CANVAS_BYTES); }
    scr_screen_kind = 1;
}

void gfall_screen_attribute_arrows(int x, int y)
{
    gfall_screen_blit_ix(x,y,scr_attr_arrows.pixels,scr_attr_arrows.width,scr_attr_arrows.height,1);
}

void gfall_screen_load_rest(void)
{
    char file[20];
    int i;

    for (i = 0; i < 3; i++) {
        log_format(file,sizeof(file),"REST%02dI0.IMG",i);
        img_load(file,&g_rest_art[i]);
    }
}
