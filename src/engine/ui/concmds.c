/*
 * The console's engine commands (docs/console.md): the table, registered
 * the first time console_pump runs (con_commands), and the commands that
 * read or change the view, the clock and calendar, the weather, the
 * frame profile, memory and the card. Those that look into the world are
 * conworld.c's; the panel and its keys are console.c's.
 */

#include "engine/ui/console_internal.h"

/* --- engine commands --------------------------------------------------- */

int con_deg_of(float rad)
{
    return df_iround(rad * (360.0f / DF_TAU));
}

static int get_fov(void) { return df_iround(camera_fov()); }
static void set_fov(int v) { camera_set_fov((float)v); }
static int get_far(void) { return df_iround(gfx_far()); }
static void set_far(int v) { gfx_set_far((float)v); }

static void c_quit(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    log_text(LOG_PRINT, "quit");
    win_quit();
}

static void c_version(int argc, char **argv)
{
    int v;

    if (argc > 1) {
        if (!cmd_parse_switch(argv[1], &v)) {
            log_text(LOG_PRINT, "usage: version [on|off]");
            return;
        }
        build_set_draw(v);
    }
    log_print(LOG_PRINT, "%s, drawn %s", build_text(), build_draw() ? "on" : "off");
}

static void print_view(void);

static void c_stats(int argc, char **argv)
{
    int models;
    int sprites;
    int kept;
    int dropped;
    int occ_faces;
    int occ_hidden;
    int frames;
    float avg;
    float worst;

    (void)argc;
    (void)argv;
    frames = draw_frame_time(&avg, &worst);
    if (frames > 0) {
        log_print(LOG_PRINT, "frame %.1f ms mean, %.1f ms worst, %d frames, vsync %s",
                  (double)avg, (double)worst, frames, glide_vsync() ? "on" : "off");
    } else {
        log_text(LOG_PRINT, "frame: no whole second of frames yet");
    }
    draw_stats(&models, &sprites, &kept, &dropped);
    log_print(LOG_PRINT, "drawn %d models, %d sprites, %d faces; %d faces turned away",
              models, sprites, kept, dropped);
    scene_occ_stats(&occ_faces, &occ_hidden);
    log_print(LOG_PRINT, "cull %s, occlude %s: %d occluders hid %d boxes",
              scene_cull() ? "on" : "off", scene_occlude() ? "on" : "off",
              occ_faces, occ_hidden);
    if (light_count() > 0) {
        int lit;
        int decals;

        draw_light_stats(&lit, &decals);
        log_print(LOG_PRINT, "lights %s: %d of %d lit something on screen, %d decals drawn",
                  light_on() ? "on" : "off", lit, light_count(), decals);
    }
    if (light_outdoor()) {
        int h;
        int m;

        clock_hm(&h, &m);
        log_print(LOG_PRINT, "outdoors %d%d:%d%d, timescale %d, sky %s, daylight %s, lamps %d of 255",
                  h / 10, h % 10, m / 10, m % 10, clock_scale(), sky_on() ? "on" : "off",
                  daylight_on() ? "on" : "off", light_lamps());
        print_view();
    }
    log_print(LOG_PRINT, "fov %d, far %d, fog %s, faces %s, covers %s",
              get_fov(), get_far(), gfx_fog() ? "on" : "off",
              draw_faces() ? "on" : "off", scene_cover_draw() ? "on" : "off");
    {
        int asked;
        int made;

        draw_corner_stats(&asked, &made);
        log_print(LOG_PRINT, "corners %d drawn, %d worked out (vertcache %s)",
                  asked, made, draw_vert_cache() ? "on" : "off");
    }
}

/* "14", "14:30" or "7:05": minutes since midnight, or -1. */
static int parse_hm(const char *s)
{
    int h;
    int m;
    int digits;

    h = 0;
    digits = 0;
    while (*s >= '0' && *s <= '9' && digits < 2) {
        h = h * 10 + (*s++ - '0');
        digits++;
    }
    if (digits == 0 || h > 23) {
        return -1;
    }
    m = 0;
    if (*s == ':') {
        s++;
        digits = 0;
        while (*s >= '0' && *s <= '9' && digits < 2) {
            m = m * 10 + (*s++ - '0');
            digits++;
        }
        if (digits != 2 || m > 59) {
            return -1;
        }
    }
    return *s ? -1 : h * 60 + m;
}

static void c_time(int argc, char **argv)
{
    int h;
    int m;

    if (argc > 2) {
        log_text(LOG_PRINT, "usage: time [hh:mm]");
        return;
    }
    if (argc == 2) {
        m = parse_hm(argv[1]);
        if (m < 0) {
            log_text(LOG_PRINT, "usage: time [hh:mm], 00:00 to 23:59");
            return;
        }
        clock_set_minute((float)m);
    }
    clock_hm(&h, &m);
    log_print(LOG_PRINT, "time %d%d:%d%d, %d game seconds a second",
              h / 10, h % 10, m / 10, m % 10, clock_scale());
}

/* Where the frame's time goes: each stage's mean and worst frame, in milliseconds. */
/* One stage's line of the table: "  models 6.2, 9.8". */
static void prof_stage_line(int i, char *line, int cap)
{
    int mean;
    int worst;

    mean = df_iround(prof_ms(i) * 10.0f);
    worst = df_iround(prof_peak_ms(i) * 10.0f);
    log_format(line, cap, "  %s %d.%d, %d.%d", prof_name(i), mean / 10, mean % 10, worst / 10, worst % 10);
}

/* Two digits of n at dst[*at], zero filled. */
static void two_digits(char *dst, int *at, int n)
{
    dst[(*at)++] = (char)('0' + (n / 10) % 10);
    dst[(*at)++] = (char)('0' + n % 10);
}

/*
 * prof_YYYY-MM-DDTHHMMSS_label.log beside the program: one file a call
 * (the stamp as screenshots have it, no colons for Windows 98), the
 * label's words joined by underscores and cut to what a file name
 * allows, then what was measured and where, and the table. For a
 * machine with no network: walk, stop, `prof log hold corridor`, and
 * carry the files back.
 */
static void prof_file_name(char *name, int cap, const char *label)
{
    FsTime t;
    int n;
    int i;

    fs_local_time(&t);
    n = 0;
    name[n++] = 'p'; name[n++] = 'r'; name[n++] = 'o'; name[n++] = 'f'; name[n++] = '_';
    two_digits(name, &n, t.year / 100); two_digits(name, &n, t.year % 100);
    name[n++] = '-'; two_digits(name, &n, t.month);
    name[n++] = '-'; two_digits(name, &n, t.day);
    name[n++] = 'T';
    two_digits(name, &n, t.hour); two_digits(name, &n, t.minute); two_digits(name, &n, t.second);
    if (label[0]) {
        name[n++] = '_';
        for (i = 0; label[i] && n < cap - 5 && i < 40; i++) {
            char c;

            c = label[i];
            name[n++] = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' ? c : '_';
        }
    }
    name[n++] = '.'; name[n++] = 'l'; name[n++] = 'o'; name[n++] = 'g';
    name[n] = 0;
}

static void prof_append(const char *label)
{
    char path[260];
    char name[96];
    char line[160];
    HANDLE f;
    DWORD wrote;
    int k;

    prof_file_name(name, (int)sizeof(name), label);
    if (!fs_beside(path, (int)sizeof(path), name)) {
        log_text(LOG_ERROR, "prof: no path beside the program");
        return;
    }
    f = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE) {
        log_print(LOG_ERROR, "prof: cannot write %s", path);
        return;
    }
    for (k = 0; k < PROF_STAGES + 4; k++) {
        int n;

        if (k == 0) {
            log_format(line, (int)sizeof(line), "== %s (%s)", label[0] ? label : "prof", build_text());
        } else if (k == 1) {
            log_format(line, (int)sizeof(line),
                       "%dx%d, vsync %s, fps %d, limit %d, texdetail %d, spritedetail %d, %d MHz, %d frames",
                       df_view_w(), df_view_h(), glide_vsync() ? "on" : "off", pace_fps(), pace_limit(),
                       gfx_tex_detail(), gfx_sprite_detail(), prof_mhz(), prof_frames());
        } else if (k == 2) {
            if (con_cam) {
                log_format(line, (int)sizeof(line), "at %d %d %d, yaw %d; ms mean, worst",
                           df_iround(con_cam->x), df_iround(con_cam->y), df_iround(con_cam->z),
                           df_iround(con_cam->yaw * (360.0f / DF_TAU)));
            } else {
                log_format(line, (int)sizeof(line), "ms mean, worst");
            }
        } else if (k < PROF_STAGES + 3) {
            prof_stage_line(k - 3, line, (int)sizeof(line));
        } else {
            line[0] = 0;
        }
        for (n = 0; line[n]; n++) {
        }
        WriteFile(f, line, (DWORD)n, &wrote, 0);
        WriteFile(f, "\r\n", 2, &wrote, 0);
    }
    CloseHandle(f);
    log_print(LOG_PRINT, "prof: written to %s", path);
}

/* prof: the table in the console; prof log [label]: and written to its own prof_<time>_<label>.log. */
static void c_prof(int argc, char **argv)
{
    char label[96];
    char line[160];
    int i;

    if (argc >= 2 && !df_eq(argv[1], "log")) {
        log_text(LOG_PRINT, "usage: prof [log [label]]");
        return;
    }
    if (prof_mhz() == 0 || prof_frames() == 0) {
        log_text(LOG_PRINT, "prof: not measured yet; close the console and let a few frames draw");
        return;
    }
    log_print(LOG_PRINT, "prof: %d MHz, %d frames; ms mean, worst", prof_mhz(), prof_frames());
    for (i = 0; i < PROF_STAGES; i++) {
        prof_stage_line(i, line, (int)sizeof(line));
        log_text(LOG_PRINT, line);
    }
    if (argc >= 2) {
        int n;

        /* The words after "log", one space between. */
        n = 0;
        label[0] = 0;
        for (i = 2; i < argc; i++) {
            n += log_format(label + n, (int)sizeof(label) - n, i > 2 ? " %s" : "%s", argv[i]);
        }
        prof_append(label);
    }
}

/* "1st", "2nd", "23rd", for the day of a month counted from 1. */
static const char *ordinal(int n)
{
    if (n % 100 >= 11 && n % 100 <= 13) {
        return "th";
    }
    return n % 10 == 1 ? "st" : (n % 10 == 2 ? "nd" : (n % 10 == 3 ? "rd" : "th"));
}

static void print_date(void)
{
    int y;
    int m;
    int d;

    clock_date(&y, &m, &d);
    log_print(LOG_PRINT, "date %s, %d%s of %s, %s %d, %s", clock_weekday_name(clock_weekday()),
              d + 1, ordinal(d + 1), clock_month_name(m), clock_era(), y,
              clock_season_name(clock_season()));
}

/* The calendar: date, or date day month [year], from 1; a new season shows at the next load. */
static void c_date(int argc, char **argv)
{
    int y;
    int m;
    int d;

    clock_date(&y, &m, &d);
    if (argc == 3 || argc == 4) {
        if (!cmd_parse_int(argv[1], &d) || !cmd_parse_int(argv[2], &m)
            || (argc == 4 && !cmd_parse_int(argv[3], &y))
            || m < 1 || m > clock_months() || d < 1 || d > clock_month_days(m - 1)
            || y < 0 || y > 9999) {
            log_print(LOG_PRINT, "usage: date [day month 1..%d [year]], a day within its month",
                      clock_months());
            return;
        }
        clock_set_date(y, m - 1, d - 1);
    } else if (argc != 1) {
        log_print(LOG_PRINT, "usage: date [day month 1..%d [year]], a day within its month",
                  clock_months());
        return;
    }
    print_date();
}

/* season [fall|spring|summer|winter]: the first day of that season, this year. */
static void c_season(int argc, char **argv)
{
    int i;

    if (argc == 2) {
        for (i = 0; i < 4 && !df_eq(argv[1], clock_season_name(i)); i++) {
        }
        if (i == 4) {
            log_text(LOG_PRINT, "usage: season [fall|spring|summer|winter]");
            return;
        }
        clock_set_season(i);
    } else if (argc != 1) {
        log_text(LOG_PRINT, "usage: season [fall|spring|summer|winter]");
        return;
    }
    print_date();
}

/* The far clip and fog the last frame drew, and who set them. */
static void print_view(void)
{
    float far_now;
    float fog_near;
    float fog_far;

    draw_view(&far_now, &fog_near, &fog_far);
    log_print(LOG_PRINT, "view: far %d, fog %d to %d, %s",
              df_iround(far_now), df_iround(fog_near), df_iround(fog_far),
              weather_sim() ? "the weather's (weathersim on, far is the ceiling)" : "the far setting's");
}

static void c_weather(int argc, char **argv)
{
    Weather w;
    int kind;
    int v;

    if (argc > 2) {
        log_text(LOG_PRINT, "usage: weather [sunny|cloudy|overcast|fog|rain|thunder|snow|auto|on|off]");
        return;
    }
    if (argc == 2) {
        kind = weather_by_name(argv[1]);
        if (kind < WEATHER_KINDS) {
            weather_force(kind);
        } else if (argv[1][0] == 'a') {
            weather_force(-1);
        } else if (cmd_parse_switch(argv[1], &v)) {
            weather_set_on(v);
        } else {
            log_text(LOG_PRINT, "usage: weather [sunny|cloudy|overcast|fog|rain|thunder|snow|auto|on|off]");
            return;
        }
    }
    weather_state(&w);
    log_print(LOG_PRINT, "weather %s%s, %d%% of the way from %s; %s",
              weather_name(w.kind), weather_on() ? "" : " (off: drawn clear)",
              df_iround(w.blend * 100.0f), weather_name(w.from),
              weather_forced() >= 0 ? "held there" : "following the odds");
    if (weather_forced() < 0) {
        log_print(LOG_PRINT, "next roll in %d game minutes", df_iround(w.next));
    }
    log_print(LOG_PRINT, "cloud %d%%, fog solid at %d, rain %d%%, snow %d%%, storm %d%%",
              df_iround(w.cloud * 100.0f), w.fog >= WEATHER_CLEAR ? 0 : df_iround(w.fog),
              df_iround(w.rain * 100.0f), df_iround(w.snow * 100.0f), df_iround(w.storm * 100.0f));
    print_view();
}

static void c_screenshot(int argc, char **argv)
{
    shot_save(argc > 1 ? argv[1] : "");
    log_text(LOG_PRINT, shot_status());
}

static void c_exec(int argc, char **argv)
{
    char name[64];
    int i;
    int dot;

    if (argc < 2) {
        log_text(LOG_PRINT, "usage: exec file, beside the program; .cfg is added");
        return;
    }
    df_copy(name, argv[1], (int)sizeof(name) - 4);
    dot = 0;
    for (i = 0; name[i]; i++) {
        if (name[i] == '.') {
            dot = 1;
        }
    }
    if (!dot) {
        name[i++] = '.';
        name[i++] = 'c';
        name[i++] = 'f';
        name[i++] = 'g';
        name[i] = 0;
    }
    con_exec_file(name, 0);
}

static void c_glinfo(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    glide_report(LOG_PRINT);
}

static void c_texmem(int argc, char **argv)
{
    int live_n;
    int unfit;
    int total;
    df_u32 bytes;

    (void)argc;
    (void)argv;
    texcache_stats(&live_n, &unfit, &total, &bytes);
    log_print(LOG_PRINT, "textures: %d of %d on the card, %u KB; %d did not fit",
              live_n, total, (unsigned int)(bytes / 1024u), unfit);
    log_print(LOG_PRINT, "mip chains %s; %d at half size or less to fit",
              gfx_mipmap() ? "on" : "off", texcache_reduced());
    log_print(LOG_PRINT, "TMU0: %u KB free after them",
              (unsigned int)(glide_tex_free() / 1024u));
    if (glide_tex_cap() > 0u) {
        log_print(LOG_PRINT, "texcap: the card has %u KB, held to %u KB for this test",
                  (unsigned int)glide_tex_card(), (unsigned int)glide_tex_cap());
    }
}

static void c_mem(int argc, char **argv)
{
    MEMORYSTATUS ms;
    df_u32 main_bytes;
    df_u32 temp_bytes;

    (void)argc;
    (void)argv;
    mem_stats(&main_bytes, &temp_bytes);
    log_print(LOG_PRINT, "heap: %u KB main, %u KB temp",
              (unsigned int)(main_bytes / 1024u), (unsigned int)(temp_bytes / 1024u));
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatus(&ms);
    log_print(LOG_PRINT, "system: %u KB of %u KB physical free, %d%% in use",
              (unsigned int)(ms.dwAvailPhys / 1024u), (unsigned int)(ms.dwTotalPhys / 1024u),
              (int)ms.dwMemoryLoad);
}

void con_commands(void)
{
    cmd_add("quit", c_quit, "", "leave the program");
    cmd_add("qqq", c_quit, "", "same as quit");
    cmd_add("exit", c_quit, "", "same as quit");
    cmd_add("version", c_version, "[on|off]", "the compile stamp, and whether it is drawn");
    cmd_add("stats", c_stats, "", "frame time and what the last world frame drew");
    cmd_add("pos", con_pos, "", "camera position, yaw and pitch in degrees");
    cmd_add("time", c_time, "[hh:mm]", "the hour of the world clock, or set it");
    cmd_add("prof", c_prof, "[log [label]]", "where the frame's time goes, by stage, in ms (P in LEVELFALL); log writes it to its own prof_<ISO time>[_label].log");
    cmd_add("date", c_date, "[day month [year]]",
            "the calendar's date, or set it; a town's pictures and sky follow its season");
    cmd_add("season", c_season, "[fall|spring|summer|winter]",
            "the season, or go to its first day");
    cmd_add("stuck", con_stuck, "", "with collision on, move out of whatever the body is caught in");
    cmd_add("weather", c_weather, "[kind|auto|on|off]",
            "the weather now; a kind holds it, auto gives it back to the odds");
    cmd_add("setpos", con_setpos, "x y z [yaw [pitch]]", "move the camera there");
    cmd_add("screenshot", c_screenshot, "[name]", "save the picture as a BMP beside the program");
    cmd_add("exec", c_exec, "file", "run the commands in a file beside the program");
    cmd_add("glinfo", c_glinfo, "", "the glide2x.dll, board, TMU, and mode in use");
    cmd_add("texmem", c_texmem, "", "pictures on the card and the room left");
    cmd_add("mem", c_mem, "", "engine heaps and the machine's free memory");
    cmd_var("fov", get_fov, set_fov, 45, 120, "horizontal field of view in degrees");
    cmd_var("tcl", con_get_tcl, con_set_tcl, 0, 1,
            "collision: on walks the camera under gravity, off flies it free; tcl alone flips it");
    cmd_toggles("tcl");
    cmd_var("flora", scene_flora, scene_set_flora, 0, 1,
            "flora (a streamed world's trees and rocks) drawn; flora alone flips it");
    cmd_toggles("flora");
    cmd_var("flatlean", scene_flat_lean, scene_set_flat_lean, 0, 1,
            "flats tilt with the view looking up or down (their bottoms leave the floor); off, upright; flatlean alone flips it");
    cmd_toggles("flatlean");
    cmd_var("floradensity", scene_flora_density, scene_set_flora_density, 0, 100,
            "percent of the flora that stood drawn, all near the camera and a third at the sight's edge; 60 is the default");
    cmd_var("florasight", scene_flora_sight, scene_set_flora_sight, 0, (int)DF_FAR_MAX,
            "units the flora is drawn within; 0 is each place's own (3072)");
    cmd_var("far", get_far, set_far, 16, (int)DF_FAR_MAX, "far clip in world units");
    cmd_var("fog", gfx_fog, gfx_set_fog, 0, 1, "distance fog");
    cmd_var("cull", scene_cull, scene_set_cull, 0, 1, "drop models and sprites out of view");
    cmd_var("occlude", scene_occlude, scene_set_occlude, 0, 1,
            "drop models and sprites hidden behind nearer walls");
    cmd_var("occrest", scene_occlude_rest, scene_set_occlude_rest, 0, 1,
            "build the occlusion cells only now and then while they hide fewer faces than they take; 0, every frame");
    cmd_var("covers", scene_cover_draw, scene_set_cover_draw, 0, 1,
            "wash the occlusion cells of the last frame green");
    cmd_var("faces", draw_faces, draw_set_faces, 0, 1, "drop ARCH3D faces that point away");
    cmd_var("vertcache", draw_vert_cache, draw_set_vert_cache, 0, 1,
            "turn each corner of a model to the view once, not once a face that has it; 0 as before");
    cmd_var("nearfirst", draw_near_first, draw_set_near_first, 0, 1,
            "draw models nearest first and the ground last, so hidden pixels fail the depth test; 0 the place's order");
    cmd_var("population", entity_population, entity_set_population, 0, 1,
            "walkers come and go on their own (a town's people); population alone flips it");
    cmd_toggles("population");
    cmd_var("spritepoint", draw_sprite_point, draw_set_sprite_point, 0, 1,
            "sprites point sampled, crisp as Daggerfall drew them; 0 bilinear");
    cmd_var("fpu24", draw_fpu_single, draw_set_fpu_single, 0, 1,
            "render passes at the x87's 24-bit precision (faster divides); 0 to compare");
    cmd_var("swapahead", glide_swap_ahead, glide_set_swap_ahead, 0, 3,
            "swaps the card may queue ahead of the picture: 1 (default) keeps the mouse close, 3 the driver's depth");
    cmd_var("vsync", glide_vsync, glide_set_vsync, 0, 1,
            "wait for the retrace; off shows the real frame rate, with tearing");
    cmd_var("wbuffer", glide_wbuffer, glide_set_wbuffer, 0, 1,
            "depth from 1/w, fine at any range; off is the 16-bit Z-buffer");
    cmd_var("planar", glide_planar, glide_set_planar, 0, 1,
            "send each face as one planar polygon; off sends triangles");
    cmd_var("mipmap", gfx_mipmap, gfx_set_mipmap, 0, 1,
            "mip chains on the card; a change sends the level again");
    cmd_var("texdetail", gfx_tex_detail, gfx_set_tex_detail, GFX_DETAIL_LOW, GFX_DETAIL_HIGH,
            "walls' and the land's pictures: 0 a quarter, 1 half, 2 full size");
    cmd_var("spritedetail", gfx_sprite_detail, gfx_set_sprite_detail, GFX_DETAIL_LOW, GFX_DETAIL_HIGH,
            "flats', creatures' and people's pictures: 0 a quarter, 1 half, 2 full size");
    cmd_var("mipmmx", mip_mmx, mip_set_mmx, 0, 1,
            "MMX mip averaging when supported; 0 uses C for later builds");
    cmd_var("mippackmmx", mip_pack_mmx, mip_set_pack_mmx, 0, 1,
            "MMX cutout packing when supported; 0 uses C for later builds");
    cmd_var("mipboxmmx", mip_box_mmx, mip_set_box_mmx, 0, 1,
            "MMX indexed block sums when supported; 0 uses C for new reductions");
    cmd_var("lights", light_on, light_set_on, 0, 1,
            "dungeon lights; off draws every place full bright");
    cmd_var("ambient", light_ambient, light_set_ambient, 0, 255,
            "brightness away from lights, in a lit place");
    cmd_var("lightrange", light_range, gfx_set_light_range, 1, 8,
            "how many times its radius a light reaches; cuts the decals again");
    cmd_var("lightshadow", light_shadow, gfx_set_light_shadow, 0, 1,
            "a light does not reach through a floor or a wall; cuts the decals again");
    cmd_var("lightview", light_view, light_set_view, 0, LIGHT_VIEW_MAX,
            "squares and rings for the lights within this many units; 0 is off, 1 is 512");
    cmd_var("timescale", clock_scale, clock_set_scale, 0, CLOCK_SCALE_MAX,
            "game seconds a real second; 0 stops the clock");
    cmd_var("sky", sky_on, sky_set_on, 0, 1, "the sky behind an outdoor place");
    cmd_var("daylight", daylight_on, daylight_set_on, 0, 1,
            "sun and moon light outdoors; off draws it full bright");
    cmd_var("texcap", gfx_texcap, gfx_set_texcap, 0, 16384,
            "debug: TMU0 holds at most this many KB, 2048 a Voodoo 1; 0 is the card's own");
    cmd_var("weathersim", weather_sim, weather_set_sim, 0, 1,
            "the weather sets the far clip and the fog outdoors; far is the ceiling");
    cmd_var("hud", hud_shown, hud_set, 0, 1, "position and fps corners");
    cmd_var("hudfps", hud_fps, hud_set_fps, 0, 1, "the fps corner of the hud; F3 flips it");
    cmd_var("fps", gfx_fps_counter, gfx_set_fps_counter, 0, 1, "the fps counter, with or without the hud");
    cmd_var("fps_limit", gfx_fps_limit, gfx_set_fps_limit, 0, PACE_MAX, "frames a second at most, 0 off, else 20 and up");
    cmd_var("logfile", con_logfile_on, con_logfile_set, 0, 1,
            "copy the log to console.log beside the program");
    cmd_add("sndinfo", con_sndinfo, "", "the sound card's way out, voices, the song and its voice limit");
    cmd_add("musdev", con_musdev, "[n|auto]", "the MIDI outputs, or play the music on one");
    cmd_add("song", con_song, "[name|stop]", "the song playing, or play one of the game's");
    cmd_add("play", con_play, "n", "play the game's sound effect n");
    cmd_add("sndlist", con_sndlist, "[n]", "the place's sound emitters by kind, and the n nearest (10)");
    cmd_var("sndview", ambience_view, ambience_set_view, 0, AMBIENCE_VIEW_MAX,
            "squares, words and rings for sound emitters within this many units; 0 is off, 1 is 1024");
    cmd_add("mapreveal", con_mapreveal, "", "every model of this place on its automap, as if walked");
    cmd_add("uselist", con_uselist, "[n]", "what can be used here by kind, and the n nearest (10)");
    cmd_var("useview", interact_view, interact_set_view, 0, INTERACT_VIEW_MAX,
            "boxes and words for what can be used within this many units; 0 is off, 1 is 512");
    cmd_var("water", draw_water, draw_set_water, 0, 1,
            "water's surface drawn, and the eye under it in its colour; 0 draws a place as if dry");
    cmd_toggles("water");
    cmd_var("waterdrift", draw_water_drift, draw_set_water_drift, 0, 1,
            "the water's surface drifts with a ripple picture (1) or is flat (0) (docs/water.md)");
    cmd_toggles("waterdrift");
    cmd_var("shadows", draw_shadows, draw_set_shadows, 0, 1,
            "a soft dark disc on the floor under the nearest people and creatures (docs/sprites.md)");
    cmd_toggles("shadows");
    cmd_var("trigview", interact_trigger_view, interact_set_trigger_view, 0, INTERACT_VIEW_MAX,
            "triggers within this many units: how each goes off, what it does, a teleport's target; 0 is off, 1 is 512");
    cmd_var("locks", interact_locks, interact_set_locks, 0, 1,
            "locked doors stay shut; 0 opens them as if unlocked");
    cmd_var("sound", sound_on, sound_set_on, 0, 1, "sound effects");
    cmd_var("sndvol", sound_volume, sound_set_volume, 0, 100, "sound effects volume, percent");
    cmd_var("sndmuffle", sound_muffle, sound_set_muffle, 0, 100,
            "percent of a sound heard through a wall; 100 is no walls, and casts no rays");
    cmd_var("sndrate", sound_rate, sound_set_rate, 8000, 44100,
            "the card's rate; 11025 is the effects' own, more only steps through them");
    cmd_var("snddrv", sound_mode, sound_set_mode, AUDIO_AUTO, AUDIO_NONE,
            "way out: 0 chooses, 1 DirectSound primary, 2 a DirectSound buffer, 3 wave, 4 none");
    cmd_var("sndmmx", mix_mmx, mix_set_mmx, 0, 1, "the mixer's MMX loop; 0 is the C loop");
    cmd_var("music", music_on, music_set_on, 0, 1, "MIDI music");
    cmd_var("musvol", music_volume, music_set_volume, 0, 100, "music volume, percent");
    cmd_var("musvoices", music_voices, music_set_voices, 1, MUSIC_VOICES_MAX,
            "most notes the music plays at once; past 32 an AWE64 plays them on the CPU");
}
