#ifndef AZERA_IPHONE_WIRE_H
#define AZERA_IPHONE_WIRE_H
#include <stdint.h>
static void ip_copy(void *to,const void *from,unsigned n){unsigned i;for(i=0;i<n;i++)((uint8_t*)to)[i]=((const uint8_t*)from)[i];}
static void ip_zero(void *p,unsigned n){unsigned i;for(i=0;i<n;i++)((uint8_t*)p)[i]=0;}
static uint16_t ip_le16(const uint8_t *p){return (uint16_t)(p[0]|p[1]<<8);}
static uint32_t ip_le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t ip_be16(const uint8_t *p){return (uint16_t)(p[0]<<8|p[1]);}
static uint32_t ip_be32(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static void ip_w16(uint8_t *p,uint16_t v){p[0]=(uint8_t)(v>>8);p[1]=(uint8_t)v;}
static void ip_w32(uint8_t *p,uint32_t v){unsigned i;for(i=0;i<4;i++)p[i]=(uint8_t)(v>>(24-8*i));}
#define IP_PACKET_MAX 65536
#define IP_TEXT_MAX 192
#define IP_APP_PORT 32413
/* 2.0.17: receive window advertised to the phone, in usbmux units of 256 bytes.
 * The car HCD loses all but the last packet of a multi-packet bulk IN transfer
 * (2.0.16 car run: DevicePublicKey reply = 512 + 438 bytes, only the 438 arrived).
 * One unit keeps every phone segment at 36 + 256 bytes: one short USB packet. */
#define IP_RX_WINDOW 1
typedef struct {unsigned found,number,alt;uint8_t in[7],out[7];} IPInterface;
/* Full raw configuration, descriptor-order independent, alternate zero only. */
static int ip_config(const uint8_t *p,unsigned n,unsigned wanted,IPInterface *out){
    unsigned at=0,count=0,match=0;IPInterface cur;ip_zero(out,sizeof(*out));ip_zero(&cur,sizeof(cur));
    if(n<9||p[0]!=9||p[1]!=2||ip_le16(p+2)!=n)return 0;
    while(at<n){unsigned size,kind;
        if(n-at<2||(size=p[at])<2||size>n-at)return 0;
        kind=p[at+1];
        if(kind==4){
            if(match&&count==2&&cur.in[0]&&cur.out[0]){if(out->found)return 0;*out=cur;out->found=1;}
            if(size<9)return 0;
            ip_zero(&cur,sizeof(cur));cur.number=p[at+2];cur.alt=p[at+3];count=0;
            match=p[at+4]==2&&p[at+5]==255&&p[at+6]==254&&p[at+7]==2&&cur.alt==0&&(wanted==256||cur.number==wanted);
        }else if(kind==5&&match){
            unsigned addr,mps;if(size!=7||++count>2||(p[at+3]&3)!=2)return 0;
            addr=p[at+2];mps=ip_le16(p+at+4);
            if(!(addr&15)||(addr&0x70)||!(mps==8||mps==16||mps==32||mps==64||mps==512))return 0;
            if(addr&128){if(cur.in[0])return 0;ip_copy(cur.in,p+at,7);}else{if(cur.out[0])return 0;ip_copy(cur.out,p+at,7);}
        }
        at+=size;
    }
    if(match&&count==2&&cur.in[0]&&cur.out[0]){if(out->found)return 0;*out=cur;out->found=1;}
    return 1;
}
/* Original implementation, based on documented/source-observed wire facts.
 * One connection and one bounded request/reply; not a complete TCP stack. */
typedef struct {unsigned version;uint16_t tx_mux,rx_mux;uint32_t tx_tcp,rx_tcp,acked;unsigned connected,have_rx,peer_window,target_port;} IPMux;
static unsigned ip_hello(uint8_t *p){ip_zero(p,20);ip_w32(p+4,20);ip_w32(p+8,2);return 20;}
static int ip_version(const uint8_t *p,unsigned n){
    if(n!=20||ip_be32(p)!=0||ip_be32(p+4)!=n)return 0;
    return (ip_be32(p+8)==1||ip_be32(p+8)==2)&&ip_be32(p+12)==0?(int)ip_be32(p+8):0;
}
static unsigned ip_header(IPMux *m,uint8_t *p,unsigned protocol,unsigned body){
    unsigned n=m->version==2?16:8;ip_zero(p,n);ip_w32(p,protocol);ip_w32(p+4,n+body);
    if(n==16){ip_w32(p+8,0xfeedface);ip_w16(p+12,m->tx_mux++);ip_w16(p+14,m->rx_mux);}return n;
}
static unsigned ip_setup(IPMux *m,uint8_t *p){unsigned n;m->tx_mux=0;m->rx_mux=65535;n=ip_header(m,p,2,1);p[n]=7;return n+1;}
static unsigned ip_tcp(IPMux *m,uint8_t *p,unsigned flags,const uint8_t *data,unsigned len){
    unsigned n=ip_header(m,p,6,20+len);uint8_t *t=p+n;ip_zero(t,20);
    ip_w16(t,1);ip_w16(t+2,m->target_port?m->target_port:IP_APP_PORT);ip_w32(t+4,m->tx_tcp);ip_w32(t+8,m->rx_tcp);
    t[12]=0x50;t[13]=(uint8_t)flags;ip_w16(t+14,IP_RX_WINDOW);if(len)ip_copy(t+20,data,len);return n+20+len;
}
/* iPhone 13 car replies use FACEFACE, while the earlier synthetic fixtures
 * use FEEDFACE. Accept these observed mux-v2 markers on receive only; the
 * host continues to transmit FEEDFACE. Other header/TCP checks still apply. */
static int ip_rx_magic(const uint8_t *p){uint32_t magic=ip_be32(p+8);return magic==0xfacefaceu||magic==0xfeedfaceu;}
/* Validate before changing state. payload duplicate -> 2 (caller ACKs again). */
static int ip_tcp_input(IPMux *m,const uint8_t *p,unsigned n,int syn,const uint8_t **data,unsigned *len){
    unsigned h=m->version==2?16:8,tcp;uint16_t muxseq=0;uint32_t seq,ack;const uint8_t *t;
    *len=0;*data=0;
    if(n<h+20||n>IP_PACKET_MAX||ip_be32(p)!=6||ip_be32(p+4)!=n)return 0;
    /* Upstream usbmuxd echoes the incoming rx_seq field (offset 14).
     * It is not a TCP sequence and need not increment for every packet. */
    if(h==16){if(!ip_rx_magic(p))return 0;muxseq=ip_be16(p+14);}
    t=p+h;tcp=(t[12]>>4)*4;
    if(tcp<20||tcp>n-h||ip_be16(t)!=(m->target_port?m->target_port:IP_APP_PORT)||ip_be16(t+2)!=1)return 0;
    seq=ip_be32(t+4);ack=ip_be32(t+8);
    if(syn){if(t[13]!=0x12||ack!=m->tx_tcp+1||n!=h+tcp)return 0;
        if(!ip_be16(t+14))return 0;
        m->tx_tcp++;m->acked=m->tx_tcp;m->rx_tcp=seq+1;m->connected=1;
    }else{
        /* ACK, optionally with PSH (0x18): a split lockdown reply may push its last segment. */
        if((t[13]&~0x08)!=0x10||ack<m->acked||ack>m->tx_tcp)return 0;
        *len=n-h-tcp;*data=t+tcp;
        if(seq!=m->rx_tcp){if(*len&&seq+*len==m->rx_tcp){if(h==16){m->rx_mux=muxseq;m->have_rx=1;}return 2;}return 0;}
        m->rx_tcp+=*len;m->acked=ack;
    }
    m->peer_window=(unsigned)ip_be16(t+14)<<8;
    if(h==16){m->rx_mux=muxseq;m->have_rx=1;}return 1;
}
static int ip_tcp_refused(IPMux *m,const uint8_t *p,unsigned n){
    unsigned h=m->version==2?16:8;const uint8_t *t=p+h;
    return n>=h+20&&ip_be32(p)==6&&ip_be32(p+4)==n&&
        (h==8||ip_rx_magic(p))&&
        ip_be16(t)==(m->target_port?m->target_port:IP_APP_PORT)&&ip_be16(t+2)==1&&
        (t[12]>>4)>=5&&(unsigned)(t[12]>>4)*4<=n-h&&(t[13]&4);
}
static unsigned ip_ping(uint8_t *p,uint32_t nonce){ip_copy(p,"AZP1",4);p[4]=1;p[5]=0;ip_w16(p+6,0);ip_w32(p+8,nonce);return 12;}
static int ip_utf8(const uint8_t *p,unsigned n){unsigned at=0,c,k,i,min;
    while(at<n){c=p[at++];k=0;min=0;if(c<128){if(c<32&&c!='\n'&&c!='\t')return 0;continue;}
        if(c>=0xc2&&c<=0xdf){k=1;c&=31;min=128;}else if(c>=0xe0&&c<=0xef){k=2;c&=15;min=2048;}else if(c>=0xf0&&c<=0xf4){k=3;c&=7;min=65536;}else return 0;
        if(at+k>n)return 0;for(i=0;i<k;i++){if((p[at]&0xc0)!=0x80)return 0;c=(c<<6)|(p[at++]&63);}
        if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return 0;
    }return 1;
}
static int ip_pong(const uint8_t *p,unsigned n,uint32_t nonce){
    return n>=12&&p[0]=='A'&&p[1]=='Z'&&p[2]=='P'&&p[3]=='1'&&p[4]==2&&!p[5]&&ip_be16(p+6)<=IP_TEXT_MAX&&n==12u+ip_be16(p+6)&&ip_be32(p+8)==nonce&&ip_utf8(p+12,n-12);
}
#endif
