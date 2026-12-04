#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/ui/screen.h"
#include "game/dagger/play/cheats.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "callbacks.h"

#include "engine/core/log.h"

#include "game/dagger/tables/datedefs.h"

#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "game/dagger/play/items/ground.h"
#include "pages.h"
/*
 * The pages of what the player has and is (split from possessions.c on 2026-11-29): the bank, the inventory (and a shop's lists over it), the character sheet with its skill list, and
 * the spellbook. The controllers own input and records (play/items/possessions); these paint the original's assets.
 */
/* The bank (bank_draw, src/hand/func_0006BA50.c): BANK00I0.IMG at its place, the balance, the gold carried, and a loan with its date. */
void paint_bank(void)
{
    ImgPicture window;
    const BankAccount *account;
    char line[80];

    gfall_screen_cover_screen(0,0,0);
    if (page_img("BANK00I0.IMG",&window)) { gfall_screen_blit_ix(window.x,window.y,window.pixels,window.width,window.height,0); }
    account = &bank_state()->account[possessions_state()->bank_region];
    log_format(line,sizeof(line),"%d",account->balance); gfall_screen_text_at(197,19,line);
    log_format(line,sizeof(line),"%d",gold_total()); gfall_screen_text_at(203,29,line);
    if (account->loan_due) {
        log_format(line,sizeof(line),"%d",account->loan_owed); gfall_screen_text_at(143,39,line);
        date_text(account->loan_due,line,sizeof(line)); gfall_screen_text_at(119,49,line);
    }
    if (possessions_state()->prompt == PROMPT_AMOUNT) {
        log_format(line,sizeof(line),"%s_",possessions_state()->input); gfall_screen_text_at(157,152,line);
    }
    if (possessions_state()->prompt == PROMPT_LIST && possessions_state()->list_ships) {
        /* bank_draw_ship_list: BANK01I0 (225 x 129 at 48,15) over the screen, the prices at x 52, seven pixels a row from y 38; the ship under the pointer turns in the window on the right (ship.c). */
        ImgPicture panel;
        int row;

        if (page_img("BANK01I0.IMG",&panel)) { gfall_screen_blit_ix(panel.x,panel.y,panel.pixels,panel.width,panel.height,0); }
        for (row = 0; row < possessions_state()->list_count; row++) {
            gfall_screen_text_at(52,38+7*row,possessions_state()->list[row]);
            if (row == possessions_state()->list_hover) { gfall_screen_outline(50,37+7*row,108,9,145); }
        }
    }
}

void paint_inventory(void)
{
    const Possessions *view;
    const ObjectInfo *item, *container;
    const CifFrame *icon;
    df_u32 rows[4];
    static const int tab_x[4] = {0,93,163,255}, tab_w[4] = {92,69,91,65};
    static const int action_y[4] = {36,58,80,103};
    char line[64];
    int side, n, i, x;
    view = possessions_state();
    gfall_screen_cover_screen(page_art[0].pixels,page_art[0].width,page_art[0].height);
    copy_art_rect(&page_art[1],tab_x[view->tab],0,tab_w[view->tab],10);
    if (view->trade) {
        /* inventory_draw: the shop's column (INVE08/10/12), the lit button of the current action, then the doll. */
        ImgPicture column, lit;
        static const int lit_top[4] = {0, 0, 0, 0};
        char file[16];
        int top, act;

        (void)lit_top;
        log_format(file,sizeof(file),"INVE%02dI0.IMG",view->trade*2+6);
        if (page_img(file,&column)) { gfall_screen_blit_ix(column.x,column.y,column.pixels,column.width,column.height,0); }
        log_format(file,sizeof(file),"INVE%02dI0.IMG",view->trade*2+7);
        /* Info is the second button of every column, Select the third (inv_mode_buttons). */
        act = view->action == ITEM_INFO ? 36 : 58;
        if (page_img(file,&lit)) {
            for (top = act; top <= act+13; top++) {
                int col;
                for (col = 226; col <= 256; col++) {
                    int sx, sy;
                    sx = col-lit.x; sy = top-lit.y;
                    if (sx >= 0 && sx < lit.width && sy >= 0 && sy < lit.height) { gfall_screen_put_px(col,top,lit.pixels[sy*lit.width+sx]); }
                }
            }
        }
    } else {
        copy_art_rect(&page_art[1],226,action_y[view->action],31,14);
    }
    paint_doll(49,13);
    if (view->trade) {
        ImgPicture cost;
        char total[16];

        if (page_img("SHOP00I0.IMG",&cost)) { gfall_screen_blit_ix(cost.x,cost.y,cost.pixels,cost.width,cost.height,0); }
        log_format(total,sizeof(total),"%d",view->price);
        gfall_screen_text_at(77,15,total);
        log_format(total,sizeof(total),"%d",character_state()->gold);
        gfall_screen_text_at(107,15,total);
    }
    for (i = 0; i < 12; i++) {
        item = object_at(game_state()->equipped[i]);
        if (item) {
            int left, top;

            left = i%2*23; top = 10+i/2*31;
            paint_item_icon(item,left,top,22,21);
            if (item_enchanted(item->id)) { paint_enchant_mark(left,top,22,21,1); }
        }
    }
    {
        static const int armor_x[7] = {120,70,130,60,55,60,70};
        static const int armor_y[7] = {24,50,50,70,100,120,180};
        for (i = 0; i < 7; i++) { gfall_screen_number_at(armor_x[i],armor_y[i],inventory_armor(i),0,0); }
    }
    /* The right header is the original slot 32, x 261..319 and y 10..47. Reserve its lower strip for weight. */
    container = object_at(view->remote);
    icon = cif_frame(&page_container_icons,container && !GROUND_PILE_KEY(container->thing_key) ? 5 : 2);
    if (icon) {
        int w = icon->w, h = icon->h;

        size_fit(&w,&h,55,24);
        for (i = 0; i < h; i++) {
            int col;

            for (col = 0; col < w; col++) {
                int color = icon->pixels[(i*icon->h/h)*icon->w+col*icon->w/w];

                if (color && color != 255) { gfall_screen_put_px(261+(59-w)/2+col,11+(24-h)/2+i,color); }
            }
        }
    }
    for (side = 0; side < 2; side++) {
        x = side ? 270 : 172;
        n = possessions_inventory_rows(side,view->scroll[side],rows,INVENTORY_ROWS);
        for (i = 0; i < INVENTORY_ROWS && view->scroll[side]+i < n; i++) {
            item = object_at(rows[i]);
            paint_item_cell(item,x,48+i*38,view->trade == MARKET_BUY && (side || (item->flags & ITEM_UNPAID)));
            /* inv_draw_item_cell: a thing in repair says "DONE" or the days left, at the cell's corner (func_000934F6.c 89..99; FALL.EXE's two strings). */
            if (side && view->trade == MARKET_REPAIR && market_in_repair(item)) {
                int days = market_repair_days(item);

                if (days) { log_format(line,sizeof(line),"%d days",days); } else { log_format(line,sizeof(line),"DONE"); }
                gfall_screen_text_at(x+3,48+i*38+2,line);
            }
        }
        {
            char weight[24];
            weight_text(inventory_weight(side ? view->remote : game_state()->inventory_id),weight,sizeof(weight));
            log_format(line,sizeof(line),"%s kg",weight);
        }
        gfall_screen_centered_text(side ? 290 : x+22,36,line,145);
    }
    if (!view->trade) {
        log_format(line,sizeof(line),"%d",character_state()->gold);
        gfall_screen_centered_text(240,151,line,145);
    }
}

static int skill_in_career(int skill)
{
    const ClassInfo *career;
    int i;
    career = &game_state()->career;
    for (i = 0; i < 3; i++) { if (career->primary[i] == skill || career->major[i] == skill) { return 1; } }
    for (i = 0; i < 6; i++) { if (career->minor[i] == skill) { return 1; } }
    return 0;
}

static void paint_skill_list(void)
{
    const Possessions *view;
    const ClassInfo *career;
    const char *name;
    static const char *title[] = {"Primary Skills","Major Skills","Minor Skills","Miscellaneous Skills"};
    int i, skill, n, shown;
    char line[64];
    view = possessions_state(); career = &game_state()->career;
    gfall_screen_lay_paper(2,2,9,9);
    gfall_screen_centered_text(100,12,title[view->skill_group],145);
    shown = n = 0;
    for (i = 0; i < (view->skill_group == 0 || view->skill_group == 1 ? 3 : view->skill_group == 2 ? 6 : SKILLS); i++) {
        skill = view->skill_group == 0 ? career->primary[i] : view->skill_group == 1 ? career->major[i] :
                view->skill_group == 2 ? career->minor[i] : i;
        if (view->skill_group == SKILL_GROUP_MISC && skill_in_career(skill)) { continue; }
        if (n++ < view->skill_scroll || shown >= SKILL_ROWS) { continue; }
        name = skill_name(skill);
        log_format(line,sizeof(line),"%s: %d%%",name,character_state()->skill[skill]);
        smallfont_draw(gfall_screen_font(),gfall_screen_pixels(),CANVAS_W,CANVAS_H,14,27+shown*9,
                       progress_raised(skill) ? 146 : 145,-1,line); shown++;
    }
}

void paint_character_sheet(void)
{
    const CharacterState *who;
    char line[80];
    int i;
    who = character_state();
    gfall_screen_cover_screen(page_art[2].pixels,page_art[2].width,page_art[2].height);
    paint_doll(200,8);
    gfall_screen_text_at(41,4,who->name); gfall_screen_text_at(41,14,race_name(who->race)); gfall_screen_text_at(46,24,game_state()->career.name);
    gfall_screen_number_at(45,34,who->level,0,0); gfall_screen_number_at(39,44,who->gold,0,0);
    log_format(line,sizeof(line),"%d/%d",who->fatigue>>6,who->attribute[ATTR_STR]+who->attribute[ATTR_END]);
    gfall_screen_centered_text(77,54,line,145);
    log_format(line,sizeof(line),"%d/%d",who->health,who->max_health); gfall_screen_centered_text(72,64,line,145);
    log_format(line,sizeof(line),"%d/%d",inventory_pack_weight()/4,inventory_capacity()); gfall_screen_text_at(91,74,line);
    for (i = 0; i < ATTRS; i++) { gfall_screen_number_at(155,17+i*24,who->attribute[i],1,0); }
    if (progress_state()->active) {
        i = possessions_state()->selected;
        if (i < 0 || i >= ATTRS) { i = 0; }
        gfall_screen_attribute_arrows(176,5+i*24);
        gfall_screen_number_at(183,5+i*24+14-gfall_screen_font()->height,progress_state()->points,1,0);
    }
    if (possessions_state()->skill_group >= 0) { paint_skill_list(); }
}

void paint_spellbook(void)
{
    const Possessions *view;
    const SpellDef *spell;
    const ObjectInfo *owned;
    df_u32 ids[SPELLBOOK_MOST];
    int count, i, selected, x, y, at, top, height, length;
    char line[48];
    view = possessions_state();
    if (view->underlay == VIEW_INVENTORY) { paint_inventory(); }
    else if (view->underlay == VIEW_SHEET) { paint_character_sheet(); }
    else { gfall_screen_cover_screen(0,0,0); }
    gfall_screen_blit_ix(page_art[4].x,page_art[4].y,page_art[4].pixels,page_art[4].width,page_art[4].height,0);
    count = spell_rows(view->book,ids,SPELLBOOK_MOST);
    selected = view->selected < count ? view->selected : count-1;
    for (i = 0; i < SPELL_ROWS && i+view->scroll[0] < count; i++) {
        at = i+view->scroll[0];
        if (at == selected) { gfall_screen_fill_box(27,30+i*9,111,9,150); }
        df_copy(line,object_at(ids[at])->name,sizeof(line));
        for (length = 0; line[length]; length++) { }
        while (length && smallfont_width(gfall_screen_font(),line) > 109) { line[--length] = 0; }
        gfall_screen_text_at(28,30+i*9,line);
    }
    spell_scrollbar(&top,&height);
    gfall_screen_fill_box(145,45,7,104,114); gfall_screen_fill_box(145,top,7,height,146);
    if (selected < 0) { return; }
    spell = spell_def(object_at(ids[selected])->index);
    owned = object_at(ids[selected]);
    if (!spell) { return; }
    gfall_screen_text_at(148,20,owned->name);
    log_format(line,sizeof(line),"Cost: %d",magicka_cost(spell_cost(spell,character_state()))); gfall_screen_text_at(155,166,line);
    log_format(line,sizeof(line),"%d/%d",character_state()->magicka,character_state()->max_magicka); gfall_screen_text_at(239,20,line);
    if (page_spell_icons && owned->spell_icon < 69) {
        x = (owned->spell_icon%20)*16; y = (owned->spell_icon/20)*16;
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
}
