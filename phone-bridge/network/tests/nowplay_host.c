/* Host test for nowplay.h np_decode (built by tests/test_nowplay.py). */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
typedef void*HANDLE;typedef unsigned long DWORD;
#define W(s) ((const unsigned short*)u##s)
static DWORD fake_now=123456;static DWORD GetTickCount(void){return fake_now;}
static HANDLE CreateFileMappingW(HANDLE a,void*b,DWORD c,DWORD d,DWORD e,const unsigned short*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
static void*MapViewOfFile(HANDLE a,DWORD b,DWORD c,DWORD d,DWORD e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static void ab_zero(void*p,unsigned n){memset(p,0,n);}static void ab_copy(void*d,const void*s,unsigned n){memcpy(d,s,n);}
static uint32_t ab_crc(const uint8_t*p,unsigned n){uint32_t c=0xffffffffu;unsigned i,k;for(i=0;i<n;i++){c^=p[i];for(k=0;k<8;k++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return ~c;}
#include "../nowplay.h"
int main(int argc,char**argv){uint8_t w[NP_WIRE];NPShared v;FILE*f=fopen(argv[1],"rb");int ok,i;
 if(!f||fread(w,1,NP_WIRE,f)!=NP_WIRE)return 2;fclose(f);(void)argc;
 ok=np_decode(w,&v,fake_now);
 printf("ok=%d playing=%u elapsed=%u duration=%u seq=%u title=",ok,(unsigned)v.playing,(unsigned)v.elapsed_ms,(unsigned)v.duration_ms,(unsigned)v.sequence);
 for(i=0;ok&&v.title[i];i++)printf("%04x,",v.title[i]);printf(" artist=");for(i=0;ok&&v.artist[i];i++)printf("%04x,",v.artist[i]);printf("\n");return 0;}
