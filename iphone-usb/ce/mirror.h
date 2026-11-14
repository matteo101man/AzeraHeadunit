#ifndef AZERA_IPHONE_MIRROR_H
#define AZERA_IPHONE_MIRROR_H
/* Screen-capture probe results, shared from the driver (device.exe) to the UI.
 * Created only when a mode-4 test starts. No pointers cross processes. */
#define IP_MIRROR_NAME W("AzeraIPhoneLab.Mirror.v1")
#define IP_MIRROR_LOCK W("AzeraIPhoneLab.MirrorLock.v1")
#define IP_MIRROR_MAGIC 0x314d4941u
#define IP_MIRROR_CAPTURE (3u<<20)
#define IP_MIRROR_LOG 48
/* Capture records: LE32 flags (bit0 = host->phone), tick, full length, stored
 * length, then stored bytes padded to four. Large video frames are stored in
 * full only while space remains; otherwise just their first 64 bytes. */
typedef struct {
    uint32_t magic,size,generation,state,error,steps;
    uint32_t config_count,active_config,qt_config,qt_interface,ep_in,ep_out;
    uint32_t enable_count,session,display_w,display_h,clear_halt;
    uint32_t width,height,codec,profile,level;
    uint32_t pings,syncs,asyns,feeds,eats,rels,unknown,feed_bytes,max_feed;
    uint32_t start_tick,first_feed_tick,last_feed_tick,end_tick,rx_bytes,tx_frames;
    uint32_t capture_used,capture_records,capture_truncated,last_usb_error,mux_values,reserved[5];
    /* Attempt log kept across re-enumerations for the driver's lifetime:
     * tick, event | generation<<16, a, b. See tools/read_mirror.py. */
    uint32_t log_count,log[IP_MIRROR_LOG][4];
    uint8_t capture[IP_MIRROR_CAPTURE];
} IPMirror;
#endif
