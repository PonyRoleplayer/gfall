#include "callbacks.h"
#include "internal.h"

#include "engine/assets/vfs.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/sound/music.h"
#include "engine/ui/pic.h"

#include "game/dagger/play/ui/hud.h"
#include "game/dagger/formats/classcfg.h"
#include "game/dagger/formats/textrsc.h"

#ifndef DF_HOST
#include "game/dagger/formats/fnt.h"
#endif

#include "screenparts.h"
/*
 * The classic screens' art (split from screen.c on 2026-11-29): what is read when the game starts and when a world is entered or left, the pictures the title and the HUD keep on the
 * card, the province map's click picture and a class's background answers. The pictures themselves are named in screenparts.h.
 */
const df_u8 *scr_land;
int scr_land_w;
int scr_land_h;
SmallFont scr_font;
const df_u8 *scr_spop;
const df_u8 *scr_buttons;
int scr_button_count;
df_u8 scr_map_rgb[768];
df_u8 scr_art_rgb[768];
df_u8 scr_chgn_rgb[768];
int scr_have_map_rgb;
int scr_have_art_rgb;
int scr_have_chgn_rgb;
ImgPicture scr_pick;
ImgPicture scr_butn2;
ImgPicture scr_biog_pic;
ImgPicture scr_chgn;
ImgPicture scr_sheet[6];
int scr_have_pick;
int scr_have_butn2;
int scr_have_biog_pic;
int scr_have_chgn;
int scr_have_sheet[6];
df_u8 *scr_buf;
int scr_present_mode = -1;
int scr_screen_kind;
/* The compass's frames the game keeps a picture id for (compass_set, play.c's table). */
#define COMPASS_FRAMES 32
ImgPicture scr_options_art, scr_controls_art, scr_controls_view, scr_mouse_art;
ImgPicture scr_files_art, scr_save_label_art;
unsigned scr_preview_generation;
int scr_last_panel = -1;
CifSet scr_faceset;
int scr_faces_race;
int scr_faces_open;
Biog scr_biog;
int scr_biog_class;
int scr_biog_ok;
ImgPicture scr_attr_arrows;
ImgPicture scr_skill_arrows;
ImgPicture scr_reflex;
ImgPicture scr_custom_screen[4];
ImgPicture scr_dagger;
static const df_u8 *g_map;
static int g_map_w;
static int g_map_h;
static const df_u8 *g_map_draw;
static ImgPicture g_title_art, g_class_art;
static CifSet g_overlay;
static int g_hud_loaded;
/* The HUD's plain IMG pictures (bar, modes, health, fatigue, magicka, compass strip, compass box, options). */
#define HUD_ART 8
static ImgAnimation g_compass_data;
static int g_compass_pic, g_compass_frame = -1;
static CifSet g_pointer_art;

static int rgb_of(const ImgPicture *pic, df_u8 *rgb)
{
    if (pic->palette) {
        return img_palette(pic, rgb);
    }
    return img_art_palette(rgb);
}

/* A picture read once and kept in art, uploaded under its own palette: the world's HUD art, which gives the card back at the title and is sent again on entering a world without another read. */
static int kept_img(const char *name, ImgPicture *art, int cutout)
{
    df_u8 rgb[768];

    if (!art->pixels && !img_load(name, art)) { log_print(LOG_WARN, "gfall: %s did not load", name); return 0; }
    if (!rgb_of(art, rgb)) { return 0; }
    return pic_load(art->pixels, art->width, art->height, rgb, cutout);
}

static int menu_picture(const char *name, ImgPicture *art)
{
    df_u8 rgb[768];
    if (!art->pixels && !img_load(name,art)) { return 0; }
    if (scr_have_art_rgb && !art->palette) { return pic_load(art->pixels,art->width,art->height,scr_art_rgb,0); }
    if (!rgb_of(art,rgb)) { return 0; }
    return pic_load(art->pixels,art->width,art->height,rgb,0);
}

/* MAP.PAL is 6-bit, the same shift title_menu applies before the map. */
static int map_palette(df_u8 *rgb)
{
    const df_u8 *pal;
    df_u32 n;
    int i;

    pal = vfs_read("MAP.PAL", &n);
    if (!pal || n < 768) {
        return img_art_palette(rgb);
    }
    for (i = 0; i < 768; i++) {
        int v;

        v = (int)pal[i] * 4;
        rgb[i] = (df_u8)(v > 255 ? 255 : v);
    }
    return 1;
}

/*
 * TAMRIEL2.IMG is the click mask. title_menu reads a pixel and never
 * blits it. Index 0 is empty water; 1..8 are the races. Drawn under
 * MAP.PAL those indices are all near black, which is the blank screen.
 */
static void load_click_map(const char *name)
{
    ImgPicture pic;

    if (!img_load(name, &pic)) {
        log_print(LOG_WARN, "gfall: %s did not load", name);
        return;
    }
    g_map = pic.pixels;
    g_map_w = pic.width;
    g_map_h = pic.height;
}

/* title_menu: text_draw_centred_coloured of this line at (160, 16), inks 145 and 156. */
static void paint_prompt(df_u8 *pixels, int w, int h)
{
    static const char text[] = "Please select your home province...";
    int wide;
    int x;

    if (!scr_font.bytes || w < 1) {
        return;
    }
    wide = smallfont_width(&scr_font, text);
    x = (w - wide) / 2;
    smallfont_draw(&scr_font, pixels, w, h, x, 16, 145, 156, text);
}

/* MAP100I0.IMG under MAP.PAL is the picture title_menu copies to the screen. */
static void load_province_map(void)
{
    ImgPicture pic;
    df_u8 rgb[768];
    df_u8 *composed;
    df_u32 bytes;
    int id;

    if (!img_load("MAP100I0.IMG", &pic) || !map_palette(rgb)) {
        log_print(LOG_WARN, "gfall: MAP100I0.IMG did not load");
        return;
    }
    id = pic_load(pic.pixels, pic.width, pic.height, rgb, 0);
    pic_set(PIC_BACK, id);
    scr_land = pic.pixels;
    g_map_draw = pic.pixels;
    scr_land_w = pic.width;
    scr_land_h = pic.height;
    if (map_palette(scr_map_rgb)) {
        scr_have_map_rgb = 1;
    }
    if (pic.width < 1 || pic.height < 1) {
        return;
    }
    bytes = (df_u32)pic.width * (df_u32)pic.height;
    composed = (df_u8 *)mem_keep(bytes);
    if (!composed) {
        pic_set(PIC_MAP, id);
        return;
    }
    mem_copy(composed, pic.pixels, bytes);
    paint_prompt(composed, pic.width, pic.height);
    g_map_draw = composed;
    pic_set(PIC_MAP, pic_load(composed, pic.width, pic.height, rgb, 0));
}

static void load_classes(void)
{
    int i;

    class_clear();
    for (i = 0; i < 18; i++) {
        char file[16];
        const df_u8 *b;
        df_u32 n;
        ClassCfg cfg;
        ClassInfo row;
        int k;

        classcfg_name(i, file);
        b = vfs_read(file, &n);
        if (!b || !classcfg_read(b, n, &cfg)) {
            continue;
        }
        mem_zero(&row, sizeof(row));
        df_copy(row.name, cfg.name, 16);
        row.name[15] = 0;
        for (k = 0; k < ATTRS; k++) {
            row.attribute[k] = cfg.attribute[k];
        }
        row.hp_per_level = cfg.hp_per_level;
        row.flags = cfg.abilities;
        row.resistance = cfg.resist;
        row.immunity = cfg.immune;
        row.tolerance = cfg.low_tolerance;
        row.weakness = cfg.weakness;
        row.absorption = cfg.absorption;
        row.rapid = cfg.rapid_healing;
        row.regeneration = cfg.regeneration;
        row.attack = cfg.attack_modifier;
        row.forbidden_materials = cfg.forbidden_materials;
        /* The shared reader combines +0D expertise and +0E restrictions. */
        row.expert = (int)(cfg.weapons >> 16);
        row.forbidden_equipment = (int)(cfg.weapons & 0xffffu);
        row.special_flags = b[8];
        row.advancement = (int)cfg.advancement;
        for (k = 0; k < 3; k++) {
            row.primary[k] = cfg.primary[k];
            row.major[k] = cfg.major[k];
        }
        for (k = 0; k < 6; k++) {
            row.minor[k] = cfg.minor[k];
        }
        class_set(i, &row);
    }
}

static void load_class_questions(void)
{
    char *text;
    df_u32 size;
    const df_u8 *answers;
    int number;
    int i;

    text = (char *)mem_keep(32768);
    if (!text || textrsc_read(9000, text, 32768) < 0) { return; }
    for (i = 0; text[i]; i++) {
        if (text[i] != '{') { continue; }
        text[i] = 0;
        i++;
        number = 0;
        while (text[i] >= '0' && text[i] <= '9') { number = number * 10 + text[i++] - '0'; }
        if (text[i] == '.') { i++; }
        question_set(number, text + i);
    }
    answers = vfs_read("CLASSES.DAT", &size);
    if (answers && size >= 216) { class_answers_set(answers + 18); }
}

static void load_compass(void)
{
    df_u8 rgb[768];
    int i;
    if ((!g_compass_data.pixels && !img_load_bss("CMPA00I0.BSS", &g_compass_data)) || !img_art_palette(rgb)) { return; }
    g_compass_pic = pic_load(g_compass_data.pixels, g_compass_data.width, g_compass_data.height, rgb, 1);
    g_compass_frame = 0;
    for (i = 0; i < g_compass_data.frames && i < COMPASS_FRAMES; i++) {
        compass_set(i, g_compass_pic, g_compass_data.width, g_compass_data.height);
    }
}

void scr_update_compass(void)
{
    int frame;
    frame = hud_compass_frame(move_yaw());
    if (g_compass_pic && frame != g_compass_frame && frame < g_compass_data.frames) {
        pic_update(g_compass_pic, g_compass_data.pixels + frame * g_compass_data.width * g_compass_data.height);
        g_compass_frame = frame;
    }
}

static void load_panels(void)
{
    df_u8 rgb[768];
    const CifFrame *frame;
    int i;

    img_load("OPTN00I0.IMG", &scr_options_art);
    img_load("CNFG00I0.IMG", &scr_controls_art);
    img_load("CNFG00I1.IMG", &scr_controls_view);
    img_load("CNFG01I0.IMG", &scr_mouse_art);
    img_load("LOAD00I0.IMG", &scr_files_art);
    img_load("SAVE00I0.IMG", &scr_save_label_art);
    if (!cif_open("PNTER.CIF", &g_pointer_art) || !img_art_palette(rgb)) { return; }
    for (i = 0; i < 9; i++) {
        frame = cif_frame(&g_pointer_art, i);
        if (frame) { pic_set(PIC_CURSOR0 + i, pic_load(frame->pixels, frame->w, frame->h, rgb, 1)); }
    }
}

/* BUTTONS.RCI is 32 x 16 frames, DFU's order. Yes is 3, No 4, Male 6, Female 7. */
static void load_choice_buttons(void)
{
    const df_u8 *b;
    df_u32 n;
    df_u8 rgb[768];
    static const int which[4] = { 3, 4, 6, 7 };
    static const int slot[4] = { PIC_YES, PIC_NO, PIC_MALE, PIC_FEMALE };
    int i;

    b = vfs_read("BUTTONS.RCI", &n);
    scr_buttons = b;
    scr_button_count = b ? (int)(n / (32 * 16)) : 0;
    if (!b || !img_art_palette(rgb)) {
        log_print(LOG_WARN, "gfall: BUTTONS.RCI did not load");
        return;
    }
    for (i = 0; i < 4; i++) {
        int off;

        off = which[i] * 32 * 16;
        if (off + 32 * 16 > (int)n) {
            continue;
        }
        pic_set(slot[i], pic_load(b + off, 32, 16, rgb, 0));
    }
}

/* Pictures title_menu, list_popup and chargen_name_character load. */
static void load_chargen_screens(void)
{
    df_u32 n;
    static const char *sheet[] = {
        "CHAR00I0.IMG", "CHAR01I0.IMG", "CHAR02I0.IMG",
        "CHAR03I0.IMG", "CHAR04I0.IMG", "CHAR05I0.IMG"
    };
    int i;

    scr_spop = vfs_read("SPOP.RCI", &n);
    if (!scr_spop || n < 22u * 22u * 9u) {
        scr_spop = 0;
        log_print(LOG_WARN, "gfall: SPOP.RCI did not load");
    }
    scr_have_art_rgb = img_art_palette(scr_art_rgb);
    if (scr_have_art_rgb) {
        df_u8 pixel;
        pixel = 145; pic_set(PIC_BREATH,pic_load(&pixel,1,1,scr_art_rgb,0));
        pixel = 246; pic_set(PIC_BREATH_LOW,pic_load(&pixel,1,1,scr_art_rgb,0));
    }
    scr_have_pick = img_load("PICK00I0.IMG", &scr_pick);
    scr_have_butn2 = img_load("BUTN02I0.IMG", &scr_butn2);
    scr_have_biog_pic = img_load("BIOG00I0.IMG", &scr_biog_pic);
    scr_have_chgn = img_load("CHGN00I0.IMG", &scr_chgn);
    if (scr_have_chgn && img_palette(&scr_chgn, scr_chgn_rgb)) {
        scr_have_chgn_rgb = 1;
    }
    for (i = 0; i < 6; i++) {
        scr_have_sheet[i] = img_load(sheet[i], &scr_sheet[i]);
    }
    for (i = 0; i < 4; i++) {
        char file[20];
        log_format(file, sizeof(file), "CUST%02dI0.IMG", i);
        img_load(file, &scr_custom_screen[i]);
    }
    img_load("CUST08I0.IMG", &scr_dagger);
    img_load("CUST09I0.IMG", &scr_attr_arrows);
    img_load("CHAR03I1.IMG", &scr_skill_arrows);
    img_load("CHAR05I1.IMG", &scr_reflex);
    scr_faces_race = -1;
    scr_biog_class = -1;
}

static void load_overlay(void)
{
    const CifFrame *frame;
    df_u8 rgb[768];

    if ((!g_overlay.n && !cif_open("MCOL00I0.CIF", &g_overlay)) || !img_art_palette(rgb)) {
        return;
    }
    {
        int i;
        for (i = 0; i < 4; i++) {
            frame = cif_frame(&g_overlay,i);
            if (frame) { pic_set(PIC_OVERLAY+i,pic_load(frame->pixels,frame->w,frame->h,rgb,1)); }
        }
    }
}

int seam_map_pixel(int x, int y)
{
    if (!g_map || x < 0 || y < 0 || x >= g_map_w || y >= g_map_h) {
        return 0;
    }
    return g_map[y * g_map_w + x];
}

/* career_background_summary/career_apply_answer, through the existing BIOG reader.
 * The callback exposes plain character fields; GFALL never includes dagger. */
int gfall_background(int klass, int question, int answer)
{
    const BiogAnswer *a;
    CharacterState *who;
    int i;

    if (klass == 18) { klass = nearest_class(18); }
    scr_ensure_biog(klass);
    if (!scr_biog_ok || question < 0 || question >= scr_biog.questions) {
        return 1;
    }
    if (answer < 0) {
        return scr_biog.question[question].answers;
    }
    if (answer >= scr_biog.question[question].answers) {
        return 0;
    }
    a = &scr_biog.question[question].answer[answer];
    who = character_state();
    for (i = 0; i < a->effects; i++) {
        const BiogEffect *e;
        e = &a->effect[i];
        if (e->kind == BIOG_SKILL && e->a >= 0 && e->a < SKILLS) {
            /* Applied before zero skills get their 3..6 roll in chargen_name_character. */
            who->skill[e->a] += e->b;
        } else if (e->kind == BIOG_GOLD) {
            who->gold += e->a;
        } else if (e->kind == BIOG_SOCIAL && e->a >= 0 && e->a < 10) {
            who->reputation[e->a] += e->b;
        } else if (e->kind == BIOG_REACTION) {
            who->reaction += e->a;
        } else if (e->kind == BIOG_RESIST_DISEASE) {
            who->bio_resist_disease += e->a;
        } else if (e->kind == BIOG_RESIST_MAGIC) {
            who->bio_resist_magic += e->a;
        } else if (e->kind == BIOG_TO_HIT_AGAINST) {
            who->bio_to_hit_against += e->a;
        } else if (e->kind == BIOG_RESIST_POISON) {
            who->bio_resist_poison += e->a;
        } else if (e->kind == BIOG_FATIGUE) {
            who->bio_fatigue += e->a;
        } else if (e->kind == BIOG_ITEM && who->gifts < 32) {
            who->gift[who->gifts].group = e->a;
            who->gift[who->gifts].index = e->b;
            who->gift[who->gifts].material = e->c;
            who->gifts++;
        }
    }
    return 1;
}
/* The HUD's pictures are the world's: back at the title they give the card's picture room (pic_set_room) to the menus, whose 320 x 200 screens would otherwise not fit once a world was
 * visited (the Load screen's art went missing after a death with "is not on the card: 384 KB of room"). gfall_screen_enter_world loads them again (g_hud_loaded). */
static void drop_hud_pictures(void)
{
    static const int slots[] = { PIC_BAR, PIC_MODES, PIC_HEALTH, PIC_FATIGUE, PIC_MAGICKA, PIC_OVERLAY, PIC_OVERLAY_1, PIC_OVERLAY_2, PIC_OVERLAY_3, PIC_COMPASS_WIDE, PIC_COMPBOX, PIC_OPTIONS };
    int i;

    if (!g_hud_loaded) { return; }
    for (i = 0; i < (int)(sizeof(slots) / sizeof(slots[0])); i++) { pic_free(play_pic(slots[i])); pic_set(slots[i], 0); }
    if (g_compass_pic) {
        for (i = 0; i < g_compass_data.frames && i < COMPASS_FRAMES; i++) { compass_set(i, 0, 0, 0); }
        pic_free(g_compass_pic); g_compass_pic = 0;
    }
    g_hud_loaded = 0;
}

void seam_title(void)
{
    static const int which[4] = {3,4,6,7};
    static const int slots[4] = {PIC_YES,PIC_NO,PIC_MALE,PIC_FEMALE};
    int i;
    gfall_screen_clear_composition();
    drop_hud_pictures();
    /* Re-upload retained menu art; repeated deaths allocate no new sources. */
    pic_set(PIC_TITLE,menu_picture("PICK03I0.IMG",&g_title_art));
    pic_set(PIC_BACK,pic_load(scr_land,scr_land_w,scr_land_h,scr_map_rgb,0));
    pic_set(PIC_MAP,pic_load(g_map_draw,scr_land_w,scr_land_h,scr_map_rgb,0));
    pic_set(PIC_BUTTONS,menu_picture("BUTN01I0.IMG",&g_class_art));
    if (scr_buttons) {
        for (i = 0; i < 4; i++) { pic_set(slots[i],pic_load(scr_buttons+which[i]*512,32,16,scr_art_rgb,0)); }
    }
    scr_present_mode = -1; gfall_screen_reset_possessions(); scr_last_panel = -1;
    pic_set(PIC_SCREEN,0);
    music_stop();
}

const char *gfall_screen_boot(void)
{
    ImgPicture raw;
    df_u8 rgb[768];

#ifndef DF_HOST
    fnt_install();
#endif
    smallfont_load(&scr_font, "FONT0003.FNT");
    pic_set(PIC_TITLE, menu_picture("PICK03I0.IMG", &g_title_art));
    load_click_map("TAMRIEL2.IMG");
    load_province_map();
    pic_set(PIC_BUTTONS, menu_picture("BUTN01I0.IMG", &g_class_art));
    load_choice_buttons();
    load_chargen_screens();
    if (!gfall_screen_load_overlays()) { return "Cannot read the spell casting pictures"; }
    load_panels();
    gfall_screen_load_possessions();
    if (img_load_raw("ARROW.RAW", 10, 10, &raw) && img_art_palette(rgb)) {
        pic_set(PIC_ARROW, pic_load(raw.pixels, raw.width, raw.height, rgb, 1));
    }

    return play_pic(PIC_TITLE) ? 0 : "PICK03I0.IMG";
}

void gfall_screen_load_classes(void)
{
    load_classes();
    load_class_questions();
}

void gfall_screen_enter_world(void)
{
    {
        static const int menus[] = { PIC_TITLE, PIC_BACK, PIC_MAP, PIC_BUTTONS,
            PIC_YES, PIC_NO, PIC_MALE, PIC_FEMALE };
        int i;
        /* Menu pictures give back the card before the hold and its HUD load. */
        gfall_screen_clear_composition();
        pic_set(PIC_SCREEN, 0);
        for (i = 0; i < (int)(sizeof(menus) / sizeof(menus[0])); i++) {
            pic_free(play_pic(menus[i])); pic_set(menus[i], 0);
        }
    }
    if (!g_hud_loaded) {
        static ImgPicture art[HUD_ART];
        static const struct { int slot; const char *file; } hud[HUD_ART] = {
            { PIC_BAR, "MAIN00I0.IMG" }, { PIC_MODES, "MAIN01I0.IMG" }, { PIC_HEALTH, "MAIN03I0.IMG" }, { PIC_FATIGUE, "MAIN04I0.IMG" },
            { PIC_MAGICKA, "MAIN05I0.IMG" }, { PIC_COMPASS_WIDE, "COMPASS.IMG" }, { PIC_COMPBOX, "COMPBOX.IMG" }, { PIC_OPTIONS, "OPTN00I0.IMG" }
        };
        int i;

        for (i = 0; i < HUD_ART; i++) { pic_set(hud[i].slot, kept_img(hud[i].file, &art[i], 0)); }
        load_compass();
        load_overlay();
        g_hud_loaded = 1;
    }
}
