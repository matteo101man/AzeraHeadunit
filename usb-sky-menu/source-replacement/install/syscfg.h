/* systemCfg.xml PATH_Av handling: which program UComH starts as the AV app.
 * Only the value between the quotes of PATH_Av="..." is ever changed; every
 * other byte of the file is kept exactly. */
#ifndef GM_INSTALL_SYSCFG_H
#define GM_INSTALL_SYSCFG_H
#include "common.h"
#define SC_FACTORY_VALUE "\\DiskA\\Application\\AV\\HGaMedia.exe"
#define SC_GMARKET_VALUE "\\DiskA3\\GMarket\\GMarketBoot.exe"
enum { SC_UNKNOWN = 0, SC_FACTORY = 1, SC_GMARKET = 2 };

static int sc_ieq(const char*a,int n,const char*b){int i;for(i=0;i<n;i++){char x=a[i],y=b[i];if(!y)return 0;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}return b[n]==0;}
/* Locates the PATH_Av value; returns 1 and sets [*vs,*ve) when exactly one exists. */
static int sc_find(const char*t,int n,int*vs,int*ve){int i,found=0;
 for(i=0;i+7<n;i++){int j;
  if(ia_mcmp(t+i,"PATH_Av",7))continue;
  if(i>0&&(t[i-1]=='_'||(t[i-1]|32)>='a'&&(t[i-1]|32)<='z'))continue;
  j=i+7;if(j<n&&((t[j]|32)>='a'&&(t[j]|32)<='z'||t[j]=='_'))continue;   /* PATH_Avx */
  while(j<n&&(t[j]==' '||t[j]=='\t'))j++;if(j>=n||t[j]!='=')continue;j++;
  while(j<n&&(t[j]==' '||t[j]=='\t'))j++;if(j>=n||t[j]!='"')continue;j++;
  {int k=j;while(k<n&&t[k]!='"'&&t[k]!='\n')k++;if(k>=n||t[k]!='"')return 0;
   if(found)return 0;found=1;*vs=j;*ve=k;}}
 return found;}
static int sc_state(const char*t,int n){int vs,ve;if(!sc_find(t,n,&vs,&ve))return SC_UNKNOWN;
 if(sc_ieq(t+vs,ve-vs,SC_FACTORY_VALUE))return SC_FACTORY;if(sc_ieq(t+vs,ve-vs,SC_GMARKET_VALUE))return SC_GMARKET;return SC_UNKNOWN;}
/* out = t with the PATH_Av value replaced by value; returns new length or -1. */
static int sc_with_value(const char*t,int n,const char*value,char*out,int cap){int vs,ve,vl=0,len;
 if(!sc_find(t,n,&vs,&ve))return -1;while(value[vl])vl++;len=vs+vl+(n-ve);if(len>cap)return -1;
 ia_mcpy(out,t,(U32)vs);ia_mcpy(out+vs,value,(U32)vl);ia_mcpy(out+vs+vl,t+ve,(U32)(n-ve));return len;}
#endif
