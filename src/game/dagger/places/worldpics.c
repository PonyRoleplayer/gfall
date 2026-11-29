#include "game/dagger/places/world_internal.h"

/*
 * A place's pictures (split from world.c on 2026-11-29): the slot each TEXTURE record takes in the place's image list, the dungeon's picture table and the face archives it swaps, a
 * model's texture keys, an animated record's sheet of frames, the paint pass that gives every face and flat its slot, and the town's window glass. docs/sprites.md and docs/memory.md.
 */
int wld_find_slot(const World *world, df_u16 file, df_u16 image)
{
    int i;

    for (i = 0; i < world->nimages; i++) {
        if (world->key_file[i] == file && world->key_image[i] == image) {
            return i;
        }
    }
    return -1;
}

int wld_add_file(World *world, int file)
{
    int i;

    for (i = 0; i < world->nfiles; i++) {
        if (world->files[i] == file) {
            return 1;
        }
    }
    if (world->nfiles >= MAX_FILES) {
        wld_why("too many texture files");
        return 0;
    }
    world->files[world->nfiles++] = file;
    return 1;
}

/* DFU billboard size, in native units. Truncates toward zero, as a cast does. */
int wld_flat_extent(int pixels, int scale)
{
    return texture_extent(pixels, scale);
}

/* A record's frame through the "texture" loader. 0 when it cannot be read. */
Image *wld_load_frame(int file, int image, int frame)
{
    TexLoad req;

    req.file = file;
    req.image = image;
    req.frame = frame;
    req.out = 0;
    if (!loader_call("texture", 0, 0, 0, &req)) {
        return 0;
    }
    return req.out;
}

/*
 * A wall of several frames (a model face whose record has them: the
 * forge and fireplace fires of TEXTURE.087, TEXTURE.086 record 4,
 * TEXTURE.356 records 0 and 2): frames 1 and on, each its own picture
 * tiled as a wall, in the slots right after frame 0's (Image.wall_frames,
 * docs/sprites.md, Walls that move). A frame that does not load ends the
 * run there; the frames before it still turn.
 */
static void wall_frames(World *world, int slot, int file, int image)
{
    Image *first;
    int n;
    int ms;
    int k;

    first = world->images[slot];
    n = texture_frame_count(file, image);
    ms = texture_frame_ms(file, image);
    if (!first || n <= 1 || ms <= 0 || slot != world->nimages - 1) {
        return;
    }
    for (k = 1; k < n && world->nimages < MAX_IMAGES; k++) {
        Image *img;
        int at;

        img = wld_load_frame(file, image, k);
        if (!img) {
            break;
        }
        at = world->nimages++;
        world->images[at] = img;
        world->key_file[at] = (df_u16)file;
        world->key_image[at] = (df_u16)image;
        world->cutout[at] = 0;
        world->wall[at] = 1;
    }
    if (k > 1) {
        first->wall_frames = k;
        first->wall_first = slot + 1;
        first->wall_ms = ms;
    }
}

int wld_place_image(World *world, int file, int image, int cutout, int *slot_out)
{
    int slot;
    Image *img;

    slot = wld_find_slot(world, (df_u16)file, (df_u16)image);
    if (slot >= 0) {
        if (cutout) {
            world->cutout[slot] = 1;
        } else {
            world->wall[slot] = 1;
        }
        *slot_out = slot;
        return 1;
    }
    if (world->nimages >= MAX_IMAGES) {
        wld_why("too many textures");
        return 0;
    }
    img = wld_load_frame(file, image, 0);
    if (!img) {
        wld_why_tex(file, image);
        return 0;
    }
    if (!wld_add_file(world, file)) {
        return 0;
    }
    slot = world->nimages;
    world->images[slot] = img;
    world->key_file[slot] = (df_u16)file;
    world->key_image[slot] = (df_u16)image;
    world->cutout[slot] = cutout ? 1 : 0;
    world->wall[slot] = cutout ? 0 : 1;
    world->nimages++;
    if (!cutout) {
        wall_frames(world, slot, file, image);
    }
    *slot_out = slot;
    return 1;
}

/* The dungeon's picture table (swaps.c, classic's from the location id and the climate). */
int wld_build_tex_table(World *world, const Dungeon *hold)
{
    if (!swap_dungeon_init(&world->tex, hold->climate, hold->location_id)) {
        wld_why("climate");
        return 0;
    }
    return 1;
}

static int face_archive(const World *world, int archive, int record)
{
    /* Towns and houses: the place's climate, and a town's season (swaps.c). */
    if (world->place != PLACE_DUNGEON) {
        return swap_climate(archive, record, world->tex.family,
                            world->place == PLACE_TOWN && world->season == CLOCK_WINTER,
                            texture_record_count);
    }
    return swap_dungeon(&world->tex, archive, record, texture_record_count);
}

/* Unique texture slots, so a camera step does not rescan every triangle. */
static void note_keys(Mesh *mesh)
{
    df_u8 seen[256];
    df_u16 tmp[256];
    int t;
    int n;

    if (!mesh || mesh->have_keys) {
        return;
    }
    n = 0;
    for (t = 0; t < 256; t++) {
        seen[t] = 0;
    }
    for (t = 0; t < mesh->ntris; t++) {
        int slot;

        slot = (int)mesh->tris[t].slot;
        if (slot < 0 || slot >= 256 || seen[slot]) {
            continue;
        }
        seen[slot] = 1;
        tmp[n++] = (df_u16)slot;
    }
    if (n > 0) {
        mesh->slot_keys = (df_u16 *)mem_alloc((df_u32)n * (df_u32)sizeof(df_u16));
        if (!mesh->slot_keys) {
            return;
        }
        for (t = 0; t < n; t++) {
            mesh->slot_keys[t] = tmp[t];
        }
    }
    mesh->nslot_keys = n;
    mesh->have_keys = 1;
}

/*
 * Daggerfall's animated flats are records of several frames: flames,
 * waterfalls, townsfolk, animals. A record's frames go into one sheet:
 * side by side, SHEET_GAP texels apart, in the smallest power-of-two
 * square that holds them, which for a narrow flame is the square its
 * first frame was padded into anyway. The engine shows frame k by moving
 * the texture coordinates (Image.frames, frame_cols, frame_dx, frame_dy).
 * A slot per frame cost the hold 36 more pictures and 440 KB, the
 * padding of each frame's square; the sheet costs none for most.
 *
 * Flames (TEXTURE.210) run at 12 frames a second and everything else at
 * 5, as Daggerfall Unity runs them; each flat starts at its own frame, so
 * the candles in a room do not move in step. A record whose frames do not
 * all load, or do not fit a 256 sheet, stays still.
 */
#define FLAME_RATE 12
#define FLAT_RATE FLAT_FRAME_RATE

int wld_make_sheet(World *world, int slot, int file, int image)
{
    Image *img;

    img = world->images[slot];
    if (world->sheet[slot]) {
        return img->frames > 1;
    }
    world->sheet[slot] = (df_u8)texture_sheet(img, file, image);
    return world->sheet[slot];
}

static void animate(World *world, Flat *fl, int slot)
{
    fl->rate = 0;
    fl->phase = 0;
    if (!wld_make_sheet(world, slot, (int)fl->file, (int)fl->image)) {
        return;
    }
    fl->rate = (df_u8)(fl->file == LIGHT_FLATS ? FLAME_RATE : FLAT_RATE);
    /* Where it stands picks where it starts: the same every load. */
    fl->phase = (df_u8)(((unsigned int)df_iround(fl->x) * 7u + (unsigned int)df_iround(fl->z) * 13u) & 255u);
}

int wld_paint(World *world)
{
    int i;
    int t;

    for (i = 0; i < world->ninst; i++) {
        Mesh *mesh;

        mesh = world->inst[i].mesh;
        for (t = 0; t < mesh->ntris; t++) {
            Tri *tri;
            int slot;
            int archive;

            tri = &mesh->tris[t];
            archive = face_archive(world, (int)tri->tex_file, (int)tri->tex_image);
            if (!wld_place_image(world, archive, (int)tri->tex_image, 0, &slot)) {
                return 0;
            }
            tri->slot = (df_u16)slot;
        }
    }
    for (i = 0; i < world->ninst; i++) {
        note_keys(world->inst[i].mesh);
    }
    {
        int f;
        int kept;

        kept = 0;
        for (f = 0; f < world->nflat; f++) {
            Flat *fl;
            int slot;
            const Image *img;
            int extent_w;
            int extent_h;

            fl = &world->flat[f];
            if (!wld_place_image(world, (int)fl->file, (int)fl->image, 1, &slot)) {
                if (world->nimages >= MAX_IMAGES || world->nfiles >= MAX_FILES) {
                    return 0;
                }
                continue;
            }
            animate(world, fl, slot);
            img = world->images[slot];
            extent_w = wld_flat_extent(img->width, img->xscale);
            extent_h = wld_flat_extent(img->height, img->yscale);
            if (extent_w < 1 || extent_h < 1) {
                continue;
            }
            fl->w = (float)extent_w;
            fl->h = (float)extent_h;
            /*
             * The quad is drawn from its centre. An RMB flat's file point
             * is its base, so outdoors the centre sits half a height above
             * it; without this a lamp post is half under the street. An
             * RDB flat's point is already its centre, as Daggerfall Unity
             * places them (only RMBLayout calls AlignBillboardToBase):
             * lifting those too set every dungeon sprite half its height
             * in the air. The data agrees: a dungeon flat standing on a
             * floor has its point at mid-height, a town's at its base.
             */
            if ((world->place == PLACE_INSIDE || world->place == PLACE_DUNGEON) && (fl->tag & FLAT_PERSON) && world->npers < PEOPLE_MAX) {
                /* A person in a building, or a dungeon's resident, is a static entity that can be talked to, not a flat. An RDB flat's point is its centre, so its feet are half a height under it. */
                entbuild_make_person(&world->pers[world->npers++], slot, extent_w, extent_h, (int)fl->tag, (int)fl->file, (int)fl->image, fl->x, world->place == PLACE_DUNGEON ? fl->y - (float)extent_h * 0.5f : fl->y, fl->z);
                /* An animated record (a smith at his anvil, 12 frames) keeps its sheet's rate and phase on the person's standing pose, as a flat would: it stood on its first frame. */
                world->pers[world->npers-1].pose[ENTITY_IDLE].rate = fl->rate;
                world->pers[world->npers-1].phase = fl->phase;
                continue;
            }
            if (world->base_flats) {
                fl->y += (float)extent_h * 0.5f;
            }
            fl->slot = (df_u16)slot;
            if (kept != f) {
                world->flat[kept] = *fl;
            }
            kept++;
        }
        world->nflat = kept;
    }
    wld_run_entity_hooks(world);
    return 1;
}

/*
 * Now that each image's use is known, and the palette is loaded: a
 * picture only sprites use is padded at its own size, not stretched
 * and repeated (texture_pad). A wall picture whose sides are not
 * powers of two gets its stretch redone smoothly (texture_smooth). A
 * picture both use stays a repeating square, since the wall needs it
 * to tile; its sprites draw from the first copy as before.
 */
void wld_finish_images(World *world)
{
    int i;
    int padded;
    int smoothed;
    int shared;

    padded = 0;
    smoothed = 0;
    shared = 0;
    for (i = 0; i < world->nimages; i++) {
        Image *img;

        img = world->images[i];
        if (!img) {
            continue;
        }
        if (world->cutout[i] && world->wall[i]) {
            shared++;
        }
        if (world->sheet[i]) {
            padded++;
        } else if (world->cutout[i] && !world->wall[i]) {
            texture_pad(img);
            padded++;
        } else if (img->span_w != img->width || img->span_h != img->height) {
            texture_smooth(img, world->pal.r, world->pal.g, world->pal.b);
            smoothed++;
        }
    }
    log_print(LOG_DEBUG, "textures: %d sprites padded, %d walls smoothed, %d used as both",
              padded, smoothed, shared);
}

/*
 * One place: every block of hold, or with inside_block >= 0, the inside
 * of building inside_record of that one RMB block, placed where the
 * building stands in the town.
 */
/*
 * A town's window pictures: their glass is lit after dark (drawmodel.c's
 * night pass). Not a house's: from inside, Daggerfall Unity leaves them.
 */
void wld_mark_glass(World *world)
{
    int i;

    world->nglass = 0;
    for (i = 0; i < world->nimages; i++) {
        world->glass[i] = (df_u8)(world->wall[i] && !world->cutout[i]
                                  && swap_window((int)world->key_file[i], (int)world->key_image[i]));
        world->nglass += world->glass[i];
        /* Its 255s are plain black, not glass: kept out of the palette's glass entry (texture_no_glass). */
        if (!world->glass[i] && !world->cutout[i]) {
            texture_no_glass(world->images[i]);
        }
    }
}
