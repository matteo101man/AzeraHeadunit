/* Private app/listener IPC. No OEM messages, file recording or second mic. */
#define VOICE_MAGIC 0x41565A31u
#define VOICE_CAPACITY 32768u
typedef struct {
 U32 magic,version,session;
 volatile U32 active,heartbeat,capture,write_index,read_index,dropped;
 volatile U32 state,error,wakes,commands,dialogs,accepted,last_wake;
 volatile U32 command_id,armed_until;
 short samples[VOICE_CAPACITY];
} VoiceShared;
static void voice_map_name(W *name,U32 session){const W*s=L("AzeraVoice-v1-");const W*h=L("0123456789ABCDEF");U32 i=0,j;while(*s)name[i++]=*s++;for(j=0;j<8;j++)name[i++]=h[(session>>(28-j*4))&15];name[i]=0;}
