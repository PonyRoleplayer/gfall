#include "engine/assets/vfs.h"
#include "engine/core/log.h"

#include "game/dagger/play/magic/potion.h"
#include "game/dagger/play/magic/spellshop.h"
#include "game/dagger/formats/texture.h"

#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "pages.h"
/*
 * The art of the possessions pages (split from possessions.c on 2026-11-29): what is read once when the game starts, and what a page reads while it is up and keeps until another page
 * takes the screen (page_img, page_cif, page_file, page_texture_frame). The cost this cache took away is in docs/game-performance-audit.md.
 */
ImgPicture page_art[5];
SmallFont page_book_font[5];
const df_u8 *page_spell_icons, *page_spell_masks;
CifSet page_container_icons;
/* TEXTURE files read with no cap on the texture cache: those whose bytes sit in the page's heap (forgotten when it is dropped) and those read into one repaint's heap (forgotten at its end). */
#define PAGE_TEXTURE_FILES 64
#define REPAINT_FILES 64
static int g_panel_files[PAGE_TEXTURE_FILES], g_panel_file_count;
static int g_repaint_files[REPAINT_FILES], g_repaint_file_count;

void gfall_screen_load_possessions(void)
{
    static const char *name[] = {"INVE00I0.IMG", "INVE01I0.IMG", "INFO00I0.IMG", "BOOK00I0.IMG", "SPBK00I0.IMG"};
    char file[20];
    df_u32 size;
    int i;
    for (i = 0; i < 5; i++) { img_load(name[i], &page_art[i]); }
    page_spell_icons = vfs_read("ICON00I0.IMG", &size);
    if (size < 320u * 64u) { page_spell_icons = 0; }
    page_spell_masks = vfs_read("MASK04I0.IMG", &size);
    if (size < 40u * 80u) { page_spell_masks = 0; }
    for (i = 0; i < 5; i++) {
        log_format(file,sizeof(file),"FONT%04d.FNT",i ? i-1 : 3);
        smallfont_load(&page_book_font[i],file);
    }
    cif_open("INVE16I0.CIF", &page_container_icons);
    gfall_screen_load_rest();
    spells_load();
    potions_register();
}

/*
 * A page's art, kept while the page is up. Every repaint of a page (each change of its revision: a click, a scroll, the pointer over another row) used to read its IMG and CIF files from disk
 * again and decode each item's picture again, into a heap that died with the repaint: some 150 microseconds a repaint of the inventory on the host, files in the system's cache, so a
 * frame or two of the 233 at every move of the pointer. The files and pictures are read once into g_page_heap now and found by name (a TEXTURE picture by file, record and frame). The heap
 * goes when another page takes the screen or none is up (page_art_drop). A table that fills, or more than PAGE_ART_BYTES of pictures, stops the keeping: what is asked after that is read
 * into the repaint's own heap as before, and the whole of it is dropped at the next repaint to start again.
 */
#define PAGE_NAME 16
#define PAGE_IMAGES 48
#define PAGE_SETS 8
#define PAGE_FILES 4
#define PAGE_TEXTURES 192
#define PAGE_ART_BYTES (3u * 1024u * 1024u)
typedef struct PageImage { char name[PAGE_NAME]; ImgPicture picture; int ok; } PageImage;
typedef struct PageSet { char name[PAGE_NAME]; CifSet set; int ok; } PageSet;
typedef struct PageFile { char name[PAGE_NAME]; const df_u8 *bytes; df_u32 size; } PageFile;
typedef struct PageTexture { int file, record, frame; Image *image; } PageTexture;
static MemHeap *g_page_heap;
static PageImage g_page_image[PAGE_IMAGES];
static PageSet g_page_set[PAGE_SETS];
static PageFile g_page_file[PAGE_FILES];
static PageTexture g_page_texture[PAGE_TEXTURES];
static int g_page_images, g_page_sets, g_page_set_next, g_page_files, g_page_textures, g_page_full;
static df_u32 g_page_bytes;

/* The page's art given back: its CIF sets closed, the TEXTURE files it read uncapped forgotten before their bytes go, the heap deleted. */
void page_art_drop(void)
{
    int i;

    for (i = 0; i < g_page_sets; i++) { if (g_page_set[i].ok) { cif_close(&g_page_set[i].set); } }
    for (i = 0; i < g_panel_file_count; i++) { texture_forget(g_panel_files[i]); }
    if (g_page_heap) { mem_heap_delete(g_page_heap); }
    g_page_heap = 0;
    g_page_images = g_page_sets = g_page_set_next = g_page_files = g_page_textures = g_page_full = g_panel_file_count = 0;
    g_page_bytes = 0;
}

/* The page's heap made current, the one before returned; 0 and nothing changed when it cannot be had or the keeping has stopped. */
static int page_heap_enter(MemHeap **was)
{
    if (g_page_full || g_page_bytes > PAGE_ART_BYTES) { g_page_full = 1; return 0; }
    if (!g_page_heap) { g_page_heap = mem_heap_new(); }
    if (!g_page_heap) { return 0; }
    *was = mem_heap_use(g_page_heap);
    return 1;
}

/* A name short enough for the tables. */
static int page_name_fits(const char *name)
{
    int n;

    for (n = 0; name[n] && n < PAGE_NAME; n++) { }
    return n < PAGE_NAME;
}

/* img_load for a page: the picture of that name, read once while the page is up. */
int page_img(const char *name, ImgPicture *out)
{
    MemHeap *was;
    PageImage *entry;
    int i;

    for (i = 0; i < g_page_images; i++) {
        if (df_eq(g_page_image[i].name, name)) { *out = g_page_image[i].picture; return g_page_image[i].ok; }
    }
    if (g_page_images == PAGE_IMAGES || !page_name_fits(name) || !page_heap_enter(&was)) { g_page_full = 1; return img_load(name, out); }
    entry = &g_page_image[g_page_images++];
    df_copy(entry->name, name, PAGE_NAME);
    entry->ok = img_load(name, &entry->picture);
    mem_heap_use(was);
    if (entry->ok) { g_page_bytes += (df_u32)(entry->picture.width * entry->picture.height); }
    *out = entry->picture;
    return entry->ok;
}

/* cif_open for a page: the set of that name, opened once and closed with the page (the caller does not close it). A full table takes over its oldest entry: no repaint uses so many. */
int page_cif(const char *name, CifSet *out)
{
    PageSet *entry;
    int i;

    for (i = 0; i < g_page_sets; i++) {
        if (df_eq(g_page_set[i].name, name)) { *out = g_page_set[i].set; return g_page_set[i].ok; }
    }
    if (g_page_sets < PAGE_SETS) { entry = &g_page_set[g_page_sets++]; }
    else {
        entry = &g_page_set[g_page_set_next]; g_page_set_next = (g_page_set_next + 1) % PAGE_SETS;
        if (entry->ok) { cif_close(&entry->set); }
    }
    df_copy(entry->name, name, PAGE_NAME);
    entry->ok = page_name_fits(name) && cif_open(name, &entry->set);
    *out = entry->set;
    return entry->ok;
}

/* vfs_read for a page: a file's bytes, read once while the page is up. */
const df_u8 *page_file(const char *name, df_u32 *size)
{
    MemHeap *was;
    PageFile *entry;
    int i;

    for (i = 0; i < g_page_files; i++) {
        if (df_eq(g_page_file[i].name, name)) { *size = g_page_file[i].size; return g_page_file[i].bytes; }
    }
    if (g_page_files == PAGE_FILES || !page_name_fits(name) || !page_heap_enter(&was)) { g_page_full = 1; return vfs_read(name, size); }
    entry = &g_page_file[g_page_files++];
    df_copy(entry->name, name, PAGE_NAME);
    entry->bytes = vfs_read(name, &entry->size);
    mem_heap_use(was);
    if (!entry->bytes) { entry->size = 0; }
    g_page_bytes += entry->size;
    *size = entry->size;
    return entry->bytes;
}

/* A TEXTURE picture for a page (an item, a layer of the doll, a mark's frame): decoded once while the page is up. A file read with no cap on the texture cache is forgotten before the heap
 * its bytes are in goes (page_art_drop, or the repaint's end for one read past the tables), so the file cache never holds a pointer into freed storage. */
Image *page_texture_frame(int file, int record, int frame)
{
    MemHeap *was;
    PageTexture *entry;
    Image *image;
    int i;

    for (i = 0; i < g_page_textures; i++) {
        if (g_page_texture[i].file == file && g_page_texture[i].record == record && g_page_texture[i].frame == frame) { return g_page_texture[i].image; }
    }
    if (g_page_textures == PAGE_TEXTURES || !page_heap_enter(&was)) {
        g_page_full = 1;
        if (!texture_cached(file) && g_repaint_file_count < REPAINT_FILES) { g_repaint_files[g_repaint_file_count++] = file; }
        return texture_load_frame(file, record, frame);
    }
    if (!texture_cached(file) && g_panel_file_count < PAGE_TEXTURE_FILES) { g_panel_files[g_panel_file_count++] = file; }
    image = texture_load_frame(file, record, frame);
    mem_heap_use(was);
    entry = &g_page_texture[g_page_textures++];
    entry->file = file; entry->record = record; entry->frame = frame; entry->image = image;
    if (image) { g_page_bytes += (df_u32)(image->width * image->height + image->pot_w * image->pot_h); }
    return image;
}

Image *page_texture(int file, int record)
{
    return page_texture_frame(file,record,0);
}

/* The keeping stopped during the last repaint (a table or the byte budget filled). */
int page_art_full(void) { return g_page_full; }

/* A repaint begins and ends: the TEXTURE files read past the tables into the repaint's own heap are forgotten before that heap goes. */
void page_repaint_begin(void) { g_repaint_file_count = 0; }
void page_repaint_end(void)
{
    int i;

    for (i = 0; i < g_repaint_file_count; i++) { texture_forget(g_repaint_files[i]); }
}
