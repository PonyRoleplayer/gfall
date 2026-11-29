/*
 * Diagnostic views drawn over the scene (docs/console.md): `lightview`,
 * the lights and their reach, and `sndview`, the emitters and the voices
 * playing from a point.
 */

#include "engine/gfx/draw_internal.h"

/*
 * `lightview`: for the lights within light_view() units of the camera,
 * the LIGHT_VIEW_COUNT nearest, a square at each and a ring as wide as
 * its reach at its distance: yellow when its decals passed the cull
 * this frame, dim orange when not. Drawn over everything, walls
 * included, so a light behind one still shows.
 *
 * Every coordinate stays well inside the SST-1's +/-2048: a light is
 * drawn only when its centre is on the glass, and its ring only when
 * it is at most LIGHT_VIEW_RING pixels wide. The first version drew
 * every light up to the far clip, and a light beside the camera
 * projected thousands of pixels off the glass: a ring from there sent
 * the card lines it hung on, and the machine with it.
 */
#define LIGHT_VIEW_COUNT 64
#define LIGHT_VIEW_RING 480.0f

static void view_quad(float x, float y, float half, float r, float g, float b)
{
    DrawVert q[4];
    int k;

    for (k = 0; k < 4; k++) {
        q[k].oow = 1.0f;
        q[k].ooz = 1.0f;
        q[k].sow = 0.0f;
        q[k].tow = 0.0f;
        q[k].r = r;
        q[k].g = g;
        q[k].b = b;
    }
    q[0].x = x - half;
    q[0].y = y + half;
    q[1].x = x + half;
    q[1].y = y + half;
    q[2].x = x + half;
    q[2].y = y - half;
    q[3].x = x - half;
    q[3].y = y - half;
    glide_polygon(q, 4);
}

void draw_light_view(const Camera *cam, const Basis *basis)
{
    int pick[LIGHT_VIEW_COUNT];
    float dist2[LIGHT_VIEW_COUNT];
    float range2;
    int npick;
    int i;
    int j;

    if (light_view() < 1 || light_count() < 1) {
        return;
    }
    /* The nearest few within the range, kept in order by an insertion. */
    range2 = (float)light_view() * (float)light_view();
    npick = 0;
    for (i = 0; i < light_count(); i++) {
        const Light *li;
        float dx, dy, dz, d2;

        li = light_at(i);
        dx = li->x - cam->x;
        dy = li->y - cam->y;
        dz = li->z - cam->z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > range2 || (npick == LIGHT_VIEW_COUNT && d2 >= dist2[npick - 1])) {
            continue;
        }
        if (npick < LIGHT_VIEW_COUNT) {
            npick++;
        }
        for (j = npick - 1; j > 0 && dist2[j - 1] > d2; j--) {
            dist2[j] = dist2[j - 1];
            pick[j] = pick[j - 1];
        }
        dist2[j] = d2;
        pick[j] = i;
    }
    if (npick < 1) {
        return;
    }
    glide_overlay(1);
    for (j = 0; j < npick; j++) {
        const Light *li;
        float x, y, z, sx, sy, oow, ooz, rad;
        float cx, cy, cz, ex, ey, ez;
        float r, g, b;
        int seg;

        i = pick[j];
        li = light_at(i);
        camera_view(cam, basis, li->x, li->y, li->z, &x, &y, &z);
        if (z < DF_NEAR || !camera_project(x, y, z, &sx, &sy, &oow, &ooz)) {
            continue;
        }
        /* The centre on the glass, or nothing: see above. */
        if (sx < 0.0f || sx > (float)df_view_w() || sy < 0.0f || sy > (float)df_view_h()) {
            continue;
        }
        if (light_box(i, &cx, &cy, &cz, &ex, &ey, &ez)
            && scene_box_visible(cx, cy, cz, ex, ey, ez)) {
            r = 255.0f;
            g = 230.0f;
            b = 60.0f;
        } else {
            r = 150.0f;
            g = 80.0f;
            b = 30.0f;
        }
        view_quad(sx, sy, 3.0f, r, g, b);
        rad = light_reach(i) * dr_focal / z;
        if (rad < 4.0f || rad > LIGHT_VIEW_RING) {
            continue;
        }
        for (seg = 0; seg < 32; seg++) {
            DrawVert a;
            DrawVert e;
            float t0, t1;

            t0 = (float)seg * (DF_TAU / 32.0f);
            t1 = (float)(seg + 1) * (DF_TAU / 32.0f);
            a.x = sx + rad * df_cos(t0);
            a.y = sy + rad * df_sin(t0);
            e.x = sx + rad * df_cos(t1);
            e.y = sy + rad * df_sin(t1);
            a.oow = e.oow = 1.0f;
            a.ooz = e.ooz = 1.0f;
            a.sow = e.sow = 0.0f;
            a.tow = e.tow = 0.0f;
            a.r = e.r = r;
            a.g = e.g = g;
            a.b = e.b = b;
            glide_line(&a, &e);
        }
    }
    glide_overlay(0);
}

/*
 * `sndview`: for the emitters within ambience_view() units of the camera,
 * the SOUND_VIEW_COUNT nearest, a square, its word and a ring as wide as
 * its reach at its distance. A loop (a fire) is orange, a now-and-then
 * sound (an animal) green; bright while it plays, dim while silent.
 * Drawn over walls, and inside the SST-1's +/-2048 as lightview is: the
 * centre on the glass, the ring at most LIGHT_VIEW_RING pixels wide.
 * See docs/sound.md.
 */
#define SOUND_VIEW_COUNT 64

/* A ring round sx, sy where a sound stops being heard. Too small to read or too wide for the card, none. */
static void view_ring(float sx, float sy, float rad, float r, float g, float b)
{
    int seg;

    if (rad < 4.0f || rad > LIGHT_VIEW_RING) {
        return;
    }
    for (seg = 0; seg < 32; seg++) {
        DrawVert from;
        DrawVert to;
        float t0, t1;

        t0 = (float)seg * (DF_TAU / 32.0f);
        t1 = (float)(seg + 1) * (DF_TAU / 32.0f);
        from.x = sx + rad * df_cos(t0);
        from.y = sy + rad * df_sin(t0);
        to.x = sx + rad * df_cos(t1);
        to.y = sy + rad * df_sin(t1);
        from.oow = to.oow = 1.0f;
        from.ooz = to.ooz = 1.0f;
        from.sow = to.sow = 0.0f;
        from.tow = to.tow = 0.0f;
        from.r = to.r = r;
        from.g = to.g = g;
        from.b = to.b = b;
        glide_line(&from, &to);
    }
}

/* A point on the glass from the camera: 1, its pixel, and its depth; 0 when behind or off the picture. */
static int sound_view_spot(const Camera *cam, const Basis *basis, float wx, float wy, float wz,
                           float *sx, float *sy, float *depth)
{
    float x, y, oow, ooz;

    camera_view(cam, basis, wx, wy, wz, &x, &y, depth);
    if (*depth < DF_NEAR || !camera_project(x, y, *depth, sx, sy, &oow, &ooz)) {
        return 0;
    }
    return *sx >= 0.0f && *sx <= (float)df_view_w() && *sy >= 0.0f && *sy <= (float)df_view_h();
}

/*
 * `sndview`'s other half: every voice playing from a point, within the same
 * range, whoever started it, so a creature's one-shot shows as well as a
 * fire. A larger square than an emitter's, cyan when clear and magenta when
 * behind a wall, its ring, and what it is heard at. See docs/sound.md.
 */
void draw_sound_voices(const Camera *cam, const Basis *basis)
{
    SoundSpot spot;
    float range2;
    int i;

    if (ambience_view() < 1) {
        return;
    }
    range2 = (float)ambience_view() * (float)ambience_view();
    glide_overlay(1);
    for (i = 0; i < SOUND_VOICES; i++) {
        float dx, dy, dz, sx, sy, depth;
        float r, g, b;

        if (!sound_voice_at(i, &spot)) {
            continue;
        }
        dx = spot.x - cam->x;
        dy = spot.y - cam->y;
        dz = spot.z - cam->z;
        if (dx * dx + dy * dy + dz * dz > range2 || !sound_view_spot(cam, basis, spot.x, spot.y, spot.z, &sx, &sy, &depth)) {
            continue;
        }
        r = spot.muffled > 0.5f ? 230.0f : 90.0f;
        g = spot.muffled > 0.5f ? 80.0f : 220.0f;
        b = spot.muffled > 0.5f ? 230.0f : 255.0f;
        view_quad(sx, sy, 5.0f, r, g, b);
        view_ring(sx, sy, spot.reach * dr_focal / depth, r * 0.6f, g * 0.6f, b * 0.6f);
    }
    glide_overlay(0);
    /* The words after the squares: the text sets its own state. */
    for (i = 0; i < SOUND_VOICES; i++) {
        char word[16];
        float dx, dy, dz, sx, sy, depth;

        if (!sound_voice_at(i, &spot)) {
            continue;
        }
        dx = spot.x - cam->x;
        dy = spot.y - cam->y;
        dz = spot.z - cam->z;
        if (dx * dx + dy * dy + dz * dz > range2 || !sound_view_spot(cam, basis, spot.x, spot.y, spot.z, &sx, &sy, &depth)
            || sx > (float)(df_view_w() - 64)) {
            continue;
        }
        log_format(word, (int)sizeof(word), "%d%%%s", df_iround(spot.gain * 100.0f), spot.muffled > 0.5f ? " wall" : "");
        ui_string(df_iround(sx) + 8, df_iround(sy) - 4, word);
    }
}

void draw_sound_view(const Camera *cam, const Basis *basis, const Scene *scene)
{
    int pick[SOUND_VIEW_COUNT];
    float dist2[SOUND_VIEW_COUNT];
    const Emitter *em;
    float range2;
    int npick;
    int n;
    int i;
    int j;

    if (ambience_view() < 1 || !scene->emitters || scene->nemitters < 1) {
        return;
    }
    em = scene->emitters;
    n = scene->nemitters;
    range2 = (float)ambience_view() * (float)ambience_view();
    npick = 0;
    for (i = 0; i < n; i++) {
        float dx, dy, dz, d2;

        dx = em[i].x - cam->x;
        dy = em[i].y - cam->y;
        dz = em[i].z - cam->z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > range2 || (npick == SOUND_VIEW_COUNT && d2 >= dist2[npick - 1])) {
            continue;
        }
        if (npick < SOUND_VIEW_COUNT) {
            npick++;
        }
        for (j = npick - 1; j > 0 && dist2[j - 1] > d2; j--) {
            dist2[j] = dist2[j - 1];
            pick[j] = pick[j - 1];
        }
        dist2[j] = d2;
        pick[j] = i;
    }
    if (npick < 1) {
        return;
    }
    glide_overlay(1);
    for (j = 0; j < npick; j++) {
        const Emitter *e;
        float x, y, z, sx, sy, oow, ooz;
        float r, g, b;
        int on;

        i = pick[j];
        e = &em[i];
        camera_view(cam, basis, e->x, e->y, e->z, &x, &y, &z);
        if (z < DF_NEAR || !camera_project(x, y, z, &sx, &sy, &oow, &ooz)) {
            continue;
        }
        if (sx < 0.0f || sx > (float)df_view_w() || sy < 0.0f || sy > (float)df_view_h()) {
            continue;
        }
        on = ambience_emitter_playing(i);
        if (e->every <= 0.0f) {
            r = on ? 255.0f : 130.0f;
            g = on ? 150.0f : 70.0f;
            b = on ? 40.0f : 25.0f;
        } else {
            r = on ? 140.0f : 40.0f;
            g = on ? 255.0f : 120.0f;
            b = on ? 120.0f : 40.0f;
        }
        view_quad(sx, sy, 3.0f, r, g, b);
        view_ring(sx, sy, e->reach * dr_focal / z, r * 0.6f, g * 0.6f, b * 0.6f);
    }
    glide_overlay(0);
    /* The words after the squares: the text sets its own state. */
    for (j = 0; j < npick; j++) {
        const Emitter *e;
        float x, y, z, sx, sy, oow, ooz;

        e = &em[pick[j]];
        if (!e->label) {
            continue;
        }
        camera_view(cam, basis, e->x, e->y, e->z, &x, &y, &z);
        if (z < DF_NEAR || !camera_project(x, y, z, &sx, &sy, &oow, &ooz)) {
            continue;
        }
        if (sx < 0.0f || sx > (float)(df_view_w() - 48) || sy < 0.0f || sy > (float)df_view_h()) {
            continue;
        }
        ui_string(df_iround(sx) + 6, df_iround(sy) + ui_line_height() / 2, e->label);
    }
}
