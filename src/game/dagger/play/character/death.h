#ifndef GFALL_DEATH_H
#define GFALL_DEATH_H
#include "game/dagger/tables/settings.h"

/*
 * The player's death, as it plays (ours, the user's design of 2026-11-30). FALL.EXE gives a dead player one second
 * (player_death_timer, 1000 ms, func_00010585.c 153..161) in which the view sinks from the eye to DEATH_EYE_FLOOR over the
 * feet while the world runs (main.c's camera), then fades the palette to black (play_death_video, damage.c 248), plays
 * the funeral (ANIM0012), and goes back to the title. Ours keeps the sink, the fade and the movie, and makes more of it:
 *
 *   1. DEATH_STAGGER: the player reels, forced: no walk, no look, no weapon; the view rolls left and right, the sway
 *      growing from DEATH_REEL_LEAST to DEATH_REEL_MOST radians at DEATH_REEL_HZ, and the eye starts to sink
 *      (DEATH_REEL_SINK of the way), for DEATH_STAGGER_SECONDS.
 *   2. DEATH_FALL: the fall, forced: the eye drops to DEATH_EYE_FLOOR over the feet, faster and faster as a body falls,
 *      and the view rolls over a quarter turn onto the side the last sway leaned to, in DEATH_FALL_SECONDS. As the
 *      roll reaches the quarter turn the body hits the ground (FALL.EXE's sound of a body falling, DEATH_BODY_FALL).
 *   3. DEATH_DOWN: lying there. The player may look about with the mouse, nothing else; the world goes on round them
 *      (the creatures, which no longer have a target in the dead, the street, the clock). After DEATH_DOWN_GRACE a key
 *      or a button goes on.
 *   4. DEATH_FADE: the whole frame fades to black in DEATH_FADE_SECONDS (death_fade, 0..1; 0 again from the funeral on,
 *      so the movie and the choice are seen: the program gives it to gfx_set_fade every frame).
 *   5. DEATH_FUNERAL: the funeral movie (MOVIE_DEATH), once.
 *   6. DEATH_CHOICE: the choice screen (load, a new game, quit): play_dead() is 1 from here only.
 *
 * From the first frame of the death the music is cut and the death song plays (death_song), through the choice: ours, as
 * FALL.EXE has no death song. DEATH_SONG is GCURSE (FM FCURSE), one of the night's songs, the user's choice (2026-11-30:
 * "it sounds pretty final"): tubular bells, harp, slow strings, trombone, horn, oboe and flute, under two minutes.
 */
enum { DEATH_NONE, DEATH_STAGGER, DEATH_FALL, DEATH_DOWN, DEATH_FADE, DEATH_FUNERAL, DEATH_CHOICE };

#define DEATH_STAGGER_SECONDS GSF(DEATH_STAGGER_SECONDS)
#define DEATH_FALL_SECONDS GSF(DEATH_FALL_SECONDS)
#define DEATH_DOWN_GRACE GSF(DEATH_DOWN_GRACE)
#define DEATH_FADE_SECONDS GSF(DEATH_FADE_SECONDS)
#define DEATH_REEL_HZ GSF(DEATH_REEL_HZ)
#define DEATH_REEL_LEAST 0.02f
#define DEATH_REEL_MOST 0.09f
#define DEATH_REEL_SINK GSF(DEATH_REEL_SINK)
/* FALL.EXE's sink: the camera ends 20 units over the feet (main.c: player_object->y - 20). */
#define DEATH_EYE_FLOOR GSF(DEATH_EYE_FLOOR)
/* A quarter turn: the view lying on its side. */
#define DEATH_ROLL_DOWN 1.5707963f
/* DAGGER.SND's body falling (BodyFall), the sound FALL.EXE plays as a creature dies. */
#define DEATH_BODY_FALL 17
#define DEATH_SONG "GCURSE.HMI"
#define DEATH_SONG_FM "FCURSE.HMI"

/* The phase now (DEATH_*). */
int death_phase(void);
/* 1 while the death plays and the world is still shown (DEATH_STAGGER .. DEATH_FADE). */
int death_dying(void);
/* A death begins: the player's health is 0. Nothing when one already plays. */
void death_begin(void);
/* One frame of it: dt seconds, and whether a key or a button was pressed this frame (DEATH_DOWN goes on with one). Called in DEATH_FUNERAL, as the movie begins, it moves on to the choice. */
void death_step(float dt, int pressed);
/* Ends any death: a load or a new game (the player alive again), or a session's start. */
void death_reset(void);
/* What it does to the view: the roll in radians, how far the eye has sunk (world units), the fade 0..1, and whether the player may look about. */
float death_roll(void);
float death_eye_drop(float eye);
float death_fade(void);
int death_may_look(void);
/* The song to play instead of the place's, 0 for none (the music as it was). */
const char *death_song(int fm);

#endif
