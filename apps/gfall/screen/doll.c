#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/ui/screen.h"
#include "game/dagger/play/magic/itemmaker.h"

#include "engine/core/log.h"

#include "game/dagger/formats/texture.h"
#include "engine/core/prof.h"

#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "pages.h"
/*
 * The paper doll and the items' pictures (split from possessions.c on 2026-11-29): the doll's layers and its cache, an item's icon in a list cell, and the two animated marks a cell can
 * carry (a shop's coins over unpaid goods, the glint over an enchanted item).
 */
static df_u8 g_doll[110 * 184], g_doll_back[110 * 184];
/* What the doll in g_doll was made from (paint_doll): an FNV-1a hash of the worn items, the objects' serial, the race, sex, face and form. */
#define DOLL_KEY_SEED 2166136261u
#define DOLL_KEY_PRIME 16777619u
static df_u32 g_doll_key;
static int g_doll_made;

static void doll_layer(const df_u8 *pixels, int w, int h, int x, int y, int owner, int color_map, const CifFrame *head)
{
    int row, col, dx, dy, color;
    df_u8 *owners;
    owners = doll_owners();
    if (!pixels) { return; }
    for (row = 0; row < h; row++) {
        const df_u8 *head_row = 0;

        dy = y + row - 8;
        if (dy < 0 || dy >= 184) { continue; }
        if (head && y + row >= head->y && y + row < head->y + head->h) {
            head_row = head->pixels + (y + row - head->y) * head->w;
        }
        for (col = 0; col < w; col++) {
            dx = x + col - 200;
            color = pixels[row*w+col];
            if (!color || dx < 0 || dx >= 110) { continue; }
            if (head_row && x + col >= head->x && x + col < head->x + head->w && head_row[x + col - head->x]) { continue; }
            if (owner >= 0 && color == 255) {
                g_doll[dy*110+dx] = g_doll_back[dy*110+dx];
                owners[dy*110+dx] = 255;
            } else {
                g_doll[dy*110+dx] = (df_u8)item_ink(color_map,color);
                if (owner >= 0) { owners[dy*110+dx] = (df_u8)owner; }
            }
        }
    }
}

static void doll_img(const char *name)
{
    ImgPicture picture;
    if (page_img(name,&picture)) { doll_layer(picture.pixels,picture.width,picture.height,picture.x,picture.y,-1,-1,0); }
}

static int doll_item_image(const ObjectInfo *item, int slot)
{
    int image, file;
    image = item->inventory_image;
    if (item->group != 3) { return image; }
    /* paperdoll_add_item changes a temporary copy: gender archive, then hand.
     * Bow archives are shared; one-handed weapons have a second, right-hand
     * record. Keep the saved item and its inventory-list picture unchanged. */
    file = image >> 7;
    if (character_state()->female && file != 432 && file != 433) { image -= 128; }
    if (slot == 19 && !item_two_handed(item)) { image++; }
    return image;
}

typedef struct DollLayer { int slot, image, order; } DollLayer;

static void doll_insert(DollLayer *layers, int *count, int slot, int image, int order)
{
    int at;
    at = (*count)++;
    /* Equal layers precede existing entries in paperdoll_add_item. */
    while (at && layers[at-1].order >= order) { layers[at] = layers[at-1]; at--; }
    layers[at].slot = slot; layers[at].image = image; layers[at].order = order;
}

/* The paper doll of a vampire (curse_form 8): race 8's background, the birth race's body, VAMP00I0.CIF's head: frames 0..7 the women's, 8..15 the men's, one per birth race. */
#define VAMPIRE_FORM 8
#define VAMPIRE_BACKGROUND "SCBG08I0.IMG"
#define VAMPIRE_HEADS "VAMP00I0.CIF"
#define VAMPIRE_MALE_FRAMES 8
void paint_doll(int x, int y)
{
    const CareerRace *race;
    const ObjectInfo *item;
    const ItemDef *def;
    ImgPicture back;
    CifSet faces;
    const CifFrame *face = 0;
    Image *image;
    DollLayer layers[27];
    int i, n, slot, image_id, layer, cloak, px, py, have_faces, vampire;
    race = career_race(character_state()->race+1);
    /* The doll is put together from a dozen pictures, pixel by pixel through each item's colours: kept until what it shows changes (what is worn, an object, the face, the form), so a
     * repaint for the pointer's move only copies it. */
    {
        df_u32 key = DOLL_KEY_SEED;

        for (i = 0; i < EQUIP_SLOTS; i++) { key = (key ^ game_state()->equipped[i]) * DOLL_KEY_PRIME; }
        key = (key ^ object_serial()) * DOLL_KEY_PRIME;
        key = (key ^ (df_u32)character_state()->race) * DOLL_KEY_PRIME;
        key = (key ^ (df_u32)character_state()->female) * DOLL_KEY_PRIME;
        key = (key ^ (df_u32)character_state()->face) * DOLL_KEY_PRIME;
        key = (key ^ (df_u32)curse_form()) * DOLL_KEY_PRIME;
        if (g_doll_made && key == g_doll_key) { gfall_screen_blit_ix(x,y,g_doll,110,184,0); return; }
        g_doll_key = key; g_doll_made = 0;
    }
    /* A beast has its own picture, background and body in one, and wears nothing (docs/curses.md 7.3). */
    if (curse_beast()) {
        if (!page_img(curse_form() == 9 ? "WOLF00I0.IMG" : "BOAR00I0.IMG",&back) || back.width < 118 || back.height < 191) { return; }
        for (i = 0; i < 184; i++) { mem_copy(g_doll+i*110,back.pixels+(i+7)*back.width+8,110); }
        gfall_screen_blit_ix(x,y,g_doll,110,184,0);
        g_doll_made = 1;
        return;
    }
    /* A vampire is race 8: its own background (SCBG08I0), the birth race's body as it is, a VAMP00I0 head (the sex's eight, the birth race's) and the same worn items (paperdoll_draw, func_00058E15.c). */
    vampire = curse_form() == VAMPIRE_FORM;
    if (!race || !page_img(vampire ? VAMPIRE_BACKGROUND : race->background,&back) || back.width < 118 || back.height < 191) { return; }
    for (i = 0; i < 184; i++) { mem_copy(g_doll_back+i*110,back.pixels+(i+7)*back.width+8,110); }
    mem_copy(g_doll,g_doll_back,sizeof(g_doll));
    for (i = 0; i < (int)sizeof(g_doll); i++) { doll_owners()[i] = 255; }
    /* The body is drawn once, the race's first picture; what the player wears goes on it as layers (the second, "clothed" picture was drawn over it, so the worn clothes were painted twice). */
    doll_img(character_state()->female ? race->body_female : race->body_male);
    have_faces = page_cif(vampire ? VAMPIRE_HEADS : character_state()->female ? race->heads_female : race->heads_male,&faces);
    if (have_faces) {
        face = cif_frame(&faces,vampire ? (character_state()->female ? 0 : VAMPIRE_MALE_FRAMES)+character_state()->race : character_state()->face);
        if (face) { doll_layer(face->pixels,face->w,face->h,face->x,face->y,-1,-1,0); }
    }
    n = cloak = 0;
    for (i = 0; i < 27; i++) {
        item = object_at(game_state()->equipped[i]);
        if (!item || i < 12) { continue; }
        def = item_def(item->group,item->index);
        if (!def) { continue; }
        layer = def->draw_order;
        if (item->group == 3 && i == 21 && !item_two_handed(item)) { layer += 5; }
        doll_insert(layers,&n,i,doll_item_image(item,i),layer);
        if (!cloak && ((item->group == 6 && (item->index == 13 || item->index == 14)) ||
                       (item->group == 12 && (item->index == 9 || item->index == 10)))) {
            /* One cloak's first variant forms the back, below all equipment. */
            image_id = (item->inventory_image & ~127) | clothing_first(item->group,item->inventory_image & 127);
            doll_insert(layers,&n,i,image_id,0); cloak = 1;
        }
    }
    for (i = 0; i < n; i++) {
        const CifFrame *cover = 0;

        slot = layers[i].slot;
        item = object_at(game_state()->equipped[slot]);
        image_id = layers[i].image;
        image = page_texture(image_id >> 7,image_id & 127);
        if (!image || !texture_offset(image_id >> 7,image_id & 127,&px,&py)) { continue; }
        /* The suit's collar sits behind the head. Other gear keeps its Classic draw order. */
        if ((item->group == ITEM_GROUP_MENS_CLOTHING && item->index == MENS_KHAJIIT_SUIT) ||
            (item->group == ITEM_GROUP_WOMENS_CLOTHING && item->index == WOMENS_KHAJIIT_SUIT)) {
            cover = face;
        }
        doll_layer(image->index,image->width,image->height,px,py,slot,item->color,cover);
    }
    gfall_screen_blit_ix(x,y,g_doll,110,184,0);
    g_doll_made = 1;
}

void copy_art_rect(const ImgPicture *art, int x, int y, int w, int h)
{
    int row;
    if (!art->pixels || x < 0 || y < 0 || x+w > art->width || y+h > art->height) { return; }
    for (row = 0; row < h; row++) { mem_copy(gfall_screen_pixels()+(y+row)*320+x,art->pixels+(y+row)*art->width+x,w); }
}

void paint_item_icon(const ObjectInfo *item, int x, int y, int width, int height)
{
    const df_u8 *pixels;
    int src_w, src_h, w, h, row, col, color, color_map;

    if (item->group == ITEM_GROUP_TRANSPORT && item->index == 0) {
        /* Classic draws the Small Cart with the wagon icon from INVE16I0.CIF. */
        const CifFrame *wagon = cif_frame(&page_container_icons, 3);

        if (!wagon) { return; }
        pixels = wagon->pixels; src_w = wagon->w; src_h = wagon->h;
        color_map = 0;
    } else {
        const Image *image = page_texture(item->inventory_image >> 7, item->inventory_image & 127);

        if (!image) { return; }
        pixels = image->index; src_w = image->width; src_h = image->height;
        color_map = item->color;
    }
    w = src_w; h = src_h;
    size_fit(&w,&h,width,height);
    if (!w || !h) { return; }
    for (row = 0; row < h; row++) {
        for (col = 0; col < w; col++) {
            color = pixels[(row*src_h/h)*src_w+col*src_w/w];
            if (color && color != 255) { gfall_screen_put_px(x+(width-w)/2+col,y+(height-h)/2+row,item_ink(color_map,color)); }
        }
    }
}

/* Classic's eight coin frames (TEXTURE.380 record 6), drawn over unpaid goods. */
static int g_coin_now, g_coin_shown = -1, g_coin_visible;
static const Image *g_coin_mark;

static int coin_frame_now(void)
{
    int mhz = prof_mhz();

    return mhz > 0 ? (int)((prof_now() / ((df_u32)mhz * 80000u)) % 8u) : 0;
}

static void paint_coins(int x, int y)
{
    const Image *frame;
    int row, col, color, left, top;

    if (!g_coin_visible) {
        g_coin_visible = 1;
        g_coin_mark = page_texture_frame(380,6,g_coin_now);
    }
    frame = g_coin_mark;
    if (!frame || frame->width > 50 || frame->height > 37) { return; }
    left = x+(50-frame->width)/2; top = y+(37-frame->height)/2;
    for (row = 0; row < frame->height; row++) {
        for (col = 0; col < frame->width; col++) {
            color = frame->index[row*frame->width+col];
            if (color && color != 255) { gfall_screen_put_px(left+col,top+row,color); }
        }
    }
}

/* TEXTURE.380 record 5 has nine 51 x 39 frames. Crop it at the
 * list cell edges and scale it to the smaller accessory slots. */
static int g_enchant_visible, g_enchant_frame, g_enchant_shown = -1;
static const Image *g_enchant_mark;

#ifdef DF_HOST
static int g_enchant_test_frame = -1;
void seam_enchant_test_frame(int frame) { g_enchant_test_frame = frame; }
#endif

static int enchant_mark_frame(void)
{
    int mhz;

#ifdef DF_HOST
    if (g_enchant_test_frame >= 0) { return g_enchant_test_frame; }
#endif
    mhz = prof_mhz();
    return mhz > 0 ? (int)((prof_now() / ((df_u32)mhz * 80000u)) % 9u) : 0;
}

void paint_enchant_mark(int x, int y, int w, int h, int scale)
{
    const Image *mark;
    int row, col, sx, sy, color;

    if (!g_enchant_visible) {
        g_enchant_mark = page_texture_frame(380,5,g_enchant_frame);
        g_enchant_visible = 1;
    }
    mark = g_enchant_mark;
    if (!mark) { return; }
    for (row = 0; row < h; row++) {
        sy = scale ? row*mark->height/h : row+(mark->height-h)/2;
        if (sy < 0 || sy >= mark->height) { continue; }
        for (col = 0; col < w; col++) {
            sx = scale ? col*mark->width/w : col+(mark->width-w)/2;
            if (sx < 0 || sx >= mark->width) { continue; }
            color = mark->index[sy*mark->width+sx];
            if (color && color != 255) { gfall_screen_put_px(x+col,y+row,color); }
        }
    }
}

void paint_item_cell(const ObjectInfo *item, int x, int y, int for_sale)
{
    char line[32];
    /* The item first, its marks over it. Ours, on the user's word (2026-12-01): FALL.EXE draws the mark under the item's picture (item-enchantments-in-play.md), and a wide item hid its
     * coins and its glint. */
    paint_item_icon(item,x+2,y+2,46,33);
    if (item_enchanted(item->id)) { paint_enchant_mark(x,y,50,37,0); }
    if (for_sale) { paint_coins(x,y); }
    if (item_equipped(item->id) >= 0) { gfall_screen_outline(x,y,50,37,145); }
    if (item->count > 1 || item->group == 28) {
        log_format(line,sizeof(line),"%d",item->group == 28 ? item->value : item->count);
        gfall_screen_text_at(x+2,y+29,line);
    }
}

/* The marks' frames for this frame of the game: the coins turn only in a shop's Buy list, the glint only in the inventory. */
void item_marks_frame(int inventory, int buying)
{
    g_coin_now = buying ? coin_frame_now() : -1;
    g_enchant_frame = inventory ? enchant_mark_frame() : 0;
}

/* Whether the marks drawn at the last repaint still show the frames they should (a page with no mark on it always does). */
int item_marks_still(void)
{
    return (!g_coin_visible || g_coin_shown == g_coin_now) && (!g_enchant_visible || g_enchant_shown == g_enchant_frame);
}

/* A repaint is decided: the coins' frame shown is this one. Then, as the painting starts, no mark is on the page yet. */
void item_marks_note(void) { g_coin_shown = g_coin_now; }
void item_marks_clear(void)
{
    g_coin_visible = 0; g_coin_mark = 0;
    g_enchant_visible = 0; g_enchant_mark = 0; g_enchant_shown = g_enchant_frame;
}
