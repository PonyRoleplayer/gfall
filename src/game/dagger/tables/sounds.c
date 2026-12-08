#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/settings.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/formats/sndfile.h"
#include "engine/scene/weather.h"
#include "engine/sound/music.h"

/*
 * See sounds.h. Distances are Daggerfall Unity's in metres times its 40
 * world units a metre.
 */

/* TEXTURE.210, the light flats; TEXTURE.201, the animals. */
#define LIGHT_FLATS 210
#define ANIMAL_FLATS 201

/* A burning torch: linear to 5 m, at 0.7 (RDBLayout.AddTorchAudioSource). */
#define TORCH_INNER GSF(TORCH_INNER)
#define TORCH_REACH GSF(TORCH_REACH)
#define TORCH_VOLUME 0.7f
/*
 * An animal: within 768 units, a 101 in 32768 chance each sixteenth of
 * a second (DaggerfallAudioSource's PlayRandomlyIfPlayerNear): about
 * once every 20 seconds.
 */
#define ANIMAL_INNER GSF(ANIMAL_INNER)
#define ANIMAL_REACH GSF(ANIMAL_REACH)
#define ANIMAL_EVERY GSF(ANIMAL_EVERY)
/* AmbientEffectsPlayer: the next noise 4 to 35 seconds after the last. */
#define WAIT_MIN GSF(WAIT_MIN)
#define WAIT_MAX GSF(WAIT_MAX)

#define COUNT(a) (int)(sizeof(a) / sizeof((a)[0]))

typedef struct Playlist {
    int n;
    const char *const *names;
} Playlist;

/* SongManager's playlists: General MIDI, then the FM arrangements. */
static const char *const g_dungeon[] = {
    "DUNGEON.HMI", "DUNGEON5.HMI", "DUNGEON6.HMI", "DUNGEON7.HMI", "DUNGEON8.HMI",
    "DUNGEON9.HMI", "GDNGN10.HMI", "GDNGN11.HMI", "GDUNGN4.HMI", "GDUNGN9.HMI",
    "04.HMI", "05.HMI", "07.HMI", "15.HMI", "28.HMI"
};
static const char *const g_sunny[] = {
    "GDAY___D.HMI", "SWIMMING.HMI", "GSUNNY2.HMI", "SUNNYDAY.HMI", "02.HMI", "03.HMI", "22.HMI"
};
static const char *const g_cloudy[] = {
    "GDAY___D.HMI", "SWIMMING.HMI", "GSUNNY2.HMI", "SUNNYDAY.HMI", "02.HMI", "03.HMI",
    "22.HMI", "29.HMI", "12.HMI"
};
static const char *const g_overcast[] = {
    "29.HMI", "12.HMI", "13.HMI", "GPALAC.HMI", "OVERCAST.HMI"
};
static const char *const g_rain[] = { "OVERLONG.HMI", "RAINING.HMI", "08.HMI" };
static const char *const g_snow[] = { "20.HMI", "GSNOW__B.HMI", "OVERSNOW.HMI", "SNOWING.HMI" };
static const char *const g_night[] = {
    "10.HMI", "11.HMI", "GCURSE.HMI", "GEERIE.HMI", "GRUINS.HMI", "18.HMI", "21.HMI"
};

static const char *const g_dungeon_fm[] = {
    "FM_DNGN1.HMI", "FM_DNGN2.HMI", "FM_DNGN3.HMI", "FM_DNGN4.HMI", "FM_DNGN5.HMI",
    "FDNGN10.HMI", "FDNGN11.HMI", "FDUNGN4.HMI", "FDUNGN9.HMI", "04FM.HMI", "05FM.HMI",
    "07FM.HMI", "15FM.HMI"
};
static const char *const g_sunny_fm[] = {
    "FDAY___D.HMI", "FM_SWIM2.HMI", "FM_SUNNY.HMI", "02FM.HMI", "03FM.HMI", "22FM.HMI"
};
static const char *const g_cloudy_fm[] = {
    "FDAY___D.HMI", "FM_SWIM2.HMI", "FM_SUNNY.HMI", "02FM.HMI", "03FM.HMI", "22FM.HMI",
    "29FM.HMI", "12FM.HMI"
};
static const char *const g_overcast_fm[] = {
    "29FM.HMI", "12FM.HMI", "13FM.HMI", "FPALAC.HMI", "FMOVER_C.HMI"
};
static const char *const g_rain_fm[] = { "FMOVER_C.HMI", "FM_RAIN.HMI", "08FM.HMI" };
static const char *const g_snow_fm[] = { "20FM.HMI", "FSNOW__B.HMI", "FMOVER_S.HMI" };
static const char *const g_night_fm[] = {
    "11FM.HMI", "FCURSE.HMI", "FEERIE.HMI", "FRUINS.HMI", "18FM.HMI", "21FM.HMI"
};

/* Inside: SongManager's lists by building, General MIDI then FM. */
static const char *const g_shop[] = { "GSHOP.HMI" };
static const char *const g_tavern[] = {
    "SQUARE_2.HMI", "TAVERN.HMI", "FOLK1.HMI", "FOLK2.HMI", "FOLK3.HMI"
};
static const char *const g_mages[] = { "GMAGE_3.HMI", "MAGIC_2.HMI" };
static const char *const g_palace[] = { "06.HMI" };
static const char *const g_temple[] = { "GNEUT.HMI" };
static const char *const g_temple_good[] = { "GGOOD.HMI" };
static const char *const g_temple_bad[] = { "GBAD.HMI" };
static const char *const g_knight[] = { "17.HMI" };
static const char *const g_inside[] = { "23.HMI" };
static const char *const g_shop_fm[] = { "FM_SQR_2.HMI" };
static const char *const g_mages_fm[] = { "FM_NITE3.HMI" };
static const char *const g_palace_fm[] = { "06FM.HMI" };
static const char *const g_temple_fm[] = { "FNEUT.HMI" };
static const char *const g_temple_good_fm[] = { "FGOOD.HMI" };
static const char *const g_temple_bad_fm[] = { "FBAD.HMI" };
static const char *const g_knight_fm[] = { "17FM.HMI" };
static const char *const g_inside_fm[] = { "23FM.HMI" };

/* BuildingTypes, and the guild whose hall has its own song. */
#define BLD_TEMPLE 14
#define BLD_TAVERN 15
#define BLD_PALACE 16
#define BLD_GUILD 11
#define FACTION_MAGES 40

enum {
    HOUSE_INSIDE,
    HOUSE_SHOP,
    HOUSE_TAVERN,
    HOUSE_MAGES,
    HOUSE_PALACE,
    HOUSE_TEMPLE,
    HOUSE_KNIGHT,
    HOUSE_TEMPLE_GOOD,
    HOUSE_TEMPLE_BAD
};

/*
 * A temple's song (run_00077B9E.c 227..243; sound-and-music.md 2.4): the building's faction among the eight temple orders, then among their gods (FACTION.TXT: each god is its
 * order's parent), the two lists in one order, and that place's song. Arkay, Mara and Dibella have the good one, Z'en, Julianos and Stendarr the bad, Akatosh and Kynareth the neutral.
 */
static df_u16 g_temple_order[] = { 82, 84, 88, 92, 94, 98, 106, 36 };
static df_u16 g_temple_god[] = { 21, 22, 24, 26, 27, 29, 33, 35 };
static df_u8 g_temple_song[] = { HOUSE_TEMPLE_GOOD, HOUSE_TEMPLE_BAD, HOUSE_TEMPLE_GOOD, HOUSE_TEMPLE, HOUSE_TEMPLE_BAD, HOUSE_TEMPLE_GOOD, HOUSE_TEMPLE_BAD, HOUSE_TEMPLE };
/* in_knightly_order_hall (0x196263): the building's faction is one of FALL.EXE's 21 knightly orders (D_00187644; 83 is there twice), whose halls play 17. */
static df_u16 g_knightly[] = { 83, 93, 99, 37, 83, 85, 89, 95, 67, 414, 408, 416, 418, 368, 413, 410, 409, 415, 417, 411, 412 };

/*
 * The dungeons with a song of their own (music_special_dungeon_ids, 0x187894; music_dungeon_song, click.c 1547), by the number of the location each lies under: Castle Llugwych,
 * Shedungent, Orsinium, Woodborne Hall, Direnni Tower, Lysandus' Tomb, Castle Daggerfall, (Castle Daggerfall again: the eighth song is never reached), Castle Wayrest, Castle
 * Sentinel. Ours: General MIDI plays dN.HMI and FM dNFM.HMI; FALL.EXE has the two tables the other way round (the user's choice, 2026-11-30).
 */
static df_u16 g_special_id[] = { 50002, 50004, 50014, 50018, 50020, 50024, 50026, 50026, 50028, 50032 };
static const char *const g_special[] = { "D1.HMI", "D2.HMI", "D3.HMI", "D4.HMI", "D5.HMI", "D6.HMI", "D7.HMI", "D8.HMI", "D9.HMI", "D10.HMI" };
static const char *const g_special_fm[] = { "D1FM.HMI", "D2FM.HMI", "D3FM.HMI", "D4FM.HMI", "D5FM.HMI", "D6FM.HMI", "D7FM.HMI", "D8FM.HMI", "D9FM.HMI", "D10FM.HMI" };
/* FALL.EXE's dungeon noises (ambient_dungeon_sounds, click.c 1228): the fifteen sounds numbered from here, one of them at random. Two of them (330 and 338..340) are the same gust. */
#define DUNGEON_NOISE_FIRST 329
#define DUNGEON_NOISES 15

/* The sneaking songs (run_00077B9E.c 196..201: environment 2 while trespassing): sneak[rand() % 7], General MIDI then FM (the FM list repeats FSNEAK2). */
static const char *const g_sneak[] = { "GSNEAK2.HMI", "SNEAKING.HMI", "SNEAKNG2.HMI", "16.HMI", "09.HMI", "25.HMI", "30.HMI" };
static const char *const g_sneak_fm[] = { "FSNEAK2.HMI", "FMSNEAK2.HMI", "FSNEAK2.HMI", "16FM.HMI", "09FM.HMI", "25FM.HMI", "30FM.HMI" };

const char *sounds_sneak(unsigned pick)
{
    return (music_kind() == MUSIC_FM ? g_sneak_fm : g_sneak)[pick % COUNT(g_sneak)];
}

static Playlist house_list(int which, int fm)
{
    Playlist p;

    switch (which) {
    case HOUSE_SHOP:
        p.n = fm ? COUNT(g_shop_fm) : COUNT(g_shop);
        p.names = fm ? g_shop_fm : g_shop;
        break;
    case HOUSE_TAVERN:
        /* The FM list has the square's tune only, as for a shop. */
        p.n = fm ? COUNT(g_shop_fm) : COUNT(g_tavern);
        p.names = fm ? g_shop_fm : g_tavern;
        break;
    case HOUSE_MAGES:
        p.n = fm ? COUNT(g_mages_fm) : COUNT(g_mages);
        p.names = fm ? g_mages_fm : g_mages;
        break;
    case HOUSE_PALACE:
        p.n = fm ? COUNT(g_palace_fm) : COUNT(g_palace);
        p.names = fm ? g_palace_fm : g_palace;
        break;
    case HOUSE_TEMPLE:
        p.n = fm ? COUNT(g_temple_fm) : COUNT(g_temple);
        p.names = fm ? g_temple_fm : g_temple;
        break;
    case HOUSE_KNIGHT:
        p.n = fm ? COUNT(g_knight_fm) : COUNT(g_knight);
        p.names = fm ? g_knight_fm : g_knight;
        break;
    case HOUSE_TEMPLE_GOOD:
        p.n = fm ? COUNT(g_temple_good_fm) : COUNT(g_temple_good);
        p.names = fm ? g_temple_good_fm : g_temple_good;
        break;
    case HOUSE_TEMPLE_BAD:
        p.n = fm ? COUNT(g_temple_bad_fm) : COUNT(g_temple_bad);
        p.names = fm ? g_temple_bad_fm : g_temple_bad;
        break;
    default:
        p.n = fm ? COUNT(g_inside_fm) : COUNT(g_inside);
        p.names = fm ? g_inside_fm : g_inside;
        break;
    }
    return p;
}

static Playlist playlist(int kind, int weather, int night, int fm)
{
    Playlist p;

    if (kind == SCAPE_DUNGEON) {
        p.n = fm ? COUNT(g_dungeon_fm) : COUNT(g_dungeon);
        p.names = fm ? g_dungeon_fm : g_dungeon;
        return p;
    }
    if (night) {
        p.n = fm ? COUNT(g_night_fm) : COUNT(g_night);
        p.names = fm ? g_night_fm : g_night;
        return p;
    }
    switch (weather) {
    case WEATHER_CLOUDY:
        p.n = fm ? COUNT(g_cloudy_fm) : COUNT(g_cloudy);
        p.names = fm ? g_cloudy_fm : g_cloudy;
        break;
    case WEATHER_OVERCAST:
    case WEATHER_FOG:
        p.n = fm ? COUNT(g_overcast_fm) : COUNT(g_overcast);
        p.names = fm ? g_overcast_fm : g_overcast;
        break;
    case WEATHER_RAIN:
    case WEATHER_THUNDER:
        p.n = fm ? COUNT(g_rain_fm) : COUNT(g_rain);
        p.names = fm ? g_rain_fm : g_rain;
        break;
    case WEATHER_SNOW:
        p.n = fm ? COUNT(g_snow_fm) : COUNT(g_snow);
        p.names = fm ? g_snow_fm : g_snow;
        break;
    default:
        p.n = fm ? COUNT(g_sunny_fm) : COUNT(g_sunny);
        p.names = fm ? g_sunny_fm : g_sunny;
        break;
    }
    return p;
}

/* The witches' eerie piece (the night table's GEERIE, its FM twin FEERIE), the event song of a witch burning. */
static const char *const g_eerie[] = { "GEERIE.HMI" };
static const char *const g_eerie_fm[] = { "FEERIE.HMI" };
static int g_event_song, g_event_fog;

void sounds_set_event_song(int song) { g_event_song = song; }
int sounds_event_song(void) { return g_event_song; }
void sounds_set_event_fog(int own) { g_event_fog = own; }

/* The event's song replaces the town's on a fair day, or in the event's own fog; its playlist, or none. */
static int event_list(const Soundscape *sc, int weather, int night, Playlist *p)
{
    int fm = music_kind() == MUSIC_FM;

    /* The haunted nights' song is the night's, whatever the weather; the events' are a fair day's. */
    if (sc->kind == SCAPE_TOWN && night && g_event_song == EVENT_SONG_HAUNTED) { p->n = COUNT(g_eerie); p->names = fm ? g_eerie_fm : g_eerie; return 1; }
    if (sc->kind != SCAPE_TOWN || night || g_event_song == EVENT_SONG_NONE) { return 0; }
    if (!(weather == WEATHER_SUNNY || weather == WEATHER_CLOUDY || (weather == WEATHER_FOG && g_event_fog))) { return 0; }
    switch (g_event_song) {
    case EVENT_SONG_PLAGUE: p->n = COUNT(g_temple_bad); p->names = fm ? g_temple_bad_fm : g_temple_bad; return 1;
    case EVENT_SONG_TENSE: p->n = COUNT(g_sneak); p->names = fm ? g_sneak_fm : g_sneak; return 1;
    case EVENT_SONG_WITCHES: p->n = COUNT(g_eerie); p->names = fm ? g_eerie_fm : g_eerie; return 1;
    default: return 0;
    }
}

/*
 * One song of the playlist for the place and the weather. Daggerfall
 * seeds it with the day (a dungeon with its own record); there is no
 * calendar yet, so the place's number stands in, stirred by the
 * weather so a change of weather can change the tune.
 */
static const char *pick_song(const Soundscape *sc, int weather, int night)
{
    Playlist p;
    df_u32 h;

    /* A dungeon with a song of its own keeps it (detail is its place in the list, from 1). */
    if (sc->kind == SCAPE_DUNGEON && sc->detail > 0 && sc->detail <= COUNT(g_special)) {
        return (music_kind() == MUSIC_FM ? g_special_fm : g_special)[sc->detail - 1];
    }
    if (sc->kind == SCAPE_HOUSE) {
        p = house_list(sc->detail, music_kind() == MUSIC_FM);
    } else if (!event_list(sc, weather, night, &p)) {
        p = playlist(sc->kind, weather, night, music_kind() == MUSIC_FM);
    }
    if (p.n <= 0) {
        return 0;
    }
    h = (df_u32)sc->index * 2654435761u;
    if (sc->kind == SCAPE_TOWN) {
        h += (df_u32)(weather + 1) * 40503u + (df_u32)night * 7919u;
    }
    return p.names[(h >> 8) % (df_u32)p.n];
}

static void add(const SoundClip **list, int *n, int index)
{
    const SoundClip *c;

    c = sndfile_clip(index);
    if (c && *n < SOUNDSCAPE_PICKS) {
        list[(*n)++] = c;
    }
}

const char *sounds_title(void)
{
    return music_kind() == MUSIC_FM ? "05FM.HMI" : "05.HMI";
}

void sounds_scape(Soundscape *sc, int kind, int index)
{
    int i;

    sc->song = pick_song;
    sc->rain = 0;
    sc->wind = 0;
    sc->night = 0;
    sc->nthunder = 0;
    sc->nday = 0;
    sc->naround = 0;
    sc->wait_min = WAIT_MIN;
    sc->wait_max = WAIT_MAX;
    sc->index = index;
    sc->kind = kind;
    sc->detail = 0;
    sc->roof = 0;
    if (kind == SCAPE_HOUSE) {
        /* Rain on the roof (ours, docs/game-additions.md 21): the weather's rain and a storm's thunder heard inside, muffled (the engine's Soundscape.roof). */
        sc->roof = 1;
        sc->rain = sndfile_clip(SND_RAIN);
        add(sc->thunder, &sc->nthunder, SND_LIGHTNING_THUNDER);
        add(sc->thunder, &sc->nthunder, SND_THUNDER_ROLL);
        return;
    }
    if (kind == SCAPE_DUNGEON) {
        /* FALL.EXE's fifteen: a clip Daggerfall Unity has no name for, the gust, then drips, moans, a door, a grind, strumming, three gusts, a roar, coins, a bird. */
        for (i = 0; i < DUNGEON_NOISES; i++) {
            int position = sndfile_by_id((df_u32)(DUNGEON_NOISE_FIRST + i));

            if (position >= 0) { add(sc->around, &sc->naround, position); }
        }
        return;
    }
    sc->rain = sndfile_clip(SND_RAIN);
    sc->night = sndfile_clip(SND_CRICKETS);
    /* Daggerfall Unity's snow is silent; a gust of wind, looped, is ours. */
    sc->wind = sndfile_clip(SND_WIND_BLOW);
    add(sc->thunder, &sc->nthunder, SND_LIGHTNING_SHORT);
    add(sc->thunder, &sc->nthunder, SND_LIGHTNING_THUNDER);
    add(sc->thunder, &sc->nthunder, SND_THUNDER_ROLL);
    add(sc->day, &sc->nday, SND_BIRD_1);
    add(sc->day, &sc->nday, SND_BIRD_2);
}

void sounds_dungeon(Soundscape *sc, int index, int outside)
{
    int i;

    sounds_scape(sc, SCAPE_DUNGEON, index);
    for (i = 0; i < COUNT(g_special_id); i++) {
        if ((int)g_special_id[i] == outside) { sc->detail = i + 1; break; }
    }
}

const char *sounds_palace(void)
{
    return music_kind() == MUSIC_FM ? "FPALAC.HMI" : "GPALAC.HMI";
}

/* A temple building's song: a knightly order's hall and a faction in neither list play 17; else the god's. */
static int temple_song(int faction)
{
    int i;

    for (i = 0; i < COUNT(g_knightly); i++) { if ((int)g_knightly[i] == faction) { return HOUSE_KNIGHT; } }
    for (i = 0; i < COUNT(g_temple_order); i++) { if ((int)g_temple_order[i] == faction) { return g_temple_song[i]; } }
    for (i = 0; i < COUNT(g_temple_god); i++) { if ((int)g_temple_god[i] == faction) { return g_temple_song[i]; } }
    return HOUSE_KNIGHT;
}

void sounds_house(Soundscape *sc, int building, int faction, int index)
{
    int which;

    sounds_scape(sc, SCAPE_HOUSE, index);
    switch (building) {
    case 0:     /* Alchemist */
    case 2:     /* Armorer */
    case 3:     /* Bank */
    case 5:     /* Bookseller */
    case 6:     /* Clothing store */
    case 7:     /* Furniture store */
    case 8:     /* Gem store */
    case 9:     /* General store */
    case 10:    /* Library */
    case 12:    /* Pawn shop */
    case 13:    /* Weapon smith */
        which = HOUSE_SHOP;
        break;
    case BLD_TAVERN:
        which = HOUSE_TAVERN;
        break;
    case BLD_GUILD:
        which = faction == FACTION_MAGES ? HOUSE_MAGES : HOUSE_INSIDE;
        break;
    case BLD_PALACE:
        which = HOUSE_PALACE;
        break;
    case BLD_TEMPLE:
        which = temple_song(faction);
        break;
    default:
        which = HOUSE_INSIDE;
        break;
    }
    sc->detail = which;
}

int sounds_flat(int file, int image, float x, float y, float z, Emitter *out)
{
    int clip;
    const char *label;

    out->x = x;
    out->y = y;
    out->z = z;
    if (file == LIGHT_FLATS) {
        /* The flaming ones (RDBLayout.IsTorchFlat); lanterns and lamp posts are quiet. */
        switch (image) {
        case 0:
        case 1:
        case 6:
        case 16:
        case 17:
        case 18:
        case 19:
        case 20:
            break;
        default:
            return 0;
        }
        out->clip = sndfile_clip(SND_BURNING);
        out->label = "fire";
        out->inner = TORCH_INNER;
        out->reach = TORCH_REACH;
        out->volume = TORCH_VOLUME;
        out->every = 0.0f;
        return out->clip != 0;
    }
    if (file == ANIMAL_FLATS) {
        switch (image) {
        case 0:
        case 1:
            clip = SND_HORSE;
            label = "horse";
            break;
        case 3:
        case 4:
            clip = SND_COW;
            label = "cow";
            break;
        case 5:
        case 6:
            clip = SND_PIG;
            label = "pig";
            break;
        case 7:
        case 8:
            clip = SND_CAT;
            label = "cat";
            break;
        case 9:
        case 10:
            clip = SND_DOG;
            label = "dog";
            break;
        default:
            return 0;
        }
        out->clip = sndfile_clip(clip);
        out->label = label;
        out->inner = ANIMAL_INNER;
        out->reach = ANIMAL_REACH;
        out->volume = 1.0f;
        out->every = ANIMAL_EVERY;
        return out->clip != 0;
    }
    return 0;
}

/* This file's own tables of numbers as lists (tables/lists.h; docs/extending.md, 2): cooked into MAIN.DAT's LIST table and written back from the merged rows. */
static const ListDef g_lists_here[] = {
    { "sounds_temple_order", g_temple_order, 2, 0, (df_u32)sizeof(g_temple_order) },
    { "sounds_temple_god", g_temple_god, 2, 0, (df_u32)sizeof(g_temple_god) },
    { "sounds_temple_song", g_temple_song, 1, 0, (df_u32)sizeof(g_temple_song) },
    { "sounds_knightly", g_knightly, 2, 0, (df_u32)sizeof(g_knightly) },
    { "sounds_special_id", g_special_id, 2, 0, (df_u32)sizeof(g_special_id) }
};
void lists_of_sounds(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
