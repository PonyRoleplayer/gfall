/*
 * The host has no card. The game's code puts pictures on it through
 * texcache, which talks to Glide and is not built for the host: these
 * stand in, for hostcheck and for dfrec, which link the game's code.
 */
struct Image;

int texcache_stream_set(int slot, const struct Image *img, int cutout, float density)
{
    (void)slot;
    (void)img;
    (void)cutout;
    (void)density;
    return 0;
}

void texcache_stream_drop(int slot)
{
    (void)slot;
}

/* No card on the host: a place's late pictures (a creature's) are only counted. */
static int g_resident_adds;

int texcache_resident_add(int slot, const struct Image *img, int cutout, float density)
{
    (void)slot;
    (void)cutout;
    (void)density;
    g_resident_adds += img != 0;
    return img != 0;
}

/* No card, no world frame: nothing lights the eye (gfx.c's gfx_eye_light, white when unlit), so a hand keeps the art's own palette on the host. */
unsigned int gfx_eye_light(void)
{
    return 0xffffffu;
}

/*
 * The sky's bodies: the engine's sky.c is not on the host, so what the game gives it is kept for a test to read
 * (g_host_body_*): the picture last given (its size and how many times), and the body last placed.
 */
#include "engine/gfx/sky.h"
SkyBody g_host_body[SKY_BODIES];
int g_host_body_shown[SKY_BODIES], g_host_body_pictures[SKY_BODIES], g_host_body_w[SKY_BODIES], g_host_body_h[SKY_BODIES];

int sky_body_picture(int slot, const df_u8 *pixels, int w, int h, const df_u8 *rgb)
{
    if (slot < 0 || slot >= SKY_BODIES || !pixels || !rgb || w < 1 || h < 1 || w > SKY_BODY_SIDE || h > SKY_BODY_SIDE) { return 0; }
    g_host_body_pictures[slot]++; g_host_body_w[slot] = w; g_host_body_h[slot] = h;
    return 1;
}

void sky_set_body(int slot, const SkyBody *b)
{
    if (slot < 0 || slot >= SKY_BODIES) { return; }
    g_host_body_shown[slot] = b != 0;
    if (b) { g_host_body[slot] = *b; }
}
