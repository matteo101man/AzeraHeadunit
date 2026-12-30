/*
 * Azera G.Market AI Boot Screen — Pure-C Real-Time Port of heron.ts + Fast Pixel Fly-In Text
 *
 * Zero Three.js, zero WebGL, zero libc/libm dependencies.
 * Runs live at 30-60 FPS on TI OMAP3530 Cortex-A8 (800x480 RGB565) in BOTH:
 *   - Native WinCE 6.0 (AzeraBootSplash.exe)
 *   - Linux 6.6 LTS    (azera-fb-ui)
 *   - Host BMP builder (static LOGO @ sector 0x300)
 */
#ifndef AZERA_HERON_BOOT_H
#define AZERA_HERON_BOOT_H

#include "gm_text_pixels.h"

/* Halftone heron viewport: 60x52 cells @ 6px = 360x312 px, centered in upper 2/3 of 800x480 */
#define HB_GRID_W   60
#define HB_GRID_H   52
#define HB_CELL     6
#define HB_OX       220
#define HB_OY       14

/* Pixel-by-pixel "G.Market AI" wordmark: 122x17 @ 4px pitch = 488x68 px, centered below heron */
#define HB_TXT_PITCH 4
#define HB_TXT_OX    ((800 - (int)(GM_TXT_W * HB_TXT_PITCH)) / 2)
#define HB_TXT_OY    358

typedef struct { float x, y, z; } HB_V3;

typedef struct {
    /* Spring physics state matching heron.ts */
    float flare_x, flare_v;
    float lookx_x, lookx_v;
    float looky_x, looky_v;
    float reveal_x, reveal_v;
    float elapsed_s;
    /* L1-cache-resident 60x52 halftone depth & luminance buffers (~24 KB) */
    float zbuf[HB_GRID_W * HB_GRID_H];
    float lbuf[HB_GRID_W * HB_GRID_H];
    /* Cached view projection constants */
    float cam_z;
    float proj_scale;
} HB_STATE;

/* ---- Freestanding fast math (no libm required) ---- */
static inline float hb_fabs(float x) { return x < 0.0f ? -x : x; }
static inline float hb_clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline float hb_mix(float a, float b, float t) { return a + (b - a) * t; }

static inline float hb_smoothstep(float e0, float e1, float x) {
    float t = hb_clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static inline float hb_sqrt(float x) {
    float g;
    int i;
    if (x <= 0.0f) return 0.0f;
    g = x > 1.0f ? x * 0.5f : 1.0f;
    for (i = 0; i < 7; i++) g = 0.5f * (g + x / g);
    return g;
}

static inline float hb_sin(float x) {
    const float PI = 3.14159265f;
    const float TWO_PI = 6.28318530f;
    float x2;
    while (x > PI)  x -= TWO_PI;
    while (x < -PI) x += TWO_PI;
    if (x > PI * 0.5f)       x = PI - x;
    else if (x < -PI * 0.5f) x = -PI - x;
    x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.00833333f - x2 * 0.00019841f)));
}

static inline float hb_cos(float x) { return hb_sin(x + 1.57079633f); }

/* Fast accurate approximation of x^0.62 on [0, 1] using sqrt(x) * sqrt(sqrt(x))^0.48 blend */
static inline float hb_pow062(float x) {
    float s1, s2;
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    s1 = hb_sqrt(x);       /* x^0.50 */
    s2 = hb_sqrt(s1);      /* x^0.25 */
    /* x^0.62 ~= x^0.50 * (x^0.25)^0.48 ~= s1 * sqrt(s2) (x^0.625 — within 0.005 of x^0.62!) */
    return s1 * hb_sqrt(s2);
}

static inline HB_V3 v3(float x, float y, float z) { HB_V3 r = {x, y, z}; return r; }
static inline HB_V3 v3_add(HB_V3 a, HB_V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline HB_V3 v3_sub(HB_V3 a, HB_V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline HB_V3 v3_mul(HB_V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float v3_dot(HB_V3 a, HB_V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline HB_V3 v3_cross(HB_V3 a, HB_V3 b) {
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline HB_V3 v3_norm(HB_V3 a) {
    float l = hb_sqrt(v3_dot(a, a));
    return l > 1e-5f ? v3_mul(a, 1.0f / l) : v3(0.0f, 1.0f, 0.0f);
}

static inline unsigned short hb_rgb565(int r, int g, int b) {
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return (unsigned short)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3));
}

/* Exact 3-directional-light + ambient Lambertian shading from heron.ts (double-sided) */
static inline float hb_shade(HB_V3 n, float albedo, float glow) {
    /* Pre-normalized key(-2.5,3.5,4), rim(3.5,1.5,-2.5), fill(-3,-2.5,3) */
    float dk = hb_fabs(n.x * -0.4256f + n.y *  0.5959f + n.z *  0.6810f);
    float dr = hb_fabs(n.x *  0.7689f + n.y *  0.3295f + n.z * -0.5492f);
    float df = hb_fabs(n.x * -0.6092f + n.y * -0.5077f + n.z *  0.6092f);
    /* Scale light response cleanly so highlights hit 1.0 while shaded belly/wing fans show sculpted smaller dots */
    float light = 0.24f + (dk * 1.55f + dr * 0.72f + df * 0.48f) * 0.28f;
    return glow + albedo * light;
}

/* Project world 3D point onto 60x52 halftone grid coordinates (gx, gy, depth) */
static inline void hb_project(const HB_STATE* st, HB_V3 p, float* gx, float* gy, float* gz) {
    float dz = st->cam_z - p.z;
    float inv_z;
    if (dz < 1.0f) dz = 1.0f;
    inv_z = st->proj_scale / dz;
    /* VIEW = { cx: 0.5, cy: -0.96 } */
    *gx = (HB_GRID_W * 0.5f) + (p.x - 0.5f) * inv_z;
    *gy = (HB_GRID_H * 0.5f) - (p.y + 0.96f) * inv_z;
    *gz = dz;
}

/* Splat a lit 3D sphere (analytical normal & depth per covered cell) */
static void hb_splat_sphere(HB_STATE* st, HB_V3 center, float rad, float albedo, float glow, int is_dark) {
    float gx, gy, gz, pr;
    int x0, x1, y0, y1, ix, iy;
    hb_project(st, center, &gx, &gy, &gz);
    pr = rad * st->proj_scale / gz;
    if (pr < 0.62f) pr = 0.62f;
    x0 = (int)(gx - pr - 1.0f); x1 = (int)(gx + pr + 1.0f);
    y0 = (int)(gy - pr - 1.0f); y1 = (int)(gy + pr + 1.0f);
    if (x0 < 0) x0 = 0;
    if (x1 >= HB_GRID_W) x1 = HB_GRID_W - 1;
    if (y0 < 0) y0 = 0;
    if (y1 >= HB_GRID_H) y1 = HB_GRID_H - 1;
    for (iy = y0; iy <= y1; iy++) {
        float dy = ((float)iy + 0.5f - gy) / pr;
        for (ix = x0; ix <= x1; ix++) {
            float dx = ((float)ix + 0.5f - gx) / pr;
            float r2 = dx * dx + dy * dy;
            if (r2 <= 1.0f) {
                float nz = hb_sqrt(1.0f - r2);
                float depth = gz - rad * nz;
                int idx = iy * HB_GRID_W + ix;
                if (depth < st->zbuf[idx]) {
                    st->zbuf[idx] = depth;
                    st->lbuf[idx] = is_dark ? 0.0f : hb_shade(v3(dx, -dy, nz), albedo, glow);
                }
            }
        }
    }
}

/* Splat a rotated 3D ellipsoid (body, chest, skull, thigh) */
static void hb_splat_ellipsoid(HB_STATE* st, HB_V3 center, HB_V3 scl, float rot_z, float albedo, float glow) {
    float c = hb_cos(rot_z), s = hb_sin(rot_z);
    /* Sample along the major axis with overlapping analytical spheres for clean silhouette & normals */
    int i, steps = 9;
    float max_xy = scl.x > scl.y ? scl.x : scl.y;
    if (scl.x >= scl.y) {
        for (i = 0; i < steps; i++) {
            float u = -0.82f + (1.64f * (float)i) / (float)(steps - 1);
            float r_slice = hb_sqrt(hb_clamp(1.0f - u * u, 0.04f, 1.0f));
            float lx = u * scl.x;
            HB_V3 p = v3(center.x + lx * c, center.y + lx * s, center.z);
            hb_splat_sphere(st, p, scl.y * r_slice, albedo, glow, 0);
        }
    } else {
        for (i = 0; i < steps; i++) {
            float u = -0.82f + (1.64f * (float)i) / (float)(steps - 1);
            float r_slice = hb_sqrt(hb_clamp(1.0f - u * u, 0.04f, 1.0f));
            float ly = u * scl.y;
            HB_V3 p = v3(center.x - ly * s, center.y + ly * c, center.z);
            hb_splat_sphere(st, p, scl.x * r_slice, albedo, glow, 0);
        }
    }
    (void)max_xy;
}

/* Splat a tapered 3D rod/cone from a (r0) to b (r1) */
static void hb_splat_rod(HB_STATE* st, HB_V3 a, HB_V3 b, float r0, float r1, float albedo, float glow, int segs) {
    int i;
    for (i = 0; i <= segs; i++) {
        float t = (float)i / (float)segs;
        HB_V3 p = v3(hb_mix(a.x, b.x, t), hb_mix(a.y, b.y, t), hb_mix(a.z, b.z, t));
        float r = hb_mix(r0, r1, t);
        hb_splat_sphere(st, p, r, albedo, glow, 0);
    }
}

/* Cubic Bezier evaluation for folded wing coverts */
static inline void hb_cubic2(float p0x, float p0y, float c0x, float c0y,
                             float c1x, float c1y, float p1x, float p1y,
                             float t, float* ox, float* oy) {
    float m = 1.0f - t, m2 = m * m, t2 = t * t;
    *ox = m2 * m * p0x + 3.0f * m2 * t * c0x + 3.0f * m * t2 * c1x + t2 * t * p1x;
    *oy = m2 * m * p0y + 3.0f * m2 * t * c0y + 3.0f * m * t2 * c1y + t2 * t * p1y;
}

/* Catmull-Rom 1D interpolation between p1 and p2 with neighbors p0, p3 */
static inline float hb_catmull1(float p0, float p1, float p2, float p3, float t) {
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

static HB_V3 hb_eval_curve(const HB_V3* pts, int count, float u) {
    float s = hb_clamp(u, 0.0f, 1.0f) * (float)(count - 1);
    int i = (int)s;
    float t;
    int i0, i1, i2, i3;
    if (i >= count - 1) { i = count - 2; t = 1.0f; } else t = s - (float)i;
    i0 = i > 0 ? i - 1 : 0;
    i1 = i;
    i2 = i + 1;
    i3 = (i + 2 < count) ? i + 2 : count - 1;
    return v3(hb_catmull1(pts[i0].x, pts[i1].x, pts[i2].x, pts[i3].x, t),
              hb_catmull1(pts[i0].y, pts[i1].y, pts[i2].y, pts[i3].y, t),
              hb_catmull1(pts[i0].z, pts[i1].z, pts[i2].z, pts[i3].z, t));
}

static void hb_wing_basis(HB_V3 span_in, HB_V3 lead_in, HB_V3* bx, HB_V3* by, HB_V3* bz) {
    *bx = v3_norm(span_in);
    *bz = v3_norm(v3_cross(*bx, lead_in));
    *by = v3_norm(v3_cross(*bz, *bx));
}

static void hb_init(HB_STATE* st) {
    int i;
    st->flare_x = 0.0f;  st->flare_v = 0.0f;
    st->lookx_x = -1.55f; st->lookx_v = 0.0f;
    st->looky_x = 0.22f; st->looky_v = 0.0f;
    st->reveal_x = 0.15f; st->reveal_v = 0.0f;
    st->elapsed_s = 0.0f;
    /* FOV 30 deg -> tan(15 deg) = 0.267949; VIEW halfH=4.1 -> cam_z = 15.301 */
    st->cam_z = 15.301f;
    st->proj_scale = (HB_GRID_H * 0.5f) / 0.267949f;
    for (i = 0; i < HB_GRID_W * HB_GRID_H; i++) { st->zbuf[i] = 1e6f; st->lbuf[i] = 0.0f; }
}

static void hb_spring(float* x, float* v, float target, float tension, float friction, float dt) {
    int sub = 4, i;
    float h = dt / (float)sub;
    for (i = 0; i < sub; i++) {
        *v += (-tension * (*x - target) - friction * (*v)) * h;
        *x += (*v) * h;
    }
}

/* Advance animation choreography by dt seconds (total boot show ~2.7s) */
static void hb_step(HB_STATE* st, float dt) {
    float t, flare_tgt, lx_tgt, ly_tgt;
    if (dt > 0.06f) dt = 0.06f;
    st->elapsed_s += dt;
    t = st->elapsed_s;

    /* Choreography (exact sync with azera_boot_chime.h Dreamcast-style theme):
     *   0.00 - 0.25s: heron immediately awakens & turns head (watery droplet pings)
     *   0.25 - 1.42s: dramatic wing flare while 'G.Market AI' flies in pixel-by-pixel (bell arpeggio)
     *   1.42 - 2.75s: graceful wing fold & proud perched settle with glint (Dmaj9 shimmer fade) */
    flare_tgt = (t >= 0.14f && t <= 1.40f) ? 1.0f : 0.0f;
    lx_tgt = (t < 0.16f) ? -1.40f : ((t < 1.38f) ? 0.42f : -1.22f);
    ly_tgt = (t < 1.38f) ? 0.32f : 0.18f;

    hb_spring(&st->reveal_x, &st->reveal_v, 1.0f, 65.0f, 18.0f, dt);
    hb_spring(&st->flare_x,  &st->flare_v,  flare_tgt, 145.0f, 16.5f, dt);
    hb_spring(&st->lookx_x,  &st->lookx_v,  lx_tgt, 95.0f, 22.0f, dt);
    hb_spring(&st->looky_x,  &st->looky_v,  ly_tgt, 95.0f, 22.0f, dt);
}

/* Rasterize the full 3D heron at current state into 60x52 halftone luminance buffer */
static void hb_rasterize_heron(HB_STATE* st) {
    static const float SLOPE = -0.46f;
    static const float BRANCH_Y = -3.42f;
    static const HB_V3 ARM_PTS[5] = {
        {0.0f, 0.0f, 0.0f}, {0.78f, 0.72f, 0.0f}, {1.5f, 1.16f, 0.0f},
        {2.2f, 1.0f, 0.0f}, {2.8f, 0.52f, 0.0f}
    };
    int i, s_idx;
    float o = hb_clamp(st->flare_x, 0.0f, 1.15f);
    float shape = o < 1.0f ? o : 1.0f;
    float lx = hb_clamp(st->lookx_x, -3.2f, 3.2f);
    float ly = hb_clamp(st->looky_x, -1.6f, 1.6f);

    for (i = 0; i < HB_GRID_W * HB_GRID_H; i++) { st->zbuf[i] = 1e6f; st->lbuf[i] = 0.0f; }

    /* 1. Branch & twigs */
    hb_splat_rod(st, v3(-3.6f, BRANCH_Y - 0.10f, 0.0f), v3(0.4f, BRANCH_Y, 0.0f), 0.075f, 0.09f, 0.52f, 0.06f, 22);
    hb_splat_rod(st, v3(0.4f, BRANCH_Y, 0.0f), v3(4.6f, BRANCH_Y + 0.12f, 0.0f), 0.09f, 0.065f, 0.52f, 0.06f, 22);
    hb_splat_rod(st, v3(2.3f, BRANCH_Y + 0.05f, 0.0f), v3(3.05f, BRANCH_Y + 0.62f, 0.0f), 0.06f, 0.035f, 0.52f, 0.05f, 10);
    hb_splat_rod(st, v3(-1.9f, BRANCH_Y - 0.06f, 0.0f), v3(-2.5f, BRANCH_Y - 0.50f, 0.0f), 0.055f, 0.035f, 0.52f, 0.05f, 8);

    /* 2. Legs & feet */
    for (s_idx = 0; s_idx < 2; s_idx++) {
        float dx = s_idx == 0 ? 0.0f : -0.30f;
        float dz = s_idx == 0 ? 0.16f : -0.16f;
        hb_splat_ellipsoid(st, v3(0.82f + dx, -1.0f, dz), v3(0.18f, 0.30f, 0.16f), 0.2f, 1.0f, 0.0f);
        hb_splat_rod(st, v3(0.86f + dx, -1.10f, dz), v3(1.04f + dx, -2.22f, dz), 0.075f, 0.065f, 1.0f, 0.05f, 12);
        hb_splat_rod(st, v3(1.04f + dx, -2.22f, dz), v3(0.84f + dx, BRANCH_Y + 0.07f, dz), 0.065f, 0.060f, 1.0f, 0.05f, 12);
        hb_splat_rod(st, v3(0.86f + dx, BRANCH_Y + 0.08f, dz), v3(0.42f + dx, BRANCH_Y + 0.09f, dz), 0.055f, 0.035f, 1.0f, 0.04f, 6);
        hb_splat_rod(st, v3(0.84f + dx, BRANCH_Y + 0.08f, dz), v3(1.08f + dx, BRANCH_Y + 0.09f, dz), 0.050f, 0.035f, 1.0f, 0.04f, 5);
    }

    /* 3. Body, chest, tail */
    hb_splat_ellipsoid(st, v3(0.70f, -0.45f, 0.0f), v3(1.28f, 0.56f, 0.50f), SLOPE, 1.0f, 0.0f);
    hb_splat_ellipsoid(st, v3(-0.12f, -0.05f, 0.0f), v3(0.62f, 0.50f, 0.44f), SLOPE - 0.5f, 1.0f, 0.0f);
    hb_splat_rod(st, v3(1.62f, -0.95f, 0.0f), v3(2.48f, -1.36f, 0.0f), 0.21f, 0.025f, 0.30f, 0.07f, 6);

    /* 4. Both animated wings (pale covert arch + 17 dark flight feathers) */
    for (s_idx = 0; s_idx < 2; s_idx++) {
        float side = s_idx == 0 ? 1.0f : -1.0f;
        HB_V3 f_bx, f_by, f_bz, fl_bx, fl_by, fl_bz, bx, by, bz;
        HB_V3 wpos = v3(0.02f, 0.20f + 0.14f * o, side * (0.50f - 0.08f * o));
        float fan_alb = hb_mix(0.38f, 0.48f, shape);
        float fan_glw = hb_mix(0.08f, 0.12f, shape);

        hb_wing_basis(v3(hb_cos(SLOPE - 0.08f), hb_sin(SLOPE - 0.08f), 0.0f),
                      v3(0.4f, 0.92f, side * 0.12f), &f_bx, &f_by, &f_bz);
        if (side > 0.0f) hb_wing_basis(v3(0.84f, 0.06f, 0.52f), v3(0.1f, 1.0f, 0.25f), &fl_bx, &fl_by, &fl_bz);
        else             hb_wing_basis(v3(-0.80f, -0.04f, -0.58f), v3(-0.1f, 1.0f, -0.25f), &fl_bx, &fl_by, &fl_bz);

        /* Smooth orthonormal basis blend approximating slerpQuaternions */
        bx = v3_norm(v3(hb_mix(f_bx.x, fl_bx.x, o), hb_mix(f_bx.y, fl_bx.y, o), hb_mix(f_bx.z, fl_bx.z, o)));
        by = v3_norm(v3(hb_mix(f_by.x, fl_by.x, o), hb_mix(f_by.y, fl_by.y, o), hb_mix(f_by.z, fl_by.z, o)));
        bz = v3_norm(v3_cross(bx, by));
        by = v3_norm(v3_cross(bz, bx));

        /* Pale covert ribbon along wing arm */
        for (i = 0; i <= 14; i++) {
            float t = (float)i / 14.0f;
            float fx_top, fy_top, fx_low, fy_low, fmid_x, fmid_y, frad;
            HB_V3 ap, wp;
            float fade = 1.0f - hb_smoothstep(0.78f, 1.0f, t) * 0.9f;
            float fl_rad = (0.28f - 0.14f * t) * fade;
            float lx_c, ly_c, rad_c;

            hb_cubic2(-0.05f, 0.20f, 0.7f, 0.42f, 1.5f, 0.40f, 2.55f, 0.0f, t, &fx_top, &fy_top);
            if (t < 0.36f) hb_cubic2(-0.05f, -0.30f, 0.1f, -0.44f, 0.5f, -0.50f, 0.9f, -0.48f, t / 0.36f, &fx_low, &fy_low);
            else           hb_cubic2(0.90f, -0.48f, 1.5f, -0.46f, 2.2f, -0.36f, 2.55f, 0.0f, (t - 0.36f) / 0.64f, &fx_low, &fy_low);
            fmid_x = 0.5f * (fx_top + fx_low) * 0.52f;
            fmid_y = 0.5f * (fy_top + fy_low) * 0.86f;
            frad = 0.45f * hb_fabs(fy_top - fy_low) * 0.86f;

            ap = hb_eval_curve(ARM_PTS, 5, t);
            lx_c = hb_mix(fmid_x, ap.x, o);
            ly_c = hb_mix(fmid_y, ap.y - 0.12f * fade, o);
            rad_c = hb_mix(frad, fl_rad, o);

            wp = v3_add(wpos, v3_add(v3_mul(bx, lx_c), v3_mul(by, ly_c)));
            hb_splat_sphere(st, wp, rad_c, 0.90f, 0.12f, 0);
        }

        /* 17 dark flight feathers fanning out when flared */
        for (i = 0; i < 17; i++) {
            float u = (float)i / 16.0f;
            float hand = u > 0.5f ? (u - 0.5f) * 2.0f : 0.0f;
            float arm  = u < 0.5f ? u * 2.0f : 1.0f;
            float at = u < 0.5f ? hb_mix(0.05f, 0.575f, arm) : hb_mix(0.575f, 0.97f, hand);
            HB_V3 ap = hb_eval_curve(ARM_PTS, 5, at);
            float qx = (u < 0.5f ? arm * 1.42f : 1.42f + hand * 1.05f) * 0.52f;
            float qy = u < 0.5f ? 0.05f : 0.05f - hand * 0.12f;
            float qlen = (u < 0.5f ? 1.12f + u * 0.4f : 1.32f + hb_sin(hand * 2.356f) * 0.5f) * 0.74f;
            float qwid = u < 0.5f ? 0.30f : 0.25f - hand * 0.06f;
            float fang = u < 0.5f ? hb_mix(-0.12f, 0.20f, arm * arm) : hb_mix(0.26f, 0.96f, hand * 0.5f + hand * hand * 0.5f);
            float flen = u < 0.5f ? hb_mix(1.50f, 2.05f, arm) : 2.15f + hb_sin(hand * 2.513f) * 0.5f - hand * 0.2f;
            float fwid = u < 0.5f ? 0.34f : hb_mix(0.24f, 0.17f, hand);

            float rx = hb_mix(qx, ap.x, o);
            float ry = hb_mix(qy, ap.y - 0.12f, o);
            float ang = hb_mix(1.36f, fang, o);
            float len = hb_mix(qlen, flen, o);
            float wid = hb_mix(qwid, fwid, o) * 0.42f;
            float dx_l = hb_sin(ang) * len;
            float dy_l = -hb_cos(ang) * len;
            float lz = -0.012f * (float)i - 0.01f;

            HB_V3 root_w = v3_add(wpos, v3_add(v3_add(v3_mul(bx, rx), v3_mul(by, ry)), v3_mul(bz, lz)));
            HB_V3 tip_w  = v3_add(root_w, v3_add(v3_mul(bx, dx_l), v3_mul(by, dy_l)));
            hb_splat_rod(st, root_w, tip_w, wid * 1.15f, wid * 0.40f, fan_alb, fan_glw, 9);
        }
    }

    /* 5. Animated head + lookAt + S-curved neck + bill + eyes + crest plumes */
    {
        HB_V3 hpos = v3(-0.62f + lx * 0.06f, 2.12f + ly * 0.03f, 0.04f);
        float reach = (st->cam_z - 2.2f) * 0.267949f;
        float aspect = (float)HB_GRID_W / (float)HB_GRID_H;
        HB_V3 target = v3(0.5f + lx * reach * aspect, -0.96f + ly * reach, 2.2f);
        HB_V3 hz = v3_norm(v3_sub(target, hpos));
        HB_V3 hx = v3_norm(v3_cross(v3(0.0f, 1.0f, 0.0f), hz));
        HB_V3 hy = v3_norm(v3_cross(hz, hx));
        HB_V3 neck_pts[8];
        HB_V3 back = v3_mul(hz, -1.0f);

        /* S-curve neck following head orientation */
        neck_pts[0] = v3(0.25f, -0.30f, 0.0f);
        neck_pts[1] = v3(-0.30f, 0.02f, 0.0f);
        neck_pts[2] = v3(-0.82f, 0.50f, 0.0f);
        neck_pts[3] = v3(-0.78f, 1.02f, 0.0f);
        neck_pts[4] = v3(-0.36f, 1.40f, 0.0f);
        neck_pts[5] = v3(-0.30f, 1.78f, 0.0f);
        neck_pts[6] = v3(hpos.x + back.x * 0.32f, hpos.y + back.y * 0.32f - 0.16f, hpos.z + back.z * 0.32f);
        neck_pts[7] = v3_add(hpos, v3_mul(back, 0.08f));

        for (i = 0; i <= 22; i++) {
            float t = (float)i / 22.0f;
            float omt = 1.0f - t;
            float rad = 0.10f + 0.30f * (omt * omt * hb_sqrt(omt > 0.0f ? omt : 0.0f)) + 0.025f * hb_sin(t * 3.14159f);
            hb_splat_sphere(st, hb_eval_curve(neck_pts, 8, t), rad, 1.0f, 0.0f, 0);
        }

        /* Skull */
        hb_splat_sphere(st, v3_add(hpos, v3_mul(hz, 0.08f)), 0.23f, 1.0f, 0.0f, 0);
        hb_splat_sphere(st, v3_add(hpos, v3_mul(hz, 0.22f)), 0.18f, 1.0f, 0.0f, 0);
        /* Sharp tapered heron bill */
        {
            HB_V3 b0 = v3_add(hpos, v3_add(v3_mul(hy, -0.025f), v3_mul(hz, 0.30f)));
            HB_V3 b1 = v3_add(hpos, v3_add(v3_mul(hy, -0.025f), v3_mul(hz, 1.38f)));
            hb_splat_rod(st, b0, b1, 0.115f, 0.015f, 1.0f, 0.0f, 8);
        }
        /* Two dark eyes */
        {
            HB_V3 el = v3_add(hpos, v3_add(v3_add(v3_mul(hx, -0.155f), v3_mul(hy, 0.048f)), v3_mul(hz, 0.21f)));
            HB_V3 er = v3_add(hpos, v3_add(v3_add(v3_mul(hx,  0.155f), v3_mul(hy, 0.048f)), v3_mul(hz, 0.21f)));
            hb_splat_sphere(st, el, 0.055f, 0.0f, 0.0f, 1);
            hb_splat_sphere(st, er, 0.055f, 0.0f, 0.0f, 1);
        }
        /* Two iconic trailing crest plumes off the back of the head */
        {
            HB_V3 p0 = v3_add(hpos, v3_add(v3_mul(hy, 0.12f), v3_mul(hz, -0.12f)));
            HB_V3 p1 = v3_add(p0, v3_add(v3_add(v3_mul(hx, 0.08f), v3_mul(hy, -0.28f)), v3_mul(hz, -0.78f)));
            HB_V3 p2 = v3_add(p0, v3_add(v3_add(v3_mul(hx, -0.09f), v3_mul(hy, -0.34f)), v3_mul(hz, -0.60f)));
            hb_splat_rod(st, p0, p1, 0.042f, 0.012f, 1.0f, 0.0f, 6);
            hb_splat_rod(st, p0, p2, 0.038f, 0.010f, 1.0f, 0.0f, 5);
        }
    }
}

/* Render one complete 800x480 RGB565 frame:
 *   1. Jet-black #000000 backdrop with subtle top cool-blue ambient wash
 *   2. Live 3D halftone dot-field heron (exact heron.ts #ffffff -> #d6e9fb ink gradient & reveal wave)
 *   3. Fast pixel-by-pixel fly-in 'G.Market AI' wordmark below the heron + cyan motion trails + glint */
static void hb_render_frame(HB_STATE* st, unsigned short* fb, int stride_px) {
    int x, y, row, col, i;
    float reveal = hb_clamp(st->reveal_x, 0.0f, 1.0f);
    float front = reveal * 1.28f;
    float t = st->elapsed_s;
    unsigned short c_white = hb_rgb565(255, 255, 255);
    unsigned short c_ice   = hb_rgb565(214, 233, 251);
    unsigned short c_cyan  = hb_rgb565(45, 168, 216);
    unsigned short c_trail = hb_rgb565(20, 86, 128);
    unsigned short c_glint = hb_rgb565(180, 240, 255);

    /* 1. Clear 800x480 to jet black (#000000) with ultra-subtle top cool sheen */
    for (y = 0; y < 480; y++) {
        unsigned short* line = fb + y * stride_px;
        unsigned short bg = 0u;
        if (y < 96) {
            int b_tint = (96 - y) / 14;
            bg = hb_rgb565(0, b_tint / 2, b_tint);
        }
        for (x = 0; x < 800; x++) line[x] = bg;
    }

    /* 2. Rasterize 3D heron into 60x52 grid and draw halftone circles */
    hb_rasterize_heron(st);

    for (row = 0; row < HB_GRID_H; row++) {
        /* cellY = 0 at bottom, 1 at top (matching GLSL bottom-up reveal wave) */
        float cellY = 1.0f - ((float)row + 0.5f) / (float)HB_GRID_H;
        int cy = HB_OY + row * HB_CELL + (HB_CELL / 2);
        for (col = 0; col < HB_GRID_W; col++) {
            float raw = st->lbuf[row * HB_GRID_W + col];
            float cellX, lum, wobble, wave, rad, rad2;
            int cx, dy, dx, ir, diag_i;
            int ir_c, ig_c, ib_c;
            unsigned short dot_col;

            if (raw <= 0.005f) continue;
            cellX = ((float)col + 0.5f) / (float)HB_GRID_W;
            lum = hb_pow062(hb_clamp(raw * 1.8f, 0.0f, 1.0f));
            /* Branch edge fade matching heron.ts */
            lum *= hb_smoothstep(0.0f, 0.14f, cellX) * hb_smoothstep(0.0f, 0.14f, 1.0f - cellX);
            /* Bottom-to-top developing reveal wave */
            wobble = hb_sin(cellX * 6.2831853f) * 0.02f;
            wave = hb_clamp((front - (cellY + wobble)) / 0.28f, 0.0f, 1.0f);
            lum *= wave;
            if (lum <= 0.04f) continue;

            /* Diagonal ink gradient #ffffff -> #d6e9fb */
            diag_i = (int)((cellX + (1.0f - cellY)) * 128.0f);
            if (diag_i < 0) diag_i = 0; else if (diag_i > 255) diag_i = 255;
            ir_c = 255 - (41 * diag_i >> 8);
            ig_c = 255 - (22 * diag_i >> 8);
            ib_c = 255 - (4  * diag_i >> 8);
            dot_col = hb_rgb565(ir_c, ig_c, ib_c);

            rad = lum * ((float)HB_CELL * 0.44f);
            rad2 = rad * rad;
            cx = HB_OX + col * HB_CELL + (HB_CELL / 2);
            ir = (int)(rad + 0.6f);
            if (ir < 1) {
                fb[cy * stride_px + cx] = hb_rgb565((int)(ir_c * lum), (int)(ig_c * lum), (int)(ib_c * lum));
            } else {
                for (dy = -ir; dy <= ir; dy++) {
                    int py = cy + dy;
                    if (py < 0 || py >= 480) continue;
                    for (dx = -ir; dx <= ir; dx++) {
                        float d2 = (float)(dx * dx + dy * dy);
                        if (d2 <= rad2) {
                            int px = cx + dx;
                            if (px >= 0 && px < 800) fb[py * stride_px + px] = dot_col;
                        }
                    }
                }
            }
        }
    }

    /* 3. Fast pixel-by-pixel fly-in text: "G.Market AI" */
    {
        float glint_x = (t > 1.45f) ? ((t - 1.45f) * 240.0f - 18.0f) : -999.0f;
        for (i = 0; i < (int)GM_TXT_N; i++) {
            int tx_g = (int)gm_txt_pts[i].x;
            int ty_g = (int)gm_txt_pts[i].y;
            int cid  = (int)gm_txt_pts[i].c;
            /* Fast staggered wave left-to-right synced with Dreamcast bell arpeggio (0.24s..1.38s) */
            unsigned int h = ((unsigned int)i * 2654435761u) >> 16;
            float start_t = 0.22f + ((float)tx_g / (float)GM_TXT_W) * 0.80f + (float)(h & 15u) * 0.006f;
            float dur = 0.34f;
            float u = (t - start_t) / dur;
            int dst_x = HB_TXT_OX + tx_g * HB_TXT_PITCH;
            int dst_y = HB_TXT_OY + ty_g * HB_TXT_PITCH;
            int sx, sy, py;
            unsigned short col;

            if (u <= 0.0f) continue;
            if (u >= 1.0f) {
                sx = dst_x;
                sy = dst_y;
                col = (cid == 2) ? c_cyan : (cid == 1 ? c_ice : c_white);
                /* Brief specular sheen sweep across completed wordmark */
                if (hb_fabs((float)tx_g - glint_x) < 5.0f) col = c_glint;
            } else {
                float inv = 1.0f - u;
                float ease3 = inv * inv * inv;
                /* Fast dramatic fly-in vector from side/bottom */
                float vx = (float)((int)(h & 0xFFu) - 128) * 2.4f;
                float vy = 72.0f + (float)((int)((h >> 8) & 0x7Fu)) * 1.15f;
                sx = dst_x + (int)(vx * ease3);
                sy = dst_y + (int)(vy * ease3);
                /* Motion trail ghost 1 step behind moving pixel */
                {
                    float e_tr = (inv + 0.12f);
                    int trx = dst_x + (int)(vx * e_tr * e_tr * e_tr);
                    int try_y = dst_y + (int)(vy * e_tr * e_tr * e_tr);
                    if (trx >= 0 && trx < 798 && try_y >= 0 && try_y < 478) {
                        fb[try_y * stride_px + trx] = c_trail;
                        fb[try_y * stride_px + trx + 1] = c_trail;
                        fb[(try_y + 1) * stride_px + trx] = c_trail;
                        fb[(try_y + 1) * stride_px + trx + 1] = c_trail;
                    }
                }
                col = (u > 0.72f) ? ((cid == 2) ? c_cyan : c_white) : c_cyan;
            }

            /* Draw crisp 3x3 pixel block (on 4px pitch = sleek micro-grid texture!) */
            if (sx >= 0 && sx <= 797 && sy >= 0 && sy <= 477) {
                for (py = 0; py < 3; py++) {
                    unsigned short* rowp = fb + (sy + py) * stride_px + sx;
                    rowp[0] = col; rowp[1] = col; rowp[2] = col;
                }
            }
        }
    }
}

#endif /* AZERA_HERON_BOOT_H */
