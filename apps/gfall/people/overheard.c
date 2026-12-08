#include "game/dagger/tables/settings.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/people/chatter.h"
#include "game/dagger/play/people/talkevents.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/tables/names.h"
#include "game/dagger/places/people.h"
#include "game/dagger/places/wild.h"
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
#define READ_FAR GSF(READ_FAR)
#define TALK_WRAP_DIV GSI(TALK_WRAP_DIV)
#define TALK_PAGE_LINES 3
#define TALK_SIGHT_HZ GSF(TALK_SIGHT_HZ)
#define ALPHA_FULL 255
/* A wrapped row's characters at most. */
#define ROW_CHARS 96

/* The frame's camera, from the step to the draw. */
static Camera g_camera;
static int g_have_camera;
/* What the modifiers were last worked out for (docs/game-street-talk-events.md 4): the town, the day, the killings remembered, the switch; worked out again when any moves, never otherwise. */
static int g_mods_region = -2, g_mods_index = -2, g_mods_town = -1, g_mods_on = -1;
static df_u32 g_mods_day;
static unsigned g_mods_serial, g_mods_mood;
/* The watch's hunt (6.3): on last frame; its sight checks of the talkers, TALK_SIGHT_HZ a second a talk. */
static int g_hunting;
static float g_hunt_left[CHATTER_TALKS];
/*
 * The sight rays a frame may cast, every talk's together: a ray is a wall cast through the street's models, some 2 to 4 ms on the 233 (0.04 on the host), so the checks due in one frame
 * do not all land in it. A check that finds no ray left waits for the next frame. A hunt's check of a talk is two (its talkers), a reading check one.
 */
#define OVERHEARD_CASTS_MOST 2
#define HUNT_CASTS 2
static int g_casts;
/*
 * A page's rows as wrapped for the screen, kept while the page shows: wrapping measures each row a character at a time (ui_string_width), work for when the page changes, not for every
 * frame. Worked out again for another page or another width of the view. A page is TALK_PAGE_LINES rows (pages_of), one more held for a ragged break.
 */
#define PAGE_ROWS_MOST (TALK_PAGE_LINES + 1)
static struct {
    char text[CHATTER_LINE];
    int view_w, rows;
    char row[PAGE_ROWS_MOST][ROW_CHARS];
    int width[PAGE_ROWS_MOST];
} g_page[CHATTER_TALKS];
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

/* The region's words for the talk: its name (%reg), its ruler's title as a subject (%lt1, as "any news" says it), its bank of names. */
static void region_words(int region)
{
    static char title[FACTION_NAME];
    const Faction *province = faction_province_of(region);

    politics_ruler_subject(region, title, (int)sizeof(title));
    chatter_set_town(province ? province->name : "", title, name_bank_of_region(region));
}

void gfall_overheard_open(void)
{
    chatter_load();
    chatter_reset();
    chatter_set_names(talker_name);
    chatter_set_news(factions_news, quests_news);
    chatter_set_pages(pages_of);
    region_words(game_state()->region);
    mem_zero(g_sight, sizeof(g_sight));
    mem_zero(g_sight_left, sizeof(g_sight_left));
    mem_zero(g_page, sizeof(g_page));
    mem_zero(g_hunt_left, sizeof(g_hunt_left));
    g_mods_region = g_mods_index = -2; g_mods_town = -1;
    g_hunting = 0;
}

void gfall_overheard_killing(const struct Entity *victim)
{
    unsigned who;
    int female;
    char name[TALK_VICTIM_NAME];

    if (!people_who(people_index(victim), &who, &female)) { return; }
    talker_name(who, female, name, (int)sizeof(name));
    talkevents_killing(world_where()->where.region, world_where()->where.index, name);
}

/* The town's modifiers worked out again when the town, the day, the killings remembered or the switch changed (4); the region's words when the region did (the streamed world crosses
 * regions with the street open). */
static void mods_follow(void)
{
    const PlaceWhere *w = &world_where()->where;
    df_u32 day = game_state()->minutes / MINUTES_PER_DAY;
    ChatterMods mods;

    /* The towns' mood serial moves when an event begins, moves on or ends in the player's region (the console's too) and when the switch is set. */
    if (w->region == g_mods_region && w->index == g_mods_index && w->located == g_mods_town && day == g_mods_day && talkevents_serial() == g_mods_serial && events_on() == g_mods_on &&
        wild_mood_serial() == g_mods_mood) { return; }
    if (w->region != g_mods_region) { region_words(w->region); }
    g_mods_region = w->region; g_mods_index = w->index; g_mods_town = w->located; g_mods_day = day; g_mods_serial = talkevents_serial(); g_mods_on = events_on();
    g_mods_mood = wild_mood_serial();
    talkevents_mods(w->region, w->index, w->located, &mods);
    chatter_set_mods(&mods);
}

/* A talker sees the player (the hunt's rule, 6.3): one of the frame's rays. */
static int sees_player(int pool)
{
    float eye[3];

    g_casts--;
    eye[0] = g_camera.x; eye[1] = g_camera.y; eye[2] = g_camera.z;
    return gfall_street_sees(people_at(pool), eye);
}

/* A speaker's line could be drawn at all: within READ_FAR of the camera and in front of it. Only then is its sight worth a ray. */
static int readable(int pool)
{
    float at[3], dx, dz, d2;

    if (!people_talk_point(pool, at)) { return 0; }
    dx = at[0] - g_camera.x; dz = at[2] - g_camera.z;
    d2 = dx * dx + dz * dz;
    return d2 < READ_FAR * READ_FAR && dx * df_sin(g_camera.yaw) + dz * df_cos(g_camera.yaw) > 0.0f;
}

/* A talk ended from outside: no closing line; both walk on. */
static void break_talk(int slot, int pool)
{
    chatter_end(slot);
    people_talk_end(pool);
}

void gfall_overheard_used(unsigned who) { people_talk_end_who(who); }

static int pair_ok(int a, int b, void *user)
{
    unsigned wa, wb;
    int fa, fb;

    (void)user;
    /* While the watch hunts, no talk starts between two when either sees the player: the pair is not noted, and only a pair the frame's rays can look at is (6.3). */
    if (g_hunting) {
        if (g_casts < HUNT_CASTS) { return 0; }
        if (sees_player(a) || sees_player(b)) { return 0; }
    }
    return people_who(a, &wa, &fa) && people_who(b, &wb, &fb) && chatter_pair_ok(wa, wb);
}

void gfall_overheard_step(const Camera *camera, float seconds)
{
    ChatterTalker a, b;
    int slot, step, pa, pb;

    if (!camera || world_where()->where.kind != WHERE_WORLD) { g_have_camera = 0; return; }
    g_camera = *camera; g_have_camera = 1;
    g_casts = OVERHEARD_CASTS_MOST;
    mods_follow();
    {
        int hunt = guards_present() && law_wanted();

        /* The hunt begins: a talk with a guard in it ends at once, the guard joins the hunt (6.3). */
        if (hunt && !g_hunting) {
            for (slot = 0; slot < CHATTER_TALKS; slot++) {
                if (chatter_talk(slot, &a, &b, &step) && (people_is_guard(people_at(a.pool)) || people_is_guard(people_at(b.pool)))) { break_talk(slot, a.pool); }
            }
        }
        g_hunting = hunt;
    }
    chatter_frame(seconds);
    for (slot = 0; slot < CHATTER_TALKS; slot++) {
        if (!chatter_talk(slot, &a, &b, &step)) { continue; }
        if (step == TALK_STEP_DONE) { people_talk_end(a.pool); chatter_finish(slot); continue; }
        /* Broken off by the street (4.4): no closing line. */
        if (people_talking(a.pool) != b.pool) { chatter_end(slot); continue; }
        /* While the watch hunts, a talker who comes to see the player stops talking (6.3), looked at TALK_SIGHT_HZ times a second, when the frame has the rays. */
        if (g_hunting) {
            g_hunt_left[slot] -= seconds;
            if (g_hunt_left[slot] <= 0.0f && g_casts >= HUNT_CASTS) {
                g_hunt_left[slot] = 1.0f / TALK_SIGHT_HZ;
                if (sees_player(a.pool) || sees_player(b.pool)) { break_talk(slot, a.pool); continue; }
            }
        }
    }
    if (chatter_tick(seconds) && people_pair(camera, pair_ok, 0, &pa, &pb)) {
        a.pool = pa; b.pool = pb;
        if (people_who(pa, &a.who, &a.female) && people_who(pb, &b.who, &b.female) && people_talk_start(pa, pb) && chatter_begin(&a, &b) < 0) { people_talk_end(pa); }
    }
    /* The speakers seen: a ray each, TALK_SIGHT_HZ times a second a talk, only for a line that could be drawn (near and in front), when the frame has a ray left. */
    for (slot = 0; slot < CHATTER_TALKS; slot++) {
        char line[CHATTER_LINE];
        int speaker;
        float eye[3];

        if (!chatter_line(slot, &speaker, line, (int)sizeof(line))) { continue; }
        g_sight_left[slot] -= seconds;
        if (g_sight_left[slot] > 0.0f && g_sight_pool[slot] == speaker) { continue; }
        if (!readable(speaker)) { g_sight[slot] = 0; g_sight_pool[slot] = speaker; g_sight_left[slot] = 1.0f / TALK_SIGHT_HZ; continue; }
        if (g_casts < 1) { continue; }
        g_casts--;
        g_sight_left[slot] = 1.0f / TALK_SIGHT_HZ;
        g_sight_pool[slot] = speaker;
        eye[0] = camera->x; eye[1] = camera->y; eye[2] = camera->z;
        g_sight[slot] = gfall_street_sees(people_at(speaker), eye);
    }
}

static void page_rows(int slot, const char *line)
{
    const char *s;
    int n, k, wrap = df_view_w() / TALK_WRAP_DIV;

    if (g_page[slot].view_w == df_view_w() && df_eq(g_page[slot].text, line)) { return; }
    df_copy(g_page[slot].text, line, CHATTER_LINE);
    g_page[slot].view_w = df_view_w();
    g_page[slot].rows = 0;
    for (s = line; *s && g_page[slot].rows < PAGE_ROWS_MOST; s += n) {
        char *row = g_page[slot].row[g_page[slot].rows];

        n = row_of(s, wrap);
        for (k = 0; k < n && k < ROW_CHARS - 1; k++) { row[k] = s[k]; }
        while (k > 0 && row[k - 1] == ' ') { k--; }
        row[k] = 0;
        g_page[slot].width[g_page[slot].rows++] = ui_string_width(row);
    }
}

void gfall_overheard_draw(void)
{
    const Camera *camera = &g_camera;
    Basis basis;
    int slot;

    /*
     * Only over the world (7.2); the caller keeps it from under a menu, the map, a talk window, the console, the pause and a death. GFALL's bar is always up, so "with the HUD on" is
     * every world frame: not the engine's hud_shown, the position and fps corners GFALL turns off at its start (main.c's hud_set(0)), which hid every line.
     */
    if (!g_have_camera || world_where()->where.kind != WHERE_WORLD) { return; }
    camera_basis(camera, &basis);
    for (slot = 0; slot < CHATTER_TALKS; slot++) {
        char line[CHATTER_LINE];
        float at[3], vx, vy, vz, sx, sy, oow, ooz, dx, dy, dz, d;
        int speaker, r, alpha, top, lh = ui_line_height();

        if (!chatter_line(slot, &speaker, line, (int)sizeof(line)) || !g_sight[slot] || g_sight_pool[slot] != speaker || !people_talk_point(speaker, at)) { continue; }
        dx = at[0] - camera->x; dy = at[1] - camera->y; dz = at[2] - camera->z;
        d = df_sqrt(dx * dx + dy * dy + dz * dz);
        if (d >= READ_FAR) { continue; }
        alpha = d <= READ_FULL ? ALPHA_FULL : df_iround((float)ALPHA_FULL * (READ_FAR - d) / (READ_FAR - READ_FULL));
        camera_view(camera, &basis, at[0], at[1], at[2], &vx, &vy, &vz);
        if (!camera_project(vx, vy, vz, &sx, &sy, &oow, &ooz) || sx < 0.0f || sy < 0.0f || sx >= (float)df_view_w() || sy >= (float)df_view_h()) { continue; }
        /* The rows of the page, centred on the point: ui_string's top counts up from the bottom of the view. */
        page_rows(slot, line);
        top = df_iround(sy) + g_page[slot].rows * lh / 2;
        for (r = 0; r < g_page[slot].rows; r++, top -= lh) {
            ui_string_shadow(df_iround(sx) - g_page[slot].width[r] / 2, top, g_page[slot].row[r], alpha, FEED_INK, FEED_SHADOW);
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
