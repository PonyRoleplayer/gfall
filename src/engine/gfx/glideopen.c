/*
 * Opening the card (docs/glide.md, The screen's mode): glide2x.dll
 * loaded at runtime, each entry point tried as the plain name, the @N
 * name and the _name@N name (retail glide2x.dll exports plain stdcall
 * names); the board queried, the modes it allows, glide_open,
 * glide_report and glide_close.
 */

#include "engine/gfx/glide_internal.h"

static int g_inited;
/* Which export spelling find_export matched last: 0 plain, 1 @N, 2 _name@N. */
static int g_form;
/* What grSstQueryHardware said, for glide_report. */
static GrHwConfiguration g_hw;
static int g_have_hw;

/*
 * The modes the game may ask for, all square pixels on a 4:3 screen: the
 * view's width over its height is 4/3, so one focal length serves both
 * axes. 320 x 200 and 640 x 400 have tall pixels and wait for a vertical
 * focal length of their own. A Voodoo 1 holds two colour buffers and the
 * depth buffer in its frame buffer, 2 bytes a pixel each: 640 x 480 is
 * 1.8 MB of a 2 MB board, 800 x 600 2.7 MB, so it needs a 4 MB one.
 *
 * Which a board shows: the Voodoo Graphics (SST-1) and the Voodoo 2 have
 * no video timing below 512 x 384 (512 x 256 is an arcade timing), so
 * for them 320 x 240 and 400 x 300 are not listed: on the user's 86Box
 * Voodoo 1, 512 x 384 and 640 x 480 opened and those two did not; Glide
 * 2.46's SST-1 settings offer only 512 x 384, 640 x 480 and 800 x 600.
 * The small ones are listed only for a board known to be neither (an
 * SST-96, or a type this table does not know). Before glide_open's query
 * the board is unknown and only the modes every Voodoo has are listed.
 * A board that still refuses a listed mode at open gets 640 x 480
 * (glide_open). The frame buffer is apart from the texture memory: a
 * smaller mode leaves the TMU's 2 MB as it was.
 */
typedef struct GlideMode {
    short w;
    short h;
    GrScreenResolution_t res;
    /* MB of frame buffer it needs: 2 for all but 800 x 600. */
    short fb_mb;
    /* 1: below 512 x 384, which an SST-1 or a Voodoo 2 has no timing for. */
    short low;
    /* 1: a probe, never listed, opened only when asked for by its size. */
    short hidden;
    GrScreenRefresh_t refresh;
    /* The refresh in hertz, for the log. */
    short hz;
} GlideMode;

/*
 * 640 x 400 is a probe (docs/glide.md, The screen's mode): the SST-1's
 * init code is remembered, not checked, to time it at 70 Hz and up but
 * not 60, so it is asked for at 70. Its pixels are 1.2 times taller than
 * wide on a 4:3 screen and nothing corrects that yet: the picture is
 * stretched up and down. It is opened only when a game asks for it by
 * hand (gfall.cfg's resolution=640x400), so the log says whether a board
 * has it before anything is built for it.
 */
static const GlideMode g_modes[] = {
    { 320, 240, GR_RESOLUTION_320x240, 2, 1, 0, GR_REFRESH_60Hz, 60 },
    { 400, 300, GR_RESOLUTION_400x300, 2, 1, 0, GR_REFRESH_60Hz, 60 },
    { 512, 384, GR_RESOLUTION_512x384, 2, 0, 0, GR_REFRESH_60Hz, 60 },
    { 640, 400, GR_RESOLUTION_640x400, 2, 0, 1, GR_REFRESH_70Hz, 70 },
    { 640, 480, GR_RESOLUTION_640x480, 2, 0, 0, GR_REFRESH_60Hz, 60 },
    { 800, 600, GR_RESOLUTION_800x600, 4, 0, 0, GR_REFRESH_60Hz, 60 }
};
#define MODE_COUNT ((int)(sizeof(g_modes) / sizeof(g_modes[0])))
/* 640 x 480: what every program opens unless asked. */
#define MODE_DEFAULT 4

static int g_want_w = 640;
static int g_want_h = 480;

/* MB of frame buffer on the board found, 0 before glide_open's query. */
static int board_fb_mb(void)
{
    if (!g_have_hw || g_hw.num_sst < 1) {
        return 0;
    }
    if (g_hw.SSTs[0].type == GR_SSTTYPE_VOODOO || g_hw.SSTs[0].type == GR_SSTTYPE_Voodoo2) {
        return g_hw.SSTs[0].sstBoard.VoodooConfig.fbRam;
    }
    if (g_hw.SSTs[0].type == GR_SSTTYPE_SST96) {
        return g_hw.SSTs[0].sstBoard.SST96Config.fbRam;
    }
    return 0;
}

/* 1 when a board was found and it is neither an SST-1 nor a Voodoo 2: one that may have the modes below 512 x 384. */
static int board_has_low(void)
{
    return g_have_hw && g_hw.num_sst >= 1 && g_hw.SSTs[0].type != GR_SSTTYPE_VOODOO
        && g_hw.SSTs[0].type != GR_SSTTYPE_Voodoo2;
}

/*
 * 1 when mode m may be listed and asked for: a low mode only on a board
 * that may have it, a mode past 2 MB of frame buffer only on a board
 * known to have that much, the rest always.
 */
static int mode_allowed(int m)
{
    if (g_modes[m].low && !board_has_low()) {
        return 0;
    }
    return g_modes[m].fb_mb <= 2 || board_fb_mb() >= g_modes[m].fb_mb;
}

/* 1 when mode m is shown to a game's selector: allowed, and not a probe. */
static int mode_listed(int m)
{
    return mode_allowed(m) && !g_modes[m].hidden;
}

void glide_want_mode(int w, int h)
{
    SETTLE;
    g_want_w = w;
    g_want_h = h;
}

int glide_mode_count(void)
{
    SETTLE;
    int n;
    int m;

    n = 0;
    for (m = 0; m < MODE_COUNT; m++) {
        n += mode_listed(m);
    }
    return n;
}

int glide_mode(int i, int *w, int *h)
{
    SETTLE;
    int m;

    for (m = 0; m < MODE_COUNT; m++) {
        if (!mode_listed(m)) {
            continue;
        }
        if (i-- == 0) {
            *w = g_modes[m].w;
            *h = g_modes[m].h;
            return 1;
        }
    }
    return 0;
}

/* grSstWinOpen in mode m: double buffered, one aux buffer (depth), lower left origin. */
static int open_mode(void *hwnd, int m)
{
    return gld_api.open(
        (FxU32)(UINT_PTR)hwnd,
        g_modes[m].res,
        g_modes[m].refresh,
        GR_COLORFORMAT_ARGB,
        GR_ORIGIN_LOWER_LEFT,
        2,
        1) ? 1 : 0;
}

static FARPROC find_export(HMODULE dll, const char *plain, const char *atn, const char *uscore)
{
    FARPROC sym;

    sym = GetProcAddress(dll, plain);
    if (sym) {
        g_form = 0;
        return sym;
    }
    sym = GetProcAddress(dll, atn);
    if (sym) {
        g_form = 1;
        return sym;
    }
    g_form = 2;
    return GetProcAddress(dll, uscore);
}

#define BIND(dst, ty, plain, atn, uscore) \
    do { \
        FARPROC sym; \
        sym = find_export(gld_api.dll, plain, atn, uscore); \
        if (!sym) { \
            gld_why = "glide2x.dll has no " plain; \
            log_text(LOG_ERROR, gld_why); \
            FreeLibrary(gld_api.dll); \
            gld_api.dll = 0; \
            return 0; \
        } \
        dst = (ty)sym; \
    } while (0)

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
static int load_glide(void)
{
    gld_api.dll = LoadLibraryA("glide2x.dll");
    if (!gld_api.dll) {
        gld_why = "Could not load glide2x.dll.";
        log_text(LOG_ERROR, gld_why);
        return 0;
    }
    BIND(gld_api.init, gr_init_fn, "grGlideInit", "grGlideInit@0", "_grGlideInit@0");
    {
        static const char *form_name[3] = { "plain", "@N", "_name@N" };
        char path[260];
        DWORD len;

        len = GetModuleFileNameA(gld_api.dll, path, (DWORD)sizeof(path));
        if (len == 0 || len >= sizeof(path)) {
            df_copy(path, "glide2x.dll", (int)sizeof(path));
        }
        log_print(LOG_INFO, "glide: %s, %s exports", path, form_name[g_form]);
    }
    BIND(gld_api.shutdown, gr_shutdown_fn, "grGlideShutdown", "grGlideShutdown@0", "_grGlideShutdown@0");
    BIND(gld_api.query, gr_query_fn, "grSstQueryHardware", "grSstQueryHardware@4", "_grSstQueryHardware@4");
    BIND(gld_api.select, gr_select_fn, "grSstSelect", "grSstSelect@4", "_grSstSelect@4");
    BIND(gld_api.open, gr_open_fn, "grSstWinOpen", "grSstWinOpen@28", "_grSstWinOpen@28");
    BIND(gld_api.close, gr_close_fn, "grSstWinClose", "grSstWinClose@0", "_grSstWinClose@0");
    BIND(gld_api.cull, gr_cull_fn, "grCullMode", "grCullMode@4", "_grCullMode@4");
    BIND(gld_api.depth_mode, gr_depth_mode_fn, "grDepthBufferMode", "grDepthBufferMode@4", "_grDepthBufferMode@4");
    BIND(gld_api.depth_func, gr_depth_func_fn, "grDepthBufferFunction", "grDepthBufferFunction@4", "_grDepthBufferFunction@4");
    BIND(gld_api.depth_mask, gr_depth_mask_fn, "grDepthMask", "grDepthMask@4", "_grDepthMask@4");
    BIND(gld_api.color, gr_color_fn, "grColorCombine", "grColorCombine@20", "_grColorCombine@20");
    BIND(gld_api.clear, gr_clear_fn, "grBufferClear", "grBufferClear@12", "_grBufferClear@12");
    BIND(gld_api.swap, gr_swap_fn, "grBufferSwap", "grBufferSwap@4", "_grBufferSwap@4");
    BIND(gld_api.triangle, gr_tri_fn, "grDrawTriangle", "grDrawTriangle@12", "_grDrawTriangle@12");
    BIND(gld_api.tex_calc, gr_tex_calc_fn, "grTexCalcMemRequired", "grTexCalcMemRequired@16", "_grTexCalcMemRequired@16");
    /*
     * Optional. This one counts the even/odd mip slot the TMU actually
     * reserves. CalcMemRequired is only the host image.
     */
    gld_api.tex_mem = (gr_tex_mem_fn)(void *)find_export(
        gld_api.dll,
        "grTexTextureMemRequired",
        "grTexTextureMemRequired@8",
        "_grTexTextureMemRequired@8");
    BIND(gld_api.tex_min, gr_tex_min_fn, "grTexMinAddress", "grTexMinAddress@4", "_grTexMinAddress@4");
    BIND(gld_api.tex_max, gr_tex_max_fn, "grTexMaxAddress", "grTexMaxAddress@4", "_grTexMaxAddress@4");
    BIND(gld_api.tex_source, gr_tex_source_fn, "grTexSource", "grTexSource@16", "_grTexSource@16");
    BIND(gld_api.tex_clamp, gr_tex_clamp_fn, "grTexClampMode", "grTexClampMode@12", "_grTexClampMode@12");
    BIND(gld_api.tex_combine, gr_tex_combine_fn, "grTexCombine", "grTexCombine@28", "_grTexCombine@28");
    BIND(gld_api.tex_filter, gr_tex_filter_fn, "grTexFilterMode", "grTexFilterMode@12", "_grTexFilterMode@12");
    BIND(gld_api.tex_down, gr_tex_down_fn, "grTexDownloadMipMap", "grTexDownloadMipMap@16", "_grTexDownloadMipMap@16");
    BIND(gld_api.tex_table, gr_tex_table_fn, "grTexDownloadTable", "grTexDownloadTable@12", "_grTexDownloadTable@12");
    BIND(gld_api.tex_mip, gr_tex_mip_fn, "grTexMipMapMode", "grTexMipMapMode@12", "_grTexMipMapMode@12");
    BIND(gld_api.fog_mode, gr_fog_mode_fn, "grFogMode", "grFogMode@4", "_grFogMode@4");
    BIND(gld_api.fog_color, gr_fog_color_fn, "grFogColorValue", "grFogColorValue@4", "_grFogColorValue@4");
    BIND(gld_api.fog_table, gr_fog_table_fn, "grFogTable", "grFogTable@4", "_grFogTable@4");
    BIND(gld_api.alpha, gr_alpha_fn, "grAlphaCombine", "grAlphaCombine@20", "_grAlphaCombine@20");
    BIND(gld_api.alpha_test, gr_alpha_test_fn, "grAlphaTestFunction", "grAlphaTestFunction@4", "_grAlphaTestFunction@4");
    BIND(gld_api.alpha_ref, gr_alpha_ref_fn, "grAlphaTestReferenceValue", "grAlphaTestReferenceValue@4", "_grAlphaTestReferenceValue@4");
    BIND(gld_api.blend, gr_blend_fn, "grAlphaBlendFunction", "grAlphaBlendFunction@16", "_grAlphaBlendFunction@16");
    BIND(gld_api.line, gr_line_fn, "grDrawLine", "grDrawLine@8", "_grDrawLine@8");
    BIND(gld_api.constant, gr_constant_fn, "grConstantColorValue", "grConstantColorValue@4",
         "_grConstantColorValue@4");
    /* Optional. Without it a polygon goes as a fan of grDrawTriangle. */
    gld_api.planar = (gr_planar_fn)(void *)find_export(
        gld_api.dll, "grDrawPlanarPolygonVertexList", "grDrawPlanarPolygonVertexList@8",
        "_grDrawPlanarPolygonVertexList@8");
    /* Optional. Without it the swaps queue as deep as the driver lets them (glide_set_swap_ahead). */
    gld_api.pending = (gr_pending_fn)(void *)find_export(
        gld_api.dll, "grBufferNumPending", "grBufferNumPending@0", "_grBufferNumPending@0");
    /* Optional. Without it Alt-Tab leaves the monitor on the Voodoo (glide_activate). */
    gld_api.control = (gr_control_fn)(void *)find_export(
        gld_api.dll, "grSstControl", "grSstControl@4", "_grSstControl@4");
    /* Optional. A console can freeze the picture without them. */
    gld_api.lfb_read = (gr_lfb_read_fn)(void *)find_export(
        gld_api.dll, "grLfbReadRegion", "grLfbReadRegion@28", "_grLfbReadRegion@28");
    gld_api.lfb_write = (gr_lfb_write_fn)(void *)find_export(
        gld_api.dll, "grLfbWriteRegion", "grLfbWriteRegion@32", "_grLfbWriteRegion@32");
    /* Optional. Without them a cutout picture goes on the card as ARGB 1555 (docs/pictures.md). */
    gld_api.chroma_mode = (gr_chroma_mode_fn)(void *)find_export(
        gld_api.dll, "grChromakeyMode", "grChromakeyMode@4", "_grChromakeyMode@4");
    gld_api.chroma_value = (gr_chroma_value_fn)(void *)find_export(
        gld_api.dll, "grChromakeyValue", "grChromakeyValue@4", "_grChromakeyValue@4");
    return 1;
}
#pragma GCC diagnostic pop

int glide_open(void *hwnd)
{
    SETTLE;
    GrHwConfiguration hw;

    gld_why = "glide failed";
    gld_ntex = 0;
    gld_mark_ntex = 0;
    gld_mark_addr = 0;
    if (!load_glide()) {
        return 0;
    }
    gld_api.init();
    g_inited = 1;
    if (!gld_api.query(&hw)) {
        gld_why = "grSstQueryHardware found no Voodoo.";
        log_text(LOG_ERROR, gld_why);
        glide_close();
        return 0;
    }
    g_hw = hw;
    g_have_hw = 1;
    gld_api.select(0);
    {
        int m;
        int got;

        /* The mode asked for, if the board may have it (a probe too); else the default. */
        for (m = 0; m < MODE_COUNT; m++) {
            if (g_modes[m].w == g_want_w && g_modes[m].h == g_want_h && mode_allowed(m)) {
                break;
            }
        }
        if (m == MODE_COUNT) {
            if (g_want_w != 640 || g_want_h != 480) {
                log_print(LOG_WARN, "glide: %dx%d is not a mode of this board, 640x480 instead",
                          g_want_w, g_want_h);
            }
            m = MODE_DEFAULT;
        }
        got = open_mode(hwnd, m) ? m : -1;
        /* Refused (no video timing for it on this board): the default, which every Voodoo has. */
        if (got < 0 && m != MODE_DEFAULT) {
            log_print(LOG_WARN, "glide: the card refused %dx%d, 640x480 instead",
                      g_modes[m].w, g_modes[m].h);
            got = open_mode(hwnd, MODE_DEFAULT) ? MODE_DEFAULT : -1;
        }
        if (got < 0) {
            gld_why = "grSstWinOpen failed. Wanted 640x480 at 60 Hz.";
            log_text(LOG_ERROR, gld_why);
            glide_close();
            return 0;
        }
        df_set_view(g_modes[got].w, g_modes[got].h);
        gld_hz = g_modes[got].hz;
        /* One line for what opened, and the refusal above for what did not: a probe reads its answer here. */
        log_print(LOG_INFO, "glide: %dx%d at %d Hz opened", g_modes[got].w, g_modes[got].h,
                  g_modes[got].hz);
        log_print(LOG_INFO, "glide: %d MB of frame buffer", board_fb_mb());
    }
    gld_opened = 1;

    /* Winding is still unproven, so the depth buffer holds the room. */
    gld_api.cull(GR_CULL_DISABLE);
    gld_bound = -1;
    gld_depth_apply();
    gld_api.depth_mask(FXTRUE);
    gld_api.color(
        GR_COMBINE_FUNCTION_SCALE_OTHER,
        GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE,
        GR_COMBINE_OTHER_TEXTURE,
        FXFALSE);
    gld_api.tex_combine(
        GR_TMU0,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        FXFALSE,
        FXFALSE);
    gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    /* Nearest sampling turns a 64-wide brick course into vertical
       streaks once the wall is edge-on. Bilinear keeps the courses. */
    gld_api.tex_filter(GR_TMU0, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
    /*
     * Nearest level, picked per pixel by the card: no blend between
     * levels, so it runs at full fill rate. A texture of one level (the
     * font, or every picture with mipmap off) is clamped to that level.
     * See docs/glide.md for the scramble that once kept this off.
     */
    glide_set_mipmap(gld_mip);

    /*
     * Table entry i is eye-space w = 2^(3 + i/4) / (8 - (i % 4)).
     * That is the Glide 2 fog-table spacing. Density is 0 at g_fog_near
     * and solid at g_fog_far. The colour matches the clear.
     */
    gld_fog_upload();
    gld_cut = 0;
    gld_fade = -1;
    gld_alpha_apply();

    gld_addr = gld_api.tex_min(GR_TMU0);
    gld_addr_card = gld_api.tex_max(GR_TMU0);
    glide_set_tex_cap(gld_tex_cap / 1024u);
    glide_report(LOG_INFO);
    return 1;
}

static const char *board_name(GrSstType type)
{
    switch (type) {
    case GR_SSTTYPE_VOODOO: return "Voodoo Graphics";
    case GR_SSTTYPE_SST96: return "Voodoo Rush";
    case GR_SSTTYPE_AT3D: return "AT3D";
    case GR_SSTTYPE_Voodoo2: return "Voodoo2";
    default: return "unknown board";
    }
}

void glide_report(int level)
{
    SETTLE;
    if (!log_wants(level)) {
        return;
    }
    if (!g_have_hw) {
        log_text(level, "glide: not open yet");
        return;
    }
    if (g_hw.SSTs[0].type == GR_SSTTYPE_VOODOO || g_hw.SSTs[0].type == GR_SSTTYPE_Voodoo2) {
        const GrVoodooConfig_t *v;

        v = &g_hw.SSTs[0].sstBoard.VoodooConfig;
        log_print(level, "board: %s, 1 of %d, frame buffer %d MB, FBI rev %d%s",
                  board_name(g_hw.SSTs[0].type), g_hw.num_sst, v->fbRam, v->fbiRev,
                  v->sliDetect ? ", SLI" : "");
        log_print(level, "texture: %d TMU, TMU0 %d MB rev %d",
                  v->nTexelfx, v->tmuConfig[0].tmuRam, v->tmuConfig[0].tmuRev);
    } else if (g_hw.SSTs[0].type == GR_SSTTYPE_SST96) {
        const GrSst96Config_t *r;

        r = &g_hw.SSTs[0].sstBoard.SST96Config;
        log_print(level, "board: %s, frame buffer %d MB, TMU %d MB",
                  board_name(g_hw.SSTs[0].type), r->fbRam, r->tmuConfig.tmuRam);
    } else {
        log_print(level, "board: %s", board_name(g_hw.SSTs[0].type));
    }
    if (!gld_opened) {
        log_text(level, "mode: closed");
        return;
    }
    log_print(level, "mode: %dx%d %d Hz, 2 colour buffers, %s, vsync %s, %s",
              df_view_w(), df_view_h(), gld_hz,
              gld_wbuf ? "W-buffer" : "Z-buffer", gld_vsync ? "on" : "off",
              gld_api.planar ? (gld_planar_on ? "planar polygons" : "planar polygons off")
                           : "no planar polygons in this DLL");
    if (gld_api.pending) {
        log_print(level, "swaps: at most %d queued ahead (swapahead)", gld_swap_ahead);
    } else {
        log_text(level, "swaps: no grBufferNumPending, queued as deep as the driver lets them");
    }
    log_print(level, "textures: %u KB of %u KB left on TMU0; frame grab %s",
              (unsigned int)((gld_addr_max > gld_addr ? gld_addr_max - gld_addr : 0u) / 1024u),
              (unsigned int)((gld_addr_max - gld_api.tex_min(GR_TMU0)) / 1024u),
              gld_api.lfb_read && gld_api.lfb_write ? "yes" : "no, the console shows black");
}

void glide_close(void)
{
    SETTLE;
    if (gld_opened && gld_api.close) {
        gld_api.close();
    }
    gld_opened = 0;
    if (g_inited && gld_api.shutdown) {
        gld_api.shutdown();
    }
    g_inited = 0;
    if (gld_api.dll) {
        FreeLibrary(gld_api.dll);
        gld_api.dll = 0;
    }
}
