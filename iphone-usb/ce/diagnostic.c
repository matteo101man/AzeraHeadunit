#include "ce_abi.h"
#include "status.h"
#include "probe.h"
#include "transfer_trace.h"
#include "mirror.h"
#include "path.h"
#include "setup.h"
#include "ui.h"
static IPStatus snapshot;static IPProbe observed;
static HANDLE window,mutex,mapping,probe_mutex,probe_mapping,singleton,fonts[3];
static IPStatus *shared;static IPProbe *probe;
static HANDLE transfer_mutex,transfer_mapping;static IPTransferTrace *transfers,transfer_snapshot;static int transfer_saved;
static HANDLE mirror_mutex,mirror_mapping;static IPMirror *mirror;static DWORD mirror_head[64],mirror_saved_generation,retargeted;static int mirror_valid,mirror_saved;
static uint8_t mirror_export[sizeof(IPMirror)];
static DWORD started,scheduled,saved_generation,saved_state,export_at,revision,exported;
static int valid,probe_valid,armed=1,prepared,removed,saved,attempted,pressed=-1,pending_remove;
static DWORD test_command=2;static WCHAR reply_line[IP_TEXT_MAX+1];
static WCHAR line[960];static LPCWSTR note=W("Preparing the iPhone binding...");
static DWORD rgb(unsigned r,unsigned g,unsigned b){return r|(g<<8)|(b<<16);}
static void append(unsigned *n,LPCWSTR s){while(*s&&*n<950)line[(*n)++]=*s++;line[*n]=0;}
static void number(unsigned *n,DWORD v,unsigned base){WCHAR b[12];unsigned k=0;do{unsigned d=v%base;b[k++]=(WCHAR)(d<10?'0'+d:'A'+d-10);v/=base;}while(v&&k<12);while(k&&*n<950)line[(*n)++]=b[--k];line[*n]=0;}
static int write_file(LPCWSTR name,const void *data,DWORD size){WCHAR path[260];HANDLE f;DWORD n=0;int ok;
 if(!sibling(path,name))return 0;f=CreateFileW(path,0x40000000u,1,0,2,0,0);if(f==(HANDLE)0xffffffffu)return 0;
 ok=WriteFile(f,data,size,&n,0)&&n==size&&FlushFileBuffers(f);CloseHandle(f);return ok;
}
static void run_name(WCHAR *name,DWORD run,LPCWSTR suffix){unsigned i,n=0;LPCWSTR prefix=W("AzeraIPhone-run-");while(prefix[n]){name[n]=prefix[n];n++;}for(i=0;i<8;i++)name[n++]=W("0123456789ABCDEF")[(run>>(28-i*4))&15];while(*suffix)name[n++]=*suffix++;name[n]=0;}
static void read_mode(void){WCHAR path[260];HANDLE f;DWORD n=0;char b[2];if(!sibling(path,W("AzeraIPhone.mode")))return;
 f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(HANDLE)0xffffffffu)return;
 if(ReadFile(f,b,2,&n,0)&&n==1&&b[0]>='1'&&b[0]<='4')test_command=b[0]-'0';CloseHandle(f);
 /* Mode 4 registers capture configuration 5 up front. A phone in normal mode
  * does not offer 5, so CE uses its default configuration and the driver sends
  * the enable from there (measured on iPhone 13/iOS 18.7.8: the plain enable
  * works with no lockdown session). When the phone reconnects in capture mode,
  * CE selects 5 directly: no 0x2120 retarget and no manual reconnect. The
  * retarget below still covers phones that expose capture as 6-8. */
 if(test_command==4)setup_value=5;
}
static void decode_text(void){unsigned at=0,out=0,c,extra,i;while(at<snapshot.text_bytes&&out<IP_TEXT_MAX){c=snapshot.text[at++];extra=0;
 if(c>=0xf0){c&=7;extra=3;}else if(c>=0xe0){c&=15;extra=2;}else if(c>=0xc0){c&=31;extra=1;}
 if(at+extra>snapshot.text_bytes)break;for(i=0;i<extra;i++)c=(c<<6)|(snapshot.text[at++]&63);
 if(c>65535){if(out+2>IP_TEXT_MAX)break;c-=65536;reply_line[out++]=0xd800+(c>>10);reply_line[out++]=0xdc00+(c&1023);}else reply_line[out++]=(WCHAR)c;
 }reply_line[out]=0;}
/* Header fields by IPMirror position (see mirror.h). */
#define MH(i) (mirror_valid?mirror_head[i]:0)
static LPCWSTR tls_stage(unsigned s){switch(s){
 case 1:return W("pair key parsing");
 case 2:return W("ClientHello build");
 case 3:return W("ClientHello send");
 case 4:return W("record header read");
 case 5:return W("record header validation");
 case 6:return W("record body read");
 case 7:return W("record authentication");
 case 8:return W("ServerHello");
 case 9:return W("server certificate");
 case 10:return W("ServerKeyExchange");
 case 11:return W("CertificateRequest");
 case 12:return W("ServerHelloDone");
 case 13:return W("client certificate send");
 case 14:return W("ClientKeyExchange");
 case 15:return W("key derivation");
 case 16:return W("CertificateVerify");
 case 17:return W("client ChangeCipherSpec");
 case 18:return W("client Finished");
 case 19:return W("server ChangeCipherSpec");
 case 20:return W("server Finished");
 case 21:return W("Finished verification");
 case 22:return W("handshake complete");
 case 23:return W("server alert");
 case 25:return W("random provider");case 24:return W("handshake message framing");
 default:return W("handshake");}}
static LPCWSTR mux_stage(unsigned s){if(s>=100)return tls_stage(s-100);switch(s){
 case 1:return W("mux endpoints");case 2:return W("open IN pipe");case 3:return W("open OUT pipe");
 case 4:return W("hello write");case 5:return W("hello read");case 6:return W("version validation");
 case 7:return W("v2 setup write");case 8:return W("SYN write");case 9:return W("SYN reply read");
 case 10:return W("phone RST/refused");case 11:return W("SYN reply validation");case 12:return W("ACK write");
 case 21:return W("TLS write");case 22:return W("TLS header read");case 23:return W("TLS body read");case 24:return W("TLS reply ACK");case 25:return W("TLS port reset");case 26:return W("TLS ACK limit");case 14:return W("lockdown request write");case 15:return W("lockdown reply read");case 16:return W("reply ACK write");case 13:return W("connected");default:return W("not attempted");}}
static void trust_line(unsigned *n){unsigned c=MH(42);
 append(n,W("\r\nTrust: "));if(c==4)append(n,W("InvalidHostID (phone does not know this PC)"));
 else if(c==7)append(n,MH(44)&1?W("recognized - TLS required"):W("recognized - TLS wanted, no key file"));
 else if(c==8){append(n,W("TLS failed: "));append(n,mux_stage(MH(45)&0xffff));append(n,W("  code "));number(n,MH(46),10);}
 else if(c==9){append(n,W("TLS session open  cipher "));number(n,MH(43),16);}
 else if(c==6)append(n,W("session without TLS"));
 else if(c==2&&MH(43)==1&&MH(45)){append(n,W("connect failed: "));append(n,mux_stage(MH(45)&0xffff));append(n,W("  USB "));number(n,MH(46),16);}
 else if(c==2&&MH(43)==2&&(MH(45)&0x10000)){append(n,W("QueryType failed: "));append(n,mux_stage(MH(45)&0xffff));append(n,W("  USB "));number(n,MH(46),16);}
 else if(c==2)append(n,MH(43)==1?W("usbmux connect failed before login"):W("QueryType reply failed"));
 else if(c==3)append(n,W("StartSession failed"));
 else if(c==1)append(n,W("no usbmux endpoints"));
 else if(c==0)append(n,MH(45)?W("no HostID file"):W("not attempted"));
 else if(c){append(n,W("code "));number(n,c,10);}else append(n,W("not attempted"));
}
static void mirror_details(unsigned *n){DWORD feeds=MH(25),span=MH(33)-MH(32);
 trust_line(n);
 append(n,W("\r\nVideo: "));if(MH(17)){number(n,MH(17),10);append(n,W("x"));number(n,MH(18),10);append(n,MH(20)==66?W(" Baseline "):MH(20)==77?W(" Main "):MH(20)==100?W(" High "):W(" profile "));number(n,MH(21),10);}else append(n,W("none yet"));
 append(n,W("   Frames: "));number(n,feeds,10);
 if(feeds>1&&span){append(n,W("   fps x10: "));number(n,(feeds-1)*10000/span,10);append(n,W("   kbit/s: "));number(n,MH(29)/span*8,10);}
 append(n,W("\r\nCapture cfg/iface: "));number(n,MH(8),10);append(n,W("/"));number(n,MH(9),10);append(n,W("   Enables: "));number(n,MH(12),10);
 append(n,W("   Steps: "));number(n,MH(5),16);append(n,W("   Ask: "));number(n,MH(14),10);append(n,W("x"));number(n,MH(15),10);
}
static void details(void){unsigned n=0;line[0]=0;
 append(&n,W("Setup stage/error: "));number(&n,setup_stage,10);append(&n,W("/"));number(&n,setup_error,16);
 append(&n,W("   PID: "));number(&n,setup_pid,16);
 append(&n,W("\r\nAttach calls/reason: "));number(&n,probe_valid?observed.calls:0,10);append(&n,W("/"));number(&n,probe_valid?observed.reason:0,10);
 append(&n,W("   Detail: "));number(&n,probe_valid?observed.detail:0,16);
 append(&n,W("\r\nUSB API bytes/interface: "));number(&n,probe_valid?observed.api_bytes:0,10);append(&n,W("/"));number(&n,probe_valid?observed.interface_driver:0,10);
 append(&n,W("\r\nMux IN/OUT: "));number(&n,valid?snapshot.ep_in:0,16);append(&n,W("/"));number(&n,valid?snapshot.ep_out:0,16);
 append(&n,W("   Version: "));number(&n,valid?snapshot.mux_version:0,10);
 append(&n,W("   Config: "));number(&n,valid?snapshot.active_config:0,10);append(&n,W("/"));number(&n,setup_value,10);
 append(&n,W("   Mode: "));number(&n,test_command,10);
 append(&n,W("\r\nState/error/USB: "));if(valid)number(&n,snapshot.state,10);else append(&n,W("none"));append(&n,W("/"));number(&n,valid?snapshot.error:0,16);append(&n,W("/"));number(&n,valid?snapshot.last_usb_error:0,16);
 if(test_command==4)mirror_details(&n);
}
static int mirror_terminal(void){return valid&&(snapshot.state==IP_QT_DONE||snapshot.state==IP_FAULT)&&mirror_valid&&MH(2)==snapshot.generation&&(MH(3)==IP_QT_DONE||MH(3)==IP_FAULT);}
static void mirror_read(void){DWORD r;mirror_valid=0;if(!mirror||!mirror_mutex)return;r=WaitForSingleObject(mirror_mutex,0);
 if(r==0||r==0x80){if(mirror->magic==IP_MIRROR_MAGIC&&mirror->size==sizeof(*mirror)){ip_copy(mirror_head,mirror,sizeof(mirror_head));mirror_valid=1;}ReleaseMutex(mirror_mutex);}}
/* The driver has finished this session, so the shared capture is stable. */
static void save_mirror(void){DWORD used,r;WCHAR name[80];int terminal=mirror_terminal();
 if(!mirror_valid||!valid||MH(2)!=snapshot.generation)return;
 r=WaitForSingleObject(mirror_mutex,50);if(r!=0&&r!=0x80)return;
 if(mirror->generation!=snapshot.generation){ReleaseMutex(mirror_mutex);return;}
 used=mirror->capture_used;if(used>IP_MIRROR_CAPTURE)used=IP_MIRROR_CAPTURE;
 used+=(DWORD)(mirror->capture-(uint8_t*)mirror);ip_copy(mirror_export,mirror,used);ReleaseMutex(mirror_mutex);
 if(write_file(W("AzeraIPhone-mirror.bin"),mirror_export,used)){mirror_saved=1;revision++;
  if(terminal){mirror_saved_generation=snapshot.generation;
   if(snapshot.generation>=1){run_name(name,snapshot.generation,W("-mirror.bin"));write_file(name,mirror_export,used);}}}
}
static void save_evidence(void){unsigned n=0,i;char ascii[960];details();while(line[n])n++;
 append(&n,W("\r\nNo callback does not prove the phone is absent. No serials collected.\r\n"));
 for(i=0;i<n;i++)ascii[i]=(char)line[i];attempted=1;saved=write_file(W("AzeraIPhone-session.txt"),ascii,n);if(saved)revision++;
 /* Preserve the useful snapshot across detach, rather than replacing it with OFFLINE. */
 if(valid&&snapshot.state!=IP_OFFLINE&&snapshot.state!=IP_COLLECTING&&write_file(W("AzeraIPhone-report.bin"),&snapshot,sizeof(snapshot))){saved_generation=snapshot.generation;saved_state=snapshot.state;revision++;}
 if(transfers&&transfer_mutex){DWORD r=WaitForSingleObject(transfer_mutex,50);int copied=0;if(r==0||r==0x80){if(transfers->magic==IP_TRACE_MAGIC&&transfers->size==sizeof(*transfers)&&transfers->count<=IP_TRACE_RECORDS){ip_copy(&transfer_snapshot,transfers,sizeof(transfer_snapshot));copied=1;}ReleaseMutex(transfer_mutex);}
  if(copied&&write_file(W("AzeraIPhone-transfers.bin"),&transfer_snapshot,sizeof(transfer_snapshot))){transfer_saved=1;revision++;}}
 /* Keep completed attempts from the same visit instead of overwriting them
  * on reconnection. Bound storage to eight sessions per driver lifetime. */
 if(test_command==4)save_mirror();
 if(valid&&snapshot.generation>=1&&(snapshot.state==IP_FAULT||snapshot.state==IP_MUX_READY||snapshot.state==IP_CONFIRMED||snapshot.state==IP_SERVICE_READY||snapshot.state==IP_QT_DONE)){
  WCHAR name[80];run_name(name,snapshot.generation,W("-report.bin"));write_file(name,&snapshot,sizeof(snapshot));
  run_name(name,snapshot.generation,W("-session.txt"));write_file(name,ascii,n);
 }
}
static void export_usb(void){WCHAR from[260];DWORD a=GetFileAttributesW(W("\\DiskB\\IPhoneLab"));int ok=1;
 if(a==0xffffffffu||!(a&16)||!saved)return;
 if(sibling(from,W("AzeraIPhone-session.txt")))ok=CopyFileW(from,W("\\DiskB\\IPhoneLab\\AzeraIPhone-session.txt"),0);
 if(saved_generation&&sibling(from,W("AzeraIPhone-report.bin")))ok=CopyFileW(from,W("\\DiskB\\IPhoneLab\\AzeraIPhone-report.bin"),0)&&ok;
 if(transfer_saved&&sibling(from,W("AzeraIPhone-transfers.bin")))ok=CopyFileW(from,W("\\DiskB\\IPhoneLab\\AzeraIPhone-transfers.bin"),0)&&ok;
 if(mirror_saved&&sibling(from,W("AzeraIPhone-mirror.bin")))ok=CopyFileW(from,W("\\DiskB\\IPhoneLab\\AzeraIPhone-mirror.bin"),0)&&ok;
 if(sibling(from,W("AzeraIPhone-current-runs.bin"))&&GetFileAttributesW(from)!=0xffffffffu)ok=CopyFileW(from,W("\\DiskB\\IPhoneLab\\AzeraIPhone-current-runs.bin"),0)&&ok;
 {DWORD run;unsigned k,j,n;WCHAR name[80],to[260];LPCWSTR suffixes[]={W("-report.bin"),W("-session.txt"),W("-transfers.bin"),W("-mirror.bin")};for(run=1;run<=(valid?snapshot.generation:saved_generation);run++)for(k=0;k<4;k++){
   run_name(name,run,suffixes[k]);if(!sibling(from,name)||GetFileAttributesW(from)==0xffffffffu)continue;
   for(n=0;W("\\DiskB\\IPhoneLab\\")[n];n++)to[n]=W("\\DiskB\\IPhoneLab\\")[n];for(j=0;name[j];j++)to[n+j]=name[j];to[n+j]=0;ok=CopyFileW(from,to,0)&&ok;
 }}
 if(ok){exported=revision;note=saved_generation||probe_valid?W("Reports copied to the flash drive. You can close this screen."):W("Report copied. To test, swap the flash drive for your unlocked iPhone.");}
}
static LPCWSTR stage_text(void){
 if(removed)return W("Binding removed - reboot to unload driver");if(!prepared)return W("Setup needs attention");
 if(!valid||snapshot.state==IP_OFFLINE)return probe_valid&&observed.reason&&observed.reason!=10?W("CE called the driver; attachment was rejected"):W("Waiting for iPhone attachment");
 if(test_command==4&&snapshot.state==IP_FAULT)switch(snapshot.error){
  case 0x2120:return W("Capture mode found - reconnect phone once");case 0x2121:return W("Phone did not restart its USB link");
  case 0x212b:return (MH(44)>>16)==1?W("Phone detached during receive - mode request not sent"):(MH(44)>>16)==2?W("Receive timed out - mode request not sent"):W("USB connection stalled - mode request not sent");
  case 0x2122:return W("Phone offered no screen-capture mode");case 0x212a:return W("Capture opened but no video arrived");
  default:return W("Capture test stopped - report saved");}
 switch(snapshot.state){case IP_QT_ENABLING:return W("Asking iPhone for screen-capture mode...");case IP_QT_STREAM:return W("Receiving iPhone screen video...");
 case IP_QT_DONE:return W("iPhone screen video received!");case IP_COLLECTING:return W("Reading USB descriptors...");case IP_DESCRIPTORS:return W("Descriptors collected");case IP_VERSION:return W("Testing receive paths (up to 30 seconds)...");case IP_CONNECT:return test_command==3?W("Connecting to iPhone service..."):W("Connecting to Azera app...");case IP_REPLY:return W("Connected - waiting for phone reply...");case IP_CONFIRMED:return W("iPhone app reply confirmed");case IP_SERVICE_READY:return W("iPhone service reply confirmed");case IP_MUX_READY:return W("USB version response confirmed");case IP_FAULT:return snapshot.error==0x2110?W("USB works; phone port refused connection"):W("USB test stopped - report saved");default:return W("USB test in progress");}
}
static void refresh(void){DWORD r,oldstate=valid?snapshot.state:0xffffffffu,oldgen=valid?snapshot.generation:0,oldcalls=observed.calls,oldreason=observed.reason;int oldprobe=probe_valid;
 valid=0;r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){if(shared->magic==IP_MAGIC&&shared->size==sizeof(*shared)){ip_copy(&snapshot,shared,sizeof(snapshot));valid=1;}ReleaseMutex(mutex);}
 probe_valid=0;r=WaitForSingleObject(probe_mutex,0);if(r==0||r==0x80){if(probe->magic==IP_PROBE_MAGIC&&probe->size==sizeof(*probe)){ip_copy(&observed,probe,sizeof(observed));probe_valid=1;}ReleaseMutex(probe_mutex);}
 if(test_command==4)mirror_read();
 /* Capture config 5 differed from the phone's: retarget the lab-owned value once. */
 if(test_command==4&&prepared&&valid&&snapshot.state==IP_FAULT&&snapshot.error==0x2120&&mirror_terminal()&&MH(8)>=5&&MH(8)<=8&&MH(8)!=setup_value&&retargeted!=snapshot.generation){
  retargeted=snapshot.generation;setup_value=MH(8);prepared=lab_setup(0);}
 if(prepared&&armed&&valid&&snapshot.state==IP_DESCRIPTORS&&(test_command==4||(snapshot.ep_in&&snapshot.ep_out))&&scheduled!=snapshot.generation&&(DWORD)(GetTickCount()-snapshot.heartbeat)<2000){
  r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){if(shared->generation==snapshot.generation&&shared->state==IP_DESCRIPTORS&&!shared->command){shared->command=test_command;scheduled=snapshot.generation;}ReleaseMutex(mutex);}
 }
 if(!attempted||oldstate!=(valid?snapshot.state:0xffffffffu)||oldgen!=(valid?snapshot.generation:0)||oldprobe!=probe_valid||(probe_valid&&(oldcalls!=observed.calls||oldreason!=observed.reason)))save_evidence();
 if(!valid&&(DWORD)(GetTickCount()-started)>15000&&prepared)note=probe_valid&&observed.reason!=10?W("Attach rejection captured. Reinsert the flash drive for the report."):W("No attachment yet. Reconnect the unlocked phone once; reports are saved.");
 if(valid&&snapshot.state==IP_DESCRIPTORS&&test_command!=4&&(!snapshot.ep_in||!snapshot.ep_out))note=snapshot.active_config!=3?W("Configuration 3 needs a reconnect. Unplug/reconnect the unlocked iPhone once."):W("Config 3 has no usable mux endpoints. Reinsert the flash drive for the report.");
 if(test_command==4&&valid&&snapshot.state==IP_QT_ENABLING)note=W("Logging in as your PC, then asking for screen capture. Keep the phone unlocked.");
 else if(test_command==4&&valid&&snapshot.state==IP_QT_DONE)note=MH(13)&1?W("Saved. Unplug and reconnect once more to test the smaller screen size."):W("Both sizes tested. Unplug the iPhone and reinsert the flash drive.");
 else if(test_command==4&&valid&&snapshot.state==IP_FAULT&&snapshot.error==0x2120)note=W("Updated the capture setting. Unplug and reconnect the unlocked iPhone once.");
 else if(valid&&(snapshot.state==IP_MUX_READY||snapshot.state==IP_FAULT||snapshot.state==IP_CONFIRMED||snapshot.state==IP_SERVICE_READY))note=snapshot.last_usb_error==0x2001||snapshot.last_usb_error==0x2003?W("Report saved. Reinsert flash drive; reboot before retrying."):snapshot.error==0x2110&&test_command==2?W("Open Azera app, start listener, then reconnect phone. Report saved."):W("Result saved. Unplug the iPhone and reinsert the flash drive.");
 if((DWORD)(GetTickCount()-export_at)>=3000){export_at=GetTickCount();if(revision!=exported)export_usb();}InvalidateRect(window,0,0);
}
static void fill(HANDLE dc,int x,int y,int w,int h,DWORD color){IPRect r={x,y,x+w,y+h};HANDLE b=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);DeleteObject(b);}}
static void card(HANDLE dc,int x,int y,int w,int h,DWORD color){HANDLE b=CreateSolidBrush(color),p=CreatePen(0,2,rgb(72,117,171)),ob,op;if(!b||!p){if(b)DeleteObject(b);if(p)DeleteObject(p);return;}ob=SelectObject(dc,b);op=SelectObject(dc,p);RoundRect(dc,x,y,x+w,y+h,24,24);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);}
static void text(HANDLE dc,LPCWSTR s,int x,int y,int w,int h,int font){IPRect r={x,y,x+w,y+h};HANDLE old=fonts[font]?SelectObject(dc,fonts[font]):0;SetBkMode(dc,1);SetTextColor(dc,rgb(29,61,99));DrawTextW(dc,s,-1,&r,0x10);if(old)SelectObject(dc,old);}
static void cloud(HANDLE dc,int x,int y){HANDLE b=CreateSolidBrush(rgb(239,248,246)),p=CreatePen(0,1,rgb(239,248,246)),ob,op;if(!b||!p){if(b)DeleteObject(b);if(p)DeleteObject(p);return;}ob=SelectObject(dc,b);op=SelectObject(dc,p);Ellipse(dc,x,y+15,x+150,y+60);Ellipse(dc,x+24,y,x+94,y+70);Ellipse(dc,x+70,y+8,x+135,y+65);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);}
static const int bx[4]={30,216,402,588};
static LPCWSTR button_text(unsigned i){return i==0?W("Save / export"):i==1?(armed?W("Pause auto test"):W("Resume test")):i==2?(pending_remove?W("Tap to remove"):W("Remove driver")):W("Close");}
static void paint(HANDLE dc){unsigned i;
 fill(dc,0,0,800,480,rgb(177,204,207));cloud(dc,590,5);cloud(dc,400,409);
 text(dc,W("G Market"),30,12,250,42,0);text(dc,W("iPhone connection"),280,18,420,36,1);
 card(dc,30,66,744,72,rgb(227,255,251));text(dc,stage_text(),48,79,708,48,1);
 card(dc,30,150,744,158,rgb(255,253,230));if(valid&&(snapshot.state==IP_CONFIRMED||snapshot.state==IP_SERVICE_READY)&&snapshot.text_bytes<=IP_TEXT_MAX){decode_text();text(dc,reply_line,48,158,710,142,1);}else{details();text(dc,line,48,158,710,142,2);}
 text(dc,note,38,316,730,57,2);
 for(i=0;i<4;i++){card(dc,bx[i],384,174,70,pressed==(int)i?rgb(184,225,234):rgb(216,243,249));text(dc,button_text(i),bx[i]+10,399,154,45,2);}
 text(dc,saved?W("Automatic reports ON | Reinsert flash drive to collect results"):W("Reports not saved yet - check writable internal folder"),38,456,730,22,2);
}
static void action(unsigned i){if(i!=2)pending_remove=0;
 if(i==0){save_evidence();export_usb();if(exported!=revision)note=saved?W("Saved internally. Reinsert the flash drive for automatic export."):W("Could not save reports. Check the internal folder.");}
 else if(i==1){armed=!armed;note=armed?W("Connection test will run once on a ready attachment."):W("Automatic test paused. A test already running will finish.");}
 else if(i==2){if(!pending_remove){pending_remove=1;armed=0;note=W("Unplug the phone, then tap Remove again. Reboot after removal.");}
  else if(valid&&snapshot.state!=IP_OFFLINE)note=W("Phone still attached. Unplug it before removing the binding.");
  else {removed=lab_setup(1);prepared=0;pending_remove=0;note=removed?W("Removed. Reboot before deleting or replacing the driver files."):W("Removal failed. See setup stage/error.");save_evidence();}}
 else {save_evidence();export_usb();DestroyWindow(window);return;}InvalidateRect(window,0,0);
}
static int proc(HANDLE h,DWORD m,DWORD w,DWORD l){unsigned i;int x=(int16_t)l,y=(int16_t)(l>>16);
 if(m==0xf){uint8_t ps[64] __attribute__((aligned(8)));HANDLE dc=BeginPaint(h,ps);paint(dc);EndPaint(h,ps);return 0;}
 if(m==0x14)return 1;if(m==0x113){refresh();return 0;}
 if(m==0x6&&w){SetWindowPos(h,0,-16,0,0,0,0x41);return 0;}
 if(m==0x201){for(i=0;i<4;i++)if(x>=bx[i]&&x<bx[i]+174&&y>=384&&y<454){pressed=i;SetCapture(h);InvalidateRect(h,0,0);break;}return 0;}
 if(m==0x202){int hit=pressed;pressed=-1;ReleaseCapture();if(hit>=0&&x>=bx[hit]&&x<bx[hit]+174&&y>=384&&y<454)action(hit);else InvalidateRect(h,0,0);return 0;}
 if(m==0x10){action(3);return 0;}if(m==2){KillTimer(h,1);PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);
}
void PhoneDiagnosticEntry(void){IPClass c={0};IPMessage message;HANDLE instance;unsigned i,j;
 singleton=CreateMutexW(0,1,W("AzeraIPhoneLab.UI.v2"));if(!singleton||GetLastError()==183){if(singleton)CloseHandle(singleton);ExitThread(1);return;}
 mutex=CreateMutexW(0,0,IP_LOCK);probe_mutex=CreateMutexW(0,0,IP_PROBE_LOCK);
 mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPStatus),IP_NAME);probe_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPProbe),IP_PROBE_NAME);
 transfer_mutex=CreateMutexW(0,0,IP_TRACE_LOCK);transfer_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPTransferTrace),IP_TRACE_NAME);
 transfers=transfer_mapping?(IPTransferTrace*)MapViewOfFile(transfer_mapping,2,0,0,sizeof(IPTransferTrace)):0;
 shared=mapping?(IPStatus*)MapViewOfFile(mapping,2,0,0,sizeof(IPStatus)):0;probe=probe_mapping?(IPProbe*)MapViewOfFile(probe_mapping,2,0,0,sizeof(IPProbe)):0;
 if(!mutex||!probe_mutex||!shared||!probe||!transfer_mutex||!transfers)goto cleanup;
 instance=GetModuleHandleW(0);for(i=0;i<3;i++){IPFont f={0};LPCWSTR face=W("Comic Sans MS");f.height=-(i==0?32:i==1?26:20);f.weight=i==0?700:400;f.quality=4;for(j=0;face[j];j++)f.face[j]=face[j];fonts[i]=CreateFontIndirectW(&f);}
 c.proc=(void*)proc;c.instance=instance;c.name=W("GMarketIPhoneLabV2");if(!RegisterClassW(&c))goto cleanup;
 window=CreateWindowExW(0,c.name,W("G Market iPhone connection"),0x90000000u,-16,0,800,480,0,0,instance,0);if(!window)goto cleanup;
 started=GetTickCount();read_mode();prepared=lab_setup(0);
 if(test_command==4){mirror_mutex=CreateMutexW(0,0,IP_MIRROR_LOCK);mirror_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPMirror),IP_MIRROR_NAME);
  mirror=mirror_mapping?(IPMirror*)MapViewOfFile(mirror_mapping,2,0,0,sizeof(IPMirror)):0;}
 note=prepared?test_command==4?W("Screen-capture test ready. Uses your PC pairing record. Swap the flash drive for your unlocked iPhone."):W("Config 3 prepared. Swap the flash drive for your unlocked iPhone; testing is automatic."):setup_stage==1?W("Copy IPhoneLab into DiskA3, then open this app from that internal folder."):W("Setup failed. Stage/error is saved for investigation.");
 refresh();if(!SetTimer(window,1,500,0)){note=W("Refresh timer failed. Close and return the setup report.");InvalidateRect(window,0,0);}
 while(GetMessageW(&message,0,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
cleanup:
 for(i=0;i<3;i++)if(fonts[i])DeleteObject(fonts[i]);if(shared)UnmapViewOfFile(shared);if(probe)UnmapViewOfFile(probe);
 if(mapping)CloseHandle(mapping);if(probe_mapping)CloseHandle(probe_mapping);if(mutex)CloseHandle(mutex);if(probe_mutex)CloseHandle(probe_mutex);
 if(mirror)UnmapViewOfFile(mirror);if(mirror_mapping)CloseHandle(mirror_mapping);if(mirror_mutex)CloseHandle(mirror_mutex);
 if(transfers)UnmapViewOfFile(transfers);if(transfer_mapping)CloseHandle(transfer_mapping);if(transfer_mutex)CloseHandle(transfer_mutex);
 ReleaseMutex(singleton);CloseHandle(singleton);ExitThread(0);
}
