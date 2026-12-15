#include "engine/world/land.h"
#include "engine/core/mem.h"

/* See land.h and docs/world.md (The land). */

typedef char land_chunk_is_streams[LAND_CHUNK == STREAM_CHUNK ? 1 : -1];

/* The engine's material rule: a 3-octave weight at this many waves a tile; shore under the first mark, rock over the second. */
#define KIND_FREQ 0.05
#define KIND_SHORE 0.5f
#define KIND_ROCK 0.95f
#define KIND_SEED 417028u
/* The shore's ragged line, and the sea's edge: a tile corner this close over the sea is water. */
#define RAGGED_SEED 5u
#define RAGGED_STEPS 1023u
#define SEA_EDGE 1.0f
/* Tiles a cell a side, and a far chunk's quads a side (2 x 2 of 2048). */
#define CELL_TILES (LAND_TILES / LAND_CELLS)
#define FAR_QUADS 2
/* A far skirt hangs this far, and twice how far the fine grid bends off the coarse line, under each edge. */
#define SKIRT_DEPTH 64.0f
/* Slot keys a mesh keeps at most (texcache's nearest-use notes). */
#define MESH_KEYS 64

df_u32 land_hash(int x, int z, df_u32 seed)
{
    df_u32 h;

    h = (df_u32)x * 0x8da6b343u ^ (df_u32)z * 0xd8163841u ^ seed * 0xcb1ab31fu;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

float land_noise(double x, double z, df_u32 seed)
{
    static const float gx[8] = { 1.0f, -1.0f, 0.0f, 0.0f, 0.7071f, -0.7071f, 0.7071f, -0.7071f };
    static const float gz[8] = { 0.0f, 0.0f, 1.0f, -1.0f, 0.7071f, 0.7071f, -0.7071f, -0.7071f };
    int ix, iz, k;
    float fx, fz, u, w, n;
    float d[4];

    ix = df_ifloord(x);
    iz = df_ifloord(z);
    fx = (float)(x - (double)ix);
    fz = (float)(z - (double)iz);
    for (k = 0; k < 4; k++) {
        df_u32 h = land_hash(ix + (k & 1), iz + (k >> 1), seed) & 7u;
        float ox = fx - (float)(k & 1);
        float oz = fz - (float)(k >> 1);

        d[k] = gx[h] * ox + gz[h] * oz;
    }
    u = fx * fx * fx * (fx * (fx * 6.0f - 15.0f) + 10.0f);
    w = fz * fz * fz * (fz * (fz * 6.0f - 15.0f) + 10.0f);
    n = d[0] + (d[1] - d[0]) * u;
    n = n + (d[2] + (d[3] - d[2]) * u - n) * w;
    n = 0.5f + n;
    return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
}

static float catmull(float p0, float p1, float p2, float p3, float t)
{
    return 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t
                   + (3.0f * (p1 - p2) + p3 - p0) * t * t * t);
}

float land_bicubic(double wx, double wz, double step, double off, float (*sample)(void *user, int gx, int gz), void *user)
{
    double fx = wx / step - off, fz = wz / step - off;
    int x0 = df_ifloord(fx), z0 = df_ifloord(fz), j;
    float col[4];

    for (j = 0; j < 4; j++) {
        col[j] = catmull(sample(user, x0 - 1, z0 - 1 + j), sample(user, x0, z0 - 1 + j), sample(user, x0 + 1, z0 - 1 + j),
                         sample(user, x0 + 2, z0 - 1 + j), (float)(fx - (double)x0));
    }
    return catmull(col[0], col[1], col[2], col[3], (float)(fz - (double)z0));
}

static double blend_of(const LandRules *r) { return r->blend > 0.0 ? r->blend : LAND_BLEND; }

float land_y(const LandRules *r, double wx, double wz, const LandFlat *flat, int nflat)
{
    double blend = blend_of(r);
    float y = r->height(r->user, wx, wz);
    int i;

    for (i = 0; i < nflat; i++) {
        const LandFlat *f = &flat[i];
        double dx = wx < f->x0 ? f->x0 - wx : (wx > f->x1 ? wx - f->x1 : 0.0);
        double dz = wz < f->z0 ? f->z0 - wz : (wz > f->z1 ? wz - f->z1 : 0.0);
        float k;

        if (dx >= blend || dz >= blend) {
            continue;
        }
        /* 1 on the flat, easing to 0 blend out, smooth at both ends. */
        k = (float)((1.0 - dx / blend) * (1.0 - dz / blend));
        k = k * k * (3.0f - 2.0f * k);
        y += (f->y - y) * k;
    }
    return y;
}

/* The mean of the natural land over a rectangle: LEVEL_POINTS x LEVEL_POINTS of it. */
#define LEVEL_POINTS 9
float land_level(const LandRules *r, double x0, double z0, double x1, double z1)
{
    float sum = 0.0f;
    int i, j;

    for (j = 0; j < LEVEL_POINTS; j++) {
        for (i = 0; i < LEVEL_POINTS; i++) {
            sum += r->height(r->user, x0 + (x1 - x0) * (double)i / (LEVEL_POINTS - 1), z0 + (z1 - z0) * (double)j / (LEVEL_POINTS - 1));
        }
    }
    return sum / (float)(LEVEL_POINTS * LEVEL_POINTS);
}

/* ---- Tiles ---------------------------------------------------------- */

static df_u8 entry(int record, int turn, int flip)
{
    return (df_u8)((record & LAND_RECORD) | (turn ? LAND_TURN : 0) | (flip ? LAND_FLIP : 0));
}

/*
 * One ring's 16 shapes: the corners' low bits, bit 0 south-west, 1
 * south-east, 2 north-west, 3 north-east. Its transition records turned
 * and flipped to each shape, the saddle for the two crossed ones.
 */
static void ring_entries(df_u8 *t, const LandRing *g)
{
    int s = g->shape;

    t[0] = entry(g->start, 0, 0);
    t[15] = entry(g->end, 0, 0);
    if (g->reverse) {
        t[1] = entry(s + 2, 1, 1); t[2] = entry(s + 2, 0, 0); t[3] = entry(s + 1, 1, 1); t[4] = entry(s + 2, 0, 1);
        t[5] = entry(s + 1, 0, 1); t[6] = entry(g->saddle, 1, 0); t[7] = entry(s, 1, 1); t[8] = entry(s + 2, 1, 0);
        t[9] = entry(g->saddle, 0, 0); t[10] = entry(s + 1, 0, 0); t[11] = entry(s, 0, 0); t[12] = entry(s + 1, 1, 0);
        t[13] = entry(s, 0, 1); t[14] = entry(s, 1, 0);
    } else {
        t[1] = entry(s, 1, 0); t[2] = entry(s, 0, 1); t[3] = entry(s + 1, 1, 0); t[4] = entry(s, 0, 0);
        t[5] = entry(s + 1, 0, 0); t[6] = entry(g->saddle, 0, 0); t[7] = entry(s + 2, 1, 0); t[8] = entry(s, 1, 1);
        t[9] = entry(g->saddle, 1, 0); t[10] = entry(s + 1, 0, 1); t[11] = entry(s + 2, 0, 1); t[12] = entry(s + 1, 1, 1);
        t[13] = entry(s + 2, 0, 0); t[14] = entry(s + 2, 1, 1);
    }
}

void land_march(df_u8 table[LAND_MARCH], const LandRing rings[LAND_RINGS])
{
    int r;

    for (r = 0; r < LAND_RINGS; r++) {
        ring_entries(&table[r * LAND_SHAPES], &rings[r]);
    }
}

int land_material(const LandRules *r, int tx, int tz, float y)
{
    float jitter, w;
    double f = KIND_FREQ;

    if (y <= r->sea_y + SEA_EDGE) {
        return LAND_WATER;
    }
    /* The shore, its line a little ragged. */
    jitter = r->shore_ragged * ((float)(land_hash(tx, tz, RAGGED_SEED) & RAGGED_STEPS) * (2.0f / (float)RAGGED_STEPS) - 1.0f);
    if (y <= r->shore_y + jitter) {
        return LAND_SHORE;
    }
    w = 0.9f * land_noise((double)tx * f, (double)tz * f, KIND_SEED)
        + 0.36f * land_noise((double)tx * f * 2.0, (double)tz * f * 2.0, KIND_SEED + 1u)
        + 0.144f * land_noise((double)tx * f * 4.0, (double)tz * f * 4.0, KIND_SEED + 2u);
    if (w < KIND_SHORE) {
        return LAND_SHORE;
    }
    return w > KIND_ROCK ? LAND_ROCK : LAND_GRASS;
}

static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

/* Bilinear in the chunk's grid [z][x], at grid units gx, gz (0..LAND_CELLS). */
static float grid_at(const float g[LAND_CELLS + 1][LAND_CELLS + 1], float gx, float gz)
{
    int ix = df_ifloor(gx), iz = df_ifloor(gz);
    float fx, fz;

    ix = ix < 0 ? 0 : (ix > LAND_CELLS - 1 ? LAND_CELLS - 1 : ix);
    iz = iz < 0 ? 0 : (iz > LAND_CELLS - 1 ? LAND_CELLS - 1 : iz);
    fx = gx - (float)ix;
    fz = gz - (float)iz;
    return lerpf(lerpf(g[iz][ix], g[iz][ix + 1], fx), lerpf(g[iz + 1][ix], g[iz + 1][ix + 1], fx), fz);
}

void land_chunk(LandChunk *t, const LandRules *r, int cx, int cz, const LandFlat *flat, int nflat)
{
    df_u8 kind[LAND_TILES + 1][LAND_TILES + 1];
    double x0 = (double)cx * LAND_CHUNK, z0 = (double)cz * LAND_CHUNK;
    int i, j;

    t->cx = cx;
    t->cz = cz;
    for (j = 0; j <= LAND_CELLS; j++) {
        for (i = 0; i <= LAND_CELLS; i++) {
            t->y[j][i] = land_y(r, x0 + (double)(i * LAND_CELL), z0 + (double)(j * LAND_CELL), flat, nflat);
        }
    }
    t->covered = 0;
    for (j = 0; j < LAND_CELLS; j++) {
        for (i = 0; i < LAND_CELLS; i++) {
            double mx = x0 + ((double)i + 0.5) * LAND_CELL, mz = z0 + ((double)j + 0.5) * LAND_CELL;
            int k;

            for (k = 0; k < nflat; k++) {
                if (mx > flat[k].x0 && mx < flat[k].x1 && mz > flat[k].z0 && mz < flat[k].z1) {
                    t->covered |= 1u << (j * LAND_CELLS + i);
                }
            }
        }
    }
    /* Each tile corner's material, its height bilinear in the grid (the shore and the sea follow it). */
    for (j = 0; j <= LAND_TILES; j++) {
        for (i = 0; i <= LAND_TILES; i++) {
            float y = grid_at((const float (*)[LAND_CELLS + 1])t->y, (float)i / (float)CELL_TILES, (float)j / (float)CELL_TILES);
            int tx = cx * LAND_TILES + i, tz = cz * LAND_TILES + j;
            int m = r->material ? r->material(r->user, tx, tz, y) : land_material(r, tx, tz, y);

            kind[j][i] = (df_u8)(m < 0 ? 0 : (m >= LAND_MATERIALS ? LAND_MATERIALS - 1 : m));
        }
    }
    /* Each tile from its corners: j counts north, the tiles' rows from the north. */
    for (j = 0; j < LAND_TILES; j++) {
        for (i = 0; i < LAND_TILES; i++) {
            int b0 = kind[j][i], b1 = kind[j][i + 1], b2 = kind[j + 1][i], b3 = kind[j + 1][i + 1];
            int shape = (b0 & 1) | (b1 & 1) << 1 | (b2 & 1) << 2 | (b3 & 1) << 3;
            int ring = (b0 + b1 + b2 + b3) >> 2;

            t->tiles[(LAND_TILES - 1 - j) * LAND_TILES + i] = r->march ? r->march[shape | ring << 4] : (df_u8)ring;
        }
    }
}

float land_height_in(const LandChunk *t, float lx, float lz)
{
    return grid_at(t->y, lx / (float)LAND_CELL, lz / (float)LAND_CELL);
}

float land_slope_in(const LandChunk *t, float lx, float lz)
{
    int ix = df_ifloor(lx / (float)LAND_CELL), iz = df_ifloor(lz / (float)LAND_CELL);
    float dx, dz;

    ix = ix < 0 ? 0 : (ix > LAND_CELLS - 1 ? LAND_CELLS - 1 : ix);
    iz = iz < 0 ? 0 : (iz > LAND_CELLS - 1 ? LAND_CELLS - 1 : iz);
    dx = (t->y[iz][ix + 1] - t->y[iz][ix] + t->y[iz + 1][ix + 1] - t->y[iz + 1][ix]) * 0.5f;
    dz = (t->y[iz + 1][ix] - t->y[iz][ix] + t->y[iz + 1][ix + 1] - t->y[iz][ix + 1]) * 0.5f;
    dx = dx < 0.0f ? -dx : dx;
    dz = dz < 0.0f ? -dz : dz;
    return (dx > dz ? dx : dz) / (float)LAND_CELL;
}

int land_tile_in(const LandChunk *t, float lx, float lz)
{
    int col = df_ifloor(lx / (float)LAND_TILE), row = LAND_TILES - 1 - df_ifloor(lz / (float)LAND_TILE);

    col = col < 0 ? 0 : (col > LAND_TILES - 1 ? LAND_TILES - 1 : col);
    row = row < 0 ? 0 : (row > LAND_TILES - 1 ? LAND_TILES - 1 : row);
    return t->tiles[row * LAND_TILES + col];
}

/* ---- Meshes --------------------------------------------------------- */

typedef struct Leaf {
    /* South-west tile corner (tile units from the chunk's south-west), and its sides in tiles. */
    int tx, tz, nx, nz;
    int tile;
    int slot;
} Leaf;

static float root(float v)
{
    __asm__ __volatile__("fsqrt" : "=t"(v) : "0"(v));
    return v;
}

/*
 * One triangle as its own face, its normal from its corners. up 1: the
 * normal must point up (ground), else along (ox, oz) (a skirt, outward);
 * the corners are swapped when it does not.
 */
static void put_tri(Mesh *m, const float *p, const float *uv, int slot, int up, float ox, float oz)
{
    Tri *tri;
    Face *f;
    float ax = p[3] - p[0], ay = p[4] - p[1], az = p[5] - p[2];
    float bx = p[6] - p[0], by = p[7] - p[1], bz = p[8] - p[2];
    float nx = by * az - bz * ay, ny = bz * ax - bx * az, nz = bx * ay - by * ax, l;
    int order[3], k;

    order[0] = 0; order[1] = 1; order[2] = 2;
    if ((up && ny < 0.0f) || (!up && nx * ox + nz * oz < 0.0f)) {
        order[1] = 2; order[2] = 1;
        nx = -nx; ny = -ny; nz = -nz;
    }
    l = root(nx * nx + ny * ny + nz * nz);
    if (l <= 0.0f) {
        return;
    }
    tri = &m->tris[m->ntris];
    for (k = 0; k < 3; k++) {
        tri->x[k] = p[order[k] * 3];
        tri->y[k] = p[order[k] * 3 + 1];
        tri->z[k] = p[order[k] * 3 + 2];
        tri->u[k] = uv[order[k] * 2];
        tri->v[k] = uv[order[k] * 2 + 1];
    }
    tri->tex_file = 0;
    tri->tex_image = 0;
    tri->slot = (df_u16)slot;
    f = &m->faces[m->nfaces];
    f->nx = nx / l;
    f->ny = ny / l;
    f->nz = nz / l;
    f->first = m->ntris;
    f->ntris = 1;
    f->fan = 0;
    m->ntris++;
    m->nfaces++;
}

static Mesh *new_mesh(int tris)
{
    Mesh *m = (Mesh *)mem_alloc(sizeof(Mesh));

    if (!m) {
        return 0;
    }
    mem_zero(m, sizeof(Mesh));
    m->tris = (Tri *)mem_alloc((df_u32)tris * (df_u32)sizeof(Tri));
    m->faces = (Face *)mem_alloc((df_u32)tris * (df_u32)sizeof(Face));
    if (!m->tris || !m->faces) {
        return 0;
    }
    m->face_cap = tris;
    return m;
}

/* The mesh's slots, once each, as its slot keys (texcache's nearest-use notes). */
static void key_slots(Mesh *m)
{
    df_u16 keys[MESH_KEYS];
    int n = 0, t;

    for (t = 0; t < m->ntris; t++) {
        int k;

        for (k = 0; k < n && keys[k] != m->tris[t].slot; k++) {
        }
        if (k == n && n < MESH_KEYS) {
            keys[n++] = m->tris[t].slot;
        }
    }
    m->slot_keys = n ? (df_u16 *)mem_alloc((df_u32)n * (df_u32)sizeof(df_u16)) : 0;
    for (t = 0; m->slot_keys && t < n; t++) {
        m->slot_keys[t] = keys[t];
    }
    m->nslot_keys = m->slot_keys ? n : 0;
    m->have_keys = 1;
}

static int tile_at(const LandChunk *t, int tx, int tz) { return t->tiles[(LAND_TILES - 1 - tz) * LAND_TILES + tx]; }

/*
 * A tile corner's texels over a leaf: lx east and lz north, in tiles
 * from the leaf's corner, the tile turned and flipped. A tile repeats
 * every LAND_TILE_TEXELS texels, so a whole number of tiles added to v
 * changes nothing; ext (the leaf's longer side) keeps it positive.
 */
static void leaf_uv(int tile, int ext, float lx, float lz, float *u, float *v)
{
    float fe = (float)ext, su, sv;
    int turn = (tile & LAND_TURN) != 0, flip = (tile & LAND_FLIP) != 0;

    if (turn && flip) { su = fe - lz; sv = lx; }
    else if (turn) { su = lz; sv = fe - lx; }
    else if (flip) { su = fe - lx; sv = fe - lz; }
    else { su = lx; sv = lz; }
    *u = su * (float)LAND_TILE_TEXELS;
    *v = (fe - sv) * (float)LAND_TILE_TEXELS;
}

/*
 * A cell's tiles as rectangles of one tile each, greedily: the first
 * tile not taken, as wide as its row runs, as tall as whole rows of
 * that width run. Inside a cell the height is bilinear, so a rectangle's
 * edge is straight and a neighbour's corner on it lies on it: no crack.
 */
static void cell_leaves(const LandChunk *t, int ci, int cj, Leaf *leaf, int *nleaf)
{
    df_u8 taken[CELL_TILES][CELL_TILES];
    int x, z;

    mem_zero(taken, sizeof(taken));
    for (z = 0; z < CELL_TILES; z++) {
        for (x = 0; x < CELL_TILES; x++) {
            int tile, w, h, i, j;
            Leaf *l;

            if (taken[z][x]) {
                continue;
            }
            tile = tile_at(t, ci * CELL_TILES + x, cj * CELL_TILES + z);
            for (w = 1; x + w < CELL_TILES && !taken[z][x + w] && tile_at(t, ci * CELL_TILES + x + w, cj * CELL_TILES + z) == tile; w++) {
            }
            for (h = 1; z + h < CELL_TILES; h++) {
                for (i = 0; i < w && !taken[z + h][x + i] && tile_at(t, ci * CELL_TILES + x + i, cj * CELL_TILES + z + h) == tile; i++) {
                }
                if (i < w) {
                    break;
                }
            }
            for (j = 0; j < h; j++) {
                for (i = 0; i < w; i++) {
                    taken[z + j][x + i] = 1;
                }
            }
            l = &leaf[(*nleaf)++];
            l->tx = ci * CELL_TILES + x;
            l->tz = cj * CELL_TILES + z;
            l->nx = w;
            l->nz = h;
            l->tile = tile;
            l->slot = 0;
        }
    }
}

/* Two triangles of a quad's corners 0 south-west, 1 south-east, 2 north-east, 3 north-west: 0 1 2, then 0 2 3. */
static void put_quad(Mesh *m, float p[4][3], float uv[4][2], int slot, int up, float ox, float oz)
{
    int k;

    for (k = 0; k < 2; k++) {
        int idx[3], q;
        float tri[9], tuv[6];

        idx[0] = 0;
        idx[1] = k == 0 ? 1 : 2;
        idx[2] = k == 0 ? 2 : 3;
        for (q = 0; q < 3; q++) {
            tri[q * 3] = p[idx[q]][0];
            tri[q * 3 + 1] = p[idx[q]][1];
            tri[q * 3 + 2] = p[idx[q]][2];
            tuv[q * 2] = uv[idx[q]][0];
            tuv[q * 2 + 1] = uv[idx[q]][1];
        }
        put_tri(m, tri, tuv, slot, up, ox, oz);
    }
}

Mesh *land_near_mesh(const LandChunk *t, int (*slot_of)(int record, void *user), void *user)
{
    Leaf leaf[LAND_TILES * LAND_TILES];
    int nleaf = 0, ci, cj, i;
    Mesh *m;

    for (cj = 0; cj < LAND_CELLS; cj++) {
        for (ci = 0; ci < LAND_CELLS; ci++) {
            if (!(t->covered & (1u << (cj * LAND_CELLS + ci)))) {
                cell_leaves(t, ci, cj, leaf, &nleaf);
            }
        }
    }
    if (nleaf < 1) {
        return 0;
    }
    /* Each leaf's picture, then the leaves in order of it: one bind a run. */
    for (i = 0; i < nleaf; i++) {
        leaf[i].slot = slot_of(leaf[i].tile & LAND_RECORD, user);
    }
    for (i = 1; i < nleaf; i++) {
        Leaf l = leaf[i];
        int j;

        for (j = i; j > 0 && leaf[j - 1].slot > l.slot; j--) {
            leaf[j] = leaf[j - 1];
        }
        leaf[j] = l;
    }
    m = new_mesh(nleaf * 2);
    if (!m) {
        return 0;
    }
    for (i = 0; i < nleaf; i++) {
        const Leaf *l = &leaf[i];
        float p[4][3], uv[4][2];
        int k, ix = l->tx / CELL_TILES, iz = l->tz / CELL_TILES;

        if (l->slot < 0) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            float lx = (float)((k == 1 || k == 2) ? l->nx : 0), lz = (float)(k >= 2 ? l->nz : 0), gx, gz;

            p[k][0] = ((float)l->tx + lx) * (float)LAND_TILE;
            p[k][2] = ((float)l->tz + lz) * (float)LAND_TILE;
            /* Bilinear in the leaf's own cell, so an edge between cells is straight. */
            gx = p[k][0] / (float)LAND_CELL;
            gz = p[k][2] / (float)LAND_CELL;
            p[k][1] = lerpf(lerpf(t->y[iz][ix], t->y[iz][ix + 1], gx - (float)ix), lerpf(t->y[iz + 1][ix], t->y[iz + 1][ix + 1], gx - (float)ix),
                            gz - (float)iz);
            leaf_uv(l->tile, l->nx > l->nz ? l->nx : l->nz, lx, lz, &uv[k][0], &uv[k][1]);
        }
        put_quad(m, p, uv, l->slot, 1, 0.0f, 0.0f);
    }
    key_slots(m);
    mesh_measure(m);
    /* A land's corner is shared by up to six triangles (mesh_index). */
    mesh_index(m);
    return m->ntris > 0 ? m : 0;
}

/* A far quad's cell span: FAR_QUADS a side, each this many cells. */
#define FAR_CELLS (LAND_CELLS / FAR_QUADS)

Mesh *land_far_mesh(const LandChunk *t, int slot, int side)
{
    Mesh *m = new_mesh(2 * FAR_QUADS * FAR_QUADS + 2 * 4 * FAR_QUADS);
    float scale = (float)side / (float)LAND_CHUNK;
    int ci, cj, e;

    if (!m) {
        return 0;
    }
    for (cj = 0; cj < FAR_QUADS; cj++) {
        for (ci = 0; ci < FAR_QUADS; ci++) {
            float p[4][3], uv[4][2];
            int k;

            /* A quad is a flat's when its middle cell and its corner cell are. */
            if (t->covered & (1u << ((cj * FAR_CELLS + 1) * LAND_CELLS + ci * FAR_CELLS + 1)) && t->covered & (1u << (cj * FAR_CELLS * LAND_CELLS + ci * FAR_CELLS))) {
                continue;
            }
            for (k = 0; k < 4; k++) {
                int gx = ci * FAR_CELLS + ((k == 1 || k == 2) ? FAR_CELLS : 0), gz = cj * FAR_CELLS + (k >= 2 ? FAR_CELLS : 0);

                p[k][0] = (float)(gx * LAND_CELL);
                p[k][1] = t->y[gz][gx];
                p[k][2] = (float)(gz * LAND_CELL);
                uv[k][0] = p[k][0] * scale;
                uv[k][1] = ((float)LAND_CHUNK - p[k][2]) * scale;
            }
            put_quad(m, p, uv, slot, 1, 0.0f, 0.0f);
        }
    }
    /*
     * Skirts: each edge's lengths hang down by twice how far the fine
     * grid's middle point stands off the coarse line, and a little: a near
     * neighbour's edge, bent there, then never shows sky under it.
     */
    for (e = 0; e < 4; e++) {
        int s;

        for (s = 0; s < FAR_QUADS; s++) {
            int ax, az, bx, bz, mx, mz, cell, k;
            float depth, off, ox, oz, p[4][3], uv[4][2];

            /* Grid corners along edge e: 0 south, 1 east, 2 north, 3 west. */
            if (e == 0 || e == 2) {
                az = bz = mz = e == 0 ? 0 : LAND_CELLS;
                ax = s * FAR_CELLS;
                bx = ax + FAR_CELLS;
                mx = ax + 1;
                cell = (e == 0 ? 0 : LAND_CELLS - 1) * LAND_CELLS + mx;
            } else {
                ax = bx = mx = e == 1 ? LAND_CELLS : 0;
                az = s * FAR_CELLS;
                bz = az + FAR_CELLS;
                mz = az + 1;
                cell = mz * LAND_CELLS + (e == 1 ? LAND_CELLS - 1 : 0);
            }
            if (t->covered & (1u << cell)) {
                continue;
            }
            off = t->y[mz][mx] - (t->y[az][ax] + t->y[bz][bx]) * 0.5f;
            off = off < 0.0f ? -off : off;
            depth = SKIRT_DEPTH + 2.0f * off;
            ox = e == 1 ? 1.0f : (e == 3 ? -1.0f : 0.0f);
            oz = e == 2 ? 1.0f : (e == 0 ? -1.0f : 0.0f);
            for (k = 0; k < 4; k++) {
                int gx = k == 0 || k == 3 ? ax : bx, gz = k == 0 || k == 3 ? az : bz;

                p[k][0] = (float)(gx * LAND_CELL);
                p[k][1] = t->y[gz][gx] - (k >= 2 ? depth : 0.0f);
                p[k][2] = (float)(gz * LAND_CELL);
                uv[k][0] = p[k][0] * scale;
                uv[k][1] = ((float)LAND_CHUNK - p[k][2]) * scale;
            }
            put_quad(m, p, uv, slot, 0, ox, oz);
        }
    }
    if (m->ntris < 1) {
        return 0;
    }
    key_slots(m);
    mesh_measure(m);
    mesh_index(m);
    return m;
}
