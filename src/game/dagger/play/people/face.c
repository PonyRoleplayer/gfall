#include "game/dagger/tables/lists.h"
#include "game/dagger/play/people/face.h"
#include "game/dagger/play/watcom.h"
#include "game/dagger/formats/faces.h"
#include "game/dagger/tables/traveldefs.h"

/* See face.h. */

/* D_0017B667: a climate category's group of townspeople (0 the Nords', 1 the Bretons', 2 the Redguards'), from FALL.EXE. */
static df_u8 g_group_of_category[] = { 2, 0, 2, 1, 1, 1 };
/* D_0017B66D: the townspeople's archives, [group][sex][outfit] (docs: daggerfall-decomp's class-folk.md, the same as places/people.c's). */
static short g_town_archive[FACE_TOWN_ARCHIVES] = {
    387, 388, 389, 390, 392, 393, 451, 452,
    385, 386, 391, 394, 453, 454, 455, 456,
    381, 382, 383, 384, 395, 396, 397, 398
};
/* D_0017B69D: the first face in TFAC00I0.RCI of each archive above, from FALL.EXE. */
static short g_town_face[FACE_TOWN_ARCHIVES] = {
    240, 264, 168, 192, 72, 0, 48, 0,
    192, 216, 288, 192, 72, 72, 24, 72,
    336, 312, 336, 336, 144, 144, 120, 96
};

void face_of_person(int named_face, int archive, int record, df_u32 id, int female, int climate, FaceChoice *out)
{
    df_u32 seed;
    int i, flat, category, slot;

    /* talk_load_face rolls the child from the game's own stream; ours from the person's, so the face stays the same each talk. */
    seed = id | (id >> 16);
    if (named_face >= FACE_NAMED_CHILD) {
        out->file = FACE_FILE_CHILD;
        out->record = (named_face == FACE_NAMED_CHILD ? 0 : FACE_CHILD_SPAN) + (int)(watcom_next(&seed) % FACE_CHILD_SPAN);
        return;
    }
    if (named_face >= 0) {
        out->file = FACE_FILE_NAMED;
        out->record = named_face;
        return;
    }
    out->file = FACE_FILE_TOWN;
    for (i = 0; i < FACE_TOWN_ARCHIVES; i++) {
        if (g_town_archive[i] == archive) {
            out->record = g_town_face[i] + (int)(watcom_next(&seed) % FACE_TOWN_SPREAD);
            return;
        }
    }
    flat = faces_of_flat(archive, record);
    if (flat != 0) {
        out->record = flat;
        return;
    }
    category = climate_category(climate);
    slot = g_group_of_category[category < (int)sizeof(g_group_of_category) ? category : 0] * FACE_TOWN_SEXES * FACE_TOWN_OUTFITS
         + (int)(watcom_next(&seed) & (FACE_TOWN_OUTFITS - 1)) + (female ? FACE_TOWN_OUTFITS : 0);
    out->record = g_town_face[slot] + (int)(watcom_next(&seed) % FACE_COMMON_SPREAD);
}

/* This file's own tables of numbers as lists (tables/lists.h; docs/extending.md, 2): cooked into MAIN.DAT's LIST table and written back from the merged rows. */
static const ListDef g_lists_here[] = {
    { "face_group_of_category", g_group_of_category, 1, 0, (df_u32)sizeof(g_group_of_category) },
    { "face_town_archive", g_town_archive, 2, 1, (df_u32)sizeof(g_town_archive) },
    { "face_town_face", g_town_face, 2, 1, (df_u32)sizeof(g_town_face) }
};
void lists_of_face(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }
