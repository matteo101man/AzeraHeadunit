#include "usb-client.h"
#include "net_mailbox.h"
#ifdef HOST_TEST
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif
#define CHECK(v) do{if(!(v))return __LINE__;}while(0)
static AUStream device;
static ANMailbox box;
static ACClient client;
static unsigned mode,once,ticks,delivered,starts;
static uint8_t pattern[1024],scratch[AU_PAYLOAD];
static uint32_t session(void*x){(void)x;return box.session;}
static unsigned peek(void*x,uint32_t id,uint8_t*p,unsigned max){unsigned i,n=box.to_net.count;(void)x;if(box.session!=id)return 0;if(n>max)n=max;
 for(i=0;i<n;i++)p[i]=box.to_net.bytes[(box.to_net.head+i)%AN_CAPACITY];return n;}
static int consume(void*x,uint32_t id,unsigned n){(void)x;if(box.session!=id||box.to_net.count<n)return 0;return an_get(&box.to_net,scratch,n)==n;}
static int deliver(void*x,uint32_t id,const uint8_t*p,unsigned n){(void)x;if(box.session!=id||AN_CAPACITY-box.from_net.count<n)return 0;
 delivered+=n;return an_put(&box.from_net,p,n)==n;}
static void publish(void*x,uint32_t id,unsigned online,uint32_t error){(void)x;if(box.session==id){box.online=online;box.error=error;}}
static void drain(void){unsigned n;while((n=au_input(&device,scratch)))au_output(&device,scratch,n);}
static int transfer(void*x,int input,unsigned op,uint8_t*p,unsigned n){int result;(void)x;(void)input;
 if(op==AU_STATUS){if(mode==9&&once==1){au_clear(&device);once=2;}au_status(&device,p);if(mode==7)p[31]^=1;return 1;}
 if(op==AU_COMMAND){
  if(p[5]==AU_START){starts++;result=au_begin(&device,ab_u32(p+8));device.state=AU_LISTENING;return result;}
  if(p[5]==AU_STOP){au_clear(&device);return 1;}
  if(mode==3&&!once){once=1;return 0;}result=au_ack(&device,p,n);
  if(mode==4&&!once){once=1;return 0;}return result;
 }
 if(op==AU_PUT){
  if(mode==1&&!once){once=1;return 0;}result=au_put(&device,p,n);
  if(mode!=5||ticks>12)drain();
  if(mode==2&&!once){once=1;return 0;}
  if(mode==9&&!once)once=1;
  if(mode==10&&!once){once=1;box.session=2;an_zero(&box.to_net,sizeof(box.to_net));an_zero(&box.from_net,sizeof(box.from_net));an_put(&box.to_net,pattern+500,17);}
  return result;
 }
 if(op==AU_PEEK){result=au_peek(&device,p);if(mode==8)p[20]^=1;return result;}
 return 0;
}
EXPORT unsigned Test(unsigned test){ACIO io={0,session,peek,consume,deliver,publish,transfer};unsigned i,expected;
 CHECK(test<11);mode=test;once=ticks=delivered=starts=0;au_clear(&device);an_zero(&box,sizeof(box));ab_zero(&client,sizeof(client));
 for(i=0;i<sizeof(pattern);i++)pattern[i]=(uint8_t)(i*29+7);box.session=1;an_put(&box.to_net,pattern,sizeof(pattern));
 if(mode==6){box.from_net.count=AN_CAPACITY;}
 for(ticks=0;ticks<160;ticks++){
  int r=ac_tick(&client,&io);if(mode==7){if(r==-1)break;continue;}
  if(mode==5&&ticks>12)drain();if(mode==6&&ticks==12)an_zero(&box.from_net,sizeof(box.from_net));
  if(mode==8||mode==9){if(client.failed_session)break;}
  else if(!box.to_net.count&&box.from_net.count==(mode==10?17:sizeof(pattern)))break;
 }
 if(mode==7){CHECK(ticks==2&&box.error==AC_UNSUPPORTED&&!starts&&!delivered);return 0;}
 if(mode==8||mode==9){CHECK(client.failed_session==1&&!box.online);CHECK(delivered==(mode==9?AU_PAYLOAD:0));for(i=0;i<5;i++)ac_tick(&client,&io);CHECK(starts==1);return 0;}
 expected=mode==10?17:sizeof(pattern);CHECK(ticks<160&&!box.error&&box.online&&!box.to_net.count&&box.from_net.count==expected&&delivered==expected);
 CHECK(an_get(&box.from_net,pattern,0)==0);for(i=0;i<expected;i++){uint8_t want=(uint8_t)((i+(mode==10?500:0))*29+7);CHECK(box.from_net.bytes[(box.from_net.head+i)%AN_CAPACITY]==want);}
 box.session=0;ac_tick(&client,&io);ac_tick(&client,&io);CHECK(!device.session);
 return 0;
}
void Entry(void){}
