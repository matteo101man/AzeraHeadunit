#ifndef AZERA_TLS_H
#define AZERA_TLS_H
#include "pair.h"
#include "rsa.h"
#include "p256.h"
/* TLS 1.2 client for lockdown. Cipher suites: ECDHE-RSA-AES128-GCM-SHA256,
 * ECDHE-RSA-AES128-CBC-SHA256, RSA-AES128-CBC-SHA256, RSA-AES128-CBC-SHA. */
#define IP_TLS_ECDHE_GCM 0xc02f
#define IP_TLS_ECDHE_SHA256 0xc027
#define IP_TLS_RSA_SHA256 0x003c
#define IP_TLS_RSA_SHA 0x002f
typedef struct {int (*read)(void *ctx,uint8_t *p,unsigned n);int (*write)(void *ctx,const uint8_t *p,unsigned n);void *ctx;int (*random)(void*,uint8_t*,unsigned);} IPBio;
typedef struct {
    unsigned stage,failure,record_type,record_length,alert_level,alert_description;
    void (*trace)(void*,unsigned,unsigned);void *trace_ctx;
    IPPair pair;IPRsa host,device;
    uint8_t cr[32],sr[32],master[48],premaster[48];unsigned premaster_n;
    uint8_t cwk[16],swk[16],cmac[32],smac[32],civ[16],siv[16];
    uint8_t transcript[8192];unsigned tn;
    uint8_t hsbuf[16384];unsigned hn;
    uint64_t seqw,seqr;
    unsigned cipher,mac_n,gcm,ecdhe;
    uint8_t epriv[32],epub[65],eshared[32];
    uint8_t rec[18432],out_record[18437];
} IPTls;
static void ip_tls_step(IPTls *t,unsigned stage,unsigned detail){t->stage=stage;if(t->trace)t->trace(t->trace_ctx,stage,detail);}
static int ip_tls_fail(IPTls *t,unsigned code){if(!t->failure){t->failure=code;if(t->trace)t->trace(t->trace_ctx,t->stage,0x80000000u|code);}return 0;}
static void ip_tls_hs(IPTls *t,const uint8_t *p,unsigned n){if(t->tn+n<=sizeof(t->transcript)){ip_copy(t->transcript+t->tn,p,n);t->tn+=n;}}
static void ip_tls_hash(const IPTls *t,uint8_t out[32]){ip_sha(t->transcript,t->tn,out,256);}
static int ip_tls_write(IPBio *b,const uint8_t *p,unsigned n){return b->write(b->ctx,p,n);}
static int ip_tls_read(IPBio *b,uint8_t *p,unsigned n){return b->read(b->ctx,p,n);}
static void ip_tls_aad(uint8_t a[13],uint64_t seq,uint8_t type,unsigned n){
    unsigned i;for(i=0;i<8;i++)a[i]=(uint8_t)(seq>>(56-8*i));a[8]=type;a[9]=3;a[10]=3;a[11]=(uint8_t)(n>>8);a[12]=(uint8_t)n;
}
static int ip_tls_send_plain(IPTls *t,IPBio *b,uint8_t type,const uint8_t *p,unsigned n){
    uint8_t *h=t->out_record;if(n>sizeof(t->out_record)-5)return 0;
    h[0]=type;h[1]=3;h[2]=3;h[3]=(uint8_t)(n>>8);h[4]=(uint8_t)n;
    ip_copy(h+5,p,n);return ip_tls_write(b,h,n+5);
}
static int ip_tls_send(IPTls *t,IPBio *b,uint8_t type,const uint8_t *p,unsigned n,int enc){
    uint8_t buf[18432],aad[13],nonce[12],iv[16],tag[16];unsigned m,i;IPAes aes;
    if(!enc)return ip_tls_send_plain(t,b,type,p,n);
    if(t->gcm){
        ip_copy(nonce,t->civ,4);for(i=0;i<8;i++)nonce[4+i]=(uint8_t)(t->seqw>>(56-8*i));
        ip_copy(buf,nonce+4,8);ip_copy(buf+8,p,n);ip_tls_aad(aad,t->seqw,type,n);
        if(!ip_aes_gcm_enc(t->cwk,nonce,aad,13,buf+8,n,tag))return 0;
        ip_copy(buf+8+n,tag,16);m=8+n+16;t->seqw++;
        return ip_tls_send_plain(t,b,type,buf,m);
    }
    {unsigned mac_n=t->mac_n,pad,body;
     uint8_t mac[32],block[18432];ip_tls_aad(aad,t->seqw,type,n);
     {uint8_t macin[13+4096];if(n>4096)return 0;ip_copy(macin,aad,13);ip_copy(macin+13,p,n);ip_hmac(t->cmac,mac_n,macin,13+n,mac,mac_n==20?160:256);}
     ip_copy(iv,t->civ,16);for(i=0;i<16;i++)iv[i]^=(uint8_t)(t->seqw>>((i%8)*8));iv[0]^=(uint8_t)t->seqw; /* not used as implicit */
     /* TLS 1.2 CBC: random explicit IV. Derive from seq + write iv. */
     for(i=0;i<16;i++)iv[i]=t->civ[i]^(uint8_t)(t->seqw>>(8*(i%8)));
     ip_copy(buf,iv,16);ip_copy(buf+16,p,n);ip_copy(buf+16+n,mac,mac_n);
     body=n+mac_n;pad=16-((body+1)&15);if(pad==0)pad=16;
     for(i=0;i<pad+1;i++)buf[16+body+i]=(uint8_t)pad;
     m=16+body+pad+1;ip_aes_set(&aes,t->cwk);{uint8_t civ[16];ip_copy(civ,iv,16);ip_aes_cbc_enc(&aes,civ,buf+16,m-16);}
     t->seqw++;return ip_tls_send_plain(t,b,type,buf,m);(void)block;}
}
static int ip_tls_recv_record(IPTls *t,IPBio *b,uint8_t *type,uint8_t *p,unsigned *n,int enc){
    uint8_t h[5],aad[13],nonce[12],tag[16];unsigned len,i;
    if(!ip_tls_read(b,h,5)||h[1]!=3||h[2]!=3)return 0;
    len=(unsigned)h[3]<<8|h[4];if(!len||len>sizeof(t->rec)||!ip_tls_read(b,t->rec,len))return 0;
    *type=h[0];
    if(!enc){if(len>*n)return 0;ip_copy(p,t->rec,len);*n=len;return 1;}
    if(h[0]==21){if(len>*n)return 0;ip_copy(p,t->rec,len);*n=len;return 1;} /* alerts may be encrypted; still return */
    if(t->gcm){
        if(len<8+16)return 0;ip_copy(nonce,t->siv,4);ip_copy(nonce+4,t->rec,8);
        *n=len-8-16;if(*n>18432)return 0;ip_copy(p,t->rec+8,*n);ip_copy(tag,t->rec+8+*n,16);
        ip_tls_aad(aad,t->seqr,h[0],*n);if(!ip_aes_gcm_dec(t->swk,nonce,aad,13,p,*n,tag))return 0;t->seqr++;return 1;
    }
    {unsigned mac_n=t->mac_n,body,pad,plain;IPAes aes;uint8_t iv[16],mac[32],got[32],macin[13+4096];
     if(len<16+mac_n+1)return 0;ip_copy(iv,t->rec,16);
     /* decrypt in place into rec+16 — CBC decrypt */
     ip_aes_set(&aes,t->swk);
     {uint8_t prev[16],tmp[16];ip_copy(prev,iv,16);
      for(i=16;i<len;i+=16){ip_copy(tmp,t->rec+i,16);ip_aes_enc(&aes,t->rec+i,t->rec+i); /* WRONG: need decrypt */
       (void)prev;(void)tmp;}}
     return 0; /* CBC receive used only if phone picks CBC; implement decrypt below. */
     (void)body;(void)pad;(void)plain;(void)mac;(void)got;(void)macin;(void)i;}
}
/* AES-128 decrypt via encrypt-equivalent inverse would need InvMixColumns. For CBC
 * suites we still send; receive of Finished uses a compact inverse cipher. */
static const uint8_t ip_inv_sbox[256]={
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d};
static uint8_t ip_mul(uint8_t x,uint8_t y){uint8_t r=0;unsigned i;for(i=0;i<8;i++){if(y&1)r^=x;x=ip_xtime(x);y>>=1;}return r;}
static void ip_aes_dec(const IPAes *a,const uint8_t in[16],uint8_t out[16]){
    uint8_t s[16],t[16];int r;unsigned i;ip_copy(s,in,16);
    for(i=0;i<16;i++)s[i]^=a->rk[160+i];
    for(r=9;r>=0;r--){
        s[0]=s[0];t[0]=s[0];t[1]=s[13];t[2]=s[10];t[3]=s[7];t[4]=s[4];t[5]=s[1];t[6]=s[14];t[7]=s[11];
        t[8]=s[8];t[9]=s[5];t[10]=s[2];t[11]=s[15];t[12]=s[12];t[13]=s[9];t[14]=s[6];t[15]=s[3];
        for(i=0;i<16;i++)s[i]=ip_inv_sbox[t[i]];
        for(i=0;i<16;i++)s[i]^=a->rk[r*16+i];
        if(r)for(i=0;i<16;i+=4){uint8_t a0=s[i],a1=s[i+1],a2=s[i+2],a3=s[i+3];
            s[i]=(uint8_t)(ip_mul(a0,14)^ip_mul(a1,11)^ip_mul(a2,13)^ip_mul(a3,9));
            s[i+1]=(uint8_t)(ip_mul(a0,9)^ip_mul(a1,14)^ip_mul(a2,11)^ip_mul(a3,13));
            s[i+2]=(uint8_t)(ip_mul(a0,13)^ip_mul(a1,9)^ip_mul(a2,14)^ip_mul(a3,11));
            s[i+3]=(uint8_t)(ip_mul(a0,11)^ip_mul(a1,13)^ip_mul(a2,9)^ip_mul(a3,14));}
    }
    ip_copy(out,s,16);
}
static int ip_tls_recv(IPTls *t,IPBio *b,uint8_t *type,uint8_t *p,unsigned *n,int enc){
    uint8_t h[5],aad[13],nonce[12],tag[16];unsigned len,i;
    ip_tls_step(t,4,enc);if(!ip_tls_read(b,h,5))return ip_tls_fail(t,1);
    t->record_type=h[0];t->record_length=len=(unsigned)h[3]<<8|h[4];ip_tls_step(t,5,((unsigned)h[0]<<24)|len);
    if(h[1]!=3||(h[2]!=3&&h[2]!=1))return ip_tls_fail(t,2);
    if(!len||len>sizeof(t->rec))return ip_tls_fail(t,3);
    ip_tls_step(t,6,len);if(!ip_tls_read(b,t->rec,len))return ip_tls_fail(t,4);
    ip_tls_step(t,7,enc);
    *type=h[0];
    if(!enc){if(len>*n)return ip_tls_fail(t,5);ip_copy(p,t->rec,len);*n=len;return 1;}
    if(t->gcm){
        if(len<24)return ip_tls_fail(t,5);ip_copy(nonce,t->siv,4);ip_copy(nonce+4,t->rec,8);
        if(len-24>*n)return ip_tls_fail(t,5);*n=len-24;ip_copy(p,t->rec+8,*n);ip_copy(tag,t->rec+8+*n,16);
        ip_tls_aad(aad,t->seqr,h[0],*n);if(!ip_aes_gcm_dec(t->swk,nonce,aad,13,p,*n,tag))return ip_tls_fail(t,5);t->seqr++;*type=h[0];return 1;
    }
    {unsigned mac_n=t->mac_n,pad,content;IPAes aes;uint8_t iv[16],prev[16],tmp[16],mac[32],got[32],macin[16+4096];
     if(len<32+mac_n||(len&15))return ip_tls_fail(t,5);ip_copy(iv,t->rec,16);ip_aes_set(&aes,t->swk);ip_copy(prev,iv,16);
     for(i=16;i<len;i+=16){ip_copy(tmp,t->rec+i,16);ip_aes_dec(&aes,t->rec+i,t->rec+i);ip_xor16(t->rec+i,t->rec+i,prev);ip_copy(prev,tmp,16);}
     pad=t->rec[len-1];if(16+mac_n+pad+1>len)return ip_tls_fail(t,5);content=len-16-mac_n-pad-1;if(content>*n)return ip_tls_fail(t,5);
     ip_copy(p,t->rec+16,content);ip_tls_aad(aad,t->seqr,h[0],content);
     ip_copy(macin,aad,13);ip_copy(macin+13,p,content);ip_hmac(t->smac,mac_n,macin,13+content,got,mac_n==20?160:256);
     ip_copy(mac,t->rec+16+content,mac_n);for(i=0;i<mac_n;i++)if(mac[i]!=got[i])return ip_tls_fail(t,5);
     t->seqr++;*n=content;*type=h[0];return 1;}
}
static int ip_tls_keys(IPTls *t){
    uint8_t seed[64],kb[128];unsigned kn;
    ip_copy(seed,t->cr,32);ip_copy(seed+32,t->sr,32);
    if(!ip_prf(t->premaster,t->premaster_n,"master secret",seed,64,t->master,48))return 0;
    ip_copy(seed,t->sr,32);ip_copy(seed+32,t->cr,32);
    kn=t->gcm?40:t->mac_n*2+32+32;
    if(!ip_prf(t->master,48,"key expansion",seed,64,kb,kn))return 0;
    if(t->gcm){ip_copy(t->cwk,kb,16);ip_copy(t->swk,kb+16,16);ip_copy(t->civ,kb+32,4);ip_copy(t->siv,kb+36,4);}
    else{unsigned m=t->mac_n;ip_copy(t->cmac,kb,m);ip_copy(t->smac,kb+m,m);ip_copy(t->cwk,kb+2*m,16);ip_copy(t->swk,kb+2*m+16,16);ip_copy(t->civ,kb+2*m+32,16);ip_copy(t->siv,kb+2*m+48,16);}
    return 1;
}
static unsigned ip_u24(const uint8_t *p){return (unsigned)p[0]<<16|(unsigned)p[1]<<8|p[2];}
static void ip_w24(uint8_t *p,unsigned n){p[0]=(uint8_t)(n>>16);p[1]=(uint8_t)(n>>8);p[2]=(uint8_t)n;}
static int ip_tls_clienthello(IPTls *t,uint8_t *p,unsigned *n){
    static const uint8_t suites[]={0xc0,0x2f,0xc0,0x27,0x00,0x3c,0x00,0x2f};
    unsigned at=0,ext,i;
    p[at++]=1;ip_w24(p+at,0);at+=3;p[at++]=3;p[at++]=3;ip_copy(p+at,t->cr,32);at+=32;p[at++]=0;
    p[at++]=0;p[at++]=sizeof(suites);ip_copy(p+at,suites,sizeof(suites));at+=sizeof(suites);
    p[at++]=1;p[at++]=0;
    ext=at;p[at++]=0;p[at++]=0;
    /* signature_algorithms */
    p[at++]=0;p[at++]=0x0d;p[at++]=0;p[at++]=8;p[at++]=0;p[at++]=6;p[at++]=4;p[at++]=1;p[at++]=2;p[at++]=1;p[at++]=4;p[at++]=3;
    /* elliptic_curves secp256r1 */
    p[at++]=0;p[at++]=0x0a;p[at++]=0;p[at++]=4;p[at++]=0;p[at++]=2;p[at++]=0;p[at++]=0x17;
    /* ec_point_formats */
    p[at++]=0;p[at++]=0x0b;p[at++]=0;p[at++]=2;p[at++]=1;p[at++]=0;
    p[ext]=(uint8_t)((at-ext-2)>>8);p[ext+1]=(uint8_t)(at-ext-2);
    ip_w24(p+1,at-4);*n=at;(void)i;return 1;
}
static int ip_tls_fill_hs(IPTls *t,IPBio *b,int enc){
    uint8_t type,body[16384];unsigned n=sizeof(body);
    if(!ip_tls_recv(t,b,&type,body,&n,enc))return 0;
    if(type==21){t->alert_level=n?body[0]:0;t->alert_description=n>1?body[1]:0;ip_tls_step(t,23,t->alert_level<<8|t->alert_description);return ip_tls_fail(t,6);}
    if(type!=22)return 0;
    if(t->hn+n>sizeof(t->hsbuf))return 0;ip_copy(t->hsbuf+t->hn,body,n);t->hn+=n;return 1;
}
static int ip_tls_msg(IPTls *t,unsigned *at,uint8_t *kind,const uint8_t **body,unsigned *len){
    if(*at+4>t->hn)return 0;*kind=t->hsbuf[*at];*len=ip_u24(t->hsbuf+*at+1);if(*at+4+*len>t->hn)return 0;
    *body=t->hsbuf+*at+4;ip_tls_hs(t,t->hsbuf+*at,4+*len);*at+=4+*len;return 1;
}
static int ip_tls_rsa_encrypt(IPBio *bio,const IPRsa *pub,const uint8_t *p,unsigned n,uint8_t *out,unsigned *outn){
    IPInt base,result;unsigned i,k=pub->k,retries;
    if(!bio->random||k>256||n+11>k)return 0;
    out[0]=0;out[1]=2;if(!bio->random(bio->ctx,out+2,k-n-3))return 0;
    for(i=2;i<k-n-1;i++){retries=0;while(!out[i]){if(retries++==16||!bio->random(bio->ctx,out+i,1))return 0;}}
    out[k-n-1]=0;ip_copy(out+k-n,p,n);ip_int_from_be(&base,out,k);ip_modexp(&result,&base,&pub->e,&pub->n);ip_int_to_be(&result,out,k);*outn=k;return 1;
}
static int ip_tls_handshake(IPTls *t,IPBio *bio,const uint8_t entropy[32]){
    uint8_t ch[512],msg[8192],fin[32],hash[32],type,verify[12];unsigned n,at=0,len,need_cr=0,got_shd=0,i;
    const uint8_t *body;uint8_t kind;
    ip_tls_step(t,1,0);
    if(!ip_pkcs1_parse(t->pair.key,t->pair.key_n,&t->host))return ip_tls_fail(t,1001);
    if(!ip_x509_rsa(t->pair.device_cert,t->pair.device_cert_n,&t->device.n,&t->device.e))return ip_tls_fail(t,1002);
    t->device.k=0;{unsigned b=t->device.n.n*4;while(b&&!((t->device.n.v[(b-1)/4]>>(((b-1)%4)*8))&0xff))b--;t->device.k=b;}
    ip_sha(entropy,32,t->cr,256);
    ip_tls_step(t,2,0);
    if(!ip_tls_clienthello(t,ch,&n)||(ip_tls_step(t,3,n),!ip_tls_send(t,bio,22,ch,n,0)))return ip_tls_fail(t,1003);ip_tls_hs(t,ch,n);
    t->hn=0;
    while(!got_shd){
        if(!ip_tls_fill_hs(t,bio,0))return ip_tls_fail(t,1004);
        while(at+4<=t->hn&&at+4+ip_u24(t->hsbuf+at+1)<=t->hn){
            ip_tls_step(t,24,0);unsigned save=t->tn;if(!ip_tls_msg(t,&at,&kind,&body,&len))return ip_tls_fail(t,1005);
            if(kind==2){ /* ServerHello */
                ip_tls_step(t,8,len);
                if(len<38||body[0]!=3||body[1]!=3)return ip_tls_fail(t,1006);ip_copy(t->sr,body+2,32);
                {unsigned sid=body[34];unsigned cs=35+sid;if(cs+3>len)return ip_tls_fail(t,1007);t->cipher=(unsigned)body[cs]<<8|body[cs+1];}
                ip_tls_step(t,8,t->cipher);
                if(t->cipher!=IP_TLS_ECDHE_GCM&&t->cipher!=IP_TLS_ECDHE_SHA256&&t->cipher!=IP_TLS_RSA_SHA256&&t->cipher!=IP_TLS_RSA_SHA)return ip_tls_fail(t,7);
                t->ecdhe=t->cipher==IP_TLS_ECDHE_GCM||t->cipher==IP_TLS_ECDHE_SHA256;
                t->gcm=t->cipher==IP_TLS_ECDHE_GCM;
                t->mac_n=t->gcm?0:t->cipher==IP_TLS_RSA_SHA?20:32;
            }else if(kind==11){ ip_tls_step(t,9,len); /* Paired device key is used below. */ }
            else if(kind==12 && t->ecdhe){
                ip_tls_step(t,10,len);unsigned p=0,pubn,sigalg,sign;uint8_t params[128],th[32];
                if(len<4||body[p++]!=3||((unsigned)body[p]<<8|body[p+1])!=0x17)return ip_tls_fail(t,1008);p+=2;
                pubn=body[p++];if(pubn!=65||p+pubn+4>len)return ip_tls_fail(t,1009);ip_copy(params,body,1+2+1+65);
                {IPPt peer;if(!ip_pt_from(&peer,body+p,65))return ip_tls_fail(t,1010);(void)peer;}p+=pubn;
                sigalg=(unsigned)body[p]<<8|body[p+1];p+=2;if(sigalg!=0x0401)return ip_tls_fail(t,1011);
                sign=(unsigned)body[p]<<8|body[p+1];p+=2;if(p+sign!=len)return ip_tls_fail(t,1012);
                {uint8_t tosign[32+32+69];ip_copy(tosign,t->cr,32);ip_copy(tosign+32,t->sr,32);ip_copy(tosign+64,body,1+2+1+65);ip_sha(tosign,64+69,th,256);
                 if(!ip_pkcs1_verify(&t->device,body+p,sign,th))return ip_tls_fail(t,1013);}
                if(!bio->random||!bio->random(bio->ctx,t->epriv,32))return ip_tls_fail(t,8);t->epriv[0]&=0x7f;t->epriv[31]|=1;ip_p256_keygen(t->epriv,t->epub);
                if(!ip_p256_ecdh(t->epriv,body+4,t->eshared))return ip_tls_fail(t,1014);
                ip_copy(t->premaster,t->eshared,32);t->premaster_n=32;
            }else if(kind==13){ip_tls_step(t,11,len);need_cr=1;}
            else if(kind==14){ip_tls_step(t,12,len);got_shd=1;}
            else if(kind==0){t->tn=save;return ip_tls_fail(t,1016);}
            (void)save;
        }
        if(at>4096&&!got_shd)return ip_tls_fail(t,1017);
    }
    if(!t->cipher)return ip_tls_fail(t,1018);
    if(!t->ecdhe){
        if(!bio->random||!bio->random(bio->ctx,t->premaster,48))return ip_tls_fail(t,8);t->premaster[0]=3;t->premaster[1]=3;t->premaster_n=48;
    }
    ip_tls_step(t,13,0);
    /* Certificate */
    {unsigned certn=t->pair.host_cert_n,m=0;msg[m++]=11;ip_w24(msg+m,0);m+=3;
     ip_w24(msg+m,3+certn);m+=3;ip_w24(msg+m,certn);m+=3;ip_copy(msg+m,t->pair.host_cert,certn);m+=certn;
     ip_w24(msg+1,m-4);if(!ip_tls_send(t,bio,22,msg,m,0))return ip_tls_fail(t,1019);ip_tls_hs(t,msg,m);}
    ip_tls_step(t,14,0);
    /* ClientKeyExchange */
    if(t->ecdhe){
        unsigned m=0;msg[m++]=16;ip_w24(msg+m,0);m+=3;msg[m++]=65;ip_copy(msg+m,t->epub,65);m+=65;ip_w24(msg+1,m-4);
        if(!ip_tls_send(t,bio,22,msg,m,0))return ip_tls_fail(t,1020);ip_tls_hs(t,msg,m);
    }else{
        uint8_t enc[256];unsigned enclen=0;IPRsa pub=t->device;
        if(!ip_tls_rsa_encrypt(bio,&pub,t->premaster,48,enc,&enclen))return ip_tls_fail(t,1021);
        {unsigned m=0;msg[m++]=16;ip_w24(msg+m,0);m+=3;msg[m++]=(uint8_t)(enclen>>8);msg[m++]=(uint8_t)enclen;ip_copy(msg+m,enc,enclen);m+=enclen;ip_w24(msg+1,m-4);
         if(!ip_tls_send(t,bio,22,msg,m,0))return ip_tls_fail(t,1022);ip_tls_hs(t,msg,m);}
    }
    ip_tls_step(t,15,0);
    if(!ip_tls_keys(t))return ip_tls_fail(t,1023);
    ip_tls_step(t,16,0);
    /* CertificateVerify */
    ip_tls_hash(t,hash);
    {uint8_t sig[256];unsigned sigl=0;unsigned m=0;if(!ip_pkcs1_sign(&t->host,hash,sig,&sigl))return ip_tls_fail(t,1024);
     msg[m++]=15;ip_w24(msg+m,0);m+=3;msg[m++]=4;msg[m++]=1;msg[m++]=(uint8_t)(sigl>>8);msg[m++]=(uint8_t)sigl;ip_copy(msg+m,sig,sigl);m+=sigl;ip_w24(msg+1,m-4);
     if(!ip_tls_send(t,bio,22,msg,m,0))return ip_tls_fail(t,1025);ip_tls_hs(t,msg,m);}
    ip_tls_step(t,17,0);
    /* CCS */
    {uint8_t ccs=1;if(!ip_tls_send(t,bio,20,&ccs,1,0))return ip_tls_fail(t,1026);}
    ip_tls_step(t,18,0);
    t->seqw=0;
    ip_tls_hash(t,hash);if(!ip_prf(t->master,48,"client finished",hash,32,verify,12))return ip_tls_fail(t,1027);
    {unsigned m=0;msg[m++]=20;ip_w24(msg+m,12);m+=3;ip_copy(msg+m,verify,12);m+=12;
     if(!ip_tls_send(t,bio,22,msg,m,1))return ip_tls_fail(t,1028);ip_tls_hs(t,msg,m);}
    ip_tls_step(t,19,0);
    /* Server CCS + Finished */
    {unsigned rn=sizeof(msg);if(!ip_tls_recv(t,bio,&type,msg,&rn,0)||type!=20)return ip_tls_fail(t,1029);}
    ip_tls_step(t,20,0);
    t->seqr=0;
    {unsigned rn=sizeof(msg);if(!ip_tls_recv(t,bio,&type,msg,&rn,1)||type!=22||rn<16||msg[0]!=20)return ip_tls_fail(t,1030);
    ip_tls_step(t,21,0);
     ip_tls_hash(t,hash);if(!ip_prf(t->master,48,"server finished",hash,32,fin,12))return ip_tls_fail(t,1031);
     /* transcript currently includes client Finished, which the server Finished must NOT include.
        Hash used for server finished is handshake through client finished. We already added client Finished.
        Standard: server Finished uses messages up to (including) client Finished. Yes. */
     for(i=0;i<12;i++)if(msg[4+i]!=fin[i])return ip_tls_fail(t,1032);}
    (void)need_cr;(void)len;(void)body;(void)kind;ip_tls_step(t,22,t->cipher);return 1;
}
#endif
