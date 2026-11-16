/* Host build of GMarketBoot: argv[1] = test root (stands in for the head unit's "\"). */
#define IA_HOST_TEST 1
#include "../boot.c"
#include <stdlib.h>
int main(int argc,char**argv){int i;if(argc<2)return 2;for(i=0;argv[1][i]&&i<150;i++)ia_root[i]=(W)(unsigned char)argv[1][i];ia_root[i]=0;return boot_main();}
