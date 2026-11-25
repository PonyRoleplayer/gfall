#ifndef ENG_GFX_SKY_H
#define ENG_GFX_SKY_H

#include "engine/assets/sky.h"

/*
 * The sky on the card. Read docs/daylight.md before editing.
 *
 * The circle of the horizon, SKY_W by SKY_H, goes up as SKY_TILES
 * squares of 256, P_8 in the sky's own palette: 64 KB each, 256 KB in
 * all, uploaded before the level's pictures so the texture budget sees
 * the room left. Rows past SKY_H repeat the horizon row, so a clamped
 * read below the picture is the horizon. A new picture is read and
 * sent to the same places only when the hour changes the sky's key.
 */
#define SKY_TILES 4
#define SKY_TILE 256
/*
 * The dome above the picture: SKY_CAP squared RGB 565 (32 KB), made from
 * the picture each time it changes. Column u is the top rows' colour of
 * the picture's SKY_W / SKY_CAP columns at u; it blends down the rows to
 * the top rows' mean at the last row, the zenith. Stretching the top row
 * up to the zenith instead streaked it into a starburst overhead.
 */
#define SKY_CAP 128

/*
 * Reserve the tiles and send the picture for minute and the weather's
 * sky (WEATHER_SKY_*). 0 when there is no room.
 */
int sky_prepare(const Sky *sky, float minute, int weather);
/* Forget the tiles: the card was reset. */
void sky_reset(void);
/* Send the picture for minute and weather when its key differs from the one on the card. */
void sky_update(float minute, int weather);
/* Another sky for the same tiles (another climate): its picture goes up at the next sky_update. */
void sky_change(const Sky *sky);
/* 1 when a sky is on the card. */
int sky_ready(void);
df_u32 sky_tile(int i);
df_u32 sky_cap(void);
/* The palette the tiles are drawn with, 768 bytes. */
const df_u8 *sky_palette(void);
/*
 * Tile i's palette: the sky's, or while a new picture is coming in a
 * tile a frame (sky_update), the new one's for the tiles already sent.
 */
const df_u8 *sky_tile_palette(int i);
/* Mean colour of the bottom rows (the fog) and of the top row (the zenith). */
void sky_horizon(int *r, int *g, int *b);
void sky_zenith(int *r, int *g, int *b);
/* Switch. Off draws outdoor places on the viewer's background, as before. */
void sky_set_on(int on);
int sky_on(void);

/*
 * Bodies on the sky (docs/daylight.md, Bodies on the sky): up to
 * SKY_BODIES pictures a game puts on the dome, the moons. Each has a
 * room of its own on the card, SKY_BODY_SIDE square in ARGB 1555
 * (SKY_BODY_SIDE^2 x 2 bytes, 8 KB), taken with the sky's tiles at
 * sky_prepare, before the place's pictures. A picture goes into its room
 * when the game gives it, and again with every place: the engine keeps
 * a copy. They are drawn in the sky pass after the dome, as cutouts, with
 * no depth and no fog, faded as the sky fades, and gone whenever the sky
 * is (thick fog, under water, the switch, a place with no sky). They
 * turn with the camera, never move with where it stands.
 */
#define SKY_BODIES 4
#define SKY_BODY_SIDE 64
/* The widest a body is drawn, either way, radians: past a right angle its corners would run off to infinity. */
#define SKY_BODY_ARC_MAX 1.5f

typedef struct SkyBody {
    /* Its direction on the dome, radians: yaw as the camera's (0 toward world +Z, positive toward +X); pitch up from the horizon. */
    float yaw;
    float pitch;
    /* How wide and how tall it is drawn, radians across, each at most SKY_BODY_ARC_MAX. */
    float width;
    float height;
    /* 0xRRGGBB times the picture: 0xffffff draws it as it is. */
    df_u32 tint;
    /* Opacity 0..255 (0 hides it), times the sky's own fade. */
    int alpha;
} SkyBody;

/*
 * Body slot's picture: w by h indices (each 1..SKY_BODY_SIDE), 0 clear,
 * under rgb (768 bytes, 0..255). Copied and sent to the card now if the
 * sky is up, else at the next sky_prepare; one picture's upload, never
 * one a frame. Give it when the picture changes (a moon's phase), not
 * every frame. 0 when the slot or the size is out of range.
 */
int sky_body_picture(int slot, const df_u8 *pixels, int w, int h, const df_u8 *rgb);
/* Where body slot is and how it looks; 0 hides it. Its corners are worked out here: call it each frame or when the hour changes. */
void sky_set_body(int slot, const SkyBody *b);
/* Every body hidden and its picture forgotten. */
void sky_clear_bodies(void);
/*
 * For the sky pass: 1 when body slot is drawn (placed, with a picture,
 * on the card, alpha over 0); its card handle, its corners a unit out
 * from the eye (skybody.h, top-left first, clockwise), its picture's
 * size in texels at the top-left of its room, its tint and opacity.
 */
int sky_body(int slot, df_u32 *tex, float corners[4][3], int *w, int *h, df_u32 *tint, int *alpha);

#endif
