#ifndef GM_PROTOCOL_H
#define GM_PROTOCOL_H
typedef unsigned int GM_U32;
typedef unsigned char GM_U8;
#define GM_MAGIC 0x47524d31u
#define GM_VERSION 1u
#define GM_QUEUE_CAPACITY 16u
#define GM_MAX_PACKET 257u
#define GM_HISTORY 32u
enum { GM_OK, GM_ACCEPTED, GM_UNAVAILABLE, GM_INVALID, GM_BUSY,
       GM_SUBMITTED, GM_CONFIRMED, GM_UNKNOWN, GM_REJECTED, GM_CANCELLED };
enum { GM_STATUS=1, GM_SOURCE, GM_SEEK, GM_TUNE, GM_VOLUME, GM_MUTE,
       GM_POWER, GM_PLAY, GM_PAUSE, GM_STOP, GM_NEXT, GM_PREVIOUS,
       GM_NAVIGATION, GM_BACK, GM_SETTING, GM_PHONE, GM_VOICE, GM_BAND };
enum { GM_AM=1, GM_FM, GM_XM, GM_USB, GM_CD, GM_IPOD, GM_AUX, GM_BT };
enum { GM_VALID_RADIO=1, GM_VALID_VOLUME=2, GM_VALID_MUTE=4,
       GM_VALID_POWER=8, GM_VALID_SOURCE=16, GM_VALID_REVERSE=32,
       GM_VALID_IGNITION=64, GM_VALID_ILLUMINATION=128, GM_VALID_RADIO_AUTHORITY=256 };
/* All IPC fields are inline, fixed width, and little endian ARM CE values.
 * WM_COPYDATA lifetime ends when its handler returns: enqueue a private copy. */
typedef struct {
 GM_U32 magic,version,bytes,session,sequence,operation;
 int argument,argument2;
} GM_COMMAND;
typedef struct {
 GM_U32 session,sequence,result,operation,submitted_at,revision_at_submit;
 int argument;
} GM_RESULT;
typedef struct {
 GM_U32 magic,version,bytes,session,revision,valid,received_at;
 int source,band,frequency,volume,mute,power,reverse,ignition,illumination;
 GM_U32 radio_at,sound_at,system_at,source_at,power_at;
 GM_U32 hardware_ready,initialization_ready;
 GM_RESULT last;
 GM_U32 volume_at,mute_at;
} GM_SNAPSHOT;
#endif
