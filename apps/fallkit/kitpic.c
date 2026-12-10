#include "kitpic.h"

#include "engine/assets/palette.h"
#include "engine/assets/texture.h"
#include "engine/assets/vfs.h"
#include "engine/core/mem.h"
#include "game/dagger/formats/palette.h"
#include "game/dagger/formats/texture.h"

#include <stdlib.h>
#include <string.h>

/* See kitpic.h and docs/fallkit.md, 13. */

/*
 * A TEXTURE.### as texture.c reads it: a file header of the record count (i16) and a name of
 * NAME_BYTES; a RECORD_HEADER-byte header a record holding its record's position (i32 at
 * +HEADER_POSITION); then each record: a RECORD_HEAD-byte head (x and y offsets, width, height,
 * compression, the record's size, the data's offset from the record, an unknown i16, the frame
 * count, the frame time, the x and y scale) and its data. Uncompressed data is one row of
 * ROW_BYTES a row of the picture, the picture's width of it used.
 */
#define FILE_HEAD 26
#define NAME_BYTES 24
#define RECORD_HEADER 20
#define HEADER_POSITION 2
#define RECORD_HEAD 28
#define ROW_BYTES KITPIC_SIDE
#define AT_WIDTH 4
#define AT_HEIGHT 6
#define AT_COMPRESSION 8
#define AT_SIZE 10
#define AT_DATA 14
#define AT_FRAMES 20
/* The records a file may say it holds at most (texture.c refuses more). */
#define RECORDS_MOST 1024
/* Compression 0: an uncompressed record (texture.c reads anything but its two RLE codes so). */
#define UNCOMPRESSED 0

static Palette g_pal;
static int g_pal_ok;

int kitpic_palette_load(void)
{
    df_u8 *bytes;
    df_u32 n = 0;

    if (g_pal_ok) { return 1; }
    bytes = vfs_read(KITPIC_PALETTE, &n);
    g_pal_ok = bytes && palette_load(bytes, n, &g_pal);
    return g_pal_ok;
}

void kitpic_palette_forget(void) { g_pal_ok = 0; }

void kitpic_colour(int i, int *r, int *g, int *b)
{
    i &= 255;
    *r = g_pal.r[i]; *g = g_pal.g[i]; *b = g_pal.b[i];
}

int kitpic_nearest(int r, int g, int b)
{
    long best = -1;
    int i, pick = 1;

    for (i = 1; i < 256; i++) {
        long dr = r - g_pal.r[i], dg = g - g_pal.g[i], db = b - g_pal.b[i];
        long d = dr * dr + dg * dg + db * db;

        if (best < 0 || d < best) { best = d; pick = i; }
    }
    return pick;
}

df_u8 *kitpic_rgba(const df_u8 *index, int w, int h)
{
    df_u8 *out;
    int i;

    if (!index || w < 1 || h < 1) { return 0; }
    out = (df_u8 *)malloc((size_t)(w * h * 4));
    if (!out) { return 0; }
    for (i = 0; i < w * h; i++) {
        int c = index[i];

        out[i * 4 + 0] = g_pal.r[c];
        out[i * 4 + 1] = g_pal.g[c];
        out[i * 4 + 2] = g_pal.b[c];
        out[i * 4 + 3] = (df_u8)(c ? 255 : 0);
    }
    return out;
}

df_u8 *kitpic_quantize(const df_u8 *rgba, int w, int h)
{
    df_u8 *out;
    int i;

    if (!rgba || w < 1 || h < 1) { return 0; }
    out = (df_u8 *)malloc((size_t)(w * h));
    if (!out) { return 0; }
    for (i = 0; i < w * h; i++) {
        const df_u8 *p = rgba + i * 4;

        out[i] = (df_u8)(p[3] < KITPIC_ALPHA_CUT ? 0 : kitpic_nearest(p[0], p[1], p[2]));
    }
    return out;
}

df_u8 *kitpic_texture_index(int file, int record, int frame, int *w, int *h)
{
    MemHeap *heap, *prev;
    Image *img;
    df_u8 *out = 0;

    *w = *h = 0;
    /* TEXTURE.000 and .001 are colours the reader makes, not pictures in a file. */
    if (file < 2) { return 0; }
    heap = mem_heap_new();
    if (!heap) { return 0; }
    prev = mem_heap_use(heap);
    img = texture_load_frame(file, record, frame);
    if (img && img->index && img->width > 0 && img->height > 0) {
        out = (df_u8 *)malloc((size_t)(img->width * img->height));
        if (out) { memcpy(out, img->index, (size_t)(img->width * img->height)); *w = img->width; *h = img->height; }
    }
    mem_heap_use(prev);
    mem_heap_delete(heap);
    return out;
}

df_u8 *kitpic_texture_rgba(int file, int record, int frame, int *w, int *h)
{
    df_u8 *index = kitpic_texture_index(file, record, frame, w, h), *out;

    if (!index) { return 0; }
    out = kitpic_rgba(index, *w, *h);
    free(index);
    return out;
}

int kitpic_records(int file) { return file < 2 ? 0 : texture_record_count(file); }
int kitpic_frames(int file, int record) { return file < 2 ? 0 : texture_frame_count(file, record); }
int kitpic_frame_ms(int file, int record) { return file < 2 ? 0 : texture_frame_ms(file, record); }

static void w16(df_u8 *p, int v) { p[0] = (df_u8)v; p[1] = (df_u8)(v >> 8); }
static void w32(df_u8 *p, df_u32 v) { p[0] = (df_u8)v; p[1] = (df_u8)(v >> 8); p[2] = (df_u8)(v >> 16); p[3] = (df_u8)(v >> 24); }
static int r16(const df_u8 *p) { return (int)(short)((unsigned)p[0] | ((unsigned)p[1] << 8)); }
static df_u32 r32(const df_u8 *p) { return (df_u32)p[0] | ((df_u32)p[1] << 8) | ((df_u32)p[2] << 16) | ((df_u32)p[3] << 24); }

df_u8 *kitpic_archive_bytes(const KitPicture *pics, int n, const char *name, df_u32 *size)
{
    df_u32 total, at;
    df_u8 *out;
    int i, y;

    *size = 0;
    if (n < 1 || n > RECORDS_MOST) { return 0; }
    total = FILE_HEAD + (df_u32)n * RECORD_HEADER;
    for (i = 0; i < n; i++) {
        if (!pics[i].index || pics[i].w < 1 || pics[i].h < 1 || pics[i].w > KITPIC_SIDE || pics[i].h > KITPIC_SIDE) { return 0; }
        total += RECORD_HEAD + (df_u32)pics[i].h * ROW_BYTES;
    }
    out = (df_u8 *)calloc(1, total);
    if (!out) { return 0; }
    w16(out, n);
    for (i = 0; name && name[i] && i < NAME_BYTES; i++) { out[2 + i] = (df_u8)name[i]; }
    at = FILE_HEAD + (df_u32)n * RECORD_HEADER;
    for (i = 0; i < n; i++) {
        df_u8 *rec = out + at;
        df_u32 bytes = RECORD_HEAD + (df_u32)pics[i].h * ROW_BYTES;

        w32(out + FILE_HEAD + i * RECORD_HEADER + HEADER_POSITION, at);
        w16(rec + AT_WIDTH, pics[i].w);
        w16(rec + AT_HEIGHT, pics[i].h);
        w16(rec + AT_COMPRESSION, UNCOMPRESSED);
        w32(rec + AT_SIZE, bytes);
        w32(rec + AT_DATA, RECORD_HEAD);
        w16(rec + AT_FRAMES, 1);
        for (y = 0; y < pics[i].h; y++) {
            memcpy(rec + RECORD_HEAD + y * ROW_BYTES, pics[i].index + y * pics[i].w, (size_t)pics[i].w);
        }
        at += bytes;
    }
    *size = total;
    return out;
}

int kitpic_archive_read(const df_u8 *bytes, df_u32 size, KitPicture *pics, int cap)
{
    int n, i, y;

    if (!bytes || size < FILE_HEAD) { return 0; }
    n = r16(bytes);
    if (n < 1 || n > cap || FILE_HEAD + (df_u32)n * RECORD_HEADER > size) { return 0; }
    for (i = 0; i < n; i++) {
        df_u32 at = r32(bytes + FILE_HEAD + i * RECORD_HEADER + HEADER_POSITION), data;
        int w, h;

        if (at + RECORD_HEAD > size) { break; }
        w = r16(bytes + at + AT_WIDTH); h = r16(bytes + at + AT_HEIGHT);
        data = at + r32(bytes + at + AT_DATA);
        if (r16(bytes + at + AT_COMPRESSION) != UNCOMPRESSED || r16(bytes + at + AT_FRAMES) != 1 ||
            w < 1 || h < 1 || w > KITPIC_SIDE || h > KITPIC_SIDE || data + (df_u32)(h - 1) * ROW_BYTES + (df_u32)w > size) { break; }
        pics[i].w = w; pics[i].h = h;
        pics[i].index = (df_u8 *)malloc((size_t)(w * h));
        if (!pics[i].index) { break; }
        for (y = 0; y < h; y++) { memcpy(pics[i].index + y * w, bytes + data + (df_u32)y * ROW_BYTES, (size_t)w); }
    }
    if (i < n) {
        while (i-- > 0) { kitpic_free(&pics[i]); }
        return 0;
    }
    return n;
}

void kitpic_free(KitPicture *p)
{
    free(p->index);
    p->index = 0;
    p->w = p->h = 0;
}
