/* stt-shared.h: Shared control block between G Market (UI) and AzeraSTT.exe
 * (Cortex-A8 SMLAD streaming multilingual STT worker loading
 * \DiskB\Models\azera-stt-int8.bin directly off the USB flash drive).
 *
 * Mapping name: "AzeraSTT.Control.v1".
 * Plain C types only; included by both ARMv4T GMarket.exe and Cortex-A8 AzeraSTT.exe. */
#ifndef GM_STT_SHARED_H
#define GM_STT_SHARED_H

#define GM_STT_NAME_LIT "AzeraSTT.Control.v1"
#define GM_STT_MAGIC    0x31545453u  /* "STT1" */
#define GM_STT_CAP_MAX  256u

enum {
    GM_STT_IDLE      = 0,
    GM_STT_LOADING   = 1,
    GM_STT_NO_MODEL  = 2,  /* \DiskB\Models\azera-stt-int8.bin not found on USB yet */
    GM_STT_READY     = 3,
    GM_STT_LISTENING = 4,
    GM_STT_PAUSED    = 5,
    GM_STT_ERROR     = 6
};

enum {
    GM_STT_SRC_AUTO = 0,   /* Audio Tap when AzeraMusic plays, else Cabin Mic */
    GM_STT_SRC_MIC  = 1,   /* Cabin Microphone (AK5701 waveIn 16 kHz mono) */
    GM_STT_SRC_TAP  = 2    /* Software Audio Tap (AzeraAudio.Tap.v1) */
};

typedef struct {
    volatile unsigned int magic;
    volatile unsigned int size;
    /* Written by G Market */
    volatile unsigned int viewer;       /* GetTickCount() heartbeat; stale >10 s -> worker exits */
    volatile unsigned int want;         /* 1 = live captions enabled, 0 = idle/stop mic */
    volatile unsigned int want_src;     /* GM_STT_SRC_AUTO / MIC / TAP */
    volatile unsigned int pause_mic;    /* 1 = yield waveIn immediately (BT call / voice / camera) */
    volatile unsigned int clear_seq;    /* increment to clear caption buffer & reset CTC */
    volatile unsigned int quit;         /* 1 = ask AzeraSTT.exe to exit cleanly */
    /* Written by AzeraSTT.exe */
    volatile unsigned int state;        /* GM_STT_* */
    volatile unsigned int alive;        /* worker GetTickCount() heartbeat */
    volatile unsigned int model_loaded; /* 1 once \DiskB\Models\azera-stt-int8.bin loaded */
    volatile unsigned int active_src;   /* 0=none, 1=mic, 2=tap */
    volatile unsigned int mic_open;     /* 1 while waveIn handle is open */
    volatile unsigned int rtf_milli;    /* measured chunk_ms * 1000 / 160 (e.g. 220 = RTF 0.22) */
    volatile unsigned int chunks_run;   /* total 160 ms chunks processed */
    volatile unsigned int error;        /* last error code (0 = ok) */
    /* Lock-free seqlock around caption text (odd = writer active, even = complete) */
    volatile unsigned int cap_seq;
    volatile unsigned int cap_tick;     /* GetTickCount() of last caption text update */
    volatile unsigned int cap_len;      /* valid UTF-8 bytes in caption[] (< GM_STT_CAP_MAX) */
    char caption[GM_STT_CAP_MAX];       /* NUL-terminated rolling UTF-8 caption text */
    unsigned int reserved[8];
} GM_STT_SHARED;

#endif /* GM_STT_SHARED_H */
