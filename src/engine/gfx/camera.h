#ifndef DF_CAMERA_H
#define DF_CAMERA_H

/*
 * Yaw 0 looks down world +Z. Positive yaw turns right, toward world +X.
 * At yaw 0, world +X is screen right and world +Y is screen up.
 * Positive pitch looks up.
 *   yaw 0, pitch 0, point (0, 0, +1) -> view (0, 0, +1)
 *   yaw 0, pitch 0, point (+1, 0, 0) -> view (+1, 0, 0)
 * Movement reads camera_basis. That is the same forward and right.
 * A floor is constant world Y. A higher Y is higher on the screen.
 */

typedef struct Camera {
    float x, y, z;
    float yaw, pitch;
} Camera;

typedef struct Basis {
    float fx, fy, fz;
    float rx, ry, rz;
    float cp, sp;
    /* The view's roll (camera_roll): its cosine and sine; 1 and 0, none, from camera_basis. */
    float cr, sr;
} Basis;

void camera_set(Camera *cam, float x, float y, float z, float yaw, float pitch);
/* The camera's axes, with no roll. Movement reads forward and right; a roll leaves both alone. */
void camera_basis(const Camera *cam, Basis *basis);
/*
 * The view turned about its own axis by radians, any angle: positive rolls
 * the camera right, so the picture turns counter-clockwise. Everything
 * worked out from the basis after it turns with it: camera_view,
 * camera_rows, and the model, flat and cull transforms built on those
 * (docs/glide.md, The view's roll). draw_frame rolls its own basis by
 * gfx_set_roll's angle; every other basis (the automap's, movement's, a
 * game's pointer) has none.
 */
void camera_roll(Basis *basis, float radians);
/*
 * A view-space x and y turned by the basis's roll: what camera_view does
 * last. With no roll it gives back x and y exactly (1 * x - 0 * y).
 */
static __inline__ void camera_turn(const Basis *basis, float *x, float *y)
{
    float t;

    t = basis->cr * *x - basis->sr * *y;
    *y = basis->sr * *x + basis->cr * *y;
    *x = t;
}
/*
 * The world-to-view rotation: rows[0..2] the view's right, [3..5] its up,
 * [6..8] its forward, each written in the world, the roll in the first two.
 * view = rows * (world - camera), as camera_view works it out.
 */
void camera_rows(const Basis *basis, float rows[9]);
void camera_view(const Camera *cam, const Basis *basis,
                 float wx, float wy, float wz,
                 float *vx, float *vy, float *vz);
/* Horizontal field of view in degrees. Default 75. Clamped to 45..120. */
void camera_set_fov(float degrees);
float camera_fov(void);
/* Focal length that matches camera_fov. Projection and the cull share it. */
float camera_focal(void);
int camera_project(float vx, float vy, float vz,
                   float *sx, float *sy, float *oow, float *ooz);

#endif
