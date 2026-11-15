"""Extend the real resident USB owner with native decode and display."""
def driver(s,here,expand,pin):
 production=expand(here/'h264-software.h')+'\n'+expand(here/'ce-video-surface.c');s=s.replace('typedef uint32_t U32;',production+'\ntypedef uint32_t U32;',1)
 helper=here/'tests/ce-usb-h264-helper.c';pin(helper);anchor='static int screen_pump(void)';assert s.count(anchor)==1;s=s.replace(anchor,helper.read_text()+'\n'+anchor)
 anchor='if(!write(path,p,n))return 0;screen_record[6]++;';assert s.count(anchor)==1;s=s.replace(anchor,'if(!write(path,p,n)||!usb_video_configure(p,n))return 0;screen_record[6]++;')
 anchor='if(epoch==3&&screen_record[5]==6){';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!usb_video_frame(p,n,1))return 0;')
 anchor='if(!write(path,p,n))return 0;}';assert s.count(anchor)==1;s=s.replace(anchor,'if(!write(path,p,n)||!usb_video_frame(p,n,0))return 0;}')
 anchor='  if(session.screen.error==CP_SCREEN_CLOSED)';assert s.count(anchor)==1;s=s.replace(anchor,'  if(usb_video_decoder.active&&usb_video_record[6]>=6&&(session.screen.error==CP_SCREEN_CLOSED||!session.screen.prepared)){usb_video_after_stop();usb_video_record[30]=1;}\n'+anchor)
 s=s.replace('static void screen_before_stop(void){','static void screen_before_stop(void){usb_video_before_stop();',1).replace('static void screen_after_stop(void){','static void screen_after_stop(void){usb_video_after_stop();',1)
 anchor='fixture_zero(session_record,sizeof session_record);';assert s.count(anchor)==1;s=s.replace(anchor,'fixture_zero(usb_video_record,sizeof usb_video_record);fixture_zero(usb_video_decode_ms,sizeof usb_video_decode_ms);fixture_zero(usb_video_render_ms,sizeof usb_video_render_ms);usb_video_record[0]=0x56555a41;usb_video_record[1]=1;usb_video_record[2]=epoch;'+anchor)
 anchor='save_cycle(L("\\\\DiskB\\\\usb-service-state-"),service_record);';assert s.count(anchor)==1;s=s.replace(anchor,'usb_video_record[29]=screen_record[21];save_cycle(L("\\\\DiskB\\\\usb-video-state-"),usb_video_record);save_cycle(L("\\\\DiskB\\\\usb-video-decode-ms-"),usb_video_decode_ms);save_cycle(L("\\\\DiskB\\\\usb-video-render-ms-"),usb_video_render_ms);'+anchor)
 return s
