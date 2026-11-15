"""Compose actual main-window touch with paired USB event transport."""
def driver(s,here,expand,pin):
 prod='\n'.join(expand(here/n) for n in ['hid-touch.c','touch-input.c','projection-input.c','projection-input-owner.c'])
 s=s.replace('typedef uint32_t U32;',prod+'\nstatic int main_touch_pump(void);static int main_touch_complete(void);static void main_touch_finish(void);static uint32_t main_touch_reply(uint32_t,uint32_t);\ntypedef uint32_t U32;',1)
 helper=here/'tests/ce-usb-main-touch-helper.c';pin(helper);anchor='static int screen_pump(void)';assert s.count(anchor)==1;s=s.replace(anchor,helper.read_text()+'\n'+anchor)
 s=s.replace('seq-(epoch-1)*2','seq-(epoch-1)*8').replace('seq!=(epoch-1)*2+1','seq!=(epoch-1)*8+1').replace('seq!=(epoch-1)*2+2','seq!=(epoch-1)*8+2').replace('if(seq!=7)return 0;','if(seq!=26)return 0;')
 anchor='if(e!=epoch||response_count>=2||ordinal<1||ordinal>2){';assert s.count(anchor)==1
 s=s.replace(anchor,'if(e==epoch&&ordinal>=3){if(!main_touch_reply(seq,status))service_record[23]=3;return;}'+anchor)
 anchor=' if(event_service.active){if(!service_queued)';assert s.count(anchor)==1;s=s.replace(anchor,' if(event_service.active&&!main_touch_pump())return 0;'+anchor)
 s=s.replace('service_queued==2&&request_count==2&&response_count==2&&screen_record[5]==6','service_queued==2&&request_count==2&&response_count==2&&screen_record[5]==6&&main_touch_complete()')
 s=s.replace('event_service.committed==3&&event_service.inflight==1','event_service.committed==10&&event_service.inflight==1')
 s=s.replace('static void main_video_after_stop(void){','static void main_video_after_stop(void){main_touch_finish();',1)
 anchor='fixture_zero(main_video_record,sizeof main_video_record);';assert s.count(anchor)==1;s=s.replace(anchor,'fixture_zero(main_input_record,sizeof main_input_record);main_input_ack_mask=0;main_input_record[0]=0x48545a41;main_input_record[1]=1;main_input_record[2]=epoch;'+anchor)
 anchor='save_cycle(L("\\\\DiskB\\\\usb-main-video-state-"),main_video_record);';assert s.count(anchor)==1;s=s.replace(anchor,'main_input_record[25]=screen_record[21];save_cycle(L("\\\\DiskB\\\\usb-main-input-state-"),main_input_record);'+anchor)
 s=s.replace('r=cp_session_setup_step(&session,GetTickCount());','main_capture_deadlines();r=cp_session_setup_step(&session,GetTickCount());')
 s=s.replace('if(!cp_ce_owner_stopped(owned))closed[24]=500+r;', 'if(!cp_ce_owner_stopped(owned)){main_touch_debug(r);closed[24]=500+r;}')
 return s
def probe(s,here,expand):
 anchor='static int main_ui_video(U32 e)';assert s.count(anchor)==1;s=s.replace(anchor,expand(here/'tests/ce-usb-main-touch-ui.c')+'\n'+anchor)
 anchor='  main_ui_name(path,L("\\\\DiskB\\\\usb-main-ack-"),e,i);';assert s.count(anchor)==1;s=s.replace(anchor,'  if(!main_pen_stage(e,i))return 0;'+anchor)
 anchor='if(!ui_disconnected(epoch)||!main_ui_detached(epoch))';assert s.count(anchor)==1;s=s.replace(anchor,'if(!ui_disconnected(epoch)||!main_ui_detached(epoch)||!main_pen_detached(epoch))')
 return s
def peer(text):
 # Called after event-service and main-video composition. Only one reader of
 # event_plain exists at a time: initial requests, touch thread, final command.
 anchor="   media=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);";assert text.count(anchor)==1
 insert='''   touch_errors=[]
   def touch_phone():
    try:
     for ordinal in range(1,8 if epoch==3 else 7):
      plain=event_plain();assert plain==(share/f'usb-touch-command-{epoch}-{ordinal}.expected').read_bytes()
      ack=(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes();wire=event_record(ack,ordinal+3);atomic(f'usb-touch-phone-reply-{epoch}-{ordinal}.wire',wire);event.sendall(wire);atomic(f'usb-touch-phone-ack-{epoch}-{ordinal}.bin',struct.pack('<I',(epoch-1)*8+2+ordinal))
    except Exception as exc:touch_errors.append(repr(exc));atomic(f'usb-touch-error-{epoch}.txt',repr(exc).encode())
   touch_thread=threading.Thread(target=touch_phone);touch_thread.start()
'''
 text=text.replace(anchor,insert+anchor)
 anchor="    endpoint_counts['screenFrames']+=6";assert text.count(anchor)==1;text=text.replace(anchor,"    touch_thread.join(timeout=5);assert not touch_thread.is_alive() and not touch_errors\n"+anchor)
 text=text.replace("plain=ChaCha20Poly1305(event_write_key).decrypt", "atomic(f'usb-event-observed-{epoch}-{output_nonce+1}.wire',h+body);plain=ChaCha20Poly1305(event_write_key).decrypt")
 text=text.replace("held=event_record((share/'usb-event-request-3.bin').read_bytes()[:21],4);","held=event_record((share/'usb-event-request-3.bin').read_bytes()[:21],11);")
 return text
