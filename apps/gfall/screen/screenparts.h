#ifndef GFALL_SCREEN_PARTS_H
#define GFALL_SCREEN_PARTS_H

/*
 * What screen.c, screenart.c, chargenpages.c and panels.c share: the canvas and the art the classic screens are painted from (screenart.c reads it and defines it), and the calls between
 * the four. Names that begin with scr_ are this family's own; the screen's interface to the rest of the app is internal.h and screen.h.
 */
#include "game/dagger/formats/biog.h"
#include "game/dagger/formats/cif.h"
#include "game/dagger/formats/img.h"
#include "game/dagger/formats/smallfont.h"

/* The province map's land picture, the font, the parchment's tiles (SPOP) and the buttons (BUTTONS.RCI). */
extern const df_u8 *scr_land;
extern int scr_land_w;
extern int scr_land_h;
extern SmallFont scr_font;
extern const df_u8 *scr_spop;
extern const df_u8 *scr_buttons;
extern int scr_button_count;
/* The palettes: the map's, the art's (ART_PAL.COL) and character creation's, and whether each was read. */
extern df_u8 scr_map_rgb[768];
extern df_u8 scr_art_rgb[768];
extern df_u8 scr_chgn_rgb[768];
extern int scr_have_map_rgb;
extern int scr_have_art_rgb;
extern int scr_have_chgn_rgb;
/* Character creation's pictures (the class list, the second button set, the biography, the background, the six sheets) and whether each was read. */
extern ImgPicture scr_pick;
extern ImgPicture scr_butn2;
extern ImgPicture scr_biog_pic;
extern ImgPicture scr_chgn;
extern ImgPicture scr_sheet[6];
extern int scr_have_pick;
extern int scr_have_butn2;
extern int scr_have_biog_pic;
extern int scr_have_chgn;
extern int scr_have_sheet[6];
/* The canvas (320 x 200, one byte a pixel), the mode last presented and the kind of screen it made. */
extern df_u8 *scr_buf;
extern int scr_present_mode;
extern int scr_screen_kind;
/* The panels' pictures (options, controls, the mouse, the files and a save's label), the snapshots' generation and the panel last shown. */
extern ImgPicture scr_options_art, scr_controls_art, scr_controls_view, scr_mouse_art;
extern ImgPicture scr_files_art, scr_save_label_art;
extern unsigned scr_preview_generation;
extern int scr_last_panel;
/* The faces of the race and sex being made, the class's biography, and the summary's arrows, the reflexes' and the custom class's pictures. */
extern CifSet scr_faceset;
extern int scr_faces_race;
extern int scr_faces_open;
extern Biog scr_biog;
extern int scr_biog_class;
extern int scr_biog_ok;
extern ImgPicture scr_attr_arrows;
extern ImgPicture scr_skill_arrows;
extern ImgPicture scr_reflex;
extern ImgPicture scr_custom_screen[4];
extern ImgPicture scr_dagger;

/* screenart.c. */
void scr_update_compass(void);
/* chargenpages.c. */
void scr_ensure_biog(int klass);
void scr_ensure_faces(int race, int female);
/* screen.c: a text cut into the box's lines; the province map laid on the canvas; the canvas sent to the card as a screen of that kind. */
int scr_take_lines(const char *text, char lines[][96], int cap);
void scr_lay_map(void);
void scr_publish(int kind);
/* panels.c: the snapshots given back; the panel that is up painted, 0 when none is. */
void scr_free_previews(void);
int scr_present_panel(void);
/* chargenpages.c: the pages of character creation. */
void scr_paint_parchment(const char *text, int centered, int buttons, int left_frame, int right_frame);
void scr_paint_class_list(void);
void scr_paint_biography(void);
void scr_paint_portrait(int index);
void scr_paint_sheet(int which);
void scr_paint_attributes(int summary);
void scr_paint_skills(void);
void scr_paint_custom(void);
void scr_paint_question(void);
void scr_paint_reflex(int summary);

#endif
