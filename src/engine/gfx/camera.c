#include "engine/gfx/camera.h"
#include "engine/core/df.h"

#define PITCH_LIMIT 1.55334303f
/* 75 degrees across 640. 320 / tan(37.5 deg). */
#define FOV_DEFAULT 75.0f
#define FOCAL_DEFAULT 417.042f

static float g_fov = FOV_DEFAULT;
static float g_focal = FOCAL_DEFAULT;

void camera_set_fov(float degrees)
{
    float half;
    float s;
    float c;

    if (degrees < 45.0f) {
        degrees = 45.0f;
    }
    if (degrees > 120.0f) {
        degrees = 120.0f;
    }
    half = degrees * (DF_TAU / 720.0f);
    s = df_sin(half);
    c = df_cos(half);
    if (c < 0.05f) {
        c = 0.05f;
    }
    if (s < 0.05f) {
        s = 0.05f;
    }
    g_fov = degrees;
    g_focal = (df_view_cx()) * (c / s);
}

float camera_fov(void)
{
    return g_fov;
}

float camera_focal(void)
{
    return g_focal;
}

void camera_set(Camera *cam, float x, float y, float z, float yaw, float pitch)
{
    cam->x = x;
    cam->y = y;
    cam->z = z;
    cam->yaw = df_wrap_tau(yaw);
    if (pitch > PITCH_LIMIT) {
        pitch = PITCH_LIMIT;
    }
    if (pitch < -PITCH_LIMIT) {
        pitch = -PITCH_LIMIT;
    }
    cam->pitch = pitch;
}

void camera_basis(const Camera *cam, Basis *basis)
{
    float sy;
    float cy;

    sy = df_sin(cam->yaw);
    cy = df_cos(cam->yaw);
    /* yaw 0: forward (0, 0, 1), right (1, 0, 0). */
    basis->fx = sy;
    basis->fy = 0.0f;
    basis->fz = cy;
    basis->rx = cy;
    basis->ry = 0.0f;
    basis->rz = -sy;
    basis->sp = df_sin(cam->pitch);
    basis->cp = df_cos(cam->pitch);
    basis->cr = 1.0f;
    basis->sr = 0.0f;
}

void camera_roll(Basis *basis, float radians)
{
    if (radians == 0.0f) {
        basis->cr = 1.0f;
        basis->sr = 0.0f;
        return;
    }
    basis->cr = df_cos(radians);
    basis->sr = df_sin(radians);
}

void camera_rows(const Basis *basis, float rows[9])
{
    int c;

    rows[0] = basis->rx;
    rows[1] = 0.0f;
    rows[2] = basis->rz;
    rows[3] = -basis->sp * basis->fx;
    rows[4] = basis->cp;
    rows[5] = -basis->sp * basis->fz;
    rows[6] = basis->cp * basis->fx;
    rows[7] = basis->sp;
    rows[8] = basis->cp * basis->fz;
    /* The roll mixes the right and up rows, column by column: camera_turn on each. */
    for (c = 0; c < 3; c++) {
        camera_turn(basis, &rows[c], &rows[3 + c]);
    }
}

void camera_view(const Camera *cam, const Basis *basis,
                 float wx, float wy, float wz,
                 float *vx, float *vy, float *vz)
{
    float dx;
    float dy;
    float dz;
    float x1;
    float z1;

    dx = wx - cam->x;
    dy = wy - cam->y;
    dz = wz - cam->z;
    x1 = dx * basis->rx + dz * basis->rz;
    z1 = dx * basis->fx + dz * basis->fz;
    *vx = x1;
    *vy = dy * basis->cp - z1 * basis->sp;
    *vz = dy * basis->sp + z1 * basis->cp;
    /* The roll last, so a model's corners (modelview_build) and a flat's centre turn alike. */
    camera_turn(basis, vx, vy);
}

int camera_project(float vx, float vy, float vz,
                   float *sx, float *sy, float *oow, float *ooz)
{
    float w;

    if (vz < DF_NEAR) {
        return 0;
    }
    w = 1.0f / vz;
    *oow = w;
    /*
     * The Z-buffer fallback compares ooz. vz is never nearer than
     * DF_NEAR, so scaling by it uses the whole 16 bits: 65535 at the
     * near plane. 65535 / z left three quarters of the range unused.
     * The default W-buffer reads oow instead. See docs/glide.md.
     */
    *ooz = (65535.0f * DF_NEAR) * w;
    *sx = df_view_cx() + vx * g_focal * w;
    *sy = df_view_cy() + vy * g_focal * w;
    return 1;
}
