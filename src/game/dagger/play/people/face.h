#ifndef GFALL_FACE_H
#define GFALL_FACE_H

#include "engine/core/df.h"

/*
 * Which face a person talks with: a file of faces (FACE_FILE_* of formats/faces.h) and a record in it.
 *
 * FALL.EXE, in this order:
 * 1. A person whose faction is a named one (type 4, a king, a guild's master) shows its own face, FACTION.TXT's (talk_load_face, talk.c 394):
 *    under FACE_NAMED_CHILD a record of FACES.CIF; at and over it a child, CHLD00I0.RCI's first six (FACE_NAMED_CHILD exactly) or next six, by a roll.
 * 2. Else (npc_load_face, func_000411BF.c), seeded by the person's id: a flat of a townsperson's archive, the 24 that walk the streets
 *    (pedestrian_pick_sprite's table), is one of FACE_TOWN_SPREAD faces from that archive's first in TFAC00I0.RCI.
 * 3. Else the face FLATS.CFG gives the flat, when it gives one.
 * 4. Else a townsperson's face of the region's people (its climate's group, the person's sex, an outfit by a roll), one of FACE_COMMON_SPREAD.
 *
 * Before 2026-11-29 only step 3 was built, and a flat FLATS.CFG does not name (a palace's courtier in Wayrest) showed record 410, the note classic's
 * artist was left ("OOPS! Tell Mark NOW!"), as Daggerfall Unity does.
 */

/* The townspeople's groups (D_0017B667 by climate category: the Nords', the Bretons', the Redguards'), the sexes, the outfits of each: the 24 archives of D_0017B66D. */
#define FACE_TOWN_GROUPS 3
#define FACE_TOWN_SEXES 2
#define FACE_TOWN_OUTFITS 4
#define FACE_TOWN_ARCHIVES (FACE_TOWN_GROUPS * FACE_TOWN_SEXES * FACE_TOWN_OUTFITS)
/* How many faces follow an archive's first: one of 24 for a townsperson's flat (rand() % 24), one of 10 for anyone else (rand() % 10). */
#define FACE_TOWN_SPREAD 24
#define FACE_COMMON_SPREAD 10
/* FACTION.TXT's face at and over this is a child's (talk_load_face): FACE_NAMED_CHILD itself the first FACE_CHILD_SPAN of CHLD00I0.RCI, any other the next. */
#define FACE_NAMED_CHILD 1000
#define FACE_CHILD_SPAN 6

typedef struct FaceChoice {
    int file;
    int record;
} FaceChoice;

/*
 * The face of a person: named_face the face of their faction when it is a named one (type 4), else -1; their flat's archive and record; their id
 * (the person record's, which seeds the rolls: srand(id | id >> 16)); whether a woman; the climate they stand in (223..232).
 */
void face_of_person(int named_face, int archive, int record, df_u32 id, int female, int climate, FaceChoice *out);

#endif
