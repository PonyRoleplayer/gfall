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
    if (needed <= store->pages) { store->span = span; return 1; }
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
    return 1;
}

void object_store_trim(ObjectStore *store)
{
    while (store->span > 0 && !object_store_row(store, store->span-1)->id) { store->span--; }
}

const ObjectInfo *object_store_find(const ObjectStore *store, df_u32 id)
{
    int i;

    if (!id) { return 0; }
    for (i = 0; i < store->span; i++) {
        const ObjectInfo *object = object_store_row(store, i);

        if (object->id == id) { return object; }
    }
    return 0;
}
