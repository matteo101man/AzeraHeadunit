#ifndef AZERA_PAIRING_H
#define AZERA_PAIRING_H
/* Car-side iPhone pairing (G Market 2.0.1).
 *
 * The head unit becomes a "computer" the iPhone can trust, the same way
 * libimobiledevice does it:
 *   1. once per car: two RSA-2048 keys (root, host), a self-signed root
 *      certificate and a host certificate signed by the root, a random HostID
 *      and SystemBUID  -> AzeraIPhone.identity (private, never leaves the car);
 *   2. per phone: lockdown GetValue DevicePublicKey, a device certificate for
 *      that key signed by the root, then lockdown "Pair" with the three
 *      certificates. The phone shows "Trust This Computer?" and answers
 *      PairingDialogResponsePending until the user taps Trust;
 *   3. on success the host certificate/key and the device certificate are
 *      saved in the existing AzeraIPhone.pair format, so StartSession + TLS
 *      (tls.h) work unchanged and the phone stops asking on the next plug-in.
 *
 * Certificates follow libimobiledevice's layout (empty names, basicConstraints,
 * keyUsage, subjectKeyIdentifier) with SHA-256 signatures and a fixed
 * 2025-2049 validity, so a wrong car clock can never invalidate them.
 * Static buffers only, no heap, no division instructions. */
#include "pair.h"
#include "rsa.h"
typedef int (*IPRandom)(void *ctx,uint8_t *p,unsigned n);

/* ---------- small integer helpers (no '/' or '%': CE6 ARM has no divide) ---------- */
/* a mod d for d < 2^17, by 8-bit steps of binary long division. */
static uint32_t ip_mod_small(const IPInt *a,uint32_t d){
    uint32_t r=0;unsigned i;int k,s;
    for(i=a->n;i>0;i--)for(s=24;s>=0;s-=8){r=(r<<8)|((a->v[i-1]>>s)&0xff);for(k=8;k>=0;k--)if(r>=(d<<k))r-=d<<k;}
    return r;
}
/* a = a*m + add, m < 2^32. */
static void ip_int_mul_small(IPInt *a,uint32_t m,uint32_t add){
    uint64_t c=add;unsigned i;
    for(i=0;i<a->n;i++){c+=(uint64_t)a->v[i]*m;a->v[i]=(uint32_t)c;c>>=32;}
    if(c&&a->n<=IP_RSA_LIMBS){a->v[a->n]=(uint32_t)c;a->n++;}
}
/* a = a / d exactly (remainder returned), d < 2^17. */
static uint32_t ip_int_div_small(IPInt *a,uint32_t d){
    uint32_t r=0,q,limb;unsigned i;int k,s;
    for(i=a->n;i>0;i--){limb=0;
        for(s=24;s>=0;s-=8){r=(r<<8)|((a->v[i-1]>>s)&0xff);q=0;for(k=8;k>=0;k--)if(r>=(d<<k)){r-=d<<k;q|=1u<<k;}limb=(limb<<8)|q;}
        a->v[i-1]=limb;}
    while(a->n&&!a->v[a->n-1])a->n--;return r;
}
/* x^-1 mod m for small coprime x, m (extended Euclid, subtraction-only quotient). */
static uint32_t ip_inv_small(uint32_t x,uint32_t m){
    int64_t t0=0,t1=1;uint32_t r0=m,r1=x;
    while(r1){uint32_t q=0,rr=r0;int k;int64_t t2;
        for(k=16;k>=0;k--)if(rr>=(r1<<k)&&(r1<<k)>>k==r1){rr-=r1<<k;q|=1u<<k;}
        t2=t0-(int64_t)q*t1;t0=t1;t1=t2;r0=r1;r1=rr;}
    if(r0!=1)return 0;while(t0<0)t0+=m;return (uint32_t)t0;
}
static void ip_int_mul(IPInt *r,const IPInt *a,const IPInt *b){   /* a,b <= 32 limbs */
    unsigned i,j;ip_int_clr(r);
    for(i=0;i<a->n;i++){uint64_t c=0;for(j=0;j<b->n;j++){c+=(uint64_t)r->v[i+j]+(uint64_t)a->v[i]*b->v[j];r->v[i+j]=(uint32_t)c;c>>=32;}r->v[i+b->n]=(uint32_t)c;}
    r->n=a->n+b->n;while(r->n&&!r->v[r->n-1])r->n--;
}

/* ---------- primes and RSA key generation ---------- */
#define IP_SIEVE 512
static uint16_t ip_small_primes[IP_SIEVE];static unsigned ip_small_count;
static void ip_primes_init(void){
    unsigned c,k;if(ip_small_count)return;
    for(c=3;ip_small_count<IP_SIEVE;c+=2){int prime=1;for(k=0;k<ip_small_count&&(unsigned)ip_small_primes[k]*ip_small_primes[k]<=c;k++){
            uint32_t r=c,d=ip_small_primes[k];int s;for(s=12;s>=0;s--)if(r>=(d<<s))r-=d<<s;if(!r){prime=0;break;}}
        if(prime)ip_small_primes[ip_small_count++]=(uint16_t)c;}
}
/* Miller-Rabin with the first `rounds` small primes as bases. */
static int ip_probable_prime(const IPInt *n,unsigned rounds){
    IPMont M;IPInt d,x,t,nm1,one;unsigned s=0,r,i;
    if(!ip_mont_init(&M,n))return 0;
    nm1=*n;nm1.v[0]-=1;d=nm1;
    while(!(d.v[0]&1)){unsigned j;for(j=0;j<d.n;j++)d.v[j]=(d.v[j]>>1)|(j+1<d.n?d.v[j+1]<<31:0);while(d.n&&!d.v[d.n-1])d.n--;s++;}
    ip_int_clr(&one);one.v[0]=1;one.n=1;
    for(r=0;r<rounds;r++){IPInt a;ip_int_clr(&a);a.v[0]=ip_small_primes[r];a.n=1;
        if(ip_small_primes[r]==2){a.v[0]=2;}
        ip_mont_exp(&x,&a,&d,&M);
        if(!ip_int_cmp(&x,&one)||!ip_int_cmp(&x,&nm1))continue;
        for(i=1;i<s;i++){ip_mont_mul(&t,&x,&x,&M);ip_mont_mul(&x,&t,&M.rr,&M);if(!ip_int_cmp(&x,&nm1))break;if(!ip_int_cmp(&x,&one))return 0;}
        if(i>=s)return 0;
    }
    return 1;
}
/* A random 1024-bit prime p with the top two bits set and p mod 65537 != 1.
 * Incremental search from a random odd start, sieved by IP_SIEVE small primes. */
static int ip_gen_prime(IPInt *p,IPRandom rng,void *ctx){
    uint8_t buf[128];uint16_t rem[IP_SIEVE];uint32_t re;unsigned k,step,tries;
    ip_primes_init();
    for(tries=0;tries<8;tries++){
        if(!rng(ctx,buf,128))return 0;buf[0]|=0xc0;buf[127]|=1;ip_int_from_be(p,buf,128);
        for(k=0;k<ip_small_count;k++)rem[k]=(uint16_t)ip_mod_small(p,ip_small_primes[k]);re=ip_mod_small(p,65537);
        for(step=0;step<8192;step++){
            int ok=re!=1&&re!=0;
            for(k=0;ok&&k<ip_small_count;k++)if(!rem[k])ok=0;
            if(ok&&ip_probable_prime(p,8))return 1;
            {uint64_t c=2;unsigned i;for(i=0;i<p->n&&c;i++){c+=p->v[i];p->v[i]=(uint32_t)c;c>>=32;}if(c)break;}   /* p += 2 */
            if(!(p->v[31]&0x80000000u))break;
            for(k=0;k<ip_small_count;k++){uint32_t v=rem[k]+2u;if(v>=ip_small_primes[k])v-=ip_small_primes[k];rem[k]=(uint16_t)v;}
            re+=2;if(re>=65537)re-=65537;
        }
    }
    return 0;
}
typedef struct {IPRsa key;IPInt p,q;} IPRsaFull;
/* RSA-2048, e = 65537, d = e^-1 mod (p-1)(q-1). */
static int ip_rsa_generate(IPRsaFull *k,IPRandom rng,void *ctx){
    IPInt phi,pm1,qm1;uint32_t f,inv,kk;
    ip_zero(k,sizeof(*k));
    if(!ip_gen_prime(&k->p,rng,ctx))return 0;
    do{if(!ip_gen_prime(&k->q,rng,ctx))return 0;}while(!ip_int_cmp(&k->p,&k->q));
    ip_int_mul(&k->key.n,&k->p,&k->q);if(k->key.n.n!=64||!(k->key.n.v[63]&0x80000000u))return 0;
    pm1=k->p;pm1.v[0]-=1;qm1=k->q;qm1.v[0]-=1;ip_int_mul(&phi,&pm1,&qm1);
    f=ip_mod_small(&phi,65537);inv=ip_inv_small(f,65537);if(!inv)return 0;
    kk=65537-inv;                                  /* 1 + kk*phi == 0 (mod e) */
    k->key.d=phi;ip_int_mul_small(&k->key.d,kk,1);if(ip_int_div_small(&k->key.d,65537))return 0;
    ip_int_clr(&k->key.e);k->key.e.v[0]=65537;k->key.e.n=1;k->key.k=256;
    return 1;
}

/* ---------- DER writer ---------- */
static unsigned ip_der_head(uint8_t *o,unsigned tag,unsigned len){
    o[0]=(uint8_t)tag;if(len<128){o[1]=(uint8_t)len;return 2;}
    if(len<256){o[1]=0x81;o[2]=(uint8_t)len;return 3;}
    o[1]=0x82;o[2]=(uint8_t)(len>>8);o[3]=(uint8_t)len;return 4;
}
/* Writes tag+len+body at o (body may not overlap o). */
static unsigned ip_der_put(uint8_t *o,unsigned tag,const uint8_t *body,unsigned n){unsigned h=ip_der_head(o,tag,n);ip_copy(o+h,body,n);return h+n;}
static unsigned ip_der_bigint(uint8_t *o,const IPInt *a){
    uint8_t b[260];unsigned n=a->n*4,s=0;ip_int_to_be(a,b+1,n);b[0]=0;
    while(s<n&&!b[1+s])s++;
    if(s==n){o[0]=2;o[1]=1;o[2]=0;return 3;}
    if(b[1+s]&0x80)return ip_der_put(o,0x02,b+s,n-s+1);
    return ip_der_put(o,0x02,b+1+s,n-s);
}
static unsigned ip_der_small(uint8_t *o,unsigned v){IPInt a;ip_int_clr(&a);a.v[0]=v;a.n=v?1:0;return ip_der_bigint(o,&a);}
/* RSAPublicKey ::= SEQUENCE { n, e } */
static unsigned ip_der_rsa_public(uint8_t *o,const IPInt *n,const IPInt *e){
    uint8_t body[300];unsigned m=ip_der_bigint(body,n);m+=ip_der_bigint(body+m,e);return ip_der_put(o,0x30,body,m);
}
/* PKCS#1 RSAPrivateKey. ip_pkcs1_parse reads version,n,e,d; p,q are kept,
 * the CRT fields are written as 0 (unused on the car, never sent anywhere). */
static unsigned ip_der_rsa_private(uint8_t *o,const IPRsaFull *k){
    static uint8_t body[1300];unsigned m=0;
    m+=ip_der_small(body+m,0);m+=ip_der_bigint(body+m,&k->key.n);m+=ip_der_bigint(body+m,&k->key.e);m+=ip_der_bigint(body+m,&k->key.d);
    m+=ip_der_bigint(body+m,&k->p);m+=ip_der_bigint(body+m,&k->q);m+=ip_der_small(body+m,0);m+=ip_der_small(body+m,0);m+=ip_der_small(body+m,0);
    return ip_der_put(o,0x30,body,m);
}
static const uint8_t ip_alg_rsa[]={0x30,0x0d,0x06,0x09,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x01,0x05,0x00};
static const uint8_t ip_alg_sha256rsa[]={0x30,0x0d,0x06,0x09,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0b,0x05,0x00};
/* 2025-01-01 00:00:00Z .. 2049-12-31 23:59:59Z (UTCTime upper limit). */
static const uint8_t ip_validity[]={0x30,0x1e,0x17,0x0d,'2','5','0','1','0','1','0','0','0','0','0','0','Z',
                                    0x17,0x0d,'4','9','1','2','3','1','2','3','5','9','5','9','Z'};
/* Name ::= SEQUENCE { SET { SEQUENCE { commonName, UTF8String cn } } }.
 * Distinct names matter: with empty names every certificate looks self-issued
 * and OpenSSL (and other strict verifiers) refuse to chain host -> root. */
static unsigned ip_der_name(uint8_t *o,const char *cn){
    uint8_t s[80],a[90],b[96];unsigned n=0,k;static const uint8_t oid[]={0x06,0x03,0x55,0x04,0x03};
    ip_copy(s,oid,5);n=5;for(k=0;cn[k]&&k<60;k++){}n+=ip_der_put(s+n,0x0c,(const uint8_t*)cn,k);
    k=ip_der_put(a,0x30,s,n);k=ip_der_put(b,0x31,a,k);return ip_der_put(o,0x30,b,k);
}
#define IP_CN_ROOT "G Market Root"
#define IP_CN_HOST "G Market Host"
#define IP_CN_DEVICE "G Market Device"
/* X.509 v3 certificate for (n,e), signed by `issuer` with SHA-256.
 * ca: basicConstraints CA:TRUE (root); else CA:FALSE + keyUsage + subjectKeyIdentifier. */
static unsigned ip_x509_build(uint8_t *out,unsigned serial,const IPInt *n,const IPInt *e,int ca,const IPRsa *issuer){
    static uint8_t pub[300],spki[400],ext[200],exts[220],tbs_body[900],tbs[920],sig[256],cert_body[1300];
    uint8_t bits[310],hash[32],ski[20],tmp[64];unsigned pn,sn,en=0,xn,tn,m,sgn,cn;
    pn=ip_der_rsa_public(pub,n,e);
    bits[0]=0;ip_copy(bits+1,pub,pn);
    {uint8_t body[340];unsigned b=0;ip_copy(body,ip_alg_rsa,sizeof(ip_alg_rsa));b=sizeof(ip_alg_rsa);b+=ip_der_put(body+b,0x03,bits,pn+1);sn=ip_der_put(spki,0x30,body,b);}
    /* extensions */
    if(ca){static const uint8_t bc[]={0x30,0x0f,0x06,0x03,0x55,0x1d,0x13,0x01,0x01,0xff,0x04,0x05,0x30,0x03,0x01,0x01,0xff};ip_copy(ext,bc,sizeof(bc));en=sizeof(bc);}
    else{static const uint8_t bc[]={0x30,0x0c,0x06,0x03,0x55,0x1d,0x13,0x01,0x01,0xff,0x04,0x02,0x30,0x00};
         static const uint8_t ku[]={0x30,0x0e,0x06,0x03,0x55,0x1d,0x0f,0x01,0x01,0xff,0x04,0x04,0x03,0x02,0x05,0xa0};
         ip_copy(ext,bc,sizeof(bc));en=sizeof(bc);ip_copy(ext+en,ku,sizeof(ku));en+=sizeof(ku);
         ip_sha(pub,pn,tmp,160);ip_copy(ski,tmp,20);
         {uint8_t o[24],x[40];unsigned on=ip_der_put(o,0x04,ski,20),xl=0;static const uint8_t id[]={0x06,0x03,0x55,0x1d,0x0e};
          ip_copy(x,id,5);xl=5;xl+=ip_der_put(x+xl,0x04,o,on);en+=ip_der_put(ext+en,0x30,x,xl);}}
    {uint8_t seq[220];unsigned q=ip_der_put(seq,0x30,ext,en);xn=ip_der_put(exts,0xa3,seq,q);}
    /* TBSCertificate */
    m=0;{static const uint8_t ver[]={0xa0,0x03,0x02,0x01,0x02};ip_copy(tbs_body,ver,5);m=5;}
    m+=ip_der_small(tbs_body+m,serial);
    ip_copy(tbs_body+m,ip_alg_sha256rsa,sizeof(ip_alg_sha256rsa));m+=sizeof(ip_alg_sha256rsa);
    m+=ip_der_name(tbs_body+m,IP_CN_ROOT);                                /* issuer: always the car's root */
    ip_copy(tbs_body+m,ip_validity,sizeof(ip_validity));m+=sizeof(ip_validity);
    m+=ip_der_name(tbs_body+m,ca?IP_CN_ROOT:serial==2?IP_CN_HOST:IP_CN_DEVICE);
    ip_copy(tbs_body+m,spki,sn);m+=sn;ip_copy(tbs_body+m,exts,xn);m+=xn;
    tn=ip_der_put(tbs,0x30,tbs_body,m);
    ip_sha(tbs,tn,hash,256);if(!ip_pkcs1_sign(issuer,hash,sig,&sgn))return 0;
    {uint8_t sb[260];sb[0]=0;ip_copy(sb+1,sig,sgn);
     ip_copy(cert_body,tbs,tn);cn=tn;ip_copy(cert_body+cn,ip_alg_sha256rsa,sizeof(ip_alg_sha256rsa));cn+=sizeof(ip_alg_sha256rsa);cn+=ip_der_put(cert_body+cn,0x03,sb,sgn+1);}
    return ip_der_put(out,0x30,cert_body,cn);
}

/* ---------- base64 / PEM ---------- */
static const char ip_b64[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
/* line = 0: one line; else a '\n' after every `line` characters. */
static unsigned ip_b64_encode(char *o,const uint8_t *p,unsigned n,unsigned line){
    unsigned i,m=0,col=0;
    for(i=0;i+2<n+2;i+=3){uint32_t v=(uint32_t)p[i]<<16|(i+1<n?(uint32_t)p[i+1]<<8:0)|(i+2<n?p[i+2]:0);char c[4];unsigned k;
        if(i>=n)break;
        c[0]=ip_b64[(v>>18)&63];c[1]=ip_b64[(v>>12)&63];c[2]=i+1<n?ip_b64[(v>>6)&63]:'=';c[3]=i+2<n?ip_b64[v&63]:'=';
        for(k=0;k<4;k++){o[m++]=c[k];if(line&&++col==line){o[m++]='\n';col=0;}}}
    if(line&&col)o[m++]='\n';
    return m;
}
static int ip_b64_value(unsigned c){
    if(c>='A'&&c<='Z')return (int)(c-'A');if(c>='a'&&c<='z')return (int)(c-'a')+26;if(c>='0'&&c<='9')return (int)(c-'0')+52;
    if(c=='+')return 62;if(c=='/')return 63;return -1;
}
/* Skips whitespace; stops at '=' or any other byte. Returns bytes written (0 on overflow). */
static unsigned ip_b64_decode(uint8_t *o,unsigned cap,const uint8_t *s,unsigned n){
    uint32_t acc=0;unsigned bits=0,m=0,i;
    for(i=0;i<n;i++){int v;unsigned c=s[i];if(c==' '||c=='\n'||c=='\r'||c=='\t')continue;v=ip_b64_value(c);if(v<0)break;
        acc=(acc<<6)|(uint32_t)v;bits+=6;if(bits>=8){bits-=8;if(m>=cap)return 0;o[m++]=(uint8_t)(acc>>bits);}}
    return m;
}
static unsigned ip_pem(char *o,const char *label,const uint8_t *der,unsigned n){
    unsigned m=0,i;static const char a[]="-----BEGIN ",b[]="-----END ",c[]="-----\n";
    for(i=0;a[i];i++)o[m++]=a[i];for(i=0;label[i];i++)o[m++]=label[i];for(i=0;c[i];i++)o[m++]=c[i];
    m+=ip_b64_encode(o+m,der,n,64);
    for(i=0;b[i];i++)o[m++]=b[i];for(i=0;label[i];i++)o[m++]=label[i];for(i=0;c[i];i++)o[m++]=c[i];
    return m;
}
/* PEM text -> DER (first block). */
static unsigned ip_pem_der(uint8_t *o,unsigned cap,const uint8_t *s,unsigned n){
    unsigned at=0,dashes=0,start,end;
    while(at<n&&dashes<10){if(s[at]=='-')dashes++;at++;}               /* "-----BEGIN ...-----" */
    while(at<n&&s[at]=='-')at++;
    start=at;while(at<n&&s[at]!='-')at++;end=at;
    if(dashes<10||end<=start)return 0;return ip_b64_decode(o,cap,s+start,end-start);
}

/* ---------- identity file (AzeraIPhone.identity) ---------- */
#define IP_IDENT_MAGIC 0x44495a41u   /* "AZID" */
#define IP_IDENT_MAX 8192
typedef struct {char host_id[40],system_buid[40];const uint8_t *root_key,*root_cert,*host_key,*host_cert;unsigned root_key_n,root_cert_n,host_key_n,host_cert_n;} IPIdentity;
static void ip_uuid_text(char *o,const uint8_t r[16]){
    static const char hex[]="0123456789ABCDEF";unsigned i,m=0;uint8_t b[16];ip_copy(b,r,16);b[6]=(uint8_t)((b[6]&0x0f)|0x40);b[8]=(uint8_t)((b[8]&0x3f)|0x80);
    for(i=0;i<16;i++){if(i==4||i==6||i==8||i==10)o[m++]='-';o[m++]=hex[b[i]>>4];o[m++]=hex[b[i]&15];}o[m]=0;
}
static unsigned ip_blob_put(uint8_t *o,const uint8_t *p,unsigned n){o[0]=(uint8_t)n;o[1]=(uint8_t)(n>>8);o[2]=(uint8_t)(n>>16);o[3]=(uint8_t)(n>>24);ip_copy(o+4,p,n);return 4+n;}
static int ip_blob_get(const uint8_t *p,unsigned n,unsigned *at,const uint8_t **out,unsigned *len){
    if(*at+4>n)return 0;*len=ip_le32(p+*at);*at+=4;if(*len<64||*len>4096||*at+*len>n)return 0;*out=p+*at;*at+=*len;return 1;
}
static int ip_identity_parse(const uint8_t *p,unsigned n,IPIdentity *id){
    unsigned at=88;ip_zero(id,sizeof(*id));
    if(n<88||n>IP_IDENT_MAX||ip_le32(p)!=IP_IDENT_MAGIC||ip_le32(p+4)!=1)return 0;
    ip_copy(id->host_id,p+8,39);ip_copy(id->system_buid,p+48,39);id->host_id[39]=id->system_buid[39]=0;
    if(!ip_id_ok(id->host_id)||!ip_id_ok(id->system_buid))return 0;
    return ip_blob_get(p,n,&at,&id->root_key,&id->root_key_n)&&ip_blob_get(p,n,&at,&id->root_cert,&id->root_cert_n)&&
           ip_blob_get(p,n,&at,&id->host_key,&id->host_key_n)&&ip_blob_get(p,n,&at,&id->host_cert,&id->host_cert_n)&&at==n;
}
/* Generates the car's whole identity into out (IP_IDENT_MAX bytes). 0 on failure. */
static unsigned ip_identity_generate(uint8_t *out,IPRandom rng,void *ctx){
    static IPRsaFull root,host;static uint8_t der[1400],cert[1400];uint8_t r[32];unsigned m=88,n,cn;
    ip_zero(out,88);
    if(!rng(ctx,r,32))return 0;ip_uuid_text((char*)out+8,r);ip_uuid_text((char*)out+48,r+16);
    out[0]=0x41;out[1]=0x5a;out[2]=0x49;out[3]=0x44;out[4]=1;
    if(!ip_rsa_generate(&root,rng,ctx)||!ip_rsa_generate(&host,rng,ctx))return 0;
    n=ip_der_rsa_private(der,&root);m+=ip_blob_put(out+m,der,n);
    cn=ip_x509_build(cert,1,&root.key.n,&root.key.e,1,&root.key);if(!cn)return 0;m+=ip_blob_put(out+m,cert,cn);
    n=ip_der_rsa_private(der,&host);m+=ip_blob_put(out+m,der,n);
    cn=ip_x509_build(cert,2,&host.key.n,&host.key.e,0,&root.key);if(!cn)return 0;m+=ip_blob_put(out+m,cert,cn);
    ip_zero(&root,sizeof(root));ip_zero(&host,sizeof(host));ip_zero(der,sizeof(der));
    return m;
}

/* ---------- lockdown messages ---------- */
/* GetValue DevicePublicKey reply -> device n,e. The Value is <data> holding a PEM
 * "RSA PUBLIC KEY" (PKCS#1). */
static int ip_device_public_key(const uint8_t *p,unsigned n,IPInt *mod,IPInt *exp){
    static uint8_t pem[1200],der[700];unsigned at=0,start,pn,dn,a2=0,end;
    if(!ip_find(p,n,"<key>Value</key>",0,&at))return 0;
    if(!ip_find(p,n,"<data>",at,&start))return 0;          /* ip_find: *at = just past the match */
    if(!ip_find(p,n,"</data>",start,&end))return 0;end-=7;
    pn=ip_b64_decode(pem,sizeof(pem),p+start,end-start);if(!pn)return 0;
    dn=ip_pem_der(der,sizeof(der),pem,pn);if(!dn)return 0;
    {unsigned seq;if(!ip_der_enter(der,dn,&a2,0x30,&seq))return 0;
     if(!ip_der_int(der,seq,&a2,mod)||!ip_der_int(der,seq,&a2,exp))return 0;}
    return mod->n>=32&&exp->n;
}
static unsigned ip_put_text(uint8_t *o,const char *s){unsigned i=0;while(s[i]){o[i]=(uint8_t)s[i];i++;}return i;}
static unsigned ip_put_pem_data(uint8_t *o,const char *key,const uint8_t *der,unsigned n){
    static char pem[2000];unsigned m=0,pn=ip_pem(pem,"CERTIFICATE",der,n);
    m+=ip_put_text(o+m,"<key>");m+=ip_put_text(o+m,key);m+=ip_put_text(o+m,"</key><data>");
    m+=ip_b64_encode((char*)o+m,(const uint8_t*)pem,pn,0);m+=ip_put_text(o+m,"</data>");return m;
}
/* Lockdown "Pair" request (length-prefixed) into p (>= 8192 bytes). */
static unsigned ip_pair_request(uint8_t *p,const IPIdentity *id,const uint8_t *device_cert,unsigned device_n){
    unsigned m=4;
    m+=ip_put_text(p+m,"<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>Label</key><string>AzeraUsbLab</string><key>PairRecord</key><dict>");
    m+=ip_put_pem_data(p+m,"DeviceCertificate",device_cert,device_n);
    m+=ip_put_pem_data(p+m,"HostCertificate",id->host_cert,id->host_cert_n);
    m+=ip_put_text(p+m,"<key>HostID</key><string>");m+=ip_put_text(p+m,id->host_id);m+=ip_put_text(p+m,"</string>");
    m+=ip_put_pem_data(p+m,"RootCertificate",id->root_cert,id->root_cert_n);
    m+=ip_put_text(p+m,"<key>SystemBUID</key><string>");m+=ip_put_text(p+m,id->system_buid);m+=ip_put_text(p+m,"</string>");
    m+=ip_put_text(p+m,"</dict><key>PairingOptions</key><dict><key>ExtendedPairingErrors</key><true/></dict><key>ProtocolVersion</key><string>2</string><key>Request</key><string>Pair</string></dict></plist>");
    ip_w32(p,m-4);return m;
}
enum {IP_PAIR_OK=1,IP_PAIR_PENDING=2,IP_PAIR_LOCKED=3,IP_PAIR_DENIED=4,IP_PAIR_FAILED=5};
/* Pair reply -> outcome. The success reply carries a long EscrowBag, so this
 * looks for the Error key instead of using the size-limited plist parser. */
static unsigned ip_pair_result(const uint8_t *p,unsigned n,char *error,unsigned cap){
    unsigned at=0,s,e,i;error[0]=0;
    if(n>=8&&p[0]=='b'&&p[1]=='p'&&p[2]=='l'){IPLockdownReply r;if(!ip_lockdown_parse(p,n,&r))return IP_PAIR_FAILED;for(i=0;i+1<cap&&r.error[i];i++)error[i]=r.error[i];error[i]=0;}
    else if(ip_find(p,n,"<key>Error</key>",0,&at)&&ip_find(p,n,"<string>",at,&s)&&ip_find(p,n,"</string>",s,&e)){
        e-=9;for(i=0;i+1<cap&&s+i<e;i++)error[i]=(char)p[s+i];error[i]=0;}   /* s, e: just past "<string>" / "</string>" */
    else if(!ip_find(p,n,"<string>Pair</string>",0,&at))return IP_PAIR_FAILED;
    if(!error[0])return IP_PAIR_OK;
    if(ip_string_equal(error,"PairingDialogResponsePending"))return IP_PAIR_PENDING;
    if(ip_string_equal(error,"PasswordProtected"))return IP_PAIR_LOCKED;
    if(ip_string_equal(error,"UserDeniedPairing"))return IP_PAIR_DENIED;
    return IP_PAIR_FAILED;
}
/* AzeraIPhone.pair (pair.h v1) from the identity and this phone's device certificate. */
static unsigned ip_pair_record(uint8_t *o,const IPIdentity *id,const uint8_t *device_cert,unsigned device_n){
    unsigned m=88;ip_zero(o,88);o[0]=0x41;o[1]=0x5a;o[2]=0x50;o[3]=0x32;o[4]=1;
    ip_copy(o+8,id->host_id,39);ip_copy(o+48,id->system_buid,39);
    m+=ip_blob_put(o+m,id->host_cert,id->host_cert_n);m+=ip_blob_put(o+m,id->host_key,id->host_key_n);m+=ip_blob_put(o+m,device_cert,device_n);
    return m;
}
/* Device certificate for the phone's public key, signed by the car's root key. */
static unsigned ip_device_cert(uint8_t *out,const IPIdentity *id,const IPInt *mod,const IPInt *exp){
    IPRsa root;if(!ip_pkcs1_parse(id->root_key,id->root_key_n,&root))return 0;
    {unsigned n=ip_x509_build(out,3,mod,exp,0,&root);ip_zero(&root,sizeof(root));return n;}
}
#endif
