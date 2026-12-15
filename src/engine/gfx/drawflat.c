/*
 * Flats and entities (docs/sprites.md, docs/entities.md): a flat's card
 * facing the camera, the entities' pass and the pictures it notes for
 * the card, and draw_prime, which notes a place's pictures and starts
 * its sound before the first frame.
 */

#include "engine/gfx/draw_internal.h"
#include "engine/gfx/shadowplane.h"
#include "engine/scene/collide.h"
#include "engine/scene/ent.h"
#include "engine/core/mem.h"

/* How much farther than it stands an entity's views not shown are noted: two levels down. */
#define ENTITY_OTHER_VIEWS 4.0f

/*
 * An entity's pictures noted for the card (docs/entities.md): the view
 * shown, fl, at its distance d; the others as if ENTITY_OTHER_VIEWS
 * farther, two levels down, a sixteenth of the bytes. Each view is its
 * own picture, and one not noted is the first the card frees, so a turn
 * landed on its 8 x 8 copy; all at full size, two people close took most
 * of the card. A turn shows a quarter-size view for a frame or two, then
 * the sharp one.
 */
static void note_entity(const Entity *e, int shown, float d)
{
    int p;
    int k;

    /* Every pose it may turn to or act: a view not noted is the first the card frees. */
    for (p = 0; p < ENTITY_POSES; p++) {
        const EntityPose *pose;

        pose = &e->pose[p];
        if (pose->w[0] == 0 && pose->h[0] == 0) {
            continue;
        }
        for (k = 0; k < ENTITY_VIEWS; k++) {
            if (pose->slot[k] != SLOT_NONE && pose->slot[k] != shown) {
                texcache_note((int)pose->slot[k], d * ENTITY_OTHER_VIEWS);
            }
        }
    }
    texcache_note(shown, d);
}

/*
 * The place's song and sounds from cam, as the first frame would start
 * them: the song read and turned into MIDI buffers here, under the hold,
 * not in the frame (up to 20 ms on the 233).
 */
static void prime_sound(const Level *level, const Camera *cam)
{
    Weather w;
    Daylight dl;
    int lit;

    weather_state(&w);
    lit = level->scene.outdoor && daylight_on();
    if (lit) {
        daylight_at(clock_minute(), &dl);
    }
    ambience_frame(level, cam, &w, lit ? dl.lamps : 0.0f, 0, 0.0f);
}

void draw_prime(const Level *level, const Camera *cam)
{
    const Scene *sc;
    float focal;
    int pass;

    if (!level || !cam) {
        return;
    }
    prime_sound(level, cam);
    if (!texcache_resident()) {
        return;
    }
    sc = &level->scene;
    focal = camera_focal();
    focal = focal < 1.0f ? 1.0f : focal;
    /*
     * As a frame notes them, every loaded picture by its nearest use, then
     * the service with no byte budget; again while it still sends (it sends
     * at most a few a call, the most needed first). Load time: casts are fine.
     */
    for (pass = 0; pass < 256; pass++) {
        EntList lists[ENT_LISTS];
        int nlists;
        int li;
        int before;
        int after;
        int i;

        for (i = 0; i < sc->nmodels; i++) {
            const Instance *in;
            const Bound *b;
            float dx, dy, dz, d;
            int k;

            in = &sc->models[i];
            if (!in->mesh || !in->mesh->have_keys || sc->bounds[i].ex < 0.0f) {
                continue;
            }
            b = &sc->bounds[i];
            dx = b->cx - cam->x;
            dy = b->cy - cam->y;
            dz = b->cz - cam->z;
            d = df_sqrt(dx * dx + dy * dy + dz * dz) - (b->ex > b->ez ? b->ex : b->ez);
            for (k = 0; k < in->mesh->nslot_keys; k++) {
                texcache_note((int)in->mesh->slot_keys[k], d > 0.0f ? d : 0.0f);
            }
        }
        for (i = 0; i < sc->nsprites; i++) {
            const Flat *fl;
            float dx, dz;

            fl = &sc->sprites[i];
            if (fl->w <= 0.0f || fl->slot == SLOT_NONE) {
                continue;
            }
            dx = fl->x - cam->x;
            dz = fl->z - cam->z;
            texcache_note((int)fl->slot, df_sqrt(dx * dx + dz * dz));
        }
        /* The entities too: townspeople, a dungeon's creatures, a game's ranges; as the frame will see them. */
        nlists = ent_lists(sc, lists, ENT_LISTS);
        for (li = 0; li < nlists; li++) {
        for (i = 0; i < lists[li].n; i++) {
            const Entity *e;
            Flat fl;
            float dx, dz;

            e = &lists[li].first[i];
            if (!e->live || (e->flags & ENT_HIDDEN) || !entity_flat(e, cam->x, cam->z, &fl)) {
                continue;
            }
            dx = fl.x - cam->x;
            dz = fl.z - cam->z;
            note_entity(e, (int)fl.slot, df_sqrt(dx * dx + dz * dz));
        }
        }
        before = 0;
        after = 0;
        texres_stats(0, 0, 0, 0, &before, 0);
        texcache_stream_service(focal, 0xffffffffu);
        texres_stats(0, 0, 0, 0, &after, 0);
        if (after == before) {
            break;
        }
    }
}

/*
 * Seconds of real time the flats animate by: a flame moves with the
 * clock stopped. Wrapped long before a float loses its fractions.
 */
float dr_anim_time;

/*
 * Every flat of a frame faces the camera the same way, so its up and right
 * axes in view space are worked out once (dr_flats_face, flat_view_axes),
 * not for each flat; a flat's corners are then its centre, turned to the
 * view once, plus and minus half its width and height (flat_view_corners).
 * Each flat used to work out a sine and a cosine for the lean (a hundred
 * cycles each on the Pentium) and turn four world corners.
 */
static FlatAxes g_flat_axes;

void dr_flats_face(const Camera *cam, const Basis *basis)
{
    flat_view_axes(cam, basis, &g_flat_axes);
}

/* The frame an animated flat shows now, 0 for a still one. */
static int flat_frame(const Flat *flat, const Image *img)
{
    if (img->frames < 2) {
        return 0;
    }
    /* Held by the game (an entity's swing played once): that frame, whatever the clock. */
    if (flat->held) {
        return (int)flat->frame % img->frames;
    }
    if (flat->rate == 0) {
        return 0;
    }
    return (df_ifloor(dr_anim_time * (float)flat->rate) + (int)flat->phase) % img->frames;
}

void draw_flat(const Camera *cam, const Basis *basis, const Level *level,
               const Flat *flat)
{
    const Image *img;
    int frame;
    float du;
    float dv;
    float hx;
    float hy;
    float cx, cy, cz;
    float at[4][3];
    float uw;
    float uh;
    float inv_w;
    float inv_h;
    float u0;
    float v0;
    Vtx corner[4];

    if (!flat || flat->slot == SLOT_NONE || flat->w < 1.0f || flat->h < 1.0f) {
        return;
    }
    img = dr_level_image(level, (int)flat->slot);
    if (!img || img->width < 1 || img->height < 1) {
        return;
    }
    hx = flat->w * 0.5f;
    hy = flat->h * 0.5f;
    /* Its centre in view space; right is the view's x and up world up (or leaned, flatlean), both rolled with the view (dr_flats_face). */
    camera_view(cam, basis, flat->x, flat->y, flat->z, &cx, &cy, &cz);
    flat_view_corners(&g_flat_axes, cx, cy, cz, hx, hy, at);
    /*
     * Half a card texel in from every edge. Bilinear filtering at the
     * very edge mixes in the next texel over, which for a sprite is the
     * opposite edge (the texture wraps) or the next tiled copy: a faint
     * line along the top or the side. At a texel centre it reads only
     * the sprite. The picture was rescaled to span_w by span_h, so half
     * a card texel is width / span_w / 2 source texels.
     */
    u0 = img->span_w > 1 ? 0.5f * (float)img->width / (float)img->span_w : 0.0f;
    v0 = img->span_h > 1 ? 0.5f * (float)img->height / (float)img->span_h : 0.0f;
    uw = (float)img->width - u0;
    uh = (float)img->height - v0;
    /* An animated flat's frame: its cell in the sheet, in the picture's texels. */
    frame = flat_frame(flat, img);
    du = 0.0f;
    dv = 0.0f;
    if (frame > 0) {
        du = (float)((frame % img->frame_cols) * img->frame_dx) * (float)img->width / (float)img->span_w;
        dv = (float)((frame / img->frame_cols) * img->frame_dy) * (float)img->height / (float)img->span_h;
        u0 += du;
        v0 += dv;
        uw += du;
        uh += dv;
    }
    dr_image_scale(img, (int)flat->slot, &inv_w, &inv_h);
    /* Mirrored: the left edge takes the right's texels, and the other way. */
    if (flat->flip) {
        float t;

        t = u0;
        u0 = uw;
        uw = t;
    }
    /* 0 top-left, 1 top-right, 2 bottom-right, 3 bottom-left. v = 0 is the top row. */
    {
        int k;

        for (k = 0; k < 4; k++) {
            corner[k].x = at[k][0];
            corner[k].y = at[k][1];
            corner[k].z = at[k][2];
        }
    }
    corner[0].u = u0;
    corner[0].v = v0;
    corner[1].u = uw;
    corner[1].v = v0;
    corner[2].u = uw;
    corner[2].v = uh;
    corner[3].u = u0;
    corner[3].v = uh;
    /* An unavailable sprite must not draw with the previous picture. */
    if (texcache_bind((int)flat->slot)) {
        dr_emit_poly(corner, 4, inv_w, inv_h, 255.0f, 255.0f, 255.0f);
    }
}

/*
 * The scene's entities: each one in view and within the visible far,
 * as the sprite of the view the camera has of it. g_vis_entities counts
 * those drawn. noted: their pictures are on the card by distance (a
 * streamed world, or a place loaded whole: texcache_resident), and each
 * drawn notes its own.
 */
static int g_vis_entities;
/*
 * 1 (default): sprites point sampled, crisp texels as Daggerfall drew
 * them; up close a 110-texel townsperson fills 300 pixels, and bilinear
 * filtering smeared each texel over three. 0: bilinear, as walls are.
 */
int dr_sprite_point = 1;

void draw_set_sprite_point(int on)
{
    dr_sprite_point = on ? 1 : 0;
}

int draw_sprite_point(void)
{
    return dr_sprite_point;
}

/* Farther than any entity's picture reaches from where it stands: the early reject's margin. */
#define ENTITY_REACH 1024.0f

/*
 * The see-through entities in view this frame (entity_translucent), held
 * from the entity pass and drawn after the water (draw_entities_blended),
 * far to near: each blends over everything behind it, the water's surface
 * and the others too. Past BLEND_MAX in one frame the rest are drawn whole.
 */
#define BLEND_MAX 16
typedef struct BlendEnt {
    Flat fl;
    float d2;
    df_u32 tint;
} BlendEnt;
static BlendEnt g_blend[BLEND_MAX];
static int g_nblend;

/* The live entities of list[0..n-1] the view sees, drawn. */
static void draw_entity_list(const Camera *cam, const Basis *basis, const Level *level, int noted,
                             const Entity *list, int n, df_u32 tint)
{
    int i;
    df_u32 current, wanted;
    current = tint;

    for (i = 0; list && i < n; i++) {
        const Entity *e;
        Flat fl;
        float dx, dz, d2, r;

        e = &list[i];
        if (!e->live || (e->flags & ENT_HIDDEN)) {
            continue;
        }
        /*
         * Past the far clip or behind the camera by more than any entity's
         * size: gone on its position alone, before entity_flat works out
         * which of its views the camera has (an arctangent, 150 cycles on
         * the Pentium) and fills a Flat. Most of a dungeon's creatures and
         * half a street's people end here. The exact tests follow.
         */
        dx = e->x - cam->x;
        dz = e->z - cam->z;
        if (dx * dx + dz * dz > (dr_limit + ENTITY_REACH) * (dr_limit + ENTITY_REACH)
            || (e->y - cam->y) * basis->sp + (dx * basis->fx + dz * basis->fz) * basis->cp < -ENTITY_REACH) {
            continue;
        }
        if (!entity_flat(e, cam->x, cam->z, &fl)) {
            continue;
        }
        dx = fl.x - cam->x;
        dz = fl.z - cam->z;
        d2 = dx * dx + dz * dz;
        r = (fl.w > fl.h ? fl.w : fl.h) * 0.5f;
        if (d2 > (dr_limit + r) * (dr_limit + r)
            || !scene_box_visible(fl.x, fl.y, fl.z, r, fl.h * 0.5f, r)) {
            continue;
        }
        if (noted) {
            note_entity(e, (int)fl.slot, df_sqrt(d2));
        }
        wanted = e->glow ? 0xffffffu : tint;
        g_vis_entities++;
        if (entity_translucent(e) && g_nblend < BLEND_MAX) {
            g_blend[g_nblend].fl = fl;
            g_blend[g_nblend].d2 = d2;
            g_blend[g_nblend].tint = wanted;
            g_nblend++;
            continue;
        }
        if (wanted != current) { glide_tint(wanted); current = wanted; }
        draw_flat(cam, basis, level, &fl);
    }
    if (current != tint) { glide_tint(tint); }
}

/*
 * Blob shadows (draw.h, docs/sprites.md): within SHADOW_REACH of the camera, the nearest DRAW_SHADOWS_MOST living entities that are seen,
 * not see-through and not glowing; each a square SHADOW_SPAN times its radius across (at least SHADOW_SIZE_LEAST), on the floor under its
 * feet (collide_floor_at within SHADOW_DROP_MOST below them), lifted SHADOW_LIFT off it. The floor is asked again every SHADOW_FLOOR_SECONDS
 * of real time or when the entity has moved SHADOW_FLOOR_MOVE, held in a cache of the entities shaded: at the feet and a disc's radius
 * either way along x and along z, the disc tilted to the plane the halves that are no cliff give (shadowplane.h: a ramp, a hillside; level
 * where neither half of an axis counts), none only where the feet have no floor. A shadow far above its floor is smaller and fainter, to
 * nothing at SHADOW_DROP_MOST (a bat, a ghost high up).
 */
#define SHADOW_REACH 1024.0f
#define SHADOW_SPAN 2.4f
#define SHADOW_SIZE_LEAST 16.0f
#define SHADOW_DROP_MOST 256.0f
#define SHADOW_FLOOR_ABOVE 16.0f
#define SHADOW_LIFT 0.75f
#define SHADOW_FLOOR_SECONDS 0.25f
#define SHADOW_FLOOR_MOVE 24.0f
typedef struct ShadowFloor {
    const Entity *e;
    float x, z, y, age;
    /* The floor's rise a unit along x and along z, the plane the disc is tilted to. */
    float gx, gz;
    /* The frame it was last asked for (g_shadow_frame; 0 never): a new entity takes the slot asked for longest ago. */
    df_u32 seen;
    int ok;
} ShadowFloor;
static ShadowFloor g_shadow_floor[DRAW_SHADOWS_MOST];
/* draw_entity_shadows' frames counted, from 1: at most DRAW_SHADOWS_MOST entities are asked for in one, so a slot not asked for in this one is always there to give. */
static df_u32 g_shadow_frame;
static df_u32 g_shadow_tex;
static int g_shadows_on = 1;
static int g_shadow_count;

void draw_set_shadows(int on) { g_shadows_on = on ? 1 : 0; }
int draw_shadows(void) { return g_shadows_on; }
int draw_shadow_count(void) { return g_shadow_count; }

void dr_shadow_forget(void)
{
    g_shadow_tex = 0;
    mem_zero(g_shadow_floor, sizeof(g_shadow_floor));
}

int draw_shadow_upload(void)
{
    static df_u16 pixels[DRAW_SHADOW_TEX * DRAW_SHADOW_TEX];

    g_shadow_tex = 0;
    mem_zero(g_shadow_floor, sizeof(g_shadow_floor));
    draw_shadow_picture(pixels);
    return glide_upload_565(pixels, DRAW_SHADOW_TEX, &g_shadow_tex);
}

/*
 * The floor under an entity, from the cache or asked anew: 1, its height at the feet and its rise a unit along x and z (shadow_rise), when
 * the feet have a floor within reach. A side sample with none (a wall, the next step up, a drop) only leaves its half out of the tilt.
 */
static int shadow_floor(const Level *level, const Entity *e, float r, float secs, float *y, float *gx, float *gz)
{
    ShadowFloor *slot = 0, *spare = 0;
    int i;

    for (i = 0; i < DRAW_SHADOWS_MOST; i++) {
        ShadowFloor *at = &g_shadow_floor[i];

        if (at->e == e) { slot = at; break; }
        /*
         * The slot to give: an empty one, else the one asked for longest ago (an entity gone from the view or from the nearest twelve). Never one asked for in this frame: taking
         * the slot with the most age did, while a slot gone stale kept the age it had when last asked, and the entity robbed asked for five floors again the next frame, and
         * robbed another (a bug found in Daggerfall's dungeons, the branch `dagger`'s docs/fixed-bugs.md).
         */
        if (!spare || (spare->e && (!at->e || at->seen < spare->seen))) { spare = at; }
    }
    if (slot) { slot->age += secs; }
    if (!slot || slot->age > SHADOW_FLOOR_SECONDS || df_absf(slot->x - e->x) > SHADOW_FLOOR_MOVE || df_absf(slot->z - e->z) > SHADOW_FLOOR_MOVE) {
        float top = e->y + SHADOW_FLOOR_ABOVE, bottom = e->y - SHADOW_DROP_MOST, west = 0.0f, east = 0.0f, south = 0.0f, north = 0.0f;
        int has_west, has_east, has_south, has_north;

        /*
         * A slot newly given starts part way through its quarter second, by its place in the cache: twelve entities seen in one frame then ask
         * again in twelve frames, not all in one (sixty gathers at once). A refresh starts from 0 as before.
         */
        if (!slot) {
            slot = spare;
            slot->age = (float)(slot - g_shadow_floor) * (SHADOW_FLOOR_SECONDS / (float)DRAW_SHADOWS_MOST);
        } else {
            slot->age = 0.0f;
        }
        slot->e = e; slot->x = e->x; slot->z = e->z;
        slot->gx = slot->gz = 0.0f;
        slot->ok = collide_floor_at(&level->scene, e->x, e->z, top, bottom, &slot->y);
        if (slot->ok) {
            /* The sides, each axis its own: a half with no floor or too steep is left out of the tilt, never the disc (shadowplane.h). */
            has_west = collide_floor_at(&level->scene, e->x - r, e->z, top, bottom, &west);
            has_east = collide_floor_at(&level->scene, e->x + r, e->z, top, bottom, &east);
            has_south = collide_floor_at(&level->scene, e->x, e->z - r, top, bottom, &south);
            has_north = collide_floor_at(&level->scene, e->x, e->z + r, top, bottom, &north);
            slot->gx = shadow_rise(slot->y, has_west, west, has_east, east, r);
            slot->gz = shadow_rise(slot->y, has_south, south, has_north, north, r);
        }
    }
    slot->seen = g_shadow_frame;
    *y = slot->y; *gx = slot->gx; *gz = slot->gz;
    return slot->ok;
}

/* An entity picked for a shadow, and its distance squared from the camera. */
typedef struct ShadowPick { const Entity *e; float d2; } ShadowPick;

void draw_entity_shadows(const Camera *cam, const Basis *basis, const Level *level, float secs)
{
    ShadowPick pick[DRAW_SHADOWS_MOST];
    EntList lists[ENT_LISTS];
    float far_now, fog_near, fog_far;
    int n, k, i, j, picked = 0;

    g_shadow_count = 0;
    if (!g_shadows_on || !g_shadow_tex) {
        return;
    }
    g_shadow_frame++;
    n = ent_lists(&level->scene, lists, ENT_LISTS);
    for (k = 0; k < n; k++) {
        for (i = 0; lists[k].first && i < lists[k].n; i++) {
            const Entity *e = &lists[k].first[i];
            float dx = e->x - cam->x, dz = e->z - cam->z, d2 = dx * dx + dz * dz;
            float rs = e->radius > SHADOW_SIZE_LEAST ? e->radius : SHADOW_SIZE_LEAST;

            if (!e->live || e->dead || e->glow || (e->flags & ENT_HIDDEN) || entity_translucent(e) || d2 > SHADOW_REACH * SHADOW_REACH) { continue; }
            /* Its feet and the drop under them in the view. */
            if (!scene_box_visible(e->x, e->y - SHADOW_DROP_MOST * 0.5f, e->z, rs, SHADOW_DROP_MOST * 0.5f, rs)) { continue; }
            /* The nearest DRAW_SHADOWS_MOST, kept sorted by insertion. */
            if (picked == DRAW_SHADOWS_MOST && d2 >= pick[DRAW_SHADOWS_MOST - 1].d2) { continue; }
            j = picked < DRAW_SHADOWS_MOST ? picked++ : DRAW_SHADOWS_MOST - 1;
            while (j > 0 && pick[j - 1].d2 > d2) { pick[j] = pick[j - 1]; j--; }
            pick[j].e = e; pick[j].d2 = d2;
        }
    }
    if (!picked) {
        return;
    }
    draw_view(&far_now, &fog_near, &fog_far);
    glide_bind(g_shadow_tex);
    glide_shadow(1);
    for (i = 0; i < picked; i++) {
        const Entity *e = pick[i].e;
        float r = (e->radius * SHADOW_SPAN * 0.5f > SHADOW_SIZE_LEAST * 0.5f ? e->radius * SHADOW_SPAN * 0.5f : SHADOW_SIZE_LEAST * 0.5f), y, high;
        float water, fog, gx, gz, cx, cy, depth;
        df_u32 color;
        Vtx v[4];

        if (!shadow_floor(level, e, r, secs, &y, &gx, &gz)) { continue; }
        /* None on a floor under water: the surface is drawn over it, and a disc in the murk would be the water's own colour darkened. */
        if (scene_water_at(&level->scene, e->x, e->z, &water, &color) && water > y) { continue; }
        /* Higher over its floor, smaller and fainter: none at SHADOW_DROP_MOST. */
        high = (e->y - y) / SHADOW_DROP_MOST;
        if (high < 0.0f) { high = 0.0f; }
        if (high >= 1.0f) { continue; }
        /* Into the fog, fainter: none where the fog is solid (the frame's fog, linear from its start in view depth, as the card's table runs). */
        camera_view(cam, basis, e->x, y, e->z, &cx, &cy, &depth);
        fog = fog_far > fog_near ? (depth - fog_near) / (fog_far - fog_near) : 0.0f;
        if (fog < 0.0f) { fog = 0.0f; }
        if (fog >= 1.0f) { continue; }
        glide_shadow_strength((1.0f - high) * (1.0f - fog));
        r *= 1.0f - high;
        y += SHADOW_LIFT;
        /* Each corner on the floor's plane: the height at the feet and the rise along x and z. */
        camera_view(cam, basis, e->x - r, y - (gx + gz) * r, e->z - r, &v[0].x, &v[0].y, &v[0].z); v[0].u = 0.0f; v[0].v = 0.0f;
        camera_view(cam, basis, e->x + r, y + (gx - gz) * r, e->z - r, &v[1].x, &v[1].y, &v[1].z); v[1].u = 1.0f; v[1].v = 0.0f;
        camera_view(cam, basis, e->x + r, y + (gx + gz) * r, e->z + r, &v[2].x, &v[2].y, &v[2].z); v[2].u = 1.0f; v[2].v = 1.0f;
        camera_view(cam, basis, e->x - r, y - (gx - gz) * r, e->z + r, &v[3].x, &v[3].y, &v[3].z); v[3].u = 0.0f; v[3].v = 1.0f;
        dr_emit_poly(v, 4, 1.0f, 1.0f, 255.0f, 255.0f, 255.0f);
        g_shadow_count++;
    }
    glide_shadow(0);
}

/* 1 when the place has any entities to walk: its own array, the pool or a game's range. */
int dr_any_entities(const Scene *sc)
{
    EntList lists[ENT_LISTS];

    return ent_lists(sc, lists, ENT_LISTS) > 0;
}

/* The place's own entities, the game's ranges, then those made while playing (docs/entities.md, The registry). */
void draw_entities(const Camera *cam, const Basis *basis, const Level *level, int noted, df_u32 tint)
{
    EntList lists[ENT_LISTS];
    int n;
    int i;

    g_vis_entities = 0;
    g_nblend = 0;
    n = ent_lists(&level->scene, lists, ENT_LISTS);
    for (i = 0; i < n; i++) {
        draw_entity_list(cam, basis, level, noted, lists[i].first, lists[i].n, tint);
    }
}

/*
 * The see-through entities held by draw_entities, far to near: sprites'
 * cutout state, the constant's alpha times the texel's (glide_opacity),
 * blended over the frame. The depth test and write are the sprites' own,
 * so the order is what makes two that overlap both show. One state change
 * for the run; a translucent sprite costs the card the fill of an opaque
 * one, its blend reading the frame as it writes.
 */
void draw_entities_blended(const Camera *cam, const Basis *basis, const Level *level)
{
    int i;
    int j;

    if (g_nblend == 0) {
        return;
    }
    /* At most BLEND_MAX: an insertion sort, farthest first. */
    for (i = 1; i < g_nblend; i++) {
        BlendEnt b;

        b = g_blend[i];
        for (j = i; j > 0 && g_blend[j - 1].d2 < b.d2; j--) {
            g_blend[j] = g_blend[j - 1];
        }
        g_blend[j] = b;
    }
    glide_sprite_alpha(1);
    if (dr_sprite_point) {
        glide_point_sample(1);
    }
    glide_opacity(ENTITY_TRANSLUCENT_ALPHA, 1);
    for (i = 0; i < g_nblend; i++) {
        glide_tint(g_blend[i].tint);
        draw_flat(cam, basis, level, &g_blend[i].fl);
    }
    glide_opacity(-1, 0);
    glide_sprite_alpha(0);
    if (dr_sprite_point) {
        glide_point_sample(0);
    }
    glide_tint(0xffffffu);
    g_nblend = 0;
}
