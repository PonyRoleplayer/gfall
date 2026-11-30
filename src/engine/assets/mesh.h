#ifndef ENG_MESH_H
#define ENG_MESH_H

#include "engine/core/df.h"

/*
 * Triangle list in world units. u and v are texels on the source image,
 * not 0..1. tex_file and tex_image are keys for the loader that owns the
 * art. slot is the level texture index. SLOT_NONE means the face is skipped.
 * id is a loader tag. The rasterizer does not read it.
 */

/*
 * No picture: the slot of a face (Tri.slot), a flat (Flat.slot) or one
 * view of an entity's pose (EntityPose.slot) that has none. A face with
 * it is not part of the place: not drawn, not lit, not solid. A flat or
 * a view with it is not drawn.
 */
#define SLOT_NONE 0xffff

typedef struct Tri {
    float x[3];
    float y[3];
    float z[3];
    float u[3];
    float v[3];
    df_u16 tex_file;
    df_u16 tex_image;
    df_u16 slot;
    /*
     * A game's kind of surface, carried to the body that stands on it
     * (Body.surface): Daggerfall's floor sound. 0 by default. In the
     * struct's padding, so a Tri is no larger.
     */
    df_u8 surface;
    df_u8 spare;
} Tri;

/*
 * One ARCH3D plane after it has been fanned into triangles.
 * The normal is local, in the same winding as triangle first.
 * first is an index into tris. ntris is how many follow.
 */

typedef struct Face {
    float nx, ny, nz;
    int first;
    int ntris;
    /*
     * drawmodel.c's note, set on the first draw: 0 not checked yet, 1 the
     * triangles are an exact fan of one polygon (drawn as a polygon),
     * 2 they are not (drawn triangle by triangle). A loader leaves 0.
     */
    int fan;
} Face;

typedef struct Mesh {
    df_u32 id;
    Tri *tris;
    int ntris;
    Face *faces;
    int nfaces;
    int face_cap;
    /*
     * Unique texture slots, filled after paint assigns them.
     * The near-set scan reads this instead of every triangle.
     */
    df_u16 *slot_keys;
    int nslot_keys;
    int have_keys;
    /*
     * Local box. bound_n is the triangle count that produced it.
     * 0 means not measured yet. The center is cx,cy,cz.
     * ex,ey,ez are the half-size.
     */
    float cx, cy, cz;
    float ex, ey, ez;
    int bound_n;
    /*
     * Which corner each triangle corner is (mesh_index, scene.h): corner
     * k of triangle t is number vid[3 * t + k] of the mesh's nverts
     * distinct positions. Two triangle corners at one place share a
     * number, so the draw turns each place to the view once a model, not
     * once a face that has it (docs/glide.md, Corners once a model). 0
     * for a mesh not indexed: one a loader did not index, or one with
     * more than MESH_VERTS_MAX places; it is drawn corner by corner.
     */
    df_u16 *vid;
    int nverts;
} Mesh;

/* The most distinct corners an indexed mesh has: the draw's cache holds this many. */
#define MESH_VERTS_MAX 4096

#endif
