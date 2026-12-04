#include "game/dagger/places/wild_internal.h"

/*
 * The props of a town's events (docs/game-events.md 7.3, 7.4; the user's design of 2026-11-30): ARENA2's flats, placed by a town block's chunk after the block's own flats, under the mood
 * the block was read with (Chunk.mood, wl_read_block). The game says how many of each set (TownMood.props); here is where each stands:
 *   the street: an open walkable cell of the block's nav, every cell within PROPS_CLEAR walkable too (open ground, not a lane, not at a door);
 *   outside: a cell of a tile beyond the walls whose four neighbouring tiles are beyond them too; a town with no walls, its edge blocks' outer PROPS_RING cells;
 *   a gate: two heads on the walkable cells nearest the outside within PROPS_GATE_REACH of the gate, and a cage hung under its arch (found by a ray up its middle);
 *   the square: the town's middle block, the open cell with the most walkable cells round it;
 *   the temple: open ground PROPS_TEMPLE_CELLS from the persecuted temple's place, in the block that has it (a town without that temple shows none: knowing it would read every block).
 * Every choice draws from the mood's seed and the block's number (df_draw), never the game's stream, so a block that comes back shows the same props. Two flats never share a point:
 * a fire and its woodpile, the stake and its fire, stand PROPS_BESIDE apart. They stop at CAP_SPRITES (wl_place_one).
 */

enum { WHERE_STREET, WHERE_OUTSIDE, WHERE_GATE, WHERE_SQUARE, WHERE_TEMPLE };
#define PROPS_PICS_MOST 7
/* The sets' pictures (TEXTURE.archive, record) and where they stand, in PROPS_* order. */
static const struct { df_u8 where, n; df_u16 pic[PROPS_PICS_MOST][2]; } g_prop[PROPS_SETS] = {
    { WHERE_STREET, 4, { { 400, 0 }, { 400, 6 }, { 206, 14 }, { 206, 35 } } },                 /* the dead */
    { WHERE_STREET, 4, { { 206, 22 }, { 206, 23 }, { 206, 24 }, { 206, 25 } } },               /* heaps of the dead */
    { WHERE_STREET, 3, { { 210, 1 }, { 212, 11 }, { 212, 12 } } },                             /* a fire burning them, its woodpile beside */
    { WHERE_STREET, 2, { { 212, 7 }, { 200, 17 } } },                                          /* ash */
    { WHERE_STREET, 2, { { 205, 27 }, { 205, 28 } } },                                         /* burial carts */
    { WHERE_STREET, 4, { { 205, 27 }, { 205, 28 }, { 205, 19 }, { 205, 20 } } },               /* a famine's empty carts and sacks */
    { WHERE_STREET, 2, { { 212, 15 }, { 212, 16 } } },                                         /* empty pens */
    { WHERE_OUTSIDE, 4, { { 206, 19 }, { 206, 20 }, { 206, 21 }, { 214, 0 } } },               /* graves, a shovel by one */
    { WHERE_OUTSIDE, 3, { { 211, 32 }, { 206, 15 }, { 206, 16 } } },                           /* crosses, empty or with a body */
    { WHERE_SQUARE, 3, { { 211, 32 }, { 212, 11 }, { 210, 1 } } },                             /* the stake: the cross, its woodpile and its fire beside */
    { WHERE_SQUARE, 2, { { 211, 32 }, { 212, 7 } } },                                          /* the stake burnt: the empty cross, ash beside */
    { WHERE_GATE, 7, { { 206, 7 }, { 206, 9 }, { 206, 2 }, { 206, 17 }, { 206, 18 }, { 206, 26 }, { 211, 34 } } }, /* heads on pikes, then two cages */
    { WHERE_SQUARE, 1, { { 211, 18 } } },                                                      /* the stocks */
    { WHERE_TEMPLE, 3, { { 206, 15 }, { 206, 16 }, { 211, 18 } } }                             /* a body on a cross, then the stocks */
};
/* A fire's ring and the graves' and the gate's pictures by their place in the lists above. */
#define FIRE_PIC 0
#define FIRE_PILES 2
#define GRAVE_PICS 3
#define SHOVEL_PIC 3
#define HEAD_PICS 5
#define CAGE_FIRST 5
#define CAGES 2
#define STAKE_CROSS 0
#define STAKE_PILE 1
#define STAKE_FIRE 2
#define STAKE_ASH 1
#define TEMPLE_BODIES 2
#define TEMPLE_STOCKS 2

/* The block's walking cells: 64 a side of 64 units, row 0 north; its ground tiles 16 a side, 4 cells each (wildtown.c's make_nav). */
#define CELLS 64
#define CELL_UNITS 64.0f
#define TILES 16
#define CELLS_PER_TILE 4
/* Two flats apart, so they never fight for depth (7.3, proposal). */
#define PROPS_BESIDE 32.0f
/* Cells round a street prop that are walkable too. */
#define PROPS_CLEAR 2
/* Tries at a free cell before a prop is given up. */
#define PROPS_TRIES 48
/* Props one block places at most: the cells they take, kept so no two stand on one. */
#define PROPS_USED_MOST 96
/* No prop within this many cells of another. */
#define PROPS_APART 1
/* A town with no walls: how deep its edge blocks' outer cells stand for outside (7.4). */
#define PROPS_RING 4
/* The gate's heads: within this many cells of its middle, the two at least PROPS_GATE_APART apart, two a gate. */
#define PROPS_GATE_REACH 8
#define PROPS_GATE_APART 3
#define PROPS_GATE_HEADS_EACH 2
/* An arch's underside is at least this high over the ground (unverified, a VM check): lower faces are the gate's own sides, not the arch a cage hangs from. */
#define PROPS_CAGE_CLEAR 128.0f
/* The square: walkable cells counted this far round a cell; the stocks at least PROPS_SQUARE_APART cells from the square's best. */
#define PROPS_SQUARE_SPAN 3
#define PROPS_SQUARE_APART 4
/* The temple's cross and stocks: open ground this many cells from its place, looked for out to PROPS_TEMPLE_REACH. */
#define PROPS_TEMPLE_CELLS 2
#define PROPS_TEMPLE_REACH 8
/* A triangle seen edge-on from above (its area under this) is no floor or arch for the ray. */
#define PROPS_FLAT_EPSILON 1e-6f
/* A seeded direction: one of this many. */
#define PROPS_ANGLES 256

/* Where in its town the block stands, for which sets it can place (both the pictures held and the props placed ask it): the middle block (the square), an edge block and which edges, tiles
 * beyond the walls inside it, a gate, the persecuted temple. */
typedef struct BlockPlace {
    int middle, edge_w, edge_e, edge_s, edge_n, deep, gate, temple;
} BlockPlace;

typedef struct Placer {
    Chunk *c;
    StreamOut *out;
    BlockPlace at;
    df_u32 draw;
    int used[PROPS_USED_MOST];
    int nused;
    /* The walkable cells summed from the block's north-west corner (sum[r][c]: rows 0..r-1, columns 0..c-1), made when the square is looked for: any window's count in four reads. */
    int summed;
    int sum[CELLS + 1][CELLS + 1];
    /* The middles of the block's tiles beyond the walls, in cells, made when a gate is looked at: its heads stand nearest them. */
    int outside_known, outside_n;
    signed char outside_cell_rc[TILES * TILES][2];
} Placer;

static void block_place(const Chunk *c, BlockPlace *at)
{
    int w, h, bx, bz, i;

    mem_zero(at, sizeof(*at));
    wl_location_size(c->dun, &w, &h);
    bx = c->dun->block[c->block].x; bz = c->dun->block[c->block].z;
    at->middle = bx == w / 2 && bz == h / 2;
    /* Block z grows north: block 0 is the south edge (its last rows), block h - 1 the north (its first). */
    at->edge_w = bx == 0; at->edge_e = bx == w - 1; at->edge_s = bz == 0; at->edge_n = bz == h - 1;
    for (i = 0; i < TILES * TILES && !at->deep; i++) { at->deep = c->outside[i]; }
    at->gate = c->gate[0] || c->gate[1];
    at->temple = c->temple_found;
}

/* The set can stand in this block: the street's anywhere; outside where there is wilderness or an edge; the gate's at a gate; the square's in the middle block; the temple's by it. */
static int placeable(const BlockPlace *at, int set)
{
    switch (g_prop[set].where) {
    case WHERE_OUTSIDE: return at->deep || at->edge_w || at->edge_e || at->edge_s || at->edge_n;
    case WHERE_GATE: return at->gate;
    case WHERE_SQUARE: return at->middle;
    case WHERE_TEMPLE: return at->temple;
    default: return 1;
    }
}

static int draw(Placer *p, int least, int most) { return df_draw(&p->draw, least, most); }

static int walkable(const Chunk *c, int row, int col)
{
    return row >= 0 && row < CELLS && col >= 0 && col < CELLS && c->nav[row * CELLS + col] > 0;
}

/* Every cell within clear of (row, col) walkable. */
static int open_cell(const Chunk *c, int row, int col, int clear)
{
    int r, k;

    for (r = row - clear; r <= row + clear; r++) {
        for (k = col - clear; k <= col + clear; k++) { if (!walkable(c, r, k)) { return 0; } }
    }
    return 1;
}

static int outside_tile(const Chunk *c, int trow, int tcol)
{
    return trow >= 0 && trow < TILES && tcol >= 0 && tcol < TILES && c->outside[trow * TILES + tcol];
}

/* Another prop of the block stands on or next to the cell. */
static int taken(const Placer *p, int row, int col)
{
    int i;

    for (i = 0; i < p->nused; i++) {
        int dr = p->used[i] / CELLS - row, dc = p->used[i] % CELLS - col;

        if (dr >= -PROPS_APART && dr <= PROPS_APART && dc >= -PROPS_APART && dc <= PROPS_APART) { return 1; }
    }
    return 0;
}
static void take(Placer *p, int row, int col) { if (p->nused < PROPS_USED_MOST) { p->used[p->nused++] = row * CELLS + col; } }

/* A cell's middle in the block's frame (x east, z north from its corner). */
static void cell_point(int row, int col, float *x, float *z)
{
    *x = ((float)col + 0.5f) * CELL_UNITS;
    *z = ((float)(CELLS - 1 - row) + 0.5f) * CELL_UNITS;
}

/* One flat of a set's picture at x, z in the block's frame, standing on the ground, or with hang its top at y. */
static void put(Placer *p, int set, int pic, float x, float y, float z, int hang)
{
    Flat f;

    mem_zero(&f, sizeof(f));
    f.file = g_prop[set].pic[pic][0];
    f.image = g_prop[set].pic[pic][1];
    f.x = x; f.y = y; f.z = z;
    /* The flats that give light glow and light the street, as the block's own (rmb.c). */
    f.glow = (df_u16)(f.file == LIGHT_FLATS);
    wl_place_one(p->c, p->out, &f, hang);
}

/* Two flats side by side: the first at x, z, the second PROPS_BESIDE off in a seeded direction. */
static void beside(Placer *p, float *x, float *z, float side)
{
    float a = (float)draw(p, 0, PROPS_ANGLES - 1) * (DF_TAU / (float)PROPS_ANGLES);

    *x += side * df_sin(a);
    *z += side * df_cos(a);
}

/* A free open cell of the street. */
static int street_cell(Placer *p, int *row, int *col)
{
    int t;

    for (t = 0; t < PROPS_TRIES; t++) {
        *row = draw(p, 0, CELLS - 1);
        *col = draw(p, 0, CELLS - 1);
        if (open_cell(p->c, *row, *col, PROPS_CLEAR) && !taken(p, *row, *col)) { take(p, *row, *col); return 1; }
    }
    return 0;
}

/* A free cell outside the walls: deep in the wilderness inside the block, or, on an edge block with none, its outer ring. */
static int outside_cell(Placer *p, int *row, int *col)
{
    const BlockPlace *at = &p->at;
    int t;

    for (t = 0; t < PROPS_TRIES; t++) {
        *row = draw(p, 0, CELLS - 1);
        *col = draw(p, 0, CELLS - 1);
        if (taken(p, *row, *col)) { continue; }
        if (at->deep) {
            int tr = *row / CELLS_PER_TILE, tc = *col / CELLS_PER_TILE;

            if (!outside_tile(p->c, tr, tc) || !outside_tile(p->c, tr - 1, tc) || !outside_tile(p->c, tr + 1, tc) || !outside_tile(p->c, tr, tc - 1) || !outside_tile(p->c, tr, tc + 1)) {
                continue;
            }
        } else {
            /* Row 0 is the north edge, column 0 the west. */
            if (!walkable(p->c, *row, *col) || !((at->edge_w && *col < PROPS_RING) || (at->edge_e && *col >= CELLS - PROPS_RING) ||
                                                   (at->edge_n && *row < PROPS_RING) || (at->edge_s && *row >= CELLS - PROPS_RING))) {
                continue;
            }
        }
        take(p, *row, *col);
        return 1;
    }
    return 0;
}

static void street_set(Placer *p, int set)
{
    int k, row, col;
    float x, z;

    for (k = 0; k < p->c->mood.props[set]; k++) {
        if (!street_cell(p, &row, &col)) { return; }
        cell_point(row, col, &x, &z);
        if (set == PROPS_PLAGUE_FIRES) {
            put(p, set, FIRE_PIC, x, 0.0f, z, 0);
            beside(p, &x, &z, PROPS_BESIDE);
            put(p, set, FIRE_PIC + 1 + draw(p, 0, FIRE_PILES - 1), x, 0.0f, z, 0);
            continue;
        }
        put(p, set, draw(p, 0, g_prop[set].n - 1), x, 0.0f, z, 0);
    }
}

static void outside_set(Placer *p, int set)
{
    int k, row, col;
    float x, z;

    for (k = 0; k < p->c->mood.props[set]; k++) {
        if (!outside_cell(p, &row, &col)) { return; }
        cell_point(row, col, &x, &z);
        if (set == PROPS_GRAVES) {
            put(p, set, draw(p, 0, GRAVE_PICS - 1), x, 0.0f, z, 0);
            /* A shovel by the first grave. */
            if (!k) { beside(p, &x, &z, PROPS_BESIDE); put(p, set, SHOVEL_PIC, x, 0.0f, z, 0); }
            continue;
        }
        put(p, set, draw(p, 0, g_prop[set].n - 1), x, 0.0f, z, 0);
    }
}

/* The lowest face over (x, z) of a placed model higher than PROPS_CAGE_CLEAR above its base: a vertical ray up the gate's middle. 0 when none (no arch). */
static int arch_under(const Instance *in, float x, float z, float *y)
{
    const Mesh *m = in->mesh;
    float best = 0.0f, wx[3], wy[3], wz[3];
    int t, k, found = 0;

    for (t = 0; t < m->ntris; t++) {
        const Tri *tri = &m->tris[t];
        float d, u, v, hy;

        for (k = 0; k < 3; k++) {
            wx[k] = in->x + in->m[0] * tri->x[k] + in->m[1] * tri->y[k] + in->m[2] * tri->z[k];
            wy[k] = in->m[3] * tri->x[k] + in->m[4] * tri->y[k] + in->m[5] * tri->z[k];
            wz[k] = in->z + in->m[6] * tri->x[k] + in->m[7] * tri->y[k] + in->m[8] * tri->z[k];
        }
        /* Where the vertical line meets the triangle seen from above, by its barycentric weights. */
        d = (wz[1] - wz[2]) * (wx[0] - wx[2]) + (wx[2] - wx[1]) * (wz[0] - wz[2]);
        if (d > -PROPS_FLAT_EPSILON && d < PROPS_FLAT_EPSILON) { continue; }
        u = ((wz[1] - wz[2]) * (x - wx[2]) + (wx[2] - wx[1]) * (z - wz[2])) / d;
        v = ((wz[2] - wz[0]) * (x - wx[2]) + (wx[0] - wx[2]) * (z - wz[2])) / d;
        if (u < 0.0f || v < 0.0f || u + v > 1.0f) { continue; }
        hy = u * wy[0] + v * wy[1] + (1.0f - u - v) * wy[2];
        if (hy > PROPS_CAGE_CLEAR && (!found || hy < best)) { best = hy; found = 1; }
    }
    if (found) { *y = in->y + best; }
    return found;
}

/* The walkable cells within rows r0..r1 and columns c0..c1 (held to the block), from the summed table. */
static int walkable_in(Placer *p, int r0, int c0, int r1, int c1)
{
    int r, c;

    if (!p->summed) {
        for (r = 0; r <= CELLS; r++) { p->sum[r][0] = 0; }
        for (c = 0; c <= CELLS; c++) { p->sum[0][c] = 0; }
        for (r = 0; r < CELLS; r++) {
            for (c = 0; c < CELLS; c++) { p->sum[r + 1][c + 1] = walkable(p->c, r, c) + p->sum[r][c + 1] + p->sum[r + 1][c] - p->sum[r][c]; }
        }
        p->summed = 1;
    }
    if (r0 < 0) { r0 = 0; }
    if (c0 < 0) { c0 = 0; }
    if (r1 > CELLS - 1) { r1 = CELLS - 1; }
    if (c1 > CELLS - 1) { c1 = CELLS - 1; }
    if (r0 > r1 || c0 > c1) { return 0; }
    return p->sum[r1 + 1][c1 + 1] - p->sum[r0][c1 + 1] - p->sum[r1 + 1][c0] + p->sum[r0][c0];
}

/* The square of 2 * clear + 1 cells about (row, col) all walkable, from the summed table (open_cell's test, a window past the block's edge never open). */
static int open_in(Placer *p, int row, int col, int clear)
{
    int side = 2 * clear + 1;

    return row - clear >= 0 && col - clear >= 0 && row + clear < CELLS && col + clear < CELLS && walkable_in(p, row - clear, col - clear, row + clear, col + clear) == side * side;
}

/* The block's tiles beyond the walls, their middles in cells, listed once. */
static void outside_list(Placer *p)
{
    int tr, tc;

    if (p->outside_known) { return; }
    for (tr = 0; tr < TILES; tr++) {
        for (tc = 0; tc < TILES; tc++) {
            if (!p->c->outside[tr * TILES + tc]) { continue; }
            p->outside_cell_rc[p->outside_n][0] = (signed char)(tr * CELLS_PER_TILE + CELLS_PER_TILE / 2);
            p->outside_cell_rc[p->outside_n][1] = (signed char)(tc * CELLS_PER_TILE + CELLS_PER_TILE / 2);
            p->outside_n++;
        }
    }
    p->outside_known = 1;
}

/* The heads at each gate of the block, on the walkable cells nearest the outside, and a cage under its arch. */
static void gate_set(Placer *p)
{
    const Block *b = p->c->blk;
    int i;

    for (i = 0; i < b->ninst; i++) {
        const Instance *in = &b->inst[i];
        const Mesh *m = in->mesh;
        float gx, gz, y, x, z;
        int grow, gcol, head, r, k, best_row = -1, best_col = -1, best, first_row = -1, first_col = -1;

        if (!wl_gate_mesh_id(m->id)) { continue; }
        gx = in->x + in->m[0] * m->cx + in->m[1] * m->cy + in->m[2] * m->cz;
        gz = in->z + in->m[6] * m->cx + in->m[7] * m->cy + in->m[8] * m->cz;
        gcol = df_ifloor(gx / CELL_UNITS);
        grow = CELLS - 1 - df_ifloor(gz / CELL_UNITS);
        for (head = 0; head < PROPS_GATE_HEADS_EACH; head++) {
            best = -1;
            for (r = grow - PROPS_GATE_REACH; r <= grow + PROPS_GATE_REACH; r++) {
                for (k = gcol - PROPS_GATE_REACH; k <= gcol + PROPS_GATE_REACH; k++) {
                    int o, apart, score = -1;

                    if (!walkable(p->c, r, k) || taken(p, r, k)) { continue; }
                    if (head && (r - first_row) * (r - first_row) + (k - first_col) * (k - first_col) < PROPS_GATE_APART * PROPS_GATE_APART) { continue; }
                    /* Nearest an outside tile: the smallest square distance to one's middle, in cells. */
                    outside_list(p);
                    for (o = 0; o < p->outside_n; o++) {
                        int dr = p->outside_cell_rc[o][0] - r, dc = p->outside_cell_rc[o][1] - k;

                        apart = dr * dr + dc * dc;
                        if (score < 0 || apart < score) { score = apart; }
                    }
                    if (score < 0) { score = (r - grow) * (r - grow) + (k - gcol) * (k - gcol); }
                    if (best < 0 || score < best) { best = score; best_row = r; best_col = k; }
                }
            }
            if (best < 0) { break; }
            take(p, best_row, best_col);
            if (!head) { first_row = best_row; first_col = best_col; }
            cell_point(best_row, best_col, &x, &z);
            put(p, PROPS_GATE_HEADS, draw(p, 0, HEAD_PICS - 1), x, 0.0f, z, 0);
        }
        /* A cage hangs only from an arch: its top at the arch's underside over the gate's middle (things that hang, 7.3). */
        if (arch_under(in, gx, gz, &y)) { put(p, PROPS_GATE_HEADS, CAGE_FIRST + draw(p, 0, CAGES - 1), gx, y, gz, 1); }
    }
}

/* The square's open cell with the most walkable cells round it; away from (avoid_row, avoid_col) by PROPS_SQUARE_APART when avoid_row >= 0. */
static int square_cell(Placer *p, int avoid_row, int avoid_col, int *row, int *col)
{
    int r, k, best = -1;

    for (r = 0; r < CELLS; r++) {
        for (k = 0; k < CELLS; k++) {
            int n;

            if (!open_in(p, r, k, 1) || taken(p, r, k)) { continue; }
            if (avoid_row >= 0 && (r - avoid_row) * (r - avoid_row) + (k - avoid_col) * (k - avoid_col) < PROPS_SQUARE_APART * PROPS_SQUARE_APART) { continue; }
            n = walkable_in(p, r - PROPS_SQUARE_SPAN, k - PROPS_SQUARE_SPAN, r + PROPS_SQUARE_SPAN, k + PROPS_SQUARE_SPAN);
            if (n > best) { best = n; *row = r; *col = k; }
        }
    }
    if (best < 0) { return 0; }
    take(p, *row, *col);
    return 1;
}

/* The stake (burning or burnt) and the stocks in the square of the town's middle block. */
static void square_sets(Placer *p)
{
    int row = -1, col = -1, srow = -1, scol = -1;
    float x, z, fx, fz;

    if ((p->c->mood.props[PROPS_STAKE] || p->c->mood.props[PROPS_STAKE_ASH]) && square_cell(p, -1, -1, &row, &col)) {
        cell_point(row, col, &x, &z);
        if (p->c->mood.props[PROPS_STAKE]) {
            put(p, PROPS_STAKE, STAKE_CROSS, x, 0.0f, z, 0);
            /* Where the street stops to watch the burning (wild_pyre_near). */
            p->c->pyre_found = 1; p->c->pyre_x = x; p->c->pyre_z = z;
            /* The woodpile on one side, the fire on the other. */
            fx = x; fz = z;
            beside(p, &fx, &fz, PROPS_BESIDE);
            put(p, PROPS_STAKE, STAKE_PILE, fx, 0.0f, fz, 0);
            put(p, PROPS_STAKE, STAKE_FIRE, 2.0f * x - fx, 0.0f, 2.0f * z - fz, 0);
        } else {
            put(p, PROPS_STAKE_ASH, STAKE_CROSS, x, 0.0f, z, 0);
            beside(p, &x, &z, PROPS_BESIDE);
            put(p, PROPS_STAKE_ASH, STAKE_ASH, x, 0.0f, z, 0);
        }
    }
    if (p->c->mood.props[PROPS_STOCKS] && square_cell(p, row, col, &srow, &scol)) {
        cell_point(srow, scol, &x, &z);
        put(p, PROPS_STOCKS, 0, x, 0.0f, z, 0);
    }
}

/* An open free cell about PROPS_TEMPLE_CELLS from a point of the block, looked for ring by ring. */
static int near_cell(Placer *p, float px, float pz, int *row, int *col)
{
    int prow = CELLS - 1 - df_ifloor(pz / CELL_UNITS), pcol = df_ifloor(px / CELL_UNITS), ring, r, k;

    for (ring = PROPS_TEMPLE_CELLS; ring <= PROPS_TEMPLE_REACH; ring++) {
        for (r = prow - ring; r <= prow + ring; r++) {
            for (k = pcol - ring; k <= pcol + ring; k++) {
                if ((r != prow - ring && r != prow + ring && k != pcol - ring && k != pcol + ring) || !open_cell(p->c, r, k, 1) || taken(p, r, k)) { continue; }
                take(p, r, k); *row = r; *col = k;
                return 1;
            }
        }
    }
    return 0;
}

/* A body on a cross and the stocks by the persecuted temple's door. */
static void temple_set(Placer *p)
{
    int row, col;
    float x, z;

    if (near_cell(p, p->c->temple_x, p->c->temple_z, &row, &col)) {
        cell_point(row, col, &x, &z);
        put(p, PROPS_TEMPLE_CROSSES, draw(p, 0, TEMPLE_BODIES - 1), x, 0.0f, z, 0);
    }
    if (near_cell(p, p->c->temple_x, p->c->temple_z, &row, &col)) {
        cell_point(row, col, &x, &z);
        put(p, PROPS_TEMPLE_CROSSES, TEMPLE_STOCKS, x, 0.0f, z, 0);
    }
}

void wl_props_hold(Chunk *c)
{
    BlockPlace at;
    int set, k;

    if (!c->dun) { return; }
    block_place(c, &at);
    /* Only the sets this block can place: a picture held is a chunk's slot and a read under the stream's budget. */
    for (set = 0; set < PROPS_SETS; set++) {
        if (!c->mood.props[set] || !placeable(&at, set)) { continue; }
        for (k = 0; k < g_prop[set].n; k++) { wl_hold(c, wres_slot((int)g_prop[set].pic[k][0], (int)g_prop[set].pic[k][1], WRES_SPRITE)); }
    }
}

/* The placer of the block being placed: held here, not on the stack (its summed table is 17 KB, past what a frame may take without a stack probe); one block is placed at a time. */
static Placer g_placer;

void wl_props_place(Chunk *c, StreamOut *out)
{
    Placer *p = &g_placer;
    int set, any = 0;

    for (set = 0; set < PROPS_SETS; set++) { any |= c->mood.props[set]; }
    if (!any || !c->nav || !c->blk || !c->dun) { return; }
    /* Its counters cleared; the tables are made again when first asked (summed, outside_known). */
    p->c = c; p->out = out;
    p->nused = 0; p->summed = 0; p->outside_known = 0; p->outside_n = 0;
    block_place(c, &p->at);
    p->draw = c->mood.seed + (df_u32)c->block * DF_HASH_MIX;
    /* The square's, the gate's and the temple's first: they want the best cells. */
    if (p->at.middle) { square_sets(p); }
    if (p->at.gate && c->mood.props[PROPS_GATE_HEADS]) { gate_set(p); }
    if (p->at.temple && c->mood.props[PROPS_TEMPLE_CROSSES]) { temple_set(p); }
    for (set = 0; set < PROPS_SETS; set++) {
        if (!c->mood.props[set] || !placeable(&p->at, set)) { continue; }
        if (g_prop[set].where == WHERE_STREET) { street_set(p, set); }
        if (g_prop[set].where == WHERE_OUTSIDE) { outside_set(p, set); }
    }
}
