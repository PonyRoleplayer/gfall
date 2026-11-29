#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/quests/quest.h"

#include "engine/core/log.h"

#include "internal.h"
#include "pages.h"
/*
 * The pages that are read (split from possessions.c on 2026-11-29): the logbook, a book or a letter, and a painting with its caption.
 */
static int book_line_width(const SmallFont *font, const char *text)
{
    char glyph[2];
    int width;
    width = 0; glyph[1] = 0;
    for (; *text; text++) {
        glyph[0] = *text;
        width += *text == ' ' ? df_ru16(font->bytes) : smallfont_width(font,glyph);
    }
    return width;
}

static void flush_book_line(char *line, int *used, int *x, int y, int centered, int font, int ink)
{
    char glyph[2];
    int left, i;
    const SmallFont *face;
    face = &page_book_font[font];
    if (!face->bytes) { *used = 0; return; }
    line[*used] = 0;
    left = centered ? 160-book_line_width(face,line)/2 : *x;
    glyph[1] = 0;
    for (i = 0; i < *used; i++) {
        glyph[0] = line[i];
        if (line[i] == ' ') { left += df_ru16(face->bytes); }
        else {
            smallfont_draw(face,gfall_screen_pixels(),320,181,left,y,ink,156,glyph);
            left += smallfont_width(face,glyph);
        }
    }
    *used = 0;
}

/*
 * The logbook (logbook_draw, logbook.c): LGBK00I0.IMG is the whole screen; the entries from the first shown are drawn in font 4 from x 30, y 25, each wrapped to the book's width, an entry ended by a
 * blank line, until y passes 160 (no clip and no "more" mark). Default colour 146. The notes page draws the copied text the same way.
 */
#define LOGBOOK_FONT 4
#define LOGBOOK_X 30
#define LOGBOOK_Y 25
#define LOGBOOK_LAST_Y 160
#define LOGBOOK_WIDTH 240
#define LOGBOOK_INK 146
#define LOGBOOK_ROWS 24
void paint_logbook(void)
{
    static ImgPicture picture;
    static char text[NOTICE_MAX], lines[LOGBOOK_ROWS][96];
    const Possessions *view;
    const SmallFont *face;
    int entry, rows, k, y, height;

    view = possessions_state();
    gfall_screen_cover_screen(0,0,0);
    if (page_img("LGBK00I0.IMG",&picture)) { gfall_screen_blit_ix(picture.x,picture.y,picture.pixels,picture.width,picture.height,0); }
    face = &page_book_font[LOGBOOK_FONT];
    if (!face->bytes) { return; }
    height = face->height;
    y = LOGBOOK_Y;
    for (entry = view->logbook_first; entry < view->logbook_count && y <= LOGBOOK_LAST_Y; entry++) {
        if (view->logbook_view == LOGBOOK_NOTES) { df_copy(text, notes_entry(entry), (int)sizeof(text)); }
        else if (view->logbook_view == LOGBOOK_FINISHED) { if (!logbook_finished_entry(entry, text, (int)sizeof(text))) { break; } }
        else if (!logbook_entry(entry, text, (int)sizeof(text))) { break; }
        rows = wrap_with(face, text, lines, LOGBOOK_ROWS, LOGBOOK_WIDTH);
        for (k = 0; k < rows && y <= LOGBOOK_LAST_Y; k++, y += height) {
            smallfont_draw(face,gfall_screen_pixels(),320,181,LOGBOOK_X,y,LOGBOOK_INK,156,lines[k]);
        }
        /* An empty entry (the notes' one-space separator) is eight pixels; any other ends on a blank line. */
        y += rows ? height : 8;
    }
}

void paint_readable_book(void)
{
    const BookInfo *book;
    const df_u8 *bytes;
    char line[256];
    int at, used, x, y, font, ink, center, token, height;
    book = reading_state(); bytes = book->page;
    gfall_screen_cover_screen(page_art[3].pixels,page_art[3].width,page_art[3].height);
    x = 10; y = 20; font = 4; ink = 145; center = used = 0; height = page_book_font[font].height;
    for (at = 0; at < book->page_bytes && y < 180; ) {
        token = bytes[at++];
        if (token == 246) { break; }
        if (token == 251 && at+2 <= book->page_bytes) { x = df_ru16(bytes+at); at += 2; }
        else if (token == 250 && at < book->page_bytes) { ink = bytes[at++]; }
        else if (token == 249 && at < book->page_bytes) {
            flush_book_line(line,&used,&x,y,center,font,ink);
            font = bytes[at++]; if (font > 4) { font = 4; }
            if (height < page_book_font[font].height) { height = page_book_font[font].height; }
        } else if (token == 253) { center = 1; }
        else if (token == 247) {
            /* Inline picture names are NUL terminated; loading, if supported,
             * stays within this page's checked bound. */
            int start;
            ImgPicture picture;
            start = at;
            while (at < book->page_bytes && bytes[at]) { at++; }
            if (at < book->page_bytes && at-start < 24 && page_img((const char *)bytes+start,&picture)) {
                gfall_screen_blit_ix(x,y,picture.pixels,picture.width,picture.height,1);
            }
            if (at < book->page_bytes) { at++; }
        } else if (!token || token == 1) {
            flush_book_line(line,&used,&x,y,center,font,ink);
            if (!token) { x = 10; y += height; height = page_book_font[font].height; }
            center = 0;
        } else if (token < 246 && used < (int)sizeof(line)-1) { line[used++] = (char)token; }
    }
    if (used) { flush_book_line(line,&used,&x,y,center,font,ink); }
    log_format(line,sizeof(line),"%d/%d",possessions_state()->book_page+1,book->pages);
    gfall_screen_text_at(11,188,line);
}

void paint_painting(int picture, const char *caption)
{
    CifSet art;
    const CifFrame *frame;
    char name[16], lines[NOTICE_LINES][96];
    int count, i, y;
    gfall_screen_lay_paper(6,1,14,9);
    log_format(name,sizeof(name),"%cPAINT.CIF",'A'+picture/8);
    y = 145;
    if (page_cif(name,&art)) {
        frame = cif_frame(&art,picture%8);
        if (frame) { gfall_screen_blit_ix(160-frame->w/2,50,frame->pixels,frame->w,frame->h,0); y = 50+frame->h+7; }
    }
    count = notice_lines(caption,0,lines,NOTICE_LINES);
    if (count > NOTICE_LINES) { count = NOTICE_LINES; }
    for (i = 0; i < count && y < 190; i++, y += 7) { gfall_screen_centered_text(160,y,lines[i],146); }
}
