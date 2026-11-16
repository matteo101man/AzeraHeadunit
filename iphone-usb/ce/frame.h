#ifndef AZERA_IPHONE_FRAME_H
#define AZERA_IPHONE_FRAME_H
/* Decoded iPhone screen pictures, shared from AzeraIPhoneVideo.exe (writer) to
 * G Market (reader). Two RGB565 buffers; `front` names the newest complete one.
 * Writer: fill pixels[b] and dims[b] for b = front ^ 1, then front = b, then
 * sequence++. Reader: s = sequence, f = front, copy pixels[f] (dims[f]), and use
 * the copy only if sequence is still s afterwards.
 * G Market writes `viewer` (its tick) while the mirror view is open, or 0 to ask
 * the decoder to exit; the decoder also exits when `viewer` is stale. A data-only
 * copy lives in usb-sky-menu/source-replacement/runtime/iphone/iphone-shared.h. */
#define IP_FRAME_NAME W("AzeraIPhone.Frame.v1")
#define IP_FRAME_MAGIC 0x31464941u
#define IP_FRAME_W 800
#define IP_FRAME_H 480
enum {IP_FRAME_STARTING=1,IP_FRAME_RUNNING=2,IP_FRAME_ENDED=3};
typedef struct {
    uint32_t magic,size,state,error,heartbeat;
    volatile uint32_t viewer,sequence,front;
    uint32_t dims[2];                  /* width | height << 16 of each buffer */
    uint32_t src_width,src_height,decoded,shown,resyncs,decode_ms,errors,session;
    uint32_t rotate;                   /* G Market view: 0 portrait fit, 1 landscape (turned 90 degrees, phone top on the left), 2 portrait stretched to 800x480 */
    uint32_t reserved[7];
    uint16_t pixels[2][IP_FRAME_W*IP_FRAME_H];
} IPFrame;
#endif
