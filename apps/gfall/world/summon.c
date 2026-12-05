#include "game/dagger/play/combat/dungeon.h"

#include "engine/scene/spawn.h"
#include "engine/core/mem.h"
#include "engine/scene/stream.h"

#include "game/dagger/tables/enemies.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/places/wild.h"
#include "game/dagger/formats/worldmap.h"

#include "world.h"
#include "internal.h"
/*
 * Creatures made in the place while playing (apps/gfall/world; split from world.c on 2026-11-29): a soul let out of its gem, an ally an artifact summons, the creature the Wabbajack
 * turns another into, and where a random encounter outdoors may stand. In a dungeon the encounters' own code places them (play/combat/encounter.c); elsewhere they are spawned here from
 * the place's prepared art (art.c).
 */
int hold_outdoor_site(const Camera *camera, int *settlement)
{
    double wx, wz, x0, z0, x1, z1;
    int px, py, blocks, climate, type;

    wild_here(camera,&px,&py);
    stream_world(camera->x,camera->z,&wx,&wz);
    *settlement = wild_town(wx,wz,&x0,&z0,&x1,&z1,&blocks,&climate,&type) &&
                  wx >= x0 && wx < x1 && wz >= z0 && wz < z1;
    return worldmap_climate(px,py);
}

/* Graveyards by night (encounter.h): the camera's pixel is a graveyard's, its region and index. */
int hold_outdoor_graveyard(const Camera *camera, int *region, int *index)
{
    int px, py;

    wild_here(camera,&px,&py);
    return worldmap_location_type(px,py) == WORLDMAP_GRAVEYARD && worldmap_location(px,py,region,index);
}

static int ench_spawn_at(int kind, int team, const float *at)
{
    Camera cam;
    SpawnSpot spot;
    Entity entity, *live;
    Body *body;
    SpawnId id;
    int rate, foe;

    /* Any kind the game knows: the classic creatures and the class enemies and the watch (the Skull of Corruption copies whoever is nearest, monster_summon_near_player(creature_list[0] mobile id)). */
    if (!hold_open || !ENEMY_IS_KNOWN(kind)) { return 0; }
    move_camera(&cam);
    if (world_where()->where.kind == WHERE_DUNGEON) {
        return encounter_summon(&cam,kind,team);
    }
    if (hold_level.streamed ? !hold_streamed_soul_art(kind,&entity,&rate) :
        !hold_spawn_art(kind,foe_archive(kind),&entity,&rate)) { return 0; }
    if (!entity.pose[ENTITY_WALK].w[0]) { return 0; }
    mem_zero(&spot,sizeof(spot));
    body = move_body();
    spot.x = at ? at[0] : body->feet[0]; spot.y = at ? at[1] : body->feet[1]; spot.z = at ? at[2] : body->feet[2];
    spot.inner = at ? 0 : 128; spot.outer = 512; spot.climb = 128;
    spot.height = entity.pose[ENTITY_WALK].h[0];
    if (spot.height < 24) { spot.height = 24; }
    if (spot.height > 128) { spot.height = 128; }
    spot.radius = 12; spot.flags = SPAWN_DRY;
    /* Under the open sky, in a town only on its walking cells (wild_walkable): a soul let out stood inside a shop, shut in behind its door. */
    if (hold_level.streamed) { spot.allow = wild_walkable; }
    if (!spawn_find(&hold_level.scene,&cam,&spot,&entity.x,&entity.y,&entity.z)) { return 0; }
    entity.live = 1; entity.flags |= ENT_MOVES;
    id = spawn_add(&hold_level.scene,&entity,0);
    live = spawn_get(id);
    if (!live) { return 0; }
    foe = dungeon_add(live,kind,0,rate);
    if (foe < 0) { spawn_remove(id); return 0; }
    dungeon_loaded(foe);
    dungeon_set_team(foe,team);
    dungeon_wake(foe);
    /*
     * Under the open sky it joins the encounters' own, so a save keeps it (encounter.h, EncounterRoll): its pictures stay the place's cache's. With their ENCOUNTERS full it is not
     * made: one left out of them was never let go past the leash nor saved, and stood about for good (and with it no map to travel by, TRAVEL_FOES_TEXT).
     */
    if (hold_level.streamed && !encounter_adopt(id,foe,kind,foe_archive(kind))) { dungeon_remove(foe); return 0; }
    return 1;
}

static int ench_spawn_creature(int kind, int team) { return ench_spawn_at(kind,team,0); }

/* The Wabbajack: the creature becomes another of the kind where it stands (a dungeon's; the place's art decides), and is gone itself. */
int gfall_transform(int victim, int kind)
{
    Camera cam;
    const Entity *old;
    int before, ok;

    if (!hold_open || !ENEMY_IS_KNOWN(kind)) { return -1; }
    old = dungeon_entity(victim);
    if (!old || !old->live || old->dead) { return -1; }
    before = dungeon_max_health(victim);
    move_camera(&cam);
    dungeon_next_transformed(1);
    if (world_where()->where.kind == WHERE_DUNGEON) { ok = encounter_place_at(&cam,kind,0,old->x,old->y,old->z,ENC_AT_CLIMB); }
    else { float at[3]; at[0] = old->x; at[1] = old->y; at[2] = old->z; ok = ench_spawn_at(kind,TEAM_HOSTILE,at); }
    dungeon_next_transformed(0);
    if (!ok) { return -1; }
    dungeon_remove(victim);
    ok = dungeon_max_health(dungeon_last_added())-before;
    return ok < 0 ? -ok : ok;
}

void gfall_release_soul(int kind) { ench_spawn_creature(kind,TEAM_HOSTILE); }
int gfall_summon_ally(int kind)
{
    int ok;

    dungeon_next_summoned(1);
    ok = ench_spawn_creature(kind,TEAM_PLAYER);
    dungeon_next_summoned(0);
    return ok;
}
