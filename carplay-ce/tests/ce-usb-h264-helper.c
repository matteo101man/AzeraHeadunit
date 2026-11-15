/* Real CE USB decoder/display consumer; seventh native picture held on unplug. */
typedef int32_t (*USB_VIDEO_PROC)(H,U32,U32,int32_t);
typedef struct {U32 style;USB_VIDEO_PROC proc;int32_t ce,we;H instance,icon,cursor,brush;const W*menu,*name;} USB_VIDEO_CLASS;
extern H GetModuleHandleW(const W*);
extern uint16_t RegisterClassW(const USB_VIDEO_CLASS*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int32_t,int32_t,int32_t,int32_t,H,H,H,void*);
extern int32_t DefWindowProcW(H,U32,U32,int32_t);
extern int SetForegroundWindow(H);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern int DestroyWindow(H);
extern int UnregisterClassW(const W*,H);
static CP_H264_SOFTWARE usb_video_decoder;static CP_CE_VIDEO_SURFACE usb_video_surface,usb_video_readback;
static uint8_t usb_video_pool[4*1024*1024] __attribute__((aligned(16))),usb_video_scratch[1024*1024] __attribute__((aligned(16)));
static H usb_video_window,usb_video_instance;static U32 usb_video_record[32],usb_video_decode_ms[32],usb_video_render_ms[32],usb_video_registered;
static int32_t usb_video_proc(H h,U32 m,U32 w,int32_t l){return DefWindowProcW(h,m,w,l);}
static U32 usb_video_configure(const uint8_t*p,U32 n){USB_VIDEO_CLASS wc={0};if(usb_video_decoder.active||usb_video_window)return 0;if(cp_h264_begin(&usb_video_decoder,epoch,usb_video_pool,sizeof usb_video_pool,usb_video_scratch,sizeof usb_video_scratch,800,480))return 0;usb_video_record[3]=1;if(cp_h264_config(&usb_video_decoder,epoch,p,n))return 0;usb_video_record[4]=1;
 usb_video_instance=GetModuleHandleW(0);wc.proc=usb_video_proc;wc.instance=usb_video_instance;wc.name=L("AzeraUSBVideoLab");if(!RegisterClassW(&wc))return 0;usb_video_registered=1;usb_video_window=CreateWindowExW(8,wc.name,L("Azera USB video"),0x90000000u,0,0,800,480,0,0,usb_video_instance,0);if(!usb_video_window)return 0;usb_video_record[5]=1;SetForegroundWindow(usb_video_window);SetWindowPos(usb_video_window,(H)0xffffffffu,0,0,800,480,0);return cp_ce_video_open(&usb_video_surface,usb_video_window,800,480)==0;
}
static U32 usb_video_frame(const uint8_t*p,U32 n,U32 hold){U32 i=usb_video_record[6],r,pass,bytes,token,start;const uint8_t*picture;W path[100];if(hold&&usb_video_record[8])return usb_video_decoder.ready&&usb_video_decoder.picture;if(i>=7||cp_h264_submit(&usb_video_decoder,epoch,p,n))return 0;start=GetTickCount();
 for(pass=0;pass<300;pass++){r=cp_h264_step(&usb_video_decoder,epoch,GetTickCount());if(r>1)return 0;if(cp_h264_output(&usb_video_decoder,epoch,&picture,&bytes,&token,GetTickCount())==0)break;}if(pass==300||bytes!=576000)return 0;usb_video_decode_ms[i]=GetTickCount()-start;usb_video_record[6]++;usb_video_record[7]+=bytes;
 if(hold){usb_video_record[8]=1;usb_video_record[9]=usb_video_decoder.ready;usb_video_record[10]=usb_video_decoder.token;screen_name(path,L("\\DiskB\\usb-native-held-"),0);if(!write(path,picture,bytes))return 0;return 1;}
 start=GetTickCount();if(cp_ce_video_present(&usb_video_surface,picture,bytes,usb_video_decoder.full_range,usb_video_decoder.matrix))return 0;usb_video_render_ms[i]=GetTickCount()-start;screen_name(path,L("\\DiskB\\usb-native-decoded-"),i+1);if(!write(path,picture,bytes)||cp_h264_consume(&usb_video_decoder,epoch,token,GetTickCount()))return 0;
 for(pass=0;usb_video_decoder.pending&&pass<300;pass++)if(cp_h264_step(&usb_video_decoder,epoch,GetTickCount())>1)return 0;if(usb_video_decoder.pending)return 0;
 if(usb_video_record[6]==6){screen_name(path,L("\\DiskB\\usb-native-rgb565-"),0);if(!write(path,usb_video_surface.pixels,768000)||cp_ce_video_open(&usb_video_readback,usb_video_window,800,480)||!BitBlt(usb_video_readback.memory,0,0,800,480,usb_video_surface.dc,0,0,0x00cc0020))return 0;usb_video_record[11]=1;usb_video_record[12]=1;for(pass=0;pass<768000;pass++)if(usb_video_readback.pixels[pass]!=usb_video_surface.pixels[pass]){usb_video_record[12]=0;break;}screen_name(path,L("\\DiskB\\usb-native-display-"),0);if(!write(path,usb_video_readback.pixels,768000))return 0;}
 return 1;
}
static void usb_video_before_stop(void){usb_video_record[31]=usb_video_decoder.ready&&session.screen.stream.protocol.ready&&rtsp.active&&session.timing.clock.synced;usb_video_record[13]=usb_video_decoder.active;usb_video_record[14]=usb_video_decoder.ready;usb_video_record[15]=usb_video_surface.frames;usb_video_record[16]=usb_video_decoder.peak;usb_video_record[17]=usb_video_decoder.next_token;usb_video_record[18]=sizeof usb_video_decoder;usb_video_record[19]=sizeof usb_video_surface;usb_video_record[20]=usb_video_decoder.error;usb_video_record[21]=usb_video_decoder.allocator_fault;usb_video_record[22]=usb_video_decoder.allocation_errors;}
static void usb_video_after_stop(void){U32 i;cp_h264_stop(&usb_video_decoder);usb_video_record[23]=store_erased(usb_video_pool,sizeof usb_video_pool)&&store_erased(usb_video_scratch,sizeof usb_video_scratch)&&!usb_video_decoder.active&&!usb_video_decoder.decoder&&!usb_video_decoder.picture;
 for(i=0;i<100;i++){if(!cp_ce_video_close(&usb_video_readback))break;Sleep(2);}usb_video_record[24]=!usb_video_readback.bitmap&&!usb_video_readback.memory&&!usb_video_readback.dc&&!usb_video_readback.pixels&&!usb_video_readback.closing;
 for(i=0;i<100;i++){if(!cp_ce_video_close(&usb_video_surface))break;Sleep(2);}usb_video_record[25]=!usb_video_surface.bitmap&&!usb_video_surface.memory&&!usb_video_surface.dc&&!usb_video_surface.pixels&&!usb_video_surface.closing;
 if(usb_video_window){usb_video_record[26]=DestroyWindow(usb_video_window)!=0;if(usb_video_record[26])usb_video_window=0;}if(usb_video_registered){usb_video_record[27]=UnregisterClassW(L("AzeraUSBVideoLab"),usb_video_instance)!=0;if(usb_video_record[27])usb_video_registered=0;}usb_video_record[28]=!usb_video_window&&!usb_video_registered;
}
