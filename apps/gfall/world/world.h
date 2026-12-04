#ifndef GFALL_APP_WORLD_H
#define GFALL_APP_WORLD_H

void gfall_world_install(void);
int gfall_creature_rate(int archive);
void gfall_release_soul(int kind);
int gfall_summon_ally(int kind);
int gfall_transform(int victim, int kind);
void gfall_transport(void);
void gfall_mount_sound(int active);
/* How many archives of a crime wave's thieves are held now (docs/game-events.md 8.3; the tests). */
int gfall_thieves_held(void);
/* A region's events outdoors in the player's town, each world frame: the fair day's song given way (docs/game-events-ambience.md). */
void gfall_event_mood_step(void);
/* A save's weather (state_set_weather_saved): the kind the odds had rolled while the event mood holds its fog, else kind. */
int gfall_event_mood_weather(int kind);
/* A load: the fog this game held is let go and forgotten before the loaded game's weather is set, so the next frame forces it again only where the loaded game has a reason. */
void gfall_event_mood_forget(void);

#endif
