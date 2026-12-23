/* azera_stt.h: Freestanding C99 pure static-INT8 streaming multilingual
 * speech-to-text (STT) engine ('AZS1') for the Hyundai Azera head unit
 * (TI OMAP3530 ARM Cortex-A8, Windows CE 6.0, 0 NEON, ARMv7 SMLAD).
 *
 * Pipeline (100% deterministic integer math in hot loops, zero libc/malloc):
 *   16 kHz mono s16 PCM
 *     -> 25 ms (400-sample) Q15 Hann window, 10 ms (160-sample) hop (100 Hz)
 *     -> 512-pt Q15 radix-2 FFT (9 stages, 1/2 scaling per stage, zero overflow)
 *     -> 40-bin Q15 triangular Mel filterbank -> fixed-point log2 -> INT8 Mel
 *     -> Pure static-INT8 causal 1D-Conv / Depthwise-Separable 1D-Conv backbone
 *        (4x subsampling to 25 Hz / 40 ms frames, per-layer causal ring buffers)
 *     -> Streaming CTC greedy collapse B(pi) -> valid UTF-8 caption ring buffer.
 *
 * Binary format ('AZS1', little-endian, 4-byte aligned):
 *   [0x00] char     magic[4]       = "AZS1"
 *   [0x04] uint32   version        = 1
 *   [0x08] uint32   n_mels         = 40
 *   [0x0C] uint32   num_ops        (<= 128)
 *   [0x10] uint32   num_slots      (<= 16)
 *   [0x14] uint32   vocab_size     (<= 4096; token 0 MUST be CTC <blank>)
 *   [0x18] uint32   subsample      (4 => 25 Hz output frames from 100 Hz Mel)
 *   [0x1C] uint32   max_chunk_t    (max input Mel frames per chunk, e.g. 16 = 160 ms)
 *   [0x20] int32    mel_q_mul[40]  (per-mel Q16 scale mapping log2_q8 -> INT8)
 *   [0xC0] int32    mel_q_add[40]  (per-mel Q16 bias + in_zp mapping log2_q8 -> INT8)
 *   [0x160] uint32  out_slot       (slot holding final [T_out, vocab_size] INT8 logits)
 *   [0x164] uint32  slot_off       (byte offset to uint32 slot_ch[num_slots] + slot_stride[num_slots])
 *   [0x168] uint32  op_off         (byte offset to AZS1_OP_REC[num_ops], 64 bytes each)
 *   [0x16C] uint32  vocab_off      (byte offset to vocab table: uint16 off[vocab_size+1] + UTF-8 bytes)
 *   [0x170] uint32  vocab_bytes    (total byte size of vocab table)
 *   [0x174] uint32  weight_off     (byte offset to 4-byte aligned weight/bias/mult/shift blob)
 *   [0x178] uint32  weight_bytes   (total byte size of weight blob)
 *   [0x17C] uint32  flags          (reserved, 0)
 * Total header size = 0x180 (384 bytes).
 *
 * Slot descriptors at slot_off: num_slots * 8 bytes:
 *   { uint32 channels; uint32 time_div; }  (time_div in {1, 2, 4}: T_slot = T_in / time_div)
 *
 * Op record (64 bytes each, little-endian) at op_off:
 *   [0x00] uint8    op_type        (1=CONV1D, 2=DWCONV1D, 3=ADD, 4=LINEAR_CTC)
 *   [0x01] uint8    in_slot        (primary input slot)
 *   [0x02] uint8    in2_slot       (secondary input slot for ADD, else 0)
 *   [0x03] uint8    out_slot       (output slot)
 *   [0x04] uint16   in_ch
 *   [0x06] uint16   out_ch
 *   [0x08] uint8    kernel         (1, 3, 5, 7, 9, 11, 15)
 *   [0x09] uint8    stride         (1 or 2)
 *   [0x0A] uint8    act_type       (0=NONE, 1=RELU6_CLAMP)
 *   [0x0B] uint8    in_time_div    (1, 2, or 4)
 *   [0x0C] int8     in_zp          (input zero-point)
 *   [0x0D] int8     in2_zp         (second input zero-point for ADD)
 *   [0x0E] int8     out_zp         (output zero-point)
 *   [0x0F] int8     act_max_q      (quantized ReLU6 ceiling in INT8 when act_type==1)
 *   [0x10] uint32   w_off          (offset in weight blob: int8 weights)
 *                                  CONV1D / LINEAR_CTC: [out_ch, kernel, in_ch] (padded if needed: exact out_ch*k*ic)
 *                                  DWCONV1D:            [out_ch, kernel]
 *   [0x14] uint32   b_off          (offset in weight blob: int32 folded bias[out_ch] incl. -in_zp*sum(w))
 *   [0x18] uint32   m_off          (offset in weight blob: int32 requant mult[out_ch] >= 0)
 *   [0x1C] uint32   s_off          (offset in weight blob: int8  requant shift[out_ch])
 *   [0x20] int32    add_m1         (ADD only: Q14 scale for (a - in_zp))
 *   [0x24] int32    add_m2         (ADD only: Q14 scale for (b - in2_zp))
 *   [0x28] uint32   reserved[6]    (0)
 */
#ifndef AZERA_STT_H
#define AZERA_STT_H

#define AZS1_MAGIC0       'A'
#define AZS1_MAGIC1       'Z'
#define AZS1_MAGIC2       'S'
#define AZS1_MAGIC3       '1'
#define AZS1_VERSION      1u
#define AZS1_HDR_BYTES    0x180u
#define AZS1_OP_REC_BYTES 64u

#define AZS_SAMPLE_RATE   16000
#define AZS_WIN_SAMPLES   400     /* 25 ms Hann window */
#define AZS_HOP_SAMPLES   160     /* 10 ms hop = 100 Hz Mel frames */
#define AZS_FFT_SIZE      512     /* 9-stage Q15 radix-2 FFT */
#define AZS_FFT_BINS      257     /* DC .. Nyquist */
#define AZS_N_MELS        40
#define AZS_MAX_OPS       128
#define AZS_MAX_SLOTS     16
#define AZS_MAX_VOCAB     4096
#define AZS_MAX_CHUNK_T   32      /* up to 320 ms per forward chunk */

enum {
    AZS_OP_CONV1D     = 1,
    AZS_OP_DWCONV1D   = 2,
    AZS_OP_ADD        = 3,
    AZS_OP_LINEAR_CTC = 4
};

enum {
    AZS_ACT_NONE      = 0,
    AZS_ACT_RELU6     = 1
};

typedef struct {
    const unsigned char *model;
    unsigned int model_size;
    unsigned int num_ops;
    unsigned int num_slots;
    unsigned int vocab_size;
    unsigned int subsample;
    unsigned int max_chunk_t;
    unsigned int out_slot;
    unsigned int slot_off;
    unsigned int op_off;
    unsigned int vocab_off;
    unsigned int vocab_bytes;
    unsigned int weight_off;
    unsigned int weight_bytes;

    /* Scratch allocations (all carved inside caller-supplied scratch buffer, zero malloc) */
    signed char *slot_ptr[AZS_MAX_SLOTS];
    unsigned int slot_ch[AZS_MAX_SLOTS];
    unsigned int slot_tdiv[AZS_MAX_SLOTS];
    signed char *ring_ptr[AZS_MAX_OPS];  /* causal history [(k-1) * in_ch] per temporal op */
    unsigned int ring_cap[AZS_MAX_OPS];  /* k - 1 */
    unsigned int ring_ch[AZS_MAX_OPS];   /* in_ch */
    unsigned int ring_head[AZS_MAX_OPS]; /* next write slot in [0, k-2] */

    /* Audio frontend streaming state (16 kHz PCM -> 40-bin INT8 Mel) */
    short pcm_buf[AZS_WIN_SAMPLES];
    int   pcm_fill;
    signed char mel_chunk[AZS_MAX_CHUNK_T * AZS_N_MELS];
    int   mel_fill;

    /* Streaming CTC greedy collapse state */
    int   ctc_prev_tok;
    unsigned int frames_in;
    unsigned int frames_out;
} AZERA_STT_CTX;

/* Required scratch buffer bytes (returns 0 if model header is invalid). */
unsigned int azera_stt_scratch_bytes(const unsigned char *model_data, unsigned int model_size);

/* Initialize streaming context using caller-supplied 16-byte aligned scratch buffer.
 * Returns 1 on success, 0 on error. */
int azera_stt_init(AZERA_STT_CTX *ctx,
                   const unsigned char *model_data, unsigned int model_size,
                   void *scratch, unsigned int scratch_bytes);

/* Reset causal conv history, PCM overlap buffer, and CTC state for a new utterance. */
void azera_stt_reset(AZERA_STT_CTX *ctx);

/* Compute one 40-bin INT8 Mel frame from 400 Q15 PCM samples (exposed for bit-exact testing).
 * Also optionally outputs raw log2_q8[40] energies before INT8 quantization if log2_out != 0. */
void azera_stt_pcm_to_mel_i8(const AZERA_STT_CTX *ctx,
                             const short pcm400[AZS_WIN_SAMPLES],
                             signed char mel_i8_out[AZS_N_MELS],
                             int *log2_q8_out);

/* Feed arbitrary number of 16 kHz mono signed 16-bit PCM samples into the streaming engine.
 * Whenever a full chunk (max_chunk_t Mel frames, e.g. 160 ms) is ready, runs causal INT8
 * inference + streaming CTC greedy decode and appends newly emitted UTF-8 bytes into
 * out_utf8 (NUL-terminated). Returns number of new UTF-8 bytes appended. */
int azera_stt_feed_pcm(AZERA_STT_CTX *ctx,
                       const short *pcm, int num_samples,
                       char *out_utf8, int out_cap);

/* Run causal forward pass directly on n_frames (multiple of subsample, <= max_chunk_t) of
 * precomputed INT8 Mel frames [n_frames, 40]. Appends decoded UTF-8 into out_utf8 (optional)
 * and optionally copies final INT8 logits [n_frames/subsample, vocab_size] to logits_out.
 * Returns number of output time steps (n_frames / subsample), or -1 on error. */
int azera_stt_run_mel_chunk(AZERA_STT_CTX *ctx,
                            const signed char *mel_i8, int n_frames,
                            signed char *logits_out,
                            char *out_utf8, int out_cap);

/* Flush any buffered partial Mel frames at end-of-utterance (pads to subsample boundary).
 * Returns number of new UTF-8 bytes appended. */
int azera_stt_flush(AZERA_STT_CTX *ctx, char *out_utf8, int out_cap);

/* Lookup UTF-8 piece for token id (returns length in bytes; token 0 returns 0). */
int azera_stt_token_utf8(const AZERA_STT_CTX *ctx, int tok_id, const char **ptr_out);

#endif /* AZERA_STT_H */
