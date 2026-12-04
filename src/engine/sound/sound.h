#ifndef ENG_SOUND_H
#define ENG_SOUND_H

#include "engine/assets/clip.h"

/*
 * Sound effects. Read docs/sound.md before editing.
 *
 * SOUND_VOICES voices, mixed in software (engine/sound/mixer.c) into the
 * one stream the card plays (engine/sound/audio.c). A voice plays one
 * clip, once or looping, either flat (a volume and a pan) or from a
 * point in the world, which the listener hears louder near and from its
 * side. Gains are worked out once a frame, in sound_update, which then
 * mixes what the card needs next. With every voice busy, a new sound
 * takes the voice that is quietest now, if it would be louder.
 *
 * Nothing here needs a card: without one (hostcheck, a machine with no
 * sound) every call works and nothing is heard.
 */

#define SOUND_VOICES 16

/* sound_play flags. */
#define SOUND_LOOP 1

/*
 * Open the card: rate frames a second (11025 is Daggerfall's own),
 * mode AUDIO_* (engine/sound/audio.h). 0 when nothing opened; the
 * calls below still work.
 */
int sound_startup(void *hwnd);
void sound_shutdown(void);
/* The card is open. */
int sound_ready(void);

/* Off stops every voice and mixes silence. Default on. */
void sound_set_on(int on);
int sound_on(void);
/* 0..100, every effect. Default 80. */
void sound_set_volume(int percent);
int sound_volume(void);
/* Output rate and way out; a change opens the card again. */
void sound_set_rate(int rate);
int sound_rate(void);
void sound_set_mode(int mode);
int sound_mode(void);

/* Where the listener stands and which way it faces (Camera.yaw). */
void sound_listen(float x, float y, float z, float yaw);

/* Gains for this frame, then mix what the card plays next. */
void sound_update(void);

/*
 * Flat: volume 0..1, pan -1 (left) .. 1 (right). A handle for the calls
 * below, never 0; 0 when nothing plays (no clip, sound off, every voice
 * louder).
 */
int sound_play(const SoundClip *clip, float volume, float pan, int flags);
/* From a point: full volume within inner, silent past reach, linear between. */
int sound_play_at(const SoundClip *clip, float x, float y, float z,
                  float inner, float reach, float volume, int flags);
/* A handle that ended or was taken is ignored. */
void sound_stop(int handle);
int sound_playing(int handle);
void sound_set_gain(int handle, float volume);
/* Start a playing voice from this frame of its clip: a loop's phase. */
void sound_seek(int handle, df_u32 frame);
void sound_stop_all(void);
/* Voices playing now. */
int sound_busy(void);

/*
 * Walls (docs/sound.md, Through walls). A positioned voice with a model
 * between it and the listener is heard at this percent of its gain. The
 * engine owns how; a game may set how much. 100 is no wall, and casts no
 * rays. It is a volume cut alone: a 233 mixing 16 voices filters none.
 */
#define SOUND_MUFFLE 35
/* The muffle's whole: a muffle of this is no wall (SOUND_MUFFLE / SOUND_MUFFLE_WHOLE of a voice's volume is heard through one). */
#define SOUND_MUFFLE_WHOLE 100
void sound_set_muffle(int percent);
int sound_muffle(void);

/* A positioned voice as it plays now, for the ray and for sndview. */
typedef struct SoundSpot {
    float x, y, z;
    float reach;
    /* What it is heard at, 0..1, distance and walls included. */
    float gain;
    /* How far behind a wall, 0 clear..1 behind. */
    float muffled;
    int looping;
    /* 1 once a ray has answered for it. */
    int checked;
} SoundSpot;
/* Voice i, 0..SOUND_VOICES-1: 1 and out when it plays from a point; 0 when free or flat. */
int sound_voice_at(int i, SoundSpot *out);
/* The ray's answer for voice i. Its first takes effect at once; later ones ease in (sound_ease). */
void sound_voice_walled(int i, int walled);
/* Move each voice on toward what the rays last said, by secs of real time. */
void sound_ease(float secs);

/*
 * A streamed source (docs/sound.md, A stream): a movie's sound, pushed
 * as it is read. Unsigned 8-bit mono at its own rate, 1..SOUND_STREAM_
 * RATE_MAX, resampled to the mix rate as a clip is (nearest sample),
 * flat in the middle at the effects volume, on one of the SOUND_VOICES,
 * which no other sound takes from it. One at a time.
 *
 * sound_stream_open: its handle, 0 when sound is off, no card is open
 * (nothing would drain it), the rate is bad, or a stream is open.
 * sound_stream_push copies into a ring of SOUND_STREAM_BYTES (flipped
 * to signed as it goes) and answers the bytes taken: fewer when the ring
 * is full, 0 for a handle not playing. sound_stream_queued: samples
 * pushed and not mixed yet, the clock to pace frames by (the card is
 * audio_lead_ms behind the mix); -1 for a handle not playing (closed, or
 * stopped by sound_stop_all, sound off or the card opened again). A ring
 * run dry mixes silence and the stream stays open: a push resumes it.
 * The voice is mixed by mix_voice as a clip is, so the C and MMX loops
 * agree on it bit for bit.
 */
#define SOUND_STREAM_BYTES 65536
#define SOUND_STREAM_RATE_MAX 65535
int sound_stream_open(int rate);
int sound_stream_push(int handle, const df_u8 *data, int bytes);
int sound_stream_queued(int handle);
void sound_stream_close(int handle);

/*
 * The mix itself: frames stereo frames added into dst. audio.c calls it;
 * hostcheck calls it to hear the voices without a card.
 */
void sound_mix(df_i16 *dst, int frames);
/*
 * The rate voices are stepped for; hostcheck sets it with no card, and
 * then mixes by hand (sound_mix), so a stream opens as for a card.
 */
void sound_set_mix_rate(int rate);

#endif
