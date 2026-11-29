#include "game/dagger/play/quests/quest.h"
#include "engine/platform/fs.h"
#include "engine/core/mem.h"

/* See quest.h, The notes page. */

static char g_notes[NOTES_LOAD_BYTES+2];
static int g_notes_bytes;

/* The notes file read into a heap of its own, which the caller deletes once it has copied what it needs: fs_read_beside allocates in the heap in use, and read into the kept heap the
 * file was left behind at every opening of the logbook and every copy (as many bytes as the file held, each time). 0 with no heap when there is no file. */
static df_u8 *notes_read(df_u32 *size, MemHeap **heap)
{
    MemHeap *was;
    df_u8 *bytes;

    *size = 0;
    *heap = mem_heap_new();
    if (!*heap) { return 0; }
    was = mem_heap_use(*heap);
    bytes = fs_read_beside(NOTES_FILE, size);
    mem_heap_use(was);
    if (!bytes) { mem_heap_delete(*heap); *heap = 0; }
    return bytes;
}

int notes_load(void)
{
    MemHeap *heap;
    df_u8 *bytes;
    df_u32 size;
    int i, n;

    g_notes_bytes = 0; g_notes[0] = 0;
    bytes = notes_read(&size, &heap);
    if (!bytes) { return 0; }
    g_notes_bytes = size > NOTES_LOAD_BYTES ? NOTES_LOAD_BYTES : (int)size;
    for (i = 0; i < g_notes_bytes; i++) { g_notes[i] = (char)bytes[i]; }
    mem_heap_delete(heap);
    g_notes[g_notes_bytes] = 0; g_notes[g_notes_bytes+1] = 0;
    /* A last string with no end is ended. */
    n = 0;
    for (i = 0; i < g_notes_bytes; i++) { n += g_notes[i] == 0; }
    if (g_notes_bytes && g_notes[g_notes_bytes-1]) { n++; }
    return n;
}

const char *notes_entry(int index)
{
    int at, i;

    at = 0;
    for (i = 0; i < index && at < g_notes_bytes; i++) {
        while (at < g_notes_bytes && g_notes[at]) { at++; }
        at++;
    }
    return at < g_notes_bytes ? g_notes+at : "";
}

/* The bytes a copy of text adds: lines wrapped at the first space past the width, each ended, then the one-space entry. 0 when it would not fit. */
static int wrapped(const char *text, int (*width)(const char *text), char *out, int cap)
{
    char one[2];
    int n, used, i;

    n = used = 0;
    one[1] = 0;
    for (i = 0; text[i]; i++) {
        if (n+4 >= cap) { return 0; }
        one[0] = text[i];
        used += width ? width(one) : 6;
        if (text[i] == ' ' && used > NOTES_LINE_PIXELS) { out[n++] = 0; used = 0; }
        else { out[n++] = text[i]; }
    }
    out[n++] = 0; out[n++] = ' '; out[n++] = 0;
    return n;
}

int notes_copy(const char *text, int (*width)(const char *text))
{
    static char add[4096];
    MemHeap *heap;
    df_u8 *old;
    df_u32 old_size;
    static char kept[NOTES_TRIM_BYTES+4096+8];
    int add_bytes, keep, from, i;

    if (!text || !*text) { return 0; }
    add_bytes = wrapped(text, width, add, (int)sizeof(add));
    if (!add_bytes) { return 0; }
    keep = 0;
    old = notes_read(&old_size, &heap);
    if (old) {
        from = 0;
        if ((int)old_size > (int)sizeof(kept)-add_bytes) { old_size = (df_u32)((int)sizeof(kept)-add_bytes); }
        /* A file over NOTES_TRIM_BYTES before this append loses whole lines from the front until it is under. */
        if (old_size > NOTES_TRIM_BYTES) {
            from = (int)(old_size-NOTES_TRIM_BYTES);
            while (from < (int)old_size && old[from-1]) { from++; }
        }
        for (i = from; i < (int)old_size; i++) { kept[keep++] = (char)old[i]; }
        mem_heap_delete(heap);
    }
    for (i = 0; i < add_bytes; i++) { kept[keep++] = add[i]; }
    if (!fs_make_dirs("gfall")) { return 0; }
    if (!fs_create(NOTES_FILE) || !fs_append(kept, (df_u32)keep)) { fs_abort(); return 0; }
    return fs_finish();
}
