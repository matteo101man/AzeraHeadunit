/* azera_stt.c: Freestanding C99 pure static-INT8 streaming speech-to-text engine
 * ('AZS1') for the Hyundai Azera head unit (TI OMAP3530 ARM Cortex-A8, WinCE 6.0).
 *
 * CRITICAL WinCE 6.0 OMAP3530 safety rules:
 *   1. ZERO libc calls, ZERO malloc, ONLY #include "azera_stt.h".
 *   2. ZERO NEON instructions (WinCE 6.0 faults 0xC000001D on NEON).
 *   3. ZERO VFP float ops in any hot loop (100% deterministic integer Q15/Q31 DSP
 *      frontend + pure static-INT8 ARMv7 SXTB16/SMLAD/SMMULR inference).
 *   4. STRICT 4-byte alignment on all 32-bit loads (+strict_align on WinCE).
 *   5. ZERO integer division/modulo (avoids __aeabi_idiv/__aeabi_uidiv libcalls).
 *
 * Exact DSP Frontend Specification (for bit-exact Python trainer parity):
 *   - Sample rate: 16000 Hz mono s16 PCM, 400-sample (25 ms) window, 160-sample (10 ms) hop.
 *   - Periodic Q15 Hann window (n = 0..399):
 *       w[n] = round(32767.0 * 0.5 * (1.0 - cos(2*pi*n / 400.0)))
 *     Windowed input (zero-padded to 512):
 *       re[bitrev[n]] = (pcm[n] * w[n] + 16384) >> 15   for n = 0..399
 *       re[bitrev[n]] = 0                               for n = 400..511
 *       im[0..511] = 0
 *   - 512-pt Q15 radix-2 DIT FFT (9 stages, exact 1/2 scaling per stage):
 *       wr[k] = round(32767.0 * cos(-2*pi*k / 512.0)), k = 0..255
 *       wi[k] = round(32767.0 * sin(-2*pi*k / 512.0)), k = 0..255
 *     Butterfly:
 *       tr = (br * wr - bi * wi + 16384) >> 15
 *       ti = (br * wi + bi * wr + 16384) >> 15
 *       re[a] = (ar + tr) >> 1; im[a] = (ai + ti) >> 1
 *       re[b] = (ar - tr) >> 1; im[b] = (ai - ti) >> 1
 *     Guarantees |re[k]|, |im[k]| <= 32767 at every stage (zero overflow).
 *   - 257 power bins (k = 0..256):
 *       pwr[k] = re[k]*re[k] + im[k]*im[k]  (<= 2*32767^2 <= INT32_MAX)
 *   - 40-bin Q15 triangular Mel filterbank:
 *       HTK Mel scale: mel(f) = 2595 * log10(1 + f / 700), 80 Hz .. 7600 Hz @ 16000 Hz,
 *       42 equally spaced Mel points, bin_hz[k] = k * 31.25 Hz.
 *       Area-normalized per filter to sum_k w_q15[k] <= 32768 (Q15 weights in uint16).
 *       mel_e = (uint32)((sum_k (uint64)pwr[k] * mel_w[k]) >> 15); clamp mel_e >= 1.
 *   - Fixed-point log2_q8 (zero logf):
 *       lz = clz32(mel_e); msb = 31 - lz; norm = mel_e << lz;
 *       idx = (norm >> 25) & 63;
 *       log2_q8 = (msb << 8) + azs_log2_frac_q8[idx]
 *       where azs_log2_frac_q8[i] = round(256.0 * log2(1.0 + i / 64.0)), i = 0..63.
 *   - Per-mel INT8 quantization:
 *       q = ((int64)log2_q8 * mel_q_mul[m] + mel_q_add[m] + 32768) >> 16
 *       clamped to [-128, 127].
 */
#include "azera_stt.h"

typedef unsigned int       azs_u32;
typedef unsigned short     azs_u16;
typedef unsigned char      azs_u8;
typedef int                azs_i32;
typedef signed char        azs_i8;
typedef long long          azs_i64;
typedef unsigned long long azs_u64;

#define AZS_MAX_KERNEL 31u

/* -------------------------------------------------------------------------
 * Freestanding Little-Endian Readers, Copies & Bit Helpers (ZERO libc!)
 * ------------------------------------------------------------------------- */
static inline azs_u32 azs_rd32(const azs_u8 *p) {
    return (azs_u32)p[0] |
           ((azs_u32)p[1] << 8) |
           ((azs_u32)p[2] << 16) |
           ((azs_u32)p[3] << 24);
}

static inline azs_u16 azs_rd16(const azs_u8 *p) {
    return (azs_u16)((azs_u32)p[0] | ((azs_u32)p[1] << 8));
}

static inline azs_i32 azs_rdi32(const azs_u8 *p) {
    return (azs_i32)azs_rd32(p);
}

static void azs_copy_i8(azs_i8 *dst, const azs_i8 *src, int n) {
    int i = 0;
    if ((((unsigned long)(__UINTPTR_TYPE__)dst |
          (unsigned long)(__UINTPTR_TYPE__)src) & 3u) == 0u) {
        azs_u32 *d32 = (azs_u32 *)dst;
        const azs_u32 *s32 = (const azs_u32 *)src;
        int n4 = n >> 2;
        for (i = 0; i < n4; i++) d32[i] = s32[i];
        i = n4 << 2;
    }
    for (; i < n; i++) dst[i] = src[i];
}

static void azs_fill_i8(azs_i8 *dst, azs_i8 val, int n) {
    int i;
    for (i = 0; i < n; i++) dst[i] = val;
}

static inline int azs_tdiv_shift(azs_u32 d) {
    if (d == 4u) return 2;
    if (d == 2u) return 1;
    return 0;
}

static inline int azs_clz32(azs_u32 x) {
#if defined(__ARM_ARCH_7A__) || defined(__ARM_ARCH_5TE__) || defined(__ARM_ARCH_6__)
    azs_u32 r;
    __asm__("clz %0, %1" : "=r"(r) : "r"(x));
    return (int)r;
#elif defined(__GNUC__) || defined(__clang__)
    return __builtin_clz(x);
#else
    int n = 0;
    if ((x & 0xFFFF0000u) == 0u) { n += 16; x <<= 16; }
    if ((x & 0xFF000000u) == 0u) { n += 8;  x <<= 8;  }
    if ((x & 0xF0000000u) == 0u) { n += 4;  x <<= 4;  }
    if ((x & 0xC0000000u) == 0u) { n += 2;  x <<= 2;  }
    if ((x & 0x80000000u) == 0u) { n += 1; }
    return n;
#endif
}

/* -------------------------------------------------------------------------
 * Precomputed Exact Q15/Q8 DSP Frontend Tables
 * ------------------------------------------------------------------------- */
static const short azs_hann_q15[AZS_WIN_SAMPLES] = {
        0,     2,     8,    18,    32,    51,    73,    99,   129,   163,   202,   244,
      290,   340,   395,   453,   515,   581,   651,   724,   802,   883,   969,  1058,
     1151,  1247,  1347,  1452,  1559,  1671,  1786,  1904,  2027,  2152,  2282,  2414,
     2550,  2690,  2833,  2979,  3129,  3282,  3438,  3597,  3760,  3925,  4094,  4266,
     4440,  4618,  4799,  4982,  5168,  5357,  5549,  5743,  5940,  6140,  6342,  6547,
     6754,  6963,  7175,  7389,  7605,  7823,  8044,  8266,  8491,  8717,  8946,  9176,
     9408,  9641,  9877, 10114, 10352, 10592, 10834, 11077, 11321, 11566, 11813, 12060,
    12309, 12559, 12810, 13061, 13314, 13567, 13821, 14075, 14330, 14586, 14842, 15098,
    15355, 15612, 15869, 16126, 16383, 16641, 16898, 17155, 17412, 17669, 17925, 18181,
    18437, 18692, 18946, 19200, 19453, 19706, 19957, 20208, 20458, 20707, 20954, 21201,
    21446, 21690, 21933, 22175, 22415, 22653, 22890, 23126, 23359, 23591, 23821, 24050,
    24276, 24501, 24723, 24944, 25162, 25378, 25592, 25804, 26013, 26220, 26425, 26627,
    26827, 27024, 27218, 27410, 27599, 27785, 27968, 28149, 28327, 28501, 28673, 28842,
    29007, 29170, 29329, 29485, 29638, 29788, 29934, 30077, 30217, 30353, 30485, 30615,
    30740, 30863, 30981, 31096, 31208, 31315, 31420, 31520, 31616, 31709, 31798, 31884,
    31965, 32043, 32116, 32186, 32252, 32314, 32372, 32427, 32477, 32523, 32565, 32604,
    32638, 32668, 32694, 32716, 32735, 32749, 32759, 32765, 32767, 32765, 32759, 32749,
    32735, 32716, 32694, 32668, 32638, 32604, 32565, 32523, 32477, 32427, 32372, 32314,
    32252, 32186, 32116, 32043, 31965, 31884, 31798, 31709, 31616, 31520, 31420, 31315,
    31208, 31096, 30981, 30863, 30740, 30615, 30485, 30353, 30217, 30077, 29934, 29788,
    29638, 29485, 29329, 29170, 29007, 28842, 28673, 28501, 28327, 28149, 27968, 27785,
    27599, 27410, 27218, 27024, 26827, 26627, 26425, 26220, 26013, 25804, 25592, 25378,
    25162, 24944, 24723, 24501, 24276, 24050, 23821, 23591, 23359, 23126, 22890, 22653,
    22415, 22175, 21933, 21690, 21446, 21201, 20954, 20707, 20458, 20208, 19957, 19706,
    19453, 19200, 18946, 18692, 18437, 18181, 17925, 17669, 17412, 17155, 16898, 16641,
    16384, 16126, 15869, 15612, 15355, 15098, 14842, 14586, 14330, 14075, 13821, 13567,
    13314, 13061, 12810, 12559, 12309, 12060, 11813, 11566, 11321, 11077, 10834, 10592,
    10352, 10114,  9877,  9641,  9408,  9176,  8946,  8717,  8491,  8266,  8044,  7823,
     7605,  7389,  7175,  6963,  6754,  6547,  6342,  6140,  5940,  5743,  5549,  5357,
     5168,  4982,  4799,  4618,  4440,  4266,  4094,  3925,  3760,  3597,  3438,  3282,
     3129,  2979,  2833,  2690,  2550,  2414,  2282,  2152,  2027,  1904,  1786,  1671,
     1559,  1452,  1347,  1247,  1151,  1058,   969,   883,   802,   724,   651,   581,
      515,   453,   395,   340,   290,   244,   202,   163,   129,    99,    73,    51,
       32,    18,     8,     2
};

static const unsigned short azs_bitrev512[AZS_FFT_SIZE] = {
        0,   256,   128,   384,    64,   320,   192,   448,    32,   288,   160,   416,    96,   352,   224,   480,
       16,   272,   144,   400,    80,   336,   208,   464,    48,   304,   176,   432,   112,   368,   240,   496,
        8,   264,   136,   392,    72,   328,   200,   456,    40,   296,   168,   424,   104,   360,   232,   488,
       24,   280,   152,   408,    88,   344,   216,   472,    56,   312,   184,   440,   120,   376,   248,   504,
        4,   260,   132,   388,    68,   324,   196,   452,    36,   292,   164,   420,   100,   356,   228,   484,
       20,   276,   148,   404,    84,   340,   212,   468,    52,   308,   180,   436,   116,   372,   244,   500,
       12,   268,   140,   396,    76,   332,   204,   460,    44,   300,   172,   428,   108,   364,   236,   492,
       28,   284,   156,   412,    92,   348,   220,   476,    60,   316,   188,   444,   124,   380,   252,   508,
        2,   258,   130,   386,    66,   322,   194,   450,    34,   290,   162,   418,    98,   354,   226,   482,
       18,   274,   146,   402,    82,   338,   210,   466,    50,   306,   178,   434,   114,   370,   242,   498,
       10,   266,   138,   394,    74,   330,   202,   458,    42,   298,   170,   426,   106,   362,   234,   490,
       26,   282,   154,   410,    90,   346,   218,   474,    58,   314,   186,   442,   122,   378,   250,   506,
        6,   262,   134,   390,    70,   326,   198,   454,    38,   294,   166,   422,   102,   358,   230,   486,
       22,   278,   150,   406,    86,   342,   214,   470,    54,   310,   182,   438,   118,   374,   246,   502,
       14,   270,   142,   398,    78,   334,   206,   462,    46,   302,   174,   430,   110,   366,   238,   494,
       30,   286,   158,   414,    94,   350,   222,   478,    62,   318,   190,   446,   126,   382,   254,   510,
        1,   257,   129,   385,    65,   321,   193,   449,    33,   289,   161,   417,    97,   353,   225,   481,
       17,   273,   145,   401,    81,   337,   209,   465,    49,   305,   177,   433,   113,   369,   241,   497,
        9,   265,   137,   393,    73,   329,   201,   457,    41,   297,   169,   425,   105,   361,   233,   489,
       25,   281,   153,   409,    89,   345,   217,   473,    57,   313,   185,   441,   121,   377,   249,   505,
        5,   261,   133,   389,    69,   325,   197,   453,    37,   293,   165,   421,   101,   357,   229,   485,
       21,   277,   149,   405,    85,   341,   213,   469,    53,   309,   181,   437,   117,   373,   245,   501,
       13,   269,   141,   397,    77,   333,   205,   461,    45,   301,   173,   429,   109,   365,   237,   493,
       29,   285,   157,   413,    93,   349,   221,   477,    61,   317,   189,   445,   125,   381,   253,   509,
        3,   259,   131,   387,    67,   323,   195,   451,    35,   291,   163,   419,    99,   355,   227,   483,
       19,   275,   147,   403,    83,   339,   211,   467,    51,   307,   179,   435,   115,   371,   243,   499,
       11,   267,   139,   395,    75,   331,   203,   459,    43,   299,   171,   427,   107,   363,   235,   491,
       27,   283,   155,   411,    91,   347,   219,   475,    59,   315,   187,   443,   123,   379,   251,   507,
        7,   263,   135,   391,    71,   327,   199,   455,    39,   295,   167,   423,   103,   359,   231,   487,
       23,   279,   151,   407,    87,   343,   215,   471,    55,   311,   183,   439,   119,   375,   247,   503,
       15,   271,   143,   399,    79,   335,   207,   463,    47,   303,   175,   431,   111,   367,   239,   495,
       31,   287,   159,   415,    95,   351,   223,   479,    63,   319,   191,   447,   127,   383,   255,   511
};

static const short azs_fft_wr[AZS_FFT_SIZE / 2] = {
     32767,  32765,  32757,  32745,  32728,  32705,  32678,  32646,  32609,  32567,  32521,  32469,
     32412,  32351,  32285,  32213,  32137,  32057,  31971,  31880,  31785,  31685,  31580,  31470,
     31356,  31237,  31113,  30985,  30852,  30714,  30571,  30424,  30273,  30117,  29956,  29791,
     29621,  29447,  29268,  29085,  28898,  28706,  28510,  28310,  28105,  27896,  27683,  27466,
     27245,  27019,  26790,  26556,  26319,  26077,  25832,  25582,  25329,  25072,  24811,  24547,
     24279,  24007,  23731,  23452,  23170,  22884,  22594,  22301,  22005,  21705,  21403,  21096,
     20787,  20475,  20159,  19841,  19519,  19195,  18868,  18537,  18204,  17869,  17530,  17189,
     16846,  16499,  16151,  15800,  15446,  15090,  14732,  14372,  14010,  13645,  13279,  12910,
     12539,  12167,  11793,  11417,  11039,  10659,  10278,   9896,   9512,   9126,   8739,   8351,
      7962,   7571,   7179,   6786,   6393,   5998,   5602,   5205,   4808,   4410,   4011,   3612,
      3212,   2811,   2410,   2009,   1608,   1206,    804,    402,      0,   -402,   -804,  -1206,
     -1608,  -2009,  -2410,  -2811,  -3212,  -3612,  -4011,  -4410,  -4808,  -5205,  -5602,  -5998,
     -6393,  -6786,  -7179,  -7571,  -7962,  -8351,  -8739,  -9126,  -9512,  -9896, -10278, -10659,
    -11039, -11417, -11793, -12167, -12539, -12910, -13279, -13645, -14010, -14372, -14732, -15090,
    -15446, -15800, -16151, -16499, -16846, -17189, -17530, -17869, -18204, -18537, -18868, -19195,
    -19519, -19841, -20159, -20475, -20787, -21096, -21403, -21705, -22005, -22301, -22594, -22884,
    -23170, -23452, -23731, -24007, -24279, -24547, -24811, -25072, -25329, -25582, -25832, -26077,
    -26319, -26556, -26790, -27019, -27245, -27466, -27683, -27896, -28105, -28310, -28510, -28706,
    -28898, -29085, -29268, -29447, -29621, -29791, -29956, -30117, -30273, -30424, -30571, -30714,
    -30852, -30985, -31113, -31237, -31356, -31470, -31580, -31685, -31785, -31880, -31971, -32057,
    -32137, -32213, -32285, -32351, -32412, -32469, -32521, -32567, -32609, -32646, -32678, -32705,
    -32728, -32745, -32757, -32765
};

static const short azs_fft_wi[AZS_FFT_SIZE / 2] = {
         0,   -402,   -804,  -1206,  -1608,  -2009,  -2410,  -2811,  -3212,  -3612,  -4011,  -4410,
     -4808,  -5205,  -5602,  -5998,  -6393,  -6786,  -7179,  -7571,  -7962,  -8351,  -8739,  -9126,
     -9512,  -9896, -10278, -10659, -11039, -11417, -11793, -12167, -12539, -12910, -13279, -13645,
    -14010, -14372, -14732, -15090, -15446, -15800, -16151, -16499, -16846, -17189, -17530, -17869,
    -18204, -18537, -18868, -19195, -19519, -19841, -20159, -20475, -20787, -21096, -21403, -21705,
    -22005, -22301, -22594, -22884, -23170, -23452, -23731, -24007, -24279, -24547, -24811, -25072,
    -25329, -25582, -25832, -26077, -26319, -26556, -26790, -27019, -27245, -27466, -27683, -27896,
    -28105, -28310, -28510, -28706, -28898, -29085, -29268, -29447, -29621, -29791, -29956, -30117,
    -30273, -30424, -30571, -30714, -30852, -30985, -31113, -31237, -31356, -31470, -31580, -31685,
    -31785, -31880, -31971, -32057, -32137, -32213, -32285, -32351, -32412, -32469, -32521, -32567,
    -32609, -32646, -32678, -32705, -32728, -32745, -32757, -32765, -32767, -32765, -32757, -32745,
    -32728, -32705, -32678, -32646, -32609, -32567, -32521, -32469, -32412, -32351, -32285, -32213,
    -32137, -32057, -31971, -31880, -31785, -31685, -31580, -31470, -31356, -31237, -31113, -30985,
    -30852, -30714, -30571, -30424, -30273, -30117, -29956, -29791, -29621, -29447, -29268, -29085,
    -28898, -28706, -28510, -28310, -28105, -27896, -27683, -27466, -27245, -27019, -26790, -26556,
    -26319, -26077, -25832, -25582, -25329, -25072, -24811, -24547, -24279, -24007, -23731, -23452,
    -23170, -22884, -22594, -22301, -22005, -21705, -21403, -21096, -20787, -20475, -20159, -19841,
    -19519, -19195, -18868, -18537, -18204, -17869, -17530, -17189, -16846, -16499, -16151, -15800,
    -15446, -15090, -14732, -14372, -14010, -13645, -13279, -12910, -12539, -12167, -11793, -11417,
    -11039, -10659, -10278,  -9896,  -9512,  -9126,  -8739,  -8351,  -7962,  -7571,  -7179,  -6786,
     -6393,  -5998,  -5602,  -5205,  -4808,  -4410,  -4011,  -3612,  -3212,  -2811,  -2410,  -2009,
     -1608,  -1206,   -804,   -402
};

static const unsigned short azs_mel_bin_start[AZS_N_MELS] = {
        3,     5,     6,     8,    10,    11,    13,    15,    18,    20,    23,    25,    28,    31,    34,    37,
       41,    45,    49,    53,    57,    62,    67,    72,    78,    84,    90,    97,   104,   111,   119,   127,
      136,   146,   155,   166,   177,   189,   202,   215
};

static const unsigned short azs_mel_bin_len[AZS_N_MELS] = {
        3,     3,     4,     3,     3,     4,     5,     5,     5,     5,     5,     6,     6,     6,     7,     8,
        8,     8,     8,     9,    10,    10,    11,    12,    12,    13,    14,    14,    15,    16,    17,    19,
       19,    20,    22,    23,    24,    26,    27,    29
};

static const unsigned short azs_mel_w_off[AZS_N_MELS] = {
        0,     3,     6,    10,    13,    16,    20,    25,    30,    35,    40,    45,    51,    57,    63,    70,
       78,    86,    94,   102,   111,   121,   131,   142,   154,   166,   179,   193,   207,   222,   238,   255,
      274,   293,   313,   335,   358,   382,   408,   435
};

static const unsigned short azs_mel_w[464] = {
     5867, 19200,  7701, 12967, 16288,  3512,  4559, 16305, 11495,   408,  7194, 17115,
     8459,  8842, 16296,  7630,   797,  9033, 15356,  7582,   847,  7939, 14688,  7994,
     1300,   161,  6653, 13146,  9468,  3340,  4763, 10674, 11357,  5777,   197,  2266,
     7245, 12225,  7866,  3166,  4460,  9083, 10772,  6408,  2044,  1333,  5415,  9498,
     9361,  5507,  1654,  1929,  5559,  9188,  8790,  5364,  1938,  1859,  5116,  8374,
     8881,  5806,  2732,  1237,  4084,  6931,  9160,  6473,  3785,  1098,   289,  2884,
     5479,  8073,  7685,  5235,  2786,   337,  1349,  3631,  5913,  8194,  6651,  4497,
     2343,   190,  1750,  3780,  5810,  7840,  6271,  4355,  2439,   523,  1662,  3485,
     5307,  7130,  6377,  4656,  2936,  1215,  1176,  2794,  4413,  6031,  6726,  5198,
     3671,  2143,   616,   424,  1868,  3312,  4755,  6199,  5968,  4605,  3242,  1879,
      516,   767,  2053,  3338,  4624,  5909,  5642,  4429,  3215,  2002,   788,   712,
     1858,  3004,  4151,  5297,  5661,  4581,  3499,  2417,  1335,   253,   358,  1378,
     2399,  3420,  4440,  5460,  4961,  3997,  3034,  2070,  1107,   144,   695,  1603,
     2510,  3418,  4325,  5232,  4639,  3782,  2926,  2069,  1213,   356,   692,  1506,
     2319,  3132,  3946,  4759,  4648,  3880,  3113,  2345,  1577,   809,    42,   421,
     1141,  1862,  2582,  3302,  4023,  4743,  4139,  3459,  2779,  2099,  1419,   739,
       59,   608,  1250,  1893,  2535,  3178,  3821,  4463,  3965,  3359,  2752,  2146,
     1539,   933,   326,   524,  1098,  1672,  2247,  2821,  3395,  3969,  4027,  3485,
     2943,  2401,  1859,  1317,   775,   233,   236,   748,  1259,  1770,  2281,  2792,
     3303,  3814,  3759,  3277,  2794,  2312,  1829,  1347,   864,   382,   259,   714,
     1169,  1623,  2078,  2533,  2988,  3442,  3712,  3284,  2854,  2425,  1996,  1567,
     1137,   708,   279,    85,   491,   897,  1303,  1710,  2116,  2522,  2928,  3334,
     3464,  3080,  2697,  2313,  1930,  1546,  1163,   780,   396,    13,   127,   488,
      849,  1210,  1571,  1932,  2293,  2654,  3015,  3374,  3058,  2717,  2377,  2036,
     1695,  1354,  1013,   673,   332,   311,   633,   954,  1276,  1598,  1920,  2241,
     2563,  2885,  3189,  2886,  2583,  2279,  1975,  1672,  1368,  1064,   761,   457,
      153,     8,   295,   582,   869,  1157,  1444,  1731,  2018,  2306,  2593,  2880,
     2890,  2620,  2349,  2077,  1806,  1535,  1264,   993,   722,   450,   179,   127,
      382,   638,   894,  1149,  1405,  1660,  1916,  2172,  2427,  2683,  2769,  2529,
     2288,  2046,  1805,  1564,  1322,  1081,   840,   598,   357,   116,    77,   305,
      533,   761,   989,  1217,  1446,  1674,  1902,  2130,  2358,  2586,  2583,  2368,
     2153,  1937,  1722,  1507,  1292,  1076,   861,   646,   430,   215,   106,   308,
      511,   714,   916,  1119,  1322,  1525,  1727,  1930,  2133,  2336,  2538,  2347,
     2156,  1964,  1773,  1581,  1390,  1199,  1007,   816,   625,   433,   242,    50,
      181,   362,   543,   724,   905,  1086,  1267,  1448,  1629,  1810,  1991,  2172,
     2351,  2275,  2104,  1933,  1762,  1591,  1420,  1250,  1079,   908,   737,   566,
      395,   225,    54,   119,   280,   441,   602,   764,   925,  1086,  1247,  1408,
     1570,  1731,  1892,  2053,  2214,  2161,  2009,  1857,  1704,  1552,  1400,  1248,
     1096,   944,   791,   639,   487,   335,   183,    30
};

static const unsigned char azs_log2_frac_q8[64] = {
        0,     6,    11,    17,    22,    28,    33,    38,    44,    49,    54,    59,    63,    68,    73,    78,
       82,    87,    92,    96,   100,   105,   109,   113,   118,   122,   126,   130,   134,   138,   142,   146,
      150,   154,   157,   161,   165,   169,   172,   176,   179,   183,   186,   190,   193,   197,   200,   203,
      207,   210,   213,   216,   220,   223,   226,   229,   232,   235,   238,   241,   244,   247,   250,   253
};

/* -------------------------------------------------------------------------
 * 100% Deterministic Integer Q15/Q31 Mel Spectrogram Frontend
 * ------------------------------------------------------------------------- */
static inline int azs_log2_q8(azs_u32 e) {
    int lz, msb;
    azs_u32 norm, idx;
    if (e < 1u) e = 1u;
    lz = azs_clz32(e);
    msb = 31 - lz;
    norm = e << lz;
    idx = (norm >> 25) & 63u;
    return (msb << 8) + (int)azs_log2_frac_q8[idx];
}

void azera_stt_pcm_to_mel_i8(const AZERA_STT_CTX *ctx,
                             const short pcm400[AZS_WIN_SAMPLES],
                             signed char mel_i8_out[AZS_N_MELS],
                             int *log2_q8_out) {
    azs_i32 re[AZS_FFT_SIZE];
    azs_i32 im[AZS_FFT_SIZE];
    azs_u32 pwr[AZS_FFT_BINS];
    int n, stage, base, j, k, m;

    /* 1. Periodic Q15 Hann window + bit-reversed scatter + zero-pad [400..511] */
    for (n = 0; n < AZS_WIN_SAMPLES; n++) {
        azs_u32 br = azs_bitrev512[n];
        re[br] = ((azs_i32)pcm400[n] * (azs_i32)azs_hann_q15[n] + 16384) >> 15;
        im[br] = 0;
    }
    for (n = AZS_WIN_SAMPLES; n < AZS_FFT_SIZE; n++) {
        azs_u32 br = azs_bitrev512[n];
        re[br] = 0;
        im[br] = 0;
    }

    /* 2. 9-stage Q15 radix-2 DIT FFT with exact 1/2 scaling per stage */
    for (stage = 0; stage < 9; stage++) {
        int half = 1 << stage;
        int len = half << 1;
        int step = 256 >> stage;
        for (base = 0; base < AZS_FFT_SIZE; base += len) {
            for (j = 0; j < half; j++) {
                int tw = j * step;
                azs_i32 wr = (azs_i32)azs_fft_wr[tw];
                azs_i32 wi = (azs_i32)azs_fft_wi[tw];
                int ia = base + j;
                int ib = ia + half;
                azs_i32 ar = re[ia], ai = im[ia];
                azs_i32 br = re[ib], bi = im[ib];
                azs_i32 tr = (br * wr - bi * wi + 16384) >> 15;
                azs_i32 ti = (br * wi + bi * wr + 16384) >> 15;
                re[ia] = (ar + tr) >> 1;
                im[ia] = (ai + ti) >> 1;
                re[ib] = (ar - tr) >> 1;
                im[ib] = (ai - ti) >> 1;
            }
        }
    }

    /* 3. 257 power bins (guaranteed <= 2*32767^2 <= INT32_MAX) */
    for (k = 0; k < AZS_FFT_BINS; k++) {
        azs_i32 rk = re[k], ik = im[k];
        pwr[k] = (azs_u32)(rk * rk + ik * ik);
    }

    /* 4. 40-bin Q15 triangular Mel filterbank -> fixed-point log2_q8 -> INT8 */
    for (m = 0; m < AZS_N_MELS; m++) {
        int st = (int)azs_mel_bin_start[m];
        int ln = (int)azs_mel_bin_len[m];
        int off = (int)azs_mel_w_off[m];
        azs_u64 acc = 0;
        azs_u32 mel_e;
        int l2;
        for (j = 0; j < ln; j++) {
            acc += (azs_u64)pwr[st + j] * (azs_u64)azs_mel_w[off + j];
        }
        mel_e = (azs_u32)(acc >> 15);
        l2 = azs_log2_q8(mel_e);
        if (log2_q8_out) log2_q8_out[m] = l2;
        if (mel_i8_out) {
            if (ctx && ctx->model) {
                azs_i32 q_mul = azs_rdi32(ctx->model + 0x20u + (azs_u32)m * 4u);
                azs_i32 q_add = azs_rdi32(ctx->model + 0xC0u + (azs_u32)m * 4u);
                azs_i64 q64 = ((azs_i64)l2 * (azs_i64)q_mul + (azs_i64)q_add + 32768LL) >> 16;
                if (q64 < -128LL) q64 = -128LL;
                if (q64 > 127LL) q64 = 127LL;
                mel_i8_out[m] = (azs_i8)q64;
            } else {
                mel_i8_out[m] = 0;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Lean-4-Verified SMMULR + INT8 Requantization & ARMv7 SMLAD Microkernels
 * ------------------------------------------------------------------------- */
static inline azs_i32 azs_smmulr(azs_i32 a, azs_i32 b) {
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    azs_i32 res;
    __asm__("smmulr %0, %1, %2" : "=r"(res) : "r"(a), "r"(b));
    return res;
#else
    azs_i64 p = (azs_i64)a * (azs_i64)b + 0x80000000LL;
    return (azs_i32)(p >> 32);
#endif
}

static inline azs_i8 azs_requant_i8(azs_i32 acc, azs_i32 mult, int shift,
                                    int out_zp, int act_type, int act_max_q) {
    azs_i32 v = azs_smmulr(acc, mult);
    if (shift > 0) {
        if (shift > 31) v = 0;
        else v = (azs_i32)(((azs_i64)v + (1LL << (shift - 1))) >> shift);
    } else if (shift < 0) {
        int ls = -shift;
        if (ls > 20) ls = 20;
        if (v > 256) v = 256;
        else if (v < -256) v = -256;
        v = v * (1 << ls);
    }
    v += out_zp;
    if (act_type == AZS_ACT_RELU6) {
        if (v < out_zp) v = out_zp;
        if (v > act_max_q) v = act_max_q;
    }
    if (v < -128) v = -128;
    if (v > 127) v = 127;
    return (azs_i8)v;
}

#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
static void azs_dot_2t_4oc_acc_u32(const azs_u32 *a0_32, const azs_u32 *a1_32,
                                   const azs_u32 *w0, const azs_u32 *w1,
                                   const azs_u32 *w2, const azs_u32 *w3,
                                   int n4,
                                   azs_i32 *out0, azs_i32 *out1) {
    azs_i32 p0c0 = out0[0], p0c1 = out0[1], p0c2 = out0[2], p0c3 = out0[3];
    azs_i32 p1c0 = out1[0], p1c1 = out1[1], p1c2 = out1[2], p1c3 = out1[3];
    int k;
    for (k = 0; k < n4; k++) {
        azs_u32 a0 = a0_32[k], a1 = a1_32[k];
        azs_u32 a0e, a0o, a1e, a1o, we, wo, w;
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

static void azs_dot_4oc_acc_u32(const azs_u32 *a32,
                                const azs_u32 *w0, const azs_u32 *w1,
                                const azs_u32 *w2, const azs_u32 *w3,
                                int n4, azs_i32 *out) {
    azs_i32 acc0 = out[0], acc1 = out[1], acc2 = out[2], acc3 = out[3];
    int k;
    for (k = 0; k < n4; k++) {
        azs_u32 a4 = a32[k], ae, ao, we, wo, w;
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
    out[0] = acc0; out[1] = acc1; out[2] = acc2; out[3] = acc3;
}

static inline azs_i32 azs_dot_1oc_acc_u32(const azs_u32 *a32, const azs_u32 *w32,
                                          int n4, azs_i32 acc) {
    int k;
    for (k = 0; k < n4; k++) {
        azs_u32 a4 = a32[k], w4 = w32[k], ae, ao, we, wo;
        __asm__("sxtb16 %0, %1" : "=r"(ae) : "r"(a4));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(ao) : "r"(a4));
        __asm__("sxtb16 %0, %1" : "=r"(we) : "r"(w4));
        __asm__("sxtb16 %0, %1, ror #8" : "=r"(wo) : "r"(w4));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc) : "r"(ae), "r"(we));
        __asm__("smlad %0, %1, %2, %0" : "+r"(acc) : "r"(ao), "r"(wo));
    }
    return acc;
}
#endif

static void azs_dot_2t_4oc_acc_i8(const azs_i8 *a0, const azs_i8 *a1,
                                  const azs_i8 *w0, const azs_i8 *w1,
                                  const azs_i8 *w2, const azs_i8 *w3,
                                  int ic, azs_i32 *out0, azs_i32 *out1) {
    azs_i32 p0c0 = out0[0], p0c1 = out0[1], p0c2 = out0[2], p0c3 = out0[3];
    azs_i32 p1c0 = out1[0], p1c1 = out1[1], p1c2 = out1[2], p1c3 = out1[3];
    int k;
    for (k = 0; k < ic; k++) {
        azs_i32 v0 = (azs_i32)a0[k], v1 = (azs_i32)a1[k];
        azs_i32 k0 = (azs_i32)w0[k], k1 = (azs_i32)w1[k];
        azs_i32 k2 = (azs_i32)w2[k], k3 = (azs_i32)w3[k];
        p0c0 += v0 * k0; p1c0 += v1 * k0;
        p0c1 += v0 * k1; p1c1 += v1 * k1;
        p0c2 += v0 * k2; p1c2 += v1 * k2;
        p0c3 += v0 * k3; p1c3 += v1 * k3;
    }
    out0[0] = p0c0; out0[1] = p0c1; out0[2] = p0c2; out0[3] = p0c3;
    out1[0] = p1c0; out1[1] = p1c1; out1[2] = p1c2; out1[3] = p1c3;
}

static void azs_dot_4oc_acc_i8(const azs_i8 *a,
                               const azs_i8 *w0, const azs_i8 *w1,
                               const azs_i8 *w2, const azs_i8 *w3,
                               int ic, azs_i32 *out) {
    azs_i32 c0 = out[0], c1 = out[1], c2 = out[2], c3 = out[3];
    int k;
    for (k = 0; k < ic; k++) {
        azs_i32 va = (azs_i32)a[k];
        c0 += va * (azs_i32)w0[k];
        c1 += va * (azs_i32)w1[k];
        c2 += va * (azs_i32)w2[k];
        c3 += va * (azs_i32)w3[k];
    }
    out[0] = c0; out[1] = c1; out[2] = c2; out[3] = c3;
}

/* -------------------------------------------------------------------------
 * Causal History Ring Buffer Helpers (Zero Division / Zero Modulo)
 * ------------------------------------------------------------------------- */
static inline const azs_i8 *azs_causal_frame(const azs_i8 *inp,
                                             const azs_i8 *ring,
                                             azs_u32 ring_head,
                                             azs_u32 ring_cap,
                                             int ch, int t_src) {
    if (t_src >= 0) {
        return inp + t_src * ch;
    } else {
        /* t_src in [-ring_cap, -1]; oldest is ring_head (t_src == -ring_cap) */
        azs_u32 idx = ring_head + (azs_u32)((int)ring_cap + t_src);
        if (idx >= ring_cap) idx -= ring_cap;
        return ring + (int)idx * ch;
    }
}

static void azs_ring_push(azs_i8 *ring, azs_u32 *ring_head_io,
                          azs_u32 ring_cap, int ch,
                          const azs_i8 *inp, int t_in) {
    azs_u32 head = *ring_head_io;
    if (ring_cap == 0u || !ring || t_in <= 0) return;
    if ((azs_u32)t_in >= ring_cap) {
        azs_copy_i8(ring, inp + (t_in - (int)ring_cap) * ch, (int)ring_cap * ch);
        head = 0u;
    } else {
        int u;
        for (u = 0; u < t_in; u++) {
            azs_copy_i8(ring + (int)head * ch, inp + u * ch, ch);
            head++;
            if (head >= ring_cap) head = 0u;
        }
    }
    *ring_head_io = head;
}

/* -------------------------------------------------------------------------
 * Pure Static-INT8 Causal Layer Operators
 * ------------------------------------------------------------------------- */
static void azs_op_conv1d(const azs_i8 *inp, azs_i8 *out,
                          azs_i8 *ring, azs_u32 *ring_head_io,
                          int t_in, int ic, int oc, int kernel, int stride,
                          int out_zp, int act_type, int act_max_q,
                          const azs_i8 *w_base, const azs_u8 *b_bytes,
                          const azs_u8 *m_bytes, const azs_i8 *s_bytes) {
    int t_out = (stride == 2) ? (t_in >> 1) : t_in;
    azs_u32 rcap = (kernel > 1) ? (azs_u32)(kernel - 1) : 0u;
    azs_u32 rhead = ring_head_io ? *ring_head_io : 0u;
    int w_oc_stride = kernel * ic;
    int c, ot, j;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
    int n4 = ic >> 2;
    int fast_u32 = (((ic & 3) == 0) &&
                    ((((unsigned long)(__UINTPTR_TYPE__)w_base |
                       (unsigned long)(__UINTPTR_TYPE__)inp |
                       (unsigned long)(__UINTPTR_TYPE__)ring) & 3u) == 0u));
#endif

    for (c = 0; c + 3 < oc; c += 4) {
        const azs_i8 *w0 = w_base + (c + 0) * w_oc_stride;
        const azs_i8 *w1 = w_base + (c + 1) * w_oc_stride;
        const azs_i8 *w2 = w_base + (c + 2) * w_oc_stride;
        const azs_i8 *w3 = w_base + (c + 3) * w_oc_stride;
        azs_i32 b0 = azs_rdi32(b_bytes + (azs_u32)(c + 0) * 4u);
        azs_i32 b1 = azs_rdi32(b_bytes + (azs_u32)(c + 1) * 4u);
        azs_i32 b2 = azs_rdi32(b_bytes + (azs_u32)(c + 2) * 4u);
        azs_i32 b3 = azs_rdi32(b_bytes + (azs_u32)(c + 3) * 4u);
        azs_i32 m0 = azs_rdi32(m_bytes + (azs_u32)(c + 0) * 4u);
        azs_i32 m1 = azs_rdi32(m_bytes + (azs_u32)(c + 1) * 4u);
        azs_i32 m2 = azs_rdi32(m_bytes + (azs_u32)(c + 2) * 4u);
        azs_i32 m3 = azs_rdi32(m_bytes + (azs_u32)(c + 3) * 4u);
        int s0 = (int)s_bytes[c + 0], s1 = (int)s_bytes[c + 1];
        int s2 = (int)s_bytes[c + 2], s3 = (int)s_bytes[c + 3];

        for (ot = 0; ot + 1 < t_out; ot += 2) {
            azs_i32 r0[4], r1[4];
            int t0 = (stride == 2) ? (ot << 1) : ot;
            int t1 = (stride == 2) ? ((ot + 1) << 1) : (ot + 1);
            azs_i8 *op0 = out + ot * oc + c;
            azs_i8 *op1 = out + (ot + 1) * oc + c;
            r0[0] = b0; r0[1] = b1; r0[2] = b2; r0[3] = b3;
            r1[0] = b0; r1[1] = b1; r1[2] = b2; r1[3] = b3;

            for (j = 0; j < kernel; j++) {
                int off_t = (kernel - 1) - j;
                const azs_i8 *a0 = (kernel == 1)
                    ? (inp + t0 * ic)
                    : azs_causal_frame(inp, ring, rhead, rcap, ic, t0 - off_t);
                const azs_i8 *a1 = (kernel == 1)
                    ? (inp + t1 * ic)
                    : azs_causal_frame(inp, ring, rhead, rcap, ic, t1 - off_t);
                int woff = j * ic;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                if (fast_u32) {
                    azs_dot_2t_4oc_acc_u32((const azs_u32 *)a0, (const azs_u32 *)a1,
                                           (const azs_u32 *)(w0 + woff),
                                           (const azs_u32 *)(w1 + woff),
                                           (const azs_u32 *)(w2 + woff),
                                           (const azs_u32 *)(w3 + woff),
                                           n4, r0, r1);
                } else {
                    azs_dot_2t_4oc_acc_i8(a0, a1, w0 + woff, w1 + woff,
                                          w2 + woff, w3 + woff, ic, r0, r1);
                }
#else
                azs_dot_2t_4oc_acc_i8(a0, a1, w0 + woff, w1 + woff,
                                      w2 + woff, w3 + woff, ic, r0, r1);
#endif
            }
            op0[0] = azs_requant_i8(r0[0], m0, s0, out_zp, act_type, act_max_q);
            op0[1] = azs_requant_i8(r0[1], m1, s1, out_zp, act_type, act_max_q);
            op0[2] = azs_requant_i8(r0[2], m2, s2, out_zp, act_type, act_max_q);
            op0[3] = azs_requant_i8(r0[3], m3, s3, out_zp, act_type, act_max_q);
            op1[0] = azs_requant_i8(r1[0], m0, s0, out_zp, act_type, act_max_q);
            op1[1] = azs_requant_i8(r1[1], m1, s1, out_zp, act_type, act_max_q);
            op1[2] = azs_requant_i8(r1[2], m2, s2, out_zp, act_type, act_max_q);
            op1[3] = azs_requant_i8(r1[3], m3, s3, out_zp, act_type, act_max_q);
        }

        if (ot < t_out) {
            azs_i32 r0[4];
            int t0 = (stride == 2) ? (ot << 1) : ot;
            azs_i8 *op0 = out + ot * oc + c;
            r0[0] = b0; r0[1] = b1; r0[2] = b2; r0[3] = b3;
            for (j = 0; j < kernel; j++) {
                int off_t = (kernel - 1) - j;
                const azs_i8 *a0 = (kernel == 1)
                    ? (inp + t0 * ic)
                    : azs_causal_frame(inp, ring, rhead, rcap, ic, t0 - off_t);
                int woff = j * ic;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                if (fast_u32) {
                    azs_dot_4oc_acc_u32((const azs_u32 *)a0,
                                        (const azs_u32 *)(w0 + woff),
                                        (const azs_u32 *)(w1 + woff),
                                        (const azs_u32 *)(w2 + woff),
                                        (const azs_u32 *)(w3 + woff),
                                        n4, r0);
                } else {
                    azs_dot_4oc_acc_i8(a0, w0 + woff, w1 + woff,
                                       w2 + woff, w3 + woff, ic, r0);
                }
#else
                azs_dot_4oc_acc_i8(a0, w0 + woff, w1 + woff,
                                   w2 + woff, w3 + woff, ic, r0);
#endif
            }
            op0[0] = azs_requant_i8(r0[0], m0, s0, out_zp, act_type, act_max_q);
            op0[1] = azs_requant_i8(r0[1], m1, s1, out_zp, act_type, act_max_q);
            op0[2] = azs_requant_i8(r0[2], m2, s2, out_zp, act_type, act_max_q);
            op0[3] = azs_requant_i8(r0[3], m3, s3, out_zp, act_type, act_max_q);
        }
    }

    /* Clean tail for oc % 4 != 0 */
    for (; c < oc; c++) {
        const azs_i8 *wc = w_base + c * w_oc_stride;
        azs_i32 bc = azs_rdi32(b_bytes + (azs_u32)c * 4u);
        azs_i32 mc = azs_rdi32(m_bytes + (azs_u32)c * 4u);
        int sc = (int)s_bytes[c];
        for (ot = 0; ot < t_out; ot++) {
            azs_i32 acc = bc;
            int t0 = (stride == 2) ? (ot << 1) : ot;
            for (j = 0; j < kernel; j++) {
                int off_t = (kernel - 1) - j;
                const azs_i8 *a0 = (kernel == 1)
                    ? (inp + t0 * ic)
                    : azs_causal_frame(inp, ring, rhead, rcap, ic, t0 - off_t);
                const azs_i8 *wj = wc + j * ic;
#if defined(__ARM_ARCH_7A__) || defined(__ARM_FEATURE_DSP)
                if (fast_u32) {
                    acc = azs_dot_1oc_acc_u32((const azs_u32 *)a0, (const azs_u32 *)wj, n4, acc);
                } else {
                    int k;
                    for (k = 0; k < ic; k++) acc += (azs_i32)a0[k] * (azs_i32)wj[k];
                }
#else
                int k;
                for (k = 0; k < ic; k++) acc += (azs_i32)a0[k] * (azs_i32)wj[k];
#endif
            }
            out[ot * oc + c] = azs_requant_i8(acc, mc, sc, out_zp, act_type, act_max_q);
        }
    }

    if (rcap > 0u && ring_head_io) {
        azs_ring_push(ring, ring_head_io, rcap, ic, inp, t_in);
    }
}

static void azs_op_dwconv1d(const azs_i8 *inp, azs_i8 *out,
                            azs_i8 *ring, azs_u32 *ring_head_io,
                            int t_in, int ch, int kernel, int stride,
                            int out_zp, int act_type, int act_max_q,
                            const azs_i8 *w_base, const azs_u8 *b_bytes,
                            const azs_u8 *m_bytes, const azs_i8 *s_bytes) {
    int t_out = (stride == 2) ? (t_in >> 1) : t_in;
    azs_u32 rcap = (kernel > 1) ? (azs_u32)(kernel - 1) : 0u;
    azs_u32 rhead = ring_head_io ? *ring_head_io : 0u;
    const azs_i8 *taps[AZS_MAX_KERNEL];
    int ot, c, j;

    for (ot = 0; ot < t_out; ot++) {
        int t0 = (stride == 2) ? (ot << 1) : ot;
        azs_i8 *op = out + ot * ch;
        for (j = 0; j < kernel; j++) {
            int off_t = (kernel - 1) - j;
            taps[j] = (kernel == 1)
                ? (inp + t0 * ch)
                : azs_causal_frame(inp, ring, rhead, rcap, ch, t0 - off_t);
        }
        for (c = 0; c < ch; c++) {
            const azs_i8 *wc = w_base + c * kernel;
            azs_i32 acc = azs_rdi32(b_bytes + (azs_u32)c * 4u);
            azs_i32 mc = azs_rdi32(m_bytes + (azs_u32)c * 4u);
            int sc = (int)s_bytes[c];
            for (j = 0; j < kernel; j++) {
                acc += (azs_i32)taps[j][c] * (azs_i32)wc[j];
            }
            op[c] = azs_requant_i8(acc, mc, sc, out_zp, act_type, act_max_q);
        }
    }

    if (rcap > 0u && ring_head_io) {
        azs_ring_push(ring, ring_head_io, rcap, ch, inp, t_in);
    }
}

static void azs_op_add(const azs_i8 *a, const azs_i8 *b, azs_i8 *out,
                       int n, int in_zp, int in2_zp, int out_zp,
                       int act_type, int act_max_q,
                       azs_i32 add_m1, azs_i32 add_m2) {
    int i;
    for (i = 0; i < n; i++) {
        azs_i32 da = (azs_i32)a[i] - in_zp;
        azs_i32 db = (azs_i32)b[i] - in2_zp;
        azs_i32 v = ((da * add_m1 + db * add_m2 + 8192) >> 14) + out_zp;
        if (act_type == AZS_ACT_RELU6) {
            if (v < out_zp) v = out_zp;
            if (v > act_max_q) v = act_max_q;
        }
        if (v < -128) v = -128;
        if (v > 127) v = 127;
        out[i] = (azs_i8)v;
    }
}

/* -------------------------------------------------------------------------
 * Model Validation & Scratch Allocation
 * ------------------------------------------------------------------------- */
static inline int azs_range_ok(azs_u32 off, azs_u32 len, azs_u32 limit) {
    return (off <= limit) && (len <= limit - off);
}

static int azs_validate_and_size(const azs_u8 *m, azs_u32 sz, azs_u32 *scratch_out) {
    azs_u32 version, n_mels, num_ops, num_slots, vocab_size, subsample, max_chunk_t, out_slot;
    azs_u32 slot_off, op_off, vocab_off, vocab_bytes, weight_off, weight_bytes;
    azs_u32 slot_ch[AZS_MAX_SLOTS];
    azs_u32 slot_tdiv[AZS_MAX_SLOTS];
    azs_u32 s, i, total = 0u;
    azs_u32 v_hdr, prev_voff, v_area;

    if (!m || sz < AZS1_HDR_BYTES) return 0;
    if (m[0] != (azs_u8)AZS1_MAGIC0 || m[1] != (azs_u8)AZS1_MAGIC1 ||
        m[2] != (azs_u8)AZS1_MAGIC2 || m[3] != (azs_u8)AZS1_MAGIC3) return 0;

    version      = azs_rd32(m + 0x04u);
    n_mels       = azs_rd32(m + 0x08u);
    num_ops      = azs_rd32(m + 0x0Cu);
    num_slots    = azs_rd32(m + 0x10u);
    vocab_size   = azs_rd32(m + 0x14u);
    subsample    = azs_rd32(m + 0x18u);
    max_chunk_t  = azs_rd32(m + 0x1Cu);
    out_slot     = azs_rd32(m + 0x160u);
    slot_off     = azs_rd32(m + 0x164u);
    op_off       = azs_rd32(m + 0x168u);
    vocab_off    = azs_rd32(m + 0x16Cu);
    vocab_bytes  = azs_rd32(m + 0x170u);
    weight_off   = azs_rd32(m + 0x174u);
    weight_bytes = azs_rd32(m + 0x178u);

    if (version != AZS1_VERSION) return 0;
    if (n_mels != (azs_u32)AZS_N_MELS) return 0;
    if (num_ops < 1u || num_ops > (azs_u32)AZS_MAX_OPS) return 0;
    if (num_slots < 1u || num_slots > (azs_u32)AZS_MAX_SLOTS) return 0;
    if (vocab_size < 2u || vocab_size > (azs_u32)AZS_MAX_VOCAB) return 0;
    if (subsample != 1u && subsample != 2u && subsample != 4u) return 0;
    if (max_chunk_t < subsample || max_chunk_t > (azs_u32)AZS_MAX_CHUNK_T) return 0;
    if ((max_chunk_t & (subsample - 1u)) != 0u) return 0;
    if (out_slot >= num_slots) return 0;

    if (!azs_range_ok(slot_off, num_slots * 8u, sz)) return 0;
    if (!azs_range_ok(op_off, num_ops * AZS1_OP_REC_BYTES, sz)) return 0;
    v_hdr = (vocab_size + 1u) * 2u;
    if (vocab_bytes < v_hdr || !azs_range_ok(vocab_off, vocab_bytes, sz)) return 0;
    if (!azs_range_ok(weight_off, weight_bytes, sz)) return 0;

    /* Validate vocab offset monotonicity */
    v_area = vocab_bytes - v_hdr;
    prev_voff = azs_rd16(m + vocab_off);
    if (prev_voff > v_area) return 0;
    for (i = 1u; i <= vocab_size; i++) {
        azs_u32 cur = azs_rd16(m + vocab_off + i * 2u);
        if (cur < prev_voff || cur > v_area) return 0;
        prev_voff = cur;
    }

    /* Validate slot descriptors and accumulate scratch bytes */
    for (s = 0u; s < num_slots; s++) {
        azs_u32 ch = azs_rd32(m + slot_off + s * 8u);
        azs_u32 td = azs_rd32(m + slot_off + s * 8u + 4u);
        azs_u32 t_slot;
        if (ch < 1u || ch > 8192u) return 0;
        if (td != 1u && td != 2u && td != 4u) return 0;
        if ((max_chunk_t & (td - 1u)) != 0u) return 0;
        slot_ch[s] = ch;
        slot_tdiv[s] = td;
        t_slot = max_chunk_t >> azs_tdiv_shift(td);
        total = (total + 15u) & ~15u;
        total += t_slot * ch;
    }
    if (slot_ch[0] != (azs_u32)AZS_N_MELS || slot_tdiv[0] != 1u) return 0;
    if (slot_ch[out_slot] != vocab_size || slot_tdiv[out_slot] != subsample) return 0;

    /* Validate op records and accumulate causal history ring bytes */
    for (i = 0u; i < num_ops; i++) {
        const azs_u8 *op = m + op_off + i * AZS1_OP_REC_BYTES;
        azs_u32 op_type  = op[0x00];
        azs_u32 in_sl    = op[0x01];
        azs_u32 in2_sl   = op[0x02];
        azs_u32 out_sl   = op[0x03];
        azs_u32 in_ch    = azs_rd16(op + 0x04);
        azs_u32 out_ch   = azs_rd16(op + 0x06);
        azs_u32 kernel   = op[0x08];
        azs_u32 stride   = op[0x09];
        azs_u32 act_type = op[0x0A];
        azs_u32 in_tdiv  = op[0x0B];
        azs_u32 w_off    = azs_rd32(op + 0x10);
        azs_u32 b_off    = azs_rd32(op + 0x14);
        azs_u32 m_off    = azs_rd32(op + 0x18);
        azs_u32 s_off    = azs_rd32(op + 0x1C);

        if (in_sl >= num_slots || out_sl >= num_slots) return 0;
        if (act_type != (azs_u32)AZS_ACT_NONE && act_type != (azs_u32)AZS_ACT_RELU6) return 0;
        if (in_tdiv != slot_tdiv[in_sl]) return 0;
        if (in_ch != slot_ch[in_sl] || out_ch != slot_ch[out_sl]) return 0;

        if (op_type == (azs_u32)AZS_OP_CONV1D) {
            azs_u32 w_sz;
            if (kernel < 1u || kernel > AZS_MAX_KERNEL) return 0;
            if (stride != 1u && stride != 2u) return 0;
            if (slot_tdiv[out_sl] != in_tdiv * stride) return 0;
            w_sz = out_ch * kernel * in_ch;
            if (!azs_range_ok(w_off, w_sz, weight_bytes)) return 0;
            if (!azs_range_ok(b_off, out_ch * 4u, weight_bytes)) return 0;
            if (!azs_range_ok(m_off, out_ch * 4u, weight_bytes)) return 0;
            if (!azs_range_ok(s_off, out_ch, weight_bytes)) return 0;
            if (kernel > 1u) {
                total = (total + 15u) & ~15u;
                total += (kernel - 1u) * in_ch;
            }
        } else if (op_type == (azs_u32)AZS_OP_DWCONV1D) {
            azs_u32 w_sz;
            if (kernel < 1u || kernel > AZS_MAX_KERNEL) return 0;
            if (stride != 1u && stride != 2u) return 0;
            if (out_ch != in_ch) return 0;
            if (slot_tdiv[out_sl] != in_tdiv * stride) return 0;
            w_sz = out_ch * kernel;
            if (!azs_range_ok(w_off, w_sz, weight_bytes)) return 0;
            if (!azs_range_ok(b_off, out_ch * 4u, weight_bytes)) return 0;
            if (!azs_range_ok(m_off, out_ch * 4u, weight_bytes)) return 0;
            if (!azs_range_ok(s_off, out_ch, weight_bytes)) return 0;
            if (kernel > 1u) {
                total = (total + 15u) & ~15u;
                total += (kernel - 1u) * in_ch;
            }
        } else if (op_type == (azs_u32)AZS_OP_ADD) {
            if (in2_sl >= num_slots) return 0;
            if (slot_ch[in2_sl] != in_ch || slot_tdiv[in2_sl] != in_tdiv) return 0;
            if (out_ch != in_ch || slot_tdiv[out_sl] != in_tdiv) return 0;
        } else if (op_type == (azs_u32)AZS_OP_LINEAR_CTC) {
            azs_u32 w_sz;
            if (kernel != 1u || stride != 1u) return 0;
            if (slot_tdiv[out_sl] != in_tdiv) return 0;
            w_sz = out_ch * in_ch;
            if (!azs_range_ok(w_off, w_sz, weight_bytes)) return 0;
            if (!azs_range_ok(b_off, out_ch * 4u, weight_bytes)) return 0;
            if (!azs_range_ok(m_off, out_ch * 4u, weight_bytes)) return 0;
            if (!azs_range_ok(s_off, out_ch, weight_bytes)) return 0;
        } else {
            return 0;
        }
    }

    total = ((total + 15u) & ~15u) + 16u; /* +16 bytes alignment slack */
    if (scratch_out) *scratch_out = total;
    return 1;
}

unsigned int azera_stt_scratch_bytes(const unsigned char *model_data, unsigned int model_size) {
    azs_u32 total = 0u;
    if (!azs_validate_and_size(model_data, model_size, &total)) return 0u;
    return total;
}

int azera_stt_init(AZERA_STT_CTX *ctx,
                   const unsigned char *model_data, unsigned int model_size,
                   void *scratch, unsigned int scratch_bytes) {
    azs_u32 req = 0u, s, i, off = 0u;
    __UINTPTR_TYPE__ raw_addr, aligned_addr;
    azs_i8 *base;

    if (!ctx || !scratch) return 0;
    if (!azs_validate_and_size(model_data, model_size, &req)) return 0;
    if (scratch_bytes < req) return 0;

    /* Explicit zero-init of struct fields (zero memset call) */
    ctx->model        = model_data;
    ctx->model_size   = model_size;
    ctx->num_ops      = azs_rd32(model_data + 0x0Cu);
    ctx->num_slots    = azs_rd32(model_data + 0x10u);
    ctx->vocab_size   = azs_rd32(model_data + 0x14u);
    ctx->subsample    = azs_rd32(model_data + 0x18u);
    ctx->max_chunk_t  = azs_rd32(model_data + 0x1Cu);
    ctx->out_slot     = azs_rd32(model_data + 0x160u);
    ctx->slot_off     = azs_rd32(model_data + 0x164u);
    ctx->op_off       = azs_rd32(model_data + 0x168u);
    ctx->vocab_off    = azs_rd32(model_data + 0x16Cu);
    ctx->vocab_bytes  = azs_rd32(model_data + 0x170u);
    ctx->weight_off   = azs_rd32(model_data + 0x174u);
    ctx->weight_bytes = azs_rd32(model_data + 0x178u);

    raw_addr = (__UINTPTR_TYPE__)scratch;
    aligned_addr = (raw_addr + 15u) & ~((__UINTPTR_TYPE__)15u);
    base = (azs_i8 *)aligned_addr;

    for (s = 0u; s < (azs_u32)AZS_MAX_SLOTS; s++) {
        ctx->slot_ptr[s] = 0;
        ctx->slot_ch[s] = 0u;
        ctx->slot_tdiv[s] = 0u;
    }
    for (s = 0u; s < ctx->num_slots; s++) {
        azs_u32 ch = azs_rd32(model_data + ctx->slot_off + s * 8u);
        azs_u32 td = azs_rd32(model_data + ctx->slot_off + s * 8u + 4u);
        azs_u32 t_slot = ctx->max_chunk_t >> azs_tdiv_shift(td);
        off = (off + 15u) & ~15u;
        ctx->slot_ptr[s] = base + off;
        ctx->slot_ch[s] = ch;
        ctx->slot_tdiv[s] = td;
        off += t_slot * ch;
    }

    for (i = 0u; i < (azs_u32)AZS_MAX_OPS; i++) {
        ctx->ring_ptr[i] = 0;
        ctx->ring_cap[i] = 0u;
        ctx->ring_ch[i] = 0u;
        ctx->ring_head[i] = 0u;
    }
    for (i = 0u; i < ctx->num_ops; i++) {
        const azs_u8 *op = model_data + ctx->op_off + i * AZS1_OP_REC_BYTES;
        azs_u32 op_type = op[0x00];
        azs_u32 in_ch   = azs_rd16(op + 0x04);
        azs_u32 kernel  = op[0x08];
        if ((op_type == (azs_u32)AZS_OP_CONV1D || op_type == (azs_u32)AZS_OP_DWCONV1D) &&
            kernel > 1u) {
            azs_u32 rcap = kernel - 1u;
            off = (off + 15u) & ~15u;
            ctx->ring_ptr[i] = base + off;
            ctx->ring_cap[i] = rcap;
            ctx->ring_ch[i] = in_ch;
            ctx->ring_head[i] = 0u;
            off += rcap * in_ch;
        }
    }

    azera_stt_reset(ctx);
    return 1;
}

void azera_stt_reset(AZERA_STT_CTX *ctx) {
    azs_u32 i;
    int k;
    if (!ctx || !ctx->model) return;

    for (i = 0u; i < ctx->num_ops; i++) {
        if (ctx->ring_ptr[i] && ctx->ring_cap[i] > 0u) {
            const azs_u8 *op = ctx->model + ctx->op_off + i * AZS1_OP_REC_BYTES;
            azs_i8 in_zp = (azs_i8)op[0x0C];
            azs_fill_i8(ctx->ring_ptr[i], in_zp, (int)(ctx->ring_cap[i] * ctx->ring_ch[i]));
            ctx->ring_head[i] = 0u;
        }
    }
    for (k = 0; k < AZS_WIN_SAMPLES; k++) ctx->pcm_buf[k] = 0;
    ctx->pcm_fill = 0;
    azs_fill_i8(ctx->mel_chunk, 0, AZS_MAX_CHUNK_T * AZS_N_MELS);
    ctx->mel_fill = 0;
    ctx->ctc_prev_tok = 0;
    ctx->frames_in = 0u;
    ctx->frames_out = 0u;
}

/* -------------------------------------------------------------------------
 * Vocab Lookup & Streaming CTC Forward Execution
 * ------------------------------------------------------------------------- */
int azera_stt_token_utf8(const AZERA_STT_CTX *ctx, int tok_id, const char **ptr_out) {
    const azs_u8 *vtbl;
    azs_u32 hdr_sz, s0, s1;
    if (ptr_out) *ptr_out = 0;
    if (!ctx || !ctx->model || tok_id <= 0 || (azs_u32)tok_id >= ctx->vocab_size) return 0;
    vtbl = ctx->model + ctx->vocab_off;
    hdr_sz = (ctx->vocab_size + 1u) * 2u;
    s0 = azs_rd16(vtbl + (azs_u32)tok_id * 2u);
    s1 = azs_rd16(vtbl + ((azs_u32)tok_id + 1u) * 2u);
    if (s1 < s0 || hdr_sz + s1 > ctx->vocab_bytes) return 0;
    if (ptr_out) *ptr_out = (const char *)(vtbl + hdr_sz + s0);
    return (int)(s1 - s0);
}

static int azs_run_mel_chunk_ex(AZERA_STT_CTX *ctx,
                                const signed char *mel_i8, int n_frames,
                                signed char *logits_out,
                                char *out_utf8, int out_cap,
                                int *utf8_written_out) {
    const azs_u8 *wblob;
    azs_u32 i;
    int t_out, t, v, written = 0;
    const azs_i8 *final_logits;

    if (utf8_written_out) *utf8_written_out = 0;
    if (out_utf8 && out_cap > 0) out_utf8[0] = '\0';
    if (!ctx || !ctx->model || !mel_i8) return -1;
    if (n_frames <= 0 || (azs_u32)n_frames > ctx->max_chunk_t) return -1;
    if (((azs_u32)n_frames & (ctx->subsample - 1u)) != 0u) return -1;

    /* Copy Mel input frames into slot 0 */
    azs_copy_i8(ctx->slot_ptr[0], mel_i8, n_frames * AZS_N_MELS);

    wblob = ctx->model + ctx->weight_off;
    for (i = 0u; i < ctx->num_ops; i++) {
        const azs_u8 *op = ctx->model + ctx->op_off + i * AZS1_OP_REC_BYTES;
        azs_u32 op_type  = op[0x00];
        azs_u32 in_sl    = op[0x01];
        azs_u32 in2_sl   = op[0x02];
        azs_u32 out_sl   = op[0x03];
        int in_ch        = (int)azs_rd16(op + 0x04);
        int out_ch       = (int)azs_rd16(op + 0x06);
        int kernel       = (int)op[0x08];
        int stride       = (int)op[0x09];
        int act_type     = (int)op[0x0A];
        azs_u32 in_tdiv  = op[0x0B];
        int in_zp        = (int)(azs_i8)op[0x0C];
        int in2_zp       = (int)(azs_i8)op[0x0D];
        int out_zp       = (int)(azs_i8)op[0x0E];
        int act_max_q    = (int)(azs_i8)op[0x0F];
        azs_u32 w_off    = azs_rd32(op + 0x10);
        azs_u32 b_off    = azs_rd32(op + 0x14);
        azs_u32 m_off    = azs_rd32(op + 0x18);
        azs_u32 s_off    = azs_rd32(op + 0x1C);
        int t_in         = n_frames >> azs_tdiv_shift(in_tdiv);

        if (op_type == (azs_u32)AZS_OP_CONV1D || op_type == (azs_u32)AZS_OP_LINEAR_CTC) {
            azs_op_conv1d(ctx->slot_ptr[in_sl], ctx->slot_ptr[out_sl],
                          ctx->ring_ptr[i],
                          (ctx->ring_cap[i] > 0u) ? &ctx->ring_head[i] : 0,
                          t_in, in_ch, out_ch, kernel, stride,
                          out_zp, act_type, act_max_q,
                          (const azs_i8 *)(wblob + w_off),
                          wblob + b_off, wblob + m_off,
                          (const azs_i8 *)(wblob + s_off));
        } else if (op_type == (azs_u32)AZS_OP_DWCONV1D) {
            azs_op_dwconv1d(ctx->slot_ptr[in_sl], ctx->slot_ptr[out_sl],
                            ctx->ring_ptr[i],
                            (ctx->ring_cap[i] > 0u) ? &ctx->ring_head[i] : 0,
                            t_in, in_ch, kernel, stride,
                            out_zp, act_type, act_max_q,
                            (const azs_i8 *)(wblob + w_off),
                            wblob + b_off, wblob + m_off,
                            (const azs_i8 *)(wblob + s_off));
        } else if (op_type == (azs_u32)AZS_OP_ADD) {
            azs_i32 add_m1 = azs_rdi32(op + 0x20);
            azs_i32 add_m2 = azs_rdi32(op + 0x24);
            azs_op_add(ctx->slot_ptr[in_sl], ctx->slot_ptr[in2_sl], ctx->slot_ptr[out_sl],
                       t_in * in_ch, in_zp, in2_zp, out_zp,
                       act_type, act_max_q, add_m1, add_m2);
        }
    }

    t_out = n_frames >> azs_tdiv_shift(ctx->subsample);
    final_logits = ctx->slot_ptr[ctx->out_slot];
    if (logits_out) {
        azs_copy_i8(logits_out, final_logits, t_out * (int)ctx->vocab_size);
    }

    /* Streaming CTC greedy collapse B(pi) */
    for (t = 0; t < t_out; t++) {
        const azs_i8 *row = final_logits + t * (int)ctx->vocab_size;
        int best_tok = 0;
        int best_val = (int)row[0];
        for (v = 1; v < (int)ctx->vocab_size; v++) {
            int val = (int)row[v];
            if (val > best_val) {
                best_val = val;
                best_tok = v;
            }
        }
        if (best_tok != 0 && best_tok != ctx->ctc_prev_tok) {
            const char *piece = 0;
            int plen = azera_stt_token_utf8(ctx, best_tok, &piece);
            if (out_utf8 && out_cap > 0 && piece && plen > 0 &&
                written + plen < out_cap) {
                int j;
                for (j = 0; j < plen; j++) out_utf8[written + j] = piece[j];
                written += plen;
            }
        }
        ctx->ctc_prev_tok = best_tok;
    }

    if (out_utf8 && out_cap > 0) out_utf8[written] = '\0';
    if (utf8_written_out) *utf8_written_out = written;
    ctx->frames_in += (azs_u32)n_frames;
    ctx->frames_out += (azs_u32)t_out;
    return t_out;
}

int azera_stt_run_mel_chunk(AZERA_STT_CTX *ctx,
                            const signed char *mel_i8, int n_frames,
                            signed char *logits_out,
                            char *out_utf8, int out_cap) {
    return azs_run_mel_chunk_ex(ctx, mel_i8, n_frames, logits_out, out_utf8, out_cap, 0);
}

int azera_stt_feed_pcm(AZERA_STT_CTX *ctx,
                       const short *pcm, int num_samples,
                       char *out_utf8, int out_cap) {
    int pos = 0, written = 0;
    if (out_utf8 && out_cap > 0) out_utf8[0] = '\0';
    if (!ctx || !ctx->model || !pcm || num_samples <= 0) return 0;

    while (pos < num_samples) {
        int need = AZS_WIN_SAMPLES - ctx->pcm_fill;
        int avail = num_samples - pos;
        int take = (avail < need) ? avail : need;
        int k;
        for (k = 0; k < take; k++) {
            ctx->pcm_buf[ctx->pcm_fill + k] = pcm[pos + k];
        }
        ctx->pcm_fill += take;
        pos += take;

        if (ctx->pcm_fill == AZS_WIN_SAMPLES) {
            azera_stt_pcm_to_mel_i8(ctx, ctx->pcm_buf,
                                    ctx->mel_chunk + ctx->mel_fill * AZS_N_MELS, 0);
            ctx->mel_fill++;

            for (k = 0; k < AZS_WIN_SAMPLES - AZS_HOP_SAMPLES; k++) {
                ctx->pcm_buf[k] = ctx->pcm_buf[k + AZS_HOP_SAMPLES];
            }
            ctx->pcm_fill = AZS_WIN_SAMPLES - AZS_HOP_SAMPLES;

            if (ctx->mel_fill == (int)ctx->max_chunk_t) {
                int cw = 0;
                char *dst = (out_utf8 && out_cap > written) ? (out_utf8 + written) : 0;
                int cap = (out_utf8 && out_cap > written) ? (out_cap - written) : 0;
                azs_run_mel_chunk_ex(ctx, ctx->mel_chunk, ctx->mel_fill, 0, dst, cap, &cw);
                written += cw;
                ctx->mel_fill = 0;
            }
        }
    }

    if (out_utf8 && out_cap > 0) out_utf8[written] = '\0';
    return written;
}

int azera_stt_flush(AZERA_STT_CTX *ctx, char *out_utf8, int out_cap) {
    int written = 0, k;
    if (out_utf8 && out_cap > 0) out_utf8[0] = '\0';
    if (!ctx || !ctx->model) return 0;

    /* If new tail PCM samples arrived beyond the overlap buffer, emit one zero-padded frame */
    if (ctx->pcm_fill > (AZS_WIN_SAMPLES - AZS_HOP_SAMPLES) ||
        (ctx->frames_in == 0u && ctx->mel_fill == 0 && ctx->pcm_fill > 0)) {
        for (k = ctx->pcm_fill; k < AZS_WIN_SAMPLES; k++) ctx->pcm_buf[k] = 0;
        azera_stt_pcm_to_mel_i8(ctx, ctx->pcm_buf,
                                ctx->mel_chunk + ctx->mel_fill * AZS_N_MELS, 0);
        ctx->mel_fill++;
        ctx->pcm_fill = 0;
    }

    if (ctx->mel_fill > 0) {
        azs_u32 sub = ctx->subsample;
        int pad_t = (int)(((azs_u32)ctx->mel_fill + sub - 1u) & ~(sub - 1u));
        const azs_i8 *last_mel = ctx->mel_chunk + (ctx->mel_fill - 1) * AZS_N_MELS;
        if (pad_t > (int)ctx->max_chunk_t) pad_t = (int)ctx->max_chunk_t;
        for (k = ctx->mel_fill; k < pad_t; k++) {
            azs_copy_i8(ctx->mel_chunk + k * AZS_N_MELS, last_mel, AZS_N_MELS);
        }
        azs_run_mel_chunk_ex(ctx, ctx->mel_chunk, pad_t, 0, out_utf8, out_cap, &written);
        ctx->mel_fill = 0;
    }
    ctx->pcm_fill = 0;
    return written;
}
