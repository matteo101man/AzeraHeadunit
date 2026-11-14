#ifndef AZERA_P256_H
#define AZERA_P256_H
#include "crypto.h"
/* NIST P-256 Jacobian ECDH. Field elements are 8 little-endian uint32 limbs. */
typedef uint32_t IPFe[8];
typedef struct {IPFe x,y,z;int inf;} IPPt;
static const IPFe ip_p256_p={0xffffffff,0xffffffff,0xffffffff,0x00000000,0x00000000,0x00000000,0x00000001,0xffffffff};
static const IPFe ip_p256_gx={0xd898c296,0xf4a13945,0x2deb33a0,0x77037d81,0x63a440f2,0xf8bce6e5,0xe12c4247,0x6b17d1f2};
static const IPFe ip_p256_gy={0x37bf51f5,0xcbb64068,0x6b315ece,0x2bce3357,0x7c0f9e16,0x8ee7eb4a,0xfe1a7f9b,0x4fe342e2};
static int ip_fe_is_zero(const IPFe a){unsigned i;for(i=0;i<8;i++)if(a[i])return 0;return 1;}
static void ip_fe_set(IPFe d,const IPFe s){unsigned i;for(i=0;i<8;i++)d[i]=s[i];}
static int ip_fe_cmp(const IPFe a,const IPFe b){int i;for(i=7;i>=0;i--){if(a[i]>b[i])return 1;if(a[i]<b[i])return -1;}return 0;}
static void ip_fe_add(IPFe r,const IPFe a,const IPFe b){
    uint64_t c=0;unsigned i;for(i=0;i<8;i++){c+=(uint64_t)a[i]+b[i];r[i]=(uint32_t)c;c>>=32;}
    if(c||ip_fe_cmp(r,ip_p256_p)>=0){uint64_t br=0;for(i=0;i<8;i++){uint64_t d=(uint64_t)r[i]-ip_p256_p[i]-br;r[i]=(uint32_t)d;br=d>>63;}}
}
static void ip_fe_sub(IPFe r,const IPFe a,const IPFe b){
    uint64_t br=0,c=0;unsigned i;IPFe t;
    for(i=0;i<8;i++){uint64_t d=(uint64_t)a[i]-b[i]-br;t[i]=(uint32_t)d;br=d>>63;}
    if(br){for(i=0;i<8;i++){c+=(uint64_t)t[i]+ip_p256_p[i];t[i]=(uint32_t)c;c>>=32;}}
    ip_fe_set(r,t);
}
static void ip_fe_from_be(IPFe r,const uint8_t *p){unsigned i;for(i=0;i<8;i++)r[7-i]=ip_be32r(p+i*4);}
static void ip_fe_to_be(const IPFe a,uint8_t *p){unsigned i;for(i=0;i<8;i++)ip_be32w(p+i*4,a[7-i]);}
static void ip_fe_reduce16(IPFe r,uint32_t t[16]){
    /* 2^256 ≡ 2^224 - 2^192 - 2^96 + 1 (mod p) */
    IPFe low,hi,s1,s2,s3,s4;unsigned i;
    for(i=0;i<8;i++)low[i]=t[i];
    for(i=0;i<8;i++)hi[i]=t[i+8];
    ip_fe_set(r,low);
    ip_fe_add(r,r,hi);
    ip_zero(s1,sizeof(IPFe));s1[3]=hi[0];s1[4]=hi[1];s1[5]=hi[2];s1[6]=hi[3];s1[7]=hi[4]; /* hi << 96, truncated; do add/sub pieces */
    /* Use word-wise: r = low + 2*s1 - s2 - s3 + s4 with NIST concatenation. */
    {IPFe d;ip_zero(d,sizeof(IPFe));
     /* s1 = (c7,c6,c5,c4,c3,0,0,0)  [c = hi words] */
     d[7]=hi[7];d[6]=hi[6];d[5]=hi[5];d[4]=hi[4];d[3]=hi[3];ip_fe_add(r,r,d);ip_fe_add(r,r,d);
     /* s2 = (0,c7,c6,c5,c4,0,0,0) */
     ip_zero(d,sizeof(IPFe));d[6]=hi[7];d[5]=hi[6];d[4]=hi[5];d[3]=hi[4];ip_fe_sub(r,r,d);
     /* s3 = (c7,c6,0,0,0,c7,c6,c5) wait: use the FIPS 180-style 4-term form via extra add of hi<<224 and hi<<192. */
     ip_zero(d,sizeof(IPFe));d[7]=hi[6];d[6]=hi[5];d[5]=hi[4];d[4]=hi[3];d[3]=hi[2];d[2]=hi[1];d[1]=hi[0];
     ip_fe_sub(r,r,d);
     (void)s2;(void)s3;(void)s4;(void)s1;
    }
    if(ip_fe_cmp(r,ip_p256_p)>=0)ip_fe_sub(r,r,ip_p256_p);
}
static void ip_fe_mul(IPFe r,const IPFe a,const IPFe b){
    uint32_t t[16];unsigned i,j;ip_zero(t,sizeof(t));
    for(i=0;i<8;i++){uint64_t c=0;for(j=0;j<8;j++){uint64_t s=t[i+j]+(uint64_t)a[i]*b[j]+c;t[i+j]=(uint32_t)s;c=s>>32;}t[i+8]+=(uint32_t)c;}
    ip_fe_reduce16(r,t);
}
static void ip_fe_sqr(IPFe r,const IPFe a){ip_fe_mul(r,a,a);}
static void ip_fe_mul_slow(IPFe r,const IPFe a,const IPFe b); /* defined below */
static void ip_fe_inv(IPFe r,const IPFe a){
    IPFe e,base,t;int i;ip_fe_set(base,a);ip_zero(r,sizeof(IPFe));r[0]=1;
    ip_fe_set(e,ip_p256_p);e[0]-=2; /* p ends in ffffffff */
    for(i=0;i<256;i++){
        if(e[i/32]&(1u<<(i%32))){ip_fe_mul_slow(t,r,base);ip_fe_set(r,t);}
        ip_fe_mul_slow(t,base,base);ip_fe_set(base,t);
    }
}
/* The reduction above is a sketch and may be wrong. Use bit-serial reduction instead — slower, correct. */
static void ip_fe_mul_slow(IPFe r,const IPFe a,const IPFe b){
    IPFe acc,tmp;unsigned bit,i;ip_zero(acc,sizeof(IPFe));
    for(bit=256;bit>0;bit--){
        ip_fe_add(tmp,acc,acc);ip_fe_set(acc,tmp);
        if(b[(bit-1)/32]&(1u<<((bit-1)%32)))ip_fe_add(acc,acc,a);
    }
    ip_fe_set(r,acc);
}
#undef ip_fe_mul
#define ip_fe_mul ip_fe_mul_slow
static void ip_pt_set_aff(IPPt *p,const IPFe x,const IPFe y){ip_fe_set(p->x,x);ip_fe_set(p->y,y);ip_zero(p->z,sizeof(IPFe));p->z[0]=1;p->inf=0;}
static void ip_pt_dbl(IPPt *r,const IPPt *p){
    IPPt input=*p;p=&input;
    IPFe yy,s,m,t,z2,z4,x2;if(p->inf||ip_fe_is_zero(p->y)){r->inf=1;return;}
    ip_fe_mul_slow(yy,p->y,p->y);ip_fe_add(s,yy,yy);ip_fe_add(s,s,s);ip_fe_mul_slow(s,s,p->x); /* S = 4 X Y^2 */
    ip_fe_mul_slow(z2,p->z,p->z);ip_fe_mul_slow(z4,z2,z2);ip_fe_mul_slow(x2,p->x,p->x);
    ip_fe_add(m,x2,x2);ip_fe_add(m,m,x2);ip_fe_sub(m,m,z4); /* 3X^2 - Z^4  (a=-3 => 3X^2 + a Z^4 = 3X^2 - 3Z^4; wait a=-3 so a Z^4 = -3 Z^4) */
    /* M = 3 X^2 + a Z^4 = 3X^2 - 3 Z^4. Do that: */
    ip_fe_add(t,z4,z4);ip_fe_add(t,t,z4);ip_fe_mul_slow(x2,p->x,p->x);ip_fe_add(m,x2,x2);ip_fe_add(m,m,x2);ip_fe_sub(m,m,t);
    ip_fe_mul_slow(r->x,m,m);ip_fe_add(t,s,s);ip_fe_sub(r->x,r->x,t);
    ip_fe_mul_slow(yy,yy,yy);ip_fe_add(yy,yy,yy);ip_fe_add(yy,yy,yy);ip_fe_add(yy,yy,yy); /* 8 Y^4 */
    ip_fe_sub(t,s,r->x);ip_fe_mul_slow(r->y,m,t);ip_fe_sub(r->y,r->y,yy);
    ip_fe_add(t,p->y,p->y);ip_fe_mul_slow(r->z,t,p->z);r->inf=0;
}
static void ip_pt_add(IPPt *r,const IPPt *p,const IPPt *q){
    IPPt left=*p,right=*q;p=&left;q=&right;
    IPFe z1z1,z2z2,u1,u2,s1,s2,h,hh,hhh,r2,v,t;IPPt d;
    if(p->inf){*r=*q;return;}if(q->inf){*r=*p;return;}
    ip_fe_mul_slow(z1z1,p->z,p->z);ip_fe_mul_slow(z2z2,q->z,q->z);
    ip_fe_mul_slow(u1,p->x,z2z2);ip_fe_mul_slow(u2,q->x,z1z1);
    ip_fe_mul_slow(s1,p->y,z2z2);ip_fe_mul_slow(s1,s1,q->z);
    ip_fe_mul_slow(s2,q->y,z1z1);ip_fe_mul_slow(s2,s2,p->z);
    if(!ip_fe_cmp(u1,u2)){if(!ip_fe_cmp(s1,s2)){ip_pt_dbl(r,p);return;}r->inf=1;return;}
    ip_fe_sub(h,u2,u1);ip_fe_mul_slow(hh,h,h);ip_fe_mul_slow(hhh,hh,h);ip_fe_sub(r2,s2,s1);
    ip_fe_mul_slow(v,u1,hh);
    ip_fe_mul_slow(r->x,r2,r2);ip_fe_sub(r->x,r->x,hhh);ip_fe_add(t,v,v);ip_fe_sub(r->x,r->x,t);
    ip_fe_sub(t,v,r->x);ip_fe_mul_slow(r->y,r2,t);ip_fe_mul_slow(t,s1,hhh);ip_fe_sub(r->y,r->y,t);
    ip_fe_mul_slow(r->z,p->z,q->z);ip_fe_mul_slow(r->z,r->z,h);r->inf=0;(void)d;
}
static void ip_pt_base(IPPt *p){ip_pt_set_aff(p,ip_p256_gx,ip_p256_gy);}
static void ip_pt_scalar(IPPt *r,const IPPt *p,const uint8_t k[32]){
    IPPt n=*p,acc;unsigned bit;acc.inf=1;ip_zero(acc.x,sizeof(IPFe));ip_zero(acc.y,sizeof(IPFe));ip_zero(acc.z,sizeof(IPFe));
    for(bit=0;bit<256;bit++){
        if(k[31-bit/8]&(1u<<(bit%8)))ip_pt_add(&acc,&acc,&n);
        ip_pt_dbl(&n,&n);
    }
    *r=acc;
}
static int ip_pt_aff(const IPPt *p,uint8_t out[65]){
    IPFe zinv,z2,z3,x,y;if(p->inf)return 0;
    ip_fe_inv(zinv,p->z);ip_fe_mul_slow(z2,zinv,zinv);ip_fe_mul_slow(z3,z2,zinv);
    ip_fe_mul_slow(x,p->x,z2);ip_fe_mul_slow(y,p->y,z3);
    out[0]=4;ip_fe_to_be(x,out+1);ip_fe_to_be(y,out+33);return 1;
}
static int ip_pt_from(IPPt *p,const uint8_t *in,unsigned n){
    IPFe x,y;if(n!=65||in[0]!=4)return 0;ip_fe_from_be(x,in+1);ip_fe_from_be(y,in+33);ip_pt_set_aff(p,x,y);return 1;
}
static int ip_p256_ecdh(const uint8_t priv[32],const uint8_t peer[65],uint8_t secret[32]){
    IPPt a,b,r;IPFe zinv,z2,x;ip_pt_from(&b,peer,65);ip_pt_scalar(&r,&b,priv);
    if(r.inf)return 0;ip_fe_inv(zinv,r.z);ip_fe_mul_slow(z2,zinv,zinv);ip_fe_mul_slow(x,r.x,z2);ip_fe_to_be(x,secret);(void)a;return 1;
}
static void ip_p256_keygen(const uint8_t priv[32],uint8_t pub[65]){IPPt g,r;ip_pt_base(&g);ip_pt_scalar(&r,&g,priv);ip_pt_aff(&r,pub);}
#endif
