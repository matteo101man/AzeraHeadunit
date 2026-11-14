#include <stdio.h>
#include <string.h>
#include "../core/pair.h"
#include "../core/rsa.h"
int main(int argc,char **argv){
    FILE *f;uint8_t buf[IP_PAIR_MAX];unsigned n;IPPair pair;IPRsa key;IPInt mod,exp;
    if(argc<2){fprintf(stderr,"usage: pair_check AzeraIPhone.pair\n");return 2;}
    f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 2;}
    n=(unsigned)fread(buf,1,sizeof(buf),f);fclose(f);
    if(!ip_pair_parse(buf,n,&pair)){printf("pair parse FAIL bytes=%u\n",n);return 1;}
    printf("pair ok host_len=%u buid_len=%u cert=%u key=%u device=%u\n",
        (unsigned)strlen(pair.host_id),(unsigned)strlen(pair.system_buid),pair.host_cert_n,pair.key_n,pair.device_cert_n);
    printf("HostID %s\nSystemBUID %s\n",pair.host_id,pair.system_buid);
    if(!ip_pkcs1_parse(pair.key,pair.key_n,&key)){printf("private key parse FAIL\n");return 1;}
    printf("private key ok modulus_bytes=%u\n",key.k);
    if(!ip_x509_rsa(pair.host_cert,pair.host_cert_n,&mod,&exp)){printf("host certificate parse FAIL\n");return 1;}
    printf("host certificate %s private modulus\n",ip_int_cmp(&mod,&key.n)==0?"matches":"DOES NOT MATCH");
    if(ip_int_cmp(&mod,&key.n))return 1;
    if(!ip_x509_rsa(pair.device_cert,pair.device_cert_n,&mod,&exp)){printf("device certificate parse FAIL\n");return 1;}
    printf("device certificate ok modulus_bytes=%u\n",mod.n*4);
    return 0;
}
