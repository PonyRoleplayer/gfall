#include "game/dagger/play/combat/dungeon.h"

#include "game/dagger/formats/arch3d.h"
#include "game/dagger/formats/bsa.h"
#include "game/dagger/formats/texture.h"
#include "game/dagger/places/wres.h"

#include "internal.h"
/*
 * The arrows in flight (apps/gfall/world; split from world.c on 2026-11-29): the arrow's mesh (ARCH3D 99800) and the scene's own models for them, placed every frame from dungeon_arrow(i)
 * in any place (Scene.extra_models, docs/culling.md). A place loaded whole reads the mesh's pictures into its own image list; the streamed world paints it with the stream's.
 */
static Mesh *g_arrow_mesh;
static Instance g_arrow_inst[ARROWS];

void hold_arrow_model(Image **images, df_u8 *cutout, int *slots)
{
    Bsa *archive;
    const BsaRec *record;
    const df_u8 *bytes;
    Tri *tri;
    Image *image;
    int i, j, slot;
    g_arrow_mesh = 0;
    archive = bsa_open("ARCH3D.BSA");
    if (!archive) { return; }
    record = bsa_find_id(archive,99800);
    bytes = record ? bsa_read_scratch(archive,record,BSA_SCRATCH_MODEL) : 0;
    if (bytes) { g_arrow_mesh = arch3d_load(bytes,record->size,99800); }
    bsa_close(archive);
    if (!g_arrow_mesh) { return; }
    for (i = 0; i < g_arrow_mesh->ntris; i++) {
        tri = &g_arrow_mesh->tris[i]; slot = -1;
        for (j = 0; j < i; j++) {
            if (g_arrow_mesh->tris[j].tex_file == tri->tex_file && g_arrow_mesh->tris[j].tex_image == tri->tex_image) {
                slot = g_arrow_mesh->tris[j].slot; break;
            }
        }
        if (slot < 0) {
            image = texture_load(tri->tex_file,tri->tex_image);
            if (image) { slot = (*slots)++; images[slot] = image; cutout[slot] = 0; }
        }
        tri->slot = slot >= 0 ? (df_u16)slot : 0xffff;
    }
    hold_level.scene.extra_models = g_arrow_inst; hold_level.scene.nextra_models = ARROWS;
}

/* Every frame, in any place: each arrow in flight is placed and turned along its flight; the rest have no mesh and are skipped. */
void hold_arrows(void)
{
    const ArrowInfo *arrow;
    Instance *model;
    float horizontal;
    int i;

    if (!g_arrow_mesh) { return; }
    for (i = 0; i < ARROWS; i++) {
        arrow = dungeon_arrow(i); model = &g_arrow_inst[i];
        model->mesh = arrow->live ? g_arrow_mesh : 0;
        if (!arrow->live) { continue; }
        model->x = arrow->at[0]; model->y = arrow->at[1]; model->z = arrow->at[2];
        horizontal = df_sqrt(arrow->direction[0]*arrow->direction[0]+arrow->direction[2]*arrow->direction[2]);
        instance_set_rotation(model,-df_atan2(arrow->direction[1],horizontal),df_atan2(arrow->direction[0],arrow->direction[2]),0);
    }
}

/* The paint rule for the arrow's faces: each shows the archive it names. */
static int arrow_same_archive(void *user, int archive, int record) { (void)user; (void)record; return archive; }

/* The arrow's mesh in a streamed place: loaded into the place's heap, its faces given the stream's pictures (held for the place's life, so the draw may note them), and the scene's own models put on. */
void hold_arrow_model_stream(void)
{
    Bsa *archive;
    const BsaRec *record;
    const df_u8 *bytes;
    int k;

    g_arrow_mesh = 0;
    archive = bsa_open("ARCH3D.BSA");
    if (!archive) { return; }
    record = bsa_find_id(archive,99800);
    bytes = record ? bsa_read_scratch(archive,record,BSA_SCRATCH_MODEL) : 0;
    if (bytes) { g_arrow_mesh = arch3d_load(bytes,record->size,99800); }
    bsa_close(archive);
    if (!g_arrow_mesh) { return; }
    wres_paint_by(g_arrow_mesh,arrow_same_archive,0);
    for (k = 0; k < g_arrow_mesh->nslot_keys; k++) { wres_acquire(g_arrow_mesh->slot_keys[k]); }
    hold_level.scene.extra_models = g_arrow_inst; hold_level.scene.nextra_models = ARROWS;
}

void hold_arrows_close(void) { g_arrow_mesh = 0; }
