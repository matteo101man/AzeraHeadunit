/*
 * azera_boot_chime.h — Pure-C Dreamcast-Inspired Stereo Startup Theme
 *                      Synchronized to the G.Market AI Halftone Heron Boot Animation
 *
 * Freestanding, zero libc/libm, 44,100 Hz 16-bit Stereo PCM (~2.65 s).
 * Shared between:
 *   - Native WinCE 6.0 (AzeraBootSplash.exe -> waveOutOpen device 0 @ 44.1 kHz stereo)
 *   - Linux 6.6 LTS    (azera-fb-ui -> ALSA /dev/snd/pcmC0D0p @ 44.1 kHz stereo)
 *
 * Timeline (exact sync with azera_heron_boot.h):
 *   0.00s..0.28s : Soft watery swell + liquid droplet ping (Heron awakens & lifts wings)
 *   0.26s..1.35s : Cascading glassy FM bell / Rhodes arpeggio (Heron wings flare & "G.Market AI" pixels fly in)
 *   1.35s..2.65s : Warm Dreamcast-style shimmering Dmaj9 stereo chorus bloom + gentle fade to silence
 */
#ifndef AZERA_BOOT_CHIME_H
#define AZERA_BOOT_CHIME_H

#define BC_RATE        44100
#define BC_DURATION_MS 2650
#define BC_FRAMES      ((BC_RATE * BC_DURATION_MS) / 1000) /* 116,865 stereo frames (~467 KB PCM) */

/* 1024-entry signed 16-bit sine lookup table (Q15, range -32767..+32767) */
static short g_bc_sin[1024];
static int   g_bc_sin_ready = 0;

static void bc_init_sine(void) {
    int i;
    long long x = 0, y = 32767LL << 16;
    const long long k = 402; /* 2*pi/1024 in Q16 */
    if (g_bc_sin_ready) return;
    for (i = 0; i < 1024; i++) {
        g_bc_sin[(i + 256) & 1023] = (short)(y >> 16);
        x += (y * k) >> 16;
        y -= (x * k) >> 16;
    }
    g_bc_sin_ready = 1;
}

static inline int bc_sin_p(unsigned int phase32) {
    /* Linearly interpolated sine from top 10+6 bits of 32-bit phase accumulator */
    unsigned int idx = (phase32 >> 22) & 1023u;
    unsigned int frac = (phase32 >> 14) & 255u;
    int a = g_bc_sin[idx];
    int b = g_bc_sin[(idx + 1u) & 1023u];
    return a + (((b - a) * (int)frac) >> 8);
}

typedef struct {
    int start_ms;
    int dur_ms;
    int freq_cHz;    /* frequency in 0.01 Hz (e.g. 58733 = 587.33 Hz D5) */
    int mod_num;     /* FM modulator ratio numerator */
    int mod_den;     /* FM modulator ratio denominator */
    int fm_idx;      /* peak FM index (Q8 phase units) */
    int pan;         /* -100 (left) .. 0 (center) .. +100 (right) */
    int gain;        /* 0..256 */
    int kind;        /* 0=glass bell/drop, 1=warm pad voice, 2=watery pitch-bend drop */
} BC_VOICE;

/*
 * Synthesize the complete 44.1 kHz 16-bit interleaved stereo PCM theme into out_stereo
 * (must hold at least BC_FRAMES * 2 int16 samples).
 * Uses two caller-provided 32-bit mix scratch buffers of BC_FRAMES ints each (L, R)
 * so we keep stack usage tiny (< 2 KB) for WinCE ARMv7.
 */
static void bc_synthesize_dreamcast_theme(short* out_stereo, int* mix_l, int* mix_r) {
    /* Original Dreamcast-inspired crystalline harmonic progression in D major 9 / lydian-air */
    static const BC_VOICE voices[] = {
        /* 1. Opening watery droplet (0.04s) as heron lifts head */
        {   40,  420,  44000, 2, 1,  420,  -35, 115, 2 }, /* A4 liquid drop */
        {  140,  460,  58733, 3, 1,  520,   30, 125, 2 }, /* D5 liquid drop */

        /* 2. Cascading glassy FM bell arpeggio synced to heron flare + "G.Market AI" pixel fly-in */
        {  280,  780,  58733, 7, 2,  680,  -55, 140, 0 }, /* D5  */
        {  430,  780,  65925, 7, 2,  680,  -25, 145, 0 }, /* E5  */
        {  580,  820,  88000, 7, 2,  720,   15, 150, 0 }, /* A5  */
        {  730,  860,  98777, 7, 2,  740,   45, 150, 0 }, /* B5  */
        {  890,  950, 117466, 7, 2,  780,  -30, 155, 0 }, /* D6  */
        { 1060, 1080, 147998, 7, 2,  820,   35, 155, 0 }, /* F#6 */
        { 1230, 1200, 176000, 3, 1,  640,    0, 130, 0 }, /* A6 sparkle */

        /* 3. Lush Dreamcast-style warm stereo Dmaj9 shimmer pad bloom (0.45s..2.55s) */
        {  450, 2050,  14683, 1, 1,   90,  -20,  85, 1 }, /* D3 warm bass foundation */
        {  450, 2050,  14712, 1, 1,   90,   20,  85, 1 }, /* D3 detuned chorus stereo */
        {  680, 1850,  22000, 2, 1,  120,  -40,  78, 1 }, /* A3 fifth */
        {  820, 1720,  32963, 2, 1,  140,   45,  72, 1 }, /* E4 major 9th */
        {  960, 1580,  36999, 2, 1,  140,  -30,  75, 1 }, /* F#4 major 3rd */
        { 1120, 1440,  55437, 2, 1,  160,   30,  68, 1 }, /* C#5 major 7th glass */
        { 1120, 1440,  55520, 2, 1,  160,  -30,  62, 1 }, /* C#5 stereo shimmer */

        /* 4. Final delicate crystalline water-drop resolution as text finishes locking in */
        { 1480,  980, 117466, 2, 1,  480,    0, 115, 2 }  /* D6 final water drop */
    };
    const int n_voices = (int)(sizeof(voices) / sizeof(voices[0]));
    int i, v;

    bc_init_sine();
    for (i = 0; i < BC_FRAMES; i++) {
        mix_l[i] = 0;
        mix_r[i] = 0;
    }

    for (v = 0; v < n_voices; v++) {
        const BC_VOICE* vc = &voices[v];
        int start = (vc->start_ms * BC_RATE) / 1000;
        int len   = (vc->dur_ms   * BC_RATE) / 1000;
        unsigned int pc = 0u, pm = 0u;
        /* phase step = (freq_cHz / 100) * 2^32 / 44100 */
        unsigned int dc_base = (unsigned int)(((unsigned long long)vc->freq_cHz * 4294967296ULL) / ((unsigned long long)BC_RATE * 100ULL));
        unsigned int dm_base = (unsigned int)(((unsigned long long)dc_base * (unsigned long long)vc->mod_num) / (unsigned long long)vc->mod_den);
        int gain_l = (vc->gain * (128 - (vc->pan * 96) / 100)) >> 7;
        int gain_r = (vc->gain * (128 + (vc->pan * 96) / 100)) >> 7;
        int atk = (vc->kind == 1) ? (BC_RATE * 320 / 1000) : (BC_RATE * 8 / 1000);
        int rel = (vc->kind == 1) ? (BC_RATE * 650 / 1000) : (len - atk);
        int env_q16 = 65536;
        /* exponential decay multiplier for bells/drops (~ -48 dB over dur) */
        int exp_mul = 65536 - (int)((55 * 65536LL) / (len > 100 ? (len * 10LL) : 1000LL));
        if (exp_mul < 64000) exp_mul = 64000;
        if (atk < 64) atk = 64;
        if (rel < 64) rel = 64;

        for (i = 0; i < len && (start + i) < BC_FRAMES; i++) {
            int amp, s, idx;
            unsigned int dc = dc_base;

            if (vc->kind == 1) {
                /* Smooth warm pad envelope: cosine-like swell + long gentle release */
                if (i < atk) {
                    amp = (i * 65536) / atk;
                    amp = (int)(((long long)amp * amp) >> 16);
                } else if (i > len - rel) {
                    int rem = len - i;
                    amp = (rem * 65536) / rel;
                    amp = (int)(((long long)amp * amp) >> 16);
                } else {
                    amp = 65536;
                }
            } else {
                /* Bell / water-drop envelope: crisp 8ms attack, smooth exponential decay */
                if (i < atk) {
                    amp = (i * 65536) / atk;
                } else {
                    amp = env_q16;
                    env_q16 = (int)(((long long)env_q16 * exp_mul) >> 16);
                }
                /* Subtle watery upward pitch bend in first 55 ms for kind==2 */
                if (vc->kind == 2 && i < 2400) {
                    int bend = (2400 - i) / 48; /* drops up ~4% like a water droplet */
                    dc = dc_base - (unsigned int)(((unsigned long long)dc_base * (unsigned long long)bend) / 1000ULL);
                }
            }

            /* Glassy FM tone: modulator index tracks envelope so attack sparkles, tail is pure sine */
            idx = (int)(((long long)vc->fm_idx * amp) >> 16);
            {
                int mod = bc_sin_p(pm);
                unsigned int phase_mod = pc + (unsigned int)((long long)mod * (long long)idx * 65536LL >> 12);
                s = bc_sin_p(phase_mod);
                /* Add subtle clean octave shimmer (+20%) on pads */
                if (vc->kind == 1) {
                    s = (s * 4 + bc_sin_p(pc << 1)) / 5;
                }
            }

            {
                int scaled = (int)(((long long)s * amp) >> 16);
                mix_l[start + i] += (scaled * gain_l) >> 8;
                mix_r[start + i] += (scaled * gain_r) >> 8;
            }
            pc += dc;
            pm += dm_base;
        }
    }

    /* Lush stereo ping-pong echo ("Dreamcast hall air"): 165 ms L -> R, 245 ms R -> L */
    {
        const int d_l = (BC_RATE * 165) / 1000;
        const int d_r = (BC_RATE * 245) / 1000;
        for (i = 0; i < BC_FRAMES; i++) {
            if (i >= d_l) mix_r[i] += (mix_l[i - d_l] * 92) >> 8;
            if (i >= d_r) mix_l[i] += (mix_r[i - d_r] * 86) >> 8;
        }
    }

    /* Clean soft-limiting master + 35 ms fade-in & 280 ms fade-out (zero pop/click!) */
    {
        const int fade_in  = (BC_RATE * 35)  / 1000;
        const int fade_out = (BC_RATE * 280) / 1000;
        for (i = 0; i < BC_FRAMES; i++) {
            int l = mix_l[i] >> 1;
            int r = mix_r[i] >> 1;
            int env = 65536;
            if (i < fade_in) {
                env = (i * 65536) / fade_in;
            } else if (i >= BC_FRAMES - fade_out) {
                int rem = BC_FRAMES - 1 - i;
                env = (rem * 65536) / fade_out;
                env = (int)(((long long)env * env) >> 16);
            }
            l = (int)(((long long)l * env) >> 16);
            r = (int)(((long long)r * env) >> 16);
            /* Soft-clip headroom above +-26000 */
            if (l > 26000) l = 26000 + ((l - 26000) >> 2);
            else if (l < -26000) l = -26000 + ((l + 26000) >> 2);
            if (r > 26000) r = 26000 + ((r - 26000) >> 2);
            else if (r < -26000) r = -26000 + ((r + 26000) >> 2);
            if (l > 32700) l = 32700; else if (l < -32700) l = -32700;
            if (r > 32700) r = 32700; else if (r < -32700) r = -32700;
            out_stereo[i * 2]     = (short)l;
            out_stereo[i * 2 + 1] = (short)r;
        }
    }
}

#endif /* AZERA_BOOT_CHIME_H */
