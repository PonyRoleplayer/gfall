#ifndef DF_GLIDE_WRAP_H
#define DF_GLIDE_WRAP_H

#include "engine/core/df.h"

/*
 * The only Glide entry points the rest of the renderer calls. What each
 * state costs the card and the CPU, and why it is set the way it is, is
 * docs/glide.md.
 */

/*
 * Most corners glide_polygon takes: an ARCH3D face of up to 24 points
 * (every point is kept, see arch3d.c), clipped by 6 planes, plus slack.
 */
#define GLIDE_POLY_MAX 32

typedef struct DrawVert {
    float x, y;
    float oow, ooz;
    float sow, tow;
    float r, g, b;
} DrawVert;

/*
 * Opens the card in the mode glide_want_mode asked for, or 640 x 480 if
 * none was or the card refused it, and sets the view (df_set_view) to
 * the mode it got.
 */
int glide_open(void *hwnd);
/* The mode for the next glide_open: w x h, one of glide_mode's or the hidden 640 x 400 probe; any other is 640 x 480. */
void glide_want_mode(int w, int h);
/*
 * The modes this card can be asked for, smallest first: 512 x 384 and
 * 640 x 480 on every board; 800 x 600 once glide_open has found one with
 * 4 MB of frame buffer; 320 x 240 and 400 x 300 once it has found one
 * that is neither an SST-1 nor a Voodoo 2, which have no timing for them.
 */
int glide_mode_count(void);
int glide_mode(int i, int *w, int *h);
void glide_close(void);
const char *glide_error(void);
void glide_clear(void);
/* Clear and fog colour. 0,0,0 until a viewer sets its own. */
void glide_background(int r, int g, int b);
/*
 * While on, the clear and the fog take this colour instead of the
 * background: an outdoor place's horizon. Off goes back to the
 * background. Sends the fog colour only when it changes.
 */
void glide_sky_color(int on, int r, int g, int b);
/*
 * Distance fog. 1 uses the table built at open. 0 is GR_FOG_DISABLE.
 * Default is on. Safe before glide_open; the next open obeys it.
 */
void glide_fog(int on);
int glide_fog_on(void);
/* Eye-space distances where the table is clear and where it is solid. */
void glide_fog_range(float near_z, float far_z);
void glide_swap(void);
/*
 * 1 is the W-buffer (default): depth from 1/w, about distance / 4096
 * apart at any range. 0 is the Z-buffer on camera_project's ooz. Takes
 * effect on the next clear.
 */
void glide_set_wbuffer(int on);
int glide_wbuffer(void);
/* 1 sends polygons as one planar polygon when the DLL has it (default). */
void glide_set_planar(int on);
/* 1 when polygons really go planar: on, and the DLL exports it. */
int glide_planar(void);
/* 1 waits for the retrace on each swap (default), 0 swaps at once. */
void glide_set_vsync(int on);
int glide_vsync(void);
/*
 * Swaps the card may hold queued after one is sent, 0..3: 1 (default)
 * lets the CPU make one frame while the card draws the last, so the
 * mouse is at most a frame behind the queue; 3 is the driver's depth,
 * no wait. Needs grBufferNumPending, else nothing waits.
 */
/*
 * Alt-Tab: 0 gives the monitor back to the desktop's card through the
 * Voodoo's pass-through (grSstControl), 1 takes it again; the card's
 * memory and state are kept. Nothing without grSstControl.
 */
void glide_activate(int on);
void glide_set_swap_ahead(int n);
int glide_swap_ahead(void);
/* Logs the DLL's board, TMU, mode, and texture room at this level. */
void glide_report(int level);
/*
 * Copy the 640x480 front buffer into dst, 16-bit 565, stride in bytes.
 * Writes that picture back to the back buffer. 0 if the driver has no
 * linear frame buffer entry, or the copy fails.
 */
int glide_lfb_read(void *dst, int stride_bytes);
int glide_lfb_write(const void *src, int stride_bytes);
void glide_triangle(const DrawVert *a, const DrawVert *b, const DrawVert *c);
/* A convex planar polygon of 3..GLIDE_POLY_MAX corners, in order. */
void glide_polygon(const DrawVert *v, int n);
void glide_line(const DrawVert *a, const DrawVert *b);
int glide_palette(const df_u8 *r, const df_u8 *g, const df_u8 *b);
/*
 * A picture's palette on TMU0 (pic.c): table is 0xRRGGBB, id its key
 * (a slot and its version: the same key, the same table), sent only
 * when another palette is on. glide_level_palette puts the
 * level's back, only if it was replaced; draw_frame calls it after the
 * game's overlays.
 */
void glide_pic_palette(int id, const df_u32 *table);
void glide_level_palette(void);
/*
 * The chroma key (docs/pictures.md): 1 when the DLL has it. glide_chroma(1,
 * rgb) drops every pixel whose colour out of the colour combine is rgb
 * (0xRRGGBB); 0 turns it off.
 */
int glide_chroma_ok(void);
void glide_chroma(int on, df_u32 rgb);
/*
 * cutout uploads GR_TEXFMT_ARGB_1555. Index 0 is transparent.
 * pr/pg/pb are the 256-entry palette and are used only for a cutout.
 */
/* Bytes still free on TMU0, from the upload cursor to grTexMaxAddress. */
df_u32 glide_tex_free(void);
/*
 * A room of bytes on TMU0 past everything uploaded, within one 2 MB
 * half; the upload cursor moves past it. Its owner places textures in
 * it with glide_upload_chain: the screen's pictures (pic.c). 0 when it
 * does not fit.
 */
int glide_tex_take(df_u32 bytes, df_u32 *lo);
/*
 * Debug: let TMU0 hold at most kb KB, as a smaller card would; 0 is the
 * card's own. Takes effect for the next uploads: send the level again
 * (gfx_set_texcap does). glide_tex_card is the card's own size in KB.
 */
void glide_set_tex_cap(df_u32 kb);
df_u32 glide_tex_cap(void);
df_u32 glide_tex_card(void);
/*
 * A square picture, side 1..256, through mip_build: its first level is
 * drop levels below full size, and chain adds the smaller levels down
 * to 1 x 1. handle receives the upload's id for glide_bind. A cutout's
 * transparent texels take their neighbours' colour, so filtering does
 * not darken the edge.
 */
int glide_upload(const df_u8 *pixels, int side, int cutout, int drop, int chain,
                 const df_u8 *pr, const df_u8 *pg, const df_u8 *pb, df_u32 *handle);
/* A square RGB 565 picture, one level, not mipmapped: the light falloff. */
int glide_upload_565(const df_u16 *pixels, int side, df_u32 *handle);
/* Bytes a texture whose first level is side takes, with the 8-byte pad. */
int glide_texture_bytes(int side, int cutout, int chain, df_u32 *bytes);
/* Forget every upload: the next one starts at the bottom of TMU0. */
void glide_tex_reset(void);
/*
 * 1 (default) is GR_MIPMAP_NEAREST, and texcache uploads chains. The
 * mode changes at once; textures already on the card keep their levels
 * until they are uploaded again (gfx_set_mipmap does that).
 */
void glide_set_mipmap(int on);
int glide_mipmap(void);
/*
 * Remember the upload pointer. glide_rewind drops every map uploaded
 * after the mark so a nearer set can reuse that part of the card.
 * The small copies and the font stay put.
 */
void glide_mark(void);
void glide_rewind(void);
/* Bytes free after the mark, with a pad so a map is not packed to the edge. */
df_u32 glide_detail_room(void);
/* A handle from glide_upload. Binding the texture already bound is free. */
void glide_bind(df_u32 handle);
/*
 * A state left on between draws, for a run of the screen's pictures
 * (docs/pictures.md, Batching): after a draw the caller holds its state
 * with its release instead of putting the card back. The next call
 * into the glide files, any but glide_pic_quad, glide_pic_palette, glide_held
 * and glide_hold with the same release, calls release first. glide_held
 * says whether release's state is still on; glide_settle releases now.
 */
void glide_hold(void (*release)(void));
int glide_held(void (*release)(void));
void glide_settle(void);
/* A held picture's quad: bound and drawn without settling. */
void glide_pic_quad(df_u32 handle, const DrawVert *v, int n);
/*
 * Sprites and text take alpha from the texture and keep a texel past
 * half. Models use a constant alpha: no alpha travels with a triangle.
 */
void glide_sprite_alpha(int on);
/* Untextured iterated colour, drawn over the frame. on 0 restores the room. */
void glide_overlay(int on);
/* Same as overlay, at about 75% opacity, so the frame shows through. */
void glide_plate(int on);
/* Untextured colour at an explicit opacity, 0..255. 0 restores the room. */
void glide_dim(int on, int alpha);
/*
 * Blend at opacity 0..255, held in the constant colour, not in the
 * vertices. texture nonzero multiplies the texture alpha by it, for a
 * fading glyph. texture zero uses it alone, for flat glyphs. A negative
 * alpha turns blending off.
 */
void glide_opacity(int alpha, int texture);
/* Textured screen quads, point sampled, drawn over the frame. */
/* Textures point sampled (1) or bilinear (0, the default): sprites drawn crisp. */
void glide_point_sample(int on);
void glide_ui(int on);
/* Untextured iterated colour with the room's depth test left alone. */
void glide_flat(int on);
/* Untextured colour that writes its depth over whatever is there: a rectangle cleared. 0 restores the room. */
void glide_flat_reset(int on);
/*
 * The light the scene is drawn in, 0xRRGGBB, held in the constant
 * colour. White (default) draws textures as they are. Set white again
 * before drawing the HUD.
 */
void glide_tint(df_u32 rgb);
df_u32 glide_tinted(void);
/*
 * The light decal pass: dst + dst * texture * tint, no depth write, no
 * fog, clamped. Set the tint first: white indoors, the lamps' level
 * outdoors.
 */
void glide_decal(int on);
/*
 * A square P_8 picture of one level, drawn through the palette on TMU0
 * at the time: the sky's tiles. glide_replace sends new texels of the
 * same shape to the same place on the card.
 */
int glide_upload_p8(const df_u8 *pixels, int side, df_u32 *handle);
/*
 * The font sheet: ink (nonzero) or clear, ALPHA_INTENSITY_44, one byte a
 * texel, white; draw it with the ink's colour as the tint.
 */
int glide_upload_ai44(const df_u8 *ink, int side, df_u32 *handle);
int glide_replace(df_u32 handle, const df_u8 *pixels);
/*
 * The sky pass: rgb (768 bytes) on TMU0 as the palette, no depth test,
 * no fog, clamped, the texture times tint (0xffffff: as it is; a game's
 * tint, docs/daylight.md). Off puts the level's palette and the state back.
 */
void glide_sky(int on, const df_u8 *rgb, df_u32 tint);
/*
 * A streamed world's pictures (docs/streaming.md): the card's room past
 * everything uploaded so far, lo to hi; a chain already built (levels,
 * every level from side down, largest first, as mip_build writes it)
 * sent from level drop at addr, into a record of its own; and a record
 * given back. The caller owns the room: these never move g_addr.
 */
void glide_tex_range(df_u32 *lo, df_u32 *hi);
int glide_upload_chain(const df_u8 *levels, int side, int cutout, int chain, int drop,
                       df_u32 addr, df_u32 *handle);
/*
 * One level of RGB 565 at addr, little-endian, 2 bytes a texel as 1555
 * takes (glide_texture_bytes with cutout 1 is its size): a game's full
 * colour picture (pic.c, a save's snapshot).
 */
int glide_upload_565_at(const df_u8 *texels, int side, df_u32 addr, df_u32 *handle);
void glide_release(df_u32 handle);
/*
 * The windows' night pass: the palette on TMU0 black but for MIP_GLASS,
 * which is rgb (0xRRGGBB); the texture times the constant colour, added
 * onto the frame (ONE, ONE); the depth test passing on equal, so the
 * same face drawn again lands on itself; no depth write, no fog. Off
 * puts the level's palette and the scene's state back.
 */
void glide_glow(int on, df_u32 rgb);
/*
 * The level palette's glass entry (MIP_GLASS), 0xRRGGBB: what a window's
 * glass shows in the walls' own pass, shaded as the wall is. Black but
 * outdoors by day, when it is the daylight's blue-grey (docs/daylight.md,
 * Windows): by day the glass costs no pass of its own. Sent to the card
 * only when it changes, kept across a new level palette.
 */
void glide_glass(df_u32 rgb);
/*
 * The water's surface (docs/water.md): rgb (0xRRGGBB) at alpha 0..255
 * from the constant colour alone, no texel and no vertex colour; blended
 * over the frame, depth tested but not written, fogged as the scene is.
 * Off puts the scene's state back.
 */
void glide_water(int on, df_u32 rgb, int alpha);
/*
 * The same surface with a picture (docs/water.md, Water that moves): the texture times the constant's colour, the constant's alpha, the
 * picture's handle bound (a 565 from glide_upload_565). glide_water(0, ...) puts the scene's state back after either.
 */
void glide_water_tex(df_u32 handle, df_u32 rgb, int alpha);
/*
 * Blob shadows (docs/sprites.md, Blob shadows): the frame multiplied by the bound picture (white keeps it, grey darkens it), clamped
 * addressing, depth tested but not written, no fog (Glide fogs before the blend: a far disc would come out the fog's colour, lighter, not
 * darker). Off puts the scene's state back. glide_shadow_strength takes the picture toward white by 1 - strength (0..1), for the next
 * quads: what the fog and the height leave of a shadow, one constant register a quad.
 */
void glide_shadow(int on);
void glide_shadow_strength(float strength);

#endif
