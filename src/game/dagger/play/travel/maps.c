#include "game/dagger/play/travel/maps.h"
#include "game/dagger/play/character/curse.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/combat/weapon.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/play/travel/travel.h"
static MapsHooks g_hooks;
static int g_open;
void maps_install(const MapsHooks *hooks) { g_hooks = *hooks; }
int maps_up(void) { return g_open; }
int maps_open(int travel)
{
    if (g_open || !game_state()->ready || character_state()->health <= 0 || !g_hooks.open) { return 0; }
    /* travel_map_open: a vampire, or a class hurt by sunlight, cannot start a fast travel by day (a teleport is not one). */
    if (travel && travel != 100 && (curse_form() == CURSE_FORM_VAMPIRE || (game_state()->career.flags & CLASS_SUN_DAMAGE)) && game_state()->minutes % MINUTES_PER_DAY >= (df_u32)DAWN_MINUTE && game_state()->minutes % MINUTES_PER_DAY < (df_u32)DUSK_MINUTE) {
        msg_set("You cannot initiate fast travel during the day."); return 0;
    }
    /* travel_map_open, next: no map to travel by (nor the Mages Guild's teleport) while a creature of any side is alive about (TRAVEL_FOES_TEXT). */
    if (travel && dungeon_alive()) { msg_set(TRAVEL_FOES_TEXT); return 0; }
    if (!g_hooks.open(travel)) { msg_set(travel ? "You must be outside to travel." : "No map is available here."); return 0; }
    if (!state_mode_push(GAME_READING)) { if (g_hooks.close) { g_hooks.close(); } return 0; }
    g_open = 1; weapon_cancel(); return 1;
}
void maps_close(void)
{
    if (!g_open) { return; }
    if (g_hooks.close) { g_hooks.close(); }
    g_open = 0; state_mode_pop();
}
void maps_frame(const PlayIn *input) { if (g_open && g_hooks.frame && g_hooks.frame(input)) { maps_close(); } }
void maps_overlay(void) { if (g_open && g_hooks.overlay) { g_hooks.overlay(); } }
