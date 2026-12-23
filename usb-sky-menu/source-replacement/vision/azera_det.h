/* Azera Vision INT8 pure-C / ARMv7-SMLAD inference engine (AZD2 + AZD1).
 *
 * Supports:
 *   - 'AZD2': Pure static-INT8 YOLOv8n-seg instance segmentation (6 road classes,
 *             32-proto mask head, lazy mask execution, Moore-Neighbor + Douglas-Peucker
 *             silhouette contour tracing, and mask ground-contact distance estimation).
 *   - 'AZD1': Legacy FastestDet INT8 box-only fallback.
 *
 * Freestanding C99 (zero libc/NEON dependencies) for WinCE 6.0 OMAP3530 Cortex-A8
 * and x86_64 host verification. */
#ifndef AZERA_DET_H
#define AZERA_DET_H

#define AZERA_DET_MAX       8
#define AZERA_DET_MAX_BOXES 8
#define AZERA_DET_POLY_MAX  24

#define AZERA_CLS_NONE    0
#define AZERA_CLS_PERSON  1
#define AZERA_CLS_VEHICLE 2

#define AZERA_DET_FLAG_CLIP_BOT  1u
#define AZERA_DET_FLAG_CLIP_TOP  2u
#define AZERA_DET_FLAG_TIRE_LOCK 4u
#define AZERA_DET_FLAG_IS_SEG    8u

typedef struct {
    short x0, y0, x1, y1;              /* normalized 0..1000 */
    unsigned char cls;                 /* 1=person, 2=vehicle */
    unsigned char score;               /* 0..100 */
    unsigned short dist_cm;            /* bumper distance in cm (OCamCalib + MonoFlex fused) */
    short lat_cm;                      /* lateral X offset in cm (+right, -left) */
    unsigned short sigma_rho_q12;      /* inverse-depth std dev in Q12 (1/m * 4096) */
    unsigned short ang_size_q12;       /* fisheye angular span (radians * 4096) for optical expansion */
    short contact_u, contact_v;        /* sub-pixel ground-contact point in 0..1000 */
    unsigned char flags;               /* AZERA_DET_FLAG_* */
    unsigned char poly_n;              /* 0=no contour, 3..24=traced silhouette contour */
    short poly_x[AZERA_DET_POLY_MAX];  /* normalized 0..1000 contour polygon X */
    short poly_y[AZERA_DET_POLY_MAX];  /* normalized 0..1000 contour polygon Y */
} AZERA_DET_BOX;

typedef struct {
    const unsigned char *model_data;
    unsigned int model_size;
    int is_azd2;                       /* 1 = AZD2 pure static-INT8 seg; 0 = legacy AZD1 */
    int in_w;
    int in_h;
    int num_ops;
    int det_num_ops;                   /* AZD2: Phase 1 ops before lazy seg heads */
    int num_slots;

    /* Legacy AZD1 head slots */
    int obj_slot;
    int reg_slot;
    int cls_slot;

    /* AZD2 YOLOv8-seg head slots & quantization params (box[3], cls[3], mc[3], proto) */
    int num_classes;
    int num_protos;
    int reg_max;
    int box_slots[3];
    int cls_slots[3];
    int mc_slots[3];
    int proto_slot;
    unsigned int cls_map_bits;
    float head_scale[10];
    int   head_zp[10];

    unsigned int weight_bytes;
    const unsigned int *slot_units;
    const unsigned char *op_table;
    const unsigned char *weights;

    /* Working memory (single caller-allocated scratch buffer) */
    float *arena;                      /* AZD1 float32 activation arena */
    unsigned int arena_bytes;
    float *slots[16];                  /* AZD1 float32 slot pointers */
    unsigned int slot_elems[32];
    signed char *slots_i8[32];         /* AZD2 static-INT8 slot pointers */
    signed char *qa_buf;               /* AZD1 dynamic quant / AZD2 im2col + contour workspace */
    unsigned int qa_bytes;

    /* Legacy AZD1 scratch */
    float dw_wf[25 * 96];
    signed char stem_wq[24 * 28];
    int stem_prepped;

    /* Online pitch auto-calibration offset from EKF (mrad, clamped +/-55) */
    int pitch_bias_mrad;
} AZERA_DET_CTX;

/* Compute exact working memory bytes needed for model_data (AZD2 or AZD1) at in_w x in_h. */
unsigned int azera_det_scratch_bytes(const unsigned char *model_data, unsigned int model_size,
                                     int in_w, int in_h);

/* Initialize context using caller-provided scratch memory of >= scratch_bytes. */
int azera_det_init(AZERA_DET_CTX *ctx,
                   const unsigned char *model_data, unsigned int model_size,
                   int in_w, int in_h,
                   void *scratch_mem, unsigned int scratch_bytes);

/* Active input dimensions configured on ctx. */
int azera_det_input_w(const AZERA_DET_CTX *ctx);
int azera_det_input_h(const AZERA_DET_CTX *ctx);

/* Configure online pitch auto-calibration bias (mrad, clamped to [-55, +55]). */
void azera_det_set_pitch_bias(AZERA_DET_CTX *ctx, int pitch_bias_mrad);

/* Layer 1: Exact zero-sqrt Scaramuzza OCamCalib (r^2) fisheye ground-plane unprojection.
 * Maps normalized image point (u_1000, v_1000) in 0..1000 at object height h_obj_mm
 * to vehicle-frame ground coordinates (*x_mm lateral +right, *z_mm behind rear bumper). */
void azera_cam_unproject_ground(int u_1000, int v_1000, int h_obj_mm, int pitch_bias_mrad,
                                int *x_mm, int *z_mm);

/* Calibrated 2013 Hyundai Azera (HG) OCamCalib + MonoFlex bumper distance estimator (cm). */
unsigned short azera_det_estimate_dist_cm(int x0, int y0, int x1, int y1, unsigned char cls);

/* Layer 2: Pixel-level full-width tire/contact-shadow refinement on contact_v using live
 * de-torn 175x119 RGB565 frame. Refines all unclipped vehicles (including seg masks)
 * and recomputes Layer 3 MonoFlex fused depth, lateral offset, and inverse-depth variance. */
void azera_det_refine_contact_y1(AZERA_DET_BOX *boxes, int n,
                                 const unsigned short *rgb565, int w, int h);
void azera_det_refine_contact_y1_bias(AZERA_DET_BOX *boxes, int n,
                                      const unsigned short *rgb565, int w, int h,
                                      int pitch_bias_mrad);

/* Load & resize input image directly into slot 0 (AZD2: INT8 BGR zp=-128; AZD1: float32 BGR [0..1]). */
void azera_det_set_input_bgr888_exact(AZERA_DET_CTX *ctx, const unsigned char *bgr);
void azera_det_set_input_rgb565(AZERA_DET_CTX *ctx, const unsigned short *rgb565, int src_w, int src_h);
void azera_det_set_input_rgb888(AZERA_DET_CTX *ctx, const unsigned char *rgb, int src_w, int src_h);
void azera_det_set_input_uyvy(AZERA_DET_CTX *ctx, const unsigned char *uyvy, int src_w, int src_h, int pitch);

/* Run full forward pass and decode top person/vehicle detections (sorted CLOSEST FIRST).
 * For AZD2 models, populates poly_n/poly_x/poly_y silhouette contours and mask-contact dist_cm.
 * If abort_flag is non-NULL and becomes non-zero mid-pass, aborts immediately and returns -1.
 * Returns number of detections written to out_boxes (0..max_boxes), or -1 if aborted. */
int azera_det_run(AZERA_DET_CTX *ctx,
                  AZERA_DET_BOX *out_boxes, int max_boxes,
                  int thresh_person, int thresh_vehicle,
                  int filter_road_classes,
                  const volatile int *abort_flag);

#endif /* AZERA_DET_H */
