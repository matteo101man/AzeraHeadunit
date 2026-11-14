/* Optional ESP32 station controls. Named mapping access stays on one worker;
   the UI never waits for USB or the cross-process bridge mutex. */
#define W(s) L(s)
#include "../runtime/phone-bridge/ce/wifi_mailbox.h"
#undef W
extern int MultiByteToWideChar(U32,U32,const char*,int,W*,int);
#include "../runtime/phone-bridge/network/service-api.h"
extern U32 GetModuleFileNameW(H,W*,U32);
typedef struct {AWMailbox bridge;U32 queued,error;ASStatus network;} GM_WIFI_VIEW;
static H gm_wifi_thread,gm_wifi_guard,gm_wifi_stop;
static U32 gm_wifi_closing,gm_wifi_request_pending,gm_wifi_request_id,gm_wifi_page;
static uint8_t gm_wifi_request[AW_COMMAND_BYTES];
static GM_WIFI_VIEW gm_wifi_view,gm_wifi_published;
static uint8_t gm_wifi_ssid[32];static unsigned gm_wifi_ssid_length,gm_wifi_password_length,gm_wifi_bank;
static char gm_wifi_password[64];
static U32 gm_wifi_selected_generation,gm_wifi_selected_revision;
static const W*gm_wifi_note=L("Scan to refresh available networks.");
static void gm_wifi_publish(GM_WIFI_VIEW *v){
 if(WaitForSingleObject(gm_wifi_guard,0)==0){gm_wifi_published=*v;ReleaseMutex(gm_wifi_guard);}
}
static U32 gm_wifi_run(void *unused){
 H mutex=0,map=0,library=0;AWMailbox *m=0;GM_WIFI_VIEW v;uint8_t command[AW_COMMAND_BYTES];W path[260];
 int (*net_init)(void)=0,(*net_request)(U32,U32)=0,(*net_snapshot)(ASStatus*,U32)=0,(*net_drained)(void)=0;void (*net_close)(void)=0;
 U32 acquired,pending=0,queued_at=0,generation=0,n,inhibit=0,net_started=0;unsigned i;int valid;
 (void)unused;ab_zero(&v,sizeof v);ab_zero(command,sizeof command);
 v.network.size=sizeof(v.network);v.network.state=AS_MISSING;v.network.error=2;
 n=GetModuleFileNameW(0,path,260);
 if(n&&n<235){while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;
  if(n){for(i=0;L("AzeraNetwork.dll")[i];i++)path[n+i]=L("AzeraNetwork.dll")[i];path[n+i]=0;library=LoadLibraryW(path);}}
 if(library){
  net_init=(void*)GetProcAddressW(library,L("AzeraNetworkInit"));net_request=(void*)GetProcAddressW(library,L("AzeraNetworkRequest"));
  net_snapshot=(void*)GetProcAddressW(library,L("AzeraNetworkSnapshot"));net_close=(void*)GetProcAddressW(library,L("AzeraNetworkClose"));net_drained=(void*)GetProcAddressW(library,L("AzeraNetworkDrained"));
  if(net_init&&net_request&&net_snapshot&&net_close&&net_drained&&net_init()){net_started=1;v.network.state=AS_OFF;v.network.error=0;}
  else v.network.error=21;
 }
 mutex=CreateMutexW(0,0,L("AzeraBridgeLab.Lock.v1"));
 map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(AWMailbox),L("AzeraBridgeLab.Wifi.v1"));
 if(map)m=(AWMailbox*)MapViewOfFile(map,2,0,0,sizeof(AWMailbox));
 if(!mutex||!map||!m){v.error=GetLastError();if(!v.error)v.error=21;gm_wifi_publish(&v);goto done;}
 while(WaitForSingleObject(gm_wifi_stop,100)==258){
  if(!pending&&WaitForSingleObject(gm_wifi_guard,0)==0){
   if(gm_wifi_request_pending){ab_copy(command,gm_wifi_request,sizeof command);ab_zero(gm_wifi_request,sizeof gm_wifi_request);
    gm_wifi_request_pending=0;pending=1;queued_at=GetTickCount();generation=gm_wifi_published.bridge.generation;
    if(command[5]==AW_OFF)inhibit=1;else if(command[5]==AW_JOIN)inhibit=0;}
   ReleaseMutex(gm_wifi_guard);
  }
  acquired=WaitForSingleObject(mutex,0);
  if(acquired==0||acquired==0x80){
   valid=m->magic==AW_MAIL_MAGIC&&m->size==sizeof(*m)&&m->link<=AW_LINK_FAULT&&m->pending<=2&&m->ap_count<=AW_MAX_AP&&
    (U32)(GetTickCount()-m->heartbeat)<2000;
   ab_zero(&v.bridge,sizeof v.bridge);
   if(valid){
    v.bridge=*m;ab_zero(v.bridge.command,sizeof v.bridge.command);
    if(m->link==AW_LINK_READY&&!aw_valid_status(m->status,AW_STATUS_BYTES))valid=0;
    if(m->link==AW_LINK_READY&&m->ap_generation!=ab_u32(m->status+24))v.bridge.ap_count=0;
    for(i=0;i<v.bridge.ap_count;i++)if(!aw_valid_ap(v.bridge.aps[i],AW_AP_BYTES))valid=0;
   }
   if(!valid){ab_zero(&v.bridge,sizeof v.bridge);v.error=13;}
   else v.error=0;
   if(pending){
    if(!valid||m->generation!=generation||m->link!=AW_LINK_READY){pending=0;v.error=1167;}
    else if(!m->pending){
     ab_copy(m->command,command,AW_COMMAND_BYTES);m->command_id=ab_u32(command+8);m->result=AW_RESULT_NONE;m->pending=1;
     pending=0;v.bridge.pending=1;
    }
    if(!pending)ab_zero(command,sizeof command);
   }
   ReleaseMutex(mutex);
  }
  if(pending&&(U32)(GetTickCount()-queued_at)>5000){ab_zero(command,sizeof command);pending=0;v.error=1460;}
  if(net_started){
   valid=!inhibit&&!v.error&&v.bridge.link==AW_LINK_READY&&(U32)(GetTickCount()-v.bridge.heartbeat)<2000&&aw_valid_status(v.bridge.status,AW_STATUS_BYTES)&&v.bridge.status[5]==AW_ONLINE;
   net_request(valid,v.bridge.generation);net_snapshot(&v.network,sizeof(v.network));
  }
  v.queued=pending;gm_wifi_publish(&v);
 }
done:
 ab_zero(command,sizeof command);
 if(net_started){net_close();while(!net_drained())Sleep(50);net_snapshot(&v.network,sizeof(v.network));}
 if(library)FreeLibrary(library);
 if(WaitForSingleObject(gm_wifi_guard,50)==0){ab_zero(gm_wifi_request,sizeof gm_wifi_request);gm_wifi_request_pending=0;ReleaseMutex(gm_wifi_guard);}
 if(m&&!UnmapViewOfFile(m))v.error=GetLastError();
 if(map&&!CloseHandle(map))v.error=GetLastError();
 if(mutex&&!CloseHandle(mutex))v.error=GetLastError();
 v.queued=0;gm_wifi_publish(&v);return 0;
}
static void gm_wifi_leave(void){ab_zero(gm_wifi_password,sizeof gm_wifi_password);gm_wifi_password_length=0;}
static void gm_wifi_poll(void){
 if(gm_wifi_guard&&WaitForSingleObject(gm_wifi_guard,0)==0){gm_wifi_view=gm_wifi_published;
  if(gm_wifi_request_pending)gm_wifi_view.queued=1;ReleaseMutex(gm_wifi_guard);}
 if(gm_wifi_thread&&WaitForSingleObject(gm_wifi_thread,0)==0){
  if(!CloseHandle(gm_wifi_thread))return;gm_wifi_thread=0;
  if(gm_wifi_stop&&CloseHandle(gm_wifi_stop))gm_wifi_stop=0;
  if(gm_wifi_guard&&CloseHandle(gm_wifi_guard))gm_wifi_guard=0;
 }
}
static void gm_wifi_open(void){
 gm_wifi_page=0;gm_wifi_leave();
 if(gm_wifi_thread||gm_wifi_guard||gm_wifi_stop||gm_wifi_closing)return;
 ab_zero(&gm_wifi_view,sizeof gm_wifi_view);ab_zero(&gm_wifi_published,sizeof gm_wifi_published);
 gm_wifi_guard=CreateMutexW(0,0,0);gm_wifi_stop=CreateEventW(0,1,0,0);
 if(gm_wifi_guard&&gm_wifi_stop)gm_wifi_thread=CreateThread(0,0,gm_wifi_run,0,0,0);
 if(!gm_wifi_thread){gm_wifi_view.error=21;
  if(gm_wifi_stop&&CloseHandle(gm_wifi_stop))gm_wifi_stop=0;
  if(gm_wifi_guard&&CloseHandle(gm_wifi_guard))gm_wifi_guard=0;}
}
static void gm_wifi_close(void){gm_wifi_closing=1;gm_wifi_leave();if(gm_wifi_stop)gm_event_set(gm_wifi_stop);}
static int gm_wifi_drained(void){return !gm_wifi_thread;}
static int gm_wifi_busy(void){return gm_wifi_view.queued||gm_wifi_view.bridge.pending||gm_wifi_view.bridge.status[7];}
static int gm_wifi_available(void){return gm_wifi_thread&&gm_wifi_view.bridge.link==AW_LINK_READY&&
 (U32)(GetTickCount()-gm_wifi_view.bridge.heartbeat)<2000&&aw_valid_status(gm_wifi_view.bridge.status,AW_STATUS_BYTES);}
static int gm_wifi_queue(unsigned operation){
 uint8_t p[AW_COMMAND_BYTES];U32 acquired;
 if(!gm_wifi_available()||gm_wifi_busy()){gm_wifi_note=L("Bridge unavailable or busy. Wait, then retry.");return 0;}
 if(operation==AW_JOIN&&(gm_wifi_view.bridge.status[5]!=AW_IDLE&&gm_wifi_view.bridge.status[5]!=AW_DISABLED)){
  gm_wifi_note=L("Turn Wi-Fi off before changing or retrying a network.");return 0;}
 if(operation==AW_SCAN&&(gm_wifi_view.bridge.status[5]==AW_CONNECTING||gm_wifi_view.bridge.status[5]==AW_ONLINE)){
  gm_wifi_note=L("Turn Wi-Fi off before scanning for another network.");return 0;}
 ab_zero(p,sizeof p);p[0]='A';p[1]='Z';p[2]='W';p[3]='C';p[4]=1;p[5]=(uint8_t)operation;
 if(!gm_wifi_request_id)gm_wifi_request_id=GetTickCount();if(!++gm_wifi_request_id)++gm_wifi_request_id;ab_w32(p+8,gm_wifi_request_id);
 if(operation==AW_JOIN){p[6]=(uint8_t)gm_wifi_ssid_length;p[7]=(uint8_t)gm_wifi_password_length;
  ab_copy(p+12,gm_wifi_ssid,gm_wifi_ssid_length);ab_copy(p+44,gm_wifi_password,gm_wifi_password_length);}
 ab_w32(p+108,ab_crc(p,108));
 if(!aw_valid_command(p,sizeof p)){ab_zero(p,sizeof p);gm_wifi_note=L("Use a network name and an 8 to 63 character password.");return 0;}
 acquired=WaitForSingleObject(gm_wifi_guard,0);
 if(acquired==0){
  if(!gm_wifi_request_pending){ab_copy(gm_wifi_request,p,sizeof p);gm_wifi_request_pending=1;
   ReleaseMutex(gm_wifi_guard);ab_zero(p,sizeof p);gm_wifi_view.queued=1;gm_wifi_note=L("Request queued. Connection status follows below.");return 1;}
  ReleaseMutex(gm_wifi_guard);
 }
 ab_zero(p,sizeof p);gm_wifi_note=L("Controls are busy. Try again.");return 0;
}
static void gm_wifi_name(W *out,const uint8_t *bytes,unsigned n){
 int length=MultiByteToWideChar(65001,0,(const char*)bytes,(int)n,out,63);
 if(length>0&&length<=63)out[length]=0;else controller_copy(out,L("Unnamed / unsupported network name"));
}
static void gm_wifi_button(H dc,const W*text,int x,int y,int width,int enabled){
 gm_puffy_button(dc,x,y,width,48,enabled,0);
 if(width==740||!gm_action_caption(dc,text,x,y,width,48,enabled))label(dc,text,x,y,width,48,20,enabled?rgb(29,61,99):rgb(105,115,120),0);
}
static const W*gm_wifi_status(void){
 if(!gm_wifi_thread)return L("Wi-Fi controls are stopped.");
 if(gm_wifi_view.bridge.link==AW_LINK_UNSUPPORTED)return L("This bridge firmware does not include Wi-Fi support.");
 if(!gm_wifi_available())return L("Waiting for the ESP32 Wi-Fi bridge.");
 if(gm_wifi_busy())return L("Wi-Fi request in progress...");
 if(gm_wifi_view.bridge.result==AW_RESULT_REJECTED)return L("Bridge rejected the request. Wait, then retry.");
 switch(gm_wifi_view.bridge.status[5]){
 case AW_DISABLED:return L("Wi-Fi is off. Scan to find a 2.4 GHz network.");
 case AW_IDLE:return L("Choose a secured network to connect.");
 case AW_SCANNING:return L("Scanning for networks...");
 case AW_CONNECTING:return L("Connecting to Wi-Fi...");
 case AW_ONLINE:
  if(gm_wifi_view.network.state==AS_MISSING)return L("Wi-Fi joined. Headunit network service is missing.");
  if((U32)(GetTickCount()-gm_wifi_view.network.heartbeat)>=2000)return L("Wi-Fi joined. Waiting for headunit network status.");
  switch(gm_wifi_view.network.state){
  case AS_ONLINE:return L("Headunit network connected.");
  case AS_FAILED:return L("Headunit connection failed. Turn Wi-Fi off to retry.");
  case AS_STOPPING:return L("Disconnecting the headunit network...");
  default:return L("Wi-Fi joined. Connecting the headunit network...");}
 default:return L("Connection failed. Turn Wi-Fi off, then try again.");}
}
static void gm_wifi_draw(H dc){W text[180],name[64],*end;unsigned i,index;const uint8_t *p;
 gm_status_label(dc,gm_wifi_status(),30,64,740,44,19,rgb(29,61,99),0);
 if(gm_wifi_available()&&gm_wifi_view.bridge.status[5]==AW_ONLINE){
  int online=gm_wifi_view.network.state==AS_ONLINE&&(U32)(GetTickCount()-gm_wifi_view.network.heartbeat)<2000;
  end=controller_copy(text,online?L("Headunit address: "):L("Bridge address: "));
  for(i=0;i<4;i++){end=gm_system_info_unsigned(end,online?gm_wifi_view.network.ipv4[i]:gm_wifi_view.bridge.status[16+i]);if(i<3)*end++='.';}
  if(gm_wifi_view.network.state==AS_FAILED){end=controller_copy(end,L("  Error "));end=gm_system_info_unsigned(end,gm_wifi_view.network.error);}*end=0;
  label(dc,text,30,108,740,24,17,rgb(29,61,99),0);
 }else label(dc,gm_wifi_note,30,108,740,24,16,rgb(29,61,99),0);
 for(i=0;i<4;i++){
  index=gm_wifi_page*4+i;if(index>=gm_wifi_view.bridge.ap_count)break;p=gm_wifi_view.bridge.aps[index];
  gm_wifi_name(name,p+12,p[8]);gm_wifi_button(dc,name,30,136+(int)i*54,740,gm_wifi_available()&&!gm_wifi_busy()&&p[8]>0);
 }
 gm_wifi_button(dc,L("Scan"),30,368,170,gm_wifi_available()&&!gm_wifi_busy()&&gm_wifi_view.bridge.status[5]!=AW_ONLINE&&gm_wifi_view.bridge.status[5]!=AW_CONNECTING);
 gm_wifi_button(dc,L("Wi-Fi off"),220,368,170,gm_wifi_available()&&!gm_wifi_busy());
 gm_wifi_button(dc,L("Previous"),410,368,170,gm_wifi_page>0);
 gm_wifi_button(dc,L("Next"),600,368,170,gm_wifi_view.bridge.ap_count>4&&!gm_wifi_page);
}
static const char*gm_wifi_keys(void){
 if(gm_wifi_bank==1)return "QWERTYUIOPASDFGHJKLZXCVBNM";
 if(gm_wifi_bank==2)return "1234567890-_=+!@#$%^&*().,?/:;";
 if(gm_wifi_bank==3)return "[]{}\\|<>~`\"'";
 return "qwertyuiopasdfghjklzxcvbnm";
}
static int gm_wifi_key_rect(unsigned index,int *x,int *y){
 const char*keys=gm_wifi_keys();unsigned n=0,row,col,count;
 while(n<30&&keys[n])n++;if(index>=n)return 0;
 if(gm_wifi_bank<2){
  if(index<10){row=0;col=index;count=10;}
  else if(index<19){row=1;col=index-10;count=9;}
  else{row=2;col=index-19;count=7;}
 }else{row=index/10;col=index%10;count=n-row*10;if(count>10)count=10;}
 *x=(800-(int)(count*74-8))/2+(int)col*74;*y=150+(int)row*54;return 1;
}
static void gm_wifi_password_draw(H dc){W name[64],text[80];const char*keys=gm_wifi_keys();unsigned i;
 gm_wifi_name(name,gm_wifi_ssid,gm_wifi_ssid_length);label(dc,name,30,64,740,30,20,rgb(29,61,99),0);
 for(i=0;i<gm_wifi_password_length;i++)text[i]='*';text[i]=0;
 label(dc,i?text:L("Enter Wi-Fi password (8 to 63 characters)"),30,104,740,30,18,rgb(29,61,99),0);
 for(i=0;i<30&&keys[i];i++){int x,y;gm_wifi_key_rect(i,&x,&y);text[0]=(W)(unsigned char)keys[i];text[1]=0;
  gm_wifi_button(dc,text,x,y,66,1);}
 {const W*controls[]={L("Aa"),L("123"),L("#+="),L("Space"),L("Back"),L("Clear")};
  for(i=0;i<6;i++)gm_wifi_button(dc,controls[i],38+(int)i*122,314,114,1);}
 gm_wifi_button(dc,L("Connect"),30,368,350,gm_wifi_password_length>=8&&!gm_wifi_busy());
 gm_wifi_button(dc,L("Cancel"),410,368,350,1);
}
static void gm_wifi_password_tap(int x,int y){unsigned index,col;const char*keys=gm_wifi_keys();
 if(y>=368&&y<416){
  if(x>=410&&x<760){gm_wifi_leave();gm_page=15;return;}
  if(x>=30&&x<380){
   if(gm_wifi_view.bridge.generation!=gm_wifi_selected_generation||gm_wifi_view.bridge.ap_generation!=gm_wifi_selected_revision){
    gm_wifi_leave();gm_page=15;gm_wifi_note=L("Network list changed. Select the network again.");return;}
   if(gm_wifi_password_length>=8&&gm_wifi_queue(AW_JOIN)){gm_wifi_leave();gm_page=15;}return;}
 }
 if(y>=314&&y<362&&x>=38){col=(unsigned)(x-38)/122;
  if(col<6&&(unsigned)(x-38)%122<114){
   if(col==0)gm_wifi_bank=gm_wifi_bank==1?0:1;
   else if(col==1)gm_wifi_bank=2;else if(col==2)gm_wifi_bank=3;
   else if(col==3&&gm_wifi_password_length<63)gm_wifi_password[gm_wifi_password_length++]=' ';
   else if(col==4&&gm_wifi_password_length)gm_wifi_password[--gm_wifi_password_length]=0;
   else if(col==5)gm_wifi_leave();
  }return;}
 if(y<150||y>=306)return;
 for(index=0;index<30;index++){int left,top;if(!gm_wifi_key_rect(index,&left,&top))break;
  if(x>=left&&x<left+66&&y>=top&&y<top+48){
   if(gm_wifi_password_length<63)gm_wifi_password[gm_wifi_password_length++]=keys[index];return;}}
}
static void gm_wifi_tap(int x,int y){unsigned index,row;const uint8_t *p;
 if(y>=368&&y<416){
  if(x>=30&&x<200)gm_wifi_queue(AW_SCAN);else if(x>=220&&x<390)gm_wifi_queue(AW_OFF);
  else if(x>=410&&x<580&&gm_wifi_page)gm_wifi_page--;
  else if(x>=600&&x<770&&gm_wifi_view.bridge.ap_count>4&&!gm_wifi_page)gm_wifi_page++;
  return;
 }
 if(x<30||x>=770||y<136||y>=346||(unsigned)(y-136)%54>=48||!gm_wifi_available()||gm_wifi_busy())return;
 row=(unsigned)(y-136)/54;if(row>=4)return;index=gm_wifi_page*4+row;
 if(index>=gm_wifi_view.bridge.ap_count)return;p=gm_wifi_view.bridge.aps[index];if(!p[8])return;
 if(p[5]!=3&&p[5]!=4&&p[5]!=6&&p[5]!=7){gm_wifi_note=L("Choose a WPA2 or WPA3 personal network.");return;}
 gm_wifi_leave();gm_wifi_ssid_length=p[8];ab_copy(gm_wifi_ssid,p+12,32);gm_wifi_bank=0;
 gm_wifi_selected_generation=gm_wifi_view.bridge.generation;gm_wifi_selected_revision=gm_wifi_view.bridge.ap_generation;gm_page=16;
}
