#include "game/dagger/play/state.h"
#include "game/dagger/play/people/chatter.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/tables/names.h"
#include "engine/ui/hud.h"
#include "game/dagger/places/people.h"
#include "../seam.h"
#include "../screen/screen.h"

#include "engine/core/df.h"
#include "engine/core/mem.h"
#include "engine/gfx/camera.h"
#include "engine/ui/font.h"
#include "engine/ui/cmd.h"
#include "engine/core/log.h"

#include "people.h"

/*
 * Talk in the street, the app's side (docs/game-street-talk.md 7, 10): each world frame the talks are stepped (chatter.c) and, every TALK_TICK, a pair looked for among the walkers
 * (people_pair) and stood to talk (people_talk_start); a talk whose two are no longer talking (scared, struck, recycled, the camera gone: people.c ends it) is ended, a talk done lets
 * its two walk on. After the 3D frame each line is drawn at its speaker's sprite centre, wrapped to a quarter of the view, shadowed in the feed's colours, faded from READ_FULL to
 * READ_FAR, only while the speaker is on screen and seen (a sight ray TALK_SIGHT_HZ times a second a talk, its answer kept between).
 */

/* Reading (7.1, 7.2): the user's 10 m full and 16 m gone; a line wrapped to the view's width over TALK_WRAP_DIV, TALK_PAGE_LINES rows a page (proposals); the sight rays' rate. */
#define READ_FULL 384.0f
#define READ_FAR 640.0f
#define TALK_WRAP_DIV 4
#define TALK_PAGE_LINES 3
#define TALK_SIGHT_HZ 4.0f
#define ALPHA_FULL 255
/* A wrapped row's characters at most. */
#define ROW_CHARS 96

/* The frame's camera, from the step to the draw. */
static Camera g_camera;
static int g_have_camera;
static float g_sight_left[CHATTER_TALKS];
static int g_sight[CHATTER_TALKS];
static int g_sight_pool[CHATTER_TALKS];

static void talker_name(unsigned who, int female, char *out, int cap)
{
    NpcName npc;

    mem_zero(&npc, sizeof(npc));
    npc.type = NPC_TYPE_PERSON;
    npc.region = game_state()->region;
    npc.id = who;
    npc.female = female;
    npc_name(&npc, out, cap);
}

static int factions_news(df_u32 *draw, char *out, int cap) { return politics_street_news(draw, out, cap); }
static int quests_news(df_u32 *draw, char *out, int cap) { return quest_news_drawn(draw, out, cap); }

/* The next row of text from s at most width pixels wide, broken at a space: its characters (the space after it counted). */
static int row_of(const char *s, int width)
{
    char row[ROW_CHARS];
    int n = 0, cut = 0;

    while (s[n] && n < ROW_CHARS - 1) {
        row[n] = s[n];
        row[n + 1] = 0;
        if (ui_string_width(row) > width && cut > 0) { return cut; }
        if (s[n] == ' ') { cut = n + 1; }
        n++;
    }
    return n;
}

/* A line's pages for chatter.c: TALK_PAGE_LINES rows each, wrapped at a quarter of the view (7.1). */
static int pages_of(const char *text, int *chars, int most)
{
    int pages = 0, width = df_view_w() / TALK_WRAP_DIV;

    while (*text && pages < most) {
        int rows, n = 0;

        for (rows = 0; rows < TALK_PAGE_LINES && text[n]; rows++) { n += row_of(text + n, width); }
        chars[pages++] = n;
        text += n;
    }
    return pages;
}

void gfall_overheard_open(void)
{
    const Faction *province = faction_province_of(game_state()->region);
    static char title[FACTION_NAME];
    int region = game_state()->region;

    chatter_load();
    chatter_reset();
    chatter_set_names(talker_name);
    chatter_set_news(factions_news, quests_news);
    chatter_set_pages(pages_of);
    /* The gossip's %lt1 as "any news" says it. */
    politics_ruler_subject(region, title, (int)sizeof(title));
    chatter_set_town(province ? province->name : "", title, name_bank_of_region(region));
    mem_zero(g_sight, sizeof(g_sight));
    mem_zero(g_sight_left, sizeof(g_sight_left));
}

void gfall_overheard_used(unsigned who) { people_talk_end_who(who); }

static int pair_ok(int a, int b, void *user)
{
    unsigned wa, wb;
    int fa, fb;

    (void)user;
    return people_who(a, &wa, &fa) && people_who(b, &wb, &fb) && chatter_pair_ok(wa, wb);
}

void gfall_overheard_step(const Camera *camera, float seconds)
{
    ChatterTalker a, b;
    int slot, step, pa, pb;

    if (!camera || world_where()->where.kind != WHERE_WORLD) { g_have_camera = 0; return; }
    g_camera = *camera; g_have_camera = 1;
    chatter_frame(seconds);
    for (slot = 0; slot < CHATTER_TALKS; slot++) {
        if (!chatter_talk(slot, &a, &b, &step)) { continue; }
        if (step == TALK_STEP_DONE) { people_talk_end(a.pool); chatter_finish(slot); continue; }
        /* Broken off by the street (4.4): no closing line. */
        if (people_talking(a.pool) != b.pool) { chatter_end(slot); continue; }
    }
    if (chatter_tick(seconds) && people_pair(camera, pair_ok, 0, &pa, &pb)) {
        a.pool = pa; b.pool = pb;
        if (people_who(pa, &a.who, &a.female) && people_who(pb, &b.who, &b.female) && people_talk_start(pa, pb) && chatter_begin(&a, &b) < 0) { people_talk_end(pa); }
    }
    /* The speakers seen: a ray each, TALK_SIGHT_HZ times a second a talk. */
    for (slot = 0; slot < CHATTER_TALKS; slot++) {
        char line[CHATTER_LINE];
        int speaker;
        float eye[3];

        if (!chatter_line(slot, &speaker, line, (int)sizeof(line))) { continue; }
        g_sight_left[slot] -= seconds;
        if (g_sight_left[slot] > 0.0f && g_sight_pool[slot] == speaker) { continue; }
        g_sight_left[slot] = 1.0f / TALK_SIGHT_HZ;
        g_sight_pool[slot] = speaker;
        eye[0] = camera->x; eye[1] = camera->y; eye[2] = camera->z;
        g_sight[slot] = gfall_street_sees(people_at(speaker), eye);
    }
}

void gfall_overheard_draw(void)
{
    const Camera *camera = &g_camera;
    Basis basis;
    int slot;

    /* Only over the world with the HUD on (7.2); the caller keeps it from under a menu, the map, a talk window and the console. */
    if (!g_have_camera || !hud_shown() || world_where()->where.kind != WHERE_WORLD) { return; }
    camera_basis(camera, &basis);
    for (slot = 0; slot < CHATTER_TALKS; slot++) {
        char line[CHATTER_LINE], row[ROW_CHARS];
        float at[3], vx, vy, vz, sx, sy, oow, ooz, dx, dy, dz, d;
        int speaker, rows, n, k, alpha, top, width = df_view_w() / TALK_WRAP_DIV, lh = ui_line_height();
        const char *s;

        if (!chatter_line(slot, &speaker, line, (int)sizeof(line)) || !g_sight[slot] || g_sight_pool[slot] != speaker || !people_talk_point(speaker, at)) { continue; }
        dx = at[0] - camera->x; dy = at[1] - camera->y; dz = at[2] - camera->z;
        d = df_sqrt(dx * dx + dy * dy + dz * dz);
        if (d >= READ_FAR) { continue; }
        alpha = d <= READ_FULL ? ALPHA_FULL : df_iround((float)ALPHA_FULL * (READ_FAR - d) / (READ_FAR - READ_FULL));
        camera_view(camera, &basis, at[0], at[1], at[2], &vx, &vy, &vz);
        if (!camera_project(vx, vy, vz, &sx, &sy, &oow, &ooz) || sx < 0.0f || sy < 0.0f || sx >= (float)df_view_w() || sy >= (float)df_view_h()) { continue; }
        /* The rows of the page, centred on the point: ui_string's top counts up from the bottom of the view. */
        for (rows = 0, s = line; *s; rows++) { s += row_of(s, width); }
        top = df_iround(sy) + rows * lh / 2;
        for (s = line; *s; top -= lh) {
            n = row_of(s, width);
            for (k = 0; k < n && k < ROW_CHARS - 1; k++) { row[k] = s[k]; }
            while (k > 0 && row[k - 1] == ' ') { k--; }
            row[k] = 0;
            ui_string_shadow(df_iround(sx) - ui_string_width(row) / 2, top, row, alpha, FEED_INK, FEED_SHADOW);
            s += n;
        }
    }
}

/* ---- The console (docs/game-street-talk.md 13.3) ---- */

/* The walker nearest the camera who may talk, but for not (-1 for none). */
static int nearest_walker(int not)
{
    int i, best = -1;
    float best_d = 0.0f;

    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);
        float dx, dz, d;

        if (i == not || !e || !(people_is_citizen(e) || people_is_guard(e)) || people_is_rider(e) || people_hostile(e) || people_fleeing(e) || people_talking(i) >= 0) { continue; }
        dx = e->x - g_camera.x; dz = e->z - g_camera.z;
        d = dx * dx + dz * dz;
        if (best < 0 || d < best_d) { best = i; best_d = d; }
    }
    return best;
}

/* talk: the two walkers nearest the view talk at once. talk most [n]: street_talks for the session, or what it is. */
static void talk_command(int argc, char **argv)
{
    ChatterTalker a, b;
    int n, pa, pb;

    if (argc >= 2 && df_eq(argv[1], "most")) {
        if (argc == 3 && cmd_parse_int(argv[2], &n)) { chatter_set_most(n); }
        log_print(LOG_PRINT, "Street talks at once: %d (0 off, at most %d).", chatter_most(), TALKS_MOST_CAP);
        return;
    }
    if (!g_have_camera) { log_text(LOG_PRINT, "talk: only in a town's streets."); return; }
    pa = nearest_walker(-1);
    pb = pa >= 0 ? nearest_walker(pa) : -1;
    if (pa < 0 || pb < 0 || !people_who(pa, &a.who, &a.female) || !people_who(pb, &b.who, &b.female)) { log_text(LOG_PRINT, "talk: no two walkers to talk."); return; }
    a.pool = pa; b.pool = pb;
    if (!people_talk_start(pa, pb)) { log_text(LOG_PRINT, "talk: those two cannot talk now."); return; }
    if (chatter_begin(&a, &b) < 0) { people_talk_end(pa); log_text(LOG_PRINT, "talk: no room for another talk (talk most)."); return; }
    log_text(LOG_PRINT, "Two walkers talk.");
}

void gfall_overheard_install(void)
{
    cmd_add("talk", talk_command, "[most [n]]", "Two walkers nearest the view talk now; talk most [n] sets or says the street talks at once.");
}
