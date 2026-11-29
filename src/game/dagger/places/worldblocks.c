#include "game/dagger/places/world_internal.h"

/*
 * A place's blocks (split from world.c on 2026-11-29): each block shifted to its tile and appended to the place, its spans for the cull, the start and fall markers, the editor markers
 * kept for the game, the place's bounds, a house's way in, and the doors and what moves (docs/culling.md, docs/dungeons.md, docs/interact.md).
 */
void wld_shift_block(Block *block, int gx, int gz, int tile)
{
    float dx;
    float dz;
    int i;

    dx = (float)(gx * tile);
    dz = (float)(gz * tile);
    for (i = 0; i < block->ninst; i++) {
        block->inst[i].x += dx;
        block->inst[i].z += dz;
    }
    for (i = 0; i < block->nflat; i++) {
        block->flat[i].x += dx;
        block->flat[i].z += dz;
    }
    for (i = 0; i < block->nlight; i++) {
        block->light[i].x += dx;
        block->light[i].z += dz;
    }
    for (i = 0; i < block->nmarker; i++) {
        block->marker[i].x += dx;
        block->marker[i].z += dz;
    }
}

static void cover_span(World *world, int first, int count)
{
    Span *sp;
    float minx, miny, minz, maxx, maxy, maxz;
    int i;

    if (count < 1 || world->nspans >= DUN_MAX_BLOCKS) {
        return;
    }
    minx = world->bounds[first].cx - world->bounds[first].ex;
    miny = world->bounds[first].cy - world->bounds[first].ey;
    minz = world->bounds[first].cz - world->bounds[first].ez;
    maxx = world->bounds[first].cx + world->bounds[first].ex;
    maxy = world->bounds[first].cy + world->bounds[first].ey;
    maxz = world->bounds[first].cz + world->bounds[first].ez;
    for (i = 1; i < count; i++) {
        Bound *b;
        float x0, y0, z0, x1, y1, z1;

        b = &world->bounds[first + i];
        x0 = b->cx - b->ex;
        y0 = b->cy - b->ey;
        z0 = b->cz - b->ez;
        x1 = b->cx + b->ex;
        y1 = b->cy + b->ey;
        z1 = b->cz + b->ez;
        if (x0 < minx) {
            minx = x0;
        }
        if (y0 < miny) {
            miny = y0;
        }
        if (z0 < minz) {
            minz = z0;
        }
        if (x1 > maxx) {
            maxx = x1;
        }
        if (y1 > maxy) {
            maxy = y1;
        }
        if (z1 > maxz) {
            maxz = z1;
        }
    }
    sp = &world->spans[world->nspans];
    sp->first = first;
    sp->count = count;
    sp->cx = (minx + maxx) * 0.5f;
    sp->cy = (miny + maxy) * 0.5f;
    sp->cz = (minz + maxz) * 0.5f;
    sp->ex = (maxx - minx) * 0.5f;
    sp->ey = (maxy - miny) * 0.5f;
    sp->ez = (maxz - minz) * 0.5f;
    world->nspans++;
}

int wld_append_block(World *world, Block *block, int index)
{
    int i;
    int first;

    if (world->ninst + block->ninst > MAX_MODELS || world->nflat + block->nflat > MAX_FLATS) {
        wld_why("dungeon is too large");
        return 0;
    }
    first = world->ninst;
    for (i = 0; i < block->ninst; i++) {
        int at;

        at = world->ninst;
        world->inst[at] = block->inst[i];
        world->act[at] = block->act[i];
        world->blk[at] = (df_u8)index;
        if (!instance_world_box(&world->inst[at], &world->bounds[at])) {
            world->bounds[at].cx = world->inst[at].x;
            world->bounds[at].cy = world->inst[at].y;
            world->bounds[at].cz = world->inst[at].z;
            world->bounds[at].ex = 0.0f;
            world->bounds[at].ey = 0.0f;
            world->bounds[at].ez = 0.0f;
        }
        world->ninst++;
        world->ntris += block->inst[i].mesh->ntris;
    }
    cover_span(world, first, block->ninst);
    for (i = 0; i < block->nflat; i++) {
        world->flat[world->nflat++] = block->flat[i];
    }
    for (i = 0; i < block->nlight && world->nlight < MAX_LIGHTS; i++) {
        world->light[world->nlight++] = block->light[i];
    }
    world->neditor += block->neditor;
    return 1;
}

/* The start of the block's marker of this record, if it has one. 1 when it did. */
static int start_at_marker(World *world, const Block *block, int record)
{
    int i;

    for (i = 0; i < block->nmarker; i++) {
        if ((int)block->marker[i].record == record) {
            world->start_x = block->marker[i].x;
            world->start_y = block->marker[i].y;
            world->start_z = block->marker[i].z;
            world->start_yaw = 0.0f;
            world->start_pitch = 0.0f;
            world->have_start = 1;
            return 1;
        }
    }
    return 0;
}

/* Its enter marker, as DFU's StartDungeonInterior prefers (the hold's cave by the campfire), else marker 10 (the hold's beside the way out). */
void wld_note_start(World *world, const Block *block)
{
    if (!start_at_marker(world, block, ENTER_RECORD)) {
        start_at_marker(world, block, START_RECORD);
    }
}

/* Entrance block, used when marker 10 is not in this dungeon. */
void wld_note_fall(World *world, const Block *block)
{
    if (world->have_fall || block->nmarker < 1) {
        return;
    }
    world->fall_x = block->marker[0].x;
    world->fall_y = block->marker[0].y;
    world->fall_z = block->marker[0].z;
    world->have_fall = 1;
}

int wld_make_sheet(World *world, int slot, int file, int image);

/*
 * A dungeon block's creature markers (records 15 and 16), each with the
 * kind it places: the block's own water level decides a random one's
 * draw and whether a water dweller has water (enemies.c).
 */
/* A dungeon's markers, for doors_build's teleports: every block's, as placed. */
#define MAX_DMARKS 4096

int wld_note_marks(World *world, const Block *block, int b)
{
    int i;

    if (!world->dmark) {
        world->dmark = (Marker *)mem_alloc(MAX_DMARKS * (df_u32)sizeof(Marker));
        world->dmark_blk = (df_u8 *)mem_alloc(MAX_DMARKS);
        if (!world->dmark || !world->dmark_blk) {
            wld_why("out of memory");
            return 0;
        }
    }
    for (i = 0; i < block->nmarker && world->ndmark < MAX_DMARKS; i++) {
        world->dmark[world->ndmark] = block->marker[i];
        world->dmark_blk[world->ndmark] = (df_u8)b;
        world->ndmark++;
    }
    return 1;
}

void wld_measure(World *world)
{
    int i;
    int first;

    first = 1;
    for (i = 0; i < world->ninst; i++) {
        const Instance *in;
        int t;

        in = &world->inst[i];
        for (t = 0; t < in->mesh->ntris; t++) {
            const Tri *tri;
            int k;

            tri = &in->mesh->tris[t];
            for (k = 0; k < 3; k++) {
                float x, y, z;

                instance_point(in, tri->x[k], tri->y[k], tri->z[k], &x, &y, &z);
                if (first) {
                    world->minx = world->maxx = x;
                    world->miny = world->maxy = y;
                    world->minz = world->maxz = z;
                    first = 0;
                }
                if (x < world->minx) world->minx = x;
                if (y < world->miny) world->miny = y;
                if (z < world->minz) world->minz = z;
                if (x > world->maxx) world->maxx = x;
                if (y > world->maxy) world->maxy = y;
                if (z > world->maxz) world->maxz = z;
            }
        }
    }
}

/*
 * Every mover's model box covers its whole sweep, for the cull and the
 * collision grid, and its block's span grows to hold it.
 */
static void sweep_movers(World *world)
{
    int i;

    for (i = 0; i < world->nmover; i++) {
        const Mover *m;
        Bound b;
        int s;

        m = &world->mover[i];
        if (!mover_sweep(m, &b)) {
            continue;
        }
        world->bounds[m->model] = b;
        for (s = 0; s < world->nspans; s++) {
            Span *sp;
            float lo, hi;

            sp = &world->spans[s];
            if (m->model < sp->first || m->model >= sp->first + sp->count) {
                continue;
            }
            lo = sp->cx - sp->ex < b.cx - b.ex ? sp->cx - sp->ex : b.cx - b.ex;
            hi = sp->cx + sp->ex > b.cx + b.ex ? sp->cx + sp->ex : b.cx + b.ex;
            sp->cx = (lo + hi) * 0.5f;
            sp->ex = (hi - lo) * 0.5f;
            lo = sp->cy - sp->ey < b.cy - b.ey ? sp->cy - sp->ey : b.cy - b.ey;
            hi = sp->cy + sp->ey > b.cy + b.ey ? sp->cy + sp->ey : b.cy + b.ey;
            sp->cy = (lo + hi) * 0.5f;
            sp->ey = (hi - lo) * 0.5f;
            lo = sp->cz - sp->ez < b.cz - b.ez ? sp->cz - sp->ez : b.cz - b.ez;
            hi = sp->cz + sp->ez > b.cz + b.ez ? sp->cz + sp->ez : b.cz + b.ez;
            sp->cz = (lo + hi) * 0.5f;
            sp->ez = (hi - lo) * 0.5f;
        }
    }
}

/* The doors, passages, levers and people, once the flats are final. */
int wld_add_doors(World *world)
{
    DoorBuild b;

    world->use = (Usable *)mem_alloc(MAX_USABLES * (df_u32)sizeof(Usable));
    world->mover = (Mover *)mem_alloc(MAX_MOVERS * (df_u32)sizeof(Mover));
    if (!world->use || !world->mover) {
        wld_why("out of memory");
        return 0;
    }
    b.inst = world->inst;
    b.act = world->act;
    b.block = world->blk;
    b.ninst = world->ninst;
    b.flat = world->flat;
    b.nflat = world->nflat;
    b.mark = world->dmark;
    b.mark_block = world->dmark_blk;
    b.nmark = world->ndmark;
    b.place = world->place;
    b.keep_place = world->keep_place;
    b.use = world->use;
    b.use_cap = MAX_USABLES;
    b.mover = world->mover;
    b.mover_cap = MAX_MOVERS;
    if (!doors_build(&b)) {
        wld_why("out of memory");
        return 0;
    }
    world->nuse = b.nuse;
    world->nmover = b.nmover;
    /*
     * A teleport's target is a marker's point, mid-height of its flat:
     * the eye goes a body's eye above the floor under it, as a walker
     * stands there (FOE_RAY's reach; with no floor, the point itself).
     */
    {
        int i;

        for (i = 0; i < world->nmover; i++) {
            Mover *m;
            float floor_y;

            m = &world->mover[i];
            if (m->teleport && wld_foe_floor(world, m->to_x, m->to_y, m->to_z, &floor_y)) {
                m->to_y = floor_y + WALK_EYE;
            }
        }
    }
    sweep_movers(world);
    log_print(LOG_DEBUG, "doors: %d to use, %d that move", world->nuse, world->nmover);
    return 1;
}

/*
 * A house's start: its enter marker (199 record 8; any marker if it has
 * none), a body's eye above the floor point.
 */
#define INSIDE_EYE 64.0f

void wld_note_inside_start(World *world)
{
    int i;
    int pick;

    pick = -1;
    for (i = 0; i < world->nmark; i++) {
        if (world->mark[i].record == ENTER_RECORD) {
            pick = i;
            break;
        }
    }
    if (pick < 0 && world->nmark > 0) {
        pick = 0;
    }
    if (pick < 0) {
        return;
    }
    world->start_x = world->mark[pick].x;
    world->start_y = world->mark[pick].y + INSIDE_EYE;
    world->start_z = world->mark[pick].z;
    world->start_yaw = 0.0f;
    world->start_pitch = 0.0f;
    world->have_start = 1;
}
