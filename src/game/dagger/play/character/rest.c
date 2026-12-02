#include "game/dagger/formats/sndfile.h"
#include "game/dagger/play/character/rest.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/magic/enchant.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/people/lodging.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/input/move.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/play/character/progress.h"
#include "game/dagger/play/combat/encounter.h"
#include "engine/core/mem.h"

static RestState g;
static const Scene *g_scene;
const RestState *rest_state(void) { return &g; }
void rest_reset(void) { mem_zero(&g,sizeof(g)); g_scene = 0; }

static int (*g_site)(RestSite *out);

void rest_set_site(int (*site)(RestSite *out))
{
    g_site = site;
}

static void (*g_room)(df_u32 building, int tavern);

void rest_set_room(void (*go)(df_u32 building, int tavern))
{
    g_room = go;
}

/* rest_allowed (src/lifted/rest.c 197): 1 when the player may sleep here; else the reason is said and the screen closes. */
static int may_sleep(void)
{
    RestSite site;
    int to_room, why;

    if (!g_site || !g_site(&site)) { return 1; }
    why = rest_allowed(&site, game_state()->minutes, &to_room);
    if (why == REST_NO_ROOM) { msg_set(no_room_line()); }
    else if (why == REST_VAGRANT) { msg_set(words_state(TEXT_VAGRANT)); }
    /* tavern_go_to_room: a rented room, or a knight's hall, puts the player on its bed. */
    if (to_room && g_room) { g_room(site.building, site.building_type == BUILDING_TAVERN); }
    /* Vagrancy and trespass are crime 8 (rest_allowed notes it and calls the watch). */
    if (why == REST_VAGRANT || why == REST_TRESPASS) { law_note(CRIME_VAGRANCY); guards_summon(1); }
    return why == REST_OK;
}

static void (*g_dream)(int movie);
void rest_set_dream(void (*play)(int movie)) { g_dream = play; }

void rest_close(void)
{
    if (g.open) {
        int movie;

        state_mode_pop();
        /* An infection's dream is shown on the first rest that ends with the infection still pending (rest_close): ANIM0002.VID for lycanthropy, ANIM0004.VID for vampirism, once, after the
         * closing line and before the skills are checked. No text goes with it. Without a player the flag is only spent. */
        movie = curse_dream();
        if (movie && g_dream) { g_dream(movie); }
        /* Skills are checked for a raise only after a night's sleep: waiting (loiter) does not raise them, nor does opening the screen and closing it at once. */
        if (g.elapsed > 0 && !g.loiter) { progress_rest(); }
    }
    encounter_rest_watch(0);
    g.open = 0; g_scene = 0; g.revision++;
}

int rest_open(const Scene *scene, const Camera *cam)
{
    if (g.open) { return 1; }
    if (!game_state()->ready || character_state()->health <= 0) { return 0; }
    /* A vampire who has not killed for 16 hours cannot rest (rest_open: TEXT.RSC 36). */
    if (curse_hungry()) { msg_set(words_state(TEXT_VAMPIRE_HUNGRY)); return 0; }
    /* rest_open (FALL.EXE, guilds.c): a creature near says TEXT 354; falling or jumping is refused without a word; water says TEXT 355. */
    if (dungeon_nearby(cam,ENEMIES_NEAR)) { msg_set(words_state(TEXT_REST_ENEMIES)); return 0; }
    if (!scene) { return 0; }
    /* rest_open: in a dungeon's water or in the land's (in_dungeon_water or D_001962A0, guilds.c 531). */
    if (move_in_water() || move_wading()) { msg_set(words_state(TEXT_REST_WATER)); return 0; }
    if (!move_body()->grounded) { return 0; }
    if (!state_mode_push(GAME_REST)) { return 0; }
    rest_reset(); g.open = 1; g_scene = scene; g.revision++;
    encounter_rest_watch(1);
    return 1;
}

void rest_recover(void)
{
    CharacterState *who;
    int rate, heal, fatigue;
    who = character_state(); rate = HEAL_BASE;
    if (who->health <= 0 || curse_hungry()) { return; }
    /* func_00071606.c: rapid healing is RAPID_ALWAYS, or RAPID_DAYLIGHT by day, or RAPID_DARKNESS when not in daylight (the first that applies). */
    if ((game_state()->career.rapid & RAPID_ALWAYS) ||
        ((game_state()->career.rapid & RAPID_DAYLIGHT) && enchant_daylight()) ||
        ((game_state()->career.rapid & RAPID_DARKNESS) && !enchant_daylight())) { rate += HEAL_RAPID; }
    rate += who->skill[SKILL_MEDICAL];
    heal = who->max_health*rate/HEAL_DIVISOR+(who->attribute[ATTR_END]-ATTRIBUTE_NEUTRAL)/HEAL_END_DIV;
    if (heal < 1) { heal = 1; }
    who->health += heal;
    if (who->health > who->max_health) { who->health = who->max_health; }
    fatigue = fatigue_maximum(game_state()->base_attribute[ATTR_STR],game_state()->base_attribute[ATTR_END]) >> FATIGUE_REST_SHIFT;
    who->fatigue = fatigue_add(who->fatigue,fatigue,who->attribute[ATTR_STR],who->attribute[ATTR_END]);
    if (!(game_state()->career.flags & CLASS_NO_MAGICKA_REGEN)) {
        who->magicka += who->max_magicka >> MAGICKA_REST_SHIFT;
        if (who->magicka > who->max_magicka) { who->magicka = who->max_magicka; }
    }
    skill_use(SKILL_MEDICAL);
}

static int healed(void)
{
    const CharacterState *who;
    who = character_state();
    return who->health == who->max_health &&
        who->fatigue == fatigue_maximum(who->attribute[ATTR_STR],who->attribute[ATTR_END]) &&
        ((game_state()->career.flags & CLASS_NO_MAGICKA_REGEN) || who->magicka == who->max_magicka);
}

void rest_frame(const PlayIn *in, const Camera *cam)
{
    int click, n, interrupted;
    df_u32 minute;
    if (!g.open || !in) { return; }
    if (in->ch == 27) { rest_close(); return; }
    click = (in->mouse_pressed & 1) && in->on_picture;
    if (g.stage == REST_CHOOSE) {
        if (click && in->cy >= 63 && in->cy <= 86 && in->cx >= 87 && in->cx <= 232) {
            play_sound(SND_CLICK);
            if (in->cx <= 183 && !may_sleep()) { rest_close(); return; }
            if (in->cx <= 134) { g.stage = REST_HOURS; }
            else if (in->cx <= 183) { g.until_healed = 1; g.stage = REST_RUNNING; }
            else { g.loiter = 1; g.stage = REST_HOURS; }
            g.revision++;
        }
    } else if (g.stage == REST_HOURS) {
        n = g.input[0] ? (g.input[1] ? 2 : 1) : 0;
        if (in->ch >= '0' && in->ch <= '9' && n < 2) { g.input[n] = (char)in->ch; g.input[n+1] = 0; g.revision++; }
        if (in->ch == 8 && n) { g.input[n-1] = 0; g.revision++; }
        if (in->ch == 13) {
            g.hours = 0;
            for (n = 0; g.input[n]; n++) { g.hours = g.hours*10+g.input[n]-'0'; }
            if (g.hours < 1 || (g.loiter && g.hours > LOITER_HOURS_MOST)) {
                msg_set(g.loiter ? "Loiter for 1 to 3 hours." : "Rest for 1 to 99 hours.");
            } else { g.stage = REST_RUNNING; g.revision++; }
        }
    } else {
        if (click && in->cx >= 140 && in->cx <= 179 && in->cy >= 76 && in->cy <= 85) { rest_close(); return; }
        if (dungeon_nearby(cam,ENEMIES_NEAR)) { msg_set(words_state(TEXT_REST_ENEMIES)); rest_close(); return; }
        {
            /* rest_update: a tavern room whose time has run out wakes the sleeper. */
            RestSite site;
            if (g_site && g_site(&site) && site.kind == SITE_INSIDE && site.building_type == BUILDING_TAVERN &&
                room_expired(site.building, game_state()->minutes)) {
                msg_set(room_expired_line()); rest_close(); return;
            }
        }
        g.time += in->dt;
        if (g.time >= (g.loiter ? 1.8f : 0.5f)) {
            g.time = 0; minute = game_state()->minutes; state_pass_minutes(MINUTES_PER_HOUR); g.elapsed++;
            if (character_state()->health <= 0) { rest_close(); return; }
            interrupted = 0;
            for (n = 1; n <= MINUTES_PER_HOUR && !interrupted; n++) {
                interrupted = encounter_minute(g_scene,cam,minute+n,g.loiter ? ENCOUNTER_LOITER : ENCOUNTER_REST);
            }
            if (!g.loiter) { rest_recover(); }
            if (interrupted) { msg_set("Your rest is interrupted by an enemy."); rest_close(); return; }
            /* A quest placed a creature near the player in that hour (encounter_rest_watch): "There are enemies nearby." */
            if (encounter_rest_came()) { msg_set(words_state(TEXT_REST_ENEMIES)); rest_close(); return; }
            g.revision++;
            if ((g.until_healed && healed()) || (!g.until_healed && g.elapsed >= g.hours)) {
                msg_set(g.loiter ? "You finish loitering." : g.until_healed ? "You are healed." : "You wake up.");
                rest_close();
            }
        }
    }
}
