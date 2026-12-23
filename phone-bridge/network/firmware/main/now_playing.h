#ifndef AZERA_NOW_PLAYING_H
#define AZERA_NOW_PLAYING_H
/* Now-playing mailbox (Apple Media Service), read by CE over USB.
   Wire format is documented in cloud/API.md "Now playing (USB)". */
#include <stdint.h>
#include "bridge_protocol.h"

#define AN_REQUEST 0x4b          /* vendor/device IN, wValue=wIndex=0 */
#define AN_BYTES 192
#define AN_VERSION 1
#define AN_TITLE_MAX 80
#define AN_ARTIST_MAX 76
#define AN_TITLE_OFFSET 32
#define AN_ARTIST_OFFSET 112
#define AN_CRC_OFFSET 188

/* flags (byte 5) */
#define AN_SUBSCRIBED 0x01       /* AMS Entity Update subscriptions accepted */
#define AN_TRACK 0x02            /* at least one Track attribute received */
#define AN_PLAYER 0x04           /* PlaybackInfo received and non-empty */
#define AN_TITLE_CUT 0x08        /* title truncated by iPhone or by this mailbox */
#define AN_ARTIST_CUT 0x10       /* artist truncated by iPhone or by this mailbox */

/* playback state (byte 6), AMS PlaybackState values; unknown when no player */
#define AN_PAUSED 0
#define AN_PLAYING 1
#define AN_REWINDING 2
#define AN_FORWARDING 3
#define AN_UNKNOWN 0xff

typedef struct {
    uint8_t flags,state;
    uint32_t generation,duration_ms,elapsed_ms;
    int32_t rate_milli;
    int64_t sample_us;
    uint8_t title_len,artist_len;
    char title[AN_TITLE_MAX],artist[AN_ARTIST_MAX];
} ANState;

/* Encode a snapshot. sample age saturates at 0xffffffff ms. */
static void an_encode(const ANState *s,int64_t now_us,uint8_t *p) {
    int64_t age;
    ab_zero(p,AN_BYTES);p[0]='A';p[1]='Z';p[2]='N';p[3]='P';p[4]=AN_VERSION;
    p[5]=s->flags;p[6]=(s->flags&AN_PLAYER)?s->state:AN_UNKNOWN;
    ab_w32(p+8,s->generation);ab_w32(p+12,s->duration_ms);
    if(s->flags&AN_PLAYER){
        ab_w32(p+16,s->elapsed_ms);ab_w32(p+20,(uint32_t)s->rate_milli);
        age=(now_us-s->sample_us)/1000;if(age<0)age=0;if(age>0xffffffffLL)age=0xffffffffLL;
        ab_w32(p+24,(uint32_t)age);
    }
    p[28]=s->title_len<=AN_TITLE_MAX?s->title_len:AN_TITLE_MAX;
    p[29]=s->artist_len<=AN_ARTIST_MAX?s->artist_len:AN_ARTIST_MAX;
    ab_copy(p+AN_TITLE_OFFSET,s->title,p[28]);ab_copy(p+AN_ARTIST_OFFSET,s->artist,p[29]);
    ab_w32(p+AN_CRC_OFFSET,ab_crc(p,AN_CRC_OFFSET));
}
#endif
