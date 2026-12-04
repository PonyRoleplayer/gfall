#ifndef GFALL_CONFIG_H
#define GFALL_CONFIG_H

/* GFALL's text preferences, independent of saves. Read docs/game.md.
 * Keys are Windows virtual keys; no DOS keyboard codes enter this schema. */
#include "game/dagger/play/input/steer.h"

#define CONFIG_FILE "gfall\\settings.cfg"
/* The settings file's text at most, the buffer it is formatted into and read from (every key's line, the switches' comments); a line is at most 127 characters (config_parse). */
#define CONFIG_TEXT_MOST 4096
/* Config.flags: bit 0 full screen, bit 1 head bob (the original's two view switches, which a save keeps), and bit 2, ours: the logo at start and the new game's three movies are not played (`skip_opening=on`; a key still skips each one when played). */
#define CONFIG_FLAG_SKIP_OPENING 4
/* Bit 3, ours: the hands are NOT tinted by the light around the player (`hand_light=off`; on by default, so the flag is the exception and a config without it lights the hands). */
#define CONFIG_FLAG_NO_HAND_LIGHT 8
/* Bit 4, ours: no crosshair at the middle of the view while a bow is ready (`crosshair=off`; on by default, so the flag is the exception). */
#define CONFIG_FLAG_NO_CROSSHAIR 16
/* Bit 5, ours: the region events are off (`region_events=off`; docs/game-events.md 4: on by default, so a settings file without it keeps them on; off is FALL.EXE's politics exactly). */
#define CONFIG_FLAG_NO_REGION_EVENTS 32
/*
 * Bit 6, ours: the additions that change a rule are off (`additions=off`; docs/game-additions.md, ground rule 1: on by default). Off, a
 * bandage cannot be used, a corpse has no part of its own, a graveyard's dead do not walk by night and an eclipse does not keep the sun off a
 * vampire, as in FALL.EXE. The additions that change only a look or a sound (the moonlight, the bells, the mist) stay.
 */
#define CONFIG_FLAG_NO_ADDITIONS 64
#define CONFIG_FLAGS_MOST 127
enum { BOW_STYLE_AUTO, BOW_STYLE_CLASSIC, BOW_STYLE_DRAW, BOW_STYLES };
typedef struct Config {
    int flags, mouse_mode, bow_style;
    int sound_volume, music_volume, detail;
    int sensitivity_x, sensitivity_y, turn_rate, reverse_y;
    int width, height, fov;
    /* How many street talks a town runs at once (docs/game-street-talk.md 11): 0 off .. TALKS_MOST_CAP, TALKS_DEFAULT by default; a file's number past the cap is held to it. */
    int street_talks;
    int key[ACTS];
} Config;

void config_defaults(Config *config);
/* 1 while the additions that change a rule are on (CONFIG_FLAG_NO_ADDITIONS clear). */
int additions_on(void);
const Config *game_config(void);
int config_bow_draw(void);
/* Validated whole replacement. apply synchronizes engine audio and view flags. */
int config_set(const Config *config);
void config_apply(void);
int config_read(void);
int config_write(void);
int config_parse(Config *out, const char *text);
int config_format(const Config *config, char *text, int capacity);
const char *config_error(void);
const char *action_name(int action);
const char *action_token(int action);
int key_allowed(int key);
int config_key_taken(const Config *config, int action, int key);

#endif
