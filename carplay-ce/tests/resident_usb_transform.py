"""Native fixture migration; protocol/policy implementations remain production C."""
import re
def migrate_driver(here,expand,pin,helpers):
 path=here/'tests/ce-enrollment-owner-client.c';pin(path);s=path.read_text()
 def change(old,new):
  nonlocal s
  assert s.count(old)==1,old;s=s.replace(old,new)
 change('#include "ce-app-control.c"','#include "service-state.c"\n#include "ce-service-bus.c"')
 change('#include "app-channel.c"','#include "service-receiver.c"')
 change('static CP_APP_CONTROL app_policy;static CP_CE_APP_CONTROL app_publisher;static CP_APP_CHANNEL app_binding;','static CP_SERVICE_BACKEND app_backend;static CP_SERVICE_CHANNEL app_binding;')
 change('if(app_publisher.active){r=cp_ce_app_poll(&app_publisher,&app_policy,now);/* Public command rejection is an acknowledgement, not a USB error. */if(r>CP_APP_NOT_READY)return 0;}', 'if(app_backend.active){r=cp_service_backend_touch(&app_backend,now);if(r!=CP_APP_OK&&r!=CP_APP_BUSY){app_record[15]=r;return 0;}}')
 change('cp_app_channel_bind(&app_binding,&app_policy,&rtsp.protocol,epoch,&setup_cfg)','cp_service_channel_bind(&app_binding,&app_backend,&rtsp.protocol,&setup_cfg)')
 change('/* Fixture peer waits for the independently queued app command on epoch one. */if(epoch==1&&!app_policy.last_sequence)return 0;', '/* Pair was acknowledged before this USB attachment. */')
 old='if(cp_app_channel_sync(&app_binding,pair_store.count,GetTickCount()))return CP_CSM_DEAD;if(rtsp.protocol.enrollment_opened||rtsp.enrollments)enrollment_status[7]=1;app_record[3]=app_policy.attempts;app_record[4]|=1u<<app_policy.state;app_record[5]=app_policy.trusted;app_record[6]=app_policy.last_sequence;app_record[7]=app_policy.last_result;app_record[8]=!app_policy.window_until;'
 change(old,'r=cp_service_channel_sync(&app_binding,pair_store.count,GetTickCount());if(r!=CP_APP_OK&&r!=CP_APP_BUSY){app_record[16]=r;return CP_CSM_DEAD;}if(rtsp.protocol.enrollment_opened||rtsp.enrollments)enrollment_status[7]=1;if(!app_capture(0))return CP_CSM_DEAD;')
 start=s.index('fixture_zero(app_record,sizeof app_record);');end=s.index('\n fixture_zero(&ncm',start)
 s=s[:start]+'''fixture_zero(app_record,sizeof app_record);app_record[0]=0x50415a41;app_record[1]=1;app_record[2]=epoch;
 start=GetTickCount();do{r=cp_service_backend_open(&app_backend,epoch,pair_store.count,GetTickCount());if(r==CP_APP_BUSY){while(cp_service_backend_retire(&app_backend,GetTickCount())==CP_APP_BUSY)Sleep(20);Sleep(20);}}while(r==CP_APP_BUSY&&GetTickCount()-start<3000);if(r||!app_capture(1)){closed[24]=21;goto finish;}'''+s[end:]
 change('r=cp_ce_iap_step(&usb,GetTickCount(),10,1000);','r=cp_service_backend_touch(&app_backend,GetTickCount());if(r!=CP_APP_OK&&r!=CP_APP_BUSY){closed[24]=22;goto finish;}r=cp_ce_iap_step(&usb,GetTickCount(),10,1000);')
 change('read_timeout=30000;','read_timeout=1000;')
 old='app_record[9]=cp_app_channel_stop(&app_binding)==0;while(cp_ce_app_close(&app_publisher))Sleep(20);app_record[10]=!app_publisher.mapping&&!app_publisher.mutex&&!app_publisher.shared;app_record[11]=app_policy.attempts;save_cycle(L("\\\\DiskB\\\\app-policy-"),app_record);'
 change(old,'app_record[9]=cp_service_channel_stop(&app_binding)==0;app_record[11]=app_record[3];')
 anchor='save_cycle(L("\\\\DiskB\\\\receiver-closed-"),closed);'
 change(anchor,'''app_record[12]=closed[14]&&closed[15]&&closed[16]&&closed[17]&&closed[28]&&closed[29];
 while(cp_service_backend_retire(&app_backend,GetTickCount())==CP_APP_BUSY)Sleep(20);app_record[10]=!app_backend.active&&!app_backend.bus.shared&&!app_backend.bus.mapping&&!app_backend.bus.mutex&&!app_backend.channels;save_cycle(L("\\\\DiskB\\\\app-policy-"),app_record);'''+anchor)
 helper='''static int app_capture(U32 initial){U32 r=cp_ce_service_enter(&app_backend.bus,GetTickCount());CP_APP_CONTROL*p;if(r==CP_APP_BUSY)return 1;if(r)return 0;p=&app_backend.bus.shared->policy;
 if(initial){app_record[13]=p->window_until;app_record[14]=p->session;}
 app_record[3]=p->attempts;app_record[4]|=1u<<p->state;app_record[5]=p->trusted;app_record[6]=p->last_sequence;app_record[7]=p->last_result;app_record[8]=!p->window_until;while(cp_ce_service_leave(&app_backend.bus))Sleep(20);return 1;}
'''
 s=s.replace('static int pump(void){',helper+'static int pump(void){',1)
 assert 'app_policy.' not in s and 'app_publisher.' not in s and 'cp_app_channel_' not in s
 return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(here/m[1]),s,flags=re.M).replace('/* @NETWORK_HELPERS@ */',helpers)

def migrate_probe(s,here,expand):
 service='\n'.join(expand(here/n) for n in ['service-state.c','ce-service-bus.c','ce-app-control.c','ce-service-worker.c'])
 position=s.index('void CollectorEntry(void)');s=s[:position]+service+'\n'+expand(here/'tests/ce-resident-usb-probe.c')+'\n'+s[position:]
 old='if(!ui_start())goto finish;';assert s.count(old)==1;s=s.replace(old,'if(!ui_start()||!resident_start())goto finish;')
 pair='if(epoch==1){info[19]=ui_pair();if(!info[19])goto finish;}'
 assert s.count(pair)==1;s=s.replace(pair,'')
 anchor='for(epoch=1;epoch<=3;epoch++){';assert s.count(anchor)==1
 s=s.replace(anchor,anchor+'\n  if(epoch==1){info[19]=ui_pair();if(!info[19]||!resident_snapshot(1))goto finish;}')
 s=s.replace('ui_wait(249,71+epoch,','ui_wait(249,72,')
 s=s.replace('ui_wait(243,4,12000)','ui_wait(243,4,60000)')
 start=s.index('static int ui_disconnected(');end=s.index('static int ui_stop(',start)
 s=s[:start]+'static int ui_disconnected(U32 epoch){if(!ui_wait(243,1,5000)||!ui_value(241)||ui_value(245)!=1)return 0;ui_results[11+epoch]=1;return 1;}\n'+s[end:]
 s=s.replace('ui_stop();write', 'resident_end();write(L("\\\\DiskB\\\\resident-info.bin"),resident_info,sizeof resident_info);ui_stop();write')
 return s
