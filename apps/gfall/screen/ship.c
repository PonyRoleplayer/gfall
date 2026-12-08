#include "game/dagger/tables/settings.h"
#include "ship.h"

#include "engine/core/df.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/gfx/gfx.h"
#include "engine/ui/pic.h"
#include "engine/assets/mesh.h"
#include "engine/assets/texture.h"
#include "game/dagger/formats/arch3d.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/img.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/play/items/possessions.h"

/*
 * The bank's turning ship (bank_draw_preview, bank.c; docs/game.md, The ship preview): the ship under the pointer in the Buy Ship list turns in a window at the right of BANK01I0, a 3D model in a
 * screen rectangle (gfx_model_view). FALL.EXE shows ARCH3D 41506 (the small ship) and 41511 (the large), at (0, -100, -1500) looking along +z, flat light, no fog, turning with the BIOS clock: 2048
 * units in 128 ticks of 18.2065 a second (7.03 s a turn), a step of 2.8 degrees set from the clock, so the same for every visit. The window is the classic rectangle 165..267 x 27..117.
 * Ours: the large ship is seen from farther (it overflows the window end-on at 1500, as the original's does, and its '-' and '=' keys that moved the camera are not built).
 */
#define SHIP_SMALL_MODEL 41506
#define SHIP_LARGE_MODEL 41511
#define SHIP_COUNT 2
#define SHIP_PICS_MOST 16
#define SHIP_VIEW_X 165
#define SHIP_VIEW_Y 27
#define SHIP_VIEW_W 102
#define SHIP_VIEW_H 90
#define SHIP_EYE_HEIGHT 100.0f
#define SHIP_DISTANCE_SMALL GSF(SHIP_DISTANCE_SMALL)
#define SHIP_DISTANCE_LARGE GSF(SHIP_DISTANCE_LARGE)
/* The BIOS clock: a tick is 54.9 ms, 2048 turn units in 128 ticks (16 each: the yaw is ((ticks & 2047) << 4) & 2047). */
#define BIOS_TICK_MS_TENTHS 549u
#define TURN_UNITS 2048
#define TURN_UNITS_PER_TICK_SHIFT 4
#define CLASSIC_W 320
#define CLASSIC_H 200

static Mesh *g_mesh[SHIP_COUNT];
static df_u32 g_epoch = 0xffffffffu;
static ModelPicture g_pic[SHIP_COUNT][SHIP_PICS_MOST];
static int g_pic_id[SHIP_COUNT][SHIP_PICS_MOST];
static int g_pic_count[SHIP_COUNT];
static int g_open;

static int ship_model(int ship) { return ship ? SHIP_LARGE_MODEL : SHIP_SMALL_MODEL; }

static Mesh *load_mesh(int ship)
{
    Bsa *archive;
    const BsaRec *record;
    const df_u8 *bytes;
    Mesh *mesh;

    archive = bsa_open("ARCH3D.BSA");
    if (!archive) { return 0; }
    record = bsa_find_id(archive, (df_u32)ship_model(ship));
    bytes = record ? bsa_read_scratch(archive, record, BSA_SCRATCH_MODEL) : 0;
    mesh = bytes ? arch3d_load(bytes, record->size, (df_u32)ship_model(ship)) : 0;
    bsa_close(archive);
    return mesh;
}

/* The pictures the ship's faces use, each as a pic of its own square (gfx_model_picture), and every face's slot the index of its picture; a face with none is left past the count and not drawn. */
static void load_pictures(int ship, const df_u8 *rgb)
{
    static df_u8 pr[256], pg[256], pb[256];
    Mesh *mesh = g_mesh[ship];
    unsigned keys[SHIP_PICS_MOST];
    int i, k, n;

    for (i = 0; i < 256; i++) { pr[i] = rgb[i*3]; pg[i] = rgb[i*3+1]; pb[i] = rgb[i*3+2]; }
    n = 0;
    for (i = 0; i < mesh->ntris; i++) {
        Tri *tri = &mesh->tris[i];
        unsigned key = ((unsigned)tri->tex_file << 16) | tri->tex_image;
        Image *img;

        for (k = 0; k < n && keys[k] != key; k++) { }
        if (k == n) {
            tri->slot = SHIP_PICS_MOST;
            if (n >= SHIP_PICS_MOST) { continue; }
            img = texture_load(tri->tex_file, tri->tex_image);
            if (!img || !img->pot) { continue; }
            if ((img->width & (img->width-1)) || (img->height & (img->height-1))) { texture_smooth(img, pr, pg, pb); }
            if (img->pot_w != img->pot_h || img->pot_w > PIC_TILE_MAX) { continue; }
            g_pic_id[ship][n] = pic_load(img->pot, img->pot_w, img->pot_h, rgb, 0);
            if (!g_pic_id[ship][n]) { continue; }
            gfx_model_picture(img, g_pic_id[ship][n], &g_pic[ship][n]);
            keys[n] = key; k = n++;
        }
        tri->slot = (df_u16)k;
    }
    g_pic_count[ship] = n;
}

static void open_preview(void)
{
    df_u8 rgb[768];
    int ship;

    if (!img_art_palette(rgb)) { return; }
    if (g_epoch != mem_epoch()) { for (ship = 0; ship < SHIP_COUNT; ship++) { g_mesh[ship] = 0; } g_epoch = mem_epoch(); }
    for (ship = 0; ship < SHIP_COUNT; ship++) {
        if (!g_mesh[ship]) { g_mesh[ship] = load_mesh(ship); }
        if (g_mesh[ship]) { load_pictures(ship, rgb); }
    }
    g_open = 1;
}

static void close_preview(void)
{
    int ship, k;

    for (ship = 0; ship < SHIP_COUNT; ship++) {
        for (k = 0; k < g_pic_count[ship]; k++) { pic_free(g_pic_id[ship][k]); g_pic_id[ship][k] = 0; }
        g_pic_count[ship] = 0;
    }
    g_open = 0;
}

void gfall_ship_preview(unsigned ms)
{
    const Possessions *view = possessions_state();
    int showing, ship, top, bottom, width, scale_h;
    unsigned ticks;
    float yaw;

    showing = view->page == VIEW_BANK && view->prompt == PROMPT_LIST && view->list_ships;
    if (!showing) { if (g_open) { close_preview(); } return; }
    if (!g_open) { open_preview(); }
    ship = view->list_hover ? 1 : 0;
    if (!g_mesh[ship] || !g_pic_count[ship]) { return; }
    ticks = ms*10u/BIOS_TICK_MS_TENTHS;
    yaw = (float)(((ticks & (TURN_UNITS-1u)) << TURN_UNITS_PER_TICK_SHIFT) & (TURN_UNITS-1u))*(DF_TAU/(float)TURN_UNITS);
    /* The classic rectangle into screen pixels as the pictures' are (hud_blit_part). */
    width = df_view_w(); scale_h = width*CLASSIC_H/CLASSIC_W;
    top = (CLASSIC_H-SHIP_VIEW_Y)*scale_h/CLASSIC_H;
    bottom = (CLASSIC_H-SHIP_VIEW_Y-SHIP_VIEW_H)*scale_h/CLASSIC_H;
    gfx_model_view(g_mesh[ship], g_pic[ship], g_pic_count[ship], SHIP_VIEW_X*width/CLASSIC_W, top,
                   (SHIP_VIEW_X+SHIP_VIEW_W)*width/CLASSIC_W-SHIP_VIEW_X*width/CLASSIC_W, top-bottom,
                   yaw, ship ? SHIP_DISTANCE_LARGE : SHIP_DISTANCE_SMALL, SHIP_EYE_HEIGHT);
}
