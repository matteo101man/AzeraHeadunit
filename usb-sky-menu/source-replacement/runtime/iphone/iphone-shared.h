/* Data-only copy of the iPhone driver's public shared-memory layouts.
 * Source of truth: iphone-usb/ce/status.h (IPStatus) and iphone-usb/ce/mirror.h
 * (IPMirror). validate-iphone-ui.py fails if the field lists drift.
 * No USB, protocol or file code lives here. */
#ifndef GM_IPHONE_SHARED_H
#define GM_IPHONE_SHARED_H
#define GM_IP_MAGIC 0x31504941u
#define GM_IP_NAME L("AzeraIPhoneLab.Status.v1")
#define GM_IP_LOCK L("AzeraIPhoneLab.Lock.v1")
#define GM_IP_CONFIGS 8
#define GM_IP_CONFIG_MAX 4096
#define GM_IP_TEXT_MAX 192
enum {GM_IP_OFFLINE=0,GM_IP_COLLECTING=1,GM_IP_DESCRIPTORS=2,GM_IP_FAULT=7,GM_IP_QT_ENABLING=10,GM_IP_QT_STREAM=11,GM_IP_QT_DONE=12};
/* Driver commands: 7 = continuous screen capture, 8 = stop it. */
enum {GM_IP_CMD_CAPTURE=7,GM_IP_CMD_STOP=8};
typedef struct {
    U32 magic,size,generation,state,error,heartbeat,command;
    U32 vid,pid,release,config_count,active_config,interface_number,ep_in,ep_out;
    U32 mux_version,tx_packets,rx_packets,last_usb_error,last_bytes,nonce,text_bytes;
    unsigned char device_descriptor[20],text[GM_IP_TEXT_MAX+1];
    U32 config_lengths[GM_IP_CONFIGS];
    unsigned char configs[GM_IP_CONFIGS][GM_IP_CONFIG_MAX];
} GM_IP_STATUS;
#define GM_IP_MIRROR_NAME L("AzeraIPhoneLab.Mirror.v1")
#define GM_IP_MIRROR_LOCK L("AzeraIPhoneLab.MirrorLock.v1")
#define GM_IP_MIRROR_MAGIC 0x314d4941u
#define GM_IP_MIRROR_CAPTURE (3u<<20)
#define GM_IP_MIRROR_LOG 48
typedef struct {
    U32 magic,size,generation,state,error,steps;
    U32 config_count,active_config,qt_config,qt_interface,ep_in,ep_out;
    U32 enable_count,session,display_w,display_h,clear_halt;
    U32 width,height,codec,profile,level;
    U32 pings,syncs,asyns,feeds,eats,rels,unknown,feed_bytes,max_feed;
    U32 start_tick,first_feed_tick,last_feed_tick,end_tick,rx_bytes,tx_frames;
    U32 capture_used,capture_records,capture_truncated,last_usb_error,mux_values,reserved[5];
    U32 log_count,log[GM_IP_MIRROR_LOG][4];
    unsigned char capture[GM_IP_MIRROR_CAPTURE];
} GM_IP_MIRROR;
/* Decoded screen pictures from AzeraIPhoneVideo.exe (iphone-usb/ce/frame.h). */
#define GM_IP_FRAME_NAME L("AzeraIPhone.Frame.v1")
#define GM_IP_FRAME_MAGIC 0x31464941u
#define GM_IP_FRAME_W 800
#define GM_IP_FRAME_H 480
enum {GM_IP_FRAME_STARTING=1,GM_IP_FRAME_RUNNING=2,GM_IP_FRAME_ENDED=3};
typedef struct {
    U32 magic,size,state,error,heartbeat;
    volatile U32 viewer,sequence,front;
    U32 dims[2];
    U32 src_width,src_height,decoded,shown,resyncs,decode_ms,errors,session;
    U32 rotate;          /* view mode: 0 portrait, 1 landscape, 2 portrait stretched to 800x480 */
    U32 reserved[7];
    unsigned short pixels[2][GM_IP_FRAME_W*GM_IP_FRAME_H];
} GM_IP_FRAME;
#endif
