/* Host verification harness for Azera Vision AZD2 (YOLOv8n-seg INT8) & AZD1 engine.
 * Compiles with: zig cc -O2 -Wall -Wextra test_seg_host.c azera_det.c -o test_seg_host.exe
 *
 * Modes:
 *   test_seg_host <model.bin> <in_w> <in_h> <img.bgr> <thresh_p> <thresh_v> [dump_slot_prefix]
 *   test_seg_host --rgb565 <model.bin> <in_w> <in_h> <cam.rgb565> <src_w> <src_h> <thresh_p> <thresh_v>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "azera_det.h"

static unsigned char *load_file(const char *path, unsigned int *out_sz) {
    FILE *f = fopen(path, "rb");
    long sz;
    unsigned char *buf;
    if (!f) { fprintf(stderr, "Cannot open %s\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (unsigned char *)malloc((size_t)sz + 16);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return NULL; }
    fclose(f);
    *out_sz = (unsigned int)sz;
    return buf;
}

static void print_boxes(const AZERA_DET_BOX *boxes, int n) {
    int i, k;
    printf("DET_COUNT %d\n", n);
    for (i = 0; i < n; i++) {
        const AZERA_DET_BOX *b = &boxes[i];
        printf("BOX %d cls=%d score=%d dist_cm=%u rect=(%d,%d,%d,%d) poly_n=%d",
               i, (int)b->cls, (int)b->score, (unsigned)b->dist_cm,
               (int)b->x0, (int)b->y0, (int)b->x1, (int)b->y1, (int)b->poly_n);
        if (b->poly_n > 0) {
            printf(" poly=");
            for (k = 0; k < (int)b->poly_n; k++) {
                printf("%s%d,%d", k ? ";" : "", (int)b->poly_x[k], (int)b->poly_y[k]);
            }
        }
        printf("\n");
    }
}

int main(int argc, char **argv) {
    int rgb565_mode = 0;
    const char *model_path, *img_path;
    int in_w, in_h, src_w = 0, src_h = 0, tp, tv;
    const char *dump_prefix = NULL;
    unsigned int msz = 0, isz = 0, sc_sz = 0;
    unsigned char *model, *img;
    void *scratch;
    static AZERA_DET_CTX ctx;
    AZERA_DET_BOX boxes[AZERA_DET_MAX];
    int n;

    if (argc >= 2 && strcmp(argv[1], "--rgb565") == 0) {
        if (argc < 10) {
            fprintf(stderr, "Usage: %s --rgb565 <model> <in_w> <in_h> <file.rgb565> <src_w> <src_h> <tp> <tv>\n", argv[0]);
            return 2;
        }
        rgb565_mode = 1;
        model_path = argv[2];
        in_w = atoi(argv[3]);
        in_h = atoi(argv[4]);
        img_path = argv[5];
        src_w = atoi(argv[6]);
        src_h = atoi(argv[7]);
        tp = atoi(argv[8]);
        tv = atoi(argv[9]);
    } else {
        if (argc < 7) {
            fprintf(stderr, "Usage: %s <model> <in_w> <in_h> <img.bgr> <tp> <tv> [dump_prefix]\n", argv[0]);
            return 2;
        }
        model_path = argv[1];
        in_w = atoi(argv[2]);
        in_h = atoi(argv[3]);
        img_path = argv[4];
        tp = atoi(argv[5]);
        tv = atoi(argv[6]);
        if (argc >= 8) dump_prefix = argv[7];
    }

    model = load_file(model_path, &msz);
    if (!model) return 1;
    img = load_file(img_path, &isz);
    if (!img) { free(model); return 1; }

    sc_sz = azera_det_scratch_bytes(model, msz, in_w, in_h);
    if (!sc_sz) {
        fprintf(stderr, "azera_det_scratch_bytes returned 0!\n");
        free(model); free(img);
        return 3;
    }
    scratch = malloc(sc_sz + 32);
    if (!azera_det_init(&ctx, model, msz, in_w, in_h, scratch, sc_sz)) {
        fprintf(stderr, "azera_det_init failed!\n");
        free(scratch); free(model); free(img);
        return 4;
    }
    printf("INIT_OK is_azd2=%d in=%dx%d scratch=%u\n",
           ctx.is_azd2, azera_det_input_w(&ctx), azera_det_input_h(&ctx), sc_sz);

    if (rgb565_mode) {
        if (isz < (unsigned int)(src_w * src_h * 2)) {
            fprintf(stderr, "RGB565 file too small: %u\n", isz);
            return 5;
        }
        azera_det_set_input_rgb565(&ctx, (const unsigned short *)img, src_w, src_h);
    } else {
        if (isz < (unsigned int)(in_w * in_h * 3)) {
            fprintf(stderr, "BGR file too small: %u\n", isz);
            return 5;
        }
        azera_det_set_input_bgr888_exact(&ctx, img);
    }

    n = azera_det_run(&ctx, boxes, AZERA_DET_MAX, tp, tv, 1, NULL);
    print_boxes(boxes, n);

    if (dump_prefix && ctx.is_azd2) {
        char pbuf[512];
        FILE *df;
        int s;
        for (s = 0; s < 3; s++) {
            int gh = in_h >> (3 + s), gw = in_w >> (3 + s);
            snprintf(pbuf, sizeof(pbuf), "%s_cls%d.bin", dump_prefix, s);
            df = fopen(pbuf, "wb");
            if (df) {
                fwrite(ctx.slots_i8[ctx.cls_slots[s]], 1, (size_t)(gh * gw * ctx.num_classes), df);
                fclose(df);
            }
            snprintf(pbuf, sizeof(pbuf), "%s_box%d.bin", dump_prefix, s);
            df = fopen(pbuf, "wb");
            if (df) {
                fwrite(ctx.slots_i8[ctx.box_slots[s]], 1, (size_t)(gh * gw * 64), df);
                fclose(df);
            }
        }
        if (n > 0) {
            int ph = in_h >> 2, pw = in_w >> 2;
            snprintf(pbuf, sizeof(pbuf), "%s_proto.bin", dump_prefix);
            df = fopen(pbuf, "wb");
            if (df) {
                fwrite(ctx.slots_i8[ctx.proto_slot], 1, (size_t)(ph * pw * 32), df);
                fclose(df);
            }
        }
    }

    free(scratch);
    free(model);
    free(img);
    return 0;
}
