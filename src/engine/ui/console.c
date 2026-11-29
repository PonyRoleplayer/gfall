#include "engine/ui/console_internal.h"

/*
 * The panel slides down from the top over a grabbed frame. The log it
 * shows is engine/core/log.c, the typed line and the command table are
 * engine/ui/cmd.c. This file is the Win32 and Glide side: keys, the
 * picture and files; the commands that reach into the engine are
 * concmds.c's and conworld.c's.
 *
 * Keys come as window messages, not polled: WM_CHAR carries the layout,
 * Shift, and the keyboard's own repeat, and a key pressed and released
 * between two slow frames is not lost.
 */

/* Half the view: 240 at 640 x 480, the whole height of a small mode would hide the game. */
#define CON_H (df_view_h() / 2)
#define CON_SLIDE_MS 200
/* win_pump only gives keys to a console some frame loop pumped this recently. */
#define CON_LIVE_MS 500
/* Scan code of the key left of 1, on US and ABNT boards alike. */
#define CON_SCAN 0x29
#define SHOT_STRIDE (df_view_w() * 2)
#define EXEC_DEPTH 4
#define EXEC_BYTES 4096

static int g_h;
static int g_target;
static int g_esc_lock;
static DWORD g_anim;
static DWORD g_live;
static int g_live_ever;
static int g_ready;
/* Lines scrolled up from the newest. g_seen holds the view still as lines arrive. */
static int g_scroll;
static df_u32 g_seen;
static int g_shot_ok;
static int g_shot_tried;
static df_u8 *g_shot;
const Camera *con_cam;
Camera *con_player;
static HANDLE g_file = INVALID_HANDLE_VALUE;
static int g_exec_depth;

int console_open(void)
{
    return (g_h > 0 || g_target > 0) ? 1 : 0;
}

void console_bind(const Camera *cam)
{
    con_cam = cam;
}

Camera *console_camera(void)
{
    return con_player;
}

void console_set_camera(Camera *cam)
{
    con_player = cam;
}

void console_log(const char *s)
{
    log_text(LOG_PRINT, s);
}

void console_release(void)
{
    g_shot_ok = 0;
    g_shot_tried = 0;
}

int console_take_escape(void)
{
    if (g_esc_lock) {
        return 1;
    }
    if (!console_open()) {
        return 0;
    }
    g_esc_lock = 1;
    g_target = 0;
    return 1;
}

void console_pump(void)
{
    const char *shot;

    g_live = GetTickCount();
    g_live_ever = 1;
    if (!(GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
        g_esc_lock = 0;
    }
    /* The first pump is the first frame: the device is open by now. */
    if (!g_ready) {
        g_ready = 1;
        con_commands();
        con_exec_file("autoexec.cfg", 1);
    }
    shot = shot_pump();
    if (shot) {
        log_text(LOG_PRINT, shot);
    }
}

/* --- keys -------------------------------------------------------------- */

static int live(void)
{
    return g_live_ever && GetTickCount() - g_live < CON_LIVE_MS;
}

static void toggle(void)
{
    if (g_target > 0) {
        g_target = 0;
        return;
    }
    g_target = CON_H;
    g_scroll = 0;
}

static int page(void)
{
    int fit;

    fit = (CON_H - 8) / (ui_line_height() + 2) - 1;
    return fit > 2 ? fit / 2 : 1;
}

static void scroll_by(int n)
{
    g_scroll += n;
    if (g_scroll > log_count() - 1) {
        g_scroll = log_count() - 1;
    }
    if (g_scroll < 0) {
        g_scroll = 0;
    }
}

/* An editing key, already known to arrive while the line takes keys. */
static int edit_key(unsigned int vk)
{
    int ctrl;

    ctrl = (GetKeyState(VK_CONTROL) & 0x8000) ? 1 : 0;
    switch (vk) {
    case VK_ESCAPE:
        g_target = 0;
        g_esc_lock = 1;
        return 1;
    case VK_RETURN:
        g_scroll = 0;
        cmd_line_key(CMD_KEY_ENTER);
        return 1;
    case VK_BACK: cmd_line_key(CMD_KEY_BACK); return 1;
    case VK_DELETE: cmd_line_key(CMD_KEY_DELETE); return 1;
    case VK_TAB: cmd_line_key(CMD_KEY_TAB); return 1;
    case VK_LEFT: cmd_line_key(CMD_KEY_LEFT); return 1;
    case VK_RIGHT: cmd_line_key(CMD_KEY_RIGHT); return 1;
    case VK_UP: cmd_line_key(CMD_KEY_UP); return 1;
    case VK_DOWN: cmd_line_key(CMD_KEY_DOWN); return 1;
    case VK_PRIOR: scroll_by(page()); return 1;
    case VK_NEXT: scroll_by(-page()); return 1;
    case VK_HOME:
        if (ctrl) {
            scroll_by(log_count());
        } else {
            cmd_line_key(CMD_KEY_HOME);
        }
        return 1;
    case VK_END:
        if (ctrl) {
            g_scroll = 0;
        } else {
            cmd_line_key(CMD_KEY_END);
        }
        return 1;
    default:
        break;
    }
    if (ctrl && vk == 'U') {
        cmd_line_key(CMD_KEY_KILL);
        return 1;
    }
    if (ctrl && vk == 'L') {
        log_clear();
        g_scroll = 0;
        return 1;
    }
    return 0;
}

int console_message(unsigned int msg, unsigned int wp, long lp)
{
    int scan;

    if (msg != WM_KEYDOWN && msg != WM_CHAR && msg != WM_DEADCHAR) {
        return CONSOLE_PASS;
    }
    if (!live()) {
        return CONSOLE_PASS;
    }
    scan = (int)((lp >> 16) & 0xff);
    if (msg == WM_KEYDOWN && scan == CON_SCAN) {
        /* Bit 30 is the key's previous state: a held key only toggles once.
           Kept untranslated, so no character or dead key reaches the line. */
        if (!(lp & 0x40000000L)) {
            toggle();
        }
        return CONSOLE_KEEP;
    }
    if (g_target == 0) {
        return CONSOLE_PASS;
    }
    if (msg == WM_KEYDOWN) {
        return edit_key(wp) ? CONSOLE_KEEP : CONSOLE_TRANSLATE;
    }
    if (msg == WM_CHAR && scan != CON_SCAN) {
        cmd_line_char((int)(wp & 0xff));
    }
    return CONSOLE_KEEP;
}

/* --- files ------------------------------------------------------------- */

static int single_name(const char *name)
{
    int i;

    if (!name || !name[0]) {
        return 0;
    }
    for (i = 0; name[i]; i++) {
        if (name[i] == '/' || name[i] == '\\' || name[i] == ':') {
            return 0;
        }
    }
    return 1;
}

/*
 * Runs a file of commands beside the program, as if typed, without the
 * echo. Each level of nesting has its own buffer, so a file may exec
 * another up to EXEC_DEPTH deep.
 */
void con_exec_file(const char *name, int quiet)
{
    static char text[EXEC_DEPTH][EXEC_BYTES];
    char path[260];
    HANDLE f;
    DWORD got;
    char *buf;
    int ran;

    if (!single_name(name) || !fs_beside(path, (int)sizeof(path), name)) {
        log_print(LOG_PRINT, "exec: %s is not a file name beside the program", name);
        return;
    }
    if (g_exec_depth >= EXEC_DEPTH) {
        log_print(LOG_WARN, "exec: %s nests too deep", name);
        return;
    }
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, 0);
    if (f == INVALID_HANDLE_VALUE) {
        if (quiet) {
            log_print(LOG_DEBUG, "exec: no %s", name);
        } else {
            log_print(LOG_PRINT, "exec: no %s beside the program", name);
        }
        return;
    }
    buf = text[g_exec_depth];
    got = 0;
    if (!ReadFile(f, buf, EXEC_BYTES - 1, &got, 0)) {
        got = 0;
    }
    CloseHandle(f);
    buf[got] = 0;
    if (got == EXEC_BYTES - 1) {
        log_print(LOG_WARN, "exec: %s is cut at %d bytes", name, EXEC_BYTES - 1);
    }
    g_exec_depth++;
    ran = cmd_run(buf);
    g_exec_depth--;
    log_print(LOG_INFO, "exec: %s ran %d commands", name, ran);
}

static void file_write(const char *s)
{
    DWORD wrote;
    int n;

    if (g_file == INVALID_HANDLE_VALUE) {
        return;
    }
    n = 0;
    while (s[n]) {
        n++;
    }
    WriteFile(g_file, s, (DWORD)n, &wrote, 0);
    WriteFile(g_file, "\r\n", 2, &wrote, 0);
}

int con_logfile_on(void)
{
    return g_file != INVALID_HANDLE_VALUE;
}

/*
 * console.log beside the program. Opening it replaces the old file and
 * writes the lines already in the log first, so the Glide start-up is
 * in it even when autoexec.cfg turns it on. No flush per line: the
 * system keeps written data when the program dies, and a flush is a
 * disk wait on Windows 98.
 */
void con_logfile_set(int on)
{
    char path[260];
    int i;

    if (!on) {
        if (g_file != INVALID_HANDLE_VALUE) {
            log_set_sink(0);
            CloseHandle(g_file);
            g_file = INVALID_HANDLE_VALUE;
        }
        return;
    }
    if (g_file != INVALID_HANDLE_VALUE) {
        return;
    }
    if (!fs_beside(path, (int)sizeof(path), "console.log")) {
        log_text(LOG_ERROR, "logfile: no path beside the program");
        return;
    }
    g_file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, 0);
    if (g_file == INVALID_HANDLE_VALUE) {
        log_print(LOG_ERROR, "logfile: cannot write %s", path);
        return;
    }
    file_write(build_text());
    for (i = log_count() - 1; i >= 0; i--) {
        file_write(log_get(i));
    }
    log_set_sink(file_write);
}

/* --- the picture ------------------------------------------------------- */

static void wash(float x, float y, float w, float h)
{
    DrawVert v[4];
    int i;

    for (i = 0; i < 4; i++) {
        v[i].oow = 1.0f;
        v[i].ooz = 1.0f;
        v[i].sow = 0.0f;
        v[i].tow = 0.0f;
        v[i].r = 0.0f;
        v[i].g = 0.0f;
        v[i].b = 0.0f;
    }
    v[0].x = x;
    v[0].y = y + h;
    v[1].x = x + w;
    v[1].y = y + h;
    v[2].x = x + w;
    v[2].y = y;
    v[3].x = x;
    v[3].y = y;
    glide_triangle(&v[0], &v[1], &v[2]);
    glide_triangle(&v[0], &v[2], &v[3]);
}

static void slide(void)
{
    DWORD now;
    DWORD dt;
    int step;

    now = GetTickCount();
    if (g_anim == 0) {
        g_anim = now;
    }
    dt = now - g_anim;
    g_anim = now;
    if (dt > 50) {
        dt = 50;
    }
    step = (int)(dt * (DWORD)CON_H / CON_SLIDE_MS);
    if (step < 1 && g_h != g_target) {
        step = 1;
    }
    if (g_h < g_target) {
        g_h += step;
        if (g_h > g_target) {
            g_h = g_target;
        }
    } else if (g_h > g_target) {
        g_h -= step;
        if (g_h < g_target) {
            g_h = g_target;
        }
    }
}

static int grab_frame(void)
{
    df_u32 bytes;

    if (!g_shot) {
        bytes = (df_u32)SHOT_STRIDE * (df_u32)df_view_h();
        /* Kept for the process: not the temp heap a viewer draws inside. */
        g_shot = (df_u8 *)mem_keep(bytes);
    }
    if (!g_shot) {
        return 0;
    }
    return glide_lfb_read(g_shot, SHOT_STRIDE);
}

/*
 * The prompt line. A line wider than the glass shows the part that
 * ends at the cursor. The cursor is an underscore drawn over the text
 * at the cursor's pixel, which also works for a proportional face.
 */
static void draw_prompt(int y)
{
    char shown[CMD_LINE + 4];
    const char *text;
    int cur;
    int from;
    int n;
    int i;
    int x;

    text = cmd_line_text();
    cur = cmd_line_cursor();
    from = 0;
    for (;;) {
        n = 0;
        shown[n++] = '>';
        shown[n++] = ' ';
        for (i = from; i < cur; i++) {
            shown[n++] = text[i];
        }
        shown[n] = 0;
        if (from >= cur || ui_string_width(shown) < df_view_w() - 32) {
            break;
        }
        from++;
    }
    x = 8 + ui_string_width(shown);
    for (i = cur; text[i]; i++) {
        shown[n++] = text[i];
    }
    shown[n] = 0;
    ui_string(8, y, shown);
    if (((GetTickCount() / 400) & 1) == 0) {
        ui_string(x, y, "_");
    }
}

static void draw_panel(void)
{
    int line_h;
    int fit;
    int row;
    int base;
    int first;
    df_u32 serial;

    if (g_h < 4) {
        return;
    }
    glide_dim(1, 88);
    wash(0.0f, (float)(df_view_h() - g_h), (float)df_view_w(), (float)g_h);
    glide_dim(0, 0);
    line_h = ui_line_height() + 2;
    if (g_h < line_h + 4) {
        return;
    }
    /* Hold a scrolled view on the same lines while new ones arrive. */
    serial = log_serial();
    if (g_scroll > 0) {
        scroll_by((int)(serial - g_seen));
    }
    g_seen = serial;
    base = df_view_h() - g_h + line_h + 2;
    draw_prompt(base);
    /* Newest at the bottom, just above the prompt, older lines upward. */
    fit = (g_h - line_h - 8) / line_h;
    first = g_scroll;
    row = 0;
    if (g_scroll > 0 && fit > 1) {
        ui_string(8, base + line_h, "^   ^   ^   ^   PgDn, Ctrl+End");
        row = 1;
    }
    for (; row < fit; row++) {
        int index;

        index = first + row - (g_scroll > 0 ? 1 : 0);
        if (index >= log_count()) {
            break;
        }
        ui_string(8, base + line_h * (row + 1), log_get(index));
    }
}

void console_present(const Camera *cam)
{
    con_cam = cam;
    slide();
    if (!g_shot_tried) {
        g_shot_tried = 1;
        g_shot_ok = grab_frame();
    }
    if (g_shot_ok && g_shot) {
        if (!glide_lfb_write(g_shot, SHOT_STRIDE)) {
            glide_clear();
        }
    } else {
        glide_clear();
    }
    draw_panel();
    shot_note();
    build_legend();
    glide_swap();
}
