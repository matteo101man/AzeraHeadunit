#ifndef AZERA_RSA_H
#define AZERA_RSA_H
#include "crypto.h"
/* 2048-bit RSA, PKCS#1 v1.5. Limbs are little-endian uint32. */
#define IP_RSA_LIMBS 64
typedef struct {uint32_t v[IP_RSA_LIMBS+1];unsigned n;} IPInt;
typedef struct {IPInt n,e,d;unsigned k;} IPRsa; /* k = modulus bytes */
static void ip_int_clr(IPInt *a){ip_zero(a,sizeof(*a));}
static void ip_int_from_be(IPInt *a,const uint8_t *p,unsigned n){
    unsigned i;ip_int_clr(a);while(n&&!p[0]){p++;n--;}if(n>IP_RSA_LIMBS*4)n=IP_RSA_LIMBS*4;
    a->n=(n+3)/4;for(i=0;i<n;i++)a->v[(n-1-i)/4]|=(uint32_t)p[i]<<((n-1-i)%4)*8;
}
static void ip_int_to_be(const IPInt *a,uint8_t *p,unsigned n){
    unsigned i;ip_zero(p,n);for(i=0;i<n&&i<a->n*4;i++)p[n-1-i]=(uint8_t)(a->v[i/4]>>((i%4)*8));
}
static int ip_int_cmp(const IPInt *a,const IPInt *b){
    unsigned i=a->n>b->n?a->n:b->n;while(i){i--;if(a->v[i]>b->v[i])return 1;if(a->v[i]<b->v[i])return -1;}return 0;
}
static int ip_int_sub(IPInt *a,const IPInt *b){
    uint64_t br=0;unsigned i,n=a->n>b->n?a->n:b->n;
    for(i=0;i<n;i++){uint64_t x=a->v[i],y=b->v[i];uint64_t d=x-y-br;a->v[i]=(uint32_t)d;br=d>>63;}
    a->n=n;while(a->n&&!a->v[a->n-1])a->n--;return (int)br;
}
static void ip_int_shl(IPInt *a){
    uint32_t c=0;unsigned i,n=a->n;
    for(i=0;i<n;i++){uint32_t x=a->v[i];a->v[i]=(x<<1)|c;c=x>>31;}
    if(c&&n<=IP_RSA_LIMBS){a->v[n]=c;a->n=n+1;}
}
static void ip_modmul(IPInt *r,const IPInt *a,const IPInt *b,const IPInt *m){
    IPInt t;unsigned i,j,bits;ip_int_clr(&t);ip_int_clr(r);
    bits=b->n*32;while(bits&&!(b->v[(bits-1)/32]&(1u<<((bits-1)%32))))bits--;
    for(i=bits;i>0;i--){
        ip_int_shl(r);if(ip_int_cmp(r,m)>=0)ip_int_sub(r,m);
        if(b->v[(i-1)/32]&(1u<<((i-1)%32))){
            uint64_t c=0;unsigned n=r->n>a->n?r->n:a->n;
            for(j=0;j<n||c;j++){uint64_t s=(uint64_t)(j<r->n?r->v[j]:0)+(uint64_t)(j<a->n?a->v[j]:0)+c;if(j<=IP_RSA_LIMBS)r->v[j]=(uint32_t)s;c=s>>32;}
            r->n=j<=IP_RSA_LIMBS?j:IP_RSA_LIMBS+1;while(ip_int_cmp(r,m)>=0)ip_int_sub(r,m);
        }
    }
    (void)t;
}
static void ip_modexp_slow(IPInt *r,const IPInt *base,const IPInt *exp,const IPInt *m){
    IPInt b=*base,e=*exp,t;unsigned bits,i;ip_int_clr(r);r->v[0]=1;r->n=1;
    bits=e.n*32;while(bits&&!(e.v[(bits-1)/32]&(1u<<((bits-1)%32))))bits--;
    for(i=bits;i>0;i--){
        ip_modmul(&t,r,r,m);*r=t;
        if(e.v[(i-1)/32]&(1u<<((i-1)%32))){ip_modmul(&t,r,&b,m);*r=t;}
    }
}
/* ---- Montgomery arithmetic (2.0.1, car-side pairing key generation) ----
 * CIOS multiplication for odd moduli of up to IP_RSA_LIMBS limbs; about 20x
 * faster than the bit-serial ip_modmul. No division instructions (CE6 ARM has
 * no UDIV and the driver links no compiler-rt divide helpers). */
typedef struct {IPInt m,rr;uint32_t inv;unsigned n;} IPMont;
static uint32_t ip_limb(const IPInt *a,unsigned i){return i<a->n?a->v[i]:0;}
static void ip_mont_mul(IPInt *r,const IPInt *a,const IPInt *b,const IPMont *M){
    uint32_t t[IP_RSA_LIMBS+2],m,bi;unsigned i,j,n=M->n;uint64_t c;
    for(i=0;i<n+2;i++)t[i]=0;
    for(i=0;i<n;i++){
        bi=ip_limb(b,i);c=0;
        for(j=0;j<n;j++){c+=(uint64_t)t[j]+(uint64_t)ip_limb(a,j)*bi;t[j]=(uint32_t)c;c>>=32;}
        c+=t[n];t[n]=(uint32_t)c;t[n+1]=(uint32_t)(c>>32);
        m=t[0]*M->inv;c=(uint64_t)t[0]+(uint64_t)m*M->m.v[0];c>>=32;
        for(j=1;j<n;j++){c+=(uint64_t)t[j]+(uint64_t)m*M->m.v[j];t[j-1]=(uint32_t)c;c>>=32;}
        c+=t[n];t[n-1]=(uint32_t)c;c>>=32;t[n]=t[n+1]+(uint32_t)c;
    }
    ip_int_clr(r);for(i=0;i<=n;i++)r->v[i]=t[i];r->n=n+1;while(r->n&&!r->v[r->n-1])r->n--;
    if(ip_int_cmp(r,&M->m)>=0)ip_int_sub(r,&M->m);
}
/* 0 = modulus not usable (even, zero or too long). */
static int ip_mont_init(IPMont *M,const IPInt *m){
    uint32_t x;unsigned i;ip_zero(M,sizeof(*M));
    if(!m->n||m->n>IP_RSA_LIMBS||!(m->v[0]&1))return 0;
    M->m=*m;M->n=m->n;x=m->v[0];x*=2-m->v[0]*x;x*=2-m->v[0]*x;x*=2-m->v[0]*x;x*=2-m->v[0]*x;M->inv=0u-x;
    ip_int_clr(&M->rr);M->rr.v[0]=1;M->rr.n=1;                 /* R^2 mod m by doubling: 2^(64n) */
    for(i=0;i<64*M->n;i++){ip_int_shl(&M->rr);if(ip_int_cmp(&M->rr,&M->m)>=0)ip_int_sub(&M->rr,&M->m);}
    return 1;
}
/* r = base^exp mod m, base < m. */
static void ip_mont_exp(IPInt *r,const IPInt *base,const IPInt *exp,const IPMont *M){
    IPInt x,b,one,t;unsigned bits,i;
    ip_int_clr(&one);one.v[0]=1;one.n=1;
    ip_mont_mul(&b,base,&M->rr,M);ip_mont_mul(&x,&one,&M->rr,M);
    bits=exp->n*32;while(bits&&!(exp->v[(bits-1)/32]&(1u<<((bits-1)%32))))bits--;
    for(i=bits;i>0;i--){
        ip_mont_mul(&t,&x,&x,M);x=t;
        if(exp->v[(i-1)/32]&(1u<<((i-1)%32))){ip_mont_mul(&t,&x,&b,M);x=t;}
    }
    ip_mont_mul(r,&x,&one,M);
}
static void ip_modexp(IPInt *r,const IPInt *base,const IPInt *exp,const IPInt *m){
    IPMont M;IPInt b=*base;
    if(!ip_mont_init(&M,m)){ip_modexp_slow(r,base,exp,m);return;}
    if(ip_int_cmp(&b,m)>=0){IPInt one;ip_int_clr(&one);one.v[0]=1;one.n=1;ip_modmul(&b,base,&one,m);}
    ip_mont_exp(r,&b,exp,&M);
}
static int ip_der_len(const uint8_t *p,unsigned n,unsigned *at,unsigned *len){
    unsigned c;if(*at>=n)return 0;c=p[(*at)++];
    if(c<0x80){*len=c;return *at+c<=n;}
    if(c==0x81){if(*at>=n)return 0;*len=p[(*at)++];return *at+*len<=n;}
    if(c==0x82){if(*at+1>=n)return 0;*len=(unsigned)p[*at]<<8|p[*at+1];*at+=2;return *at+*len<=n;}
    return 0;
}
static int ip_der_enter(const uint8_t *p,unsigned n,unsigned *at,unsigned tag,unsigned *end){
    unsigned len;if(*at>=n||p[*at]!=tag)return 0;(*at)++;if(!ip_der_len(p,n,at,&len))return 0;*end=*at+len;return 1;
}
static int ip_der_int(const uint8_t *p,unsigned n,unsigned *at,IPInt *out){
    unsigned end,len;if(!ip_der_enter(p,n,at,0x02,&end))return 0;len=end-*at;if(!len)return 0;
    /* A 2048-bit INTEGER is 257 bytes when the high bit is set: one leading 0x00. */
    while(len>1&&p[*at]==0){(*at)++;len--;}
    if(len>IP_RSA_LIMBS*4)return 0;
    ip_int_from_be(out,p+*at,len);*at=end;return out->n!=0||len==1;
}
static int ip_pkcs1_parse(const uint8_t *p,unsigned n,IPRsa *k){
    unsigned at=0,end,inner,i;ip_zero(k,sizeof(*k));
    if(!n||p[0]!=0x30)return 0;if(!ip_der_enter(p,n,&at,0x30,&end))return 0;
    /* PKCS#8: SEQUENCE { int, alg, OCTET STRING { PKCS#1 } } */
    if(at<end&&p[at]==0x02){
        IPInt ver;unsigned save=at;if(!ip_der_int(p,end,&at,&ver))return 0;
        if(at<end&&p[at]==0x30){
            unsigned alg_end,oct_end,oct_at;if(!ip_der_enter(p,end,&at,0x30,&alg_end))return 0;at=alg_end;
            if(!ip_der_enter(p,end,&at,0x04,&oct_end))return 0;oct_at=at;return ip_pkcs1_parse(p+oct_at,oct_end-oct_at,k);
        }
        at=save;
    }
    {IPInt ver;if(!ip_der_int(p,end,&at,&ver))return 0;}
    if(!ip_der_int(p,end,&at,&k->n)||!ip_der_int(p,end,&at,&k->e)||!ip_der_int(p,end,&at,&k->d))return 0;
    k->k=(k->n.n*4);while(k->k&&!((k->n.v[(k->k-1)/4]>>(((k->k-1)%4)*8))&0xff))k->k--;
    if(k->k<64||k->k>256)return 0;(void)inner;(void)i;return 1;
}
static int ip_x509_rsa(const uint8_t *p,unsigned n,IPInt *mod,IPInt *exp){
    unsigned at=0,end,tbs,spki,bit,i;
    if(!ip_der_enter(p,n,&at,0x30,&end))return 0;
    if(!ip_der_enter(p,end,&at,0x30,&tbs))return 0;
    if(at<tbs&&p[at]==0xa0){unsigned ve;if(!ip_der_enter(p,tbs,&at,0xa0,&ve))return 0;at=ve;}
    for(i=0;i<5;i++){unsigned skip;if(at>=tbs)return 0;if(!ip_der_enter(p,tbs,&at,p[at],&skip))return 0;at=skip;}
    if(!ip_der_enter(p,tbs,&at,0x30,&spki))return 0;
    {unsigned alg;if(!ip_der_enter(p,spki,&at,0x30,&alg))return 0;at=alg;}
    if(!ip_der_enter(p,spki,&at,0x03,&bit))return 0;
    if(at>=bit||p[at]!=0)return 0;at++; /* unused bits */
    {unsigned seq;if(!ip_der_enter(p,bit,&at,0x30,&seq))return 0;
     if(!ip_der_int(p,seq,&at,mod)||!ip_der_int(p,seq,&at,exp))return 0;}
    return mod->n&&exp->n;
}
static int ip_pkcs1_type2(const IPRsa *pub,const uint8_t *m,unsigned mn,uint8_t *out,unsigned *outn,uint32_t rng){
    unsigned k=pub->k,i;IPInt base,res;if(mn+11>k||k>256)return 0;
    out[0]=0;out[1]=2;for(i=2;i<k-mn-1;i++){rng=rng*1664525u+1013904223u;out[i]=(uint8_t)(rng|1);}out[k-mn-1]=0;ip_copy(out+k-mn,m,mn);
    ip_int_from_be(&base,out,k);ip_modexp(&res,&base,&pub->e,&pub->n);ip_int_to_be(&res,out,k);*outn=k;return 1;
}
static const uint8_t ip_sha256_digestinfo[]={0x30,0x31,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01,0x05,0x00,0x04,0x20};
static int ip_pkcs1_verify(const IPRsa *pub,const uint8_t *sig,unsigned sn,const uint8_t hash[32]){
    IPInt base,res;uint8_t out[256];unsigned k=pub->k,di=sizeof(ip_sha256_digestinfo)+32,i;
    if(sn!=k||k>256||di+11>k)return 0;
    ip_int_from_be(&base,sig,k);ip_modexp(&res,&base,&pub->e,&pub->n);ip_int_to_be(&res,out,k);
    if(out[0]||out[1]!=1)return 0;for(i=2;i<k-di-1;i++)if(out[i]!=0xff)return 0;if(out[k-di-1])return 0;
    for(i=0;i<sizeof(ip_sha256_digestinfo);i++)if(out[k-di+i]!=ip_sha256_digestinfo[i])return 0;
    for(i=0;i<32;i++)if(out[k-32+i]!=hash[i])return 0;return 1;
}
static int ip_pkcs1_sign(const IPRsa *key,const uint8_t hash[32],uint8_t *out,unsigned *outn){
    unsigned k=key->k,i,di=sizeof(ip_sha256_digestinfo)+32;IPInt base,res;if(di+11>k||k>256)return 0;
    out[0]=0;out[1]=1;for(i=2;i<k-di-1;i++)out[i]=0xff;out[k-di-1]=0;
    ip_copy(out+k-di,ip_sha256_digestinfo,sizeof(ip_sha256_digestinfo));ip_copy(out+k-32,hash,32);
    ip_int_from_be(&base,out,k);ip_modexp(&res,&base,&key->d,&key->n);ip_int_to_be(&res,out,k);*outn=k;return 1;
}
#endif
