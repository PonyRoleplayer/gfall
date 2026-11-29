/*
 * The card's texture memory (docs/glide.md, Textures, Mipmaps): the
 * palettes, the slots and their addresses on TMU0, the mark a place's
 * pictures rewind to, and each upload (P_8, 565, AI44, a mip chain, a
 * picture replaced or released). The bind before a draw is glidedraw.c's.
 */

#include "engine/gfx/glide_internal.h"
/* The level palette's glass entry (MIP_GLASS), glide_glass: black but outdoors by day. */
static FxU32 g_glass_rgb;

GpuSlot gld_tex[GPU_SLOTS];

static int lod_of(int n, GrLOD_t *lod)
{
    switch (n) {
    case 256: *lod = GR_LOD_256; return 1;
    case 128: *lod = GR_LOD_128; return 1;
    case 64: *lod = GR_LOD_64; return 1;
    case 32: *lod = GR_LOD_32; return 1;
    case 16: *lod = GR_LOD_16; return 1;
    case 8: *lod = GR_LOD_8; return 1;
    case 4: *lod = GR_LOD_4; return 1;
    case 2: *lod = GR_LOD_2; return 1;
    case 1: *lod = GR_LOD_1; return 1;
    default: return 0;
    }
}

static int aspect_of(int w, int h, GrAspectRatio_t *aspect)
{
    int ratio;

    if (w == h) {
        *aspect = GR_ASPECT_1x1;
        return 1;
    }
    if (w > h) {
        if (h == 0 || (w % h) != 0) {
            return 0;
        }
        ratio = w / h;
        if (ratio == 2) { *aspect = GR_ASPECT_2x1; return 1; }
        if (ratio == 4) { *aspect = GR_ASPECT_4x1; return 1; }
        if (ratio == 8) { *aspect = GR_ASPECT_8x1; return 1; }
        return 0;
    }
    if (w == 0 || (h % w) != 0) {
        return 0;
    }
    ratio = h / w;
    if (ratio == 2) { *aspect = GR_ASPECT_1x2; return 1; }
    if (ratio == 4) { *aspect = GR_ASPECT_1x4; return 1; }
    if (ratio == 8) { *aspect = GR_ASPECT_1x8; return 1; }
    return 0;
}

const char *glide_error(void)
{
    SETTLE;
    return gld_why;
}

void glide_set_tex_cap(df_u32 kb)
{
    SETTLE;
    df_u32 lo;

    gld_tex_cap = kb * 1024u;
    if (!gld_opened) {
        return;
    }
    lo = gld_api.tex_min(GR_TMU0);
    gld_addr_max = gld_addr_card;
    if (gld_tex_cap > 0u && lo + gld_tex_cap < gld_addr_card) {
        gld_addr_max = lo + gld_tex_cap;
    }
}

df_u32 glide_tex_cap(void)
{
    SETTLE;
    return gld_tex_cap / 1024u;
}

df_u32 glide_tex_card(void)
{
    SETTLE;
    if (!gld_opened) {
        return 0;
    }
    return (gld_addr_card - gld_api.tex_min(GR_TMU0)) / 1024u;
}

int glide_palette(const df_u8 *r, const df_u8 *g, const df_u8 *b)
{
    SETTLE;
    FxU32 pal[256];
    int i;

    if (!gld_opened) {
        gld_why = "palette before open";
        return 0;
    }
    /*
     * grTexDownloadTable keeps the low 24 bits and writes them straight
     * into the palette. That is 8-bit RGB, red in bits 16..23.
     * A 565 pack lands in the blue and green bytes only, so the room
     * comes out cyan.
     */
    for (i = 0; i < 256; i++) {
        pal[i] = ((FxU32)r[i] << 16) | ((FxU32)g[i] << 8) | (FxU32)b[i];
        gld_pal[i] = pal[i];
    }
    /* The glass's colour of the moment, over the palette's black (glide_glass). */
    pal[MIP_GLASS] = gld_pal[MIP_GLASS] = g_glass_rgb;
    gld_have_pal = 1;
    gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
    gld_pal_on = PAL_LEVEL;
    return 1;
}

void glide_glass(df_u32 rgb)
{
    SETTLE;
    rgb &= 0xffffffu;
    if ((FxU32)rgb == g_glass_rgb) {
        return;
    }
    g_glass_rgb = (FxU32)rgb;
    if (!gld_opened || !gld_have_pal) {
        return;
    }
    gld_pal[MIP_GLASS] = g_glass_rgb;
    /* On the card now if the level's palette is; else with it, when it goes back (glide_level_palette). */
    if (gld_pal_on == PAL_LEVEL) {
        gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, gld_pal);
    }
}

void glide_pic_palette(int id, const df_u32 *table)
{
    FxU32 pal[256];
    int i;

    if (!gld_opened || !table || id < 0 || id == gld_pal_on) {
        return;
    }
    for (i = 0; i < 256; i++) {
        pal[i] = (FxU32)(table[i] & 0xffffffu);
    }
    gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
    gld_pal_on = id;
}

void glide_level_palette(void)
{
    SETTLE;
    if (!gld_opened || gld_pal_on == PAL_LEVEL) {
        return;
    }
    if (gld_have_pal) {
        gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, gld_pal);
    }
    gld_pal_on = PAL_LEVEL;
}

/*
 * SST-1 has no GR_TEXFMT_AP_88. Those bytes were sampled as ordinary
 * texels, which shredded the picture. Index 0 is the margin the sprite
 * decoder writes for a zero run (one frame, not the whole animation).
 * ARGB1555 is a Voodoo 1 format: the high bit is alpha, so a black
 * opaque pixel stays. A colour key of black would punch that pixel too,
 * because index 255 is also RGB 0. Walls stay P_8.
 *
 * Every upload is built by mip_build into this buffer: the levels the
 * card gets, largest first. Download copies it onto the card.
 */
static df_u8 g_levels[MIP_MAX_BYTES];

/*
 * side is the first level's. chain runs the levels down to 1 x 1,
 * otherwise the texture is that one level.
 */
static int shape_bytes(int side, int cutout, int chain, GrTexInfo *info, df_u32 *bytes_out)
{
    GrLOD_t lod;
    GrAspectRatio_t aspect;
    FxU32 bytes;

    if (!lod_of(side, &lod) || !aspect_of(side, side, &aspect)) {
        return 0;
    }
    info->largeLod = lod;
    info->smallLod = chain ? GR_LOD_1 : lod;
    info->aspectRatio = aspect;
    info->format = cutout ? GR_TEXFMT_ARGB_1555 : GR_TEXFMT_P_8;
    info->data = &g_levels[0];
    if (!gld_api.tex_calc) {
        return 0;
    }
    /* lodmin is the smallest level, lodmax the largest. */
    bytes = gld_api.tex_calc(info->smallLod, info->largeLod, info->aspectRatio, info->format);
    if (gld_api.tex_mem) {
        FxU32 need;

        need = gld_api.tex_mem(GR_MIPMAPLEVELMASK_BOTH, info);
        if (need > bytes) {
            bytes = need;
        }
    }
    if (bytes == 0) {
        return 0;
    }
    *bytes_out = ((df_u32)bytes + 7u) & ~7u;
    return 1;
}

int glide_texture_bytes(int side, int cutout, int chain, df_u32 *bytes)
{
    SETTLE;
    GrTexInfo info;

    if (!bytes) {
        return 0;
    }
    return shape_bytes(side, cutout, chain, &info, bytes);
}

void glide_mark(void)
{
    SETTLE;
    gld_mark_addr = gld_addr;
    gld_mark_ntex = gld_ntex;
}

void glide_rewind(void)
{
    SETTLE;
    int i;

    for (i = gld_mark_ntex; i < gld_ntex; i++) {
        gld_tex[i].live = 0;
    }
    /* A rewound handle will name a new picture after the next upload. */
    if (gld_bound >= gld_mark_ntex) {
        gld_bound = -1;
    }
    gld_ntex = gld_mark_ntex;
    gld_addr = gld_mark_addr;
}

df_u32 glide_detail_room(void)
{
    SETTLE;
    df_u32 room;

    if (gld_addr_max <= gld_mark_addr) {
        return 0;
    }
    room = gld_addr_max - gld_mark_addr;
    /* A download that would cross a 2MB edge is pushed past it. Leave a gap. */
    if (room > 65536u) {
        return room - 65536u;
    }
    return 0;
}

void glide_tex_reset(void)
{
    SETTLE;
    int i;

    for (i = 0; i < gld_ntex; i++) {
        gld_tex[i].live = 0;
    }
    gld_ntex = 0;
    gld_mark_ntex = 0;
    gld_mark_addr = 0;
    gld_bound = -1;
    if (gld_opened) {
        gld_addr = gld_api.tex_min(GR_TMU0);
    }
}

void glide_set_mipmap(int on)
{
    SETTLE;
    gld_mip = on ? 1 : 0;
    if (gld_opened) {
        gld_api.tex_mip(GR_TMU0, gld_mip ? GR_MIPMAP_NEAREST : GR_MIPMAP_DISABLE, FXFALSE);
    }
}

int glide_mipmap(void)
{
    SETTLE;
    return gld_mip;
}

df_u32 glide_tex_free(void)
{
    SETTLE;
    if (!gld_opened || gld_addr_max <= gld_addr) {
        return 0;
    }
    return gld_addr_max - gld_addr;
}

int glide_tex_take(df_u32 bytes, df_u32 *lo)
{
    SETTLE;
    df_u32 at;

    if (!gld_opened || !lo || bytes == 0 || bytes > 0x200000u) {
        return 0;
    }
    bytes = (bytes + 7u) & ~7u;
    at = (gld_addr + 7u) & ~7u;
    /* Inside one 2 MB half, so no tile placed in it crosses the edge. */
    if (at + bytes > ((at & ~0x1fffffu) + 0x200000u)) {
        at = (at & ~0x1fffffu) + 0x200000u;
    }
    if (at + bytes > gld_addr_max) {
        gld_why = "texture memory is full";
        return 0;
    }
    *lo = at;
    gld_addr = at + bytes;
    return 1;
}

/*
 * One square picture of one level, in format, from data: what the
 * falloff, the sky's tiles, the dome and the font send. Not budgeted
 * by texcache; upload before texcache_upload so the budget sees the
 * room it leaves. data must stay valid until the call returns; Glide
 * copies it to the card.
 */
static int upload_one(GrTextureFormat_t format, const void *data, int side, df_u32 *handle)
{
    df_u32 size;
    df_u32 at;
    GrLOD_t lod;
    GrAspectRatio_t aspect;
    GrTexInfo info;

    if (!gld_opened || !data || !handle || gld_ntex >= GPU_SLOTS
        || !lod_of(side, &lod) || !aspect_of(side, side, &aspect)) {
        return 0;
    }
    info.largeLod = lod;
    info.smallLod = lod;
    info.aspectRatio = aspect;
    info.format = format;
    info.data = (void *)data;
    size = gld_api.tex_calc(lod, lod, aspect, format);
    if (gld_api.tex_mem) {
        FxU32 need;

        need = gld_api.tex_mem(GR_MIPMAPLEVELMASK_BOTH, &info);
        if (need > size) {
            size = need;
        }
    }
    size = (size + 7u) & ~7u;
    at = (gld_addr + 7u) & ~7u;
    if (at + size > ((at & ~0x1fffffu) + 0x200000u)) {
        at = (at & ~0x1fffffu) + 0x200000u;
    }
    if (at + size > gld_addr_max) {
        gld_why = "texture memory is full";
        return 0;
    }
    gld_api.tex_down(GR_TMU0, at, GR_MIPMAPLEVELMASK_BOTH, &info);
    gld_tex[gld_ntex].addr = at;
    gld_tex[gld_ntex].info = info;
    gld_tex[gld_ntex].info.data = 0;
    gld_tex[gld_ntex].live = 1;
    *handle = (df_u32)gld_ntex;
    gld_addr = at + size;
    gld_ntex++;
    return 1;
}

/* RGB 565: the light decals' falloff and the sky's dome. */
int glide_upload_565(const df_u16 *pixels, int side, df_u32 *handle)
{
    SETTLE;
    int i;

    if (!pixels || side < 1 || side > 256) {
        return 0;
    }
    /* Glide reads the texels little-endian, as df_u16 already is on x86. */
    for (i = 0; i < side * side; i++) {
        g_levels[i * 2] = (df_u8)(pixels[i] & 0xff);
        g_levels[i * 2 + 1] = (df_u8)(pixels[i] >> 8);
    }
    return upload_one(GR_TEXFMT_RGB_565, g_levels, side, handle);
}

/*
 * P_8, read through whatever palette is on TMU0 when it is drawn: the
 * sky's tiles, drawn under their own palette (glide_sky).
 */
int glide_upload_p8(const df_u8 *pixels, int side, df_u32 *handle)
{
    SETTLE;
    return upload_one(GR_TEXFMT_P_8, pixels, side, handle);
}

/*
 * ALPHA_INTENSITY_44, one byte a texel: a texel of ink is white and
 * opaque (0xff), anything else clear (0x00). The font sheet: its glyphs
 * are ink or nothing, and the ink's colour comes from the constant
 * colour (glide_tint) when the text is drawn. Half the bytes of the
 * ARGB 1555 it was sent as.
 */
int glide_upload_ai44(const df_u8 *ink, int side, df_u32 *handle)
{
    SETTLE;
    int i;

    if (!ink || side < 1 || side > 256) {
        return 0;
    }
    for (i = 0; i < side * side; i++) {
        g_levels[i] = ink[i] ? 0xffu : 0x00u;
    }
    return upload_one(GR_TEXFMT_ALPHA_INTENSITY_44, g_levels, side, handle);
}

int glide_replace(df_u32 handle, const df_u8 *pixels)
{
    SETTLE;
    GrTexInfo info;
    int i;

    i = (int)handle;
    if (!gld_opened || !pixels || i < 0 || i >= gld_ntex || !gld_tex[i].live) {
        return 0;
    }
    info = gld_tex[i].info;
    info.data = (void *)pixels;
    gld_api.tex_down(GR_TMU0, gld_tex[i].addr, GR_MIPMAPLEVELMASK_BOTH, &info);
    return 1;
}

int glide_upload(const df_u8 *pixels, int side, int cutout, int drop, int chain,
                 const df_u8 *pr, const df_u8 *pg, const df_u8 *pb, df_u32 *handle)
{
    SETTLE;
    df_u32 size;
    df_u32 at;
    df_u32 boundary;
    GrTexInfo info;

    if (!pixels || !handle || gld_ntex >= GPU_SLOTS || drop < 0 || (side >> drop) < 1) {
        gld_why = "texture upload failed";
        return 0;
    }
    if (!shape_bytes(side >> drop, cutout, chain, &info, &size)) {
        gld_why = "texture size is not a Voodoo shape";
        return 0;
    }
    if (!mip_build(pixels, side, cutout, drop, chain, pr, pg, pb, g_levels)) {
        gld_why = "texture upload failed";
        return 0;
    }
    info.data = (void *)g_levels;
    /*
     * startAddress is a byte offset between grTexMinAddress and
     * grTexMaxAddress. grTexTextureMemRequired returns the bytes to
     * add for the next free address, and that address stays 8-byte
     * aligned. Shrinking the byte count to 8-byte units packs eight
     * maps into one slot, so a wall reads the font. A download that
     * crosses a 2MB boundary blanks the frame, so a map that would
     * land on the boundary starts after it. MIPMAPLEVELMASK_BOTH puts
     * the whole chain at that one address, largest level first.
     */
    at = (gld_addr + 7u) & ~7u;
    boundary = (at & ~0x1fffffu) + 0x200000u;
    if (at + size > boundary) {
        at = boundary;
    }
    if (at < gld_addr || at + size < at || at + size > gld_addr_max) {
        gld_why = "texture memory is full";
        return 0;
    }
    gld_api.tex_down(GR_TMU0, at, GR_MIPMAPLEVELMASK_BOTH, &info);
    gld_tex[gld_ntex].addr = at;
    gld_tex[gld_ntex].info = info;
    gld_tex[gld_ntex].live = 1;
    /* The record index, so glide_bind is a lookup, not a search. */
    *handle = (df_u32)gld_ntex;
    gld_addr = at + size;
    gld_ntex++;
    return 1;
}

/*
 * handle is what glide_upload returned: an index, so this is a lookup.
 * A bind of the texture already on TMU0 sends nothing, which is why
 * texcache keeps no cache of its own and text needs no forget.
 */
void glide_tex_range(df_u32 *lo, df_u32 *hi)
{
    SETTLE;
    *lo = gld_opened ? gld_addr : 0;
    *hi = gld_opened ? gld_addr_max : 0;
}

int glide_upload_chain(const df_u8 *levels, int side, int cutout, int chain, int drop,
                       df_u32 addr, df_u32 *handle)
{
    SETTLE;
    GrTexInfo info;
    df_u32 size;
    df_u32 offset;
    int bpp;
    int k;
    int i;

    if (!gld_opened || !levels || !handle || drop < 0 || (side >> drop) < 1) {
        return 0;
    }
    if (!shape_bytes(side >> drop, cutout, chain, &info, &size)) {
        return 0;
    }
    /* The chain from level drop on is the stored one past its larger levels. */
    bpp = cutout ? 2 : 1;
    offset = 0;
    for (k = 0; k < drop; k++) {
        offset += (df_u32)(side >> k) * (df_u32)(side >> k) * (df_u32)bpp;
    }
    info.data = (void *)(levels + offset);
    /* A free record past the fixed pictures (glide_mark): a released one, or a new one. */
    for (i = gld_mark_ntex; i < gld_ntex && gld_tex[i].live; i++) {
    }
    if (i >= GPU_SLOTS) {
        gld_why = "no texture record free";
        return 0;
    }
    gld_api.tex_down(GR_TMU0, addr, GR_MIPMAPLEVELMASK_BOTH, &info);
    gld_tex[i].addr = addr;
    gld_tex[i].info = info;
    gld_tex[i].info.data = 0;
    gld_tex[i].live = 1;
    if (i >= gld_ntex) {
        gld_ntex = i + 1;
    }
    *handle = (df_u32)i;
    return 1;
}

int glide_upload_565_at(const df_u8 *texels, int side, df_u32 addr, df_u32 *handle)
{
    SETTLE;
    GrTexInfo info;
    df_u32 size;
    int i;

    if (!gld_opened || !texels || !handle) {
        return 0;
    }
    /* 1555's shape and size, then its format: the two are the same bytes a texel. */
    if (!shape_bytes(side, 1, 0, &info, &size)) {
        return 0;
    }
    info.format = GR_TEXFMT_RGB_565;
    info.data = (void *)texels;
    for (i = gld_mark_ntex; i < gld_ntex && gld_tex[i].live; i++) {
    }
    if (i >= GPU_SLOTS) {
        gld_why = "no texture record free";
        return 0;
    }
    gld_api.tex_down(GR_TMU0, addr, GR_MIPMAPLEVELMASK_BOTH, &info);
    gld_tex[i].addr = addr;
    gld_tex[i].info = info;
    gld_tex[i].info.data = 0;
    gld_tex[i].live = 1;
    if (i >= gld_ntex) {
        gld_ntex = i + 1;
    }
    *handle = (df_u32)i;
    return 1;
}

void glide_release(df_u32 handle)
{
    SETTLE;
    int i;

    i = (int)handle;
    if (i < 0 || i >= gld_ntex) {
        return;
    }
    gld_tex[i].live = 0;
    if (gld_bound == i) {
        gld_bound = -1;
    }
}
