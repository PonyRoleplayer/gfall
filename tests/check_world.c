#include "check_state.h"
#include "check_world.h"
#include "check_streetlife.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/tables/itemdefs.h"
#include "check_util.h"
#include "game/dagger/formats/rmb.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/cif.h"
#include "game/dagger/formats/img.h"
#include "game/dagger/formats/worldmap.h"
#include <dirent.h>
#include "../apps/gfall/seam.h"
#include "game/dagger/formats/rdb.h"
#include "game/dagger/places/dunstream.h"
#include "../apps/gfall/screen/internal.h"
#include "../apps/gfall/sound.h"
#include "../apps/gfall/buildings/buildings.h"
#include "../apps/gfall/people/callbacks.h"
#include "../apps/gfall/people/interaction.h"
#include "../apps/gfall/people/people.h"
#include "../apps/gfall/world/world.h"
#include "engine/scene/collide.h"
#include "game/dagger/play/people/shelf.h"
#include "game/dagger/play/people/market.h"
#include "game/dagger/play/travel/travel.h"
#include "game/dagger/play/save/save.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/combat/encounter.h"
#include "game/dagger/play/combat/foegear.h"
#include "game/dagger/play/config.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/items/describe.h"
#include "game/dagger/tables/traveldefs.h"
#include "game/dagger/tables/magic.h"
#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/travel/townmap.h"
#include "game/dagger/play/travel/travelmap.h"
#include "game/dagger/play/character/ailments.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/items/ground.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/ui/canvas.h"
#include "game/dagger/play/magic/spellmaker.h"
#include "game/dagger/play/magic/itemmaker.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/quests/internal.h"
#include "game/dagger/tables/questdata.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/play/magic/magicitem.h"
#include "engine/core/log.h"
#include "game/dagger/formats/textrsc.h"
#include "game/dagger/play/input/activate.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/lodging.h"
#include "game/dagger/play/people/entry.h"
#include "game/dagger/play/people/standing.h"
#include "game/dagger/play/magic/potion.h"
#include "game/dagger/play/magic/spellshop.h"
#include "game/dagger/places/people.h"
#include "game/dagger/places/wres.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/tables/datedefs.h"
#include "game/dagger/play/people/politics.h"
#include "game/dagger/play/noises.h"
#include "game/dagger/formats/dungeon.h"
#include "game/dagger/play/moonsky.h"
#include "game/dagger/play/outdoors.h"
#include "game/dagger/tables/moons.h"
#include "game/dagger/formats/climate.h"
#include "game/dagger/play/play.h"
#include "game/dagger/formats/sndfile.h"
#include "game/dagger/play/combat/dungeon_internal.h"
#include "game/dagger/places/terrain.h"
#include "game/dagger/play/input/steer.h"
#include "game/dagger/play/input/steps.h"
#include "game/dagger/tables/enemies.h"
#include "engine/scene/entity.h"
#include "engine/scene/ent.h"
#include "game/dagger/formats/interior.h"
#include "game/dagger/places/town.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/places/world.h"
#include "game/dagger/places/travel.h"
#include "engine/assets/vfs.h"
#include "engine/platform/fs.h"
#include "engine/scene/interact.h"
#include "engine/scene/spawn.h"
#include "engine/scene/stream.h"
#include "engine/scene/walker.h"
#include "engine/scene/weather.h"
#include "engine/ui/cmd.h"
#include "engine/core/mem.h"
#include "engine/sound/ambience.h"
#include "engine/sound/music.h"
#include "game/dagger/tables/sounds.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "game/dagger/play/character/chargen.h"
#include "engine/gfx/texcache.h"

/* More frames than any kind's pictures take to read a part a frame (some 35 pictures, two parts each, and their files' pieces). */
#define ENCOUNTER_COMING_FRAMES_MOST 400
static TestSnapshot g_before;
static MotionState g_motion;
static Camera g_camera;
static int g_drawn[16384];
static int g_climate;
static df_u32 g_dropped;
static void talk_shot(const char *name)
{
    const df_u8 *pixels, *palette;
    char path[96];
    FILE *file;
    int i;

    seam_present();
    pixels = seam_screen(&palette);
    snprintf(path, sizeof(path), "build/gfall-%s.ppm", name);
    file = fopen(path, "wb");
    if (!file || !pixels || !palette) {
        if (file) { fclose(file); }
        return;
    }
    fprintf(file, "P6\n320 200\n255\n");
    for (i = 0; i < 64000; i++) { fwrite(palette + pixels[i] * 3, 1, 3, file); }
    fclose(file);
}

/* A click in the middle of a window button, through the controller's frame as the game gives it. */
static void click_at(int x, int y)
{
    PlayIn in;

    memset(&in, 0, sizeof(in));
    in.mouse_pressed = 1;
    in.on_picture = 1;
    in.cx = x;
    in.cy = y;
    possessions_frame(&in);
}

/* The most pages a message box is clicked through in a test. */
#define MESSAGE_PAGES_MOST 4
/*
 * A passage used as a player uses it: a house whose people call the player in shows their words on a parchment first, and the player goes in once it is taken away
 * (gfall_building_passage, FALL.EXE's msgbox before the house loads); the test takes it away as a click would.
 */
static int test_passage(const Usable *door)
{
    int used = travel_passage(door), clicks;

    for (clicks = 0; used && clicks < MESSAGE_PAGES_MOST && possessions_state()->page == VIEW_MESSAGE; clicks++) { click_at(160, 100); }
    return used;
}

/* A click on the open question's Yes (or Next), or its No (or Back), where msgbox_render puts the buttons for the lines it shows. */
static void click_ask(int right)
{
    click_at((right ? CHOICE_X1 : CHOICE_X0) + CHOICE_W / 2, box_button_y(possessions_ask_lines()) + CHOICE_H / 2);
}

static int g_asked, g_number, g_shop_id;
static void shop_bought(int id) { g_shop_id = id; }
static void ask_done(int yes) { g_asked = yes; }
static void number_done(int amount) { g_number = amount; }
static void type_char(int ch)
{
    PlayIn in;

    memset(&in, 0, sizeof(in));
    in.ch = ch;
    possessions_frame(&in);
}

static void click_talk(const short *button)
{
    click_at((button[0] + button[2]) / 2, (button[1] + button[3]) / 2);
}

/* Faction ids looked through for a person with no guild service, and the most clicks a message's pages take. */
#define FACTION_ID_SCAN 1000
static void check_guild_rank_dialogues(void)
{
    GuildsState guilds = *guilds_state();
    Membership *member;
    int reputation = faction_rep(41);
    int blade = character_state()->skill[SKILL_SHORT_BLADE];
    int archery = character_state()->skill[SKILL_ARCHERY];
    int pages;

    guilds_clear();
    faction_add_reputation(41, 30 - reputation);
    character_state()->skill[SKILL_SHORT_BLADE] = character_state()->skill[SKILL_ARCHERY] = 60;
    gfall_hall_enter(851,41);
    click_at(160,55);
    check_expect(possessions_state()->prompt == PROMPT_ASK,"Fighters Guild asks whether to join");
    pages = (notice_lines(possessions_state()->offer, 0, 0, 0) + ASK_LINES - 1) / ASK_LINES;
    while (pages-- > 0) { click_ask(0); }
    member = guild_find_faction(41);
    check_expect(member && member->rank == 0 && strstr(possessions_state()->notice,"Apprentice"),
                 "Fighters Guild welcome names the player's new rank");
    possessions_close();
    if (member) {
        Usable guild_npc = {0};
        df_u32 seed = game_state()->random;
        int tries, named = 0;

        member->rank_time = game_state()->minutes - RANK_MONTH - 1;
        gfall_hall_enter(851,41);
        check_expect(member->rank == 3 && strstr(possessions_state()->notice,"Protector"),
                     "Fighters Guild promotion names the updated rank");
        possessions_close();
        guild_npc.what = 851;
        gfall_talk_used(&guild_npc, MODE_INFO, 0.0f, &g_camera);
        for (tries = 0; tries < 24 && !named; tries++) {
            const TalkWin *talk;
            const FactionDef *guild = faction_def(faction_index(41));
            int row;

            gfall_start_talk();
            talk = talkwin_state();
            for (row = 0; guild && row < talk->answer_count; row++) {
                if (strstr(talk->answer[row], guild->name)) { named = 1; break; }
            }
            possessions_close();
        }
        check_expect(named, "Fighters Guild member greeting names the guild");
        /* A person of the hall with no service: the promotion's box first, then the talk window at once, with no second click on the person (guild_service_dispatch). */
        {
            int plain, clicks;

            for (plain = 1; plain < FACTION_ID_SCAN && guild_service_label(plain); plain++) { }
            member->rank = 0; member->rank_time = game_state()->minutes - RANK_MONTH - 1;
            gfall_hall_enter(plain,41);
            check_expect(possessions_state()->page == VIEW_MESSAGE && member->rank > 0, "guild: a person with no service did not show the promotion's box");
            for (clicks = 0; clicks < MESSAGE_PAGES_MOST && possessions_state()->page == VIEW_MESSAGE; clicks++) { click_at(160,100); }
            check_expect(possessions_state()->page == VIEW_TALK, "guild: the talk window did not open after the promotion's box of a person with no service");
            possessions_close();
        }
        random_seed(seed);
    }
    *guilds_state() = guilds;
    faction_add_reputation(41, reputation - faction_rep(41));
    character_state()->skill[SKILL_SHORT_BLADE] = blade;
    character_state()->skill[SKILL_ARCHERY] = archery;
}

static void check_named_directions(const Camera *cam)
{
    static const int types[] = { BUILDING_LIBRARY, BUILDING_TEMPLE, BUILDING_TAVERN, BUILDING_ARMORER };
    static const struct { int block, record, seed; } armories[] = {
        {27, 0, 16879}, {27, 1, 31237}, {36, 0, 24490}, {44, 0, 2044}
    };
    const TalkWin *window;
    const TownBuilding *buildings;
    int region, index, block, record, count, group;
    float x, z;

    if (!travel_town_here(cam, &region, &index, &x, &z, &block, &record)) {
        check_expect(0, "people: cannot find the town to check its directions");
        return;
    }
    buildings = town_buildings(region, index, &count);
    for (group = 0; group < 4; group++) {
        const TownBuilding *shop = town_building(region, index, armories[group].block, armories[group].record);

        check_expect(shop && shop->type == BUILDING_ARMORER && shop->name_seed == armories[group].seed,
                     "people: the Daggerfall armory lost its MAPPITEM name seed");
    }
    {
        /* The houses for sale: each has a price of five times its largest model's radius. */
        int h, houses, priced;

        houses = priced = 0;
        for (h = 0; h < count; h++) {
            if (buildings[h].type == BUILDING_HOUSE_FOR_SALE) {
                int price;

                houses++;
                price = town_house_price(region, index, buildings[h].block);
                priced += price > 0;
                if (houses <= 3) { printf("house for sale: block %d price %d\n", buildings[h].block, price); }
            }
        }
        check_expect(houses == 0 || priced > 0, "houses: no house for sale of the town has a price");
    }
    window = talkwin_state();
    for (group = 0; group < (int)(sizeof(types) / sizeof(types[0])); group++) {
        int category, i, expected, named, last_distance, answers;
        df_u32 seed = game_state()->random;
        TwItem item;

        category = talk_category(types[group], 0);
        expected = 0;
        for (i = 0; i < count; i++) {
            if (buildings[i].type == types[group]) { expected++; }
        }
        for (i = 0; talkwin_item(i, &item) && item.value != category; i++) { }
        if (!window->categories || i >= window->count) {
            check_expect(0, "people: Daggerfall is missing a requested category in Where is");
            return;
        }
        click_at(20, 73 + 7 * i);
        click_talk(talkwin_button(TB_OKAY));
        check_expect(!window->categories && window->category == category && expected > 0 && window->count == expected + 1,
                     "people: Where is lists all buildings of the requested type in Daggerfall");
        named = 0;
        last_distance = 0;
        for (i = 1; talkwin_item(i, &item); i++) {
            const TalkTopic *topic;

            topic = &window->topic[item.value];
            if (item.text[0] && item.text[0] != '\'' && !strchr(item.text, '%') &&
                topic->category == category && topic->distance >= last_distance) { named++; }
            last_distance = topic->distance;
        }
        check_expect(named == expected, "people: signs in the list are complete and in distance order");
        if (types[group] == BUILDING_ARMORER) {
            char names[4][65];
            int j, distinct = 1;

            for (i = 0; i < 4 && talkwin_item(i + 1, &item); i++) {
                df_copy(names[i], item.text, sizeof(names[i]));
                for (j = 0; j < i; j++) { distinct &= strcmp(names[i], names[j]) != 0; }
            }
            check_expect(i == 4 && distinct, "people: the four Daggerfall armories still share a sign");
        }
        if (talkwin_item(1, &item)) {
            check_expect(window->question_count > 0 && !strcmp(talkwin_key_text(), item.text),
                         "people: the selected destination's full name did not reach the question");
            answers = window->answer_count;
            click_talk(talkwin_button(TB_OKAY));
            check_expect(window->answer_count > answers + 3 && window->asked[answers + 1] &&
                         window->answer[window->answer_count - 1][0],
                         "people: asking for the selected named destination did not log a question and answer");
        }
        click_at(20, 73);
        /* The additional armory query should leave the shared street fixture's rolls alone. */
        if (types[group] == BUILDING_ARMORER) { random_seed(seed); }
    }
}

/* The most rows of a region's map table read here (the largest region has 1833), and how many draws are made for the armourer's bit. */
#define REGION_ROWS_MOST 4096
#define ARMOURER_DRAWS 8

/*
 * Whether a location of the region has a regional row's building: one of its type, or one kept by the row's faction (town_has_building, asked of another town). A temple row is
 * only asked for a temple: the row's faction is the god, and a temple's building may carry its priesthood instead (Eastbridge's temple of Akatosh is the Akatosh Chantry's).
 */
static int location_has(int region, int index, int row)
{
    const TownBuilding *buildings;
    int count, i, key, by_type;

    key = talk_regional_key(row, &by_type);
    if (row < TALK_REGIONAL_TEMPLES) { key = BUILDING_TEMPLE; by_type = 1; }
    buildings = town_buildings(region, index, &count);
    for (i = 0; buildings && i < count; i++) {
        if (by_type ? buildings[i].type == key : buildings[i].faction == key) { return 1; }
    }
    return 0;
}

/* Whether what was said ends by naming the place: " <name>." are its last words (TEXT.RSC 10: "I think they have one in %fcn."). */
static int ends_with_name(const char *said, const char *name)
{
    size_t ls = strlen(said), ln = strlen(name);

    return ln > 0 && ls > ln + 2 && said[ls - 1] == '.' && said[ls - ln - 2] == ' ' && !strncmp(said + ls - ln - 1, name, ln);
}

/*
 * The regional search in Daggerfall (talk_find_regional): every row of the Regional list is asked. When another location of the region has the row's service on the map, the person
 * names a real location of the region that has the bit, and that location's own building list has the building (the map's bits and the towns agree); when none has, the answer names
 * no place (TEXT.RSC 11). The armourer's bit, which FALL.EXE never reads, is checked by the rule's own draws: Daggerfall has armourers, so the list has no such row here.
 */
static void check_regional_search(const Camera *cam)
{
    static df_u32 services[REGION_ROWS_MOST];
    const TalkWin *window;
    df_u32 seed = game_state()->random;
    TwItem item;
    int region, index, block, record, rows, r, k, named, none, row;
    float x, z;

    if (!travel_town_here(cam, &region, &index, &x, &z, &block, &record)) {
        check_expect(0, "regional: cannot find the town to ask from");
        return;
    }
    rows = exterior_table(region, 0, services, REGION_ROWS_MOST);
    check_expect(rows > 0 && rows <= REGION_ROWS_MOST, "regional: the region's map table did not read");
    window = talkwin_state();
    for (r = 0; talkwin_item(r, &item) && item.value != TALK_REGIONAL; r++) { }
    if (!window->categories || r >= window->count) {
        check_expect(0, "regional: Daggerfall's Where is has no Regional category");
        return;
    }
    click_at(20, 73 + 7 * r);
    click_talk(talkwin_button(TB_OKAY));
    check_expect(!window->categories && window->category == TALK_REGIONAL && window->count > 1, "regional: the Regional list did not open with rows");
    named = none = 0;
    for (r = 1; talkwin_item(r, &item); r++) {
        df_u32 bits = talk_regional_services(item.value);
        int elsewhere, px, py, at_region, at_index, type, known, right;

        elsewhere = 0;
        for (k = 0; k < rows; k++) { elsewhere += k != index && (services[k] & bits) != 0; }
        while (r - window->top >= TW_LIST_ROWS) { talkwin_key(TW_KEY_DOWN); }
        click_at(20, 73 + 7 * (r - window->top));
        click_talk(talkwin_button(TB_OKAY));
        /* The location the answer names: one of the region, not this town, with the service's bit; its buildings are then read. */
        right = 0;
        for (k = 0; k < worldmap_locations() && !right; k++) {
            const char *name = worldmap_location_name(k);

            if (!worldmap_location_info(k, &px, &py, &at_region, &at_index, &type, &known) || at_region != region || at_index == index || at_index >= rows) { continue; }
            if ((services[at_index] & bits) != 0 && ends_with_name(window->last, name)) { right = location_has(region, at_index, item.value) ? 2 : 1; }
        }
        if (elsewhere) {
            if (named < 3) { printf("regional: %s: %s\n", item.text, window->last); }
            check_expect(right != 0, "regional: a service another location of the region has was not answered with such a location's name");
            check_expect(right != 1, "regional: the location named has the map's bit but no such building");
            named++;
        } else {
            check_expect(!right && window->last[0] && !strstr(window->last, "they have one"), "regional: a service no other location has was answered with a place");
            none++;
        }
    }
    printf("regional: %d rows named a place of region %d, %d had none\n", named, region, none);
    check_expect(named > 0, "regional: no row of Daggerfall's Regional list named a place");
    /* The armourer's row, by the rule over the same table: each draw is a location with an armourer. */
    for (row = 0; row < TALK_REGIONAL_ROWS && talk_regional_services(row) != MAP_SERVICE_ARMOUR; row++) { }
    check_expect(row < TALK_REGIONAL_ROWS, "regional: no row asks for the armourer's bit");
    for (k = 0; k < ARMOURER_DRAWS && row < TALK_REGIONAL_ROWS; k++) {
        int pick = talk_regional_pick(row, services, rows, -1);

        check_expect(pick >= 0 && location_has(region, pick, row), "regional: a location drawn by the armourer's bit has no armourer");
    }
    /* Back to the categories, the town's own buildings read again, and the shared street fixture's rolls left alone. */
    talkwin_key(TW_KEY_ESC);
    town_buildings(region, index, &k);
    random_seed(seed);
}

static int route_climate(int x, int y) { return g_climate ? g_climate : (y >= x ? 223 : 228); }
void check_journey(void)
{
    TravelHooks hooks;
    JourneyPlan trip;
    mem_zero(&hooks,sizeof(hooks)); hooks.climate = route_climate; travel_install(&hooks);
    g_climate = 228;
    journey_plan(0,0,12,0,0,0,0,0,&trip);
    check_expect(trip.minutes == 1488 && trip.hours == 25 && trip.cost == 10,
                 "original woodland walking takes 124 minutes per pixel and five gold per inn night plus five");
    journey_plan(0,0,12,0,1,0,0,0,&trip);
    check_expect(trip.minutes == 744 && trip.hours == 13 && trip.cost == 5,
                 "reckless travel halves the estimate before calculating inn charges");
    journey_plan(0,0,12,0,0,1,0,0,&trip);
    check_expect(trip.minutes == 1740 && !trip.cost,"camping applies the original 300/256 multiplier to each route pixel");
    journey_plan(0,0,1,0,0,0,0,1,&trip);
    check_expect(trip.minutes == 62,"a horse halves the transport factor before the terrain multiplication");
    journey_plan(0,0,1,0,0,0,0,2,&trip);
    check_expect(trip.minutes == 92,"a cart retains the original intermediate integer truncation");
    g_climate = 223;
    journey_plan(0,0,24,0,0,0,1,0,&trip);
    check_expect(trip.minutes == 1224 && trip.sea_pixels == 24 && trip.cost == 55,
                 "ship time is 51 minutes per sea pixel and the fare counts sea pixels, not elapsed hours");
    journey_plan(0,0,24,0,0,1,0,0,&trip);
    check_expect(trip.minutes == 7152 && !trip.cost,"without a ship, sea travel uses 255 minutes before the camping multiplier");
    g_climate = 0;
    journey_plan(0,0,2,2,0,0,0,0,&trip);
    check_expect(trip.minutes == 248 && !trip.sea_pixels,"the original strict-greater route step preserves its diagonal endpoint quirk");
    mem_zero(&hooks,sizeof(hooks)); travel_install(&hooks);
}
static void map_emit(void *ctx, const AutomapCorner *corner, int n, df_u32 rgb)
{
    (void)ctx; (void)corner; (void)n; (void)rgb;
}
static void recall(const char *answer)
{
    PlayIn input;
    magic_apply(94,-1,-1,10,1);
    mem_zero(&input,sizeof(input));
    for (; *answer; answer++) { input.ch = *answer; possessions_frame(&input); }
    input.ch = 13; possessions_frame(&input);
}
static int change(void)
{
    float x, y, z;
    if (!seam_open_place(0,1,&x,&y,&z)) { fprintf(stderr,"world change: %s\n",seam_error()); return 0; }
    if (!seam_land(&g_camera,0,1)) { fprintf(stderr,"world landing: %s\n",seam_error()); return 0; }
    seam_creatures(&g_camera); return 1;
}

/* For the suites split from this one (check_streetlife.c): the world's camera, and a place change made good. */
Camera *check_world_camera(void) { return &g_camera; }
int check_world_change(void) { return change(); }
static const Usable *passage(int what)
{
    Scene *scene;
    int i;
    scene = &seam_level()->scene;
    for (i = 0; i < scene->nusables; i++) {
        if (scene->usables[i].kind == USE_PASSAGE && scene->usables[i].what == what && scene->usables[i].reach > 0) { return &scene->usables[i]; }
    }
    return 0;
}

/* How far before an exit the check stands, and the report's own place in Wayrest's palace (location 50033): the camera's point and its yaw and pitch in degrees. */
#define EXIT_STAND_BACK 64.0f
#define CASTLE_WAYREST 50033
#define WAYREST_STUCK_X 1466.0f
#define WAYREST_STUCK_Y 68.0f
#define WAYREST_STUCK_Z 1216.0f
#define WAYREST_STUCK_YAW 136.0f
#define WAYREST_STUCK_PITCH (-9.0f)
/* The spares alone are four: a castle's markers must add to them. */
#define PILE_PICTURES_AT_LEAST 4
static void check_castle_entry(void)
{
    /* Main dungeon doors measured in their exterior town's frame. */
    static const struct { int region, outside, castle, hour; float x, z; } cases[] = {
        {17, 50026, 50027, 12, 21504, 26535},
        {23, 50028, 50029,  0, 18215, 21376},
        {20, 50032, 50033,  0, 18368, 17408}
    };
    int i;

    for (i = 0; i < (int)(sizeof(cases)/sizeof(cases[0])); i++) {
        int town, px, py, region, index, ox, oz;
        double wx, wz, x0, z0;
        const int pixel = STREAM_CHUNK * WORLDMAP_BLOCKS;
        const Scene *scene;
        const Usable *door;
        Camera aim;
        UseHit hit;
        df_u32 minute;

        town = dungeon_outside(cases[i].region, cases[i].outside);
        if (town < 0 || !travel_go_to_town(cases[i].region,town) || !change() ||
            !worldmap_pixel_of(cases[i].region,town,&px,&py) ||
            !wild_location_at((px+0.5)*pixel,(WORLDMAP_H-py-0.5)*pixel,&region,&index,&x0,&z0) ||
            region != cases[i].region || index != town) {
            check_expect(0,"castle: open its real exterior city");
            continue;
        }
        wx = x0+cases[i].x; wz = z0+cases[i].z;
        stream_origin(&ox,&oz);
        move_place((float)(wx-ox*STREAM_CHUNK),wild_ground(wx,wz)+WALK_EYE,(float)(wz-oz*STREAM_CHUNK),0);
        move_camera(&g_camera);
        seam_world_step(&g_camera,0);
        scene = &seam_level()->scene;
        door = travel_nearest_passage(scene,DOOR_DUNGEON,g_camera.x,g_camera.z);
        if (!door) {
            check_expect(0,"castle: the streamed entrance is present");
            continue;
        }
        camera_set(&aim,door->cx+48*door->nx,door->cy,door->cz+48*door->nz,
                   df_atan2(-door->nx,-door->nz),0);
        check_expect(interact_aim(scene,&aim,&hit) && hit.usable >= 0 && &scene->usables[hit.usable] == door,
                     "castle: the front door is within use reach");
        minute = (df_u32)cases[i].hour * 60u;
        state_pass_minutes((minute+MINUTES_PER_DAY-game_state()->minutes%MINUTES_PER_DAY)%MINUTES_PER_DAY);
        check_expect(!gfall_building_bash(door),"castle entrances do not use street building locks");
        check_expect(test_passage(door) && play_travel_asked() && change() &&
                     world_where()->where.kind == WHERE_DUNGEON && travel_place_data()->location_id == cases[i].castle,
                     "castle: using the front door enters its dungeon regardless of the hour");
        /* The castles are the largest places loaded whole. Past the texture cache's table the game ended with "texture count" at the door (VM, 2026-11-28: 699 pictures against 512), and
         * creatures past FOES stood as pictures nothing could hit (Sentinel's 166 against 128). */
        check_expect(seam_level()->nimages <= TEXCACHE_PICTURES, "GFALL's world suite: a castle's pictures within TEXCACHE_PICTURES");
        check_expect(seam_level()->scene.nentities <= FOES && dungeon_count() <= FOES, "GFALL's world suite: a castle's creatures within FOES");
        /* The creatures' action sheets are not read at the door (every kind's at once were most of a castle's memory): they wait for a creature of the kind to come near. */
        check_expect(seam_action_art_pending() > 0, "GFALL's world suite: a castle's action sheets wait at the door");
        /* A castle has some thirty treasure markers, which would draw nearly all twenty pictures: its pile pictures stay under their share of the card, and it still has several. */
        check_expect(seam_pile_card_bytes() <= HOLD_PILE_CARD_BYTES && seam_pile_pictures() > PILE_PICTURES_AT_LEAST, "GFALL's world suite: a castle's pile pictures within their share of the card");
        {
            /* The ways out answer the use key (VM, 2026-11-29, Wayrest's palace: "I can't get out"): standing before each exit and looking at it, the ray takes that exit, not an action
             * record whose model's box happens to hold the player (one of reach 0 in Wayrest's and Daggerfall's, a hollow model's of reach 128 in Sentinel's). */
            const Scene *inside = &seam_level()->scene;
            int q, exits = 0, deaf = 0;

            for (q = 0; q < inside->nusables; q++) {
                const Usable *out = &inside->usables[q];

                if (out->kind != USE_PASSAGE || out->what != DOOR_EXIT || out->reach <= 0) { continue; }
                exits++;
                camera_set(&aim,out->cx+EXIT_STAND_BACK*out->nx,out->cy,out->cz+EXIT_STAND_BACK*out->nz,df_atan2(-out->nx,-out->nz),0);
                if (!interact_aim(inside,&aim,&hit) || hit.usable != q) { deaf++; }
            }
            check_expect(exits > 0 && !deaf, "castle: an exit in front of the player does not answer the use key");
        }
        if (cases[i].castle == CASTLE_WAYREST) {
            /* The very spot and look of the report. */
            const Scene *inside = &seam_level()->scene;

            camera_set(&aim,WAYREST_STUCK_X,WAYREST_STUCK_Y,WAYREST_STUCK_Z,WAYREST_STUCK_YAW*(DF_TAU/360.0f),WAYREST_STUCK_PITCH*(DF_TAU/360.0f));
            check_expect(interact_aim(inside,&aim,&hit) && hit.usable >= 0 && inside->usables[hit.usable].kind == USE_PASSAGE && inside->usables[hit.usable].what == DOOR_EXIT,
                         "castle: Wayrest's exit does not answer from where the player stood");
        }
        door = passage(DOOR_EXIT);
        check_expect(door && test_passage(door) && play_travel_asked() && change() &&
                     world_where()->where.kind == WHERE_WORLD,
                     "castle: the exit returns to the city");
    }
}

/*
 * A dungeon whose start marker stands lower over its floor than our eye is over the feet (one of 126 found by a sweep of all 4,232, 2026-11-29): the player arrives on the floor and on
 * the ground. Before, the feet came out under the floor and the body hung there, not grounded, until the first step.
 */
#define SUNK_START_REGION 0
#define SUNK_START_INDEX 34
/* Frames stood still before the body is asked whether it is on the ground. */
#define SUNK_START_FRAMES 30
static void check_sunk_start(void)
{
    MoveIn idle = {0};
    const Scene *scene;
    float feet, floor;
    int i;

    check_expect(travel_go_into_dungeon(SUNK_START_REGION, SUNK_START_INDEX, 0) && change() && world_where()->where.kind == WHERE_DUNGEON,
                 "sunk start: the dungeon did not open");
    if (world_where()->where.kind != WHERE_DUNGEON) { return; }
    scene = &seam_level()->scene;
    feet = move_body()->feet[1];
    check_expect(collide_floor_at(scene, move_body()->feet[0], move_body()->feet[2], feet + WALK_EYE, feet - WALK_STEP, &floor) && floor <= feet + 0.5f,
                 "sunk start: the player arrived with the feet under the floor");
    idle.region = STEER_CENTRE; idle.dt = 0.05f;
    for (i = 0; i < SUNK_START_FRAMES; i++) { move_frame(scene, &idle); }
    check_expect(move_body()->grounded, "sunk start: the player arrived hanging, not on the ground");
}

/* Dungeons the test looks through for Privateer's Hold, which has quest markers. */
#define CURSE_ARRIVAL_REFS 5000
/*
 * The cursed player's way into a dungeon (the crypt of the vampire's start, travel_go_into_dungeon): the arrival is on the quest marker nearest the dungeon's start marker when it has
 * one (player_to_nearest_marker). It was built for a streamed dungeon alone, and dungeons load whole.
 */
static void check_curse_arrival(void)
{
    static DunRef refs[CURSE_ARRIVAL_REFS];
    const World *world;
    float sx, sy, sz, yaw, pitch, mx, my, mz, d, best = 0.0f, bx = 0.0f, bz = 0.0f;
    int n, i, found = 0;

    n = dungeon_list(refs, CURSE_ARRIVAL_REFS);
    for (i = 0; i < n && strcmp(refs[i].name, "Privateer's Hold"); i++) { }
    check_expect(i < n && travel_go_into_dungeon(refs[i].region, refs[i].index, 1) && change() && world_where()->where.kind == WHERE_DUNGEON,
                 "curse arrival: Privateer's Hold did not open");
    if (i == n || world_where()->where.kind != WHERE_DUNGEON) { return; }
    world = travel_whole_world();
    world_start(world, &sx, &sy, &sz, &yaw, &pitch);
    for (n = 0; world && world_dungeon_marker(world, QUEST_MARKER_PERSON, n, &mx, &my, &mz); n++) {
        d = (mx - sx) * (mx - sx) + (mz - sz) * (mz - sz);
        if (!found || d < best) { best = d; bx = mx; bz = mz; found = 1; }
    }
    check_expect(found, "curse arrival: the hold has no quest marker to arrive on");
    check_expect(!found || (df_absf(move_body()->feet[0] - bx) < 1.0f && df_absf(move_body()->feet[2] - bz) < 1.0f),
                 "curse arrival: the player did not arrive on the quest marker nearest the start");
}

static void map_key(int key)
{
    PlayIn input;
    mem_zero(&input,sizeof(input));
    input.ch = key;
    input.key = key >= 'a' && key <= 'z' ? key - 'a' + 'A' : key;
    maps_frame(&input);
}
static void map_click(int x, int y)
{
    PlayIn input;
    mem_zero(&input,sizeof(input)); input.on_picture = 1; input.cx = x; input.cy = y;
    input.mouse_pressed = input.mouse_held = 1; maps_frame(&input);
}
static void map_step(float dt)
{
    PlayIn input;
    mem_zero(&input,sizeof(input)); input.dt = dt; maps_frame(&input);
}
static void map_picture(const char *name)
{
    const df_u8 *pixels, *palette;
    FILE *file;
    int i;
    seam_present(); pixels = seam_screen(&palette);
    file = fopen(name,"wb");
    if (file && pixels) { fprintf(file,"P6\n320 200\n255\n"); for (i = 0; i < 64000; i++) { fwrite(palette+pixels[i]*3,1,3,file); } }
    if (file) { fclose(file); }
}
/*
 * No travel with a creature about (2026-12-05, a playtest: the travel map opened while the player was chased, and a trip chosen locked the game). FALL.EXE's travel map does not open
 * while a creature of any side is alive about (travel_map_open), and says its own line (TRAVEL_FOES_TEXT). A creature let out keeps the map shut; with it gone the map opens, a trip to
 * Daggerfall is chosen and begun, and a creature that comes before the count ends refuses it: the map closes with the line, no time passed and no travel asked. The map stayed open
 * on its finished count, asking again every frame with the world stopped behind it.
 */
#define FOES_TRIP_STEPS_MOST 100
static void travel_with_foes(void)
{
    const df_u8 *mask;
    const char *name;
    /* The game's dice as they were: the suites after this one are run on them. */
    df_u32 stream = game_state()->random, before, size;
    int foe, i;

    gfall_release_soul(ENEMY_RAT);
    foe = dungeon_last_added();
    check_expect(foe >= 0 && dungeon_alive() && !maps_open(1) && !strcmp(message_line(), TRAVEL_FOES_TEXT),
                 "travel with foes: the travel map opened with a creature about, or did not say why");
    if (foe >= 0) { dungeon_remove(foe); encounter_update(&seam_level()->scene, &g_camera); }
    ailments_cure(-1,0); ailments_cure(-1,1);
    character_state()->health = character_state()->max_health; before = game_state()->minutes;
    check_expect(!dungeon_alive() && maps_open(1), "travel with foes: the travel map did not open with no creature about");
    if (!maps_up()) { random_seed(stream); return; }
    mask = vfs_read("TRAV0I01.IMG", &size);
    if (mask && size == CANVAS_BYTES) {
        for (i = 0; i < 172 * CANVAS_W && mask[i] != 128 + 17; i++) { }
        if (i < 172 * CANVAS_W) { map_click(i % CANVAS_W, i / CANVAS_W); }
    }
    map_click(10,179);
    for (name = "daggerfall"; *name; name++) { map_key(*name); }
    map_key(13); map_step(2);
    map_click(110,116); map_click(240,102);
    gfall_release_soul(ENEMY_RAT);
    foe = dungeon_last_added();
    for (i = 0; maps_up() && i < FOES_TRIP_STEPS_MOST; i++) { map_step(1); }
    check_expect(foe >= 0 && !maps_up() && !play_travel_asked() && game_state()->minutes == before && !strcmp(message_line(), TRAVEL_FOES_TEXT),
                 "travel with foes: a trip refused at the count's end left the map up (the game locked), or travelled, or passed time");
    if (maps_up()) { maps_close(); }
    if (foe >= 0) { dungeon_remove(foe); encounter_update(&seam_level()->scene, &g_camera); }
    random_seed(stream);
}
/*
 * Souls let out past the open sky's room (2026-12-05): each one it has no room for among its ENCOUNTERS is not made. One left out of them was never let go past the leash, nor
 * saved, nor retired: thirteen rats of an earlier test stood round the player for good, and with them no map to travel by. ORPHAN_RELEASES are let out, each one made slain at once
 * (a corpse keeps its place among the ENCOUNTERS until the player leaves it, as the earlier test's did, and stands in nobody's way): none is left out of the open sky's own, dead or
 * alive.
 */
#define ORPHAN_RELEASES (ENCOUNTERS + 4)
#define ORPHAN_KILL 100000
static void no_orphans(void)
{
    const Scene *scene = &seam_level()->scene;
    df_u32 stream = game_state()->random;
    int k, made = 0, orphans = 0;

    for (k = 0; k < ORPHAN_RELEASES; k++) {
        int n;

        gfall_release_soul(ENEMY_RAT);
        n = dungeon_last_added();
        if (n >= 0 && dungeon_entity(n)->live && !dungeon_entity(n)->dead) { made++; dg_hit_foe(scene, n, ORPHAN_KILL, 0.0f); }
    }
    for (k = 0; k < dungeon_count(); k++) {
        Entity *e = dungeon_entity(k);

        if (e && e->live && people_index(e) < 0 && !encounter_outdoor_actor(e)) { orphans++; }
    }
    printf("orphans: %d souls let out, %d made, %d left out of the open sky's own\n", ORPHAN_RELEASES, made, orphans);
    check_expect(made > 0 && !orphans, "orphans: a soul let out past the open sky's room was made and left out of it, never to go");
    for (k = dungeon_count() - 1; k >= 0; k--) { Entity *e = dungeon_entity(k); if (e && e->live && people_index(e) < 0) { dungeon_remove(k); } }
    encounter_update(scene, &g_camera);
    random_seed(stream);
}
static void maps_and_trip(void)
{
    static df_u8 before_find[CANVAS_BYTES];
    const df_u8 *mask, *pixels;
    const char *name;
    df_u32 before, size;
    int i;

    check_expect(maps_open(1),"the classic travel map opens outside with GFALL's discovery and money callbacks");
    mask = vfs_read("TRAV0I01.IMG", &size);
    if (mask && size == CANVAS_BYTES) {
        for (i = 0; i < 172 * CANVAS_W && mask[i] != 128 + 17; i++) { }
        if (i < 172 * CANVAS_W) { map_click(i % CANVAS_W, i / CANVAS_W); }
    }
    check_expect(travelmap_region() == 17,"Find fixture opens the Daggerfall province map");
    map_click(10,179);
    for (name = "dagger"; *name; name++) { map_key(*name); }
    map_picture("build/gfall-travel-find.ppm");
    map_key(27);
    check_expect(travelmap_region() == 17,"Escape closes Find back to the province it covered");
    map_click(297,181);
    travelmap_compose();
    mem_copy(before_find,travelmap_pixels(),CANVAS_BYTES);
    map_click(10,179);
    travelmap_compose();
    pixels = travelmap_pixels();
    check_expect(travelmap_region() == -1 && !memcmp(before_find,pixels,78 * CANVAS_W) &&
                 !memcmp(before_find + 122 * CANVAS_W,pixels + 122 * CANVAS_W,(CANVAS_H - 122) * CANVAS_W) &&
                 memcmp(before_find + 88 * CANVAS_W + 16,pixels + 88 * CANVAS_W + 16,288),
                 "Find draws parchment in the centre and keeps the world map visible when opened after leaving a province");
    mem_copy(before_find,pixels,CANVAS_BYTES);
    map_key('d'); travelmap_compose();
    check_expect(memcmp(before_find + 93 * CANVAS_W,travelmap_pixels() + 93 * CANVAS_W,8 * CANVAS_W),
                 "typing a letter changes the parchment's input line");
    map_key(8); travelmap_compose();
    check_expect(!memcmp(before_find,travelmap_pixels(),CANVAS_BYTES),"Backspace returns Find to its empty prompt");
    for (name = "daggerfall"; *name; name++) { map_key(*name); }
    map_key(13); map_step(2); map_picture("build/gfall-travel-question.ppm");
    map_click(110,116); map_click(200,86); map_click(200,54);
    map_picture("build/gfall-travel-options.ppm");
    ailments_cure(-1,0); ailments_cure(-1,1);
    character_state()->health = character_state()->max_health; before = game_state()->minutes;
    {
        AilmentInfo *a;
        a = &magic_state()->ailment[0]; mem_zero(a,sizeof(*a));
        a->active = 1; a->id = 0; a->target = magic_key(-1); a->delay = 10;
        map_click(240,102); map_step(2);
        check_expect(maps_up() && !play_travel_asked() && game_state()->minutes == before,
                     "a latent ordinary disease asks for confirmation before journey time passes");
        map_picture("build/gfall-travel-warning.ppm"); map_click(200,116);
        check_expect(game_state()->minutes == before,"declining the illness warning preserves time and travel options");
        ailments_cure(-1,0);
    }
    map_click(240,102);
    for (i = 0; maps_up() && i < 100; i++) { map_step(1); }
    check_expect(!maps_up() && play_travel_asked() && game_state()->minutes > before,
                 "Find, confirmation, options and Begin execute an original-rules journey and advance game time");
    if (change()) {
        double wx, wz, x0, z0;
        float mx = 0, mz = 0;
        int region, index;

        stream_world(g_camera.x, g_camera.z, &wx, &wz);
        check_expect(wild_location_at(wx, wz, &region, &index, &x0, &z0) && region == 17 &&
                     town_nearest_street_marker(region, index, (float)(wx - x0), (float)(wz - z0), &mx, &mz) &&
                     check_near((float)(wx - x0), mx, 0.1f) && check_near((float)(wz - z0), mz, 0.1f),
                     "a travel-map journey to Daggerfall lands on a city gate marker");
    } else { check_expect(0, "a travel-map journey reaches the chosen streamed town"); }
}

static void check_south_gate_arrival(void)
{
    double wx, wz, x0, z0, x1, z1;
    float mx, mz;
    int blocks, climate, type, ox, oz;
    const PlaceWhere where = world_where()->where;

    stream_world(g_camera.x, g_camera.z, &wx, &wz);
    if (!wild_town(wx, wz, &x0, &z0, &x1, &z1, &blocks, &climate, &type) ||
        !town_release_marker(where.region, where.index, 0, &mx, &mz)) {
        check_expect(0, "Daggerfall has a south gate marker to approach");
        return;
    }
    stream_origin(&ox, &oz);
    move_place((float)((x0 + x1) * 0.5 - (double)ox * STREAM_CHUNK), g_camera.y,
               (float)(z0 - (double)(oz + 2) * STREAM_CHUNK), 0);
    if (!travel_go(where.region, where.index) || !change()) {
        check_expect(0, "travel to Daggerfall from the south");
        return;
    }
    stream_world(g_camera.x, g_camera.z, &wx, &wz);
    check_expect(check_near((float)(wx - x0), mx, 0.1f) && check_near((float)(wz - z0), mz, 0.1f) && !move_yaw(),
                 "a southern departure selects Daggerfall's south gate and faces into the city");
}
/* A page's art is kept while the page is up (apps/gfall/screen/possessions.c): a repaint from what was kept gives the same picture as the first, the paper doll kept between repaints still
 * follows what is worn, and the art is read again after another page took the screen. */
#define PAGE_ART_REPAINTS 3
static void check_page_art(void)
{
    static df_u8 first[CANVAS_BYTES], worn[CANVAS_BYTES];
    extern Possessions possessions_view;
    df_u32 item;
    int k, slot;

    if (!possessions_open(VIEW_INVENTORY,0)) { check_expect(0, "page art: the inventory did not open"); return; }
    seam_present();
    memcpy(first, gfall_screen_pixels(), CANVAS_BYTES);
    for (k = 0; k < PAGE_ART_REPAINTS; k++) {
        possessions_view.revision++; seam_present();
        check_expect(!memcmp(first, gfall_screen_pixels(), CANVAS_BYTES), "page art: a repaint from the kept art differs from the first");
    }
    /* Something worn comes off: the doll must change, and come back when it is worn again. */
    for (slot = EQUIP_SLOTS-1; slot >= 0 && !game_state()->equipped[slot]; slot--) { }
    if (slot >= 0) {
        item = game_state()->equipped[slot];
        check_expect(state_equip(slot,0), "page art: the worn item did not come off");
        possessions_view.revision++; seam_present();
        memcpy(worn, gfall_screen_pixels(), CANVAS_BYTES);
        check_expect(memcmp(first, worn, CANVAS_BYTES), "page art: the kept doll did not follow an item taken off");
        check_expect(state_equip(slot,item), "page art: the item did not go back on");
        possessions_view.revision++; seam_present();
        check_expect(!memcmp(first, gfall_screen_pixels(), CANVAS_BYTES), "page art: the doll with the item back on differs from the first");
    }
    possessions_close(); seam_present();
    if (possessions_open(VIEW_SHEET,0)) { seam_present(); possessions_close(); seam_present(); }
    check_expect(possessions_open(VIEW_INVENTORY,0), "page art: the inventory did not open again");
    seam_present();
    check_expect(!memcmp(first, gfall_screen_pixels(), CANVAS_BYTES), "page art: the inventory read again after another page differs from the first");
    possessions_close(); seam_present();
}

static void walk_across_origin(void)
{
    MissileInfo *missile;
    double x, z, after_x, after_z;
    int ox, oz, nx, nz;
    stream_world(g_camera.x,g_camera.z,&x,&z); stream_origin(&ox,&oz);
    recall("anchor");
    move_place(g_camera.x+32*STREAM_CHUNK,g_camera.y,g_camera.z,0); move_camera(&g_camera);
    missile = &magic_state()->missile[0]; mem_zero(missile,sizeof(*missile));
    missile->live = 1; missile->x = g_camera.x; missile->z = g_camera.z;
    seam_world_step(&g_camera,0.05f); stream_origin(&nx,&nz);
    stream_world(g_camera.x,g_camera.z,&after_x,&after_z);
    check_expect(nx != ox && check_near((float)(after_x-x),32*STREAM_CHUNK,0.1f) &&
                 check_near((float)(after_z-z),0,0.1f) && check_near(move_body()->feet[0],g_camera.x,0.1f) &&
                 check_near(missile->x,g_camera.x,0.1f) && check_near(game_state()->x,g_camera.x,0.1f),
                 "a real stream-origin move keeps the camera, walking body, saved pose and spell missile in one frame");
    mem_zero(missile,sizeof(*missile));
    recall("recall");
    check_expect(play_travel_asked() && change(),"Recall reopens an outdoor anchor saved under an earlier stream origin");
    stream_world(g_camera.x,g_camera.z,&after_x,&after_z);
    check_expect(check_near((float)(after_x-x),0,0.1f) && check_near((float)(after_z-z),0,0.1f),
                 "an outdoor Recall anchor names a world position, not the current origin's local coordinates");
}
/* Heaps laid in a ring round the player, each in a ground cell of its own (ground.c keys a heap by a 64-unit cell), within the range heaps are shown in (320). */
#define HEAPS_TEST 10
#define HEAPS_TEST_RING 200.0f
#define HEAPS_TEST_RISE 8.0f
#define HEAPS_TEST_RISE_MOST 32.0f
/* The picture the dropped pile was given, for the checks that it is kept. */
static int g_dropped_picture;
static void drop_outside(void)
{
    Camera aim;
    df_u32 container, item;
    float x, y, z;
    container = ground_container(g_camera.x,move_body()->feet[1],g_camera.z+8);
    item = item_create(container,3,0,1); g_dropped = container;
    check_expect(item && ground_position(object_at(container),&x,&y,&z),"an outdoor drop records its map pixel and a small position within it");
    seam_creatures(&g_camera);
    aim = g_camera; aim.yaw = 0; aim.pitch = df_atan2(y+12-g_camera.y,8);
    check_expect(activate(&seam_level()->scene,&aim,MODE_GRAB,0,0,1,160,100) &&
                 possessions_state()->page == VIEW_INVENTORY && possessions_state()->remote == container,
                 "an outdoor pile is drawn through spawn and opens the actual item container when pointed at");
    possessions_close();
}
/* The class folk (docs/entities.md, Class folk): talk like anyone; struck, they turn into the creature of their class where they stand, hostile, alone (in peace nothing noted, no watch); killed,
 * murder, the folk in sight turn and the watch comes. A guard of the street struck fights back alone (docs/game-events.md 8.4). */
static void folk_checks(void)
{
    Scene *sc;
    StrikeInfo strike;
    Camera swing;
    Entity *folk;
    int pi, cls;

    cmd_run("goto Daggerfall"); change();
    state_pass_minutes((df_u32)((12*60 + 1440 - (int)(game_state()->minutes % 1440u)) % 1440));
    sc = &seam_level()->scene;
    people_fill(&g_camera);
    folk = 0;
    for (pi = 0; pi < PEOPLE_MAX && !folk; pi++) {
        Entity *cand = people_at(pi);

        if (people_is_folk(cand) && dungeon_index(cand) < 0) { folk = cand; }
    }
    check_expect(folk != 0, "folk: none of the street's people is a class folk");
    if (!folk) { return; }
    cls = people_folk_class(folk);
    /* An arrow's ray finds a pedestrian in its way (anything that hurts counts, not only a swing). */
    {
        float from[3], dir[3], along = -1.0f;
        int person;

        from[0] = folk->x; from[1] = folk->y + 40.0f; from[2] = folk->z - 300.0f; dir[0] = 0.0f; dir[1] = 0.0f; dir[2] = 1.0f;
        person = dungeon_street_ray(from, dir, 400.0f, 24.0f, &along);
        check_expect(person >= 0 && people_at(person) == folk && along > 200.0f && along < 320.0f, "folk: an arrow's ray did not find the pedestrian in its way");
    }
    camera_set(&swing, folk->x, folk->y + entity_height(folk) * 0.5f, folk->z - 40, 0, 0);
    strike.item = 0; strike.hand = 0; strike.bow = 0; strike.hit = 1; strike.damage = 5;
    law_state()->crime = 0;
    seed_stream_begin(0);
    dungeon_strike(sc, &swing, &strike);
    seed_stream_end();
    check_expect(dungeon_index(folk) >= 0 && people_hostile(folk) && dungeon_kind(dungeon_index(folk)) == ENEMY_FIRST_CLASS + cls,
                 "folk: a struck class folk did not turn into the creature of its class, hostile");
    /* In peace an assault turns only the one struck (docs/game-events.md 8.4): nothing noted, no watch, nobody runs. */
    check_expect(law_state()->crime == 0 && dungeon_guards() == 0 && guards_timer() < 0.0f, "folk: an assault in peace noted a crime or called the watch");
    {
        int fleeing = 0;

        for (pi = 0; pi < PEOPLE_MAX; pi++) { fleeing += people_fleeing(people_at(pi)); }
        check_expect(!fleeing, "folk: an assault in peace sent the street running");
    }
    check_expect(dungeon_health(dungeon_index(folk)) > 1, "folk: a turned class folk has no health of its own");
    /* A burst turns the folk it catches, and the spell then reaches them as creatures. */
    {
        Entity *other = 0;

        for (pi = 0; pi < PEOPLE_MAX && !other; pi++) {
            Entity *cand = people_at(pi);

            if (people_is_folk(cand) && dungeon_index(cand) < 0) { other = cand; }
        }
        if (other) {
            dungeon_street_area(other->x, other->y, other->z, 100.0f);
            check_expect(dungeon_index(other) >= 0 && people_hostile(other), "folk: a burst did not turn the folk it caught");
        }
    }
    /* Killed: murder, the body laid. A killing (8.4) turns the class folk in sight, here one at the player's eye, and not one far off; and the watch comes. */
    {
        Camera view;
        Entity *near = 0, *far = 0;

        move_camera(&view);
        for (pi = 0; pi < PEOPLE_MAX; pi++) {
            Entity *cand = people_at(pi);

            if (!people_is_folk(cand) || dungeon_index(cand) >= 0) { continue; }
            if (!near) { near = cand; } else if (!far) { far = cand; }
        }
        check_expect(near && far, "folk: two more class folk are needed for the killing");
        if (near) { near->x = view.x + 0.5f * df_sin(view.yaw); near->y = view.y - 40.0f; near->z = view.z + 0.5f * df_cos(view.yaw); }
        /* Far: past the sight of a killing and the summons' reach (FOE_ACTIVE_RANGE), short of where the street recycles a slot (PEOPLE_RECYCLE), which a guard made would take. */
        if (far) { far->x = view.x + (FOE_ACTIVE_RANGE + PEOPLE_RECYCLE) * 0.5f; far->z = view.z; }
        dungeon_enchant_damage(dungeon_index(folk), 100000, -1);
        dungeon_step(sc, &swing, 0.05f);
        check_expect(law_state()->crime == CRIME_MURDER, "folk: killing a class folk seen was not murder");
        check_expect(dungeon_guards() > 0, "folk: a killing seen did not call the watch");
        check_expect(near && dungeon_index(near) >= 0 && people_hostile(near) && dungeon_kind(dungeon_index(near)) == ENEMY_FIRST_CLASS + people_folk_class(near),
                     "folk: a class folk in sight of a killing did not turn into its class");
        check_expect(far && dungeon_index(far) < 0 && !people_hostile(far), "folk: a class folk far from a killing turned");
    }
    guards_dismiss();
    guards_reset();
    law_state()->crime = 0;
    /* A guard of the street struck in peace (8.4) becomes the watch's fighter and fights alone: the assault is noted, the guard being the law, and nobody is called. */
    {
        Camera view;
        Entity *guard;
        int slot, foe;

        move_camera(&view);
        slot = people_spawn_guard(&view);
        check_expect(slot >= 0, "street guard: no guard to strike");
        if (slot >= 0) {
            guard = people_at(slot);
            camera_set(&swing, guard->x, guard->y + entity_height(guard) * 0.5f, guard->z - 40, 0, 0);
            dungeon_strike(sc, &swing, &strike);
            foe = dungeon_index(guard);
            check_expect(foe >= 0 && people_hostile(guard) && dungeon_kind(foe) == ENEMY_CITY_WATCH && dungeon_guards() == 1,
                         "street guard: a guard struck did not fight back alone as the watch");
            check_expect(law_state()->crime == CRIME_ASSAULT && guards_timer() < 0.0f, "street guard: striking a guard was not an assault, or it called the watch");
        }
    }
    /* What the watch and the crime left must not reach the next checks. */
    guards_dismiss();
    guards_reset();
    law_state()->crime = 0;
}

/* Frames the street save check gives the loaded street to take its fighters (STREET_RESUME_SECONDS at a twentieth a frame). */
/* The street's fighters at a save: the health each has lost, the wounded guard's count before it gives up (between a creature's fresh FOE_GIVE_UP and the watch's whole
 * WATCH_GIVE_UP, so neither passes for it), and how far from where it stood one may be put back (the search for floor's ring, and a step). */
#define STREET_SAVE_WOUND 3
#define STREET_SAVE_GIVE_UP 450
#define STREET_SAVE_SLACK (ENC_AT_OUTER + 64.0f)
#define PURSUIT_TEST_FRAMES 200
static void street_checks(void)
{
    static float citizen_position[PEOPLE_MAX][3];
    static int citizen[PEOPLE_MAX];
    Scene *sc;
    StrikeInfo strike;
    Camera swing, view;
    Entity *victim, *fallen, *onlooker;
    int pi, converted, placed;

    cmd_run("goto Daggerfall"); change();
    state_pass_minutes((df_u32)((12*60 + 1440 - (int)(game_state()->minutes % 1440u)) % 1440));
    sc = &seam_level()->scene;
    people_fill(&g_camera);
    /* The gate's own cells outside the walls are no one's any more: stand among the people (beside the first citizen) to be seen. */
    {
        int c;

        for (c = 0; c < PEOPLE_MAX; c++) {
            Entity *cand = people_at(c);

            if (people_is_citizen(cand) && !people_is_folk(cand)) {
                move_place(cand->x, cand->y + WALK_EYE, cand->z - 150.0f, 0);
                move_camera(&g_camera);
                break;
            }
        }
    }
    check_expect(guards_witnesses() != 0, "street: nobody in a busy street saw the player");
    move_camera(&view);
    victim = 0;
    fallen = 0;
    placed = 0;
    for (pi = 0; pi < PEOPLE_MAX; pi++) {
        Entity *cand;

        cand = people_at(pi);
        citizen[pi] = people_is_citizen(cand);
        if (!citizen[pi]) { continue; }
        if (!victim && !people_is_folk(cand)) {
            victim = cand;
        } else if (placed < 8) {
            /* Make the turn eligible regardless of the streamed population's initial layout. */
            float distance = 600.0f + 64.0f * placed++;
            cand->x = view.x - distance * df_sin(view.yaw);
            cand->z = view.z - distance * df_cos(view.yaw);
        }
        citizen_position[pi][0] = cand->x;
        citizen_position[pi][1] = cand->y;
        citizen_position[pi][2] = cand->z;
    }
    check_expect(victim != 0, "street: no citizen to strike");
    if (!victim) { return; }
    /* A class folk at the player's eye sees the killing (docs/game-events.md 8.4). */
    {
        Entity *cand;

        onlooker = 0;
        for (pi = 0; pi < PEOPLE_MAX && !onlooker; pi++) {
            cand = people_at(pi);
            if (people_is_folk(cand) && dungeon_index(cand) < 0) { onlooker = cand; citizen[pi] = 0; }
        }
        if (onlooker) { onlooker->x = view.x + 0.5f * df_sin(view.yaw); onlooker->y = view.y - 40.0f; onlooker->z = view.z + 0.5f * df_cos(view.yaw); }
    }
    camera_set(&swing, victim->x, victim->y + entity_height(victim) * 0.5f, victim->z - 40, 0, 0);
    strike.item = 0; strike.hand = 0; strike.bow = 0; strike.hit = 1; strike.damage = 5;
    law_state()->crime = 0;
    seed_stream_begin(0);
    dungeon_strike(sc, &swing, &strike);
    seed_stream_end();
    check_expect(!people_is_citizen(victim), "street: a swing did not kill the person in front");
    check_expect(law_state()->crime == CRIME_MURDER, "street: a killing seen was not noted as murder");
    check_expect(dungeon_guards() > 0 && guards_present(), "street: the watch did not come to a murder");
    check_expect(onlooker && people_hostile(onlooker) && dungeon_kind(dungeon_index(onlooker)) == ENEMY_FIRST_CLASS + people_folk_class(onlooker),
                 "street: a class folk who saw a citizen killed did not turn into its class");
    {
        int fleeing = 0;

        for (pi = 0; pi < PEOPLE_MAX; pi++) { fleeing += people_fleeing(people_at(pi)); }
        check_expect(fleeing > 0, "street: a killing did not send the street running");
    }
    converted = 0;
    for (pi = 0; pi < PEOPLE_MAX; pi++) {
        Entity *guard = people_at(pi);
        int file, record, foe = dungeon_index(guard);

        if (!citizen[pi] || !people_hostile(guard) || dungeon_kind(foe) != ENEMY_CITY_WATCH) { continue; }
        converted++;
        check_expect(people_is_guard(guard) && guard->x == citizen_position[pi][0] &&
                     guard->y == citizen_position[pi][1] && guard->z == citizen_position[pi][2],
                     "street: a pedestrian should become a guard in place");
        check_expect(wres_picture(guard->pose[ENTITY_WALK].slot[0], &file, &record) &&
                     file == ENEMY_ARCHIVE_WATCH && record == 0 &&
                     wres_picture(guard->pose[ENTITY_ATTACK].slot[0], &file, &record) &&
                     file == ENEMY_ARCHIVE_WATCH && record == 5,
                     "street: a converted guard should walk and attack in City Watch sprites");
    }
    check_expect(converted > 0, "street: the summons did not convert any civilians");
    /* A guard struck down leaves a pile of its gear to loot. */
    {
        int g;

        for (g = 0; g < dungeon_count(); g++) {
            if (dungeon_kind(g) == ENEMY_CITY_WATCH) { fallen = dungeon_entity(g); break; }
        }
        check_expect(fallen != 0, "street: no guard of the watch to strike");
        if (fallen) {
            int file, record;
            const EntityPose *pose;

            dungeon_enchant_damage(g, 9999, TARGET_PLAYER);
            pose = entity_pose(fallen);
            check_expect(people_is_corpse(fallen) && pose == &fallen->pose[ENTITY_DEAD] &&
                         wres_picture(pose->slot[0], &file, &record) && file == 380 && record == 1,
                         "street: a killed guard should show Classic's human corpse");
            check_expect(!fallen->key.place && !fallen->key.thing, "street: the transient corpse should stay unkeyed");
            check_expect(inventory_rows(ground_container(fallen->x,fallen->y,fallen->z),-1,0,0) > 0,
                         "street: a dead guard left no pile of gear");
        }
    }
    if (fallen) {
        Camera far = g_camera;

        far.x += PEOPLE_RECYCLE * 3.0f;
        people_update(&far, 0.0f);
        people_fill(&g_camera);
        check_expect(!fallen->live && dungeon_index(fallen) >= 0,
                     "street: pedestrians must wait for combat to release a guard's slot");
        gfall_street_tick(0.0f);
        check_expect(dungeon_index(fallen) < 0, "street: combat should release a recycled guard");
        people_fill(&g_camera);
        guards_summon(1);
    }
    /* Pursued by the watch, into a building, out, and into another: the creatures of the street must not outlive the street. */
    {
        Scene *entry_scene;
        int k, entries, entered;

        entries = 0;
        for (entries = 0; entries < 2; entries++) {
            entry_scene = &seam_level()->scene;
            entered = 0;
            for (k = 0; k < entry_scene->nusables && !entered; k++) {
                const Usable *candidate;

                candidate = &entry_scene->usables[k];
                if (candidate->kind == USE_PASSAGE && candidate->what == 1 && candidate->reach > 0 && test_passage(candidate) && play_travel_asked()) { entered = 1; }
            }
            check_expect(entered && change(), "street: the watch's quarry could not enter a building");
            dungeon_step(&seam_level()->scene, &g_camera, 0.05f);
            {
                const Usable *leave;

                leave = passage(2);
                check_expect(leave && test_passage(leave) && change(), "street: the watch's quarry could not leave a building");
            }
            dungeon_step(&seam_level()->scene, &g_camera, 0.05f);
        }
    }
    guards_dismiss();
    check_expect(!dungeon_guards(), "street: the court did not send the watch away");
    {
        /*
         * A save made in a fight on the street (VM, 2026-11-28: the guards were gone after a load, outdoors; then the user's order of 2026-12-02): every fighter of the street has
         * a row in the save (law.h, StreetRoll) and is made again where it stood, as it was. A count of guards used to be kept and that many fresh ones made near the player, at
         * full health with the watch's whole count: wounding the watch and loading healed it. A class person a blow had turned was not kept at all: the load's fresh crowd had
         * no such person, and the fight was gone. Here a class person is turned and left asleep (as one that gave up), the watch is called and one guard wounded, with a count
         * of its own; after the save and the load each is back.
         */
        float x, y, z, guard_x = 0.0f, guard_z = 0.0f, folk_x = 0.0f, folk_z = 0.0f, dx, dz;
        int frame, chasing, i, pi, folk = -1, guard = -1, folk_kind = 0, folk_health = 0, guard_health = 0, guards_back = 0, guard_back = 0, folk_back = 0, owed;

        for (pi = 0; pi < PEOPLE_MAX && folk < 0; pi++) {
            Entity *cand = people_at(pi);

            if (!people_is_folk(cand) || dungeon_index(cand) >= 0) { continue; }
            folk_kind = ENEMY_FIRST_CLASS + people_folk_class(cand);
            folk = dungeon_street_strike(pi);
        }
        check_expect(folk >= 0 && dungeon_kind(folk) == folk_kind, "street save: no class person of the street could be turned to test with");
        law_note(CRIME_ASSAULT);
        guards_summon(1);
        guards_tick(0.05f);
        chasing = dungeon_guards();
        for (i = 0; i < dungeon_count() && guard < 0; i++) {
            if (dungeon_kind(i) == ENEMY_CITY_WATCH && people_index(dungeon_entity(i)) >= 0 && dungeon_entity(i)->live && !dungeon_entity(i)->dead) { guard = i; }
        }
        check_expect(chasing > 0 && guard >= 0, "street save: the watch did not come to test with");
        if (folk >= 0 && guard >= 0) {
            guard_health = dungeon_max_health(guard) > STREET_SAVE_WOUND ? dungeon_max_health(guard) - STREET_SAVE_WOUND : 1;
            dungeon_put_back(guard, guard_health, dungeon_max_health(guard), 1, STREET_SAVE_GIVE_UP);
            folk_health = dungeon_max_health(folk) > STREET_SAVE_WOUND ? dungeon_max_health(folk) - STREET_SAVE_WOUND : 1;
            dungeon_put_back(folk, folk_health, dungeon_max_health(folk), 0, 0);
            move_camera(&g_camera);
            guard_x = dungeon_entity(guard)->x - g_camera.x; guard_z = dungeon_entity(guard)->z - g_camera.z;
            folk_x = dungeon_entity(folk)->x - g_camera.x; folk_z = dungeon_entity(folk)->z - g_camera.z;
            state_pose(g_camera.x,g_camera.y,g_camera.z,move_yaw(),0); state_capture_motion();
            check_expect(seam_capture_world() && save_write(7) && save_read(7) && seam_open_place(1,0,&x,&y,&z) && seam_land(&g_camera,1,0),
                         "street save: the save made in a fight on the street did not load");
            owed = law_owed();
            check_expect(!dungeon_guards() && law_wanted() && owed == chasing + 1, "street save: the loaded street does not start empty of fighters, wanted, owed each of them");
            for (frame = 0; frame < PURSUIT_TEST_FRAMES && law_owed(); frame++) {
                seam_world_step(&g_camera,0.05f); seam_creatures(&g_camera);
                guards_tick(0.05f);
            }
            for (i = 0; i < dungeon_count(); i++) {
                const Entity *e = dungeon_entity(i);

                if (!e || !e->live || e->dead || people_index(e) < 0) { continue; }
                dx = e->x - g_camera.x; dz = e->z - g_camera.z;
                if (dungeon_kind(i) == ENEMY_CITY_WATCH) {
                    guards_back++;
                    /* The wounded one: its health, awake, and a count that is neither the watch's whole one nor a creature's fresh one. */
                    if (dungeon_health(i) == guard_health && dungeon_awake(i) && dungeon_give_up(i) <= STREET_SAVE_GIVE_UP && dungeon_give_up(i) > FOE_GIVE_UP &&
                        (dx - guard_x) * (dx - guard_x) + (dz - guard_z) * (dz - guard_z) <= STREET_SAVE_SLACK * STREET_SAVE_SLACK) { guard_back++; }
                } else if (dungeon_kind(i) == folk_kind && people_hostile(e) && dungeon_health(i) == folk_health && !dungeon_awake(i) &&
                           (dx - folk_x) * (dx - folk_x) + (dz - folk_z) * (dz - folk_z) <= STREET_SAVE_SLACK * STREET_SAVE_SLACK) { folk_back++; }
            }
            check_expect(!law_owed() && guards_back >= chasing, "street save: the guards chasing at the save did not all come back after the load");
            check_expect(guard_back == 1, "street save: the wounded guard is not back where it stood with its health and its count before it gives up");
            check_expect(folk_back == 1, "street save: the class person who had turned is not back where it stood, hostile, with its health, asleep as it was");
            printf("street save: %d guard(s) chasing and a class person at the save; after the load %d guard(s), the wounded one %d, the class person %d\n", chasing, guards_back, guard_back, folk_back);
            /* The street is left without them. */
            for (i = dungeon_count() - 1; i >= 0; i--) {
                Entity *e = dungeon_entity(i);

                if (e && people_index(e) >= 0 && dungeon_kind(i) != ENEMY_CITY_WATCH) { dungeon_release_actor(i); people_fell(e); }
            }
        }
        guards_dismiss();
    }
    law_state()->crime = 0;
}

/* Low legal standing and banishment both call the watch through the witness timer. */
static void street_reputation_check(void)
{
    Camera view;
    Court court = {0};
    CourtStep sentence;
    Entity *witness = 0, *recruit = 0;
    int i, region, previous, punishment, foe, file, record;
    df_u32 before;

    people_fill(&g_camera);
    move_camera(&view);
    for (i = 0; i < PEOPLE_MAX; i++) {
        Entity *e = people_at(i);

        if (people_is_citizen(e)) {
            if (!witness) { witness = e; continue; }
            if (!recruit) { recruit = e; continue; }
        }
        if (e->live) { e->x += PEOPLE_RECYCLE * 3.0f; }
    }
    check_expect(witness && recruit, "street reputation: two civilians are needed for the summons");
    if (!witness || !recruit) { return; }
    /* One civilian can see the player from in front. Another is eligible for conversion behind. */
    witness->x = view.x + 0.5f * df_sin(view.yaw);
    witness->y = view.y - 40.0f;
    witness->z = view.z + 0.5f * df_cos(view.yaw);
    recruit->x = view.x - 700.0f * df_sin(view.yaw);
    recruit->z = view.z - 700.0f * df_cos(view.yaw);
    check_expect(guards_witnesses() == 1, "street reputation: only a civilian should witness the player");
    region = world_where()->where.region;
    previous = region_legal(region);
    punishment = law_state()->punishment[region];
    law_state()->punishment[region] = 0;
    region_add_legal(region, LAW_BAD_STANDING - 1 - previous);
    guards_reset();
    seed_stream_begin(0); /* First Watcom roll is 0, so the summons and then the conversion both hit. */
    law_time_pass(region);
    seed_stream_end();
    check_expect(law_state()->crime == CRIME_CONSPIRACY && guards_timer() > 0.0f && !dungeon_guards(),
                 "street reputation: the witness should set the timer without starting combat");
    region_add_legal(region, -region_legal(region));
    guards_dismiss();
    law_state()->crime = 0;
    /* Begin at the guilty plea for a banishment, with good standing to
     * isolate the punishment flag from the separate reputation roll. */
    court.open = 1;
    court.region = region;
    court_accept(&court, &sentence);
    check_expect(sentence.release == RELEASE_STREET && (law_state()->punishment[region] & PUNISH_BANISHED) &&
                 guards_timer() < 0.0f && !dungeon_guards(),
                 "street banishment: the sentence should release the player and keep the region flag");
    before = game_state()->minutes;
    seed_stream_begin(1); /* First two Watcom rolls miss the banishment check. */
    state_advance_ms(5000);
    seed_stream_end();
    check_expect(game_state()->minutes > before && guards_timer() < 0.0f && !dungeon_guards(),
                 "street banishment: a missed roll should leave the player free on the street");
    seed_stream_begin(0);
    state_advance_ms(5000);
    seed_stream_end();
    check_expect(law_state()->crime == CRIME_CONSPIRACY && guards_timer() > 0.0f && !dungeon_guards(),
                 "street banishment: the live clock should schedule the watch when a civilian recognizes the player");
    seed_stream_begin(0);
    guards_tick(GUARDS_DELAY_MAX + 1.0f);
    seed_stream_end();
    foe = dungeon_index(recruit);
    check_expect(people_is_guard(recruit) && people_hostile(recruit) && dungeon_kind(foe) == ENEMY_CITY_WATCH &&
                 wres_picture(entity_pose(recruit)->slot[0], &file, &record) && file == ENEMY_ARCHIVE_WATCH,
                 "street reputation: a recruited civilian should already wear Watch art when combat starts");
    check_expect(people_is_citizen(witness) && !people_hostile(witness) && dungeon_index(witness) < 0,
                 "street reputation: a civilian witness should stay out of combat");
    guards_dismiss();
    guards_reset();
    law_state()->crime = 0;
    law_state()->punishment[region] = punishment;
    region_add_legal(region, previous - region_legal(region));
}

static void street_release_check(void)
{
    const PlaceWhere place = world_where()->where;
    int flags = law_state()->punishment[place.region];
    const Scene *scene;
    Entity *guard;
    SpawnSpot spot = {0};
    double wx, wz, x0, z0, x1, z1;
    float mx = 0, mz = 0, gx, gy, gz, dx = 0, dy, dz = 0, distance;
    int blocks, climate, type, i, slot, foe;

    check_expect(town_release_marker(place.region, place.index, 0, &mx, &mz) &&
                 mx == 2 * STREAM_CHUNK + 1653 && mz == STREAM_CHUNK - 1190,
                 "court release: Daggerfall should have an editor marker at its south gate");
    /* A rest screen open under the court (a tick of poison or sun with the watch about opens it there): the journey its release asks ends the rest, its mode with it. */
    {
        PlayIn input = {0};
        int open, asked;

        input.dt = 0.05f;
        /* Standing (rest_open refuses a fall or a jump without a word), as the soak's rest is opened. */
        move_body()->grounded = 1;
        open = rest_open(&seam_level()->scene, &g_camera);
        seed_stream_begin(0);
        gfall_court_release(RELEASE_STREET);
        seed_stream_end();
        asked = play_frame(&input, &g_camera, &seam_level()->scene);
        check_expect(open && asked == FRAME_TRAVEL && !rest_state()->open && game_state()->mode == GAME_WORLD && !game_state()->depth,
                     "court release: the rest open under the court went on in the next place, or its close left a mode on");
    }
    if (!play_travel_asked() || !change()) {
        check_expect(0, "court release: an outdoor banishment should move the player");
        return;
    }
    stream_world(g_camera.x, g_camera.z, &wx, &wz);
    check_expect(world_where()->where.region == place.region && world_where()->where.index == place.index &&
                 wild_town(wx, wz, &x0, &z0, &x1, &z1, &blocks, &climate, &type) &&
                 df_absf((float)(wx - x0) - mx) < 0.1f && df_absf((float)(wz - z0) - mz) < 0.1f,
                 "court release: the player should land at the selected gate in the same city");
    scene = &seam_level()->scene;
    spot.x = g_camera.x; spot.y = move_body()->feet[1]; spot.z = g_camera.z;
    spot.inner = 140; spot.outer = 220;
    spot.radius = WALK_RADIUS; spot.height = WALK_HEIGHT; spot.climb = WALK_STEP; spot.flags = SPAWN_DRY;
    for (i = 0; i < 16; i++) {
        UseHit hit;

        spot.seed = (unsigned)i;
        if (!spawn_find(scene, 0, &spot, &gx, &gy, &gz)) { continue; }
        dx = g_camera.x - gx; dy = g_camera.y - (gy + 40); dz = g_camera.z - gz;
        distance = df_sqrt(dx * dx + dy * dy + dz * dz);
        interact_cast(scene, gx, gy + 40, gz, dx / distance, dy / distance, dz / distance, distance, &hit);
        if (hit.wall >= distance) { break; }
    }
    slot = people_spawn_guard(&g_camera);
    check_expect(slot >= 0 && i < 16, "court release: a patrol needs a clear street nearby");
    if (slot < 0 || i == 16) { return; }
    guard = people_at(slot);
    guard->x = gx; guard->y = gy; guard->z = gz; guard->yaw = df_atan2(dx, dz);
    law_state()->punishment[place.region] = 0;
    gfall_street_tick(0.5f);
    check_expect(!people_hostile(guard) && dungeon_index(guard) < 0,
                 "patrol: seeing an ordinary passerby should not start a pursuit");
    law_state()->punishment[place.region] = PUNISH_BANISHED;
    gfall_street_tick(0.5f);
    foe = dungeon_index(guard);
    check_expect(people_hostile(guard) && dungeon_kind(foe) == ENEMY_CITY_WATCH &&
                 law_state()->crime == CRIME_CONSPIRACY,
                 "patrol: seeing a banished player should start an arrest");
    for (i = 0; i < 40 && guard->act != ENTITY_ATTACK; i++) { dungeon_step(scene, &g_camera, 0.05f); }
    check_expect(dungeon_target(foe) == TARGET_PLAYER && guard->act == ENTITY_ATTACK,
                 "patrol: the guard should pursue and swing at the banished player");
    law_state()->punishment[place.region] = 0;
    law_note(CRIME_ASSAULT);
    slot = people_spawn_guard(&g_camera);
    check_expect(slot >= 0, "patrol: spawn a second patrol during an arrest");
    if (slot >= 0) {
        guard = people_at(slot);
        guard->x = gx; guard->y = gy; guard->z = gz;
        gfall_street_tick(0.5f);
        check_expect(people_hostile(guard) && law_state()->crime == CRIME_ASSAULT,
                     "patrol: a new guard should join the pursuit under the existing charge");
    }
    guards_dismiss();
    law_state()->crime = 0;
    law_state()->punishment[place.region] = flags;
}

static void status_check(void)
{
    static char said[300];

    check_expect(status_intro(said,sizeof(said)) > 0 && !strchr(said,'%') && strstr(said,"It is ") && strstr(said," on ") && strstr(said,"you are "),
                 "status: the Status key's first box has no date, time or law's opinion, or a macro left unsaid");
}

static int note_on_townmap(const TownBuilding *building, int region, int index, const char *name)
{
    static df_u8 expected[CANVAS_BYTES];
    const df_u8 *pixels;
    Composer canvas;
    int i, ink = 0;

    if (!townmap_open(region, index, building->x, building->z, 0)) { return 0; }
    townmap_compose();
    pixels = townmap_pixels();
    /* Daggerfall at half zoom, with the marked cell at the centre. Compare
     * the actual glyphs at the mark, without hovering over the building. */
    if (townmap_scale() != 2 || pixels[81 * CANVAS_W + 160] != CANVAS_INK || !composer_open(&canvas)) {
        townmap_close();
        return 0;
    }
    mem_zero(expected, sizeof(expected));
    smallfont_draw(&canvas.font, expected, CANVAS_W, CANVAS_H, 166, 85 - canvas.font.height / 2, CANVAS_INK, -1, name);
    for (i = 0; i < CANVAS_BYTES; i++) {
        if (expected[i] == CANVAS_INK) {
            if (pixels[i] != CANVAS_INK) { ink = 0; break; }
            ink++;
        }
    }
    composer_close(&canvas);
    townmap_close();
    return ink > 0;
}

static void ask_for_quest_building(const TownBuilding *building, int region, int index, const char *name)
{
    const TalkWin *window = talkwin_state();
    const Scene *scene = &seam_level()->scene;
    int category, i, asked = 0;
    unsigned id = gfall_building_id(building);
    char noted[65];
    TwItem item;

    people_fill(&g_camera);
    for (i = 0; i < scene->nentities && !window->open; i++) {
        const Entity *person = &scene->entities[i];
        Camera aim;

        if (!people_is_citizen(person)) { continue; }
        camera_set(&aim, person->x, person->y + entity_height(person) * 0.5f, person->z - 60, 0, 0);
        activate(scene, &aim, MODE_TALK, 0, 0, 1, 160, 100);
    }
    category = TALK_CATEGORY_QUEST;
    for (i = 0; window->open && talkwin_item(i, &item) && item.value != category; i++) { }
    if (window->open && window->categories && i < window->count) {
        click_at(20, 73 + 7 * i);
        click_talk(talkwin_button(TB_OKAY));
        for (i = 1; talkwin_item(i, &item); i++) {
            if (window->topic[item.value].building != id) { continue; }
            if (i >= window->top + TW_LIST_ROWS) {
                int steps = i - window->top - TW_LIST_ROWS + 1;

                while (steps-- > 0) { talkwin_key(TW_KEY_DOWN); }
            }
            click_at(20, 73 + 7 * (i - window->top));
            seed_stream_begin(0);
            for (asked = 0; asked < 20; asked++) {
                click_talk(talkwin_button(TB_OKAY));
                if (gfall_building_map_name(building, region, index, noted, sizeof(noted)) == TOWNMAP_MARKED) { break; }
            }
            seed_stream_end();
            break;
        }
    }
    possessions_close();
    check_expect(gfall_building_map_name(building, region, index, noted, sizeof(noted)) == TOWNMAP_MARKED &&
                 !strcmp(noted, name) && note_on_townmap(building, region, index, name),
                 "spider quest: NPC directions should draw the correct name at the address before visiting");
}

static void check_spider_quest(void)
{
    const QuestState *q;
    const TownBuilding *building;
    const Usable *door = 0;
    const Scene *scene;
    char name[80];
    float x, y, z;
    int slot, region, index, block, record, here_block, here_record, i, kind, found = 0;
    unsigned conditions;
    df_u32 thing;

    quest_set_questor(771, 851, "Theodore Goering", "Daggerfall");
    slot = quest_begin("M0C00Y12", 41);
    check_expect(slot >= 0 && possessions_state()->prompt == PROMPT_ASK &&
                 strstr(possessions_state()->offer, "Are you interested?"),
                 "spider quest: the entire original offer should reach the parchment");
    if (slot < 0) { possessions_close(); return; }
    q = quest_at(slot);
    region = q->place[0].region; index = q->place[0].index;
    block = q->place[0].block; record = q->place[0].record;
    building = town_building(region, index, block, record);
    check_expect(building && building->sites[SITE_QUEST],
                 "spider quest: bind a specific building with a Classic quest marker");
    if (!building) { possessions_close(); quest_end(slot); return; }
    gfall_building_name(building, region, index, name, sizeof(name));
    i = (notice_lines(possessions_state()->offer, 0, 0, 0) + ASK_LINES - 1) / ASK_LINES;
    while (i-- > 0) { click_ask(0); }
    check_expect(name[0] && strcmp(name, "Daggerfall") && strstr(possessions_state()->notice, name),
                 "spider quest: the acceptance should name the building");
    possessions_close();
    quest_run();
    check_expect(q->foe[0].placed && !q->foe[0].made,
                 "spider quest: the spider should wait for its building");
    if (!travel_town_here(&g_camera, &region, &index, &x, &z, &here_block, &here_record)) { quest_end(slot); return; }
    move_place(g_camera.x + building->x - x, g_camera.y, g_camera.z + building->z - z, 0);
    move_camera(&g_camera);
    for (i = 0; i < 24 && !door; i++) {
        int j;

        seam_world_step(&g_camera,0.05f);
        scene = &seam_level()->scene;
        for (j = 0; j < scene->nusables; j++) {
            const Usable *u = &scene->usables[j];

            if (u->kind == USE_PASSAGE && u->what == 1 && u->reach > 0 && u->tag == ((block << 8) | record)) {
                door = u;
                break;
            }
        }
    }
    check_expect(door != 0, "spider quest: the chosen building should have an entrance");
    if (door) {
        ask_for_quest_building(building, region, index, name);
        conditions = character_state()->conditions;
        character_state()->conditions |= 0x40; /* Open spell, in case this door is locked. */
        test_passage(door);
        character_state()->conditions = conditions;
        if (play_travel_asked() && change()) {
            kind = q->qbn.foe[0].type;
            thing = QUEST_FOE_THING(q->foe[0].number, 0);
            quest_run();
            for (i = 0; i < dungeon_count(); i++) {
                if (dungeon_kind(i) == kind && dungeon_entity(i)->key.thing == thing) { found++; }
            }
            check_expect(found == 1 && q->foe[0].made == 1 && q->foe[0].live == 1,
                         "spider quest: entering the named building should spawn one live spider");
            state_capture_motion();
            if (!seam_capture_world() || !save_write(7) || !save_read(7)) {
                fprintf(stderr,"spider quest save: %s %s\n",save_error(),state_error());
                check_expect(0, "spider quest: save and read the destination");
            } else if (!seam_open_place(1,0,&x,&y,&z) || !seam_land(&g_camera,1,0)) {
                fprintf(stderr,"spider quest reopen: %s\n",seam_error());
                check_expect(0, "spider quest: reopen the saved destination");
            }
            fs_delete("gfall\\saves\\S0007.SAV");
            found = 0;
            for (i = 0; i < dungeon_count(); i++) {
                if (dungeon_kind(i) == kind && dungeon_entity(i)->key.thing == thing) { found++; }
            }
            q = quest_at(slot);
            check_expect(q && q->place[0].block == block && q->place[0].record == record && found == 1,
                         "spider quest: the save should restore the same building and spider");
            building = town_building(region, index, block, record);
            check_expect(building && note_on_townmap(building, region, index, name),
                         "spider quest: the directions note should survive saving and loading");
            if (q && found == 1) {
                KeepKey key;
                const Keep *row;

                key.place = object_at(WORLD_ROOT)->place_key;
                key.thing = thing;
                encounter_capture();
                row = keep_find(key);
                check_expect(row && row->made, "spider quest: the live foe has a world row to retire");
                if (row) {
                    Keep orphan = *row;
                    df_u32 loot = loot_container(key.place, key.thing, row->x, row->y, row->z, -1);
                    df_u32 item = item_create(loot, ITEM_GROUP_WEAPON, WEAPON_ARROW, 0);
                    int count = spawn_count();

                    orphan.key.place ^= 0x01000000u;
                    check_expect(item && keep_put(&orphan), "spider quest: stage loot and an unloaded copy");
                    quest_end(slot);
                    check_expect(spawn_count() == count - 1 && !keep_find(key) && !keep_find(orphan.key) &&
                                 !object_at(loot) && !object_at(item),
                                 "quest end retires its live foe, loot and world rows in both buildings");

                    /* Recreate the old save format's leftover corpse in the loaded building. */
                    orphan.key = key;
                    orphan.dead = 1;
                    check_expect(keep_put(&orphan) && save_write(7) && save_read(7) &&
                                 seam_open_place(1,0,&x,&y,&z) && seam_land(&g_camera,1,0) && !keep_find(key),
                                 "older saves discard an ended quest's corpse before reopening its building");
                    fs_delete("gfall\\saves\\S0007.SAV");
                }
            }
            door = passage(2);
            check_expect(door && test_passage(door) && change(), "spider quest: leave the building");
        } else { check_expect(0, "spider quest: enter the named building"); }
    }
    quest_end(slot);
}

static void check_offer_pages(void)
{
    char offer[512] = "";
    char last[1][96];
    PlayIn in = {0};
    int i;

    for (i = 0; i < ASK_LINES; i++) { strcat(offer, "A line of the offer.\n"); }
    strcat(offer, "Are you interested?");
    g_asked = -1;
    check_expect(possessions_ask(offer, ask_done), "quest prompt: open a two-page offer");
    click_ask(0);
    check_expect(g_asked == -1 && possessions_state()->offer_page == 1 &&
                 notice_lines(possessions_state()->offer, ASK_LINES, last, 1) == ASK_LINES + 1 &&
                 !strcmp(last[0], "Are you interested?"),
                 "quest prompt: Next should show the full second page without answering");
    in.key = KEY_PRIOR;
    possessions_frame(&in);
    check_expect(g_asked == -1 && possessions_state()->offer_page == 0,
                 "quest prompt: Page Up should return to the first page");
    type_char(13);
    click_ask(1);
    check_expect(g_asked == 0 && !possessions_state()->page,
                 "quest prompt: No on the last page should answer once");
}

static void check_tavern_patron(const Scene *scene)
{
    EntList lists[ENT_LISTS];
    int n, j, i, side;

    ent_place(scene);
    n = ent_lists(scene, lists, ENT_LISTS);
    for (j = 0; j < n; j++) {
        for (i = 0; i < lists[j].n; i++) {
            const Entity *e = &lists[j].first[i];

            if (!e->live || e->use.kind != USE_TALK || faction_index(e->use.what) >= 0) { continue; }
            for (side = 0; side < 4; side++) {
                float yaw = side * DF_TAU / 4.0f;
                float dx = df_sin(yaw), dz = df_cos(yaw);
                float reach = e->radius + 16.0f;
                Camera aim;
                UseHit hit;

                camera_set(&aim, e->x - dx * reach, e->y + entity_height(e) * 0.5f,
                           e->z - dz * reach, yaw, 0.0f);
                if (!interact_aim_from(scene, aim.x, aim.y, aim.z, dx, 0.0f, dz, &hit) || hit.entity != ent_id(e)) { continue; }
                activate(scene, &aim, MODE_TALK, 0, 0, 1, 160, 100);
                check_expect(possessions_state()->page == VIEW_TALK,
                             "tavern: an unaffiliated static patron opens dialogue");
                possessions_close();
                return;
            }
        }
    }
    check_expect(0, "tavern: find an unaffiliated static patron to talk to");
}

static void check_tavern_music(void)
{
    const Level *level = seam_level();
    const World *world = travel_whole_world();
    const char *song = level->sound->song(level->sound, -1, 0);
    Weather weather = {0};
    MotionState arrival;
    float bed[3];
    int i, found;

    ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(law_state()->crime == 0 && !strcmp(music_name(), song),
                 "tavern music: entering as a guest should play the tavern song");
    for (i = 0; (found = world_marker_nth(world, 4, i, &bed[0], &bed[1], &bed[2])); i++) {
        if (world_restriction_at(world, bed) > ACCESS_VISITOR) { break; }
    }
    check_expect(found, "tavern music: need a bed area above the shop visitor allowance");
    if (!found) { return; }
    move_capture(&arrival);
    move_place(bed[0], bed[1] + WALK_EYE, bed[2], 0);
    move_camera(&g_camera);
    seam_world_step(&g_camera, 0.0f);
    ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(law_state()->crime == 0 && !strcmp(music_name(), song),
                 "tavern music: walking upstairs should not trigger trespass");
    move_restore(&arrival);
    move_camera(&g_camera);
    law_state()->crime = 0;
}

static void check_tavern_bed(void)
{
    const Scene *scene = &seam_level()->scene;
    ShopState shop = {0};
    RoomOffer offer;
    MotionState arrival;
    PlayIn input = {0};
    MoveIn move = {0};
    df_u8 held[ACTS] = {0};
    LodgingState lodging = *lodging_state();
    float bx, by, bz;
    int type, faction, quality, text, i, health;
    unsigned building;
    df_u32 now = game_state()->minutes;

    if (!travel_building(&type, &faction, &quality, &building)) {
        check_expect(0, "tavern bed: no tavern to rent from");
        return;
    }
    room_offer(building, 1, &shop, 50, 50, 1, now, &offer);
    check_expect(room_take(building, &offer, 0, now, &text), "tavern bed: rent the first bed");
    move_capture(&arrival);
    body_step(move_body(), scene, 0, 0, 0.05f);
    move_camera(&g_camera);
    check_expect(rest_open(scene, &g_camera), "tavern bed: open the real rest menu");
    input.mouse_pressed = input.on_picture = 1;
    input.cx = 110; input.cy = 72;
    rest_frame(&input, &g_camera);
    check_expect(rest_state()->stage == REST_HOURS && move_body()->grounded &&
                 !move_airborne() && move_body()->vy == 0.0f,
                 "tavern bed: the rest menu should put the player on a supported floor");
    check_expect(world_marker_nth(travel_whole_world(), 4, 0, &bx, &by, &bz) &&
                 df_absf(move_body()->feet[0] - bx) <= 4 * WALK_RADIUS &&
                 df_absf(move_body()->feet[2] - bz) <= 4 * WALK_RADIUS &&
                 (move_body()->feet[0] != arrival.feet[0] || move_body()->feet[2] != arrival.feet[2]),
                 "tavern bed: the sleeper should be moved near the rented bed");
    rest_close();
    health = character_state()->health;
    move.view_mode = 1; move.dt = 0.05f; move.held = held;
    for (i = 0; i < 100; i++) { move_frame(scene, &move); }
    held[FORWARD] = 1;
    move_frame(scene, &move);
    check_expect(move_body()->grounded && !move_airborne() && character_state()->health == health,
                 "tavern bed: waiting and taking a step after rest should cause no fall or damage");
    move_restore(&arrival);
    move_camera(&g_camera);
    *lodging_state() = lodging;
}

static int check_shop_music(void)
{
    static Dungeon town;
    static RmbRestriction points[RMB_RESTRICTIONS_MAX];
    const PlaceWhere *where = &world_where()->where;
    const df_u8 *bytes;
    unsigned size;
    const Level *level = seam_level();
    Weather weather = {0};
    GameState *state = (GameState *)game_state();
    df_u32 minutes = state->minutes;
    int i, n, low = -1, high = -1, sneak = 0;
    float dx, dz;

    if (!exterior_load_at(where->region, where->index, &town)) {
        check_expect(0, "shop music: could not find the interior's town");
        return 0;
    }
    dx = (float)town.block[where->block].x * STREAM_CHUNK;
    dz = (float)town.block[where->block].z * STREAM_CHUNK;
    bytes = town_block_bytes(where->region, where->index, where->block, &size);
    n = bytes ? rmb_restrictions(bytes, size, where->record, points, RMB_RESTRICTIONS_MAX) : 0;
    for (i = 0; i < n; i++) {
        if (points[i].level == ACCESS_VISITOR) { low = i; }
        if (points[i].level > ACCESS_VISITOR) { high = i; }
    }
    check_expect((dx != 0 || dz != 0) && low >= 0 && high >= 0, "shop music: need public and restricted points in a shifted town block");
    if (low < 0 || high < 0) { return 0; }
    law_state()->crime = 0;
    move_place(points[low].x + dx, points[low].y + WALK_EYE, points[low].z + dz, 0);
    move_camera(&g_camera);
    seam_world_step(&g_camera, 0.0f);
    ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(law_state()->crime == 0 && !strcmp(music_name(), level->sound->song(level->sound, -1, 0)),
                 "shop music: a public point triggered trespass");
    move_place(points[high].x + dx, points[high].y + WALK_EYE, points[high].z + dz, 0);
    move_camera(&g_camera);
    seam_world_step(&g_camera, 0.0f);
    ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(law_state()->crime == 0 && !strcmp(music_name(), level->sound->song(level->sound, -1, 0)),
                 "shop music: a restricted point triggered trespass during opening hours");
    state->minutes = minutes - minutes % 1440u + 22u * 60u;
    seam_world_step(&g_camera, 0.0f);
    ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    for (i = 0; i < 7; i++) { sneak |= !strcmp(music_name(), sounds_sneak(i)); }
    check_expect(law_state()->crime == CRIME_TRESPASS && sneak, "shop music: a restricted point did not trigger trespass music after closing");
    state->minutes = minutes;
    seam_world_step(&g_camera, 0.0f);
    ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(!strcmp(music_name(), level->sound->song(level->sound, -1, 0)), "shop music: opening hours did not restore the shop song");
    /* Walk out while the override is active, before another update runs outdoors. */
    state->minutes = minutes - minutes % 1440u + 22u * 60u;
    seam_world_step(&g_camera, 0.0f);
    state->minutes = minutes;
    law_state()->crime = 0;
    return 1;
}

/*
 * A soul let out of its gem and an ally an artifact summoned, on Daggerfall's streets, across a save and its load (2026-12-02). Both are creatures of the open sky and a save held
 * neither: the soul hunting the player was gone at the load, and the ally with it. Each comes back where it stood: the soul hostile and wounded as it was, the ally the player's
 * and summoned still (it goes when it is the last creature left). A second load, made at once after the first, before either is back, holds them still.
 */
#define OPEN_SKY_SAVE 7
#define OPEN_SKY_WOUND 3
/* The ticks the wounded soul has left before it gives up at the save: neither a creature's fresh count (FOE_GIVE_UP) nor the watch's. */
#define OPEN_SKY_GIVE_UP 77
static void check_open_sky_save(void)
{
    const Scene *scene = &seam_level()->scene;
    int before = dungeon_count(), i, soul = -1, ally = -1, soul_health = 0, frames, round, found_soul, found_ally;
    Weather was_weather;
    float x, y, z;

    weather_state(&was_weather);

    gfall_release_soul(ENEMY_RAT);
    check_expect(gfall_summon_ally(ENEMY_SKELETAL_WARRIOR), "open sky: an ally could not be summoned on Daggerfall's streets");
    for (i = before; i < dungeon_count(); i++) {
        if (dungeon_kind(i) == ENEMY_RAT) { soul = i; }
        if (dungeon_kind(i) == ENEMY_SKELETAL_WARRIOR) { ally = i; }
    }
    check_expect(soul >= 0 && ally >= 0 && encounter_outdoor_actor(dungeon_entity(soul)) && encounter_outdoor_actor(dungeon_entity(ally)),
                 "open sky: a soul let out and an ally summoned under the open sky are not among its creatures");
    if (soul < 0 || ally < 0) { return; }
    soul_health = dungeon_max_health(soul) > OPEN_SKY_WOUND ? dungeon_max_health(soul) - OPEN_SKY_WOUND : 1;
    dungeon_put_back(soul, soul_health, dungeon_max_health(soul), 1, OPEN_SKY_GIVE_UP);
    /* The weather over them: a storm at the save. */
    weather_set(WEATHER_THUNDER);
    state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
    check_expect(seam_capture_world() && save_write(OPEN_SKY_SAVE), "open sky: the game did not save with a soul and an ally about");
    for (round = 0; round < 2; round++) {
        /* A clear sky by the time of the load, as in a program just started. */
        weather_set(WEATHER_SUNNY);
        check_expect(save_read(OPEN_SKY_SAVE) && seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0), "open sky: the save with a soul and an ally about did not load");
        scene = &seam_level()->scene;
        {
            Weather weather;

            weather_state(&weather);
            check_expect(weather.kind == WEATHER_THUNDER, "open sky: a save made in a storm was loaded under another sky");
        }
        check_expect(encounter_owed() == 2, "open sky: the load does not owe the street the soul and the ally");
        if (!round) {
            /* Saved again before either is back: the rows still owed are the save's. */
            check_expect(seam_capture_world() && save_write(OPEN_SKY_SAVE), "open sky: the game did not save before the load's creatures were back");
            continue;
        }
        for (frames = 0; encounter_owed() && frames < ENC_BACK_TRIES; frames++) { encounter_update(scene, &g_camera); }
        found_soul = found_ally = 0;
        for (i = 0; i < dungeon_count(); i++) {
            const Entity *e = dungeon_entity(i);

            if (!e->live || e->dead || !encounter_outdoor_actor(e)) { continue; }
            if (dungeon_kind(i) == ENEMY_RAT && dungeon_team(i) == TEAM_HOSTILE && dungeon_health(i) == soul_health && dungeon_awake(i) && !dungeon_summoned(i) &&
                dungeon_give_up(i) == OPEN_SKY_GIVE_UP) { found_soul++; }
            if (dungeon_kind(i) == ENEMY_SKELETAL_WARRIOR && dungeon_team(i) == TEAM_PLAYER && dungeon_summoned(i)) { found_ally++; }
        }
        check_expect(found_soul == 1 && found_ally == 1 && !encounter_owed(),
                     "open sky: the wounded soul (its health, its count before it gives up) and the summoned ally are not both back on the street, as they were, after a save and a load");
    }
    /* The street and its sky are left as they were found. */
    weather_set(was_weather.kind);
    for (i = dungeon_count() - 1; i >= 0; i--) { if (encounter_outdoor_actor(dungeon_entity(i))) { dungeon_remove(i); } }
    encounter_update(scene, &g_camera);
}

/*
 * The hunter's share under the open sky (docs/game-additions.md 58, 2026-12-04): a creature slain on the street has no keys and no corpse of its own, so its part goes into the
 * ground pile where it fell. OPEN_SKY_SHARE_RATS rats are let out and slain OPEN_SKY_SHARE_STEP apart, each in a ground cell of its own (ground.c, past a cell's side): some leave
 * their tooth, and one that leaves none leaves no pile either (a rat has no loot table, and an empty pile is not kept). With the switch off, none leaves anything.
 */
#define OPEN_SKY_SHARE_RATS 16
#define OPEN_SKY_SHARE_STEP 96.0f
#define OPEN_SKY_SHARE_KILL 100000
/* The most ground piles the street holds before the rats (from the tests before): those are kept, and every other pile after the rats is theirs. */
#define OPEN_SKY_SHARE_PILES_MOST 256
static df_u32 g_open_sky_had[OPEN_SKY_SHARE_PILES_MOST];
static int g_open_sky_had_n;
static int open_sky_pile(const ObjectInfo *o) { return o->id && o->type == RECORD_CONTAINER && o->parent == WORLD_ROOT && GROUND_PILE_KEY(o->thing_key); }
/* Slay OPEN_SKY_SHARE_RATS rats let out on the street, each a step further along x: the piles they leave and the items of group and index in them, the piles taken away after. */
static void open_sky_rats(int group, int index, int *piles, int *teeth)
{
    const Scene *scene = &seam_level()->scene;
    int before = dungeon_count(), r, i, k, j;

    g_open_sky_had_n = 0;
    for (i = 0; i < object_span() && g_open_sky_had_n < OPEN_SKY_SHARE_PILES_MOST; i++) { if (open_sky_pile(object_row(i))) { g_open_sky_had[g_open_sky_had_n++] = object_row(i)->id; } }
    for (r = 0; r < OPEN_SKY_SHARE_RATS; r++) {
        gfall_release_soul(ENEMY_RAT);
        for (i = before; i < dungeon_count(); i++) {
            Entity *e = dungeon_entity(i);

            if (dungeon_kind(i) != ENEMY_RAT || !e->live || e->dead || !encounter_outdoor_actor(e)) { continue; }
            e->x = g_camera.x + OPEN_SKY_SHARE_STEP * (float)(r + 1); e->z = g_camera.z;
            dg_hit_foe(scene, i, OPEN_SKY_SHARE_KILL, 0.0f);
        }
    }
    *piles = *teeth = 0;
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *o = object_row(i);
        df_u32 pile = o->id;

        if (!open_sky_pile(o)) { continue; }
        for (k = 0; k < g_open_sky_had_n && g_open_sky_had[k] != pile; k++) { }
        if (k < g_open_sky_had_n) { continue; }
        (*piles)++;
        for (j = 0; j < object_span(); j++) {
            const ObjectInfo *in = object_row(j);

            if (!in->id || in->parent != pile) { continue; }
            if (in->group == group && in->index == index) { (*teeth)++; }
            object_delete(in->id);
        }
        object_delete(pile);
    }
    for (i = dungeon_count() - 1; i >= 0; i--) { if (encounter_outdoor_actor(dungeon_entity(i))) { dungeon_remove(i); } }
    encounter_update(scene, &g_camera);
}
static void check_open_sky_share(void)
{
    Config was = *game_config(), off = *game_config();
    /* The game's dice as they were: the suites after this one (the street's talk) are run on them. */
    df_u32 stream = game_state()->random;
    int group, index, piles, teeth;

    check_expect(template_place(foe_share(ENEMY_RAT), &group, &index), "open sky share: a rat has no part");
    open_sky_rats(group, index, &piles, &teeth);
    printf("open sky share: %d of %d rats slain on the street left their tooth, in %d new piles\n", teeth, OPEN_SKY_SHARE_RATS, piles);
    check_expect(teeth > 0 && teeth < OPEN_SKY_SHARE_RATS && piles == teeth,
                 "open sky share: rats slain under the open sky left no tooth, every one left it, or a rat with none left a pile");
    off.flags |= CONFIG_FLAG_NO_ADDITIONS; config_set(&off);
    open_sky_rats(group, index, &piles, &teeth);
    config_set(&was);
    check_expect(!piles && !teeth, "open sky share: with the additions off a rat slain on the street left a pile");
    random_seed(stream);
}

/*
 * A body over its things under the open sky (2026-12-04, a playtest: a spectre slain in Daggerfall's streets left its bones and an urn of gold side by side). In FALL.EXE the creature
 * itself becomes the corpse and holds its things (func_0002ECBE.c, click.c click_corpse); ours lays them in a ground pile where it fell, not drawn while the body lies over it and
 * opened from the body (ground_cover). Once the body is gone the pile shows its own picture and is met there. A ghost (the playtest's spectre; it has a loot table) is let out
 * OPEN_SKY_BODY_AHEAD before the player and slain; a pile its roll left empty is given an item, so it is one shown.
 */
#define OPEN_SKY_BODY_KIND ENEMY_GHOST
#define OPEN_SKY_BODY_AHEAD 64.0f
/* Where the aim at a pile's own picture is tried, up its height (the pictures are 21 to 53 high). */
#define OPEN_SKY_BODY_RISE 6.0f
#define OPEN_SKY_BODY_RISE_MOST 48.0f
static void check_open_sky_body(void)
{
    const Scene *scene = &seam_level()->scene;
    /* The game's dice as they were: the suites after this one (the street's talk) are run on them. */
    df_u32 stream = game_state()->random;
    int foe, corpse = 1, hit = 0;
    Entity *body = 0;
    df_u32 pile = 0;
    float px, py, pz, dx, dy, dz, length, rise;

    check_expect(foe_loot(OPEN_SKY_BODY_KIND) >= 0, "open sky body: the creature let out has no loot table");
    /* The creature let out takes the first free row (the rats' before it), not the last. */
    gfall_release_soul(OPEN_SKY_BODY_KIND);
    foe = dungeon_last_added();
    if (foe >= 0 && dungeon_kind(foe) == OPEN_SKY_BODY_KIND && encounter_outdoor_actor(dungeon_entity(foe)) && !dungeon_entity(foe)->dead) { body = dungeon_entity(foe); }
    check_expect(body != 0, "open sky body: no creature was let out on the street");
    if (!body) { random_seed(stream); return; }
    body->x = g_camera.x; body->z = g_camera.z + OPEN_SKY_BODY_AHEAD;
    dg_hit_foe(scene, foe, OPEN_SKY_SHARE_KILL, 0.0f);
    pile = ground_container(body->x, body->y, body->z);
    if (pile && !inventory_rows(pile, -1, 0, 0)) { item_create(pile, 3, 0, 1); }
    seam_creatures(&g_camera);
    check_expect(body->dead && pile && inventory_rows(pile, -1, 0, 0) > 0 && !ground_drawn(pile),
                 "open sky body: the things of a creature slain on the street are drawn as a pile beside its body");
    dx = body->x - g_camera.x; dy = body->y + body->pose[ENTITY_DEAD].h[0] * 0.5f - g_camera.y; dz = body->z - g_camera.z; length = df_sqrt(dx * dx + dy * dy + dz * dz);
    check_expect(ground_aim(g_camera.x, g_camera.y, g_camera.z, dx / length, dy / length, dz / length, OPEN_SKY_BODY_AHEAD * 2, &corpse) == pile && corpse,
                 "open sky body: the use key at the body does not open the things it lies over");
    /* The body taken away: the pile is drawn as its own picture, and met there as a pile. */
    dungeon_remove(foe);
    encounter_update(scene, &g_camera);
    seam_creatures(&g_camera);
    check_expect(ground_drawn(pile), "open sky body: the pile was not drawn once the body over it was gone");
    if (ground_position(object_at(pile), &px, &py, &pz)) {
        for (rise = OPEN_SKY_BODY_RISE; rise <= OPEN_SKY_BODY_RISE_MOST && !hit; rise += OPEN_SKY_BODY_RISE) {
            dx = px - g_camera.x; dy = py + rise - g_camera.y; dz = pz - g_camera.z; length = df_sqrt(dx * dx + dy * dy + dz * dz);
            hit = ground_aim(g_camera.x, g_camera.y, g_camera.z, dx / length, dy / length, dz / length, OPEN_SKY_BODY_AHEAD * 2, &corpse) == pile && !corpse;
        }
    }
    check_expect(hit, "open sky body: the pile left once its body was gone is not met as a pile");
    object_purge(pile);
    seam_creatures(&g_camera);
    random_seed(stream);
}

/*
 * Creatures put in a town's streets stand on its walking cells (2026-12-05): FALL.EXE's spawn_point_town takes only a spot pedestrian_spawn_spot_ok passes (text.c); ours took any
 * free floor out of sight, and a building's shell is that. At a shop's door in Daggerfall 3 of 7 the street put round the player stood inside a building or on a prop, and a ghost let
 * out stood in the shop behind its shut door, neither seeing the player nor getting out (wild_walkable). STREET_SPOTS_TRIES placements, the street's own (encounter_place) and souls
 * let out by turns, of a ghost and a rat: none stands where something stands on the town's map (wild_clear 0: a building, a prop), and at least STREET_SPOTS_MADE_LEAST are made.
 */
#define STREET_SPOTS_TRIES 24
#define STREET_SPOTS_MADE_LEAST 8
/* The frames a street's creature may wait for its pictures (encounter_coming). */
#define STREET_SPOTS_WAIT 400
static void check_street_spots(void)
{
    static const int kinds[] = { ENEMY_GHOST, ENEMY_RAT };
    const Scene *scene = &seam_level()->scene;
    /* The game's dice as they were: the suites after this one (the street's talk) are run on them. */
    df_u32 stream = game_state()->random;
    int trial, k, off = 0, made = 0;

    for (trial = 0; trial < STREET_SPOTS_TRIES; trial++) {
        int kind = kinds[(trial / 2) % (int)(sizeof(kinds) / sizeof(kinds[0]))], foe = -1;
        double wx, wz;

        if (trial & 1) { encounter_place(&g_camera, kind, 0); } else { gfall_release_soul(kind); }
        /* The new one is the last added: a free row, maybe the one the last trial's creature left. */
        for (k = 0; k < STREET_SPOTS_WAIT && foe < 0; k++) {
            int n = dungeon_last_added();

            if (n >= 0 && dungeon_kind(n) == kind && encounter_outdoor_actor(dungeon_entity(n)) && !dungeon_entity(n)->dead) { foe = n; break; }
            if (!(trial & 1)) { break; }
            encounter_update(scene, &g_camera);
        }
        if (foe < 0) { continue; }
        made++;
        stream_world(dungeon_entity(foe)->x, dungeon_entity(foe)->z, &wx, &wz);
        if (!wild_clear(wx, wz)) {
            off++;
            printf("street spots: %s %d stood in a building or on a prop at %.0f, %.0f\n", trial & 1 ? "the street's" : "a soul", kind, dungeon_entity(foe)->x, dungeon_entity(foe)->z);
        }
        dungeon_remove(foe);
        encounter_update(scene, &g_camera);
    }
    printf("street spots: %d made, %d in a building or on a prop\n", made, off);
    check_expect(made >= STREET_SPOTS_MADE_LEAST && !off, "street spots: a creature put in the street stood inside a building or on a prop, or too few were made");
    random_seed(stream);
}

/*
 * The hours rung across a whole town (docs/game-additions.md 65, 2026-12-04): BUGFIXER walked Daggerfall's 64 blocks and found a temple within the bell's reach of only 9. In the
 * streets the peal comes from a loaded temple, or faint from somewhere about; at a point past every loaded block (the stream's span twice over) Daggerfall, which has temples by
 * the map's services, is still heard faint; a town of the region with none in its services is not heard there.
 */
/* The rows of the region's map table looked through for a town with no temple (the talk's TALK_REGION_LOCATIONS, apps/gfall/people/people.c). */
#define HOUR_BELL_LOCATIONS 4096
static void check_hour_bell_town(void)
{
    static df_u32 services[HOUR_BELL_LOCATIONS];
    double wx, wz, bx, bz;
    float volume = 0.0f;
    int region, index, kind, count, i, hamlet = -1;

    check_expect(events_town_underfoot(&region, &index), "hours rung: the test does not stand in a town");
    stream_world(g_camera.x, g_camera.z, &wx, &wz);
    kind = noise_hour_bell(wx, wz, region, index, &bx, &bz, &volume);
    printf("hours rung: Daggerfall's street hears the hour %s, at volume %.2f\n", kind == NOISE_BELL_TEMPLE ? "from a loaded temple" : "faint, from somewhere about", volume);
    check_expect(kind != NOISE_BELL_NONE && volume >= NOISE_HOUR_BELL_VOLUME * NOISE_HOUR_BELL_FAINT && volume <= NOISE_HOUR_BELL_VOLUME,
                 "hours rung: no peal in Daggerfall's streets, or its volume is past the bell's own");
    kind = noise_hour_bell(wx + 2.0 * NOISE_HOUR_BELL_SEEK, wz, region, index, &bx, &bz, &volume);
    check_expect(kind == NOISE_BELL_ABOUT && volume == NOISE_HOUR_BELL_VOLUME * NOISE_HOUR_BELL_FAINT,
                 "hours rung: Daggerfall's hour is not heard faint where no temple of it is loaded");
    count = exterior_table(region, 0, services, HOUR_BELL_LOCATIONS);
    for (i = 0; i < count && i < HOUR_BELL_LOCATIONS && hamlet < 0; i++) { if (!(services[i] & MAP_SERVICE_TEMPLES)) { hamlet = i; } }
    check_expect(hamlet >= 0 && noise_hour_bell(wx + 2.0 * NOISE_HOUR_BELL_SEEK, wz, region, hamlet, &bx, &bz, &volume) == NOISE_BELL_NONE,
                 "hours rung: a town with no temple in the map's services rang the hour");
}

/*
 * One save loaded twice gives one street (2026-12-02). The crowd's dice ran on from the program's start, so who walked where after a load depended on everything played before it:
 * the save probe (GFALL_LOADS=same, by day in Daggerfall) had two loads of one save part when the use key met a passer-by in one and nobody in the other. The dice start from the
 * game's own, which the save holds (people_seed). The street is loaded, its first people noted, the street lived in for a while, and the save loaded again.
 */
#define SAME_STREET_PEOPLE 24
#define SAME_STREET_STEPS 200
#define SAME_STREET_DT 0.05f
/* How far apart, in units, the same person may be noted in the two loads (the same floats: none). */
#define SAME_STREET_SLACK 1.0f
static void check_same_street(void)
{
    float x, y, z, was_x[SAME_STREET_PEOPLE], was_z[SAME_STREET_PEOPLE];
    int was_archive[SAME_STREET_PEOPLE], round, i, k, n = 0, m, same = 0;
    EntId id;

    state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
    check_expect(seam_capture_world() && save_write(OPEN_SKY_SAVE), "same street: the game did not save in Daggerfall's streets");
    for (round = 0; round < 2; round++) {
        check_expect(save_read(OPEN_SKY_SAVE) && seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0), "same street: the save did not load");
        seam_creatures(&g_camera); seam_prime(&g_camera);
        for (i = 0, m = 0; (i = ent_next(i, &id)) != 0 && m < SAME_STREET_PEOPLE;) {
            const Entity *e = ent_get(id);

            if (!e || people_index(e) < 0) { continue; }
            if (!round) { was_x[m] = e->x - g_camera.x; was_z[m] = e->z - g_camera.z; was_archive[m] = people_archive(e); n = m + 1; }
            else if (m < n && people_archive(e) == was_archive[m] && e->x - g_camera.x - was_x[m] < SAME_STREET_SLACK && was_x[m] - (e->x - g_camera.x) < SAME_STREET_SLACK &&
                     e->z - g_camera.z - was_z[m] < SAME_STREET_SLACK && was_z[m] - (e->z - g_camera.z) < SAME_STREET_SLACK) { same++; }
            m++;
        }
        /* The street lived in: its people walk, come and go, and the crowd's dice with them. */
        for (k = 0; !round && k < SAME_STREET_STEPS; k++) { seam_world_step(&g_camera, SAME_STREET_DT); }
    }
    printf("same street: %d of the first %d people stand where they stood, after the same save loaded twice\n", same, n);
    check_expect(n > 0 && same == n, "same street: one save loaded twice drew two different crowds on Daggerfall's streets");
}

static int haunting_cries;
static void count_haunting(int id) { if (id == 386) { haunting_cries++; } }

static void check_haunting(int indoors)
{
    GameState *state = (GameState *)game_state();
    df_u32 minutes = state->minutes, seed = state->random;
    df_u32 ticks = state->ticks, fraction = state->tick_fraction;
    int slot = quest_start("S0000977", 0);
    QbnOp *sound = 0;
    QuestState *q;
    int i;

    check_expect(slot >= 0, "haunting: could not start the shipped quest");
    if (slot < 0) { return; }
    q = &quest_runtime.slots[slot];
    for (i = 0; i < q->qbn.n_op; i++) {
        if (q->qbn.op[i].opcode == 84) { sound = &q->qbn.op[i]; }
        if (q->qbn.op[i].opcode == 9) { q->qbn.op[i].arg[3].value = -1; }
    }
    check_expect(sound != 0, "haunting: the shipped quest lacks its timed sound");
    if (!indoors) {
        /*
         * The haunted nights (docs/game-additions.md 79, ours): while the quest runs, in its town at its night, the eerie song and the cold cast; not by day, not with Lysandus
         * avenged (global 0), not in another town.
         */
        df_u8 *global = (df_u8 *)quest_globals();
        int r, k, was = global[HAUNT_LAID_GLOBAL];
        unsigned long night = minutes - minutes % MINUTES_PER_DAY + HAUNT_DAY_LAST + 1u, noon = minutes - minutes % MINUTES_PER_DAY + ECLIPSE_NOON;

        check_expect(events_town_underfoot(&r, &k), "haunted nights: the test does not stand in a town");
        check_expect(outdoors_haunted(r, k, night) && outdoors_haunted(r, k, night - (HAUNT_DAY_LAST + 1u) + HAUNT_DAY_FIRST - 1u),
                     "haunted nights: Daggerfall's streets at the haunting's hours are not haunted");
        check_expect(!outdoors_haunted(r, k, noon) && !outdoors_haunted(r, k, night - 1u) && !outdoors_haunted(r, k + 1, night),
                     "haunted nights: the day, the haunting's last day minute or another town is haunted");
        global[HAUNT_LAID_GLOBAL] = 1;
        check_expect(!outdoors_haunted(r, k, night), "haunted nights: the haunting outlives Lysandus avenged");
        global[HAUNT_LAID_GLOBAL] = (df_u8)was;
        state->minutes = night;
        seam_world_step(&g_camera, 0.0f);
        check_expect(sounds_event_song() == EVENT_SONG_HAUNTED && daylight_tinted(), "haunted nights: the haunted night has not the eerie song and a tint");
        state->minutes = noon;
        seam_world_step(&g_camera, 0.0f);
        check_expect(sounds_event_song() != EVENT_SONG_HAUNTED, "haunted nights: the eerie song kept by day");
        state->minutes = minutes;
    }
    if (sound) {
        /* Force its chance roll so the location and clocks are the only variables. */
        sound->arg[3].value = 100;
        state->minutes = minutes - minutes % 1440u + 1204u;
        state->ticks = state->tick_fraction = 0;
        haunting_cries = 0;
        set_sound(count_haunting);
        state_advance_ms(5000);
        check_expect(haunting_cries == !indoors,
                     indoors ? "haunting: the cry played inside a building" : "haunting: the live night on Daggerfall's streets did not play the cry");
        haunting_cries = 0;
        state_pass_minutes(60u);
        check_expect(haunting_cries == 0 && (indoors || sound->last_minutes == state->minutes),
                     "haunting: waiting played the cry or skipped the quest's minute updates");
        if (!indoors) {
            state->minutes = minutes - minutes % 1440u + 724u;
            state->ticks = state->tick_fraction = 0;
            state_advance_ms(5000);
            check_expect(haunting_cries == 0, "haunting: the cry played during the day");
        }
        set_sound(gfall_play_sound);
    }
    if (!indoors) {
        /*
         * The spectres themselves: op 9 puts the wraith and the ghost near the player on the street (quest_place_object with no place). The chance is forced; the hour, the
         * place and the streamed world's own way to a creature are what is tested. They never came: the placing knew only places loaded whole.
         */
        const Scene *scene = &seam_level()->scene;
        int before = dungeon_count(), frames, spectres = 0, tagged = 0, near = 0;

        for (i = 0; i < q->qbn.n_op; i++) {
            if (q->qbn.op[i].opcode == QOP_SPAWN_REPEAT) { q->qbn.op[i].arg[QARG_SPAWN_CHANCE].value = 100; q->qbn.op[i].last_minutes = 0; }
        }
        state->minutes = minutes - minutes % 1440u + 1204u;
        state->ticks = state->tick_fraction = 0;
        state_advance_ms(5000);
        check_expect(encounter_coming(), "haunting: night on Daggerfall's streets did not call a spectre");
        for (frames = 0; encounter_coming() && frames < ENCOUNTER_COMING_FRAMES_MOST; frames++) { encounter_update(scene, &g_camera); }
        for (i = before; i < dungeon_count(); i++) {
            const Entity *e = dungeon_entity(i);
            float dx = e->x - g_camera.x, dz = e->z - g_camera.z;

            if (dungeon_kind(i) != ENEMY_GHOST && dungeon_kind(i) != ENEMY_WRAITH) { continue; }
            spectres++;
            /* The quest's own, an encounter of the street with no key, and see-through as a ghost and a wraith are everywhere (ENT_TRANSLUCENT). */
            if (QUEST_FOE_IS(dungeon_quest(i)) && !e->key.thing && !(e->flags & ENT_KEPT) && encounter_outdoor_actor(e) && (e->flags & ENT_TRANSLUCENT)) { tagged++; }
            if (dx * dx + dz * dz >= (float)ENC_QUEST_INNER * ENC_QUEST_INNER && dx * dx + dz * dz <= (float)ENC_QUEST_OUTER * ENC_QUEST_OUTER) { near++; }
        }
        printf("haunting: %d spectre(s) on Daggerfall's streets after %d frames\n", spectres, frames);
        /* Both ops fall due in the same minute: the wraith and the ghost wait in a line for their pictures, and both come. */
        check_expect(spectres == 2 && tagged == spectres && near == spectres,
                     "haunting: the quest's wraith and ghost do not both stand near the player on Daggerfall's streets at night, see-through");
        check_expect(q->foe[0].live + q->foe[1].live == spectres, "haunting: the quest does not count its spectres on the street");
        {
            /* Left behind past the leash they are let go like any encounter of the street, and the quest knows they are gone. */
            Camera away = g_camera;

            away.x += ENC_OUTDOOR_RETIRE + ENC_QUEST_OUTER + 1;
            encounter_update(scene, &away);
            check_expect(dungeon_count() == before && q->foe[0].live + q->foe[1].live == 0,
                         "haunting: spectres left far behind stayed, or the quest still counts them");
        }
        /* A wait in the street (the rest's watch): the first that comes ends it, and no other comes while its hour runs out, though both ops fall due in it. */
        for (i = 0; i < q->qbn.n_op; i++) { if (q->qbn.op[i].opcode == QOP_SPAWN_REPEAT) { q->qbn.op[i].last_minutes = 0; } }
        encounter_rest_watch(1);
        check_expect(!encounter_rest_came(), "haunting: a rest that has just begun says a foe came");
        state_pass_minutes(MINUTES_PER_HOUR);
        check_expect(encounter_rest_came(), "haunting: an hour's wait in the haunted street was not told a spectre came");
        encounter_rest_watch(0);
        for (frames = 0; encounter_coming() && frames < ENCOUNTER_COMING_FRAMES_MOST; frames++) { encounter_update(scene, &g_camera); }
        check_expect(dungeon_count() == before + 1, "haunting: more than one spectre came in the hour of a wait");
        /* The next that fall due come as the first did. */
        for (i = 0; i < q->qbn.n_op; i++) { if (q->qbn.op[i].opcode == QOP_SPAWN_REPEAT) { q->qbn.op[i].last_minutes = 0; } }
        state_advance_ms(5000);
        for (frames = 0; encounter_coming() && frames < ENCOUNTER_COMING_FRAMES_MOST; frames++) { encounter_update(scene, &g_camera); }
        check_expect(dungeon_count() == before + 3, "haunting: no spectres came after the first were left behind");
        {
            /*
             * A save made with the spectres on the street, and its load (2026-12-02). They are creatures of the open sky, with no keep row, and a save held none of them: the load
             * left the street empty, and for good, since the quest had counted them made. Each has a row in the save now (encounter.h, EncounterRoll) and comes back where it stood,
             * the quest's own still, with the health it had. The old street's close at the load is a session's end: it lets its own spectres go and tells the loaded quest nothing
             * (it took one off the loaded quest's count for each).
             */
            float lx, ly, lz, was_x[ENCOUNTERS], was_z[ENCOUNTERS];
            int was_kind[ENCOUNTERS], was_health[ENCOUNTERS], made, live, n = 0, back = 0, k, loaded;

            for (i = before; i < dungeon_count() && n < ENCOUNTERS; i++) {
                const Entity *e = dungeon_entity(i);

                if (!QUEST_FOE_IS(dungeon_quest(i)) || !e->live || e->dead) { continue; }
                /* The first is wounded, so a spectre made afresh would not pass for it. */
                if (!n) { dungeon_put_back(i, dungeon_max_health(i) - 1, dungeon_max_health(i), 1, FOE_GIVE_UP); }
                was_x[n] = e->x - g_camera.x; was_z[n] = e->z - g_camera.z; was_kind[n] = dungeon_kind(i); was_health[n] = dungeon_health(i); n++;
            }
            made = q->foe[0].made + q->foe[1].made; live = q->foe[0].live + q->foe[1].live;
            /* The save is made where the player stands now. */
            state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
            loaded = seam_capture_world() && save_write(OPEN_SKY_SAVE) && save_read(OPEN_SKY_SAVE) && seam_open_place(1, 0, &lx, &ly, &lz) && seam_land(&g_camera, 1, 0);
            check_expect(loaded, "haunting: the save made among the spectres did not load");
            scene = &seam_level()->scene;
            for (slot = -1, k = 0; k < QUESTS; k++) { if (quest_at(k) && !strcmp(quest_at(k)->qbn.name, "S0000977")) { slot = k; } }
            check_expect(slot >= 0, "haunting: the quest is not running after the load");
            if (loaded && slot >= 0) {
                q = &quest_runtime.slots[slot];
                check_expect(n == 3 && encounter_owed() == n, "haunting: the load owes the street another number of spectres than the save was made among");
                for (frames = 0; encounter_owed() && frames < ENC_BACK_TRIES; frames++) { encounter_update(scene, &g_camera); }
                for (i = 0; i < dungeon_count(); i++) {
                    const Entity *e = dungeon_entity(i);

                    if (!QUEST_FOE_IS(dungeon_quest(i)) || !e->live || e->dead || !encounter_outdoor_actor(e)) { continue; }
                    for (k = 0; k < n; k++) {
                        float dx = e->x - g_camera.x - was_x[k], dz = e->z - g_camera.z - was_z[k];

                        if (dungeon_kind(i) == was_kind[k] && dungeon_health(i) == was_health[k] && dx * dx + dz * dz < (float)ENC_AT_OUTER * ENC_AT_OUTER) { back++; was_kind[k] = -1; break; }
                    }
                }
                check_expect(back == n && !encounter_owed(), "haunting: the spectres on the street at the save are not all back where they stood, as they were, after the load");
                check_expect(q->foe[0].made + q->foe[1].made == made && q->foe[0].live + q->foe[1].live == live,
                             "haunting: the load changed the quest's count of its spectres (the old street's close told the loaded quest they had left)");
            }
        }
        /* The quest over, its spectres go with it and leave their room to the street. */
        if (slot >= 0) { quest_end(slot); }
        encounter_update(scene, &g_camera);
        check_expect(dungeon_count() == before, "haunting: the quest's spectres outlived the quest");
    } else {
        quest_end(slot);
    }
    state->minutes = minutes; state->ticks = ticks; state->tick_fraction = fraction;
    random_seed(seed);
}

/* Three in the night, in minutes of the day: an hour every shop is shut at. */
#define HOURS_TEST_NIGHT_MINUTE 180
/* Two shelves of the weaponsmith's visit below: the box bought from and an untouched one, looked for again once the shop is left. */
static df_u32 g_shelf_kept, g_shelf_plain;

static void check_daggerfall_shop(void)
{
    static df_u32 items[SPELLBOOK_MOST];
    const TownBuilding *rows, *nearest = 0;
    const Scene *scene;
    const Usable *door = 0;
    df_u32 inn = 0;
    int region, index, block, record, i, j, count, arrows = 0, music_tested;
    float x, z, best = 0.0f;
    df_u32 stream;

    if (!travel_town_here(&g_camera, &region, &index, &x, &z, &block, &record)) {
        check_expect(0, "shop: could not locate Daggerfall's town blocks");
        return;
    }
    rows = town_buildings(region, index, &count);
    for (i = 0; rows && i < count; i++) {
        float dx = rows[i].x - x, dz = rows[i].z - z;
        float distance = dx*dx + dz*dz;

        if (!inn && rows[i].type == BUILDING_TAVERN) { inn = gfall_building_id(&rows[i]); }
        if (rows[i].type == BUILDING_WEAPONS && (!nearest || distance < best)) {
            nearest = &rows[i]; best = distance;
        }
    }
    check_expect(nearest != 0, "shop: no weaponsmith in Daggerfall's building list");
    if (!nearest) { return; }
    block = nearest->block; record = nearest->record;
    move_place(g_camera.x + nearest->x - x, g_camera.y, g_camera.z + nearest->z - z, 0);
    move_camera(&g_camera);
    seam_world_step(&g_camera, 0.05f);
    scene = &seam_level()->scene;
    for (i = 0; i < scene->nusables; i++) {
        const Usable *u = &scene->usables[i];

        if (u->kind == USE_PASSAGE && u->what == 1 && u->reach > 0 && u->tag == ((block << 8) | record)) {
            door = u; break;
        }
    }
    check_expect(door != 0, "shop: no weaponsmith door in Daggerfall's loaded blocks");
    if (!door) { return; }
    state_pass_minutes((720u + 1440u - game_state()->minutes % 1440u) % 1440u);
    check_expect(test_passage(door) && change(), "shop: the Daggerfall weaponsmith door did not open at noon");
    if (world_where()->where.kind != WHERE_INSIDE) { return; }
    scene = &seam_level()->scene;
    /*
     * A building has one key: the place's (the keep, the chests, the piles, the map, the seed) is the one its shop, its doors and the bank go by. The place's left the block out, so
     * buildings of one town with the same record number shared everything kept; and no two buildings of the town share a key.
     */
    {
        int type, faction, quality, shared = 0;
        unsigned place = 0;

        check_expect(travel_building(&type, &faction, &quality, &place) && place && travel_place_key() == place && object_at(WORLD_ROOT)->place_key == place,
                     "place key: a building's inside is not keyed as its shop and its doors are");
        check_expect(!scene->nmovers || scene->movers[0].key.place == place, "place key: the keep's rows of a building are not under the building's key");
        for (i = 0; rows && i < count; i++) {
            for (j = i + 1; j < count; j++) {
                if ((rows[i].block != rows[j].block || rows[i].record != rows[j].record) &&
                    town_building_key(region, index, rows[i].block, rows[i].record) == town_building_key(region, index, rows[j].block, rows[j].record)) { shared++; }
            }
        }
        check_expect(count > 1 && shared == 0, "place key: two buildings of Daggerfall share a key");
    }
    /*
     * People by the hours (building_update_open_state): as the player comes in, and after a load inside, nobody whom no quest has taken stands in a building that is shut. The smith is
     * there at noon and is not at three in the night.
     */
    {
        GameState *state = (GameState *)game_state();
        LawState law = *law_state();
        df_u32 noon_minute = state->minutes;
        float lx, ly, lz;
        int at_noon, at_night, back;

        at_noon = world_people_count(travel_whole_world());
        move_camera(&g_camera); state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
        state->minutes = noon_minute - noon_minute % MINUTES_PER_DAY + MINUTES_PER_DAY + HOURS_TEST_NIGHT_MINUTE;
        check_expect(seam_capture_world() && save_write(7) && save_read(7) && seam_open_place(1, 0, &lx, &ly, &lz) && seam_land(&g_camera, 1, 0), "hours: the shop did not load at night");
        at_night = world_people_count(travel_whole_world());
        state->minutes = noon_minute;
        check_expect(seam_capture_world() && save_write(7) && save_read(7) && seam_open_place(1, 0, &lx, &ly, &lz) && seam_land(&g_camera, 1, 0), "hours: the shop did not load at noon again");
        back = world_people_count(travel_whole_world());
        check_expect(at_noon > 0 && at_night == 0 && back == at_noon, "hours: the smith is not at his shop by day, or is at night when it is shut");
        *law_state() = law; guards_reset(); law_state()->crime = law.crime;
        seam_creatures(&g_camera);
        scene = &seam_level()->scene;
    }
    /* The loads below put the game's random stream back to where each save was made: it is set back at the end, so the checks after this one draw what they always drew. */
    stream = game_state()->random;
    /* The counter things are sold on is found by its key, never by an id of the game before: after a load that id is another container's, and the sale took what lay in it. */
    {
        float lx, ly, lz;
        df_u32 counter, pile;

        move_camera(&g_camera); state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
        check_expect(seam_capture_world() && save_write(7), "counter: the game did not save in the shop");
        /* The smith's panel, then its Sell button. */
        check_expect(possessions_service(SERVICE_REPAIR), "counter: the smith's panel did not open");
        possessions_close();
        gfall_service_act(SERVICE_SELL_ITEMS);
        counter = possessions_state()->remote;
        check_expect(possessions_state()->trade == MARKET_SELL && counter, "counter: the shop did not open its counter to sell on");
        possessions_close();
        check_expect(save_read(7) && seam_open_place(1, 0, &lx, &ly, &lz) && seam_land(&g_camera, 1, 0), "counter: the save made in the shop did not load");
        seam_creatures(&g_camera);
        scene = &seam_level()->scene;
        /* A container of the loaded game under the id the counter had, with a thing in it. */
        pile = object_new(RECORD_CONTAINER, WORLD_ROOT, 0, 1);
        check_expect(pile && (pile == counter || object_at(counter) != 0) && item_create(pile, ITEM_GROUP_WEAPON, WEAPON_ARROW, 0),
                     "counter: no container of the loaded game took the old counter's id (the test no longer tests the leak)");
        check_expect(possessions_service(SERVICE_REPAIR), "counter: the smith's panel did not open after the load");
        possessions_close();
        gfall_service_act(SERVICE_SELL_ITEMS);
        check_expect(possessions_state()->trade == MARKET_SELL && possessions_state()->remote && possessions_state()->remote != pile &&
                     !inventory_rows(possessions_state()->remote, -1, 0, 0),
                     "counter: after a load the things of another container lay on the shop's counter");
        possessions_close();
        shelf_discard(pile);
    }
    /*
     * The shelves and a load made in the shop (2026-11-29). A shelf's box is known by its building and its shelf, not by an id remembered across the load: a shelf opened before the load
     * opens after it, two shelves never share a box, a shelf something was bought from comes back as it was left, and a kept shelf is no pile on the shop's floor.
     */
    {
        float lx, ly, lz;
        int first = -1, second = -1, sprites, usables, held;
        df_u32 box_first, box_second;

        for (i = 0; i < scene->nusables; i++) {
            if (scene->usables[i].kind != USE_OTHER || scene->usables[i].what != OTHER_SHELF) { continue; }
            if (first < 0) { first = i; } else if (second < 0) { second = i; }
        }
        check_expect(first >= 0 && second >= 0, "shelves: the weaponsmith has no two shelves to test with");
        if (first >= 0 && second >= 0) {
            seam_creatures(&g_camera);
            sprites = scene->nsprites; usables = scene->nusables;
            move_camera(&g_camera); state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
            check_expect(seam_capture_world() && save_write(7), "shelves: the game did not save in the shop");
            gfall_shelf_used(first, scene->usables[first].tag);
            box_first = possessions_state()->remote; possessions_close();
            check_expect(box_first && object_at(box_first), "shelves: the first shelf did not open");
            check_expect(save_read(7) && seam_open_place(1, 0, &lx, &ly, &lz) && seam_land(&g_camera, 1, 0), "shelves: the save made in the shop did not load");
            seam_creatures(&g_camera);
            scene = &seam_level()->scene;
            /* The other shelf first: in the loaded game its new box takes the id the first shelf's had. */
            gfall_shelf_used(second, scene->usables[second].tag);
            box_second = possessions_state()->remote; possessions_close();
            gfall_shelf_used(first, scene->usables[first].tag);
            check_expect(possessions_state()->trade == MARKET_BUY && possessions_state()->remote && possessions_state()->remote != box_second,
                         "shelves: after a load two shelves shared one box (an id remembered from the game before)");
            box_first = possessions_state()->remote; possessions_close();
            /* Bought from: the shelf is kept as it is. A save and a load in the shop find the same box, not a shelf stocked again. */
            held = inventory_rows(box_first, -1, 0, 0);
            if (object_edit(box_first)) { object_edit(box_first)->flags |= BOX_MODIFIED; }
            seam_creatures(&g_camera);
            check_expect(scene->nsprites == sprites && scene->nusables == usables, "shelves: a kept shelf was drawn as a pile on the shop's floor");
            move_camera(&g_camera); state_pose(g_camera.x, g_camera.y, g_camera.z, move_yaw(), 0); state_capture_motion();
            check_expect(seam_capture_world() && save_write(7) && save_read(7) && seam_open_place(1, 0, &lx, &ly, &lz) && seam_land(&g_camera, 1, 0),
                         "shelves: the save with a shelf bought from did not load");
            seam_creatures(&g_camera);
            scene = &seam_level()->scene;
            gfall_shelf_used(first, scene->usables[first].tag);
            check_expect(possessions_state()->remote == box_first && inventory_rows(box_first, -1, 0, 0) == held,
                         "shelves: a shelf bought from was stocked again after a load in the shop");
            possessions_close();
            gfall_shelf_used(second, scene->usables[second].tag);
            check_expect(possessions_state()->remote == box_second, "shelves: an untouched shelf opened before the save was not found again after the load");
            possessions_close();
            g_shelf_kept = box_first; g_shelf_plain = box_second;
        }
    }
    random_seed(stream);
    for (i = 0; i < scene->nusables && !arrows; i++) {
        const Usable *u = &scene->usables[i];

        if (u->kind != USE_OTHER || u->what != OTHER_SHELF || !gfall_shelf_used(i, u->tag)) { continue; }
        if (possessions_state()->trade == MARKET_BUY) {
            count = inventory_list(possessions_state()->remote, 0, items, SPELLBOOK_MOST);
            for (j = 0; j < count && j < (int)(sizeof(items)/sizeof(items[0])); j++) {
                const ObjectInfo *item = object_at(items[j]);

                if (item && item->group == ITEM_GROUP_WEAPON && item->index == WEAPON_ARROW) { arrows += item->count; }
            }
        }
        possessions_close();
    }
    check_expect(arrows > 0, "shop: the Daggerfall weaponsmith had no arrows for sale on its shelves");
    check_haunting(1);
    music_tested = check_shop_music();
    {
        GameState *state = (GameState *)game_state();
        df_u32 minutes = state->minutes;
        RoomInfo *room = &lodging_state()->room[0];
        RoomInfo previous = *room;
        const Possessions *view = possessions_state();

        state->minutes = minutes - minutes % (360u * 1440u) + 14u * 1440u + 720u;
        room->building = inn;
        room->expires = state->minutes + 15u * 60u;
        msg_clear();
        door = passage(2);
        check_expect(door && test_passage(door) && change(), "shop: could not leave the Daggerfall weaponsmith");
        /* Left: the shelf nothing was bought from is let go, the one bought from is kept for the next visit. */
        check_expect(g_shelf_kept && object_at(g_shelf_kept) && g_shelf_plain && !object_at(g_shelf_plain),
                     "shelves: leaving the shop did not let go the untouched shelf and keep the one bought from");
        check_expect(view->page == VIEW_MESSAGE && strstr(view->notice, "South Wind's Prayer") &&
                     strstr(view->notice, "in Daggerfall") && strstr(view->notice, "Town's temples") &&
                     strstr(view->notice, "usual price") && !strchr(view->notice, '%'),
                     "holiday arrival shows the complete South Wind's Prayer parchment with its town macros expanded");
        check_expect(inn && strstr(message_line(), "You have a room at") && strstr(message_line(), "for 16 hours."),
                     "holiday arrival also retains the rented-room reminder in the HUD feed");
        possessions_close(); msg_clear();
        *room = previous;
        state->minutes = minutes;
    }
    if (music_tested && world_where()->where.kind == WHERE_WORLD) {
        Weather weather = {0};
        const Level *level = seam_level();

        ambience_frame(level, &g_camera, &weather, 0, 0, 0);
        check_expect(level->sound && !strcmp(music_name(), level->sound->song(level->sound, weather.kind, 0)),
                     "shop music: the first street frame kept the indoor override");
        check_haunting(0);
        check_open_sky_save();
        check_open_sky_share();
        check_open_sky_body();
        check_street_spots();
        check_hour_bell_town();
        check_same_street();
    }
}

/*
 * A library's shelves are read from, not bought from (shelf_open, click.c 358): the shelf lists its books by title, the one chosen opens to read, and nothing is sold or
 * taken. Until 2026-12-01 every shelf opened the shop's buy screen, a library's too (the user's report). In Daggerfall's own library, at noon.
 */
static void check_daggerfall_library(void)
{
    GameState *state = (GameState *)game_state();
    GuildsState guilds = *guilds_state();
    const TownBuilding *rows, *nearest = 0;
    const Scene *scene;
    const Usable *door = 0;
    df_u32 minutes = state->minutes, stream = state->random;
    int region, index, block, record, i, count, shelf = -1, books, clicks;
    float x, z, best = 0.0f;

    /* The rule by building type, whoever the player is: the shops sell, a library is read, and a furniture store's, a tavern's and a house's shelves do nothing. */
    guilds_clear();
    check_expect(shelf_use(BUILDING_LIBRARY) == SHELF_USE_BOOKS_READ && shelf_use(BUILDING_BOOKSELLER) == SHELF_USE_BOOKS_SOLD &&
                 shelf_use(BUILDING_WEAPONS) == SHELF_USE_STOCK && shelf_use(BUILDING_ALCHEMIST) == SHELF_USE_STOCK && shelf_use(BUILDING_PAWN) == SHELF_USE_STOCK &&
                 shelf_use(BUILDING_FURNITURE) == SHELF_USE_NONE && shelf_use(BUILDING_TAVERN) == SHELF_USE_NONE && shelf_use(BUILDING_HOUSE1) == SHELF_USE_NONE,
                 "library: a shelf's use by its building's type is not FALL.EXE's");
    /* A guild hall's books are the Mages Guild's members', a temple's its members'; a stranger is refused. */
    check_expect(shelf_use(BUILDING_GUILD_HALL) == SHELF_USE_MEMBERS && shelf_use(BUILDING_TEMPLE) == SHELF_USE_MEMBERS, "library: a stranger reads a guild hall's or a temple's books");
    guilds_state()->m[0].used = 1; guilds_state()->m[0].kind = GUILD_MAGES;
    check_expect(shelf_use(BUILDING_GUILD_HALL) == SHELF_USE_BOOKS_READ && shelf_use(BUILDING_TEMPLE) == SHELF_USE_MEMBERS, "library: a mage does not read the guild hall's books, or reads a temple's");
    guilds_state()->m[0].kind = KIND_TEMPLE;
    check_expect(shelf_use(BUILDING_GUILD_HALL) == SHELF_USE_MEMBERS && shelf_use(BUILDING_TEMPLE) == SHELF_USE_BOOKS_READ, "library: a temple's member does not read its books, or reads the guild hall's");
    *guilds_state() = guilds;

    if (world_where()->where.kind != WHERE_WORLD || !travel_town_here(&g_camera, &region, &index, &x, &z, &block, &record)) {
        check_expect(0, "library: not in Daggerfall's streets to look for its library");
        return;
    }
    rows = town_buildings(region, index, &count);
    for (i = 0; rows && i < count; i++) {
        float dx = rows[i].x - x, dz = rows[i].z - z;

        if (rows[i].type == BUILDING_LIBRARY && (!nearest || dx * dx + dz * dz < best)) { nearest = &rows[i]; best = dx * dx + dz * dz; }
    }
    check_expect(nearest != 0, "library: no library in Daggerfall's building list");
    if (!nearest) { return; }
    block = nearest->block; record = nearest->record;
    move_place(g_camera.x + nearest->x - x, g_camera.y, g_camera.z + nearest->z - z, 0);
    move_camera(&g_camera);
    seam_world_step(&g_camera, 0.05f);
    scene = &seam_level()->scene;
    for (i = 0; i < scene->nusables; i++) {
        const Usable *u = &scene->usables[i];

        if (u->kind == USE_PASSAGE && u->what == 1 && u->reach > 0 && u->tag == ((block << 8) | record)) { door = u; break; }
    }
    check_expect(door != 0, "library: no door of Daggerfall's library in the loaded blocks");
    if (!door) { return; }
    state_pass_minutes((720u + 1440u - game_state()->minutes % 1440u) % 1440u);
    check_expect(test_passage(door) && change() && world_where()->where.kind == WHERE_INSIDE, "library: Daggerfall's library did not open at noon");
    if (world_where()->where.kind != WHERE_INSIDE) { state->minutes = minutes; random_seed(stream); return; }
    scene = &seam_level()->scene;
    for (i = 0; i < scene->nusables && shelf < 0; i++) {
        if (scene->usables[i].kind == USE_OTHER && scene->usables[i].what == OTHER_SHELF) { shelf = i; }
    }
    check_expect(shelf >= 0, "library: Daggerfall's library has no shelf");
    if (shelf >= 0) {
        possessions_close();
        gfall_shelf_used(shelf, scene->usables[shelf].tag);
        books = possessions_state()->list_count;
        check_expect(possessions_state()->prompt == PROMPT_LIST && books >= 1 && possessions_state()->list[0][0] && !possessions_state()->trade && possessions_state()->page != VIEW_INVENTORY,
                     "library: a shelf did not list its books to read (it opened the shop's buy screen until 2026-12-01)");
        printf("library: a shelf of Daggerfall's library lists %d book(s), the first \"%s\"\n", books, books ? possessions_state()->list[0] : "");
        /* The first title chosen: the book opens to read. */
        click_at(POPUP_X + POPUP_W / 2, POPUP_Y + POPUP_ROW / 2);
        check_expect(possessions_state()->page == VIEW_BOOK && possessions_state()->prompt != PROMPT_LIST, "library: the book chosen from the shelf's list did not open to read");
        for (clicks = 0; clicks < MESSAGE_PAGES_MOST && possessions_state()->page != VIEW_NONE; clicks++) { possessions_close(); }
        check_expect(possessions_state()->page == VIEW_NONE && state->mode == GAME_WORLD, "library: the book closed, the game is not back in the world");
        /* The same shelf again holds the same books: reading took none, and made no more. */
        gfall_shelf_used(shelf, scene->usables[shelf].tag);
        check_expect(possessions_state()->prompt == PROMPT_LIST && possessions_state()->list_count == books && !possessions_state()->trade,
                     "library: the shelf does not list the same books the second time");
        for (clicks = 0; clicks < MESSAGE_PAGES_MOST && possessions_state()->page != VIEW_NONE; clicks++) { possessions_close(); }
    }
    door = passage(2);
    check_expect(door && test_passage(door) && change(), "library: could not leave Daggerfall's library");
    for (clicks = 0; clicks < MESSAGE_PAGES_MOST && possessions_state()->page != VIEW_NONE; clicks++) { possessions_close(); }
    msg_clear();
    state->minutes = minutes;
    random_seed(stream);
}

static void check_transport_key(void)
{
    df_u32 horse = item_create(game_state()->inventory_id, ITEM_GROUP_TRANSPORT, 1, 0);
    df_u32 cart = item_create(game_state()->inventory_id, ITEM_GROUP_TRANSPORT, 0, 0);
    const Scene *scene = &seam_level()->scene;
    const Possessions *menu = possessions_state();
    PlayIn input = {0};
    MoveIn idle = {0};
    CfaPicture riding;
    float x, y, z;
    int i;

    idle.region = STEER_CENTRE; idle.dt = 0.05f;
    for (i = 0; i < 16 && !move_body()->grounded; i++) { move_frame(scene, &idle); }
    move_camera(&g_camera);
    input.pressed[TRANSPORT] = 1;
    play_frame(&input, &g_camera, scene);
    check_expect(horse && cart && menu->page == VIEW_TRANSPORT && menu->transport_enabled == 23u,
                 "transport: the key offers the carried horse and cart without a ship");
    {
        ImgPicture base, inactive;
        const df_u8 *pixels;
        int row, good = 1;

        seam_present();
        pixels = seam_screen(0);
        if (pixels && img_load("MOVE00I0.IMG", &base) && img_load("MOVE01I0.IMG", &inactive)) {
            for (row = 0; row < base.height; row++) {
                int col, y = base.y + row;

                for (col = 0; col < base.width; col++) {
                    int x = base.x + col;
                    int ship = y >= 78 && y < 87 && x >= 99 && x < 221;
                    int color = ship ? inactive.pixels[(27 + y - 78) * inactive.width + x - 99] : base.pixels[row * base.width + col];

                    good &= pixels[y * 320 + x] == color;
                }
            }
            check_expect(good && !pixels[0] && !seam_screen_covers(), "transport: the panel and disabled ship art must be drawn over the world");
        } else { check_expect(0, "transport: MOVE panel assets did not load"); }
    }
    click_at(160, 82);
    check_expect(menu->page == VIEW_TRANSPORT && !play_travel_asked(), "transport: an unavailable ship leaves the chooser open");
    click_at(160, 64);
    check_expect(move_mounted() == MOUNT_HORSE && menu->page == VIEW_NONE, "transport: choosing Horse did not mount");
    if (passage(DOOR_ENTER)) {
        check_expect(test_passage(passage(DOOR_ENTER)) && !play_travel_asked(), "transport: a building let the player ride inside");
    }
    check_expect(cfa_load("MRED00I0.CFA", &riding) && riding.frames == 4 && riding.y == 49, "transport: horse riding frames did not decode");
    check_expect(cfa_load("MRED01I0.CFA", &riding) && riding.frames == 4 && riding.y == 49, "transport: cart riding frames did not decode");
    state_capture_motion();
    check_expect(seam_capture_world() && save_write(8) && save_read(8) && seam_open_place(1, 0, &x, &y, &z), "transport: the mounted save could not be reopened");
    check_expect(seam_land(&g_camera, 1, 0), "transport: land in the reopened world");
    scene = &seam_level()->scene;
    check_expect(move_mounted() == MOUNT_HORSE, "transport: reloading did not restore the horse");
    fs_delete("gfall\\saves\\S0008.SAV");
    play_frame(&input, &g_camera, scene);
    click_at(160, 55);
    check_expect(!move_mounted() && menu->page == VIEW_NONE, "transport: choosing On foot did not dismount");
    object_delete(horse); object_delete(cart);
}

static int tavern_map_name(int region, int index, int tag, char *name, int cap, int hover)
{
    const TownBuilding *t = town_building(region, index, tag >> 8, tag & 255);
    const df_u8 *pixels;
    int x, y, found;

    if (!t || !gfall_building_map_name(t, region, index, name, cap)) { return 0; }
    if (!hover) { return 1; }
    if (!townmap_open(region, index, t->x, t->z, 0)) { return 0; }
    townmap_compose();
    pixels = townmap_pixels();
    found = 0;
    for (y = 1; y < 170 && !found; y++) {
        for (x = 1; x < 319; x++) {
            if (pixels[y * 320 + x] != townmap_colour(BUILDING_TAVERN + 1, 0)) { continue; }
            townmap_point(x, y);
            if (!strcmp(townmap_line(), name)) { found = 1; break; }
        }
    }
    /*
     * The map under the hand's line is kept between composes (townmap.c, g_base): the picture with the tavern's name over it, composed on the kept
     * layer, is the picture a map opened afresh composes with the same name over it, and the same again after a zoom in and out made the layer twice.
     */
    if (found) {
        static df_u8 kept[CANVAS_BYTES];
        int same;

        townmap_compose();
        mem_copy(kept, townmap_pixels(), CANVAS_BYTES);
        townmap_close();
        same = townmap_open(region, index, t->x, t->z, 0);
        if (same) {
            townmap_point(x, y);
            townmap_compose();
            same = mem_same(kept, townmap_pixels(), CANVAS_BYTES);
            townmap_wheel(1); townmap_compose(); townmap_wheel(-1); townmap_compose();
            same = same && mem_same(kept, townmap_pixels(), CANVAS_BYTES);
        }
        check_expect(same, "the town map composed on its kept layer is not the map composed afresh");
    }
    townmap_close();
    return found;
}

/* Rest encounters tried at the start of the hold, each under its own seed. */
#define REST_ENCOUNTER_TRIES 24
#define REST_ENCOUNTER_SEED 1000u
#define REST_ENCOUNTER_SERIALS 100000u
/*
 * Wading and footsteps (move.h, steps.h): on a water tile of the land the view sinks, the walk is the swimmer's, running and crouching do nothing, no rest is allowed and the step is a
 * splash; on dry land the steps are the land's two clips in turn. A pond's tile in Daggerfall city, in world units, found by a scan of the city's ground tiles.
 */
#define WADE_POND_WX 6798892.0
#define WADE_POND_WZ 9391328.0
/* The frames the test stands (the view's sink eased), and walks: a second at this step. */
#define WADE_FRAMES 30
#define WADE_DT (1.0f/30.0f)
#define WADE_HEARD 32
static int g_wade_heard[WADE_HEARD], g_wade_nheard;
static void wade_hear(int id) { if (g_wade_nheard < WADE_HEARD) { g_wade_heard[g_wade_nheard++] = id; } }

static void check_wading(void)
{
    static unsigned char held[64], pressed[64];
    MoveIn in;
    Camera cam;
    const Scene *scene;
    double wx, wz, dry_x = 0, dry_z = 0;
    float ground = 0, dry_ground = 0, x0, z0, walked, slow, fast;
    int town, ox, oz, i, dx, dz, have_dry = 0, splashes = 0, others = 0, land_first = 0, land_second = 0;

    /* The kinds of step, each way (footstep_sounds). */
    check_expect(footstep_kind(WHERE_WORLD, 0, WATER_DRY, 0, 0) == STEP_LAND && footstep_kind(WHERE_WORLD, 0, WATER_DRY, 1, 0) == STEP_SNOW && footstep_kind(WHERE_INSIDE, 0, WATER_DRY, 1, 0) == STEP_WOOD &&
                 footstep_kind(WHERE_DUNGEON, 0, WATER_DRY, 0, 0) == STEP_STONE && footstep_kind(WHERE_DUNGEON, 0, WATER_FEET, 0, 0) == STEP_SHALLOW && footstep_kind(WHERE_DUNGEON, 0, WATER_WAIST, 0, 0) == STEP_SPLASH &&
                 footstep_kind(WHERE_DUNGEON, 0, WATER_HEAD, 0, 0) < 0 && footstep_kind(WHERE_WORLD, 0, WATER_DRY, 1, 1) == STEP_SPLASH, "steps: a place's kind of step is not the original's");
    /* A dungeon floor's own kind: wood and earth by the plane's byte, stone for a byte past the five; a floor's kind means nothing out of a dungeon. */
    check_expect(footstep_kind(WHERE_DUNGEON, STEP_WOOD, WATER_DRY, 0, 0) == STEP_WOOD && footstep_kind(WHERE_DUNGEON, STEP_LAND, WATER_DRY, 0, 0) == STEP_LAND &&
                 footstep_kind(WHERE_DUNGEON, STEP_SPLASH, WATER_DRY, 0, 0) == STEP_STONE && footstep_kind(WHERE_DUNGEON, 200, WATER_DRY, 0, 0) == STEP_STONE &&
                 footstep_kind(WHERE_WORLD, STEP_WOOD, WATER_DRY, 0, 0) == STEP_LAND && footstep_kind(WHERE_INSIDE, STEP_LAND, WATER_DRY, 0, 0) == STEP_WOOD &&
                 footstep_kind(WHERE_DUNGEON, STEP_WOOD, WATER_FEET, 0, 0) == STEP_SHALLOW, "steps: a dungeon floor's own kind does not pick its step");
    check_expect(footstep_sound(STEP_STONE, 0) == 53 && footstep_sound(STEP_STONE, 1) == 74 && footstep_sound(STEP_WOOD, 0) == 57 && footstep_sound(STEP_WOOD, 1) == 77 && footstep_sound(STEP_LAND, 0) == 54 &&
                 footstep_sound(STEP_LAND, 1) == 75 && footstep_sound(STEP_SNOW, 0) == 55 && footstep_sound(STEP_SNOW, 1) == 76 && footstep_sound(STEP_SHALLOW, 0) == 56 && footstep_sound(STEP_SHALLOW, 1) == 78 &&
                 footstep_sound(STEP_SPLASH, 0) == 90 && footstep_sound(STEP_SPLASH, 1) == 90 && footstep_sound(STEP_KINDS, 0) == 0, "steps: the clips are not footstep_sound_ids'");

    town = dungeon_outside(17, 50026);
    if (town < 0 || !travel_go_to_town(17, town) || !change()) { check_expect(0, "wading: could not go to Daggerfall"); return; }
    weather_force(WEATHER_SUNNY); weather_advance(100000.0f);
    wx = (double)((long)(WADE_POND_WX/TERRAIN_TILE))*TERRAIN_TILE+TERRAIN_TILE/2; wz = (double)((long)(WADE_POND_WZ/TERRAIN_TILE))*TERRAIN_TILE+TERRAIN_TILE/2;
    stream_origin(&ox, &oz);
    move_place((float)(wx-(double)ox*STREAM_CHUNK), wild_ground(wx, wz)+WALK_EYE, (float)(wz-(double)oz*STREAM_CHUNK), 0);
    move_camera(&cam);
    seam_world_step(&cam, 0);
    scene = &seam_level()->scene;
    check_expect(wild_tile(wx, wz, &ground) == WILD_TILE_WATER, "wading: the pond's tile in Daggerfall is not water");
    /* A dry tile beside it, to walk on after. */
    for (dz = -1; dz <= 1 && !have_dry; dz++) {
        for (dx = -1; dx <= 1 && !have_dry; dx++) {
            int tile = wild_tile(wx+dx*(double)TERRAIN_TILE, wz+dz*(double)TERRAIN_TILE, &dry_ground);

            if (tile > WILD_TILE_WATER) { have_dry = 1; dry_x = wx+dx*(double)TERRAIN_TILE; dry_z = wz+dz*(double)TERRAIN_TILE; }
        }
    }
    check_expect(have_dry, "wading: the pond has no dry tile beside it");
    check_expect(wild_tile(-1.0, wz, 0) < 0 && wild_tile(wx+64.0*STREAM_CHUNK, wz, 0) < 0, "wading: a tile of a chunk not loaded was answered");

    mem_zero(&in, sizeof(in)); mem_zero(held, sizeof(held)); mem_zero(pressed, sizeof(pressed));
    in.dt = WADE_DT; in.held = held; in.pressed = pressed; in.region = -1; in.view_mode = 1;
    set_sound(wade_hear);
    stream_origin(&ox, &oz);
    move_place((float)(wx-(double)ox*STREAM_CHUNK), ground+WALK_EYE, (float)(wz-(double)oz*STREAM_CHUNK), 0);
    for (i = 0; i < WADE_FRAMES; i++) { move_frame(scene, &in); footsteps_frame(); }
    move_camera(&cam);
    check_expect(move_wading() && !move_in_water(), "wading: standing on the pond is not wading");
    check_expect(check_near(cam.y-move_body()->feet[1], WALK_EYE-WADE_EYE_DROP, 0.5f), "wading: the view did not sink by the drop");
    check_expect(!rest_open(scene, &cam), "wading: a rest was allowed in the land's water");
    /* The view sways while wading: over four seconds the roll goes both ways and never past the table's most; on dry land (below) it is none. */
    {
        float least = 0.0f, most = 0.0f, limit = (float)SWAY_ROLL_MOST * (DF_TAU / (float)ANGLE_FULL);
        int f;

        for (f = 0; f < WADE_FRAMES * 4; f++) {
            move_frame(scene, &in);
            if (move_roll() < least) { least = move_roll(); }
            if (move_roll() > most) { most = move_roll(); }
        }
        check_expect(most > limit * 0.9f && most <= limit * 1.001f && least < -limit * 0.9f && least >= -limit * 1.001f, "wading: the view does not sway a degree and a quarter either way");
    }
    /* The crouch key does nothing; a second forward, with the run key held, is the swimmer's walk and no faster. */
    pressed[CROUCH] = 1; move_frame(scene, &in); pressed[CROUCH] = 0;
    check_expect(!move_crouched(), "wading: the crouch key crouched in the water");
    slow = (float)ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, character_state()->skill[SKILL_RUNNING], 1, character_state()->skill[SKILL_SWIMMING]);
    fast = (float)ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, character_state()->skill[SKILL_RUNNING], 0, character_state()->skill[SKILL_SWIMMING]);
    x0 = move_body()->feet[0]; z0 = move_body()->feet[2];
    held[FORWARD] = 1; held[RUN] = 1; g_wade_nheard = 0;
    for (i = 0; i < WADE_FRAMES; i++) { move_frame(scene, &in); footsteps_frame(); }
    walked = df_sqrt((move_body()->feet[0]-x0)*(move_body()->feet[0]-x0)+(move_body()->feet[2]-z0)*(move_body()->feet[2]-z0));
    check_expect(walked > slow*0.5f && walked <= slow*1.1f && slow*2.0f < fast, "wading: a second's walk in the water is not the swimmer's quarter speed");
    /* On across the tile until a step sounds (a stride is two seconds of this walk): a splash, nothing else. */
    for (i = 0; i < WADE_FRAMES*2 && move_wading() && !g_wade_nheard; i++) { move_frame(scene, &in); footsteps_frame(); }
    for (i = 0; i < g_wade_nheard; i++) { if (g_wade_heard[i] == footstep_sound(STEP_SPLASH, 0)) { splashes++; } else { others++; } }
    check_expect(splashes >= 1 && !others, "wading: the steps in the water are not splashes");
    held[FORWARD] = held[RUN] = 0;

    /* Dry land beside it: no wading, the view back up, and the land's two clips in turn. */
    if (have_dry) {
        stream_origin(&ox, &oz);
        move_place((float)(dry_x-(double)ox*STREAM_CHUNK), dry_ground+WALK_EYE, (float)(dry_z-(double)oz*STREAM_CHUNK), 0);
        for (i = 0; i < WADE_FRAMES; i++) { move_frame(scene, &in); footsteps_frame(); }
        move_camera(&cam);
        check_expect(!move_wading() && check_near(cam.y-move_body()->feet[1], WALK_EYE, 0.5f), "wading: dry land beside the pond wades, or the view stayed sunk");
        check_expect(move_roll() == 0.0f, "wading: the view sways on dry land");
        g_wade_nheard = 0; held[FORWARD] = 1;
        for (i = 0; i < WADE_FRAMES*2 && !move_wading(); i++) { move_frame(scene, &in); footsteps_frame(); }
        held[FORWARD] = 0;
        for (i = 0; i < g_wade_nheard; i++) {
            if (g_wade_heard[i] == footstep_sound(STEP_LAND, 0)) { land_first++; }
            if (g_wade_heard[i] == footstep_sound(STEP_LAND, 1)) { land_second++; }
        }
        check_expect(land_first >= 1 && (g_wade_nheard < 2 || land_second >= 1) && land_first-land_second <= 1 && land_second-land_first <= 1, "steps: dry land's steps are not its two clips in turn");
    }
    set_sound(gfall_play_sound);
}

/*
 * A rest's encounter in the hold, where the player starts (VM report, 2026-11-30): the creature stands on the player's own level, not on top of the ceiling over them (the floor search
 * took the highest floor within its climb: 8 of 8 stood 256 or 384 over the feet), and a living creature's gear is not shown as a loot pile where the creature was made (an encounter's
 * key had the bit a dropped pile is told by).
 */
static void check_rest_encounter(void)
{
    GameState *state = (GameState *)game_state();
    df_u32 stream = state->random;
    const Scene *scene = &seam_level()->scene;
    df_u32 serial = encounter_state()->serial;
    int t, made = 0, off_level = 0, piles = 0, geared = 0;

    /* Serials no earlier suite has used: a row left in the keep under a serial to come would put the new creature where that one stood. */
    encounter_state()->serial += REST_ENCOUNTER_SERIALS;
    for (t = 0; t < REST_ENCOUNTER_TRIES; t++) {
        const Entity *e;
        df_u32 box;
        int i, k;

        random_seed(REST_ENCOUNTER_SEED + (df_u32)t);
        g_camera.yaw = (float)t;
        if (!encounter_try(&g_camera)) { continue; }
        i = dungeon_last_added(); e = dungeon_entity(i);
        if (!e || !e->live) { continue; }
        made++;
        off_level += df_absf(e->y - move_body()->feet[1]) > ENC_SLOPE_CLIMB;
        dungeon_loaded(i);
        box = dungeon_container(i);
        geared += box && inventory_rows(box, -1, 0, 0) > 0;
        /* The piles are made again when the game's events move: none may be this living creature's own container. */
        state->event_serial++;
        seam_creatures(&g_camera);
        for (k = 0; box && k < scene->nusables; k++) { piles += scene->usables[k].kind == USE_OTHER && (df_u32)scene->usables[k].tag == object_at(box)->thing_key; }
        dungeon_remove(i);
        if (box) { shelf_discard(box); }
        state->event_serial++;
        seam_creatures(&g_camera);
    }
    check_expect(made > 0 && off_level == 0, "rest encounter: a creature was put on another level than the player's (over the ceiling)");
    check_expect(geared > 0 && piles == 0, "rest encounter: a living creature's gear was shown as a loot pile, or none carried gear to test with");
    encounter_state()->serial = serial;
    random_seed(stream);
    move_camera(&g_camera);
}

/*
 * A creature with no floor under it (encounter.h, motor.c): one kept under the map comes back with its place on the floor over it, and one in the air with no target left still
 * falls. The VM's report of 2026-11-29: a quest's bear hung 367 units under a cemetery's floor, asleep, where nothing could reach it.
 */
#define STRANDED_DROP 400.0f
/* A lift that stays under the room's ceiling: higher, and the body is put on the storey above. */
#define STRANDED_LIFT 48.0f
/* The frames the lifted creature is given to come down: two seconds at this step. */
#define STRANDED_FRAMES 60
#define STRANDED_DT (1.0f/30.0f)
#define STRANDED_SAVE 8
static void check_stranded_creature(void)
{
    static DunRef refs[CURSE_ARRIVAL_REFS];
    GameState *state = (GameState *)game_state();
    df_u32 stream = state->random, serial = encounter_state()->serial, thing = 0;
    const Scene *scene;
    float x, y, z, stood = 0, floor_y = 0;
    int n, i, t, made = -1, back = -1;

    n = dungeon_list(refs, CURSE_ARRIVAL_REFS);
    for (i = 0; i < n && strcmp(refs[i].name, "Privateer's Hold"); i++) { }
    if (i == n || !travel_go_into_dungeon(refs[i].region, refs[i].index, 0) || !change() || world_where()->where.kind != WHERE_DUNGEON) { check_expect(0, "stranded: Privateer's Hold did not open"); return; }
    scene = &seam_level()->scene;
    encounter_state()->serial += REST_ENCOUNTER_SERIALS*2u;
    for (t = 0; t < REST_ENCOUNTER_TRIES && made < 0; t++) {
        random_seed(REST_ENCOUNTER_SEED+(df_u32)t);
        g_camera.yaw = (float)t;
        if (encounter_try(&g_camera)) { made = dungeon_last_added(); }
    }
    check_expect(made >= 0 && dungeon_entity(made) && dungeon_entity(made)->live, "stranded: no creature could be made to test with");
    if (made < 0 || !dungeon_entity(made)) { encounter_state()->serial = serial; random_seed(stream); return; }
    /* A dungeon's encounter is see-through when it is a ghost or a wraith and never otherwise (the place's encounter art, enemy_translucent). */
    check_expect(((dungeon_entity(made)->flags & ENT_TRANSLUCENT) != 0) == (enemy_translucent(dungeon_kind(made)) != 0),
                 "a dungeon's encounter is see-through and should not be, or the other way round");
    /* In the air, awake, with no target and no new one due: it comes down to the floor it stood on. */
    stood = dungeon_entity(made)->y; thing = dungeon_entity(made)->key.thing;
    dg_foe[made].awake = 1; dg_foe[made].target = TARGET_NONE; dg_foe[made].retarget = STRANDED_FRAMES*STRANDED_DT*2.0f;
    dg_foe[made].body.feet[1] += STRANDED_LIFT; dg_foe[made].body.grounded = 0; dg_foe[made].entity->y += STRANDED_LIFT;
    move_camera(&g_camera);
    for (t = 0; t < STRANDED_FRAMES; t++) { dungeon_step(scene, &g_camera, STRANDED_DT); }
    /* Before the fix it was not moved at all: it stayed off the ground at the height it was lifted to. Where it comes to rest is the place's business (a ledge may be nearer than its old floor). */
    check_expect(dg_foe[made].body.grounded && !check_near(dungeon_entity(made)->y, stood+STRANDED_LIFT, 0.01f), "stranded: a creature in the air with no target was left hanging there");
    stood = dungeon_entity(made)->y;
    /* Kept under the map, then the place comes back from a save: it stands on a floor again. */
    dg_foe[made].body.feet[1] = stood-STRANDED_DROP; dg_foe[made].entity->y = stood-STRANDED_DROP;
    check_expect(!collide_floor_at(scene, dungeon_entity(made)->x, dungeon_entity(made)->z, stood-STRANDED_DROP+ENC_FLOOR_UP, stood-STRANDED_DROP-ENC_FLOOR_DOWN, &floor_y),
                 "stranded: the test's spot under the map has a floor (pick another drop)");
    check_expect(seam_capture_world() && save_write(STRANDED_SAVE) && save_read(STRANDED_SAVE) && seam_open_place(1, 0, &x, &y, &z) && seam_land(&g_camera, 1, 0), "stranded: the save with the creature under the map did not come back");
    scene = &seam_level()->scene;
    for (i = 0; i < dungeon_count(); i++) { if (dungeon_entity(i) && dungeon_entity(i)->key.thing == thing && dungeon_entity(i)->live) { back = i; } }
    check_expect(back >= 0, "stranded: the kept creature did not come back with its place");
    if (back >= 0) {
        const Entity *e = dungeon_entity(back);

        check_expect(e->y > stood-STRANDED_DROP+1.0f && collide_floor_at(scene, e->x, e->z, e->y+ENC_FLOOR_UP, e->y-ENC_FLOOR_DOWN, &floor_y) && check_near(e->y, floor_y, 1.0f),
                     "stranded: a creature kept under the map was not put on the floor over it");
        dungeon_remove(back);
    }
    encounter_state()->serial = serial;
    random_seed(stream);
}

/* Castle Wayrest, where the court stands (region and index of its dungeon). */
#define WAYREST_REGION 23
#define CASTLE_WAYREST_INDEX 132

/* King Eadwyre's faction in FACTION.TXT (a named one, type 4). */
#define KING_EADWYRE_FACTION 390

/* Whether some thing a running quest made is named in the text (quest_symbol_text's item); *made whether any quest has made one at all. */
static int offer_names_quest_item(const char *text, int *made)
{
    int qs, qi;
    char name[64];

    *made = 0;
    for (qs = 0; qs < QUESTS; qs++) {
        const QuestState *q = &quest_runtime.slots[qs];

        if (!q->used) { continue; }
        for (qi = 0; qi < q->qbn.n_item; qi++) {
            if (q->item[qi].gold || !q->item[qi].object || !object_at(q->item[qi].object)) { continue; }
            *made = 1;
            item_name(object_at(q->item[qi].object), name, (int)sizeof(name));
            if (name[0] && strstr(text, name)) { return 1; }
        }
    }
    return 0;
}

/*
 * Talking to everyone in Castle Wayrest, King Eadwyre among them, the way the player does: the use ray in talk mode, the screen painted, the window or the offer shut. A VM report (2026-11-29) had
 * the game stop on talking to the King, not reproduced here: this keeps the whole court talked to. The King's offer names the thing his quest made (it read blank: no item namer was set).
 */
static void check_court_talk(void)
{
    EntList lists[ENT_LISTS];
    const Scene *scene;
    int nl, l, k, met = 0, opened = 0, king = 0, king_offered = 0, king_named = 0, made = 0, before[QUESTS];

    if (!travel_go_into_dungeon(WAYREST_REGION, CASTLE_WAYREST_INDEX, 0) || !change() || world_where()->where.kind != WHERE_DUNGEON) {
        check_expect(0, "court: Castle Wayrest did not open");
        return;
    }
    for (k = 0; k < QUESTS; k++) { before[k] = quest_runtime.slots[k].used; }
    scene = &seam_level()->scene;
    ent_place((Scene *)scene);
    nl = ent_lists((Scene *)scene, lists, ENT_LISTS);
    for (l = 0; l < nl; l++) {
        for (k = 0; k < lists[l].n; k++) {
            const Entity *e = &lists[l].first[k];
            Camera aim;

            if (!(e->flags & ENT_USABLE) || e->use.kind != USE_TALK) { continue; }
            camera_set(&aim, e->x, e->y, e->z - 60, 0, 0);
            activate(scene, &aim, MODE_TALK, 0, 0, 1, 160, 100);
            seam_present();
            met++;
            opened += talkwin_state()->open || possessions_state()->prompt != 0;
            if (e->use.what == KING_EADWYRE_FACTION) { king = talkwin_state()->open || possessions_state()->prompt != 0; }
            if (e->use.what == KING_EADWYRE_FACTION && possessions_state()->prompt == PROMPT_ASK) {
                king_offered = 1;
                king_named = offer_names_quest_item(possessions_state()->offer, &made);
            }
            talkwin_close();
            possessions_close();
        }
    }
    /* The aim stands a little south of each: one of the two knights who share a flat is then behind a wall. Most answer, and the King. */
    check_expect(met > 0 && opened * 2 > met && king, "court: Castle Wayrest's people, or the King, would not talk");
    check_expect(!king_offered || !made || king_named, "court: the King's offer leaves the quest's item blank");
    for (k = 0; k < QUESTS; k++) { if (quest_runtime.slots[k].used && !before[k]) { quest_end(k); } }
    printf("court: talked to %d in Castle Wayrest, %d answered; the King %s\n", met, opened, king_offered ? (king_named ? "offered work, its item named" : "offered work") : "did not offer work today");
    /*
     * A quest's %t is the region's ruler's title (macro_t_ruler_title: "wronged by the %t"), and %pct the guild rank or the player's name (macro_lev_guild_rank);
     * until 2026-12-03 both said "Sir" or "Lady" in a quest's text.
     */
    {
        char said[256];
        const char *title = gfall_region_ruler_title(travel_region());

        quest_expand(-1, "the %t and %pct", said, (int)sizeof(said), 0, 0);
        check_expect(title[0] && strstr(said, title) && strstr(said, character_state()->name) && !strstr(said, " Sir") && !strstr(said, " Lady"),
                     "court: a quest's %t is not the region's ruler's title, or its %pct not the player's name");
        /* %fn and %mn are random names (macro_fn_female_name, macro_mn_male_name): each said something, the same name twice in one text. */
        quest_expand(-1, "[%fn][%mn][%fn]", said, (int)sizeof(said), 0, 0);
        {
            const char *second = strchr(said + 1, '[');
            const char *third = second ? strchr(second + 1, '[') : 0;

            check_expect(said[1] != ']' && second && second[1] != ']' && third && !strncmp(said, third, (size_t)(second - said)),
                         "court: %fn or %mn said no name, or %fn twice in one text was not the same name");
        }
    }
}

/* The quest sweep: every quest file begun as a giver would, its offer taken, its machine run SWEEP_DAYS days an hour at a time. */
#define SWEEP_DAYS 3
#define SWEEP_STEP_MINUTES 60
#define SWEEP_GIVER 0x5E000000u
/* Quests refused by name (N0C00Y01), and those still with a blank symbol (S0000500's queen; the =person_ of a faction with no flat says the flat they stand as since 2026-12-02): docs/game-later.md. */
#define SWEEP_REFUSED 1
#define SWEEP_BLANK_KNOWN 1
/* Daggerfall's region and its castle's location number, whose outside is the town (dungeon_outside). */
#define DAGGERFALL_REGION 17
#define CASTLE_DAGGERFALL_LOCATION 50026

/* Every QBN in ARENA2, begun, accepted and run: a quest that will not start, a warning it logs, a symbol of its text that says nothing, or a crash under the sanitizers. Its findings are
 * printed one line a quest ("sweep:"), and the checks are that each starts and the run ends with the game whole. */
static void check_every_quest(void)
{
    const char *const *names = g_quest_name;
    const Faction *people;
    int n, started = 0, failed = 0, warned = 0, blanked = 0, town;

    /* In Daggerfall's streets, where a quest's local places (scope 1) have the town to bind in. */
    town = dungeon_outside(DAGGERFALL_REGION, CASTLE_DAGGERFALL_LOCATION);
    if (town < 0 || !travel_go_to_town(DAGGERFALL_REGION, town) || !change()) { check_expect(0, "sweep: could not go to Daggerfall"); return; }
    people = faction_people_of(travel_region());

    for (n = 0; n < (int)(sizeof(g_quest_name) / sizeof(g_quest_name[0])); n++) {
        int before[QUESTS], k, slot, steps, ended_alone = 0, warnings = 0;
        unsigned blanks0, blanks1, serial0;
        const char *last;
        char first_warning[160];

        for (k = 0; k < QUESTS; k++) { before[k] = quest_runtime.slots[k].used; }
        blanks0 = quest_blank_symbols(0);
        serial0 = log_serial();
        first_warning[0] = 0;
        quest_set_questor((int)(SWEEP_GIVER + (unsigned)n), people ? people->id : 0, "Sweep Giver", "Daggerfall");
        slot = quest_begin(names[n], people ? people->id : 0);
        if (slot < 0) {
            /* Why: the lines binding logged, oldest first, before "does not start". */
            failed++;
            printf("sweep: %s does not start:", names[n]);
            for (k = (int)(log_serial() - serial0) - 1; k >= 0; k--) { if (k < log_count() && log_get_level(k) <= LOG_WARN && log_get(k)) { printf(" [%s]", log_get(k)); } }
            printf("\n");
            possessions_close();
            continue;
        }
        started++;
        /* The offer taken: each page of the parchment, then yes. */
        for (k = 0; possessions_state()->prompt == PROMPT_ASK && k < 8; k++) { click_ask(0); }
        possessions_close();
        for (steps = 0; steps < (int)(SWEEP_DAYS * MINUTES_PER_DAY / SWEEP_STEP_MINUTES); steps++) {
            state_pass_minutes(SWEEP_STEP_MINUTES);
            quest_run();
            possessions_close();
            if (!quest_runtime.slots[slot].used) { ended_alone = 1; break; }
        }
        for (k = 0; k < (int)(log_serial() - serial0) && k < log_count(); k++) { /* newest first */
            const char *line = log_get(k);

            if ((log_get_level(k) == LOG_WARN || log_get_level(k) == LOG_ERROR) && line) { warnings++; df_copy(first_warning, line, (int)sizeof(first_warning)); }
        }
        blanks1 = quest_blank_symbols(&last);
        warned += warnings != 0; blanked += blanks1 != blanks0;
        if (warnings || blanks1 != blanks0) printf("sweep: %s %s, %d warnings%s%s, %u blank%s%s\n", names[n], ended_alone ? "ended in the run" : "ran", warnings, warnings ? ": " : "", first_warning,
               blanks1 - blanks0, blanks1 != blanks0 ? ", last " : "", blanks1 != blanks0 ? last : "");
        for (k = 0; k < QUESTS; k++) { if (quest_runtime.slots[k].used && !before[k]) { quest_end(k); } }
        possessions_close();
    }
    printf("sweep: %d quests, %d started, %d did not, %d warned, %d with blank words\n", n, started, failed, warned, blanked);
    /* N0C00Y01 alone is refused (quest_start's own refusal); the quests with blank words are the known ones (docs/game-later.md, Quest text): more is a regression. */
    check_expect(failed <= SWEEP_REFUSED && started == n - failed, "sweep: a quest will not start in Daggerfall");
    check_expect(blanked <= SWEEP_BLANK_KNOWN, "sweep: more quests say nothing for a symbol than the known ones");
    check_expect(warned == 0, "sweep: a quest logged a warning in its run");
}

/*
 * The service sweep (2026-11-30, the user's request after the repair service was found broken): every service of Daggerfall's buildings driven the way the player drives it, and judged by
 * what it does, not by its screen opening. A shop's shopkeeper, a bank's clerk, an inn's keeper and each person of each hall are talked to through the use path (gfall_talk_used); the panel's
 * buttons are pressed as the panel presses them (closed, then the action); prompts are answered by the keys and clicks the player uses. Each service prints a line ("service:"), and a broken one
 * (nothing happened, or "not built") fails the check.
 */
/* Enough for every service, light enough to carry (gold weighs: a purse of 200000 is half a ton and nothing more fits in the pack). */
#define SVC_GOLD 5000
/* Over the joining minimum (JOIN_PRIMARY_MIN) and under the trainers' ceiling (TRAINING_SKILL_MOST). */
#define SVC_SKILL 30
/* A purse for buying a spell (four times its cost: spellshop_price). */
#define SVC_SPELL_GOLD 60000
#define SVC_LEVEL 10
#define SVC_REPUTATION 80
#define SVC_DONATION 100
#define SVC_PROMPTS_MOST 12
/* The most days the sweep waits for a repair (a shop's is a day and the damage's share; the test's bound, not a rule). */
#define SVC_REPAIR_DAYS_MOST 30
/* Bought, the pack is heavier by the thing though lighter by the gold paid: the gold is at most this many pieces to a unit of weight (the test's bound, not a rule). */
#define GOLD_PER_WEIGHT_UNIT_MOST 1
/* An account rich enough for a ship and a house (Daggerfall's one house for sale is 900680), and the ship list's first row where the bank draws it (dialogs.c's SHIP_LIST_X0..X1, SHIP_LIST_Y, a row of SHIP_LIST_ROW). */
#define SVC_BANK_BALANCE 2000000
#define SVC_SHIP_LIST_X 100
#define SVC_SHIP_LIST_Y 41
/* What the sweep's things are worth: a thing worth 2 gold sells for nothing after the shop's cut and costs nothing to mend. */
#define SVC_VALUE 400
#define SVC_NOON (12u * 60u)
#define SVC_OPEN_FIRST (9u * 60u)
#define SVC_OPEN_LAST (16u * 60u)
static int g_svc_ok, g_svc_bad;

static void svc_report(const char *where, const char *what, int ok, const char *why)
{
    if (!ok) { printf("service: %s, %s: BROKEN: %s\n", where, what, why); }
    if (ok) { g_svc_ok++; } else { g_svc_bad++; }
}

/* The words of whatever the game says now: the message's, else the question's. */
static const char *svc_words(void)
{
    const Possessions *v = possessions_state();

    return v->notice[0] ? v->notice : v->offer;
}

/* Enter on whatever is asked or said, page after page, until it is answered. */
static void svc_accept(void)
{
    int k;

    for (k = 0; k < SVC_PROMPTS_MOST && (possessions_state()->prompt || possessions_state()->notice[0]); k++) { type_char(13); }
}

static void svc_number(int amount)
{
    char digits[16];
    int k;

    log_format(digits, (int)sizeof(digits), "%d", amount);
    /* What the box already holds erased first (the donation's starts at 1000). */
    for (k = 0; k < (int)sizeof(possessions_state()->input); k++) { type_char(8); }
    for (k = 0; digits[k]; k++) { type_char(digits[k]); }
    type_char(13);
}

/* A row of a pick list, clicked where it is drawn. */
static void svc_pick(int row)
{
    click_at(POPUP_X + 4, POPUP_Y + row * POPUP_ROW + POPUP_ROW / 2);
}

/* A panel's button as the panel presses it (possessions_service_frame): the panel closed, then its action. */
static void svc_press(int what)
{
    possessions_close();
    gfall_service_act(what);
}

static void svc_clear(void)
{
    int k;

    for (k = 0; k < SVC_PROMPTS_MOST && possessions_state()->page; k++) { type_char(27); possessions_close(); }
    msg_clear();
}

/* The pack as it was before the sweep: what each service handed out is taken away before the next building, so the pack never fills. */
static df_u32 g_svc_pack[LIST_MOST * 4];
static int g_svc_pack_n;

static void svc_pack_reset(void)
{
    df_u32 ids[LIST_MOST * 4];
    int n = inventory_list(game_state()->inventory_id, -1, ids, (int)(sizeof(ids) / sizeof(ids[0]))), i, k;

    for (i = 0; i < n; i++) {
        for (k = 0; k < g_svc_pack_n && g_svc_pack[k] != ids[i]; k++) { }
        if (k == g_svc_pack_n && ids[i] != inventory_book()) { object_delete(ids[i]); }
    }
    character_state()->gold = SVC_GOLD;
}

/* Into a building of the town the player stands in, by its street door, at noon of a day it is open. */
static int svc_enter(const TownBuilding *b)
{
    const Scene *scene;
    const Usable *door = 0;
    int region, index, block, record, i;
    float x, z;
    df_u32 minute;

    if (world_where()->where.kind == WHERE_INSIDE) {
        const Usable *out = passage(2);

        if (!out || !test_passage(out) || !change()) { return 0; }
    }
    if (!travel_town_here(&g_camera, &region, &index, &x, &z, &block, &record)) { return 0; }
    move_place(g_camera.x + b->x - x, g_camera.y, g_camera.z + b->z - z, 0);
    move_camera(&g_camera);
    seam_world_step(&g_camera, 0.05f);
    scene = &seam_level()->scene;
    for (i = 0; i < scene->nusables && !door; i++) {
        const Usable *u = &scene->usables[i];

        if (u->kind == USE_PASSAGE && u->what == DOOR_ENTER && u->reach > 0 && u->tag == ((b->block << 8) | b->record)) { door = u; }
    }
    if (!door) { return 0; }
    minute = game_state()->minutes % MINUTES_PER_DAY;
    if (minute < SVC_OPEN_FIRST || minute > SVC_OPEN_LAST) { state_pass_minutes((SVC_NOON + MINUTES_PER_DAY - minute) % MINUTES_PER_DAY); }
    if (!test_passage(door) || !change() || world_where()->where.kind != WHERE_INSIDE) { return 0; }
    seam_creatures(&g_camera);
    svc_pack_reset();
    return 1;
}

/* The person of a faction standing in the building, as the use path takes them; 0 when nobody of it stands there. */
static int svc_person(int faction, Usable *out)
{
    EntList lists[ENT_LISTS];
    Scene *scene = &seam_level()->scene;
    int nl, l, k;

    ent_place(scene);
    nl = ent_lists(scene, lists, ENT_LISTS);
    for (l = 0; l < nl; l++) {
        for (k = 0; k < lists[l].n; k++) {
            const Entity *e = &lists[l].first[k];

            if ((e->flags & ENT_USABLE) && e->use.kind == USE_TALK && (faction < 0 || e->use.what == faction)) { doors_entity_usable(e, out); return 1; }
        }
    }
    return 0;
}

/* The shopkeeper: whoever opens the building's panel when talked to. */
static int svc_panel(int kind)
{
    EntList lists[ENT_LISTS];
    Scene *scene = &seam_level()->scene;
    int nl, l, k;

    ent_place(scene);
    nl = ent_lists(scene, lists, ENT_LISTS);
    for (l = 0; l < nl; l++) {
        for (k = 0; k < lists[l].n; k++) {
            const Entity *e = &lists[l].first[k];
            Usable u;

            if (!(e->flags & ENT_USABLE) || e->use.kind != USE_TALK) { continue; }
            doors_entity_usable(e, &u);
            svc_clear();
            gfall_talk_used(&u, MODE_TALK, 0.0f, &g_camera);
            if (possessions_state()->page == VIEW_SERVICE && possessions_state()->service == kind) { return 1; }
        }
    }
    svc_clear();
    return 0;
}

/* The trade screen's pay: the offer's words, then yes (market_offer, market_confirm, as the screen's Accept does). */
static void svc_pay(void)
{
    Quote q = market_quote();
    int offer = market_offer(), paid = offer ? market_confirm(1) : -9;

    (void)q; (void)paid;
}

static int svc_pack_count(void) { return inventory_rows(game_state()->inventory_id, -1, 0, 0); }
/* The spells in the book: its children (spells are no items, inventory_rows does not list them). */
static int svc_spell_count(void)
{
    df_u32 book = inventory_book();
    int i, n = 0;

    for (i = 0; book && i < object_span(); i++) { n += object_row(i)->id && object_row(i)->parent == book; }
    return n;
}

/* A shop's shelves: the first thing with a price bought (a shelf may hold only things worth nothing: FALL.EXE's Parchment is worth 0). */
static void svc_shelf_buy(const char *where)
{
    const Scene *scene = &seam_level()->scene;
    df_u32 ids[LIST_MOST], bought = 0;
    int u, i, n, gold, weight, opened = 0;

    gold = gold_total(); weight = inventory_weight(game_state()->inventory_id);
    for (u = 0; u < scene->nusables && !bought; u++) {
        if (scene->usables[u].kind != USE_OTHER || scene->usables[u].what != OTHER_SHELF) { continue; }
        svc_clear();
        if (!gfall_shelf_used(u, scene->usables[u].tag) || possessions_state()->trade != MARKET_BUY) { continue; }
        opened++;
        n = inventory_list(possessions_state()->remote, -1, ids, LIST_MOST);
        for (i = 0; i < n && !bought; i++) {
            if (!market_take(ids[i])) { continue; }
            if (market_quote().price > 0) { bought = ids[i]; } else { market_return(ids[i]); }
        }
        if (bought) { svc_pay(); }
    }
    if (!bought) { svc_report(where, "buy from a shelf", 0, opened ? "no shelf had a thing with a price that could be taken" : "no shelf opened to buy from"); svc_clear(); return; }
    svc_report(where, "buy from a shelf", gold_total() < gold && inventory_weight(game_state()->inventory_id) > weight - (gold - gold_total()) / GOLD_PER_WEIGHT_UNIT_MOST &&
               (!object_at(bought) || (object_at(bought)->parent == game_state()->inventory_id && !(object_at(bought)->flags & ITEM_UNPAID))),
               "paid, and the thing is not the player's or no gold was taken");
    svc_clear();
}

/* A thing the shop buys, sold on its counter. */
static void svc_sell(const char *where, int kind, int group, int index)
{
    df_u32 thing = item_create(game_state()->inventory_id, group, index, 0);
    int gold;

    if (thing) { object_edit(thing)->value = SVC_VALUE; }
    if (!thing || !svc_panel(kind)) { svc_report(where, "sell", 0, "no one opened the shop's panel"); return; }
    svc_press(SERVICE_SELL_ITEMS);
    if (possessions_state()->trade != MARKET_SELL) { svc_report(where, "sell", 0, "Sell did not open the counter"); svc_clear(); return; }
    gold = gold_total();
    if (!market_take(thing)) { svc_report(where, "sell", 0, "the shop would not take a thing of its trade"); svc_clear(); return; }
    svc_pay();
    svc_report(where, "sell", gold_total() > gold && (!object_at(thing) || object_at(thing)->parent != game_state()->inventory_id), "no gold paid, or the thing stayed in the pack");
    svc_clear();
}

/* A damaged weapon left for repair, a few days, then taken back whole. */
static void svc_repair(const char *where, int kind, int person)
{
    df_u32 blade = item_create(game_state()->inventory_id, ITEM_GROUP_WEAPON, 0, 0);
    df_u32 pile;
    ObjectInfo *b;
    int gold, opened;
    Usable u;

    if (!blade) { svc_report(where, "repair", 0, "no weapon to damage"); return; }
    b = object_edit(blade); b->condition = b->max_condition / 4; b->value = SVC_VALUE;
    svc_clear();
    if (person >= 0) { opened = svc_person(person, &u) && (gfall_talk_used(&u, MODE_TALK, 0.0f, &g_camera), possessions_state()->page == VIEW_SERVICE); if (opened) { svc_press(SERVICE_DO); } }
    else { opened = svc_panel(kind); if (opened) { svc_press(SERVICE_REPAIR_ITEM); } }
    if (!opened || possessions_state()->trade != MARKET_REPAIR) { svc_report(where, "repair", 0, opened ? "Repair did not open the repair counter" : "no one opened the repair panel"); svc_clear(); return; }
    pile = possessions_state()->remote; gold = gold_total();
    if (!market_take(blade)) { svc_report(where, "repair", 0, "the counter would not take a damaged weapon"); svc_clear(); return; }
    svc_pay();
    svc_clear();
    if (gold_total() >= gold || !object_at(blade) || object_at(blade)->parent != pile || !market_in_repair(object_at(blade))) { svc_report(where, "repair", 0, "paid, and the weapon is not left in repair"); return; }
    /* A day and the damage's share, or more (trade_schedule_repair): waited out a day at a time until the cell says DONE. */
    { int days; for (days = 0; days < SVC_REPAIR_DAYS_MOST && market_repair_days(object_at(blade)) > 0; days++) { state_pass_minutes(MINUTES_PER_DAY); } }
    if (person >= 0) { opened = svc_person(person, &u) && (gfall_talk_used(&u, MODE_TALK, 0.0f, &g_camera), possessions_state()->page == VIEW_SERVICE); if (opened) { svc_press(SERVICE_DO); } }
    else { opened = svc_panel(kind); if (opened) { svc_press(SERVICE_REPAIR_ITEM); } }
    /* Taken back off the counter (market_return, the counter's right click), whole once due. */
    if (!opened || !market_return(blade)) { svc_report(where, "repair", 0, market_repair_days(object_at(blade)) ? "still in repair after a month" : "the mended weapon could not be taken back"); svc_clear(); return; }
    svc_report(where, "repair", object_at(blade)->parent == game_state()->inventory_id && object_at(blade)->condition == object_at(blade)->max_condition, "taken back, and not whole");
    svc_clear();
}

static void svc_bank(const char *where)
{
    BankState before;
    int gold;

    if (!svc_panel(SERVICE_BANK)) { svc_report(where, "bank", 0, "no clerk opened the bank's panel"); return; }
    svc_press(SERVICE_DO);
    if (possessions_state()->page != VIEW_BANK) { svc_report(where, "bank", 0, "the panel's button did not open the bank"); svc_clear(); return; }
    before = *bank_state(); gold = gold_total();
    /* Deposit, the first of the ten buttons, then the amount. */
    click_at(191, 67); svc_number(SVC_DONATION); svc_accept();
    svc_report(where, "deposit", gold_total() == gold - SVC_DONATION, "the gold did not leave the purse");
    gold = gold_total();
    click_at(242, 67); svc_number(SVC_DONATION); svc_accept();
    svc_report(where, "withdraw", gold_total() == gold + SVC_DONATION, svc_words()[0] ? svc_words() : "the gold did not come back");
    gold = gold_total();
    /* A loan is paid into the account (bank_borrow), not the purse; it is repaid from the purse. */
    {
        const BankAccount *a = &bank_state()->account[travel_region()];
        int balance = a->balance, owed;

        click_at(242, 103); svc_number(SVC_DONATION); svc_accept();
        svc_report(where, "borrow", a->balance == balance + SVC_DONATION && a->loan_owed > 0, svc_words()[0] ? svc_words() : "no loan was paid into the account");
        owed = a->loan_owed; gold = gold_total();
        click_at(190, 103); svc_number(SVC_DONATION); svc_accept();
        svc_report(where, "repay", a->loan_owed < owed, svc_words()[0] ? svc_words() : "nothing was repaid");
    }
    gold = gold_total();
    click_at(242, 85); svc_number(SVC_DONATION); svc_accept();
    svc_report(where, "letter of credit", gold_total() < gold || svc_pack_count() > 0, "no letter was written");
    (void)before;
    /* A house and a ship, bought from the balance and sold back to it (the account filled for them: a ship is 100000, a house tens of thousands). */
    {
        BankAccount *acct = &bank_state()->account[travel_region()];

        acct->balance = SVC_BANK_BALANCE;
        if (!bank_state()->house) {
            click_at(190, 121); svc_pick(0); svc_accept();
            svc_report(where, "buy a house", bank_state()->house != 0 && acct->balance < SVC_BANK_BALANCE, svc_words()[0] ? svc_words() : "no house was bought");
            if (bank_state()->house) {
                int balance = acct->balance;

                click_at(242, 121); svc_accept();
                svc_report(where, "sell the house", !bank_state()->house && acct->balance > balance, svc_words()[0] ? svc_words() : "the house was not sold");
            }
        }
        if (!bank_state()->ship && bank_in_port()) {
            int balance;

            acct->balance = SVC_BANK_BALANCE;
            click_at(190, 139); click_at(SVC_SHIP_LIST_X, SVC_SHIP_LIST_Y); svc_accept();
            svc_report(where, "buy a ship", bank_state()->ship != 0 && acct->balance < SVC_BANK_BALANCE, svc_words()[0] ? svc_words() : "no ship was bought");
            balance = acct->balance;
            if (bank_state()->ship) {
                click_at(242, 139); svc_accept();
                svc_report(where, "sell the ship", !bank_state()->ship && acct->balance > balance, svc_words()[0] ? svc_words() : "the ship was not sold");
            }
        }
        acct->balance = 0;
    }
    svc_clear();
}

static void svc_inn(const char *where)
{
    int gold, type, faction, quality;
    unsigned place;

    if (!svc_panel(SERVICE_TAVERN)) { svc_report(where, "inn", 0, "no keeper opened the inn's panel"); return; }
    travel_building(&type, &faction, &quality, &place);
    gold = gold_total();
    svc_press(SERVICE_ROOM); svc_number(1); svc_accept();
    svc_report(where, "rent a room", room_rented(place, game_state()->minutes) && gold_total() < gold, "no room was rented, or nothing paid");
    svc_clear();
    lodging_state()->last_meal = 0;
    if (!svc_panel(SERVICE_TAVERN)) { svc_report(where, "food", 0, "no keeper opened the inn's panel again"); return; }
    gold = gold_total();
    svc_press(SERVICE_FOOD); svc_pick(0); svc_accept();
    svc_report(where, "food", gold_total() < gold && lodging_state()->last_meal != 0, "nothing was eaten, or nothing paid");
    svc_clear();
}


/* The makers' buttons and fields, where their screens draw them (alchemist.c potion_click, makers.c maker_click and itemmaker_click). */
#define POTION_RECIPES_X 186
#define POTION_RECIPES_Y 33
#define POTION_MIX_X 186
#define POTION_MIX_Y 49
#define MAKER_EFFECTS_X 257
#define MAKER_EFFECTS_Y 129
#define MAKER_PANEL_CLOSE_X 292
#define MAKER_PANEL_CLOSE_Y 101
#define MAKER_NAME_X 100
#define MAKER_NAME_Y 187
#define MAKER_BUY_X 256
#define MAKER_BUY_Y 155
#define ITEMMAKER_TAB_X 215
#define ITEMMAKER_TAB_Y 10
#define ITEMMAKER_TAB_STEP 9
#define ITEMMAKER_ROW_X 287
#define ITEMMAKER_ROW_Y 67
#define ITEMMAKER_ROW_STEP 37
#define SVC_IM_ROWS 4
#define ITEMMAKER_DOWN_X 257
#define ITEMMAKER_DOWN_Y 150
#define ITEMMAKER_ADD_X 46
#define ITEMMAKER_ADD_Y 187
#define ITEMMAKER_RESET_X 225
#define ITEMMAKER_RESET_Y 86
#define ITEMMAKER_ENCHANT_X 225
#define ITEMMAKER_ENCHANT_Y 122
/* How many of the item maker's powers the sweep tries before it gives up on a weapon (one that costs more points than the weapon holds is put back). */
#define ITEMMAKER_KINDS_TRIED 16
/* The sweep's spell's name, typed where the player types it. */
#define SVC_SPELL_NAME "Sweep"

/* Words the screen says over itself, read away (Enter, as the player clicks them off). */
static void svc_read_notice(void)
{
    int k;

    for (k = 0; k < SVC_PROMPTS_MOST && possessions_state()->notice[0]; k++) { type_char(13); }
}

static void svc_type(const char *text)
{
    for (; *text; text++) { type_char(*text); }
    type_char(13);
}

/* How many things of a kind the pack holds. */
static int svc_pack_kind(int group, int index)
{
    df_u32 ids[LIST_MOST * 4];
    int n = inventory_list(game_state()->inventory_id, -1, ids, (int)(sizeof(ids) / sizeof(ids[0]))), k, held = 0;

    for (k = 0; k < n; k++) { held += object_at(ids[k])->group == group && object_at(ids[k])->index == index; }
    return held;
}

/* The potion maker: a recipe and its ingredients given, Recipes pressed (one recipe loads its ingredients into the cauldron), Mix pressed; that potion in the pack, one of each ingredient gone. */
static int svc_make_potion(const char **why)
{
    df_u32 ids[LIST_MOST];
    int groups[RECIPE_INGREDIENTS], indexes[RECIPE_INGREDIENTS], before[RECIPE_INGREDIENTS], recipe, n, k, potions = 0, used = 0;

    possessions_close();
    for (recipe = 0; recipe < potion_count(); recipe++) { if (potion_ingredients(recipe, groups, indexes, RECIPE_INGREDIENTS) > 0) { break; } }
    if (recipe == potion_count()) { *why = "no recipe has ingredients"; return 0; }
    n = potion_ingredients(recipe, groups, indexes, RECIPE_INGREDIENTS);
    recipe_create(game_state()->inventory_id, recipe);
    for (k = 0; k < n; k++) { item_create(game_state()->inventory_id, groups[k], indexes[k], 0); before[k] = svc_pack_kind(groups[k], indexes[k]); }
    if (!possessions_potion() || possessions_state()->page != VIEW_POTION) { *why = "the potion maker did not open with a recipe and its ingredients"; return 0; }
    click_at(POTION_RECIPES_X, POTION_RECIPES_Y);
    if (possessions_state()->prompt == PROMPT_LIST) { svc_pick(0); }
    if (cauldron_count() != n) { *why = possessions_state()->notice[0] ? possessions_state()->notice : "Recipes did not load the ingredients"; return 0; }
    click_at(POTION_MIX_X, POTION_MIX_Y);
    n = inventory_list(game_state()->inventory_id, -1, ids, LIST_MOST);
    for (k = 0; k < n; k++) { potions += potion_of(ids[k]) == recipe; }
    n = potion_ingredients(recipe, groups, indexes, RECIPE_INGREDIENTS);
    for (k = 0; k < n; k++) { used += svc_pack_kind(groups[k], indexes[k]) == before[k] - 1; }
    *why = potions ? "the ingredients were not used up" : "Mix made no potion of the recipe";
    return potions > 0 && used == n;
}

/* The spell maker: an effect from its list (and its kind, if it has kinds), its numbers' panel closed, a name typed, Buy; the gold paid and the spell in the book. */
static int svc_make_spell(const char **why)
{
    int gold, spells;

    character_state()->gold = SVC_SPELL_GOLD;
    gold = gold_total(); spells = svc_spell_count();
    click_at(MAKER_EFFECTS_X, MAKER_EFFECTS_Y);
    if (possessions_state()->prompt != PROMPT_LIST) { *why = "the effects' list did not open"; return 0; }
    svc_pick(0);
    if (possessions_state()->prompt == PROMPT_LIST) { svc_pick(0); }
    /* The numbers' panel is priced on the frames it is open (spellmaker_settings_update; possessions_spellmaker_frame): one frame shown, then closed, as the player sees it. */
    if (maker_state()->kind) { PlayIn idle; memset(&idle, 0, sizeof(idle)); possessions_frame(&idle); click_at(MAKER_PANEL_CLOSE_X, MAKER_PANEL_CLOSE_Y); }
    click_at(MAKER_NAME_X, MAKER_NAME_Y);
    if (possessions_state()->prompt != PROMPT_SPELL_NAME) { *why = "the name field took no name"; return 0; }
    svc_type(SVC_SPELL_NAME);
    click_at(MAKER_BUY_X, MAKER_BUY_Y);
    *why = possessions_state()->notice[0] ? possessions_state()->notice : "Buy made no spell";
    return svc_spell_count() == spells + 1 && gold_total() < gold;
}

/* The item maker: a weapon picked from its tab, a power added (its parameter picked), Enchant; the gold paid and the weapon holding the power. */
static int svc_make_enchantment(const char **why)
{
    df_u32 blade = 0, ids[LIST_MOST];
    int tab, at, n, kind, gold, material, index, best = 0;

    /* The weapon with the most room for powers (a plain iron dagger holds 150 points and every power costs more), as a player brings one worth enchanting. */
    for (material = 0; material < MATERIALS; material++) {
        for (index = 0; index < WEAPON_SHORT_BOW; index++) {
            df_u32 w = item_create(game_state()->inventory_id, ITEM_GROUP_WEAPON, index, material);

            if (!w) { continue; }
            if (itemmaker_capacity(w) > best) { if (blade) { object_delete(blade); } blade = w; best = itemmaker_capacity(w); } else { object_delete(w); }
        }
    }
    if (!blade) { *why = "no weapon to enchant"; return 0; }
    character_state()->gold = SVC_SPELL_GOLD;
    gold = gold_total();
    tab = item_tab(object_at(blade));
    for (kind = 0; kind < ITEMMAKER_KINDS_TRIED; kind++) {
        int said;

        /* The weapon picked from its tab, unless it is in the maker already (Reset keeps it). */
        if (itemmaker_state()->item != blade) {
            click_at(ITEMMAKER_TAB_X, ITEMMAKER_TAB_Y + tab * ITEMMAKER_TAB_STEP);
            n = possessions_im_list(ids, LIST_MOST);
            for (at = 0; at < n && ids[at] != blade; at++) { }
            if (at == n) { *why = "the weapon is not in the item maker's list"; return 0; }
            while (at >= SVC_IM_ROWS + possessions_state()->im_scroll && possessions_state()->im_scroll + SVC_IM_ROWS < n) { click_at(ITEMMAKER_DOWN_X, ITEMMAKER_DOWN_Y); }
            click_at(ITEMMAKER_ROW_X, ITEMMAKER_ROW_Y + (at - possessions_state()->im_scroll) * ITEMMAKER_ROW_STEP);
            if (itemmaker_state()->item != blade) { *why = possessions_state()->notice[0] ? possessions_state()->notice : "the weapon did not go into the maker"; return 0; }
        }
        click_at(ITEMMAKER_ADD_X, ITEMMAKER_ADD_Y);
        if (possessions_state()->prompt != PROMPT_LIST || kind >= possessions_state()->list_count) { *why = "no power to add"; return 0; }
        svc_pick(kind);
        if (possessions_state()->prompt == PROMPT_LIST) { svc_pick(0); }
        svc_read_notice();
        click_at(ITEMMAKER_ENCHANT_X, ITEMMAKER_ENCHANT_Y);
        said = itemmaker_row(blade) != 0;
        if (said) { break; }
        svc_read_notice();
        click_at(ITEMMAKER_RESET_X, ITEMMAKER_RESET_Y);
    }
    *why = possessions_state()->notice[0] ? possessions_state()->notice : "Enchant did not enchant the weapon";
    return itemmaker_row(blade) != 0 && itemmaker_row(blade)->type[0] >= 0 && gold_total() < gold;
}

/* What a hall's service did: the player's state before and after. */
typedef struct SvcState { int gold, pack, spells, skills, diseases, quests, blessing, rank, page, members; df_u32 minutes; } SvcState;

static void svc_state(SvcState *s, int hall_faction)
{
    const Membership *m = guild_find_faction(hall_faction);
    int i;

    s->gold = gold_total(); s->pack = svc_pack_count(); s->spells = svc_spell_count(); s->minutes = game_state()->minutes;
    for (s->skills = i = 0; i < SKILLS; i++) { s->skills += (int)character_state()->skill[i] * 1000 + (int)(game_state()->skill_uses[i] & 0x3ff); }
    s->diseases = ailments_disease_count(-1); s->quests = quest_count(); s->blessing = guilds_state()->blessing.active; s->rank = m ? m->rank : -1;
    s->page = possessions_state()->page;
    for (s->members = i = 0; i < MEMBERSHIPS; i++) { s->members += guilds_state()->m[i].used; }
}

static const char *const g_svc_name[] = {
    "talk", "training", "potions", "potion maker", "soul gems", "spymaster", "quest", "buy spells", "spell maker", "magic items", "item maker", "summon daedra", "teleport",
    "identify", "repairs", "fence", "armor", "house", "donate", "cure diseases", "blessing", "temple quest", "members only", "rank refused", "none"
};

/* One hall service, as a member of the top rank (or a stranger, for a temple's open services): the person talked to, the service row pressed, its prompts answered, the change judged. */
static void svc_hall(const char *where, int hall, int person, int service, int member)
{
    SvcState a, b;
    Usable u;
    char what[64];
    int kind = guild_kind_of_faction(hall), standing = svc_person(person, &u), ok = 0;
    const char *why = "nothing changed";

    int quests_before[QUESTS], q;

    for (q = 0; q < QUESTS; q++) { quests_before[q] = quest_runtime.slots[q].used; }
    log_format(what, (int)sizeof(what), "%s (%d%s)", g_svc_name[service], person, member ? "" : ", a stranger");
    character_state()->gold = SVC_GOLD;
    guilds_clear();
    if (member) {
        GuildStep step;
        Membership *m;

        guild_join(kind, hall, game_state()->minutes, &step);
        m = guild_find_faction(hall);
        if (m) { m->rank = MAX_RANK; m->rank_time = game_state()->minutes; }
    }
    faction_add_reputation(hall, SVC_REPUTATION - faction_rep(hall));
    svc_clear();
    if (service == SVC_IDENTIFY) { magic_item_create(game_state()->inventory_id, -1); }
    if (service == SVC_CURE) { disease_infect(-1, 0, 1); }
    if (service == SVC_REPAIRS) { svc_repair(where, 0, person); return; }
    if (service == SVC_FENCE) {
        df_u32 charm = magic_item_create(game_state()->inventory_id, -1);
        int gold = gold_total();

        if (standing) { gfall_talk_used(&u, MODE_TALK, 0.0f, &g_camera); } else { gfall_hall_enter(person, hall); }
        svc_accept();
        if (possessions_state()->page == VIEW_SERVICE) { svc_press(SERVICE_DO); }
        ok = possessions_state()->trade == MARKET_SELL && charm && market_take(charm);
        if (ok) { svc_pay(); }
        svc_report(where, what, ok && gold_total() > gold, ok ? "the fence paid nothing" : "the fence would not take an enchanted thing");
        svc_clear();
        return;
    }
    if (standing) { gfall_talk_used(&u, MODE_TALK, 0.0f, &g_camera); } else { gfall_hall_enter(person, hall); }
    /* A promotion's box lies over the menu: taken away first. */
    if (possessions_state()->page == VIEW_SERVICE && possessions_state()->notice[0]) { type_char(13); }
    if (possessions_state()->page != VIEW_SERVICE || possessions_state()->service != SERVICE_GUILD) { svc_report(where, what, 0, "the person opened no guild menu"); svc_clear(); return; }
    /* A spell may cost more than the purse the sweep carries elsewhere. */
    if (service == SVC_SPELLS) { character_state()->gold = SVC_SPELL_GOLD; }
    svc_state(&a, hall);
    svc_press(SERVICE_DO);
    if (strstr(svc_words(), "not built")) { svc_report(where, what, 0, svc_words()); svc_clear(); return; }
    /* A member's healing comes first (guild_heal): its words read, then the service shows. */
    {
        int heal;

        guild_service(kind, person, member ? MAX_RANK : -1, &heal);
        if (heal && kind != GUILD_MAGES && possessions_state()->page == VIEW_MESSAGE && !possessions_state()->prompt) { type_char(13); }
    }
    switch (service) {
    case SVC_TRAINING:
        type_char(13); svc_pick(0); svc_accept();
        svc_state(&b, hall);
        ok = b.gold < a.gold && b.skills > a.skills && b.minutes > a.minutes; why = "no lesson was paid for and learnt";
        break;
    case SVC_POTIONS: case SVC_MAGIC_ITEMS: case SVC_SOULGEMS:
        {
            df_u32 ids[LIST_MOST];
            int n, i, dear = 0;

            n = possessions_state()->trade == MARKET_BUY ? inventory_list(possessions_state()->remote, -1, ids, LIST_MOST) : 0;
            /* The first thing the purse can pay for (a filled soul gem costs half a million). */
            for (i = 0; i < n; i++) {
                if (!market_take(ids[i])) { continue; }
                if (market_quote().price > 0 && market_quote().price <= gold_total()) { break; }
                if (market_quote().price > gold_total()) { dear++; }
                market_return(ids[i]);
            }
            if (i < n) { svc_pay(); }
            svc_state(&b, hall);
            /* A hall whose every thing is priced past the purse works: a small hall's one soul gem is filled one time in four, by the stock's roll. */
            ok = n > 0 && ((b.gold < a.gold && b.pack > a.pack) || dear == n); why = n ? "nothing could be bought" : "the hall had nothing for sale";
        }
        break;
    case SVC_POTION_MAKER:
        /* The hall's maker opens on what the pack holds (34 when there is nothing to mix); the sweep's recipe and ingredients go in and it is opened again. */
        ok = svc_make_potion(&why);
        break;
    case SVC_SPELL_MAKER:
        why = "the spell maker did not open";
        ok = possessions_state()->page == VIEW_MAKER && svc_make_spell(&why);
        break;
    case SVC_ITEM_MAKER:
        why = "the item maker did not open";
        ok = possessions_state()->page == VIEW_ITEMMAKER && svc_make_enchantment(&why);
        break;
    case SVC_SPELLS:
        /* The shop's Buy button, then yes to the price. */
        if (possessions_state()->page == VIEW_SPELLSHOP) { click_at(44, 174); svc_accept(); }
        svc_state(&b, hall);
        ok = b.spells > a.spells && b.gold < a.gold; why = svc_words()[0] ? svc_words() : b.page == VIEW_SPELLSHOP ? "Buy took no spell" : "no spell was bought";
        break;
    case SVC_IDENTIFY:
        svc_pick(0); svc_accept();
        svc_state(&b, hall);
        ok = b.gold < a.gold; why = "nothing was identified";
        break;
    case SVC_DAEDRA:
        /* The day may have no prince (480), or the price is asked; either is the original's answer. */
        ok = possessions_state()->prompt == PROMPT_ASK || possessions_state()->page == VIEW_MESSAGE; why = "no answer about a summoning";
        break;
    case SVC_TELEPORT: ok = maps_up(); why = "the map to teleport by did not open"; if (ok) { map_key(27); } break;
    case SVC_ARMOR: svc_state(&b, hall); ok = b.pack > a.pack; why = "no armour was given"; break;
    /* A house given (462), or the rank asked for (460); with a house already owned the original says nothing (run_0006DC35.c 482). */
    case SVC_HOUSE: ok = possessions_state()->page == VIEW_MESSAGE || bank_state()->house != 0; why = "no word about a house"; break;
    case SVC_CURE:
        svc_accept(); svc_state(&b, hall);
        ok = a.diseases > 0 && b.diseases == 0 && b.gold < a.gold; why = a.diseases ? "the disease is not cured" : "the test gave no disease";
        break;
    case SVC_BLESSING: svc_accept(); svc_state(&b, hall); ok = b.blessing && b.gold < a.gold; why = "no blessing was given"; break;
    case SVC_DONATE: svc_number(SVC_DONATION); svc_accept(); svc_state(&b, hall); ok = b.gold == a.gold - SVC_DONATION; why = "the donation was not taken"; break;
    case SVC_QUEST: case SVC_TEMPLE_QUEST:
        svc_state(&b, hall);
        ok = b.quests > a.quests || possessions_state()->page == VIEW_TALK || possessions_state()->prompt == PROMPT_ASK; why = "no quest offered and no talk";
        break;
    case SVC_SPYMASTER: ok = possessions_state()->page != VIEW_NONE; why = "the spymaster said nothing"; break;
    default: ok = possessions_state()->page != VIEW_NONE; break;
    }
    if (!standing) { log_format(what + strlen(what), (int)(sizeof(what) - strlen(what)), ", nobody of it stands here"); }
    svc_report(where, what, ok, why);
    svc_clear();
    /* The quest a quest giver began is not the next service's. */
    { int k; for (k = 0; k < QUESTS; k++) { if (quest_runtime.slots[k].used && !quests_before[k]) { quest_end(k); } } }
}

/* Joining: a stranger asks, says yes, and is a member. */
static void svc_join(const char *where, int hall, int person)
{
    Usable u;

    guilds_clear();
    faction_add_reputation(hall, SVC_REPUTATION - faction_rep(hall));
    svc_clear();
    if (svc_person(person, &u)) { gfall_talk_used(&u, MODE_TALK, 0.0f, &g_camera); } else { gfall_hall_enter(person, hall); }
    if (possessions_state()->page != VIEW_SERVICE) { svc_report(where, "join", 0, "no guild menu"); svc_clear(); return; }
    svc_press(SERVICE_JOIN); svc_accept();
    svc_report(where, "join", guild_find_faction(hall) != 0, svc_words()[0] ? svc_words() : "the stranger is no member");
    svc_clear();
}

/* A hall's texts: a temple's thanks for a donation (%god, %gdd), its offer to join (%fon) and an order's welcome (%fon, %reg), each said SVC_TEXT_TRIES times for their variants. */
#define SVC_TEXT_DONATED 703
#define SVC_TEXT_DONATION_REFUSED 702
#define SVC_TEXT_TEMPLE_JOIN 740
#define SVC_TEXT_ORDER_JOINED 5291
#define SVC_TEXT_TRIES 12
/* The words of the hall the player stands in name what they say: until 2026-12-03 the hall's texts filled the town alone, and a temple thanked " " for a donation. */
static void svc_hall_words(const char *where, const TownBuilding *b)
{
    const Faction *order = faction_find(b->faction), *province = faction_province_of(travel_region());
    /* A temple order's god is its parent; a temple whose faction has none (Daggerfall's, faction 35, Kynareth) is its own. */
    const Faction *god = order && order->parent ? faction_find(order->parent) : order;
    char line[600];
    int i, named = order && province, godly = 1, offered = 1;

    for (i = 0; i < SVC_TEXT_TRIES; i++) {
        gfall_person_say_text(SVC_TEXT_ORDER_JOINED, 0, line, (int)sizeof(line));
        named &= order && province && strstr(line, order->name) && strstr(line, province->name);
        if (b->type != BUILDING_TEMPLE) { continue; }
        /* %god in a temple is its order's god; %gdd the god of the player's temple, which is that one or the temple joined. */
        gfall_person_say_text(SVC_TEXT_DONATED, 0, line, (int)sizeof(line));
        godly &= god && (strstr(line, god->name) || (gfall_temple_god()[0] && strstr(line, gfall_temple_god())));
        gfall_person_say_text(SVC_TEXT_TEMPLE_JOIN, 0, line, (int)sizeof(line));
        offered &= order && strstr(line, order->name);
        /* The refusal of a donation larger than the purse names the gold carried (%gii). */
        {
            char gold[16];

            log_format(gold, (int)sizeof(gold), "%d", character_state()->gold);
            gfall_person_say_text(SVC_TEXT_DONATION_REFUSED, 0, line, (int)sizeof(line));
            godly &= strstr(line, gold) != 0;
        }
    }
    svc_report(where, "the hall's words", named, "an order's welcome (5291) does not name the hall's faction or the region");
    if (b->type == BUILDING_TEMPLE) {
        svc_report(where, "the donation's thanks", godly, "a temple's thanks for a donation (703) names no god, or its refusal (702) not the gold carried");
        svc_report(where, "the offer to join", offered, "a temple's offer to join (740) does not name the order");
    }
}

/*
 * Every standard spell's help, each effect, as the spell book and the spell shop show it: none is empty and no % code is left in it. ARENA2's Fortify Luck help (TEXT.RSC 1239)
 * has a stray "%cs", which parse_expand drops; describe.c showed it as it stands until 2026-12-03.
 */
static void check_every_spell_help(void)
{
    char text[2048];
    int s, e, empty = 0, left = 0, said = 0;

    for (s = 0; s < spell_standard_count(); s++) {
        const SpellDef *def = spell_standard(s);

        for (e = 0; e < SPELL_EFFECTS; e++) {
            if (def->group[e] == MAGIC_EFFECT_NONE) { continue; }
            spell_help_def(def, e, text, (int)sizeof(text));
            said++;
            empty += !text[0];
            if (strchr(text, '%')) { left++; printf("spell help: %s, effect %d: a code left in [%.60s]\n", def->name, e, strchr(text, '%')); }
        }
    }
    check_expect(said > 0 && !empty && !left, "spells: a standard spell's help is empty or shows a % code");
}

/*
 * rmb_set_building_factions: a building whose faction is 0 in MAPS.BSA takes its region's (region_building_faction), every one but the palace. Dwynnen's ten temples
 * have 0 there: until 2026-12-03 they had no name and no faction; FALL.EXE signs them for their region's people, as here.
 */
#define DWYNNEN_REGION 5
#define DWYNNEN_PLACES_MOST 1024
static void check_unfactioned_buildings(void)
{
    static DunRef refs[DWYNNEN_PLACES_MOST];
    const Faction *people = faction_find(region_building_faction(DWYNNEN_REGION));
    int n, k, i, count, region, index, block, record, zero = 0, temples = 0, signed_for = 0;
    float x, z;
    char name[96];

    n = exterior_list_region(DWYNNEN_REGION, refs, DWYNNEN_PLACES_MOST);
    for (k = 0; people && k < n; k++) {
        const TownBuilding *rows = town_buildings(DWYNNEN_REGION, refs[k].index, &count);

        for (i = 0; rows && i < count; i++) {
            if (rows[i].type == BUILDING_PALACE) { continue; }
            zero += !rows[i].faction;
            if (rows[i].type != BUILDING_TEMPLE || rows[i].faction != people->id) { continue; }
            temples++;
            gfall_building_name(&rows[i], DWYNNEN_REGION, refs[k].index, name, (int)sizeof(name));
            signed_for += df_eq(name, people->name);
        }
    }
    /* The town list is one town's at a time: the town the player stands in is read again. */
    if (travel_town_here(&g_camera, &region, &index, &x, &z, &block, &record)) { town_buildings(region, index, &count); }
    check_expect(people && n > 0 && !zero && temples > 0 && signed_for == temples, "towns: a building of no faction kept none, or a temple of its region's people has not their name");
}

static void check_every_service(void)
{
    static int done[KIND_GUILD_MASK + 1 + TEMPLES * 2][SVC_NONE + 1];
    const TownBuilding *rows;
    int count, i, region, index, block, record, town, person, shop_types = 0, halls = 0;
    float x, z;
    char where[80];
    CharacterState *me = character_state();

    town = dungeon_outside(DAGGERFALL_REGION, CASTLE_DAGGERFALL_LOCATION);
    if (town < 0 || !travel_go_to_town(DAGGERFALL_REGION, town) || !change()) { check_expect(0, "services: could not go to Daggerfall"); return; }
    if (!travel_town_here(&g_camera, &region, &index, &x, &z, &block, &record)) { check_expect(0, "services: Daggerfall's blocks are not here"); return; }
    rows = town_buildings(region, index, &count);
    me->gold = SVC_GOLD; me->level = SVC_LEVEL;
    g_svc_pack_n = inventory_list(game_state()->inventory_id, -1, g_svc_pack, (int)(sizeof(g_svc_pack) / sizeof(g_svc_pack[0])));
    for (i = 0; i < SKILLS; i++) { me->skill[i] = SVC_SKILL; }
    mem_zero(done, sizeof(done));
    for (i = 0; rows && i < count; i++) {
        const TownBuilding *b = &rows[i];
        char name[64];
        int t = b->type, s;

        /* One of each kind of shop; every hall and temple. */
        if (t == BUILDING_HOUSE_FOR_SALE || t >= BUILDING_PALACE || t == BUILDING_LIBRARY) { continue; }
        if (t != BUILDING_GUILD_HALL && t != BUILDING_TEMPLE) {
            if (shop_types & (1 << t)) { continue; }
            shop_types |= 1 << t;
        }
        if (!svc_enter(b)) { log_format(where, (int)sizeof(where), "building type %d", t); svc_report(where, "enter", 0, "its street door did not let the player in at noon"); continue; }
        gfall_building_name(b, region, index, name, (int)sizeof(name));
        log_format(where, (int)sizeof(where), "%s (type %d, faction %d)", name, t, b->faction);
        if (t == BUILDING_TAVERN) { svc_inn(where); continue; }
        if (t == BUILDING_BANK) { svc_bank(where); continue; }
        if (t == BUILDING_GUILD_HALL || t == BUILDING_TEMPLE) {
            int kind = guild_kind_of_faction(b->faction), slot;

            if (kind < 0) { svc_report(where, "a hall", 0, "its faction is no guild's"); continue; }
            svc_hall_words(where, b);
            slot = kind >= TEMPLE_AKATOSH ? KIND_GUILD_MASK + 1 + (kind - TEMPLE_AKATOSH) : (kind & KIND_GUILD_MASK);
            halls++;
            /* Every person faction the hall's table gives a service to, as a member of the top rank and as a stranger. */
            for (person = 0; person < FACTION_ID_SCAN; person++) {
                int heal, member;

                for (member = 1; member >= 0; member--) {
                    s = guild_service(kind, person, member ? MAX_RANK : -1, &heal);
                    if (s == SVC_TALK || s == SVC_MEMBERS_ONLY || s == SVC_RANK_REFUSED || s == SVC_NONE || done[slot][s]) { continue; }
                    done[slot][s] = 1;
                    svc_hall(where, b->faction, person, s, member);
                }
            }
            /* Joining, where a stranger may ask (the Brotherhood and the Thieves invite instead): at the first person of the hall who has a menu. */
            if (kind != GUILD_DARK_BROTHERHOOD && kind != GUILD_THIEVES) {
                EntList lists[ENT_LISTS];
                Scene *scene = &seam_level()->scene;
                int nl, l, k, joiner = -1;

                ent_place(scene);
                nl = ent_lists(scene, lists, ENT_LISTS);
                for (l = 0; l < nl && joiner < 0; l++) {
                    for (k = 0; k < lists[l].n && joiner < 0; k++) {
                        const Entity *e = &lists[l].first[k];

                        if ((e->flags & ENT_USABLE) && e->use.kind == USE_TALK && guild_service_label(e->use.what)) { joiner = e->use.what; }
                    }
                }
                if (joiner < 0) { svc_report(where, "join", 0, "nobody in the hall has a menu to join by"); } else { svc_join(where, b->faction, joiner); }
            }
            continue;
        }
        svc_shelf_buy(where);
        /* The panel's own service: a smith's repair, or the shop's counter to sell on. */
        if (t == BUILDING_WEAPONS || t == BUILDING_ARMORER) { svc_repair(where, SERVICE_REPAIR, -1); }
        if (t == BUILDING_WEAPONS || t == BUILDING_ARMORER) { svc_sell(where, SERVICE_REPAIR, ITEM_GROUP_WEAPON, 0); }
        else if (t == BUILDING_GEMS) { svc_sell(where, SERVICE_SELL, ITEM_GROUP_GEM, 0); }
        else if (t == BUILDING_ALCHEMIST) { svc_sell(where, SERVICE_SELL, ITEM_GROUP_INGREDIENT_FIRST, 0); }
        else if (t == BUILDING_GENERAL || t == BUILDING_PAWN) { svc_sell(where, t == BUILDING_GENERAL ? SERVICE_REPAIR : SERVICE_SELL, ITEM_GROUP_WEAPON, 0); }
    }
    /*
     * The guilds, temples and orders Daggerfall's streets have no hall of (the Thieves, the Brotherhood, the other temples and orders): each service of their table run through the hall's code from
     * inside a hall that is here (nobody of them stands in it, so the menu is opened as the person's click opens it, gfall_hall_enter). And the covens' menu (gfall_coven_enter).
     */
    for (i = 0; rows && i < count; i++) { if (rows[i].type == BUILDING_GUILD_HALL && guild_kind_of_faction(rows[i].faction) == GUILD_FIGHTERS) { break; } }
    if (rows && i < count && svc_enter(&rows[i])) {
        int hall, seen_kind[KIND_GUILD_MASK + 1 + TEMPLES * 2];

        mem_zero(seen_kind, sizeof(seen_kind));
        for (hall = 1; hall < FACTION_ID_SCAN; hall++) {
            int kind = guild_kind_of_faction(hall), slot, s, used = 0;

            if (kind < 0) { continue; }
            slot = kind >= TEMPLE_AKATOSH ? KIND_GUILD_MASK + 1 + (kind - TEMPLE_AKATOSH) : (kind & KIND_GUILD_MASK);
            for (s = 0; s <= SVC_NONE; s++) { used |= done[slot][s]; }
            if (used || seen_kind[slot]) { continue; }
            seen_kind[slot] = 1;
            log_format(where, (int)sizeof(where), "hall of faction %d (none in Daggerfall)", hall);
            for (person = 0; person < FACTION_ID_SCAN; person++) {
                int heal, member;

                for (member = 1; member >= 0; member--) {
                    s = guild_service(kind, person, member ? MAX_RANK : -1, &heal);
                    if (s == SVC_TALK || s == SVC_MEMBERS_ONLY || s == SVC_RANK_REFUSED || s == SVC_NONE || done[slot][s]) { continue; }
                    /* The hall's own goods and the Fighters' repairs need that hall's building: the stock is the building's, run in the hall that is here. */
                    done[slot][s] = 1;
                    svc_hall(where, hall, person, s, member);
                    svc_pack_reset();
                }
            }
        }
        for (hall = FACTION_COVEN_FIRST; hall <= FACTION_COVEN_LAST; hall++) {
            int quests = quest_count();

            log_format(where, (int)sizeof(where), "coven of faction %d", hall);
            svc_clear(); character_state()->gold = SVC_GOLD;
            gfall_coven_enter(hall);
            if (possessions_state()->page != VIEW_SERVICE || possessions_state()->service != SERVICE_COVEN) { svc_report(where, "menu", 0, "the coven's menu did not open"); continue; }
            svc_press(SERVICE_SUMMON);
            svc_report(where, "summon", possessions_state()->prompt == PROMPT_ASK || possessions_state()->page == VIEW_MESSAGE, "no answer about a summoning");
            svc_clear();
            gfall_coven_enter(hall);
            svc_press(SERVICE_QUEST);
            svc_report(where, "quest", quest_count() > quests || possessions_state()->prompt == PROMPT_ASK || possessions_state()->page == VIEW_TALK, "no quest and no talk");
            svc_clear();
            { int k; for (k = 0; k < QUESTS; k++) { if (quest_runtime.slots[k].used && quest_runtime.slots[k].qbn.name[0] == COVEN_QUEST_LETTER) { quest_end(k); } } }
        }
    }
    svc_clear();
    printf("services: %d worked, %d broken, %d halls and temples in Daggerfall\n", g_svc_ok, g_svc_bad, halls);
    check_expect(g_svc_ok > 0 && g_svc_bad == 0, "services: a service of Daggerfall's buildings does nothing (the \"service:\" lines say which)");
}

/*
 * Where a rest in the open is vagrancy (rest_allowed, lodging.h): the app says what kind of location the player stands in (gfall_rest_site). A graveyard's ground is no town, and a
 * rest there is allowed; a city's street is. The kind was never filled in, so every location was a city.
 */
#define GRAVE_NIGHT_ROLLS 600
static void check_rest_outdoors(void)
{
    static const int kinds[2] = { WORLDMAP_GRAVEYARD, WORLDMAP_TOWN_CITY };
    static const int allowed[2] = { REST_OK, REST_VAGRANT };
    LocationInfo place;
    RestSite site;
    int k, i, to_room, found;
    df_u32 stream = ((GameState *)game_state())->random;

    for (k = 0; k < 2; k++) {
        found = 0;
        for (i = 0; i < travel_count() && !found; i++) { found = travel_location(i, &place) && place.type == kinds[k]; }
        if (!found || !travel_go(place.region, place.index) || !change()) { check_expect(0, "rest outdoors: a graveyard or a city could not be gone to"); continue; }
        gfall_people_set_camera(&g_camera);
        check_expect(gfall_rest_site(&site) && site.kind == SITE_TOWN && site.location_kind == kinds[k], "rest outdoors: the site does not say what kind of location the player stands in");
        check_expect(rest_allowed(&site, game_state()->minutes, &to_room) == allowed[k], "rest outdoors: a graveyard's ground is vagrancy, or a city's street is not");
        if (kinds[k] == WORLDMAP_GRAVEYARD) {
            /*
             * Graveyards by night (docs/game-additions.md 41) through the app's own site and graveyard hooks: where a journey sets the player down, inside the graveyard's
             * blocks, the site says settlement, and the night's creatures were the settlement's (orcs, rats, thieves), never the crypt's dead (docs/fixed-bugs.md). The first
             * to come at night is undead. GRAVE_NIGHT_ROLLS rolls at most.
             */
            int n, came = -1;

            for (n = 0; n < GRAVE_NIGHT_ROLLS && came < 0; n++) {
                if (encounter_minute(&seam_level()->scene, &g_camera, (df_u32)ENC_ROLL_MINUTES, ENCOUNTER_REST)) { came = dungeon_kind(dungeon_count() - 1); }
            }
            check_expect(came >= 0 && foe_category(came) == FOE_UNDEAD && !ENEMY_IS_CLASS(came), "rest outdoors: the first creature to come by night among a graveyard's stones is not undead");
        }
    }
    cmd_run("goto Daggerfall"); change();
    random_seed(stream);
}

/*
 * A dungeon's own song and its palace blocks (tables/sounds.h, world_block_special): Castle Daggerfall plays its own song; in a block whose start marker has the special flag the
 * palace's song plays and the dungeon's noises are silenced, and both come back outside it. PALACE_MARKS is the most start markers looked at.
 */
#define CASTLE_DAGGERFALL_OUTSIDE 50026
#define PALACE_MARKS 64
static void check_palace_music(void)
{
    static DunRef refs[CURSE_ARRIVAL_REFS];
    const World *world;
    const Level *level;
    Weather weather;
    float mx, my, mz, palace[3] = {0, 0, 0}, plain[3] = {0, 0, 0};
    int n, i, have_palace = 0, have_plain = 0, noises;
    /* The game's random stream is put back at the end: the suites after this one draw from it, and a visit to the castle takes from it. */
    df_u32 stream = ((GameState *)game_state())->random;

    n = dungeon_list(refs, CURSE_ARRIVAL_REFS);
    for (i = 0; i < n && !(refs[i].region == 17 && refs[i].exterior_id == CASTLE_DAGGERFALL_OUTSIDE); i++) { }
    if (i == n || !travel_go_into_dungeon(refs[i].region, refs[i].index, 0) || !change() || world_where()->where.kind != WHERE_DUNGEON) { check_expect(0, "palace: Castle Daggerfall did not open"); random_seed(stream); return; }
    world = travel_whole_world(); level = seam_level();
    weather_state(&weather);
    for (i = 0; i < PALACE_MARKS && world_dungeon_marker(world, 10, i, &mx, &my, &mz); i++) {
        if (world_block_special(world, mx, mz)) { if (!have_palace) { palace[0] = mx; palace[1] = my; palace[2] = mz; have_palace = 1; } }
        else if (!have_plain) { plain[0] = mx; plain[1] = my; plain[2] = mz; have_plain = 1; }
    }
    check_expect(have_palace && have_plain, "palace: Castle Daggerfall does not have both palace blocks and plain ones");
    if (!have_palace || !have_plain) { random_seed(stream); return; }
    noises = level->sound->naround;
    check_expect(noises == 15 && !strcmp(level->sound->song(level->sound, 0, 0), music_kind() == MUSIC_FM ? "D7FM.HMI" : "D7.HMI"), "palace: Castle Daggerfall does not have its own song and the fifteen noises");
    /* In a plain block: the dungeon's song and its noises. */
    move_place(plain[0], plain[1]+WALK_EYE, plain[2], 0); move_camera(&g_camera);
    seam_world_step(&g_camera, 0.0f); ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(!strcmp(music_name(), level->sound->song(level->sound, 0, 0)) && level->sound->naround == noises, "palace: a plain block does not play the dungeon's own song with its noises");
    /* In a palace block: the palace's song, and no noises. */
    move_place(palace[0], palace[1]+WALK_EYE, palace[2], 0); move_camera(&g_camera);
    seam_world_step(&g_camera, 0.0f); ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(!strcmp(music_name(), sounds_palace()) && level->sound->naround == 0, "palace: a palace block does not play the palace's song, or the dungeon's noises go on");
    /* Out again: both back. */
    move_place(plain[0], plain[1]+WALK_EYE, plain[2], 0); move_camera(&g_camera);
    seam_world_step(&g_camera, 0.0f); ambience_frame(level, &g_camera, &weather, 0, 0, 0);
    check_expect(!strcmp(music_name(), level->sound->song(level->sound, 0, 0)) && level->sound->naround == noises, "palace: leaving the palace block did not bring the dungeon's song and noises back");
    random_seed(stream);
}

/*
 * The codes of a quest's text that the app fills (quest_macros): the region's ruler's title, the date, a joke, the local god, the vampire clan and the knightly order.
 */
#define VAMPIRE_CLAN_TEST 150
static void check_quest_codes(void)
{
    char said[512], date[64];
    int clan = curse_state()->clan;

    quest_expand(-1, "[%rt][%jok][%vam][%kno]", said, sizeof(said), game_state()->minutes, 0);
    check_expect(strncmp(said, "[]", 2) != 0 && strstr(said, "][][]") != 0 && strlen(said) > strlen("[x][x][][]"), "quest codes: %rt or %jok said nothing, or %vam and %kno said something for a player with neither");
    date_text(game_state()->minutes, date, sizeof(date));
    quest_expand(-1, "%dat", said, sizeof(said), game_state()->minutes, 0);
    check_expect(!strcmp(said, date), "quest codes: %dat is not the date");
    curse_state()->clan = VAMPIRE_CLAN_TEST;
    quest_expand(-1, "%vam", said, sizeof(said), game_state()->minutes, 0);
    check_expect(faction_find(VAMPIRE_CLAN_TEST) && !strcmp(said, faction_find(VAMPIRE_CLAN_TEST)->name), "quest codes: %vam is not the player's clan");
    curse_state()->clan = clan;
    /* Daggerfall's region's temple order is Kynareth's (ours, the user's word; FALL.EXE's is Hermaeus Mora by a slip), so %god in its streets is Kynareth. */
    check_expect(politics_region_temple(GOD_REGION_DAGGERFALL) == GOD_TEMPLE_KYNARETH && politics_region_temple(20) == 82, "quest codes: the regions' temple orders are not FALL.EXE's with Daggerfall's Kynareth");
    /* The suite stands in Daggerfall's region here (Castle Daggerfall, after the palace's music), out of any temple. */
    check_expect(travel_region() == GOD_REGION_DAGGERFALL && world_where()->where.kind != WHERE_INSIDE, "quest codes: the test is not in Daggerfall's region, out of a temple");
    if (travel_region() == GOD_REGION_DAGGERFALL && world_where()->where.kind != WHERE_INSIDE && faction_find(GOD_TEMPLE_KYNARETH) && faction_find(faction_find(GOD_TEMPLE_KYNARETH)->parent)) {
        quest_expand(-1, "%god", said, sizeof(said), game_state()->minutes, 0);
        check_expect(!strcmp(said, faction_find(faction_find(GOD_TEMPLE_KYNARETH)->parent)->name) && !strcmp(said, "Kynareth"), "quest codes: %god in Daggerfall's region is not Kynareth");
    }
}

/* The game's noises (play/noises.h): where each may sound, and which clop a mount makes. */
/*
 * The console's wait (cheats.c, for the playtest's hours): a time it cannot read passes nothing, and reads nothing past its argument ("wait 7" stepped past the end, and a long
 * run of digits summed past an int); a time it reads passes the clock to it, here the next minute.
 */
static void check_wait_command(void)
{
    static const char *const refused[] = { "wait 7", "wait 24:00", "wait 12:60", "wait 12:345", "wait 99999999999:00", "wait 7:30x", "wait x" };
    unsigned long now = game_state()->minutes, next;
    char line[32];
    int k, kept = 1;

    for (k = 0; k < (int)(sizeof(refused) / sizeof(refused[0])); k++) { cmd_run(refused[k]); kept &= game_state()->minutes == now; }
    check_expect(kept, "wait: a time the command cannot read passed the clock");
    next = (now + 1u) % MINUTES_PER_DAY;
    log_format(line, sizeof(line), "wait %d:%d%d", (int)(next / MINUTES_PER_HOUR), (int)(next % MINUTES_PER_HOUR / 10u), (int)(next % 10u));
    cmd_run(line);
    check_expect(game_state()->minutes == now + 1u, "wait: the next minute's time did not pass one minute");
}

static void check_noise_rules(void)
{
    NoisePlace place;

    mem_zero(&place, sizeof(place));
    check_expect(!noise_allowed(NOISE_BIRD, &place) && !noise_allowed(NOISE_HOWL, &place) && !noise_allowed(NOISE_WATER, &place) && !noise_allowed(NOISE_BUBBLES, &place) &&
                 !noise_allowed(NOISE_BELLS, &place) && !noise_allowed(NOISE_WHINNY, &place) && !noise_allowed(NOISE_BEAST, &place), "noises: one sounds in a place that has none");
    place.graveyard = 1;
    check_expect(noise_allowed(NOISE_BIRD, &place) && noise_allowed(NOISE_HOWL, &place) && !noise_allowed(NOISE_BELLS, &place), "noises: a graveyard does not have its bird and its howl alone");
    place.graveyard = 0; place.dungeon_water = 1;
    check_expect(noise_allowed(NOISE_WATER, &place) && !noise_allowed(NOISE_BUBBLES, &place), "noises: water in the block is not the gentle water alone");
    place.head_under = 1;
    check_expect(noise_allowed(NOISE_BUBBLES, &place), "noises: no bubbles with the head under water");
    place.dungeon_water = place.head_under = 0; place.bookseller = 1;
    check_expect(noise_allowed(NOISE_BELLS, &place) && !noise_allowed(NOISE_BIRD, &place), "noises: a bookseller's has no bells");
    place.bookseller = 0; place.mount = MOUNT_HORSE;
    check_expect(!noise_allowed(NOISE_WHINNY, &place), "noises: a horse whinnies indoors");
    place.outdoors = 1;
    check_expect(noise_allowed(NOISE_WHINNY, &place), "noises: a horse does not whinny out of doors");
    place.mount = MOUNT_FOOT; place.beast = 1;
    check_expect(noise_allowed(NOISE_BEAST, &place) && !noise_allowed(NOISE_WHINNY, &place), "noises: a beast's form has no sound of its own");
    /* A town in trouble's (docs/game-events-ambience.md 7): each kind by its events, none at peace; their clips in DAGGER.SND; quieter than the rest, the crows the quietest. */
    mem_zero(&place, sizeof(place));
    place.outdoors = 1;
    check_expect(!noise_allowed(NOISE_EVENT_BELLS, &place) && !noise_allowed(NOISE_EVENT_CREEPY_CALL, &place) && !noise_allowed(NOISE_EVENT_SPOOKY, &place) &&
                 !noise_allowed(NOISE_EVENT_DRUMS, &place) && !noise_allowed(NOISE_EVENT_FANFARE, &place) && !noise_allowed(NOISE_EVENT_CROWS, &place), "noises: a town at peace has an event's noise");
    place.town.plague = 1;
    check_expect(noise_allowed(NOISE_EVENT_BELLS, &place) && noise_allowed(NOISE_EVENT_CREEPY_CALL, &place) && noise_allowed(NOISE_EVENT_SPOOKY, &place) &&
                 !noise_allowed(NOISE_EVENT_DRUMS, &place) && !noise_allowed(NOISE_EVENT_FANFARE, &place) && !noise_allowed(NOISE_EVENT_CROWS, &place), "noises: a plague is not bells, the bird's call and the tones");
    place.town.plague = 0; place.town.famine = 1;
    check_expect(!noise_allowed(NOISE_EVENT_BELLS, &place) && noise_allowed(NOISE_EVENT_CREEPY_CALL, &place) && noise_allowed(NOISE_EVENT_SPOOKY, &place) && !noise_allowed(NOISE_EVENT_CROWS, &place),
                 "noises: a famine is not the bird's call and the tones");
    place.town.famine = 0; place.town.war = 1;
    check_expect(noise_allowed(NOISE_EVENT_DRUMS, &place) && !noise_allowed(NOISE_EVENT_FANFARE, &place) && !noise_allowed(NOISE_EVENT_SPOOKY, &place), "noises: a war is not its drums alone");
    place.town.war = 0; place.town.war_won = 1;
    check_expect(noise_allowed(NOISE_EVENT_FANFARE, &place) && !noise_allowed(NOISE_EVENT_DRUMS, &place), "noises: a war won is not its fanfare alone");
    place.town.war_won = 0; place.town.witches = 1;
    check_expect(noise_allowed(NOISE_EVENT_CROWS, &place) && noise_allowed(NOISE_EVENT_SPOOKY, &place) && !noise_allowed(NOISE_EVENT_CREEPY_CALL, &place) && !noise_allowed(NOISE_EVENT_BELLS, &place),
                 "noises: a witch burning is not the crows and the tones");
    {
        int kind, clips = sndfile_by_id(NOISE_ID_SPOOKY_LOW) >= 0;

        for (kind = NOISE_EVENT_BELLS; kind <= NOISE_EVENT_CROWS; kind++) { clips &= sndfile_by_id((df_u32)noise_sound(kind)) >= 0 && noise_volume(kind) < SOUND_VOLUME_FULL; }
        check_expect(clips, "noises: an event's clip is not in DAGGER.SND, or it plays full");
        check_expect(noise_volume(NOISE_EVENT_CROWS) < noise_volume(NOISE_EVENT_FANFARE) && noise_volume(NOISE_EVENT_FANFARE) < noise_volume(NOISE_EVENT_DRUMS) &&
                     noise_volume(NOISE_BIRD) == SOUND_VOLUME_FULL, "noises: the crows are not the quietest, the fanfare dimmed, the others full");
    }
    /* Ours (docs/game-additions.md 76): the wilds howl at night in the woods and the mountains, never by day, in a location, or in the desert; the clip in DAGGER.SND, quieter than full. */
    mem_zero(&place, sizeof(place));
    place.outdoors = place.wilds = place.night = 1; place.climate = CLIMATE_WOODLANDS;
    check_expect(noise_allowed(NOISE_WILD_HOWL, &place), "noises: the woods at night do not howl");
    place.climate = CLIMATE_MOUNTAIN;
    check_expect(noise_allowed(NOISE_WILD_HOWL, &place), "noises: the mountains at night do not howl");
    place.climate = CLIMATE_DESERT;
    check_expect(!noise_allowed(NOISE_WILD_HOWL, &place), "noises: the desert howls");
    place.climate = CLIMATE_WOODLANDS; place.night = 0;
    check_expect(!noise_allowed(NOISE_WILD_HOWL, &place), "noises: the woods howl by day");
    place.night = 1; place.wilds = 0;
    check_expect(!noise_allowed(NOISE_WILD_HOWL, &place), "noises: a location's pixel howls as the wilds do");
    check_expect(sndfile_by_id((df_u32)noise_sound(NOISE_WILD_HOWL)) >= 0 && noise_volume(NOISE_WILD_HOWL) < SOUND_VOLUME_FULL, "noises: the wild howl's clip is missing or plays full");
    /* The hours rung (65): an hour crossed while the world runs rings it; a minute within the hour, a rest's or a journey's skip of hours, and a clock gone back do not. */
    check_expect(noise_hour_rung(10ul * MINUTES_PER_HOUR - 1ul, 10ul * MINUTES_PER_HOUR) && noise_hour_rung(10ul * MINUTES_PER_HOUR - 3ul, 10ul * MINUTES_PER_HOUR + 2ul),
                 "noises: the hour passed while walking is not rung");
    check_expect(!noise_hour_rung(10ul * MINUTES_PER_HOUR + 1ul, 10ul * MINUTES_PER_HOUR + 2ul) && !noise_hour_rung(10ul * MINUTES_PER_HOUR - 1ul, 13ul * MINUTES_PER_HOUR) &&
                 !noise_hour_rung(10ul * MINUTES_PER_HOUR, 10ul * MINUTES_PER_HOUR - 1ul), "noises: an hour is rung within the hour, after a rest, or with the clock gone back");
    /* The moons on the Status box (15): each phase's word, full and new on their own days. */
    {
        char line[64];
        unsigned long day;
        int full = 0, fresh = 0, waning = 0, waxing = 0;

        for (day = 0; day < MOON_FRAMES; day++) {
            int phase = moon_phase(MOON_MASSER, day);

            moonsky_status(line, sizeof(line), day * MINUTES_PER_DAY);
            if (phase == MOON_PHASE_FULL) { full |= (strstr(line, "Masser is full") != 0); }
            else if (phase == MOON_PHASE_NEW) { fresh |= (strstr(line, "Masser is new") != 0); }
            else if (phase < MOON_PHASE_NEW) { waning |= (strstr(line, "Masser is waning") != 0); }
            else { waxing |= (strstr(line, "Masser is waxing") != 0); }
        }
        check_expect(full && fresh && waning && waxing && (strstr(line, ", Secunda ") != 0), "moons: the Status box's line does not name each phase");
    }
    /* The clop: none on foot or standing; the walk, the faster gait past three quarters of the mount's speed; the cart's own at any speed. */
    check_expect(noise_clop(MOUNT_FOOT, 100.0f, 400.0f) == 0 && noise_clop(MOUNT_HORSE, 0.0f, 400.0f) == 0 && noise_clop(MOUNT_HORSE, 300.0f, 400.0f) == NOISE_ID_HORSE_CLOP &&
                 noise_clop(MOUNT_HORSE, 301.0f, 400.0f) == NOISE_ID_HORSE_CLOP_FAST && noise_clop(MOUNT_CART, 10.0f, 400.0f) == NOISE_ID_HORSE_AND_CART &&
                 noise_clop(MOUNT_CART, 399.0f, 400.0f) == NOISE_ID_HORSE_AND_CART, "noises: the clop is not the mount's by its speed");
}

void check_world(const char *root)
{
    char resolved[4096];
    const Usable *door;
    LocationInfo place;
    double bx, bz, ax, az;
    float x, y, z;
    int i, held, region, index, opened, status;
    int tavern_tag = -1;
    char tavern_name[65];
    pid_t child;
    const char *test_root = "build/gfall-world-data/ARENA2";
    check_expect(seam_land(&g_camera,0,0), "world: land in the initial place");
    status_check();
    state_capture_motion(); seam_capture_world(); check_capture(&g_before); move_capture(&g_motion); move_camera(&g_camera);
    check_rest_encounter();
    fs_set_root("build/ARENA2"); fs_make_dirs("gfall-world-data");
    check_expect(realpath(root,resolved) != 0,"resolve world test assets"); unlink(test_root);
    check_expect(symlink(resolved,test_root) == 0,"isolate world save writes from game data"); vfs_mount(test_root);
    for (i = 0; i < seam_level()->scene.nmodels && i < 16384; i++) { g_drawn[i] = i; }
    automap_frame(&seam_level()->scene,&g_camera,g_drawn,i);
    opened = maps_open(0);
    check_expect(opened && seam_automap_view() != 0 &&
                 automap_polygons(&seam_level()->scene,seam_automap_view(),map_emit,0) > 0,
                 "the indoor map presents actual seen engine geometry");
    map_picture("build/gfall-dungeon-map.ppm"); map_key(27);
    check_expect(!maps_up(),"Escape closes the map without advancing the world");
    recall("anchor");
    door = passage(4); check_expect(door != 0,"the Hold has an actual exit passage");
    if (!door) { goto restore; }
    held = dungeon_count();
    check_expect(test_passage(door) && play_travel_asked() && change(),"the actual Hold exit opens the streamed outside");
    check_expect(seam_level()->streamed && seam_level()->sky && stream_active() && seam_level()->scene.nmodels > 0 && !dungeon_count() && held > 0,
                 "outside uses engine chunks, terrain and sky, without turning pedestrians into dungeon foes");
    recall("recall");
    check_expect(play_travel_asked() && !magic_state()->recall.valid && change() &&
                 world_where()->where.kind == WHERE_DUNGEON &&
                 check_near(g_camera.x,g_before.state.x,0.1f) && check_near(g_camera.z,g_before.state.z,0.1f),
                 "Recall crosses from the exterior back to the exact saved dungeon anchor");
    door = passage(4);
    check_expect(door && test_passage(door) && change(),"the recalled dungeon can be left again");
    move_capture(&g_motion);
    check_expect(travel_count() > 15000 && cmd_run("goto Daggerfall") && play_travel_asked() && change(),
                 "goto resolves an actual town name and opens its streamed street");
    check_expect(world_where()->where.kind == WHERE_WORLD && game_state()->region == 17,"Daggerfall arrival updates the persistent region");
    {
        const Entity *actor;
        Camera away;
        df_u32 saved_random;

        saved_random = game_state()->random;
        random_seed(0);
        /*
         * A walking encounter comes a moment after its roll (encounter_coming): its pictures are read a part a frame, never the kind's
         * thirty in the frame of the roll, and it is let in when they are all in memory.
         */
        {
            int frames, held_before, held_during, slots, in_ram, meshes;
            df_u32 ram, mesh_ram;

            wres_stats(&slots,&in_ram,&ram,&held_before,&meshes,&mesh_ram);
            check_expect(!encounter_minute(&seam_level()->scene,&g_camera,0,ENCOUNTER_WALK) && encounter_coming() && !dungeon_count(),
                         "a walking encounter in a real Daggerfall street is not made in the frame of its roll");
            encounter_update(&seam_level()->scene,&g_camera);
            wres_stats(&slots,&in_ram,&ram,&held_during,&meshes,&mesh_ram);
            for (frames = 1; encounter_coming() && frames < ENCOUNTER_COMING_FRAMES_MOST; frames++) { encounter_update(&seam_level()->scene,&g_camera); }
            printf("encounter: a walking encounter's pictures took %d frames to read, %d held while they were\n", frames, held_during - held_before);
            check_expect(!encounter_coming() && frames > 1 && held_during > held_before && dungeon_count() == 1,
                         "a nighttime encounter can spawn in a real Daggerfall street, its pictures read over frames");
        }
        actor = dungeon_entity(0);
        check_expect(actor && actor->pose[ENTITY_WALK].w[0] && encounter_outdoor_actor(actor),
                     "the encounter has real streamed creature art and a combat actor");
        away = g_camera; away.x += 5000;
        encounter_update(&seam_level()->scene,&away);
        check_expect(!dungeon_count(),"the real streamed encounter leaves no combat actor past its leash");
        random_seed(saved_random);
    }
    /* The people inside Daggerfall's buildings, read by GFALL's own reader: shops have a shopkeeper, houses none. */
    {
        int region_t, index_t, block_t, record_t, count, i, k, n, shops, shopkeepers, house_keepers, people_total;
        float tx, tz;
        const TownBuilding *rows;

        check_expect(travel_town_here(&g_camera, &region_t, &index_t, &tx, &tz, &block_t, &record_t), "people: not in a town for the interior test");
        rows = town_buildings(region_t, index_t, &count);
        shops = shopkeepers = house_keepers = people_total = 0;
        for (i = 0; rows && i < count; i++) {
            InteriorPerson people[INTERIOR_PEOPLE];
            const unsigned char *bytes;
            unsigned size;
            int has;

            bytes = town_block_bytes(region_t, index_t, rows[i].block, &size);
            n = interior_people(bytes, size, rows[i].record, people, INTERIOR_PEOPLE);
            people_total += n;
            has = 0;
            for (k = 0; k < n; k++) { has |= interior_shopkeeper(&people[k]); }
            if (rows[i].type == 1) { house_keepers += has; }
            else if (rows[i].type == 0 || rows[i].type == 2 || rows[i].type == 3 || rows[i].type == 13) { shops++; shopkeepers += has; }
        }
        /* Ladders (ladder_climb): a building whose interior has the ladder model has both of its editor markers, the bottom (199.21) and the top (199.22). */
        {
            Bsa *arch = bsa_open("ARCH3D.BSA");
            static ArchEnt cache[ARCH_CACHE];
            int ncache = 0, ladders = 0, complete = 0;

            for (i = 0; arch && rows && i < count; i++) {
                const unsigned char *bytes;
                unsigned size;
                Block *interior;

                bytes = town_block_bytes(region_t, index_t, rows[i].block, &size);
                interior = rmb_load_interior(bytes, size, arch, rows[i].record, cache, &ncache);
                if (!interior) { continue; }
                for (k = 0; k < interior->ninst; k++) {
                    if (interior->act[k].id == LADDER_MODEL) {
                        int a, up = 0, down = 0;

                        ladders++;
                        for (a = 0; a < interior->nmarker; a++) {
                            up += interior->marker[a].record == LADDER_TOP_MARKER;
                            down += interior->marker[a].record == LADDER_BOTTOM_MARKER;
                        }
                        complete += up > 0 && down > 0;
                        break;
                    }
                }
            }
            if (arch) { bsa_close(arch); }
            printf("interior: %d buildings have a ladder, %d with both markers\n", ladders, complete);
            check_expect(ladders > 0 && complete == ladders, "ladders: a building's ladder has no bottom or no top marker");
        }
        printf("interior: %d buildings, %d people, %d of %d shops have a shopkeeper, %d houses\n", count, people_total, shopkeepers, shops, house_keepers);
        check_expect(people_total > 20 && shops > 5 && shopkeepers * 2 > shops && house_keepers == 0, "people: the block's shopkeepers are not in the shops");
        /* A building's key is its own: no two of the town's buildings share one (the record alone was the key, and every block has record 0), whatever the block. */
        {
            int a, c2, same = 0;

            for (a = 0; rows && a < count; a++) {
                for (c2 = a + 1; c2 < count; c2++) {
                    same += town_building_key(region_t,index_t,rows[a].block,rows[a].record) == town_building_key(region_t,index_t,rows[c2].block,rows[c2].record);
                }
            }
            check_expect(count > 1 && same == 0 && town_building_key(region_t,index_t,0,0) != town_building_key(region_t,index_t,1,0), "buildings: two buildings of a town share a key");
        }
        /* Section 3: every interior's points read, with the restriction bytes the BLOCKS.BSA scan found (0, 5..45) and most of them 5 or 10. */
        {
            static RmbRestriction points[192];
            int total = 0, low = 0, odd = 0, k2, m;
            const unsigned char *bytes;
            unsigned size;

            for (i = 0; rows && i < count; i++) {
                bytes = town_block_bytes(region_t, index_t, rows[i].block, &size);
                m = rmb_restrictions(bytes, size, rows[i].record, points, 192);
                for (k2 = 0; k2 < m; k2++) {
                    total++; low += points[k2].level == 5 || points[k2].level == 10;
                    odd += points[k2].level < 0 || points[k2].level > 45;
                }
            }
            check_expect(total > 100 && odd == 0 && low * 10 > total * 7, "access: the interiors' restriction points are not mostly 5 and 10, or are out of 0..45");
        }
    }
    /* Slice 8: a person in the view is named in info mode, greets in talk mode, and has a pocket in steal mode. */
    {
        Scene *sc;
        Camera look;
        int k, found, female_check;

        sc = &seam_level()->scene;
        people_fill(&g_camera);
        found = -1;
        for (k = 0; k < sc->nentities && found < 0; k++) {
            if (sc->entities[k].live && entity_height(&sc->entities[k]) > 0) { found = k; }
        }
        check_expect(found >= 0, "people: no person to talk to in Daggerfall");
        if (found >= 0) {
            const Entity *person;
            char line[400];

            person = &sc->entities[found];
            camera_set(&look, person->x, person->y + entity_height(person) * 0.5f, person->z - 60, 0, 0);
            female_check = activate(sc, &look, MODE_INFO, 0, 0, 1, 160, 100);
            check_expect(female_check, "people: info mode did not take a person");
            character_state()->skill[15] = 100;
            law_state()->crime = 0;
            activate(sc, &look, MODE_TALK, 0, 0, 1, 160, 100);
            check_expect(possessions_state()->page == VIEW_TALK && talkwin_state()->open && talkwin_state()->answer_count > 0,
                         "people: talk mode did not open the window with a greeting");
            talk_shot("talk0");
            /* The window's own buttons: the categories of this town's buildings are listed, Escape leaves. */
            check_expect(talkwin_state()->categories && talkwin_state()->count > 0, "people: the window lists no places");
            check_named_directions(&look);
            check_regional_search(&look);
            click_talk(talkwin_button(TB_TELL));
            talk_shot("talk1");
            click_talk(talkwin_button(TB_WHERE));
            click_talk(talkwin_button(TB_OKAY));
            talk_shot("talk2");
            click_talk(talkwin_button(TB_GOODBYE));
            check_expect(possessions_state()->page == VIEW_NONE, "people: Goodbye did not end the talk");
            /* A shopkeeper's panels: drawn over the world, Exit leaves; a click outside every button leaves it be. */
            check_expect(possessions_service(SERVICE_REPAIR) && possessions_state()->page == VIEW_SERVICE, "people: the repair panel did not open");
            talk_shot("service0");
            click_at(120, 78);
            check_expect(possessions_state()->page == VIEW_SERVICE, "people: a click between the buttons closed the panel");
            click_at(160, 87);
            check_expect(possessions_state()->page == VIEW_NONE, "people: Exit did not close the repair panel");
            check_expect(possessions_service(SERVICE_BANK), "people: the bank's panel did not open");
            talk_shot("service1");
            click_at(160, 87);
            check_expect(possessions_state()->page == VIEW_NONE, "people: Exit did not close the bank's panel");
            /* The innkeeper's panel: its picture, and Goodbye (the fourth row) leaves. */
            check_expect(possessions_service(SERVICE_TAVERN), "people: the tavern's panel did not open");
            talk_shot("tavern0");
            click_at(160, 82);
            check_expect(possessions_state()->page == VIEW_NONE, "people: Goodbye did not close the tavern's panel");
            /* A coven's menu (DAED00I0): Talk, Summon, Quest and Exit; a click between the buttons leaves it be, Exit leaves. */
            check_expect(possessions_service(SERVICE_COVEN) && possessions_state()->service == SERVICE_COVEN, "people: the coven's menu did not open");
            talk_shot("coven0");
            click_at(160, 79);
            check_expect(possessions_state()->page == VIEW_SERVICE, "people: a click between the coven's buttons closed its menu");
            click_at(160, 87);
            check_expect(possessions_state()->page == VIEW_NONE, "people: Exit did not close the coven's menu");
            /* A guild hall's menu: Join is shut to a member; Exit leaves. A yes or no and a number go to their callbacks. */
            check_expect(possessions_guild(1, "Training") && possessions_state()->service == SERVICE_GUILD, "people: the hall's menu did not open");
            talk_shot("guild0");
            click_at(160, 55);
            check_expect(possessions_state()->page == VIEW_SERVICE, "people: a member could press Join");
            click_at(160, 87);
            check_expect(possessions_state()->page == VIEW_NONE, "people: Exit did not close the hall's menu");
            check_guild_rank_dialogues();
            g_asked = -1;
            check_expect(possessions_ask("Join the guild?", ask_done) && possessions_state()->prompt == PROMPT_ASK, "people: the question did not open");
            talk_shot("guild1");
            click_ask(0);
            check_expect(g_asked == 1 && possessions_state()->page == VIEW_NONE, "people: Yes did not reach its callback and close");
            check_expect(possessions_ask("Join the guild?", ask_done), "people: the question did not open again");
            click_ask(1);
            check_expect(g_asked == 0 && possessions_state()->page == VIEW_NONE, "people: No did not reach its callback and close");
            g_number = -1;
            check_expect(possessions_number("How much?", number_done) && possessions_state()->prompt == PROMPT_NUMBER, "people: the number did not open");
            type_char('1'); type_char('2'); type_char('x'); type_char('5');
            type_char(13);
            check_expect(g_number == 125 && possessions_state()->page == VIEW_NONE, "people: the number typed was not 125 with digits only");
            /* The potion maker: Healing's four ingredients clicked into the cauldron, Mix, and a bottle of Healing in the pack. */
            {
                int group[8], index[8], n2, k2, bottles;

                n2 = potion_ingredients(2, group, index, 8);
                for (k2 = 0; k2 < n2; k2++) { item_create(game_state()->inventory_id, group[k2], index[k2], -1); }
                check_expect(possessions_potion() && possessions_state()->page == VIEW_POTION, "people: the potion maker did not open");
                talk_shot("potion0");
                for (k2 = 0; k2 < n2; k2++) { click_at(28, 42); }
                check_expect(cauldron_count() == n2, "people: the ingredients did not go into the cauldron by clicks");
                talk_shot("potion1");
                click_at(190, 48);
                bottles = 0;
                for (k2 = 0; k2 < object_span(); k2++) { if (object_row(k2)->id && potion_of(object_row(k2)->id) == 2) { bottles++; } }
                check_expect(bottles >= 1 && possessions_state()->notice[0] != 0, "people: Mix did not make a bottle of Healing and say so");
                click_at(160, 100);
                click_at(298, 190);
                check_expect(possessions_state()->page == VIEW_NONE, "people: Exit did not close the potion maker");
            }
            /* The spell shop: the spells a person offers listed, one chosen by a click, Buy given its id, Exit leaves. */
            {
                int offered[SPELLSHOP_MOST], listed;

                listed = spellshop_list(4321u, 20, offered, SPELLSHOP_MOST);
                check_expect(listed > 1 && possessions_spellshop(offered, listed, shop_bought) && possessions_state()->page == VIEW_SPELLSHOP, "people: the spell shop did not open");
                talk_shot("spellshop0");
                click_at(60, 30 + 9 + 2);
                check_expect(possessions_state()->selected == 1, "people: a click did not choose the second spell");
                g_shop_id = -1;
                click_at(40, 174);
                check_expect(g_shop_id == offered[1] && possessions_state()->page == VIEW_SPELLSHOP, "people: Buy did not hand over the chosen spell and keep the window");
                click_at(260, 174);
                check_expect(possessions_state()->page == VIEW_NONE, "people: Exit did not close the spell shop");
            }
            /* The spell maker: an effect added from the list, its subtype and numbers by clicks, a name typed, bought into the book, Exit. */
            {
                static const int left[11] = {64, 104, 160, 64, 104, 160, 64, 104, 144, 184, 240};
                static const int top[11] = {94, 94, 94, 114, 114, 114, 134, 134, 134, 134, 134};
                df_u32 book2, rows2[SPELLBOOK_MOST];
                int row, k2, before2, up, value;

                book2 = inventory_book();
                before2 = book2 ? spell_rows(book2, rows2, SPELLBOOK_MOST) : 0;
                check_expect(possessions_spellmaker() && possessions_state()->page == VIEW_MAKER, "maker: the spell maker did not open");
                talk_shot("maker0");
                click_at(255, 125);
                check_expect(possessions_state()->prompt == PROMPT_LIST && possessions_state()->list_count > 20, "maker: the add button did not list the effects");
                row = -1;
                for (k2 = 0; k2 < possessions_state()->list_count; k2++) { if (!strcmp(possessions_state()->list[k2], "Damage")) { row = k2; } }
                check_expect(row >= 0, "maker: Damage is not in the list of effects");
                if (row >= 0) {
                    /* The popup shows LIST_SHOWN rows: the down arrow scrolls one a click. */
                    while (row >= possessions_state()->list_top+LIST_SHOWN) { click_at(POPUP_ARROW_X+2, POPUP_DOWN_Y+2); }
                    click_at(150, POPUP_Y + (row-possessions_state()->list_top) * POPUP_ROW + 3);
                    check_expect(possessions_state()->prompt == PROMPT_LIST && possessions_state()->list_count == 3 && !strcmp(possessions_state()->list[0], "Health"), "maker: Damage did not ask for its subtype");
                    click_at(150, POPUP_Y + 3);
                    check_expect(maker_state()->kind != 0 && maker_state()->spell[1] == 0, "maker: the subtype did not open the numbers");
                    talk_shot("maker1");
                    up = -1;
                    for (k2 = 0; k2 < 11 && up < 0; k2++) { if (maker_spin_allowed(k2)) { up = k2; } }
                    check_expect(up >= 0, "maker: Damage has no number to set");
                    if (up >= 0) {
                        value = maker_value(up);
                        click_at(left[up] + 12, top[up] + 2);
                        check_expect(maker_value(up) == value + 1 || maker_value(up) == value, "maker: the up arrow moved the number the wrong way");
                        click_at(left[up] + 12, top[up] + 12);
                        check_expect(maker_value(up) >= 1, "maker: the down arrow took the number under 1");
                    }
                    click_at(292, 100);
                    check_expect(maker_state()->kind == 0 && maker_price() > 0, "maker: the close button did not leave the numbers with a price");
                    click_at(100, 187);
                    check_expect(possessions_state()->prompt == PROMPT_SPELL_NAME, "maker: the name box did not ask for a name");
                    type_char('Z'); type_char('a'); type_char('p'); type_char(13);
                    check_expect(!strcmp((const char *)maker_state()->spell + MAKER_NAME_AT, "Zap"), "maker: the name typed was not kept");
                    character_state()->gold = 100000;
                    talk_shot("maker2");
                    click_at(256, 155);
                    check_expect(possessions_state()->notice[0] != 0 && spell_rows(book2, rows2, SPELLBOOK_MOST) == before2 + 1, "maker: Buy did not add the spell to the book and say so");
                    click_at(160, 100);
                }
                click_at(256, 187);
                check_expect(possessions_state()->page == VIEW_NONE, "maker: Exit did not close the spell maker");
            }
            /* The item maker: an item taken from the list, a power with its parameter added by clicks, a side effect, ENCHANT, and the item gone from the list. */
            {
                df_u32 gem2, pack2, ids2[SPELLBOOK_MOST];
                int idx, listed, before_gold, row2;

                pack2 = game_state()->inventory_id;
                idx = 0;
                gem2 = item_create(pack2, 3, 1, 9);
                (void)idx;
                character_state()->gold = 1000000;
                check_expect(possessions_itemmaker() && possessions_state()->page == VIEW_ITEMMAKER, "itemmaker: the item maker did not open");
                talk_shot("itemmaker0");
                listed = possessions_im_list(ids2, SPELLBOOK_MOST);
                check_expect(listed > 0, "itemmaker: the list shows nothing to enchant");
                row2 = -1;
                {
                    int k3;

                    for (k3 = 0; k3 < listed && k3 < 4; k3++) { if (ids2[k3] == gem2) { row2 = k3; } }
                }
                if (row2 >= 0) {
                    click_at(280, 52 + row2 * 37);
                    check_expect(itemmaker_state()->item == gem2, "itemmaker: a click on the list did not take the item");
                    click_at(40, 187);
                    check_expect(possessions_state()->prompt == PROMPT_LIST && possessions_state()->list_count > 3, "itemmaker: ADD POWERS did not list the powers");
                    click_at(150, POPUP_Y + 4 * POPUP_ROW + 3);
                    check_expect(possessions_state()->prompt == PROMPT_LIST || itemmaker_state()->pending < 0, "itemmaker: a power chosen did not ask for its parameter");
                    if (possessions_state()->prompt == PROMPT_LIST) { click_at(150, POPUP_Y + 3); }
                    check_expect(itemmaker_state()->kind[0] == 0 && itemmaker_state()->pending < 0, "itemmaker: the first slot is not a finished power");
                    talk_shot("itemmaker1");
                    click_at(25, 61);
                    check_expect(itemmaker_state()->kind[0] == -1, "itemmaker: a click on a power's row did not take it out");
                    click_at(40, 187);
                    while (11 >= possessions_state()->list_top+LIST_SHOWN) { click_at(POPUP_ARROW_X+2, POPUP_DOWN_Y+2); }
                    click_at(150, POPUP_Y + (11-possessions_state()->list_top) * POPUP_ROW + 3);
                    before_gold = character_state()->gold;
                    click_at(225, 122);
                    check_expect(possessions_state()->notice[0] != 0, "itemmaker: ENCHANT said nothing");
                    click_at(160, 100);
                    check_expect(itemmaker_state()->item == 0 && itemmaker_row(gem2) != 0 && character_state()->gold < before_gold, "itemmaker: ENCHANT did not enchant the item and charge for it");
                    talk_shot("itemmaker2");
                }
                click_at(225, 187);
                check_expect(possessions_state()->page == VIEW_NONE, "itemmaker: Exit did not close the item maker");
            }
            /* A Fighters' trainer: a member sees the menu, the service asks the price, lists the skills and teaches one, three hours pass. */
            {
                GuildStep joined;
                df_u32 before;
                int gold;

                guilds_clear();
                guild_join(2, 41, game_state()->minutes, &joined);
                faction_add_reputation(41, 40);
                character_state()->level = 2;
                character_state()->gold = 1000;
                character_state()->skill[32] = 30;
                guilds_state()->last_training = 0;
                state_pass_minutes(2000);
                before = game_state()->minutes;
                gold = character_state()->gold;
                seam_hall_enter(849, 41);
                check_expect(possessions_state()->page == VIEW_SERVICE && possessions_state()->service == SERVICE_GUILD && possessions_state()->service_member &&
                             !strcmp(possessions_state()->service_label, "Training"), "guild: the Fighters' trainer did not open the member's menu");
                click_at(160, 73);
                check_expect(possessions_state()->prompt == PROMPT_ASK, "guild: the lesson's price was not asked");
                click_ask(0);
                check_expect(possessions_state()->prompt == PROMPT_LIST && possessions_state()->list_count == 11, "guild: the trainer's skills were not listed");
                click_at(150, POPUP_Y + 3);
                check_expect(character_state()->gold == gold - 200 && game_state()->minutes == before + 180 && guilds_state()->last_training == before &&
                             possessions_state()->notice[0] != 0, "guild: the lesson did not cost 200 and take three hours");
                possessions_close();
                /* Get Quest at a Fighters Guild: a member of rank 0 is offered a quest of the guild (M0B0..), asked yes or no, and accepted. */
                {
                    int q3, started, bats;

                    quest_reset();
                    guilds_clear(); guild_join(2, 41, game_state()->minutes, &joined);
                    seam_hall_enter(851, 41);
                    check_expect(possessions_state()->page == VIEW_SERVICE, "quest: the Fighters' quest giver did not open the member's menu");
                    click_at(160, 73);
                    if (possessions_state()->prompt == PROMPT_ASK) { click_ask(0); }
                    started = 0;
                    for (q3 = 0; q3 < quest_count(); q3++) { if (quest_at(q3) && quest_at(q3)->qbn.name[0] == 'M' && quest_at(q3)->qbn.name[2] == 'B') { started++; } }
                    check_expect(started == 1, "quest: Get Quest did not start one quest of the Fighters Guild");
                    possessions_close();
                    quest_reset();

                    quest_set_questor((int)gfall_people_id(), 851, "Theodore Gaering", "Daggerfall");
                    q3 = quest_begin("M0B00Y06", 41);
                    check_expect(q3 >= 0 && possessions_state()->prompt == PROMPT_ASK, "quest reward: the wild-animal offer did not open");
                    if (q3 >= 0) {
                        char reward[40];
                        const QuestState *q = quest_at(q3);

                        snprintf(reward, sizeof(reward), "will pay %d gold", q->item[0].amount);
                        check_expect(q->item[0].gold && strstr(possessions_state()->offer, reward),
                                     "quest reward: the wild-animal offer did not name the actual gold amount");
                    }
                    possessions_close();
                    quest_reset();

                    quest_set_questor((int)gfall_people_id(), 851, "Theodore Gaering", "Daggerfall");
                    bats = quest_start("M0B00Y15", 851);
                    check_expect(bats >= 0, "quest: the bat job should bind to the Fighters Guild quest giver");
                    if (bats >= 0) {
                        quest_run();
                        for (q3 = 0; q3 < 4; q3++) { quest_foe_killed(quest_at(bats)->foe[0].number); }
                        seam_hall_enter(851, 41);
                        click_at(160, 73);
                        quest_run();
                        check_expect(!quest_at(bats) && possessions_state()->page == VIEW_MESSAGE &&
                                     strstr(possessions_state()->notice, "Killing bats, even giant ones"),
                                     "quest: Get Quest turns in the completed bat job and shows its reward parchment");
                        possessions_close();
                    }
                    quest_reset();
                    {
                        /* Every quest of ARENA2 starts in Daggerfall (binds its places, people and items) and survives six runs; only the two that are one reputation change and an end (S0000106, S0000107) are over at once. */
                        DIR *dir; struct dirent *ent; int total = 0, failed = 0, ran = 0, instant = 0;
                        char qname[16];
                        int kept = state_capture_world() && save_write(9);

                        dir = opendir("daggerfall/DAGGER/ARENA2");
                        while (dir && (ent = readdir(dir)) != 0) {
                            size_t ln = strlen(ent->d_name);
                            int sl;

                            if (ln < 5 || strcmp(ent->d_name + ln - 4, ".QBN") || ln > 12) { continue; }
                            memcpy(qname, ent->d_name, ln - 4); qname[ln - 4] = 0;
                            total++;
                            quest_reset();
                            quest_set_questor((int)gfall_people_id(), 851, "Theodore Gaering", "Daggerfall");
                            sl = quest_start(qname, 851);
                            if (sl < 0) { failed++; continue; }
                            { int f; for (f = 0; f < 6; f++) { quest_run(); } ran++; if (!quest_at(sl)) { instant++; } }
                            quest_reset();
                        }
                        if (dir) { closedir(dir); }
                        if (kept) { save_read(9); }
                        check_expect(total == 232 && !failed && ran == total && instant == 2, "quest: not every quest of ARENA2 starts and runs in Daggerfall, or one more than S0000106 and S0000107 is over at once");
                        quest_reset();
                    }
                    /* The longest quest record (S0000011.QRC 1010, 5628 characters in all its variants) fits the text buffers. */
                    {
                        static char longest[NOTICE_MAX+64];
                        int len = textrsc_read_in("S0000011.QRC", 1010, longest, sizeof(longest));

                        check_expect(len > 5000 && len < QUEST_DIALOG_CAP && len < NOTICE_MAX, "quest: the longest quest message does not fit the dialog and notice buffers");
                    }
                    /* Brisienna's letter (_BRISIEN item 0, message 1020): it reads, as one text of the record's variants. */
                    {
                        int b = quest_start("_BRISIEN", 0);
                        static char words[4000];

                        check_expect(b >= 0 && quest_at(b)->item[0].object, "quest: _BRISIEN did not start or made no letter");
                        if (b >= 0 && quest_at(b)->item[0].object) {
                            df_u32 letter = quest_at(b)->item[0].object;

                            words[0] = 0;
                            check_expect(quest_item_text(letter, words, sizeof(words)) == 1 && strlen(words) > 40, "quest: Brisienna's letter did not read");
                            check_expect(inventory_transfer(letter, game_state()->inventory_id) && possessions_open(VIEW_INVENTORY,0) && possessions_use(letter) && possessions_state()->notice[0], "quest: Use on Brisienna's letter did not open its words");
                            check_expect(strlen(possessions_state()->notice) == strlen(words), "quest: the letter used from the pack was cut short or empty");
                            possessions_close();
                        }
                        quest_reset();
                    }
                }
            }
            (void)line;
        }
    }
    check_daggerfall_shop();
    check_daggerfall_library();
    check_transport_key();
    /* The street and the watch first: what they leave behind must not stop the place being left and restored (a person of the street has no keep key). */
    street_checks();
    street_reputation_check();
    street_release_check();
    check_offer_pages();
    check_spider_quest();
    /* Teleporting (guild_teleport): to a place on the map, at once, with no gold and no time; one that is not on the map is refused. */
    {
        LocationInfo target;
        int k, here_region, minutes_before, gold_before;

        here_region = game_state()->region;
        target.region = -1;
        for (k = 0; k < travel_count(); k++) {
            LocationInfo candidate;

            if (travel_location(k, &candidate) && travel_known(k) && candidate.region != here_region && candidate.type == 6) { target = candidate; break; }
        }
        check_expect(target.region >= 0, "teleport: no known town elsewhere on the map");
        if (target.region >= 0) {
            minutes_before = (int)game_state()->minutes;
            gold_before = character_state()->gold;
            check_expect(teleport(target.region, target.index) && play_travel_asked(), "teleport: a known place was not arrived at");
            check_expect((int)game_state()->minutes == minutes_before && character_state()->gold == gold_before, "teleport: it took time or gold");
            check_expect(change() && game_state()->region == target.region, "teleport: the player is not in the town's region");
            check_expect(!teleport(-5, 0), "teleport: a place that is none was reached");
            cmd_run("goto Daggerfall"); change();
        }
    }
    /*
     * A new vampire's waking (curse.c's haunt, the game's curse_haunt): a journey into one of the region's dungeons, its crypts counted from the region's lists read once
     * and given back (docs/fixed-bugs.md). It loaded every dungeon of the region before, 268 in Daggerfall's, each reading the region's lists again.
     */
    {
        df_u32 m0, t0, m1, t1;
        int went, region_was = game_state()->region;

        /* On a stream of its own, so the suites after it draw what they drew before (the street's folk among them). */
        seed_stream_begin(0);
        mem_stats(&m0, &t0);
        went = curse_world() && curse_world()->haunt && curse_world()->haunt(region_was);
        mem_stats(&m1, &t1);
        check_expect(went && play_travel_asked() && m1 == m0 && t1 == t0, "crypt: the waking vampire's crypt search kept memory or asked no journey");
        check_expect(went && change() && world_where()->where.kind == WHERE_DUNGEON && game_state()->region == region_was, "crypt: the waking vampire was not taken into a dungeon of the region");
        cmd_run("goto Daggerfall"); change();
        seed_stream_end();
    }
    walk_across_origin();
    drop_outside();
    region = index = -1;
    for (i = 0; i < travel_count(); i++) {
        travel_location(i,&place);
        if (place.type == 6) { region = place.region; index = place.index; break; }
    }
    check_expect(region >= 0 && travel_go(region,index) && change(),"goto accepts a real tavern location as well as towns");
    /* The doors keep hours now (building_try_enter): the entrance is tried at noon. */
    state_pass_minutes((df_u32)((12*60 + 1440 - (int)(game_state()->minutes % 1440u)) % 1440));
    door = passage(1);
    check_expect(door != 0,"a streamed tavern has a building entrance");
    if (door) {
        Scene *entry_scene;
        int k, entered;

        /* Use a real tavern door so its arrival can be distinguished from a house's. */
        entry_scene = &seam_level()->scene;
        msg_clear();
        entered = 0;
        for (k = 0; k < entry_scene->nusables && !entered; k++) {
            const Usable *candidate;
            const TownBuilding *building;

            candidate = &entry_scene->usables[k];
            if (candidate->kind != USE_PASSAGE || candidate->what != 1 || candidate->reach <= 0) { continue; }
            building = town_building(region, index, candidate->tag >> 8, candidate->tag & 0xff);
            if (building && building->type == BUILDING_TAVERN && test_passage(candidate) && play_travel_asked()) {
                door = candidate; entered = 1;
            }
        }
        stream_world(door->cx,door->cz,&bx,&bz);
        if (entered) {
            tavern_tag = door->tag;
            check_expect(!tavern_map_name(region, index, tavern_tag, tavern_name, sizeof(tavern_name), 0),
                         "tavern: a queued entry has not revealed the map name yet");
        }
        check_expect(!strstr(message_line(), "You've entered"), "tavern: the announcement appeared before arrival");
        law_state()->crime = 0;
        check_expect(entered && change() && !seam_level()->streamed && !seam_level()->sky && world_where()->where.kind == WHERE_INSIDE,
                     "the tavern entrance opens its interior on a separate place heap");
        check_expect(!strncmp(message_line(), "You've entered The ", sizeof("You've entered The ") - 1),
                     "tavern: entering did not announce its named sign on the HUD");
        {
            float mx, my, mz;

            /* The editor markers of the inside are there to be picked: the enter marker (record 8), and beds (record 4) if the building has them. */
            check_expect(entered && world_marker_nth(travel_whole_world(), 8, 0, &mx, &my, &mz), "tavern: the inside's enter marker is not read from the place");
        }
        if (entered && world_where()->where.kind == WHERE_INSIDE) {
            check_tavern_music();
            check_tavern_patron(&seam_level()->scene);
            check_tavern_bed();
        }
        msg_clear();
        door = passage(2); check_expect(door && test_passage(door) && change(),"the interior exit returns to the streamed world");
        check_expect(!strstr(message_line(), "You've entered"), "tavern: leaving incorrectly announced a building arrival");
        stream_world(g_camera.x,g_camera.z,&ax,&az);
        check_expect(ax-bx < 200 && ax-bx > -200 && az-bz < 200 && az-bz > -200,"leaving a building lands beside the same world door");
        check_expect(tavern_tag >= 0 && tavern_map_name(region, index, tavern_tag, tavern_name, sizeof(tavern_name), 1),
                     "tavern: the outdoor automap shows the visited tavern's sign on hover");
    }
    check_page_art();
    travel_with_foes();
    no_orphans();
    maps_and_trip();
    check_south_gate_arrival();
    /* Save a little past a rebase: reopening centres the stream on a
     * different chunk, so every live logical position must be translated. */
    move_place(g_camera.x+32*STREAM_CHUNK,g_camera.y,g_camera.z,0); move_camera(&g_camera);
    seam_world_step(&g_camera,0.05f);
    move_place(g_camera.x+2*STREAM_CHUNK,g_camera.y,g_camera.z,0); move_camera(&g_camera);
    seam_world_step(&g_camera,0.05f);
    {
        MissileInfo *missile;
        missile = &magic_state()->missile[0]; mem_zero(missile,sizeof(*missile));
        missile->live = 1; missile->spell = 7; missile->level = 10; missile->target = 3;
        missile->x = g_camera.x+20; missile->y = g_camera.y+10; missile->z = g_camera.z+30; missile->dz = 1;
    }
    state_pose(g_camera.x,g_camera.y,g_camera.z,move_yaw(),0); state_capture_motion();
    state_save_label("World round trip");
    /* The street checks above sent the player to prison for months: a pile left outside for that long is gone (the town's sweep, docs/gfall-place-state.md), so this test's own is dropped again. */
    if (!object_at(g_dropped)) { drop_outside(); }
    {
        /* A dropped pile is given one of the treasure pictures when it is made and keeps it (FALL.EXE keeps a pile's image on the pile): through an epoch's turn, which would change a
         * picture worked out from the place's seed, and through the save below. */
        const ObjectInfo *pile = object_at(g_dropped);

        g_dropped_picture = pile ? pile->dropped_image : 0;
        check_expect(pile && g_dropped_picture/IMAGE_ARCHIVE_STRIDE == RDB_TREASURE_ARCHIVE &&
                     treasure_icon(ground_picture(pile)) == g_dropped_picture%IMAGE_ARCHIVE_STRIDE, "pile picture: a dropped pile was not given one of the treasure pictures");
        state_pass_minutes((PLACE_EPOCH_DAYS+1)*MINUTES_PER_DAY);
        check_expect(object_at(g_dropped) && object_at(g_dropped)->dropped_image == g_dropped_picture, "pile picture: the pile's picture changed with the epoch");
        state_pose(g_camera.x,g_camera.y,g_camera.z,move_yaw(),0); state_capture_motion();
    }
    check_expect(seam_capture_world() && save_write(6),"save an outside place with its stream origin");
    child = fork();
    if (!child) { execl("/proc/self/exe","gfall-test","--gfall-resume-world",test_root,(char *)0); _exit(127); }
    status = -1;
    if (child > 0) { waitpid(child,&status,0); }
    check_expect(child > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0,"a fresh process restores the outdoor save and explored map");
    check_expect(save_read(6) && seam_open_place(1,0,&x,&y,&z),"load an outside save instead of always reopening the Hold");
    check_expect(object_at(g_dropped) && object_at(g_dropped)->dropped_image == g_dropped_picture, "pile picture: a save and load changed the pile's picture");
    check_expect(seam_land(&g_camera,1,0), "land in the restored outdoor world");
    check_expect(tavern_tag >= 0 && tavern_map_name(region, index, tavern_tag, tavern_name, sizeof(tavern_name), 1),
                 "tavern: the building name stays revealed through save and load");
    check_expect(seam_level()->streamed && world_where()->where.kind == WHERE_WORLD,"outside restore retains the streamed place kind");
    check_expect(check_near(magic_state()->missile[0].x-g_camera.x,20,0.1f) &&
                 check_near(magic_state()->missile[0].z-g_camera.z,30,0.1f),
                 "outside load translates a saved in-flight missile into the reopened stream's frame");
    {
        const ObjectInfo *drop;
        PlaceWhere anchor;
        float px, py, pz, dx, dy, dz, length;
        drop = object_at(g_dropped);
        check_expect(drop && inventory_rows(drop->id,-1,0,0) > 0,"an outdoor pile and its items survive travel and a save/load");
        anchor = world_where()->where;
        check_expect(ground_position(drop,&px,&py,&pz) &&
                     travel_return(&anchor,px,py+WALK_EYE,pz-8,0,0) && change(),
                     "the saved outdoor pile can be revisited from a later stream origin");
        seam_creatures(&g_camera);
        ground_position(object_at(g_dropped),&px,&py,&pz);
        dx = px-g_camera.x; dy = py+12-g_camera.y; dz = pz-g_camera.z; length = df_sqrt(dx*dx+dy*dy+dz*dz);
        check_expect(ground_aim(g_camera.x,g_camera.y,g_camera.z,dx/length,dy/length,dz/length,128,0) == g_dropped,
                     "a revisited outdoor pile is visible and pickable at its saved world position");
    }
    {
        /*
         * Ten heaps round the player (2026-12-02): what a fight with the watch leaves in a street. Only the four nearest were shown, and a heap not shown cannot be used: the other
         * six were not there until the player walked onto them. Every one within the range is shown and can be aimed at now (ground.c, GROUND_VISIBLE).
         */
        df_u32 heap[HEAPS_TEST];
        float px, py, pz, dx, dy, dz, length, rise;
        int k, seen = 0, hit;

        for (k = 0; k < HEAPS_TEST; k++) {
            float turn = DF_TAU * (float)k / HEAPS_TEST;

            heap[k] = ground_container(g_camera.x + HEAPS_TEST_RING * df_sin(turn), move_body()->feet[1], g_camera.z + HEAPS_TEST_RING * df_cos(turn));
            if (heap[k]) { item_create(heap[k], 3, 0, 1); }
        }
        seam_creatures(&g_camera);
        for (k = 0; k < HEAPS_TEST; k++) {
            if (!heap[k] || !ground_position(object_at(heap[k]), &px, &py, &pz)) { continue; }
            /* A heap is picked near the middle of its picture, and the pictures are 21 to 53 high: the aim is tried up its height. */
            for (rise = HEAPS_TEST_RISE, hit = 0; rise <= HEAPS_TEST_RISE_MOST && !hit; rise += HEAPS_TEST_RISE) {
                dx = px - g_camera.x; dy = py + rise - g_camera.y; dz = pz - g_camera.z; length = df_sqrt(dx * dx + dy * dy + dz * dz);
                hit = ground_aim(g_camera.x, g_camera.y, g_camera.z, dx / length, dy / length, dz / length, HEAPS_TEST_RING * 2, 0) == heap[k];
            }
            seen += hit;
        }
        printf("heaps: %d of %d heaps round the player can be aimed at\n", seen, HEAPS_TEST);
        check_expect(seen == HEAPS_TEST, "heaps: ten heaps lie round the player and not every one is shown and can be used");
        for (k = 0; k < HEAPS_TEST; k++) { if (heap[k] && heap[k] != g_dropped) { object_purge(heap[k]); } }
        seam_creatures(&g_camera);
    }
    folk_checks();
    /* The region events' streets and the street's talk (check_streetlife.c). */
    check_street_life();
    check_castle_entry();
    check_rest_outdoors();
    check_palace_music();
    check_noise_rules();
    check_wait_command();
    check_quest_codes();
    check_wading();
    check_stranded_creature();
    check_sunk_start();
    check_court_talk();
    check_curse_arrival();
    check_every_quest();
    check_every_service();
    check_every_spell_help();
    check_unfactioned_buildings();
restore:
    seam_close_hold(); check_restore(&g_before); state_restore_world(); world_restore();
    fs_delete("gfall\\saves\\S0006.SAV"); fs_remove_dir("gfall\\saves"); fs_remove_dir("gfall");
    fs_set_root("build/ARENA2"); unlink(test_root); fs_remove_dir("gfall-world-data"); vfs_mount(root);
    check_expect(seam_open_place(1,0,&x,&y,&z),"restore the original game after world travel tests");
    check_expect(seam_land(&g_camera,1,0), "land in the original game after world travel tests");
}
