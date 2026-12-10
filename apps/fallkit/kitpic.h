#ifndef FALLKIT_KITPIC_H
#define FALLKIT_KITPIC_H

#include "engine/core/df.h"

/*
 * FALLKIT's pictures (docs/fallkit.md, 13): Daggerfall's palette pictures to RGBA for the
 * window, a modder's RGBA picture to palette indices, and the TEXTURE.### a plugin's pictures
 * are written as. No window: the host test reads and writes them, and checks the writer
 * against the game's own reader (formats/texture.c).
 *
 * RGBA is four bytes a pixel, rows top down, no padding: what a cairo image surface takes once
 * the bytes are swapped to its order (the window does that). Buffers returned here are malloc'd
 * and the caller frees them with free().
 */

/* A record the kit writes is uncompressed: rows of this many bytes, as Daggerfall's files have them (texture.c, read_uncompressed), so a picture is at most this wide; and at most this high. */
#define KITPIC_SIDE 256
/* The palette the game draws TEXTURE pictures with (places/dunstream.c, DATFALL). */
#define KITPIC_PALETTE "ART_PAL.COL"
/* An alpha under this is transparent (index 0) when a picture is brought in. */
#define KITPIC_ALPHA_CUT 128

typedef struct KitPicture {
    int w;
    int h;
    /* w * h palette indices, malloc'd; 0 is transparent. */
    df_u8 *index;
} KitPicture;

/* ART_PAL.COL from the mounted ARENA2, read once a project. 1 when it is there. */
int kitpic_palette_load(void);
void kitpic_palette_forget(void);
/* The palette's colour of index i. */
void kitpic_colour(int i, int *r, int *g, int *b);
/* The index of 1..255 whose colour is nearest r, g, b (squared RGB distance; the lowest index on a tie). */
int kitpic_nearest(int r, int g, int b);

/* Indices to RGBA through the palette, index 0 clear. */
df_u8 *kitpic_rgba(const df_u8 *index, int w, int h);
/* RGBA to indices: an alpha under KITPIC_ALPHA_CUT is 0, every other pixel its nearest colour. */
df_u8 *kitpic_quantize(const df_u8 *rgba, int w, int h);

/* Frame `frame` of record `record` of TEXTURE.`file`, through the game's reader (a mod's file when one brings it), as RGBA. 0 when there is none. */
df_u8 *kitpic_texture_rgba(int file, int record, int frame, int *w, int *h);
/* The same as palette indices. */
df_u8 *kitpic_texture_index(int file, int record, int frame, int *w, int *h);
/* How many records and frames: the game's reader's counts (0 when the file or record is not there). */
int kitpic_records(int file);
int kitpic_frames(int file, int record);
/* A frame's time in milliseconds, 0 for a still picture. */
int kitpic_frame_ms(int file, int record);

/* The bytes of a TEXTURE.### holding these pictures, each one uncompressed record of one frame, under the name given (24 characters kept). malloc'd; 0 when a picture is too large or empty. */
df_u8 *kitpic_archive_bytes(const KitPicture *pics, int n, const char *name, df_u32 *size);
/* The pictures of an archive kitpic_archive_bytes wrote: how many, 0 when it holds a record of another kind. Each index is malloc'd. */
int kitpic_archive_read(const df_u8 *bytes, df_u32 size, KitPicture *pics, int cap);
void kitpic_free(KitPicture *p);

#endif
