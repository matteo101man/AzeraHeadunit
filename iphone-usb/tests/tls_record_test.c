#include <assert.h>
#include <stdio.h>
#include "../core/tls.h"
typedef struct {const uint8_t *p;unsigned n,at,calls,fail_at;} Source;
static int read_data(void *ctx,uint8_t *p,unsigned n){Source *s=ctx;s->calls++;if(s->calls==s->fail_at||n>s->n-s->at)return 0;ip_copy(p,s->p+s->at,n);s->at+=n;return 1;}
static int write_data(void *ctx,const uint8_t *p,unsigned n){(void)ctx;(void)p;(void)n;return 1;}
int main(void){
 IPTls t;Source s;IPBio b={read_data,write_data,&s};uint8_t out[32],type;unsigned n;
 const uint8_t alert[]={21,3,3,0,2,2,40};
 ip_zero(&t,sizeof(t));s=(Source){alert,sizeof(alert),0,0,0};assert(!ip_tls_fill_hs(&t,&b,0));assert(t.stage==23&&t.failure==6&&t.alert_level==2&&t.alert_description==40);
 ip_zero(&t,sizeof(t));s=(Source){alert,sizeof(alert),0,0,1};n=sizeof(out);assert(!ip_tls_recv(&t,&b,&type,out,&n,0)&&t.stage==4&&t.failure==1);
 ip_zero(&t,sizeof(t));s=(Source){alert,sizeof(alert),0,0,2};n=sizeof(out);assert(!ip_tls_recv(&t,&b,&type,out,&n,0)&&t.stage==6&&t.failure==4);
 {const uint8_t bad[]={22,3,4,0,2,0,0};ip_zero(&t,sizeof(t));s=(Source){bad,sizeof(bad),0,0,0};n=sizeof(out);assert(!ip_tls_recv(&t,&b,&type,out,&n,0)&&t.stage==5&&t.failure==2&&s.calls==1);}
 {const uint8_t big[]={22,3,3,255,255};ip_zero(&t,sizeof(t));s=(Source){big,sizeof(big),0,0,0};n=sizeof(out);assert(!ip_tls_recv(&t,&b,&type,out,&n,0)&&t.failure==3&&s.calls==1);}
 {const uint8_t zero[]={22,3,3,0,0};ip_zero(&t,sizeof(t));s=(Source){zero,sizeof(zero),0,0,0};n=sizeof(out);assert(!ip_tls_recv(&t,&b,&type,out,&n,0)&&t.failure==3);}
 puts("PASS: TLS header/body IO stages, version/length bounds, server alert diagnostics");return 0;
}
