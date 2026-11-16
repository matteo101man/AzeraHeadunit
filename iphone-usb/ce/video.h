#ifndef AZERA_IPHONE_VIDEO_H
#define AZERA_IPHONE_VIDEO_H
/* Live H.264 from the iPhone's screen-capture stream, shared from the driver
 * (single writer) to AzeraIPhoneVideo.exe (reader). Created by the driver when a
 * G Market continuous capture (command 7) starts. No pointers cross processes.
 *
 * ring holds records, each: LE32 payload bytes, LE32 flags (bit0 = keyframe:
 * payload starts with SPS and PPS), LE32 record number (0, 1, ...), payload (Annex-B: 00 00 00 01 + NAL ...),
 * zero padding to a multiple of 4. Records wrap around the end of ring.
 * Offsets are monotonic byte counts; position in ring = offset % IP_VIDEO_RING.
 * The writer fills a record first and then advances `write`, so a reader may use
 * everything below `write`. A reader more than IP_VIDEO_RING behind has been
 * overwritten: it restarts at `last_key` (the newest keyframe record). */
#define IP_VIDEO_NAME W("AzeraIPhone.Video.v1")
#define IP_VIDEO_MAGIC 0x31564941u
#define IP_VIDEO_RING (4u<<20)
#define IP_VIDEO_KEY 1u
typedef struct {
    uint32_t magic,size,session,state;           /* state: 1 streaming, 0 ended */
    volatile uint32_t write,last_key;
    uint32_t records,keys,dropped,width,height,heartbeat;
    uint32_t reserved[8];
    uint8_t ring[IP_VIDEO_RING];
} IPVideo;
#endif
