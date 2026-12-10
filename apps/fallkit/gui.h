#ifndef FALLKIT_GUI_H
#define FALLKIT_GUI_H

/*
 * What FALLKIT's three GTK 3 files share (docs/fallkit.md, 6, 20): main.c (the application, the
 * main window, the object tree, the record list), form.c (the record editor and the previews) and
 * wins.c (Data Files, Game Settings, Pictures, Import, Check, Conflicts, List in group). They call
 * the model (kit.h) and never read a record file, a table or a picture themselves.
 *
 * Built with -std=gnu99, as GLib's headers want; not part of the game, never on a disc.
 */
#include <gtk/gtk.h>

#include "kit.h"
#include "kitpic.h"
#include "kitref.h"

#define APP_NAME "FALLKIT"

typedef struct Gui {
    GtkWidget *window;
    GtkWidget *tree;
    GtkTreeStore *tree_store;
    GtkWidget *list;
    GtkListStore *list_store;
    GtkWidget *filter;
    GtkWidget *changed_only;
    GtkWidget *status;
    GtkWidget *active_label;
    GtkWidget *editor;
    GtkWidget *paned_left, *paned_right;
    /* The toolbar's and the menu's commands that need a plugin or a record, made sensitive as they apply. */
    GtkWidget *need_plugin[16];
    int nneed_plugin;
    GtkWidget *undo_item[2], *redo_item[2];
    /* The table and record shown. */
    int kind;
    df_i32 id;
    /* Set while widgets are filled, so their signals do not edit. */
    int filling;
} Gui;

extern Gui g;

/* main.c */
void gui_status(const char *fmt, ...);
void gui_title(void);
/* The tree's counts, the list and the editor again: after a load, an undo, a new record. */
void gui_reload(void);
/* The record list again, the selection kept. */
void gui_list(void);
/* Shows record id of kind k: the tree, the list and the editor follow. */
void gui_select(int k, df_i32 id);
/* After an edit of the record shown: its list row and the title follow; the form is not rebuilt. */
void gui_edited(void);
/* 1 when the window may go on: nothing unsaved, or saved, or the person said to drop it. */
int gui_may_discard(void);
/* After the data files changed (Data Files): the tree made again, the list, the editor, the status. */
void gui_opened(void);
/* The active plugin remembered for this folder, for the next start. */
void gui_remember_active(void);
GtkWindow *gui_window(void);
const char *ini_get(const char *key);
void ini_set(const char *key, const char *value);

/* form.c */
GtkWidget *form_new(void);
void form_show(int k, df_i32 id);
void form_clear(void);

/* wins.c */
void wins_data_files(void);
void wins_settings(void);
/* The picture browser; in choosing mode when field >= 0: Use this picture sets that field of that record. */
void wins_pictures(int k, df_i32 id, int field);
void wins_import(void);
void wins_check(void);
void wins_conflicts(void);
void wins_list_in_group(df_i32 template_id);
void wins_new_record(void);
void wins_about(void);

/* Pictures in widgets (form.c). */
/* A drawing area that shows a picture, scaled by whole steps to fit, on a checkerboard. */
GtkWidget *kpic_new(int w, int h);
/* rgba is taken (freed by the area); 0 shows nothing, with the text given. */
void kpic_set(GtkWidget *area, df_u8 *rgba, int w, int h, const char *none);
/* A picture by its number (archive * IMAGE_ARCHIVE_STRIDE + record), a plugin's unsaved ones included. */
void kpic_set_number(GtkWidget *area, df_i32 number);
/* A TEXTURE record, frame by frame at its own rate when it has several. */
void kpic_set_record(GtkWidget *area, int archive, int record);
/* RGBA as a pixbuf, for icon views. */
GdkPixbuf *kpic_pixbuf(const df_u8 *rgba, int w, int h, int most);

#endif
