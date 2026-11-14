#ifndef AZERA_CRYPTO_H
#define AZERA_CRYPTO_H
#include "wire.h"
/* SHA-1 / SHA-256 / HMAC / TLS 1.2 PRF / AES-128 CBC + GCM. Static, no heap. */
static uint32_t ip_rotr(uint32_t x,unsigned n){return x>>n|x<<(32-n);}
static uint32_t ip_be32r(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static void ip_be32w(uint8_t *p,uint32_t v){p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
typedef struct {uint32_t h[8],nl,nh;unsigned n,bits;uint8_t b[128];} IPHash;
static void ip_sha1_init(IPHash *s){ip_zero(s,sizeof(*s));s->h[0]=0x67452301;s->h[1]=0xefcdab89;s->h[2]=0x98badcfe;s->h[3]=0x10325476;s->h[4]=0xc3d2e1f0;s->bits=160;}
static void ip_sha256_init(IPHash *s){ip_zero(s,sizeof(*s));s->h[0]=0x6a09e667;s->h[1]=0xbb67ae85;s->h[2]=0x3c6ef372;s->h[3]=0xa54ff53a;s->h[4]=0x510e527f;s->h[5]=0x9b05688c;s->h[6]=0x1f83d9ab;s->h[7]=0x5be0cd19;s->bits=256;}
static void ip_sha1_block(IPHash *s,const uint8_t *p){
    uint32_t w[80],a=s->h[0],b=s->h[1],c=s->h[2],d=s->h[3],e=s->h[4],f,k,t;unsigned i;
    for(i=0;i<16;i++)w[i]=ip_be32r(p+i*4);
    for(i=16;i<80;i++){t=w[i-3]^w[i-8]^w[i-14]^w[i-16];w[i]=t<<1|t>>31;}
    for(i=0;i<80;i++){
        if(i<20){f=(b&c)|(~b&d);k=0x5a827999;}else if(i<40){f=b^c^d;k=0x6ed9eba1;}
        else if(i<60){f=(b&c)|(b&d)|(c&d);k=0x8f1bbcdc;}else{f=b^c^d;k=0xca62c1d6;}
        t=(a<<5|a>>27)+f+e+k+w[i];e=d;d=c;c=b<<30|b>>2;b=a;a=t;
    }
    s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;
}
static void ip_sha256_block(IPHash *s,const uint8_t *p){
    static const uint32_t K[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64],a=s->h[0],b=s->h[1],c=s->h[2],d=s->h[3],e=s->h[4],f=s->h[5],g=s->h[6],h=s->h[7],t1,t2;unsigned i;
    for(i=0;i<16;i++)w[i]=ip_be32r(p+i*4);
    for(i=16;i<64;i++){uint32_t s0=ip_rotr(w[i-15],7)^ip_rotr(w[i-15],18)^(w[i-15]>>3),s1=ip_rotr(w[i-2],17)^ip_rotr(w[i-2],19)^(w[i-2]>>10);w[i]=w[i-16]+s0+w[i-7]+s1;}
    for(i=0;i<64;i++){
        t1=h+(ip_rotr(e,6)^ip_rotr(e,11)^ip_rotr(e,25))+((e&f)^(~e&g))+K[i]+w[i];
        t2=(ip_rotr(a,2)^ip_rotr(a,13)^ip_rotr(a,22))+((a&b)^(a&c)^(b&c));
        h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
    }
    s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;
}
static void ip_hash_data(IPHash *s,const uint8_t *p,unsigned n){
    unsigned bl=s->bits==160?64u:64u;
    while(n){unsigned room=bl-s->n,take=n<room?n:room;ip_copy(s->b+s->n,p,take);s->n+=take;p+=take;n-=take;
        s->nl+=take*8;if(s->nl<take*8)s->nh++;
        if(s->n==bl){if(s->bits==160)ip_sha1_block(s,s->b);else ip_sha256_block(s,s->b);s->n=0;}}
}
static void ip_hash_final(IPHash *s,uint8_t *out){
    unsigned bl=64,words=s->bits/32,i;uint8_t pad[8];
    ip_be32w(pad,s->nh);ip_be32w(pad+4,s->nl);
    {uint8_t z=0x80;ip_hash_data(s,&z,1);z=0;while(s->n!=(bl-8))ip_hash_data(s,&z,1);ip_hash_data(s,pad,8);}
    for(i=0;i<words;i++)ip_be32w(out+i*4,s->h[i]);
}
static void ip_sha(const uint8_t *p,unsigned n,uint8_t *out,unsigned bits){IPHash s;if(bits==160)ip_sha1_init(&s);else ip_sha256_init(&s);ip_hash_data(&s,p,n);ip_hash_final(&s,out);}
static void ip_hmac(const uint8_t *key,unsigned kn,const uint8_t *p,unsigned n,uint8_t *out,unsigned bits){
    uint8_t k[64],in[64],outp[64],inner[32];unsigned i,hs=bits/8;IPHash s;
    ip_zero(k,64);if(kn>64){ip_sha(key,kn,k,bits);}else ip_copy(k,key,kn);
    for(i=0;i<64;i++){in[i]=k[i]^0x36;outp[i]=k[i]^0x5c;}
    if(bits==160)ip_sha1_init(&s);else ip_sha256_init(&s);
    ip_hash_data(&s,in,64);ip_hash_data(&s,p,n);ip_hash_final(&s,inner);
    if(bits==160)ip_sha1_init(&s);else ip_sha256_init(&s);
    ip_hash_data(&s,outp,64);ip_hash_data(&s,inner,hs);ip_hash_final(&s,out);
}
static int ip_prf(const uint8_t *secret,unsigned sn,const char *label,const uint8_t *seed,unsigned seedn,uint8_t *out,unsigned outn){
    uint8_t a[32],buf[128+32],t[32];unsigned ln=0,have=0,i,step=32;while(label[ln])ln++;
    if(ln+seedn>128||outn>128)return 0;
    ip_copy(buf,(const uint8_t*)label,ln);ip_copy(buf+ln,seed,seedn);
    ip_hmac(secret,sn,buf,ln+seedn,a,256);
    while(have<outn){
        ip_copy(buf,a,32);ip_copy(buf+32,(const uint8_t*)label,ln);ip_copy(buf+32+ln,seed,seedn);
        ip_hmac(secret,sn,buf,32+ln+seedn,t,256);
        for(i=0;i<step&&have<outn;i++)out[have++]=t[i];
        ip_hmac(secret,sn,a,32,a,256);
    }
    return 1;
}
static const uint8_t ip_sbox[256]={
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16};
static uint8_t ip_xtime(uint8_t x){return (uint8_t)((x<<1)^((x>>7)*0x1b));}
typedef struct {uint8_t rk[176];} IPAes;
static void ip_aes_set(IPAes *a,const uint8_t key[16]){
    static const uint8_t rcon[10]={0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36};
    unsigned i;ip_copy(a->rk,key,16);
    for(i=16;i<176;i+=4){
        uint8_t t0=a->rk[i-4],t1=a->rk[i-3],t2=a->rk[i-2],t3=a->rk[i-1];
        if(i%16==0){uint8_t k=t0;t0=ip_sbox[t1]^rcon[i/16-1];t1=ip_sbox[t2];t2=ip_sbox[t3];t3=ip_sbox[k];}
        a->rk[i]=(uint8_t)(a->rk[i-16]^t0);a->rk[i+1]=(uint8_t)(a->rk[i-15]^t1);
        a->rk[i+2]=(uint8_t)(a->rk[i-14]^t2);a->rk[i+3]=(uint8_t)(a->rk[i-13]^t3);
    }
}
static void ip_aes_enc(const IPAes *a,const uint8_t in[16],uint8_t out[16]){
    uint8_t s[16],t[16];unsigned r,i;ip_copy(s,in,16);
    for(i=0;i<16;i++)s[i]^=a->rk[i];
    for(r=1;r<=10;r++){
        for(i=0;i<16;i++)t[i]=ip_sbox[s[i]];
        s[0]=t[0];s[1]=t[5];s[2]=t[10];s[3]=t[15];s[4]=t[4];s[5]=t[9];s[6]=t[14];s[7]=t[3];
        s[8]=t[8];s[9]=t[13];s[10]=t[2];s[11]=t[7];s[12]=t[12];s[13]=t[1];s[14]=t[6];s[15]=t[11];
        if(r!=10)for(i=0;i<16;i+=4){uint8_t a0=s[i],a1=s[i+1],a2=s[i+2],a3=s[i+3];
            s[i]=(uint8_t)(ip_xtime(a0)^ip_xtime(a1)^a1^a2^a3);s[i+1]=(uint8_t)(a0^ip_xtime(a1)^ip_xtime(a2)^a2^a3);
            s[i+2]=(uint8_t)(a0^a1^ip_xtime(a2)^ip_xtime(a3)^a3);s[i+3]=(uint8_t)(ip_xtime(a0)^a0^a1^a2^ip_xtime(a3));}
        for(i=0;i<16;i++)s[i]^=a->rk[r*16+i];
    }
    ip_copy(out,s,16);
}
static void ip_xor16(uint8_t *d,const uint8_t *a,const uint8_t *b){unsigned i;for(i=0;i<16;i++)d[i]=(uint8_t)(a[i]^b[i]);}
static void ip_aes_cbc_enc(const IPAes *a,uint8_t iv[16],uint8_t *p,unsigned n){
    unsigned i;uint8_t b[16];for(i=0;i<n;i+=16){ip_xor16(b,p+i,iv);ip_aes_enc(a,b,p+i);ip_copy(iv,p+i,16);}
}
static void ip_ghash_mul(uint8_t z[16],const uint8_t x[16],const uint8_t y[16]){
    uint8_t v[16],r[16];int i,j;ip_zero(r,16);ip_copy(v,y,16);
    for(i=0;i<16;i++)for(j=7;j>=0;j--){
        unsigned k;uint8_t lsb=v[15]&1;
        if(x[i]&(1u<<j))for(k=0;k<16;k++)r[k]^=v[k];
        for(k=15;k>0;k--)v[k]=(uint8_t)((v[k]>>1)|(v[k-1]<<7));v[0]>>=1;
        if(lsb)v[0]^=0xe1;
    }
    ip_copy(z,r,16);
}
static void ip_ghash(const uint8_t h[16],const uint8_t *aad,unsigned aadn,const uint8_t *c,unsigned cn,uint8_t out[16]){
    uint8_t y[16],blk[16];unsigned i;ip_zero(y,16);
    for(i=0;i<aadn;i+=16){ip_zero(blk,16);ip_copy(blk,aad+i,aadn-i<16?aadn-i:16);ip_xor16(blk,blk,y);ip_ghash_mul(y,blk,h);}
    for(i=0;i<cn;i+=16){ip_zero(blk,16);ip_copy(blk,c+i,cn-i<16?cn-i:16);ip_xor16(blk,blk,y);ip_ghash_mul(y,blk,h);}
    ip_zero(blk,16);ip_be32w(blk+4,aadn*8);ip_be32w(blk+12,cn*8);ip_xor16(blk,blk,y);ip_ghash_mul(out,blk,h);
}
static void ip_inc32(uint8_t ctr[16]){unsigned i;for(i=16;i-- >12;){if(++ctr[i])break;}}
static void ip_aes_ctr(const IPAes *a,uint8_t ctr[16],uint8_t *p,unsigned n){
    uint8_t ks[16];unsigned i,j;for(i=0;i<n;i+=16){ip_aes_enc(a,ctr,ks);ip_inc32(ctr);for(j=0;j<16&&i+j<n;j++)p[i+j]^=ks[j];}
}
static int ip_aes_gcm_enc(const uint8_t key[16],const uint8_t nonce[12],const uint8_t *aad,unsigned aadn,uint8_t *p,unsigned n,uint8_t tag[16]){
    IPAes a;uint8_t h[16],j0[16],ctr[16],s[16];ip_aes_set(&a,key);ip_zero(h,16);ip_aes_enc(&a,h,h);
    ip_copy(j0,nonce,12);j0[12]=j0[13]=j0[14]=0;j0[15]=1;
    ip_copy(ctr,j0,16);ip_inc32(ctr);ip_aes_ctr(&a,ctr,p,n);
    ip_ghash(h,aad,aadn,p,n,s);ip_aes_enc(&a,j0,j0);ip_xor16(tag,s,j0);return 1;
}
static int ip_aes_gcm_dec(const uint8_t key[16],const uint8_t nonce[12],const uint8_t *aad,unsigned aadn,uint8_t *p,unsigned n,const uint8_t tag[16]){
    IPAes a;uint8_t h[16],j0[16],ej0[16],ctr[16],s[16],got[16];unsigned i,d=0;ip_aes_set(&a,key);ip_zero(h,16);ip_aes_enc(&a,h,h);
    ip_copy(j0,nonce,12);j0[12]=j0[13]=j0[14]=0;j0[15]=1;
    ip_ghash(h,aad,aadn,p,n,s);ip_aes_enc(&a,j0,ej0);ip_xor16(got,s,ej0);
    for(i=0;i<16;i++)d|=got[i]^tag[i];if(d)return 0;
    ip_copy(ctr,j0,16);ip_inc32(ctr);ip_aes_ctr(&a,ctr,p,n);return 1;
}
#endif
