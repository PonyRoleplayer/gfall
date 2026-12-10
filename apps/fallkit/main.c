/*
 * FALLKIT, the GFALL construction kit (docs/fallkit.md): the application, the main window, its
 * menus and toolbar, the object tree and the record list. The record editor is form.c; the other
 * windows are wins.c. Every rule and every file goes through the model, kit.h.
 *
 * Run: build/fallkit [game folder]. With no folder, the last one, or a folder chooser.
 */
#include "gui.h"

#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Gui g;

/* ---------------------------------------------------------------- settings file */

#define INI_GROUP "fallkit"
static GKeyFile *g_ini;
static char *g_ini_path;

static void ini_load(void)
{
    char *dir = g_build_filename(g_get_user_config_dir(), "fallkit", NULL);

    g_mkdir_with_parents(dir, 0755);
    g_ini_path = g_build_filename(dir, "fallkit.ini", NULL);
    g_free(dir);
    g_ini = g_key_file_new();
    g_key_file_load_from_file(g_ini, g_ini_path, G_KEY_FILE_KEEP_COMMENTS, NULL);
}

static void ini_save(void) { if (g_ini) { g_key_file_save_to_file(g_ini, g_ini_path, NULL); } }

const char *ini_get(const char *key)
{
    static char value[KIT_PATH];
    char *v = g_key_file_get_string(g_ini, INI_GROUP, key, NULL);

    value[0] = 0;
    if (v) { g_strlcpy(value, v, sizeof(value)); g_free(v); }
    return value;
}

void ini_set(const char *key, const char *value) { g_key_file_set_string(g_ini, INI_GROUP, key, value); ini_save(); }

/* The active plugin is remembered for each folder. */
static char *active_key(void) { return g_strdup_printf("active:%s", kit_folder()); }

static void remember_active(void)
{
    char *key = active_key();

    ini_set(key, kit_active_name());
    g_free(key);
}

void gui_remember_active(void) { remember_active(); }

/* ---------------------------------------------------------------- status and title */

void gui_status(const char *fmt, ...)
{
    char text[512];
    va_list ap;

    va_start(ap, fmt);
    g_vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    gtk_label_set_text(GTK_LABEL(g.status), text);
}

GtkWindow *gui_window(void) { return GTK_WINDOW(g.window); }

static void actions_update(void)
{
    int i, plugin = kit_active() >= 0;

    for (i = 0; i < g.nneed_plugin; i++) { gtk_widget_set_sensitive(g.need_plugin[i], plugin); }
    for (i = 0; i < 2; i++) {
        if (g.undo_item[i]) { gtk_widget_set_sensitive(g.undo_item[i], kit_can_undo()); }
        if (g.redo_item[i]) { gtk_widget_set_sensitive(g.redo_item[i], kit_can_redo()); }
    }
}

void gui_title(void)
{
    char *base = g_path_get_basename(kit_folder()), *title, *active;

    active = kit_active() >= 0 ? g_strdup_printf("%s%s", kit_active_name(), kit_dirty() ? " (unsaved)" : "") : g_strdup("no active plugin: browsing");
    title = g_strdup_printf("%s%s - %s - %s", kit_dirty() ? "*" : "", APP_NAME, base, kit_active() >= 0 ? kit_active_name() : "browsing");
    gtk_window_set_title(GTK_WINDOW(g.window), title);
    gtk_label_set_text(GTK_LABEL(g.active_label), active);
    g_free(base); g_free(title); g_free(active);
    actions_update();
}

int gui_may_discard(void)
{
    GtkWidget *d;
    int answer;

    if (!kit_dirty()) { return 1; }
    d = gtk_message_dialog_new(GTK_WINDOW(g.window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                               "%s has changes that are not saved.", kit_active_name());
    gtk_dialog_add_buttons(GTK_DIALOG(d), "_Discard", GTK_RESPONSE_REJECT, "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
    answer = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (answer == GTK_RESPONSE_ACCEPT) {
        if (!kit_save()) { gui_status("Not saved: %s", kit_error()); return 0; }
        return 1;
    }
    return answer == GTK_RESPONSE_REJECT;
}

/* ---------------------------------------------------------------- the object tree */

enum { TREE_TEXT = 0, TREE_KIND, TREE_COUNT, TREE_COLUMNS };

static void tree_fill(void)
{
    GtkTreeIter cat_iter, iter;
    int cat, k, i;
    char count[32];

    gtk_tree_store_clear(g.tree_store);
    for (cat = 0; cat < KIT_CATS; cat++) {
        int any = 0;

        for (i = 0; i <= kitref_tables(); i++) {
            /* The catalogue's tables in its order, then (i == kitref_tables()) the ones it does not know. */
            for (k = 0; k < kit_kinds(); k++) {
                const KitTable *t = kitref_table(kit_kind_tag(k));
                const char *title;

                if (i < kitref_tables() ? t != kitref_table_at(i) || t->category != cat : (t || cat != KIT_CAT_MOD)) { continue; }
                if (!any) {
                    gtk_tree_store_append(g.tree_store, &cat_iter, NULL);
                    gtk_tree_store_set(g.tree_store, &cat_iter, TREE_TEXT, kitref_category_name(cat), TREE_KIND, -1, TREE_COUNT, "", -1);
                    any = 1;
                }
                title = t ? t->title : kit_kind_table(k);
                g_snprintf(count, sizeof(count), "%d", kit_records(k));
                gtk_tree_store_append(g.tree_store, &iter, &cat_iter);
                gtk_tree_store_set(g.tree_store, &iter, TREE_TEXT, title, TREE_KIND, k, TREE_COUNT, count, -1);
            }
        }
    }
    gtk_tree_view_expand_all(GTK_TREE_VIEW(g.tree));
}

static int tree_find(GtkTreeModel *model, GtkTreeIter *parent, int k, GtkTreeIter *out)
{
    GtkTreeIter iter;
    int ok = gtk_tree_model_iter_children(model, &iter, parent);

    while (ok) {
        int kind;

        gtk_tree_model_get(model, &iter, TREE_KIND, &kind, -1);
        if (kind == k) { *out = iter; return 1; }
        if (tree_find(model, &iter, k, out)) { return 1; }
        ok = gtk_tree_model_iter_next(model, &iter);
    }
    return 0;
}

static void tree_counts(void)
{
    GtkTreeModel *model = GTK_TREE_MODEL(g.tree_store);
    int k;

    for (k = 0; k < kit_kinds(); k++) {
        GtkTreeIter iter;
        char count[32];

        if (!tree_find(model, NULL, k, &iter)) { continue; }
        g_snprintf(count, sizeof(count), kit_plugin_records(k) ? "%d (%d)" : "%d", kit_records(k), kit_plugin_records(k));
        gtk_tree_store_set(g.tree_store, &iter, TREE_COUNT, count, -1);
    }
}

/* ---------------------------------------------------------------- the record list */

enum { LIST_ID = 0, LIST_LABEL, LIST_C0, LIST_C1, LIST_C2, LIST_C3, LIST_FROM, LIST_MARK, LIST_WEIGHT, LIST_COLOUR, LIST_COLUMNS };
#define LIST_KEYS 4
static GtkTreeViewColumn *g_col[LIST_COLUMNS];
static const char *g_key_field[LIST_KEYS];

/* The key columns of a kind: the catalogue's, else its first fields after the id. */
static void list_keys(int k)
{
    const KitTable *t = kitref_table(kit_kind_tag(k));
    int i, f = 1;

    for (i = 0; i < LIST_KEYS; i++) {
        g_key_field[i] = 0;
        if (t) { g_key_field[i] = t->column[i]; }
        else {
            while (f < kit_fields(k) && t == 0) {
                int type, size, count;

                kit_field(k, f, &type, &size, &count);
                if (count == 1) { g_key_field[i] = kit_field_name(k, f); f++; break; }
                f++;
            }
        }
    }
}

static void row_values(int k, df_i32 id, GtkTreeIter *iter)
{
    char label[KIT_TEXT], from[KIT_FILE_NAME], col[LIST_KEYS][96], by[KIT_FILE_NAME];
    int state = kit_record_state(k, id), i, f, over = 0;
    const char *mark = "", *colour = NULL;

    kit_record_label(k, id, label, sizeof(label));
    kit_record_from(k, id, from, sizeof(from));
    for (i = 0; i < LIST_KEYS; i++) {
        col[i][0] = 0;
        if (g_key_field[i]) { kit_get_text(k, id, kit_field_of(k, g_key_field[i]), col[i], sizeof(col[i])); }
    }
    for (f = 1; state != KIT_REC_BASE && f < kit_fields(k) && !over; f++) { over = kit_overridden(k, id, f, by, sizeof(by)); }
    if (state == KIT_REC_NEW) { mark = "N"; colour = "#1a7f37"; }
    else if (state == KIT_REC_CHANGED) { mark = "C"; colour = "#0b5cad"; }
    if (over) { mark = state == KIT_REC_NEW ? "N!" : "C!"; colour = "#b42318"; }
    gtk_list_store_set(g.list_store, iter, LIST_ID, (gint)id, LIST_LABEL, label, LIST_C0, col[0], LIST_C1, col[1], LIST_C2, col[2], LIST_C3, col[3],
                       LIST_FROM, from, LIST_MARK, mark, LIST_WEIGHT, state == KIT_REC_NEW ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL, LIST_COLOUR, colour, -1);
}

static int contains_fold(const char *hay, const char *needle)
{
    char *a = g_utf8_casefold(hay, -1), *b = g_utf8_casefold(needle, -1);
    int hit = strstr(a, b) != NULL;

    g_free(a); g_free(b);
    return hit;
}

static int row_matches(int k, df_i32 id, const char *q)
{
    char text[KIT_TEXT];
    int f, i;

    if (!q[0]) { return 1; }
    if (q[0] == '#') { return id == (df_i32)atol(q + 1); }
    g_snprintf(text, sizeof(text), "%ld", (long)id);
    if (contains_fold(text, q)) { return 1; }
    kit_record_label(k, id, text, sizeof(text));
    if (contains_fold(text, q)) { return 1; }
    for (i = 0; i < LIST_KEYS; i++) {
        if (g_key_field[i] && kit_get_text(k, id, kit_field_of(k, g_key_field[i]), text, sizeof(text)) && contains_fold(text, q)) { return 1; }
    }
    for (f = 1; f < kit_fields(k); f++) {
        int type, size, count;

        kit_field(k, f, &type, &size, &count);
        if (type == 's' && kit_get_text(k, id, f, text, sizeof(text)) && contains_fold(text, q)) { return 1; }
    }
    return 0;
}

static int list_select_id(df_i32 id)
{
    GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(g.list));
    GtkTreeIter iter;
    int ok = gtk_tree_model_get_iter_first(model, &iter);

    while (ok) {
        gint v;

        gtk_tree_model_get(model, &iter, LIST_ID, &v, -1);
        if (v == id) {
            GtkTreePath *path = gtk_tree_model_get_path(model, &iter);

            gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(g.list)), &iter);
            gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(g.list), path, NULL, FALSE, 0, 0);
            gtk_tree_path_free(path);
            return 1;
        }
        ok = gtk_tree_model_iter_next(model, &iter);
    }
    return 0;
}

void gui_list(void)
{
    const char *q = gtk_entry_get_text(GTK_ENTRY(g.filter));
    int only = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g.changed_only)), i, shown = 0;
    df_i32 keep = g.id;

    g.filling++;
    gtk_list_store_clear(g.list_store);
    if (g.kind >= 0) {
        list_keys(g.kind);
        for (i = 0; i < LIST_KEYS; i++) {
            gtk_tree_view_column_set_title(g_col[LIST_C0 + i], g_key_field[i] ? g_key_field[i] : "");
            gtk_tree_view_column_set_visible(g_col[LIST_C0 + i], g_key_field[i] != 0);
        }
        for (i = 0; i < kit_records(g.kind); i++) {
            df_i32 id = kit_record_id(g.kind, i);
            GtkTreeIter iter;

            if (only && kit_record_state(g.kind, id) == KIT_REC_BASE) { continue; }
            if (!row_matches(g.kind, id, q)) { continue; }
            gtk_list_store_append(g.list_store, &iter);
            row_values(g.kind, id, &iter);
            shown++;
        }
    } else {
        for (i = 0; i < LIST_KEYS; i++) { gtk_tree_view_column_set_visible(g_col[LIST_C0 + i], FALSE); }
    }
    g.filling--;
    if (keep >= 0 && list_select_id(keep)) { return; }
    if (shown) {
        GtkTreeIter iter;

        gtk_tree_model_get_iter_first(gtk_tree_view_get_model(GTK_TREE_VIEW(g.list)), &iter);
        gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(g.list)), &iter);
    } else {
        g.id = -1;
        form_clear();
    }
}

void gui_edited(void)
{
    GtkTreeModel *model = GTK_TREE_MODEL(g.list_store);
    GtkTreeIter iter;
    int ok = gtk_tree_model_get_iter_first(model, &iter);

    while (ok) {
        gint v;

        gtk_tree_model_get(model, &iter, LIST_ID, &v, -1);
        if (v == g.id) { row_values(g.kind, g.id, &iter); break; }
        ok = gtk_tree_model_iter_next(model, &iter);
    }
    tree_counts();
    gui_title();
}

void gui_reload(void)
{
    int k = g.kind;
    df_i32 id = g.id;

    tree_counts();
    if (k >= kit_kinds()) { k = -1; }
    g.kind = k;
    g.id = id;
    gui_list();
    if (g.id >= 0 && kit_record_index(g.kind, g.id) >= 0) { form_show(g.kind, g.id); }
    gui_title();
}

void gui_select(int k, df_i32 id)
{
    GtkTreeIter iter;

    if (k < 0 || k >= kit_kinds()) { return; }
    g.id = id;
    if (k != g.kind && tree_find(GTK_TREE_MODEL(g.tree_store), NULL, k, &iter)) {
        gtk_entry_set_text(GTK_ENTRY(g.filter), "");
        gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(g.tree)), &iter);
    }
    g.id = id;
    if (!list_select_id(id)) {
        gtk_entry_set_text(GTK_ENTRY(g.filter), "");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g.changed_only), FALSE);
        gui_list();
        list_select_id(id);
    }
}

static void on_tree_selected(GtkTreeSelection *sel, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter iter;
    int k;

    if (!gtk_tree_selection_get_selected(sel, &model, &iter)) { return; }
    gtk_tree_model_get(model, &iter, TREE_KIND, &k, -1);
    if (k < 0) { return; }
    if (k != g.kind) { g.kind = k; gui_list(); }
}

static void on_list_selected(GtkTreeSelection *sel, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter iter;
    gint id;

    if (g.filling || !gtk_tree_selection_get_selected(sel, &model, &iter)) { return; }
    gtk_tree_model_get(model, &iter, LIST_ID, &id, -1);
    g.id = id;
    form_show(g.kind, g.id);
}

static void on_filter(GtkWidget *w, gpointer data) { gui_list(); }

/* ---------------------------------------------------------------- commands */

static void open_folder_dialog(void);

static void cmd_open(GtkWidget *w, gpointer data) { if (gui_may_discard()) { open_folder_dialog(); } }

static void cmd_save(GtkWidget *w, gpointer data)
{
    if (kit_active() < 0) { return; }
    if (kit_save()) {
        gui_status("Saved DATA/%s (%d records).", kit_active_name(), kit_plugin_records(-1));
        remember_active();
    } else {
        gui_status("Not saved: %s", kit_error());
    }
    gui_reload();
}

static void cmd_export(GtkWidget *w, gpointer data)
{
    GtkWidget *d;
    char *name;
    static char text[4 << 20];

    if (kit_active() < 0) { return; }
    d = gtk_file_chooser_dialog_new("Export the plugin as dfrec text", GTK_WINDOW(g.window), GTK_FILE_CHOOSER_ACTION_SAVE,
                                    "_Cancel", GTK_RESPONSE_CANCEL, "_Export", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
    name = g_strdup_printf("%.*s.txt", (int)strlen(kit_active_name()) - 4, kit_active_name());
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), name);
    g_free(name);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        df_u32 n = kit_plugin_text(text, sizeof(text));

        if (n && g_file_set_contents(path, text, n, NULL)) { gui_status("Exported %s.", path); }
        else { gui_status("The text could not be written."); }
        g_free(path);
    }
    gtk_widget_destroy(d);
}

static void cmd_new(GtkWidget *w, gpointer data) { wins_new_record(); }

static void cmd_duplicate(GtkWidget *w, gpointer data)
{
    df_i32 id;

    if (g.kind < 0 || g.id < 0) { return; }
    id = kit_new_record(g.kind, g.id, -1);
    if (id < 0) { gui_status("%s", kit_refusal()); return; }
    tree_counts();
    gui_select(g.kind, id);
    gui_status("Record %ld made, a copy of %ld. Change what differs.", (long)id, (long)g.id);
}

static void cmd_revert(GtkWidget *w, gpointer data)
{
    if (g.kind < 0 || g.id < 0) { return; }
    kit_revert_record(g.kind, g.id);
    gui_reload();
}

static void cmd_remove(GtkWidget *w, gpointer data)
{
    if (g.kind < 0 || g.id < 0) { return; }
    if (!kit_remove_record(g.kind, g.id)) { gui_status("%s", kit_refusal()); return; }
    g.id = -1;
    gui_reload();
}

static void cmd_undo(GtkWidget *w, gpointer data) { if (kit_undo()) { gui_reload(); gui_status("Undone."); } }
static void cmd_redo(GtkWidget *w, gpointer data) { if (kit_redo()) { gui_reload(); gui_status("Redone."); } }
static void cmd_data(GtkWidget *w, gpointer data) { wins_data_files(); }
static void cmd_settings(GtkWidget *w, gpointer data) { wins_settings(); }
static void cmd_pictures(GtkWidget *w, gpointer data) { wins_pictures(-1, -1, -1); }
static void cmd_check(GtkWidget *w, gpointer data) { wins_check(); }
static void cmd_conflicts(GtkWidget *w, gpointer data) { wins_conflicts(); }
static void cmd_about(GtkWidget *w, gpointer data) { wins_about(); }
static void cmd_find(GtkWidget *w, gpointer data) { gtk_widget_grab_focus(g.filter); }
static void cmd_quit(GtkWidget *w, gpointer data) { if (gui_may_discard()) { gtk_main_quit(); } }

static gboolean on_delete(GtkWidget *w, GdkEvent *e, gpointer data)
{
    int width, height;
    char text[32];

    if (!gui_may_discard()) { return TRUE; }
    gtk_window_get_size(GTK_WINDOW(g.window), &width, &height);
    g_snprintf(text, sizeof(text), "%d", width); ini_set("width", text);
    g_snprintf(text, sizeof(text), "%d", height); ini_set("height", text);
    g_snprintf(text, sizeof(text), "%d", gtk_paned_get_position(GTK_PANED(g.paned_left))); ini_set("pane_left", text);
    g_snprintf(text, sizeof(text), "%d", gtk_paned_get_position(GTK_PANED(g.paned_right))); ini_set("pane_right", text);
    gtk_main_quit();
    return FALSE;
}

static gboolean on_list_key(GtkWidget *w, GdkEventKey *e, gpointer data)
{
    if (e->keyval == GDK_KEY_Delete) { cmd_remove(w, data); return TRUE; }
    return FALSE;
}

/* ---------------------------------------------------------------- building the window */

static GtkWidget *menu_item(GtkWidget *menu, GtkAccelGroup *accel, const char *label, guint key, GdkModifierType mods, GCallback cb, int needs_plugin)
{
    GtkWidget *item = gtk_menu_item_new_with_mnemonic(label);

    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    if (key) { gtk_widget_add_accelerator(item, "activate", accel, key, mods, GTK_ACCEL_VISIBLE); }
    g_signal_connect(item, "activate", cb, NULL);
    if (needs_plugin && g.nneed_plugin < (int)G_N_ELEMENTS(g.need_plugin)) { g.need_plugin[g.nneed_plugin++] = item; }
    return item;
}

static GtkWidget *menu_of(GtkWidget *bar, const char *label)
{
    GtkWidget *top = gtk_menu_item_new_with_mnemonic(label), *menu = gtk_menu_new();

    gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(bar), top);
    return menu;
}

static void separator(GtkWidget *menu) { gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new()); }

static GtkWidget *menus(GtkAccelGroup *accel)
{
    GtkWidget *bar = gtk_menu_bar_new(), *m;

    m = menu_of(bar, "_File");
    menu_item(m, accel, "_Open game folder...", GDK_KEY_o, GDK_CONTROL_MASK, G_CALLBACK(cmd_open), 0);
    menu_item(m, accel, "_Data Files...", GDK_KEY_l, GDK_CONTROL_MASK, G_CALLBACK(cmd_data), 0);
    separator(m);
    menu_item(m, accel, "_Save", GDK_KEY_s, GDK_CONTROL_MASK, G_CALLBACK(cmd_save), 1);
    menu_item(m, accel, "_Export as text...", 0, 0, G_CALLBACK(cmd_export), 1);
    separator(m);
    menu_item(m, accel, "_Quit", GDK_KEY_q, GDK_CONTROL_MASK, G_CALLBACK(cmd_quit), 0);
    m = menu_of(bar, "_Edit");
    g.undo_item[0] = menu_item(m, accel, "_Undo", GDK_KEY_z, GDK_CONTROL_MASK, G_CALLBACK(cmd_undo), 0);
    g.redo_item[0] = menu_item(m, accel, "_Redo", GDK_KEY_y, GDK_CONTROL_MASK, G_CALLBACK(cmd_redo), 0);
    separator(m);
    menu_item(m, accel, "_New record...", GDK_KEY_n, GDK_CONTROL_MASK, G_CALLBACK(cmd_new), 1);
    menu_item(m, accel, "_Duplicate record", GDK_KEY_d, GDK_CONTROL_MASK, G_CALLBACK(cmd_duplicate), 1);
    menu_item(m, accel, "Re_vert record", 0, 0, G_CALLBACK(cmd_revert), 1);
    menu_item(m, accel, "Re_move new record (Delete)", 0, 0, G_CALLBACK(cmd_remove), 1);
    separator(m);
    menu_item(m, accel, "_Find", GDK_KEY_f, GDK_CONTROL_MASK, G_CALLBACK(cmd_find), 0);
    m = menu_of(bar, "_View");
    menu_item(m, accel, "_Game Settings...", GDK_KEY_g, GDK_CONTROL_MASK, G_CALLBACK(cmd_settings), 0);
    menu_item(m, accel, "_Pictures...", GDK_KEY_p, GDK_CONTROL_MASK, G_CALLBACK(cmd_pictures), 0);
    menu_item(m, accel, "_Check plugin...", GDK_KEY_F5, 0, G_CALLBACK(cmd_check), 1);
    menu_item(m, accel, "C_onflicts...", 0, 0, G_CALLBACK(cmd_conflicts), 0);
    m = menu_of(bar, "_Help");
    menu_item(m, accel, "_About FALLKIT", 0, 0, G_CALLBACK(cmd_about), 0);
    return bar;
}

static GtkToolItem *tool(GtkWidget *bar, const char *icon, const char *label, const char *tip, GCallback cb, int needs_plugin)
{
    GtkToolItem *item = gtk_tool_button_new(gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_LARGE_TOOLBAR), label);

    gtk_tool_item_set_tooltip_text(item, tip);
    gtk_tool_item_set_is_important(item, TRUE);
    g_signal_connect(item, "clicked", cb, NULL);
    gtk_toolbar_insert(GTK_TOOLBAR(bar), item, -1);
    if (needs_plugin && g.nneed_plugin < (int)G_N_ELEMENTS(g.need_plugin)) { g.need_plugin[g.nneed_plugin++] = GTK_WIDGET(item); }
    return item;
}

static GtkWidget *toolbar(void)
{
    GtkWidget *bar = gtk_toolbar_new();

    gtk_toolbar_set_style(GTK_TOOLBAR(bar), GTK_TOOLBAR_BOTH_HORIZ);
    tool(bar, "folder-open", "Data Files", "Choose the mods to load and the active plugin (Ctrl+L)", G_CALLBACK(cmd_data), 0);
    tool(bar, "document-save", "Save", "Save the active plugin (Ctrl+S)", G_CALLBACK(cmd_save), 1);
    gtk_toolbar_insert(GTK_TOOLBAR(bar), gtk_separator_tool_item_new(), -1);
    tool(bar, "document-new", "New", "A new record of this table (Ctrl+N)", G_CALLBACK(cmd_new), 1);
    tool(bar, "edit-copy", "Duplicate", "A copy of this record with a new id (Ctrl+D)", G_CALLBACK(cmd_duplicate), 1);
    tool(bar, "document-revert", "Revert", "Put this record back as the loaded files have it", G_CALLBACK(cmd_revert), 1);
    g.undo_item[1] = GTK_WIDGET(tool(bar, "edit-undo", "Undo", "Undo (Ctrl+Z)", G_CALLBACK(cmd_undo), 0));
    g.redo_item[1] = GTK_WIDGET(tool(bar, "edit-redo", "Redo", "Redo (Ctrl+Y)", G_CALLBACK(cmd_redo), 0));
    gtk_toolbar_insert(GTK_TOOLBAR(bar), gtk_separator_tool_item_new(), -1);
    tool(bar, "preferences-system", "Settings", "Game settings: the rule numbers (Ctrl+G)", G_CALLBACK(cmd_settings), 0);
    tool(bar, "image-x-generic", "Pictures", "Browse TEXTURE pictures; bring in your own (Ctrl+P)", G_CALLBACK(cmd_pictures), 0);
    tool(bar, "dialog-warning", "Check", "Problems in the active plugin (F5)", G_CALLBACK(cmd_check), 1);
    return bar;
}

static GtkWidget *scrolled(GtkWidget *child)
{
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);

    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(s), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(s), child);
    return s;
}

static GtkWidget *object_tree(void)
{
    GtkCellRenderer *text = gtk_cell_renderer_text_new(), *count = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *col;

    g.tree_store = gtk_tree_store_new(TREE_COLUMNS, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING);
    g.tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g.tree_store));
    col = gtk_tree_view_column_new_with_attributes("Object window", text, "text", TREE_TEXT, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(g.tree), col);
    g_object_set(count, "foreground", "#777777", "xalign", 1.0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(g.tree), gtk_tree_view_column_new_with_attributes("", count, "text", TREE_COUNT, NULL));
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(g.tree)), "changed", G_CALLBACK(on_tree_selected), NULL);
    return scrolled(g.tree);
}

static GtkTreeViewColumn *list_column(const char *title, int column, int sort)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(title, r, "text", column, "weight", LIST_WEIGHT, "foreground", LIST_COLOUR, NULL);

    gtk_tree_view_column_set_resizable(col, TRUE);
    gtk_tree_view_column_set_sort_column_id(col, sort);
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(g.list), col);
    return col;
}

static GtkWidget *record_list(void)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4), *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    int i;

    g.filter = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(g.filter), "Filter: a name, a word, an id, or #id");
    g_signal_connect(g.filter, "search-changed", G_CALLBACK(on_filter), NULL);
    g.changed_only = gtk_check_button_new_with_label("Plugin's only");
    gtk_widget_set_tooltip_text(g.changed_only, "Show only the records the active plugin adds or changes");
    g_signal_connect(g.changed_only, "toggled", G_CALLBACK(on_filter), NULL);
    gtk_box_pack_start(GTK_BOX(row), g.filter, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), g.changed_only, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
    g.list_store = gtk_list_store_new(LIST_COLUMNS, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                      G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING);
    g.list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g.list_store));
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(g.list), FALSE);
    g_col[LIST_ID] = list_column("ID", LIST_ID, LIST_ID);
    g_col[LIST_LABEL] = list_column("Name", LIST_LABEL, LIST_LABEL);
    gtk_tree_view_column_set_expand(g_col[LIST_LABEL], TRUE);
    gtk_tree_view_column_set_min_width(g_col[LIST_LABEL], 140);
    for (i = 0; i < LIST_KEYS; i++) { g_col[LIST_C0 + i] = list_column("", LIST_C0 + i, LIST_C0 + i); }
    g_col[LIST_FROM] = list_column("From", LIST_FROM, LIST_FROM);
    g_col[LIST_MARK] = list_column("", LIST_MARK, LIST_MARK);
    gtk_widget_set_tooltip_text(g.list, "N: new in the active plugin. C: changed by it. !: a later plugin sets a field it sets.");
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(g.list)), "changed", G_CALLBACK(on_list_selected), NULL);
    g_signal_connect(g.list, "key-press-event", G_CALLBACK(on_list_key), NULL);
    gtk_box_pack_start(GTK_BOX(box), scrolled(g.list), TRUE, TRUE, 0);
    return box;
}

static void build_window(void)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *bar, *tools, *bottom;
    GtkAccelGroup *accel = gtk_accel_group_new();
    int width = atoi(ini_get("width")), height = atoi(ini_get("height")), left = atoi(ini_get("pane_left")), right = atoi(ini_get("pane_right"));

    g.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(g.window), width > 400 ? width : 1280, height > 300 ? height : 800);
    gtk_window_set_icon_name(GTK_WINDOW(g.window), "applications-games");
    gtk_window_add_accel_group(GTK_WINDOW(g.window), accel);
    g_signal_connect(g.window, "delete-event", G_CALLBACK(on_delete), NULL);
    bar = menus(accel);
    tools = toolbar();
    g.active_label = gtk_label_new("");
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);
    {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *what = gtk_label_new(NULL);

        gtk_label_set_markup(GTK_LABEL(what), "<b>Active plugin:</b>");
        gtk_box_pack_start(GTK_BOX(row), tools, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(row), what, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), g.active_label, FALSE, FALSE, 8);
        gtk_box_pack_start(GTK_BOX(vbox), row, FALSE, FALSE, 0);
    }
    g.paned_left = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    g.paned_right = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_pack1(GTK_PANED(g.paned_left), object_tree(), FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(g.paned_left), g.paned_right, TRUE, FALSE);
    gtk_paned_pack1(GTK_PANED(g.paned_right), record_list(), TRUE, FALSE);
    g.editor = form_new();
    gtk_paned_pack2(GTK_PANED(g.paned_right), g.editor, TRUE, FALSE);
    gtk_paned_set_position(GTK_PANED(g.paned_left), left > 80 ? left : 230);
    /* The record list's width; the editor, with its previews, takes the rest. */
    gtk_paned_set_position(GTK_PANED(g.paned_right), right > 200 ? right : 430);
    gtk_container_set_border_width(GTK_CONTAINER(g.paned_left), 4);
    gtk_box_pack_start(GTK_BOX(vbox), g.paned_left, TRUE, TRUE, 0);
    bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    g.status = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(g.status), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(g.status), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(bottom), g.status, TRUE, TRUE, 6);
    gtk_box_pack_start(GTK_BOX(vbox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bottom, FALSE, FALSE, 3);
    gtk_container_add(GTK_CONTAINER(g.window), vbox);
}

/* ---------------------------------------------------------------- opening a folder */

static void loaded_status(void)
{
    int i, loaded = 0;

    for (i = 1; i < kit_files(); i++) { if (kit_file_loaded(i) && i != kit_active()) { loaded++; } }
    gui_status("%s: MAIN.DAT%s and %d mod%s loaded, %d tables.", kit_folder(), kit_cooked() ? " (cooked in memory: the game has not run here)" : "",
               loaded, loaded == 1 ? "" : "s", kit_kinds());
}

void gui_opened(void)
{
    /* The table that was open stays open when it is still there (its index may have moved: found by its tag). */
    char tag[8];
    df_i32 id = g.id;
    int k;

    g_strlcpy(tag, g.kind >= 0 ? kit_kind_tag(g.kind) : "", sizeof(tag));
    g.kind = -1;
    g.id = -1;
    tree_fill();
    form_clear();
    k = tag[0] ? kit_kind_of(tag) : -1;
    if (k >= 0) { gui_select(k, kit_record_index(k, id) >= 0 ? id : kit_record_id(k, 0)); }
    else { gui_reload(); }
    loaded_status();
    if (kit_active() < 0) { gui_status("Browsing %s. Choose or make an active plugin in Data Files to edit.", kit_folder()); }
}

static int open_folder(const char *folder)
{
    char *key;
    const char *active;

    if (!kit_open(folder)) { return 0; }
    ini_set("folder", folder);
    key = active_key();
    active = ini_get(key);
    if (active[0] && !kit_set_active(active)) { kit_set_active(""); }
    g_free(key);
    g.kind = -1;
    g.id = -1;
    tree_fill();
    gui_reload();
    form_clear();
    loaded_status();
    if (kit_active() < 0) { gui_status("Browsing %s. Choose or make an active plugin in Data Files to edit.", kit_folder()); }
    return 1;
}

static void open_folder_dialog(void)
{
    for (;;) {
        GtkWidget *d = gtk_file_chooser_dialog_new("Choose the game folder (it holds ARENA2 and DATA)", g.window ? GTK_WINDOW(g.window) : NULL,
                                                   GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
        char *folder = 0;

        if (ini_get("folder")[0]) { gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(d), ini_get("folder")); }
        if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) { folder = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d)); }
        gtk_widget_destroy(d);
        if (!folder) { return; }
        if (open_folder(folder)) { g_free(folder); return; }
        {
            GtkWidget *m = gtk_message_dialog_new(g.window ? GTK_WINDOW(g.window) : NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK, "%s", kit_error());

            gtk_dialog_run(GTK_DIALOG(m));
            gtk_widget_destroy(m);
        }
        g_free(folder);
    }
}

int main(int argc, char **argv)
{
    gtk_init(&argc, &argv);
    /* gtk_init takes the person's locale; numbers stay in C's, with a point: a decimal comma would split a field's values, which are joined by commas, and dfrec's text reads a point. */
    setlocale(LC_NUMERIC, "C");
    ini_load();
    g.kind = -1;
    g.id = -1;
    build_window();
    /* GTK's Broadway backend, the window in a web browser, has no window manager to place it: the top left corner (docs/fallkit.md, 21). */
    if (g_getenv("BROADWAY_DISPLAY")) { gtk_window_move(GTK_WINDOW(g.window), 0, 0); }
    gtk_widget_show_all(g.window);
    if (argc > 1 ? open_folder(argv[1]) : ini_get("folder")[0] && open_folder(ini_get("folder"))) {
        /* Opened. */
    } else {
        if (argc > 1) { gui_status("%s", kit_error()); }
        open_folder_dialog();
        if (!kit_folder()[0] || kit_kinds() == 0) { return 0; }
    }
    gtk_main();
    kit_close();
    return 0;
}
