#include "game/dagger/play/items/possessions.h"

#include "game/dagger/formats/faces.h"
#include "game/dagger/play/people/names.h"

#include "screen.h"
#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "pages.h"
/*
 * The pages of meeting someone (split from possessions.c on 2026-11-29): the talk window, a shopkeeper's or a guild's service panel, and the transport list.
 */
static char g_talk_name[NAME_MAX];
static df_u8 g_talk_face[FACE_W * FACE_H];
static int g_talk_face_ok;

/*
 * The talk window (talk_draw, src/lifted/talk.c 282): TALK01I0.IMG is the whole screen, TALK02I0.IMG the four tabs
 * greyed (drawn at 4,26) and TALK03I0.IMG the two lit ways of asking, 107 x 10 each. In "where is" the selected tab is
 * put back from the base picture. The name sits centred at 213,53, the face at 119,65, the tone's button is filled,
 * the list runs from y = 71 in 7-pixel rows, the question is at 125,10 and the log at 190,66 (18 rows).
 */
void paint_talk(void)
{
    const TalkWin *t;
    ImgPicture base, grey, lit;
    char name[NAME_MAX];
    int i, row, x, y, w;
    const short *b;

    t = talkwin_state();
    gfall_screen_cover_screen(0, 0, 0);
    if (page_img("TALK01I0.IMG", &base)) { gfall_screen_blit_ix(base.x, base.y, base.pixels, base.width, base.height, 0); }
    df_copy(name, g_talk_name, (int)sizeof(name));
    w = smallfont_width(gfall_screen_font(), name);
    smallfont_draw(gfall_screen_font(), gfall_screen_pixels(), CANVAS_W, CANVAS_H, 213 - w / 2, 53, 145, 156, name);
    if (g_talk_face_ok) { gfall_screen_blit_ix(119, 65, g_talk_face, FACE_W, FACE_H, 0); }
    b = talkwin_button(TB_POLITE + t->tone);
    gfall_screen_fill_box(b[0], b[1], b[2] - b[0] + 1, b[3] - b[1] + 1, 244);
    if (page_img("TALK02I0.IMG", &grey)) { gfall_screen_blit_ix(4, 26, grey.pixels, grey.width, grey.height, 0); }
    if (t->mode != 0 && base.width == 320) {
        b = talkwin_button(TB_PLACES + t->tab);
        for (y = b[1]; y <= b[3]; y++) {
            for (x = b[0]; x < b[0] + 107; x++) { gfall_screen_put_px(x, y, base.pixels[y * 320 + x]); }
        }
    }
    if (page_img("TALK03I0.IMG", &lit)) {
        b = talkwin_button(t->mode);
        for (y = b[1]; y <= b[3]; y++) {
            for (x = 0; x < 107; x++) {
                int sy;

                sy = t->mode * 10 + (y - b[1]);
                if (sy < lit.height) { gfall_screen_put_px(b[0] + x, y, lit.pixels[sy * lit.width + x]); }
            }
        }
    }
    /* Clip the scrolling list to the text column, including the glyph shadows. */
    {
        static df_u8 pixels[TW_LIST_WIDTH * TW_CATEGORY_ROWS * 7];
        int rows, height;

        rows = t->mode == 1 && t->tab == 0 && t->categories ? TW_CATEGORY_ROWS : TW_LIST_ROWS;
        height = rows * 7;
        for (y = 0; y < height; y++) {
            mem_copy(pixels + y * TW_LIST_WIDTH, gfall_screen_pixels() + (71 + y) * 320 + 6, TW_LIST_WIDTH);
        }
        for (i = t->top, row = 0; i < t->count && row < rows; i++, row++) {
            TwItem item;
            int ink;

            if (!talkwin_item(i, &item)) { break; }
            if (item.value < 0 && t->mode == 1) { ink = 96; }
            else if ((t->mode == 1 && t->tab == 0 && t->categories ? item.value : i) == t->row) { ink = 244; }
            else { ink = 145; }
            smallfont_draw(gfall_screen_font(), pixels, TW_LIST_WIDTH, height, t->scroll_x, row * 7, ink, 156, item.text);
        }
        for (y = 0; y < height; y++) {
            mem_copy(gfall_screen_pixels() + (71 + y) * 320 + 6, pixels + y * TW_LIST_WIDTH, TW_LIST_WIDTH);
        }
    }
    for (i = 0; i < t->question_count; i++) {
        smallfont_draw(gfall_screen_font(), gfall_screen_pixels(), CANVAS_W, CANVAS_H, 125, 10 + i * 7, 145, 156, t->question[i]);
    }
    for (row = 0; row < TW_ANSWER_ROWS && t->answer_scroll + row < t->answer_count; row++) {
        const char *line;

        i = t->answer_scroll + row;
        line = t->answer[i];
        while (*line == ' ') { line++; }
        smallfont_draw(gfall_screen_font(), gfall_screen_pixels(), CANVAS_W, CANVAS_H, 190, 66 + row * 7, t->asked[i] ? 96 : 145, 156, line);
    }
}

/* A shopkeeper's panel (repair_menu_frame, service_menu_frame): REPR01I0.IMG or GNRC01I0.IMG over the world; the service row's word at 159,70. */
void paint_service(void)
{
    ImgPicture panel;
    const Possessions *view;

    view = possessions_state();
    gfall_screen_cover_screen(0, 0, 0);
    if (page_img(view->service == SERVICE_REPAIR ? "REPR01I0.IMG" : view->service == SERVICE_TAVERN ? "TVRN00I0.IMG" : view->service == SERVICE_COVEN ? "DAED00I0.IMG" : view->service == SERVICE_GUILD ? guild_picture(view->service_member) : "GNRC01I0.IMG", &panel)) {
        gfall_screen_blit_ix(panel.x, panel.y, panel.pixels, panel.width, panel.height, 0);
    }
    if (view->service == SERVICE_GUILD) {
        gfall_screen_centered_text(159, 71, view->service_label, 145);
    } else if (view->service != SERVICE_REPAIR && view->service != SERVICE_TAVERN && view->service != SERVICE_COVEN) {
        gfall_screen_centered_text(159, 70, view->service == SERVICE_BANK ? "Banking" : "Sell", 145);
    }
}

void paint_transport(void)
{
    ImgPicture panel, disabled;
    unsigned enabled = possessions_state()->transport_enabled;
    int i, row_height;

    gfall_screen_cover_screen(0, 0, 0);
    if (!page_img("MOVE00I0.IMG", &panel)) { return; }
    gfall_screen_blit_ix(panel.x, panel.y, panel.pixels, panel.width, panel.height, 0);
    if (!page_img("MOVE01I0.IMG", &disabled) || disabled.height % TRANSPORT_EXIT) { return; }
    row_height = disabled.height / TRANSPORT_EXIT;
    for (i = 0; i < TRANSPORT_EXIT; i++) {
        const short *r = possessions_transport_rect(i);

        if (!(enabled & (1u << i))) {
            gfall_screen_blit_ix(r[0], r[1], disabled.pixels + i * disabled.width * row_height, disabled.width, row_height, 0);
        }
    }
}

void gfall_screen_talk_name(const char *name)
{
    df_copy(g_talk_name, name, (int)sizeof(g_talk_name));
}

void gfall_screen_talk_face(int archive, int record)
{
    g_talk_face_ok = faces_read(faces_of_flat(archive, record), g_talk_face);
}
