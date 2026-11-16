/* Host test for syscfg.h. argv[1] = factory systemCfg.xml. Prints PASS/FAIL lines. */
#define IA_HOST_TEST 1
#include <stdio.h>
#include <string.h>
#include "../syscfg.h"
static int bad;
static void ok(const char*name,int c){printf("%s %s\n",c?"PASS":"FAIL",name);if(!c)bad++;}
int main(int argc,char**argv){static char f[8192],a[8192],b[8192];FILE*fp=fopen(argv[1],"rb");int n,na,nb,vs,ve;
 n=(int)fread(f,1,sizeof f,fp);fclose(fp);
 ok("factory file is recognised as factory",sc_state(f,n)==SC_FACTORY);
 na=sc_with_value(f,n,SC_GMARKET_VALUE,a,sizeof a);
 ok("switch to G Market succeeds",na>0&&sc_state(a,na)==SC_GMARKET);
 sc_find(f,n,&vs,&ve);
 ok("only the PATH_Av value changed",na==n+(int)strlen(SC_GMARKET_VALUE)-(ve-vs)&&!memcmp(a,f,vs)&&!memcmp(a+na-(n-ve),f+ve,n-ve));
 nb=sc_with_value(a,na,SC_FACTORY_VALUE,b,sizeof b);
 ok("switching back restores the exact factory bytes",nb==n&&!memcmp(b,f,n));
 { const char*t="PATH_Avx=\"a\" PATH_Av=\"b\" PATH_Av=\"c\"";ok("two PATH_Av entries are refused",!sc_find(t,(int)strlen(t),&vs,&ve));}
 { const char*t="XPATH_Av=\"a\"";ok("PATH_Av inside another name is ignored",!sc_find(t,(int)strlen(t),&vs,&ve));}
 { const char*t="PATH_Av   =  \"\\diska\\application\\av\\hgamedia.EXE\"";ok("case and spacing tolerated",sc_state(t,(int)strlen(t))==SC_FACTORY);}
 { const char*t="PATH_Av=\"\\Somewhere\\Else.exe\"";ok("unknown AV program reported as unknown",sc_state(t,(int)strlen(t))==SC_UNKNOWN);}
 { const char*t="PATH_Av=\"unterminated";ok("unterminated value refused",!sc_find(t,(int)strlen(t),&vs,&ve));}
 return bad?1:0;}
