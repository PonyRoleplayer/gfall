#ifndef ENG_COLLIDE_H
#define ENG_COLLIDE_H

#include "engine/scene/scene.h"

/*
 * Collision against a place's models. Read docs/collision.md before
 * editing.
 *
 * The body is an upright ellipsoid, radius rx across and ry tall (half
 * its height), swept along its motion: the method of Kasper Fauerby,
 * "Improved Collision detection and Response" (2003). Scaling the world
 * by 1 / radius turns the ellipsoid into a unit sphere, and a swept unit
 * sphere against a triangle is a plane test, then three vertices and
 * three edges as quadratics. It finds the first contact along the whole
 * motion, so no speed and no frame time lets the body pass through a
 * wall or a floor, and the motion left over slides along what it hit.
 *
 * Nothing is copied at load but a grid of model boxes. Each frame
 * collide_gather takes the triangles near the motion, from the few
 * models whose box it meets, into a small working set in ellipsoid
 * space; the sweeps run on that set. Triangles of every model count,
 * from both sides; flats (sprites) never do.
 *
 * Plain C with no Glide, so hostcheck runs it.
 */

/* Triangles a gather can hold; more are dropped, with a warning. */
#define COLLIDE_SET 1024

typedef struct CollideHit {
    /* 1 when anything was hit. */
    int hit;
    /*
     * The steepest-up world normal among the contacts, its y: at or above
     * COLLIDE_FLOOR the body met a floor it can walk up; below about -0.7
     * it struck a ceiling.
     */
    float floor_y;
    float ceiling_y;
    /* Most horizontal contact normal in world space, when wall is nonzero. */
    int wall;
    float wall_normal[3];
} CollideHit;

/*
 * The model grid for a scene. Rebuilt by collide_use when the scene, its
 * model count, or the heap it lives on changes. 0 when out of memory.
 */
int collide_use(const Scene *scene);
/* The scene's lowest and highest point, once built. */
void collide_extent(float *miny, float *maxy);

/*
 * The body's radii: across (x and z) and up (half its height). The
 * triangles gathered stay gathered: a query after a change of shape reads
 * the same gather in the new shape, with no gather again.
 */
void collide_set_shape(float rx, float ry);

/*
 * Gather the triangles that meet a world box into the working set.
 * Every query below reads that set: gather once round everything a
 * frame's motion may touch. Returns how many it holds.
 */
int collide_gather(float minx, float miny, float minz,
                   float maxx, float maxy, float maxz);
/*
 * The same for a body whose shape (collide_set_shape, set before) is
 * centred at centre: a closed door that shape is already in is left out
 * too, so a door shut round a body never holds it; once the body is out
 * of it, the door is solid to it again. Every gather leaves out a door
 * open or swinging (Mover.door not at MOVER_START): a door is solid only
 * shut (docs/collision.md, Doors).
 */
int collide_gather_body(float minx, float miny, float minz,
                        float maxx, float maxy, float maxz, const float *centre);
/* While on, a gather that overflows the set says nothing (for the wide boxes of sight rays). */
void collide_quiet(int on);

/*
 * Move the body's centre (world) by v, sliding along what it meets.
 * hit may be 0. Returns how far it moved, as a fraction of |v|.
 */
float collide_slide(float *pos, float vx, float vy, float vz, CollideHit *hit);

/* 1 when the body at pos (world centre) cuts into a gathered triangle. */
int collide_overlap(const float *pos);

/*
 * A floor's normal rises at least this steeply: a face of up to 74
 * degrees from level, as FALL.EXE lets the player walk up. It has no
 * slope rule: its floor is whatever a vertical probe from 25 over the
 * feet to 40 under meets (collide_step_player, colstuff.c), and what
 * stops the player is a probe sphere touching the face. Of the standing
 * probe's three (D_00187B6E: 34 up radius 7, 41 up radius 11, 65 up
 * radius 16), the middle meets a plane through the feet first, when the
 * normal's y falls to 11 / 41. A steeper face is a wall (a ladder, a
 * cliff), climbed with the skill. It was 0.7, 45 degrees, and the hold's
 * 69-degree cave slope could not be walked.
 */
#define COLLIDE_FLOOR (11.0f / 41.0f)
/*
 * A wall's normal rises less than this, up or down: within 30 degrees of
 * level. CollideHit.wall is the most upright such contact of a slide.
 */
#define COLLIDE_WALL 0.5f

/*
 * The highest floor (a triangle whose normal rises at least COLLIDE_FLOOR)
 * under x, z between y_top and y_bottom, in the working set. 1 and its
 * height in *y when there is one.
 */
int collide_floor(float x, float z, float y_top, float y_bottom, float *y);
/* The surface (Tri.surface) of the floor collide_floor last found, 0 when it found none: what a body stands on (Body.surface). */
int collide_floor_surface(void);

/*
 * The highest floor of scene under x, z between y_top and y_bottom, in
 * one call: 1 and its height in *y. For putting a thing on the ground (a
 * corpse, a pile of treasure, a marker) from anywhere, with no gather of
 * the caller's own. It gathers a thin column for itself, so it replaces
 * the working set: not for use between a body's gather and its sweeps.
 */
int collide_floor_at(const Scene *scene, float x, float z, float y_top, float y_bottom, float *y);

/*
 * The nearest gathered triangle the segment from o along unit d meets
 * within len, from either side: 1 and its distance in *t. Gather round
 * the segment first. For a camera pulled in from a wall (rig_third).
 */
int collide_ray(const float *o, const float *d, float len, float *t);

/* Triangles in the last gather, and whether it overflowed. */
void collide_stats(int *gathered, int *dropped);

#endif
