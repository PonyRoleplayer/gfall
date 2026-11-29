#include "game/dagger/play/ui/screen.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/ui/options.h"

#include "engine/core/log.h"
#include "engine/ui/pic.h"

#include "callbacks.h"
#include "internal.h"
#include "game/dagger/play/ui/canvas.h"
#include "pages.h"
/*
 * What the game draws on the world's HUD beside the engine's own (split from possessions.c on 2026-11-29): the faces of the quests' people, and the icons of the spell effects at work.
 */
/* The quests' faces (3.11 of quest-hooks.md): each used slot in order at x = 32 * n + 8, y = 36 of classic's screen, FACE{sex}{bank}I0.CIF's picture (a child's from KIDS00I0.CIF), colour 0 clear; drawn
 * with the world's HUD, so under no menu. The strip is made again when the faces change. */
static int g_face_pic;
static df_u8 g_face_pixels[320*48];
static df_u32 g_face_signature;

static void quest_faces_draw(void)
{
    df_u32 signature;
    int i, n;

    signature = 2166136261u; n = 0;
    for (i = 0; i < QUEST_FACES; i++) {
        const QuestFace *f;

        f = quest_face(i);
        if (f) { signature = (signature ^ (df_u32)(f->face + 1)) * 16777619u; signature = (signature ^ (df_u32)(f->quest_id)) * 16777619u; n++; }
    }
    if (!n || !gfall_screen_have_art_palette()) { return; }
    if (!g_face_pic || signature != g_face_signature) {
        int slot;

        mem_zero(g_face_pixels, sizeof(g_face_pixels));
        slot = 0;
        for (i = 0; i < QUEST_FACES; i++) {
            const QuestFace *f;
            CifSet set;
            const CifFrame *frame;
            char name[16];
            int x, y, record;

            f = quest_face(i);
            if (!f) { continue; }
            if (f->face & 0x10) { log_format(name, sizeof(name), "KIDS00I0.CIF"); record = f->face & 15; }
            else { log_format(name, sizeof(name), "FACE%d%dI0.CIF", (f->face & 0x80) ? 1 : 0, (f->face & 0x40) ? 1 : 0); record = f->face & 15; }
            if (cif_open(name, &set)) {
                frame = cif_frame(&set, record);
                if (frame) {
                    for (y = 0; y < frame->h && y < 48; y++) {
                        for (x = 0; x < frame->w && slot * 32 + 8 + x < 320; x++) { g_face_pixels[y * 320 + slot * 32 + 8 + x] = frame->pixels[y * frame->w + x]; }
                    }
                }
                cif_close(&set);
            }
            slot++;
        }
        if (!g_face_pic) { g_face_pic = pic_load(g_face_pixels, 320, 48, gfall_screen_art_palette(), 1); }
        else { pic_update(g_face_pic, g_face_pixels); }
        g_face_signature = signature;
    }
    if (g_face_pic) { hud_blit_part(g_face_pic, 0, 0, 320, 48, 0, 36, 320, 48); }
}

static int g_effect_pic;
static df_u8 g_effect_pixels[320*64];
static df_u32 g_effect_signature;
void gfall_magic_hud_draw(const MagicState *state)
{
    const Effect *e;
    quest_faces_draw();
    df_u32 signature;
    int i, j, count, duplicate, x, y, px, py, icon, blink, hostile, expiring, columns;
    if (!page_spell_icons) { return; }
    signature = 2166136261u; count = 0;
    blink = (game_state()->ticks/8) & 1;
    for (i = 0; i < EFFECTS; i++) {
        e = &state->effect[i]; if (!e->active || e->target.place || e->target.thing) { continue; }
        signature = (signature ^ (df_u32)(e->spell*257+e->rounds+(e->caster.thing & 255)))*16777619u; count++;
    }
    signature ^= (df_u32)(options_flags() & 1); signature ^= (df_u32)blink;
    if (!count) { return; }
    if (!g_effect_pic || signature != g_effect_signature) {
        mem_zero(g_effect_pixels,sizeof(g_effect_pixels)); count = 0;
        for (i = 0; i < EFFECTS; i++) {
            e = &state->effect[i]; if (!e->active || e->target.place || e->target.thing) { continue; }
            duplicate = 0;
            for (j = 0; j < i; j++) {
                if (state->effect[j].active && !state->effect[j].target.place && !state->effect[j].target.thing &&
                    state->effect[j].spell == e->spell && state->effect[j].caster.thing == e->caster.thing &&
                    state->effect[j].caster.place == e->caster.place) { duplicate = 1; break; }
            }
            if (duplicate || count >= 24) { continue; }
            hostile = e->caster.place || e->caster.thing;
            columns = hostile && (options_flags() & 1) ? 11 : 12;
            /* runspell.c uses D_00185CEC: 16,40,...,280. Hostile
             * spells share their own row above the bar (or at y=177). */
            x = 16+(count%columns)*24; y = hostile ? 48 : count/12*24;
            icon = e->icon >= 200 ? 10 : e->icon; count++;
            /* A lasting spell (a held item's) never blinks. */
            expiring = !e->permanent && e->rounds <= 1;
            for (j = i+1; j < EFFECTS && expiring; j++) {
                if (state->effect[j].active && !state->effect[j].target.place && !state->effect[j].target.thing &&
                    state->effect[j].spell == e->spell && state->effect[j].caster.thing == e->caster.thing &&
                    state->effect[j].caster.place == e->caster.place && state->effect[j].rounds > 1) { expiring = 0; }
            }
            if (icon < 0 || icon >= 69 || (expiring && blink)) { continue; }
            for (py = 0; py < 16; py++) {
                for (px = 0; px < 16; px++) {
                    g_effect_pixels[(y+py)*320+x+px] = page_spell_icons[(icon/20*16+py)*320+icon%20*16+px];
                }
            }
        }
        if (!g_effect_pic) { g_effect_pic = pic_load(g_effect_pixels,320,64,gfall_screen_art_palette(),1); }
        else { pic_update(g_effect_pic,g_effect_pixels); }
        g_effect_signature = signature;
    }
    x = (options_flags() & 1) ? 35 : 0;
    hud_blit_part(g_effect_pic,0,0,320,48,x,16,320,48);
    hud_blit_part(g_effect_pic,0,48,320,16,x,(options_flags() & 1) ? 177 : 132,320,16);
}
