#ifndef AZERA_IPHONE_AUDIO_H
#define AZERA_IPHONE_AUDIO_H
/* Live iPhone screen-capture audio, shared from the driver (single writer) to
 * AzeraIPhoneVideo.exe (reader). Raw interleaved little-endian PCM in the
 * format the phone announced (AFMT; normally 48000 Hz, 2 channels, 16 bit).
 * `write` is a monotonic byte count advanced after the bytes are in place;
 * position in ring = offset % IP_AUDIO_RING. Writes are whole frames. */
#define IP_AUDIO_NAME W("AzeraIPhone.Audio.v1")
#define IP_AUDIO_MAGIC 0x31414941u
#define IP_AUDIO_RING (1u<<20)
typedef struct {
    uint32_t magic,size,session,state;            /* state: 1 streaming, 0 ended */
    volatile uint32_t write;
    uint32_t rate,channels,bits,packets,dropped,heartbeat;
    uint32_t reserved[5];
    uint8_t ring[IP_AUDIO_RING];
} IPAudio;
#endif
