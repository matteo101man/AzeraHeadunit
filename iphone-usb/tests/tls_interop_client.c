#include <stdio.h>
#include <stdint.h>
#include <io.h>
#include <fcntl.h>
#include <windows.h>
#include <wincrypt.h>
#include "../core/tls.h"
static IPTls t;static uint8_t pair_blob[IP_PAIR_MAX];
static void header(char kind,unsigned n){uint8_t h[5];h[0]=kind;h[1]=n;h[2]=n>>8;h[3]=n>>16;h[4]=n>>24;fwrite(h,1,5,stdout);}
static int bio_read(void *ctx,uint8_t *p,unsigned n){uint8_t ok;(void)ctx;header('R',n);fflush(stdout);return fread(&ok,1,1,stdin)==1&&ok==1&&fread(p,1,n,stdin)==n;}
static int bio_write(void *ctx,const uint8_t *p,unsigned n){(void)ctx;header('W',n);fwrite(p,1,n,stdout);fflush(stdout);return 1;}
static int random_data(void *ctx,uint8_t *p,unsigned n){HCRYPTPROV h;int ok;(void)ctx;if(!CryptAcquireContextW(&h,0,0,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT))return 0;ok=CryptGenRandom(h,n,p);CryptReleaseContext(h,0);return ok;}
int main(int argc,char **argv){FILE *f;unsigned n,i;uint8_t ent[32];IPBio b={bio_read,bio_write,0,random_data};int ok;
 _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
 if(argc!=2||(f=fopen(argv[1],"rb"))==0)return 2;n=fread(pair_blob,1,sizeof(pair_blob),f);fclose(f);
 if(!ip_pair_parse(pair_blob,n,&t.pair))return 3;for(i=0;i<32;i++)ent[i]=i+1;
 ok=ip_tls_handshake(&t,&b,ent);header('F',ok);{unsigned result[3]={t.stage,t.failure,t.cipher};fwrite(result,4,3,stdout);}fflush(stdout);return ok?0:1;
}
