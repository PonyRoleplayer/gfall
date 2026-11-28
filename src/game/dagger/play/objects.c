#include "game/dagger/play/state.h"
#include "engine/core/mem.h"

void object_store_clear(ObjectStore *store)
{
    if (store->heap) { mem_heap_delete(store->heap); }
    mem_zero(store, sizeof(*store));
}

int object_store_grow(ObjectStore *store, int span)
{
    MemHeap *before;
    int needed, capacity;

    if (span <= store->span) { return 1; }
    needed = (span-1) / OBJECT_PAGE_ROWS + 1;
    if (needed <= store->pages) { store->span = span; store->index_built = 0; store->first_free = 0; return 1; }
    if (!store->heap) { store->heap = mem_heap_new(); }
    if (!store->heap) { return 0; }
    before = mem_heap_use(store->heap);
    if (needed > store->directory) {
        ObjectInfo **page;

        capacity = store->directory ? store->directory * 2 : 1;
        if (capacity < needed) { capacity = needed; }
        page = (ObjectInfo **)mem_alloc((df_u32)capacity * sizeof(*page));
        if (!page) { mem_heap_use(before); return 0; }
        if (store->page) {
            mem_copy(page, store->page, (df_u32)store->pages * sizeof(*page));
            mem_heap_free(store->heap, store->page);
        }
        store->page = page;
        store->directory = capacity;
    }
    while (store->pages < needed) {
        ObjectInfo *page = (ObjectInfo *)mem_alloc(OBJECT_PAGE_ROWS * sizeof(*page));

        if (!page) { mem_heap_use(before); return 0; }
        mem_zero(page, OBJECT_PAGE_ROWS * sizeof(*page));
        store->page[store->pages++] = page;
    }
    mem_heap_use(before);
    store->span = span;
    /* Rows asked for this way are written by the caller, not through object_store_add: the index is made again at the next find. */
    store->index_built = 0;
    store->first_free = 0;
    return 1;
}

void object_store_trim(ObjectStore *store)
{
    while (store->span > 0 && !object_store_row(store, store->span-1)->id) { store->span--; }
}

/*
 * The id index (state.h): an open-addressed table of slot + 1 (0: empty), a power of two long and never more than half full, so a probe ends at an empty entry. The home of an id is the top bits
 * of the id times OBJECT_INDEX_HASH (Knuth's multiplicative hash, 2^32 over the golden ratio), which spreads the game's ids (a counter in the low word) evenly.
 */
#define OBJECT_INDEX_MIN_BITS 6
#define OBJECT_INDEX_HASH 2654435761u
#define OBJECT_INDEX_WORD_BITS 32

static df_u32 index_home(const ObjectStore *store, df_u32 id)
{
    return (id * OBJECT_INDEX_HASH) >> (OBJECT_INDEX_WORD_BITS - store->index_bits);
}

/* The table entry of id, or of the empty entry where it would go. */
static df_u32 index_probe(const ObjectStore *store, df_u32 id)
{
    df_u32 mask = ((df_u32)1 << store->index_bits) - 1u, at = index_home(store, id);

    while (store->index[at] && object_store_row(store, store->index[at]-1)->id != id) { at = (at+1u) & mask; }
    return at;
}

/* The table made again from the rows: at least twice the rows in use, with room to add as many again before the next. 0 when memory is out (the finds then walk the rows). */
static int index_build(ObjectStore *store)
{
    MemHeap *before;
    int i, used, bits;

    for (i = used = 0; i < store->span; i++) { if (object_store_row(store, i)->id) { used++; } }
    for (bits = OBJECT_INDEX_MIN_BITS; ((df_u32)1 << bits) < (df_u32)(used+1) * 4u; bits++) { }
    if (!store->index || bits != store->index_bits) {
        int *table;

        if (!store->heap) { store->heap = mem_heap_new(); }
        if (!store->heap) { return 0; }
        before = mem_heap_use(store->heap);
        table = (int *)mem_alloc(((df_u32)1 << bits) * sizeof(*table));
        mem_heap_use(before);
        if (!table) { return 0; }
        if (store->index) { mem_heap_free(store->heap, store->index); }
        store->index = table; store->index_bits = bits;
    }
    mem_zero(store->index, ((df_u32)1 << store->index_bits) * sizeof(*store->index));
    for (i = 0; i < store->span; i++) {
        df_u32 id = object_store_row(store, i)->id;

        if (id) { store->index[index_probe(store, id)] = i+1; }
    }
    store->index_count = used;
    store->index_built = 1;
    return 1;
}

const ObjectInfo *object_store_find(const ObjectStore *store, df_u32 id)
{
    int entry, i;

    if (!id) { return 0; }
    /* The index is a cache of the rows: making it changes nothing a caller can see, so a store handed over as const may have it made. */
    if (store->index_built || index_build((ObjectStore *)store)) {
        entry = store->index[index_probe(store, id)];
        return entry ? object_store_row(store, entry-1) : 0;
    }
    for (i = 0; i < store->span; i++) {
        const ObjectInfo *object = object_store_row(store, i);

        if (object->id == id) { return object; }
    }
    return 0;
}

int object_store_slot(const ObjectStore *store, df_u32 id)
{
    const ObjectInfo *row = object_store_find(store, id);
    int i;

    if (!row) { return -1; }
    if (store->index_built) { return store->index[index_probe(store, id)]-1; }
    for (i = 0; i < store->span && object_store_row(store, i) != row; i++) { }
    return i;
}

ObjectInfo *object_store_add(ObjectStore *store, df_u32 id)
{
    ObjectInfo *row;
    int i, built;

    if (!id) { return 0; }
    /* A trim may have taken the span below the mark. */
    if (store->first_free > store->span) { store->first_free = store->span; }
    for (i = store->first_free; i < store->span && object_store_row(store, i)->id; i++) { }
    built = store->index_built;
    if (i == store->span) {
        if (!object_store_grow(store, i+1)) { return 0; }
        /* The rows grown are empty and this one is entered below: what was indexed still is. */
        store->index_built = built;
    }
    store->first_free = i+1;
    row = object_store_row(store, i);
    mem_zero(row, sizeof(*row));
    row->id = id;
    if (store->index_built) {
        /* Past half full the probes grow long: a bigger table, made from the rows (this one among them). */
        if ((df_u32)(store->index_count+1) * 2u > ((df_u32)1 << store->index_bits)) { store->index_built = 0; }
        else { store->index[index_probe(store, id)] = i+1; store->index_count++; }
    }
    return row;
}

int object_store_remove(ObjectStore *store, df_u32 id)
{
    int slot = object_store_slot(store, id);

    if (slot < 0) { return 0; }
    if (store->index_built) {
        df_u32 mask = ((df_u32)1 << store->index_bits) - 1u, hole = index_probe(store, id), at = hole;

        /* The entries after the hole are moved back into it while their homes allow, so no probe is cut short by the gap (linear probing's backward shift). */
        for (;;) {
            df_u32 home;

            at = (at+1u) & mask;
            if (!store->index[at]) { break; }
            home = index_home(store, object_store_row(store, store->index[at]-1)->id);
            if (((at-home) & mask) >= ((at-hole) & mask)) { store->index[hole] = store->index[at]; hole = at; }
        }
        store->index[hole] = 0;
        store->index_count--;
    }
    mem_zero(object_store_row(store, slot), sizeof(ObjectInfo));
    if (slot < store->first_free) { store->first_free = slot; }
    object_store_trim(store);
    return 1;
}
