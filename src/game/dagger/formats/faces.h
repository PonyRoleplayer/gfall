#ifndef DF_FACES_H
#define DF_FACES_H

#include "engine/core/df.h"

/*
 * The faces people talk with: TFAC00I0.RCI, 64 x 64 pictures one after another
 * under ART_PAL.COL with no header, and FLATS.CFG, which says which of them
 * goes with a flat. Read docs/game.md (People) before editing.
 *
 * FLATS.CFG is blocks of lines with a blank line between: "archive record",
 * a caption, a gender, two numbers the game has no use for, then the face.
 * The first of a flat wins, as in DFU's FlatsFile. Which face a person talks
 * with is the game's rule (play/people/face.c): FLATS.CFG is one step of it.
 *
 * Plain C: hostcheck runs it.
 */

#define FACE_W 64
#define FACE_H 64
/* The record of TFAC00I0.RCI classic's own art left as a note to its artist ("OOPS! Tell Mark NOW!"): no person's face. Daggerfall Unity draws it for a flat FLATS.CFG does not name. */
#define FACE_ARTIST_NOTE 410

/* The files of faces, each 64 x 64 pictures one after another with no header (npc_load_face, talk_load_face: read at record << 12). */
enum {
    FACE_FILE_TOWN,     /* TFAC00I0.RCI: townspeople, and the faces FLATS.CFG names */
    FACE_FILE_NAMED,    /* FACES.CIF: a named person's own (FACTION.TXT's face) */
    FACE_FILE_CHILD,    /* CHLD00I0.RCI: a named child's (FACTION.TXT's face 1000 and over) */
    FACE_FILES
};

/* The face FLATS.CFG gives a flat, in FACE_FILE_TOWN; 0 for none, as FALL.EXE takes it (flats_cfg_find, a face of 0 or no flat). */
int faces_of_flat(int archive, int record);
/* What FLATS.CFG says the flat is (its caption line, "beautiful maiden"), into out; 0 when it does not name the flat. */
#define FACE_CAPTION_MAX 24
int faces_caption(int archive, int record, char *out, int cap);
/* 1 when FLATS.CFG says the flat is a woman (its gender 2), 0 a man, -1 when it does not name the flat. */
int faces_female(int archive, int record);
/* A face's pixels into out, FACE_W x FACE_H, from one of the FACE_FILE_*. 0 when it does not read. */
int faces_read(int file, int record, df_u8 *out);

#endif
