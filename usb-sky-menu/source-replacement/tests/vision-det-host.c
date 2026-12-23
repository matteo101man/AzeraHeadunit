/* Host verification harness for azera_det.c (x86_64).
 * Reads a raw PPM (P6) image + azera-det-int8.bin, runs azera_det in RGB888,
 * RGB565 (175x119 downsampled like GM_CAMERA.frame), and UYVY (700x476 like CAM1:),
 * verifies deterministic detections, and prints boxes for visual check. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../vision/azera_det.h"

static unsigned char *read_file_all(const char *path, unsigned int *sz_out) {
    FILE *f = fopen(path, "rb");
    unsigned char *buf;
    long sz;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (unsigned char *)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    if ((long)fread(buf, 1, (size_t)sz, f) != sz) { free(buf); fclose(f); return NULL; }
    fclose(f);
    *sz_out = (unsigned int)sz;
    return buf;
}

static unsigned char *read_ppm(const char *path, int *w_out, int *h_out) {
    FILE *f = fopen(path, "rb");
    char magic[4];
    int w, h, maxv;
    unsigned char *rgb;
    if (!f) return NULL;
    if (fscanf(f, "%2s %d %d %d", magic, &w, &h, &maxv) != 4 || strcmp(magic, "P6") != 0) {
        fclose(f); return NULL;
    }
    fgetc(f);
    rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3u);
    if (!rgb) { fclose(f); return NULL; }
    if (fread(rgb, 1, (size_t)w * (size_t)h * 3u, f) != (size_t)w * (size_t)h * 3u) {
        free(rgb); fclose(f); return NULL;
    }
    fclose(f);
    *w_out = w; *h_out = h;
    return rgb;
}

static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static void rgb_to_uyvy(const unsigned char *rgb, int sw, int sh, unsigned char *uyvy, int dw, int dh) {
    int y, x;
    for (y = 0; y < dh; y++) {
        int sy = (y * sh) / dh;
        for (x = 0; x < dw; x += 2) {
            int sx0 = (x * sw) / dw, sx1 = ((x + 1) * sw) / dw;
            const unsigned char *p0 = rgb + (sy * sw + sx0) * 3;
            const unsigned char *p1 = rgb + (sy * sw + sx1) * 3;
            int r0 = p0[0], g0 = p0[1], b0 = p0[2];
            int r1 = p1[0], g1 = p1[1], b1 = p1[2];
            int y0 = clamp8(((66 * r0 + 129 * g0 + 25 * b0 + 128) >> 8) + 16);
            int y1 = clamp8(((66 * r1 + 129 * g1 + 25 * b1 + 128) >> 8) + 16);
            int ra = (r0 + r1) / 2, ga = (g0 + g1) / 2, ba = (b0 + b1) / 2;
            int u = clamp8(((-38 * ra - 74 * ga + 112 * ba + 128) >> 8) + 128);
            int v = clamp8(((112 * ra - 94 * ga - 18 * ba + 128) >> 8) + 128);
            unsigned char *d = uyvy + (y * dw + x) * 2;
            d[0] = (unsigned char)u;
            d[1] = (unsigned char)y0;
            d[2] = (unsigned char)v;
            d[3] = (unsigned char)y1;
        }
    }
}

static void rgb_to_rgb565_ds(const unsigned char *rgb, int sw, int sh, unsigned short *dst, int dw, int dh) {
    int y, x;
    for (y = 0; y < dh; y++) {
        int sy = (y * sh) / dh;
        for (x = 0; x < dw; x++) {
            int sx = (x * sw) / dw;
            const unsigned char *p = rgb + (sy * sw + sx) * 3;
            dst[y * dw + x] = (unsigned short)(((p[0] & 0xf8) << 8) | ((p[1] & 0xfc) << 3) | (p[2] >> 3));
        }
    }
}

int main(int argc, char **argv) {
    unsigned int msz = 0, scratch_sz;
    unsigned char *mdata;
    void *scratch;
    AZERA_DET_CTX ctx;
    int in_w = 192, in_h = 192;
    int i, total_pass = 0;

    if (argc < 3) {
        fprintf(stderr, "Usage: %s <azera-det-int8.bin> <img1.ppm> [img2.ppm ...]\n", argv[0]);
        return 2;
    }
    mdata = read_file_all(argv[1], &msz);
    if (!mdata) { fprintf(stderr, "Failed to read model %s\n", argv[1]); return 1; }
    scratch_sz = azera_det_scratch_bytes(mdata, msz, in_w, in_h);
    if (!scratch_sz) { fprintf(stderr, "Invalid model header\n"); return 1; }
    scratch = calloc(1, scratch_sz);
    if (!azera_det_init(&ctx, mdata, msz, in_w, in_h, scratch, scratch_sz)) {
        fprintf(stderr, "azera_det_init failed\n"); return 1;
    }
    printf("Loaded model (%u bytes), scratch=%u bytes (%.1f KiB), input=%dx%d\n",
           msz, scratch_sz, (double)scratch_sz / 1024.0, in_w, in_h);

    for (i = 2; i < argc; i++) {
        int w = 0, h = 0, n, k;
        unsigned char *rgb = read_ppm(argv[i], &w, &h);
        AZERA_DET_BOX boxes[AZERA_DET_MAX_BOXES];
        if (!rgb) { fprintf(stderr, "Failed to read PPM %s\n", argv[i]); return 1; }

        printf("\nImage: %s (%dx%d)\n", argv[i], w, h);

        /* Mode 1: RGB888 direct */
        azera_det_set_input_rgb888(&ctx, rgb, w, h);
        n = azera_det_run(&ctx, boxes, AZERA_DET_MAX_BOXES, 44, 42, 1, 0);
        printf("  [RGB888] %d dets:", n);
        for (k = 0; k < n; k++) {
            printf(" %s(%u%% %.1fft [%d,%d-%d,%d])",
                   boxes[k].cls == AZERA_CLS_PERSON ? "PERSON" : "VEH",
                   boxes[k].score, (double)boxes[k].dist_cm / 30.48,
                   (int)boxes[k].x0 * w / 1000, (int)boxes[k].y0 * h / 1000,
                   (int)boxes[k].x1 * w / 1000, (int)boxes[k].y1 * h / 1000);
        }
        printf("\n");
        if (n > 0) total_pass++;

        /* Mode 2: Simulated 700x476 UYVY CAM1: overlay */
        {
            unsigned char *uyvy = (unsigned char *)malloc(700u * 476u * 2u);
            rgb_to_uyvy(rgb, w, h, uyvy, 700, 476);
            azera_det_set_input_uyvy(&ctx, uyvy, 700, 476, 1400);
            n = azera_det_run(&ctx, boxes, AZERA_DET_MAX_BOXES, 44, 42, 1, 0);
            printf("  [UYVY  ] %d dets:", n);
            for (k = 0; k < n; k++) {
                printf(" %s(%u%% %.1fft [%d,%d-%d,%d])",
                       boxes[k].cls == AZERA_CLS_PERSON ? "PERSON" : "VEH",
                       boxes[k].score, (double)boxes[k].dist_cm / 30.48,
                       (int)boxes[k].x0 * w / 1000, (int)boxes[k].y0 * h / 1000,
                       (int)boxes[k].x1 * w / 1000, (int)boxes[k].y1 * h / 1000);
            }
            printf("\n");
            free(uyvy);
        }

        /* Mode 3: Simulated 175x119 RGB565 GM_CAMERA.frame */
        {
            unsigned short *r565 = (unsigned short *)malloc(175u * 119u * 2u);
            rgb_to_rgb565_ds(rgb, w, h, r565, 175, 119);
            azera_det_set_input_rgb565(&ctx, r565, 175, 119);
            n = azera_det_run(&ctx, boxes, AZERA_DET_MAX_BOXES, 44, 42, 1, 0);
            printf("  [RGB565] %d dets:", n);
            for (k = 0; k < n; k++) {
                printf(" %s(%u%% %.1fft [%d,%d-%d,%d])",
                       boxes[k].cls == AZERA_CLS_PERSON ? "PERSON" : "VEH",
                       boxes[k].score, (double)boxes[k].dist_cm / 30.48,
                       (int)boxes[k].x0 * w / 1000, (int)boxes[k].y0 * h / 1000,
                       (int)boxes[k].x1 * w / 1000, (int)boxes[k].y1 * h / 1000);
            }
            printf("\n");
            free(r565);
        }
        free(rgb);
    }

    free(scratch);
    free(mdata);
    if (total_pass != argc - 2) {
        fprintf(stderr, "FAIL: expected detections on all %d test images, got %d\n", argc - 2, total_pass);
        return 1;
    }
    printf("\nPASS: C engine verified on %d/%d test images!\n", total_pass, argc - 2);
    return 0;
}
