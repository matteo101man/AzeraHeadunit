/* Host verification harness & CLI parity runner for Azera STT ('AZS1').
 *
 * Build:
 *   zig cc -O2 -Wall -Wextra -fsanitize=undefined test_stt_host.c azera_stt.c -o test_stt_host.exe
 *
 * Modes:
 *   test_stt_host.exe
 *     Runs all built-in unit tests (Q15 FFT/Mel, causal streaming bit-exactness, CTC collapse).
 *   test_stt_host.exe <model.bin> <wav_or_pcm_file> [--dump-logits <out.bin>] [--dump-mel <mel.bin>]
 *     Runs streaming inference on a real AZS1 model + 16 kHz mono s16 WAV/PCM file.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "azera_stt.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void wr16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
}

static void wr32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
    p[2] = (unsigned char)((v >> 16) & 0xFFu);
    p[3] = (unsigned char)((v >> 24) & 0xFFu);
}

static uint32_t rd32_le(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd16_le(const unsigned char *p) {
    return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
}

/* -------------------------------------------------------------------------
 * Test 1: Q15 FFT + Mel Filterbank + log2_q8 Accuracy & Overflow Safety
 * ------------------------------------------------------------------------- */
static int test_dsp_frontend(void) {
    const double freqs[3] = { 440.0, 1000.0, 3000.0 };
    const int exp_bins[3] = { 6, 12, 26 };
    short pcm[AZS_WIN_SAMPLES];
    signed char mel_i8[AZS_N_MELS];
    int log2_q8[AZS_N_MELS];
    int f, i, m;

    printf("[Test 1] Q15 FFT + Mel Filterbank + log2_q8...\n");
    for (f = 0; f < 3; f++) {
        int pk = 0, mn = 0x7FFFFFFF;
        for (i = 0; i < AZS_WIN_SAMPLES; i++) {
            double s = 20000.0 * sin(2.0 * M_PI * freqs[f] * (double)i / 16000.0);
            pcm[i] = (short)llround(s);
        }
        azera_stt_pcm_to_mel_i8(NULL, pcm, mel_i8, log2_q8);
        for (m = 0; m < AZS_N_MELS; m++) {
            if (log2_q8[m] > log2_q8[pk]) pk = m;
            if (log2_q8[m] < mn) mn = log2_q8[m];
        }
        printf("  %.0f Hz -> peak mel bin %d (expected %d), log2_q8=%d, floor=%d\n",
               freqs[f], pk, exp_bins[f], log2_q8[pk], mn);
        if (pk != exp_bins[f]) {
            fprintf(stderr, "FAIL: %.0f Hz peak bin %d != %d\n", freqs[f], pk, exp_bins[f]);
            return 0;
        }
        if (log2_q8[pk] < 5400 || log2_q8[pk] - mn < 4000) {
            fprintf(stderr, "FAIL: %.0f Hz weak peak %d (floor %d)\n", freqs[f], log2_q8[pk], mn);
            return 0;
        }
    }

    /* Extreme adversarial PCM inputs (UBSan overflow check) */
    for (i = 0; i < AZS_WIN_SAMPLES; i++) pcm[i] = -32768;
    azera_stt_pcm_to_mel_i8(NULL, pcm, mel_i8, log2_q8);
    for (i = 0; i < AZS_WIN_SAMPLES; i++) pcm[i] = (i & 1) ? -32768 : 32767;
    azera_stt_pcm_to_mel_i8(NULL, pcm, mel_i8, log2_q8);
    for (i = 0; i < AZS_WIN_SAMPLES; i++) pcm[i] = 0;
    azera_stt_pcm_to_mel_i8(NULL, pcm, mel_i8, log2_q8);
    for (m = 0; m < AZS_N_MELS; m++) {
        if (log2_q8[m] != 0) {
            fprintf(stderr, "FAIL: silence bin %d log2_q8=%d != 0\n", m, log2_q8[m]);
            return 0;
        }
    }
    printf("  PASS (sine peaks exact, extreme PCM zero-UB, silence log2_q8==0)\n");
    return 1;
}

/* -------------------------------------------------------------------------
 * In-Memory AZS1 Model Builder Helper
 * ------------------------------------------------------------------------- */
typedef struct {
    unsigned char *buf;
    uint32_t len;
    uint32_t cap;
} ByteVec;

static void bv_init(ByteVec *v, uint32_t cap) {
    v->buf = (unsigned char *)calloc(1, cap);
    v->len = 0;
    v->cap = cap;
}

static uint32_t bv_align4(ByteVec *v) {
    while (v->len & 3u) v->buf[v->len++] = 0;
    return v->len;
}

static uint32_t bv_append(ByteVec *v, const void *src, uint32_t n) {
    uint32_t off = v->len;
    if (off + n > v->cap) {
        fprintf(stderr, "ByteVec overflow!\n");
        exit(99);
    }
    memcpy(v->buf + off, src, n);
    v->len += n;
    return off;
}

static uint32_t lcg_state = 0x12345678u;
static int lcg_range(int lo, int hi) {
    lcg_state = lcg_state * 1664525u + 1013904223u;
    return lo + (int)((lcg_state >> 16) % (uint32_t)(hi - lo + 1));
}

typedef struct {
    uint8_t op_type, in_slot, in2_slot, out_slot;
    uint16_t in_ch, out_ch;
    uint8_t kernel, stride, act_type, in_tdiv;
    int8_t in_zp, in2_zp, out_zp, act_max_q;
    uint32_t w_off, b_off, m_off, s_off;
    int32_t add_m1, add_m2;
} OpSpec;

static void write_op_rec(unsigned char *dst, const OpSpec *o) {
    memset(dst, 0, AZS1_OP_REC_BYTES);
    dst[0x00] = o->op_type;
    dst[0x01] = o->in_slot;
    dst[0x02] = o->in2_slot;
    dst[0x03] = o->out_slot;
    wr16(dst + 0x04, o->in_ch);
    wr16(dst + 0x06, o->out_ch);
    dst[0x08] = o->kernel;
    dst[0x09] = o->stride;
    dst[0x0A] = o->act_type;
    dst[0x0B] = o->in_tdiv;
    dst[0x0C] = (unsigned char)o->in_zp;
    dst[0x0D] = (unsigned char)o->in2_zp;
    dst[0x0E] = (unsigned char)o->out_zp;
    dst[0x0F] = (unsigned char)o->act_max_q;
    wr32(dst + 0x10, o->w_off);
    wr32(dst + 0x14, o->b_off);
    wr32(dst + 0x18, o->m_off);
    wr32(dst + 0x1C, o->s_off);
    wr32(dst + 0x20, (uint32_t)o->add_m1);
    wr32(dst + 0x24, (uint32_t)o->add_m2);
}

static void add_rand_conv_weights(ByteVec *wb, OpSpec *o, int is_dw) {
    uint32_t w_count = is_dw ? (uint32_t)o->out_ch * o->kernel
                             : (uint32_t)o->out_ch * o->kernel * o->in_ch;
    signed char *w = (signed char *)malloc(w_count);
    int32_t *b = (int32_t *)malloc((size_t)o->out_ch * 4u);
    int32_t *m = (int32_t *)malloc((size_t)o->out_ch * 4u);
    signed char *s = (signed char *)malloc(o->out_ch);
    uint32_t i, oc;

    for (i = 0; i < w_count; i++) w[i] = (signed char)lcg_range(-40, 40);
    for (oc = 0; oc < o->out_ch; oc++) {
        b[oc] = lcg_range(-2000, 2000);
        m[oc] = lcg_range(0x40000000, 0x7F000000);
        s[oc] = (signed char)lcg_range(6, 10);
    }
    o->w_off = bv_align4(wb); bv_append(wb, w, w_count);
    o->b_off = bv_align4(wb); bv_append(wb, b, (uint32_t)o->out_ch * 4u);
    o->m_off = bv_align4(wb); bv_append(wb, m, (uint32_t)o->out_ch * 4u);
    o->s_off = bv_align4(wb); bv_append(wb, s, (uint32_t)o->out_ch);
    free(w); free(b); free(m); free(s);
}

static unsigned char *build_synthetic_model(uint32_t *out_size) {
    const char *vocab[8] = { "", "a", "b", " ", "hi", "\xC3\xB1", "\xEC\x95\x88", "!" };
    const uint32_t slot_ch[6]   = { 40, 24, 24, 24, 24, 8 };
    const uint32_t slot_tdiv[6] = {  1,  2,  4,  4,  4, 4 };
    OpSpec ops[7];
    ByteVec wb, mv;
    uint32_t i, slot_off, op_off, vocab_off, vocab_bytes, weight_off;
    uint16_t voffs[9];
    uint16_t vpos = 0;

    bv_init(&wb, 1u << 18);
    bv_init(&mv, 1u << 19);

    memset(ops, 0, sizeof(ops));
    /* Op 0: CONV1D k=5 s=2 (40 -> 24, RELU6) */
    ops[0].op_type = AZS_OP_CONV1D; ops[0].in_slot = 0; ops[0].out_slot = 1;
    ops[0].in_ch = 40; ops[0].out_ch = 24; ops[0].kernel = 5; ops[0].stride = 2;
    ops[0].act_type = AZS_ACT_RELU6; ops[0].in_tdiv = 1;
    ops[0].in_zp = -12; ops[0].out_zp = -128; ops[0].act_max_q = 100;
    add_rand_conv_weights(&wb, &ops[0], 0);

    /* Op 1: DWCONV1D k=5 s=2 (24 -> 24, RELU6) */
    ops[1].op_type = AZS_OP_DWCONV1D; ops[1].in_slot = 1; ops[1].out_slot = 2;
    ops[1].in_ch = 24; ops[1].out_ch = 24; ops[1].kernel = 5; ops[1].stride = 2;
    ops[1].act_type = AZS_ACT_RELU6; ops[1].in_tdiv = 2;
    ops[1].in_zp = -128; ops[1].out_zp = -128; ops[1].act_max_q = 110;
    add_rand_conv_weights(&wb, &ops[1], 1);

    /* Op 2: CONV1D k=1 s=1 (24 -> 24, NONE) */
    ops[2].op_type = AZS_OP_CONV1D; ops[2].in_slot = 2; ops[2].out_slot = 3;
    ops[2].in_ch = 24; ops[2].out_ch = 24; ops[2].kernel = 1; ops[2].stride = 1;
    ops[2].act_type = AZS_ACT_NONE; ops[2].in_tdiv = 4;
    ops[2].in_zp = -128; ops[2].out_zp = 0;
    add_rand_conv_weights(&wb, &ops[2], 0);

    /* Op 3: DWCONV1D k=11 s=1 (24 -> 24, RELU6) -> tests ring cap 10 > chunk_t_div4! */
    ops[3].op_type = AZS_OP_DWCONV1D; ops[3].in_slot = 3; ops[3].out_slot = 4;
    ops[3].in_ch = 24; ops[3].out_ch = 24; ops[3].kernel = 11; ops[3].stride = 1;
    ops[3].act_type = AZS_ACT_RELU6; ops[3].in_tdiv = 4;
    ops[3].in_zp = 0; ops[3].out_zp = -128; ops[3].act_max_q = 96;
    add_rand_conv_weights(&wb, &ops[3], 1);

    /* Op 4: CONV1D k=1 s=1 (24 -> 24, NONE) */
    ops[4].op_type = AZS_OP_CONV1D; ops[4].in_slot = 4; ops[4].out_slot = 3;
    ops[4].in_ch = 24; ops[4].out_ch = 24; ops[4].kernel = 1; ops[4].stride = 1;
    ops[4].act_type = AZS_ACT_NONE; ops[4].in_tdiv = 4;
    ops[4].in_zp = -128; ops[4].out_zp = 5;
    add_rand_conv_weights(&wb, &ops[4], 0);

    /* Op 5: ADD residual (slot2 + slot3 -> slot2, Q14) */
    ops[5].op_type = AZS_OP_ADD; ops[5].in_slot = 2; ops[5].in2_slot = 3; ops[5].out_slot = 2;
    ops[5].in_ch = 24; ops[5].out_ch = 24; ops[5].kernel = 1; ops[5].stride = 1;
    ops[5].act_type = AZS_ACT_RELU6; ops[5].in_tdiv = 4;
    ops[5].in_zp = -128; ops[5].in2_zp = 5; ops[5].out_zp = -120; ops[5].act_max_q = 120;
    ops[5].add_m1 = 16384; ops[5].add_m2 = 12288;

    /* Op 6: LINEAR_CTC (24 -> 8, NONE) */
    ops[6].op_type = AZS_OP_LINEAR_CTC; ops[6].in_slot = 2; ops[6].out_slot = 5;
    ops[6].in_ch = 24; ops[6].out_ch = 8; ops[6].kernel = 1; ops[6].stride = 1;
    ops[6].act_type = AZS_ACT_NONE; ops[6].in_tdiv = 4;
    ops[6].in_zp = -120; ops[6].out_zp = 0;
    add_rand_conv_weights(&wb, &ops[6], 0);

    /* Reserve 0x180 header */
    mv.len = AZS1_HDR_BYTES;

    /* Slots */
    slot_off = bv_align4(&mv);
    for (i = 0; i < 6; i++) {
        unsigned char sd[8];
        wr32(sd + 0, slot_ch[i]);
        wr32(sd + 4, slot_tdiv[i]);
        bv_append(&mv, sd, 8);
    }

    /* Ops */
    op_off = bv_align4(&mv);
    for (i = 0; i < 7; i++) {
        unsigned char rec[AZS1_OP_REC_BYTES];
        write_op_rec(rec, &ops[i]);
        bv_append(&mv, rec, AZS1_OP_REC_BYTES);
    }

    /* Vocab */
    vocab_off = bv_align4(&mv);
    for (i = 0; i < 8; i++) {
        voffs[i] = vpos;
        vpos = (uint16_t)(vpos + (uint16_t)strlen(vocab[i]));
    }
    voffs[8] = vpos;
    for (i = 0; i <= 8; i++) {
        unsigned char b2[2];
        wr16(b2, voffs[i]);
        bv_append(&mv, b2, 2);
    }
    for (i = 0; i < 8; i++) {
        bv_append(&mv, vocab[i], (uint32_t)strlen(vocab[i]));
    }
    vocab_bytes = mv.len - vocab_off;

    /* Weights */
    weight_off = bv_align4(&mv);
    bv_append(&mv, wb.buf, wb.len);
    free(wb.buf);

    /* Fill header */
    mv.buf[0] = AZS1_MAGIC0; mv.buf[1] = AZS1_MAGIC1;
    mv.buf[2] = AZS1_MAGIC2; mv.buf[3] = AZS1_MAGIC3;
    wr32(mv.buf + 0x04, AZS1_VERSION);
    wr32(mv.buf + 0x08, AZS_N_MELS);
    wr32(mv.buf + 0x0C, 7u);
    wr32(mv.buf + 0x10, 6u);
    wr32(mv.buf + 0x14, 8u);
    wr32(mv.buf + 0x18, 4u);
    wr32(mv.buf + 0x1C, 32u);
    for (i = 0; i < AZS_N_MELS; i++) {
        wr32(mv.buf + 0x20 + i * 4u, (uint32_t)2048);       /* ~1/32 scale */
        wr32(mv.buf + 0xC0 + i * 4u, (uint32_t)(-64 * 65536));
    }
    wr32(mv.buf + 0x160, 5u);
    wr32(mv.buf + 0x164, slot_off);
    wr32(mv.buf + 0x168, op_off);
    wr32(mv.buf + 0x16C, vocab_off);
    wr32(mv.buf + 0x170, vocab_bytes);
    wr32(mv.buf + 0x174, weight_off);
    wr32(mv.buf + 0x178, wb.len);
    wr32(mv.buf + 0x17C, 0u);

    *out_size = mv.len;
    return mv.buf;
}

/* -------------------------------------------------------------------------
 * Test 2: Causal Streaming Bit-Exactness (32 vs 16+16 vs 4x8 + PCM framing)
 * ------------------------------------------------------------------------- */
static int test_causal_streaming_exact(void) {
    uint32_t msz = 0, sc_sz = 0;
    unsigned char *model = build_synthetic_model(&msz);
    void *scratch;
    static AZERA_STT_CTX ctx;
    signed char mel[32 * AZS_N_MELS];
    signed char log_32[8 * 8], log_16[8 * 8], log_4[8 * 8];
    char txt_32[256], txt_16[256], txt_4[256], tmp[128];
    int i, t, max_diff16 = 0, max_diff4 = 0;

    printf("[Test 2] Causal Streaming Bit-Exactness (CONV1D s=2, DWCONV1D k=5/11, ADD, LINEAR_CTC)...\n");
    sc_sz = azera_stt_scratch_bytes(model, msz);
    if (!sc_sz) { fprintf(stderr, "FAIL: scratch_bytes == 0\n"); return 0; }
    scratch = malloc(sc_sz);
    if (!azera_stt_init(&ctx, model, msz, scratch, sc_sz)) {
        fprintf(stderr, "FAIL: azera_stt_init failed\n");
        return 0;
    }

    for (i = 0; i < 32 * AZS_N_MELS; i++) mel[i] = (signed char)lcg_range(-128, 127);

    /* Pass A: single 32-frame chunk */
    azera_stt_reset(&ctx);
    t = azera_stt_run_mel_chunk(&ctx, mel, 32, log_32, txt_32, sizeof(txt_32));
    if (t != 8) { fprintf(stderr, "FAIL: pass A returned %d != 8\n", t); return 0; }

    /* Pass B: two 16-frame chunks */
    azera_stt_reset(&ctx);
    txt_16[0] = '\0';
    for (i = 0; i < 2; i++) {
        t = azera_stt_run_mel_chunk(&ctx, mel + i * 16 * AZS_N_MELS, 16,
                                    log_16 + i * 4 * 8, tmp, sizeof(tmp));
        if (t != 4) { fprintf(stderr, "FAIL: pass B chunk %d returned %d != 4\n", i, t); return 0; }
        strcat(txt_16, tmp);
    }

    /* Pass C: eight 4-frame chunks (forces ring wrap-around on k=11 DWCONV1D!) */
    azera_stt_reset(&ctx);
    txt_4[0] = '\0';
    for (i = 0; i < 8; i++) {
        t = azera_stt_run_mel_chunk(&ctx, mel + i * 4 * AZS_N_MELS, 4,
                                    log_4 + i * 1 * 8, tmp, sizeof(tmp));
        if (t != 1) { fprintf(stderr, "FAIL: pass C chunk %d returned %d != 1\n", i, t); return 0; }
        strcat(txt_4, tmp);
    }

    for (i = 0; i < 8 * 8; i++) {
        int d16 = abs((int)log_32[i] - (int)log_16[i]);
        int d4  = abs((int)log_32[i] - (int)log_4[i]);
        if (d16 > max_diff16) max_diff16 = d16;
        if (d4  > max_diff4)  max_diff4  = d4;
    }

    printf("  scratch=%u B | 32 vs 16+16 max_diff=%d | 32 vs 4x8 max_diff=%d\n",
           sc_sz, max_diff16, max_diff4);
    printf("  captions: 32=\"%s\" | 16+16=\"%s\" | 4x8=\"%s\"\n", txt_32, txt_16, txt_4);

    if (max_diff16 != 0 || max_diff4 != 0 ||
        strcmp(txt_32, txt_16) != 0 || strcmp(txt_32, txt_4) != 0) {
        fprintf(stderr, "FAIL: streaming mismatch!\n");
        return 0;
    }

    /* PCM streaming invariance: 1 big feed vs odd 137-sample chunks */
    {
        short pcm[5600];
        char pcm_a[256], pcm_b[256], piece[128];
        int pos = 0, w;
        for (i = 0; i < 5600; i++) {
            pcm[i] = (short)(12000.0 * sin(2.0 * M_PI * (300.0 + i * 0.2) * (double)i / 16000.0));
        }
        azera_stt_reset(&ctx);
        pcm_a[0] = '\0';
        w = azera_stt_feed_pcm(&ctx, pcm, 5600, piece, sizeof(piece));
        (void)w; strcat(pcm_a, piece);
        azera_stt_flush(&ctx, piece, sizeof(piece));
        strcat(pcm_a, piece);

        azera_stt_reset(&ctx);
        pcm_b[0] = '\0';
        while (pos < 5600) {
            int n = (5600 - pos < 137) ? (5600 - pos) : 137;
            azera_stt_feed_pcm(&ctx, pcm + pos, n, piece, sizeof(piece));
            strcat(pcm_b, piece);
            pos += n;
        }
        azera_stt_flush(&ctx, piece, sizeof(piece));
        strcat(pcm_b, piece);

        if (strcmp(pcm_a, pcm_b) != 0) {
            fprintf(stderr, "FAIL: PCM chunk invariance mismatch: \"%s\" vs \"%s\"\n", pcm_a, pcm_b);
            return 0;
        }
        printf("  PCM streaming invariance PASS (5600 vs 137-sample chunks: \"%s\")\n", pcm_a);
    }

    free(scratch);
    free(model);
    return 1;
}

/* -------------------------------------------------------------------------
 * Test 3: Streaming CTC Greedy Collapse Edge Cases
 * ------------------------------------------------------------------------- */
static unsigned char *build_ctc_identity_model(uint32_t *out_size) {
    /* Vocab: 0=<blank>, 1="a", 2="b", 3="한" (3-byte UTF-8: E1 95 9C? Actually ED 95 9C!) */
    const char *vocab[4] = { "", "a", "b", "\xED\x95\x9C" };
    ByteVec wb, mv;
    OpSpec op;
    signed char w[4 * AZS_N_MELS];
    int32_t b[4] = { 0, 0, 0, 0 };
    int32_t m[4] = { 0x40000000, 0x40000000, 0x40000000, 0x40000000 }; /* smmulr(x, 2^30) = x/4 */
    signed char s[4] = { -2, -2, -2, -2 }; /* x/4 * 4 = x (identity!) */
    uint32_t i, slot_off, op_off, vocab_off, vocab_bytes, weight_off;
    uint16_t voffs[5];
    uint16_t vpos = 0;

    memset(w, 0, sizeof(w));
    for (i = 0; i < 4; i++) w[i * AZS_N_MELS + i] = 1; /* logit[i] = mel[i] */

    bv_init(&wb, 4096);
    bv_init(&mv, 8192);
    memset(&op, 0, sizeof(op));
    op.op_type = AZS_OP_LINEAR_CTC;
    op.in_slot = 0; op.out_slot = 1;
    op.in_ch = AZS_N_MELS; op.out_ch = 4;
    op.kernel = 1; op.stride = 1; op.act_type = AZS_ACT_NONE; op.in_tdiv = 1;
    op.w_off = bv_align4(&wb); bv_append(&wb, w, sizeof(w));
    op.b_off = bv_align4(&wb); bv_append(&wb, b, sizeof(b));
    op.m_off = bv_align4(&wb); bv_append(&wb, m, sizeof(m));
    op.s_off = bv_align4(&wb); bv_append(&wb, s, sizeof(s));

    mv.len = AZS1_HDR_BYTES;
    slot_off = bv_align4(&mv);
    {
        unsigned char sd[16];
        wr32(sd + 0, AZS_N_MELS); wr32(sd + 4, 1);
        wr32(sd + 8, 4);          wr32(sd + 12, 1);
        bv_append(&mv, sd, 16);
    }
    op_off = bv_align4(&mv);
    {
        unsigned char rec[AZS1_OP_REC_BYTES];
        write_op_rec(rec, &op);
        bv_append(&mv, rec, AZS1_OP_REC_BYTES);
    }
    vocab_off = bv_align4(&mv);
    for (i = 0; i < 4; i++) {
        voffs[i] = vpos;
        vpos = (uint16_t)(vpos + (uint16_t)strlen(vocab[i]));
    }
    voffs[4] = vpos;
    for (i = 0; i <= 4; i++) {
        unsigned char b2[2]; wr16(b2, voffs[i]); bv_append(&mv, b2, 2);
    }
    for (i = 0; i < 4; i++) bv_append(&mv, vocab[i], (uint32_t)strlen(vocab[i]));
    vocab_bytes = mv.len - vocab_off;

    weight_off = bv_align4(&mv);
    bv_append(&mv, wb.buf, wb.len);
    free(wb.buf);

    mv.buf[0] = AZS1_MAGIC0; mv.buf[1] = AZS1_MAGIC1;
    mv.buf[2] = AZS1_MAGIC2; mv.buf[3] = AZS1_MAGIC3;
    wr32(mv.buf + 0x04, AZS1_VERSION);
    wr32(mv.buf + 0x08, AZS_N_MELS);
    wr32(mv.buf + 0x0C, 1u);
    wr32(mv.buf + 0x10, 2u);
    wr32(mv.buf + 0x14, 4u);
    wr32(mv.buf + 0x18, 1u);
    wr32(mv.buf + 0x1C, 16u);
    wr32(mv.buf + 0x160, 1u);
    wr32(mv.buf + 0x164, slot_off);
    wr32(mv.buf + 0x168, op_off);
    wr32(mv.buf + 0x16C, vocab_off);
    wr32(mv.buf + 0x170, vocab_bytes);
    wr32(mv.buf + 0x174, weight_off);
    wr32(mv.buf + 0x178, wb.len);

    *out_size = mv.len;
    return mv.buf;
}

static void encode_tok_seq(const int *toks, int n, signed char *mel_out) {
    int t, c;
    memset(mel_out, 0, (size_t)n * AZS_N_MELS);
    for (t = 0; t < n; t++) {
        for (c = 0; c < 4; c++) mel_out[t * AZS_N_MELS + c] = -20;
        mel_out[t * AZS_N_MELS + toks[t]] = 60;
    }
}

static int test_ctc_collapse(void) {
    uint32_t msz = 0, sc_sz = 0;
    unsigned char *model = build_ctc_identity_model(&msz);
    void *scratch;
    static AZERA_STT_CTX ctx;
    signed char mel[16 * AZS_N_MELS];
    char out1[64], out2[64], out_comb[64];

    printf("[Test 3] Streaming CTC Greedy Collapse Edge Cases...\n");
    sc_sz = azera_stt_scratch_bytes(model, msz);
    scratch = malloc(sc_sz);
    if (!azera_stt_init(&ctx, model, msz, scratch, sc_sz)) {
        fprintf(stderr, "FAIL: ctc model init failed\n");
        return 0;
    }

    /* Case 3a: [0, 1, 1, 0, 1, 2, 2, 0] -> "aab", and [0, 1, 1, 2, 2, 0, 1, 0] -> "aba" */
    {
        const int seq_aab[8] = { 0, 1, 1, 0, 1, 2, 2, 0 };
        const int seq_aba[8] = { 0, 1, 1, 2, 2, 0, 1, 0 };
        azera_stt_reset(&ctx);
        encode_tok_seq(seq_aab, 8, mel);
        azera_stt_run_mel_chunk(&ctx, mel, 8, NULL, out1, sizeof(out1));
        if (strcmp(out1, "aab") != 0) {
            fprintf(stderr, "FAIL 3a1: got \"%s\", expected \"aab\"\n", out1);
            return 0;
        }
        azera_stt_reset(&ctx);
        encode_tok_seq(seq_aba, 8, mel);
        azera_stt_run_mel_chunk(&ctx, mel, 8, NULL, out1, sizeof(out1));
        if (strcmp(out1, "aba") != 0) {
            fprintf(stderr, "FAIL 3a2: got \"%s\", expected \"aba\"\n", out1);
            return 0;
        }
    }

    /* Case 3b: Chunk boundary split mid-repeat [1] + [1, 2] -> "ab" */
    {
        const int s1[1] = { 1 };
        const int s2[2] = { 1, 2 };
        azera_stt_reset(&ctx);
        encode_tok_seq(s1, 1, mel);
        azera_stt_run_mel_chunk(&ctx, mel, 1, NULL, out1, sizeof(out1));
        encode_tok_seq(s2, 2, mel);
        azera_stt_run_mel_chunk(&ctx, mel, 2, NULL, out2, sizeof(out2));
        snprintf(out_comb, sizeof(out_comb), "%s%s", out1, out2);
        if (strcmp(out_comb, "ab") != 0) {
            fprintf(stderr, "FAIL 3b: got \"%s\" (\"%s\"+\"%s\"), expected \"ab\"\n",
                    out_comb, out1, out2);
            return 0;
        }
    }

    /* Case 3c: Chunk boundary across blank + UTF-8 [1, 0] + [1, 3, 3] -> "aa한" */
    {
        const int s1[2] = { 1, 0 };
        const int s2[3] = { 1, 3, 3 };
        azera_stt_reset(&ctx);
        encode_tok_seq(s1, 2, mel);
        azera_stt_run_mel_chunk(&ctx, mel, 2, NULL, out1, sizeof(out1));
        encode_tok_seq(s2, 3, mel);
        azera_stt_run_mel_chunk(&ctx, mel, 3, NULL, out2, sizeof(out2));
        snprintf(out_comb, sizeof(out_comb), "%s%s", out1, out2);
        if (strcmp(out_comb, "aa\xED\x95\x9C") != 0) {
            fprintf(stderr, "FAIL 3c: got \"%s\", expected \"aa한\"\n", out_comb);
            return 0;
        }
    }

    /* Case 3d: Strict '>' tie-break + out_cap multi-byte UTF-8 safety */
    {
        char tiny[3]; /* fits "a" + NUL, cannot split 3-byte "한" */
        azera_stt_reset(&ctx);
        memset(mel, 0, 2 * AZS_N_MELS);
        mel[0] = -20; mel[1] = 40; mel[2] = 40; mel[3] = -20; /* tie 1 vs 2 -> picks 1 ("a") */
        mel[AZS_N_MELS + 0] = -20; mel[AZS_N_MELS + 3] = 50;  /* token 3 ("한", 3 bytes) */
        azera_stt_run_mel_chunk(&ctx, mel, 2, NULL, tiny, sizeof(tiny));
        if (strcmp(tiny, "a") != 0) {
            fprintf(stderr, "FAIL 3d: tie/cap got \"%s\", expected \"a\"\n", tiny);
            return 0;
        }
    }

    printf("  PASS ([0,1,1,0,1,2,2,0]->\"aab\", [0,1,1,2,2,0,1,0]->\"aba\", [1]+[1,2]->\"ab\", [1,0]+[1,3,3]->\"aa한\", tie/cap ok)\n");
    free(scratch);
    free(model);
    return 1;
}

/* -------------------------------------------------------------------------
 * CLI Parity Mode: test_stt_host.exe <model.bin> <wav_or_pcm> [--dump-logits <f>]
 * ------------------------------------------------------------------------- */
static unsigned char *load_file_all(const char *path, uint32_t *out_sz) {
    FILE *f = fopen(path, "rb");
    long sz;
    unsigned char *buf;
    if (!f) { fprintf(stderr, "Cannot open %s\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return NULL; }
    buf = (unsigned char *)malloc((size_t)sz + 16u);
    if (!buf) { fclose(f); return NULL; }
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf); fclose(f); return NULL;
    }
    fclose(f);
    *out_sz = (uint32_t)sz;
    return buf;
}

static const short *extract_pcm16(const unsigned char *raw, uint32_t sz, int *out_samples) {
    if (sz >= 44 && memcmp(raw, "RIFF", 4) == 0 && memcmp(raw + 8, "WAVE", 4) == 0) {
        uint32_t pos = 12;
        while (pos + 8 <= sz) {
            uint32_t csz = rd32_le(raw + pos + 4);
            if (memcmp(raw + pos, "fmt ", 4) == 0 && pos + 8 + 16 <= sz) {
                uint16_t fmt = rd16_le(raw + pos + 8);
                uint16_t ch  = rd16_le(raw + pos + 10);
                uint32_t sr  = rd32_le(raw + pos + 12);
                uint16_t bps = rd16_le(raw + pos + 22);
                if (fmt != 1 || ch != 1 || sr != 16000 || bps != 16) {
                    fprintf(stderr, "WARN: WAV fmt=%u ch=%u sr=%u bps=%u (expected PCM16 mono 16kHz)\n",
                            fmt, ch, sr, bps);
                }
            } else if (memcmp(raw + pos, "data", 4) == 0) {
                uint32_t avail = sz - (pos + 8);
                if (csz > avail) csz = avail;
                *out_samples = (int)(csz / 2u);
                return (const short *)(raw + pos + 8);
            }
            pos += 8 + csz + (csz & 1u);
        }
    }
    *out_samples = (int)(sz / 2u);
    return (const short *)raw;
}

static int run_cli_mode(int argc, char **argv) {
    const char *model_path = argv[1];
    const char *audio_path = argv[2];
    const char *dump_logits_path = NULL;
    const char *dump_mel_path = NULL;
    uint32_t msz = 0, asz = 0, sc_sz = 0;
    unsigned char *model, *audio;
    const short *pcm;
    int n_samples = 0, i;
    void *scratch;
    static AZERA_STT_CTX ctx;
    FILE *f_logits = NULL, *f_mel = NULL;
    char *full_txt;
    size_t txt_len = 0, txt_cap = 65536;

    for (i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--dump-logits") == 0 && i + 1 < argc) {
            dump_logits_path = argv[++i];
        } else if (strcmp(argv[i], "--dump-mel") == 0 && i + 1 < argc) {
            dump_mel_path = argv[++i];
        }
    }

    model = load_file_all(model_path, &msz);
    if (!model) return 1;
    audio = load_file_all(audio_path, &asz);
    if (!audio) { free(model); return 1; }
    pcm = extract_pcm16(audio, asz, &n_samples);

    sc_sz = azera_stt_scratch_bytes(model, msz);
    if (!sc_sz) {
        fprintf(stderr, "Invalid AZS1 model %s\n", model_path);
        free(model); free(audio); return 2;
    }
    scratch = malloc(sc_sz);
    if (!azera_stt_init(&ctx, model, msz, scratch, sc_sz)) {
        fprintf(stderr, "azera_stt_init failed\n");
        free(scratch); free(model); free(audio); return 3;
    }

    if (dump_logits_path) f_logits = fopen(dump_logits_path, "wb");
    if (dump_mel_path) f_mel = fopen(dump_mel_path, "wb");
    full_txt = (char *)calloc(1, txt_cap);

    /* Frame PCM into Mel frames manually so we can optionally dump both Mel & logits */
    {
        signed char *mel_buf = (signed char *)malloc((size_t)ctx.max_chunk_t * AZS_N_MELS);
        signed char *log_buf = (signed char *)malloc((size_t)(ctx.max_chunk_t / ctx.subsample) * ctx.vocab_size);
        char chunk_txt[4096];
        int mel_n = 0, pos = 0;

        while (pos + AZS_WIN_SAMPLES <= n_samples) {
            azera_stt_pcm_to_mel_i8(&ctx, pcm + pos, mel_buf + mel_n * AZS_N_MELS, NULL);
            if (f_mel) fwrite(mel_buf + mel_n * AZS_N_MELS, 1, AZS_N_MELS, f_mel);
            mel_n++;
            pos += AZS_HOP_SAMPLES;

            if (mel_n == (int)ctx.max_chunk_t) {
                int tout = azera_stt_run_mel_chunk(&ctx, mel_buf, mel_n, log_buf,
                                                   chunk_txt, sizeof(chunk_txt));
                if (tout > 0 && f_logits) {
                    fwrite(log_buf, 1, (size_t)tout * ctx.vocab_size, f_logits);
                }
                if (txt_len + strlen(chunk_txt) + 1 < txt_cap) {
                    strcpy(full_txt + txt_len, chunk_txt);
                    txt_len += strlen(chunk_txt);
                }
                mel_n = 0;
            }
        }
        /* Tail PCM zero-pad if leftover samples beyond last hop */
        if (pos < n_samples && (n_samples - pos) > (AZS_WIN_SAMPLES - AZS_HOP_SAMPLES)) {
            short pad[AZS_WIN_SAMPLES];
            int rem = n_samples - pos;
            memset(pad, 0, sizeof(pad));
            memcpy(pad, pcm + pos, (size_t)rem * sizeof(short));
            azera_stt_pcm_to_mel_i8(&ctx, pad, mel_buf + mel_n * AZS_N_MELS, NULL);
            if (f_mel) fwrite(mel_buf + mel_n * AZS_N_MELS, 1, AZS_N_MELS, f_mel);
            mel_n++;
        }
        if (mel_n > 0) {
            int sub = (int)ctx.subsample;
            int pad_t = (mel_n + sub - 1) & ~(sub - 1);
            int k;
            if (pad_t > (int)ctx.max_chunk_t) pad_t = (int)ctx.max_chunk_t;
            for (k = mel_n; k < pad_t; k++) {
                memcpy(mel_buf + k * AZS_N_MELS, mel_buf + (mel_n - 1) * AZS_N_MELS, AZS_N_MELS);
            }
            {
                int tout = azera_stt_run_mel_chunk(&ctx, mel_buf, pad_t, log_buf,
                                                   chunk_txt, sizeof(chunk_txt));
                if (tout > 0 && f_logits) {
                    fwrite(log_buf, 1, (size_t)tout * ctx.vocab_size, f_logits);
                }
                if (txt_len + strlen(chunk_txt) + 1 < txt_cap) {
                    strcpy(full_txt + txt_len, chunk_txt);
                    txt_len += strlen(chunk_txt);
                }
            }
        }
        free(mel_buf);
        free(log_buf);
    }

    printf("AZS1_OK ops=%u slots=%u vocab=%u sub=%u chunk=%u scratch=%u\n",
           ctx.num_ops, ctx.num_slots, ctx.vocab_size, ctx.subsample, ctx.max_chunk_t, sc_sz);
    printf("FRAMES samples=%d mel_in=%u ctc_out=%u\n", n_samples, ctx.frames_in, ctx.frames_out);
    printf("TEXT %s\n", full_txt);

    if (f_logits) fclose(f_logits);
    if (f_mel) fclose(f_mel);
    free(full_txt);
    free(scratch);
    free(model);
    free(audio);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 3) {
        return run_cli_mode(argc, argv);
    }
    if (!test_dsp_frontend()) return 1;
    if (!test_causal_streaming_exact()) return 2;
    if (!test_ctc_collapse()) return 3;
    printf("ALL STT HOST TESTS PASSED!\n");
    return 0;
}
