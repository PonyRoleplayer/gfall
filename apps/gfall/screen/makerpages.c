#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/magic/spellmaker.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/tables/magicdefs.h"

#include "engine/core/log.h"

#include "game/dagger/tables/holidaydefs.h"
#include "game/dagger/play/magic/potion.h"
#include "game/dagger/play/magic/spellshop.h"
#include "game/dagger/places/travel.h"

#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "pages.h"
/*
 * The makers' pages (split from possessions.c on 2026-11-29): the potion maker, the spell maker, the item maker and the spell shop's list.
 */
/*
 * The potion maker (potionmaker_update, src/hand/func_0008F31F.c; MASK00I0.IMG): the name of what is being made and the gold under the window; the pack's ingredients three
 * across from x 16 and 38 pixels down (the first twelve from the scroll), each drawn at its cell's middle with its name under it; the cauldron's cells two across from x 221.
 */
void paint_potion_maker(void)
{
    const Possessions *view;
    const Cauldron *c;
    ImgPicture window;
    df_u32 ids[512];
    char line[40];
    int count, i, n, cells;

    view = possessions_state();
    gfall_screen_cover_screen(0,0,0);
    if (page_img("MASK00I0.IMG",&window)) { gfall_screen_blit_ix(window.x,window.y,window.pixels,window.width,window.height,0); }
    gfall_screen_text_at(31,185,potion_maker_name());
    log_format(line,sizeof(line),"%d",character_state()->gold); gfall_screen_text_at(235,185,line);
    count = ingredient_list(ids,512);
    for (i = view->scroll[0], n = 0; i < count && n < INGREDIENT_COLS * INGREDIENT_ROWS; i++, n++) {
        const ObjectInfo *item;
        char name[32];

        item = object_at(ids[i]);
        if (!item) { continue; }
        paint_item_icon(item,n%3*56+28-26,n/3*38+42-18,52,36);
        item_name(item,name,sizeof(name));
        gfall_screen_centered_text(n%3*56+30,n/3*38+58+(n%3 == 1 ? 5 : 0),name,145);
    }
    c = cauldron_state();
    for (i = cells = 0; i < CAULDRON; i++) {
        const ObjectInfo *item;
        char name[32];

        if (!c->item[i]) { continue; }
        item = object_at(c->item[i]);
        if (!item) { continue; }
        paint_item_icon(item,(cells&1)*56+233-26,(cells>>1)*38+42-18,52,36);
        item_name(item,name,sizeof(name));
        gfall_screen_centered_text((cells&1)*56+236,(cells>>1)*40+48,name,145);
        cells++;
    }
}

/* The spell shop (spellshop_update, spellshop_draw_spell): SPBK01I0.IMG, the offered spells in the list, the selected one's icon, element, target and effects, and its price at 97,172. */
/* spellmaker_update (func_00037014): INFO01I0.IMG, each effect's name centred at y 30 + 32 a slot, the points, gold, price and spell points, the name, the chosen target and element and the icon; with a panel open MASK05I0.IMG over it and the effect's numbers in their boxes (func_00038911). */
void paint_maker(void)
{
    const Maker *maker;
    ImgPicture window, panel;
    char line[64];
    int i, k, type, sub, skill, shown;

    maker = maker_state();
    gfall_screen_cover_screen(0,0,0);
    if (page_img("INFO01I0.IMG",&window)) { gfall_screen_blit_ix(window.x,window.y,window.pixels,window.width,window.height,0); }
    for (i = 0; i < 3; i++) {
        type = maker->spell[i*2]; sub = maker->spell[i*2+1];
        if (type == 255) { continue; }
        if (sub != 255 && effect_sub_name(type,sub)) { log_format(line,sizeof(line),"%s %s",effect_name(type),effect_sub_name(type,sub)); }
        else { log_format(line,sizeof(line),"%s",effect_name(type)); }
        gfall_screen_centered_text(160,30+i*32,line,146);
    }
    log_format(line,sizeof(line),"%d",character_state()->magicka); gfall_screen_text_at(43,149,line);
    log_format(line,sizeof(line),"%d",character_state()->gold); gfall_screen_text_at(40,158,line);
    log_format(line,sizeof(line),"%d",maker_shown()); gfall_screen_text_at(59,167,line);
    log_format(line,sizeof(line),"%d",maker_spell_points()); gfall_screen_text_at(70,176,line);
    gfall_screen_text_at(60,185,(const char *)maker->spell+MAKER_NAME_AT);
    if (page_spell_masks) {
        k = maker->spell[7]; blit_stride(275,114+16*k,page_spell_masks+k*640,40,24,16);
        k = maker->spell[6]; blit_stride(299,114+16*k,page_spell_masks+k*640+24,40,16,16);
    }
    if (page_spell_icons && maker->spell[72] < MAKER_ICONS) {
        k = maker->spell[72]; blit_stride(288,94,page_spell_icons+(k/20)*16*320+(k%20)*16,320,16,16);
    }
    if (!maker->kind) { return; }
    if (page_img("MASK05I0.IMG",&panel)) { gfall_screen_blit_ix(panel.x,panel.y,panel.pixels,panel.width,panel.height,1); }
    skill = character_state()->skill[effect_school(maker->spell[maker->slot*2])];
    shown = (110-skill)*(short)(maker->spell[8+maker->slot*2] | (maker->spell[9+maker->slot*2] << 8))/100;
    log_format(line,sizeof(line),"%d",shown); gfall_screen_text_at(275,119,line);
    {
        static const int left[11] = {64, 104, 160, 64, 104, 160, 64, 104, 144, 184, 240};
        static const int top[11] = {94, 94, 94, 114, 114, 114, 134, 134, 134, 134, 134};

        for (k = 0; k < 11; k++) {
            if ((k < 3 && !(maker->kind & 1)) || (k >= 3 && k < 6 && !(maker->kind & 2)) || (k >= 6 && !(maker->kind & 4))) { continue; }
            gfall_screen_number_at(left[k]+12,top[k]+4,maker_value(k),1,0);
        }
    }
}

/* itemmaker_draw (func_000562A1): ITEM00I0.IMG; the current tab's strip of ITEM01I0.IMG at (175, 9 a tab + 6); the gold, the item's name, the gold cost and the points used of its limit; the item in its box; the left list's four rows; the powers' rows from x 10 and the side effects' from x 108, 7 pixels each, colour 146 and 193 for what a soul gave. */
void paint_item_maker(void)
{
    const Possessions *view;
    const ItemMaker *maker;
    const ObjectInfo *item;
    ImgPicture window;
    const df_u8 *tabs;
    df_u32 size, ids[4];
    ImRow rows[40];
    char line[48];
    int i, k, side, n, count;

    view = possessions_state();
    maker = itemmaker_state();
    gfall_screen_cover_screen(0,0,0);
    if (page_img("ITEM00I0.IMG",&window)) { gfall_screen_blit_ix(window.x,window.y,window.pixels,window.width,window.height,0); }
    tabs = page_file("ITEM01I0.IMG",&size);
    if (tabs && size >= 4u*729u && view->im_tab >= 0 && view->im_tab < 4) { blit_stride(175,view->im_tab*9+6,tabs+view->im_tab*729,81,81,9); }
    log_format(line,sizeof(line),"%d",character_state()->gold); gfall_screen_text_at(70,15,line);
    item = maker->item ? object_at(maker->item) : 0;
    if (item) {
        gfall_screen_text_at(51,3,item->name);
        log_format(line,sizeof(line),"%d",itemmaker_gold()); gfall_screen_text_at(63,27,line);
        log_format(line,sizeof(line),"%d/%d",itemmaker_points_used(),itemmaker_capacity(item->id)); gfall_screen_text_at(96,39,line);
        paint_item_icon(item,203,69,46,34);
    }
    count = possessions_im_range(view->im_scroll,ids,IM_ITEM_ROWS);
    for (i = 0; i < IM_ITEM_ROWS && view->im_scroll+i < count; i++) {
        static const int rowtop[4] = {50, 87, 124, 161};

        item = object_at(ids[i]);
        if (item) { paint_item_icon(item,265,rowtop[i]+1,46,33); }
    }
    for (side = 0; side < 2; side++) {
        n = possessions_im_rows(side,rows,40);
        for (k = 0; k < n; k++) {
            if (!rows[k].text[0]) { continue; }
            smallfont_draw(gfall_screen_font(),gfall_screen_pixels(),CANVAS_W,CANVAS_H,side ? 108 : 10,60+k*7,rows[k].soul ? 193 : 146,156,rows[k].text);
        }
    }
}

void paint_spellshop(void)
{
    const Possessions *view;
    const SpellDef *spell;
    ImgPicture window;
    char line[48];
    int i, at, x, y, length;

    view = possessions_state();
    gfall_screen_cover_screen(0,0,0);
    if (page_img("SPBK01I0.IMG",&window)) { gfall_screen_blit_ix(window.x,window.y,window.pixels,window.width,window.height,0); }
    for (i = 0; i < SPELL_ROWS && i+view->scroll[0] < view->shop_count; i++) {
        at = i+view->scroll[0];
        spell = spell_def(view->shop[at]);
        if (!spell) { continue; }
        if (at == view->selected) { gfall_screen_fill_box(27,30+i*9,111,9,150); }
        df_copy(line,spell->name,sizeof(line));
        for (length = 0; line[length]; length++) { }
        while (length && smallfont_width(gfall_screen_font(),line) > 109) { line[--length] = 0; }
        gfall_screen_text_at(28,30+i*9,line);
    }
    gfall_screen_fill_box(145,45,7,104,114);
    if (view->shop_count > SPELL_ROWS) {
        int height, top;

        height = 104*SPELL_ROWS/view->shop_count; top = 45+(104-height)*view->scroll[0]/(view->shop_count-SPELL_ROWS);
        gfall_screen_fill_box(145,top,7,height,146);
    }
    spell = spell_def(view->shop[view->selected]);
    if (!spell) { return; }
    gfall_screen_text_at(148,20,spell->name);
    if (page_spell_icons && spell->icon < 69) {
        x = (spell->icon%20)*16; y = (spell->icon/20)*16;
        blit_stride(172,32,page_spell_icons+y*320+x,320,16,16);
    }
    if (page_spell_masks && spell->target < 5 && spell->element < 5) {
        blit_stride(205,32,page_spell_masks+spell->target*640,40,24,16);
        blit_stride(246,32,page_spell_masks+spell->element*640+24,40,16,16);
    }
    for (i = 0; i < 3; i++) {
        if (spell->group[i] != 255) {
            gfall_screen_centered_text(219,63+i*38,spell_effect(spell->group[i],spell->sub[i]),145);
            gfall_screen_centered_text(219,75+i*38,effect_subtype(spell->group[i],spell->sub[i]),145);
        }
    }
    log_format(line,sizeof(line),"%d",spellshop_price(spell,holiday_today(game_state()->minutes,travel_region())));
    gfall_screen_text_at(97,172,line);
}
