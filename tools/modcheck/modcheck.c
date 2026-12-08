/*
 * tools/modcheck/modcheck.c: the extension system (docs/extending.md) run in the target's own code, i686 with no C runtime, under wine: what hostcheck proves of the logic,
 * proved again of the Win32 side (the files beside the program, the folder's listing, the cook). Not built by make: sh tools/modcheck/build, then sh tools/modcheck/build run.
 *
 * It is the programs' start without a window or a card: the tables' lists of this layer registered, MAIN.DAT cooked beside the program and timed, read again with the
 * example mod (tests/data/finery.txt, built by dfrec and named in LOADORDR.TXT by the build script) and timed, a mod's picture found in DATA\TEXTURES, a setting changed and
 * written as a mod. Each line it prints says what it found; it ends PASS or FAIL and exits 0 or 1.
 *
 * It links what LEVELFALL links (the engine, the formats, the tables and the places), so the game's own lists of play/ are not in it: the lists and texts here are those
 * of tables/itemdefs.c, combatdefs.c and traveldefs.c.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "engine/core/df.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/platform/fs.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/tables/combatdefs.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/tables/lists.h"
#include "game/dagger/tables/maindat.h"
#include "game/dagger/tables/settings.h"

void lists_of_itemdefs(void);
void lists_of_combatdefs(void);
void lists_of_traveldefs(void);
void texts_of_itemdefs(void);

/* What the example mod sets (tests/data/finery.txt): its dye chance, its template, and the group and place it lists it at. */
#define MOD_DYE_CHANCE 10
#define MOD_GROUP 6
#define MOD_PLACE 41
/* The mod's picture the build script puts in DATA\TEXTURES: a number ARENA2 has no archive of, holding the rat's 20 records. */
#define MOD_PICTURE 499
#define MOD_PICTURE_RECORDS 20
/* A setting tuned here and written as a mod. */
#define TUNED_CHANCE 55

static int g_failed;

static void out(const char *s)
{
    DWORD n;
    int len = 0;

    while (s[len]) { len++; }
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, (DWORD)len, &n, 0);
}

static void outf(const char *fmt, int a, int b, int c, int d)
{
    char line[256];

    log_format(line, (int)sizeof(line), fmt, a, b, c, d);
    out(line);
}

static void expect(int ok, const char *what)
{
    out(ok ? "ok    " : "FAIL  "); out(what); out("\n");
    if (!ok) { g_failed++; }
}

static int timed_start(void)
{
    LARGE_INTEGER f, t0, t1;
    int ok;

    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    ok = maindat_start();
    QueryPerformanceCounter(&t1);
    outf("      maindat_start: %d ms\n", (int)((t1.QuadPart - t0.QuadPart) * 1000 / f.QuadPart), 0, 0, 0);
    if (!ok) { out("      "); out(maindat_error()); out("\n"); }
    return ok;
}

static int check_main(void)
{
    char root[260];
    const ItemDef *def;
    DWORD len;

    mem_init();
    len = GetModuleFileNameA(0, root, (DWORD)sizeof(root) - (DWORD)sizeof("ARENA2"));
    while (len > 0 && root[len - 1] != '\\' && root[len - 1] != '/') { len--; }
    df_copy(root + len, "ARENA2", 260 - (int)len);
    fs_set_root(root);

    lists_of_itemdefs(); lists_of_combatdefs(); lists_of_traveldefs(); texts_of_itemdefs();
    foe_defs_register();
    /* The first start: no MAIN.DAT beside the program (the build script removed it), so it is cooked and written through the Win32 file calls. */
    fs_delete(MAINDAT_DIR "\\" MAINDAT_NAME);
    expect(timed_start(), "the first start cooks DATA\\MAIN.DAT beside the program and merges it");
    expect(fs_exists(MAINDAT_DIR "\\" MAINDAT_NAME), "DATA\\MAIN.DAT is on the disk");
    outf("      %d settings, %d templates, %d lists in %d rows\n", setting_table()->count, template_table()->count, lists_count(), list_table()->count);
    outf("      %d strings, %d creature definitions\n", text_table()->count, maindat_find("foedef") ? maindat_find("foedef")->count : 0, 0, 0);
    expect(setting_table()->count >= GS_COUNT && template_table()->count >= ITEM_TEMPLATES_BASE && list_table()->count == lists_rows_expected() &&
           text_table()->count == texts_rows_expected(), "the cooked file holds every setting, template, registered list and text");
    /* The example mod, named in LOADORDR.TXT, was merged by the same start. */
    def = item_def(MOD_GROUP, MOD_PLACE);
    expect(maindat_merged() == 2, "LOADORDR.TXT's mod was read from DATA\\ and merged after MAIN.DAT");
    expect(DYE_KEEP_CHANCE == MOD_DYE_CHANCE, "the mod's setting is what the rule's name reads");
    expect(item_kinds(MOD_GROUP) == MOD_PLACE + 1 && def && df_eq(def->name, "Brocade doublet"), "the mod's new clothing is listed in its group by its name");
    expect(maindat_extra("NOTE") && maindat_extra("NOTE")->count == 1, "the mod's own table is kept");
    /* The second start: the file is there and current, so it is read, not cooked. */
    expect(timed_start() && DYE_KEEP_CHANCE == MOD_DYE_CHANCE, "a second start reads the same file and gives the same game");
    /* A mod's picture: the folder is listed through FindFirstFile, the file opened beside the program. */
    expect(texture_mod(MOD_PICTURE) && texture_record_count(MOD_PICTURE) == MOD_PICTURE_RECORDS, "DATA\\TEXTURES\\TEXTURE.499 was found by the scan and is read");
    expect(texture_load_frame(MOD_PICTURE, 0, 0) != 0, "a picture of the mod's archive loads");
    /* A setting tuned in the game and written as a mod. */
    settings_set(settings_find("armor_leather_chance"), (float)TUNED_CHANCE);
    fs_delete(MAINDAT_DIR "\\TUNED.DAT");
    expect(ARMOR_LEATHER_CHANCE == TUNED_CHANCE && maindat_write_settings("tuned") >= 1 && fs_exists(MAINDAT_DIR "\\TUNED.DAT"),
           "a setting changed live is read at once and written as DATA\\TUNED.DAT");
    out(g_failed ? "FAIL\n" : "PASS\n");
    return g_failed ? 1 : 0;
}

void WinMainCRTStartup(void)
{
    ExitProcess((UINT)check_main());
}
