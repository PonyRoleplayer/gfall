#include "game/dagger/play/state.h"
#include "game/dagger/play/people/events.h"
#include "game/dagger/tables/sounds.h"
#include "game/dagger/formats/worldmap.h"
#include "game/dagger/places/people.h"
#include "engine/sound/ambience.h"

#include "world.h"

/*
 * A region's events outdoors in its towns (docs/game-events-ambience.md; the user's design of 2026-11-30): following the player, the town of the map pixel underfoot (where.region and
 * where.index keep the last town out in the wilds), each world frame. The song a fair day gives way to is set for the tables' soundscape (sounds_set_event_song) when it changes and the
 * engine asked for the song again; none indoors, in the wilds or with the switch off. What it costs a frame: a map lookup and four events looked at.
 */

static int g_song = -1;

void gfall_event_mood_step(void)
{
    const WorldState *w = world_where();
    TownAmbience am;
    int region, index, song = EVENT_SONG_NONE;

    if (w->where.kind == WHERE_WORLD && events_on() && worldmap_location(w->px, w->py, &region, &index) && people_settle(worldmap_location_type(w->px, w->py)) &&
        events_town_ambience(region, &am)) {
        song = am.song;
    }
    if (song == g_song) { return; }
    g_song = song;
    sounds_set_event_song(song);
    ambience_song_again();
}
