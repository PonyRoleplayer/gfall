#ifndef ENG_PIC_H
#define ENG_PIC_H

#include "engine/core/df.h"

/*
 * Pictures on the screen: a game's 2D pictures (Daggerfall's IMG and
 * CIF screens, the weapon's swing, the compass) drawn into a screen
 * rectangle. Read docs/pictures.md before editing.
 *
 * A picture is index pixels, row 0 at the top, under a palette of its
 * own (768 bytes, RGB). It goes on the card as P_8 and is drawn through
 * its palette. A cutout's index 0 is clear: its palette's entry 0 is the
 * key colour (PIC_KEY), which the card's chroma key drops; on a card
 * without the key it goes as ARGB 1555 instead, alpha-tested as sprites
 * are, twice the bytes. It is cut in square tiles of a
 * power of two, each its own texture, in a room on the card the game
 * sets (pic_set_room) and the place's pictures do without. The engine
 * keeps the tiles in memory, so they go back on the card with every
 * place.
 *
 * Draw a picture from gfx_set_under (under the HUD's text) or
 * gfx_set_extra (over it); the order of the calls is the order on the
 * screen. Coordinates are ui_string's: screen pixels from the lower
 * left, a rectangle given by its left and its top.
 *
 * A full colour picture (pic_load_565: a save's snapshot) is RGB 565
 * texels instead, opaque, no palette, 2 bytes a texel on the card, in
 * the same tiles and room.
 *
 * Plain C: the card is reached through PicOps, so hostcheck runs it.
 */

/* Pictures loaded at once, tiles among them, palettes among the opaque ones. */
#define PIC_MAX 64
#define PIC_TILES 1024
#define PIC_PALETTES 16
/* The largest picture's sides. */
#define PIC_SIDE_MAX 1024
/* The largest tile a card takes, and the smallest a thin strip is padded to. */
#define PIC_TILE_MAX 256
#define PIC_TILE_MIN 16
/* A cutout's key, its palette's entry 0: magenta, which no other entry is let land on. */
#define PIC_KEY 0xff00ffu
/* How a picture is drawn (PicOps.begin): through its palette, keyed through it, or alpha-tested 1555. */
enum {
    PIC_OPAQUE,
    PIC_KEYED,
    PIC_ALPHA
};
/* A tile's format on the card (PicOps.upload): P_8 indices, ARGB 1555, RGB 565. */
enum {
    PIC_FMT_P8,
    PIC_FMT_1555,
    PIC_FMT_565
};

/*
 * The room on the card for pictures, in KB, 0 (default) to 1024: a
 * viewer that draws none gives the place all of it. It is taken at the
 * next place (gfx_prepare), before the place's own pictures, so they
 * are budgeted to what is left. A picture that does not fit is kept
 * and not drawn, with a warning.
 */
void pic_set_room(int kb);
int pic_room(void);

/*
 * A picture of w x h (1..PIC_SIDE_MAX each), copied: the caller may free
 * its pixels and palette after. cutout: index 0 is clear. Returns its
 * id (1..PIC_MAX), 0 when there is no slot or memory; on the card now
 * when there is room, at the next place otherwise.
 */
int pic_load(const df_u8 *pixels, int w, int h, const df_u8 *rgb, int cutout);
/*
 * A full colour picture of w x h, RGB 565 pixels, row 0 at the top,
 * copied: opaque, drawn as it is. As pic_load otherwise: its id, a slot
 * of the same PIC_MAX. Its card bytes are twice a P_8 picture's: 160 x
 * 120 takes 40 KB of the room (pic_set_room).
 */
int pic_load_565(const df_u16 *pixels, int w, int h);
/*
 * Shrink a 565 picture into a smaller one: each pixel of out (w x h) the
 * mean of the source box it covers, sw x sh at src, stride bytes a row,
 * little-endian 565 as the card's frame buffer reads; the box's edges at
 * x * sw / w, so a size that does not divide still covers every source
 * pixel once. w and h 1..sw and 1..sh. 1, or 0 for a bad shape.
 */
int pic_box_565(const df_u8 *src, int sw, int sh, int stride, df_u16 *out, int w, int h);
/*
 * New pixels for a P_8 picture (pic_load), its size, palette and cutout
 * as loaded: each tile cut again and compared with what it holds, and
 * only those that changed sent again, into their own room. A screen
 * composed in memory that changes in a few places (a scrolled list, a
 * coin turning) costs those tiles, not the whole screen. The tiles sent
 * again, 0 when nothing changed; -1 for no such P_8 picture.
 */
int pic_update(int id, const df_u8 *pixels);
/*
 * A new palette for a P_8 picture (768 bytes, RGB, 8 bits a channel):
 * a movie's colours changing between frames. Only the table changes;
 * the card gets it once, at the picture's next draw, and the tiles stay
 * as they are (pic_update goes on working). A cutout's keeps the key
 * rules; a cutout on a card without the chroma key carries its colours
 * in its 1555 texels, so each of its tiles on the card is widened and
 * sent again. The tiles sent again (0 but for that cutout); -1 for no
 * such P_8 picture, or no palette slot free (the old one is kept).
 */
int pic_set_palette(int id, const df_u8 *rgb);
void pic_free(int id);
/* Its size; 0 for an id not loaded. */
int pic_size(int id, int *w, int *h);
/*
 * A picture as a model's texture (gfx_model_view): 1 and its card handle
 * when it is opaque, one square tile of a power of two (at most
 * PIC_TILE_MAX) and on the card, its palette sent to the card (P_8) as a
 * draw would. 0 otherwise: load a model's picture as such a square, as
 * the level's are sent (stretched or tiled to it).
 */
int pic_texture(int id, df_u32 *handle);
/* The whole picture into the rectangle w x h whose top left is x, top. */
void pic_draw(int id, int x, int top, int w, int h);
/*
 * Part of it, sx, sy (from its top left), sw x sh, into the rectangle,
 * at opacity alpha 0..255 (255 is opaque, no blend): a frame of a
 * sheet, a strip of the compass, a fade.
 */
void pic_draw_part(int id, int sx, int sy, int sw, int sh, int x, int top, int w, int h,
                   int alpha);
/* Pictures loaded, tiles on the card, the card bytes they use, the room's bytes. */
void pic_stats(int *pics, int *tiles_on, df_u32 *used, df_u32 *room);

/*
 * The card's side, for gfx.c and the host test. Each tile is a square
 * of side, one level: P_8 indices, ARGB 1555 little-endian (a cutout on
 * a card without the chroma key), or RGB 565 little-endian (a full
 * colour picture).
 */
typedef struct PicOps {
    /* The card's bytes for a tile; wide: 2 bytes a texel (1555 or 565). */
    df_u32 (*bytes)(int side, int wide);
    /* Send a tile to addr in format (PIC_FMT_P8, _1555, _565); its handle. 0 when it failed. */
    int (*upload)(const df_u8 *texels, int side, int format, df_u32 addr, df_u32 *handle);
    void (*release)(df_u32 handle);
    /*
     * A draw: its state on (how: PIC_OPAQUE, PIC_KEYED, PIC_ALPHA), its
     * palette (not for PIC_ALPHA), quads, off. The palette's id is a key,
     * 0 or more: its slot (0..PIC_PALETTES-1) and the slot's version, so
     * the same key is the same table, and the card need send a table only
     * when the key is not the one it holds.
     */
    void (*begin)(int how, int alpha);
    void (*palette)(int id, const df_u32 *table);
    /* A tile's part: screen left, top, right, bottom; texel s, t (0..256 across the tile) at those edges. */
    void (*quad)(df_u32 handle, float x0, float y0, float x1, float y1,
                 float s0, float t0, float s1, float t1);
    void (*end)(void);
    /* 1: the card has the chroma key, and a cutout goes as P_8 keyed. */
    int chroma;
} PicOps;

/*
 * The card was emptied and its room for pictures is lo..hi (both 0:
 * none): every picture goes back on it, as many as fit. gfx_prepare.
 */
void pic_begin(df_u32 lo, df_u32 hi, const PicOps *ops);
/* The card is gone: no picture is on it. gfx_shutdown. */
void pic_end(void);

#endif
