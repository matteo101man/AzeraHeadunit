/* AzeraCamera.Control.v1: G Market <-> AzeraCamera.exe (camera/camera_main.c).
 * G Market writes owner/viewer/want/quit and overlay rect; the camera process
 * writes state/alive/error/shows/actual_split, de-torn 175x119 RGB565 live
 * CAM1: frames, and INT8 person/vehicle detections with traced silhouette
 * contours sorted closest-first with calibrated 2013 Azera bumper distances. */
#ifndef GM_CAMERA_SHARED_H
#define GM_CAMERA_SHARED_H
#define GM_CAMERA_NAME ((const W *)u"AzeraCamera.Control.v1")
#define GM_CAM_CAP_W    175
#define GM_CAM_CAP_H    119
#define GM_DET_MAX      8
#define GM_DET_POLY_MAX 24
enum { GM_CAM_IDLE, GM_CAM_LOADING, GM_CAM_READY, GM_CAM_SHOWING, GM_CAM_FAILED };
enum { GM_DET_NONE = 0, GM_DET_PERSON = 1, GM_DET_VEHICLE = 2 };
#define GM_DET_FLAG_CLIP_BOT  1u
#define GM_DET_FLAG_CLIP_TOP  2u
#define GM_DET_FLAG_TIRE_LOCK 4u
#define GM_DET_FLAG_IS_SEG    8u
typedef struct {
    short x0, y0, x1, y1;              /* normalized 0..1000 */
    unsigned char cls;                 /* 1=person, 2=vehicle */
    unsigned char score;               /* 0..100 */
    unsigned short dist_cm;            /* bumper distance in cm (OCamCalib + MonoFlex fused) */
    short lat_cm;                      /* lateral X offset in cm (+right, -left) */
    unsigned short sigma_rho_q12;      /* inverse-depth std dev in Q12 (1/m * 4096) */
    unsigned short ang_size_q12;       /* fisheye angular span (radians * 4096) for optical expansion */
    short contact_u, contact_v;        /* sub-pixel ground-contact point in 0..1000 */
    unsigned char flags;               /* GM_DET_FLAG_* */
    unsigned char poly_n;              /* 0=no contour, 3..24=traced silhouette contour */
    short poly_x[GM_DET_POLY_MAX];     /* normalized 0..1000 contour polygon X */
    short poly_y[GM_DET_POLY_MAX];     /* normalized 0..1000 contour polygon Y */
} GM_DET_BOX;
typedef struct {
    volatile U32 owner;        /* G Market's window, for lVideoInit */
    volatile U32 viewer;       /* G Market's tick, refreshed every UI poll; stale 10 s = camera exits */
    volatile U32 want;         /* 1 = reverse: show the rear view */
    volatile U32 quit;
    volatile U32 state, alive, error, shows;
    volatile U32 want_split;   /* 1 = scale live CAM1 overlay into split_x/y/w/h; 0 = full 800x480 */
    volatile U32 actual_split; /* 0 = full/pending, 1 = split active, 2 = split unsupported/failed */
    volatile U32 split_x, split_y, split_w, split_h;
    /* Lock-free seqlock live camera frame (175x119 RGB565): odd seq = writer active, even = complete */
    volatile U32 frame_seq;
    volatile U32 frame_ok;     /* 1 once at least one valid UYVY frame was sampled */
    unsigned short frame[GM_CAM_CAP_W * GM_CAM_CAP_H];
    /* Lock-free seqlock INT8 detections + contours: odd det_seq = writer active, even = complete */
    volatile U32 det_loaded;   /* 1 once azera-seg-int8.bin or azera-det-int8.bin loaded & worker ready */
    volatile U32 det_is_seg;   /* 1 when AZD2 instance segmentation model is active (outline-only UI) */
    volatile U32 det_seq;
    volatile U32 det_count;    /* 0..GM_DET_MAX (sorted closest-first!) */
    volatile U32 det_ms;       /* last CNN forward pass latency (ms) */
    volatile U32 det_cap_tick; /* GetTickCount() when last inferred frame was captured */
    volatile int pitch_bias_mrad; /* online pitch auto-calibration offset from G Market EKF (mrad, +/-52) */
    GM_DET_BOX dets[GM_DET_MAX];
} GM_CAMERA;
#endif
