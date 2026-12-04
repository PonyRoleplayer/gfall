#include "callbacks.h"
#include "internal.h"
#include "game/dagger/play/ui/canvas.h"

#include "game/dagger/play/character/chargen.h"

#ifndef DF_HOST
#endif

#include "screenparts.h"
/*
 * Character creation's screens (split from screen.c on 2026-11-29): the confirms on parchment, the class list, the biography's questions, the faces, the summary sheet with its
 * attributes and skills, the custom class's pages and the reflexes.
 */
static int g_faces_sex;

/* Race, gender and class confirms: TEXT.RSC on SPOP, BUTTONS.RCI under it. */
void scr_paint_parchment(const char *text, int centered, int buttons, int left_frame, int right_frame)
{
    char lines[16][96];
    int n;
    int x0;
    int y0;
    int cols;
    int rows;
    int text_y;

    n = scr_take_lines(text, lines, 16);
    if (n < 1) {
        n = 1;
        lines[0][0] = 0;
    }
    chargen_set_lines(n);
    gfall_screen_paper_box(lines, n, buttons, &x0, &y0, &cols, &rows, &text_y);
    scr_lay_map();
    gfall_screen_lay_paper(x0, y0, cols, rows);
    gfall_screen_paint_lines(lines, n, centered, x0, text_y, 146);
    if (buttons) {
        int by;

        by = chargen_choice_y();
        gfall_screen_lay_button(left_frame, CHOICE_X0, by);
        gfall_screen_lay_button(right_frame, CHOICE_X1, by);
    }
}

/* picklist_update_thumb/picklist_draw, including the original bevel colours. */
static void paint_scrollbar(int top, int count)
{
    int y, h, row, col, ink;
    chargen_scroll_thumb(top, count, &y, &h);
    for (row = 0; row < h; row++) {
        for (col = 0; col < 5; col++) {
            ink = col == 0 || row == h - 1 ? 123 : (col == 4 || row == 0 ? 112 : 114);
            gfall_screen_put_px(241 + col, y + row, ink);
        }
    }
}

void scr_paint_class_list(void)
{
    int i;
    int top;
    int sel;
    int shown;

    scr_lay_map();
    if (scr_have_pick) {
        gfall_screen_blit_ix(scr_pick.x, scr_pick.y, scr_pick.pixels, scr_pick.width, scr_pick.height, 0);
    }
    top = chargen_list_top();
    sel = chargen_list_sel();
    paint_scrollbar(top, LIST_N);
    shown = LIST_VIS;
    for (i = 0; i < shown; i++) {
        int row;
        const char *name;
        int ink;

        row = top + i;
        if (row >= LIST_N) {
            break;
        }
        if (row == 18) {
            name = "Custom";
        } else {
            const ClassInfo *klass;

            klass = class_at(row);
            name = klass ? klass->name : "";
        }
        ink = row == sel ? 244 : 146;
        /* picklist_draw: shadow one down-right, then the line at x+1, y starting at 1. */
        smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, LIST_X + 1, LIST_Y + 1 + i * LIST_ROW, ink, 156, name);
    }
}

void scr_ensure_biog(int klass)
{
    if (klass < 0) {
        klass = 0;
    }
    if (scr_biog_ok && scr_biog_class == klass) {
        return;
    }
    scr_biog_ok = biog_load(klass, &scr_biog);
    scr_biog_class = klass;
}

void scr_paint_biography(void)
{
    int q;
    int i;
    static const int box_x[] = { 10, 160, 10, 160, 10, 160, 10, 160 };
    static const int box_y[] = { 71, 71, 95, 95, 119, 119, 143, 143 };
    const BiogQuestion *question;

    if (scr_have_biog_pic) {
        gfall_screen_cover_screen(scr_biog_pic.pixels, scr_biog_pic.width, scr_biog_pic.height);
    } else {
        scr_lay_map();
    }
    scr_ensure_biog(character_state()->klass == 18 ? nearest_class(18) : character_state()->klass);
    if (!scr_biog_ok) {
        return;
    }
    q = chargen_question();
    if (q < 0 || q >= scr_biog.questions) {
        return;
    }
    question = &scr_biog.question[q];
    smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, 31, 23, 145, 141, question->line[0]);
    smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, 31, 33, 145, 141, question->line[1]);
    for (i = 0; i < question->answers && i < 8; i++) {
        smallfont_draw(&scr_font, scr_buf, CANVAS_W, CANVAS_H, box_x[i] + 21, box_y[i] + 5, 145, 141, question->answer[i].text);
    }
}

void scr_ensure_faces(int race, int female)
{
    char name[16];

    if (race < 0 || race > 7) {
        race = 0;
    }
    female = female ? 1 : 0;
    if (scr_faces_open && scr_faces_race == race && g_faces_sex == female) {
        return;
    }
    if (scr_faces_open) {
        cif_close(&scr_faceset);
        scr_faces_open = 0;
    }
    /* chargen_name_character: face%d%di0.cif, gender then race. */
    name[0] = 'F';
    name[1] = 'A';
    name[2] = 'C';
    name[3] = 'E';
    name[4] = female ? '1' : '0';
    name[5] = (char)('0' + race);
    name[6] = 'I';
    name[7] = '0';
    name[8] = '.';
    name[9] = 'C';
    name[10] = 'I';
    name[11] = 'F';
    name[12] = 0;
    scr_faces_open = cif_open(name, &scr_faceset);
    scr_faces_race = race;
    g_faces_sex = female;
}

/* chargen_draw_face: the CIF frame's own place, shifted into the panel. */
void scr_paint_portrait(int index)
{
    const CifFrame *frame;
    int k;
    int x;
    int y;

    if (!scr_faces_open) {
        return;
    }
    if (index < 0) {
        index = 0;
    }
    if (index >= scr_faceset.n) {
        index = scr_faceset.n - 1;
    }
    frame = cif_frame(&scr_faceset, index);
    if (!frame) {
        return;
    }
    k = frame->y + 16 + frame->h;
    if (k >= 63) {
        k = 16 - (k - 63);
    } else {
        k = 16;
    }
    x = frame->x + 24;
    y = frame->y + k;
    gfall_screen_blit_ix(x, y, frame->pixels, frame->w, frame->h, 1);
}

void scr_paint_sheet(int which)
{
    if (which >= 0 && which < 6 && scr_have_sheet[which]) {
        gfall_screen_cover_screen(scr_sheet[which].pixels, scr_sheet[which].width, scr_sheet[which].height);
    } else {
        gfall_screen_cover_screen(0, 0, 0);
    }
}

/* generate.c/run_0009169B: fields sit at the same coordinates in the summary. */
void scr_paint_attributes(int summary)
{
    CharacterState *who;
    int i;
    int y;

    who = character_state();
    for (i = 0; i < 8; i++) {
        gfall_screen_number_at(24, chargen_attr_y(i) + 20 - scr_font.height, who->attribute[i], 1, 0);
    }
    y = chargen_attr_y(chargen_attr_selected()) + 1;
    gfall_screen_blit_ix(44, y, scr_attr_arrows.pixels, scr_attr_arrows.width, scr_attr_arrows.height, 1);
    gfall_screen_number_at(51, y + 14 - scr_font.height, chargen_attr_pool(), 1, 0);
    if (summary) { return; }
    gfall_screen_number_at(83, 22, who->attribute[ATTR_STR] / 10 - 5, 0, 1);
    gfall_screen_number_at(103, 32, who->attribute[ATTR_STR] * 15 / 10, 0, 0);
    gfall_screen_number_at(112, 49, magicka_state(who->attribute[ATTR_INT], who->class_flags), 0, 0);
    gfall_screen_number_at(121, 71, who->attribute[ATTR_WIL] / 10, 0, 0);
    gfall_screen_number_at(97, 93, who->attribute[ATTR_AGI] / 10 - 5, 0, 1);
    gfall_screen_number_at(101, 110, who->attribute[ATTR_END] / 10 - 5, 0, 1);
    gfall_screen_number_at(122, 120, who->attribute[ATTR_END] / 10 - 5, 0, 1);
}

void scr_paint_skills(void)
{
    CharacterState *who;
    int i;
    int skill;
    int y;

    who = character_state();
    for (i = 0; i < 12; i++) {
        skill = class_skill(who->klass, i);
        if (skill < 0 || skill >= SKILLS) { continue; }
        y = chargen_skill_y(i) + 1;
        gfall_screen_text_at(68, y, skill_name(skill));
        gfall_screen_number_at(192, y, who->skill[skill], 1, 0);
    }
    for (i = 0; i < 3; i++) {
        y = chargen_skill_y(chargen_skill_selected(i));
        gfall_screen_blit_ix(203, y, scr_skill_arrows.pixels, scr_skill_arrows.width, scr_skill_arrows.height, 0);
        gfall_screen_number_at(221, y + 9 - scr_font.height, 6 - chargen_skill_bonus(i), 1, 0);
    }
}

void scr_paint_custom(void)
{
    const ClassInfo *c;
    const Special *s;
    int page, list, kind, param, i, y, top, limit, skill;
    int advance;
    char text[96];

    c = class_at(18);
    if (!c) { scr_lay_map(); return; }
    page = chargen_maker_page();
    list = chargen_maker_list();
    kind = chargen_maker_kind();
    gfall_screen_cover_screen(scr_custom_screen[0].pixels, CANVAS_W, CANVAS_H);
    if (page == 6) {
        gfall_screen_blit_ix(39, 5, scr_custom_screen[3].pixels, scr_custom_screen[3].width, scr_custom_screen[3].height, 0);
    } else if (page == 2 || page == 3 || page == 4 || page == 5) {
        gfall_screen_blit_ix(0, 0, scr_custom_screen[1].pixels, scr_custom_screen[1].width, scr_custom_screen[1].height, 0);
        if (!list) { gfall_screen_blit_ix(0, 0, scr_custom_screen[2].pixels, scr_custom_screen[2].width, scr_custom_screen[2].height, 0); }
    }
    if (page == 0 || page == 7 || page == 1 || page == 4 || page == 5) {
        gfall_screen_text_at(94, 5, c->name);
        if (page == 7) { gfall_screen_text_at(94 + smallfont_width(&scr_font, c->name), 5, "_"); }
        for (i = 0; i < 8; i++) {
            gfall_screen_number_at(24, chargen_attr_y(i) + 20 - scr_font.height, c->attribute[i], 1, 0);
        }
        y = chargen_attr_y(chargen_attr_selected()) + 1;
        gfall_screen_blit_ix(44, y, scr_attr_arrows.pixels, scr_attr_arrows.width, scr_attr_arrows.height, 1);
        gfall_screen_number_at(51, y + 14 - scr_font.height, chargen_attr_pool(), 1, 0);
        for (i = 0; i < 12; i++) {
            gfall_screen_text_at(68, chargen_skill_y(i) + 1, skill_name(class_skill(18, i)));
        }
        gfall_screen_number_at(286, 55, c->hp_per_level, 1, 0);
        advance = c->advancement;
        y = advance >= 65536 ? 115 - (advance - 65536) * 69 / 262144 : 115 + (65536 - advance) * 69 / 65536;
        if (y < 46) { y = 46; } if (y > 175) { y = 175; }
        gfall_screen_blit_ix(219, y, scr_dagger.pixels, scr_dagger.width, scr_dagger.height, 1);
    }
    if (page == 2 || page == 3) {
        for (i = 0; i < chargen_special_count(list); i++) {
            kind = chargen_special_kind(list, i); param = chargen_special_param(list, i);
            s = special_state(list, kind);
            gfall_screen_text_at(5, 33 + i * 20, s->name);
            gfall_screen_text_at(5, 42 + i * 20, s->choice[param]);
        }
    } else if (page == 6) {
        int total, value, x, yy, h, start;
        total = 0;
        for (i = 0; i < 5; i++) {
            value = chargen_maker_reputation(i);
            total += value;
            h = (value < 0 ? -value : value) * 5;
            start = value > 0 ? 81 - h : 82;
            for (yy = start; yy < start + h; yy++) {
                for (x = 42 + i * 33; x <= 46 + i * 33; x++) { gfall_screen_put_px(x, yy, value > 0 ? 197 : 246); }
            }
            gfall_screen_number_at(58 + i * 33, 149, value, 1, 0);
        }
        gfall_screen_number_at(105, 179, -total, 1, 0);
    } else if (page == 1 || page == 4 || page == 5) {
        if (scr_have_pick) { gfall_screen_blit_ix(scr_pick.x, scr_pick.y, scr_pick.pixels, scr_pick.width, scr_pick.height, 0); }
        top = chargen_maker_top();
        limit = page == 4 ? 11 : (page == 5 ? special_state(list, kind)->count : 0);
        if (page == 1) { while (chargen_maker_skill(limit) >= 0) { limit++; } }
        paint_scrollbar(top, limit);
        for (i = 0; i < 9 && top + i < limit; i++) {
            if (page == 1) {
                skill = chargen_maker_skill(top + i);
                df_copy(text, skill_name(skill), sizeof(text));
            } else if (page == 4) {
                df_copy(text, special_state(list, top + i)->name, sizeof(text));
            } else {
                df_copy(text, special_state(list, kind)->choice[top + i], sizeof(text));
            }
            gfall_screen_text_at(86, 63 + i * 8, text);
        }
    }
}

void scr_paint_question(void)
{
    /* Process-lived scratch, used only by this single-threaded composer.
     * Automatic storage was inlined into seam_present: its 15 KB frame
     * skipped Win98's stack guard page even on the title's early return. */
    static df_u8 strip[320 * 48];
    const char *text;
    char line[160];
    int i;
    int y;

    mem_zero(strip, sizeof(strip));
    text = question_text(chargen_question_number());
    y = -chargen_question_scroll();
    while (*text) {
        i = 0;
        while (*text && *text != '\n') {
            if (i < (int)sizeof(line) - 1) { line[i++] = *text; }
            text++;
        }
        line[i] = 0;
        if (*text) { text++; }
        smallfont_draw(&scr_font, strip, 320, 48, 20, y, 255, -1, line);
        y += QUESTION_LINE_H;
    }
    gfall_screen_blit_ix(0, 135, strip, 320, 48, 0);
}

void scr_paint_reflex(int summary)
{
    int r;
    int x;
    int y;

    r = character_state()->reflexes;
    x = summary ? 246 : 127;
    y = (summary ? 95 : 148) + r * 9;
    if (scr_reflex.pixels) {
        gfall_screen_blit_ix(x, y, scr_reflex.pixels + r * 66 * 9, 66, 9, 0);
    }
    if (!summary) {
        char lines[16][96];
        int n, x0, y0, cols, rows, ty, shift;
        n = scr_take_lines(words_state(307), lines, 16);
        gfall_screen_paper_box(lines, n, 0, &x0, &y0, &cols, &rows, &ty);
        /* generate.c anchors kind-4 help at y=125 (D_00195F34).
         * Preserve the selector/OK underneath instead of drawing naked text. */
        shift = 125 - rows * 22 - y0;
        gfall_screen_lay_paper(x0, y0 + shift, cols, rows);
        gfall_screen_paint_lines(lines, n, 1, x0, ty + shift, 145);
    }
}
