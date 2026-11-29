/*
 * The console's commands that look into the world (docs/console.md): the
 * camera's place and collision (pos, setpos, tcl, stuck), what the use
 * key could reach (uselist), the automap's reveal, and the sound (voices,
 * the music device, a song, a clip, the scene's emitters). con_commands
 * in concmds.c registers them.
 */

#include "engine/ui/console_internal.h"

void con_stuck(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!walker_on()) {
        log_text(LOG_PRINT, "stuck: only with collision on (tcl 1)");
        return;
    }
    walker_unstick();
    log_text(LOG_PRINT, "stuck: moving to the nearest free place");
}

/* Sound: see docs/sound.md. */
void con_sndinfo(int argc, char **argv)
{
    int heard;
    int loops;
    int stolen;
    int peak;
    int events;

    (void)argc;
    (void)argv;
    ambience_stats(&heard, &loops);
    music_stats(&stolen, &peak, &events);
    log_print(LOG_PRINT, "sound: %s, %d Hz, ring %d ms, lead %d ms, mixer %s",
              audio_mode_name(audio_mode()), sound_rate(), audio_buffer_ms(), audio_lead_ms(),
              mix_mmx() ? "MMX" : "C");
    log_print(LOG_PRINT, "sound: %d of %d voices, %d emitters in reach, %d loops held",
              sound_busy(), SOUND_VOICES, heard, loops);
    log_print(LOG_PRINT, "music: \"%s\"%s on \"%s\", %d events, %d notes at most, %d cut by the %d-voice limit",
              music_name(), music_playing() ? "" : " (stopped)", music_device_name(), events, peak,
              stolen, music_voices());
}

void con_musdev(int argc, char **argv)
{
    int n;
    int i;

    if (argc >= 2) {
        if (df_eq(argv[1], "auto")) {
            music_set_device(-1);
        } else if (cmd_parse_int(argv[1], &i)) {
            music_set_device(i);
        } else {
            log_text(LOG_PRINT, "musdev: a number, or auto");
            return;
        }
    }
    n = music_devices();
    for (i = 0; i < n; i++) {
        log_print(LOG_PRINT, "musdev %d: %s", i, music_device_at(i));
    }
    log_print(LOG_PRINT, "musdev: playing on \"%s\" (%s)", music_device_name(),
              music_device() < 0 ? "chosen" : "set");
}

void con_song(int argc, char **argv)
{
    Song song;

    if (argc < 2) {
        log_print(LOG_PRINT, "song: \"%s\"%s", music_name(),
                  music_name()[0] && !music_playing() ? ", not playing (music off, or no device)" : "");
        return;
    }
    if (df_eq(argv[1], "stop")) {
        music_stop();
        log_text(LOG_PRINT, "song: stopped");
        return;
    }
    mem_zero(&song, sizeof(song));
    if (!loader_call("song", argv[1], 0, 0, &song)) {
        log_print(LOG_PRINT, "song: the game has no song %s", argv[1]);
        return;
    }
    music_stop();
    if (!music_play(&song, argv[1])) {
        log_print(LOG_PRINT, "song: %s did not start", argv[1]);
        return;
    }
    log_print(LOG_PRINT, "song: %s, %d events", argv[1], song.count);
}

void con_play(int argc, char **argv)
{
    const SoundClip *clip;

    if (argc < 2) {
        log_text(LOG_PRINT, "play: which sound (a number)");
        return;
    }
    clip = 0;
    if (!loader_call("sound", argv[1], 0, 0, &clip) || !clip) {
        log_print(LOG_PRINT, "play: the game has no sound %s", argv[1]);
        return;
    }
    if (!sound_play(clip, 1.0f, 0.0f, 0)) {
        log_text(LOG_PRINT, "play: no voice (sound off?)");
        return;
    }
    log_print(LOG_PRINT, "play: %s, %d ms", argv[1], (int)(clip->frames * 1000u / clip->rate));
}

static const char *use_kind(int kind)
{
    switch (kind) {
    case USE_MOVER:
        return "moves";
    case USE_PASSAGE:
        return "passage";
    case USE_TALK:
        return "person";
    default:
        return "other";
    }
}

/* Where a usable is: its model's box, its sprite, or its own centre. */
static void use_spot(const Scene *sc, const Usable *u, float *x, float *y, float *z)
{
    Bound b;

    *x = u->cx;
    *y = u->cy;
    *z = u->cz;
    if (u->model >= 0 && u->model < sc->nmodels
        && instance_world_box(&sc->models[u->model], &b)) {
        *x = b.cx;
        *y = b.cy;
        *z = b.cz;
    } else if (u->sprite >= 0 && u->sprite < sc->nsprites) {
        *x = sc->sprites[u->sprite].x;
        *y = sc->sprites[u->sprite].y;
        *z = sc->sprites[u->sprite].z;
    }
}

/* What can be used here: how many of each word, then the nearest, nearest first. */
/* Every model of the place on its automap, as if walked (docs/automap.md). */
void con_mapreveal(int argc, char **argv)
{
    const Scene *sc;
    int before;

    (void)argc;
    (void)argv;
    sc = interact_scene();
    if (!automap_place() || !sc) {
        log_text(LOG_PRINT, "mapreveal: no automap here (the game names none, or no place is open)");
        return;
    }
    before = automap_count();
    automap_reveal(sc);
    log_print(LOG_PRINT, "mapreveal: %d models seen, %d new", automap_count(), automap_count() - before);
}

void con_uselist(int argc, char **argv)
{
    enum { KINDS = 16, SHOW_MAX = 64 };
    const char *kind[KINDS];
    int count[KINDS];
    int pick[SHOW_MAX];
    float dist2[SHOW_MAX];
    const Scene *sc;
    const Camera *cam;
    int nkind;
    int npick;
    int show;
    int i;
    int j;

    show = 10;
    if (argc >= 2 && (!cmd_parse_int(argv[1], &show) || show < 1)) {
        log_text(LOG_PRINT, "uselist: how many, 1..64");
        return;
    }
    if (show > SHOW_MAX) {
        show = SHOW_MAX;
    }
    cam = con_cam ? con_cam : con_player;
    sc = interact_scene();
    if (!cam || !sc || sc->nusables < 1) {
        log_text(LOG_PRINT, "uselist: nothing to use in this place");
        return;
    }
    nkind = 0;
    for (i = 0; i < sc->nusables; i++) {
        const char *word;

        word = sc->usables[i].label ? sc->usables[i].label : "?";
        for (j = 0; j < nkind && !df_eq(kind[j], word); j++) {
        }
        if (j == nkind && nkind < KINDS) {
            kind[nkind] = word;
            count[nkind++] = 0;
        }
        if (j < nkind) {
            count[j]++;
        }
    }
    log_print(LOG_PRINT, "uselist: %d to use, %d movers", sc->nusables, sc->nmovers);
    for (j = 0; j < nkind; j++) {
        log_print(LOG_PRINT, "  %d %s", count[j], kind[j]);
    }
    npick = 0;
    for (i = 0; i < sc->nusables; i++) {
        float x, y, z, dx, dy, dz, d2;

        use_spot(sc, &sc->usables[i], &x, &y, &z);
        dx = x - cam->x;
        dy = y - cam->y;
        dz = z - cam->z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (npick == show && d2 >= dist2[npick - 1]) {
            continue;
        }
        if (npick < show) {
            npick++;
        }
        for (j = npick - 1; j > 0 && dist2[j - 1] > d2; j--) {
            dist2[j] = dist2[j - 1];
            pick[j] = pick[j - 1];
        }
        dist2[j] = d2;
        pick[j] = i;
    }
    for (j = 0; j < npick; j++) {
        const Usable *u;
        float x, y, z;
        float d;
        float dist;
        int lock;

        d = dist2[j];
        __asm__ __volatile__("fsqrt" : "=t"(dist) : "0"(d));
        u = &sc->usables[pick[j]];
        use_spot(sc, u, &x, &y, &z);
        lock = u->kind == USE_MOVER && u->mover >= 0 && u->mover < sc->nmovers
            ? sc->movers[u->mover].lock : 0;
        log_print(LOG_PRINT, "  %d %s (%s%s) at %d %d %d, %d away, reach %d",
                  pick[j], u->label ? u->label : "?", use_kind(u->kind),
                  lock > 0 ? ", locked" : "",
                  df_iround(x), df_iround(y), df_iround(z),
                  df_iround(dist), df_iround(u->reach));
    }
}

/* The place's sound emitters: how many of each, then the nearest, nearest first. */
void con_sndlist(int argc, char **argv)
{
    enum { KINDS = 16, SHOW_MAX = 64 };
    const char *kind[KINDS];
    int count[KINDS];
    int pick[SHOW_MAX];
    float dist2[SHOW_MAX];
    const Emitter *em;
    const Camera *cam;
    int nkind;
    int npick;
    int show;
    int n;
    int i;
    int j;

    show = 10;
    if (argc >= 2 && (!cmd_parse_int(argv[1], &show) || show < 1)) {
        log_text(LOG_PRINT, "sndlist: how many, 1..64");
        return;
    }
    if (show > SHOW_MAX) {
        show = SHOW_MAX;
    }
    cam = con_cam ? con_cam : con_player;
    n = ambience_emitters(&em);
    if (!cam || n < 1) {
        log_text(LOG_PRINT, "sndlist: no sound emitters in this place");
        return;
    }
    nkind = 0;
    for (i = 0; i < n; i++) {
        const char *word;

        word = em[i].label ? em[i].label : "?";
        for (j = 0; j < nkind && !df_eq(kind[j], word); j++) {
        }
        if (j == nkind && nkind < KINDS) {
            kind[nkind] = word;
            count[nkind++] = 0;
        }
        if (j < nkind) {
            count[j]++;
        }
    }
    log_print(LOG_PRINT, "sndlist: %d emitters", n);
    for (j = 0; j < nkind; j++) {
        log_print(LOG_PRINT, "  %d %s", count[j], kind[j]);
    }
    npick = 0;
    for (i = 0; i < n; i++) {
        float dx, dy, dz, d2;

        dx = em[i].x - cam->x;
        dy = em[i].y - cam->y;
        dz = em[i].z - cam->z;
        d2 = dx * dx + dy * dy + dz * dz;
        if (npick == show && d2 >= dist2[npick - 1]) {
            continue;
        }
        if (npick < show) {
            npick++;
        }
        for (j = npick - 1; j > 0 && dist2[j - 1] > d2; j--) {
            dist2[j] = dist2[j - 1];
            pick[j] = pick[j - 1];
        }
        dist2[j] = d2;
        pick[j] = i;
    }
    for (j = 0; j < npick; j++) {
        const Emitter *e;
        float d;
        float root;

        e = &em[pick[j]];
        d = dist2[j];
        __asm__ __volatile__("fsqrt" : "=t"(root) : "0"(d));
        log_print(LOG_PRINT, "#%d %s at %d %d %d, %d away, heard within %d, %s%s",
                  pick[j], e->label ? e->label : "?",
                  df_iround(e->x), df_iround(e->y), df_iround(e->z), df_iround(root),
                  df_iround(e->reach),
                  e->every > 0.0f ? "now and then" : "loops",
                  ambience_emitter_playing(pick[j]) ? ", playing" : (root < e->reach ? ", in reach" : ""));
    }
}

int con_get_tcl(void)
{
    return walker_on();
}

void con_set_tcl(int on)
{
    if (on && !con_player) {
        log_text(LOG_PRINT, "tcl: this program has no camera to walk");
        return;
    }
    walker_set_on(on);
}

void con_pos(int argc, char **argv)
{
    const Camera *cam;

    (void)argc;
    (void)argv;
    cam = con_cam ? con_cam : con_player;
    if (!cam) {
        log_text(LOG_PRINT, "no camera");
        return;
    }
    log_print(LOG_PRINT, "x %d y %d z %d yaw %d pitch %d",
              df_iround(cam->x), df_iround(cam->y), df_iround(cam->z),
              ((con_deg_of(cam->yaw) % 360) + 360) % 360, con_deg_of(cam->pitch));
}

void con_setpos(int argc, char **argv)
{
    int v[5];
    int i;
    float yaw;
    float pitch;

    if (!con_player) {
        log_text(LOG_PRINT, "setpos: this program has no camera to move");
        return;
    }
    if (argc < 4 || argc > 6) {
        log_text(LOG_PRINT, "usage: setpos x y z [yaw [pitch]]");
        return;
    }
    for (i = 1; i < argc; i++) {
        if (!cmd_parse_int(argv[i], &v[i - 1])) {
            log_text(LOG_PRINT, "usage: setpos x y z [yaw [pitch]], whole numbers");
            return;
        }
    }
    yaw = argc > 4 ? (float)v[3] * (DF_TAU / 360.0f) : con_player->yaw;
    pitch = argc > 5 ? (float)v[4] * (DF_TAU / 360.0f) : con_player->pitch;
    camera_set(con_player, (float)v[0], (float)v[1], (float)v[2], yaw, pitch);
    con_pos(1, argv);
}
