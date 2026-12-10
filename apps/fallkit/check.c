/*
 * FALLKIT's host test (docs/fallkit.md, 21): the model, the catalogue and the pictures, with no
 * window, on a game folder the Makefile makes under build/fallkit-data (ARENA2 linked to the
 * repository's Daggerfall data, DATA empty, so MAIN.DAT is cooked in memory). Run by
 * make fallkit-check, and so by make all.
 */
#include "kit.h"
#include "kitpic.h"
#include "kitref.h"

#include "engine/assets/recfile.h"
#include "engine/assets/texture.h"
#include "engine/platform/fs.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FOLDER "build/fallkit-data"
/* FALL.EXE's templates, as the first run cooks them (tables/itemdefs.h). */
#define CLASSIC_TEMPLATES ITEM_TEMPLATES_BASE
/* The emerald's dropped picture in FALL.EXE's template 1: record 1 of TEXTURE.254. */
#define EMERALD_TEMPLATE 1
/* A picture the test makes and brings in. */
#define TEST_W 20
#define TEST_H 10

static int g_fail;

/* MAIN.DAT's bytes as the game cooks them (at the end of the file). */
static int cook(df_u8 **bytes, df_u32 *n);

static void expect(int ok, const char *msg)
{
    if (!ok) { fprintf(stderr, "fallkit: %s\n", msg); g_fail++; }
}

static df_i32 find_label(int k, const char *label)
{
    char text[KIT_TEXT];
    int i;

    for (i = 0; i < kit_records(k); i++) {
        kit_record_label(k, kit_record_id(k, i), text, (int)sizeof(text));
        if (!strcmp(text, label)) { return kit_record_id(k, i); }
    }
    return -1;
}

static int text_is(int k, df_i32 id, const char *field, const char *want)
{
    char text[KIT_TEXT];

    kit_get_text(k, id, kit_field_of(k, field), text, (int)sizeof(text));
    if (strcmp(text, want)) { fprintf(stderr, "fallkit: %s %ld %s is \"%s\", not \"%s\"\n", kit_kind_tag(k), (long)id, field, text, want); return 0; }
    return 1;
}

static int has_issue(const char *part)
{
    KitIssue issues[64];
    int n = kit_check(issues, 64), i;

    for (i = 0; i < n; i++) { if (strstr(issues[i].text, part)) { return 1; } }
    return 0;
}

int main(void)
{
    int tmpl, igrp, wpns, gset, ltbl, f, i, place, archive, w, h, n;
    df_i32 longsword, blade, second, row, v, number, stats_place = -1, setting = -1;
    char text[KIT_TEXT], by[KIT_FILE_NAME];
    KitUse uses[16];
    KitSource src[KIT_FILES];
    KitConflict conflicts[256];
    df_u8 rgba[TEST_W * TEST_H * 4], *quant, *back;
    df_u8 *bytes;
    df_u32 size;

    /* ---- Open: every table the game cooks, the game's own registered ones too. */
    expect(kit_open(FOLDER), kit_error());
    expect(kit_cooked(), "MAIN.DAT should have been cooked in memory");
    tmpl = kit_kind_of("TMPL"); igrp = kit_kind_of("IGRP"); wpns = kit_kind_of("WPNS"); gset = kit_kind_of("GSET"); ltbl = kit_kind_of("LTBL");
    expect(tmpl >= 0 && igrp >= 0 && wpns >= 0 && gset >= 0 && ltbl >= 0, "a table of MAIN.DAT is missing");
    expect(kit_kind_of("LIST") >= 0 && kit_kind_of("TXTS") >= 0 && kit_kind_of("FOED") >= 0 && kit_kind_of("DISD") >= 0,
           "the game's registered tables are missing");
    if (g_fail) { return 1; }
    expect(kit_records(tmpl) == CLASSIC_TEMPLATES, "the templates are not FALL.EXE's 288");
    expect(kit_records(gset) == GS_COUNT, "the settings are not the code's");
    for (i = 0; i < kitref_tables(); i++) {
        if (kit_kind_of(kitref_table_at(i)->tag) < 0) { fprintf(stderr, "fallkit: catalogue table %s is not in MAIN.DAT\n", kitref_table_at(i)->tag); g_fail++; }
    }
    longsword = find_label(tmpl, "Longsword");
    expect(longsword >= 0, "the Longsword was not found by name");
    expect(kit_set(tmpl, longsword, kit_field_of(tmpl, "value"), 0, "400") == 0, "an edit was taken with no active plugin");

    /* ---- Edit in a new plugin. */
    expect(kit_set_active("swords"), kit_error());
    expect(!strcmp(kit_active_name(), "SWORDS.DAT"), "the plugin's name is not SWORDS.DAT");
    longsword = find_label(tmpl, "Longsword");
    f = kit_field_of(tmpl, "value");
    kit_base_text(tmpl, longsword, f, text, (int)sizeof(text));
    expect(kit_set(tmpl, longsword, f, 0, "400"), kit_refusal());
    expect(text_is(tmpl, longsword, "value", "400"), "the edit did not read back");
    expect(kit_record_state(tmpl, longsword) == KIT_REC_CHANGED && kit_field_changed(tmpl, longsword, f), "the record is not marked changed");
    expect(!kit_set(tmpl, longsword, f, 0, "four"), "a word was taken as a number");
    expect(!kit_set(tmpl, longsword, kit_field_of(tmpl, "name"), 0, "A name far longer than the field holds"), "an over-long name was taken");
    expect(!kit_set(tmpl, longsword, 0, 0, "5"), "the id was edited");
    expect(kit_undo() && kit_field_changed(tmpl, longsword, f) == 0, "undo did not take the edit back");
    expect(kit_redo() && text_is(tmpl, longsword, "value", "400"), "redo did not put the edit back");
    expect(kit_set(tmpl, longsword, f, 0, text) && !kit_field_changed(tmpl, longsword, f), "a value set back to the base's is still a change");
    row = kit_record_id(ltbl, 0);
    kit_get_text(ltbl, row, kit_field_of(ltbl, "chance"), text, (int)sizeof(text));
    expect(kit_set(ltbl, row, kit_field_of(ltbl, "chance"), 1, "77"), kit_refusal());
    kit_get_int(ltbl, row, kit_field_of(ltbl, "chance"), 1, &v);
    expect(v == 77, "an array's element did not take its value");
    kit_get_int(ltbl, row, kit_field_of(ltbl, "chance"), 0, &v);
    expect(kit_undo(), "the loot edit did not undo");

    /* ---- A new sword: duplicated, renamed, listed in the weapons group with its stats. */
    blade = kit_new_record(tmpl, longsword, -1);
    expect(blade == ITEM_TEMPLATES_BASE, "the first new template is not 288");
    expect(kit_record_state(tmpl, blade) == KIT_REC_NEW && text_is(tmpl, blade, "weight", "18"), "the duplicate is not the Longsword's copy");
    expect(kit_set_text(tmpl, blade, kit_field_of(tmpl, "name"), "Runeblade") && kit_set_text(tmpl, blade, kit_field_of(tmpl, "value"), "250"), kit_refusal());
    n = kit_uses(tmpl, longsword, uses, 16);
    for (i = 0; i < n; i++) { if (uses[i].kind == igrp && uses[i].id / ITEM_GROUP_STRIDE == ITEM_GROUP_WEAPON) { stats_place = uses[i].id % ITEM_GROUP_STRIDE; } }
    expect(stats_place >= 0, "use info does not list the Longsword's weapons place");
    place = kit_group_next(ITEM_GROUP_WEAPON);
    row = kit_list_in_group(blade, ITEM_GROUP_WEAPON, -1, stats_place);
    expect(row == ITEM_GROUP_ID(ITEM_GROUP_WEAPON, place), "the blade did not take the group's next place");
    kit_record_label(igrp, row, text, (int)sizeof(text));
    expect(strstr(text, "Runeblade") != 0, "the group place's label does not name the blade");
    expect(kit_record_state(wpns, place) == KIT_REC_NEW, "listing a weapon made no weapon stats row");
    kit_get_int(wpns, place, kit_field_of(wpns, "damage_max"), 0, &v);
    {
        df_i32 want;

        kit_get_int(wpns, stats_place, kit_field_of(wpns, "damage_max"), 0, &want);
        expect(v == want && v > 0, "the weapon stats were not copied from the Longsword's");
    }
    second = kit_new_record(tmpl, longsword, -1);
    expect(second == ITEM_TEMPLATES_BASE + 1, "the second new template is not 289");
    expect(kit_undo() && kit_record_index(tmpl, second) < 0, "undoing a duplicate did not remove it");
    expect(!kit_remove_record(tmpl, longsword), "a base record was removed");

    /* ---- A setting, held to its limits. */
    for (i = 0; i < kit_records(gset) && setting < 0; i++) {
        df_i32 id = kit_record_id(gset, i);
        int s;

        kit_get_text(gset, id, kit_field_of(gset, "name"), text, (int)sizeof(text));
        s = settings_find(text);
        if (s >= 0 && !settings_is_float(s) && settings_most(s) > settings_least(s)) { setting = id; }
    }
    expect(setting >= 0, "no integer setting with a range was found");
    if (setting >= 0) {
        int s;
        char most[32];

        kit_get_text(gset, setting, kit_field_of(gset, "name"), text, (int)sizeof(text));
        s = settings_find(text);
        sprintf(most, "%d", settings_most(s) + 1);
        expect(!kit_set(gset, setting, kit_field_of(gset, "value"), 0, most), "a setting past its most was taken");
        sprintf(most, "%d", settings_most(s));
        expect(kit_set(gset, setting, kit_field_of(gset, "value"), 0, most) || settings_most(s) == settings_default(s), kit_refusal());
    }

    /* ---- A picture of one's own, brought in. */
    for (i = 0; i < TEST_W * TEST_H; i++) {
        rgba[i * 4 + 0] = (df_u8)(i * 7); rgba[i * 4 + 1] = (df_u8)(255 - i); rgba[i * 4 + 2] = (df_u8)(i * 3);
        rgba[i * 4 + 3] = (df_u8)(i == 0 ? 0 : 255);
    }
    quant = kitpic_quantize(rgba, TEST_W, TEST_H);
    expect(quant && quant[0] == 0 && quant[1] != 0, "transparency was not index 0");
    number = kit_picture_add(quant, TEST_W, TEST_H);
    archive = (int)(number / IMAGE_ARCHIVE_STRIDE);
    expect(number >= 0 && number % IMAGE_ARCHIVE_STRIDE == 0 && archive < 512, kit_refusal());
    expect(kit_set_int(tmpl, blade, kit_field_of(tmpl, "inventory_image"), 0, number), kit_refusal());

    /* ---- Check: what is wrong is reported. */
    expect(!has_issue("not there"), "a pending picture was reported missing");
    {
        df_i32 gap = ITEM_GROUP_ID(ITEM_GROUP_GEM, kit_group_next(ITEM_GROUP_GEM) + 3);

        expect(kit_new_record(igrp, -1, gap) == gap, kit_refusal());
        expect(has_issue("is missing, so the game never rolls"), "a gap in a group was not reported");
        kit_set_int(igrp, gap, kit_field_of(igrp, "template"), 0, 499);
        expect(has_issue("which no loaded file has"), "a missing template was not reported");
        kit_set_int(tmpl, blade, kit_field_of(tmpl, "dropped_image"), 0, 511 * IMAGE_ARCHIVE_STRIDE + 100);
        expect(has_issue("which is not there"), "a missing picture was not reported");
        expect(kit_undo() && kit_undo() && kit_undo(), "the check's records did not undo");
        expect(kit_record_index(igrp, gap) < 0, "the gap record is still there");
    }

    /* ---- Save, and the files the game reads. */
    expect(kit_dirty(), "the plugin is not dirty");
    expect(kit_save(), kit_error());
    expect(!kit_dirty(), "the plugin is dirty after saving");
    bytes = fs_read_beside("DATA\\LOADORDR.TXT", &size);
    expect(bytes && size && strstr((const char *)bytes, "SWORDS.DAT") != 0, "LOADORDR.TXT does not name SWORDS.DAT");
    {
        char stem[16], path[48];

        texture_filename(archive, stem, (int)sizeof(stem));
        sprintf(path, "DATA\\TEXTURES\\%s", stem);
        expect(fs_exists(path), "the plugin's picture archive was not written");
        back = kitpic_texture_index(archive, 0, 0, &w, &h);
        expect(back && w == TEST_W && h == TEST_H && !memcmp(back, quant, TEST_W * TEST_H), "the game's reader does not read the picture back");
        free(back);
    }
    {
        /* The game's own merge over the plugin's bytes gives the blade. */
        df_u8 *plugin, *m;
        df_u32 pn = 0, mn;
        const TemplateRow *t;

        plugin = fs_read_beside("DATA\\SWORDS.DAT", &pn);
        expect(plugin != 0, "SWORDS.DAT was not written");
        maindat_reset();
        /* MAIN.DAT first, as the game merges it: cooked again here, as kit_open did. */
        if (plugin && cook(&m, &mn)) {
            expect(maindat_merge(m, mn, "MAIN.DAT") && maindat_merge(plugin, pn, "SWORDS.DAT"), "the game did not merge the plugin");
            t = (const TemplateRow *)rec_row(template_table(), ITEM_TEMPLATES_BASE);
            expect(t && !strcmp(t->name, "Runeblade") && t->value == 250 && t->inventory_image == number, "the game's merge does not give the blade");
            free(m);
        }
    }

    /* ---- Reopen: the plugin as active again, then as a loaded file. */
    expect(kit_open(FOLDER) && kit_set_active("SWORDS"), kit_error());
    blade = find_label(tmpl = kit_kind_of("TMPL"), "Runeblade");
    expect(blade == ITEM_TEMPLATES_BASE && kit_record_state(tmpl, blade) == KIT_REC_NEW, "the reopened plugin lost its blade");
    expect(kit_picture_records() == 1 && kit_picture_archive() == archive, "the reopened plugin lost its picture archive");
    expect(kit_plugin_text(text, (df_u32)sizeof(text)) && strstr(text, "[template 288]") && strstr(text, "name = Runeblade"), "the text export lacks the blade");
    {
        /* The export, for the Makefile's round trip through dfrec (dfrec build, then both dumps compared). */
        FILE *out = fopen(FOLDER "/SWORDS.TXT", "w");

        expect(out && fputs(text, out) >= 0, "the text export could not be written");
        if (out) { fclose(out); }
    }
    expect(kit_set_active(""), kit_error());
    expect(kit_record_state(tmpl, ITEM_TEMPLATES_BASE) == KIT_REC_BASE, "the saved plugin is not in the base");
    kit_record_from(tmpl, ITEM_TEMPLATES_BASE, by, (int)sizeof(by));
    expect(!strcmp(by, "SWORDS.DAT"), "From does not name SWORDS.DAT");

    /* ---- A second plugin over the first: details and conflicts. */
    expect(kit_set_active("OTHER"), kit_error());
    expect(kit_set(tmpl, ITEM_TEMPLATES_BASE, kit_field_of(tmpl, "value"), 0, "999") && kit_save(), "OTHER.DAT was not made");
    expect(kit_set_active("SWORDS"), kit_error());
    expect(kit_overridden(tmpl, ITEM_TEMPLATES_BASE, kit_field_of(tmpl, "value"), by, (int)sizeof(by)) && !strcmp(by, "OTHER.DAT"),
           "a later plugin's field is not reported as winning");
    n = kit_sources(tmpl, ITEM_TEMPLATES_BASE, kit_field_of(tmpl, "value"), src, KIT_FILES);
    expect(n == 2 && !strcmp(src[1].value, "999"), "Details does not show both plugins' values");
    n = kit_conflicts(conflicts, 256);
    for (i = 0, f = 0; i < n; i++) { if (conflicts[i].kind == tmpl && conflicts[i].id == ITEM_TEMPLATES_BASE) { f = 1; } }
    expect(f, "the conflict view does not list the blade's value");
    expect(has_issue("later in the load order"), "check does not warn about the overridden field");

    /* ---- Pictures: a record of the game's own, through the palette and back. */
    {
        df_i32 emerald;

        kit_get_int(tmpl, EMERALD_TEMPLATE, kit_field_of(tmpl, "dropped_image"), 0, &emerald);
        back = kitpic_texture_index((int)(emerald / IMAGE_ARCHIVE_STRIDE), (int)(emerald % IMAGE_ARCHIVE_STRIDE), 0, &w, &h);
        expect(back && w > 0 && h > 0, "the emerald's picture did not load");
        if (back) {
            df_u8 *colours = kitpic_rgba(back, w, h), *again = colours ? kitpic_quantize(colours, w, h) : 0;
            int same = again != 0;

            for (i = 0; again && i < w * h; i++) {
                int r0, g0, b0, r1, g1, b1;

                kitpic_colour(back[i], &r0, &g0, &b0);
                kitpic_colour(again[i], &r1, &g1, &b1);
                if ((back[i] == 0) != (again[i] == 0) || (back[i] && (r0 != r1 || g0 != g1 || b0 != b1))) { same = 0; }
            }
            expect(same, "a picture through the palette and back changed colour");
            free(colours); free(again); free(back);
        }
    }
    free(quant);
    kit_close();
    if (g_fail) { fprintf(stderr, "fallkit: %d failed\n", g_fail); return 1; }
    printf("fallkit: model, catalogue and pictures ok\n");
    return 0;
}

/* MAIN.DAT's bytes as the game cooks them, for the game-side merge above. */
typedef struct CookBuf { df_u8 *p; df_u32 n, cap; } CookBuf;
static int cook_put(void *ctx, const void *src, df_u32 n)
{
    CookBuf *b = (CookBuf *)ctx;

    if (b->n + n > b->cap) {
        df_u32 cap = b->cap ? b->cap * 2 : 65536u;
        df_u8 *p;

        while (cap < b->n + n) { cap *= 2; }
        p = (df_u8 *)realloc(b->p, cap);
        if (!p) { return 0; }
        b->p = p; b->cap = cap;
    }
    memcpy(b->p + b->n, src, n);
    b->n += n;
    return 1;
}

static int cook(df_u8 **bytes, df_u32 *n)
{
    CookBuf b = { 0, 0, 0 };

    if (!maindat_import(cook_put, &b)) { free(b.p); return 0; }
    *bytes = b.p; *n = b.n;
    return 1;
}
