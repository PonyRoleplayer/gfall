/*
 * The carried torch in the fog table, modelled on the host: docs/torch.md.
 * Not built by make; run it to see the numbers the note quotes:
 *
 *   gcc -std=gnu90 -O2 -Wall -o build/torch-fog-model tools/torch-fog-model.c -lm
 *   build/torch-fog-model
 */
#include <math.h>
#include <stdio.h>

#define N 64
#define FOG_NEAR 275.0f   /* min(DF_FOG_NEAR 280, far / 4) at the default far 1400 */
#define FOG_FAR 1100.0f   /* df_fog_far(DF_FAR 1400) */
#define AMB 112.0f        /* light.c's dungeon ambient */
#define LIGHT_GAIN 1.5f   /* light.c's falloff gain */

static float w_of(int i) { return (float)(8u << (i >> 2)) / (float)(8 - (i & 3)); }

/* The place's own fog: clear to FOG_NEAR, solid at FOG_FAR (glide.c fog_upload). */
static float dist_fog(float w)
{
    float d = (w - FOG_NEAR) / (FOG_FAR - FOG_NEAR);
    return d < 0 ? 0 : (d > 1 ? 1 : d);
}

/* light.c's falloff, cosine 1. */
static float falloff(float dr)
{
    float a;
    if (dr >= 1.0f) return 0.0f;
    a = 1.0f - dr;
    a = LIGHT_GAIN * a * a;
    return a > 1.0f ? 1.0f : a;
}

/* The brightness a lit wall should have at depth w with the torch: ambient raised by the torch, fogged as today. */
static float ideal(float w, float gain, float reach)
{
    return AMB * (1.0f + (gain - 1.0f) * falloff(w / reach)) * (1.0f - dist_fog(w));
}

static void build(unsigned char *t, int torch, float gain, float reach)
{
    int i;
    for (i = 0; i < N; i++) {
        float w = w_of(i), keep;
        keep = (1.0f - dist_fog(w));
        if (torch) {
            /* What the fog keeps of A_t = gain * AMB: today's share, times (1 + (g-1) T) / g. */
            keep *= (1.0f + (gain - 1.0f) * falloff(w / reach)) / gain;
        }
        t[i] = (unsigned char)(255.0f * (1.0f - keep) + 0.5f);
    }
}

/* The card: blend between the two entries w falls between. */
static float card_fog(const unsigned char *t, float w)
{
    int i;
    if (w <= w_of(0)) return t[0] / 255.0f;
    for (i = 0; i < N - 1; i++) {
        if (w < w_of(i + 1)) {
            float f = (w - w_of(i)) / (w_of(i + 1) - w_of(i));
            return (t[i] + (t[i + 1] - t[i]) * f) / 255.0f;
        }
    }
    return t[N - 1] / 255.0f;
}

int main(void)
{
    static const float dists[] = {4, 16, 32, 64, 100, 150, 200, 250, 300, 320, 400, 600, 800, 1000};
    unsigned char today[N], torch[N];
    float gain = 2.0f, reach = 320.0f, at = AMB * gain;
    float worst_far = 0, worst_table = 0, worst_at = 0, d;
    int k, entries = 0, i;

    build(today, 0, gain, reach);
    build(torch, 1, gain, reach);
    for (i = 0; i < N; i++) {
        entries += w_of(i) <= reach;
    }
    printf("torch: gain %.2f (ambient %0.f -> %.0f), reach %.0f; %d of 64 entries inside the reach\n",
           gain, AMB, at, reach, entries);
    printf("%8s %10s %10s %10s %8s\n", "depth", "today", "torch", "ideal", "ratio");
    for (k = 0; k < (int)(sizeof(dists) / sizeof(dists[0])); k++) {
        float w = dists[k];
        float a = AMB * (1.0f - card_fog(today, w));
        float b = at * (1.0f - card_fog(torch, w));
        printf("%8.0f %10.1f %10.1f %10.1f %8.2f\n", w, a, b, ideal(w, gain, reach), b / (a > 0 ? a : 1));
    }
    for (d = 4.0f; d < 1400.0f; d += 1.0f) {
        float a = AMB * (1.0f - card_fog(today, d));
        float b = at * (1.0f - card_fog(torch, d));
        float e = fabsf(b - ideal(d, gain, reach));
        if (d >= reach && fabsf(b - a) > worst_far) worst_far = fabsf(b - a);
        if (e > worst_table) { worst_table = e; worst_at = d; }
    }
    printf("past the reach, torch vs today: within %.2f of 255 (a wall as it is now)\n", worst_far);
    printf("the card's 8-bit table and blend vs the ideal curve: within %.2f of 255, worst at depth %.0f\n", worst_table, worst_at);
    /* Depth, not distance: a wall at the screen's edge (37.5 degrees) is lit as if nearer. */
    {
        float r = 200.0f, edge = r * cosf(37.5f * 3.14159265f / 180.0f);
        printf("a wall 200 away: in the middle %.1f, at the edge of a 75-degree view %.1f (as if %.0f away)\n",
               ideal(r, gain, reach), ideal(edge, gain, reach), edge);
    }
    /* A lit sprite, light 1.0: its tint would clip at 255 under A_t, then the fog halves it far away. */
    {
        float lit_today = AMB * 2.0f, lit_torch = at * 2.0f > 255.0f ? 255.0f : at * 2.0f;
        printf("a fully lit sprite past the reach: today %.0f, under the torch's table %.0f (clipped tint)\n",
               lit_today, lit_torch * AMB / at);
    }
    /* Colour: one fog alpha scales r, g and b alike. A warm torch kept at its colour near is warm far too. */
    {
        float tr = 1.0f, tg = 0.85f, tb = 0.65f, lum = 0.30f * tr + 0.59f * tg + 0.11f * tb;
        float s = AMB / (at * lum);
        printf("a warm torch (1, .85, .65): far it leaves %.0f %.0f %.0f where today is %.0f %.0f %.0f\n",
               at * tr * s, at * tg * s, at * tb * s, AMB, AMB, AMB);
        tg = 0.92f; tb = 0.80f; lum = 0.30f * tr + 0.59f * tg + 0.11f * tb; s = AMB / (at * lum);
        printf("a mild torch (1, .92, .80): far it leaves %.0f %.0f %.0f\n", at * tr * s, at * tg * s, at * tb * s);
    }
    return 0;
}
