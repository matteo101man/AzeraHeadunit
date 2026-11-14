#ifndef AZ_BT_PROTOCOL_H
#define AZ_BT_PROTOCOL_H
typedef unsigned int AB_U32;
typedef unsigned short AB_W;
typedef void *AB_H;
#define AB_MAGIC 0x41425431u
#define AB_VERSION 1u
#define AB_COPYDATA 0x41425431u
#define AB_CLASS ((const AB_W*)L"AzeraBtOwnerBridge1")
enum {AB_PING=0,AB_PLAY=1,AB_PAUSE=2,AB_STOP=3,AB_NEXT=4,AB_PREVIOUS=5,AB_STATE=6,
      AB_CONNECT_SAVED=7,AB_DISCOVERABLE=8,AB_CANCEL_DISCOVERABLE=9,
      AB_ANSWER=10,AB_HANGUP=11,AB_DTMF=12,AB_MIC=13,AB_TRANSFER=14,AB_DIAL=15};
enum {AB_OK=1,AB_BAD_REQUEST=2,AB_NOT_READY=3,AB_BUSY=4,AB_DISCONNECTED=5,
      AB_REJECTED=6,AB_UNSUPPORTED=7,AB_WRONG_THREAD=8,AB_REPLAY=9};
#define AB_VALUE 0x40000000u
/* No process pointers or variable payloads. STATE fields 0..3: numerical owner
 * state; 4: playback byte; 5/6: service3/5; 7: selected slot; 8: saved count.
 * 9: active discoverability; 16: pairing request pending;
 * 18: validated four-digit factory pairing PIN, numeric (display zero-padded);
 * 10..14: saved-slot 24-bit identity. 100+slot*16+chunk (chunk0..10):
 * three UTF-8 bytes from the bounded 33-byte live friendly-name field.
 * CONNECT argument: identity<<3 | slot;
 * matching identity is mandatory to reject a stale list. Individual fields
 * are fresh reads, not one atomic snapshot. Discoverability does not complete
 * PIN entry or pairing; completion stays with the OEM module responses. */
typedef struct {AB_U32 magic,version,bytes,sequence,operation,argument;} AB_REQUEST;
/* Dial is a separate fixed-size inline payload; never a remote number pointer.
 * argument binds the selected phone identity exactly as CONNECT does.
 * 3..32 ASCII digits, optional leading +. Owner appends its own semicolon.
 * Short numbers are rejected because the factory maps them to speed-dial slots.
 * STATE 19: mic flag; 20: audio-transfer flag; 21: call count;
 * 200..203: three bytes each of selected phone's 12-digit hexadecimal address. */
#define AB_DIAL_COPYDATA 0x41425432u
typedef struct {AB_REQUEST header;unsigned char number[40];} AB_DIAL_REQUEST;
typedef struct {AB_U32 tag,bytes;const void *data;} AB_COPY;
#endif
