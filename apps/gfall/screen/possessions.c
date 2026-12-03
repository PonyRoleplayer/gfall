#include "game/dagger/play/items/possessions.h"

#include "engine/core/log.h"

#include "game/dagger/play/character/chargen.h"

#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "pages.h"
/*
 * The possessions pages' presenter (split on 2026-11-29: this file decides when a page is painted again and paints what lies over any page, the notices, lists and questions; pageart.c
 * keeps a page's art, doll.c paints the doll and the items, packpages.c, bookpages.c, talkpages.c and makerpages.c paint the pages themselves, hudmarks.c the marks on the world's HUD;
 * pages.h is what they share).
 */
static int g_possession_page;
static unsigned g_possession_revision;
/* The controllers own input and records; this adapter paints original assets. */

/* Words filled into lines no wider than width pixels, a word never split; how many lines. */
int wrap_with(const SmallFont *font, const char *text, char lines[][96], int most, int width)
{
    char test[96];
    int rows, len, word, i;

    rows = 0;
    lines[0][0] = 0;
    while (*text && rows < most) {
        while (*text == ' ') { text++; }
        for (word = 0; text[word] && text[word] != ' '; word++) { }
        len = 0;
        while (lines[rows][len]) { len++; }
        for (i = 0; i < len; i++) { test[i] = lines[rows][i]; }
        if (len) { test[len++] = ' '; }
        for (i = 0; i < word && len < 94; i++) { test[len++] = text[i]; }
        test[len] = 0;
        if (lines[rows][0] && smallfont_width(font,test) > width) {
            if (++rows >= most) { rows = most - 1; break; }
            lines[rows][0] = 0;
            continue;
        }
        for (i = 0; i <= len; i++) { lines[rows][i] = test[i]; }
        text += word;
    }
    return lines[rows][0] ? rows + 1 : rows;
}

/* The first tab of a string, or 0 (the exe has no C runtime: no strchr). */
char *find_tab(const char *text)
{
    for (; *text; text++) { if (*text == '\t') { return (char *)text; } }
    return 0;
}

int wrap_words(const char *text, char lines[][96], int most, int width)
{
    return wrap_with(gfall_screen_font(), text, lines, most, width);
}

void blit_stride(int x, int y, const df_u8 *src, int stride, int w, int h)
{
    int row, col;
    for (row = 0; row < h; row++) { for (col = 0; col < w; col++) { gfall_screen_put_px(x+col,y+row,src[row*stride+col]); } }
}

int gfall_screen_present_possessions(void)
{
    const Possessions *view;
    MemHeap *heap, *was;
    char line[160];
    view = possessions_state();
    /* Another page, or none: the art of the one before goes. */
    if (view->page != g_possession_page) { page_art_drop(); }
    if (!view->page) { g_possession_page = 0; return 0; }
    item_marks_frame(view->page == VIEW_INVENTORY, view->page == VIEW_INVENTORY && view->trade == MARKET_BUY);
    if (g_possession_page == view->page && g_possession_revision == view->revision && item_marks_still() && play_pic(PIC_SCREEN)) { return 1; }
    g_possession_page = view->page; g_possession_revision = view->revision; item_marks_note();
    if (!gfall_screen_prepare_pixels()) { return 1; }
    heap = mem_heap_new();
    if (!heap) { return 1; }
    /* The keeping stopped during the last repaint (a table or the byte budget filled): start it again from nothing. */
    if (page_art_full()) { page_art_drop(); }
    was = mem_heap_use(heap); page_repaint_begin();
    item_marks_clear();
    if (view->page == VIEW_INVENTORY) { paint_inventory(); }
    else if (view->page == VIEW_SHEET) { paint_character_sheet(); }
    else if (view->page == VIEW_SPELLS) { paint_spellbook(); }
    else if (view->page == VIEW_MESSAGE) { gfall_screen_cover_screen(0,0,0); }
    else if (view->page == VIEW_BANK) { paint_bank(); }
    else if (view->page == VIEW_TALK) { paint_talk(); }
    else if (view->page == VIEW_SERVICE) { paint_service(); }
    else if (view->page == VIEW_TRANSPORT) { paint_transport(); }
    else if (view->page == VIEW_POTION) { paint_potion_maker(); }
    else if (view->page == VIEW_SPELLSHOP) { paint_spellshop(); }
    else if (view->page == VIEW_MAKER) { paint_maker(); }
    else if (view->page == VIEW_ITEMMAKER) { paint_item_maker(); }
    else if (view->page == VIEW_COURT) {
        /* cort01i0.img fills the screen once a court sits; the offer to surrender is over the world. */
        ImgPicture court;
        gfall_screen_cover_screen(0,0,0);
        if (view->court.open && page_img("CORT01I0.IMG",&court)) { gfall_screen_blit_ix(court.x,court.y,court.pixels,court.width,court.height,0); }
    }
    else if (view->page == VIEW_LOGBOOK) { paint_logbook(); }
    else { paint_readable_book(); }
    if (view->notice[0] && view->painting) { paint_painting(view->painting-1,view->notice); }
    else if (view->notice[0]) {
        char lines[NOTICE_LINES+1][96];
        int count, shown, x, y, cols, rows, ty;
        count = notice_lines(view->notice,view->notice_page*NOTICE_LINES,lines,NOTICE_LINES);
        shown = count-view->notice_page*NOTICE_LINES;
        if (shown > NOTICE_LINES) { shown = NOTICE_LINES; }
        if (count > NOTICE_LINES) {
            log_format(lines[shown++],96,"Page %d/%d  PgUp/PgDn",view->notice_page+1,(count+NOTICE_LINES-1)/NOTICE_LINES);
        }
        gfall_screen_paper_box(lines,shown,0,&x,&y,&cols,&rows,&ty);
        gfall_screen_lay_paper(x,y,cols,rows);
        if (find_tab(view->notice)) {
            /* The Affiliations box: a name, then the rank at its column (the first line, the header, in its own colour). */
            int k;

            for (k = 0; k < shown; k++) {
                char *tab = find_tab(lines[k]);
                int ink = k == 0 ? AFFILIATION_HEADER_INK : 146;

                if (tab) { *tab = 0; }
                smallfont_draw(gfall_screen_font(),gfall_screen_pixels(),CANVAS_W,CANVAS_H,x+8,ty+k*7,ink,156,lines[k]);
                if (tab) { smallfont_draw(gfall_screen_font(),gfall_screen_pixels(),CANVAS_W,CANVAS_H,x+8+AFFILIATION_RANK_X,ty+k*7,ink,156,tab+1); }
            }
        } else {
            gfall_screen_paint_lines(lines,shown,1,x,ty,146);
        }
    }
    if (view->prompt == PROMPT_LIST && !view->list_ships) {
        /* list_popup_open_strings (support.c): PICK00I0.IMG, the rows from the top shown, the row under the pointer in the selected ink, the arrows' track and a thumb in the bar. */
        ImgPicture frame;
        int k, shown, thumb, y;

        if (page_img("PICK00I0.IMG",&frame)) { gfall_screen_blit_ix(frame.x,frame.y,frame.pixels,frame.width,frame.height,0); }
        shown = view->list_count < LIST_SHOWN ? view->list_count : LIST_SHOWN;
        for (k = 0; k < shown; k++) {
            smallfont_draw(gfall_screen_font(),gfall_screen_pixels(),CANVAS_W,CANVAS_H,POPUP_X+1,POPUP_Y+1+k*POPUP_ROW,view->list_top+k == view->list_hover ? POPUP_SELECTED_INK : POPUP_INK,156,view->list[view->list_top+k]);
        }
        if (view->list_count > shown) {
            thumb = POPUP_BAR_H*shown/view->list_count; if (thumb < POPUP_BAR_W) { thumb = POPUP_BAR_W; }
            y = POPUP_BAR_Y+(POPUP_BAR_H-thumb)*view->list_top/(view->list_count-shown);
            gfall_screen_fill_box(POPUP_ARROW_X,y,POPUP_BAR_W,thumb,114); gfall_screen_outline(POPUP_ARROW_X,y,POPUP_BAR_W,thumb,123);
        }
    } else if (possessions_parchment_ask()) {
        char lines[ASK_LINES][96];
        int first = view->offer_page * ASK_LINES;
        int count = notice_lines(view->offer, first, lines, ASK_LINES);
        int shown = count - first;
        int more = shown > ASK_LINES;
        int x, y, cols, rows, ty, by, offset, button;

        if (more) { shown = ASK_LINES; }
        if (shown < 1) { lines[0][0] = 0; shown = 1; }
        gfall_screen_paper_box(lines, shown, 1, &x, &y, &cols, &rows, &ty);
        offset = possessions_ask_offset(shown);
        y += offset; ty += offset;
        /* msgbox_render: the box is the text's size and centred (at least two tiles each way), the buttons four below the text. */
        if (gfall_screen_paper_ready()) { gfall_screen_lay_paper(x,y,cols,rows); }
        else { gfall_screen_fill_box(x,y,cols*22,rows*22,45); gfall_screen_outline(x,y,cols*22,rows*22,145); }
        gfall_screen_paint_lines(lines,shown,1,x,ty,146);
        by = box_button_y(shown) + offset;
        if (count > ASK_LINES) {
            log_format(line,sizeof(line),"Page %d/%d  PgUp/PgDn",view->offer_page+1,(count+ASK_LINES-1)/ASK_LINES);
            gfall_screen_centered_text(160,by+CHOICE_H+1,line,146);
        }
        button = view->page == VIEW_COURT ? view->court_button : 3;
        if (more || !gfall_screen_lay_button(button,CHOICE_X0,by)) {
            gfall_screen_centered_text(CHOICE_X0+CHOICE_W/2,by+4,more ? "Next" : view->yes,145);
        }
        if (more ? view->offer_page != 0 : !gfall_screen_lay_button(button+1,CHOICE_X1,by)) {
            gfall_screen_centered_text(CHOICE_X1+CHOICE_W/2,by+4,more ? "Back" : view->no,145);
        }
    } else if (view->prompt == PROMPT_OFFER || view->prompt == PROMPT_ASK) {
        /* msgbox_yes_no_rsc: the shopkeeper's words over a box, Accept and Reject under them. */
        char wrapped[10][96];
        int rows, k;

        rows = wrap_words(view->offer,wrapped,6,176);
        if (gfall_screen_paper_ready()) {
            /* msgbox_show_string: the words on SPOP's parchment, the Yes and No pictures of BUTTONS.RCI under them (the pointer's regions are the buttons' own). */
            gfall_screen_lay_paper(61,34,9,5);
            gfall_screen_lay_button(3,112,117); gfall_screen_lay_button(4,176,117);
        } else { gfall_screen_fill_box(68,40,184,96,45); gfall_screen_outline(68,40,184,96,145); }
        /* The shopkeeper's words on the parchment, in the paper boxes' ink (they were the paler 145, and hard to read). */
        for (k = 0; k < rows; k++) { gfall_screen_centered_text(160,44+k*10,wrapped[k],CANVAS_INK); }
        if (!gfall_screen_paper_ready()) {
            gfall_screen_centered_text(117,121,"Accept",145);
            gfall_screen_centered_text(203,121,"Reject",145);
        }
    } else if (view->prompt && view->prompt != PROMPT_AMOUNT && view->prompt != PROMPT_LIST) {
        const char *prompt;
        prompt = view->prompt == PROMPT_GOLD ? "How much gold?" : view->prompt == PROMPT_NAME ? "Name thyself" :
                 view->prompt == PROMPT_SPELL_NAME ? "Enter spell name" :
                 view->prompt == PROMPT_ANSWER ? "Your answer:" : (view->prompt == PROMPT_NUMBER || view->prompt == PROMPT_STACK) ? view->offer :
                 "Enter new page:";
        if (gfall_screen_paper_ready()) {
            /* The prompt on the parchment, the typed line under the words, the Yes and No pictures at the bottom. */
            gfall_screen_lay_paper(61,34,9,5);
            gfall_screen_lay_button(3,112,117); gfall_screen_lay_button(4,176,117);
        } else { gfall_screen_fill_box(68,65,184,75,45); gfall_screen_outline(68,65,184,75,145); }
        /* The words are fitted to the parchment's width, a few rows centred where the one line stood. */
        {
            char wrapped[3][96];
            int rows, k, top;

            rows = wrap_words(prompt,wrapped,3,170);
            top = (gfall_screen_paper_ready() ? 56 : 75) - (rows - 1) * 5;
            for (k = 0; k < rows; k++) { gfall_screen_centered_text(160,top + k * 10,wrapped[k],CANVAS_INK); }
        }
        log_format(line,sizeof(line),"%s_",view->input); gfall_screen_centered_text(160,gfall_screen_paper_ready() ? 84 : 96,line,CANVAS_INK);
        if (!gfall_screen_paper_ready()) { gfall_screen_centered_text(117,121,"Accept",145); gfall_screen_centered_text(203,121,"Reject",145); }
    }
    page_repaint_end();
    mem_heap_use(was); mem_heap_delete(heap);
    gfall_screen_publish_surface(1,(view->page == VIEW_SPELLS && !view->underlay) || view->page == VIEW_MESSAGE || view->page == VIEW_TRANSPORT || view->page == VIEW_BANK || view->page == VIEW_TALK || view->page == VIEW_POTION || view->page == VIEW_SPELLSHOP || view->page == VIEW_MAKER || view->page == VIEW_ITEMMAKER || (view->page == VIEW_COURT && !view->court.open));
    return 1;
}

void gfall_screen_reset_possessions(void) { g_possession_page = 0; page_art_drop(); }
