/*
 * What glide.c and its parts share: Glide's entry points as the loader
 * found them (gld_api), the card's state the parts read and set, SETTLE
 * (a held picture state put back before any other call), and the calls
 * between the parts. Only the glide files include it; glide.h is the
 * interface. Which part holds what is in docs/glide.md, Glide's files.
 */

#ifndef GLIDE_INTERNAL_H
#define GLIDE_INTERNAL_H

#define WINVER 0x0400
#define _WIN32_WINNT 0x0400
#define WIN32_LEAN_AND_MEAN
#define FX_GLIDE_NO_FUNC_PROTO

#include <windows.h>
#include <glide.h>

#include "engine/gfx/glide.h"
#include "engine/gfx/mip.h"
#include "engine/gfx/pace.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

/*
 * One entry per uploaded map. A place keeps a small copy of every
 * picture, then a second copy of the ones close to the camera.
 * The image table is TEXCACHE_PICTURES in texcache.h (1024). This array
 * has to hold that table, the font, and the near copies.
 */
/* Records: a place's pictures, or a streamed world's two copies of each (docs/streaming.md). */
#define GPU_SLOTS 4608

typedef void (FX_CALL *gr_init_fn)(void);
typedef void (FX_CALL *gr_shutdown_fn)(void);
typedef FxBool (FX_CALL *gr_query_fn)(GrHwConfiguration *hw);
typedef void (FX_CALL *gr_select_fn)(int which);
typedef FxBool (FX_CALL *gr_open_fn)(
    FxU32 hwnd, GrScreenResolution_t res, GrScreenRefresh_t refresh,
    GrColorFormat_t fmt, GrOriginLocation_t origin, int n_color, int n_aux);
typedef void (FX_CALL *gr_close_fn)(void);
typedef void (FX_CALL *gr_cull_fn)(GrCullMode_t mode);
typedef void (FX_CALL *gr_depth_mode_fn)(GrDepthBufferMode_t mode);
typedef void (FX_CALL *gr_depth_func_fn)(GrCmpFnc_t func);
typedef void (FX_CALL *gr_depth_mask_fn)(FxBool mask);
typedef void (FX_CALL *gr_color_fn)(
    GrCombineFunction_t function, GrCombineFactor_t factor,
    GrCombineLocal_t local, GrCombineOther_t other, FxBool invert);
typedef void (FX_CALL *gr_clear_fn)(GrColor_t color, GrAlpha_t alpha, FxU16 depth);
typedef void (FX_CALL *gr_swap_fn)(int interval);
typedef void (FX_CALL *gr_tri_fn)(const GrVertex *a, const GrVertex *b, const GrVertex *c);
typedef FxU32 (FX_CALL *gr_tex_calc_fn)(
    GrLOD_t lodmin, GrLOD_t lodmax, GrAspectRatio_t aspect, GrTextureFormat_t fmt);
typedef FxU32 (FX_CALL *gr_tex_mem_fn)(FxU32 even_odd, GrTexInfo *info);
typedef FxU32 (FX_CALL *gr_tex_min_fn)(GrChipID_t tmu);
typedef FxU32 (FX_CALL *gr_tex_max_fn)(GrChipID_t tmu);
typedef void (FX_CALL *gr_tex_source_fn)(
    GrChipID_t tmu, FxU32 start, FxU32 even_odd, GrTexInfo *info);
typedef void (FX_CALL *gr_tex_clamp_fn)(
    GrChipID_t tmu, GrTextureClampMode_t s, GrTextureClampMode_t t);
typedef void (FX_CALL *gr_tex_combine_fn)(
    GrChipID_t tmu,
    GrCombineFunction_t rgb_fn, GrCombineFactor_t rgb_fac,
    GrCombineFunction_t a_fn, GrCombineFactor_t a_fac,
    FxBool rgb_inv, FxBool a_inv);
typedef void (FX_CALL *gr_tex_filter_fn)(
    GrChipID_t tmu, GrTextureFilterMode_t minf, GrTextureFilterMode_t magf);
typedef void (FX_CALL *gr_tex_down_fn)(
    GrChipID_t tmu, FxU32 start, FxU32 even_odd, GrTexInfo *info);
typedef void (FX_CALL *gr_tex_table_fn)(GrChipID_t tmu, GrTexTable_t type, void *data);
typedef void (FX_CALL *gr_tex_mip_fn)(GrChipID_t tmu, GrMipMapMode_t mode, FxBool blend);
typedef void (FX_CALL *gr_fog_mode_fn)(GrFogMode_t mode);
typedef void (FX_CALL *gr_fog_color_fn)(GrColor_t color);
typedef void (FX_CALL *gr_fog_table_fn)(const GrFog_t *table);
typedef void (FX_CALL *gr_alpha_fn)(
    GrCombineFunction_t function, GrCombineFactor_t factor,
    GrCombineLocal_t local, GrCombineOther_t other, FxBool invert);
typedef void (FX_CALL *gr_alpha_test_fn)(GrCmpFnc_t function);
typedef void (FX_CALL *gr_alpha_ref_fn)(GrAlpha_t value);
typedef void (FX_CALL *gr_blend_fn)(
    GrAlphaBlendFnc_t rgb_sf, GrAlphaBlendFnc_t rgb_df,
    GrAlphaBlendFnc_t alpha_sf, GrAlphaBlendFnc_t alpha_df);
typedef void (FX_CALL *gr_line_fn)(const GrVertex *a, const GrVertex *b);
typedef void (FX_CALL *gr_planar_fn)(int nverts, const GrVertex vlist[]);
typedef int (FX_CALL *gr_pending_fn)(void);
typedef FxBool (FX_CALL *gr_control_fn)(FxU32 code);
typedef void (FX_CALL *gr_constant_fn)(GrColor_t value);
typedef FxBool (FX_CALL *gr_lfb_read_fn)(
    GrBuffer_t src, FxU32 x, FxU32 y, FxU32 w, FxU32 h, FxU32 stride, void *dst);
typedef FxBool (FX_CALL *gr_lfb_write_fn)(
    GrBuffer_t dst, FxU32 x, FxU32 y, GrLfbSrcFmt_t fmt,
    FxU32 w, FxU32 h, FxI32 stride, void *src);
typedef void (FX_CALL *gr_chroma_mode_fn)(GrChromakeyMode_t mode);
typedef void (FX_CALL *gr_chroma_value_fn)(GrColor_t value);

typedef struct GlideApi {
    HMODULE dll;
    gr_init_fn init;
    gr_shutdown_fn shutdown;
    gr_query_fn query;
    gr_select_fn select;
    gr_open_fn open;
    gr_close_fn close;
    gr_cull_fn cull;
    gr_depth_mode_fn depth_mode;
    gr_depth_func_fn depth_func;
    gr_depth_mask_fn depth_mask;
    gr_color_fn color;
    gr_clear_fn clear;
    gr_swap_fn swap;
    gr_tri_fn triangle;
    gr_tex_calc_fn tex_calc;
    gr_tex_mem_fn tex_mem;
    gr_tex_min_fn tex_min;
    gr_tex_max_fn tex_max;
    gr_tex_source_fn tex_source;
    gr_tex_clamp_fn tex_clamp;
    gr_tex_combine_fn tex_combine;
    gr_tex_filter_fn tex_filter;
    gr_tex_down_fn tex_down;
    gr_tex_table_fn tex_table;
    gr_tex_mip_fn tex_mip;
    gr_fog_mode_fn fog_mode;
    gr_fog_color_fn fog_color;
    gr_fog_table_fn fog_table;
    gr_alpha_fn alpha;
    gr_alpha_test_fn alpha_test;
    gr_alpha_ref_fn alpha_ref;
    gr_blend_fn blend;
    gr_line_fn line;
    gr_planar_fn planar;
    gr_pending_fn pending;
    gr_control_fn control;
    gr_constant_fn constant;
    gr_lfb_read_fn lfb_read;
    gr_lfb_write_fn lfb_write;
    gr_chroma_mode_fn chroma_mode;
    gr_chroma_value_fn chroma_value;
} GlideApi;
/*
 * Which palette TMU0 holds: PAL_LEVEL the level's, PAL_OTHER the sky's
 * or the glow's, or a picture palette's key (glide_pic_palette: a slot
 * and its version), so a run of pictures under one palette sends it once
 * and a slot whose colours changed is sent again.
 */
#define PAL_LEVEL -1

#define SETTLE int settled_ __attribute__((unused)) = settle()

typedef struct GpuSlot {
    df_u32 addr;
    GrTexInfo info;
    int live;
} GpuSlot;

/* What the parts share, under the part that defines it. */

/* glide.c */
extern GlideApi gld_api;
extern int gld_opened;
extern int gld_fog;
extern const char *gld_why;
extern FxU32 gld_pal[256];
extern int gld_have_pal;
extern int gld_pal_on;
extern int gld_cut;
extern int gld_fade;
extern int gld_wbuf;
extern GrCmpFnc_t gld_depth_cmp;
extern int gld_planar_on;
extern int gld_mip;
extern int gld_bound;
extern df_u32 gld_addr;
extern df_u32 gld_addr_max;
extern df_u32 gld_tex_cap;
extern df_u32 gld_addr_card;
extern int gld_ntex;
extern df_u32 gld_mark_addr;
extern int gld_mark_ntex;
extern int gld_vsync;
extern int gld_swap_ahead;
extern int gld_hz;
extern void (*gld_held)(void);
void gld_depth_apply(void);
GrColor_t gld_pack_rgb(int r, int g, int b);
void gld_fog_upload(void);

/* glidetex.c */
extern GpuSlot gld_tex[GPU_SLOTS];

/* glidedraw.c */
void gld_alpha_apply(void);

/* Helpers every part needs inlined: static, one copy a part. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

static int settle(void)
{
    void (*release)(void);

    release = gld_held;
    if (release) {
        gld_held = 0;
        release();
    }
    return 0;
}

#pragma GCC diagnostic pop

#endif
