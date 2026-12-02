#ifndef DF_WRES_H
#define DF_WRES_H

#include "engine/assets/level.h"
#include "game/dagger/formats/rdb.h"

/*
 * A streamed world's pictures and meshes (docs/streaming.md, Memory
 * that can be freed). One set at a time, for the stream's session.
 *
 * Pictures. A picture is its TEXTURE archive, its record and its use (a
 * wall tiles, a sprite is padded or a sheet of frames: the same record
 * used both ways is two pictures). Its slot stays while anything may
 * keep its number, since meshes keep slot numbers in their triangles;
 * the level's images, cutout and glass arrays are indexed by it. A chunk
 * acquires the pictures it draws and releases them when it goes. A
 * picture's pixels (and its mip chain, texcache_stream_set) live while
 * any chunk holds it and for as long after as the RAM cap allows:
 * wres_trim frees the least recently released first.
 *
 * Slots given back. A slot is kept by its number in a cached mesh's
 * triangles, or by whoever holds it (wres_hold, wres_acquire): a chunk,
 * the townspeople's sets, the game's pictures and creatures. Nothing
 * else may keep one. With every chunk and every mesh gone (wild_restart),
 * wres_reclaim gives back each slot nothing holds, for the next picture;
 * wres_crowded says when that is wanted.
 *
 * Meshes. Read once for the session per climate variant (a model's
 * faces name the climate's pictures: swap_climate), in a heap of their
 * own; their faces are given picture slots when first read.
 */

enum {
    WRES_WALL,
    WRES_SPRITE
};

#define WRES_PICTURES 4096
/*
 * Free slots below which the stream should start again and win slots
 * back (wres_crowded, wild_crowded): more than a fill round the camera
 * takes between that answer and the restart, a frame's chunk steps or
 * one whole fill (Daggerfall's round, its people and a walk east: 420).
 */
#define WRES_SLOTS_SPARE 768
/* RAM for pictures nothing holds, and for meshes, before wres_trim and wres_full act. */
#define WRES_PICTURE_RAM (8u * 1024u * 1024u)
#define WRES_MESH_RAM (10u * 1024u * 1024u)

/* Start a session: pictures through pal; level's picture arrays become the session's. */
int wres_begin(const Palette *pal, Level *level);
void wres_end(void);

/*
 * The slot of a picture, registered if new (nothing is loaded). -1 when
 * the table is full. The number is good while the picture is held, or
 * while a cached mesh's triangles name it: see Slots given back.
 */
int wres_slot(int file, int record, int use);
/* Hold slot's picture: its pixels and its card copies are made if they are not. 1 when it is ready. */
int wres_acquire(int slot);
/*
 * The same in pieces, so a chunk's step is never a whole picture (a
 * file read, a stretch or a sheet, and a mip chain: past a frame's
 * budget on the 233): wres_hold counts the chunk in; wres_load does the
 * next part of reading it, the pixels then the chain and card copy,
 * returning 1 when it did a part, 0 when there was none left to do (in
 * RAM already, failed before, or made by the game). Call it until 0;
 * the picture is not drawn until its last part is done.
 */
void wres_hold(int slot);
int wres_load(int slot);
void wres_release(int slot);
const Image *wres_image(int slot);
/* The archive and record slot reads. 0 for a free or game-made slot. */
int wres_picture(int slot, int *file, int *record);
/*
 * A picture the game made, a far chunk's ground: a slot of its own,
 * given back by wres_forget, and its card copies made (density texels
 * a world unit). The image stays the caller's and must outlive the slot.
 */
int wres_dynamic(Image *img, float density);
void wres_forget(int slot);
/* Free unheld pictures, the least recently released first, until their RAM is under cap. */
void wres_trim(df_u32 cap);

/* The mesh cache for a climate family (TEX_*) and season (winter 1), for rmb_load. */
ArchEnt *wres_meshes(int family, int winter, int **count);
/* The meshes' heap, for arch_cache_heap while a block is read. */
struct MemHeap *wres_mesh_heap(void);
/* Give a mesh's faces their pictures in family and season, once (its slot keys mark it done). */
void wres_paint(Mesh *mesh, int family, int winter);
/* The same with the archive each face shows given by a rule (a dungeon's remap, world_face_archive). */
void wres_paint_by(Mesh *mesh, int (*face)(void *user, int archive, int record), void *user);
/* The mesh cache for a dungeon, painted by its own remap (one dungeon a session). */
ArchEnt *wres_meshes_dungeon(int **count);
/* 1 when the meshes' RAM has passed WRES_MESH_RAM: the stream should start again. */
int wres_full(void);
/* Every mesh goes, its heap with it; read again as chunks ask. Only with no chunk holding one. */
void wres_meshes_reset(void);
/*
 * 1 when fewer than WRES_SLOTS_SPARE slots are free and at least that
 * many are held by nothing: a restart would win them back. Counts kept
 * as slots come and go, so it costs nothing a frame.
 */
int wres_crowded(void);
/*
 * Every slot nothing holds is free again: its pixels, chain and card
 * copies go, its number is the next picture's. Only once no chunk and no
 * cached mesh is left (stream_reload, then wres_meshes_reset). A held
 * slot keeps its number, the pictures the game and the townspeople took
 * among them. The slots given back.
 */
int wres_reclaim(void);

/* Slots registered, pictures in RAM, their bytes, pictures held; meshes and their bytes. */
void wres_stats(int *slots, int *in_ram, df_u32 *ram, int *held, int *meshes, df_u32 *mesh_ram);

#endif
