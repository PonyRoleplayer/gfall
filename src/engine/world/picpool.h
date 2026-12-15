#ifndef ENG_PICPOOL_H
#define ENG_PICPOOL_H

#include "engine/assets/level.h"

/*
 * A streamed world's pictures (docs/world.md, Pictures). One pool at a
 * time, for a stream's session; the level's images, cutout and glass
 * arrays become its own.
 *
 * A picture is the game's key for it (any 32-bit number the game
 * chooses: an archive and record, a file's hash) and its use: a wall
 * tiles, a sprite is padded or a sheet of frames, so the same key used
 * both ways is two pictures. The game reads it (PicSource.decode); the
 * pool gives it a slot, its mip chain and its copy on the card
 * (texcache_stream_set), and frees it when nothing holds it and its RAM
 * passes the cap.
 *
 * Slots. A slot stays while anything may keep its number: meshes keep
 * slot numbers in their triangles. A chunk holds the pictures it draws
 * and releases them when it goes. With every chunk and every mesh gone,
 * picpool_reclaim gives back each slot nothing holds; picpool_crowded
 * says when that would win enough back.
 *
 * Reading is in pieces, so a chunk's step is never a whole picture:
 * picpool_hold counts a holder in; picpool_load does the next piece (the
 * game's step, its decode, then the chain and card copy), 1 when it did
 * one, 0 when none is left. A picture is not drawn until its last piece.
 *
 * Plain C over texcache's stream: hostcheck runs it with a fake card.
 */

enum {
    PICPOOL_WALL,
    PICPOOL_SPRITE
};

#define PICPOOL_MAX 4096
/* Free slots below which a restart should win slots back (picpool_crowded). */
#define PICPOOL_SPARE 768
/* RAM for pictures nothing holds before picpool_trim frees them, the least recently released first. */
#define PICPOOL_RAM (8u * 1024u * 1024u)
/* Texels a world unit a wall is drawn at unless the game says: a 64 picture across a 256 tile. */
#define PICPOOL_WALL_DENSITY 0.25f

typedef struct PicSource {
    /*
     * The next piece of what reading the picture needs before its decode
     * (a file read a piece a call): 1 when it may be decoded now, 0 when it
     * did a piece and wants another call. May be 0: always ready.
     */
    int (*step)(void *user, df_u32 key);
    /*
     * The picture laid out for its use, on the current heap (the pool
     * tracks what it allocates, to free it piece by piece): a wall
     * stretched to powers of two, a sprite padded or a sheet of its
     * frames (docs/sprites.md). frame is a wall's frame, 0 for any other.
     * 0 when it does not read.
     */
    Image *(*decode)(void *user, df_u32 key, int use, int frame);
    /* A wall's frames and each one's time in ms: how many, 1 for a still one. May be 0: walls are still. */
    int (*frames)(void *user, df_u32 key, int *ms);
    /* Texels a world unit the picture is drawn at. May be 0: PICPOOL_WALL_DENSITY for a wall, 1 for a sprite. */
    float (*density)(void *user, df_u32 key, int use, const Image *img);
    /* 1 when a wall's picture is glass, lit at night (Level.glass). May be 0: none is. */
    int (*glass)(void *user, df_u32 key);
    void *user;
} PicSource;

/* Start a pool: level's picture arrays become its own. 0 when out of memory. */
int picpool_begin(const PicSource *src, Level *level);
void picpool_end(void);
int picpool_active(void);

/* The slot of a picture, registered if new (nothing read). -1 when the pool is full. */
int picpool_slot(df_u32 key, int use);
void picpool_hold(int slot);
int picpool_load(int slot);
void picpool_release(int slot);
/* Hold and read it whole now (not under a frame's budget). 1 when it is ready. */
int picpool_acquire(int slot);
const Image *picpool_image(int slot);
/* Texels a world unit the slot's picture is drawn at, once it is read (0 before): a sprite's size in units is its image's over this. */
float picpool_density(int slot);
/* The key and use slot reads: 0 for a free or game-made slot. */
int picpool_key(int slot, df_u32 *key, int *use);
/*
 * A picture the game made (a far chunk's ground): a slot of its own,
 * given back by picpool_forget, its card copies made (density texels a
 * world unit). The image stays the caller's and must outlive the slot.
 */
int picpool_dynamic(Image *img, float density);
void picpool_forget(int slot);
/* Free unheld pictures, the least recently released first, until their RAM is under cap. */
void picpool_trim(df_u32 cap);
/* 1 when fewer than PICPOOL_SPARE slots are free and at least that many are held by nothing. */
int picpool_crowded(void);
/* Every slot nothing holds is free again. Only once no chunk and no cached mesh keeps a number. How many. */
int picpool_reclaim(void);
/* Slots in use, pictures in RAM, their bytes, pictures held. */
void picpool_stats(int *slots, int *in_ram, df_u32 *ram, int *held);

#endif
