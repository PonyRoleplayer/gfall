#ifndef DF_SNDFILE_H
#define DF_SNDFILE_H

#include "engine/assets/clip.h"

/*
 * DAGGER.SND: Daggerfall's sound effects, a numbered BSA of 459 records,
 * each unsigned 8-bit mono at 11025 Hz with no header. Read
 * docs/sound.md.
 *
 * A clip is named by its position in the file, as Daggerfall Unity's
 * SoundClips numbers it (the BSA's ids are not in order, and id 220 is
 * there twice, so by-id order would shift them). RDB action records
 * name a sound by its id instead: sndfile_by_id.
 *
 * Clips load on first ask and stay for the process (mem_keep), flipped
 * to signed once: a voice may play one after its place is gone.
 */

/* Positions used by the soundscape and the emitters. */
#define SND_CRICKETS 6
#define SND_DRIP_SHORT 63
#define SND_DRIP_LONG 64
#define SND_WIND_MOAN 65
#define SND_WIND_MOAN_DEEP 66
#define SND_DOOR_OPEN_FAR 67
#define SND_GRIND 68
#define SND_STRUMMING 69
#define SND_WIND_BLOW 70
#define SND_WIND_BLOW_A 71
#define SND_WIND_BLOW_B 72
#define SND_MONSTER_ROAR 73
/* The coins of a settled trade (trade_settle_offer), at volume 100, and the dialog click. */
/* Character creation: a race's voice is SND_RACE_VOICE + its number; confirming the class. */
#define SND_RACE_VOICE 209
#define SND_CLASS_CONFIRM 217
/* A door bashed (volume 100). */
#define SND_BASH 9
#define SND_COINS 204
#define SND_CLICK 203
#define SND_GOLD 74
/* What DFU's SoundClips names GoldPieces: a purchase or a sale (DaggerfallTradeWindow). */
#define SND_GOLD_PIECES 361
/* An arrow loosed and an arrow striking (SoundClips ArrowShoot, ArrowHit). */
#define SND_ARROW_SHOOT 3
#define SND_ARROW_HIT 4
/* A spell's missile striking, by element (SoundClips SpellImpactMagic..Cold): 86 + ... see SND_IMPACT. */
#define SND_IMPACT_MAGIC 86
#define SND_IMPACT_POISON 87
#define SND_IMPACT_SHOCK 88
#define SND_IMPACT_FIRE 89
#define SND_IMPACT_COLD 90
/* A spell cast, by sound id not position (DFU's EntityEffectManager: magic 349, poison 350, shock 351, fire 352, cold 353). */
#define SND_ID_CAST_MAGIC 349
#define SND_ID_CAST_POISON 350
#define SND_ID_CAST_SHOCK 351
#define SND_ID_CAST_FIRE 352
#define SND_ID_CAST_COLD 353
#define SND_BIRD_FAR 75
#define SND_DOOR_CLOSE_FAR 76
#define SND_HORSE 99
/* Riding (DFU's TransportManager): a horse's hooves slow and at a pace, a cart's rattle. */
#define SND_HORSE_CLOP 97
#define SND_HORSE_CLOP_PACE 298
#define SND_HORSE_AND_CART 104
#define SND_DOG 100
#define SND_CAT 101
#define SND_PIG 102
#define SND_COW 103
#define SND_LIGHTNING_SHORT 348
#define SND_LIGHTNING_THUNDER 349
#define SND_THUNDER_ROLL 350
#define SND_RAIN 389
#define SND_BURNING 420
#define SND_BIRD_1 437
#define SND_BIRD_2 438

/* Positions combat plays (DFU's SoundClips: swings, hits, parries, a body falling). */
#define SND_BODY_FALL 15
#define SND_SWING_LOW 105
#define SND_SWING_HIGH 106
#define SND_HIT_FIRST 108
#define SND_HITS 5
#define SND_SWING_MEDIUM 347
#define SND_PARRY_FIRST 428
#define SND_PARRIES 9

/*
 * A sound id with this bit set is a DFU directory position (SND_*, below), not a DAGGER.SND record id as FALL.EXE passes: for GFALL's own sounds that FALL.EXE has no id for (the draw
 * of a bow). The app's sound call resolves both.
 */
#define SND_BY_POSITION 0x10000
/* The bow's tension: the 2 s creak of wood under strain, position 452 (a note in DFU's SoundClips says it sounds like a boat creaking; DFU never plays it). Position 416, DFU's EquipBow, was tried first and sounds like readying the bow, not drawing it. FALL.EXE has no sound for a drawn bow (docs/game-later.md, Arrows): this is GFALL's own, played as the draw begins. */
#define SND_BOW_DRAW (SND_BY_POSITION | 452)
/* The arrow's whoosh as it leaves, GFALL's own (FALL.EXE has no sound for a flying arrow): DFU's SwingMediumPitch, position 347, 0.23 s, at the arrow's start. */
#define SND_ARROW_WHOOSH (SND_BY_POSITION | 347)

/* Records in the file, 0 when it does not open. */
int sndfile_count(void);
/* The clip at a position, 0 when there is none (or it is empty). */
const SoundClip *sndfile_clip(int index);
/* The position of a record id, -1 when none. */
int sndfile_by_id(df_u32 id);
/* Bytes of clips loaded so far. */
df_u32 sndfile_bytes(void);

#endif
