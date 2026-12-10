/*
 * FALLKIT's other windows (docs/fallkit.md, 5, 11, 13, 15, 17, 18): Data Files, Game Settings,
 * the picture browser and Import, Check, Conflicts, List in group, a new record, About.
 */
#include "gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/settings.h"

static GtkWidget *scroll_of(GtkWidget *child, int w, int h)
{
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);

    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(s), GTK_SHADOW_IN);
    if (w > 0 || h > 0) { gtk_widget_set_size_request(s, w, h); }
    gtk_container_add(GTK_CONTAINER(s), child);
    return s;
}

static GtkTreeViewColumn *text_column(GtkWidget *view, const char *title, int column)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, "text", column, NULL);

    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_sort_column_id(c, column);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), c);
    return c;
}

static void message(GtkMessageType type, const char *text)
{
    GtkWidget *d = gtk_message_dialog_new(gui_window(), GTK_DIALOG_MODAL, type, GTK_BUTTONS_OK, "%s", text);

    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/* ================================================================ Data Files */

enum { DF_LOAD = 0, DF_NAME, DF_SIZE, DF_RECORDS, DF_ACTIVE, DF_FIXED, DF_COLUMNS };
static GtkListStore *g_df_store;
static GtkWidget *g_df_view;

static void on_df_load(GtkCellRendererToggle *r, gchar *path, gpointer data)
{
    GtkTreeIter iter;
    gboolean on, fixed;

    if (!gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(g_df_store), &iter, path)) { return; }
    gtk_tree_model_get(GTK_TREE_MODEL(g_df_store), &iter, DF_LOAD, &on, DF_FIXED, &fixed, -1);
    if (!fixed) { gtk_list_store_set(g_df_store, &iter, DF_LOAD, !on, -1); }
}

static void df_set_active(GtkTreeIter *pick)
{
    GtkTreeIter iter;
    int ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(g_df_store), &iter);

    while (ok) {
        gtk_list_store_set(g_df_store, &iter, DF_ACTIVE, FALSE, -1);
        ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(g_df_store), &iter);
    }
    if (pick) { gtk_list_store_set(g_df_store, pick, DF_ACTIVE, TRUE, -1); }
}

static void on_df_active(GtkCellRendererToggle *r, gchar *path, gpointer data)
{
    GtkTreeIter iter;
    gboolean fixed, on;

    if (!gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(g_df_store), &iter, path)) { return; }
    gtk_tree_model_get(GTK_TREE_MODEL(g_df_store), &iter, DF_FIXED, &fixed, DF_ACTIVE, &on, -1);
    if (fixed) { return; }
    df_set_active(on ? NULL : &iter);
}

static void on_df_move(GtkWidget *w, gpointer data)
{
    int up = GPOINTER_TO_INT(data);
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(g_df_view));
    GtkTreeModel *model;
    GtkTreeIter iter, other;
    gboolean fixed;

    if (!gtk_tree_selection_get_selected(sel, &model, &iter)) { return; }
    gtk_tree_model_get(model, &iter, DF_FIXED, &fixed, -1);
    if (fixed) { return; }
    other = iter;
    if (up ? !gtk_tree_model_iter_previous(model, &other) : !gtk_tree_model_iter_next(model, &other)) { return; }
    gtk_tree_model_get(model, &other, DF_FIXED, &fixed, -1);
    if (fixed) { return; }
    gtk_list_store_swap(g_df_store, &iter, &other);
}

static void on_df_new(GtkWidget *w, gpointer data)
{
    GtkWidget *d = gtk_dialog_new_with_buttons("New plugin", GTK_WINDOW(data), GTK_DIALOG_MODAL, "_Cancel", GTK_RESPONSE_CANCEL, "_Make", GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(d)), *entry = gtk_entry_new(), *note = gtk_label_new(
        "A plugin's name is up to eight letters or digits, the DOS name the game reads.\nIt becomes DATA/NAME.DAT when saved, and is added to the load order.");

    gtk_entry_set_max_length(GTK_ENTRY(entry), KIT_PLUGIN_STEM);
    gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
    gtk_container_set_border_width(GTK_CONTAINER(area), 10);
    gtk_box_pack_start(GTK_BOX(area), note, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(area), entry, FALSE, FALSE, 4);
    gtk_widget_show_all(d);
    while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        const char *name = gtk_entry_get_text(GTK_ENTRY(entry));

        if (kit_plugin_name_ok(name)) {
            GtkTreeIter iter;
            char *upper = g_ascii_strup(name, -1), *file = g_strdup_printf("%s.DAT", upper);

            gtk_list_store_append(g_df_store, &iter);
            gtk_list_store_set(g_df_store, &iter, DF_LOAD, FALSE, DF_NAME, file, DF_SIZE, "new", DF_RECORDS, "", DF_FIXED, FALSE, -1);
            df_set_active(&iter);
            g_free(upper); g_free(file);
            break;
        }
        gtk_label_set_text(GTK_LABEL(note), "That is not a plugin name: up to eight letters, digits, _ or -, and not MAIN.");
    }
    gtk_widget_destroy(d);
}

void wins_data_files(void)
{
    GtkWidget *d = gtk_dialog_new_with_buttons("Data Files", gui_window(), GTK_DIALOG_MODAL, "_Cancel", GTK_RESPONSE_CANCEL, "_OK", GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(d)), *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *buttons = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *up = gtk_button_new_with_label("Up"), *down = gtk_button_new_with_label("Down"), *fresh = gtk_button_new_with_label("New plugin..."), *none = gtk_button_new_with_label("No active plugin");
    GtkWidget *note = gtk_label_new("Tick the mods to load, in order (MAIN.DAT is always first). The active plugin is the one you edit and save:\n"
                                    "the others are merged below it. A mod later in the order wins a field both set.");
    GtkCellRenderer *load = gtk_cell_renderer_toggle_new(), *active = gtk_cell_renderer_toggle_new();
    int i;

    g_df_store = gtk_list_store_new(DF_COLUMNS, G_TYPE_BOOLEAN, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN);
    for (i = 0; i < kit_files(); i++) {
        GtkTreeIter iter;
        char size[32], records[32];

        g_snprintf(size, sizeof(size), kit_file_size(i) ? "%lu bytes" : "not written yet", (unsigned long)kit_file_size(i));
        g_snprintf(records, sizeof(records), "%d", kit_file_records(i));
        gtk_list_store_append(g_df_store, &iter);
        gtk_list_store_set(g_df_store, &iter, DF_LOAD, kit_file_loaded(i) || i == 0, DF_NAME, kit_file_name(i), DF_SIZE, size, DF_RECORDS, records,
                           DF_ACTIVE, i == kit_active(), DF_FIXED, i == 0, -1);
    }
    g_df_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_df_store));
    gtk_tree_view_append_column(GTK_TREE_VIEW(g_df_view), gtk_tree_view_column_new_with_attributes("Load", load, "active", DF_LOAD, NULL));
    g_signal_connect(load, "toggled", G_CALLBACK(on_df_load), NULL);
    text_column(g_df_view, "File", DF_NAME);
    text_column(g_df_view, "Size", DF_SIZE);
    text_column(g_df_view, "Records", DF_RECORDS);
    gtk_cell_renderer_toggle_set_radio(GTK_CELL_RENDERER_TOGGLE(active), TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(g_df_view), gtk_tree_view_column_new_with_attributes("Active", active, "active", DF_ACTIVE, NULL));
    g_signal_connect(active, "toggled", G_CALLBACK(on_df_active), NULL);
    g_signal_connect(up, "clicked", G_CALLBACK(on_df_move), GINT_TO_POINTER(1));
    g_signal_connect(down, "clicked", G_CALLBACK(on_df_move), GINT_TO_POINTER(0));
    g_signal_connect(fresh, "clicked", G_CALLBACK(on_df_new), d);
    g_signal_connect_swapped(none, "clicked", G_CALLBACK(df_set_active), NULL);
    gtk_box_pack_start(GTK_BOX(buttons), up, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), down, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), fresh, FALSE, FALSE, 12);
    gtk_box_pack_start(GTK_BOX(buttons), none, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), scroll_of(g_df_view, 520, 300), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), buttons, FALSE, FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(area), 10);
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    gtk_box_pack_start(GTK_BOX(area), note, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(area), row, TRUE, TRUE, 0);
    gtk_widget_show_all(d);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        const char *names[KIT_FILES];
        char store[KIT_FILES][KIT_FILE_NAME], active_name[KIT_FILE_NAME];
        GtkTreeIter iter;
        int n = 0, ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(g_df_store), &iter);

        active_name[0] = 0;
        while (ok) {
            gboolean on, act, fixed;
            char *name;

            gtk_tree_model_get(GTK_TREE_MODEL(g_df_store), &iter, DF_LOAD, &on, DF_NAME, &name, DF_ACTIVE, &act, DF_FIXED, &fixed, -1);
            if (on && !fixed && n < KIT_FILES) { g_strlcpy(store[n], name, KIT_FILE_NAME); names[n] = store[n]; n++; }
            if (act) { g_strlcpy(active_name, name, sizeof(active_name)); }
            g_free(name);
            ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(g_df_store), &iter);
        }
        if (gui_may_discard()) {
            if (kit_set_files(names, n, active_name)) { gui_remember_active(); gui_opened(); }
            else { message(GTK_MESSAGE_ERROR, kit_error()); }
        }
    }
    gtk_widget_destroy(d);
    g_object_unref(g_df_store);
    g_df_store = NULL;
}

/* ================================================================ Game Settings */

enum { GS_NAME = 0, GS_VALUE, GS_DEFAULT, GS_LEAST, GS_MOST, GS_NOTE, GS_FROM, GS_ID, GS_WEIGHT, GS_COLUMNS };
static GtkWidget *g_gs_window, *g_gs_view, *g_gs_filter, *g_gs_only, *g_gs_note;
static GtkListStore *g_gs_store;

/* The GSET field that holds a setting's value: real for a float setting, value for an integer one. */
static int gs_field(int k, int s) { return kit_field_of(k, s >= 0 && settings_is_float(s) ? "real" : "value"); }

static void gs_row(GtkTreeIter *iter, int k, df_i32 id)
{
    char name[SETTING_NAME], value[64], def[64], least[64], most[64], from[KIT_FILE_NAME];
    int s;

    kit_get_text(k, id, kit_field_of(k, "name"), name, sizeof(name));
    s = settings_find(name);
    kit_get_text(k, id, gs_field(k, s), value, sizeof(value));
    if (s >= 0 && settings_is_float(s)) {
        g_snprintf(def, sizeof(def), "%g", settings_default_real(s));
        g_snprintf(least, sizeof(least), "%g", settings_least_real(s));
        g_snprintf(most, sizeof(most), "%g", settings_most_real(s));
    } else {
        g_snprintf(def, sizeof(def), "%d", settings_default(s));
        g_snprintf(least, sizeof(least), "%d", settings_least(s));
        g_snprintf(most, sizeof(most), "%d", settings_most(s));
    }
    kit_record_from(k, id, from, sizeof(from));
    gtk_list_store_set(g_gs_store, iter, GS_NAME, name, GS_VALUE, value, GS_DEFAULT, def, GS_LEAST, least, GS_MOST, most, GS_NOTE, s >= 0 ? settings_note(s) : "",
                       GS_FROM, from, GS_ID, (gint)id, GS_WEIGHT, g_ascii_strtod(value, NULL) != g_ascii_strtod(def, NULL) ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL, -1);
}

static void gs_fill(void)
{
    int k = kit_kind_of("GSET"), i, only = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g_gs_only));
    const char *q = gtk_entry_get_text(GTK_ENTRY(g_gs_filter));
    char *fq = g_utf8_casefold(q, -1);

    gtk_list_store_clear(g_gs_store);
    for (i = 0; k >= 0 && i < kit_records(k); i++) {
        df_i32 id = kit_record_id(k, i);
        GtkTreeIter iter;
        char name[SETTING_NAME], *fn, *fnote;
        int s, hit;

        kit_get_text(k, id, kit_field_of(k, "name"), name, sizeof(name));
        s = settings_find(name);
        fn = g_utf8_casefold(name, -1);
        fnote = g_utf8_casefold(s >= 0 ? settings_note(s) : "", -1);
        hit = !fq[0] || strstr(fn, fq) || strstr(fnote, fq);
        g_free(fn); g_free(fnote);
        if (!hit) { continue; }
        gtk_list_store_append(g_gs_store, &iter);
        gs_row(&iter, k, id);
        if (only) {
            gint weight;

            gtk_tree_model_get(GTK_TREE_MODEL(g_gs_store), &iter, GS_WEIGHT, &weight, -1);
            if (weight != PANGO_WEIGHT_BOLD && kit_record_state(k, id) == KIT_REC_BASE) { gtk_list_store_remove(g_gs_store, &iter); }
        }
    }
    g_free(fq);
}

static void gs_set(GtkTreeIter *iter, const char *text)
{
    int k = kit_kind_of("GSET"), s;
    gint id;
    char name[SETTING_NAME];

    gtk_tree_model_get(GTK_TREE_MODEL(g_gs_store), iter, GS_ID, &id, -1);
    kit_get_text(k, id, kit_field_of(k, "name"), name, sizeof(name));
    s = settings_find(name);
    if (kit_set_text(k, id, gs_field(k, s), text)) {
        gs_row(iter, k, id);
        gtk_label_set_text(GTK_LABEL(g_gs_note), "Set. It is written with the plugin when you save.");
        gui_reload();
    } else {
        gtk_label_set_text(GTK_LABEL(g_gs_note), kit_refusal());
    }
}

static void on_gs_edited(GtkCellRendererText *r, gchar *path, gchar *text, gpointer data)
{
    GtkTreeIter iter;

    if (gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(g_gs_store), &iter, path)) { gs_set(&iter, text); }
}

static void on_gs_reset(GtkWidget *w, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter iter;
    char *def;

    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(g_gs_view)), &model, &iter)) { return; }
    gtk_tree_model_get(model, &iter, GS_DEFAULT, &def, -1);
    gs_set(&iter, def);
    g_free(def);
}

static void on_gs_filter(GtkWidget *w, gpointer data) { gs_fill(); }
static void on_gs_destroy(GtkWidget *w, gpointer data) { g_gs_window = NULL; }

void wins_settings(void)
{
    GtkWidget *box, *row, *reset;
    GtkCellRenderer *value;
    GtkTreeViewColumn *c;
    int i;
    static const char *const titles[] = { "Setting", "Value", "Default", "Least", "Most", "Note", "From" };

    if (g_gs_window) { gs_fill(); gtk_window_present(GTK_WINDOW(g_gs_window)); return; }
    g_gs_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_gs_window), "Game Settings");
    gtk_window_set_transient_for(GTK_WINDOW(g_gs_window), gui_window());
    gtk_window_set_default_size(GTK_WINDOW(g_gs_window), 1100, 640);
    g_signal_connect(g_gs_window, "destroy", G_CALLBACK(on_gs_destroy), NULL);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g_gs_filter = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_gs_filter), "Filter by name or note: chance, price, days...");
    g_signal_connect(g_gs_filter, "search-changed", G_CALLBACK(on_gs_filter), NULL);
    g_gs_only = gtk_check_button_new_with_label("Off their default only");
    g_signal_connect(g_gs_only, "toggled", G_CALLBACK(on_gs_filter), NULL);
    reset = gtk_button_new_with_label("Reset to default");
    gtk_widget_set_sensitive(reset, kit_active() >= 0);
    g_signal_connect(reset, "clicked", G_CALLBACK(on_gs_reset), NULL);
    gtk_box_pack_start(GTK_BOX(row), g_gs_filter, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), g_gs_only, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), reset, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
    g_gs_store = gtk_list_store_new(GS_COLUMNS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_INT);
    g_gs_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_gs_store));
    for (i = 0; i < 7; i++) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();

        if (i == GS_VALUE) {
            value = r;
            g_object_set(value, "editable", kit_active() >= 0, "background", "#fff8dc", NULL);
            g_signal_connect(value, "edited", G_CALLBACK(on_gs_edited), NULL);
        }
        c = gtk_tree_view_column_new_with_attributes(titles[i], r, "text", i, "weight", GS_WEIGHT, NULL);
        gtk_tree_view_column_set_resizable(c, TRUE);
        gtk_tree_view_column_set_sort_column_id(c, i);
        if (i == GS_NOTE) { g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL); gtk_tree_view_column_set_expand(c, TRUE); }
        gtk_tree_view_append_column(GTK_TREE_VIEW(g_gs_view), c);
    }
    gtk_box_pack_start(GTK_BOX(box), scroll_of(g_gs_view, -1, -1), TRUE, TRUE, 0);
    g_gs_note = gtk_label_new(kit_active() >= 0 ? "Double-click a value to change it. Bold: off its default. It is held to its least and most, as the game holds it."
                                                : "Browsing: make an active plugin in Data Files to change settings.");
    gtk_label_set_xalign(GTK_LABEL(g_gs_note), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), g_gs_note, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(g_gs_window), box);
    gs_fill();
    gtk_widget_show_all(g_gs_window);
}

/* ================================================================ Pictures */

enum { ARC_NAME = 0, ARC_RECORDS, ARC_FILE, ARC_COLUMNS };
enum { PR_PIXBUF = 0, PR_TEXT, PR_RECORD, PR_COLUMNS };
/* The largest TEXTURE number the browser lists: under texture.c's file cache. */
#define ARCHIVES_MOST 512
#define THUMB 64

static GtkWidget *g_pic_window, *g_pic_arcs, *g_pic_icons, *g_pic_big, *g_pic_info, *g_pic_use;
static GtkListStore *g_pic_arc_store, *g_pic_rec_store;
static int g_pic_file = -1, g_pic_record = -1;
static int g_pick_k = -1, g_pick_f = -1;
static df_i32 g_pick_id = -1;

static void kpic_archives_fill(void)
{
    int a, plugin = kit_picture_archive_peek();

    gtk_list_store_clear(g_pic_arc_store);
    for (a = 2; a < ARCHIVES_MOST; a++) {
        int n = kitpic_records(a);
        char name[48], count[24];
        GtkTreeIter iter;

        if (a == plugin) { n = kit_picture_records(); }
        if (n <= 0) { continue; }
        g_snprintf(name, sizeof(name), a == plugin ? "TEXTURE.%03d (this plugin's)" : "TEXTURE.%03d", a);
        g_snprintf(count, sizeof(count), "%d", n);
        gtk_list_store_append(g_pic_arc_store, &iter);
        gtk_list_store_set(g_pic_arc_store, &iter, ARC_NAME, name, ARC_RECORDS, count, ARC_FILE, a, -1);
    }
}

/* A record's pixels: the game's reader's, or a plugin's picture not yet saved. */
static df_u8 *record_rgba(int file, int record, int *w, int *h)
{
    const df_u8 *index;

    if (kit_picture_pending((df_i32)file * IMAGE_ARCHIVE_STRIDE + record, &index, w, h)) { return kitpic_rgba(index, *w, *h); }
    return kitpic_texture_rgba(file, record, 0, w, h);
}

static void kpic_records_fill(int file)
{
    int n = file == kit_picture_archive_peek() ? kit_picture_records() : kitpic_records(file), r;

    gtk_list_store_clear(g_pic_rec_store);
    for (r = 0; r < n; r++) {
        int w, h;
        df_u8 *rgba = record_rgba(file, r, &w, &h);
        GdkPixbuf *pb = kpic_pixbuf(rgba, w, h, THUMB);
        GtkTreeIter iter;
        char text[24];

        g_snprintf(text, sizeof(text), "%d", r);
        gtk_list_store_append(g_pic_rec_store, &iter);
        gtk_list_store_set(g_pic_rec_store, &iter, PR_PIXBUF, pb, PR_TEXT, text, PR_RECORD, r, -1);
        if (pb) { g_object_unref(pb); }
        g_free(rgba);
    }
}

static void kpic_show(int file, int record)
{
    char info[256];
    int w = 0, h = 0, frames = kitpic_frames(file, record), ms = kitpic_frame_ms(file, record);
    const df_u8 *index;
    df_i32 number = (df_i32)file * IMAGE_ARCHIVE_STRIDE + record;

    g_pic_file = file;
    g_pic_record = record;
    if (kit_picture_pending(number, &index, &w, &h)) {
        kpic_set(g_pic_big, kitpic_rgba(index, w, h), w, h, "");
        g_snprintf(info, sizeof(info), "TEXTURE.%03d record %d: %d x %d, not saved yet.\nPicture number %ld (archive x %d + record).", file, record, w, h,
                   (long)number, IMAGE_ARCHIVE_STRIDE);
    } else {
        df_u8 *rgba = kitpic_texture_rgba(file, record, 0, &w, &h);
        char each[32];

        g_free(rgba);
        kpic_set_record(g_pic_big, file, record);
        each[0] = 0;
        if (frames > 1) { g_snprintf(each, sizeof(each), ms > 0 ? ", %d ms each" : "", ms); }
        g_snprintf(info, sizeof(info), "TEXTURE.%03d record %d: %d x %d, %d frame%s%s.\nPicture number %ld (archive x %d + record)%s.", file, record, w, h, frames,
                   frames == 1 ? "" : "s", each, (long)number, IMAGE_ARCHIVE_STRIDE,
                   record >= IMAGE_ARCHIVE_STRIDE ? ": past what an item's picture can name" : "");
    }
    gtk_label_set_text(GTK_LABEL(g_pic_info), info);
    gtk_widget_set_sensitive(g_pic_use, g_pick_f >= 0 && record < IMAGE_ARCHIVE_STRIDE);
}

static void on_arc_selected(GtkTreeSelection *sel, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter iter;
    gint file;

    if (!gtk_tree_selection_get_selected(sel, &model, &iter)) { return; }
    gtk_tree_model_get(model, &iter, ARC_FILE, &file, -1);
    g_pic_file = file;
    kpic_records_fill(file);
    if (gtk_tree_model_iter_n_children(GTK_TREE_MODEL(g_pic_rec_store), NULL) > 0) { kpic_show(file, 0); }
}

static void on_rec_selected(GtkIconView *view, gpointer data)
{
    GList *sel = gtk_icon_view_get_selected_items(view);
    GtkTreeIter iter;
    gint record;

    if (!sel) { return; }
    if (gtk_tree_model_get_iter(GTK_TREE_MODEL(g_pic_rec_store), &iter, (GtkTreePath *)sel->data)) {
        gtk_tree_model_get(GTK_TREE_MODEL(g_pic_rec_store), &iter, PR_RECORD, &record, -1);
        kpic_show(g_pic_file, record);
    }
    g_list_free_full(sel, (GDestroyNotify)gtk_tree_path_free);
}

static void on_pic_use(GtkWidget *w, gpointer data)
{
    df_i32 number = (df_i32)g_pic_file * IMAGE_ARCHIVE_STRIDE + g_pic_record;

    if (g_pick_f < 0 || g_pic_file < 0 || g_pic_record < 0) { return; }
    if (!kit_set_int(g_pick_k, g_pick_id, g_pick_f, 0, number)) { gui_status("Not taken: %s", kit_refusal()); return; }
    gui_status("%s %ld: %s is picture %ld.", kit_kind_table(g_pick_k), (long)g_pick_id, kit_field_name(g_pick_k, g_pick_f), (long)number);
    gui_reload();
    gtk_widget_destroy(g_pic_window);
}

static void on_pic_copy(GtkWidget *w, gpointer data)
{
    char text[32];

    if (g_pic_file < 0 || g_pic_record < 0) { return; }
    g_snprintf(text, sizeof(text), "%ld", (long)g_pic_file * IMAGE_ARCHIVE_STRIDE + g_pic_record);
    gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), text, -1);
    gui_status("Picture number %s copied.", text);
}

static void on_pic_import(GtkWidget *w, gpointer data) { wins_import(); }
static void on_pic_destroy(GtkWidget *w, gpointer data) { g_pic_window = NULL; g_pick_f = -1; }

void wins_pictures(int k, df_i32 id, int field)
{
    GtkWidget *paned, *right, *buttons, *copy, *import;

    if (g_pic_window) { gtk_widget_destroy(g_pic_window); }
    /* Set after the old window is gone: its destroy handler clears the choosing target. */
    g_pick_k = k; g_pick_id = id; g_pick_f = field;
    g_pic_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_pic_window), field >= 0 ? "Pictures: choose one" : "Pictures");
    gtk_window_set_transient_for(GTK_WINDOW(g_pic_window), gui_window());
    gtk_window_set_default_size(GTK_WINDOW(g_pic_window), 1100, 680);
    g_signal_connect(g_pic_window, "destroy", G_CALLBACK(on_pic_destroy), NULL);
    g_pic_arc_store = gtk_list_store_new(ARC_COLUMNS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    g_pic_arcs = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_pic_arc_store));
    text_column(g_pic_arcs, "Archive", ARC_NAME);
    text_column(g_pic_arcs, "Records", ARC_RECORDS);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(g_pic_arcs)), "changed", G_CALLBACK(on_arc_selected), NULL);
    g_pic_rec_store = gtk_list_store_new(PR_COLUMNS, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_INT);
    g_pic_icons = gtk_icon_view_new_with_model(GTK_TREE_MODEL(g_pic_rec_store));
    gtk_icon_view_set_pixbuf_column(GTK_ICON_VIEW(g_pic_icons), PR_PIXBUF);
    gtk_icon_view_set_text_column(GTK_ICON_VIEW(g_pic_icons), PR_TEXT);
    gtk_icon_view_set_item_width(GTK_ICON_VIEW(g_pic_icons), THUMB + 8);
    g_signal_connect(g_pic_icons, "selection-changed", G_CALLBACK(on_rec_selected), NULL);
    right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(right), 8);
    g_pic_big = kpic_new(320, 320);
    g_pic_info = gtk_label_new("Choose an archive, then a record.");
    gtk_label_set_xalign(GTK_LABEL(g_pic_info), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(g_pic_info), TRUE);
    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g_pic_use = gtk_button_new_with_label("Use this picture");
    gtk_widget_set_sensitive(g_pic_use, FALSE);
    gtk_widget_set_no_show_all(g_pic_use, field < 0);
    g_signal_connect(g_pic_use, "clicked", G_CALLBACK(on_pic_use), NULL);
    copy = gtk_button_new_with_label("Copy its number");
    g_signal_connect(copy, "clicked", G_CALLBACK(on_pic_copy), NULL);
    import = gtk_button_new_with_label("Bring in a picture...");
    gtk_widget_set_tooltip_text(import, "A PNG of your own, at most 256 x 256, matched to the game's palette and kept in this plugin's TEXTURE archive");
    gtk_widget_set_sensitive(import, kit_active() >= 0);
    g_signal_connect(import, "clicked", G_CALLBACK(on_pic_import), NULL);
    gtk_box_pack_start(GTK_BOX(buttons), g_pic_use, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), copy, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), import, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), g_pic_big, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(right), g_pic_info, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), buttons, FALSE, FALSE, 0);
    paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    {
        GtkWidget *inner = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);

        gtk_paned_pack1(GTK_PANED(paned), scroll_of(g_pic_arcs, 220, -1), FALSE, FALSE);
        gtk_paned_pack2(GTK_PANED(paned), inner, TRUE, FALSE);
        gtk_paned_pack1(GTK_PANED(inner), scroll_of(g_pic_icons, 380, -1), TRUE, FALSE);
        gtk_paned_pack2(GTK_PANED(inner), right, TRUE, FALSE);
    }
    gtk_container_add(GTK_CONTAINER(g_pic_window), paned);
    gtk_widget_show_all(g_pic_window);
    kpic_archives_fill();
    if (field >= 0) {
        /* Start at the picture the field holds. */
        df_i32 v;

        if (kit_get_int(k, id, field, 0, &v) && v > 0) {
            GtkTreeIter iter;
            int ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(g_pic_arc_store), &iter);

            while (ok) {
                gint file;

                gtk_tree_model_get(GTK_TREE_MODEL(g_pic_arc_store), &iter, ARC_FILE, &file, -1);
                if (file == v / IMAGE_ARCHIVE_STRIDE) {
                    GtkTreePath *path = gtk_tree_model_get_path(GTK_TREE_MODEL(g_pic_arc_store), &iter);

                    gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(g_pic_arcs)), &iter);
                    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(g_pic_arcs), path, NULL, TRUE, 0.3f, 0);
                    gtk_tree_path_free(path);
                    kpic_show(file, (int)(v % IMAGE_ARCHIVE_STRIDE));
                    break;
                }
                ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(g_pic_arc_store), &iter);
            }
        }
    }
}

/* ================================================================ Import */

static df_u8 *pixbuf_rgba(GdkPixbuf *pb, int *w, int *h)
{
    GdkPixbuf *with = gdk_pixbuf_get_has_alpha(pb) ? g_object_ref(pb) : gdk_pixbuf_add_alpha(pb, FALSE, 0, 0, 0);
    int stride = gdk_pixbuf_get_rowstride(with), y;
    const guchar *src = gdk_pixbuf_get_pixels(with);
    df_u8 *out;

    *w = gdk_pixbuf_get_width(with);
    *h = gdk_pixbuf_get_height(with);
    out = g_malloc((gsize)(*w * *h * 4));
    for (y = 0; y < *h; y++) { memcpy(out + y * *w * 4, src + y * stride, (size_t)(*w * 4)); }
    g_object_unref(with);
    return out;
}

void wins_import(void)
{
    GtkWidget *chooser, *d, *area, *row, *note;
    GtkFileFilter *filter;
    GdkPixbuf *pb;
    GError *error = NULL;
    char *path = NULL, text[256];
    df_u8 *rgba, *index;
    int w, h, used[256], colours = 0, i;

    if (kit_active() < 0) { message(GTK_MESSAGE_INFO, "Make an active plugin in Data Files first: a picture is kept in its archive."); return; }
    chooser = gtk_file_chooser_dialog_new("Bring in a picture", g_pic_window ? GTK_WINDOW(g_pic_window) : gui_window(), GTK_FILE_CHOOSER_ACTION_OPEN,
                                          "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Pictures");
    gtk_file_filter_add_pixbuf_formats(filter);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), filter);
    if (gtk_dialog_run(GTK_DIALOG(chooser)) == GTK_RESPONSE_ACCEPT) { path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser)); }
    gtk_widget_destroy(chooser);
    if (!path) { return; }
    pb = gdk_pixbuf_new_from_file(path, &error);
    if (!pb) { message(GTK_MESSAGE_ERROR, error ? error->message : "The picture did not open."); if (error) { g_error_free(error); } g_free(path); return; }
    rgba = pixbuf_rgba(pb, &w, &h);
    g_object_unref(pb);
    if (w > KITPIC_SIDE || h > KITPIC_SIDE) {
        g_snprintf(text, sizeof(text), "The picture is %d x %d. A Daggerfall picture is at most %d x %d: make it smaller first.", w, h, KITPIC_SIDE, KITPIC_SIDE);
        message(GTK_MESSAGE_ERROR, text);
        g_free(rgba); g_free(path);
        return;
    }
    index = kitpic_quantize(rgba, w, h);
    memset(used, 0, sizeof(used));
    for (i = 0; i < w * h; i++) { if (index[i] && !used[index[i]]++) { colours++; } }
    d = gtk_dialog_new_with_buttons("Bring in a picture", g_pic_window ? GTK_WINDOW(g_pic_window) : gui_window(), GTK_DIALOG_MODAL,
                                    "_Cancel", GTK_RESPONSE_CANCEL, "_Add to the plugin", GTK_RESPONSE_ACCEPT, NULL);
    area = gtk_dialog_get_content_area(GTK_DIALOG(d));
    gtk_container_set_border_width(GTK_CONTAINER(area), 10);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    {
        GtkWidget *before = kpic_new(260, 260), *after = kpic_new(260, 260), *v1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2), *v2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);

        kpic_set(before, g_memdup2(rgba, (guint)(w * h * 4)), w, h, "");
        kpic_set(after, kitpic_rgba(index, w, h), w, h, "");
        gtk_box_pack_start(GTK_BOX(v1), before, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(v1), gtk_label_new("Yours"), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(v2), after, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(v2), gtk_label_new("In the game's palette"), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), v1, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(row), v2, TRUE, TRUE, 0);
    }
    g_snprintf(text, sizeof(text), "%s: %d x %d, %d of the palette's colours. Clear pixels (alpha under half) stay clear.\n"
               "It goes into this plugin's TEXTURE archive, written when you save.", path, w, h, colours);
    note = gtk_label_new(text);
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_box_pack_start(GTK_BOX(area), row, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(area), note, FALSE, FALSE, 6);
    gtk_widget_show_all(d);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        df_i32 number = kit_picture_add(index, w, h);

        if (number < 0) { message(GTK_MESSAGE_ERROR, kit_refusal()); }
        else {
            gui_status("Picture %ld (TEXTURE.%03ld record %ld) added; it is written when you save.", (long)number, (long)(number / IMAGE_ARCHIVE_STRIDE),
                       (long)(number % IMAGE_ARCHIVE_STRIDE));
            gui_title();
            if (g_pic_window) {
                kpic_archives_fill();
                g_pic_file = (int)(number / IMAGE_ARCHIVE_STRIDE);
                kpic_records_fill(g_pic_file);
                kpic_show(g_pic_file, (int)(number % IMAGE_ARCHIVE_STRIDE));
            }
        }
    }
    gtk_widget_destroy(d);
    g_free(index); g_free(rgba); g_free(path);
}

/* ================================================================ Check and Conflicts */

enum { IS_ICON = 0, IS_TEXT, IS_KIND, IS_ID, IS_COLUMNS };

static void on_issue_activated(GtkTreeView *view, GtkTreePath *path, GtkTreeViewColumn *col, gpointer data)
{
    GtkTreeModel *model = gtk_tree_view_get_model(view);
    GtkTreeIter iter;
    gint k, id;

    if (!gtk_tree_model_get_iter(model, &iter, path)) { return; }
    gtk_tree_model_get(model, &iter, IS_KIND, &k, IS_ID, &id, -1);
    gui_select(k, id);
}

static void check_fill(GtkListStore *store, GtkWidget *note)
{
    static KitIssue issues[512];
    int n = kit_check(issues, 512), i, errors = 0;
    char text[96];

    gtk_list_store_clear(store);
    for (i = 0; i < n; i++) {
        GtkTreeIter iter;

        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, IS_ICON, issues[i].level == KIT_ISSUE_ERROR ? "dialog-error" : "dialog-warning", IS_TEXT, issues[i].text,
                           IS_KIND, issues[i].kind, IS_ID, (gint)issues[i].id, -1);
        if (issues[i].level == KIT_ISSUE_ERROR) { errors++; }
    }
    if (n) {
        g_snprintf(text, sizeof(text), "%d error%s, %d warning%s. Double-click one to go to its record.", errors, errors == 1 ? "" : "s", n - errors,
                   n - errors == 1 ? "" : "s");
    } else {
        g_snprintf(text, sizeof(text), "Nothing wrong found in %s.", kit_active_name());
    }
    gtk_label_set_text(GTK_LABEL(note), text);
}

static GtkListStore *g_check_store;
static GtkWidget *g_check_note;
static void on_check_again(GtkWidget *w, gpointer data) { check_fill(g_check_store, g_check_note); }

void wins_check(void)
{
    GtkWidget *win, *box, *view, *again;
    GtkCellRenderer *icon = gtk_cell_renderer_pixbuf_new();

    if (kit_active() < 0) { return; }
    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Check plugin");
    gtk_window_set_transient_for(GTK_WINDOW(win), gui_window());
    gtk_window_set_default_size(GTK_WINDOW(win), 820, 420);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    g_check_store = gtk_list_store_new(IS_COLUMNS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_INT);
    view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_check_store));
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), gtk_tree_view_column_new_with_attributes("", icon, "icon-name", IS_ICON, NULL));
    text_column(view, "Problem", IS_TEXT);
    g_signal_connect(view, "row-activated", G_CALLBACK(on_issue_activated), NULL);
    g_check_note = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(g_check_note), 0.0f);
    again = gtk_button_new_with_label("Check again");
    gtk_widget_set_halign(again, GTK_ALIGN_START);
    g_signal_connect(again, "clicked", G_CALLBACK(on_check_again), NULL);
    gtk_box_pack_start(GTK_BOX(box), scroll_of(view, -1, -1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), g_check_note, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), again, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(win), box);
    check_fill(g_check_store, g_check_note);
    gtk_widget_show_all(win);
}

enum { CF_TABLE = 0, CF_ID, CF_NAME, CF_FIELD, CF_FILES, CF_WINNER, CF_KIND, CF_COLUMNS };

static void on_conflict_activated(GtkTreeView *view, GtkTreePath *path, GtkTreeViewColumn *col, gpointer data)
{
    GtkTreeModel *model = gtk_tree_view_get_model(view);
    GtkTreeIter iter;
    gint k, id;

    if (!gtk_tree_model_get_iter(model, &iter, path)) { return; }
    gtk_tree_model_get(model, &iter, CF_KIND, &k, CF_ID, &id, -1);
    gui_select(k, id);
}

void wins_conflicts(void)
{
    static KitConflict list[2048];
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL), *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6), *view, *note;
    GtkListStore *store = gtk_list_store_new(CF_COLUMNS, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT);
    int n = kit_conflicts(list, 2048), i;
    char text[160];

    gtk_window_set_title(GTK_WINDOW(win), "Conflicts");
    gtk_window_set_transient_for(GTK_WINDOW(win), gui_window());
    gtk_window_set_default_size(GTK_WINDOW(win), 820, 460);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    for (i = 0; i < n; i++) {
        GtkTreeIter iter;
        char label[KIT_TEXT];
        const KitTable *t = kitref_table(kit_kind_tag(list[i].kind));

        kit_record_label(list[i].kind, list[i].id, label, sizeof(label));
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, CF_TABLE, t ? t->title : kit_kind_table(list[i].kind), CF_ID, (gint)list[i].id, CF_NAME, label,
                           CF_FIELD, kit_field_name(list[i].kind, list[i].field), CF_FILES, list[i].files, CF_WINNER, kit_file_name(list[i].winner),
                           CF_KIND, list[i].kind, -1);
    }
    view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    text_column(view, "Table", CF_TABLE);
    text_column(view, "ID", CF_ID);
    text_column(view, "Name", CF_NAME);
    text_column(view, "Field", CF_FIELD);
    text_column(view, "Files", CF_FILES);
    text_column(view, "Wins", CF_WINNER);
    g_signal_connect(view, "row-activated", G_CALLBACK(on_conflict_activated), NULL);
    g_snprintf(text, sizeof(text), n ? "%d field%s set by two or more mods. The later one in the load order wins. Double-click to go there."
                                     : "No two loaded mods set the same field.", n, n == 1 ? "" : "s");
    note = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), scroll_of(view, -1, -1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(win), box);
    gtk_widget_show_all(win);
    g_object_unref(store);
}

/* ================================================================ List in group, New record, About */

static GtkWidget *g_lg_group, *g_lg_place, *g_lg_stats, *g_lg_stats_label;

static void lg_update(GtkWidget *w, gpointer data)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(g_lg_group));
    int group = id ? atoi(id) : 0, place = kit_group_next(group);
    char text[96];

    g_snprintf(text, sizeof(text), place >= 0 ? "It goes at place %d of the group." : "That group is full.", place);
    gtk_label_set_text(GTK_LABEL(g_lg_place), text);
    gtk_widget_set_visible(g_lg_stats, group == ITEM_GROUP_WEAPON);
    gtk_widget_set_visible(g_lg_stats_label, group == ITEM_GROUP_WEAPON);
}

void wins_list_in_group(df_i32 template_id)
{
    GtkWidget *d = gtk_dialog_new_with_buttons("List in an item group", gui_window(), GTK_DIALOG_MODAL, "_Cancel", GTK_RESPONSE_CANCEL, "_List", GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(d)), *grid = gtk_grid_new(), *slot, *tmpl = NULL;
    int tk = kit_kind_of("TMPL"), ws = kit_kind_of("WPNS"), ig = kit_kind_of("IGRP"), i, row = 0;
    char id[32], label[KIT_TEXT], text[KIT_TEXT + 32];
    df_i32 near = -1;

    gtk_container_set_border_width(GTK_CONTAINER(area), 10);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    if (template_id < 0) {
        tmpl = gtk_combo_box_text_new();
        for (i = 0; i < kit_records(tk); i++) {
            df_i32 t = kit_record_id(tk, i);

            kit_record_label(tk, t, label, sizeof(label));
            g_snprintf(id, sizeof(id), "%ld", (long)t);
            g_snprintf(text, sizeof(text), "%ld: %s", (long)t, label);
            gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(tmpl), id, text);
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(tmpl), kit_records(tk) - 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Template"), 0, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), tmpl, 1, row++, 1, 1);
    } else {
        kit_record_label(tk, template_id, label, sizeof(label));
        g_snprintf(text, sizeof(text), "Template %ld, %s", (long)template_id, label);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new(text), 0, row++, 2, 1);
    }
    /* The group a template already stands in, and the weapon place of its stats, are the first guesses. */
    if (template_id >= 0) {
        KitUse uses[16];
        int n = kit_uses(tk, template_id, uses, 16);

        for (i = 0; i < n; i++) { if (uses[i].kind == ig) { near = uses[i].id; } }
    }
    g_lg_group = gtk_combo_box_text_new();
    for (i = 0; i < kitref_names(KIT_NAMES_GROUP); i++) {
        g_snprintf(id, sizeof(id), "%d", kitref_name_value(KIT_NAMES_GROUP, i));
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(g_lg_group), id, kitref_name_at(KIT_NAMES_GROUP, i));
    }
    g_snprintf(id, sizeof(id), "%d", near >= 0 ? (int)(near / ITEM_GROUP_STRIDE) : ITEM_GROUP_WEAPON);
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(g_lg_group), id);
    g_signal_connect(g_lg_group, "changed", G_CALLBACK(lg_update), NULL);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Group"), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), g_lg_group, 1, row++, 1, 1);
    g_lg_place = gtk_label_new("");
    gtk_grid_attach(GTK_GRID(grid), g_lg_place, 1, row++, 1, 1);
    slot = gtk_combo_box_text_new();
    for (i = 0; i < kitref_names(KIT_NAMES_SLOT); i++) {
        g_snprintf(id, sizeof(id), "%d", kitref_name_value(KIT_NAMES_SLOT, i));
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(slot), id, kitref_name_at(KIT_NAMES_SLOT, i));
    }
    {
        df_i32 s = ITEM_SLOT_NONE;

        if (near >= 0) { kit_get_int(ig, near, kit_field_of(ig, "slot"), 0, &s); }
        g_snprintf(id, sizeof(id), "%ld", (long)s);
        gtk_combo_box_set_active_id(GTK_COMBO_BOX(slot), id);
    }
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Worn in"), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), slot, 1, row++, 1, 1);
    g_lg_stats_label = gtk_label_new("Weapon stats from");
    g_lg_stats = gtk_combo_box_text_new();
    for (i = 0; ws >= 0 && i < kit_records(ws); i++) {
        df_i32 w = kit_record_id(ws, i);

        kit_record_label(ws, w, label, sizeof(label));
        g_snprintf(id, sizeof(id), "%ld", (long)w);
        g_snprintf(text, sizeof(text), "place %ld: %s", (long)w, label);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(g_lg_stats), id, text);
    }
    g_snprintf(id, sizeof(id), "%ld", near >= 0 && near / ITEM_GROUP_STRIDE == ITEM_GROUP_WEAPON ? (long)(near % ITEM_GROUP_STRIDE) : 0L);
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(g_lg_stats), id);
    gtk_widget_set_no_show_all(g_lg_stats, TRUE);
    gtk_widget_set_no_show_all(g_lg_stats_label, TRUE);
    gtk_grid_attach(GTK_GRID(grid), g_lg_stats_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), g_lg_stats, 1, row++, 1, 1);
    gtk_box_pack_start(GTK_BOX(area), grid, TRUE, TRUE, 0);
    gtk_widget_show_all(d);
    lg_update(NULL, NULL);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        df_i32 t = template_id >= 0 ? template_id : (tmpl && gtk_combo_box_get_active_id(GTK_COMBO_BOX(tmpl)) ? atol(gtk_combo_box_get_active_id(GTK_COMBO_BOX(tmpl))) : -1);
        int group = atoi(gtk_combo_box_get_active_id(GTK_COMBO_BOX(g_lg_group)));
        int s = gtk_combo_box_get_active_id(GTK_COMBO_BOX(slot)) ? atoi(gtk_combo_box_get_active_id(GTK_COMBO_BOX(slot))) : ITEM_SLOT_NONE;
        int from = gtk_combo_box_get_active_id(GTK_COMBO_BOX(g_lg_stats)) ? atoi(gtk_combo_box_get_active_id(GTK_COMBO_BOX(g_lg_stats))) : -1;
        df_i32 made = t >= 0 ? kit_list_in_group(t, group, s, from) : -1;

        if (made < 0) { gui_status("Not listed: %s", kit_refusal()); }
        else {
            gui_status("Listed at %s place %d.", kitref_name_of(KIT_NAMES_GROUP, group), (int)(made % ITEM_GROUP_STRIDE));
            gui_reload();
        }
    }
    gtk_widget_destroy(d);
}

void wins_new_record(void)
{
    const KitTable *t;
    df_i32 id;

    if (g.kind < 0 || kit_active() < 0) { return; }
    t = kitref_table(kit_kind_tag(g.kind));
    if (!strcmp(kit_kind_tag(g.kind), "IGRP")) { wins_list_in_group(-1); return; }
    if (t && t->fixed) { gui_status("%s: its rows are the game's code; none can be added.", t->title); return; }
    if (t && !t->grows) {
        GtkWidget *d = gtk_message_dialog_new(gui_window(), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_OK_CANCEL,
                                              "The game reads only its own rows of %s: a new row is kept in the plugin but not used. Make one anyway?", t->title);
        int answer = gtk_dialog_run(GTK_DIALOG(d));

        gtk_widget_destroy(d);
        if (answer != GTK_RESPONSE_OK) { return; }
    }
    id = kit_new_record(g.kind, -1, -1);
    if (id < 0) { gui_status("%s", kit_refusal()); return; }
    gui_reload();
    gui_select(g.kind, id);
    gui_status("Record %ld made with the table's defaults.", (long)id);
}

void wins_about(void)
{
    gtk_show_about_dialog(gui_window(), "program-name", APP_NAME, "version", "1",
                          "comments", "The GFALL construction kit: MAIN.DAT's tables, mods over them, and pictures of your own.\n"
                                      "Every change goes into the active plugin, a .DAT the game loads from DATA/LOADORDR.TXT.\n"
                                      "docs/fallkit.md is the manual.",
                          NULL);
}
