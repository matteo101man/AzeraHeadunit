#ifndef AZERA_USB_NETWORK_STREAM_H
#define AZERA_USB_NETWORK_STREAM_H
#include "../shared/bridge_protocol.h"
/* Separate from BLE 0x40..43 and Wi-Fi control 0x44..46. All access serialized. */
#define AU_STATUS 0x47
#define AU_COMMAND 0x48
#define AU_PUT 0x49
#define AU_PEEK 0x4a
#define AU_COMMAND_BYTES 20
#define AU_STATUS_BYTES 32
#define AU_FRAME_BYTES 256
#define AU_PAYLOAD 236
#define AU_INPUT_SLOTS 16
#define AU_OUTPUT_BYTES 8192
#define AU_START 1
#define AU_STOP 2
#define AU_ACK 3
#define AU_STOPPED 0
#define AU_STARTING 1
#define AU_LISTENING 2
#define AU_LINKED 3
#define AU_FAULT 4
#define AU_WIFI 1
#define AU_NAPT 2
#define AU_ERR_OVERFLOW 1
#define AU_ERR_PPP 2
#define AU_ERR_MEMORY 3
#define AU_ERR_WIFI 4
#define AU_ERR_SEQUENCE 5
typedef struct {
 uint32_t session,tx_next,rx_next,error;
 unsigned state,flags,in_head,in_count,out_head,out_count,peek_count,has_last;
 uint8_t input[AU_INPUT_SLOTS][AU_FRAME_BYTES],output[AU_OUTPUT_BYTES],peek[AU_FRAME_BYTES],last[AU_FRAME_BYTES];
} AUStream;
static void au_fault(AUStream*s,unsigned error){s->state=AU_FAULT;s->error=error;s->flags&=~AU_NAPT;}
static int au_active(const AUStream*s){return s->session&&s->state>=AU_STARTING&&s->state<=AU_LINKED;}
static int au_equal(const uint8_t*a,const uint8_t*b,unsigned n){unsigned i;for(i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
static void au_command(uint8_t*p,unsigned op,uint32_t session,uint32_t sequence){
 ab_zero(p,AU_COMMAND_BYTES);ab_copy(p,"AZNC",4);p[4]=1;p[5]=(uint8_t)op;ab_w32(p+8,session);ab_w32(p+12,sequence);ab_w32(p+16,ab_crc(p,16));}
static int au_valid_command(const uint8_t*p,unsigned n){return n==AU_COMMAND_BYTES&&au_equal(p,(const uint8_t*)"AZNC",4)&&p[4]==1&&p[5]>=AU_START&&p[5]<=AU_ACK&&!p[6]&&!p[7]&&ab_u32(p+8)&&(p[5]==AU_ACK||!ab_u32(p+12))&&ab_u32(p+16)==ab_crc(p,16);}
static int au_frame(uint8_t*p,uint32_t session,uint32_t sequence,const uint8_t*data,unsigned n){
 if(!session||n>AU_PAYLOAD){return 0;}ab_zero(p,AU_FRAME_BYTES);ab_copy(p,"AZND",4);p[4]=1;ab_w16(p+6,(uint16_t)n);
 ab_w32(p+8,session);ab_w32(p+12,sequence);if(n)ab_copy(p+16,data,n);ab_w32(p+252,ab_crc(p,252));return 1;}
static int au_valid_frame(const uint8_t*p,unsigned n,int empty){unsigned i,len;
 if(n!=AU_FRAME_BYTES||!au_equal(p,(const uint8_t*)"AZND",4)||p[4]!=1||p[5]||!ab_u32(p+8))return 0;
 len=ab_u16(p+6);if(len>AU_PAYLOAD||(!len&&!empty))return 0;
 for(i=len;i<AU_PAYLOAD;i++){if(p[16+i])return 0;}return ab_u32(p+252)==ab_crc(p,252);}
static int au_begin(AUStream*s,uint32_t session){
 if(!session){return 0;}if(s->session)return s->session==session&&au_active(s);
 ab_zero(s,sizeof(*s));s->session=session;s->state=AU_STARTING;return 1;}
static void au_clear(AUStream*s){ab_zero(s,sizeof(*s));}
/* Retries never append a duplicate byte. Different contents at the same sequence fail. */
static int au_put(AUStream*s,const uint8_t*p,unsigned n){unsigned slot;
 if(!au_active(s)||!au_valid_frame(p,n,0)||ab_u32(p+8)!=s->session)return 0;
 if(s->has_last&&ab_u32(p+12)==s->tx_next-1)return au_equal(p,s->last,AU_FRAME_BYTES)?2:0;
 if(ab_u32(p+12)!=s->tx_next||s->in_count==AU_INPUT_SLOTS)return 0;
 if(s->tx_next==0xffffffffu){au_fault(s,AU_ERR_SEQUENCE);return 0;}
 slot=(s->in_head+s->in_count)%AU_INPUT_SLOTS;ab_copy(s->input[slot],p,AU_FRAME_BYTES);s->in_count++;
 ab_copy(s->last,p,AU_FRAME_BYTES);s->has_last=1;s->tx_next++;return 1;}
static unsigned au_input(AUStream*s,uint8_t*p){unsigned n;if(!au_active(s)||!s->in_count)return 0;
 n=ab_u16(s->input[s->in_head]+6);ab_copy(p,s->input[s->in_head]+16,n);s->in_head=(s->in_head+1)%AU_INPUT_SLOTS;s->in_count--;return n;}
/* lwIP's output callback must append a whole write or fail the session. */
static int au_output(AUStream*s,const uint8_t*p,unsigned n){unsigned i;if(!au_active(s))return 0;
 if(n>AU_OUTPUT_BYTES-s->out_count){au_fault(s,AU_ERR_OVERFLOW);return 0;}
 for(i=0;i<n;i++){s->output[(s->out_head+s->out_count+i)%AU_OUTPUT_BYTES]=p[i];}s->out_count+=n;return 1;}
/* Pin a peek until ACK. Bytes appended after a short peek are not accidentally ACKed. */
static int au_peek(AUStream*s,uint8_t*p){uint8_t data[AU_PAYLOAD];unsigned i,n;if(!au_active(s))return 0;
 if(s->peek_count){ab_copy(p,s->peek,AU_FRAME_BYTES);return 1;}
 if(s->rx_next==0xffffffffu){au_fault(s,AU_ERR_SEQUENCE);return 0;}
 n=s->out_count;if(n>AU_PAYLOAD)n=AU_PAYLOAD;
 for(i=0;i<n;i++){data[i]=s->output[(s->out_head+i)%AU_OUTPUT_BYTES];}au_frame(p,s->session,s->rx_next,data,n);
 if(n){ab_copy(s->peek,p,AU_FRAME_BYTES);s->peek_count=n;}return 1;}
static int au_ack(AUStream*s,const uint8_t*p,unsigned n){uint32_t seq;
 if(!au_active(s)||!au_valid_command(p,n)||p[5]!=AU_ACK||ab_u32(p+8)!=s->session){return 0;}seq=ab_u32(p+12);
 if(s->rx_next&&seq==s->rx_next-1)return 2;
 if(seq!=s->rx_next||!s->peek_count||s->peek_count>s->out_count)return 0;
 s->out_head=(s->out_head+s->peek_count)%AU_OUTPUT_BYTES;s->out_count-=s->peek_count;s->peek_count=0;s->rx_next++;return 1;}
static void au_status(const AUStream*s,uint8_t*p){ab_zero(p,AU_STATUS_BYTES);ab_copy(p,"AZNS",4);p[4]=1;p[5]=(uint8_t)s->state;p[6]=(uint8_t)s->flags;
 ab_w32(p+8,s->session);ab_w32(p+12,s->tx_next);ab_w32(p+16,s->rx_next);ab_w16(p+20,(uint16_t)s->out_count);
 ab_w16(p+22,(uint16_t)(AU_INPUT_SLOTS-s->in_count));ab_w32(p+24,s->error);ab_w32(p+28,ab_crc(p,28));}
static int au_valid_status(const uint8_t*p,unsigned n){return n==AU_STATUS_BYTES&&au_equal(p,(const uint8_t*)"AZNS",4)&&p[4]==1&&p[5]<=AU_FAULT&&!(p[6]&~3)&&!p[7]&&
 (p[5]!=AU_STOPPED||!ab_u32(p+8))&&(p[5]<AU_STARTING||p[5]>AU_LINKED||ab_u32(p+8))&&
 (!(p[6]&AU_NAPT)||((p[6]&AU_WIFI)&&p[5]==AU_LINKED))&&ab_u16(p+20)<=AU_OUTPUT_BYTES&&ab_u16(p+22)<=AU_INPUT_SLOTS&&ab_u32(p+28)==ab_crc(p,28);}
#endif
