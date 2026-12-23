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
/* AB_SNAPSHOT (op 16, argument 0): the owner copies every STATE field the UI
 * polls into the named shared block below in ONE request (instead of
 * 5 + 13 x phones single reads) and returns AB_VALUE|1. The block carries the
 * request's sequence, written last; a reader checks magic, sequence and
 * complete==1 before using it. Read-only: no owner method is called. */
#define AB_SNAPSHOT 16u
#define AB_SNAP_MAGIC 0x41425353u
#define AB_SNAP_NAME ((const AB_W*)L"AzeraBtOwnerBridge1.Snapshot")
/* AB_DISCONNECT (op 17, argument (identity24 << 3) | slot): disconnect the
 * connected phone, the first step of btNeoP's own "delete phone" path
 * (PairingOperation 0 at 0x68ee0): *PSBD=<address>,0 (command 0x19 through the
 * sender at 0x88b04), then clear the auto-reconnect flag (+0x2a92). The phone
 * stays paired. Refused while a switch / delete follow-up is pending (+0x2ce8). */
#define AB_DISCONNECT 17u
/* AB_REMOVE (op 18, argument (identity24 << 3) | slot): forget a saved phone,
 * exactly the factory delete (PairingOperation 0 at 0x68ee0): a connected phone
 * is disconnected first (*PSBD, follow-up 0x40 = delete), otherwise *PPDE=<address>. */
#define AB_REMOVE 18u
typedef struct {AB_U32 magic,bytes,sequence,complete;
 AB_U32 module,connection,call_state,field3,playback,s3,s5,slot,count;   /* STATE 0..8 */
 AB_U32 discoverable,pending,pin,mic,audio,calls;                          /* 9,16,18 (0xffffffff none),19,20,21 */
 AB_U32 identity[5];                                                       /* 10..14 */
 unsigned char names[5][36];                                               /* 33-byte live names, NUL padded */
 unsigned char address[12];                                                /* 200..203, selected phone */
 AB_U32 pair_ui,pin_mode;                                                  /* UI pairing state (+0x2411), module *PPAU mode (+0x1A1) */
 unsigned char firmware[24];                                               /* module firmware text (+0x13C) */
 unsigned char addresses[5][12];                                            /* every saved phone's 12-digit address (+3 in its record) */
 AB_U32 init_done,auto_busy;                                               /* btNeoP init complete (+0x2F94), auto-connect/follow-up busy */
 AB_W caller_name[48];                                                     /* active/incoming call contact name (UTF-16LE, NUL-terminated) */
 unsigned char caller_number[36];                                          /* active/incoming call phone number (ASCII, NUL-terminated) */
} AB_SNAP;
#endif
