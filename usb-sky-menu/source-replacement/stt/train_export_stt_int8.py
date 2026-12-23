#!/usr/bin/env python3
"""Train, statically INT8-calibrate, verify, and export AzeraSTT-Nano ('AZS1')
to d:/AzeraHeadunit/usb-sky-menu/source-replacement/stt/azera-stt-int8.bin.

Target hardware: Hyundai Azera head unit (TI OMAP3530 ARM Cortex-A8 @ 600 MHz,
Windows CE 6.0, 0 NEON, ARMv7 SXTB16 + SMLAD + SMMULR pure integer math).

Bit-exact mirror of:
  - d:/AzeraHeadunit/usb-sky-menu/source-replacement/stt/azera_stt.h
  - d:/AzeraHeadunit/usb-sky-menu/source-replacement/stt/azera_stt.c
"""
import argparse
import glob
import io
import json
import math
import os
import random
import re
import struct
import tarfile
import time
import unicodedata
import wave
from pathlib import Path

import numpy as np
import soundfile as sf
import torch
import torch.nn as nn
import torch.nn.functional as F

# ---------------------------------------------------------------------------
# AZS1 Binary Constants (must match azera_stt.h)
# ---------------------------------------------------------------------------
AZS1_MAGIC = b"AZS1"
AZS1_VERSION = 1
AZS1_HDR_BYTES = 0x180
AZS1_OP_REC_BYTES = 64

AZS_SAMPLE_RATE = 16000
AZS_WIN_SAMPLES = 400
AZS_HOP_SAMPLES = 160
AZS_FFT_SIZE = 512
AZS_FFT_BINS = 257
AZS_N_MELS = 40
AZS_SUBSAMPLE = 4
AZS_MAX_CHUNK_T = 16

AZS_OP_CONV1D = 1
AZS_OP_DWCONV1D = 2
AZS_OP_ADD = 3
AZS_OP_LINEAR_CTC = 4

AZS_ACT_NONE = 0
AZS_ACT_RELU6 = 1

# ---------------------------------------------------------------------------
# Exact Q15/Q8 DSP Frontend Tables (bit-identical to stt/azera_stt.c)
# ---------------------------------------------------------------------------
AZS_HANN_Q15 = np.array([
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
       32,    18,     8,     2,
], dtype=np.int32)

AZS_BITREV512 = np.array([int(f"{i:09b}"[::-1], 2) for i in range(512)], dtype=np.int32)

AZS_FFT_WR = np.array([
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
    -32728, -32745, -32757, -32765,
], dtype=np.int32)

AZS_FFT_WI = np.array([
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
     -1608,  -1206,   -804,   -402,
], dtype=np.int32)

AZS_MEL_BIN_START = np.array([
        3,     5,     6,     8,    10,    11,    13,    15,    18,    20,    23,    25,    28,    31,    34,    37,
       41,    45,    49,    53,    57,    62,    67,    72,    78,    84,    90,    97,   104,   111,   119,   127,
      136,   146,   155,   166,   177,   189,   202,   215,
], dtype=np.int32)

AZS_MEL_BIN_LEN = np.array([
        3,     3,     4,     3,     3,     4,     5,     5,     5,     5,     5,     6,     6,     6,     7,     8,
        8,     8,     8,     9,    10,    10,    11,    12,    12,    13,    14,    14,    15,    16,    17,    19,
       19,    20,    22,    23,    24,    26,    27,    29,
], dtype=np.int32)

AZS_MEL_W_OFF = np.array([
        0,     3,     6,    10,    13,    16,    20,    25,    30,    35,    40,    45,    51,    57,    63,    70,
       78,    86,    94,   102,   111,   121,   131,   142,   154,   166,   179,   193,   207,   222,   238,   255,
      274,   293,   313,   335,   358,   382,   408,   435,
], dtype=np.int32)

AZS_MEL_W = np.array([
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
     1096,   944,   791,   639,   487,   335,   183,    30,
], dtype=np.uint64)

AZS_LOG2_FRAC_Q8 = np.array([
        0,     6,    11,    17,    22,    28,    33,    38,    44,    49,    54,    59,    63,    68,    73,    78,
       82,    87,    92,    96,   100,   105,   109,   113,   118,   122,   126,   130,   134,   138,   142,   146,
      150,   154,   157,   161,   165,   169,   172,   176,   179,   183,   186,   190,   193,   197,   200,   203,
      207,   210,   213,   216,   220,   223,   226,   229,   232,   235,   238,   241,   244,   247,   250,   253,
], dtype=np.int32)

# Build dense [257, 40] uint64 Mel matrix for fast vectorized exact dot product
_MEL_MAT_U64 = np.zeros((AZS_FFT_BINS, AZS_N_MELS), dtype=np.uint64)
for _m in range(AZS_N_MELS):
    _st = int(AZS_MEL_BIN_START[_m])
    _ln = int(AZS_MEL_BIN_LEN[_m])
    _off = int(AZS_MEL_W_OFF[_m])
    _MEL_MAT_U64[_st:_st + _ln, _m] = AZS_MEL_W[_off:_off + _ln]


# ---------------------------------------------------------------------------
# Bit-Exact Q15 DSP Frontend Mirror (Vectorized + Scalar Reference)
# ---------------------------------------------------------------------------
def azs_log2_q8_vec(mel_e_u32: np.ndarray) -> np.ndarray:
    """Bit-exact vectorized replica of azs_log2_q8(uint32 e) in azera_stt.c."""
    e = np.maximum(mel_e_u32.astype(np.uint64), 1)
    # msb = floor(log2(e)) in [0..31]
    msb = np.zeros_like(e, dtype=np.int32)
    tmp = e.copy()
    for shift in (16, 8, 4, 2, 1):
        ge = tmp >= (1 << shift)
        msb += ge.astype(np.int32) * shift
        tmp = np.where(ge, tmp >> shift, tmp)
    lz = 31 - msb
    norm = (e << lz.astype(np.uint64)) & np.uint64(0xFFFFFFFF)
    idx = ((norm >> np.uint64(25)) & np.uint64(63)).astype(np.int32)
    return (msb << 8) + AZS_LOG2_FRAC_Q8[idx]


def pcm_frames_to_log2_q8(frames_i16: np.ndarray) -> np.ndarray:
    """Bit-exact vectorized replica of azera_stt_pcm_to_mel_i8's Q15 FFT + Mel + log2_q8.
    frames_i16: [T, 400] int16 -> returns [T, 40] int32 log2_q8.
    """
    T = frames_i16.shape[0]
    if T == 0:
        return np.zeros((0, AZS_N_MELS), dtype=np.int32)

    # 1. Window + zero-pad + bit-reverse scatter
    win = ((frames_i16.astype(np.int32) * AZS_HANN_Q15[None, :] + 16384) >> 15)  # [T, 400]
    re = np.zeros((T, AZS_FFT_SIZE), dtype=np.int32)
    im = np.zeros((T, AZS_FFT_SIZE), dtype=np.int32)
    re[:, AZS_BITREV512[:AZS_WIN_SAMPLES]] = win

    # 2. 9-stage Q15 radix-2 DIT FFT with exact 1/2 scaling per stage
    for stage in range(9):
        half = 1 << stage
        length = half << 1
        step = 256 >> stage
        # Reshape [T, 512/length, 2, half]
        n_grp = AZS_FFT_SIZE // length
        re_v = re.reshape(T, n_grp, 2, half)
        im_v = im.reshape(T, n_grp, 2, half)

        ar = re_v[:, :, 0, :]
        ai = im_v[:, :, 0, :]
        br = re_v[:, :, 1, :]
        bi = im_v[:, :, 1, :]

        tw = np.arange(half, dtype=np.int32) * step
        wr = AZS_FFT_WR[tw][None, None, :]
        wi = AZS_FFT_WI[tw][None, None, :]

        tr = (br * wr - bi * wi + 16384) >> 15
        ti = (br * wi + bi * wr + 16384) >> 15

        new_ar = (ar + tr) >> 1
        new_ai = (ai + ti) >> 1
        new_br = (ar - tr) >> 1
        new_bi = (ai - ti) >> 1

        re_v[:, :, 0, :] = new_ar
        im_v[:, :, 0, :] = new_ai
        re_v[:, :, 1, :] = new_br
        im_v[:, :, 1, :] = new_bi

    # 3. 257 power bins (uint32)
    rk = re[:, :AZS_FFT_BINS].astype(np.int64)
    ik = im[:, :AZS_FFT_BINS].astype(np.int64)
    pwr = (rk * rk + ik * ik).astype(np.uint64)  # exact uint32 values stored in uint64

    # 4. 40-bin Q15 Mel filterbank (exact uint64 dot product >> 15)
    # Note: numpy matmul on uint64 is exact for these sums (max < 2^46 << 2^64).
    acc = pwr @ _MEL_MAT_U64  # [T, 40] uint64
    mel_e = (acc >> np.uint64(15)).astype(np.uint32)
    return azs_log2_q8_vec(mel_e)


def pcm_to_frames(pcm_i16: np.ndarray, flush_tail: bool = False) -> np.ndarray:
    """Slice 16 kHz mono int16 PCM exactly as azera_stt_feed_pcm (+ optional flush)."""
    pcm = np.ascontiguousarray(pcm_i16, dtype=np.int16)
    n = len(pcm)
    frames = []
    pos = 0
    while pos + AZS_WIN_SAMPLES <= n:
        frames.append(pcm[pos:pos + AZS_WIN_SAMPLES])
        pos += AZS_HOP_SAMPLES
    if flush_tail:
        rem = n - pos
        if rem > (AZS_WIN_SAMPLES - AZS_HOP_SAMPLES) or (len(frames) == 0 and rem > 0):
            tail = np.zeros(AZS_WIN_SAMPLES, dtype=np.int16)
            tail[:rem] = pcm[pos:]
            frames.append(tail)
    if not frames:
        return np.zeros((0, AZS_WIN_SAMPLES), dtype=np.int16)
    return np.stack(frames, axis=0)


def pcm_to_log2_q8(pcm_i16: np.ndarray, flush_tail: bool = False) -> np.ndarray:
    return pcm_frames_to_log2_q8(pcm_to_frames(pcm_i16, flush_tail=flush_tail))


def log2_q8_to_mel_i8(log2_q8: np.ndarray, mel_q_mul: np.ndarray, mel_q_add: np.ndarray) -> np.ndarray:
    """Bit-exact replica of azera_stt_pcm_to_mel_i8's INT8 quantization step."""
    q64 = (log2_q8.astype(np.int64) * mel_q_mul.astype(np.int64)[None, :] +
           mel_q_add.astype(np.int64)[None, :] + 32768) >> 16
    return np.clip(q64, -128, 127).astype(np.int8)


def pcm400_to_log2_q8_scalar_ref(pcm400: np.ndarray) -> np.ndarray:
    """Pure Python scalar 1-to-1 transcription of azera_stt_pcm_to_mel_i8 for self-test."""
    re = [0] * 512
    im = [0] * 512
    for n in range(AZS_WIN_SAMPLES):
        br = int(AZS_BITREV512[n])
        re[br] = (int(pcm400[n]) * int(AZS_HANN_Q15[n]) + 16384) >> 15
    for stage in range(9):
        half = 1 << stage
        length = half << 1
        step = 256 >> stage
        for base in range(0, 512, length):
            for j in range(half):
                tw = j * step
                wr = int(AZS_FFT_WR[tw])
                wi = int(AZS_FFT_WI[tw])
                ia = base + j
                ib = ia + half
                ar, ai = re[ia], im[ia]
                br_v, bi_v = re[ib], im[ib]
                tr = (br_v * wr - bi_v * wi + 16384) >> 15
                ti = (br_v * wi + bi_v * wr + 16384) >> 15
                re[ia] = (ar + tr) >> 1
                im[ia] = (ai + ti) >> 1
                re[ib] = (ar - tr) >> 1
                im[ib] = (ai - ti) >> 1
    pwr = [re[k] * re[k] + im[k] * im[k] for k in range(AZS_FFT_BINS)]
    out = np.zeros(AZS_N_MELS, dtype=np.int32)
    for m in range(AZS_N_MELS):
        st = int(AZS_MEL_BIN_START[m])
        ln = int(AZS_MEL_BIN_LEN[m])
        off = int(AZS_MEL_W_OFF[m])
        acc = 0
        for j in range(ln):
            acc += pwr[st + j] * int(AZS_MEL_W[off + j])
        mel_e = acc >> 15
        if mel_e < 1:
            mel_e = 1
        msb = mel_e.bit_length() - 1
        lz = 31 - msb
        norm = (mel_e << lz) & 0xFFFFFFFF
        idx = (norm >> 25) & 63
        out[m] = (msb << 8) + int(AZS_LOG2_FRAC_Q8[idx])
    return out


# ---------------------------------------------------------------------------
# Multilingual 64-Token UTF-8 CTC Vocabulary (token 0 = <blank>)
# Multiple of 4 for ARMv7 SMLAD fast path!
# ---------------------------------------------------------------------------
VOCAB_TOKENS = (
    ["", " ", "'", "-"]
    + [chr(c) for c in range(ord("a"), ord("z") + 1)]
    + [chr(c) for c in range(ord("0"), ord("9") + 1)]
    + [
        "à", "á", "â", "ã", "ä", "ç", "è", "é",
        "ê", "ì", "í", "î", "ñ", "ò", "ó", "ô",
        "õ", "ö", "ù", "ú", "û", "ü", "ß", ".",
    ]
)
assert len(VOCAB_TOKENS) == 64 and VOCAB_TOKENS[0] == ""
CHAR_TO_ID = {ch: i for i, ch in enumerate(VOCAB_TOKENS) if i > 0}

_PUNCT_MAP = str.maketrans({
    "’": "'", "‘": "'", "`": "'", "´": "'",
    "–": "-", "—": "-", "−": "-",
    "“": " ", "”": " ", "\"": " ", "«": " ", "»": " ",
    ",": " ", ";": " ", ":": " ", "!": " ", "?": " ",
    "(": " ", ")": " ", "[": " ", "]": " ", "/": " ",
    "\t": " ", "\n": " ",
})


def normalize_text(text: str) -> str:
    s = unicodedata.normalize("NFC", text).lower()
    s = s.translate(_PUNCT_MAP)
    out = []
    for ch in s:
        if ch in CHAR_TO_ID:
            out.append(ch)
        else:
            # Strip diacritic fallback if rare accent not in vocab
            decomp = unicodedata.normalize("NFD", ch)
            base = "".join(c for c in decomp if unicodedata.category(c) != "Mn")
            for bc in base:
                if bc in CHAR_TO_ID:
                    out.append(bc)
    s2 = re.sub(r"\s+", " ", "".join(out)).strip()
    return s2


def text_to_ids(text: str) -> list[int]:
    s = normalize_text(text)
    return [CHAR_TO_ID[c] for c in s if c in CHAR_TO_ID]


def ctc_greedy_decode(token_ids: list[int] | np.ndarray) -> str:
    out = []
    prev = 0
    for tok in token_ids:
        t = int(tok)
        if t != 0 and t != prev:
            out.append(VOCAB_TOKENS[t])
        prev = t
    return "".join(out)


def edit_distance(a, b) -> int:
    n, m = len(a), len(b)
    if n == 0:
        return m
    if m == 0:
        return n
    prev = list(range(m + 1))
    for i in range(1, n + 1):
        cur = [i] + [0] * m
        ai = a[i - 1]
        for j in range(1, m + 1):
            cost = 0 if ai == b[j - 1] else 1
            cur[j] = min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost)
        prev = cur
    return prev[m]


def compute_cer_wer(refs: list[str], hyps: list[str]) -> tuple[float, float]:
    c_err = c_tot = w_err = w_tot = 0
    for r, h in zip(refs, hyps):
        r_s = normalize_text(r)
        h_s = normalize_text(h)
        c_err += edit_distance(r_s, h_s)
        c_tot += max(1, len(r_s))
        rw = r_s.split()
        hw = h_s.split()
        w_err += edit_distance(rw, hw)
        w_tot += max(1, len(rw))
    return c_err / max(1, c_tot), w_err / max(1, w_tot)


# ---------------------------------------------------------------------------
# Multilingual Speech Dataset Loader (FLEURS + optional LibriSpeech)
# ---------------------------------------------------------------------------
def _audio_bytes_to_pcm16(raw_bytes: bytes) -> np.ndarray:
    data, sr = sf.read(io.BytesIO(raw_bytes), dtype="float32", always_2d=False)
    if data.ndim > 1:
        data = data.mean(axis=1)
    if sr != AZS_SAMPLE_RATE:
        # Linear resample fallback if ever != 16k
        new_len = int(round(len(data) * AZS_SAMPLE_RATE / sr))
        x_old = np.linspace(0.0, 1.0, len(data), endpoint=False)
        x_new = np.linspace(0.0, 1.0, new_len, endpoint=False)
        data = np.interp(x_new, x_old, data).astype(np.float32)
    pcm = np.clip(np.round(data * 32767.0), -32768, 32767).astype(np.int16)
    return pcm


def load_or_build_dataset(cache_path: Path, fleurs_root: Path | None, librispeech_tgz: Path | None,
                          max_sec: float = 18.0):
    if cache_path.exists():
        print(f"[DATA] Loading cached Q15 Mel features from {cache_path}")
        blob = torch.load(cache_path, weights_only=False)
        return blob["items"], blob["mean"], blob["std"]

    items = []  # list of dicts: {lang, utt_id, text, ids, mel_l2 (int16 [T, 40]), duration}

    # 1. Load all available FLEURS splits in HF cache
    if fleurs_root is None:
        snaps = glob.glob(os.path.expanduser(r"~\.cache\huggingface\hub\datasets--google--fleurs\snapshots\*"))
        if snaps:
            fleurs_root = Path(snaps[0]) / "data"

    if fleurs_root and fleurs_root.exists():
        for lang_dir in sorted(fleurs_root.iterdir()):
            if not lang_dir.is_dir():
                continue
            lang = lang_dir.name  # e.g. en_us, it_it, pt_br, es_419
            for split in ("train", "dev", "test"):
                tsv_path = lang_dir / f"{split}.tsv"
                tgz_path = lang_dir / "audio" / f"{split}.tar.gz"
                if not (tsv_path.exists() and tgz_path.exists()):
                    continue
                transcripts = {}
                with open(tsv_path, "r", encoding="utf-8") as f:
                    for line in f:
                        cols = line.rstrip("\n").split("\t")
                        if len(cols) >= 4:
                            fname = cols[1].strip()
                            # cols[3] is normalized lowercased text in FLEURS; fallback to cols[2]
                            txt = normalize_text(cols[3] if cols[3].strip() else cols[2])
                            if len(txt) >= 3:
                                transcripts[fname] = txt
                t0 = time.time()
                n_added = 0
                with tarfile.open(tgz_path, "r:gz") as tf:
                    for mem in tf.getmembers():
                        if not mem.isfile():
                            continue
                        bname = os.path.basename(mem.name)
                        txt = transcripts.get(bname)
                        if txt is None:
                            continue
                        fobj = tf.extractfile(mem)
                        if fobj is None:
                            continue
                        try:
                            pcm = _audio_bytes_to_pcm16(fobj.read())
                        except Exception:
                            continue
                        dur = len(pcm) / float(AZS_SAMPLE_RATE)
                        if dur < 0.8 or dur > max_sec:
                            continue
                        mel_l2 = pcm_to_log2_q8(pcm, flush_tail=True)
                        ids = text_to_ids(txt)
                        if len(ids) < 2 or mel_l2.shape[0] // AZS_SUBSAMPLE <= len(ids) + 2:
                            continue
                        items.append({
                            "source": f"fleurs_{lang}_{split}",
                            "lang": lang[:2],
                            "utt_id": f"{lang}_{split}_{bname}",
                            "text": txt,
                            "ids": ids,
                            "mel_l2": mel_l2.astype(np.int16),
                            "dur": dur,
                        })
                        n_added += 1
                print(f"[DATA] FLEURS {lang}/{split}: {n_added} utts extracted in {time.time()-t0:.1f}s")

    # 2. Load LibriSpeech dev-clean.tar.gz if available
    if librispeech_tgz and librispeech_tgz.exists() and librispeech_tgz.stat().st_size > 100_000_000:
        t0 = time.time()
        trans_map = {}
        flac_members = []
        with tarfile.open(librispeech_tgz, "r:gz") as tf:
            for mem in tf.getmembers():
                if not mem.isfile():
                    continue
                if mem.name.endswith(".trans.txt"):
                    fobj = tf.extractfile(mem)
                    if fobj:
                        for line in fobj.read().decode("utf-8").splitlines():
                            parts = line.strip().split(" ", 1)
                            if len(parts) == 2:
                                trans_map[parts[0]] = normalize_text(parts[1])
                elif mem.name.endswith(".flac"):
                    flac_members.append(mem)
            n_added = 0
            for mem in flac_members:
                utt_id = os.path.basename(mem.name).replace(".flac", "")
                txt = trans_map.get(utt_id)
                if not txt or len(txt) < 3:
                    continue
                fobj = tf.extractfile(mem)
                if fobj is None:
                    continue
                try:
                    pcm = _audio_bytes_to_pcm16(fobj.read())
                except Exception:
                    continue
                dur = len(pcm) / float(AZS_SAMPLE_RATE)
                if dur < 0.8 or dur > max_sec:
                    continue
                mel_l2 = pcm_to_log2_q8(pcm, flush_tail=True)
                ids = text_to_ids(txt)
                if len(ids) < 2 or mel_l2.shape[0] // AZS_SUBSAMPLE <= len(ids) + 2:
                    continue
                items.append({
                    "source": "librispeech_dev_clean",
                    "lang": "en",
                    "utt_id": f"ls_{utt_id}",
                    "text": txt,
                    "ids": ids,
                    "mel_l2": mel_l2.astype(np.int16),
                    "dur": dur,
                })
                n_added += 1
        print(f"[DATA] LibriSpeech dev-clean: {n_added} utts extracted in {time.time()-t0:.1f}s")

    assert len(items) > 0, "No speech datasets found!"

    # Compute global per-mel mean & std over log2_q8 frames
    sum_v = np.zeros(AZS_N_MELS, dtype=np.float64)
    sq_v = np.zeros(AZS_N_MELS, dtype=np.float64)
    n_frames = 0
    for it in items:
        m = it["mel_l2"].astype(np.float64)
        sum_v += m.sum(axis=0)
        sq_v += (m * m).sum(axis=0)
        n_frames += m.shape[0]
    mean = (sum_v / n_frames).astype(np.float32)
    std = np.sqrt(np.maximum(sq_v / n_frames - mean.astype(np.float64) ** 2, 1.0)).astype(np.float32)

    cache_path.parent.mkdir(parents=True, exist_ok=True)
    torch.save({"items": items, "mean": mean, "std": std}, cache_path)
    tot_hr = sum(it["dur"] for it in items) / 3600.0
    print(f"[DATA] Cached {len(items)} utts ({tot_hr:.2f} hr) to {cache_path}")
    return items, mean, std


def stratified_split(items: list[dict], val_frac: float = 0.08, seed: int = 42):
    """Split train/val stratified by language, grouped by transcript text (zero text leakage)."""
    rng = random.Random(seed)
    by_lang = {}
    for it in items:
        by_lang.setdefault(it["lang"], []).append(it)

    train_items, val_items = [], []
    for lang, lang_items in sorted(by_lang.items()):
        # Group by normalized text so duplicate prompts stay together
        groups = {}
        for it in lang_items:
            groups.setdefault(it["text"], []).append(it)
        keys = list(groups.keys())
        rng.shuffle(keys)
        n_val_target = max(12, int(round(len(lang_items) * val_frac)))
        v_cnt = 0
        for k in keys:
            grp = groups[k]
            if v_cnt < n_val_target and len(grp) <= 6:
                val_items.extend(grp)
                v_cnt += len(grp)
            else:
                train_items.extend(grp)
    return train_items, val_items


# ---------------------------------------------------------------------------
# PyTorch AzeraSTT-Nano Architecture (100% AZS1-Compatible!)
# ---------------------------------------------------------------------------
class CausalConv1dBNAct(nn.Module):
    def __init__(self, in_ch: int, out_ch: int, kernel: int, stride: int = 1,
                 groups: int = 1, relu6: bool = True):
        super().__init__()
        self.kernel = kernel
        self.stride = stride
        self.groups = groups
        self.relu6 = relu6
        self.conv = nn.Conv1d(in_ch, out_ch, kernel_size=kernel, stride=stride,
                              padding=0, groups=groups, bias=False)
        self.bn = nn.BatchNorm1d(out_ch)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        if self.kernel > 1:
            x = F.pad(x, (self.kernel - 1, 0), value=0.0)
        x = self.bn(self.conv(x))
        if self.relu6:
            x = F.relu6(x)
        return x


class CausalDSCBlock(nn.Module):
    def __init__(self, ch: int, kernel: int = 11, drop: float = 0.10):
        super().__init__()
        self.dw = CausalConv1dBNAct(ch, ch, kernel=kernel, stride=1, groups=ch, relu6=True)
        self.pw = CausalConv1dBNAct(ch, ch, kernel=1, stride=1, groups=1, relu6=False)
        self.drop = nn.Dropout(drop)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        h = self.dw(x)
        h = self.pw(h)
        h = self.drop(h)
        return F.relu6(x + h)


class AzeraSTTNano(nn.Module):
    """Causal 1D Depthwise-Separable Conv CTC network tailored to OMAP3530 AZS1.
    Input: [B, 40, T] normalized Mel @ 100 Hz (T multiple of 4).
    Output: [B, vocab_size, T/4] logits @ 25 Hz.
    """
    def __init__(self, vocab_size: int = 64, channels: int = 320, num_blocks: int = 12,
                 kernel: int = 11, drop: float = 0.12):
        super().__init__()
        assert channels % 4 == 0 and vocab_size % 4 == 0
        self.vocab_size = vocab_size
        self.channels = channels
        self.num_blocks = num_blocks
        self.kernel = kernel

        self.stem0 = CausalConv1dBNAct(AZS_N_MELS, 96, kernel=5, stride=2, relu6=True)
        self.stem1 = CausalConv1dBNAct(96, 192, kernel=5, stride=2, relu6=True)
        self.proj = CausalConv1dBNAct(192, channels, kernel=1, stride=1, relu6=True)
        self.blocks = nn.ModuleList([
            CausalDSCBlock(channels, kernel=kernel, drop=drop) for _ in range(num_blocks)
        ])
        self.head = nn.Conv1d(channels, vocab_size, kernel_size=1, stride=1, bias=True)
        # Training-only auxiliary InterCTC head at mid-depth (dropped at export!)
        self.aux_head = nn.Conv1d(channels, vocab_size, kernel_size=1, stride=1, bias=True)

    def forward(self, x: torch.Tensor, return_aux: bool = False):
        x = self.stem0(x)
        x = self.stem1(x)
        x = self.proj(x)
        aux_logits = None
        mid_idx = self.num_blocks // 2 - 1
        for i, blk in enumerate(self.blocks):
            x = blk(x)
            if return_aux and i == mid_idx:
                aux_logits = self.aux_head(x)
        logits = self.head(x)
        if return_aux:
            return logits, aux_logits
        return logits


# ---------------------------------------------------------------------------
# Fast Length-Bucketed GPU-Vectorized Training Pipeline + EMA
# ---------------------------------------------------------------------------
def precompute_norm_mels(items: list[dict], mean: np.ndarray, std: np.ndarray, in_clip: float = 4.0):
    """Pre-normalize raw Q15 log2_q8 Mel arrays into compact [40, T] float32 tensors."""
    mean_f = mean.astype(np.float32)[None, :]
    std_f = std.astype(np.float32)[None, :]
    in_s = float(in_clip) / 127.0
    out = []
    for it in items:
        x = (it["mel_l2"].astype(np.float32) - mean_f) / std_f
        x_q = np.round(np.clip(x, -in_clip, in_clip) / in_s) * in_s
        out.append({
            "x": torch.from_numpy(x.T.copy()),       # unclipped normalized for train jitter
            "x_q": torch.from_numpy(x_q.T.copy()),   # exact INT8-grid normalized for eval
            "ids": torch.tensor(it["ids"], dtype=torch.long),
            "len": x.shape[0],
            "lang": it["lang"],
            "text": it["text"],
        })
    return out


def make_bucketed_batches(entries: list[dict], batch_size: int, sample_probs: np.ndarray | None,
                          rng: np.random.Generator, shuffle_batches: bool = True):
    """Build length-bucketed batches (cuts padding waste ~2.5x while preserving multilingual balance)."""
    n = len(entries)
    if sample_probs is not None:
        idxs = rng.choice(n, size=n, replace=True, p=sample_probs)
        # Sort by length + jitter so each batch has tightly matched sequence lengths
        keys = np.array([entries[i]["len"] for i in idxs], dtype=np.float32) + rng.uniform(-80.0, 80.0, size=n)
        order = idxs[np.argsort(keys)]
    else:
        order = np.argsort([e["len"] for e in entries])

    batches = [order[i:i + batch_size] for i in range(0, len(order), batch_size)]
    if shuffle_batches:
        rng.shuffle(batches)
    return batches


def pack_batch(entries: list[dict], idxs, use_quantized: bool = False):
    B = len(idxs)
    key = "x_q" if use_quantized else "x"
    max_t = max(entries[i]["len"] for i in idxs)
    max_t = ((max_t + 31) // 32) * 32  # multiple of 32 (and AZS_SUBSAMPLE=4)
    x_pad = torch.zeros((B, AZS_N_MELS, max_t), dtype=torch.float32)
    in_lens = torch.zeros(B, dtype=torch.long)
    tgt_lens = torch.zeros(B, dtype=torch.long)
    ids_list, langs, texts = [], [], []
    for bi, idx in enumerate(idxs):
        e = entries[idx]
        t = e["len"]
        x_pad[bi, :, :t] = e[key]
        t_eff = ((t + AZS_SUBSAMPLE - 1) // AZS_SUBSAMPLE) * AZS_SUBSAMPLE
        in_lens[bi] = t_eff // AZS_SUBSAMPLE
        tgt_lens[bi] = len(e["ids"])
        ids_list.append(e["ids"])
        langs.append(e["lang"])
        texts.append(e["text"])
    targets = torch.cat(ids_list, dim=0)
    return x_pad, in_lens, targets, tgt_lens, langs, texts


@torch.no_grad()
def gpu_augment_batch(x: torch.Tensor, in_lens: torch.Tensor, in_clip: float = 4.0) -> torch.Tensor:
    """Fast GPU-vectorized gain jitter, spectral tilt, noise, INT8-grid snap, and SpecAugment."""
    B, C, T = x.shape
    dev = x.device
    # 1. Per-utterance gain jitter & spectral tilt (matches +/- 8 dB mic variance)
    gain = (torch.rand((B, 1, 1), device=dev) * 2.0 - 1.0) * 0.45
    tilt_base = torch.linspace(-1.0, 1.0, C, device=dev).view(1, C, 1)
    tilt = tilt_base * ((torch.rand((B, 1, 1), device=dev) * 2.0 - 1.0) * 0.25)
    x = x + gain + tilt
    # 2. Additive Gaussian noise
    x = x + torch.randn_like(x) * 0.10
    # 3. Snap to exact INT8 Mel grid
    in_s = in_clip / 127.0
    x = torch.round(torch.clamp(x, -in_clip, in_clip) / in_s) * in_s
    # 4. SpecAugment: 2 frequency masks + 3 time masks (vectorized)
    for _ in range(2):
        fw = torch.randint(0, 7, (B,), device=dev)
        f0 = (torch.rand(B, device=dev) * (C - fw).clamp(min=1)).long()
        f_idx = torch.arange(C, device=dev).view(1, C, 1)
        f_mask = (f_idx >= f0.view(B, 1, 1)) & (f_idx < (f0 + fw).view(B, 1, 1))
        x = x.masked_fill(f_mask, 0.0)
    for _ in range(3):
        t_lim = (in_lens * AZS_SUBSAMPLE).clamp(min=16)
        max_w = (t_lim.float() * 0.07).clamp(min=4, max=32).long()
        tw = (torch.rand(B, device=dev) * max_w.float()).long()
        t0 = (torch.rand(B, device=dev) * (t_lim - tw).clamp(min=1).float()).long()
        t_idx = torch.arange(T, device=dev).view(1, 1, T)
        t_mask = (t_idx >= t0.view(B, 1, 1)) & (t_idx < (t0 + tw).view(B, 1, 1))
        x = x.masked_fill(t_mask, 0.0)
    # Zero out padding region beyond each utterance length
    t_idx = torch.arange(T, device=dev).view(1, 1, T)
    pad_mask = t_idx >= (in_lens * AZS_SUBSAMPLE).view(B, 1, 1)
    x = x.masked_fill(pad_mask, 0.0)
    return x


@torch.no_grad()
def evaluate_fp32_entries(model: AzeraSTTNano, val_entries: list[dict], batch_size: int, device: str):
    model.eval()
    refs_all, hyps_all, langs_all = [], [], []
    by_lang = {}
    rng = np.random.default_rng(0)
    batches = make_bucketed_batches(val_entries, batch_size, None, rng, shuffle_batches=False)
    for idxs in batches:
        x, in_lens, _, _, langs, texts = pack_batch(val_entries, idxs, use_quantized=True)
        x = x.to(device, non_blocking=True)
        with torch.amp.autocast("cuda", dtype=torch.bfloat16, enabled=(device == "cuda")):
            logits = model(x)
        preds = logits.argmax(dim=1).cpu().numpy()
        lens = in_lens.numpy()
        for i in range(len(texts)):
            hyp = ctc_greedy_decode(preds[i, :lens[i]])
            ref = texts[i]
            refs_all.append(ref)
            hyps_all.append(hyp)
            langs_all.append(langs[i])
            by_lang.setdefault(langs[i], ([], []))[0].append(ref)
            by_lang[langs[i]][1].append(hyp)
    cer, wer = compute_cer_wer(refs_all, hyps_all)
    per_lang = {lg: compute_cer_wer(r, h) for lg, (r, h) in sorted(by_lang.items())}
    return cer, wer, per_lang, list(zip(langs_all, refs_all, hyps_all))


def train_model(model: AzeraSTTNano, train_items, val_items, mean, std,
                epochs: int, batch_size: int, lr: float, device: str,
                in_clip: float = 4.0, ckpt_path: Path | None = None):
    train_entries = precompute_norm_mels(train_items, mean, std, in_clip=in_clip)
    val_entries = precompute_norm_mels(val_items, mean, std, in_clip=in_clip)

    # Balanced multilingual sampling weights (inverse sqrt frequency)
    lang_counts = {}
    for e in train_entries:
        lang_counts[e["lang"]] = lang_counts.get(e["lang"], 0) + 1
    raw_w = np.array([1.0 / math.sqrt(lang_counts[e["lang"]]) for e in train_entries], dtype=np.float64)
    sample_probs = raw_w / raw_w.sum()

    model.to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=lr, weight_decay=2e-4)
    steps_per_ep = (len(train_entries) + batch_size - 1) // batch_size
    total_steps = epochs * steps_per_ep
    warmup_steps = min(500, total_steps // 10)

    def lr_lambda(step: int):
        if step < warmup_steps:
            return float(step + 1) / float(max(1, warmup_steps))
        prog = float(step - warmup_steps) / float(max(1, total_steps - warmup_steps))
        return 0.015 + 0.985 * 0.5 * (1.0 + math.cos(math.pi * prog))

    scheduler = torch.optim.lr_scheduler.LambdaLR(optimizer, lr_lambda)
    ctc_loss_fn = nn.CTCLoss(blank=0, reduction="mean", zero_infinity=True)
    use_amp = (device == "cuda")

    # Exponential Moving Average (EMA) of weights for lower CER
    ema_state = {k: v.detach().clone() for k, v in model.state_dict().items()}
    ema_decay = 0.992

    best_cer = 999.0
    best_state = None
    rng = np.random.default_rng(42)
    t_start = time.time()

    for ep in range(1, epochs + 1):
        model.train()
        tot_loss = 0.0
        n_batches = 0
        batches = make_bucketed_batches(train_entries, batch_size, sample_probs, rng, shuffle_batches=True)
        for idxs in batches:
            x, in_lens, targets, tgt_lens, _, _ = pack_batch(train_entries, idxs, use_quantized=False)
            x = x.to(device, non_blocking=True)
            in_lens = in_lens.to(device, non_blocking=True)
            targets = targets.to(device, non_blocking=True)
            tgt_lens = tgt_lens.to(device, non_blocking=True)

            # Fast GPU augmentation + occasional batch-level mild time-stretch (0.90x..1.10x)
            if rng.random() < 0.45 and x.shape[2] >= 64:
                rate = float(rng.uniform(0.90, 1.10))
                new_t = max(32, ((int(round(x.shape[2] * rate)) + 31) // 32) * 32)
                x = F.interpolate(x, size=new_t, mode="linear", align_corners=False)
                in_lens = torch.clamp((in_lens.float() * rate).round().long(), min=1, max=new_t // AZS_SUBSAMPLE)
                # Ensure in_lens >= tgt_lens + 2 for CTC validity
                in_lens = torch.maximum(in_lens, torch.clamp(tgt_lens + 2, max=new_t // AZS_SUBSAMPLE))
            x = gpu_augment_batch(x, in_lens, in_clip=in_clip)

            optimizer.zero_grad(set_to_none=True)
            with torch.amp.autocast("cuda", dtype=torch.bfloat16, enabled=use_amp):
                logits, aux_logits = model(x, return_aux=True)
            log_probs = F.log_softmax(logits.float(), dim=1).permute(2, 0, 1)
            loss_main = ctc_loss_fn(log_probs, targets, in_lens, tgt_lens)
            log_probs_aux = F.log_softmax(aux_logits.float(), dim=1).permute(2, 0, 1)
            loss_aux = ctc_loss_fn(log_probs_aux, targets, in_lens, tgt_lens)
            loss = loss_main + 0.3 * loss_aux

            if torch.isfinite(loss):
                loss.backward()
                torch.nn.utils.clip_grad_norm_(model.parameters(), 5.0)
                optimizer.step()
                tot_loss += float(loss.item())
                n_batches += 1
                with torch.no_grad():
                    for k, v in model.state_dict().items():
                        if v.is_floating_point():
                            ema_state[k].mul_(ema_decay).add_(v.detach(), alpha=1.0 - ema_decay)
                        else:
                            ema_state[k].copy_(v)
            scheduler.step()

        if ep == 1 or ep % 10 == 0 or ep == epochs:
            cer, wer, per_lang, _ = evaluate_fp32_entries(model, val_entries, batch_size, device)
            # Also evaluate EMA once warmed up (ep >= 30)
            used_ema = False
            if ep >= 30:
                raw_backup = {k: v.detach().clone() for k, v in model.state_dict().items()}
                model.load_state_dict(ema_state)
                cer_e, wer_e, per_lang_e, _ = evaluate_fp32_entries(model, val_entries, batch_size, device)
                if cer_e < cer:
                    cer, wer, per_lang = cer_e, wer_e, per_lang_e
                    used_ema = True
                model.load_state_dict(raw_backup)

            lang_str = " ".join(f"{lg}:{c*100:.1f}%" for lg, (c, _) in per_lang.items())
            elapsed = time.time() - t_start
            tag = " [EMA]" if used_ema else ""
            print(
                f"[EP {ep:3d}/{epochs}] loss={tot_loss/max(1,n_batches):.3f} "
                f"val_CER={cer*100:.2f}% val_WER={wer*100:.2f}% ({lang_str}){tag} "
                f"lr={scheduler.get_last_lr()[0]:.2e} t={elapsed:.1f}s",
                flush=True,
            )
            if cer < best_cer:
                best_cer = cer
                src = ema_state if used_ema else model.state_dict()
                best_state = {k: v.detach().cpu().clone() for k, v in src.items()}
                if ckpt_path is not None:
                    ckpt_path.parent.mkdir(parents=True, exist_ok=True)
                    torch.save(best_state, ckpt_path)

    if best_state is not None:
        model.load_state_dict(best_state)
    return model, best_cer, time.time() - t_start


# ---------------------------------------------------------------------------
# BN Folding, Static INT8 Calibration & Exact SMMULR/Q14 Quantization
# ---------------------------------------------------------------------------
def fold_conv_bn(conv: nn.Conv1d, bn: nn.BatchNorm1d):
    w = conv.weight.detach().cpu().numpy().astype(np.float64)  # [OC, IC/g, K]
    b = conv.bias.detach().cpu().numpy().astype(np.float64) if conv.bias is not None else np.zeros(w.shape[0], dtype=np.float64)
    gamma = bn.weight.detach().cpu().numpy().astype(np.float64)
    beta = bn.bias.detach().cpu().numpy().astype(np.float64)
    rmean = bn.running_mean.detach().cpu().numpy().astype(np.float64)
    rvar = bn.running_var.detach().cpu().numpy().astype(np.float64)
    scale = gamma / np.sqrt(rvar + bn.eps)
    w_f = (w * scale[:, None, None]).astype(np.float32)
    b_f = ((b - rmean) * scale + beta).astype(np.float32)
    return w_f, b_f


def extract_folded_graph(model: AzeraSTTNano):
    """Lower AzeraSTTNano into a flat list of AZS1 ops with folded BN weights."""
    model.eval()
    ops = []
    # Tensor metadata: name -> (channels, time_div)
    tinfo = {"input": (AZS_N_MELS, 1)}

    def add_conv_bn(name_in: str, mod: CausalConv1dBNAct, name_out: str, is_dw: bool = False):
        w, b = fold_conv_bn(mod.conv, mod.bn)
        in_ch, in_td = tinfo[name_in]
        out_ch = w.shape[0]
        out_td = in_td * mod.stride
        ops.append({
            "type": AZS_OP_DWCONV1D if is_dw else AZS_OP_CONV1D,
            "in": name_in,
            "in2": None,
            "out": name_out,
            "in_ch": in_ch,
            "out_ch": out_ch,
            "kernel": mod.kernel,
            "stride": mod.stride,
            "act_type": AZS_ACT_RELU6 if mod.relu6 else AZS_ACT_NONE,
            "in_time_div": in_td,
            "w": w,
            "b": b,
        })
        tinfo[name_out] = (out_ch, out_td)

    add_conv_bn("input", model.stem0, "stem0", is_dw=False)
    add_conv_bn("stem0", model.stem1, "stem1", is_dw=False)
    add_conv_bn("stem1", model.proj, "res_0", is_dw=False)

    cur = "res_0"
    for bi, blk in enumerate(model.blocks):
        dw_out = f"b{bi}_dw"
        pw_out = f"b{bi}_pw"
        add_out = f"res_{bi + 1}"
        add_conv_bn(cur, blk.dw, dw_out, is_dw=True)
        add_conv_bn(dw_out, blk.pw, pw_out, is_dw=False)
        ch, td = tinfo[cur]
        ops.append({
            "type": AZS_OP_ADD,
            "in": cur,
            "in2": pw_out,
            "out": add_out,
            "in_ch": ch,
            "out_ch": ch,
            "kernel": 1,
            "stride": 1,
            "act_type": AZS_ACT_RELU6,
            "in_time_div": td,
        })
        tinfo[add_out] = (ch, td)
        cur = add_out

    w_h = model.head.weight.detach().cpu().numpy().astype(np.float32)  # [V, C, 1]
    b_h = model.head.bias.detach().cpu().numpy().astype(np.float32)
    ch, td = tinfo[cur]
    ops.append({
        "type": AZS_OP_LINEAR_CTC,
        "in": cur,
        "in2": None,
        "out": "logits",
        "in_ch": ch,
        "out_ch": w_h.shape[0],
        "kernel": 1,
        "stride": 1,
        "act_type": AZS_ACT_NONE,
        "in_time_div": td,
        "w": w_h,
        "b": b_h,
    })
    tinfo["logits"] = (w_h.shape[0], td)
    return ops, tinfo


def compute_asym_qparams(vmin: float, vmax: float):
    vmin = min(float(vmin), 0.0)
    vmax = max(float(vmax), 0.0)
    if vmax - vmin < 1e-6:
        return 1.0 / 127.0, 0
    scale = (vmax - vmin) / 255.0
    zp = int(round(-128.0 - vmin / scale))
    zp = max(-128, min(127, zp))
    return float(scale), int(zp)


def encode_smmulr_mult(real_mult: float):
    assert real_mult > 0.0
    m_shift = 0
    v = real_mult
    while v < 0.25:
        v *= 2.0
        m_shift += 1
    while v >= 0.5:
        v *= 0.5
        m_shift -= 1
    q_mult = int(round(v * (1 << 32)))
    if q_mult >= (1 << 31):
        q_mult >>= 1
        m_shift -= 1
    q_mult = max(1 << 30, min((1 << 31) - 1, q_mult))
    return int(q_mult), int(m_shift)


def calibrate_and_quantize(ops, calib_items, mean: np.ndarray, std: np.ndarray,
                           in_clip: float = 4.0, device: str = "cuda"):
    """Run FP32 folded graph on real Q15-Mel calibration utterances and quantize all ops."""
    # Exact input quantization: symmetric [-in_clip, +in_clip] -> [-127, 127], zp = 0
    in_scale = float(in_clip) / 127.0
    in_zp = 0

    # mel_q_mul[40], mel_q_add[40] mapping log2_q8 -> INT8 via ((l2*mul + add + 32768) >> 16)
    mel_q_mul = np.round(65536.0 / (std.astype(np.float64) * in_scale)).astype(np.int32)
    mel_q_add = np.round((-mean.astype(np.float64) / (std.astype(np.float64) * in_scale) + in_zp) * 65536.0).astype(np.int32)

    # Collect activation ranges on exact integer-quantized Q15 Mel inputs!
    stats = {}
    rng = np.random.default_rng(123)
    with torch.no_grad():
        for it in calib_items:
            mel_i8 = log2_q8_to_mel_i8(it["mel_l2"].astype(np.int32), mel_q_mul, mel_q_add)
            T = (mel_i8.shape[0] // AZS_SUBSAMPLE) * AZS_SUBSAMPLE
            if T < AZS_SUBSAMPLE:
                continue
            x0 = (mel_i8[:T].astype(np.float32) - in_zp) * in_scale  # [T, 40]
            tensors = {"input": torch.from_numpy(x0.T).unsqueeze(0).to(device)}
            for op in ops:
                t = op["type"]
                if t in (AZS_OP_CONV1D, AZS_OP_DWCONV1D, AZS_OP_LINEAR_CTC):
                    xi = tensors[op["in"]]
                    if op["kernel"] > 1:
                        xi = F.pad(xi, (op["kernel"] - 1, 0), value=0.0)
                    wt = torch.from_numpy(op["w"]).to(device)
                    bt = torch.from_numpy(op["b"]).to(device)
                    groups = op["in_ch"] if t == AZS_OP_DWCONV1D else 1
                    yi = F.conv1d(xi, wt, bt, stride=op["stride"], groups=groups)
                    if op["act_type"] == AZS_ACT_RELU6:
                        yi = F.relu6(yi)
                    tensors[op["out"]] = yi
                elif t == AZS_OP_ADD:
                    yi = tensors[op["in"]] + tensors[op["in2"]]
                    if op["act_type"] == AZS_ACT_RELU6:
                        yi = F.relu6(yi)
                    tensors[op["out"]] = yi

                arr = tensors[op["out"]].detach().cpu().numpy().ravel()
                samp = arr[rng.choice(arr.size, min(arr.size, 2048), replace=False)]
                lo, hi = float(arr.min()), float(arr.max())
                o = op["out"]
                if o not in stats:
                    stats[o] = [lo, hi, [samp]]
                else:
                    stats[o][0] = min(stats[o][0], lo)
                    stats[o][1] = max(stats[o][1], hi)
                    stats[o][2].append(samp)

    tquant = {"input": (in_scale, in_zp)}
    for op in ops:
        o = op["out"]
        lo, hi, samps = stats[o]
        all_s = np.concatenate(samps)
        if op["act_type"] == AZS_ACT_RELU6:
            # Post-ReLU6 tensor lives in [0, 6]; use [0, min(6, p99.98)] for full 256-level resolution!
            hi_p = float(np.percentile(all_s, 99.98))
            vmax = max(1.0, min(6.0, hi_p))
            tquant[o] = compute_asym_qparams(0.0, vmax)
        elif op["type"] == AZS_OP_LINEAR_CTC:
            # Preserve peak CTC logits tightly without extreme negative tail waste
            p_lo = float(np.percentile(all_s, 0.1))
            p_hi = max(hi, float(np.percentile(all_s, 99.99)))
            tquant[o] = compute_asym_qparams(p_lo, p_hi)
        else:
            p_lo = float(np.percentile(all_s, 0.05))
            p_hi = float(np.percentile(all_s, 99.95))
            tquant[o] = compute_asym_qparams(p_lo, p_hi)

    qops = []
    for op in ops:
        qop = dict(op)
        t = op["type"]
        in_s, in_z = tquant[op["in"]]
        out_s, out_z = tquant[op["out"]]
        qop["in_zp"] = int(in_z)
        qop["in2_zp"] = 0
        qop["out_zp"] = int(out_z)
        if op["act_type"] == AZS_ACT_RELU6:
            act_max = int(round(6.0 / out_s + out_z))
            act_max = max(out_z, min(127, act_max))
        else:
            act_max = 127
        qop["act_max_q"] = int(act_max)

        if t in (AZS_OP_CONV1D, AZS_OP_LINEAR_CTC):
            # PyTorch [OC, IC, K] -> AZS1 [OC, K, IC]
            w_oki = np.ascontiguousarray(op["w"].transpose(0, 2, 1))
            oc, k, ic = w_oki.shape
            flat = w_oki.reshape(oc, k * ic).astype(np.float64)
            b = op["b"].astype(np.float64)

            max_abs = np.max(np.abs(flat), axis=1)
            min_sw_bias = np.abs(b) / (in_s * 1.0e7)
            s_w = np.maximum(np.maximum(max_abs / 127.0, min_sw_bias), 1e-6)
            q_w = np.clip(np.round(flat / s_w[:, None]), -127, 127).astype(np.int8)

            w_sum = np.sum(q_w.astype(np.int64), axis=1)
            bias_i32 = np.round(b / (in_s * s_w) - in_z * w_sum).astype(np.int32)
            q_mult = np.zeros(oc, dtype=np.int32)
            m_shift = np.zeros(oc, dtype=np.int8)
            for c in range(oc):
                qm, ms = encode_smmulr_mult(float((in_s * s_w[c]) / out_s))
                q_mult[c] = qm
                m_shift[c] = ms

            qop["q_w"] = np.ascontiguousarray(q_w.reshape(oc, k, ic))
            qop["bias_i32"] = bias_i32
            qop["q_mult"] = q_mult
            qop["m_shift"] = m_shift
            qop["add_m1"] = 0
            qop["add_m2"] = 0

        elif t == AZS_OP_DWCONV1D:
            # PyTorch [C, 1, K] -> AZS1 [C, K]
            w_ck = np.ascontiguousarray(op["w"][:, 0, :]).astype(np.float64)
            oc, k = w_ck.shape
            b = op["b"].astype(np.float64)

            max_abs = np.max(np.abs(w_ck), axis=1)
            min_sw_bias = np.abs(b) / (in_s * 1.0e7)
            s_w = np.maximum(np.maximum(max_abs / 127.0, min_sw_bias), 1e-6)
            q_w = np.clip(np.round(w_ck / s_w[:, None]), -127, 127).astype(np.int8)

            w_sum = np.sum(q_w.astype(np.int64), axis=1)
            bias_i32 = np.round(b / (in_s * s_w) - in_z * w_sum).astype(np.int32)
            q_mult = np.zeros(oc, dtype=np.int32)
            m_shift = np.zeros(oc, dtype=np.int8)
            for c in range(oc):
                qm, ms = encode_smmulr_mult(float((in_s * s_w[c]) / out_s))
                q_mult[c] = qm
                m_shift[c] = ms

            qop["q_w"] = np.ascontiguousarray(q_w)
            qop["bias_i32"] = bias_i32
            qop["q_mult"] = q_mult
            qop["m_shift"] = m_shift
            qop["add_m1"] = 0
            qop["add_m2"] = 0

        elif t == AZS_OP_ADD:
            in2_s, in2_z = tquant[op["in2"]]
            qop["in2_zp"] = int(in2_z)
            qop["add_m1"] = int(round((in_s / out_s) * 16384.0))
            qop["add_m2"] = int(round((in2_s / out_s) * 16384.0))
            assert abs(qop["add_m1"]) <= 65536 and abs(qop["add_m2"]) <= 65536

        qops.append(qop)

    return qops, tquant, mel_q_mul, mel_q_add


# ---------------------------------------------------------------------------
# Slot Allocator & AZS1 Binary Exporter (Exact Match to azera_stt.h / .c)
# ---------------------------------------------------------------------------
def allocate_slots_azs1(qops, tinfo):
    """Liveness-based slot allocator matching azera_stt.c slot_ch/slot_tdiv rules."""
    last_use = {}
    for idx, op in enumerate(qops):
        last_use[op["in"]] = idx
        if op["in2"] is not None:
            last_use[op["in2"]] = idx
    last_use["logits"] = len(qops) + 1

    name_to_slot = {}
    slots = []       # list of (ch, tdiv)
    live_until = []  # last op idx using this slot

    def alloc(name: str, cur_idx: int):
        ch, td = tinfo[name]
        # Reuse a dead slot with EXACT same (ch, tdiv) so azera_stt.c validator passes strictly!
        for s_idx, (sch, std) in enumerate(slots):
            if live_until[s_idx] < cur_idx and sch == ch and std == td:
                live_until[s_idx] = last_use.get(name, cur_idx)
                name_to_slot[name] = s_idx
                return s_idx
        s_idx = len(slots)
        slots.append((ch, td))
        live_until.append(last_use.get(name, cur_idx))
        name_to_slot[name] = s_idx
        return s_idx

    alloc("input", -1)
    assert name_to_slot["input"] == 0

    for idx, op in enumerate(qops):
        # Keep input slots locked during op execution (avoid in-place aliasing!)
        in_sls = {name_to_slot[op["in"]]}
        if op["in2"] is not None:
            in_sls.add(name_to_slot[op["in2"]])
        saved = {sl: live_until[sl] for sl in in_sls}
        for sl in in_sls:
            if live_until[sl] < idx:
                live_until[sl] = idx
        alloc(op["out"], idx)
        for sl, val in saved.items():
            live_until[sl] = val

    assert len(slots) <= 16, f"Too many slots: {len(slots)}"
    return name_to_slot, slots


def write_azs1_binary(out_path: Path, qops, tinfo, mel_q_mul: np.ndarray, mel_q_add: np.ndarray,
                      max_chunk_t: int = AZS_MAX_CHUNK_T):
    name_to_slot, slots = allocate_slots_azs1(qops, tinfo)
    out_slot = name_to_slot["logits"]

    # Build vocab table: uint16 off[V+1] + UTF-8 bytes
    utf8_pieces = [tok.encode("utf-8") for tok in VOCAB_TOKENS]
    assert utf8_pieces[0] == b""
    v_offs = [0]
    v_body = bytearray()
    for p in utf8_pieces:
        v_body.extend(p)
        v_offs.append(len(v_body))
    vocab_blob = struct.pack(f"<{len(v_offs)}H", *v_offs) + bytes(v_body)
    while len(vocab_blob) % 4 != 0:
        vocab_blob += b"\x00"

    # Build slot table: num_slots * {uint32 ch, uint32 tdiv}
    slot_blob = bytearray()
    for ch, td in slots:
        slot_blob.extend(struct.pack("<II", int(ch), int(td)))

    # Build weight blob & 64-byte op records (all 4-byte aligned for ARMv7 SMLAD!)
    weight_blob = bytearray()

    def append_aligned(data: bytes) -> int:
        while len(weight_blob) % 4 != 0:
            weight_blob.append(0)
        off = len(weight_blob)
        weight_blob.extend(data)
        while len(weight_blob) % 4 != 0:
            weight_blob.append(0)
        return off

    op_blob = bytearray()
    total_params = 0
    total_macs_per_sec = 0

    for op in qops:
        t = op["type"]
        in_sl = name_to_slot[op["in"]]
        in2_sl = name_to_slot[op["in2"]] if op["in2"] is not None else 0
        out_sl = name_to_slot[op["out"]]
        w_off = b_off = m_off = s_off = 0

        if t in (AZS_OP_CONV1D, AZS_OP_DWCONV1D, AZS_OP_LINEAR_CTC):
            w_off = append_aligned(op["q_w"].tobytes())
            b_off = append_aligned(op["bias_i32"].tobytes())
            m_off = append_aligned(op["q_mult"].tobytes())
            s_off = append_aligned(op["m_shift"].tobytes())
            total_params += op["q_w"].size
            out_fps = 100 // (op["in_time_div"] * op["stride"])
            total_macs_per_sec += op["q_w"].size * out_fps

        rec = struct.pack(
            "<BBBBHHBBBBbbbbIIIIii6I",
            t, in_sl, in2_sl, out_sl,
            int(op["in_ch"]), int(op["out_ch"]),
            int(op["kernel"]), int(op["stride"]),
            int(op["act_type"]), int(op["in_time_div"]),
            int(op["in_zp"]), int(op["in2_zp"]),
            int(op["out_zp"]), int(op["act_max_q"]),
            w_off, b_off, m_off, s_off,
            int(op["add_m1"]), int(op["add_m2"]),
            0, 0, 0, 0, 0, 0,
        )
        assert len(rec) == AZS1_OP_REC_BYTES
        op_blob.extend(rec)

    slot_off = AZS1_HDR_BYTES
    op_off = slot_off + len(slot_blob)
    vocab_off = op_off + len(op_blob)
    weight_off = vocab_off + len(vocab_blob)
    assert weight_off % 4 == 0

    header = bytearray()
    header.extend(struct.pack(
        "<4sIIIIIII",
        AZS1_MAGIC, AZS1_VERSION, AZS_N_MELS,
        len(qops), len(slots), len(VOCAB_TOKENS),
        AZS_SUBSAMPLE, max_chunk_t,
    ))
    assert len(header) == 0x20
    header.extend(mel_q_mul.astype("<i4").tobytes())
    assert len(header) == 0xC0
    header.extend(mel_q_add.astype("<i4").tobytes())
    assert len(header) == 0x160
    header.extend(struct.pack(
        "<IIIIIIII",
        out_slot, slot_off, op_off,
        vocab_off, len(vocab_blob),
        weight_off, len(weight_blob), 0,
    ))
    assert len(header) == AZS1_HDR_BYTES

    full_bin = bytes(header) + bytes(slot_blob) + bytes(op_blob) + bytes(vocab_blob) + bytes(weight_blob)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(full_bin)

    # Compute exact scratch RAM matching azera_stt_scratch_bytes()
    scratch = 0
    for ch, td in slots:
        scratch = (scratch + 15) & ~15
        scratch += (max_chunk_t // td) * ch
    for op in qops:
        if op["type"] in (AZS_OP_CONV1D, AZS_OP_DWCONV1D) and op["kernel"] > 1:
            scratch = (scratch + 15) & ~15
            scratch += (op["kernel"] - 1) * op["in_ch"]
    scratch = ((scratch + 15) & ~15) + 16

    stats = {
        "file_bytes": len(full_bin),
        "total_params": total_params,
        "num_ops": len(qops),
        "num_slots": len(slots),
        "vocab_size": len(VOCAB_TOKENS),
        "macs_per_sec": total_macs_per_sec,
        "scratch_bytes": scratch,
    }
    return stats


# ---------------------------------------------------------------------------
# Pure-Integer Python AZS1 Streaming Reference Simulator (Bit-Exact C Mirror!)
# ---------------------------------------------------------------------------
def smmulr_i32_np(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    prod = a.astype(np.int64) * b.astype(np.int64) + 0x80000000
    return (prod >> 32).astype(np.int32)


def requant_azs1_np(acc: np.ndarray, mult: np.ndarray, shift: np.ndarray,
                    out_zp: int, act_type: int, act_max_q: int) -> np.ndarray:
    v = smmulr_i32_np(acc, mult)
    pos = shift > 0
    neg = shift < 0
    if np.any(pos):
        sh = np.where(pos, shift, 1).astype(np.int64)
        v_pos = (v.astype(np.int64) + (np.int64(1) << (sh - 1))) >> sh
        v_pos = np.where(shift > 31, 0, v_pos).astype(np.int32)
        v = np.where(pos, v_pos, v)
    if np.any(neg):
        ls = np.minimum(np.where(neg, -shift, 0).astype(np.int32), 20)
        vc = np.clip(v, -256, 256)
        v_neg = (vc * (np.int32(1) << ls)).astype(np.int32)
        v = np.where(neg, v_neg, v)
    v = v + int(out_zp)
    if act_type == AZS_ACT_RELU6:
        v = np.clip(v, int(out_zp), int(act_max_q))
    v = np.clip(v, -128, 127)
    return v.astype(np.int8)


class AZS1Simulator:
    """Bit-exact pure-integer simulator loading directly from an AZS1 binary file."""
    def __init__(self, bin_bytes: bytes):
        self.data = bin_bytes
        magic, ver, n_mels, num_ops, num_slots, vocab_size, sub, max_chunk_t = struct.unpack_from("<4sIIIIIII", bin_bytes, 0)
        assert magic == AZS1_MAGIC and ver == AZS1_VERSION and n_mels == AZS_N_MELS
        self.num_ops = num_ops
        self.num_slots = num_slots
        self.vocab_size = vocab_size
        self.subsample = sub
        self.max_chunk_t = max_chunk_t
        self.mel_q_mul = np.frombuffer(bin_bytes, dtype="<i4", count=AZS_N_MELS, offset=0x20).copy()
        self.mel_q_add = np.frombuffer(bin_bytes, dtype="<i4", count=AZS_N_MELS, offset=0xC0).copy()
        (self.out_slot, self.slot_off, self.op_off,
         self.vocab_off, self.vocab_bytes,
         self.weight_off, self.weight_bytes, _) = struct.unpack_from("<IIIIIIII", bin_bytes, 0x160)

        self.slots_desc = []
        for s in range(num_slots):
            ch, td = struct.unpack_from("<II", bin_bytes, self.slot_off + s * 8)
            self.slots_desc.append((ch, td))

        v_hdr = (vocab_size + 1) * 2
        v_offs = struct.unpack_from(f"<{vocab_size + 1}H", bin_bytes, self.vocab_off)
        v_str = bin_bytes[self.vocab_off + v_hdr:self.vocab_off + self.vocab_bytes]
        self.vocab = [v_str[v_offs[i]:v_offs[i + 1]].decode("utf-8") for i in range(vocab_size)]

        self.ops = []
        for i in range(num_ops):
            vals = struct.unpack_from("<BBBBHHBBBBbbbbIIIIii", bin_bytes, self.op_off + i * AZS1_OP_REC_BYTES)
            (op_type, in_sl, in2_sl, out_sl, in_ch, out_ch, kernel, stride,
             act_type, in_tdiv, in_zp, in2_zp, out_zp, act_max_q,
             w_off, b_off, m_off, s_off, add_m1, add_m2) = vals
            rec = {
                "type": op_type, "in_sl": in_sl, "in2_sl": in2_sl, "out_sl": out_sl,
                "in_ch": in_ch, "out_ch": out_ch, "kernel": kernel, "stride": stride,
                "act_type": act_type, "in_tdiv": in_tdiv,
                "in_zp": in_zp, "in2_zp": in2_zp, "out_zp": out_zp, "act_max_q": act_max_q,
                "add_m1": add_m1, "add_m2": add_m2,
            }
            wb = self.weight_off
            if op_type in (AZS_OP_CONV1D, AZS_OP_LINEAR_CTC):
                rec["w"] = np.frombuffer(bin_bytes, dtype=np.int8, count=out_ch * kernel * in_ch, offset=wb + w_off).reshape(out_ch, kernel, in_ch)
                rec["b"] = np.frombuffer(bin_bytes, dtype="<i4", count=out_ch, offset=wb + b_off)
                rec["m"] = np.frombuffer(bin_bytes, dtype="<i4", count=out_ch, offset=wb + m_off)
                rec["s"] = np.frombuffer(bin_bytes, dtype=np.int8, count=out_ch, offset=wb + s_off)
            elif op_type == AZS_OP_DWCONV1D:
                rec["w"] = np.frombuffer(bin_bytes, dtype=np.int8, count=out_ch * kernel, offset=wb + w_off).reshape(out_ch, kernel)
                rec["b"] = np.frombuffer(bin_bytes, dtype="<i4", count=out_ch, offset=wb + b_off)
                rec["m"] = np.frombuffer(bin_bytes, dtype="<i4", count=out_ch, offset=wb + m_off)
                rec["s"] = np.frombuffer(bin_bytes, dtype=np.int8, count=out_ch, offset=wb + s_off)
            self.ops.append(rec)

        self.reset()

    def reset(self):
        self.rings = []
        for op in self.ops:
            if op["type"] in (AZS_OP_CONV1D, AZS_OP_DWCONV1D) and op["kernel"] > 1:
                self.rings.append(np.full((op["kernel"] - 1, op["in_ch"]), op["in_zp"], dtype=np.int8))
            else:
                self.rings.append(None)
        self.ctc_prev = 0

    def run_mel_chunk(self, mel_i8: np.ndarray):
        """Run one chunk [n_frames, 40] int8 -> returns (logits_i8 [n_frames/sub, V], new_utf8)."""
        n_frames = mel_i8.shape[0]
        assert 0 < n_frames <= self.max_chunk_t and (n_frames % self.subsample == 0)
        slot_buf = [None] * self.num_slots
        slot_buf[0] = np.ascontiguousarray(mel_i8, dtype=np.int8)

        for idx, op in enumerate(self.ops):
            t = op["type"]
            t_in = n_frames // op["in_tdiv"]
            inp = slot_buf[op["in_sl"]]
            if t in (AZS_OP_CONV1D, AZS_OP_LINEAR_CTC):
                k = op["kernel"]
                st = op["stride"]
                t_out = t_in // st
                ic = op["in_ch"]
                oc = op["out_ch"]
                if k > 1:
                    hist = self.rings[idx]
                    seq = np.concatenate([hist, inp], axis=0)  # [k-1 + t_in, ic]
                    cols = [seq[t0:t0 + k].reshape(-1) for t0 in range(0, t_out * st, st)]
                    col = np.stack(cols, axis=0).astype(np.int32)  # [t_out, k*ic]
                    self.rings[idx] = seq[-hist.shape[0]:].copy()
                else:
                    col = inp[::st].astype(np.int32)  # [t_out, ic]
                w2 = op["w"].reshape(oc, k * ic).astype(np.int32)
                acc = (col @ w2.T).astype(np.int32) + op["b"][None, :]
                slot_buf[op["out_sl"]] = requant_azs1_np(
                    acc, op["m"][None, :], op["s"][None, :],
                    op["out_zp"], op["act_type"], op["act_max_q"],
                )
            elif t == AZS_OP_DWCONV1D:
                k = op["kernel"]
                st = op["stride"]
                t_out = t_in // st
                ch = op["in_ch"]
                if k > 1:
                    hist = self.rings[idx]
                    seq = np.concatenate([hist, inp], axis=0)  # [k-1 + t_in, ch]
                    acc = np.broadcast_to(op["b"][None, :], (t_out, ch)).astype(np.int32).copy()
                    for j in range(k):
                        taps = seq[j:j + t_out * st:st].astype(np.int32)
                        acc += taps * op["w"][:, j][None, :].astype(np.int32)
                    self.rings[idx] = seq[-hist.shape[0]:].copy()
                else:
                    acc = inp[::st].astype(np.int32) * op["w"][:, 0][None, :].astype(np.int32) + op["b"][None, :]
                slot_buf[op["out_sl"]] = requant_azs1_np(
                    acc, op["m"][None, :], op["s"][None, :],
                    op["out_zp"], op["act_type"], op["act_max_q"],
                )
            elif t == AZS_OP_ADD:
                a = inp.astype(np.int32) - int(op["in_zp"])
                b = slot_buf[op["in2_sl"]].astype(np.int32) - int(op["in2_zp"])
                v = ((a * int(op["add_m1"]) + b * int(op["add_m2"]) + 8192) >> 14) + int(op["out_zp"])
                if op["act_type"] == AZS_ACT_RELU6:
                    v = np.clip(v, int(op["out_zp"]), int(op["act_max_q"]))
                slot_buf[op["out_sl"]] = np.clip(v, -128, 127).astype(np.int8)

        logits = slot_buf[self.out_slot]
        pieces = []
        for row in logits:
            best_tok = int(np.argmax(row))
            if best_tok != 0 and best_tok != self.ctc_prev:
                pieces.append(self.vocab[best_tok])
            self.ctc_prev = best_tok
        return logits, "".join(pieces)

    def transcribe_log2_q8_streaming(self, mel_l2: np.ndarray):
        """Stream an entire utterance in max_chunk_t chunks (exact match to C streaming)."""
        self.reset()
        mel_i8 = log2_q8_to_mel_i8(mel_l2.astype(np.int32), self.mel_q_mul, self.mel_q_add)
        T = mel_i8.shape[0]
        all_logits = []
        out_txt = []
        pos = 0
        while pos < T:
            end = min(T, pos + self.max_chunk_t)
            chunk = mel_i8[pos:end]
            rem = chunk.shape[0]
            if rem % self.subsample != 0:
                pad_n = ((rem + self.subsample - 1) // self.subsample) * self.subsample - rem
                pad_rows = np.repeat(chunk[-1:], pad_n, axis=0)
                chunk = np.concatenate([chunk, pad_rows], axis=0)
            lg, txt = self.run_mel_chunk(chunk)
            all_logits.append(lg)
            out_txt.append(txt)
            pos = end
        return np.concatenate(all_logits, axis=0), "".join(out_txt)


# ---------------------------------------------------------------------------
# Main CLI Entry Point
# ---------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser(description="Train & export AzeraSTT-Nano pure static-INT8 ('AZS1')")
    ap.add_argument("--out-bin", type=Path,
                    default=Path(r"d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\azera-stt-int8.bin"))
    ap.add_argument("--work-dir", type=Path,
                    default=Path(r"C:\Users\Matteo\.gemini\antigravity\brain\9109e70b-f627-48c6-8540-c4e3d61ea642\scratch"))
    ap.add_argument("--fleurs-root", type=Path, default=None)
    ap.add_argument("--librispeech-tgz", type=Path, default=None)
    ap.add_argument("--channels", type=int, default=320)
    ap.add_argument("--blocks", type=int, default=12)
    ap.add_argument("--kernel", type=int, default=11)
    ap.add_argument("--epochs", type=int, default=90)
    ap.add_argument("--batch-size", type=int, default=48)
    ap.add_argument("--lr", type=float, default=2.5e-3)
    ap.add_argument("--in-clip", type=float, default=4.0)
    ap.add_argument("--skip-train", action="store_true", help="Load existing best checkpoint and only calibrate/export")
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()

    random.seed(args.seed)
    np.random.seed(args.seed)
    torch.manual_seed(args.seed)
    device = "cuda" if torch.cuda.is_available() else "cpu"
    if device == "cuda":
        # Avoid cuDNN exhaustive autotuning thrashing on variable-length 1D audio batches
        torch.backends.cudnn.benchmark = False
        torch.backends.cuda.matmul.allow_tf32 = True
        torch.backends.cudnn.allow_tf32 = True
    print(f"[ENV] torch={torch.__version__} device={device}"
          + (f" ({torch.cuda.get_device_name(0)})" if device == "cuda" else ""))

    # 1. Self-test vectorized vs scalar Q15 DSP frontend (must be bit-exact max_diff == 0)
    rng = np.random.default_rng(7)
    test_pcm = rng.integers(-32768, 32768, size=(5, AZS_WIN_SAMPLES), dtype=np.int16)
    vec_l2 = pcm_frames_to_log2_q8(test_pcm)
    for k in range(5):
        sc_l2 = pcm400_to_log2_q8_scalar_ref(test_pcm[k])
        diff = int(np.max(np.abs(vec_l2[k] - sc_l2)))
        assert diff == 0, f"Q15 DSP frontend vector vs scalar mismatch: {diff}"
    print("[DSP] Q15 FFT + 40-bin HTK Mel + log2_q8 vectorized vs scalar self-test: PASS (max_diff = 0)")

    # 2. Load multilingual dataset
    cache_path = args.work_dir / "mel_cache_q15.pt"
    ls_tgz = args.librispeech_tgz or (args.work_dir / "data" / "dev-clean.tar.gz")
    items, mean, std = load_or_build_dataset(cache_path, args.fleurs_root, ls_tgz)

    lang_dist = {}
    for it in items:
        lang_dist[it["lang"]] = lang_dist.get(it["lang"], 0) + 1
    tot_hr = sum(it["dur"] for it in items) / 3600.0
    print(f"[DATA] Total: {len(items)} utts ({tot_hr:.2f} hr) | per-lang: {lang_dist}")

    train_items, val_items = stratified_split(items, val_frac=0.08, seed=args.seed)
    print(f"[DATA] Split: {len(train_items)} train / {len(val_items)} held-out val")

    # 3. Build & train AzeraSTT-Nano
    model = AzeraSTTNano(
        vocab_size=len(VOCAB_TOKENS),
        channels=args.channels,
        num_blocks=args.blocks,
        kernel=args.kernel,
        drop=0.12,
    )
    n_params = sum(p.numel() for p in model.parameters())
    print(f"[MODEL] AzeraSTT-Nano: C={args.channels} blocks={args.blocks} k={args.kernel} "
          f"vocab={len(VOCAB_TOKENS)} params={n_params:,}")

    ckpt_path = args.work_dir / "azera_stt_nano_best.pt"
    train_sec = 0.0
    if args.skip_train and ckpt_path.exists():
        model.load_state_dict(torch.load(ckpt_path, map_location="cpu", weights_only=True))
        model.to(device)
        print(f"[TRAIN] Loaded existing checkpoint: {ckpt_path}")
    else:
        model, best_cer, train_sec = train_model(
            model, train_items, val_items, mean, std,
            epochs=args.epochs, batch_size=args.batch_size, lr=args.lr,
            device=device, in_clip=args.in_clip, ckpt_path=ckpt_path,
        )
        print(f"[TRAIN] Done in {train_sec:.1f}s | Best Val FP32 CER={best_cer*100:.2f}%")

    # 4. Fold BN, calibrate static INT8, and export AZS1 binary
    ops, tinfo = extract_folded_graph(model)
    calib_pool = train_items[:min(128, len(train_items))]
    qops, tquant, mel_q_mul, mel_q_add = calibrate_and_quantize(
        ops, calib_pool, mean, std, in_clip=args.in_clip, device=device,
    )
    stats = write_azs1_binary(args.out_bin, qops, tinfo, mel_q_mul, mel_q_add, max_chunk_t=AZS_MAX_CHUNK_T)
    rtf_est = stats["macs_per_sec"] / 200_000_000.0  # ~200M INT8 MACs/s on OMAP3530 SMLAD
    print(
        f"[EXPORT] Wrote {args.out_bin} ({stats['file_bytes']:,} bytes = {stats['file_bytes']/1e6:.2f} MB)\n"
        f"         params={stats['total_params']:,} ops={stats['num_ops']} slots={stats['num_slots']} "
        f"vocab={stats['vocab_size']}\n"
        f"         MACs/sec={stats['macs_per_sec']/1e6:.2f}M -> est OMAP3530 RTF={rtf_est:.3f} | "
        f"scratch_RAM={stats['scratch_bytes']:,} bytes ({stats['scratch_bytes']/1024:.1f} KiB)"
    )

    # 5. Pure-integer AZS1 streaming verification & FP32 vs INT8 parity check
    sim = AZS1Simulator(args.out_bin.read_bytes())
    model.eval()
    fp32_refs, fp32_hyps, int8_hyps = [], [], []
    per_lang_fp32 = {}
    per_lang_int8 = {}
    samples_by_lang = {}
    cos_sims = []
    in_scale = args.in_clip / 127.0

    for it in val_items:
        l2 = it["mel_l2"].astype(np.int32)
        mel_i8 = log2_q8_to_mel_i8(l2, mel_q_mul, mel_q_add)
        # Pad tail identically to streaming simulator
        T = mel_i8.shape[0]
        if T % AZS_SUBSAMPLE != 0:
            pad_n = ((T + AZS_SUBSAMPLE - 1) // AZS_SUBSAMPLE) * AZS_SUBSAMPLE - T
            mel_i8_pad = np.concatenate([mel_i8, np.repeat(mel_i8[-1:], pad_n, axis=0)], axis=0)
        else:
            mel_i8_pad = mel_i8
        x_fp32 = torch.from_numpy((mel_i8_pad.astype(np.float32) * in_scale).T).unsqueeze(0).to(device)
        with torch.no_grad():
            lg_fp32 = model(x_fp32)[0].cpu().numpy().T  # [T_out, V]
        hyp_fp32 = ctc_greedy_decode(np.argmax(lg_fp32, axis=1))

        lg_int8, hyp_int8 = sim.transcribe_log2_q8_streaming(l2)
        assert lg_int8.shape == lg_fp32.shape

        # Dequantized cosine similarity between FP32 and INT8 logits
        out_s, out_z = tquant["logits"]
        lg_i8_f = (lg_int8.astype(np.float32) - out_z) * out_s
        a = lg_fp32.ravel()
        b = lg_i8_f.ravel()
        cos = float(np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-8))
        cos_sims.append(cos)

        ref = it["text"]
        lg = it["lang"]
        fp32_refs.append(ref)
        fp32_hyps.append(hyp_fp32)
        int8_hyps.append(hyp_int8)
        per_lang_fp32.setdefault(lg, ([], []))[0].append(ref)
        per_lang_fp32[lg][1].append(hyp_fp32)
        per_lang_int8.setdefault(lg, ([], []))[0].append(ref)
        per_lang_int8[lg][1].append(hyp_int8)
        if len(samples_by_lang.setdefault(lg, [])) < 3:
            samples_by_lang[lg].append((it["utt_id"], ref, hyp_fp32, hyp_int8))

    cer_f, wer_f = compute_cer_wer(fp32_refs, fp32_hyps)
    cer_q, wer_q = compute_cer_wer(fp32_refs, int8_hyps)
    print(f"\n[PARITY] Held-out Val ({len(val_items)} utts):")
    print(f"  FP32: CER={cer_f*100:.2f}%  WER={wer_f*100:.2f}%")
    print(f"  INT8: CER={cer_q*100:.2f}%  WER={wer_q*100:.2f}%  (delta CER={(cer_q-cer_f)*100:+.2f}%, mean logit cos={np.mean(cos_sims):.5f})")
    for lg in sorted(per_lang_fp32):
        cf, wf = compute_cer_wer(*per_lang_fp32[lg])
        cq, wq = compute_cer_wer(*per_lang_int8[lg])
        print(f"  [{lg}] FP32 CER={cf*100:.2f}% WER={wf*100:.2f}% | INT8 CER={cq*100:.2f}% WER={wq*100:.2f}%")

    print("\n[SAMPLES] Held-out Multilingual Transcriptions (REF / FP32 / INT8):")
    for lg in sorted(samples_by_lang):
        for uid, ref, hf, hq in samples_by_lang[lg]:
            print(f"  [{lg}] {uid}")
            print(f"       REF : {ref}")
            print(f"       FP32: {hf}")
            print(f"       INT8: {hq}")

    # 6. Dump bit-exact C host verification test vectors (WAV + reference mel_i8 + logits_i8 + utf8)
    ref_dir = args.work_dir / "c_verify"
    ref_dir.mkdir(parents=True, exist_ok=True)
    # Synthesize a rich deterministic multi-tone + chirp 16 kHz PCM test signal (1.0 s = 16000 samples)
    t_ax = np.arange(16000, dtype=np.float64) / 16000.0
    sig = (
        0.35 * np.sin(2.0 * np.pi * (220.0 + 900.0 * t_ax) * t_ax)
        + 0.25 * np.sin(2.0 * np.pi * 1350.0 * t_ax)
        + 0.20 * np.sin(2.0 * np.pi * 3100.0 * t_ax)
    )
    pcm_ref = np.clip(np.round(sig * 28000.0), -32768, 32767).astype(np.int16)
    wav_path = ref_dir / "ref_signal.wav"
    with wave.open(str(wav_path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(AZS_SAMPLE_RATE)
        wf.writeframes(pcm_ref.tobytes())

    frames_ref = pcm_to_frames(pcm_ref, flush_tail=True)
    l2_ref = pcm_frames_to_log2_q8(frames_ref)
    mel_i8_ref = log2_q8_to_mel_i8(l2_ref, mel_q_mul, mel_q_add)
    logits_ref, utf8_ref = sim.transcribe_log2_q8_streaming(l2_ref)
    (ref_dir / "ref_pcm.bin").write_bytes(pcm_ref.tobytes())
    (ref_dir / "ref_log2_q8.bin").write_bytes(l2_ref.astype("<i4").tobytes())
    (ref_dir / "ref_mel_i8.bin").write_bytes(mel_i8_ref.astype(np.int8).tobytes())
    (ref_dir / "ref_logits_i8.bin").write_bytes(logits_ref.astype(np.int8).tobytes())
    (ref_dir / "ref_meta.json").write_text(json.dumps({
        "pcm_samples": int(len(pcm_ref)),
        "mel_frames": int(mel_i8_ref.shape[0]),
        "logit_frames": int(logits_ref.shape[0]),
        "vocab_size": int(logits_ref.shape[1]),
        "utf8": utf8_ref,
        "stats": stats,
        "val_fp32_cer": cer_f,
        "val_int8_cer": cer_q,
        "val_fp32_wer": wer_f,
        "val_int8_wer": wer_q,
        "mean_logit_cos": float(np.mean(cos_sims)),
    }, indent=2), encoding="utf-8")
    print(f"[VERIFY] Dumped C bit-exact reference vectors to {ref_dir}")


if __name__ == "__main__":
    main()
