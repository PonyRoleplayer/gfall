/*
 * A glide2x.dll that draws nothing: a Voodoo 1 with 4 MB of frame buffer
 * and a 2 MB TMU, for timing the engine's own side of a frame under wine.
 * It counts what it is sent (stub_counts).
 */
#define WIN32_LEAN_AND_MEAN
#define FX_GLIDE_NO_FUNC_PROTO
#include <windows.h>
#include <glide.h>

#define X __declspec(dllexport) __stdcall
#define TMU_BYTES (2u * 1024u * 1024u)

static unsigned g_tris, g_polys, g_poly_verts, g_lines, g_downloads, g_download_bytes, g_swaps, g_states;
/* Every vertex's bytes hashed, for a change that must send the card the same (stub_hash). */
static unsigned g_hash;

static void hash_verts(const GrVertex *v, int n)
{
    const unsigned *w = (const unsigned *)v;
    int i, words = n * (int)(sizeof(GrVertex) / sizeof(unsigned));
    for (i = 0; i < words; i++) { g_hash = g_hash * 1000003u + w[i]; }
}

__declspec(dllexport) unsigned stub_hash(void)
{
    unsigned h = g_hash;
    g_hash = 0;
    return h;
}

__declspec(dllexport) void stub_counts(unsigned *out)
{
    out[0] = g_tris; out[1] = g_polys; out[2] = g_poly_verts; out[3] = g_lines;
    out[4] = g_downloads; out[5] = g_download_bytes; out[6] = g_swaps; out[7] = g_states;
    g_tris = g_polys = g_poly_verts = g_lines = g_downloads = g_download_bytes = g_swaps = g_states = 0;
}

static unsigned mip_bytes(GrLOD_t small, GrLOD_t large, GrAspectRatio_t aspect, GrTextureFormat_t fmt)
{
    unsigned sum = 0, bpp = fmt >= GR_TEXFMT_16BIT ? 2u : 1u;
    int lod, ratio_log, s, w, h;

    ratio_log = (int)aspect - 3; /* <0 wide, >0 tall */
    for (lod = large; lod <= small; lod++) {
        s = 256 >> lod;
        w = s; h = s;
        if (ratio_log < 0) { h = s >> -ratio_log; } else if (ratio_log > 0) { w = s >> ratio_log; }
        if (w < 1) { w = 1; }
        if (h < 1) { h = 1; }
        sum += (unsigned)(w * h) * bpp;
    }
    return (sum + 7u) & ~7u;
}

X void grGlideInit(void) {}
X void grGlideShutdown(void) {}
X FxBool grSstQueryHardware(GrHwConfiguration *hw)
{
    ZeroMemory(hw, sizeof(*hw));
    hw->num_sst = 1;
    hw->SSTs[0].type = GR_SSTTYPE_VOODOO;
    hw->SSTs[0].sstBoard.VoodooConfig.fbRam = 4;
    hw->SSTs[0].sstBoard.VoodooConfig.fbiRev = 2;
    hw->SSTs[0].sstBoard.VoodooConfig.nTexelfx = 1;
    hw->SSTs[0].sstBoard.VoodooConfig.tmuConfig[0].tmuRev = 1;
    hw->SSTs[0].sstBoard.VoodooConfig.tmuConfig[0].tmuRam = 2;
    return FXTRUE;
}
X void grSstSelect(int which) { (void)which; }
X FxBool grSstWinOpen(FxU32 hwnd, GrScreenResolution_t res, GrScreenRefresh_t refresh, GrColorFormat_t fmt,
                      GrOriginLocation_t origin, int nc, int na)
{ (void)hwnd; (void)res; (void)refresh; (void)fmt; (void)origin; (void)nc; (void)na; return FXTRUE; }
X void grSstWinClose(void) {}
X void grCullMode(GrCullMode_t m) { (void)m; g_states++; }
X void grDepthBufferMode(GrDepthBufferMode_t m) { (void)m; g_states++; }
X void grDepthBufferFunction(GrCmpFnc_t f) { (void)f; g_states++; }
X void grDepthMask(FxBool m) { (void)m; g_states++; }
X void grColorCombine(GrCombineFunction_t f, GrCombineFactor_t a, GrCombineLocal_t l, GrCombineOther_t o, FxBool i)
{ (void)f; (void)a; (void)l; (void)o; (void)i; g_states++; }
X void grBufferClear(GrColor_t c, GrAlpha_t a, FxU16 d) { (void)c; (void)a; (void)d; }
X void grBufferSwap(int i) { (void)i; g_swaps++; }
X void grDrawTriangle(const GrVertex *a, const GrVertex *b, const GrVertex *c) { hash_verts(a, 1); hash_verts(b, 1); hash_verts(c, 1); g_tris++; }
X FxU32 grTexCalcMemRequired(GrLOD_t lmin, GrLOD_t lmax, GrAspectRatio_t asp, GrTextureFormat_t fmt)
{ return mip_bytes(lmin, lmax, asp, fmt); }
X FxU32 grTexTextureMemRequired(FxU32 eo, GrTexInfo *info)
{ (void)eo; return mip_bytes(info->smallLod, info->largeLod, info->aspectRatio, info->format); }
X FxU32 grTexMinAddress(GrChipID_t t) { (void)t; return 0; }
X FxU32 grTexMaxAddress(GrChipID_t t) { (void)t; return TMU_BYTES; }
X void grTexSource(GrChipID_t t, FxU32 s, FxU32 eo, GrTexInfo *i) { (void)t; (void)s; (void)eo; (void)i; g_states++; }
X void grTexClampMode(GrChipID_t t, GrTextureClampMode_t s, GrTextureClampMode_t u) { (void)t; (void)s; (void)u; g_states++; }
X void grTexCombine(GrChipID_t t, GrCombineFunction_t a, GrCombineFactor_t b, GrCombineFunction_t c, GrCombineFactor_t d,
                   FxBool e, FxBool f) { (void)t; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; g_states++; }
X void grTexFilterMode(GrChipID_t t, GrTextureFilterMode_t a, GrTextureFilterMode_t b) { (void)t; (void)a; (void)b; g_states++; }
X void grTexDownloadMipMap(GrChipID_t t, FxU32 s, FxU32 eo, GrTexInfo *i)
{ (void)t; (void)s; (void)eo; g_downloads++; g_download_bytes += mip_bytes(i->smallLod, i->largeLod, i->aspectRatio, i->format); }
X void grTexDownloadTable(GrChipID_t t, GrTexTable_t ty, void *d) { (void)t; (void)ty; (void)d; g_states++; }
X void grTexMipMapMode(GrChipID_t t, GrMipMapMode_t m, FxBool b) { (void)t; (void)m; (void)b; g_states++; }
X void grFogMode(GrFogMode_t m) { (void)m; g_states++; }
X void grFogColorValue(GrColor_t c) { (void)c; g_states++; }
X void grFogTable(const GrFog_t *t) { (void)t; g_states++; }
X void grAlphaCombine(GrCombineFunction_t f, GrCombineFactor_t a, GrCombineLocal_t l, GrCombineOther_t o, FxBool i)
{ (void)f; (void)a; (void)l; (void)o; (void)i; g_states++; }
X void grAlphaTestFunction(GrCmpFnc_t f) { (void)f; g_states++; }
X void grAlphaTestReferenceValue(GrAlpha_t v) { (void)v; g_states++; }
X void grAlphaBlendFunction(GrAlphaBlendFnc_t a, GrAlphaBlendFnc_t b, GrAlphaBlendFnc_t c, GrAlphaBlendFnc_t d)
{ (void)a; (void)b; (void)c; (void)d; g_states++; }
X void grDrawLine(const GrVertex *a, const GrVertex *b) { (void)a; (void)b; g_lines++; }
X void grConstantColorValue(GrColor_t v) { (void)v; g_states++; }
X void grDrawPlanarPolygonVertexList(int n, const GrVertex v[]) { hash_verts(v, n); g_polys++; g_poly_verts += (unsigned)n; }
X int grBufferNumPending(void) { return 0; }
X FxBool grSstControl(FxU32 c) { (void)c; return FXTRUE; }
X FxBool grLfbReadRegion(GrBuffer_t s, FxU32 x, FxU32 y, FxU32 w, FxU32 h, FxU32 st, void *d)
{ (void)s; (void)x; (void)y; (void)w; (void)h; (void)st; (void)d; return FXFALSE; }
X FxBool grLfbWriteRegion(GrBuffer_t d, FxU32 x, FxU32 y, GrLfbSrcFmt_t f, FxU32 w, FxU32 h, FxI32 st, void *s)
{ (void)d; (void)x; (void)y; (void)f; (void)w; (void)h; (void)st; (void)s; return FXTRUE; }
X void grChromakeyMode(GrChromakeyMode_t m) { (void)m; g_states++; }
X void grChromakeyValue(GrColor_t v) { (void)v; g_states++; }
