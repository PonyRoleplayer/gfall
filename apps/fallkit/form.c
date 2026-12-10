/*
 * FALLKIT's record editor (docs/fallkit.md, 9, 10): a form made from the table's schema, a widget
 * a field by what its numbers mean (kitref.h), a revert button a changed field, the previews a
 * table has (pictures, a creature walking, bars), and the Use info and Details tabs. Pictures in
 * widgets are here too (kpic_*).
 */
#include "gui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/dagger/tables/itemdefs.h"

/* ---------------------------------------------------------------- pictures in widgets */

#define PIC_FRAMES 64
/* The frame time when a record says none (texture.c's animated flats run near ten a second). */
#define PIC_FRAME_MS_DEFAULT 100
/* The checkerboard's square under a picture's clear pixels. */
#define CHECKER 8

typedef struct Pic {
    cairo_surface_t *frame[PIC_FRAMES];
    int frames, at, w, h;
    guint timer;
    char none[96];
} Pic;

static cairo_surface_t *surface_of(const df_u8 *rgba, int w, int h)
{
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    unsigned char *data;
    int stride, x, y;

    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { return s; }
    cairo_surface_flush(s);
    data = cairo_image_surface_get_data(s);
    stride = cairo_image_surface_get_stride(s);
    for (y = 0; y < h; y++) {
        guint32 *row = (guint32 *)(data + y * stride);

        for (x = 0; x < w; x++) {
            const df_u8 *p = rgba + (y * w + x) * 4;
            guint32 a = p[3];

            /* Premultiplied, native-endian ARGB, as cairo keeps it. */
            row[x] = (a << 24) | ((guint32)(p[0] * a / 255) << 16) | ((guint32)(p[1] * a / 255) << 8) | (guint32)(p[2] * a / 255);
        }
    }
    cairo_surface_mark_dirty(s);
    return s;
}

static void kpic_clear(Pic *p)
{
    int i;

    if (p->timer) { g_source_remove(p->timer); p->timer = 0; }
    for (i = 0; i < p->frames; i++) { cairo_surface_destroy(p->frame[i]); p->frame[i] = 0; }
    p->frames = 0;
    p->at = 0;
}

static void kpic_free(gpointer data)
{
    Pic *p = (Pic *)data;

    kpic_clear(p);
    g_free(p);
}

static gboolean kpic_draw(GtkWidget *w, cairo_t *cr, gpointer data)
{
    Pic *p = (Pic *)data;
    int aw = gtk_widget_get_allocated_width(w), ah = gtk_widget_get_allocated_height(w), x, y;

    for (y = 0; y < ah; y += CHECKER) {
        for (x = 0; x < aw; x += CHECKER) {
            double v = ((x / CHECKER + y / CHECKER) & 1) ? 0.80 : 0.92;

            cairo_set_source_rgb(cr, v, v, v);
            cairo_rectangle(cr, x, y, CHECKER, CHECKER);
            cairo_fill(cr);
        }
    }
    if (p->frames) {
        double scale = fmin((double)aw / p->w, (double)ah / p->h);

        /* Whole steps when it is smaller than the room, so pixels stay square; a fit when larger. */
        if (scale >= 1.0) { scale = floor(scale); }
        cairo_translate(cr, (aw - p->w * scale) / 2, (ah - p->h * scale) / 2);
        cairo_scale(cr, scale, scale);
        cairo_set_source_surface(cr, p->frame[p->at], 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
        cairo_paint(cr);
    } else if (p->none[0]) {
        PangoLayout *layout = gtk_widget_create_pango_layout(w, p->none);
        int tw, th;

        pango_layout_get_pixel_size(layout, &tw, &th);
        /* A thumbnail too small for the words shows the checkerboard alone. */
        if (tw <= aw) {
            cairo_set_source_rgb(cr, 0.4, 0.4, 0.4);
            cairo_move_to(cr, (aw - tw) / 2, (ah - th) / 2);
            pango_cairo_show_layout(cr, layout);
        }
        g_object_unref(layout);
    }
    return TRUE;
}

GtkWidget *kpic_new(int w, int h)
{
    GtkWidget *area = gtk_drawing_area_new();
    Pic *p = g_new0(Pic, 1);

    gtk_widget_set_size_request(area, w, h);
    g_object_set_data_full(G_OBJECT(area), "pic", p, kpic_free);
    g_signal_connect(area, "draw", G_CALLBACK(kpic_draw), p);
    return area;
}

void kpic_set(GtkWidget *area, df_u8 *rgba, int w, int h, const char *none)
{
    Pic *p = (Pic *)g_object_get_data(G_OBJECT(area), "pic");

    kpic_clear(p);
    g_strlcpy(p->none, none ? none : "", sizeof(p->none));
    if (rgba && w > 0 && h > 0) {
        p->frame[0] = surface_of(rgba, w, h);
        p->frames = 1; p->w = w; p->h = h;
    }
    g_free(rgba);
    gtk_widget_queue_draw(area);
}

void kpic_set_number(GtkWidget *area, df_i32 number)
{
    const df_u8 *index;
    int w, h;
    df_u8 *rgba;
    char none[64];

    if (number <= 0) { kpic_set(area, 0, 0, 0, "No picture"); return; }
    if (kit_picture_pending(number, &index, &w, &h)) { kpic_set(area, kitpic_rgba(index, w, h), w, h, ""); return; }
    rgba = kitpic_texture_rgba((int)(number / IMAGE_ARCHIVE_STRIDE), (int)(number % IMAGE_ARCHIVE_STRIDE), 0, &w, &h);
    g_snprintf(none, sizeof(none), "%d/%d: none", (int)(number / IMAGE_ARCHIVE_STRIDE), (int)(number % IMAGE_ARCHIVE_STRIDE));
    kpic_set(area, rgba, w, h, none);
}

static gboolean kpic_tick(gpointer data)
{
    GtkWidget *area = (GtkWidget *)data;
    Pic *p = (Pic *)g_object_get_data(G_OBJECT(area), "pic");

    if (!p || p->frames < 2) { return FALSE; }
    p->at = (p->at + 1) % p->frames;
    gtk_widget_queue_draw(area);
    return TRUE;
}

void kpic_set_record(GtkWidget *area, int archive, int record)
{
    Pic *p = (Pic *)g_object_get_data(G_OBJECT(area), "pic");
    int frames = kitpic_frames(archive, record), i, ms;

    kpic_clear(p);
    g_snprintf(p->none, sizeof(p->none), archive > 0 ? "%d/%d: none" : "No picture", archive, record);
    if (frames < 1) { gtk_widget_queue_draw(area); return; }
    if (frames > PIC_FRAMES) { frames = PIC_FRAMES; }
    for (i = 0; i < frames; i++) {
        int w, h;
        df_u8 *rgba = kitpic_texture_rgba(archive, record, i, &w, &h);

        if (!rgba) { break; }
        p->frame[p->frames++] = surface_of(rgba, w, h);
        if (w > p->w) { p->w = w; }
        if (h > p->h) { p->h = h; }
        g_free(rgba);
    }
    ms = kitpic_frame_ms(archive, record);
    if (p->frames > 1) { p->timer = g_timeout_add(ms > 0 ? (guint)ms : PIC_FRAME_MS_DEFAULT, kpic_tick, area); }
    gtk_widget_queue_draw(area);
}

static void free_pixels(guchar *pixels, gpointer data) { g_free(pixels); }

GdkPixbuf *kpic_pixbuf(const df_u8 *rgba, int w, int h, int most)
{
    GdkPixbuf *full, *out;
    double scale;

    if (!rgba || w < 1 || h < 1) { return NULL; }
    full = gdk_pixbuf_new_from_data(g_memdup2(rgba, (guint)(w * h * 4)), GDK_COLORSPACE_RGB, TRUE, 8, w, h, w * 4, free_pixels, NULL);
    scale = fmin((double)most / w, (double)most / h);
    if (scale >= 1.0) { scale = floor(scale); }
    out = gdk_pixbuf_scale_simple(full, (int)fmax(1, w * scale), (int)fmax(1, h * scale), scale >= 1.0 ? GDK_INTERP_NEAREST : GDK_INTERP_BILINEAR);
    g_object_unref(full);
    return out;
}

/* ---------------------------------------------------------------- the editor's parts */

static GtkWidget *g_header, *g_preview, *g_grid, *g_extras, *g_uses, *g_details, *g_notebook;
static GtkListStore *g_uses_store, *g_details_store;
static int g_k = -1;
static df_i32 g_id = -1;

/* One field's widgets: what an edit there changes and what follows it. */
typedef struct FieldW {
    int k, f, elem;
    df_i32 id;
    GtkWidget *label, *revert, *hint, *thumb, *archive, *record;
    /* An array's element: the array's own row, whose label, revert and hint follow an edit here. */
    struct FieldW *parent;
} FieldW;

static void form_build(void);
static void side_build(void);

static gboolean rebuild_idle(gpointer data) { if (g_k >= 0) { form_show(g_k, g_id); } return FALSE; }

static void clear_box(GtkWidget *box)
{
    GList *children = gtk_container_get_children(GTK_CONTAINER(box)), *c;

    for (c = children; c; c = c->next) { gtk_widget_destroy(GTK_WIDGET(c->data)); }
    g_list_free(children);
}

static void hint_of(FieldW *fw)
{
    char text[KIT_TEXT], by[KIT_FILE_NAME], markup[KIT_TEXT + 128];
    KitSays says;
    df_i32 v;

    if (!fw->hint) { return; }
    kitref_field(kit_kind_tag(fw->k), kit_field_name(fw->k, fw->f), &says);
    text[0] = 0;
    if (says.says == KIT_SAYS_QUARTER_KG && kit_get_int(fw->k, fw->id, fw->f, 0, &v)) { g_snprintf(text, sizeof(text), "%.2f kg", v / 4.0); }
    if (says.says == KIT_SAYS_RECORD && kit_get_int(fw->k, fw->id, fw->f, fw->elem, &v)) {
        int tk = kit_kind_of(says.tag);

        if (tk >= 0 && kit_record_index(tk, v) >= 0) { kit_record_label(tk, v, text, sizeof(text)); }
        else { g_snprintf(text, sizeof(text), "(missing)"); }
    }
    if (kit_overridden(fw->k, fw->id, fw->f, by, sizeof(by))) {
        char *esc = g_markup_escape_text(text, -1);

        g_snprintf(markup, sizeof(markup), "%s <span foreground=\"#b42318\">%s, later in the load order, wins</span>", esc, by);
        g_free(esc);
        gtk_label_set_markup(GTK_LABEL(fw->hint), markup);
        gtk_widget_set_visible(fw->hint, TRUE);
        return;
    }
    gtk_label_set_text(GTK_LABEL(fw->hint), text);
    /* A hint takes a line of its own under the field, and only when it says something. */
    gtk_widget_set_visible(fw->hint, text[0] != 0);
}

static void label_of(FieldW *fw)
{
    char markup[128];
    int changed = kit_field_changed(fw->k, fw->id, fw->f);

    if (!fw->label) { return; }
    g_snprintf(markup, sizeof(markup), changed ? "<b>%s</b>" : "%s", kit_field_name(fw->k, fw->f));
    gtk_label_set_markup(GTK_LABEL(fw->label), markup);
    if (fw->revert) { gtk_widget_set_visible(fw->revert, changed && kit_record_state(fw->k, fw->id) != KIT_REC_NEW); }
}

/* After an edit: this field's label, revert and hint, the previews and header, the list's row. */
static void after_edit(FieldW *fw, int ok)
{
    if (!ok) {
        gui_status("Not taken: %s", kit_refusal());
        g_idle_add(rebuild_idle, NULL);
        return;
    }
    label_of(fw->parent ? fw->parent : fw);
    hint_of(fw->parent ? fw->parent : fw);
    if (fw->thumb) {
        df_i32 v;

        kit_get_int(fw->k, fw->id, fw->f, 0, &v);
        kpic_set_number(fw->thumb, v);
    }
    side_build();
    gui_edited();
    gui_status("%s %ld: %s set.", kit_kind_table(fw->k), (long)fw->id, kit_field_name(fw->k, fw->f));
}

static void on_entry_commit(GtkWidget *w, FieldW *fw)
{
    char now[KIT_TEXT];
    const char *text = gtk_entry_get_text(GTK_ENTRY(w));

    if (g.filling) { return; }
    kit_get_text(fw->k, fw->id, fw->f, now, sizeof(now));
    if (!strcmp(now, text)) { return; }
    after_edit(fw, kit_set_text(fw->k, fw->id, fw->f, text));
}

static gboolean on_entry_out(GtkWidget *w, GdkEvent *e, FieldW *fw) { on_entry_commit(w, fw); return FALSE; }

static void on_spin(GtkSpinButton *spin, FieldW *fw)
{
    char text[64], now[64];
    int type, size, count;

    if (g.filling) { return; }
    kit_field(fw->k, fw->f, &type, &size, &count);
    if (type == 'f') { g_snprintf(text, sizeof(text), "%g", gtk_spin_button_get_value(spin)); }
    else { g_snprintf(text, sizeof(text), "%.0f", gtk_spin_button_get_value(spin)); }
    kit_get(fw->k, fw->id, fw->f, fw->elem, now, sizeof(now));
    if (!strcmp(now, text)) { return; }
    after_edit(fw, kit_set(fw->k, fw->id, fw->f, fw->elem, text));
}

static void on_combo(GtkComboBox *combo, FieldW *fw)
{
    const char *id = gtk_combo_box_get_active_id(combo);

    if (g.filling || !id) { return; }
    after_edit(fw, kit_set(fw->k, fw->id, fw->f, fw->elem, id));
}

static void on_picture_parts(GtkSpinButton *spin, FieldW *fw)
{
    df_i32 number;

    if (g.filling) { return; }
    number = (df_i32)gtk_spin_button_get_value(GTK_SPIN_BUTTON(fw->archive)) * IMAGE_ARCHIVE_STRIDE + (df_i32)gtk_spin_button_get_value(GTK_SPIN_BUTTON(fw->record));
    after_edit(fw, kit_set_int(fw->k, fw->id, fw->f, 0, number));
}

static void on_pick(GtkWidget *w, FieldW *fw) { wins_pictures(fw->k, fw->id, fw->f); }

static void on_revert(GtkWidget *w, FieldW *fw)
{
    kit_revert_field(fw->k, fw->id, fw->f);
    gui_edited();
    g_idle_add(rebuild_idle, NULL);
}

static void on_go(GtkWidget *w, FieldW *fw)
{
    KitSays says;
    df_i32 v;
    int tk;

    kitref_field(kit_kind_tag(fw->k), kit_field_name(fw->k, fw->f), &says);
    if (!says.tag || (tk = kit_kind_of(says.tag)) < 0 || !kit_get_int(fw->k, fw->id, fw->f, fw->elem, &v)) { return; }
    if (kit_record_index(tk, v) >= 0) { gui_select(tk, v); }
}

static FieldW *field_w(int k, df_i32 id, int f, int elem, GtkWidget *owner)
{
    FieldW *fw = g_new0(FieldW, 1);

    fw->k = k; fw->id = id; fw->f = f; fw->elem = elem;
    g_object_set_data_full(G_OBJECT(owner), "field", fw, g_free);
    return fw;
}

static GtkWidget *spin_for(int type, int size)
{
    double least, most;
    GtkWidget *spin;

    if (type == 'f') { least = -1e9; most = 1e9; }
    else if (type == 'u') { least = 0; most = size == 1 ? 255 : size == 2 ? 65535 : 4294967295.0; }
    else { least = size == 1 ? -128 : size == 2 ? -32768 : -2147483648.0; most = size == 1 ? 127 : size == 2 ? 32767 : 2147483647.0; }
    spin = gtk_spin_button_new_with_range(least, most, type == 'f' ? 0.1 : 1);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(spin), type == 'f' ? 3 : 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin), TRUE);
    gtk_entry_set_width_chars(GTK_ENTRY(spin), 9);
    return spin;
}

static GtkWidget *names_combo(int set, df_i32 value)
{
    GtkWidget *combo = gtk_combo_box_text_new();
    char id[32], text[96];
    int i, found = 0;

    for (i = 0; i < kitref_names(set); i++) {
        g_snprintf(id, sizeof(id), "%d", kitref_name_value(set, i));
        g_snprintf(text, sizeof(text), "%s (%d)", kitref_name_at(set, i), kitref_name_value(set, i));
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), id, text);
        if (kitref_name_value(set, i) == value) { found = 1; }
    }
    g_snprintf(id, sizeof(id), "%ld", (long)value);
    if (!found) { g_snprintf(text, sizeof(text), "%ld (no name)", (long)value); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), id, text); }
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), id);
    return combo;
}

static GtkWidget *records_combo(int tk, df_i32 value)
{
    GtkWidget *combo = gtk_combo_box_text_new();
    char id[32], label[KIT_TEXT], text[KIT_TEXT + 32];
    int i, found = 0;

    for (i = 0; i < kit_records(tk); i++) {
        df_i32 rid = kit_record_id(tk, i);

        kit_record_label(tk, rid, label, sizeof(label));
        g_snprintf(id, sizeof(id), "%ld", (long)rid);
        g_snprintf(text, sizeof(text), "%ld: %s", (long)rid, label);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), id, text);
        if (rid == value) { found = 1; }
    }
    g_snprintf(id, sizeof(id), "%ld", (long)value);
    if (!found) { g_snprintf(text, sizeof(text), "%ld: (missing)", (long)value); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), id, text); }
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), id);
    gtk_widget_set_size_request(combo, 260, -1);
    return combo;
}

/* The widget that edits field f, and its FieldW (label, revert and hint filled by the caller). */
static GtkWidget *field_editor(int k, df_i32 id, int f, FieldW **out)
{
    int type, size, count, e;
    KitSays says;
    char text[KIT_TEXT];
    df_i32 v;
    GtkWidget *w;
    FieldW *fw;

    kit_field(k, f, &type, &size, &count);
    kitref_field(kit_kind_tag(k), kit_field_name(k, f), &says);
    if (type == 's') {
        w = gtk_entry_new();
        gtk_entry_set_max_length(GTK_ENTRY(w), size - 1);
        gtk_entry_set_width_chars(GTK_ENTRY(w), size < 40 ? size : 40);
        kit_get_text(k, id, f, text, sizeof(text));
        gtk_entry_set_text(GTK_ENTRY(w), text);
        fw = field_w(k, id, f, 0, w);
        g_signal_connect(w, "activate", G_CALLBACK(on_entry_commit), fw);
        g_signal_connect(w, "focus-out-event", G_CALLBACK(on_entry_out), fw);
        *out = fw;
        return w;
    }
    if (count > 1) {
        /* An array: a wrapped grid of small number boxes, the index in each tooltip. */
        GtkWidget *grid = gtk_grid_new();
        int per_row = count > 16 ? 8 : count;

        gtk_grid_set_column_spacing(GTK_GRID(grid), 2);
        gtk_grid_set_row_spacing(GTK_GRID(grid), 2);
        *out = field_w(k, id, f, 0, grid);
        for (e = 0; e < count; e++) {
            GtkWidget *spin = spin_for(type, size);
            FieldW *ew = field_w(k, id, f, e, spin);
            char tip[KIT_TEXT + 32];

            gtk_entry_set_width_chars(GTK_ENTRY(spin), 6);
            kit_get(k, id, f, e, text, sizeof(text));
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), g_ascii_strtod(text, NULL));
            g_snprintf(tip, sizeof(tip), "%s[%d]", kit_field_name(k, f), e);
            if (says.says == KIT_SAYS_RECORD && kit_kind_of(says.tag) >= 0) {
                char label[KIT_TEXT];

                kit_get_int(k, id, f, e, &v);
                kit_record_label(kit_kind_of(says.tag), v, label, sizeof(label));
                g_snprintf(tip, sizeof(tip), "%s[%d]: %s", kit_field_name(k, f), e, label[0] ? label : "(none)");
            }
            gtk_widget_set_tooltip_text(spin, tip);
            g_signal_connect(spin, "value-changed", G_CALLBACK(on_spin), ew);
            gtk_grid_attach(GTK_GRID(grid), spin, e % per_row, e / per_row, 1, 1);
            ew->parent = *out;
        }
        return grid;
    }
    kit_get_int(k, id, f, 0, &v);
    if (says.says == KIT_SAYS_NAMES) {
        w = names_combo(says.names, v);
        fw = field_w(k, id, f, 0, w);
        g_signal_connect(w, "changed", G_CALLBACK(on_combo), fw);
        *out = fw;
        return w;
    }
    if (says.says == KIT_SAYS_RECORD && kit_kind_of(says.tag) >= 0) {
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4), *combo = records_combo(kit_kind_of(says.tag), v), *go;

        fw = field_w(k, id, f, 0, box);
        g_signal_connect(combo, "changed", G_CALLBACK(on_combo), fw);
        go = gtk_button_new_from_icon_name("go-jump", GTK_ICON_SIZE_BUTTON);
        gtk_widget_set_tooltip_text(go, "Go to that record");
        g_signal_connect(go, "clicked", G_CALLBACK(on_go), fw);
        gtk_box_pack_start(GTK_BOX(box), combo, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), go, FALSE, FALSE, 0);
        *out = fw;
        return box;
    }
    if (says.says == KIT_SAYS_PICTURE) {
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4), *pick;

        fw = field_w(k, id, f, 0, box);
        fw->archive = gtk_spin_button_new_with_range(0, KITPIC_SIDE * 2 - 1, 1);
        fw->record = gtk_spin_button_new_with_range(0, IMAGE_ARCHIVE_STRIDE - 1, 1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(fw->archive), v / IMAGE_ARCHIVE_STRIDE);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(fw->record), v % IMAGE_ARCHIVE_STRIDE);
        gtk_widget_set_tooltip_text(fw->archive, "TEXTURE archive");
        gtk_widget_set_tooltip_text(fw->record, "Record in the archive");
        g_signal_connect(fw->archive, "value-changed", G_CALLBACK(on_picture_parts), fw);
        g_signal_connect(fw->record, "value-changed", G_CALLBACK(on_picture_parts), fw);
        fw->thumb = kpic_new(40, 40);
        kpic_set_number(fw->thumb, v);
        pick = gtk_button_new_with_label("Pick...");
        gtk_widget_set_tooltip_text(pick, "Choose the picture in the picture browser, or bring in your own");
        g_signal_connect(pick, "clicked", G_CALLBACK(on_pick), fw);
        gtk_box_pack_start(GTK_BOX(box), fw->archive, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), gtk_label_new("/"), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), fw->record, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), fw->thumb, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), pick, FALSE, FALSE, 0);
        *out = fw;
        return box;
    }
    w = spin_for(type, size);
    kit_get(k, id, f, 0, text, sizeof(text));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(w), g_ascii_strtod(text, NULL));
    fw = field_w(k, id, f, 0, w);
    g_signal_connect(w, "value-changed", G_CALLBACK(on_spin), fw);
    *out = fw;
    return w;
}

static void form_build(void)
{
    int f;

    clear_box(g_grid);
    for (f = 1; f < kit_fields(g_k); f++) {
        FieldW *fw = 0;
        GtkWidget *editor = field_editor(g_k, g_id, f, &fw), *label = gtk_label_new(""), *revert, *hint = gtk_label_new("");
        int type, size, count;
        char tip[96], times[24];

        kit_field(g_k, f, &type, &size, &count);
        times[0] = 0;
        if (count > 1) { g_snprintf(times, sizeof(times), " x %d", count); }
        g_snprintf(tip, sizeof(tip), "%s: %s, %d byte%s%s", kit_field_name(g_k, f), type == 's' ? "text" : type == 'f' ? "float" : type == 'u' ? "unsigned" : "signed",
                   size, size == 1 ? "" : "s", times);
        gtk_widget_set_tooltip_text(label, tip);
        gtk_label_set_xalign(GTK_LABEL(label), 1.0f);
        gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
        /* The hint is a line under the editor (row 2f + 1), wrapped, so the form stays as narrow as its widest editor. */
        gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(hint), 48);
        gtk_widget_set_no_show_all(hint, TRUE);
        gtk_widget_set_halign(editor, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(hint), "dim-label");
        revert = gtk_button_new_from_icon_name("edit-undo", GTK_ICON_SIZE_MENU);
        gtk_button_set_relief(GTK_BUTTON(revert), GTK_RELIEF_NONE);
        gtk_widget_set_tooltip_text(revert, "Put back the value below the active plugin");
        gtk_widget_set_no_show_all(revert, TRUE);
        fw->label = label; fw->revert = revert; fw->hint = hint;
        g_signal_connect(revert, "clicked", G_CALLBACK(on_revert), fw);
        gtk_grid_attach(GTK_GRID(g_grid), label, 0, 2 * f, 1, 1);
        gtk_grid_attach(GTK_GRID(g_grid), editor, 1, 2 * f, 1, 1);
        gtk_grid_attach(GTK_GRID(g_grid), revert, 2, 2 * f, 1, 1);
        gtk_grid_attach(GTK_GRID(g_grid), hint, 1, 2 * f + 1, 2, 1);
        label_of(fw);
        hint_of(fw);
    }
    gtk_widget_show_all(g_grid);
}

/* ---------------------------------------------------------------- previews and the boxes under the form */

static void captioned(GtkWidget *box, GtkWidget *pic, const char *caption)
{
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2), *l = gtk_label_new(caption);

    gtk_style_context_add_class(gtk_widget_get_style_context(l), "dim-label");
    gtk_box_pack_start(GTK_BOX(v), pic, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), l, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), v, FALSE, FALSE, 0);
}

static df_i32 get_named(int k, df_i32 id, const char *field)
{
    df_i32 v = 0;

    kit_get_int(k, id, kit_field_of(k, field), 0, &v);
    return v;
}

/* Bars: one value a bar with its label, the one at `mark` drawn darker. */
typedef struct Bars { int n, mark; double value[64]; char label[64][24]; } Bars;

static gboolean bars_draw(GtkWidget *w, cairo_t *cr, gpointer data)
{
    Bars *b = (Bars *)data;
    int aw = gtk_widget_get_allocated_width(w), ah = gtk_widget_get_allocated_height(w), i;
    double most = 0, bw;

    for (i = 0; i < b->n; i++) { if (b->value[i] > most) { most = b->value[i]; } }
    if (b->n < 1 || most <= 0) { return TRUE; }
    bw = (double)aw / b->n;
    for (i = 0; i < b->n; i++) {
        double h = (ah - 30) * b->value[i] / most;
        char num[32];

        if (i == b->mark) { cairo_set_source_rgb(cr, 0.10, 0.36, 0.68); } else { cairo_set_source_rgb(cr, 0.55, 0.68, 0.84); }
        cairo_rectangle(cr, i * bw + 2, ah - 16 - h, bw - 4, h);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 0.2, 0.2, 0.2);
        cairo_set_font_size(cr, 9);
        g_snprintf(num, sizeof(num), "%g", b->value[i]);
        cairo_move_to(cr, i * bw + 3, ah - 19 - h);
        cairo_show_text(cr, num);
        cairo_move_to(cr, i * bw + 3, ah - 4);
        cairo_show_text(cr, b->label[i]);
    }
    return TRUE;
}

static GtkWidget *bars_new(Bars *b, int height)
{
    GtkWidget *area = gtk_drawing_area_new();
    Bars *copy = g_memdup2(b, sizeof(*b));

    gtk_widget_set_size_request(area, MAX(240, b->n * 34), height);
    g_object_set_data_full(G_OBJECT(area), "bars", copy, g_free);
    g_signal_connect(area, "draw", G_CALLBACK(bars_draw), copy);
    return area;
}

/* A creature's preview: the pose and the view chosen by buttons, the record animated. */
typedef struct Beast { GtkWidget *pic; int archive, corpse, corpse_record, idle, pose, view; } Beast;
enum { POSE_WALK = 0, POSE_ATTACK, POSE_HURT, POSE_STAND, POSE_CORPSE, POSES };
/* Each pose is five records, one a view (front, front-side, side, back-side, back), in this order in the archive (apps/datfall/beast.c, docs/entities.md). */
#define BEAST_VIEWS 5
static const char *const g_pose_name[POSES] = { "Walk", "Attack", "Hurt", "Stand", "Corpse" };
static const char *const g_view_name[BEAST_VIEWS] = { "Front", "Front side", "Side", "Back side", "Back" };

static void beast_show(Beast *b)
{
    if (b->pose == POSE_CORPSE) { kpic_set_record(b->pic, b->corpse, b->corpse_record); return; }
    kpic_set_record(b->pic, b->archive, b->pose * BEAST_VIEWS + b->view);
}

static void on_pose(GtkToggleButton *t, Beast *b)
{
    if (!gtk_toggle_button_get_active(t)) { return; }
    b->pose = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(t), "pose"));
    beast_show(b);
}

static void on_view(GtkToggleButton *t, Beast *b)
{
    if (!gtk_toggle_button_get_active(t)) { return; }
    b->view = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(t), "view"));
    beast_show(b);
}

static void beast_preview(int k, df_i32 id)
{
    Beast *b = g_new0(Beast, 1);
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4), *poses = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2), *views = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    GSList *group = NULL;
    int i;

    b->archive = get_named(k, id, "male");
    b->corpse = get_named(k, id, "corpse_archive");
    b->corpse_record = get_named(k, id, "corpse_record");
    b->idle = get_named(k, id, "has_idle");
    b->pic = kpic_new(220, 180);
    g_object_set_data_full(G_OBJECT(v), "beast", b, g_free);
    for (i = 0; i < POSES; i++) {
        GtkWidget *r;

        if (i == POSE_STAND && !b->idle) { continue; }
        if (i == POSE_CORPSE && b->corpse <= 0) { continue; }
        r = gtk_radio_button_new_with_label(group, g_pose_name[i]);
        group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(r));
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(r), FALSE);
        g_object_set_data(G_OBJECT(r), "pose", GINT_TO_POINTER(i));
        g_signal_connect(r, "toggled", G_CALLBACK(on_pose), b);
        gtk_box_pack_start(GTK_BOX(poses), r, FALSE, FALSE, 0);
    }
    group = NULL;
    for (i = 0; i < BEAST_VIEWS; i++) {
        GtkWidget *r = gtk_radio_button_new_with_label(group, g_view_name[i]);

        group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(r));
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(r), FALSE);
        g_object_set_data(G_OBJECT(r), "view", GINT_TO_POINTER(i));
        g_signal_connect(r, "toggled", G_CALLBACK(on_view), b);
        gtk_box_pack_start(GTK_BOX(views), r, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(v), b->pic, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), poses, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), views, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_preview), v, FALSE, FALSE, 0);
    beast_show(b);
}

static void on_go_record(GtkWidget *w, gpointer data)
{
    int k = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "kind"));
    df_i32 id = (df_i32)GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "id"));

    gui_select(k, id);
}

static GtkWidget *go_button(const char *label, int k, df_i32 id)
{
    GtkWidget *b = gtk_button_new_with_label(label);

    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_widget_set_halign(b, GTK_ALIGN_START);
    g_object_set_data(G_OBJECT(b), "kind", GINT_TO_POINTER(k));
    g_object_set_data(G_OBJECT(b), "id", GINT_TO_POINTER((int)id));
    g_signal_connect(b, "clicked", G_CALLBACK(on_go_record), NULL);
    return b;
}

static void on_list_in_group(GtkWidget *w, gpointer data) { wins_list_in_group(g_id); }

static GtkWidget *frame_of(const char *title, GtkWidget *child)
{
    GtkWidget *f = gtk_frame_new(title);

    gtk_container_set_border_width(GTK_CONTAINER(child), 6);
    gtk_container_add(GTK_CONTAINER(f), child);
    return f;
}

/* A weapon in each metal: the game's sums (apps/datfall/made.h): quarter-kilograms times the metal's weight over 4, half to even; value times 3 times the metal's; condition times the metal's over 4. */
#define METAL_DIVISOR 4
#define WEAPON_VALUE_MUL 3
static GtkWidget *made_table(df_i32 t)
{
    int tk = kit_kind_of("TMPL"), mk = kit_kind_of("METL"), i;
    GtkWidget *grid = gtk_grid_new();
    df_i32 tw = get_named(tk, t, "weight"), tv = get_named(tk, t, "value"), tc = get_named(tk, t, "condition");
    const char *heads[4] = { "Metal", "Weight", "Value", "Condition" };

    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    for (i = 0; i < 4; i++) {
        GtkWidget *l = gtk_label_new(NULL);
        char *m = g_strdup_printf("<b>%s</b>", heads[i]);

        gtk_label_set_markup(GTK_LABEL(l), m);
        gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
        g_free(m);
        gtk_grid_attach(GTK_GRID(grid), l, i, 0, 1, 1);
    }
    for (i = 0; mk >= 0 && i < kit_records(mk); i++) {
        df_i32 m = kit_record_id(mk, i), n = tw * get_named(mk, m, "weight"), q = n / METAL_DIVISOR, r = n % METAL_DIVISOR;
        char name[64], text[64];
        GtkWidget *l;

        if (r > 2 || (r == 2 && (q & 1))) { q++; }
        kit_get_text(mk, m, kit_field_of(mk, "name"), name, sizeof(name));
        l = gtk_label_new(name); gtk_label_set_xalign(GTK_LABEL(l), 0.0f); gtk_grid_attach(GTK_GRID(grid), l, 0, i + 1, 1, 1);
        g_snprintf(text, sizeof(text), "%.2f kg", q / 4.0);
        l = gtk_label_new(text); gtk_label_set_xalign(GTK_LABEL(l), 0.0f); gtk_grid_attach(GTK_GRID(grid), l, 1, i + 1, 1, 1);
        g_snprintf(text, sizeof(text), "%ld", (long)(tv * WEAPON_VALUE_MUL * get_named(mk, m, "value")));
        l = gtk_label_new(text); gtk_label_set_xalign(GTK_LABEL(l), 0.0f); gtk_grid_attach(GTK_GRID(grid), l, 2, i + 1, 1, 1);
        g_snprintf(text, sizeof(text), "%ld", (long)(tc * get_named(mk, m, "condition") / METAL_DIVISOR));
        l = gtk_label_new(text); gtk_label_set_xalign(GTK_LABEL(l), 0.0f); gtk_grid_attach(GTK_GRID(grid), l, 3, i + 1, 1, 1);
    }
    return grid;
}

static void template_side(int k, df_i32 id)
{
    df_i32 dropped = get_named(k, id, "dropped_image"), inventory = get_named(k, id, "inventory_image");
    GtkWidget *pd = kpic_new(120, 100), *pi = kpic_new(120, 100), *groups = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2), *add;
    KitUse uses[32];
    int n = kit_uses(k, id, uses, 32), i, weapon = 0;

    kpic_set_number(pd, dropped);
    kpic_set_number(pi, inventory ? inventory : dropped);
    captioned(g_preview, pd, "Dropped");
    captioned(g_preview, pi, inventory ? "Inventory" : "Inventory (the dropped one)");
    for (i = 0; i < n; i++) {
        char label[KIT_TEXT];

        kit_record_label(uses[i].kind, uses[i].id, label, sizeof(label));
        gtk_box_pack_start(GTK_BOX(groups), go_button(label, uses[i].kind, uses[i].id), FALSE, FALSE, 0);
        if (!strcmp(kit_kind_tag(uses[i].kind), "IGRP") && uses[i].id / ITEM_GROUP_STRIDE == ITEM_GROUP_WEAPON) { weapon = 1; }
    }
    if (!n) { gtk_box_pack_start(GTK_BOX(groups), gtk_label_new("In no item group: nothing makes one."), FALSE, FALSE, 0); }
    add = gtk_button_new_with_label("List in group...");
    gtk_widget_set_halign(add, GTK_ALIGN_START);
    gtk_widget_set_tooltip_text(add, "Add this template at the next free place of an item group, so shops and loot can roll it");
    gtk_widget_set_sensitive(add, kit_active() >= 0);
    g_signal_connect(add, "clicked", G_CALLBACK(on_list_in_group), NULL);
    gtk_box_pack_start(GTK_BOX(groups), add, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(g_extras), frame_of("Item groups", groups), FALSE, FALSE, 4);
    if (weapon) { gtk_box_pack_start(GTK_BOX(g_extras), frame_of("Made in each metal", made_table(id)), FALSE, FALSE, 4); }
}

static void group_side(int k, df_i32 id)
{
    int tk = kit_kind_of("TMPL"), ws = kit_kind_of("WPNS"), group = (int)(id / ITEM_GROUP_STRIDE);
    df_i32 t = get_named(k, id, "template");
    GtkWidget *pic = kpic_new(120, 100), *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    char text[160], label[KIT_TEXT];

    if (tk >= 0 && kit_record_index(tk, t) >= 0) {
        df_i32 inv = get_named(tk, t, "inventory_image");

        kpic_set_number(pic, inv ? inv : get_named(tk, t, "dropped_image"));
        kit_record_label(tk, t, label, sizeof(label));
        captioned(g_preview, pic, label);
        gtk_box_pack_start(GTK_BOX(box), go_button("Go to its template", tk, t), FALSE, FALSE, 0);
    }
    g_snprintf(text, sizeof(text), "Group %d, %s: place %d. Its next free place is %d.", group, kitref_name_of(KIT_NAMES_GROUP, group),
               (int)(id % ITEM_GROUP_STRIDE), kit_group_next(group));
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(text), FALSE, FALSE, 0);
    if (group == ITEM_GROUP_WEAPON && ws >= 0 && kit_record_index(ws, id % ITEM_GROUP_STRIDE) >= 0) {
        gtk_box_pack_start(GTK_BOX(box), go_button("Go to its weapon stats", ws, id % ITEM_GROUP_STRIDE), FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(g_extras), frame_of("Place", box), FALSE, FALSE, 4);
}

static void weaponstat_side(int k, df_i32 id)
{
    int ig = kit_kind_of("IGRP"), tk = kit_kind_of("TMPL");
    df_i32 t;

    if (ig >= 0 && tk >= 0 && kit_record_index(ig, ITEM_GROUP_ID(ITEM_GROUP_WEAPON, id)) >= 0) {
        GtkWidget *pic = kpic_new(120, 100);
        char label[KIT_TEXT];

        t = get_named(ig, ITEM_GROUP_ID(ITEM_GROUP_WEAPON, id), "template");
        kpic_set_number(pic, get_named(tk, t, "inventory_image") ? get_named(tk, t, "inventory_image") : get_named(tk, t, "dropped_image"));
        kit_record_label(tk, t, label, sizeof(label));
        captioned(g_preview, pic, label);
    }
    {
        Bars b;

        memset(&b, 0, sizeof(b));
        b.n = 2; b.mark = 1;
        b.value[0] = get_named(k, id, "damage_min"); g_strlcpy(b.label[0], "least", sizeof(b.label[0]));
        b.value[1] = get_named(k, id, "damage_max"); g_strlcpy(b.label[1], "most", sizeof(b.label[1]));
        gtk_box_pack_start(GTK_BOX(g_extras), frame_of("Damage", bars_new(&b, 90)), FALSE, FALSE, 4);
    }
}

static void metal_side(int k, df_i32 id)
{
    Bars b;
    int i;

    memset(&b, 0, sizeof(b));
    b.mark = -1;
    for (i = 0; i < kit_records(k) && b.n < 64; i++) {
        df_i32 m = kit_record_id(k, i);

        if (m == id) { b.mark = b.n; }
        b.value[b.n] = get_named(k, m, "share");
        kit_get_text(k, m, kit_field_of(k, "name"), b.label[b.n], sizeof(b.label[b.n]));
        b.n++;
    }
    gtk_box_pack_start(GTK_BOX(g_extras), frame_of("Each metal's share of the material roll", bars_new(&b, 140)), FALSE, FALSE, 4);
}

static void loot_side(int k, df_i32 id)
{
    Bars b;
    int f = kit_field_of(k, "chance"), type, size, count, e;

    memset(&b, 0, sizeof(b));
    b.mark = -1;
    kit_field(k, f, &type, &size, &count);
    for (e = 0; e < count && e < 64; e++) {
        df_i32 v;

        kit_get_int(k, id, f, e, &v);
        b.value[b.n] = v;
        g_snprintf(b.label[b.n], sizeof(b.label[b.n]), "%d", e);
        b.n++;
    }
    gtk_box_pack_start(GTK_BOX(g_extras), frame_of("Chances, column by column", bars_new(&b, 140)), FALSE, FALSE, 4);
}

static void side_build(void)
{
    const char *tag;
    char label[KIT_TEXT], markup[KIT_TEXT * 2], from[KIT_FILE_NAME];
    const KitTable *t;
    int state;
    char *esc;

    clear_box(g_preview);
    clear_box(g_extras);
    if (g_k < 0 || g_id < 0) { return; }
    tag = kit_kind_tag(g_k);
    t = kitref_table(tag);
    kit_record_label(g_k, g_id, label, sizeof(label));
    kit_record_from(g_k, g_id, from, sizeof(from));
    state = kit_record_state(g_k, g_id);
    esc = g_markup_escape_text(label, -1);
    g_snprintf(markup, sizeof(markup), "<big><b>%s %ld</b>  %s</big>\n<span foreground=\"#666666\">%s%s%s</span>", t ? t->title : kit_kind_table(g_k), (long)g_id, esc,
               state == KIT_REC_NEW ? "New in " : state == KIT_REC_CHANGED ? "Changed by " : "From ", from,
               t && !t->grows && state == KIT_REC_NEW ? "  (the game reads only its own rows of this table: a new row is kept, not used)" : "");
    g_free(esc);
    gtk_label_set_markup(GTK_LABEL(g_header), markup);
    if (!strcmp(tag, "TMPL")) { template_side(g_k, g_id); }
    else if (!strcmp(tag, "IGRP")) { group_side(g_k, g_id); }
    else if (!strcmp(tag, "WPNS")) { weaponstat_side(g_k, g_id); }
    else if (!strcmp(tag, "ENEM")) { beast_preview(g_k, g_id); }
    else if (!strcmp(tag, "METL")) { metal_side(g_k, g_id); }
    else if (!strcmp(tag, "LTBL")) { loot_side(g_k, g_id); }
    gtk_widget_set_visible(g_preview, gtk_container_get_children(GTK_CONTAINER(g_preview)) != NULL);
    gtk_widget_show_all(g_preview);
    gtk_widget_show_all(g_extras);
}

/* ---------------------------------------------------------------- use info and details */

enum { USE_TABLE = 0, USE_ID, USE_NAME, USE_FIELD, USE_KIND, USE_COLUMNS };
enum { DET_FIELD = 0, DET_FILE, DET_VALUE, DET_WEIGHT, DET_COLOUR, DET_COLUMNS };

static void uses_fill(void)
{
    KitUse uses[256];
    int n = g_k >= 0 ? kit_uses(g_k, g_id, uses, 256) : 0, i;

    gtk_list_store_clear(g_uses_store);
    for (i = 0; i < n; i++) {
        GtkTreeIter iter;
        char label[KIT_TEXT];
        const KitTable *t = kitref_table(kit_kind_tag(uses[i].kind));

        kit_record_label(uses[i].kind, uses[i].id, label, sizeof(label));
        gtk_list_store_append(g_uses_store, &iter);
        gtk_list_store_set(g_uses_store, &iter, USE_TABLE, t ? t->title : kit_kind_table(uses[i].kind), USE_ID, (gint)uses[i].id, USE_NAME, label,
                           USE_FIELD, uses[i].field ? kit_field_name(uses[i].kind, uses[i].field) : "its id", USE_KIND, uses[i].kind, -1);
    }
}

static void details_fill(void)
{
    int f;

    gtk_list_store_clear(g_details_store);
    for (f = 1; g_k >= 0 && f < kit_fields(g_k); f++) {
        KitSource src[KIT_FILES];
        int n = kit_sources(g_k, g_id, f, src, KIT_FILES), i;

        for (i = 0; i < n; i++) {
            GtkTreeIter iter;
            int last = i == n - 1, active = src[i].file == kit_active();

            gtk_list_store_append(g_details_store, &iter);
            gtk_list_store_set(g_details_store, &iter, DET_FIELD, i ? "" : kit_field_name(g_k, f), DET_FILE, kit_file_name(src[i].file), DET_VALUE, src[i].value,
                               DET_WEIGHT, last ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL,
                               DET_COLOUR, n > 1 && active && !last ? "#b42318" : n > 1 && last ? "#1a7f37" : NULL, -1);
        }
    }
}

static void on_use_activated(GtkTreeView *view, GtkTreePath *path, GtkTreeViewColumn *col, gpointer data)
{
    GtkTreeIter iter;
    gint k, id;

    if (!gtk_tree_model_get_iter(GTK_TREE_MODEL(g_uses_store), &iter, path)) { return; }
    gtk_tree_model_get(GTK_TREE_MODEL(g_uses_store), &iter, USE_KIND, &k, USE_ID, &id, -1);
    gui_select(k, id);
}

static GtkWidget *simple_view(GtkListStore *store, const char *const *titles, int n, int weight, int colour)
{
    GtkWidget *view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    int i;

    for (i = 0; i < n; i++) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        GtkTreeViewColumn *c = weight >= 0 ? gtk_tree_view_column_new_with_attributes(titles[i], r, "text", i, "weight", weight, "foreground", colour, NULL)
                                           : gtk_tree_view_column_new_with_attributes(titles[i], r, "text", i, NULL);

        gtk_tree_view_column_set_resizable(c, TRUE);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view), c);
    }
    return view;
}

static GtkWidget *scroll(GtkWidget *child)
{
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);

    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(s), child);
    return s;
}

GtkWidget *form_new(void)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6), *form_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    static const char *const use_titles[] = { "Table", "ID", "Name", "Field" };
    static const char *const det_titles[] = { "Field", "File", "Value" };

    g_header = gtk_label_new("Choose a table in the object window, then a record.");
    gtk_label_set_xalign(GTK_LABEL(g_header), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(g_header), TRUE);
    gtk_widget_set_margin_start(g_header, 6);
    g_preview = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_margin_start(g_preview, 6);
    g_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(g_grid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(g_grid), 3);
    gtk_container_set_border_width(GTK_CONTAINER(g_grid), 6);
    g_extras = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(g_extras), 6);
    gtk_box_pack_start(GTK_BOX(form_box), g_grid, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(form_box), g_extras, FALSE, FALSE, 0);
    g_uses_store = gtk_list_store_new(USE_COLUMNS, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    g_uses = simple_view(g_uses_store, use_titles, 4, -1, -1);
    g_signal_connect(g_uses, "row-activated", G_CALLBACK(on_use_activated), NULL);
    g_details_store = gtk_list_store_new(DET_COLUMNS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING);
    g_details = simple_view(g_details_store, det_titles, 3, DET_WEIGHT, DET_COLOUR);
    gtk_widget_set_tooltip_text(g_details, "Every loaded file that sets each field, in load order: the last one (bold) is what the game uses");
    g_notebook = gtk_notebook_new();
    gtk_notebook_append_page(GTK_NOTEBOOK(g_notebook), scroll(form_box), gtk_label_new("Form"));
    gtk_notebook_append_page(GTK_NOTEBOOK(g_notebook), scroll(g_uses), gtk_label_new("Use info"));
    gtk_notebook_append_page(GTK_NOTEBOOK(g_notebook), scroll(g_details), gtk_label_new("Details"));
    gtk_box_pack_start(GTK_BOX(box), g_header, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(box), g_preview, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), g_notebook, TRUE, TRUE, 0);
    return box;
}

void form_show(int k, df_i32 id)
{
    if (k < 0 || id < 0 || kit_record_index(k, id) < 0) { form_clear(); return; }
    g.filling++;
    g_k = k;
    g_id = id;
    form_build();
    side_build();
    uses_fill();
    details_fill();
    g.filling--;
}

void form_clear(void)
{
    g_k = -1;
    g_id = -1;
    clear_box(g_grid);
    clear_box(g_preview);
    clear_box(g_extras);
    gtk_list_store_clear(g_uses_store);
    gtk_list_store_clear(g_details_store);
    gtk_label_set_text(GTK_LABEL(g_header), "Choose a record.");
}
