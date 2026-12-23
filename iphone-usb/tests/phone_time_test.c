/* Host test: lockdown GetValue request and Value parsing for the phone clock. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../core/wire.h"
#include "../core/lockdown.h"
static const uint8_t *u(const char *s){return (const uint8_t*)s;}
/* bplist00 { "Key":"TimeIntervalSince1970", "Request":"GetValue", "Value": <real8 or int> } */
static unsigned bplist(uint8_t *o,const uint8_t *value,unsigned vlen,int with_error){
    unsigned n=0,offs[8],k=0,i;const char *keys[3]={"Request",with_error?"Error":"Value","Key"};
    memcpy(o,"bplist00",8);n=8;
    offs[k++]=n;o[n++]=0xd3;o[n++]=1;o[n++]=2;o[n++]=3;o[n++]=4;o[n++]=5;o[n++]=6;   /* dict: keys 1,2,3 values 4,5,6 */
    for(i=0;i<3;i++){unsigned l=(unsigned)strlen(keys[i]);offs[k++]=n;o[n++]=(uint8_t)(0x50|l);memcpy(o+n,keys[i],l);n+=l;}
    offs[k++]=n;o[n++]=0x58;memcpy(o+n,"GetValue",8);n+=8;
    offs[k++]=n;if(with_error){o[n++]=0x5d;memcpy(o+n,"GetProhibited",13);n+=13;}else{memcpy(o+n,value,vlen);n+=vlen;}
    offs[k++]=n;o[n++]=0x5f;o[n++]=0x10;o[n++]=21;memcpy(o+n,"TimeIntervalSince1970",21);n+=21;
    {unsigned table=n;for(i=0;i<k;i++)o[n++]=(uint8_t)offs[i];
     memset(o+n,0,32);o[n+6]=1;o[n+7]=1;o[n+15]=(uint8_t)k;o[n+23]=0;o[n+31]=(uint8_t)table;n+=32;}
    return n;
}
int main(void){uint8_t p[600];unsigned n;int64_t v=0;
    n=ip_get_value(p,"TimeIntervalSince1970");
    assert(ip_be32(p)==n-4&&strstr((const char*)p+4,"<key>Key</key><string>TimeIntervalSince1970</string><key>Request</key><string>GetValue</string>"));
    {const char *x="<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<plist version=\"1.0\">\n<dict>\n\t<key>Key</key>\n\t<string>TimeIntervalSince1970</string>\n\t<key>Request</key>\n\t<string>GetValue</string>\n\t<key>Value</key>\n\t<real>1795142400.123456</real>\n</dict>\n</plist>\n";
     assert(ip_lockdown_value(u(x),(unsigned)strlen(x),&v)&&v==1795142400);}
    {const char *x="<plist version=\"1.0\"><dict><key>Value</key><integer>-18000</integer></dict></plist>";
     assert(ip_lockdown_value(u(x),(unsigned)strlen(x),&v)&&v==-18000);}
    {const char *x="<plist version=\"1.0\"><dict><key>Error</key><string>GetProhibited</string><key>Value</key><integer>5</integer></dict></plist>";
     assert(!ip_lockdown_value(u(x),(unsigned)strlen(x),&v));}
    {const char *x="<plist version=\"1.0\"><dict><key>Value</key><string>x</string></dict></plist>";
     assert(!ip_lockdown_value(u(x),(unsigned)strlen(x),&v));}
    {/* real 1795142400.5 as big-endian double */ double d=1795142400.5;uint64_t b;uint8_t r[9];unsigned i;memcpy(&b,&d,8);r[0]=0x23;for(i=0;i<8;i++)r[1+i]=(uint8_t)(b>>(56-8*i));
     n=bplist(p,r,9,0);assert(ip_lockdown_value(p,n,&v)&&v==1795142400);}
    {uint8_t r[3]={0x11,0xb9,0xb0};   /* int16 -18000 */
     n=bplist(p,r,3,0);assert(ip_lockdown_value(p,n,&v)&&v==-18000);}
    {uint8_t r[9]={0x13,0,0,0,0,0x6b,0x00,0x3a,0x80};   /* int64 1795176064 */
     n=bplist(p,r,9,0);assert(ip_lockdown_value(p,n,&v)&&v==0x6b003a80);}
    n=bplist(p,0,0,1);assert(!ip_lockdown_value(p,n,&v));
    {int64_t w;assert(ip_float_whole(0,8,&w)&&w==0);}
    puts("phone time: 9 cases passed");return 0;}
