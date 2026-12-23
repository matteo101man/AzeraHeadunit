/* Azera Vision INT8 inference engine (AZD2 static-INT8 YOLOv8n-seg + AZD1 legacy).
 *
 * CRITICAL WinCE 6.0 OMAP3530 safety rules:
 *   1. ZERO NEON instructions (WinCE 6.0 lazily enables VFP only, faulting with
 *      0xC000001D on NEON after a context switch).
 *   2. ZERO libc calls (freestanding C99: self-contained expf/logf/byte copies;
 *      explicit field copies so clang never emits __aeabi_memcpy).
 *   3. STRICT 4-byte alignment on all 32-bit loads (+strict_align on WinCE).
 *   4. ZERO VFPLite float ops inside any AZD2 conv/convT/pool/add/concat loop:
 *      uses pure ARMv7 core integer DSP SIMD (SXTB16 + SMLAD + SMMULR + 256B LUT). */
#include "azera_det.h"

typedef unsigned int   det_u32;
typedef unsigned short det_u16;
typedef unsigned char  det_u8;
typedef int            det_i32;
typedef signed char    det_i8;

/* Legacy AZD1 op codes */
enum {
    DET_OP_CONV = 1,
    DET_OP_DWCONV = 2,
    DET_OP_MAXPOOL3S2P1 = 3,
    DET_OP_AVGPOOL3S2P1 = 4,
    DET_OP_SHUFFLE_SPLIT = 5,
    DET_OP_UPSAMPLE2X = 6,
    DET_OP_CONCAT = 7,
    DET_OP_ADD_RELU = 8
};

/* AZD2 pure static-INT8 YOLOv8-seg op codes */
enum {
    AZD2_OP_CONV = 1,
    AZD2_OP_CONVT2X2 = 2,
    AZD2_OP_MAXPOOL5S1P2 = 3,
    AZD2_OP_UPSAMPLE2X = 4,
    AZD2_OP_SPLIT = 5,
    AZD2_OP_CONCAT = 6,
    AZD2_OP_ADD = 7
};

#define DET_OP_REC_BYTES  44u
#define DET_HDR_BYTES     64u

#define AZD2_HDR_BYTES    96u
#define AZD2_QTBL_BYTES   80u
#define AZD2_OP_REC_BYTES 56u
#define AZD2_WORK_EXTRA   49152u /* 48 KiB: 1-row im2col + BFS/contour workspace */

static det_u32 det_rd32(const det_u8 *p) {
    return (det_u32)p[0] | ((det_u32)p[1] << 8) | ((det_u32)p[2] << 16) | ((det_u32)p[3] << 24);
}
static det_u16 det_rd16(const det_u8 *p) {
    return (det_u16)((det_u32)p[0] | ((det_u32)p[1] << 8));
}
static float det_rdf32(const det_u8 *p) {
    union { det_u32 u; float f; } v;
    v.u = det_rd32(p);
    return v.f;
}

static void det_copy_f32(float *dst, const float *src, int n) {
    int i;
    for (i = 0; i < n; i++) dst[i] = src[i];
}

static void det_copy_i8(det_i8 *dst, const det_i8 *src, int n) {
    int i = 0;
    if ((((unsigned long)(__UINTPTR_TYPE__)dst | (unsigned long)(__UINTPTR_TYPE__)src) & 3u) == 0u) {
        det_u32 *d32 = (det_u32 *)dst;
        const det_u32 *s32 = (const det_u32 *)src;
        int n4 = n >> 2;
        for (i = 0; i < n4; i++) d32[i] = s32[i];
        i = n4 << 2;
    }
    for (; i < n; i++) dst[i] = src[i];
}

static void det_fill_i8(det_i8 *dst, det_i8 val, int n) {
    int i;
    for (i = 0; i < n; i++) dst[i] = val;
}

/* Fast freestanding expf(x): range reduction x = k*ln(2) + r, degree-5 Taylor on |r| <= 0.35. */
static float det_expf(float x) {
    union { float f; det_u32 u; } v;
    int k;
    float r, p;
    if (x < -40.0f) return 0.0f;
    if (x > 40.0f) x = 40.0f;
    k = (int)(x * 1.44269504f + (x >= 0.0f ? 0.5f : -0.5f));
    r = x - (float)k * 0.69314718056f;
    p = 1.0f + r * (1.0f + r * (0.5f + r * (0.16666667f + r * (0.04166667f + r * 0.00833333f))));
    v.u = (det_u32)(k + 127) << 23;
    return p * v.f;
}

/* Fast freestanding logf(x) for x > 0. */
static float det_logf(float x) {
    union { float f; det_u32 u; } v;
    int e;
    float m, t, t2, r;
    if (x <= 1e-30f) return -69.0f;
    v.f = x;
    e = (int)((v.u >> 23) & 0xffu) - 127;
    v.u = (v.u & 0x007fffffu) | (127u << 23);
    m = v.f;
    if (m > 1.41421356f) { m *= 0.5f; e += 1; }
    t = (m - 1.0f) / (m + 1.0f);
    t2 = t * t;
    r = 2.0f * t * (1.0f + t2 * (0.33333333f + t2 * (0.20000000f + t2 * 0.14285714f)));
    return (float)e * 0.69314718056f + r;
}

static float det_sigmoid(float x) {
    return 1.0f / (1.0f + det_expf(-x));
}

static float det_tanh(float x) {
    float e = det_expf(-2.0f * x);
    return 2.0f / (1.0f + e) - 1.0f;
}

static float det_blend_score(float obj, float cls) {
    if (obj <= 1e-6f || cls <= 1e-6f) return 0.0f;
    return det_expf(0.6f * det_logf(obj) + 0.4f * det_logf(cls));
}

static int det_clamp_i(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static det_i8 det_round_i8(float x) {
    int v = (int)(x + (x >= 0.0f ? 0.5f : -0.5f));
    if (v > 127) v = 127;
    if (v < -127) v = -127;
    return (det_i8)v;
}

static float det_fabsf(float x) {
    return x < 0.0f ? -x : x;
}

/* Freestanding IEEE-754 sqrtf (invsqrt + 3 Newton-Raphson steps -> <1 ULP, zero libc/NEON). */
static float det_sqrtf(float x) {
    union { float f; det_u32 u; } v;
    float y;
    if (x <= 0.0f) return 0.0f;
    v.f = x;
    v.u = 0x5f375a86u - (v.u >> 1);
    y = v.f;
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    return x * y;
}

/* Freestanding atan(t) on [0, 1] (max error < 5e-5 rad) and atan2(cross >= 0, dot). */
static float det_atan_unit(float t) {
    float t2 = t * t;
    return t * (0.9998660f + t2 * (-0.3302995f + t2 * (0.1801410f + t2 * (-0.0851330f + t2 * 0.0208351f))));
}

static float det_atan2_pos(float cross, float dot) {
    if (cross <= 0.0f) return dot < 0.0f ? 3.14159265f : 0.0f;
    if (dot > 0.0f) {
        if (cross <= dot) return det_atan_unit(cross / dot);
        return 1.57079633f - det_atan_unit(dot / cross);
    }
    if (dot < 0.0f) {
        float nd = -dot;
        if (cross <= nd) return 3.14159265f - det_atan_unit(cross / nd);
        return 1.57079633f + det_atan_unit(nd / cross);
    }
    return 1.57079633f;
}

/* -------------------------------------------------------------------------
 * Layer 1: Exact Zero-Sqrt Scaramuzza OCamCalib (r^2) Fisheye Model
 * Fitted to all 476 OEM HGAMedia_lit.gcf rc#0390 guide spans (2013 Hyundai Azera HG):
 *   H_cam = 950 mm, X_c = -64 mm, Z_c = +222 mm, ar = fy/fx = 0.80
 *   u_px = u_1000 * 0.8, v_px = v_1000 * 0.48
 *   mx = (u_px - 382.6) / 400.0, my = (v_px - 191.5) / 320.0, r2 = mx^2 + my^2
 *   rc = (mx, my, 0.9377 - 0.1297*r2 - 0.0812*r2^2)
 *   R^T = (Rz(-1.21 deg) * Rx(+21.96 deg) * Ry(+2.05 deg))^T
 * ------------------------------------------------------------------------- */
static void det_cam_ray_raw(float u_1000, float v_1000, float *rcx, float *rcy, float *rcz) {
    float u_px = u_1000 * 0.8f;
    float v_px = v_1000 * 0.48f;
    float mx = (u_px - 382.6f) * (1.0f / 400.0f);
    float my = (v_px - 191.5f) * (1.0f / 320.0f);
    float r2 = mx * mx + my * my;
    *rcx = mx;
    *rcy = my;
    *rcz = 0.9377f - 0.1297f * r2 - 0.0812f * r2 * r2;
}

static void det_cam_ray_world(float u_1000, float v_1000, int pitch_bias_mrad,
                              float *rx_o, float *ry_o, float *rz_o) {
    float rcx, rcy, rcz, rx, ry, rz, dth;
    det_cam_ray_raw(u_1000, v_1000, &rcx, &rcy, &rcz);
    rx =  0.9994196f * rcx - 0.0077293f * rcy - 0.0331762f * rcz;
    ry =  0.0195848f * rcx + 0.9272383f * rcy + 0.3739592f * rcz;
    rz =  0.0278718f * rcx - 0.3743919f * rcy + 0.9268516f * rcz;
    dth = (float)pitch_bias_mrad * 0.001f;
    if (dth < -0.055f) dth = -0.055f;
    if (dth >  0.055f) dth =  0.055f;
    *rx_o = rx;
    *ry_o = ry - dth * rz;
    *rz_o = rz + dth * ry;
}

static void det_cam_unproject_ground_f(float u_1000, float v_1000, int h_obj_mm, int pitch_bias_mrad,
                                       float *x_mm_o, float *z_mm_o,
                                       float *rx_o, float *ry_o, float *rz_o) {
    float rx, ry, rz, denom, h_eff, t, xf, zf;
    det_cam_ray_world(u_1000, v_1000, pitch_bias_mrad, &rx, &ry, &rz);
    denom = ry > 0.015f ? ry : 0.015f;
    h_eff = 950.0f - (float)h_obj_mm;
    if (h_eff < 50.0f) h_eff = 50.0f;
    t = h_eff / denom;
    xf = -64.0f + t * rx;
    zf = t * rz - 222.0f;
    if (zf < 150.0f) zf = 150.0f;
    if (zf > 25000.0f) zf = 25000.0f;
    if (xf < -25000.0f) xf = -25000.0f;
    if (xf >  25000.0f) xf =  25000.0f;
    if (x_mm_o) *x_mm_o = xf;
    if (z_mm_o) *z_mm_o = zf;
    if (rx_o) *rx_o = rx;
    if (ry_o) *ry_o = ry;
    if (rz_o) *rz_o = rz;
}

void azera_cam_unproject_ground(int u_1000, int v_1000, int h_obj_mm, int pitch_bias_mrad,
                                int *x_mm, int *z_mm) {
    float xf, zf;
    det_cam_unproject_ground_f((float)u_1000, (float)v_1000, h_obj_mm, pitch_bias_mrad,
                               &xf, &zf, 0, 0, 0);
    if (x_mm) *x_mm = (int)(xf + (xf >= 0.0f ? 0.5f : -0.5f));
    if (z_mm) *z_mm = (int)(zf + 0.5f);
}

/* Exact fisheye angular span dpsi (radians) and tan(dpsi/2) between two image points.
 * Rotation R^T is orthogonal, so angles in raw camera coordinates are exact. */
static void det_cam_ray_angle_and_tanhalf(float u1, float v1, float u2, float v2,
                                          float *dpsi_o, float *tan_half_o) {
    float x1, y1, z1, x2, y2, z2;
    float dot, cx, cy, cz, cross, n12, cos_a, sin_a;
    det_cam_ray_raw(u1, v1, &x1, &y1, &z1);
    det_cam_ray_raw(u2, v2, &x2, &y2, &z2);
    dot = x1 * x2 + y1 * y2 + z1 * z2;
    cx = y1 * z2 - z1 * y2;
    cy = z1 * x2 - x1 * z2;
    cz = x1 * y2 - y1 * x2;
    cross = det_sqrtf(cx * cx + cy * cy + cz * cz);
    n12 = det_sqrtf((x1 * x1 + y1 * y1 + z1 * z1) * (x2 * x2 + y2 * y2 + z2 * z2));
    if (n12 < 1e-6f) n12 = 1e-6f;
    cos_a = dot / n12;
    sin_a = cross / n12;
    if (dpsi_o) *dpsi_o = det_atan2_pos(cross, dot);
    if (tan_half_o) *tan_half_o = (cos_a > -0.95f) ? (sin_a / (1.0f + cos_a)) : 4.0f;
}

/* -------------------------------------------------------------------------
 * Layer 3: MonoFlex Inverse-Variance Bayesian Fusion in Inverse-Depth Space
 *   rho = 1 / (Z_bumper + Z_c), Z_c = 0.222 m
 * ------------------------------------------------------------------------- */
static void det_fuse_measurement(int x0, int y0, int x1, int y1,
                                 float u_c, float v_c,
                                 int h_obj_mm, int overhang_mm,
                                 unsigned char cls, unsigned char base_flags,
                                 int pitch_bias_mrad,
                                 unsigned short *out_dist_cm,
                                 short *out_lat_cm,
                                 unsigned short *out_sigma_rho_q12,
                                 unsigned short *out_ang_size_q12,
                                 unsigned char *out_flags) {
    unsigned char flags = (unsigned char)(base_flags & (AZERA_DET_FLAG_IS_SEG | AZERA_DET_FLAG_TIRE_LOCK));
    int clip_bot = (v_c >= 905.0f) ? 1 : 0;
    int clip_top = (y0 <= 15) ? 1 : 0;
    float xg_mm, zg_mm, zg2_mm, rx, ry, rz;
    float rho_g, rho_g2, drho_dv, sigma_v, h_eff_m, tan_a, sig_th, sig_v, var_g, w_g;
    float u_mid = (float)(x0 + x1) * 0.5f;
    float v_mid = (float)(y0 + y1) * 0.5f;
    float dpsi_h = 0.0f, th_h = 0.0f, dpsi_w = 0.0f, th_w = 0.0f;
    float rxm, rym, rzm, cos_phi;
    float rho_s, w_s = 0.0f, dpsi_out;
    int bw = x1 - x0;
    int bh = y1 - y0;

    if (clip_bot) flags |= AZERA_DET_FLAG_CLIP_BOT;
    if (clip_top) flags |= AZERA_DET_FLAG_CLIP_TOP;

    /* 1. Ground-plane inverse depth rho_g and analytical + finite-diff variance var_g */
    det_cam_unproject_ground_f(u_c, v_c, h_obj_mm, pitch_bias_mrad, &xg_mm, &zg_mm, &rx, &ry, &rz);
    if (overhang_mm > 0) {
        float max_sub = zg_mm * 0.35f;
        float sub = (float)overhang_mm < max_sub ? (float)overhang_mm : max_sub;
        zg_mm -= sub;
        if (zg_mm < 150.0f) zg_mm = 150.0f;
    }
    rho_g = 1.0f / (zg_mm * 0.001f + 0.222f);

    /* 1-screen-pixel vertical finite difference (+2.0833 norm units on 480p) */
    det_cam_unproject_ground_f(u_c, v_c + 2.083333f, h_obj_mm, pitch_bias_mrad, 0, &zg2_mm, 0, 0, 0);
    if (overhang_mm > 0) {
        float max_sub2 = zg2_mm * 0.35f;
        float sub2 = (float)overhang_mm < max_sub2 ? (float)overhang_mm : max_sub2;
        zg2_mm -= sub2;
        if (zg2_mm < 150.0f) zg2_mm = 150.0f;
    }
    rho_g2 = 1.0f / (zg2_mm * 0.001f + 0.222f);
    drho_dv = det_fabsf(rho_g2 - rho_g);
    if (drho_dv < 0.0015f) drho_dv = 0.0015f;

    if (flags & AZERA_DET_FLAG_TIRE_LOCK) {
        sigma_v = 2.0f;
    } else if (flags & AZERA_DET_FLAG_IS_SEG) {
        sigma_v = (cls == AZERA_CLS_VEHICLE && h_obj_mm > 0) ? 5.5f : 4.5f;
    } else {
        sigma_v = 7.0f;
    }
    h_eff_m = (950.0f - (float)h_obj_mm) * 0.001f;
    if (h_eff_m < 0.05f) h_eff_m = 0.05f;
    tan_a = (rz > 0.10f) ? (ry / rz) : (ry / 0.10f);
    sig_th = (1.0f / h_eff_m) * (1.0f + tan_a * tan_a) * 0.020f; /* 0.020 rad = 1.15 deg pitch noise */
    sig_v = drho_dv * sigma_v;
    var_g = sig_v * sig_v + sig_th * sig_th;
    if (h_obj_mm > 0) {
        float sig_h = rho_g * 0.10f; /* bumper ground clearance uncertainty */
        var_g += sig_h * sig_h;
    }

    /* MonoFlex Truncation Decoupling: inflate var_g smoothly so bumper-clipped contact never drags fusion */
    if (v_c > 890.0f) {
        float ramp = 1.0f + (v_c - 890.0f) * 0.25f;
        var_g *= ramp * ramp;
    }
    if (clip_bot) {
        float extra = 10.0f + (v_c - 905.0f) * 0.5f;
        var_g *= extra * extra;
    }
    if (var_g < 1e-6f) var_g = 1e-6f;
    w_g = 1.0f / var_g;

    /* 2. Fisheye-corrected angular size inverse depth rho_s */
    det_cam_ray_angle_and_tanhalf(u_mid, (float)y0, u_mid, (float)y1, &dpsi_h, &th_h);
    det_cam_ray_angle_and_tanhalf((float)x0, v_mid, (float)x1, v_mid, &dpsi_w, &th_w);
    det_cam_ray_world(u_mid, v_mid, pitch_bias_mrad, &rxm, &rym, &rzm);
    {
        float xz = det_sqrtf(rxm * rxm + rzm * rzm);
        cos_phi = (xz > 1e-4f) ? (rzm / xz) : 1.0f;
        if (cos_phi < 0.35f) cos_phi = 0.35f;
        if (cos_phi > 1.0f) cos_phi = 1.0f;
    }
    rho_s = rho_g;
    dpsi_out = dpsi_h;

    if (cls == AZERA_CLS_PERSON) {
        if (y0 > 15 && y1 < 905 && th_h > 0.005f) {
            float rho_ref, sig_s;
            rho_s = (2.0f * th_h) / (1.68f * cos_phi);
            rho_ref = (!clip_bot && rho_g > rho_s) ? rho_g : rho_s;
            sig_s = rho_ref * 0.22f;
            w_s = 1.0f / (sig_s * sig_s + 0.000225f);
        } else if (clip_bot && th_h > 0.01f) {
            /* Weak fallback if bottom-clipped pedestrian has no reliable ground contact */
            float sig_s;
            rho_s = (2.0f * th_h) / (1.68f * cos_phi);
            sig_s = rho_s * 0.45f;
            w_s = 1.0f / (sig_s * sig_s + 0.0025f);
        }
    } else if (cls == AZERA_CLS_VEHICLE) {
        if (y0 > 15 && y1 < 905 && th_h > 0.005f) {
            float rho_ref, sig_s;
            rho_s = (2.0f * th_h) / (1.52f * cos_phi);
            rho_ref = (!clip_bot && rho_g > rho_s) ? rho_g : rho_s;
            sig_s = rho_ref * 0.16f;
            w_s = 1.0f / (sig_s * sig_s + 0.000225f);
        } else if (clip_bot) {
            int lat_abs_cm = (int)(det_fabsf(xg_mm) * 0.1f + 0.5f);
            if (lat_abs_cm < 140 && bw < (bh * 18) / 10 && th_w > 0.02f) {
                float sig_rel = (x0 > 15 && x1 < 985) ? 0.24f : 0.35f;
                float sig_s;
                rho_s = (2.0f * th_w) / 1.85f;
                sig_s = rho_s * sig_rel;
                w_s = 1.0f / (sig_s * sig_s + 0.0004f);
                dpsi_out = dpsi_w;
            } else if (x0 > 15 && x1 < 985 && dpsi_w > 0.02f) {
                dpsi_out = dpsi_w;
            }
        }
    }

    /* 3. Inverse-variance Bayesian fusion + lateral ray reprojection */
    {
        float w_tot = w_g + w_s;
        float rho = (w_tot > 1e-6f) ? ((rho_g * w_g + rho_s * w_s) / w_tot) : rho_g;
        float sigma_rho = (w_tot > 1e-6f) ? (1.0f / det_sqrtf(w_tot)) : 16.0f;
        float z_cam_m = (rho > 0.039f) ? (1.0f / rho) : 25.222f;
        float z_m = z_cam_m - 0.222f;
        float rz_safe = rz > 0.10f ? rz : 0.10f;
        float x_m;
        if (z_m < 0.15f) { z_m = 0.15f; z_cam_m = 0.372f; }
        if (z_m > 25.0f) { z_m = 25.0f; z_cam_m = 25.222f; }
        x_m = -0.064f + (z_cam_m / rz_safe) * rx;
        if (x_m < -25.0f) x_m = -25.0f;
        if (x_m >  25.0f) x_m =  25.0f;
        if (out_dist_cm) *out_dist_cm = (unsigned short)det_clamp_i((int)(z_m * 100.0f + 0.5f), 15, 2500);
        if (out_lat_cm) *out_lat_cm = (short)det_clamp_i((int)(x_m * 100.0f + (x_m >= 0.0f ? 0.5f : -0.5f)), -2500, 2500);
        if (out_sigma_rho_q12) *out_sigma_rho_q12 = (unsigned short)det_clamp_i((int)(sigma_rho * 4096.0f + 0.5f), 16, 65535);
        if (out_ang_size_q12) *out_ang_size_q12 = (unsigned short)det_clamp_i((int)(dpsi_out * 4096.0f + 0.5f), 8, 65535);
        if (out_flags) *out_flags = flags;
    }
}

static int det_box_default_u(int x0, int x1, unsigned char cls) {
    int cx = (x0 + x1) >> 1;
    if (cls == AZERA_CLS_VEHICLE) {
        if (cx < 380 && x1 < 560) return (cx + x1) >> 1;
        if (cx > 620 && x0 > 440) return (cx + x0) >> 1;
    }
    return cx;
}

unsigned short azera_det_estimate_dist_cm(int x0, int y0, int x1, int y1, unsigned char cls) {
    int u_c = det_box_default_u(x0, x1, cls);
    unsigned short dist_cm = 2500;
    det_fuse_measurement(x0, y0, x1, y1, (float)u_c, (float)y1,
                         0, 0, cls, 0u, 0,
                         &dist_cm, 0, 0, 0, 0);
    return dist_cm;
}

/* Layer 2: Pixel-level full-width tire/contact-shadow refinement on contact_v using live
 * de-torn 175x119 RGB565 frame. Runs on ALL unclipped vehicles (including seg masks!). */
void azera_det_refine_contact_y1_bias(AZERA_DET_BOX *boxes, int n,
                                      const unsigned short *rgb565, int w, int h,
                                      int pitch_bias_mrad) {
    int i;
    if (!boxes || !rgb565 || w < 32 || h < 32) return;
    for (i = 0; i < n; i++) {
        AZERA_DET_BOX *b = &boxes[i];
        int x0, x1, bw, rx0, rx1, v_ref, y_est, r_lo, r_hi, r, x;
        int road_sum = 0, road_cnt = 0, road_y;
        int best_r = -1, best_score = 0;
        if (b->cls != AZERA_CLS_VEHICLE) continue;
        if (b->flags & AZERA_DET_FLAG_CLIP_BOT) continue;
        v_ref = (b->contact_v > 0 && b->contact_v <= 1000) ? (int)b->contact_v : (int)b->y1;
        if (v_ref < 250 || v_ref >= 905) continue;
        x0 = ((int)b->x0 * w) / 1000;
        x1 = ((int)b->x1 * w) / 1000;
        bw = x1 - x0;
        if (bw < 10) continue;
        /* Full tire width (bw/12 margin, NOT bw/6 which clipped outer tires!) */
        rx0 = det_clamp_i(x0 + bw / 12, 2, w - 3);
        rx1 = det_clamp_i(x1 - bw / 12, rx0 + 2, w - 2);
        y_est = (v_ref * h + 500) / 1000;

        for (r = y_est + 3; r <= y_est + 8 && r < h - 3; r++) {
            const unsigned short *row = rgb565 + r * w;
            for (x = rx0; x <= rx1; x += 2) {
                unsigned short p = row[x];
                if (p == 0u) continue;
                road_sum += (((p >> 11) & 31) * 77 * 8 + ((p >> 5) & 63) * 150 * 4 + (p & 31) * 29 * 8) >> 8;
                road_cnt++;
            }
        }
        if (road_cnt < 8) continue;
        road_y = road_sum / road_cnt;
        if (road_y < 42) continue;

        /* Tight +/-5 RGB565-row window around contact_v */
        r_lo = det_clamp_i(y_est - 5, 18, h - 5);
        r_hi = det_clamp_i(y_est + 5, r_lo, h - 4);
        for (r = r_lo; r <= r_hi; r++) {
            const unsigned short *row = rgb565 + r * w;
            const unsigned short *row_dn = rgb565 + (r + 2) * w;
            int s0 = 0, s1 = 0, c0 = 0;
            for (x = rx0; x <= rx1; x++) {
                unsigned short p0 = row[x], p1 = row_dn[x];
                if (p0 == 0u || p1 == 0u) continue;
                s0 += (((p0 >> 11) & 31) * 77 * 8 + ((p0 >> 5) & 63) * 150 * 4 + (p0 & 31) * 29 * 8) >> 8;
                s1 += (((p1 >> 11) & 31) * 77 * 8 + ((p1 >> 5) & 63) * 150 * 4 + (p1 & 31) * 29 * 8) >> 8;
                c0++;
            }
            if (c0 < 4) continue;
            {
                int l0 = s0 / c0, l1 = s1 / c0;
                int dark_drop = road_y - l0;
                int edge_up = l1 - l0;
                if (dark_drop >= 18 && edge_up >= 10) {
                    int sc = dark_drop + edge_up * 2 - (r > y_est ? (r - y_est) * 4 : (y_est - r) * 2);
                    if (sc > best_score) { best_score = sc; best_r = r + 1; }
                }
            }
        }
        if (best_r > 0) {
            int new_v = (best_r * 1000 + h / 2) / h;
            int dy = new_v - v_ref;
            if (dy >= -55 && dy <= 55 && new_v > (int)b->y0 + 1 && new_v < 905) {
                int u_use = (b->contact_u > 0 && b->contact_u <= 1000) ? (int)b->contact_u : det_box_default_u(b->x0, b->x1, b->cls);
                unsigned char base_fl = (unsigned char)((b->flags & AZERA_DET_FLAG_IS_SEG) | AZERA_DET_FLAG_TIRE_LOCK);
                b->contact_u = (short)u_use;
                b->contact_v = (short)new_v;
                if (b->poly_n < 3) b->y1 = (short)new_v;
                det_fuse_measurement(b->x0, b->y0, b->x1, b->y1,
                                     (float)u_use, (float)new_v,
                                     0, 0, b->cls, base_fl, pitch_bias_mrad,
                                     &b->dist_cm, &b->lat_cm,
                                     &b->sigma_rho_q12, &b->ang_size_q12, &b->flags);
            }
        }
    }
}

void azera_det_refine_contact_y1(AZERA_DET_BOX *boxes, int n,
                                 const unsigned short *rgb565, int w, int h) {
    azera_det_refine_contact_y1_bias(boxes, n, rgb565, w, h, 0);
}

/* -------------------------------------------------------------------------
 * Initialization & Scratch Sizing (supports BOTH AZD2 and legacy AZD1)
 * ------------------------------------------------------------------------- */
int azera_det_input_w(const AZERA_DET_CTX *ctx) {
    return ctx ? ctx->in_w : 0;
}

int azera_det_input_h(const AZERA_DET_CTX *ctx) {
    return ctx ? ctx->in_h : 0;
}

void azera_det_set_pitch_bias(AZERA_DET_CTX *ctx, int pitch_bias_mrad) {
    if (!ctx) return;
    ctx->pitch_bias_mrad = det_clamp_i(pitch_bias_mrad, -55, 55);
}

unsigned int azera_det_scratch_bytes(const unsigned char *model_data, unsigned int model_size,
                                     int in_w, int in_h) {
    if (!model_data || model_size < DET_HDR_BYTES) return 0;
    if (in_w < 64 || in_h < 64 || (in_w & 31) != 0 || (in_h & 31) != 0) return 0;

    if (model_data[0] == 'A' && model_data[1] == 'Z' && model_data[2] == 'D' && model_data[3] == '2') {
        det_u32 ver, num_ops, det_ops, num_slots, nc, np, rmax, wbytes;
        det_u32 slot_off, qtbl_off, op_off, w_off, grid_cells, i, arena_b = 0;
        if (model_size < AZD2_HDR_BYTES) return 0;
        ver       = det_rd32(model_data + 0x04u);
        num_ops   = det_rd32(model_data + 0x08u);
        det_ops   = det_rd32(model_data + 0x0Cu);
        num_slots = det_rd32(model_data + 0x10u);
        nc        = det_rd32(model_data + 0x14u);
        np        = det_rd32(model_data + 0x18u);
        rmax      = det_rd32(model_data + 0x1Cu);
        wbytes    = det_rd32(model_data + 0x50u);
        if (ver != 2u || num_ops == 0 || num_ops > 256u || det_ops > num_ops) return 0;
        if (num_slots == 0 || num_slots > 32u || nc == 0 || nc > 16u || np != 32u || rmax != 16u) return 0;
        slot_off = AZD2_HDR_BYTES;
        qtbl_off = slot_off + num_slots * 4u;
        op_off   = qtbl_off + AZD2_QTBL_BYTES;
        w_off    = op_off + num_ops * AZD2_OP_REC_BYTES;
        if (w_off + wbytes > model_size) return 0;
        grid_cells = (det_u32)((in_w / 32) * (in_h / 32));
        for (i = 0; i < num_slots; i++) {
            det_u32 unit = det_rd32(model_data + slot_off + i * 4u);
            det_u32 bytes = (unit * grid_cells + 15u) & ~15u;
            arena_b += bytes;
        }
        return arena_b + AZD2_WORK_EXTRA + 64u;
    }

    if (model_data[0] == 'A' && model_data[1] == 'Z' && model_data[2] == 'D' && model_data[3] == '1') {
        det_u32 ver, num_ops, num_slots, wbytes, slot_off, op_off, w_off;
        det_u32 grid_cells, i, arena_floats = 0, max_qa = 0;
        ver = det_rd32(model_data + 4);
        num_ops = det_rd32(model_data + 8);
        num_slots = det_rd32(model_data + 12);
        wbytes = det_rd32(model_data + 28);
        if (ver != 1u || num_ops == 0 || num_ops > 256u || num_slots == 0 || num_slots > 16u) return 0;
        slot_off = DET_HDR_BYTES;
        op_off = slot_off + num_slots * 4u;
        w_off = op_off + num_ops * DET_OP_REC_BYTES;
        if (w_off + wbytes > model_size) return 0;
        grid_cells = (det_u32)((in_w / 32) * (in_h / 32));
        for (i = 0; i < num_slots; i++) {
            det_u32 unit = det_rd32(model_data + slot_off + i * 4u);
            det_u32 elems = (unit * grid_cells + 3u) & ~3u;
            arena_floats += elems;
            if (elems > max_qa) max_qa = elems;
        }
        max_qa = (max_qa + 15u) & ~15u;
        return arena_floats * 4u + max_qa + 64u;
    }

    return 0;
}

int azera_det_init(AZERA_DET_CTX *ctx,
                   const unsigned char *model_data, unsigned int model_size,
                   int in_w, int in_h,
                   void *scratch_mem, unsigned int scratch_bytes) {
    det_u32 need, i;
    det_u8 *base;
    if (!ctx || !scratch_mem) return 0;
    need = azera_det_scratch_bytes(model_data, model_size, in_w, in_h);
    if (!need || scratch_bytes < need) return 0;

    ctx->model_data = model_data;
    ctx->model_size = model_size;
    ctx->in_w = in_w;
    ctx->in_h = in_h;
    ctx->stem_prepped = 0;
    ctx->pitch_bias_mrad = 0;
    ctx->arena = 0;
    ctx->arena_bytes = 0;

    base = (det_u8 *)scratch_mem;
    {
        __UINTPTR_TYPE__ addr = (__UINTPTR_TYPE__)base;
        __UINTPTR_TYPE__ al = (addr + (__UINTPTR_TYPE__)15u) & ~(__UINTPTR_TYPE__)15u;
        base = (det_u8 *)al;
    }

    if (model_data[3] == '2') {
        det_u32 slot_off, qtbl_off, op_off, w_off, grid_cells, off_b = 0;
        ctx->is_azd2      = 1;
        ctx->num_ops      = (int)det_rd32(model_data + 0x08u);
        ctx->det_num_ops  = (int)det_rd32(model_data + 0x0Cu);
        ctx->num_slots    = (int)det_rd32(model_data + 0x10u);
        ctx->num_classes  = (int)det_rd32(model_data + 0x14u);
        ctx->num_protos   = (int)det_rd32(model_data + 0x18u);
        ctx->reg_max      = (int)det_rd32(model_data + 0x1Cu);
        for (i = 0; i < 3; i++) {
            ctx->box_slots[i] = (int)det_rd32(model_data + 0x20u + i * 4u);
            ctx->cls_slots[i] = (int)det_rd32(model_data + 0x2Cu + i * 4u);
            ctx->mc_slots[i]  = (int)det_rd32(model_data + 0x38u + i * 4u);
        }
        ctx->proto_slot   = (int)det_rd32(model_data + 0x44u);
        ctx->weight_bytes = det_rd32(model_data + 0x50u);
        ctx->cls_map_bits = det_rd32(model_data + 0x54u);

        slot_off = AZD2_HDR_BYTES;
        qtbl_off = slot_off + (det_u32)ctx->num_slots * 4u;
        op_off   = qtbl_off + AZD2_QTBL_BYTES;
        w_off    = op_off + (det_u32)ctx->num_ops * AZD2_OP_REC_BYTES;
        ctx->slot_units = (const det_u32 *)(model_data + slot_off);
        ctx->op_table   = model_data + op_off;
        ctx->weights    = model_data + w_off;

        for (i = 0; i < 10; i++) {
            ctx->head_scale[i] = det_rdf32(model_data + qtbl_off + i * 8u);
            ctx->head_zp[i]    = (int)(det_i32)det_rd32(model_data + qtbl_off + i * 8u + 4u);
        }

        grid_cells = (det_u32)((in_w / 32) * (in_h / 32));
        for (i = 0; i < (det_u32)ctx->num_slots; i++) {
            det_u32 unit = det_rd32(model_data + slot_off + i * 4u);
            det_u32 bytes = (unit * grid_cells + 15u) & ~15u;
            ctx->slots_i8[i] = (det_i8 *)(base + off_b);
            ctx->slot_elems[i] = bytes;
            off_b += bytes;
        }
        ctx->arena = (float *)base;
        ctx->arena_bytes = off_b;
        ctx->qa_buf = (det_i8 *)(base + off_b);
        ctx->qa_bytes = AZD2_WORK_EXTRA;
        return 1;
    }

    /* Legacy AZD1 */
    {
        det_u32 slot_off, op_off, w_off, grid_cells, off_f = 0, max_qa = 0;
        ctx->is_azd2 = 0;
        ctx->num_ops = (int)det_rd32(model_data + 8);
        ctx->det_num_ops = ctx->num_ops;
        ctx->num_slots = (int)det_rd32(model_data + 12);
        ctx->obj_slot = (int)det_rd32(model_data + 16);
        ctx->reg_slot = (int)det_rd32(model_data + 20);
        ctx->cls_slot = (int)det_rd32(model_data + 24);
        ctx->weight_bytes = det_rd32(model_data + 28);

        slot_off = DET_HDR_BYTES;
        op_off = slot_off + (det_u32)ctx->num_slots * 4u;
        w_off = op_off + (det_u32)ctx->num_ops * DET_OP_REC_BYTES;
        ctx->slot_units = (const det_u32 *)(model_data + slot_off);
        ctx->op_table = model_data + op_off;
        ctx->weights = model_data + w_off;

        ctx->arena = (float *)base;
        grid_cells = (det_u32)((in_w / 32) * (in_h / 32));
        for (i = 0; i < (det_u32)ctx->num_slots; i++) {
            det_u32 unit = det_rd32(model_data + slot_off + i * 4u);
            det_u32 elems = (unit * grid_cells + 3u) & ~3u;
            ctx->slots[i] = ctx->arena + off_f;
            ctx->slot_elems[i] = elems;
            off_f += elems;
            if (elems > max_qa) max_qa = elems;
        }
        ctx->arena_bytes = off_f * 4u;
        ctx->qa_buf = (det_i8 *)(base + ctx->arena_bytes);
        ctx->qa_bytes = (max_qa + 15u) & ~15u;
        return 1;
    }
}

/* -------------------------------------------------------------------------
 * Input image loaders -> slot 0
 *   AZD2: NHWC INT8 BGR with zp = -128 (q = byte - 128, zero float ops!)
 *   AZD1: NHWC float32 BGR [0..1]
 * ------------------------------------------------------------------------- */
void azera_det_set_input_bgr888_exact(AZERA_DET_CTX *ctx, const unsigned char *bgr) {
    int n = ctx->in_w * ctx->in_h * 3, i;
    if (ctx->is_azd2) {
        det_i8 *dst = ctx->slots_i8[0];
        for (i = 0; i < n; i++) dst[i] = (det_i8)((int)bgr[i] - 128);
    } else {
        float *dst = ctx->slots[0];
        const float inv255 = 1.0f / 255.0f;
        for (i = 0; i < n; i++) dst[i] = (float)bgr[i] * inv255;
    }
}

void azera_det_set_input_rgb565(AZERA_DET_CTX *ctx, const unsigned short *rgb565, int src_w, int src_h) {
    int dw = ctx->in_w, dh = ctx->in_h, y, x;
    const float inv255 = 1.0f / 255.0f;
    for (y = 0; y < dh; y++) {
        int sy_fp = ((y * 2 + 1) * src_h * 128) / dh - 128;
        int sy0, sy1, fy, ify;
        const unsigned short *row0, *row1;
        if (sy_fp < 0) sy_fp = 0;
        sy0 = sy_fp >> 8;
        fy = sy_fp & 255;
        if (sy0 >= src_h - 1) { sy0 = src_h - 1; sy1 = src_h - 1; fy = 0; }
        else sy1 = sy0 + 1;
        ify = 256 - fy;
        row0 = rgb565 + sy0 * src_w;
        row1 = rgb565 + sy1 * src_w;
        for (x = 0; x < dw; x++) {
            int sx_fp = ((x * 2 + 1) * src_w * 128) / dw - 128;
            int sx0, sx1, fx, ifx;
            unsigned short p00, p01, p10, p11;
            int w00, w01, w10, w11, r, g, b, b8, g8, r8;
            if (sx_fp < 0) sx_fp = 0;
            sx0 = sx_fp >> 8;
            fx = sx_fp & 255;
            if (sx0 >= src_w - 1) { sx0 = src_w - 1; sx1 = src_w - 1; fx = 0; }
            else sx1 = sx0 + 1;
            ifx = 256 - fx;
            w00 = (ifx * ify) >> 8;
            w01 = (fx * ify) >> 8;
            w10 = (ifx * fy) >> 8;
            w11 = 256 - w00 - w01 - w10;
            p00 = row0[sx0]; p01 = row0[sx1]; p10 = row1[sx0]; p11 = row1[sx1];
            r = (((p00 >> 11) & 31) * w00 + ((p01 >> 11) & 31) * w01 +
                 ((p10 >> 11) & 31) * w10 + ((p11 >> 11) & 31) * w11);
            g = (((p00 >> 5) & 63) * w00 + ((p01 >> 5) & 63) * w01 +
                 ((p10 >> 5) & 63) * w10 + ((p11 >> 5) & 63) * w11);
            b = ((p00 & 31) * w00 + (p01 & 31) * w01 +
                 (p10 & 31) * w10 + (p11 & 31) * w11);
            b8 = (b * 263) >> 13;
            g8 = (g * 259) >> 14;
            r8 = (r * 263) >> 13;
            if (ctx->is_azd2) {
                det_i8 *o = ctx->slots_i8[0] + (y * dw + x) * 3;
                o[0] = (det_i8)(b8 - 128);
                o[1] = (det_i8)(g8 - 128);
                o[2] = (det_i8)(r8 - 128);
            } else {
                float *o = ctx->slots[0] + (y * dw + x) * 3;
                o[0] = (float)b8 * inv255;
                o[1] = (float)g8 * inv255;
                o[2] = (float)r8 * inv255;
            }
        }
    }
}

void azera_det_set_input_rgb888(AZERA_DET_CTX *ctx, const unsigned char *rgb, int src_w, int src_h) {
    int dw = ctx->in_w, dh = ctx->in_h, y, x;
    const float inv255 = 1.0f / 255.0f;
    for (y = 0; y < dh; y++) {
        int sy_fp = ((y * 2 + 1) * src_h * 128) / dh - 128;
        int sy0, sy1, fy, ify;
        const unsigned char *row0, *row1;
        if (sy_fp < 0) sy_fp = 0;
        sy0 = sy_fp >> 8;
        fy = sy_fp & 255;
        if (sy0 >= src_h - 1) { sy0 = src_h - 1; sy1 = src_h - 1; fy = 0; }
        else sy1 = sy0 + 1;
        ify = 256 - fy;
        row0 = rgb + sy0 * src_w * 3;
        row1 = rgb + sy1 * src_w * 3;
        for (x = 0; x < dw; x++) {
            int sx_fp = ((x * 2 + 1) * src_w * 128) / dw - 128;
            int sx0, sx1, fx, ifx, w00, w01, w10, w11, b8, g8, r8;
            const unsigned char *p00, *p01, *p10, *p11;
            if (sx_fp < 0) sx_fp = 0;
            sx0 = sx_fp >> 8;
            fx = sx_fp & 255;
            if (sx0 >= src_w - 1) { sx0 = src_w - 1; sx1 = src_w - 1; fx = 0; }
            else sx1 = sx0 + 1;
            ifx = 256 - fx;
            w00 = (ifx * ify) >> 8;
            w01 = (fx * ify) >> 8;
            w10 = (ifx * fy) >> 8;
            w11 = 256 - w00 - w01 - w10;
            p00 = row0 + sx0 * 3; p01 = row0 + sx1 * 3;
            p10 = row1 + sx0 * 3; p11 = row1 + sx1 * 3;
            b8 = (p00[2] * w00 + p01[2] * w01 + p10[2] * w10 + p11[2] * w11) >> 8;
            g8 = (p00[1] * w00 + p01[1] * w01 + p10[1] * w10 + p11[1] * w11) >> 8;
            r8 = (p00[0] * w00 + p01[0] * w01 + p10[0] * w10 + p11[0] * w11) >> 8;
            if (ctx->is_azd2) {
                det_i8 *o = ctx->slots_i8[0] + (y * dw + x) * 3;
                o[0] = (det_i8)(b8 - 128);
                o[1] = (det_i8)(g8 - 128);
                o[2] = (det_i8)(r8 - 128);
            } else {
                float *o = ctx->slots[0] + (y * dw + x) * 3;
                o[0] = (float)b8 * inv255;
                o[1] = (float)g8 * inv255;
                o[2] = (float)r8 * inv255;
            }
        }
    }
}

void azera_det_set_input_uyvy(AZERA_DET_CTX *ctx, const unsigned char *uyvy, int src_w, int src_h, int pitch) {
    int dw = ctx->in_w, dh = ctx->in_h, y, x;
    const float inv255 = 1.0f / 255.0f;
    for (y = 0; y < dh; y++) {
        int sy = (y * src_h + dh / 2) / dh;
        const unsigned char *row;
        if (sy >= src_h) sy = src_h - 1;
        row = uyvy + sy * pitch;
        for (x = 0; x < dw; x++) {
            int sx = (x * src_w + dw / 2) / dw;
            const unsigned char *p;
            int u, v, yv, c298, r, g, b;
            if (sx >= src_w) sx = src_w - 1;
            p = row + (sx & ~1) * 2;
            u = (int)p[0] - 128;
            yv = (int)((sx & 1) ? p[3] : p[1]) - 16;
            v = (int)p[2] - 128;
            c298 = 298 * yv + 128;
            r = det_clamp_i((c298 + 409 * v) >> 8, 0, 255);
            g = det_clamp_i((c298 - 100 * u - 208 * v) >> 8, 0, 255);
            b = det_clamp_i((c298 + 516 * u) >> 8, 0, 255);
            if (ctx->is_azd2) {
                det_i8 *o = ctx->slots_i8[0] + (y * dw + x) * 3;
                o[0] = (det_i8)(b - 128);
                o[1] = (det_i8)(g - 128);
                o[2] = (det_i8)(r - 128);
            } else {
                float *o = ctx->slots[0] + (y * dw + x) * 3;
                o[0] = (float)b * inv255;
                o[1] = (float)g * inv255;
                o[2] = (float)r * inv255;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Core ARMv7 SMLAD + SMMULR Pure-Integer Kernels (ZERO NEON, ZERO FLOAT!)
 * ------------------------------------------------------------------------- */
static inline det_i32 det_smmulr(det_i32 a, det_i32 b) {
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    det_i32 res;
    __asm__("smmulr %0, %1, %2" : "=r"(res) : "r"(a), "r"(b));
    return res;
#else
    long long p = (long long)a * (long long)b + 0x80000000LL;
    return (det_i32)(p >> 32);
#endif
}

static inline det_i8 det_requant_i8(det_i32 acc, det_i32 mult, int shift, int zp) {
    det_i32 v = det_smmulr(acc, mult);
    if (shift > 0) {
        if (shift > 31) v = 0;
        else v = (v + (1 << (shift - 1))) >> shift;
    } else if (shift < 0) {
        int ls = -shift;
        if (ls > 20) ls = 20;
        /* Clamp before scaling to prevent C99 signed left-shift UB and int32 wrap */
        if (v > 256) v = 256;
        else if (v < -256) v = -256;
        v = v * (1 << ls);
    }
    v += zp;
    if (v < -128) v = -128;
    if (v > 127) v = 127;
    return (det_i8)v;
}

#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
static inline det_i32 det_dot4_step(det_u32 a4, det_u32 w4, det_i32 acc) {
    det_u32 ae, ao, we, wo;
    __asm__("sxtb16 %0, %1" : "=r"(ae) : "r"(a4));
    __asm__("sxtb16 %0, %1, ror #8" : "=r"(ao) : "r"(a4));
    __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w4));
    __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w4));
    __asm__("smlad %0, %1, %2, %0" : "+r"(acc) : "r"(ae), "r"(we));
    __asm__("smlad %0, %1, %2, %0" : "+r"(acc) : "r"(ao), "r"(wo));
    return acc;
}

static void det_dot1x1_2px_4oc(const det_u32 *a0_32, const det_u32 *a1_32,
                               const det_u32 *w0, const det_u32 *w1,
                               const det_u32 *w2, const det_u32 *w3,
                               int n4,
                               det_i32 *out0, det_i32 *out1) {
    det_i32 p0c0 = 0, p0c1 = 0, p0c2 = 0, p0c3 = 0;
    det_i32 p1c0 = 0, p1c1 = 0, p1c2 = 0, p1c3 = 0;
    int k;
    for (k = 0; k < n4; k++) {
        det_u32 a0 = a0_32[k], a1 = a1_32[k];
        det_u32 a0e, a0o, a1e, a1o, we, wo, w;
        __asm__("sxtb16 %0, %1" : "=r"(a0e) : "r"(a0));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(a0o) : "r"(a0));
        __asm__("sxtb16 %0, %1" : "=r"(a1e) : "r"(a1));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(a1o) : "r"(a1));

        w = w0[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c0) : "r"(a0e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c0) : "r"(a0o), "r"(wo));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c0) : "r"(a1e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c0) : "r"(a1o), "r"(wo));

        w = w1[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c1) : "r"(a0e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c1) : "r"(a0o), "r"(wo));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c1) : "r"(a1e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c1) : "r"(a1o), "r"(wo));

        w = w2[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c2) : "r"(a0e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c2) : "r"(a0o), "r"(wo));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c2) : "r"(a1e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c2) : "r"(a1o), "r"(wo));

        w = w3[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c3) : "r"(a0e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p0c3) : "r"(a0o), "r"(wo));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c3) : "r"(a1e), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(p1c3) : "r"(a1o), "r"(wo));
    }
    out0[0] = p0c0; out0[1] = p0c1; out0[2] = p0c2; out0[3] = p0c3;
    out1[0] = p1c0; out1[1] = p1c1; out1[2] = p1c2; out1[3] = p1c3;
}

static void det_dot1x1_4oc(const det_u32 *a32,
                           const det_u32 *w0, const det_u32 *w1,
                           const det_u32 *w2, const det_u32 *w3,
                           int n4,
                           det_i32 *o0, det_i32 *o1, det_i32 *o2, det_i32 *o3) {
    det_i32 acc0 = 0, acc1 = 0, acc2 = 0, acc3 = 0;
    int k;
    for (k = 0; k < n4; k++) {
        det_u32 a4 = a32[k], ae, ao, we, wo, w;
        __asm__("sxtb16 %0, %1" : "=r"(ae) : "r"(a4));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(ao) : "r"(a4));

        w = w0[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc0) : "r"(ae), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc0) : "r"(ao), "r"(wo));

        w = w1[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc1) : "r"(ae), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc1) : "r"(ao), "r"(wo));

        w = w2[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc2) : "r"(ae), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc2) : "r"(ao), "r"(wo));

        w = w3[k];
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc3) : "r"(ae), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc3) : "r"(ao), "r"(wo));
    }
    *o0 = acc0; *o1 = acc1; *o2 = acc2; *o3 = acc3;
}

/* Zero-im2col 3-row x 2-pixel x 4-OC SMLAD kernel for interior Conv3x3 (stride=1, ic%4==0). */
static void det_dot3row_2px_4oc(const det_u32 *r0a, const det_u32 *r1a, const det_u32 *r2a,
                                const det_u32 *r0b, const det_u32 *r1b, const det_u32 *r2b,
                                const det_u32 *w0, const det_u32 *w1,
                                const det_u32 *w2, const det_u32 *w3,
                                int row_n4,
                                det_i32 *out0, det_i32 *out1) {
    det_i32 p0c0 = 0, p0c1 = 0, p0c2 = 0, p0c3 = 0;
    det_i32 p1c0 = 0, p1c1 = 0, p1c2 = 0, p1c3 = 0;
    const det_u32 *ra[3] = { r0a, r1a, r2a };
    const det_u32 *rb[3] = { r0b, r1b, r2b };
    int ky, k;
    for (ky = 0; ky < 3; ky++) {
        const det_u32 *a0_32 = ra[ky];
        const det_u32 *a1_32 = rb[ky];
        const det_u32 *wk0 = w0 + ky * row_n4;
        const det_u32 *wk1 = w1 + ky * row_n4;
        const det_u32 *wk2 = w2 + ky * row_n4;
        const det_u32 *wk3 = w3 + ky * row_n4;
        for (k = 0; k < row_n4; k++) {
            det_u32 a0 = a0_32[k], a1 = a1_32[k];
            det_u32 a0e, a0o, a1e, a1o, we, wo, w;
            __asm__("sxtb16 %0, %1" : "=r"(a0e) : "r"(a0));
            __asm__("sxtb16 %0, %1, ror #8" : "=r"(a0o) : "r"(a0));
            __asm__("sxtb16 %0, %1" : "=r"(a1e) : "r"(a1));
            __asm__("sxtb16 %0, %1, ror #8" : "=r"(a1o) : "r"(a1));

            w = wk0[k];
            __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
            __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c0) : "r"(a0e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c0) : "r"(a0o), "r"(wo));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c0) : "r"(a1e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c0) : "r"(a1o), "r"(wo));

            w = wk1[k];
            __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
            __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c1) : "r"(a0e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c1) : "r"(a0o), "r"(wo));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c1) : "r"(a1e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c1) : "r"(a1o), "r"(wo));

            w = wk2[k];
            __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
            __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c2) : "r"(a0e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c2) : "r"(a0o), "r"(wo));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c2) : "r"(a1e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c2) : "r"(a1o), "r"(wo));

            w = wk3[k];
            __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w));
            __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c3) : "r"(a0e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p0c3) : "r"(a0o), "r"(wo));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c3) : "r"(a1e), "r"(we));
            __asm__("smlad %0, %1, %2, %0" : "+r"(p1c3) : "r"(a1o), "r"(wo));
        }
    }
    out0[0] = p0c0; out0[1] = p0c1; out0[2] = p0c2; out0[3] = p0c3;
    out1[0] = p1c0; out1[1] = p1c1; out1[2] = p1c2; out1[3] = p1c3;
}
#else
static void det_dot1x1_2px_4oc_i8(const det_i8 *a0, const det_i8 *a1,
                                  const det_i8 *w0, const det_i8 *w1,
                                  const det_i8 *w2, const det_i8 *w3,
                                  int n, det_i32 *out0, det_i32 *out1) {
    det_i32 p0c0 = 0, p0c1 = 0, p0c2 = 0, p0c3 = 0;
    det_i32 p1c0 = 0, p1c1 = 0, p1c2 = 0, p1c3 = 0;
    int k;
    for (k = 0; k < n; k++) {
        det_i32 va0 = (det_i32)a0[k], va1 = (det_i32)a1[k];
        det_i32 vw0 = (det_i32)w0[k], vw1 = (det_i32)w1[k];
        det_i32 vw2 = (det_i32)w2[k], vw3 = (det_i32)w3[k];
        p0c0 += va0 * vw0; p0c1 += va0 * vw1; p0c2 += va0 * vw2; p0c3 += va0 * vw3;
        p1c0 += va1 * vw0; p1c1 += va1 * vw1; p1c2 += va1 * vw2; p1c3 += va1 * vw3;
    }
    out0[0] = p0c0; out0[1] = p0c1; out0[2] = p0c2; out0[3] = p0c3;
    out1[0] = p1c0; out1[1] = p1c1; out1[2] = p1c2; out1[3] = p1c3;
}

static void det_dot1x1_4oc(const det_i8 *a,
                           const det_i8 *w0, const det_i8 *w1,
                           const det_i8 *w2, const det_i8 *w3,
                           int ic,
                           det_i32 *o0, det_i32 *o1, det_i32 *o2, det_i32 *o3) {
    det_i32 acc0 = 0, acc1 = 0, acc2 = 0, acc3 = 0;
    int k;
    for (k = 0; k < ic; k++) {
        det_i32 av = (det_i32)a[k];
        acc0 += av * (det_i32)w0[k];
        acc1 += av * (det_i32)w1[k];
        acc2 += av * (det_i32)w2[k];
        acc3 += av * (det_i32)w3[k];
    }
    *o0 = acc0; *o1 = acc1; *o2 = acc2; *o3 = acc3;
}

static void det_dot3row_2px_4oc_i8(const det_i8 *r0a, const det_i8 *r1a, const det_i8 *r2a,
                                   const det_i8 *r0b, const det_i8 *r1b, const det_i8 *r2b,
                                   const det_i8 *w0, const det_i8 *w1,
                                   const det_i8 *w2, const det_i8 *w3,
                                   int row_b, det_i32 *out0, det_i32 *out1) {
    det_i32 p0c0 = 0, p0c1 = 0, p0c2 = 0, p0c3 = 0;
    det_i32 p1c0 = 0, p1c1 = 0, p1c2 = 0, p1c3 = 0;
    const det_i8 *ra[3] = { r0a, r1a, r2a };
    const det_i8 *rb[3] = { r0b, r1b, r2b };
    int ky, k;
    for (ky = 0; ky < 3; ky++) {
        const det_i8 *a0 = ra[ky], *a1 = rb[ky];
        const det_i8 *wk0 = w0 + ky * row_b, *wk1 = w1 + ky * row_b;
        const det_i8 *wk2 = w2 + ky * row_b, *wk3 = w3 + ky * row_b;
        for (k = 0; k < row_b; k++) {
            det_i32 va0 = (det_i32)a0[k], va1 = (det_i32)a1[k];
            det_i32 vw0 = (det_i32)wk0[k], vw1 = (det_i32)wk1[k];
            det_i32 vw2 = (det_i32)wk2[k], vw3 = (det_i32)wk3[k];
            p0c0 += va0 * vw0; p0c1 += va0 * vw1; p0c2 += va0 * vw2; p0c3 += va0 * vw3;
            p1c0 += va1 * vw0; p1c1 += va1 * vw1; p1c2 += va1 * vw2; p1c3 += va1 * vw3;
        }
    }
    out0[0] = p0c0; out0[1] = p0c1; out0[2] = p0c2; out0[3] = p0c3;
    out1[0] = p1c0; out1[1] = p1c1; out1[2] = p1c2; out1[3] = p1c3;
}
#endif

static inline det_i8 azd2_finish_val(det_i32 acc, det_i32 bias, det_i32 mult, int shift,
                                     int dst_zp, const det_u8 *lut) {
    det_i8 q = det_requant_i8(acc + bias, mult, shift, dst_zp);
    return lut ? (det_i8)lut[(det_u8)q] : q;
}

/* -------------------------------------------------------------------------
 * AZD2 Pure Static-INT8 Operators
 * ------------------------------------------------------------------------- */
static void azd2_op_conv1x1(const det_i8 *inp, det_i8 *out,
                            int H, int W, int ic, int oc,
                            const det_i8 *wq, const det_i32 *bi,
                            const det_i32 *qm, const det_i8 *sh,
                            int dst_zp, const det_u8 *lut) {
    int npix = H * W;
    int c, p;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    int n4 = ic >> 2;
#endif

    /* OC-outer (step 4) keeps the 4 weight rows hot in L1 cache across pixels */
    c = 0;
    if ((ic & 3) == 0) {
        for (; c + 3 < oc; c += 4) {
            const det_i8 *w0 = wq + (c + 0) * ic;
            const det_i8 *w1 = wq + (c + 1) * ic;
            const det_i8 *w2 = wq + (c + 2) * ic;
            const det_i8 *w3 = wq + (c + 3) * ic;
            det_i32 b0 = bi[c + 0], b1 = bi[c + 1], b2 = bi[c + 2], b3 = bi[c + 3];
            det_i32 m0 = qm[c + 0], m1 = qm[c + 1], m2 = qm[c + 2], m3 = qm[c + 3];
            int s0 = (int)sh[c + 0], s1 = (int)sh[c + 1], s2 = (int)sh[c + 2], s3 = (int)sh[c + 3];

            for (p = 0; p + 1 < npix; p += 2) {
                det_i32 r0[4], r1[4];
                det_i8 *op0 = out + p * oc + c;
                det_i8 *op1 = out + (p + 1) * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                det_dot1x1_2px_4oc((const det_u32 *)(inp + p * ic),
                                   (const det_u32 *)(inp + (p + 1) * ic),
                                   (const det_u32 *)w0, (const det_u32 *)w1,
                                   (const det_u32 *)w2, (const det_u32 *)w3,
                                   n4, r0, r1);
#else
                det_dot1x1_2px_4oc_i8(inp + p * ic, inp + (p + 1) * ic,
                                      w0, w1, w2, w3, ic, r0, r1);
#endif
                op0[0] = azd2_finish_val(r0[0], b0, m0, s0, dst_zp, lut);
                op0[1] = azd2_finish_val(r0[1], b1, m1, s1, dst_zp, lut);
                op0[2] = azd2_finish_val(r0[2], b2, m2, s2, dst_zp, lut);
                op0[3] = azd2_finish_val(r0[3], b3, m3, s3, dst_zp, lut);
                op1[0] = azd2_finish_val(r1[0], b0, m0, s0, dst_zp, lut);
                op1[1] = azd2_finish_val(r1[1], b1, m1, s1, dst_zp, lut);
                op1[2] = azd2_finish_val(r1[2], b2, m2, s2, dst_zp, lut);
                op1[3] = azd2_finish_val(r1[3], b3, m3, s3, dst_zp, lut);
            }
            if (p < npix) {
                det_i32 a0, a1, a2, a3;
                det_i8 *op = out + p * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                det_dot1x1_4oc((const det_u32 *)(inp + p * ic),
                               (const det_u32 *)w0, (const det_u32 *)w1,
                               (const det_u32 *)w2, (const det_u32 *)w3,
                               n4, &a0, &a1, &a2, &a3);
#else
                det_dot1x1_4oc(inp + p * ic, w0, w1, w2, w3, ic, &a0, &a1, &a2, &a3);
#endif
                op[0] = azd2_finish_val(a0, b0, m0, s0, dst_zp, lut);
                op[1] = azd2_finish_val(a1, b1, m1, s1, dst_zp, lut);
                op[2] = azd2_finish_val(a2, b2, m2, s2, dst_zp, lut);
                op[3] = azd2_finish_val(a3, b3, m3, s3, dst_zp, lut);
            }
        }
    }
    /* Remainder output channels (e.g. oc=6 -> c=4,5) */
    for (; c < oc; c++) {
        const det_i8 *wp = wq + c * ic;
        det_i32 bc = bi[c], mc = qm[c];
        int sc = (int)sh[c];
        for (p = 0; p < npix; p++) {
            const det_i8 *ap = inp + p * ic;
            det_i32 acc = 0;
            int k;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
            if ((ic & 3) == 0) {
                const det_u32 *a32 = (const det_u32 *)ap;
                const det_u32 *w32 = (const det_u32 *)wp;
                for (k = 0; k < n4; k++) acc = det_dot4_step(a32[k], w32[k], acc);
            } else
#endif
            {
                for (k = 0; k < ic; k++) acc += (det_i32)ap[k] * (det_i32)wp[k];
            }
            out[p * oc + c] = azd2_finish_val(acc, bc, mc, sc, dst_zp, lut);
        }
    }
}

static void azd2_pack_patch3x3(const det_i8 *inp, det_i8 *dst,
                               int H, int W, int ic, int iy0, int ix0,
                               det_i8 in_zp, int kdim_pad) {
    int ky, kx, pi = 0;
    for (ky = 0; ky < 3; ky++) {
        int iy = iy0 + ky;
        if ((det_u32)iy >= (det_u32)H) {
            det_fill_i8(dst + pi, in_zp, 3 * ic);
            pi += 3 * ic;
            continue;
        }
        for (kx = 0; kx < 3; kx++) {
            int ix = ix0 + kx;
            if ((det_u32)ix < (det_u32)W) {
                det_copy_i8(dst + pi, inp + (iy * W + ix) * ic, ic);
            } else {
                det_fill_i8(dst + pi, in_zp, ic);
            }
            pi += ic;
        }
    }
    while (pi < kdim_pad) dst[pi++] = 0;
}

/* Row-tiled L1-cache-friendly Conv3x3 (stride 1 or 2, pad 1, pure INT8 SMLAD).
 * For interior stride-1 pixels with ic%4==0, executes ZERO-copy 3-row SMLAD! */
static void azd2_op_conv3x3(const det_i8 *inp, det_i8 *out, det_i8 *work,
                            int H, int W, int ic, int oc, int stride, int pad,
                            det_i8 in_zp,
                            const det_i8 *wq, const det_i32 *bi,
                            const det_i32 *qm, const det_i8 *sh,
                            int dst_zp, const det_u8 *lut) {
    int OH = (H + 2 * pad - 3) / stride + 1;
    int OW = (W + 2 * pad - 3) / stride + 1;
    int kdim = 9 * ic;
    int kdim_pad = (kdim + 3) & ~3;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    int n4 = kdim_pad >> 2;
#endif
    int oy, ox, c;

    if (stride == 1 && pad == 1 && (ic & 3) == 0 && (oc & 3) == 0 && OH >= 3 && OW >= 3) {
        int row_b = 3 * ic;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
        int row_n4 = row_b >> 2;
#endif
        det_i8 *col_l = work;
        det_i8 *col_r = work + kdim_pad;
        for (oy = 0; oy < OH; oy++) {
            det_i8 *out_row = out + oy * OW * oc;
            if (oy >= 1 && oy <= H - 2) {
                /* Pack only left (ox=0) and right (ox=OW-1) border pixels once per row */
                azd2_pack_patch3x3(inp, col_l, H, W, ic, oy - 1, -1, in_zp, kdim_pad);
                azd2_pack_patch3x3(inp, col_r, H, W, ic, oy - 1, OW - 2, in_zp, kdim_pad);
                const det_i8 *ir0 = inp + (oy - 1) * W * ic;
                const det_i8 *ir1 = inp + (oy    ) * W * ic;
                const det_i8 *ir2 = inp + (oy + 1) * W * ic;

                for (c = 0; c < oc; c += 4) {
                    const det_i8 *w0 = wq + (c + 0) * kdim_pad;
                    const det_i8 *w1 = wq + (c + 1) * kdim_pad;
                    const det_i8 *w2 = wq + (c + 2) * kdim_pad;
                    const det_i8 *w3 = wq + (c + 3) * kdim_pad;
                    det_i32 b0 = bi[c + 0], b1 = bi[c + 1], b2 = bi[c + 2], b3 = bi[c + 3];
                    det_i32 m0 = qm[c + 0], m1 = qm[c + 1], m2 = qm[c + 2], m3 = qm[c + 3];
                    int s0 = (int)sh[c + 0], s1 = (int)sh[c + 1], s2 = (int)sh[c + 2], s3 = (int)sh[c + 3];
                    det_i32 r0[4], r1[4];

                    /* Left + right border pair in one 2px x 4oc call! */
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                    det_dot1x1_2px_4oc((const det_u32 *)col_l, (const det_u32 *)col_r,
                                       (const det_u32 *)w0, (const det_u32 *)w1,
                                       (const det_u32 *)w2, (const det_u32 *)w3,
                                       n4, r0, r1);
#else
                    det_dot1x1_2px_4oc_i8(col_l, col_r, w0, w1, w2, w3, kdim_pad, r0, r1);
#endif
                    out_row[c + 0] = azd2_finish_val(r0[0], b0, m0, s0, dst_zp, lut);
                    out_row[c + 1] = azd2_finish_val(r0[1], b1, m1, s1, dst_zp, lut);
                    out_row[c + 2] = azd2_finish_val(r0[2], b2, m2, s2, dst_zp, lut);
                    out_row[c + 3] = azd2_finish_val(r0[3], b3, m3, s3, dst_zp, lut);
                    out_row[(OW - 1) * oc + c + 0] = azd2_finish_val(r1[0], b0, m0, s0, dst_zp, lut);
                    out_row[(OW - 1) * oc + c + 1] = azd2_finish_val(r1[1], b1, m1, s1, dst_zp, lut);
                    out_row[(OW - 1) * oc + c + 2] = azd2_finish_val(r1[2], b2, m2, s2, dst_zp, lut);
                    out_row[(OW - 1) * oc + c + 3] = azd2_finish_val(r1[3], b3, m3, s3, dst_zp, lut);

                    /* Zero-copy interior pixels ox = 1 .. OW-2 */
                    for (ox = 1; ox + 1 < OW - 1; ox += 2) {
                        int offa = (ox - 1) * ic;
                        int offb = ox * ic;
                        det_i8 *op0 = out_row + ox * oc + c;
                        det_i8 *op1 = out_row + (ox + 1) * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                        det_dot3row_2px_4oc((const det_u32 *)(ir0 + offa),
                                            (const det_u32 *)(ir1 + offa),
                                            (const det_u32 *)(ir2 + offa),
                                            (const det_u32 *)(ir0 + offb),
                                            (const det_u32 *)(ir1 + offb),
                                            (const det_u32 *)(ir2 + offb),
                                            (const det_u32 *)w0, (const det_u32 *)w1,
                                            (const det_u32 *)w2, (const det_u32 *)w3,
                                            row_n4, r0, r1);
#else
                        det_dot3row_2px_4oc_i8(ir0 + offa, ir1 + offa, ir2 + offa,
                                               ir0 + offb, ir1 + offb, ir2 + offb,
                                               w0, w1, w2, w3, row_b, r0, r1);
#endif
                        op0[0] = azd2_finish_val(r0[0], b0, m0, s0, dst_zp, lut);
                        op0[1] = azd2_finish_val(r0[1], b1, m1, s1, dst_zp, lut);
                        op0[2] = azd2_finish_val(r0[2], b2, m2, s2, dst_zp, lut);
                        op0[3] = azd2_finish_val(r0[3], b3, m3, s3, dst_zp, lut);
                        op1[0] = azd2_finish_val(r1[0], b0, m0, s0, dst_zp, lut);
                        op1[1] = azd2_finish_val(r1[1], b1, m1, s1, dst_zp, lut);
                        op1[2] = azd2_finish_val(r1[2], b2, m2, s2, dst_zp, lut);
                        op1[3] = azd2_finish_val(r1[3], b3, m3, s3, dst_zp, lut);
                    }
                    if (ox < OW - 1) {
                        /* Odd interior tail pixel (when OW is odd) */
                        det_i32 a0 = 0, a1 = 0, a2 = 0, a3 = 0;
                        int offa = (ox - 1) * ic;
                        det_i8 *op = out_row + ox * oc + c;
                        const det_i8 *ra[3] = { ir0 + offa, ir1 + offa, ir2 + offa };
                        int ky;
                        for (ky = 0; ky < 3; ky++) {
                            det_i32 t0, t1, t2, t3;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                            det_dot1x1_4oc((const det_u32 *)ra[ky],
                                           (const det_u32 *)(w0 + ky * row_b),
                                           (const det_u32 *)(w1 + ky * row_b),
                                           (const det_u32 *)(w2 + ky * row_b),
                                           (const det_u32 *)(w3 + ky * row_b),
                                           row_n4, &t0, &t1, &t2, &t3);
#else
                            det_dot1x1_4oc(ra[ky],
                                           w0 + ky * row_b, w1 + ky * row_b,
                                           w2 + ky * row_b, w3 + ky * row_b,
                                           row_b, &t0, &t1, &t2, &t3);
#endif
                            a0 += t0; a1 += t1; a2 += t2; a3 += t3;
                        }
                        op[0] = azd2_finish_val(a0, b0, m0, s0, dst_zp, lut);
                        op[1] = azd2_finish_val(a1, b1, m1, s1, dst_zp, lut);
                        op[2] = azd2_finish_val(a2, b2, m2, s2, dst_zp, lut);
                        op[3] = azd2_finish_val(a3, b3, m3, s3, dst_zp, lut);
                    }
                }
                continue;
            }
            /* Top (oy=0) or bottom (oy=OH-1) border row: pack row once into work[] */
            for (ox = 0; ox < OW; ox++) {
                azd2_pack_patch3x3(inp, work + ox * kdim_pad, H, W, ic, oy - 1, ox - 1, in_zp, kdim_pad);
            }
            for (c = 0; c < oc; c += 4) {
                const det_i8 *w0 = wq + (c + 0) * kdim_pad;
                const det_i8 *w1 = wq + (c + 1) * kdim_pad;
                const det_i8 *w2 = wq + (c + 2) * kdim_pad;
                const det_i8 *w3 = wq + (c + 3) * kdim_pad;
                det_i32 b0 = bi[c + 0], b1 = bi[c + 1], b2 = bi[c + 2], b3 = bi[c + 3];
                det_i32 m0 = qm[c + 0], m1 = qm[c + 1], m2 = qm[c + 2], m3 = qm[c + 3];
                int s0 = (int)sh[c + 0], s1 = (int)sh[c + 1], s2 = (int)sh[c + 2], s3 = (int)sh[c + 3];
                for (ox = 0; ox + 1 < OW; ox += 2) {
                    det_i32 r0[4], r1[4];
                    det_i8 *op0 = out_row + ox * oc + c;
                    det_i8 *op1 = out_row + (ox + 1) * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                    det_dot1x1_2px_4oc((const det_u32 *)(work + ox * kdim_pad),
                                       (const det_u32 *)(work + (ox + 1) * kdim_pad),
                                       (const det_u32 *)w0, (const det_u32 *)w1,
                                       (const det_u32 *)w2, (const det_u32 *)w3,
                                       n4, r0, r1);
#else
                    det_dot1x1_2px_4oc_i8(work + ox * kdim_pad, work + (ox + 1) * kdim_pad,
                                          w0, w1, w2, w3, kdim_pad, r0, r1);
#endif
                    op0[0] = azd2_finish_val(r0[0], b0, m0, s0, dst_zp, lut);
                    op0[1] = azd2_finish_val(r0[1], b1, m1, s1, dst_zp, lut);
                    op0[2] = azd2_finish_val(r0[2], b2, m2, s2, dst_zp, lut);
                    op0[3] = azd2_finish_val(r0[3], b3, m3, s3, dst_zp, lut);
                    op1[0] = azd2_finish_val(r1[0], b0, m0, s0, dst_zp, lut);
                    op1[1] = azd2_finish_val(r1[1], b1, m1, s1, dst_zp, lut);
                    op1[2] = azd2_finish_val(r1[2], b2, m2, s2, dst_zp, lut);
                    op1[3] = azd2_finish_val(r1[3], b3, m3, s3, dst_zp, lut);
                }
                if (ox < OW) {
                    det_i32 a0, a1, a2, a3;
                    det_i8 *op = out_row + ox * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                    det_dot1x1_4oc((const det_u32 *)(work + ox * kdim_pad),
                                   (const det_u32 *)w0, (const det_u32 *)w1,
                                   (const det_u32 *)w2, (const det_u32 *)w3,
                                   n4, &a0, &a1, &a2, &a3);
#else
                    det_dot1x1_4oc(work + ox * kdim_pad, w0, w1, w2, w3, kdim_pad, &a0, &a1, &a2, &a3);
#endif
                    op[0] = azd2_finish_val(a0, b0, m0, s0, dst_zp, lut);
                    op[1] = azd2_finish_val(a1, b1, m1, s1, dst_zp, lut);
                    op[2] = azd2_finish_val(a2, b2, m2, s2, dst_zp, lut);
                    op[3] = azd2_finish_val(a3, b3, m3, s3, dst_zp, lut);
                }
            }
        }
        return;
    }

    /* General row-tiled im2col Conv3x3 (stride 2 downsamplers, stem ic=3, etc.) */
    for (oy = 0; oy < OH; oy++) {
        int iy0 = oy * stride - pad;
        det_i8 *out_row = out + oy * OW * oc;
        for (ox = 0; ox < OW; ox++) {
            azd2_pack_patch3x3(inp, work + ox * kdim_pad, H, W, ic, iy0, ox * stride - pad, in_zp, kdim_pad);
        }
        c = 0;
        for (; c + 3 < oc; c += 4) {
            const det_i8 *w0 = wq + (c + 0) * kdim_pad;
            const det_i8 *w1 = wq + (c + 1) * kdim_pad;
            const det_i8 *w2 = wq + (c + 2) * kdim_pad;
            const det_i8 *w3 = wq + (c + 3) * kdim_pad;
            det_i32 b0 = bi[c + 0], b1 = bi[c + 1], b2 = bi[c + 2], b3 = bi[c + 3];
            det_i32 m0 = qm[c + 0], m1 = qm[c + 1], m2 = qm[c + 2], m3 = qm[c + 3];
            int s0 = (int)sh[c + 0], s1 = (int)sh[c + 1], s2 = (int)sh[c + 2], s3 = (int)sh[c + 3];
            for (ox = 0; ox + 1 < OW; ox += 2) {
                det_i32 r0[4], r1[4];
                det_i8 *op0 = out_row + ox * oc + c;
                det_i8 *op1 = out_row + (ox + 1) * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                det_dot1x1_2px_4oc((const det_u32 *)(work + ox * kdim_pad),
                                   (const det_u32 *)(work + (ox + 1) * kdim_pad),
                                   (const det_u32 *)w0, (const det_u32 *)w1,
                                   (const det_u32 *)w2, (const det_u32 *)w3,
                                   n4, r0, r1);
#else
                det_dot1x1_2px_4oc_i8(work + ox * kdim_pad, work + (ox + 1) * kdim_pad,
                                      w0, w1, w2, w3, kdim_pad, r0, r1);
#endif
                op0[0] = azd2_finish_val(r0[0], b0, m0, s0, dst_zp, lut);
                op0[1] = azd2_finish_val(r0[1], b1, m1, s1, dst_zp, lut);
                op0[2] = azd2_finish_val(r0[2], b2, m2, s2, dst_zp, lut);
                op0[3] = azd2_finish_val(r0[3], b3, m3, s3, dst_zp, lut);
                op1[0] = azd2_finish_val(r1[0], b0, m0, s0, dst_zp, lut);
                op1[1] = azd2_finish_val(r1[1], b1, m1, s1, dst_zp, lut);
                op1[2] = azd2_finish_val(r1[2], b2, m2, s2, dst_zp, lut);
                op1[3] = azd2_finish_val(r1[3], b3, m3, s3, dst_zp, lut);
            }
            if (ox < OW) {
                det_i32 a0, a1, a2, a3;
                det_i8 *op = out_row + ox * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                det_dot1x1_4oc((const det_u32 *)(work + ox * kdim_pad),
                               (const det_u32 *)w0, (const det_u32 *)w1,
                               (const det_u32 *)w2, (const det_u32 *)w3,
                               n4, &a0, &a1, &a2, &a3);
#else
                det_dot1x1_4oc(work + ox * kdim_pad, w0, w1, w2, w3, kdim_pad, &a0, &a1, &a2, &a3);
#endif
                op[0] = azd2_finish_val(a0, b0, m0, s0, dst_zp, lut);
                op[1] = azd2_finish_val(a1, b1, m1, s1, dst_zp, lut);
                op[2] = azd2_finish_val(a2, b2, m2, s2, dst_zp, lut);
                op[3] = azd2_finish_val(a3, b3, m3, s3, dst_zp, lut);
            }
        }
        for (; c < oc; c++) {
            const det_i8 *wp = wq + c * kdim_pad;
            det_i32 bc = bi[c], mc = qm[c];
            int sc = (int)sh[c];
            for (ox = 0; ox < OW; ox++) {
                const det_i8 *ap = work + ox * kdim_pad;
                det_i32 acc = 0;
                int k;
                for (k = 0; k < kdim; k++) acc += (det_i32)ap[k] * (det_i32)wp[k];
                out_row[ox * oc + c] = azd2_finish_val(acc, bc, mc, sc, dst_zp, lut);
            }
        }
    }
}

/* ConvTranspose2d k=2, s=2 (Proto upsample): 4 independent 1x1 SMLAD GEMMs */
static void azd2_op_convt2x2(const det_i8 *inp, det_i8 *out,
                             int H, int W, int ic, int oc,
                             const det_i8 *wq, const det_i32 *bi,
                             const det_i32 *qm, const det_i8 *sh,
                             int dst_zp) {
    int OW = W << 1;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    int n4 = ic >> 2;
#endif
    int sp, c, iy, ix;
    for (sp = 0; sp < 4; sp++) {
        int ky = sp >> 1;
        int kx = sp & 1;
        const det_i8  *wsp = wq + sp * oc * ic;
        const det_i32 *bsp = bi + sp * oc;
        const det_i32 *msp = qm + sp * oc;
        const det_i8  *ssp = sh + sp * oc;
        for (c = 0; c + 3 < oc; c += 4) {
            const det_i8 *w0 = wsp + (c + 0) * ic;
            const det_i8 *w1 = wsp + (c + 1) * ic;
            const det_i8 *w2 = wsp + (c + 2) * ic;
            const det_i8 *w3 = wsp + (c + 3) * ic;
            det_i32 b0 = bsp[c + 0], b1 = bsp[c + 1], b2 = bsp[c + 2], b3 = bsp[c + 3];
            det_i32 m0 = msp[c + 0], m1 = msp[c + 1], m2 = msp[c + 2], m3 = msp[c + 3];
            int s0 = (int)ssp[c + 0], s1 = (int)ssp[c + 1], s2 = (int)ssp[c + 2], s3 = (int)ssp[c + 3];
            for (iy = 0; iy < H; iy++) {
                const det_i8 *in_row = inp + iy * W * ic;
                det_i8 *o_row = out + (iy * 2 + ky) * OW * oc;
                for (ix = 0; ix + 1 < W; ix += 2) {
                    det_i32 r0[4], r1[4];
                    det_i8 *op0 = o_row + (ix * 2 + kx) * oc + c;
                    det_i8 *op1 = o_row + ((ix + 1) * 2 + kx) * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                    det_dot1x1_2px_4oc((const det_u32 *)(in_row + ix * ic),
                                       (const det_u32 *)(in_row + (ix + 1) * ic),
                                       (const det_u32 *)w0, (const det_u32 *)w1,
                                       (const det_u32 *)w2, (const det_u32 *)w3,
                                       n4, r0, r1);
#else
                    det_dot1x1_2px_4oc_i8(in_row + ix * ic, in_row + (ix + 1) * ic,
                                          w0, w1, w2, w3, ic, r0, r1);
#endif
                    op0[0] = det_requant_i8(r0[0] + b0, m0, s0, dst_zp);
                    op0[1] = det_requant_i8(r0[1] + b1, m1, s1, dst_zp);
                    op0[2] = det_requant_i8(r0[2] + b2, m2, s2, dst_zp);
                    op0[3] = det_requant_i8(r0[3] + b3, m3, s3, dst_zp);
                    op1[0] = det_requant_i8(r1[0] + b0, m0, s0, dst_zp);
                    op1[1] = det_requant_i8(r1[1] + b1, m1, s1, dst_zp);
                    op1[2] = det_requant_i8(r1[2] + b2, m2, s2, dst_zp);
                    op1[3] = det_requant_i8(r1[3] + b3, m3, s3, dst_zp);
                }
                if (ix < W) {
                    det_i32 a0, a1, a2, a3;
                    det_i8 *op = o_row + (ix * 2 + kx) * oc + c;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                    det_dot1x1_4oc((const det_u32 *)(in_row + ix * ic),
                                   (const det_u32 *)w0, (const det_u32 *)w1,
                                   (const det_u32 *)w2, (const det_u32 *)w3,
                                   n4, &a0, &a1, &a2, &a3);
#else
                    det_dot1x1_4oc(in_row + ix * ic, w0, w1, w2, w3, ic, &a0, &a1, &a2, &a3);
#endif
                    op[0] = det_requant_i8(a0 + b0, m0, s0, dst_zp);
                    op[1] = det_requant_i8(a1 + b1, m1, s1, dst_zp);
                    op[2] = det_requant_i8(a2 + b2, m2, s2, dst_zp);
                    op[3] = det_requant_i8(a3 + b3, m3, s3, dst_zp);
                }
            }
        }
    }
}

static void azd2_op_maxpool5s1p2(const det_i8 *inp, det_i8 *out, int H, int W, int C) {
    int oy, ox, ky, kx, c;
    for (oy = 0; oy < H; oy++) {
        for (ox = 0; ox < W; ox++) {
            det_i8 *op = out + (oy * W + ox) * C;
            det_fill_i8(op, -128, C);
            for (ky = -2; ky <= 2; ky++) {
                int iy = oy + ky;
                if ((det_u32)iy >= (det_u32)H) continue;
                for (kx = -2; kx <= 2; kx++) {
                    int ix = ox + kx;
                    const det_i8 *ip;
                    if ((det_u32)ix >= (det_u32)W) continue;
                    ip = inp + (iy * W + ix) * C;
                    for (c = 0; c < C; c++) {
                        if (ip[c] > op[c]) op[c] = ip[c];
                    }
                }
            }
        }
    }
}

static void azd2_op_upsample2x(const det_i8 *inp, det_i8 *out, int H, int W, int C) {
    int OW = W << 1;
    int y, x;
    for (y = 0; y < H; y++) {
        const det_i8 *in_row = inp + y * W * C;
        det_i8 *o_row0 = out + (y * 2) * OW * C;
        det_i8 *o_row1 = out + (y * 2 + 1) * OW * C;
        for (x = 0; x < W; x++) {
            const det_i8 *sp = in_row + x * C;
            det_copy_i8(o_row0 + (x * 2) * C, sp, C);
            det_copy_i8(o_row0 + (x * 2 + 1) * C, sp, C);
        }
        det_copy_i8(o_row1, o_row0, OW * C);
    }
}

static void azd2_op_split(const det_i8 *inp, det_i8 *o0, det_i8 *o1, int npix, int ch) {
    int p, c2 = ch << 1;
    for (p = 0; p < npix; p++) {
        const det_i8 *sp = inp + p * c2;
        det_copy_i8(o0 + p * ch, sp, ch);
        det_copy_i8(o1 + p * ch, sp + ch, ch);
    }
}

static void azd2_op_concat(const det_i8 *const *inps, det_i8 *out, int npix,
                           int n_in, const int *c_list, const det_u8 *luts) {
    int tot = 0, k, p, j;
    for (k = 0; k < n_in; k++) tot += c_list[k];
    if (!luts) {
        for (p = 0; p < npix; p++) {
            det_i8 *op = out + p * tot;
            int off = 0;
            for (k = 0; k < n_in; k++) {
                int ck = c_list[k];
                det_copy_i8(op + off, inps[k] + p * ck, ck);
                off += ck;
            }
        }
    } else {
        for (p = 0; p < npix; p++) {
            det_i8 *op = out + p * tot;
            int off = 0;
            for (k = 0; k < n_in; k++) {
                int ck = c_list[k];
                const det_i8 *sp = inps[k] + p * ck;
                const det_u8 *lk = luts + k * 256;
                det_i8 *dp = op + off;
                for (j = 0; j < ck; j++) dp[j] = (det_i8)lk[(det_u8)sp[j]];
                off += ck;
            }
        }
    }
}

static void azd2_op_add(const det_i8 *a, const det_i8 *b, det_i8 *out,
                        int n, det_i32 ma, det_i32 mb, det_i32 cbias) {
    int i;
    for (i = 0; i < n; i++) {
        det_i32 v = ((det_i32)a[i] * ma + (det_i32)b[i] * mb + cbias) >> 14;
        if (v < -128) v = -128;
        if (v > 127) v = 127;
        out[i] = (det_i8)v;
    }
}

/* -------------------------------------------------------------------------
 * AZD2 Silhouette Contour Tracer (Largest Component + Moore-Neighbor + DP)
 * Uses ctx->qa_buf workspace (zero large stack arrays!).
 * ------------------------------------------------------------------------- */
typedef struct {
    int x0, y0, x1, y1;
    float score;
    unsigned char cls;
    unsigned short dist_cm;
    short lat_cm;
    unsigned short sigma_rho_q12;
    unsigned short ang_size_q12;
    short contact_u, contact_v;
    unsigned char flags;
    int scale;
    int gy;
    int gx;
    unsigned char poly_n;
    short poly_x[AZERA_DET_POLY_MAX];
    short poly_y[AZERA_DET_POLY_MAX];
} DET_CAND;

static void det_copy_cand(DET_CAND *d, const DET_CAND *s) {
    int k;
    d->x0 = s->x0; d->y0 = s->y0; d->x1 = s->x1; d->y1 = s->y1;
    d->score = s->score; d->cls = s->cls; d->dist_cm = s->dist_cm;
    d->lat_cm = s->lat_cm;
    d->sigma_rho_q12 = s->sigma_rho_q12;
    d->ang_size_q12 = s->ang_size_q12;
    d->contact_u = s->contact_u;
    d->contact_v = s->contact_v;
    d->flags = s->flags;
    d->scale = s->scale; d->gy = s->gy; d->gx = s->gx;
    d->poly_n = s->poly_n;
    for (k = 0; k < (int)s->poly_n && k < AZERA_DET_POLY_MAX; k++) {
        d->poly_x[k] = s->poly_x[k];
        d->poly_y[k] = s->poly_y[k];
    }
}

static int azd2_proto_dot(const det_i8 *proto, int PW, int px, int py, int p_zp, const int *mc_i) {
    const det_i8 *pv = proto + (py * PW + px) * 32;
    int k, dot = 0;
    for (k = 0; k < 32; k++) dot += ((int)pv[k] - p_zp) * mc_i[k];
    return dot;
}

/* Iterative Douglas-Peucker on open polyline [0..n-1] -> marks keep[] flags. */
static void det_dp_open(const short *px, const short *py, int n, int eps_sq, det_u8 *keep) {
    int st_a[64], st_b[64];
    int sp = 0;
    if (n <= 2) return;
    st_a[sp] = 0; st_b[sp] = n - 1; sp++;
    while (sp > 0) {
        int a, b, i, best_i = -1;
        long long dx, dy, len2, best_num = -1;
        sp--;
        a = st_a[sp]; b = st_b[sp];
        if (b <= a + 1) continue;
        dx = (long long)px[b] - (long long)px[a];
        dy = (long long)py[b] - (long long)py[a];
        len2 = dx * dx + dy * dy;
        for (i = a + 1; i < b; i++) {
            long long num;
            if (len2 == 0) {
                long long ux = (long long)px[i] - (long long)px[a];
                long long uy = (long long)py[i] - (long long)py[a];
                num = ux * ux + uy * uy;
            } else {
                long long cross = ((long long)px[i] - (long long)px[a]) * dy
                                - ((long long)py[i] - (long long)py[a]) * dx;
                num = cross * cross;
            }
            if (num > best_num) { best_num = num; best_i = i; }
        }
        if (best_i > a && best_num > (long long)eps_sq * (len2 > 0 ? len2 : 1LL)) {
            keep[best_i] = 1;
            if (sp + 2 <= 64) {
                st_a[sp] = a; st_b[sp] = best_i; sp++;
                st_a[sp] = best_i; st_b[sp] = b; sp++;
            }
        }
    }
}

/* Compute cropped prototype mask, extract largest component, estimate ground-contact
 * distance from the 95th-percentile lowest mask pixels, and trace 3..24 vertex contour. */
static void azd2_extract_mask_and_contour(AZERA_DET_CTX *ctx, DET_CAND *cand, int PH, int PW) {
    const det_i8 *proto = ctx->slots_i8[ctx->proto_slot];
    const det_i8 *mc_slot = ctx->slots_i8[ctx->mc_slots[cand->scale]];
    int gw = ctx->in_w >> (3 + cand->scale);
    const det_i8 *mc_vec = mc_slot + (cand->gy * gw + cand->gx) * 32;
    int p_zp = ctx->head_zp[9];
    int m_zp = ctx->head_zp[6 + cand->scale];
    int mc_i[32];
    int PWP = PW + 2, PHP = PH + 2;
    int grid_sz = PWP * PHP;

    /* Carve workspace from ctx->qa_buf (48 KiB available -> plenty for <= 96x96 proto grid) */
    det_u8 *mask   = (det_u8 *)ctx->qa_buf;                          /* grid_sz bytes */
    det_u8 *vis    = mask + ((grid_sz + 15) & ~15);                  /* grid_sz bytes */
    short  *bfs_q  = (short *)(vis + ((grid_sz + 15) & ~15));        /* max 4096*2 shorts */
    short  *tr_x   = bfs_q + 8192;                                   /* 512 shorts */
    short  *tr_y   = tr_x + 512;                                     /* 512 shorts */
    short  *cl_x   = tr_y + 512;                                     /* 512 shorts */
    short  *cl_y   = cl_x + 512;                                     /* 512 shorts */
    det_u8 *keep   = (det_u8 *)(cl_y + 512);                         /* 512 bytes */

    int px0, py0, px1, py1, py, px, k;
    int best_comp_cnt = 0, best_comp_id = 0, comp_id = 0;

    cand->poly_n = 0;
    if (grid_sz > 8192) return;

    for (k = 0; k < 32; k++) mc_i[k] = (int)mc_vec[k] - m_zp;
    for (k = 0; k < grid_sz; k++) { mask[k] = 0; vis[k] = 0; }

    px0 = (cand->x0 * PW) / 1000;
    py0 = (cand->y0 * PH) / 1000;
    px1 = (cand->x1 * PW + 999) / 1000;
    py1 = (cand->y1 * PH + 999) / 1000;
    px0 = det_clamp_i(px0, 0, PW - 1);
    py0 = det_clamp_i(py0, 0, PH - 1);
    px1 = det_clamp_i(px1, px0 + 1, PW);
    py1 = det_clamp_i(py1, py0 + 1, PH);

    /* 1. Evaluate cropped integer dot product proto · coeff > 0 into 1-px padded mask */
    for (py = py0; py < py1; py++) {
        const det_i8 *prow = proto + py * PW * 32;
        det_u8 *mrow = mask + (py + 1) * PWP + 1;
        for (px = px0; px < px1; px++) {
            const det_i8 *pv = prow + px * 32;
            int dot = 0;
            for (k = 0; k < 32; k++) dot += ((int)pv[k] - p_zp) * mc_i[k];
            if (dot > 0) mrow[px] = 1;
        }
    }

    /* 2. Find largest 4-connected foreground component (rejects tiny noise islands) */
    for (py = py0; py < py1; py++) {
        for (px = px0; px < px1; px++) {
            int idx = (py + 1) * PWP + (px + 1);
            int head = 0, tail = 0;
            if (!mask[idx] || vis[idx]) continue;
            comp_id++;
            if (comp_id > 250) break;
            vis[idx] = (det_u8)comp_id;
            bfs_q[tail++] = (short)idx;
            while (head < tail) {
                int cur = (int)bfs_q[head++];
                int nb[4];
                int d;
                nb[0] = cur - 1; nb[1] = cur + 1; nb[2] = cur - PWP; nb[3] = cur + PWP;
                for (d = 0; d < 4; d++) {
                    int ni = nb[d];
                    if (mask[ni] && !vis[ni] && tail < 8192) {
                        vis[ni] = (det_u8)comp_id;
                        bfs_q[tail++] = (short)ni;
                    }
                }
            }
            if (tail > best_comp_cnt) {
                best_comp_cnt = tail;
                best_comp_id = comp_id;
            }
        }
    }
    if (best_comp_cnt < 4) return;

    /* Clear non-primary components & run Layer 2 sub-pixel prototype logit zero-crossing */
    {
        int total_fg = 0;
        int sx = -1, sy = -1;
        int col_px[96];
        float col_u[96], col_y[96];
        int n_cols = 0;

        for (py = py0; py < py1; py++) {
            int row_off = (py + 1) * PWP + 1;
            for (px = px0; px < px1; px++) {
                if (vis[row_off + px] == (det_u8)best_comp_id) {
                    mask[row_off + px] = 1;
                    if (sx < 0) { sx = px + 1; sy = py + 1; }
                    total_fg++;
                } else {
                    mask[row_off + px] = 0;
                }
            }
        }
        if (sx < 0 || total_fg < 4) return;

        /* Layer 2A: Sub-pixel prototype logit zero-crossing per foreground column */
        for (px = px0; px < px1 && n_cols < 96; px++) {
            int py_max = -1;
            for (py = py1 - 1; py >= py0; py--) {
                if (mask[(py + 1) * PWP + (px + 1)]) {
                    py_max = py;
                    break;
                }
            }
            if (py_max >= py0) {
                int d_in = azd2_proto_dot(proto, PW, px, py_max, p_zp, mc_i);
                float y_sub;
                float u_norm, v_norm;
                if (py_max + 1 < PH) {
                    int d_out = azd2_proto_dot(proto, PW, px, py_max + 1, p_zp, mc_i);
                    if (d_in > 0 && d_out <= 0) {
                        y_sub = (float)py_max + 0.5f + (float)d_in / (float)(d_in - d_out);
                    } else if (d_in > 0 && d_out > 0) {
                        y_sub = (float)(py_max + 1);
                    } else {
                        y_sub = (float)py_max + 0.5f;
                    }
                } else {
                    y_sub = (float)PH;
                }
                u_norm = ((float)px + 0.5f) * (1000.0f / (float)PW);
                v_norm = y_sub * (1000.0f / (float)PH);
                if (u_norm < (float)cand->x0) u_norm = (float)cand->x0;
                if (u_norm > (float)cand->x1) u_norm = (float)cand->x1;
                if (v_norm < (float)(cand->y0 + 1)) v_norm = (float)(cand->y0 + 1);
                if (v_norm > 1000.0f) v_norm = 1000.0f;
                col_px[n_cols] = px;
                col_u[n_cols] = u_norm;
                col_y[n_cols] = v_norm;
                n_cols++;
            }
        }

        /* Layer 2B: Class-specific shoe-tip / tire-lobe contact + Layer 3 MonoFlex fusion */
        if (n_cols > 0) {
            float u_c = (float)(cand->x0 + cand->x1) * 0.5f;
            float v_c = (float)cand->y1;
            int h_obj_mm = 0, overhang_mm = 0;
            unsigned char base_fl = AZERA_DET_FLAG_IS_SEG;

            if (cand->cls == AZERA_CLS_PERSON) {
                /* Lowest 98.5-99.5th percentile: average bottom 2-3 lowest columns (actual shoes!) */
                int want_k = (n_cols >= 6) ? 3 : (n_cols >= 2 ? 2 : 1);
                int used[96];
                int m, pass;
                float su = 0.0f, sv = 0.0f;
                for (m = 0; m < n_cols; m++) used[m] = 0;
                for (pass = 0; pass < want_k; pass++) {
                    int bi = -1;
                    float by = -1.0f;
                    for (m = 0; m < n_cols; m++) {
                        if (!used[m] && col_y[m] > by) { by = col_y[m]; bi = m; }
                    }
                    if (bi >= 0) {
                        used[bi] = 1;
                        su += col_u[bi];
                        sv += col_y[bi];
                    }
                }
                u_c = su / (float)want_k;
                v_c = sv / (float)want_k;
                h_obj_mm = 0;
                overhang_mm = 0;
            } else {
                /* Vehicle: partition columns into Left tire (0..30%), Center bumper (30..70%), Right tire (70..100%) */
                int px_min = col_px[0];
                int px_max = col_px[n_cols - 1];
                int px_span = px_max - px_min;
                if (n_cols >= 4 && px_span >= 3) {
                    float y_L = -1.0f, u_L = u_c;
                    float y_R = -1.0f, u_R = u_c;
                    float mid_y[96];
                    float sum_um = 0.0f;
                    int n_L = 0, n_R = 0, n_M = 0, m;
                    for (m = 0; m < n_cols; m++) {
                        int pct = ((col_px[m] - px_min) * 100) / px_span;
                        if (pct <= 30) {
                            if (col_y[m] > y_L) { y_L = col_y[m]; u_L = col_u[m]; }
                            n_L++;
                        } else if (pct >= 70) {
                            if (col_y[m] > y_R) { y_R = col_y[m]; u_R = col_u[m]; }
                            n_R++;
                        } else {
                            mid_y[n_M++] = col_y[m];
                            sum_um += col_u[m];
                        }
                    }
                    if (n_L > 0 && n_R > 0 && n_M > 0) {
                        float y_M, u_center, diff_lr;
                        int a, b;
                        /* Insertion sort mid_y for exact median */
                        for (a = 1; a < n_M; a++) {
                            float key = mid_y[a];
                            b = a - 1;
                            while (b >= 0 && mid_y[b] > key) { mid_y[b + 1] = mid_y[b]; b--; }
                            mid_y[b + 1] = key;
                        }
                        y_M = (n_M & 1) ? mid_y[n_M >> 1] : 0.5f * (mid_y[(n_M >> 1) - 1] + mid_y[n_M >> 1]);
                        u_center = sum_um / (float)n_M;
                        diff_lr = det_fabsf(y_L - y_R);

                        if ((y_L - y_M) > 11.0f && (y_R - y_M) > 11.0f && diff_lr <= 18.0f) {
                            /* Case A: Head-on / rear-on with visible tires dipping below bumper */
                            if (y_L >= y_R) { u_c = u_L; v_c = y_L; }
                            else            { u_c = u_R; v_c = y_R; }
                            h_obj_mm = 0;
                            overhang_mm = 450;
                            base_fl |= AZERA_DET_FLAG_TIRE_LOCK;
                        } else if (diff_lr > 18.0f) {
                            /* Case C: Angled / flanking car -> lock directly onto closer corner tire */
                            if (y_L >= y_R) { u_c = u_L; v_c = y_L; }
                            else            { u_c = u_R; v_c = y_R; }
                            h_obj_mm = 0;
                            overhang_mm = 0;
                            base_fl |= AZERA_DET_FLAG_TIRE_LOCK;
                        } else {
                            /* Case B: Flat bottom / obscured tires / high-clearance SUV */
                            u_c = u_center;
                            v_c = y_M;
                            if (y_L > v_c) v_c = y_L;
                            if (y_R > v_c) v_c = y_R;
                            h_obj_mm = 220;
                            overhang_mm = 0;
                        }
                    } else {
                        /* Degenerate zone split -> fall back to Case B max bottom */
                        int m2;
                        float ym = -1.0f, su = 0.0f;
                        for (m2 = 0; m2 < n_cols; m2++) {
                            if (col_y[m2] > ym) ym = col_y[m2];
                            su += col_u[m2];
                        }
                        u_c = su / (float)n_cols;
                        v_c = ym;
                        h_obj_mm = 220;
                        overhang_mm = 0;
                    }
                } else {
                    int m2;
                    float ym = -1.0f, su = 0.0f;
                    for (m2 = 0; m2 < n_cols; m2++) {
                        if (col_y[m2] > ym) ym = col_y[m2];
                        su += col_u[m2];
                    }
                    u_c = su / (float)n_cols;
                    v_c = ym;
                    h_obj_mm = 220;
                    overhang_mm = 0;
                }
            }

            cand->contact_u = (short)det_clamp_i((int)(u_c + 0.5f), 0, 1000);
            cand->contact_v = (short)det_clamp_i((int)(v_c + 0.5f), 0, 1000);
            det_fuse_measurement(cand->x0, cand->y0, cand->x1, cand->y1,
                                 u_c, v_c, h_obj_mm, overhang_mm, cand->cls, base_fl,
                                 ctx->pitch_bias_mrad,
                                 &cand->dist_cm, &cand->lat_cm,
                                 &cand->sigma_rho_q12, &cand->ang_size_q12, &cand->flags);
        }

        /* 3. Moore-Neighbor clockwise outer boundary tracing (exact Jacob's stopping criterion) */
        {
            static const int mdx[8] = { -1, -1,  0,  1,  1,  1,  0, -1 };
            static const int mdy[8] = {  0, -1, -1, -1,  0,  1,  1,  1 };
            int cx = sx, cy = sy;
            int first_nx = -1, first_ny = -1;
            int start_dir = 1; /* West (0) is guaranteed bg since (sx,sy) is top-leftmost fg */
            int ntr = 0;

            for (;;) {
                int found = -1, step;
                int prev_x = cx, prev_y = cy;
                if (ntr < 512) {
                    tr_x[ntr] = (short)cx;
                    tr_y[ntr] = (short)cy;
                    ntr++;
                } else {
                    break;
                }
                for (step = 0; step < 8; step++) {
                    int d = (start_dir + step) & 7;
                    int nx = cx + mdx[d];
                    int ny = cy + mdy[d];
                    if (mask[ny * PWP + nx]) {
                        found = d;
                        cx = nx; cy = ny;
                        break;
                    }
                }
                if (found < 0) break;
                if (first_nx < 0) {
                    first_nx = cx;
                    first_ny = cy;
                } else if (prev_x == sx && prev_y == sy && cx == first_nx && cy == first_ny) {
                    /* Re-entered exact starting directed edge -> pop duplicate (sx, sy) and stop */
                    ntr--;
                    break;
                }
                start_dir = (found & 1) ? ((found + 6) & 7) : ((found + 7) & 7);
            }
            if (ntr < 3) return;

            /* 4. Convert traced grid coordinates to 0..1000 and strip collinear runs */
            {
                int ncl = 0, i;
                for (i = 0; i < ntr; i++) {
                    int gx = ((int)(tr_x[i] - 1) * 2 + 1) * 500 / PW;
                    int gy = ((int)(tr_y[i] - 1) * 2 + 1) * 500 / PH;
                    short nx = (short)det_clamp_i(gx, cand->x0, cand->x1);
                    short ny = (short)det_clamp_i(gy, cand->y0, cand->y1);
                    if (ncl > 0 && cl_x[ncl - 1] == nx && cl_y[ncl - 1] == ny) continue;
                    if (ncl >= 2) {
                        int dx1 = (int)cl_x[ncl - 1] - (int)cl_x[ncl - 2];
                        int dy1 = (int)cl_y[ncl - 1] - (int)cl_y[ncl - 2];
                        int dx2 = (int)nx - (int)cl_x[ncl - 1];
                        int dy2 = (int)ny - (int)cl_y[ncl - 1];
                        if (dx1 * dy2 == dy1 * dx2) {
                            /* Collinear: replace last vertex */
                            cl_x[ncl - 1] = nx;
                            cl_y[ncl - 1] = ny;
                            continue;
                        }
                    }
                    cl_x[ncl] = nx;
                    cl_y[ncl] = ny;
                    ncl++;
                }
                /* Also drop closing duplicate if equal to first */
                if (ncl > 3 && cl_x[ncl - 1] == cl_x[0] && cl_y[ncl - 1] == cl_y[0]) ncl--;
                if (ncl < 3) return;

                /* 5. Split closed ring at farthest pair (i_a=0, i_b) & run adaptive Douglas-Peucker */
                if (ncl <= AZERA_DET_POLY_MAX) {
                    cand->poly_n = (unsigned char)ncl;
                    for (i = 0; i < ncl; i++) {
                        cand->poly_x[i] = cl_x[i];
                        cand->poly_y[i] = cl_y[i];
                    }
                } else {
                    static const int eps_list[8] = { 10, 14, 20, 28, 38, 52, 72, 100 };
                    int ib = ncl / 2, best_d2 = -1, ei;
                    for (i = 1; i < ncl; i++) {
                        int dx = (int)cl_x[i] - (int)cl_x[0];
                        int dy = (int)cl_y[i] - (int)cl_y[0];
                        int d2 = dx * dx + dy * dy;
                        if (d2 > best_d2) { best_d2 = d2; ib = i; }
                    }
                    for (ei = 0; ei < 8; ei++) {
                        int eps_sq = eps_list[ei] * eps_list[ei];
                        int n1 = ib + 1;
                        int n2 = (ncl - ib) + 1;
                        int cnt = 0;
                        /* Half 1: cl[0..ib] */
                        for (i = 0; i < ncl; i++) keep[i] = 0;
                        keep[0] = 1; keep[ib] = 1;
                        det_dp_open(cl_x, cl_y, n1, eps_sq, keep);
                        /* Half 2: build temporary closed half cl[ib..ncl-1, 0] in tr_x/tr_y */
                        for (i = 0; i < n2 - 1; i++) {
                            tr_x[i] = cl_x[ib + i];
                            tr_y[i] = cl_y[ib + i];
                        }
                        tr_x[n2 - 1] = cl_x[0];
                        tr_y[n2 - 1] = cl_y[0];
                        {
                            det_u8 keep2[512];
                            for (i = 0; i < n2; i++) keep2[i] = 0;
                            keep2[0] = 1; keep2[n2 - 1] = 1;
                            det_dp_open(tr_x, tr_y, n2, eps_sq, keep2);
                            for (i = 1; i < n2 - 1; i++) {
                                if (keep2[i]) keep[ib + i] = 1;
                            }
                        }
                        for (i = 0; i < ncl; i++) if (keep[i]) cnt++;
                        if (cnt <= AZERA_DET_POLY_MAX || ei == 7) {
                            int out_k = 0;
                            for (i = 0; i < ncl && out_k < AZERA_DET_POLY_MAX; i++) {
                                if (keep[i]) {
                                    cand->poly_x[out_k] = cl_x[i];
                                    cand->poly_y[out_k] = cl_y[i];
                                    out_k++;
                                }
                            }
                            if (out_k >= 3) cand->poly_n = (unsigned char)out_k;
                            break;
                        }
                    }
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * AZD2 Forward Pass Execution & YOLOv8-seg Decoder
 * ------------------------------------------------------------------------- */
static int azd2_run_op_range(AZERA_DET_CTX *ctx, int op_start, int op_end,
                             int *slot_h, int *slot_w,
                             const volatile int *abort_flag) {
    int i;
    for (i = op_start; i < op_end; i++) {
        const det_u8 *rec = ctx->op_table + (det_u32)i * AZD2_OP_REC_BYTES;
        det_u8 op_type = rec[0];
        det_u8 flags   = rec[1];
        det_u8 ksize   = rec[2];
        det_u8 stride  = rec[3];
        det_u8 pad     = rec[4];
        det_u8 n_in    = rec[5];
        det_i8 in_zp   = (det_i8)rec[7];
        det_i8 dst_zp  = (det_i8)rec[8];
        det_u16 in0    = det_rd16(rec + 0x0Cu);
        det_u16 in1    = det_rd16(rec + 0x0Eu);
        det_u16 in2    = det_rd16(rec + 0x10u);
        det_u16 in3    = det_rd16(rec + 0x12u);
        det_u16 out0   = det_rd16(rec + 0x14u);
        det_u16 out1   = det_rd16(rec + 0x16u);
        det_u16 in_c   = det_rd16(rec + 0x18u);
        det_u16 out_c  = det_rd16(rec + 0x1Au);
        det_u32 w_off  = det_rd32(rec + 0x24u);
        det_u32 b_off  = det_rd32(rec + 0x28u);
        det_u32 m_off  = det_rd32(rec + 0x2Cu);
        det_u32 sh_off = det_rd32(rec + 0x30u);
        det_u32 l_off  = det_rd32(rec + 0x34u);
        int H = slot_h[in0], W = slot_w[in0];

        if (abort_flag && *abort_flag) return -1;

        if (op_type == AZD2_OP_CONV) {
            const det_i8  *wq  = (const det_i8  *)(ctx->weights + w_off);
            const det_i32 *bi  = (const det_i32 *)(ctx->weights + b_off);
            const det_i32 *qm  = (const det_i32 *)(ctx->weights + m_off);
            const det_i8  *sh  = (const det_i8  *)(ctx->weights + sh_off);
            const det_u8  *lut = (flags & 1u) ? (ctx->weights + l_off) : 0;
            if (ksize == 1 && stride == 1 && pad == 0) {
                azd2_op_conv1x1(ctx->slots_i8[in0], ctx->slots_i8[out0],
                                H, W, in_c, out_c, wq, bi, qm, sh, (int)dst_zp, lut);
                slot_h[out0] = H; slot_w[out0] = W;
            } else {
                azd2_op_conv3x3(ctx->slots_i8[in0], ctx->slots_i8[out0], ctx->qa_buf,
                                H, W, in_c, out_c, stride, pad, in_zp,
                                wq, bi, qm, sh, (int)dst_zp, lut);
                slot_h[out0] = (H + 2 * pad - ksize) / stride + 1;
                slot_w[out0] = (W + 2 * pad - ksize) / stride + 1;
            }
        } else if (op_type == AZD2_OP_CONVT2X2) {
            const det_i8  *wq = (const det_i8  *)(ctx->weights + w_off);
            const det_i32 *bi = (const det_i32 *)(ctx->weights + b_off);
            const det_i32 *qm = (const det_i32 *)(ctx->weights + m_off);
            const det_i8  *sh = (const det_i8  *)(ctx->weights + sh_off);
            azd2_op_convt2x2(ctx->slots_i8[in0], ctx->slots_i8[out0],
                             H, W, in_c, out_c, wq, bi, qm, sh, (int)dst_zp);
            slot_h[out0] = H << 1; slot_w[out0] = W << 1;
        } else if (op_type == AZD2_OP_MAXPOOL5S1P2) {
            azd2_op_maxpool5s1p2(ctx->slots_i8[in0], ctx->slots_i8[out0], H, W, in_c);
            slot_h[out0] = H; slot_w[out0] = W;
        } else if (op_type == AZD2_OP_UPSAMPLE2X) {
            azd2_op_upsample2x(ctx->slots_i8[in0], ctx->slots_i8[out0], H, W, in_c);
            slot_h[out0] = H << 1; slot_w[out0] = W << 1;
        } else if (op_type == AZD2_OP_SPLIT) {
            azd2_op_split(ctx->slots_i8[in0], ctx->slots_i8[out0], ctx->slots_i8[out1],
                          H * W, out_c);
            slot_h[out0] = H; slot_w[out0] = W;
            slot_h[out1] = H; slot_w[out1] = W;
        } else if (op_type == AZD2_OP_CONCAT) {
            const det_i8 *inps[4];
            int clist[4];
            inps[0] = ctx->slots_i8[in0]; inps[1] = ctx->slots_i8[in1];
            inps[2] = ctx->slots_i8[in2]; inps[3] = ctx->slots_i8[in3];
            clist[0] = (int)det_rd16(rec + 0x1Cu);
            clist[1] = (int)det_rd16(rec + 0x1Eu);
            clist[2] = (int)det_rd16(rec + 0x20u);
            clist[3] = (int)det_rd16(rec + 0x22u);
            azd2_op_concat(inps, ctx->slots_i8[out0], H * W, n_in, clist,
                           (flags & 2u) ? (ctx->weights + l_off) : 0);
            slot_h[out0] = H; slot_w[out0] = W;
        } else if (op_type == AZD2_OP_ADD) {
            const det_i32 *ap = (const det_i32 *)(ctx->weights + b_off);
            azd2_op_add(ctx->slots_i8[in0], ctx->slots_i8[in1], ctx->slots_i8[out0],
                        H * W * in_c, ap[0], ap[1], ap[2]);
            slot_h[out0] = H; slot_w[out0] = W;
        }
    }
    return 0;
}

static int azd2_run(AZERA_DET_CTX *ctx,
                    AZERA_DET_BOX *out_boxes, int max_boxes,
                    int thresh_person, int thresh_vehicle,
                    const volatile int *abort_flag) {
    int slot_h[32], slot_w[32];
    DET_CAND cands[64], kept[AZERA_DET_MAX];
    int ncands = 0, nkept = 0, s, i, out_n = 0;
    float tp = (float)thresh_person * 0.01f;
    float tv = (float)thresh_vehicle * 0.01f;
    float tmin = tp < tv ? tp : tv;
    float logit_min;

    if (tmin < 0.01f) tmin = 0.01f;
    if (tmin > 0.99f) tmin = 0.99f;
    logit_min = det_logf(tmin / (1.0f - tmin));

    slot_h[0] = ctx->in_h;
    slot_w[0] = ctx->in_w;

    /* Phase 1: Backbone + Neck + Detection Heads (box DFL + pruned 6-class cls) */
    if (azd2_run_op_range(ctx, 0, ctx->det_num_ops, slot_h, slot_w, abort_flag) < 0)
        return -1;

    /* Decode P3/P4/P5 detection grids (skipping 99.5% of cells in pure integer!) */
    for (s = 0; s < 3; s++) {
        int stride = 8 << s;
        int gh = slot_h[ctx->cls_slots[s]];
        int gw = slot_w[ctx->cls_slots[s]];
        int nc = ctx->num_classes;
        const det_i8 *cls_p = ctx->slots_i8[ctx->cls_slots[s]];
        const det_i8 *box_p = ctx->slots_i8[ctx->box_slots[s]];
        float bs = ctx->head_scale[s];
        float cs = ctx->head_scale[3 + s];
        int   czp = ctx->head_zp[3 + s];
        int q_min_i = (int)(logit_min / cs + (float)czp) - 1;
        int gy, gx, c;
        if (q_min_i < -128) q_min_i = -128;

        for (gy = 0; gy < gh; gy++) {
            for (gx = 0; gx < gw; gx++) {
                int idx = gy * gw + gx;
                const det_i8 *cl = cls_p + idx * nc;
                int best_q = (int)cl[0], best_c = 0;
                float sc;
                unsigned char rcls;

                for (c = 1; c < nc; c++) {
                    if ((int)cl[c] > best_q) { best_q = (int)cl[c]; best_c = c; }
                }
                if (best_q < q_min_i) continue;

                rcls = (ctx->cls_map_bits & (1u << best_c)) ? AZERA_CLS_PERSON : AZERA_CLS_VEHICLE;
                sc = det_sigmoid(cs * (float)(best_q - czp));
                if (sc < (rcls == AZERA_CLS_PERSON ? tp : tv)) continue;

                if (ncands < 64) {
                    const det_i8 *bx = box_p + idx * 64;
                    float dist[4];
                    int side, k, x0, y0, x1, y1;
                    for (side = 0; side < 4; side++) {
                        const det_i8 *lg = bx + side * 16;
                        int qmax = (int)lg[0];
                        float esum = 0.0f, wsum = 0.0f;
                        for (k = 1; k < 16; k++) {
                            if ((int)lg[k] > qmax) qmax = (int)lg[k];
                        }
                        for (k = 0; k < 16; k++) {
                            float e = det_expf(bs * (float)((int)lg[k] - qmax));
                            esum += e;
                            wsum += e * (float)k;
                        }
                        dist[side] = esum > 1e-8f ? (wsum / esum) : 0.0f;
                    }
                    {
                        float fx0 = ((float)gx + 0.5f - dist[0]) * (float)stride * 1000.0f / (float)ctx->in_w;
                        float fy0 = ((float)gy + 0.5f - dist[1]) * (float)stride * 1000.0f / (float)ctx->in_h;
                        float fx1 = ((float)gx + 0.5f + dist[2]) * (float)stride * 1000.0f / (float)ctx->in_w;
                        float fy1 = ((float)gy + 0.5f + dist[3]) * (float)stride * 1000.0f / (float)ctx->in_h;
                        x0 = det_clamp_i((int)(fx0 + 0.5f), 0, 999);
                        y0 = det_clamp_i((int)(fy0 + 0.5f), 0, 999);
                        x1 = det_clamp_i((int)(fx1 + 0.5f), x0 + 1, 1000);
                        y1 = det_clamp_i((int)(fy1 + 0.5f), y0 + 1, 1000);
                    }
                    if ((y1 - y0) < 35 || (x1 - x0) < 25) continue;
                    cands[ncands].x0 = x0;
                    cands[ncands].y0 = y0;
                    cands[ncands].x1 = x1;
                    cands[ncands].y1 = y1;
                    cands[ncands].score = sc;
                    cands[ncands].cls = rcls;
                    {
                        int u_def = det_box_default_u(x0, x1, rcls);
                        cands[ncands].contact_u = (short)u_def;
                        cands[ncands].contact_v = (short)y1;
                        det_fuse_measurement(x0, y0, x1, y1, (float)u_def, (float)y1,
                                             0, 0, rcls, 0u, ctx->pitch_bias_mrad,
                                             &cands[ncands].dist_cm, &cands[ncands].lat_cm,
                                             &cands[ncands].sigma_rho_q12, &cands[ncands].ang_size_q12,
                                             &cands[ncands].flags);
                    }
                    cands[ncands].scale = s;
                    cands[ncands].gy = gy;
                    cands[ncands].gx = gx;
                    cands[ncands].poly_n = 0;
                    ncands++;
                }
            }
        }
    }

    /* Fast exit on empty road: skips Phase 2 (cv4 + proto = 28% MACs saved!) */
    if (ncands == 0) return 0;

    /* 1. Proximity-boosted sort before NMS */
    for (i = 1; i < ncands; i++) {
        DET_CAND key;
        int j = i - 1;
        float key_rank;
        det_copy_cand(&key, &cands[i]);
        key_rank = key.score + (key.y1 >= 550 ? 0.14f : key.y1 >= 380 ? 0.06f : 0.0f);
        while (j >= 0) {
            float jr = cands[j].score + (cands[j].y1 >= 550 ? 0.14f : cands[j].y1 >= 380 ? 0.06f : 0.0f);
            if (jr >= key_rank) break;
            det_copy_cand(&cands[j + 1], &cands[j]);
            j--;
        }
        det_copy_cand(&cands[j + 1], &key);
    }

    /* 2. Class-aware NMS (max 8 kept) */
    for (i = 0; i < ncands && nkept < AZERA_DET_MAX; i++) {
        int j, sup = 0;
        const DET_CAND *a = &cands[i];
        int area_a = (a->x1 - a->x0 + 1) * (a->y1 - a->y0 + 1);
        float iou_lim = (a->cls == AZERA_CLS_VEHICLE) ? 0.55f : 0.45f;
        for (j = 0; j < nkept; j++) {
            const DET_CAND *b = &kept[j];
            int xx0, yy0, xx1, yy1, iw, ih;
            if (a->cls != b->cls) continue;
            xx0 = a->x0 > b->x0 ? a->x0 : b->x0;
            yy0 = a->y0 > b->y0 ? a->y0 : b->y0;
            xx1 = a->x1 < b->x1 ? a->x1 : b->x1;
            yy1 = a->y1 < b->y1 ? a->y1 : b->y1;
            iw = xx1 - xx0 + 1; ih = yy1 - yy0 + 1;
            if (iw > 0 && ih > 0) {
                int inter = iw * ih;
                int area_b = (b->x1 - b->x0 + 1) * (b->y1 - b->y0 + 1);
                if ((float)inter > iou_lim * (float)(area_a + area_b - inter)) {
                    sup = 1;
                    break;
                }
            }
        }
        if (!sup) {
            det_copy_cand(&kept[nkept], a);
            nkept++;
        }
    }

    if (nkept == 0) return 0;

    /* Phase 2 (Lazy): Run mask-coeff heads (cv4) + prototype mask head (proto) */
    if (ctx->det_num_ops < ctx->num_ops) {
        if (azd2_run_op_range(ctx, ctx->det_num_ops, ctx->num_ops, slot_h, slot_w, abort_flag) < 0)
            return -1;
        {
            int PH = slot_h[ctx->proto_slot];
            int PW = slot_w[ctx->proto_slot];
            int valid_n = 0;
            for (i = 0; i < nkept; i++) {
                azd2_extract_mask_and_contour(ctx, &kept[i], PH, PW);
                /* Drop detections that fail to produce a valid closed silhouette mask */
                if (kept[i].poly_n >= 3) {
                    if (valid_n != i) det_copy_cand(&kept[valid_n], &kept[i]);
                    valid_n++;
                }
            }
            nkept = valid_n;
            if (nkept == 0) return 0;
        }
    }

    /* 3. Sort final surviving detections CLOSEST FIRST (pedestrians get -50 cm priority boost) */
    for (i = 1; i < nkept; i++) {
        DET_CAND key;
        int key_p, j = i - 1;
        det_copy_cand(&key, &kept[i]);
        key_p = (int)key.dist_cm - (key.cls == AZERA_CLS_PERSON ? 50 : 0);
        while (j >= 0) {
            int jp = (int)kept[j].dist_cm - (kept[j].cls == AZERA_CLS_PERSON ? 50 : 0);
            if (jp <= key_p) break;
            det_copy_cand(&kept[j + 1], &kept[j]);
            j--;
        }
        det_copy_cand(&kept[j + 1], &key);
    }

    for (i = 0; i < nkept && out_n < max_boxes; i++) {
        int pct = (int)(kept[i].score * 100.0f + 0.5f);
        int k;
        if (pct > 100) pct = 100;
        out_boxes[out_n].x0 = (short)kept[i].x0;
        out_boxes[out_n].y0 = (short)kept[i].y0;
        out_boxes[out_n].x1 = (short)kept[i].x1;
        out_boxes[out_n].y1 = (short)kept[i].y1;
        out_boxes[out_n].cls = kept[i].cls;
        out_boxes[out_n].score = (unsigned char)pct;
        out_boxes[out_n].dist_cm = kept[i].dist_cm;
        out_boxes[out_n].lat_cm = kept[i].lat_cm;
        out_boxes[out_n].sigma_rho_q12 = kept[i].sigma_rho_q12;
        out_boxes[out_n].ang_size_q12 = kept[i].ang_size_q12;
        out_boxes[out_n].contact_u = kept[i].contact_u;
        out_boxes[out_n].contact_v = kept[i].contact_v;
        out_boxes[out_n].flags = kept[i].flags;
        out_boxes[out_n].poly_n = kept[i].poly_n;
        for (k = 0; k < (int)kept[i].poly_n && k < AZERA_DET_POLY_MAX; k++) {
            out_boxes[out_n].poly_x[k] = kept[i].poly_x[k];
            out_boxes[out_n].poly_y[k] = kept[i].poly_y[k];
        }
        out_n++;
    }
    return out_n;
}

/* -------------------------------------------------------------------------
 * Legacy AZD1 (FastestDet INT8) Operators & Forward Pass
 * ------------------------------------------------------------------------- */
static float det_quantize_tensor(const float *src, det_i8 *dst, int n) {
    float amax = 0.0f, inv_s;
    int i;
    for (i = 0; i < n; i++) {
        float v = src[i];
        if (v < 0.0f) v = -v;
        if (v > amax) amax = v;
    }
    if (amax <= 1e-8f) {
        for (i = 0; i < n; i++) dst[i] = 0;
        return 1.0f / 127.0f;
    }
    inv_s = 127.0f / amax;
    for (i = 0; i < n; i++) dst[i] = det_round_i8(src[i] * inv_s);
    return amax * (1.0f / 127.0f);
}

static void det_op_conv1x1(const float *inp, float *out, det_i8 *qa,
                           int H, int W, int ic, int oc,
                           const det_i8 *wq, const float *ws, const float *bias,
                           int relu) {
    int npix = H * W;
    float sa = det_quantize_tensor(inp, qa, npix * ic);
    float eff_s[96];
    int c, p;
    for (c = 0; c < oc; c++) eff_s[c] = sa * ws[c];

#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    if ((ic & 3) == 0 && (oc & 3) == 0 && (npix & 1) == 0) {
        int n4 = ic >> 2;
        for (p = 0; p < npix; p += 2) {
            const det_u32 *a0 = (const det_u32 *)(qa + p * ic);
            const det_u32 *a1 = (const det_u32 *)(qa + (p + 1) * ic);
            float *op0 = out + p * oc;
            float *op1 = out + (p + 1) * oc;
            for (c = 0; c < oc; c += 4) {
                det_i32 r0[4], r1[4];
                int j;
                det_dot1x1_2px_4oc(a0, a1,
                                   (const det_u32 *)(wq + (c + 0) * ic),
                                   (const det_u32 *)(wq + (c + 1) * ic),
                                   (const det_u32 *)(wq + (c + 2) * ic),
                                   (const det_u32 *)(wq + (c + 3) * ic),
                                   n4, r0, r1);
                for (j = 0; j < 4; j++) {
                    float v0 = (float)r0[j] * eff_s[c + j] + bias[c + j];
                    float v1 = (float)r1[j] * eff_s[c + j] + bias[c + j];
                    if (relu) {
                        if (v0 < 0.0f) v0 = 0.0f;
                        if (v1 < 0.0f) v1 = 0.0f;
                    }
                    op0[c + j] = v0;
                    op1[c + j] = v1;
                }
            }
        }
        return;
    }
#endif

    for (p = 0; p < npix; p++) {
        const det_i8 *ap = qa + p * ic;
        float *op = out + p * oc;
        c = 0;
        if ((ic & 3) == 0) {
            for (; c + 3 < oc; c += 4) {
                det_i32 a0, a1, a2, a3;
                float v0, v1, v2, v3;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                det_dot1x1_4oc((const det_u32 *)ap,
                               (const det_u32 *)(wq + (c + 0) * ic),
                               (const det_u32 *)(wq + (c + 1) * ic),
                               (const det_u32 *)(wq + (c + 2) * ic),
                               (const det_u32 *)(wq + (c + 3) * ic),
                               ic >> 2, &a0, &a1, &a2, &a3);
#else
                det_dot1x1_4oc(ap,
                               wq + (c + 0) * ic, wq + (c + 1) * ic,
                               wq + (c + 2) * ic, wq + (c + 3) * ic,
                               ic, &a0, &a1, &a2, &a3);
#endif
                v0 = (float)a0 * eff_s[c + 0] + bias[c + 0];
                v1 = (float)a1 * eff_s[c + 1] + bias[c + 1];
                v2 = (float)a2 * eff_s[c + 2] + bias[c + 2];
                v3 = (float)a3 * eff_s[c + 3] + bias[c + 3];
                if (relu) {
                    if (v0 < 0.0f) v0 = 0.0f;
                    if (v1 < 0.0f) v1 = 0.0f;
                    if (v2 < 0.0f) v2 = 0.0f;
                    if (v3 < 0.0f) v3 = 0.0f;
                }
                op[c + 0] = v0; op[c + 1] = v1; op[c + 2] = v2; op[c + 3] = v3;
            }
        }
        for (; c < oc; c++) {
            const det_i8 *wp = wq + c * ic;
            det_i32 acc = 0;
            int k;
            float v;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
            if ((ic & 3) == 0) {
                const det_u32 *a32 = (const det_u32 *)ap;
                const det_u32 *w32 = (const det_u32 *)wp;
                int n4 = ic >> 2;
                for (k = 0; k < n4; k++) acc = det_dot4_step(a32[k], w32[k], acc);
            } else
#endif
            {
                for (k = 0; k < ic; k++) acc += (det_i32)ap[k] * (det_i32)wp[k];
            }
            v = (float)acc * eff_s[c] + bias[c];
            if (relu && v < 0.0f) v = 0.0f;
            op[c] = v;
        }
    }
}

static void det_op_conv3x3(AZERA_DET_CTX *ctx, const float *inp, float *out, det_i8 *qa,
                           int H, int W, int ic, int oc, int stride, int pad,
                           const det_i8 *wq, const float *ws, const float *bias,
                           int relu) {
    int OH = (H + 2 * pad - 3) / stride + 1;
    int OW = (W + 2 * pad - 3) / stride + 1;
    float sa = det_quantize_tensor(inp, qa, H * W * ic);
    float eff_s[96];
    int oy, ox, c, ky, kx, k;
    int kdim = 9 * ic;
    int use_stem_smlad = (ic == 3 && oc == 24);
    for (c = 0; c < oc; c++) eff_s[c] = sa * ws[c];

    if (use_stem_smlad && !ctx->stem_prepped) {
        for (c = 0; c < 24; c++) {
            for (k = 0; k < 27; k++) ctx->stem_wq[c * 28 + k] = wq[c * 27 + k];
            ctx->stem_wq[c * 28 + 27] = 0;
        }
        ctx->stem_prepped = 1;
    }

    for (oy = 0; oy < OH; oy++) {
        int iy0 = oy * stride - pad;
        for (ox = 0; ox < OW; ox++) {
            int ix0 = ox * stride - pad;
            det_i8 patch[32] __attribute__((aligned(4)));
            int pi = 0;
            float *op = out + (oy * OW + ox) * oc;
            for (ky = 0; ky < 3; ky++) {
                int iy = iy0 + ky;
                for (kx = 0; kx < 3; kx++) {
                    int ix = ix0 + kx;
                    if ((det_u32)iy < (det_u32)H && (det_u32)ix < (det_u32)W) {
                        const det_i8 *sp = qa + (iy * W + ix) * ic;
                        for (k = 0; k < ic; k++) patch[pi++] = sp[k];
                    } else {
                        for (k = 0; k < ic; k++) patch[pi++] = 0;
                    }
                }
            }
            patch[27] = 0;
            if (use_stem_smlad) {
                for (c = 0; c < 24; c += 4) {
                    det_i32 a0, a1, a2, a3;
                    float v0, v1, v2, v3;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                    det_dot1x1_4oc((const det_u32 *)patch,
                                   (const det_u32 *)(ctx->stem_wq + (c + 0) * 28),
                                   (const det_u32 *)(ctx->stem_wq + (c + 1) * 28),
                                   (const det_u32 *)(ctx->stem_wq + (c + 2) * 28),
                                   (const det_u32 *)(ctx->stem_wq + (c + 3) * 28),
                                   7, &a0, &a1, &a2, &a3);
#else
                    det_dot1x1_4oc(patch,
                                   ctx->stem_wq + (c + 0) * 28,
                                   ctx->stem_wq + (c + 1) * 28,
                                   ctx->stem_wq + (c + 2) * 28,
                                   ctx->stem_wq + (c + 3) * 28,
                                   27, &a0, &a1, &a2, &a3);
#endif
                    v0 = (float)a0 * eff_s[c + 0] + bias[c + 0];
                    v1 = (float)a1 * eff_s[c + 1] + bias[c + 1];
                    v2 = (float)a2 * eff_s[c + 2] + bias[c + 2];
                    v3 = (float)a3 * eff_s[c + 3] + bias[c + 3];
                    if (relu) {
                        if (v0 < 0.0f) v0 = 0.0f;
                        if (v1 < 0.0f) v1 = 0.0f;
                        if (v2 < 0.0f) v2 = 0.0f;
                        if (v3 < 0.0f) v3 = 0.0f;
                    }
                    op[c + 0] = v0; op[c + 1] = v1; op[c + 2] = v2; op[c + 3] = v3;
                }
            } else {
                for (c = 0; c < oc; c++) {
                    const det_i8 *wp = wq + c * kdim;
                    det_i32 acc = 0;
                    float v;
                    for (k = 0; k < kdim; k++) acc += (det_i32)patch[k] * (det_i32)wp[k];
                    v = (float)acc * eff_s[c] + bias[c];
                    if (relu && v < 0.0f) v = 0.0f;
                    op[c] = v;
                }
            }
        }
    }
}

static void det_op_dwconv(const float *inp, float *out, float *wf,
                          int H, int W, int C, int ks, int stride, int pad,
                          const det_i8 *wq, const float *ws, const float *bias,
                          int relu) {
    int OH = (H + 2 * pad - ks) / stride + 1;
    int OW = (W + 2 * pad - ks) / stride + 1;
    int kk = ks * ks;
    int k, c, oy, ox, ky, kx;

    for (k = 0; k < kk; k++) {
        const det_i8 *src_w = wq + k * C;
        float *dst_w = wf + k * C;
        for (c = 0; c < C; c++) dst_w[c] = (float)src_w[c] * ws[c];
    }

    for (oy = 0; oy < OH; oy++) {
        int iy0 = oy * stride - pad;
        for (ox = 0; ox < OW; ox++) {
            int ix0 = ox * stride - pad;
            float *op = out + (oy * OW + ox) * C;
            for (c = 0; c < C; c++) op[c] = bias[c];
            for (ky = 0; ky < ks; ky++) {
                int iy = iy0 + ky;
                if ((det_u32)iy >= (det_u32)H) continue;
                for (kx = 0; kx < ks; kx++) {
                    int ix = ix0 + kx;
                    const float *ip, *wp;
                    if ((det_u32)ix >= (det_u32)W) continue;
                    ip = inp + (iy * W + ix) * C;
                    wp = wf + (ky * ks + kx) * C;
                    for (c = 0; c < C; c++) op[c] += ip[c] * wp[c];
                }
            }
            if (relu) {
                for (c = 0; c < C; c++) {
                    if (op[c] < 0.0f) op[c] = 0.0f;
                }
            }
        }
    }
}

static void det_op_maxpool3s2p1(const float *inp, float *out, int H, int W, int C) {
    int OH = H >> 1, OW = W >> 1;
    int oy, ox, ky, kx, c;
    for (oy = 0; oy < OH; oy++) {
        int iy0 = oy * 2 - 1;
        for (ox = 0; ox < OW; ox++) {
            int ix0 = ox * 2 - 1;
            float *op = out + (oy * OW + ox) * C;
            int first = 1;
            for (ky = 0; ky < 3; ky++) {
                int iy = iy0 + ky;
                if ((det_u32)iy >= (det_u32)H) continue;
                for (kx = 0; kx < 3; kx++) {
                    int ix = ix0 + kx;
                    const float *ip;
                    if ((det_u32)ix >= (det_u32)W) continue;
                    ip = inp + (iy * W + ix) * C;
                    if (first) {
                        for (c = 0; c < C; c++) op[c] = ip[c];
                        first = 0;
                    } else {
                        for (c = 0; c < C; c++) {
                            if (ip[c] > op[c]) op[c] = ip[c];
                        }
                    }
                }
            }
        }
    }
}

static void det_op_avgpool3s2p1(const float *inp, float *out, int H, int W, int C) {
    int OH = H >> 1, OW = W >> 1;
    int oy, ox, ky, kx, c;
    const float inv9 = 1.0f / 9.0f;
    for (oy = 0; oy < OH; oy++) {
        int iy0 = oy * 2 - 1;
        for (ox = 0; ox < OW; ox++) {
            int ix0 = ox * 2 - 1;
            float *op = out + (oy * OW + ox) * C;
            for (c = 0; c < C; c++) op[c] = 0.0f;
            for (ky = 0; ky < 3; ky++) {
                int iy = iy0 + ky;
                if ((det_u32)iy >= (det_u32)H) continue;
                for (kx = 0; kx < 3; kx++) {
                    int ix = ix0 + kx;
                    const float *ip;
                    if ((det_u32)ix >= (det_u32)W) continue;
                    ip = inp + (iy * W + ix) * C;
                    for (c = 0; c < C; c++) op[c] += ip[c];
                }
            }
            for (c = 0; c < C; c++) op[c] *= inv9;
        }
    }
}

static void det_op_shuffle_split(const float *a, const float *b, float *o0, float *o1,
                                 int npix, int C) {
    int half = C >> 1;
    int p, k;
    for (p = 0; p < npix; p++) {
        const float *pa = a + p * C;
        const float *pb = b + p * C;
        float *p0 = o0 + p * C;
        float *p1 = o1 + p * C;
        for (k = 0; k < half; k++) {
            p0[k] = pa[2 * k];
            p1[k] = pa[2 * k + 1];
        }
        for (k = 0; k < half; k++) {
            p0[half + k] = pb[2 * k];
            p1[half + k] = pb[2 * k + 1];
        }
    }
}

static void det_op_upsample2x(const float *inp, float *out, int H, int W, int C) {
    int OW = W << 1;
    int y, x;
    for (y = 0; y < H; y++) {
        const float *in_row = inp + y * W * C;
        float *o_row0 = out + (y * 2) * OW * C;
        float *o_row1 = out + (y * 2 + 1) * OW * C;
        for (x = 0; x < W; x++) {
            const float *sp = in_row + x * C;
            det_copy_f32(o_row0 + (x * 2) * C, sp, C);
            det_copy_f32(o_row0 + (x * 2 + 1) * C, sp, C);
        }
        det_copy_f32(o_row1, o_row0, OW * C);
    }
}

static void det_op_concat(const float *a, const float *b, const float *c_in,
                          float *out, int npix, int n_in, int ca, int cb, int cc) {
    int tot = ca + cb + (n_in >= 3 ? cc : 0);
    int p;
    for (p = 0; p < npix; p++) {
        float *op = out + p * tot;
        det_copy_f32(op, a + p * ca, ca);
        det_copy_f32(op + ca, b + p * cb, cb);
        if (n_in >= 3) det_copy_f32(op + ca + cb, c_in + p * cc, cc);
    }
}

static void det_op_add_relu(const float *a, const float *b, float *out, int n) {
    int i;
    for (i = 0; i < n; i++) {
        float v = a[i] + b[i];
        out[i] = v > 0.0f ? v : 0.0f;
    }
}

static unsigned char det_map_road_class(int coco_id) {
    if (coco_id == 0) return AZERA_CLS_PERSON;
    if (coco_id == 1 || coco_id == 2 || coco_id == 3 || coco_id == 5 || coco_id == 7)
        return AZERA_CLS_VEHICLE;
    return AZERA_CLS_NONE;
}

int azera_det_run(AZERA_DET_CTX *ctx,
                  AZERA_DET_BOX *out_boxes, int max_boxes,
                  int thresh_person, int thresh_vehicle,
                  int filter_road_classes,
                  const volatile int *abort_flag) {
    if (!ctx || !ctx->arena || !ctx->model_data || max_boxes <= 0) return 0;

    if (ctx->is_azd2) {
        return azd2_run(ctx, out_boxes, max_boxes, thresh_person, thresh_vehicle, abort_flag);
    }

    /* Legacy AZD1 execution path */
    {
        int slot_h[16], slot_w[16];
        int i;
        slot_h[0] = ctx->in_h;
        slot_w[0] = ctx->in_w;

        for (i = 0; i < ctx->num_ops; i++) {
            const det_u8 *rec = ctx->op_table + (det_u32)i * DET_OP_REC_BYTES;
            det_u8 op_type = rec[0];
            det_u8 flags   = rec[1];
            det_u8 ksize   = rec[2];
            det_u8 stride  = rec[3];
            det_u8 pad     = rec[4];
            det_u8 n_in    = rec[5];
            det_u16 in0    = det_rd16(rec + 8);
            det_u16 in1    = det_rd16(rec + 10);
            det_u16 in2    = det_rd16(rec + 12);
            det_u16 out0   = det_rd16(rec + 14);
            det_u16 out1   = det_rd16(rec + 16);
            det_u16 in_c   = det_rd16(rec + 18);
            det_u16 out_c  = det_rd16(rec + 20);
            det_u16 c0     = det_rd16(rec + 22);
            det_u16 c1     = det_rd16(rec + 24);
            det_u16 c2     = det_rd16(rec + 26);
            det_u32 w_off  = det_rd32(rec + 28);
            det_u32 s_off  = det_rd32(rec + 32);
            det_u32 b_off  = det_rd32(rec + 36);
            int H = slot_h[in0], W = slot_w[in0];

            if (abort_flag && *abort_flag) return -1;

            if (op_type == DET_OP_CONV) {
                const det_i8 *wq = (const det_i8 *)(ctx->weights + w_off);
                const float *ws  = (const float *)(ctx->weights + s_off);
                const float *bi  = (const float *)(ctx->weights + b_off);
                if (ksize == 1 && stride == 1 && pad == 0) {
                    det_op_conv1x1(ctx->slots[in0], ctx->slots[out0], ctx->qa_buf,
                                   H, W, in_c, out_c, wq, ws, bi, flags & 1);
                    slot_h[out0] = H; slot_w[out0] = W;
                } else {
                    det_op_conv3x3(ctx, ctx->slots[in0], ctx->slots[out0], ctx->qa_buf,
                                   H, W, in_c, out_c, stride, pad, wq, ws, bi, flags & 1);
                    slot_h[out0] = (H + 2 * pad - ksize) / stride + 1;
                    slot_w[out0] = (W + 2 * pad - ksize) / stride + 1;
                }
            } else if (op_type == DET_OP_DWCONV) {
                const det_i8 *wq = (const det_i8 *)(ctx->weights + w_off);
                const float *ws  = (const float *)(ctx->weights + s_off);
                const float *bi  = (const float *)(ctx->weights + b_off);
                det_op_dwconv(ctx->slots[in0], ctx->slots[out0], ctx->dw_wf,
                              H, W, out_c, ksize, stride, pad, wq, ws, bi, flags & 1);
                slot_h[out0] = (H + 2 * pad - ksize) / stride + 1;
                slot_w[out0] = (W + 2 * pad - ksize) / stride + 1;
            } else if (op_type == DET_OP_MAXPOOL3S2P1) {
                det_op_maxpool3s2p1(ctx->slots[in0], ctx->slots[out0], H, W, in_c);
                slot_h[out0] = H >> 1; slot_w[out0] = W >> 1;
            } else if (op_type == DET_OP_AVGPOOL3S2P1) {
                det_op_avgpool3s2p1(ctx->slots[in0], ctx->slots[out0], H, W, in_c);
                slot_h[out0] = H >> 1; slot_w[out0] = W >> 1;
            } else if (op_type == DET_OP_SHUFFLE_SPLIT) {
                det_op_shuffle_split(ctx->slots[in0], ctx->slots[in1],
                                     ctx->slots[out0], ctx->slots[out1],
                                     H * W, in_c);
                slot_h[out0] = H; slot_w[out0] = W;
                slot_h[out1] = H; slot_w[out1] = W;
            } else if (op_type == DET_OP_UPSAMPLE2X) {
                det_op_upsample2x(ctx->slots[in0], ctx->slots[out0], H, W, in_c);
                slot_h[out0] = H << 1; slot_w[out0] = W << 1;
            } else if (op_type == DET_OP_CONCAT) {
                det_op_concat(ctx->slots[in0], ctx->slots[in1],
                              n_in >= 3 ? ctx->slots[in2] : 0,
                              ctx->slots[out0], H * W, n_in, c0, c1, c2);
                slot_h[out0] = H; slot_w[out0] = W;
            } else if (op_type == DET_OP_ADD_RELU) {
                det_op_add_relu(ctx->slots[in0], ctx->slots[in1], ctx->slots[out0], H * W * in_c);
                slot_h[out0] = H; slot_w[out0] = W;
            }
        }

        {
            int gh = slot_h[ctx->obj_slot];
            int gw = slot_w[ctx->obj_slot];
            const float *obj_p = ctx->slots[ctx->obj_slot];
            const float *reg_p = ctx->slots[ctx->reg_slot];
            const float *cls_p = ctx->slots[ctx->cls_slot];
            float sw = 352.0f / (float)ctx->in_w;
            float sh = 352.0f / (float)ctx->in_h;
            float tp = (float)thresh_person * 0.01f;
            float tv = (float)thresh_vehicle * 0.01f;
            float tmin = tp < tv ? tp : tv;
            DET_CAND cands[64], kept[32];
            int ncands = 0, nkept = 0, h, w, c, out_n = 0;

            for (h = 0; h < gh; h++) {
                for (w = 0; w < gw; w++) {
                    int idx = h * gw + w;
                    float obj = det_sigmoid(obj_p[idx]);
                    const float *cl;
                    float cmax, csum, best_p, sc;
                    int best_c;
                    unsigned char rcls;
                    if (obj < 0.20f) continue;

                    cl = cls_p + idx * 80;
                    cmax = cl[0]; best_c = 0;
                    for (c = 1; c < 80; c++) {
                        if (cl[c] > cmax) { cmax = cl[c]; best_c = c; }
                    }
                    rcls = det_map_road_class(best_c);
                    if (filter_road_classes && rcls == AZERA_CLS_NONE) continue;

                    csum = 0.0f;
                    for (c = 0; c < 80; c++) csum += det_expf(cl[c] - cmax);
                    best_p = 1.0f / csum;
                    sc = det_blend_score(obj, best_p);
                    if (sc < (filter_road_classes ? (rcls == AZERA_CLS_PERSON ? tp : tv) : tmin))
                        continue;

                    if (ncands < 64) {
                        const float *rg = reg_p + idx * 4;
                        float dx = det_tanh(rg[0]);
                        float dy = det_tanh(rg[1]);
                        float bw = det_sigmoid(rg[2]) * sw;
                        float bh = det_sigmoid(rg[3]) * sh;
                        float cx = ((float)w + dx) / (float)gw;
                        float cy = ((float)h + dy) / (float)gh;
                        int x0, y0, x1, y1;
                        if (bw > 1.0f) bw = 1.0f;
                        if (bh > 1.0f) bh = 1.0f;
                        x0 = det_clamp_i((int)((cx - 0.5f * bw) * 1000.0f), 0, 999);
                        y0 = det_clamp_i((int)((cy - 0.5f * bh) * 1000.0f), 0, 999);
                        x1 = det_clamp_i((int)((cx + 0.5f * bw) * 1000.0f), x0 + 1, 1000);
                        y1 = det_clamp_i((int)((cy + 0.5f * bh) * 1000.0f), y0 + 1, 1000);
                        if ((y1 - y0) < 55 || (x1 - x0) < 40) continue;
                        cands[ncands].x0 = x0;
                        cands[ncands].y0 = y0;
                        cands[ncands].x1 = x1;
                        cands[ncands].y1 = y1;
                        cands[ncands].score = sc;
                        cands[ncands].cls = rcls;
                        {
                            int u_def = det_box_default_u(x0, x1, rcls);
                            cands[ncands].contact_u = (short)u_def;
                            cands[ncands].contact_v = (short)y1;
                            det_fuse_measurement(x0, y0, x1, y1, (float)u_def, (float)y1,
                                                 0, 0, rcls, 0u, ctx->pitch_bias_mrad,
                                                 &cands[ncands].dist_cm, &cands[ncands].lat_cm,
                                                 &cands[ncands].sigma_rho_q12, &cands[ncands].ang_size_q12,
                                                 &cands[ncands].flags);
                        }
                        cands[ncands].poly_n = 0;
                        ncands++;
                    }
                }
            }

            for (i = 1; i < ncands; i++) {
                DET_CAND key;
                int j = i - 1;
                float key_rank;
                det_copy_cand(&key, &cands[i]);
                key_rank = key.score + (key.y1 >= 550 ? 0.14f : key.y1 >= 380 ? 0.06f : 0.0f);
                while (j >= 0) {
                    float jr = cands[j].score + (cands[j].y1 >= 550 ? 0.14f : cands[j].y1 >= 380 ? 0.06f : 0.0f);
                    if (jr >= key_rank) break;
                    det_copy_cand(&cands[j + 1], &cands[j]);
                    j--;
                }
                det_copy_cand(&cands[j + 1], &key);
            }

            for (i = 0; i < ncands && nkept < 32; i++) {
                int j, sup = 0;
                const DET_CAND *a = &cands[i];
                int area_a = (a->x1 - a->x0 + 1) * (a->y1 - a->y0 + 1);
                float iou_lim = (a->cls == AZERA_CLS_VEHICLE) ? 0.55f : 0.45f;
                for (j = 0; j < nkept; j++) {
                    const DET_CAND *b = &kept[j];
                    int xx0, yy0, xx1, yy1, iw, ih;
                    if (a->cls != b->cls) continue;
                    xx0 = a->x0 > b->x0 ? a->x0 : b->x0;
                    yy0 = a->y0 > b->y0 ? a->y0 : b->y0;
                    xx1 = a->x1 < b->x1 ? a->x1 : b->x1;
                    yy1 = a->y1 < b->y1 ? a->y1 : b->y1;
                    iw = xx1 - xx0 + 1; ih = yy1 - yy0 + 1;
                    if (iw > 0 && ih > 0) {
                        int inter = iw * ih;
                        int area_b = (b->x1 - b->x0 + 1) * (b->y1 - b->y0 + 1);
                        if ((float)inter > iou_lim * (float)(area_a + area_b - inter)) {
                            sup = 1;
                            break;
                        }
                    }
                }
                if (!sup) {
                    det_copy_cand(&kept[nkept], a);
                    nkept++;
                }
            }

            for (i = 1; i < nkept; i++) {
                DET_CAND key;
                int key_p, j = i - 1;
                det_copy_cand(&key, &kept[i]);
                key_p = (int)key.dist_cm - (key.cls == AZERA_CLS_PERSON ? 50 : 0);
                while (j >= 0) {
                    int jp = (int)kept[j].dist_cm - (kept[j].cls == AZERA_CLS_PERSON ? 50 : 0);
                    if (jp <= key_p) break;
                    det_copy_cand(&kept[j + 1], &kept[j]);
                    j--;
                }
                det_copy_cand(&kept[j + 1], &key);
            }

            for (i = 0; i < nkept && out_n < max_boxes; i++) {
                int pct = (int)(kept[i].score * 100.0f + 0.5f);
                if (pct > 100) pct = 100;
                out_boxes[out_n].x0 = (short)kept[i].x0;
                out_boxes[out_n].y0 = (short)kept[i].y0;
                out_boxes[out_n].x1 = (short)kept[i].x1;
                out_boxes[out_n].y1 = (short)kept[i].y1;
                out_boxes[out_n].cls = kept[i].cls;
                out_boxes[out_n].score = (unsigned char)pct;
                out_boxes[out_n].dist_cm = kept[i].dist_cm;
                out_boxes[out_n].lat_cm = kept[i].lat_cm;
                out_boxes[out_n].sigma_rho_q12 = kept[i].sigma_rho_q12;
                out_boxes[out_n].ang_size_q12 = kept[i].ang_size_q12;
                out_boxes[out_n].contact_u = kept[i].contact_u;
                out_boxes[out_n].contact_v = kept[i].contact_v;
                out_boxes[out_n].flags = kept[i].flags;
                out_boxes[out_n].poly_n = 0;
                out_n++;
            }
            return out_n;
        }
    }
}
