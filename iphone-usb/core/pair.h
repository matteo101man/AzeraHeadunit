#ifndef AZERA_PAIR_H
#define AZERA_PAIR_H
#include "lockdown.h"
/* CE pairing blob. Identity plus HostCertificate, HostPrivateKey (PKCS#1 DER)
 * and DeviceCertificate. No escrow bag, no root private key. */
#define IP_PAIR_MAGIC 0x32505A41u
#define IP_PAIR_MAX 12288
typedef struct {
    char host_id[40],system_buid[40];
    const uint8_t *host_cert,*key,*device_cert;
    unsigned host_cert_n,key_n,device_cert_n;
} IPPair;
static int ip_pair_parse(const uint8_t *p,unsigned n,IPPair *out){
    unsigned at=8,need;
    ip_zero(out,sizeof(*out));
    if(n<8+80+12||n>IP_PAIR_MAX||ip_le32(p)!=IP_PAIR_MAGIC||ip_le32(p+4)!=1)return 0;
    ip_copy(out->host_id,p+at,IP_ID_MAX);at+=40;ip_copy(out->system_buid,p+at,IP_ID_MAX);at+=40;
    out->host_id[IP_ID_MAX]=out->system_buid[IP_ID_MAX]=0;
    if(!ip_id_ok(out->host_id)||!ip_id_ok(out->system_buid)||at+4>n)return 0;
    out->host_cert_n=ip_le32(p+at);at+=4;if(out->host_cert_n<64||out->host_cert_n>4096||at+out->host_cert_n+4>n)return 0;
    out->host_cert=p+at;at+=out->host_cert_n;
    out->key_n=ip_le32(p+at);at+=4;if(out->key_n<64||out->key_n>4096||at+out->key_n+4>n)return 0;
    out->key=p+at;at+=out->key_n;
    out->device_cert_n=ip_le32(p+at);at+=4;if(out->device_cert_n<64||out->device_cert_n>4096||at+out->device_cert_n>n)return 0;
    out->device_cert=p+at;at+=out->device_cert_n;
    need=at;return need==n||need+1==n; /* allow a trailing zero */
}
#endif
