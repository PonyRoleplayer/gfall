#include "game/dagger/places/world_internal.h"

/*
 * A place's creatures and people (split from world.c on 2026-11-29): the creature markers of a dungeon's blocks, each made an entity where it stands, its walk and idle sheets read as
 * the camera comes near (world_creatures_step), and a building's people made through the entity hooks (docs/entities.md).
 */
int wld_note_foes(World *world, const Block *block, int b)
{
    int water;
    int i;

    water = enemy_water(block->marker, block->nmarker);
    for (i = 0; i < block->nmarker; i++) {
        const Marker *mk;
        Foe *f;
        int kind;
        int female;
        int passive;

        mk = &block->marker[i];
        kind = enemy_at(mk, water, &female, &passive);
        if (kind < 0) {
            continue;
        }
        if (world->nfoe >= MAX_FOES) {
            log_print(LOG_WARN, "world: more than %d creatures; the rest left out\n", MAX_FOES);
            return 1;
        }
        if (!world->foe) {
            world->foe = (Foe *)mem_alloc(MAX_FOES * (df_u32)sizeof(Foe));
            if (!world->foe) {
                wld_why("out of memory");
                return 0;
            }
        }
        f = &world->foe[world->nfoe++];
        f->x = mk->x;
        f->y = mk->y;
        f->z = mk->z;
        f->thing = ((df_u32)b << 24) | (mk->pos & 0xFFFFFFu);
        f->kind = (df_i16)kind;
        f->female = (df_u8)female;
        f->passive = (df_u8)passive;
    }
    return 1;
}

/*
 * A sprite picture's slot in the table, not read: a creature's, read
 * when it comes near (world_creatures_step). One already there is used
 * as it is. 0 when the table is full.
 */
static int reserve_image(World *world, int file, int image, int *slot_out)
{
    int slot;

    slot = wld_find_slot(world, (df_u16)file, (df_u16)image);
    if (slot >= 0) {
        world->cutout[slot] = 1;
        *slot_out = slot;
        return 1;
    }
    if (world->nimages >= MAX_IMAGES || !wld_add_file(world, file)) {
        return 0;
    }
    slot = world->nimages;
    world->images[slot] = 0;
    world->key_file[slot] = (df_u16)file;
    world->key_image[slot] = (df_u16)image;
    world->cutout[slot] = 1;
    world->wall[slot] = 0;
    world->nimages++;
    *slot_out = slot;
    return 1;
}

/*
 * One pose of a creature: records[k] of archive for view k, each a
 * sprite picture's slot, read later; its sizes come with its pictures.
 * 0 when the table is full: the creature is left out.
 */
static int foe_pose(World *world, int archive, const int *records, int rate, EntityPose *pose)
{
    int k;

    mem_zero(pose, sizeof(EntityPose));
    for (k = 0; k < ENTITY_VIEWS; k++) {
        int slot;

        if (!reserve_image(world, archive, records[k], &slot)) {
            return 0;
        }
        pose->slot[k] = (df_u16)slot;
    }
    pose->rate = (df_u8)rate;
    return 1;
}

/* The highest floor within FOE_RAY_LEN under (x, y + FOE_RAY_UP, z); 0 when none. */
int wld_foe_floor(const World *world, float x, float y, float z, float *floor_y)
{
    float o[3];
    float d[3];
    float best;
    int i;

    o[0] = x;
    o[1] = y + FOE_RAY_UP;
    o[2] = z;
    d[0] = 0.0f;
    d[1] = -1.0f;
    d[2] = 0.0f;
    best = FOE_RAY_LEN;
    for (i = 0; i < world->ninst; i++) {
        const Bound *b;
        float t;

        b = &world->bounds[i];
        if (x < b->cx - b->ex || x > b->cx + b->ex || z < b->cz - b->ez || z > b->cz + b->ez
            || o[1] < b->cy - b->ey || o[1] - best > b->cy + b->ey) {
            continue;
        }
        if (instance_ray(&world->inst[i], o, d, best, &t) && t < best) {
            best = t;
        }
    }
    if (best >= FOE_RAY_LEN) {
        return 0;
    }
    *floor_y = o[1] - best;
    return 1;
}

/*
 * The creatures as entities, now the place's pictures are chosen: each
 * kind's walking records 0..4 and, if it has them, its standing 15..19,
 * with Daggerfall Unity's exceptions (MobileUnit's animation sets): a
 * woman of 483 (a thief, a bard, a burglar, an acrobat) stands turned a
 * little in record 11, as her 16 is broken; a rat's standing 16 to 18
 * and a ghost's or wraith's side-on 2 face the viewer's right. A flyer
 * or a ghost hangs where its marker is (the marker its middle); the
 * rest stand on the floor under it. Each faces one of eight ways, and
 * starts its frames, by where it stands: the same every load.
 */
int wld_add_foes(World *world)
{
    static const int walk[ENTITY_VIEWS] = { 0, 1, 2, 3, 4 };
    static const int idle[ENTITY_VIEWS] = { 15, 16, 17, 18, 19 };
    static const int idle_483[ENTITY_VIEWS] = { 15, 11, 17, 18, 19 };
    int i;

    if (world->nfoe < 1) {
        return 1;
    }
    world->ent = (Entity *)mem_alloc((df_u32)world->nfoe * (df_u32)sizeof(Entity));
    world->ent_kind = (df_i16 *)mem_alloc((df_u32)world->nfoe * (df_u32)sizeof(df_i16));
    world->ent_passive = (df_u8 *)mem_alloc((df_u32)world->nfoe);
    world->ent_state = (df_u8 *)mem_alloc((df_u32)world->nfoe);
    if (!world->ent || !world->ent_kind || !world->ent_passive || !world->ent_state) {
        wld_why("out of memory");
        return 0;
    }
    for (i = 0; i < world->nfoe; i++) {
        const Foe *f;
        Entity *e;
        int archive;
        int kind;
        unsigned int hash;

        f = &world->foe[i];
        kind = (int)f->kind;
        archive = enemy_archive(kind, f->female);
        e = &world->ent[world->nent];
        entity_init(e);
        if (!foe_pose(world, archive, walk, enemy_flies(kind) ? FOE_FLY_RATE : FOE_MOVE_RATE, &e->pose[ENTITY_WALK])) {
            continue;
        }
        if (kind == ENEMY_GHOST || kind == ENEMY_WRAITH) {
            e->pose[ENTITY_WALK].right = 1u << 2;
        }
        if (enemy_translucent(kind)) { e->flags |= ENT_TRANSLUCENT; }
        e->pose[ENTITY_IDLE].slot[0] = 0xffff;
        if (enemy_has_idle(kind)) {
            if (!foe_pose(world, archive, f->female && archive == 483 ? idle_483 : idle,
                          FOE_IDLE_RATE, &e->pose[ENTITY_IDLE])) {
                continue;
            }
            if (kind == ENEMY_RAT) {
                e->pose[ENTITY_IDLE].right = (1u << 1) | (1u << 2) | (1u << 3);
            }
        }
        e->x = f->x;
        e->y = f->y;
        e->z = f->z;
        hash = (unsigned int)df_iround(f->x) * 7u + (unsigned int)df_iround(f->z) * 13u;
        e->yaw = (float)(int)((hash >> 3) & 7u) * (DF_TAU / 8.0f);
        e->phase = (df_u8)(hash & 255u);
        e->moving = 0;
        if (world->keep_place) {
            e->key.place = world->keep_place;
            e->key.thing = f->thing;
        }
        /* Not drawn until its pictures are read (world_creatures_step). */
        e->live = 0;
        world->ent_kind[world->nent] = (df_i16)kind;
        world->ent_passive[world->nent] = f->passive;
        world->ent_state[world->nent] = FOE_PENDING;
        world->nent++;
    }
    return 1;
}

/* Every picture slot of entity e's two poses, in turn: k from 0; -1 past the last. */
static int foe_slot(const Entity *e, int k)
{
    const EntityPose *pose;

    if (k >= 2 * ENTITY_VIEWS) {
        return -1;
    }
    pose = k < ENTITY_VIEWS ? &e->pose[ENTITY_WALK] : &e->pose[ENTITY_IDLE];
    return pose->slot[k % ENTITY_VIEWS] == 0xffff ? -2 : (int)pose->slot[k % ENTITY_VIEWS];
}

/* Its pictures read: each view's size from its record, standing on its floor (a flyer at its marker), drawn. */
static void foe_finish(World *world, int n)
{
    Entity *e;
    int kind;
    int p;
    float ground;

    e = &world->ent[n];
    kind = (int)world->ent_kind[n];
    for (p = 0; p < 2; p++) {
        EntityPose *pose;
        int k;

        pose = p ? &e->pose[ENTITY_IDLE] : &e->pose[ENTITY_WALK];
        for (k = 0; k < ENTITY_VIEWS; k++) {
            const Image *img;

            if (pose->slot[k] == 0xffff) {
                continue;
            }
            img = world->images[pose->slot[k]];
            pose->w[k] = (df_u16)wld_flat_extent(img->width, img->xscale);
            pose->h[k] = (df_u16)wld_flat_extent(img->height, img->yscale);
        }
    }
    /* e->y is still its marker's point. */
    if (!(enemy_flies(kind) || enemy_spectral(kind)) && wld_foe_floor(world, e->x, e->y, e->z, &ground)) {
        e->y = ground;
    } else {
        e->y -= (float)entity_pose(e)->h[0] * 0.5f;
    }
    e->live = 1;
    world->ent_state[n] = FOE_READY;
}

/*
 * The next part of reading entity n's pictures: a 32 KB piece of a
 * TEXTURE file (texture_file_step), or one picture decoded, laid out as
 * a sheet of its frames or padded, and put on the card by distance
 * (texcache_resident_add); with every one read, the creature is
 * finished. A record that does not read leaves the creature out.
 */
static void foe_part(World *world, int n)
{
    const Entity *e;
    int k;

    e = &world->ent[n];
    for (k = 0;; k++) {
        Image *img;
        int slot;
        int file;
        int image;
        int extent;

        slot = foe_slot(e, k);
        if (slot == -1) {
            break;
        }
        if (slot < 0 || world->images[slot]) {
            continue;
        }
        file = (int)world->key_file[slot];
        image = (int)world->key_image[slot];
        if (!texture_file_step(file)) {
            return;
        }
        img = wld_load_frame(file, image, 0);
        if (!img) {
            world->ent_state[n] = FOE_FAILED;
            log_print(LOG_WARN, "world: a creature's picture TEXTURE.%d record %d did not read", file, image);
            return;
        }
        world->images[slot] = img;
        if (!wld_make_sheet(world, slot, file, image)) {
            texture_pad(img);
        }
        /* Its square made, its raw pixels given back: nothing reads a creature's again. */
        texture_drop_raw(img);
        extent = wld_flat_extent(img->width, img->xscale);
        texcache_resident_add(slot, img, 1, extent > 0 ? (float)img->width / (float)extent : 1.0f);
        return;
    }
    foe_finish(world, n);
}

int world_creatures_step(World *world, const Camera *cam, float radius, float budget_ms)
{
    df_u32 start;
    df_u32 budget;
    int left;

    if (!world || world->nent < 1) {
        return 0;
    }
    start = prof_now();
    budget = budget_ms > 0.0f && prof_per_ms() ? (df_u32)df_iround(budget_ms * (float)prof_per_ms()) : 0u;
    for (;;) {
        float best_d;
        int best;
        int i;

        /* The nearest still to read, within radius (0: any); every one with no camera. */
        best = -1;
        best_d = 0.0f;
        left = 0;
        for (i = 0; i < world->nent; i++) {
            float dx;
            float dz;
            float d;

            if (world->ent_state[i] != FOE_PENDING) {
                continue;
            }
            d = 0.0f;
            if (cam) {
                dx = world->ent[i].x - cam->x;
                dz = world->ent[i].z - cam->z;
                d = dx * dx + dz * dz;
                if (radius > 0.0f && d > radius * radius) {
                    continue;
                }
            }
            left++;
            if (best < 0 || d < best_d) {
                best = i;
                best_d = d;
            }
        }
        if (best < 0) {
            return 0;
        }
        foe_part(world, best);
        /* With a budget, until it is spent (a part at least); with none, until all are read. */
        if (budget_ms > 0.0f && (budget == 0u || prof_now() - start >= budget)) {
            return left;
        }
    }
}

static World *g_building;

/* The picture a hook asks for, read and placed in the place being built (before the images are finished), and the place's editor markers. */
static int build_slot(int file, int image, int *slot, int *w, int *h)
{
    const Image *img;
    int s;

    if (!g_building || !wld_place_image(g_building, file, image, 1, &s)) {
        return 0;
    }
    img = g_building->images[s];
    *slot = s;
    *w = wld_flat_extent(img->width, img->xscale);
    *h = wld_flat_extent(img->height, img->yscale);
    return *w >= 1 && *h >= 1;
}

static int build_marker(int record, int n, float *x, float *y, float *z)
{
    int i;

    if (g_building && g_building->place == PLACE_DUNGEON) {
        /* A whole dungeon: its quest markers (199.11, 199.18) in the blocks' order, as dunstream numbers them; record -1 either. */
        for (i = 0; i < g_building->ndmark; i++) {
            const Marker *mk;

            mk = &g_building->dmark[i];
            if ((mk->record == 11 || mk->record == 18) && (record < 0 || (int)mk->record == record) && n-- == 0) {
                *x = mk->x; *y = mk->y; *z = mk->z;
                return 1;
            }
        }
        return 0;
    }
    return world_marker_nth(g_building, record, n, x, y, z);
}

/* The game's say (entbuild.h): each person the builder made is changed or dropped, then the game's own are added. Pictures it asks for are placed here, before the images are finished. */
void wld_run_entity_hooks(World *world)
{
    static const EntBuilder builder = { build_slot, build_marker };
    EntBuild b;
    int i, n, kept, made;

    if (!entbuild_have_hooks()) {
        return;
    }
    mem_zero(&b, sizeof(b));
    b.place = world->place;
    b.region = world->in_region;
    b.index = world->in_index;
    b.block = world->in_block;
    b.record = world->in_record;
    b.source = ENT_SRC_PEOPLE;
    b.count = world->npers;
    if (world->npers > 0) {
        b.has_first = 1;
        b.first_x = world->pers[0].x; b.first_y = world->pers[0].y; b.first_z = world->pers[0].z;
    }
    g_building = world;
    entbuild_begin(&builder);
    kept = 0;
    n = world->npers;
    for (i = 0; i < n; i++) {
        b.nth = i;
        if (entbuild_change(&b, &world->pers[i])) {
            if (kept != i) { world->pers[kept] = world->pers[i]; }
            kept++;
        }
    }
    world->npers = kept;
    if (world->npers < PEOPLE_MAX) {
        b.nth = world->npers;
        made = entbuild_add(&b, world->pers + world->npers, PEOPLE_MAX - world->npers);
        if (made > 0) {
            int k;

            /* A dungeon's markers are flat centres: the game's people stand on the floor under theirs. */
            for (k = world->npers; world->place == PLACE_DUNGEON && k < world->npers + made; k++) {
                float ground;

                if (wld_foe_floor(world, world->pers[k].x, world->pers[k].y, world->pers[k].z, &ground)) { world->pers[k].y = ground; }
                else { world->pers[k].y -= (float)world->pers[k].pose[ENTITY_IDLE].h[0] * 0.5f; }
            }
            world->npers += made;
        }
    }
    entbuild_end();
    g_building = 0;
}
