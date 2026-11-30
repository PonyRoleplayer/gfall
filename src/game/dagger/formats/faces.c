#include "game/dagger/formats/faces.h"
#include "engine/assets/vfs.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

/* See faces.h. */

#define FLATS_NAME "FLATS.CFG"
/* The FACE_FILE_* by name: FALL.EXE's strings at 0x170DC9, 0x170411 and 0x170404. */
static const char *const g_face_file[FACE_FILES] = { "TFAC00I0.RCI", "FACES.CIF", "CHLD00I0.RCI" };
/* A flat's lines, and how many flats there can be: the file holds about 600. */
#define BLOCK_LINES 6
#define FLATS_MOST 1024

typedef struct FlatFace {
    df_u16 id;
    df_u16 face;
    /* FLATS.CFG's gender: 2 a woman (DFU's FlatsFile), else a man. */
    df_u8 female;
    /* The block's second line, what the flat is ("beautiful maiden"): a quest's =person_ (qkey.c 184). */
    char caption[FACE_CAPTION_MAX];
} FlatFace;
/* The block's second line: the caption; its third: the gender. */
#define CAPTION_LINE 1
#define GENDER_LINE 2

static FlatFace *g_flats;
static int g_nflats;
static int g_tried;

/* DFU's GetFlatID: an archive and a record as one number. */
static int flat_id(int archive, int record)
{
    return (archive << 7) + record;
}

/* The number at the start of a line, past blanks; a line's first character may be a mark (FLATS' genders' ?). */
static int line_int(const char *s, const char *end, const char **after)
{
    int v;
    int sign;

    while (s < end && (*s == ' ' || *s == '\t' || *s == '?')) {
        s++;
    }
    sign = 1;
    if (s < end && *s == '-') {
        sign = -1;
        s++;
    }
    v = 0;
    while (s < end && *s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    if (after) {
        *after = s;
    }
    return v * sign;
}

/* Reads the flats' table, the first time. */
static void read_flats(void)
{
    const char *s;
    const char *end;
    df_u8 *bytes;
    df_u32 size;
    int line;
    int id;
    int female;
    char caption[FACE_CAPTION_MAX];

    if (g_tried) {
        return;
    }
    g_tried = 1;
    bytes = vfs_read(FLATS_NAME, &size);
    g_flats = bytes ? (FlatFace *)mem_keep((df_u32)FLATS_MOST * (df_u32)sizeof(FlatFace)) : 0;
    if (!g_flats) {
        log_text(LOG_WARN, "faces: " FLATS_NAME " did not read");
        return;
    }
    s = (const char *)bytes;
    end = s + size;
    line = 0;
    id = 0;
    female = 0;
    while (s < end && g_nflats < FLATS_MOST) {
        const char *start;
        const char *stop;

        start = s;
        while (s < end && *s != '\n') {
            s++;
        }
        stop = s;
        s++;
        while (stop > start && stop[-1] == '\r') {
            stop--;
        }
        /* A blank line ends a block, however far it got. */
        if (stop == start) {
            line = 0;
            continue;
        }
        if (line == 0) {
            const char *after;
            int archive;

            archive = line_int(start, stop, &after);
            id = flat_id(archive, line_int(after, stop, 0));
            female = 0;
            caption[0] = 0;
        } else if (line == CAPTION_LINE) {
            int n;

            for (n = 0; start + n < stop && n < FACE_CAPTION_MAX - 1; n++) { caption[n] = start[n]; }
            caption[n] = 0;
        } else if (line == GENDER_LINE) {
            female = line_int(start, stop, 0) == 2;
        } else if (line == BLOCK_LINES - 1) {
            int i;
            int have;

            have = 0;
            for (i = 0; i < g_nflats; i++) {
                have |= g_flats[i].id == (df_u16)id;
            }
            if (!have) {
                g_flats[g_nflats].id = (df_u16)id;
                g_flats[g_nflats].face = (df_u16)line_int(start, stop, 0);
                g_flats[g_nflats].female = (df_u8)female;
                df_copy(g_flats[g_nflats].caption, caption, (int)sizeof(g_flats[g_nflats].caption));
                g_nflats++;
            }
        }
        line++;
    }
}

int faces_of_flat(int archive, int record)
{
    int id;
    int i;

    read_flats();
    id = flat_id(archive, record);
    for (i = 0; i < g_nflats; i++) {
        if (g_flats[i].id == (df_u16)id) {
            return g_flats[i].face;
        }
    }
    return 0;
}

int faces_female(int archive, int record)
{
    int id;
    int i;

    read_flats();
    id = flat_id(archive, record);
    for (i = 0; i < g_nflats; i++) {
        if (g_flats[i].id == (df_u16)id) {
            return g_flats[i].female;
        }
    }
    return -1;
}

int faces_read(int which, int record, df_u8 *out)
{
    VfsFile *file;
    int ok;

    if (which < 0 || which >= FACE_FILES) {
        return 0;
    }
    file = vfs_open(g_face_file[which]);
    if (!file) {
        return 0;
    }
    ok = record >= 0 && (df_u32)(record + 1) * (FACE_W * FACE_H) <= vfs_size(file)
         && vfs_read_at(file, (df_u32)record * (FACE_W * FACE_H), out, FACE_W * FACE_H);
    vfs_close(file);
    return ok;
}

int faces_caption(int archive, int record, char *out, int cap)
{
    int id;
    int i;

    read_flats();
    out[0] = 0;
    id = flat_id(archive, record);
    for (i = 0; i < g_nflats; i++) {
        if (g_flats[i].id == (df_u16)id) {
            int n;

            for (n = 0; g_flats[i].caption[n] && n < cap - 1; n++) { out[n] = g_flats[i].caption[n]; }
            out[n] = 0;
            return n > 0;
        }
    }
    return 0;
}
