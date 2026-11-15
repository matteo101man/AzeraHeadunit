"""Use the native writer and actual GMarket page in the resident USB test."""
def driver(s,here,expand,pin):
 production='\n'.join(expand(here/n) for n in ['h264-software.h','yuv-rgb565.h','video-frame.c','ce-frame-writer.c'])
 s=s.replace('typedef uint32_t U32;',production+'\ntypedef uint32_t U32;',1)
 helper=here/'tests/ce-usb-main-video-helper.c';pin(helper);anchor='static int screen_pump(void)';assert s.count(anchor)==1;s=s.replace(anchor,helper.read_text()+'\n'+anchor)
 s=s.replace('static int screen_pump(void){','static int screen_pump(void){',1)
 anchor=' if(!usb_service_pump())return 0;';assert s.count(anchor)==1;s=s.replace(anchor,' if(!main_video_beat())return 0;'+anchor)
 anchor='if(!write(path,p,n))return 0;screen_record[6]++;';assert s.count(anchor)==1;s=s.replace(anchor,'if(!write(path,p,n)||!main_video_configure(p,n))return 0;screen_record[6]++;')
 anchor='if(epoch==3&&screen_record[5]==6){';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!main_video_frame(p,n,1))return 0;')
 anchor='if(!write(path,p,n))return 0;}';assert s.count(anchor)==1;s=s.replace(anchor,'if(!write(path,p,n)||!main_video_frame(p,n,0))return 0;}')
 anchor='  if(session.screen.error==CP_SCREEN_CLOSED)';assert s.count(anchor)==1;s=s.replace(anchor,'  if(main_decoder.active&&main_video_record[11]>=6&&(session.screen.error==CP_SCREEN_CLOSED||!session.screen.prepared)){main_video_after_stop();main_video_record[30]=1;}\n'+anchor)
 s=s.replace('static void screen_before_stop(void){','static void screen_before_stop(void){main_video_before_stop();',1).replace('static void screen_after_stop(void){','static void screen_after_stop(void){main_video_after_stop();',1)
 anchor='fixture_zero(session_record,sizeof session_record);';assert s.count(anchor)==1;s=s.replace(anchor,'fixture_zero(main_video_record,sizeof main_video_record);fixture_zero(main_decode_ms,sizeof main_decode_ms);fixture_zero(main_convert_ms,sizeof main_convert_ms);main_video_record[0]=0x4d565a41;main_video_record[1]=1;main_video_record[2]=epoch;'+anchor)
 anchor='save_cycle(L("\\\\DiskB\\\\usb-service-state-"),service_record);';assert s.count(anchor)==1;s=s.replace(anchor,'main_video_record[29]=screen_record[21];save_cycle(L("\\\\DiskB\\\\usb-main-video-state-"),main_video_record);save_cycle(L("\\\\DiskB\\\\usb-main-decode-ms-"),main_decode_ms);save_cycle(L("\\\\DiskB\\\\usb-main-convert-ms-"),main_convert_ms);'+anchor)
 return s

def probe(s,here,expand):
 p=here/'tests/ce-usb-main-video-ui.c';anchor='void CollectorEntry(void)';assert s.count(anchor)==1;s=s.replace(anchor,expand(p)+'\n'+anchor)
 anchor='if(!ui_verified(epoch))goto finish;';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!main_ui_video(epoch))goto finish;')
 anchor='if(!ui_disconnected(epoch))goto finish;';assert s.count(anchor)==1;s=s.replace(anchor,'if(!ui_disconnected(epoch)||!main_ui_detached(epoch))goto finish;')
 return s

def pace_peer(text):
 start=text.index("    stream=packet(struct.pack(");end=text.index("    endpoint_counts['screenFrames']+=6",start)
 text=text[:start]+'''    parts=[packet(struct.pack('>I',len(config)+8)+b'avcC'+config,1)]
    for frame in range(7 if epoch==3 else 6):
     body=(assets/f'frame-{frame%6+1}.expected').read_bytes();h=bytearray(128);struct.pack_into('<I',h,0,len(body)+16);parts.append(bytes(h)+ChaCha20Poly1305(key).encrypt(b'\\0'*4+struct.pack('<Q',frame),body,bytes(h)))
    atomic(f'usb-screen-wire-{epoch}.bin',b''.join(parts));fragment=0
    for number,part in enumerate(parts):
     pos=0
     while pos<len(part):
      n=[1,2,7,511,4093,19][fragment%6];media.sendall(part[pos:pos+n]);pos+=n;fragment+=1
     if 1<=number<=6:
      deadline=time.monotonic()+30
      while not (share/f'usb-main-ack-{epoch}-{number}.bin').exists():
       if endpoint_stop.wait(.01):return
       assert time.monotonic()<deadline
''' +text[end:]
 return text
