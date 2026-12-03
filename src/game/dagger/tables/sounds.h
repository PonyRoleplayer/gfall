#ifndef DF_SOUNDS_H
#define DF_SOUNDS_H

#include "engine/assets/soundscape.h"
#include "engine/scene/scene.h"

/*
 * What Daggerfall's places sound like, as Daggerfall Unity has it
 * (SongManager, AmbientEffectsPlayer, RDBLayout and GameObjectHelper).
 * Read docs/sound.md.
 */

enum {
    SCAPE_DUNGEON,
    SCAPE_TOWN,
    SCAPE_HOUSE
};

/*
 * A place's soundscape: kind SCAPE_*, index the location (which of a
 * playlist's songs it gets). The clips are loaded now, the songs when
 * the engine asks.
 */
void sounds_scape(Soundscape *sc, int kind, int index);
/*
 * A dungeon's soundscape: sounds_scape(SCAPE_DUNGEON) with the dungeon's own song when it is one of the nine that have one. outside is the number of the location the dungeon lies
 * under (Dungeon.exterior_id; FALL.EXE's location id >> 16, music_dungeon_song). Its noises are FALL.EXE's fifteen.
 */
void sounds_dungeon(Soundscape *sc, int index, int outside);
/* The song of a palace block inside a dungeon (run_00077B9E.c 136: before the dungeon's own): the name the game gives ambience_set_song while the player stands in one. */
const char *sounds_palace(void);
/*
 * The inside of a building: its song by what it is (building, the RMB
 * BuildingTypes) and whose (faction); no weather and no noises round it.
 * A temple's is its god's (FALL.EXE run_00077B9E.c 227..243): the faction
 * looked up among the eight temple orders, then among their gods, gives
 * the good, the bad or the neutral song; a knightly order's hall, and a
 * faction in neither list, play 17.
 */
void sounds_house(Soundscape *sc, int building, int faction, int index);
/*
 * The sound a flat of TEXTURE.file, record image makes from (x, y, z):
 * a flaming torch's fire, an animal's call. 1 and out filled, or 0.
 */
int sounds_flat(int file, int image, float x, float y, float z, Emitter *out);
/*
 * The title and the start menu. MIDI.BSA has no 5STRONG.HMI (DFU's title
 * file). 05.HMI is that number's stock song, and 05FM.HMI when the device
 * is FM. A place's own song replaces it once the world is open.
 */
const char *sounds_title(void);
/* The song of a visit in which the player trespasses: one of seven, by the pick drawn when the building was entered. */
const char *sounds_sneak(unsigned pick);
/*
 * A region event's song for a town (docs/game-events-ambience.md 3, 4; the user's design): the game sets it for the town round the player, the tables having no game to ask. It replaces
 * only a fair day's song in the streamed town (SCAPE_TOWN by day, WEATHER_SUNNY or WEATHER_CLOUDY), and in a witch burning's own fog the eerie song; overcast, rain, snow and every night
 * keep their songs. EVENT_SONG_NONE is the regular song. The plague's is the temple's dark song (GBAD, FBAD), a famine's and a war's the sneaking list (tense), the witches' the night
 * table's eerie piece (GEERIE, FEERIE). Never GCURSE: it is the death song.
 */
/* EVENT_SONG_HAUNTED (ours, docs/game-additions.md 79): the haunted nights' eerie piece, the one song set for a town's night, in any weather. */
enum { EVENT_SONG_NONE, EVENT_SONG_PLAGUE, EVENT_SONG_TENSE, EVENT_SONG_WITCHES, EVENT_SONG_HAUNTED };
void sounds_set_event_song(int song);
int sounds_event_song(void);
/* The town's fog is the event's own (witches burning, forced): it gives the event's song as a fair day does, whichever event's song that is. A natural fog keeps the overcast list. */
void sounds_set_event_fog(int own);

#endif
