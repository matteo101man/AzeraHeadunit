/* Pure-software Temporal Bird's-Eye Stitching (IPM) + Adjacent-Car Proximity Radar.
 *
 * Uses live quarter-res 175x119 RGB565 frames sampled from CAM1:'s UYVY overlay by
 * AzeraCamera.exe, projected through the 2013 Hyundai Azera's pinhole ground-plane
 * homography (calibrated directly from Hyundai's factory HGAMedia_lit.gcf rc#0390
 * 0.5m / 1.0m / 3.0m parking guide rails):
 *   v_q = 13.12 + 104853 / (Z_mm + 913)
 *   u_q = 90.12 + X_mm * 105.53 / (Z_mm + 913)
 *
 * As the car backs up, DrFish's 5 Hz wheel-speed + yaw-gyro dead reckoning advects
 * previously captured ground/flanking-car pixels and obstacle occupancy forward
 * alongside the Azera's left and right doors, creating a live temporal surround view
 * and 5-zone proximity arcs (+ rear cross-traffic motion alerts) with zero extra hardware. */

#define GM_IPM_W   147
#define GM_IPM_H   240
#define GM_IPM_CX  73
#define GM_IPM_CY  120
#define GM_IPM_MM  62   /* 6.2 cm/cell -> 9.11 m x 14.88 m physical world canvas */
#define GM_IPM_CELLS (GM_IPM_W * GM_IPM_H)

/* Azera physical half-dimensions (mm): 4.91 m long x 1.86 m body (2.12 m mirrors) */
#define GM_AZERA_HALF_LEN_MM 2455
#define GM_AZERA_HALF_WID_MM 930

/* 5 spatial proximity zones + 2 rear cross-traffic motion flags */
typedef struct {
    unsigned char left_side;   /* 0=clear, 1=caution (~1.0-1.6m), 2=close (<1.0m) */
    unsigned char right_side;
    unsigned char rear_left;
    unsigned char rear_center;
    unsigned char rear_right;
    unsigned char cta_left;    /* rear cross-traffic approaching from left */
    unsigned char cta_right;   /* rear cross-traffic approaching from right */
} GM_CAM_RADAR;

typedef struct {
    unsigned short rgb[GM_IPM_CELLS];
    unsigned char conf[GM_IPM_CELLS];
    unsigned char occ[GM_IPM_CELLS];
    unsigned short tmp_rgb[GM_IPM_CELLS];
    unsigned char tmp_conf[GM_IPM_CELLS];
    unsigned char tmp_occ[GM_IPM_CELLS];
    unsigned short cap[GM_CAM_CAP_W * GM_CAM_CAP_H];
    unsigned char ycur[GM_CAM_CAP_W * GM_CAM_CAP_H];
    unsigned char yprev[GM_CAM_CAP_W * GM_CAM_CAP_H];
    unsigned char obs[GM_CAM_CAP_W * GM_CAM_CAP_H];
    /* Precomputed 2D fisheye-calibrated projection LUT (Q3 fixed-point u_q*8, v_q*8, conf) */
    unsigned short lut_u[GM_IPM_CELLS];
    unsigned short lut_v[GM_IPM_CELLS];
    unsigned char lut_conf[GM_IPM_CELLS];
    int lut_ready;
} GM_IPM_MEM;

static GM_IPM_MEM *gm_ipm;
static U32 gm_ipm_last_seq;
static int gm_ipm_have_prev, gm_ipm_has_pixels;
static int gm_ipm_acc_dist_mm, gm_ipm_acc_dyaw_mdeg;
static int gm_ipm_cta_l_cnt, gm_ipm_cta_r_cnt;
static GM_CAM_RADAR gm_ipm_radar;

static int gm_ipm_ensure_mem(void) {
    if (gm_ipm) return 1;
#if !defined(__arm__)
    gm_ipm = (GM_IPM_MEM *)calloc(1, sizeof(GM_IPM_MEM));
#else
    extern void *VirtualAlloc(void *, U32, U32, U32);
    gm_ipm = (GM_IPM_MEM *)VirtualAlloc(0, (sizeof(GM_IPM_MEM) + 4095u) & ~4095u, 0x3000u, 4u);
#endif
    return gm_ipm != 0;
}

static void gm_ipm_reset(void) {
    if (gm_ipm) {
        U32 i;
        for (i = 0; i < GM_IPM_CELLS; i++) {
            gm_ipm->rgb[i] = 0;
            gm_ipm->conf[i] = 0;
            gm_ipm->occ[i] = 0;
        }
    }
    gm_ipm_last_seq = 0;
    gm_ipm_have_prev = 0;
    gm_ipm_has_pixels = 0;
    gm_ipm_acc_dist_mm = 0;
    gm_ipm_acc_dyaw_mdeg = 0;
    gm_ipm_cta_l_cnt = 0;
    gm_ipm_cta_r_cnt = 0;
    gm_ipm_radar.left_side = gm_ipm_radar.right_side = 0;
    gm_ipm_radar.rear_left = gm_ipm_radar.rear_center = gm_ipm_radar.rear_right = 0;
    gm_ipm_radar.cta_left = gm_ipm_radar.cta_right = 0;
}

static void gm_ipm_release(void) {
    if (gm_ipm) {
#if !defined(__arm__)
        free(gm_ipm);
#else
        extern int VirtualFree(void *, U32, U32);
        VirtualFree(gm_ipm, 0, 0x8000u);
#endif
        gm_ipm = 0;
    }
    gm_ipm_reset();
}

/* Fine Q14 cosine/sine for millidegrees (used for smooth sub-degree advection) */
static int gm_ipm_cosq_mdeg(int mdeg) {
    static const unsigned short q[19] = {
        16384,16322,16135,15826,15396,14849,14189,13421,12551,11585,
        10531,9397,8192,6924,5604,4240,2845,1428,0
    };
    int s = 1, idx, rem;
    mdeg %= 360000;
    if (mdeg < 0) mdeg += 360000;
    if (mdeg > 270000) mdeg = 360000 - mdeg;
    else if (mdeg > 180000) { mdeg -= 180000; s = -1; }
    else if (mdeg > 90000) { mdeg = 180000 - mdeg; s = -1; }
    idx = mdeg / 5000;
    rem = mdeg - idx * 5000;
    if (idx >= 18) return 0;
    return s * ((int)q[idx] - (((int)q[idx] - (int)q[idx + 1]) * rem) / 5000);
}
static int gm_ipm_sinq_mdeg(int mdeg) { return gm_ipm_cosq_mdeg(mdeg - 90000); }

/* Rigid-body advection of temporal bird's-eye pixels + obstacle occupancy when backing up.
 * Car backs up by ds_mm (>0) and rotates CCW by dyaw_mdeg (+ = nose left, rear right). */
static void gm_ipm_advect(int ds_mm, int dyaw_mdeg) {
    int c, s, x, y, ds_q14;
    if (!gm_ipm || !gm_ipm_has_pixels) return;
    c = gm_ipm_cosq_mdeg(dyaw_mdeg);
    s = gm_ipm_sinq_mdeg(dyaw_mdeg);
    ds_q14 = (int)(((long long)ds_mm * 16384LL) / GM_IPM_MM);
    for (y = 0; y < GM_IPM_H; y++) {
        int dy = y - GM_IPM_CY;
        unsigned short *dr = gm_ipm->tmp_rgb + y * GM_IPM_W;
        unsigned char *dc = gm_ipm->tmp_conf + y * GM_IPM_W;
        unsigned char *do_ = gm_ipm->tmp_occ + y * GM_IPM_W;
        for (x = 0; x < GM_IPM_W; x++) {
            int dx = x - GM_IPM_CX;
            /* Inverse transform: stationary world rotates CW (+dyaw) and shifts UP (-ds) */
            int ox_q = (dx * c + dy * s) + (GM_IPM_CX << 14);
            int oy_q = (-dx * s + dy * c) + ds_q14 + (GM_IPM_CY << 14);
            int ox = (ox_q + 8192) >> 14;
            int oy = (oy_q + 8192) >> 14;
            if ((U32)ox < (U32)GM_IPM_W && (U32)oy < (U32)GM_IPM_H) {
                int idx = oy * GM_IPM_W + ox;
                unsigned char cf = gm_ipm->conf[idx];
                if (cf > 4) {
                    dr[x] = gm_ipm->rgb[idx];
                    /* Gentle decay (~6-8 m persistence so flanking cars stay clear alongside doors) */
                    dc[x] = (unsigned char)(((int)cf * 250) >> 8);
                    do_[x] = (unsigned char)(((int)gm_ipm->occ[idx] * 248) >> 8);
                } else {
                    dr[x] = 0; dc[x] = 0; do_[x] = 0;
                }
            } else {
                dr[x] = 0; dc[x] = 0; do_[x] = 0;
            }
        }
    }
    {
        U32 i;
        for (i = 0; i < GM_IPM_CELLS; i++) {
            gm_ipm->rgb[i] = gm_ipm->tmp_rgb[i];
            gm_ipm->conf[i] = gm_ipm->tmp_conf[i];
            gm_ipm->occ[i] = gm_ipm->tmp_occ[i];
        }
    }
}

static int gm_ipm_abs(int v) { return v < 0 ? -v : v; }

/* Copy a consistent 175x119 RGB565 frame from shared GM_CAMERA via lock-free seqlock. */
static int gm_ipm_read_frame(const GM_CAMERA *cam) {
    U32 s1, s2, i;
    if (!cam || !cam->frame_ok || !gm_ipm) return 0;
    s1 = cam->frame_seq;
    if ((s1 & 1u) || s1 == gm_ipm_last_seq) return 0;
    for (i = 0; i < GM_CAM_CAP_W * GM_CAM_CAP_H; i++) gm_ipm->cap[i] = cam->frame[i];
    s2 = cam->frame_seq;
    if (s1 != s2 || (s2 & 1u)) return 0; /* writer raced; try next tick */
    gm_ipm_last_seq = s2;
    return 1;
}

/* Analyze live 175x119 camera frame:
 *  1) Extract luma + adaptive center-rear pavement color model
 *  2) Compute structural obstacle map (Sobel edges + color/shadow departure, rejecting thin painted lines)
 *  3) Detect rear cross-traffic motion on far-left / far-right edges when creeping/stopped */
static void gm_ipm_analyze_frame(int speed_mm_s) {
    int x, y;
    int sum_r = 0, sum_g = 0, sum_b = 0, sum_y = 0, cnt = 0;
    int road_r, road_g, road_b, road_y;

    /* 1. Convert RGB565 -> 8-bit luma and sample adaptive road patch (center-rear corridor) */
    for (y = 0; y < GM_CAM_CAP_H; y++) {
        const unsigned short *row = gm_ipm->cap + y * GM_CAM_CAP_W;
        unsigned char *yo = gm_ipm->ycur + y * GM_CAM_CAP_W;
        for (x = 0; x < GM_CAM_CAP_W; x++) {
            unsigned short p = row[x];
            if (p == 0u) { yo[x] = 0u; continue; } /* ignore unfilled/tear black pixels */
            {
                int r = ((p >> 11) & 31) << 3;
                int g = ((p >> 5) & 63) << 2;
                int b = (p & 31) << 3;
                int luma = (r * 77 + g * 150 + b * 29) >> 8;
                yo[x] = (unsigned char)(luma ? luma : 1);
                if (x >= 68 && x <= 106 && y >= 66 && y <= 94) {
                    sum_r += r; sum_g += g; sum_b += b; sum_y += luma; cnt++;
                }
            }
        }
    }
    if (cnt <= 0) cnt = 1;
    road_r = sum_r / cnt; road_g = sum_g / cnt; road_b = sum_b / cnt; road_y = sum_y / cnt;

    /* 2. Fast O(1)-per-pixel dark-shadow dilation (ignoring 0x0000 tear/unfilled pixels!) */
    for (y = 0; y < GM_CAM_CAP_H; y++) {
        unsigned char *oo = gm_ipm->obs + y * GM_CAM_CAP_W;
        for (x = 0; x < GM_CAM_CAP_W; x++) oo[x] = 0;
    }
    {
        int dark_thr = road_y - 30;
        if (dark_thr < 20) dark_thr = 20;
        for (y = 14; y < GM_CAM_CAP_H - 2; y++) {
            const unsigned char *yc = gm_ipm->ycur + y * GM_CAM_CAP_W;
            unsigned char *oo = gm_ipm->obs + y * GM_CAM_CAP_W;
            int run = 0;
            for (x = 0; x < GM_CAM_CAP_W; x++) {
                if (yc[x] > 0 && (int)yc[x] < dark_thr) run = 5;
                if (run > 0) { oo[x] = 1; run--; }
            }
            run = 0;
            for (x = GM_CAM_CAP_W - 1; x >= 0; x--) {
                if (yc[x] > 0 && (int)yc[x] < dark_thr) run = 5;
                if (run > 0) { oo[x] = 1; run--; }
            }
        }
        for (x = 4; x < GM_CAM_CAP_W - 4; x++) {
            int run = 0;
            for (y = 14; y < GM_CAM_CAP_H - 2; y++) {
                if (gm_ipm->obs[y * GM_CAM_CAP_W + x] & 1) run = 5;
                if (run > 0) { gm_ipm->obs[y * GM_CAM_CAP_W + x] |= 2; run--; }
            }
            run = 0;
            for (y = GM_CAM_CAP_H - 3; y >= 14; y--) {
                if (gm_ipm->obs[y * GM_CAM_CAP_W + x] & 1) run = 5;
                if (run > 0) { gm_ipm->obs[y * GM_CAM_CAP_W + x] |= 2; run--; }
            }
        }
    }
    for (y = 18; y < GM_CAM_CAP_H - 4; y++) {
        const unsigned short *row = gm_ipm->cap + y * GM_CAM_CAP_W;
        const unsigned char *ym = gm_ipm->ycur + (y - 1) * GM_CAM_CAP_W;
        const unsigned char *yc = gm_ipm->ycur + y * GM_CAM_CAP_W;
        const unsigned char *yp = gm_ipm->ycur + (y + 1) * GM_CAM_CAP_W;
        unsigned char *oo = gm_ipm->obs + y * GM_CAM_CAP_W;
        for (x = 4; x < GM_CAM_CAP_W - 4; x++) {
            unsigned short p = row[x];
            if (p == 0u || yc[x] == 0u || yc[x - 1] == 0u || yc[x + 1] == 0u || ym[x] == 0u || yp[x] == 0u) {
                oo[x] = 0;
                continue;
            }
            {
                int r = ((p >> 11) & 31) << 3;
                int g = ((p >> 5) & 63) << 2;
                int b = (p & 31) << 3;
                int luma = (int)yc[x];
                int gx = gm_ipm_abs((int)yc[x + 1] - (int)yc[x - 1]);
                int gy = gm_ipm_abs((int)yp[x] - (int)ym[x]);
                int grad = gx + gy;
                int dcol = gm_ipm_abs(r - road_r) + gm_ipm_abs(g - road_g) + gm_ipm_abs(b - road_b);
                int sat = gm_ipm_abs(r - g) + gm_ipm_abs(g - b);
                int has_dark_nbr = (oo[x] & 2) != 0;
                int score = 0;
                if (!has_dark_nbr && sat < 42 && luma >= road_y - 22) {
                    score = 0;
                } else {
                    if (grad > 44) score += (grad - 44);
                    if (dcol > 80) score += (dcol - 80) / 2;
                    if (luma < road_y - 42 && luma < 56) score += 80;
                    if (sat > 48 && dcol > 56) score += 60;
                }
                if (score > 255) score = 255;
                oo[x] = (unsigned char)score;
            }
        }
    }

    /* 3. Rear cross-traffic motion alert (far-left & far-right outer edges ONLY when car itself is stopped) */
    if (gm_ipm_have_prev && speed_mm_s < 250) {
        int ml = 0, mr = 0;
        for (y = 22; y < 74; y += 2) {
            const unsigned char *c = gm_ipm->ycur + y * GM_CAM_CAP_W;
            const unsigned char *p = gm_ipm->yprev + y * GM_CAM_CAP_W;
            for (x = 4; x < 38; x += 2) if (gm_ipm_abs((int)c[x] - (int)p[x]) > 26) ml++;
            for (x = 136; x < 170; x += 2) if (gm_ipm_abs((int)c[x] - (int)p[x]) > 26) mr++;
        }
        if (ml >= 36) { if (gm_ipm_cta_l_cnt < 4) gm_ipm_cta_l_cnt++; }
        else if (gm_ipm_cta_l_cnt > 0) gm_ipm_cta_l_cnt--;
        if (mr >= 36) { if (gm_ipm_cta_r_cnt < 4) gm_ipm_cta_r_cnt++; }
        else if (gm_ipm_cta_r_cnt > 0) gm_ipm_cta_r_cnt--;
    } else {
        gm_ipm_cta_l_cnt = 0;
        gm_ipm_cta_r_cnt = 0;
    }
    gm_ipm_radar.cta_left = (unsigned char)(gm_ipm_cta_l_cnt >= 2);
    gm_ipm_radar.cta_right = (unsigned char)(gm_ipm_cta_r_cnt >= 2);

    /* Save luma frame for next tick's cross-traffic comparison */
    {
        U32 i;
        for (i = 0; i < GM_CAM_CAP_W * GM_CAM_CAP_H; i++) gm_ipm->yprev[i] = gm_ipm->ycur[i];
        gm_ipm_have_prev = 1;
    }
}

/* Build precomputed 2D fisheye-calibrated projection LUT once from Hyundai rc#0390 fit:
 *   Horizontal: u_lin = 497 + (X+48)*505.4/(Z+750), compressed by radial barrel k_x=0.040
 *   Vertical:   v_und = 160 + 651187/(Z+597), bowed upward at edges by k_bow=0.130 above v=380
 * Eliminates 15-25% lateral fisheye error on flanking cars AND removes all per-frame divisions! */
static void gm_ipm_build_lut(void) {
    int gx, gy;
    int y_start = GM_IPM_CY + (GM_AZERA_HALF_LEN_MM + 320) / GM_IPM_MM;
    if (!gm_ipm || gm_ipm->lut_ready) return;
    if (y_start < GM_IPM_CY + 1) y_start = GM_IPM_CY + 1;
    for (gy = 0; gy < GM_IPM_H; gy++) {
        int z_mm = (gy - GM_IPM_CY) * GM_IPM_MM - GM_AZERA_HALF_LEN_MM;
        int z_fade, v_und;
        if (gy < y_start || z_mm < 320 || z_mm > 5600) continue;
        z_fade = z_mm <= 4000 ? 255 : z_mm >= 5600 ? 0 : ((5600 - z_mm) * 255) / 1600;
        v_und = 160 + 651187 / (z_mm + 597);
        for (gx = 0; gx < GM_IPM_W; gx++) {
            int x_mm = (gx - GM_IPM_CX) * GM_IPM_MM;
            int du_lin = (int)(((long long)(x_mm + 48) * 505400LL) / ((long long)(z_mm + 750) * 1000LL));
            int du_abs = du_lin < 0 ? -du_lin : du_lin;
            int u_dist, dx, v_dist, u_q3, v_q3, ux, vy, edge_u, r_edge, u_fade, conf;
            if (du_abs > 650) continue;
            /* Forward radial barrel compression: u_dist = 497 + du_lin / (1 + 0.040*(du/500)^2) */
            u_dist = 497 + (int)(((long long)du_lin * 250000LL) / (250000LL + (long long)du_lin * du_lin * 40LL / 1000LL));
            dx = u_dist - 495;
            if (dx < 0) dx = -dx;
            if (v_und > 380) {
                v_dist = 380 + (int)(((long long)(v_und - 380) * 25000000LL) / (25000000LL + 13LL * dx * dx));
            } else {
                v_dist = v_und;
            }
            u_q3 = (u_dist * GM_CAM_CAP_W * 8) / 1000;
            v_q3 = (v_dist * GM_CAM_CAP_H * 8) / 1000;
            ux = u_q3 >> 3;
            vy = v_q3 >> 3;
            if (ux < 3 || ux >= GM_CAM_CAP_W - 4 || vy < 20 || vy >= GM_CAM_CAP_H - 3) continue;
            edge_u = ux - 3;
            r_edge = (GM_CAM_CAP_W - 4) - ux;
            if (r_edge < edge_u) edge_u = r_edge;
            u_fade = edge_u >= 12 ? 255 : (edge_u * 255) / 12;
            conf = (z_fade * u_fade) >> 8;
            if (conf < 16) continue;
            gm_ipm->lut_u[gy * GM_IPM_W + gx] = (unsigned short)u_q3;
            gm_ipm->lut_v[gy * GM_IPM_W + gx] = (unsigned short)v_q3;
            gm_ipm->lut_conf[gy * GM_IPM_W + gx] = (unsigned char)conf;
        }
    }
    gm_ipm->lut_ready = 1;
}

/* Project live 175x119 CAM1: frame onto the ground plane via precomputed 2D fisheye LUT (zero divisions!) */
static void gm_ipm_project_live(void) {
    int gx, gy;
    int y_start = GM_IPM_CY + (GM_AZERA_HALF_LEN_MM + 320) / GM_IPM_MM;
    if (!gm_ipm) return;
    if (!gm_ipm->lut_ready) gm_ipm_build_lut();
    if (y_start < GM_IPM_CY + 1) y_start = GM_IPM_CY + 1;
    for (gy = y_start; gy < GM_IPM_H; gy++) {
        int base = gy * GM_IPM_W;
        const unsigned short *lu = gm_ipm->lut_u + base;
        const unsigned short *lv = gm_ipm->lut_v + base;
        const unsigned char *lc = gm_ipm->lut_conf + base;
        unsigned short *dr = gm_ipm->rgb + base;
        unsigned char *dc = gm_ipm->conf + base;
        unsigned char *do_ = gm_ipm->occ + base;
        for (gx = 0; gx < GM_IPM_W; gx++) {
            unsigned char conf = lc[gx];
            int uq, vq, ux, fx, vy, fy;
            if (!conf) continue;
            uq = (int)lu[gx]; vq = (int)lv[gx];
            ux = uq >> 3; fx = uq & 7;
            vy = vq >> 3; fy = vq & 7;
            /* 2x2 bilinear RGB565 sample from live CAM1: frame */
            {
                const unsigned short *r0 = gm_ipm->cap + vy * GM_CAM_CAP_W;
                const unsigned short *r1 = r0 + GM_CAM_CAP_W;
                unsigned short c00 = r0[ux], c10 = r0[ux + 1], c01 = r1[ux], c11 = r1[ux + 1];
                U32 w00 = (U32)((8 - fx) * (8 - fy)), w10 = (U32)(fx * (8 - fy));
                U32 w01 = (U32)((8 - fx) * fy), w11 = (U32)(fx * fy);
                U32 rb = (((c00 & 0xf81fu) * w00 + (c10 & 0xf81fu) * w10 + (c01 & 0xf81fu) * w01 + (c11 & 0xf81fu) * w11) >> 6) & 0xf81fu;
                U32 g = (((c00 & 0x07e0u) * w00 + (c10 & 0x07e0u) * w10 + (c01 & 0x07e0u) * w01 + (c11 & 0x07e0u) * w11) >> 6) & 0x07e0u;
                dr[gx] = (unsigned short)(rb | g);
            }
            dc[gx] = conf;
            /* 3x3 averaged obstacle score from live obs[] map, smoothed temporally */
            {
                const unsigned char *o0 = gm_ipm->obs + (vy - 1) * GM_CAM_CAP_W + ux;
                const unsigned char *o1 = o0 + GM_CAM_CAP_W;
                const unsigned char *o2 = o1 + GM_CAM_CAP_W;
                int oavg = ((int)o0[-1] + o0[0] + o0[1] + o1[-1] + o1[0] + o1[1] + o2[-1] + o2[0] + o2[1]) / 9;
                int new_occ = oavg > 38 ? ((oavg - 38) * 3) : 0;
                if (new_occ > 255) new_occ = 255;
                do_[gx] = (unsigned char)(((int)do_[gx] * 2 + new_occ * 3) / 5);
            }
            gm_ipm_has_pixels = 1;
        }
    }
}

/* Evaluate one spatial box in physical mm relative to Azera center; returns 0=clear, 1=caution, 2=close */
static unsigned char gm_ipm_eval_zone(int x0_mm, int x1_mm, int y0_mm, int y1_mm,
                                      int close_mm, int side_mode) {
    int gx0 = GM_IPM_CX + x0_mm / GM_IPM_MM, gx1 = GM_IPM_CX + x1_mm / GM_IPM_MM;
    int gy0 = GM_IPM_CY + y0_mm / GM_IPM_MM, gy1 = GM_IPM_CY + y1_mm / GM_IPM_MM;
    int x, y, hits_total = 0, hits_close = 0;
    if (!gm_ipm || !gm_ipm_has_pixels) return 0;
    if (gx0 < 0) gx0 = 0; if (gx1 >= GM_IPM_W) gx1 = GM_IPM_W - 1;
    if (gy0 < 0) gy0 = 0; if (gy1 >= GM_IPM_H) gy1 = GM_IPM_H - 1;
    for (y = gy0; y <= gy1; y++) {
        const unsigned char *oc = gm_ipm->occ + y * GM_IPM_W;
        const unsigned char *cf = gm_ipm->conf + y * GM_IPM_W;
        int y_mm = (y - GM_IPM_CY) * GM_IPM_MM;
        for (x = gx0; x <= gx1; x++) {
            if (cf[x] < 50 || oc[x] < 118) continue;
            hits_total++;
            {
                int x_mm = (x - GM_IPM_CX) * GM_IPM_MM;
                int dist = side_mode ? (gm_ipm_abs(x_mm) - GM_AZERA_HALF_WID_MM) : (y_mm - GM_AZERA_HALF_LEN_MM);
                if (dist <= close_mm) hits_close++;
            }
        }
    }
    if (hits_close >= 16) return 2;
    if (hits_total >= 26) return 1;
    return 0;
}

/* Estimate closest high-confidence IPM rear obstacle behind bumper in cm (0 = none within 3 m) */
static int gm_ipm_closest_rear_cm(void) {
    int gx0 = GM_IPM_CX - 1050 / GM_IPM_MM, gx1 = GM_IPM_CX + 1050 / GM_IPM_MM;
    int gy0 = GM_IPM_CY + (GM_AZERA_HALF_LEN_MM + 300) / GM_IPM_MM;
    int gy1 = GM_IPM_CY + (GM_AZERA_HALF_LEN_MM + 2400) / GM_IPM_MM;
    int y, x;
    if (!gm_ipm || !gm_ipm_has_pixels) return 0;
    if (gx0 < 0) gx0 = 0; if (gx1 >= GM_IPM_W) gx1 = GM_IPM_W - 1;
    if (gy0 < 0) gy0 = 0; if (gy1 >= GM_IPM_H) gy1 = GM_IPM_H - 1;
    for (y = gy0; y <= gy1; y++) {
        const unsigned char *oc = gm_ipm->occ + y * GM_IPM_W;
        const unsigned char *cf = gm_ipm->conf + y * GM_IPM_W;
        int row_hits = 0;
        for (x = gx0; x <= gx1; x++) {
            if (cf[x] >= 55 && oc[x] >= 120) row_hits++;
        }
        if (row_hits >= 5) {
            int z_mm = (y - GM_IPM_CY) * GM_IPM_MM - GM_AZERA_HALF_LEN_MM;
            return z_mm > 200 ? (z_mm / 10) : 20;
        }
    }
    return 0;
}

static void gm_ipm_update_radar(void) {
    /* Left & right side zones (tight: warn <= 2.5 ft from body, double-chirp <= 1.3 ft) */
    gm_ipm_radar.left_side = gm_ipm_eval_zone(-1690, -1080, -1950, 2400, 400, 1);
    gm_ipm_radar.right_side = gm_ipm_eval_zone(1080, 1690, -1950, 2400, 400, 1);
    /* Rear left / center / right zones (warn <= 4.0 ft [1220 mm], double-chirp <= 1.8 ft [550 mm]) */
    gm_ipm_radar.rear_left = gm_ipm_eval_zone(-1650, -520, GM_AZERA_HALF_LEN_MM + 250, GM_AZERA_HALF_LEN_MM + 1220, 550, 0);
    gm_ipm_radar.rear_center = gm_ipm_eval_zone(-580, 580, GM_AZERA_HALF_LEN_MM + 250, GM_AZERA_HALF_LEN_MM + 1220, 550, 0);
    gm_ipm_radar.rear_right = gm_ipm_eval_zone(520, 1650, GM_AZERA_HALF_LEN_MM + 250, GM_AZERA_HALF_LEN_MM + 1220, 550, 0);
}

/* Main per-tick update taking pre-consumed DrFish motion so the 2D world tracker shares the exact same delta */
static int gm_ipm_step_motion(const GM_CAMERA *cam, int d_mm, int dyaw, int spd) {
    int changed = 0;
    int has_cam = (cam && cam->frame_ok);
    if (!has_cam && !gm_ipm_has_pixels) return 0;
    if (!gm_ipm_ensure_mem()) return 0;

    gm_ipm_acc_dist_mm += d_mm;
    gm_ipm_acc_dyaw_mdeg += dyaw;
    if (gm_ipm_has_pixels && (gm_ipm_abs(gm_ipm_acc_dist_mm) >= 28 || gm_ipm_abs(gm_ipm_acc_dyaw_mdeg) >= 350)) {
        gm_ipm_advect(gm_ipm_acc_dist_mm, gm_ipm_acc_dyaw_mdeg);
        gm_ipm_acc_dist_mm = 0;
        gm_ipm_acc_dyaw_mdeg = 0;
        changed = 1;
    }
    if (has_cam && gm_ipm_read_frame(cam)) {
        int eff_spd = spd;
        if (d_mm >= 25 || gm_ipm_abs(dyaw) >= 250) eff_spd = 1000;
        gm_ipm_analyze_frame(eff_spd);
        gm_ipm_project_live();
        changed = 1;
    }
    if (changed) gm_ipm_update_radar();
    return changed;
}

static int gm_ipm_step(const GM_CAMERA *cam) {
    int d_mm = 0, dyaw = 0, spd = 0;
    gm_gps_cam_consume_motion(&d_mm, &dyaw, &spd);
    return gm_ipm_step_motion(cam, d_mm, dyaw, spd);
}

/* Return highest active obstacle alert level across all 5 zones + cross-traffic (0=clear, 1=caution, 2=close) */
static int gm_ipm_radar_level(void) {
    int m = gm_ipm_radar.left_side;
    if (gm_ipm_radar.right_side > m) m = gm_ipm_radar.right_side;
    if (gm_ipm_radar.rear_left > m) m = gm_ipm_radar.rear_left;
    if (gm_ipm_radar.rear_center > m) m = gm_ipm_radar.rear_center;
    if (gm_ipm_radar.rear_right > m) m = gm_ipm_radar.rear_right;
    if (gm_ipm_radar.cta_left || gm_ipm_radar.cta_right) m = 2;
    return m;
}

/* Fast half-res (147x240) blend of temporal IPM onto a 147x240 background buffer (4x faster on WinCE!) */
static void gm_ipm_composite_half(unsigned short *bg147, int mm_px_full) {
    int x, y, mm_cell = mm_px_full * 2;
    if (!gm_ipm || !gm_ipm_has_pixels || mm_cell <= 0) return;
    if (mm_cell == GM_IPM_MM) {
        /* 1:1 exact copy/blend at Close zoom (zero coordinate division!) */
        U32 i;
        for (i = 0; i < GM_IPM_CELLS; i++) {
            unsigned char cf = gm_ipm->conf[i];
            if (cf > 10) bg147[i] = gm_cam_blend565(bg147[i], gm_ipm->rgb[i], ((int)cf * 232) >> 8);
        }
        return;
    }
    for (y = 0; y < GM_IPM_H; y++) {
        int gy = ((y - GM_IPM_CY) * mm_cell) / GM_IPM_MM + GM_IPM_CY;
        unsigned short *row = bg147 + y * GM_IPM_W;
        if ((U32)gy >= (U32)GM_IPM_H) continue;
        {
            const unsigned short *sr = gm_ipm->rgb + gy * GM_IPM_W;
            const unsigned char *sc = gm_ipm->conf + gy * GM_IPM_W;
            for (x = 0; x < GM_IPM_W; x++) {
                int gx = ((x - GM_IPM_CX) * mm_cell) / GM_IPM_MM + GM_IPM_CX;
                if ((U32)gx >= (U32)GM_IPM_W) continue;
                if (sc[gx] > 10) row[x] = gm_cam_blend565(row[x], sr[gx], ((int)sc[gx] * 232) >> 8);
            }
        }
    }
}

/* Draw sleek, text-free proximity radar arcs around the top-down Azera sprite (only when occupied) */
static void gm_ipm_draw_radar_arcs(const GM_AZERA_SPRITE *sp) {
    int cx = GM_CAM_TD_CX, cy = GM_CAM_TD_CY;
    int mm_px = (int)sp->cm_px;
    int hw = (int)sp->car_w / 2, hh = (int)sp->car_h / 2;
    unsigned short c_amb = gm_cam_c565(255, 192, 24);
    unsigned short c_red = gm_cam_c565(250, 44, 44);
    unsigned short c_shd = gm_cam_c565(14, 18, 24);
    int y, x, side;

    /* 1. Left & Right side flank arcs (adjacent parked cars tracked by temporal memory) */
    for (side = -1; side <= 1; side += 2) {
        unsigned char lvl = (side < 0) ? gm_ipm_radar.left_side : gm_ipm_radar.right_side;
        if (!lvl) continue;
        {
            unsigned short col = (lvl >= 2) ? c_red : c_amb;
            int band_off = hw + (lvl >= 2 ? 5 : 10);
            int y0 = cy - hh + 12, y1 = cy + hh - 10;
            int thick = (lvl >= 2) ? 6 : 4;
            for (y = y0; y <= y1; y++) {
                /* Subtle outward curve hugging the Azera's side profile */
                int ny = y - cy;
                int bow = (hh > 4) ? ((hh * hh - ny * ny) * 4) / (hh * hh) : 0;
                int bx = cx + side * (band_off + bow);
                int xx0 = (side < 0) ? (bx - thick) : bx;
                gm_cam_fill_rect_a(xx0 - 1, y, thick + 2, 1, c_shd, 130);
                gm_cam_fill_rect_a(xx0, y, thick, 1, col, (lvl >= 2) ? 235 : 185);
            }
        }
    }

    /* 2. Rear-Left, Rear-Center, Rear-Right bumper proximity arcs */
    {
        unsigned char lvls[3] = { gm_ipm_radar.rear_left, gm_ipm_radar.rear_center, gm_ipm_radar.rear_right };
        int seg;
        for (seg = 0; seg < 3; seg++) {
            unsigned char lvl = lvls[seg];
            unsigned short col;
            int x0, x1, by, thick;
            if (!lvl) continue;
            col = (lvl >= 2) ? c_red : c_amb;
            by = cy + hh + (lvl >= 2 ? 9 : 16);
            thick = (lvl >= 2) ? 6 : 4;
            if (seg == 0) { x0 = cx - hw - 10; x1 = cx - hw / 3 - 2; }
            else if (seg == 1) { x0 = cx - hw / 3 + 2; x1 = cx + hw / 3 - 2; }
            else { x0 = cx + hw / 3 + 2; x1 = cx + hw + 10; }
            for (x = x0; x <= x1; x++) {
                int dx = x - cx;
                int curve = (dx * dx) / (hw * 6 + 40);
                int yy = by - curve;
                gm_cam_fill_rect_a(x, yy - 1, 1, thick + 2, c_shd, 130);
                gm_cam_fill_rect_a(x, yy, 1, thick, col, (lvl >= 2) ? 240 : 190);
            }
        }
    }

    /* 3. Rear cross-traffic motion chevron pulse on left/right rear edge */
    for (side = -1; side <= 1; side += 2) {
        unsigned char cta = (side < 0) ? gm_ipm_radar.cta_left : gm_ipm_radar.cta_right;
        int ax, ay, k;
        if (!cta) continue;
        ax = cx + side * (hw + 22);
        ay = cy + hh + 24;
        if (ax < GM_CAM_TD_X + 10) ax = GM_CAM_TD_X + 10;
        if (ax > 788) ax = 788;
        if (ay > 456) ay = 456;
        /* Inward-pointing red/amber alert chevron (zero text) */
        for (k = 0; k < 10; k++) {
            int px = ax + side * k;
            gm_cam_fill_rect_a(px, ay - k - 1, 3, 3, c_red, 235);
            gm_cam_fill_rect_a(px, ay + k - 1, 3, 3, c_red, 235);
        }
    }
    (void)mm_px;
}
