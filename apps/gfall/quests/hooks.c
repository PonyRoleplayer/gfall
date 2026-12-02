#include "game/dagger/play/state.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/places/dunstream.h"
#include "game/dagger/places/entbuild.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/ui/movie.h"
#include "game/dagger/play/people/guild.h"
#include "game/dagger/tables/buildingtypes.h"
#include "../buildings/buildings.h"
#include "../seam.h"
#include "../screen/screen.h"
#include "../sound.h"

#include "engine/core/df.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/ui/pic.h"
#include "engine/scene/interact.h"
#include "engine/scene/stream.h"

#include "game/dagger/formats/factionfile.h"
#include "game/dagger/formats/faces.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/play/ui/words.h"
#include "game/dagger/places/town.h"
#include "game/dagger/play/people/names.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/tables/datedefs.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/formats/textrsc.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/travel.h"
#include "game/dagger/play/travel/travelmap.h"

#include "game/dagger/play/character/curse.h"

#include "hooks.h"
/*
 * A text record may hold several variants of the same words (a courier, a page, a stranger: one of them is the
 * one told). One is chosen, not all of them run together: stable for a character, quest and message, so that
 * the letter read again is the letter that came, and different from one character to another.
 */
static int quest_text(const char *quest, int message, int in_text_rsc, char *out, int cap)
{
    char file[16];
    df_u32 seed;
    int variants, i;

    if (in_text_rsc) { file[0] = 0; }
    else { log_format(file, sizeof(file), "%s.QRC", quest); }
    variants = in_text_rsc ? textrsc_variants(message) : textrsc_variants_in(file, message);
    if (variants > 1) {
        seed = seed_mix(0u, (df_u32)message);
        for (i = 0; quest[i]; i++) { seed = seed_mix(seed, (df_u32)(unsigned char)quest[i]); }
        for (i = 0; character_state()->name[i]; i++) { seed = seed_mix(seed, (df_u32)(unsigned char)character_state()->name[i]); }
        return in_text_rsc ? textrsc_variant(message, (int)(seed % (df_u32)variants), out, cap)
                           : textrsc_variant_in(file, message, (int)(seed % (df_u32)variants), out, cap);
    }
    if (in_text_rsc) { return textrsc_read(message, out, cap); }
    return textrsc_read_in(file, message, out, cap);
}

static void quest_say(const char *text) { possessions_message(text, 0); }

/* A prince's scene: his animation and the words, for the offer of his quest (quest_offer_prompt). */
static int quest_scene(char code, const char *words, int ask, void (*answer)(int answer))
{
    const char *file = prince_flc(code);

    return file ? movie_scene(file, words, ask, answer) : 0;
}

/* macro_god_local_god (parse.c 694): in a temple its god (the order's parent, else the order); elsewhere the god of the region's temple order (politics_region_temple: Daggerfall's is
 * Kynareth's, ours). Ours too, until the user decides: a region with none, where FALL.EXE says BLANK, names the god of the player's own temple, else nothing. */
static const char *local_god(void)
{
    const Faction *temple = 0, *god;
    Membership *m;
    int type, faction, quality;
    unsigned key;

    if (world_where()->where.kind == WHERE_INSIDE && travel_building(&type, &faction, &quality, &key) && type == BUILDING_TEMPLE) { temple = faction_find(faction); }
    if (!temple) { temple = faction_find(politics_region_temple(travel_region())); }
    if (!temple && (m = guild_find_bits(KIND_TEMPLE)) != 0) { temple = faction_find(m->faction); }
    if (!temple) { return ""; }
    god = temple->parent ? faction_find(temple->parent) : 0;
    return god ? god->name : temple->name;
}

/* The TEXT.RSC macros of a quest's text: the player's name and race, the town and the region, the region's ruler's title (%rt) and the date (%dat); the local god, the player's
 * vampire clan and knightly order (macro_vam_vampire_clan, macro_kno_knightly_order: a knightly membership, else nothing). The pronouns are quest_expand's own (quest.h). */
static int quest_macros(const char *in, char *out, int cap)
{
    Words w;
    int i;
    char province[32], date[48];
    const Faction *faction, *court, *clan, *order;
    Membership *knight;

    faction = faction_province_of(travel_region());
    df_copy(province, faction ? faction->name : "", sizeof(province));
    court = faction_court_of(travel_region());
    if (court && !court->ruler) { court = faction_find(court->parent); }
    date_text(game_state()->minutes, date, sizeof(date));
    clan = curse_state()->clan ? faction_find(curse_state()->clan) : 0;
    knight = guild_find_bits(KIND_KNIGHT);
    order = knight ? faction_find(knight->faction) : 0;
    mem_zero(&w, sizeof(w));
    w.oath_race = character_state()->race;
    w.city = town_name(); w.region = province;
    w.title = name_ruler_title(court ? court->ruler : 0);
    w.date = date;
    w.god = local_god();
    w.clan = clan ? clan->name : "";
    w.order = order ? order->name : "";
    words_use(&w);
    words_expand(in, out, cap);
    words_use(0);
    for (i = 0; out[i]; i++) { }
    return i;
}

/* What the quests ask of the map: the travel list's locations, where the player stands, a region's name, the journey the quests estimate (ships' sea pixels cost 51) and the map's discovery. */
/* The index of the outside the player is in or under, in its region's list (the travel list's index): a dungeon's is the outside it lies under. -1 when in no location. */
int gfall_quest_outside(void)
{
    const PlaceWhere *where;
    const Dungeon *data;
    int index;

    where = &world_where()->where;
    if (where->kind == WHERE_DUNGEON) {
        data = travel_place_data();
        index = data ? dungeon_outside(where->region, data->exterior_id) : -1;
        return index;
    }
    return where->located ? where->index : -1;
}

/* Every dungeon record of the map, read once: a number's dungeon and a vampire's crypts search it. */
#define DUNGEON_REFS 4400
static DunRef g_dungeon_refs[DUNGEON_REFS];

/* The curses (docs/curses.md 4.5, curses-cures-and-dreams.md 6): a new vampire wakes in a crypt of the region. The original counts the region's crypts (dungeon type 0), draws n below that count and
 * loads the region's n-th dungeon of ANY type (location_load_nth_dungeon_of_type's bug): kept. The player stands on the dungeon's start marker; a region with no crypt leaves them where they are. */
static int curse_haunt(int region)
{
    static Dungeon dungeon;
    int n, i, count, pick;

    n = dungeon_list(g_dungeon_refs, DUNGEON_REFS);
    if (n > DUNGEON_REFS) { n = DUNGEON_REFS; }
    count = 0;
    for (i = 0; i < n; i++) {
        if (g_dungeon_refs[i].region == region && dungeon_load_at(region, g_dungeon_refs[i].index, &dungeon) && dungeon.dungeon_type == DUN_TYPE_CRYPT) { count++; }
    }
    if (!count) { return 0; }
    pick = random_range(0, count - 1);
    for (i = 0; i < n; i++) {
        if (g_dungeon_refs[i].region != region) { continue; }
        if (pick-- == 0) { return travel_go_into_dungeon(region, g_dungeon_refs[i].index, 1); }
    }
    return 0;
}
static int curse_clan(int region)
{
    const Faction *province;

    province = faction_province_of(region);
    return province ? province->vampire : 0;
}
static int curse_region(void) { return travel_region(); }

static void quest_here(int *region, int *index, int *px, int *py)
{
    travel_capture();
    *region = travel_region();
    *index = gfall_quest_outside();
    *px = world_where()->px; *py = world_where()->py;
}

static int quest_inside(int region, int index, int block, int record)
{
    const PlaceWhere *where = &world_where()->where;

    return where->kind == WHERE_INSIDE && where->region == region && where->index == index &&
           where->block == block && where->record == record;
}

/* qcond_op43_pc_at_place compares the location or building that contains the player. */
static int quest_fixed_here(int number, int px, int py)
{
    static int last_region = -1, last_index = -1, last_number;
    const PlaceWhere *where = &world_where()->where;
    int region, index;

    if (where->kind == WHERE_DUNGEON) {
        const Dungeon *dungeon = travel_place_data();

        return dungeon && dungeon->location_id == number;
    }
    if (where->kind != WHERE_WORLD || !worldmap_location(px, py, &region, &index)) { return 0; }
    if (region != last_region || index != last_index) {
        Dungeon town;

        if (!exterior_load_at(region, index, &town)) { return 0; }
        last_region = region; last_index = index; last_number = town.location_id;
    }
    return last_number == number;
}

static int quest_building_name(int slot, int i, int form, char *out, int cap)
{
    const QuestPlace *p = &quest_at(slot)->place[i];
    const TownBuilding *building = town_building(p->region, p->index, p->block, p->record);
    df_u32 seed = game_state()->random;

    (void)form;
    if (!building) { return 0; }
    gfall_building_name(building, p->region, p->index, out, cap);
    random_seed(seed);
    return out[0] != 0;
}

/* quest_symbol_text's item (qkey.c 127..145): the thing the quest made says its own name (gold its amount is the quest machine's); blank before it is made or once it is forgotten.
 * The hook was missing until 2026-11-29: every item in an offer or a letter read blank ("to purvey a special  to an acquaintance"). */
static int quest_item_name(int slot, int i, int form, char *out, int cap)
{
    const QuestState *q = quest_at(slot);
    const ObjectInfo *item;

    (void)form;
    out[0] = 0;
    if (!q || i < 0 || i >= q->qbn.n_item || !q->item[i].object) { return 0; }
    item = object_at(q->item[i].object);
    if (!item) { return 0; }
    item_name(item, out, cap);
    return out[0] != 0;
}

static int quest_region_name(int region, char *out, int cap);

/* quest_symbol_text's no-faction word for a person's ==name_ (FALL.EXE's string at 0x17090D). */
#define QUEST_PERSON_NO_FACTION "an unknown"

/*
 * quest_symbol_text's person (qkey.c 170..204) for a person the quest bound who is not its giver (the giver the quest machine says itself): _name_ their name (binding made it, a named faction's
 * own), __name_ the building they stand in, ___name_ its town, ____name_ the region; =name_ what their flat is; ==name_ their faction, or "an unknown". Missing until 2026-11-29: every such
 * person read blank. Not built: __name_ of a named person who stands in no building (a castle's: the original names the castle by the person's location).
 */
/* A quest's person with no flat of their faction's, nor of the region's people, is drawn as TEXTURE.182's first. */
#define QUEST_PERSON_FLAT 182
/*
 * The flat a quest's person is shown as: their faction's, a man's or a woman's; for a faction with none, the one of the region's people; with none of those, QUEST_PERSON_FLAT's first.
 * One rule for the picture that stands in a building and for what =name_ says of them: the word used to come from the faction's flat alone, and was blank for a contact, a chemist or a
 * victim of a faction with no flat, who stood there all the same as one of the region's people.
 */
static void quest_person_flat(int faction, int female, int region, int *file, int *image)
{
    const Faction *f = factionfile_open() && faction ? faction_find(faction) : 0;

    female = female ? 1 : 0;
    if (!f || !f->flat_archive[female]) { f = faction_people_of(region); }
    if (f && !f->flat_archive[female]) { f = 0; }
    *file = f ? f->flat_archive[female] : QUEST_PERSON_FLAT;
    *image = f ? f->flat_record[female] : 0;
}

static int quest_person_words(int slot, int i, int form, char *out, int cap)
{
    const QuestState *q = quest_at(slot);
    const QuestPerson *p;

    out[0] = 0;
    if (!q || i < 0 || i >= q->qbn.n_person || !q->person[i].bound) { return 0; }
    p = &q->person[i];
    if ((form & QSYMBOL_FORM_EQUALS) > 1) {
        const FactionDef *f = p->faction ? faction_def(faction_index(p->faction)) : 0;

        df_copy(out, f ? f->name : QUEST_PERSON_NO_FACTION, cap);
        return out[0] != 0;
    }
    if (form & QSYMBOL_FORM_EQUALS) {
        /* =name_: what their flat is (FLATS.CFG's caption). Ours: the flat they are shown as (quest_person_flat), where they live or, with no home, here; the original reads their own
         * person object's. */
        int file, image;

        int region = p->homed ? p->home_region : travel_region();

        quest_person_flat(p->faction, p->female, region, &file, &image);
        if (faces_caption(file, image, out, cap)) { return 1; }
        /*
         * A flat FLATS.CFG does not name (TEXTURE.346's record 19, the man of faction 409: Q0C20Y02's other, when the dice bind him): the word was blank in the sentence. They are
         * said as one of the region's people is, and with no caption there either as QUEST_PERSON_FLAT's first. The original reads the caption of the person object's own flat.
         */
        quest_person_flat(0, p->female, region, &file, &image);
        if (faces_caption(file, image, out, cap)) { return 1; }
        return faces_caption(QUEST_PERSON_FLAT, 0, out, cap);
    }
    if (form >= QSYMBOL_FORM_REGION) { return p->homed ? quest_region_name(p->home_region, out, cap) : quest_region_name(travel_region(), out, cap); }
    if (form >= QSYMBOL_FORM_TOWN) {
        Dungeon town;

        if (!p->homed || !exterior_load_at(p->home_region, p->home_index, &town)) { return 0; }
        df_copy(out, town.title, cap);
        return out[0] != 0;
    }
    if (form >= QSYMBOL_FORM_STEP) {
        const TownBuilding *building = p->homed ? town_building(p->home_region, p->home_index, p->home_block, p->home_record) : 0;
        df_u32 seed = game_state()->random;

        if (!building) { return 0; }
        gfall_building_name(building, p->home_region, p->home_index, out, cap);
        random_seed(seed);
        return out[0] != 0;
    }
    df_copy(out, p->name, cap);
    return out[0] != 0;
}

/* A location's number (MAPS' LOC_ID, 1 for an outside and its dungeon the next): the region and the outside's index in it, found by reading each region's two lists once and kept. */
static int quest_find_number(int number, int *region, int *index)
{
    static struct { int number, region, index; } cache[16];
    static int cached;
    int n, i, k;

    for (k = 0; k < cached; k++) { if (cache[k].number == number) { *region = cache[k].region; *index = cache[k].index; return cache[k].index >= 0; } }
    exterior_find_number(number, region, index);
    if (*index < 0) {
        /* A dungeon's number: its record in the dungeon list names the outside it lies under. */
        n = dungeon_list(g_dungeon_refs, DUNGEON_REFS);
        if (n > DUNGEON_REFS) { n = DUNGEON_REFS; }
        for (i = 0; i < n && *index < 0; i++) {
            if (g_dungeon_refs[i].location_id == number) {
                k = dungeon_outside(g_dungeon_refs[i].region, g_dungeon_refs[i].exterior_id);
                if (k >= 0) { *region = g_dungeon_refs[i].region; *index = k; }
            }
        }
    }
    if (cached < 16) { cache[cached].number = number; cache[cached].region = *region; cache[cached].index = *index; cached++; }
    return *index >= 0;
}

static int quest_region_name(int region, char *out, int cap)
{
    const Faction *faction;

    faction = faction_province_of(region);
    df_copy(out, faction ? faction->name : "", cap);
    return faction ? 1 : 0;
}

/* spawn_point_building uses kind 6 (editor record 8), with a preference
 * for an unseen marker on the player's floor. GFALL checks clearance and
 * can also use a quest marker if the entrances are too close or blocked. */
#define BUILDING_SPAWN_FLOOR 64.0f
/* A quest foe made in a building stands on one of the house's markers (the way in, record 8, then the quest's own): three passes over them, the same floor out of the player's view
 * first, then another floor, then any; never within BUILDING_SPAWN_NEAR of the player. In view is within the cone whose cosine is BUILDING_SPAWN_VIEW_COS (some 70 degrees to a side)
 * of a point BUILDING_SPAWN_CHEST over the marker. */
#define BUILDING_SPAWN_ENTER_MARKER 8
#define BUILDING_SPAWN_PASSES 3
#define BUILDING_SPAWN_NEAR 80.0f
#define BUILDING_SPAWN_CHEST 24.0f
#define BUILDING_SPAWN_VIEW_COS 0.34f
/* A quest's people with no marker stand this far apart from the building's first person. */
#define QUEST_PERSON_SPACING 48.0f
static int quest_spawn_in_building(const Camera *cam, int kind, df_u32 thing)
{
    static const int records[] = { BUILDING_SPAWN_ENTER_MARKER, QUEST_MARKER_PERSON };
    const World *world = travel_whole_world();
    const Body *body = move_body();
    const Level *level = seam_level();
    float x, y, z;
    int r, count, first, pass, i;

    if (!world || !level) { return 0; }
    for (r = 0; r < (int)(sizeof(records) / sizeof(records[0])); r++) {
        for (count = 0; world_marker_nth(world, records[r], count, &x, &y, &z); count++) { }
        if (!count) { continue; }
        first = (int)(thing % (unsigned)count);
        for (pass = 0; pass < BUILDING_SPAWN_PASSES; pass++) {
            for (i = 0; i < count; i++) {
                float dx, dy, dz, dist;
                UseHit hit;

                world_marker_nth(world, records[r], (first + i) % count, &x, &y, &z);
                dx = x - body->feet[0]; dz = z - body->feet[2];
                if (dx * dx + dz * dz <= BUILDING_SPAWN_NEAR * BUILDING_SPAWN_NEAR) { continue; }
                if (pass < 2) {
                    int same_floor = df_absf(y - body->feet[1]) < BUILDING_SPAWN_FLOOR;

                    if (same_floor != (pass == 0)) { continue; }
                    dx = x - cam->x; dy = y + BUILDING_SPAWN_CHEST - cam->y; dz = z - cam->z;
                    dist = df_sqrt(dx * dx + dy * dy + dz * dz);
                    if (dist > 1.0f && dx * df_sin(cam->yaw) + dz * df_cos(cam->yaw) > dist * BUILDING_SPAWN_VIEW_COS) {
                        interact_cast(&level->scene, cam->x, cam->y, cam->z, dx / dist, dy / dist, dz / dist, dist, &hit);
                        if (hit.wall >= dist) { continue; }
                    }
                }
                if (encounter_place_at(cam, kind, thing, x, y, z, BUILDING_SPAWN_FLOOR)) { return 1; }
            }
        }
    }
    return 0;
}

/* quest_place_object: make the creature at a building marker or near the player. */
static int quest_spawn_foe(int kind, df_u32 thing)
{
    Camera cam;

    move_camera(&cam);
    if (world_where()->where.kind == WHERE_INSIDE && quest_spawn_in_building(&cam, kind, thing)) { return 1; }
    return encounter_place(&cam, kind, thing);
}

/* A pile at the player's feet for a quest's item: the container the drop screen would make. */
static df_u32 quest_place_item(void)
{
    return ground_container(game_state()->x,
        world_where()->where.kind == WHERE_WORLD ? move_body()->feet[1] : game_state()->eye_y - 32,
        game_state()->z);
}

static int quest_journey(int sx, int sy, int ex, int ey)
{
    JourneyPlan journey;

    journey_plan(sx, sy, ex, ey, 0, 0, 1, journey_transport(), &journey);
    return journey.minutes;
}

/* The place a logbook entry is written in: the town, else the region. */
static const char *quest_place(void)
{
    static char place[40];
    const char *town;
    const Faction *faction;

    town = town_name();
    if (town && town[0]) { df_copy(place, town, sizeof(place)); return place; }
    faction = faction_province_of(travel_region());
    df_copy(place, faction ? faction->name : "", sizeof(place));
    return place;
}

/* A quest marker of the dungeon the player is in (dunstream's), a quest's creature on the floor beside it, and a pile there for its item. */
static int quest_marker_at(int marker, int record, unsigned seed, float *x, float *y, float *z)
{
    const World *world = travel_whole_world();

    if (world_where()->where.kind == WHERE_INSIDE) {
        float point[3];
        int count = 0;

        while (world_marker_nth(world, record, count, &point[0], &point[1], &point[2])) { count++; }
        if (!count) {
            record = record == QUEST_MARKER_PERSON ? QUEST_MARKER_ITEM : QUEST_MARKER_PERSON;
            while (world_marker_nth(world, record, count, &point[0], &point[1], &point[2])) { count++; }
        }
        return count && world_marker_nth(world, record, (int)(seed % (unsigned)count), x, y, z);
    }
    /* GFALL loads its dungeons whole (a streamed one is the viewers'): the world's markers; a streamed dungeon's are dunstream's. */
    if (dunstream_active()) { return dunstream_quest_marker(marker, record, seed, x, y, z); }
    return world && world_quest_marker(world, marker, record, seed, x, y, z);
}

static int quest_spawn_foe_at(int kind, df_u32 thing, float x, float y, float z)
{
    Camera cam;
    float climb;

    move_camera(&cam);
    climb = world_where()->where.kind == WHERE_INSIDE ? BUILDING_SPAWN_FLOOR : ENC_AT_CLIMB;
    return encounter_place_at(&cam, kind, thing, x, y, z, climb);
}

static df_u32 quest_place_item_at(float x, float y, float z)
{
    return ground_container(x, y, z);
}

static int building_sites(const TownBuilding *building, int type, int site)
{
    if (type >= BUILDING_HOUSE1 && type <= BUILDING_HOUSE4) {
        if (building->type < BUILDING_HOUSE1 || building->type > BUILDING_HOUSE4) { return 0; }
    } else if (type >= 0 && (building->type != type || (type == BUILDING_GUILD_HALL && building->faction != FACTION_MAGES_GUILD))) {
        return 0;
    }
    return building->sites[site < 0 ? SITE_ANY : site == 1 ? SITE_ITEM : SITE_QUEST];
}

/* Choose among the town's matching interior quest markers. */
static int quest_pick_building(int region, int index, int type, int site, unsigned seed, int *block, int *record)
{
    const TownBuilding *list;
    int count, i, n, pick;

    list = town_buildings(region, index, &count);
    if (!list) { return 0; }
    n = 0;
    /* A building that is already a quest's site is left out before the draw (quest_site_in_use): with none left the town has no site, and the binding draws another town. */
    for (i = 0; i < count; i++) { if (!quest_site_in_use(region, index, list[i].block, list[i].record)) { n += building_sites(&list[i], type, site); } }
    if (!n) { return 0; }
    pick = (int)(seed % (unsigned)n);
    for (i = 0; i < count; i++) {
        if (quest_site_in_use(region, index, list[i].block, list[i].record)) { continue; }
        pick -= building_sites(&list[i], type, site);
        if (pick < 0) { *block = list[i].block; *record = list[i].record; return 1; }
    }
    return 0;
}

static int quest_outdoors(void) { return world_where()->where.kind == WHERE_WORLD; }

/* The quests' questions of the map (QuestWorld): a region's dungeon kinds and town services, one read of its table; and whether a location's dungeon has a quest site of a door kind. */
static int quest_region_table(int region, unsigned char *kinds, df_u32 *services, int cap) { return exterior_table(region, kinds, services, cap); }

/* The most sites of a dungeon looked through (the largest list in the map's dungeons is far under it). */
#define QUEST_DUNGEON_SITES 256
static int quest_dungeon_has_site(int region, int index, int door)
{
    static Dungeon outside;
    static DunSite site[QUEST_DUNGEON_SITES];
    int under, n, i;

    /* The location's index is its outside's; the site list is its dungeon record's. Two walks of the region's records: asked once a draw, at a quest's start. */
    if (!exterior_load_at(region, index, &outside)) { return 0; }
    under = dungeon_under(region, outside.location_id);
    if (under < 0) { return 0; }
    n = dungeon_sites(region, under, site, QUEST_DUNGEON_SITES);
    for (i = 0; i < n && i < QUEST_DUNGEON_SITES; i++) {
        if (door == 1 ? (site[i].flags & DUN_SITE_ITEM) != 0 : door == 0 ? (site[i].flags & DUN_SITE_PERSON) != 0 : (site[i].flags & (DUN_SITE_PERSON | DUN_SITE_ITEM)) != 0) { return 1; }
    }
    return 0;
}
static int quest_creatures(void) { return dungeon_alive(); }

/* A building of a town for a person's site: of a type, any shop-like one, of a faction, or of a faction of a type. */
static int site_matches(const TownBuilding *b, int mode, int value)
{
    const FactionDef *f;

    if (mode == 0) { return value == BUILDING_GUILD_HALL ? (b->type == BUILDING_GUILD_HALL && b->faction == FACTION_MAGES_GUILD) : (b->type == value || (value >= BUILDING_HOUSE1 && value <= BUILDING_HOUSE4 && b->type >= BUILDING_HOUSE1 && b->type <= BUILDING_HOUSE4)); }
    if (mode == 1) { return b->type < BUILDING_HOUSE1; }
    if (mode == 2) { return b->faction == value; }
    f = b->faction ? faction_def(faction_index(b->faction)) : 0;
    return f && f->type == value;
}

static int quest_pick_site(int region, int index, int mode, int value, unsigned seed, int *block, int *record, int *faction)
{
    const TownBuilding *list;
    int count, i, n, pick;

    list = town_buildings(region, index, &count);
    if (!list) { return 0; }
    n = 0;
    for (i = 0; i < count; i++) { if (site_matches(&list[i], mode, value) && !quest_site_in_use(region, index, list[i].block, list[i].record)) { n++; } }
    if (!n) { return 0; }
    pick = (int)(seed % (unsigned)n);
    for (i = 0; i < count; i++) {
        if (site_matches(&list[i], mode, value) && !quest_site_in_use(region, index, list[i].block, list[i].record) && pick-- == 0) { *block = list[i].block; *record = list[i].record; *faction = list[i].faction; return 1; }
    }
    return 0;
}

/* A quest person's name, as any person of the town is named: by their id, sex and faction. */
static void quest_person_name(int who, int faction, int female, char *out, int cap)
{
    NpcName npc;
    const FactionDef *f;

    mem_zero(&npc, sizeof(npc));
    f = faction ? faction_def(faction_index(faction)) : 0;
    npc.type = NPC_TYPE_PERSON; npc.region = travel_region(); npc.id = (unsigned)who; npc.female = female;
    npc.faction = faction; npc.faction_is_individual = f && f->type == FACTION_INDIVIDUAL; npc.faction_name = f ? f->name : 0;
    npc_name(&npc, out, cap);
}

/* The engine's hooks for who stands in a building (entbuild_set_hooks): the quest persons put in it (quest_people_in), found for the building once, are told apart from the building's own people.
 * A person of a building type takes over one of its people (the original's NPC site: the engine's change hook is asked of each in turn, and the person picked by the quest's seed becomes the quest's: their
 * picture and tag, standing where they stood); the others, and any takeover with no one to take, are added, standing on a quest marker (199.11) of the building or beside its first person. */
static QuestHere g_here[8];
static int g_here_count, g_here_done[8];
static int g_here_key[4] = { -1, -1, -1, -1 };

static void quest_people_for(const EntBuild *b)
{
    /* A new building: its quest people, none taken over yet. */
    g_here_key[0] = b->region; g_here_key[1] = b->index; g_here_key[2] = b->block; g_here_key[3] = b->record;
    g_here_count = quest_people_in(b->region, b->index, b->block, b->record, g_here, 8);
    mem_zero(g_here_done, sizeof(g_here_done));
}

static int quest_people_change(const EntBuild *b, Entity *e)
{
    int i;

    if (b->nth == 0) { quest_people_for(b); }
    for (i = 0; i < g_here_count; i++) {
        int slot, w, h, file, image;

        if (!g_here[i].takeover || g_here_done[i] || b->count < 1 || (int)(g_here[i].seed % (unsigned)b->count) != b->nth) { continue; }
        quest_person_flat(g_here[i].faction, g_here[i].female, b->region, &file, &image);
        if (!entbuild_slot(file, image, &slot, &w, &h)) { continue; }
        /* The NPC site (8.5 of quest-places-and-start.md): the picture is the quest person's, the faction kept, the tag theirs, the place the NPC's own. */
        e->pose[ENTITY_IDLE].slot[0] = (df_u16)slot; e->pose[ENTITY_IDLE].w[0] = (df_u16)w; e->pose[ENTITY_IDLE].h[0] = (df_u16)h;
        e->owner = (df_u32)QUEST_PERSON_TAG(g_here[i].slot, g_here[i].person);
        e->use.what = (int)e->owner & 0x7fff;
        e->use.tag = (file << 7) + image;
        g_here_done[i] = 1;
        return 1;
    }
    /* building_update_open_state (tamriel.c 368..390): as the player comes in, and after a load inside, every person no quest has taken is left out unless the building is open and is
     * not the player's own house. A shop entered by its picked lock has no shopkeeper, a house not open by day has nobody at home, and nobody lives in the player's house. It is not
     * asked again while the player stays. */
    if (b->place == PLACE_INSIDE) {
        const TownBuilding *t = town_building(b->region, b->index, b->block, b->record);
        df_u32 key = town_building_key(b->region, b->index, b->block, b->record);

        if (t && (bank_owns_place(key) || !gfall_building_open_at(t->type, t->faction, key))) { return 0; }
    }
    return 1;
}

/* A person put in the dungeon the player is in stands on their quest marker when the marker is in this block (a dungeon's block is stream chunk (b->cx, b->cz); the point is in the stream's frame, which
 * the chunk's origin is taken off): a body made by the engine's dungeon hook, a person to talk to. */
static int quest_dungeon_people(const EntBuild *b, Entity *out, int cap)
{
    QuestHere here[8];
    int i, n, made, ox, oz;

    n = quest_people_in(b->region, gfall_quest_outside(), -2, -1, here, 8);
    ox = oz = 0;
    if (b->block >= 0) { stream_origin(&ox, &oz); }
    made = 0;
    for (i = 0; i < n && made < cap; i++) {
        float lx, lz;
        int file, image;

        if (!here[i].has_point) { continue; }
        /* A whole dungeon (GFALL's): the point is in the world's frame; a streamed block: in the chunk's, its origin taken off, and only the block that holds it makes them. */
        lx = here[i].x; lz = here[i].z;
        if (b->block >= 0) {
            lx -= (float)(b->cx - ox) * DUNSTREAM_BLOCK; lz -= (float)(b->cz - oz) * DUNSTREAM_BLOCK;
            if (lx < 0.0f || lx >= DUNSTREAM_BLOCK || lz < 0.0f || lz >= DUNSTREAM_BLOCK) { continue; }
        }
        quest_person_flat(here[i].faction, here[i].female, b->region, &file, &image);
        if (entbuild_person(&out[made], file, image, QUEST_PERSON_TAG(here[i].slot, here[i].person), lx, here[i].y, lz)) { made++; }
    }
    return made;
}

static int quest_people_add(const EntBuild *b, Entity *out, int cap)
{
    int i, made;
    float mx, my, mz;

    if (b->place == PLACE_DUNGEON) { return quest_dungeon_people(b, out, cap); }

    if (g_here_key[0] != b->region || g_here_key[1] != b->index || g_here_key[2] != b->block || g_here_key[3] != b->record || b->count == 0) { quest_people_for(b); }
    made = 0;
    for (i = 0; i < g_here_count && made < cap; i++) {
        int file, image;
        float x, y, z;

        if (g_here_done[i]) { continue; }
        quest_person_flat(g_here[i].faction, g_here[i].female, b->region, &file, &image);
        if (entbuild_marker_nth(QUEST_MARKER_PERSON, made, &mx, &my, &mz)) { x = mx; y = my; z = mz; }
        else if (b->has_first) { x = b->first_x + QUEST_PERSON_SPACING * (float)(made + 1); y = b->first_y; z = b->first_z; }
        else { continue; }
        if (entbuild_person(&out[made], file, image, QUEST_PERSON_TAG(g_here[i].slot, g_here[i].person), x, y, z)) { made++; }
    }
    return made;
}

/* Out of doors in a town: the streamed world, a located place (a town's own area), not inside a building. */
static int curse_in_town(void) { return world_where()->where.kind == WHERE_WORLD && world_where()->where.located; }

void gfall_quests_install_text(void)
{
    static const QuestWorld world = {
        travel_count, travel_location, quest_here, quest_region_name, quest_journey, travel_discover,
        quest_spawn_foe, teleport, quest_place_item, quest_find_number, quest_marker_at,
        quest_spawn_foe_at, quest_place_item_at, quest_pick_building, quest_pick_site, quest_person_name, quest_outdoors, quest_creatures,
        quest_inside, quest_fixed_here, quest_region_table, quest_dungeon_has_site
    };
    static const QuestNames names = { quest_item_name, quest_building_name, quest_person_words };
    static const CurseWorld curse = { curse_haunt, curse_clan, curse_region, curse_in_town };

    quest_set_text(quest_text);
    quest_set_say(quest_say);
    quest_set_ask(possessions_ask);
    quest_set_scene(quest_scene);
    quest_set_macros(quest_macros);
    quest_set_place(quest_place);
    quest_set_names(&names);
    quest_set_world(&world);
    curse_set_world(&curse);
}

void gfall_quests_install_entities(void)
{
    activate_set_global(OTHER_GLOBAL, quest_global_set);
    possessions_set_letter(quest_item_text);
    entbuild_set_hooks(quest_people_change, quest_people_add);
}
