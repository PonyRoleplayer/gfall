#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/quests/quest.h"

#include "engine/core/mem.h"
#include "engine/sound/sound.h"

#include "game/dagger/formats/sndfile.h"
#include "game/dagger/places/travel.h"

#include "world.h"
#include "internal.h"
/*
 * Changing transport (apps/gfall/world; split from world.c on 2026-11-29): the list on foot, horse, cart and ship, boarding the ship and going ashore, and the mount's sound.
 */
/* transport_toggle_ship (inven.c 1582..1603): on land with a ship owned, the place and the feet are kept and the player goes aboard (region SHIP_REGION, location 1 for the small ship, 2 for the large); aboard, back to where they stood. */
static void transport_ship(void)
{
    ShipBack *back = &world_where()->ship;
    const PlaceWhere *here = &world_where()->where;
    MotionState motion;

    if (back->valid && here->kind == WHERE_WORLD && here->located && here->region == SHIP_REGION) {
        if (travel_return(&back->where,back->x,back->y,back->z,back->yaw,back->pitch)) { back->valid = 0; msg_set("You go ashore."); }
        else { msg_set("Your ship's shore is unavailable."); }
        return;
    }
    if (!bank_state()->ship) { msg_set("You have no ship."); return; }
    if (here->kind != WHERE_WORLD || !hold_open) { msg_set("You can only board your ship from outside."); return; }
    travel_capture();
    back->where = world_where()->where;
    move_capture(&motion);
    back->x = motion.feet[0]; back->y = motion.feet[1] + (motion.mount ? WALK_EYE : motion.eye); back->z = motion.feet[2];
    back->yaw = motion.yaw; back->pitch = motion.pitch;
    if (travel_go_aboard(SHIP_REGION,bank_state()->ship == SHIP_LARGE ? 2 : 1)) { move_mount(0, 0); back->valid = 1; msg_set("You board your ship."); }
    else { msg_set("Your ship is not at anchor."); }
}

static df_u32 g_transport_items[TRANSPORT_EXIT];

static void transport_chosen(int row)
{
    if (row == TRANSPORT_BOARD_SHIP) {
        transport_ship();
    } else if (move_mount(&hold_level.scene, g_transport_items[row])) {
        msg_set(row == TRANSPORT_ON_FOOT ? "You are on foot." :
                row == TRANSPORT_RIDE_HORSE ? "You mount your horse." : "You hitch up your cart.");
    } else {
        msg_set("You need clear ground to mount here.");
    }
}

void gfall_transport(void)
{
    const PlaceWhere *here = &world_where()->where;
    unsigned enabled = 0;
    int i, aboard;

    if (!hold_open || here->kind != WHERE_WORLD) { msg_set("You cannot change transportation indoors."); return; }
    mem_zero(g_transport_items, sizeof(g_transport_items));
    aboard = world_where()->ship.valid && here->located && here->region == SHIP_REGION;
    if (!aboard) { enabled |= 1u << TRANSPORT_ON_FOOT; }
    if (aboard || bank_state()->ship) { enabled |= 1u << TRANSPORT_BOARD_SHIP; }
    for (i = 0; !aboard && i < object_span(); i++) {
        const ObjectInfo *item = object_row(i);

        if (item->id && item->type == RECORD_ITEM && item->parent == game_state()->inventory_id &&
            item->group == ITEM_GROUP_TRANSPORT && !(item->flags & ITEM_UNPAID)) {
            if (item->index == 1) { g_transport_items[TRANSPORT_RIDE_HORSE] = item->id; }
            if (item->index == 0) { g_transport_items[TRANSPORT_RIDE_CART] = item->id; }
        }
    }
    if (g_transport_items[TRANSPORT_RIDE_HORSE]) { enabled |= 1u << TRANSPORT_RIDE_HORSE; }
    if (g_transport_items[TRANSPORT_RIDE_CART]) { enabled |= 1u << TRANSPORT_RIDE_CART; }
    possessions_transport(enabled, transport_chosen);
}

void gfall_mount_sound(int active)
{
    enum { HORSE_WALK_SOUND = 365, HORSE_TROT_SOUND = 366, CART_SOUND = 372 };
    static int handle, playing;
    float speed = active ? move_mount_speed() : 0;
    int sound = 0;

    if (speed > 2) {
        if (move_mounted() == MOUNT_CART) { sound = CART_SOUND; }
        else {
            int walk = ground_speed(character_state()->attribute[ATTR_SPD], 0, 0, 0, 0, 0);

            sound = speed > (walk + HORSE_SPEED_ADD) * 0.75f ? HORSE_TROT_SOUND : HORSE_WALK_SOUND;
        }
    }
    if (sound != playing) { sound_stop(handle); handle = 0; playing = sound; }
    if (sound && !sound_playing(handle)) {
        handle = sound_play(sndfile_clip(sndfile_by_id((df_u32)sound)), 1, 0, SOUND_LOOP);
    }
}
