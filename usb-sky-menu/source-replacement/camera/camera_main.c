/* AzeraCamera.exe: fast-start reverse camera + unlocked 2x2 box-filtered UYVY
 * capture + async INT8 person/vehicle segmentation & contour detector.
 *
 * v2.0.45 upgrades:
 *  - Async model loading inside det_worker_main (THREAD_PRIORITY_BELOW_NORMAL) so
 *    camera_main responds to Reverse immediately even right after boot.
 *  - Model search order: azera-seg-int8.bin (USB -> DiskA3) -> azera-det-int8.bin.
 *  - Zero black-screen wait: polls every 10 ms until LibVideo live flag + non-black
 *    UYVY frame (yavg>=8 || ymax>=24, 950 ms night safety cap) before publishing
 *    GM_CAM_SHOWING.
 *  - Minimal DirectDraw Surface Lock hold: copies 2x2 UYVY stage (~1 ms) and unlocks
 *    IMMEDIATELY before running box-filtered YUV->BGR/RGB565 conversion outside lock.
 *  - Buffered in-memory logging (SPSC worker ring + lazy USB flush) so USB flash I/O
 *    never stalls reverse startup.
 *  - Generation counter (g_det_gen), black-frame skip, synchronized g_det_frame
 *    snapshot for contact-shadow fallback, re-sort closest-first, and segmentation-
 *    aware 1-frame temporal confirmation. */
typedef void *H; typedef unsigned U32; typedef unsigned short W;
#include "camera-shared.h"
#include "../vision/azera_det.h"

extern H CreateMutexW(void *, int, const W *);
extern U32 GetLastError(void);
extern H CreateFileMappingW(H, void *, U32, U32, U32, const W *);
extern void *MapViewOfFile(H, U32, U32, U32, U32);
extern H LoadLibraryW(const W *);
extern void *GetProcAddressW(H, const W *);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);
extern H CreateFileW(const W *, U32, U32, void *, U32, U32, H);
extern int ReadFile(H, void *, U32, U32 *, void *);
extern int WriteFile(H, const void *, U32, U32 *, void *);
extern U32 GetFileSize(H, U32 *);
extern U32 SetFilePointer(H, int, int *, U32);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W *, void *);
extern U32 GetFileAttributesW(const W *);
extern H CreateThread(void *, U32, void *, void *, U32, U32 *);
extern int SetThreadPriority(H, int);
extern void *VirtualAlloc(void *, U32, U32, U32);
extern int VirtualFree(void *, U32, U32);

#define L(s) ((const W *)u##s)
#define DET_IN_W 192
#define DET_IN_H 128
#define DET_THRESH_PERSON_SEG   30
#define DET_THRESH_VEHICLE_SEG  26
#define DET_THRESH_PERSON_BOX   44
#define DET_THRESH_VEHICLE_BOX  42
#define DET_INSTANT_BOX         55   /* box-only >=55% publishes immediately */
#define DET_INSTANT_SEG         34   /* segmentation-verified mask >=34% publishes immediately */

volatile U32 camera_build_tag = 0x43414d36u;   /* "CAM6"; ce_build needs one initialised global (.data) */

/* -------------------------------------------------------------------------
 * Lock-Free Buffered Logger (zero synchronous USB I/O on reverse hot path)
 * ------------------------------------------------------------------------- */
#define CAM_LOG_CAP  8192u
#define CAM_WLOG_CAP 4096u  /* power of 2 for SPSC ring */
static char g_log_buf[CAM_LOG_CAP];
static U32  g_log_len = 0;
static U32  g_log_last_flush = 0;
static int  g_log_dir_made = 0;

static char g_wlog_ring[CAM_WLOG_CAP];
static volatile U32 g_wlog_w = 0;
static volatile U32 g_wlog_r = 0;

static int cam_fmt_u32(char *dst, int cap, U32 v) {
    U32 d = 1000000000u;
    int k = 0;
    while (d > 1u && v / d == 0u) d /= 10u;
    while (d && k < cap) { dst[k++] = (char)('0' + (v / d) % 10u); d /= 10u; }
    return k;
}
static int cam_fmt_str(char *dst, int cap, const char *s) {
    int k = 0;
    while (*s && k < cap) dst[k++] = *s++;
    return k;
}
static int cam_fmt_line(char *line, const char *s) {
    int k = 0;
    line[k++] = 't'; line[k++] = '=';
    k += cam_fmt_u32(line + k, 16, GetTickCount());
    line[k++] = ' ';
    k += cam_fmt_str(line + k, 224 - k, s);
    line[k++] = 13; line[k++] = 10;
    return k;
}
static void clog_append_main(const char *data, U32 len) {
    U32 i;
    if (len >= CAM_LOG_CAP) return;
    if (g_log_len + len > CAM_LOG_CAP) {
        /* Drop oldest half in memory rather than blocking on USB */
        U32 keep = CAM_LOG_CAP / 2u;
        if (keep > g_log_len) keep = g_log_len;
        for (i = 0; i < keep; i++) g_log_buf[i] = g_log_buf[g_log_len - keep + i];
        g_log_len = keep;
    }
    for (i = 0; i < len; i++) g_log_buf[g_log_len + i] = data[i];
    g_log_len += len;
}
static void clog(const char *s) {
    char line[240];
    int k = cam_fmt_line(line, s);
    clog_append_main(line, (U32)k);
}
static void wlog(const char *s) {
    char line[240];
    int k = cam_fmt_line(line, s);
    U32 w = g_wlog_w, r = g_wlog_r;
    U32 used = w - r;
    int i;
    if (used + (U32)k >= CAM_WLOG_CAP) return; /* ring full -> drop rather than block */
    for (i = 0; i < k; i++) g_wlog_ring[(w + (U32)i) & (CAM_WLOG_CAP - 1u)] = line[i];
    g_wlog_w = w + (U32)k;
}
static void clog_drain_worker(void) {
    U32 r = g_wlog_r, w = g_wlog_w;
    char tmp[256];
    while (r != w) {
        U32 n = w - r;
        U32 i;
        if (n > sizeof(tmp)) n = sizeof(tmp);
        for (i = 0; i < n; i++) tmp[i] = g_wlog_ring[(r + i) & (CAM_WLOG_CAP - 1u)];
        r += n;
        g_wlog_r = r;
        clog_append_main(tmp, n);
    }
}
static void clog_flush(void) {
    H f; U32 n = 0;
    clog_drain_worker();
    if (g_log_len == 0u) return;
    if (!g_log_dir_made) {
        CreateDirectoryW(L("\\DiskB\\GMarketLogs"), 0);
        g_log_dir_made = 1;
    }
    f = CreateFileW(L("\\DiskB\\GMarketLogs\\AzeraCamera.log"), 0x40000000u, 1, 0, 4, 0x80, 0);
    if (f != (H)0xffffffffu) {
        SetFilePointer(f, 0, 0, 2);
        WriteFile(f, g_log_buf, g_log_len, &n, 0);
        CloseHandle(f);
        g_log_len = 0;
    }
    g_log_last_flush = GetTickCount();
}
static void clog_hex_fn(int from_worker, const char *tag, U32 a, U32 b, U32 c, U32 d) {
    static const char hx[] = "0123456789ABCDEF";
    char buf[196]; int k = 0, j, i; U32 vals[4] = { a, b, c, d };
    k += cam_fmt_str(buf + k, 100, tag);
    for (j = 0; j < 4 && k < 180; j++) {
        buf[k++] = ' ';
        for (i = 28; i >= 0; i -= 4) buf[k++] = hx[(vals[j] >> i) & 15u];
    }
    buf[k] = 0;
    if (from_worker) wlog(buf); else clog(buf);
}
static void clog_hex(const char *tag, U32 a, U32 b, U32 c, U32 d) {
    clog_hex_fn(0, tag, a, b, c, d);
}
static void wlog_hex(const char *tag, U32 a, U32 b, U32 c, U32 d) {
    clog_hex_fn(1, tag, a, b, c, d);
}

typedef int (*FN1)(int);
typedef int (*DD_GETCAPS)(void *, void *, void *);
typedef int (*DD_UPDATEOVL)(void *, const int *, void *, const int *, U32, void *);
typedef int (*DD_LOCK)(void *, void *, void *, U32, void *);
typedef int (*DD_UNLOCK)(void *, void *);

static int cam_libvideo_anchors(const unsigned char *b) {
    return *(const U32 *)(b + 0x31c4u) == 0xe59b0174u &&
           *(const U32 *)(b + 0x31d8u) == 0xe593f024u &&
           *(const U32 *)(b + 0x3b18u) == 0xe3a05b01u &&
           *(const U32 *)(b + 0x3b54u) == 0xe59e406cu &&
           *(const U32 *)(b + 0x3ba8u) == 0xe599017cu;
}

static int cam_apply_overlay_rect(const unsigned char *b, int want_split, U32 x, U32 y, U32 w, U32 h) {
    void *dd = *(void *volatile *)(b + 0xa3f0u);
    void *prim = *(void *volatile *)(b + 0xa3f4u);
    void *ovl = *(void *volatile *)(b + 0xa3f8u);
    U32 caps[32];
    int rc_src[4] = { 0, 0, 700, 476 };
    int rc_dst[4];
    U32 i, align_sz = 0, min_str = 1000;
    if (!dd || !prim || !ovl) return -1;
    for (i = 0; i < 32; i++) caps[i] = 0;
    caps[0] = 0x80u;
    {
        void **dd_vt = *(void ***)dd;
        DD_GETCAPS get_caps = (DD_GETCAPS)dd_vt[0x24u / 4u];
        if (get_caps(dd, caps, 0) != 0 || caps[0x48u / 4u] == 0) return 0;
        align_sz = caps[0x60u / 4u];
        min_str = caps[0x64u / 4u];
        if (min_str < 1000u) min_str = 1000u;
    }
    if (want_split && w >= 200u && h >= 120u && x < 800u && y < 480u) {
        U32 r = x + (w * min_str + 999u) / 1000u;
        U32 bt = y + (h * min_str) / 1000u;
        if (r > 800u) r = 800u;
        if (bt > 480u) bt = 480u;
        if (align_sz > 1u) {
            r = ((r + align_sz - 1u) / align_sz) * align_sz;
            if (r > 800u) r = (800u / align_sz) * align_sz;
        }
        rc_dst[0] = (int)x; rc_dst[1] = (int)y; rc_dst[2] = (int)r; rc_dst[3] = (int)bt;
    } else {
        rc_dst[0] = 0; rc_dst[1] = 0; rc_dst[2] = 800; rc_dst[3] = 480;
    }
    {
        void **ovl_vt = *(void ***)ovl;
        DD_UPDATEOVL update_ovl = (DD_UPDATEOVL)ovl_vt[0x6cu / 4u];
        return update_ovl(ovl, rc_src, prim, rc_dst, 0x400u, 0) == 0 ? 1 : 0;
    }
}

/* -------------------------------------------------------------------------
 * Persistent De-Torn Frame Buffers + UYVY Stage + INT8 Worker State
 * ------------------------------------------------------------------------- */
/* 2x2 UYVY stage: two 32-bit UYVY macropixels (row sy0 & sy1) per 192x192 output pixel.
 * Copied in ~1 ms inside IDirectDrawSurface::Lock; all YUV->RGB runs AFTER Unlock! */
static U32            g_uyvy_stage[DET_IN_H * DET_IN_W * 2];
static U32            g_uyvy_xoff[DET_IN_W];
static U32            g_uyvy_sy0[DET_IN_H];
static U32            g_uyvy_sy1[DET_IN_H];
static int            g_uyvy_lut_ready = 0;

static unsigned short g_clean_frame[GM_CAM_CAP_W * GM_CAM_CAP_H];
static unsigned short g_det_frame[GM_CAM_CAP_W * GM_CAM_CAP_H]; /* exact frame snapshot matching g_det_bgr */
static unsigned char  g_clean_bgr[DET_IN_W * DET_IN_H * 3];
static unsigned char  g_det_bgr[DET_IN_W * DET_IN_H * 3];
static int            g_clean_has_valid = 0;
static volatile U32   g_clean_tick = 0;

static AZERA_DET_CTX  g_det_ctx;
static unsigned char *g_det_model;
static void          *g_det_scratch;
static volatile int   g_det_ready = 0;
static volatile int   g_det_is_seg = 0;
static volatile int   g_det_worker_idle = 1;
static volatile int   g_det_stop = 0;
static volatile int   g_det_active = 0;
static volatile int   g_det_abort = 0;
static volatile U32   g_det_gen = 1;       /* incremented on every reverse entry/exit */
static volatile U32   g_det_in_gen = 0;    /* generation of the frame in g_det_bgr */
static volatile U32   g_det_in_yavg = 128; /* luma average of the frame in g_det_bgr */
static volatile U32   g_det_in_tick = 0;   /* GetTickCount() when g_det_bgr was staged */
static volatile U32   g_det_in_seq = 0;
static volatile U32   g_det_runs = 0;
static volatile U32   g_det_ms_sum = 0;
static volatile U32   g_det_people_hits = 0;
static volatile U32   g_det_veh_hits = 0;
static volatile U32   g_det_last_ms = 0;
static volatile U32   g_last_tear_pct = 0;
static volatile U32   g_last_yavg = 128;
static volatile U32   g_last_raw_cnt = 0;

/* Previous raw frame boxes for 2-frame temporal confirmation of borderline hits */
static AZERA_DET_BOX g_prev_raw[AZERA_DET_MAX_BOXES];
static int g_prev_raw_n = 0;

static void cam_init_uyvy_lut(void) {
    int i;
    if (g_uyvy_lut_ready) return;
    for (i = 0; i < DET_IN_W; i++) {
        int sx = (i * 700 + DET_IN_W / 2) / DET_IN_W;
        if (sx >= 698) sx = 698;
        g_uyvy_xoff[i] = (U32)(sx & ~1) * 2u; /* aligned 4-byte UYVY macropixel offset */
    }
    for (i = 0; i < DET_IN_H; i++) {
        int sy0 = (i * 476) / DET_IN_H;
        int sy1 = sy0 + 1;
        if (sy0 >= 475) sy0 = 474;
        if (sy1 >= 476) sy1 = 475;
        g_uyvy_sy0[i] = (U32)sy0;
        g_uyvy_sy1[i] = (U32)sy1;
    }
    g_uyvy_lut_ready = 1;
}

static void det_reset_clean_bufs(void) {
    U32 i;
    for (i = 0; i < (U32)(GM_CAM_CAP_W * GM_CAM_CAP_H); i++) g_clean_frame[i] = 0;
    for (i = 0; i < (U32)(DET_IN_W * DET_IN_H * 3); i++) g_clean_bgr[i] = 0;
    g_clean_has_valid = 0;
    g_clean_tick = 0;
}

static int det_abs_i(int v) { return v < 0 ? -v : v; }

/* Explicit field + polygon copy avoids compiler_rt __aeabi_memcpy (NEON -> WinCE 0xC000001D!) */
static void det_copy_box(AZERA_DET_BOX *d, const AZERA_DET_BOX *s) {
    int k, pn = (int)s->poly_n;
    if (pn > GM_DET_POLY_MAX) pn = GM_DET_POLY_MAX;
    d->x0 = s->x0; d->y0 = s->y0; d->x1 = s->x1; d->y1 = s->y1;
    d->cls = s->cls; d->score = s->score; d->dist_cm = s->dist_cm;
    d->lat_cm = s->lat_cm;
    d->sigma_rho_q12 = s->sigma_rho_q12;
    d->ang_size_q12 = s->ang_size_q12;
    d->contact_u = s->contact_u;
    d->contact_v = s->contact_v;
    d->flags = s->flags;
    d->poly_n = (unsigned char)pn;
    for (k = 0; k < pn; k++) {
        d->poly_x[k] = s->poly_x[k];
        d->poly_y[k] = s->poly_y[k];
    }
}

static void det_publish_box(GM_DET_BOX *d, const AZERA_DET_BOX *s) {
    int k, pn = (int)s->poly_n;
    if (pn > GM_DET_POLY_MAX) pn = GM_DET_POLY_MAX;
    d->x0 = s->x0; d->y0 = s->y0; d->x1 = s->x1; d->y1 = s->y1;
    d->cls = s->cls; d->score = s->score; d->dist_cm = s->dist_cm;
    d->lat_cm = s->lat_cm;
    d->sigma_rho_q12 = s->sigma_rho_q12;
    d->ang_size_q12 = s->ang_size_q12;
    d->contact_u = s->contact_u;
    d->contact_v = s->contact_v;
    d->flags = s->flags;
    d->poly_n = (unsigned char)pn;
    for (k = 0; k < pn; k++) {
        d->poly_x[k] = s->poly_x[k];
        d->poly_y[k] = s->poly_y[k];
    }
}

/* Insertion-sort detections closest-first (ascending dist_cm) without struct memcpy */
static void det_sort_closest(AZERA_DET_BOX *arr, int n) {
    int i, j;
    AZERA_DET_BOX key;
    for (i = 1; i < n; i++) {
        det_copy_box(&key, &arr[i]);
        j = i - 1;
        while (j >= 0 && arr[j].dist_cm > key.dist_cm) {
            det_copy_box(&arr[j + 1], &arr[j]);
            j--;
        }
        det_copy_box(&arr[j + 1], &key);
    }
}

/* Confirm raw boxes:
 *  - Segmentation-verified silhouettes (poly_n >= 3) publish on 1 frame at >=42% (48% dark)
 *    because coherent mask geometry already rejects single-frame CMOS grain.
 *  - Box-only fallback publishes on 1 frame at >=55% (62% dark); borderline hits require
 *    a 2-frame same-class match within +/-220 norm units. */
static int det_filter_temporal(const AZERA_DET_BOX *raw, int raw_n, AZERA_DET_BOX *out, U32 yavg) {
    int i, j, out_n = 0;
    int dark = (yavg < 24u);
    int box_thr = dark ? 62 : DET_INSTANT_BOX;
    int seg_thr = dark ? 38 : DET_INSTANT_SEG;
    int dark_min = g_det_is_seg ? 26 : 46;
    for (i = 0; i < raw_n && out_n < GM_DET_MAX; i++) {
        int has_mask = (raw[i].poly_n >= 3);
        int instant_thr = has_mask ? seg_thr : box_thr;
        int pass = ((int)raw[i].score >= instant_thr);
        if (!pass && (!dark || raw[i].score >= dark_min)) {
            int cx = ((int)raw[i].x0 + (int)raw[i].x1) >> 1;
            int cy = ((int)raw[i].y0 + (int)raw[i].y1) >> 1;
            for (j = 0; j < g_prev_raw_n; j++) {
                int pcx, pcy;
                if (g_prev_raw[j].cls != raw[i].cls) continue;
                pcx = ((int)g_prev_raw[j].x0 + (int)g_prev_raw[j].x1) >> 1;
                pcy = ((int)g_prev_raw[j].y0 + (int)g_prev_raw[j].y1) >> 1;
                if (det_abs_i(cx - pcx) <= 220 && det_abs_i(cy - pcy) <= 220) {
                    pass = 1;
                    break;
                }
            }
        }
        if (pass) det_copy_box(&out[out_n++], &raw[i]);
    }
    g_prev_raw_n = raw_n > AZERA_DET_MAX_BOXES ? AZERA_DET_MAX_BOXES : raw_n;
    for (i = 0; i < g_prev_raw_n; i++) det_copy_box(&g_prev_raw[i], &raw[i]);
    return out_n;
}

static void det_log_summary(int from_worker, const char *prefix, const GM_CAMERA *c) {
    char buf[220];
    int k = 0, i;
    U32 runs = g_det_runs;
    U32 avg = runs ? (g_det_ms_sum / runs) : 0u;
    U32 cnt = c ? c->det_count : 0u;
    k += cam_fmt_str(buf + k, 28, prefix);
    k += cam_fmt_str(buf + k, 8, " n=");      k += cam_fmt_u32(buf + k, 8, runs);
    k += cam_fmt_str(buf + k, 8, " avg=");    k += cam_fmt_u32(buf + k, 8, avg);
    k += cam_fmt_str(buf + k, 8, "ms last="); k += cam_fmt_u32(buf + k, 8, g_det_last_ms);
    k += cam_fmt_str(buf + k, 8, "ms tear="); k += cam_fmt_u32(buf + k, 6, g_last_tear_pct);
    k += cam_fmt_str(buf + k, 8, "% raw=");   k += cam_fmt_u32(buf + k, 6, g_last_raw_cnt);
    k += cam_fmt_str(buf + k, 6, " cur=");    k += cam_fmt_u32(buf + k, 6, cnt);
    if (c && cnt > 0 && cnt <= GM_DET_MAX) {
        int show_n = (int)cnt > 3 ? 3 : (int)cnt;
        for (i = 0; i < show_n && k < 180; i++) {
            const GM_DET_BOX *b = &c->dets[i];
            U32 ft10 = ((U32)b->dist_cm * 100u + 152u) / 305u; /* tenths of a foot */
            k += cam_fmt_str(buf + k, 6, b->cls == GM_DET_PERSON ? " P:" : " V:");
            k += cam_fmt_u32(buf + k, 6, b->score);
            if (b->poly_n >= 3 && k < 204) {
                buf[k++] = 's';
                k += cam_fmt_u32(buf + k, 4, b->poly_n);
            }
            if (k < 210) buf[k++] = '@';
            k += cam_fmt_u32(buf + k, 6, ft10 / 10u);
            if (k < 210) buf[k++] = '.';
            k += cam_fmt_u32(buf + k, 4, ft10 % 10u);
            k += cam_fmt_str(buf + k, 4, "ft");
        }
    }
    buf[k] = 0;
    if (from_worker) wlog(buf); else clog(buf);
}

static int det_try_load_model(GM_CAMERA *c) {
    static const W *paths[6] = {
        L("\\DiskB\\Models\\azera-seg-int8.bin"),
        L("\\DiskA3\\GMarket\\Models\\azera-seg-int8.bin"),
        L("\\DiskA3\\GMarket\\azera-seg-int8.bin"),
        L("\\DiskB\\Models\\azera-det-int8.bin"),
        L("\\DiskA3\\GMarket\\Models\\azera-det-int8.bin"),
        L("\\DiskA3\\GMarket\\azera-det-int8.bin")
    };
    static const char *labels[6] = {
        "det: loaded USB seg model bytes=",
        "det: loaded DiskA3/Models seg model bytes=",
        "det: loaded DiskA3/GMarket seg model bytes=",
        "det: loaded USB det model bytes=",
        "det: loaded DiskA3/Models det model bytes=",
        "det: loaded DiskA3/GMarket det model bytes="
    };
    int i;
    if (g_det_ready) return 1;
    for (i = 0; i < 6; i++) {
        H f = CreateFileW(paths[i], 0x80000000u, 1, 0, 3, 0x80, 0);
        U32 fsz, rd = 0, sc_sz;
        unsigned char *mod;
        void *sc;
        if (f == (H)0xffffffffu) continue;
        fsz = GetFileSize(f, 0);
        if (fsz < 1024u || fsz > 12u * 1024u * 1024u) {
            CloseHandle(f);
            wlog_hex("det: invalid model size (idx/fsz):", (U32)i, fsz, 0, 0);
            continue;
        }
        mod = (unsigned char *)VirtualAlloc(0, fsz, 0x3000u, 0x04u);
        if (!mod) {
            CloseHandle(f);
            wlog_hex("det: VirtualAlloc model failed:", (U32)i, fsz, 0, 0);
            continue;
        }
        if (!ReadFile(f, mod, fsz, &rd, 0) || rd != fsz) {
            CloseHandle(f);
            VirtualFree(mod, 0, 0x8000u);
            wlog_hex("det: ReadFile failed (idx/fsz/rd):", (U32)i, fsz, rd, 0);
            continue;
        }
        CloseHandle(f);
        sc_sz = azera_det_scratch_bytes(mod, fsz, DET_IN_W, DET_IN_H);
        if (!sc_sz) {
            VirtualFree(mod, 0, 0x8000u);
            wlog_hex("det: model header invalid (idx/fsz):", (U32)i, fsz, 0, 0);
            continue;
        }
        sc = VirtualAlloc(0, sc_sz, 0x3000u, 0x04u);
        if (!sc || !azera_det_init(&g_det_ctx, mod, fsz, DET_IN_W, DET_IN_H, sc, sc_sz)) {
            if (sc) VirtualFree(sc, 0, 0x8000u);
            VirtualFree(mod, 0, 0x8000u);
            wlog_hex("det: scratch init failed (idx/sc_sz):", (U32)i, sc_sz, 0, 0);
            continue;
        }
        g_det_model = mod;
        g_det_scratch = sc;
        g_det_is_seg = (i <= 2) ? 1 : 0;
        g_det_worker_idle = 1;
        g_det_ready = 1;
        if (c) {
            c->det_is_seg = (U32)g_det_is_seg;
            c->det_loaded = 1u;
        }
        {
            char buf[160]; int k = 0;
            k += cam_fmt_str(buf + k, 48, labels[i]);
            k += cam_fmt_u32(buf + k, 12, fsz);
            k += cam_fmt_str(buf + k, 16, " scratch=");
            k += cam_fmt_u32(buf + k, 12, sc_sz);
            k += cam_fmt_str(buf + k, 8, " in=");
            k += cam_fmt_u32(buf + k, 6, (U32)azera_det_input_w(&g_det_ctx));
            buf[k++] = 'x';
            k += cam_fmt_u32(buf + k, 6, (U32)azera_det_input_h(&g_det_ctx));
            buf[k] = 0;
            wlog(buf);
        }
        return 1;
    }
    return 0;
}

static void det_worker_main(void *arg) __attribute__((noreturn, used));
__attribute__((naked)) static void det_worker_entry(void) {
    __asm__ volatile("bic sp, sp, #15\n\tb det_worker_main");
}

static void det_worker_main(void *arg) {
    GM_CAMERA *c = (GM_CAMERA *)arg;
    U32 last_seq = 0, last_log = 0, worker_gen = 0;
    U32 last_load_try = 0;
    int load_tries = 0, logged_missing = 0;
    AZERA_DET_BOX raw_boxes[AZERA_DET_MAX_BOXES], boxes[AZERA_DET_MAX_BOXES];

    for (;;) {
        U32 seq;
        if (g_det_stop) break;

        /* Asynchronous background model load so camera_main never blocks on boot or reverse entry */
        if (!g_det_ready) {
            U32 now = GetTickCount();
            U32 retry_gap = g_det_active ? 1500u : 2500u;
            if (load_tries < 12 && (!last_load_try || (now - last_load_try) >= retry_gap)) {
                last_load_try = now | 1u;
                load_tries++;
                if (!det_try_load_model(c) && !logged_missing) {
                    logged_missing = 1;
                    wlog("det: model azera-seg/det-int8.bin not yet found (will retry)");
                }
            }
            Sleep(80);
            continue;
        }

        seq = g_det_in_seq;
        if (!g_det_active) {
            if (!g_det_worker_idle) {
                last_seq = seq;
                g_det_worker_idle = 1;
            }
            Sleep(20);
            continue;
        }
        if (seq == last_seq) {
            Sleep(20);
            continue;
        }
        last_seq = seq;
        {
            U32 my_gen = g_det_in_gen;
            U32 my_yavg = g_det_in_yavg;
            U32 my_tick = g_det_in_tick;
            int pb = c ? c->pitch_bias_mrad : 0;
            U32 t0 = GetTickCount(), dt;
            int raw_n, n, i, hp = 0, hv = 0;

            if (pb < -55) pb = -55;
            if (pb >  55) pb =  55;
            if (my_gen != worker_gen) {
                g_prev_raw_n = 0;
                worker_gen = my_gen;
            }
            azera_det_set_pitch_bias(&g_det_ctx, pb);
            azera_det_set_input_bgr888_exact(&g_det_ctx, g_det_bgr);
            raw_n = azera_det_run(&g_det_ctx, raw_boxes, AZERA_DET_MAX_BOXES,
                                  g_det_is_seg ? DET_THRESH_PERSON_SEG : DET_THRESH_PERSON_BOX,
                                  g_det_is_seg ? DET_THRESH_VEHICLE_SEG : DET_THRESH_VEHICLE_BOX,
                                  1, &g_det_abort);
            dt = GetTickCount() - t0;

            /* Discard stale results if reverse exited or shifted to a new session mid-inference */
            if (raw_n >= 0 && g_det_active && !g_det_abort && my_gen == g_det_gen && c) {
                g_last_raw_cnt = (U32)raw_n;
                if (raw_n > 0) {
                    /* Run full-width RGB565 contact-shadow refinement on ALL unclipped vehicles (seg + box) */
                    azera_det_refine_contact_y1_bias(raw_boxes, raw_n, g_det_frame, GM_CAM_CAP_W, GM_CAM_CAP_H, pb);
                    if (raw_n > 1) det_sort_closest(raw_boxes, raw_n);
                }
                n = det_filter_temporal(raw_boxes, raw_n, boxes, my_yavg);
                if (n > 1) det_sort_closest(boxes, n);
                c->det_seq = (c->det_seq + 1u) | 1u;
                c->det_ms = dt;
                c->det_cap_tick = my_tick;
                c->det_is_seg = (U32)g_det_is_seg;
                c->det_count = (U32)(n > GM_DET_MAX ? GM_DET_MAX : n);
                for (i = 0; i < (int)c->det_count; i++) {
                    det_publish_box(&c->dets[i], &boxes[i]);
                    if (boxes[i].cls == GM_DET_PERSON) hp++;
                    else if (boxes[i].cls == GM_DET_VEHICLE) hv++;
                }
                c->det_seq = (c->det_seq + 1u) & ~1u;
                g_det_runs++;
                g_det_ms_sum += dt;
                g_det_last_ms = dt;
                if (hp) g_det_people_hits++;
                if (hv) g_det_veh_hits++;
                if (!last_log || (GetTickCount() - last_log) >= 2000u) {
                    last_log = GetTickCount();
                    det_log_summary(1, "det:", c);
                }
            }
        }
        g_det_worker_idle = 1;
        Sleep(15); /* brief yield so LibVideo.dll & GMarket UI stay silky smooth */
    }
    ExitThread(0);
    for (;;) {}
}

static int cam_clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* Ultra-fast stage copy: runs INSIDE IDirectDrawSurface::Lock (~1 ms) and copies ONLY
 * the 2x2 UYVY macropixel pairs needed for box-filtered 192x192 decoding. */
static void cam_stage_uyvy_2x2(const unsigned char *src, U32 pitch) {
    int y, x;
    U32 *dst = g_uyvy_stage;
    for (y = 0; y < DET_IN_H; y++) {
        const unsigned char *r0 = src + g_uyvy_sy0[y] * pitch;
        const unsigned char *r1 = src + g_uyvy_sy1[y] * pitch;
        for (x = 0; x < DET_IN_W; x++) {
            U32 xoff = g_uyvy_xoff[x];
            dst[0] = *(const U32 *)(r0 + xoff);
            dst[1] = *(const U32 *)(r1 + xoff);
            dst += 2;
        }
    }
}

static int cam_uyvy_word_is_tear(U32 w) {
    return w == 0u || ((w & 0xffu) < 4u && ((w >> 8) & 0xffu) < 4u && ((w >> 16) & 0xffu) < 4u);
}

/* Runs OUTSIDE IDirectDrawSurface::Lock:
 *  - 2x2 area-averaged box filter + BT.601 DMA tear rejection -> g_clean_bgr (192x192)
 *  - Derives 175x119 RGB565 g_clean_frame & publishes c->frame
 *  - Dispatches non-black, low-tear frames with synchronized g_det_frame snapshot to CNN */
static void cam_process_staged_uyvy(GM_CAMERA *c, int publish_rgb565,
                                    U32 *ymin_out, U32 *ymax_out, U32 *yavg_out, U32 *tear_pct_out) {
    int y, x;
    const U32 *st = g_uyvy_stage;
    unsigned char *bdst = g_clean_bgr;
    U32 ymin = 255u, ymax = 0u, ysum = 0u, valid_cnt = 0u, tear_cnt = 0u;
    U32 tot = (U32)(DET_IN_W * DET_IN_H);
    U32 tpct, ya;

    for (y = 0; y < DET_IN_H; y++) {
        for (x = 0; x < DET_IN_W; x++) {
            U32 w0 = st[0], w1 = st[1];
            int t0 = cam_uyvy_word_is_tear(w0);
            int t1 = cam_uyvy_word_is_tear(w1);
            st += 2;
            if (t0 && t1) {
                tear_cnt++;
                bdst += 3;
                continue;
            }
            {
                int u, v, yraw, yv, d, e, c298;
                if (!t0 && !t1) {
                    u = (int)(((w0 & 0xffu) + (w1 & 0xffu) + 1u) >> 1);
                    v = (int)((((w0 >> 16) & 0xffu) + ((w1 >> 16) & 0xffu) + 1u) >> 1);
                    yraw = (int)((((w0 >> 8) & 0xffu) + ((w0 >> 24) & 0xffu) +
                                  ((w1 >> 8) & 0xffu) + ((w1 >> 24) & 0xffu) + 2u) >> 2);
                } else {
                    U32 w = t0 ? w1 : w0;
                    u = (int)(w & 0xffu);
                    v = (int)((w >> 16) & 0xffu);
                    yraw = (int)((((w >> 8) & 0xffu) + ((w >> 24) & 0xffu) + 1u) >> 1);
                }
                d = u - 128;
                yv = yraw - 16;
                e = v - 128;
                c298 = 298 * yv + 128;
                bdst[0] = (unsigned char)cam_clamp8((c298 + 516 * d) >> 8);
                bdst[1] = (unsigned char)cam_clamp8((c298 - 100 * d - 208 * e) >> 8);
                bdst[2] = (unsigned char)cam_clamp8((c298 + 409 * e) >> 8);
                bdst += 3;
                if ((U32)yraw < ymin) ymin = (U32)yraw;
                if ((U32)yraw > ymax) ymax = (U32)yraw;
                ysum += (U32)yraw;
                valid_cnt++;
            }
        }
    }

    tpct = (tear_cnt * 100u) / tot;
    ya = valid_cnt ? (ysum / valid_cnt) : 0u;
    g_last_tear_pct = tpct;
    g_last_yavg = ya;
    if (ymin_out) *ymin_out = valid_cnt ? ymin : 0u;
    if (ymax_out) *ymax_out = valid_cnt ? ymax : 0u;
    if (yavg_out) *yavg_out = ya;
    if (tear_pct_out) *tear_pct_out = tpct;
    if (valid_cnt > tot / 2u) {
        g_clean_has_valid = 1;
        c->frame_ok = 1u;
    }

    if (g_clean_has_valid && (publish_rgb565 || (g_det_ready && g_det_active && g_det_worker_idle))) {
        /* Downsample 192x192 BGR888 -> 175x119 RGB565 (zero extra DirectDraw reads!) */
        for (y = 0; y < GM_CAM_CAP_H; y++) {
            int sy = (y * DET_IN_H + GM_CAM_CAP_H / 2) / GM_CAM_CAP_H;
            const unsigned char *srow;
            unsigned short *drow = g_clean_frame + y * GM_CAM_CAP_W;
            if (sy >= DET_IN_H) sy = DET_IN_H - 1;
            srow = g_clean_bgr + (U32)(sy * DET_IN_W * 3);
            for (x = 0; x < GM_CAM_CAP_W; x++) {
                int sx = (x * DET_IN_W + GM_CAM_CAP_W / 2) / GM_CAM_CAP_W;
                const unsigned char *p;
                unsigned short rgb565;
                if (sx >= DET_IN_W) sx = DET_IN_W - 1;
                p = srow + (U32)(sx * 3);
                rgb565 = (unsigned short)((((U32)p[2] & 0xf8u) << 8) | (((U32)p[1] & 0xfcu) << 3) | ((U32)p[0] >> 3));
                if (rgb565 == 0u) rgb565 = 0x0821u;
                drow[x] = rgb565;
            }
        }
        if (publish_rgb565) {
            U32 i, n565 = (U32)(GM_CAM_CAP_W * GM_CAM_CAP_H);
            unsigned short *dst = c->frame;
            c->frame_seq = (c->frame_seq + 1u) | 1u;
            for (i = 0; i < n565; i++) dst[i] = g_clean_frame[i];
            c->frame_seq = (c->frame_seq + 1u) & ~1u;
            c->frame_ok = 1u;
        }
    }

    /* Dispatch to CNN worker ONLY for non-black, clean frames */
    if (g_det_ready && g_det_active && g_det_worker_idle && g_clean_has_valid &&
        tpct < 33u && (ya >= 6u || ymax >= 20u)) {
        U32 i, nbytes = tot * 3u, n565 = (U32)(GM_CAM_CAP_W * GM_CAM_CAP_H);
        for (i = 0; i < nbytes; i++) g_det_bgr[i] = g_clean_bgr[i];
        for (i = 0; i < n565; i++) g_det_frame[i] = g_clean_frame[i];
        g_det_in_gen = g_det_gen;
        g_det_in_yavg = ya;
        g_det_in_tick = g_clean_tick;
        g_det_worker_idle = 0;
        g_det_in_seq++;
    }
}

static int cam_sample_uyvy(const unsigned char *vbase, GM_CAMERA *c, int publish_rgb565, int *diag_logged,
                           U32 *yavg_out, U32 *ymax_out, U32 *tear_pct_out) {
    U32 enum_surf = *(volatile U32 *)(vbase + 0xa31cu);
    U32 pitch = *(volatile U32 *)(vbase + 0xa2e8u);
    U32 ymin = 0, ymax = 0, yavg = 0, tpct = 100;
    if (pitch < 1400u || pitch > 8192u) pitch = *(volatile U32 *)(vbase + 0xa328u);
    if (enum_surf >= 0x00010000u && (enum_surf & 3u) == 0 && pitch >= 1400u && pitch <= 8192u) {
        g_clean_tick = GetTickCount();
        cam_stage_uyvy_2x2((const unsigned char *)enum_surf, pitch);
        cam_process_staged_uyvy(c, publish_rgb565, &ymin, &ymax, &yavg, &tpct);
        if (!*diag_logged && ymax > 0u) {
            *diag_logged = 1;
            clog_hex("uyvy enum ok (surf/pitch/yavg/tpct):", enum_surf, pitch, yavg, tpct);
        }
        if (yavg_out) *yavg_out = yavg;
        if (ymax_out) *ymax_out = ymax;
        if (tear_pct_out) *tear_pct_out = tpct;
        return g_clean_has_valid;
    }
    {
        void *ovl = *(void *volatile *)(vbase + 0xa3f8u);
        U32 ddsd[27];
        U32 i, hr = 0xffffffffu, lsurf = 0, lpitch = 0;
        if (ovl) {
            void **vt = *(void ***)ovl;
            DD_LOCK lock_fn = (DD_LOCK)vt[0x4cu / 4u];
            DD_UNLOCK unlock_fn = (DD_UNLOCK)vt[0x68u / 4u];
            for (i = 0; i < 27; i++) ddsd[i] = 0;
            ddsd[0] = 0x6cu;
            hr = (U32)lock_fn(ovl, 0, ddsd, 0x08u, 0);
            if (hr == 0) {
                int staged = 0;
                lpitch = ddsd[4];
                lsurf = ddsd[8];
                if (lsurf >= 0x00010000u && (lsurf & 3u) == 0 && lpitch >= 1400u && lpitch <= 8192u) {
                    cam_stage_uyvy_2x2((const unsigned char *)lsurf, lpitch);
                    staged = 1;
                }
                /* Unlock IMMEDIATELY before any YUV->RGB or CNN dispatch! */
                unlock_fn(ovl, 0);
                if (staged) {
                    g_clean_tick = GetTickCount();
                    cam_process_staged_uyvy(c, publish_rgb565, &ymin, &ymax, &yavg, &tpct);
                }
                if (!*diag_logged && ymax > 0u) {
                    *diag_logged = 1;
                    clog_hex("uyvy lock ok (lsurf/lpitch/yavg/tpct):", lsurf, lpitch, yavg, tpct);
                }
                if (yavg_out) *yavg_out = yavg;
                if (ymax_out) *ymax_out = ymax;
                if (tear_pct_out) *tear_pct_out = tpct;
                return g_clean_has_valid;
            }
        }
        if (!*diag_logged) { *diag_logged = 1; clog_hex("uyvy fail (enum/pitch/hr/ovl):", enum_surf, pitch, hr, (U32)ovl); }
    }
    return 0;
}

static void camera_main(void) __attribute__((noreturn, used));
__attribute__((naked)) void CollectorEntry(void) { __asm__ volatile("bic sp, sp, #15\n\tb camera_main"); }
static void camera_main(void) {
    H single = CreateMutexW(0, 0, L("AzeraCamera.Process.v1")), m, lib; GM_CAMERA *c; FN1 init, status, show;
    const unsigned char *vbase = 0;
    int shown = 0, published = 0, anchors_ok = 0, ovl_gen = 0, applied_split = -1, diag_logged = 0;
    U32 i, last_cap = 0, show_start_tick = 0;
    static const W *deps[] = { L("\\DiskA\\Application\\AV\\LibComm.dll"), L("\\DiskA\\Application\\AV\\LibBackup.dll"), L("\\DiskA\\Application\\AV\\LibMMCodec.dll"), 0 };

    camera_build_tag++;
    if (!single || GetLastError() == 183) ExitThread(0);
    m = CreateFileMappingW((H)0xffffffffu, 0, 4, 0, sizeof(GM_CAMERA), GM_CAMERA_NAME);
    c = m ? (GM_CAMERA *)MapViewOfFile(m, 2, 0, 0, sizeof(GM_CAMERA)) : 0;
    if (!c) ExitThread(2);

    c->state = GM_CAM_LOADING; c->error = 0; c->actual_split = 0; c->frame_ok = 0; c->frame_seq = 0;
    c->det_loaded = 0; c->det_is_seg = 0; c->det_seq = 0; c->det_count = 0; c->det_ms = 0; c->det_cap_tick = 0;
    c->alive = GetTickCount() | 1u;
    cam_init_uyvy_lut();

    clog("camera process start (v2.0.45 fast-start + async seg + unlocked 2x2 UYVY); loading LibVideo.dll");
    for (i = 0; deps[i]; i++) LoadLibraryW(deps[i]);
    lib = LoadLibraryW(L("\\DiskA\\Application\\AV\\LibVideo.dll"));
    init = lib ? (FN1)GetProcAddressW(lib, L("lVideoInit")) : 0;
    status = lib ? (FN1)GetProcAddressW(lib, L("lVideoSetRearviewStatus")) : 0;
    show = lib ? (FN1)GetProcAddressW(lib, L("lVideoShowRearView")) : 0;
    if (!init || !status || !show) {
        c->state = GM_CAM_FAILED; c->error = lib ? 2 : 1;
        clog(lib ? "LibVideo.dll exports missing" : "LibVideo.dll did not load");
        clog_flush();
        ExitThread(3);
    }
    vbase = (const unsigned char *)init - 0x1000u;
    anchors_ok = cam_libvideo_anchors(vbase);
    init((int)c->owner);
    c->state = GM_CAM_READY;
    clog(anchors_ok ? "LibVideo.dll ready (anchors matched)" : "LibVideo.dll ready (anchors mismatch)");

    /* Spawn background model-loader + inference worker at BELOW_NORMAL (4) immediately.
     * NEVER block camera_main on USB/DiskA3 model I/O! */
    {
        H th = CreateThread(0, 0, (void *)det_worker_entry, c, 0, 0);
        if (th) {
            SetThreadPriority(th, 4); /* WinCE THREAD_PRIORITY_BELOW_NORMAL */
            CloseHandle(th);
        } else {
            clog("det: CreateThread failed");
        }
    }
    if (!c->want) clog_flush();

    for (;;) {
        U32 now = GetTickCount();
        c->alive = now | 1u;
        if (c->quit || !c->viewer || (int)(now - c->viewer) > 10000) break;

        if (c->want && !shown) {
            int w;
            /* Cancel & drain any previous session's worker before starting a new generation */
            g_det_gen++;
            g_det_active = 0;
            g_det_abort = 1;
            status(2);
            show(1);
            shown = 1;
            published = 0;
            show_start_tick = now;
            ovl_gen = 0;
            applied_split = -1;
            c->actual_split = 0;
            c->frame_ok = 0;
            c->det_count = 0;
            c->det_seq = (c->det_seq + 2u) & ~1u;
            for (w = 0; w < 8 && !g_det_worker_idle; w++) Sleep(5);
            det_reset_clean_bufs();
            diag_logged = 0;
            g_det_runs = 0; g_det_ms_sum = 0; g_det_people_hits = 0; g_det_veh_hits = 0; g_det_last_ms = 0;
            g_det_abort = 0;
            g_det_active = 1;
            if (!anchors_ok) {
                published = 1;
                c->state = GM_CAM_SHOWING;
                c->shows++;
            }
            clog("reverse: show(1) issued");
        } else if (!c->want && shown) {
            g_det_active = 0;
            g_det_abort = 1;
            g_det_gen++;
            if (g_det_runs > 0) det_log_summary(0, "det-session:", c);
            show(0);
            shown = 0;
            published = 0;
            ovl_gen = 0;
            applied_split = -1;
            c->actual_split = 0;
            c->frame_ok = 0;
            c->det_count = 0;
            c->det_seq = (c->det_seq + 2u) & ~1u;
            c->state = GM_CAM_READY;
            clog("out of reverse: rear view hidden");
            clog_flush();
        }

        if (shown && anchors_ok) {
            int live = (*(volatile U32 *)(vbase + 0xa178u) != 0);
            int want_sp = c->want_split != 0;
            U32 elapsed = now - show_start_tick;

            if (!live) {
                ovl_gen = 0; applied_split = -1; c->actual_split = 0;
                if (!published && elapsed >= 950u) {
                    published = 1;
                    c->state = GM_CAM_SHOWING;
                    c->shows++;
                    clog_hex("reverse: showing (timeout before live flag, ms):", elapsed, 0, 0, 0);
                }
            } else {
                /* LibVideo.dll defaults to native fullscreen 800x480; only call UpdateOverlay if split requested/restored */
                if ((want_sp && (!ovl_gen || applied_split != 1)) || (!want_sp && applied_split == 1)) {
                    int r = cam_apply_overlay_rect(vbase, want_sp, c->split_x, c->split_y, c->split_w, c->split_h);
                    if (r > 0) {
                        ovl_gen = 1; applied_split = want_sp; c->actual_split = (U32)want_sp;
                    } else if (r == 0) {
                        ovl_gen = 1; applied_split = 0; c->actual_split = want_sp ? 2u : 0u;
                    }
                } else if (!want_sp && applied_split < 0) {
                    ovl_gen = 1; applied_split = 0; c->actual_split = 0;
                }

                if (!published) {
                    /* Fast transition probe: sample UYVY immediately until first non-black frame arrives */
                    U32 yavg = 0, ymax = 0, tpct = 100;
                    cam_sample_uyvy(vbase, c, 0, &diag_logged, &yavg, &ymax, &tpct);
                    if (yavg >= 8u || ymax >= 24u || elapsed >= 950u) {
                        published = 1;
                        c->state = GM_CAM_SHOWING;
                        c->shows++;
                        last_cap = now;
                        clog_hex("reverse: live frame ready (ms/yavg/ymax/tpct):", elapsed, yavg, ymax, tpct);
                    }
                } else if (now - last_cap >= 85u) {
                    U32 yavg = 0, ymax = 0, tpct = 100;
                    last_cap = now;
                    cam_sample_uyvy(vbase, c, 0, &diag_logged, &yavg, &ymax, &tpct);
                }
            }
        } else if (shown && !anchors_ok) {
            c->actual_split = c->want_split ? 2u : 0u;
        }

        /* Lazy log flush ONLY when not in the reverse-entry startup hot path */
        if (!(shown && !published)) {
            clog_drain_worker();
            if (g_log_len >= 6000u || (g_log_len > 0u && (now - g_log_last_flush) >= 5000u)) {
                clog_flush();
            }
        }

        Sleep((shown && !published) ? 10u : 25u);
    }

    g_det_active = 0;
    g_det_abort = 1;
    g_det_stop = 1;
    if (shown) show(0);
    c->actual_split = 0; c->det_count = 0;
    c->state = GM_CAM_IDLE;
    clog("camera process exit");
    clog_flush();
    Sleep(60);
    ExitThread(0);
    for (;;) {}
}
