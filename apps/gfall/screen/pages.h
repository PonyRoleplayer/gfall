#ifndef GFALL_SCREEN_PAGES_H
#define GFALL_SCREEN_PAGES_H

/*
 * What the possessions pages' files share (possessions.c, pageart.c, doll.c, packpages.c, bookpages.c, talkpages.c, makerpages.c, hudmarks.c). Nothing else includes this: the screen's
 * interface to the rest of the app is internal.h and screen.h.
 */
#include "engine/assets/texture.h"
#include "game/dagger/formats/cif.h"
#include "game/dagger/formats/img.h"
#include "game/dagger/formats/smallfont.h"
#include "game/dagger/play/state.h"

/* pageart.c: read once at the start. The five page backgrounds (INVE00, INVE01, INFO00, BOOK00, SPBK00), the book fonts, the spell icons and their masks, the container icons. */
extern ImgPicture page_art[5];
extern SmallFont page_book_font[5];
extern const df_u8 *page_spell_icons, *page_spell_masks;
extern CifSet page_container_icons;
/* pageart.c: a page's art, read once while the page is up (img_load, cif_open, vfs_read and texture_load_frame for a page; the caller closes and frees nothing). */
int page_img(const char *name, ImgPicture *out);
int page_cif(const char *name, CifSet *out);
const df_u8 *page_file(const char *name, df_u32 *size);
Image *page_texture_frame(int file, int record, int frame);
Image *page_texture(int file, int record);
void page_art_drop(void);
int page_art_full(void);
void page_repaint_begin(void);
void page_repaint_end(void);

/* doll.c. */
void paint_doll(int x, int y);
void copy_art_rect(const ImgPicture *art, int x, int y, int w, int h);
void paint_item_icon(const ObjectInfo *item, int x, int y, int width, int height);
void paint_item_cell(const ObjectInfo *item, int x, int y, int for_sale);
void paint_enchant_mark(int x, int y, int w, int h, int scale);
void item_marks_frame(int inventory, int buying);
int item_marks_still(void);
void item_marks_note(void);
void item_marks_clear(void);

/* possessions.c: words filled into lines no wider than width pixels; a tab in a notice; a picture copied from a wider one. */
int wrap_with(const SmallFont *font, const char *text, char lines[][96], int most, int width);
int wrap_words(const char *text, char lines[][96], int most, int width);
char *find_tab(const char *text);
void blit_stride(int x, int y, const df_u8 *src, int stride, int w, int h);

/* The pages. */
void paint_bank(void);
void paint_inventory(void);
void paint_character_sheet(void);
void paint_spellbook(void);
void paint_logbook(void);
void paint_readable_book(void);
void paint_painting(int picture, const char *caption);
void paint_talk(void);
void paint_service(void);
void paint_transport(void);
void paint_potion_maker(void);
void paint_maker(void);
void paint_item_maker(void);
void paint_spellshop(void);

#endif
