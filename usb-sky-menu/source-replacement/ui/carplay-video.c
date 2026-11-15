/* One persistent frame worker per visible receiver lifetime. UI owns all GDI objects.
 * No decoder, file, USB, crypto or shared-frame mapping calls on the UI thread. */
#include "../runtime/carplay/video-frame.c"
#include "../runtime/carplay/ce-frame-reader.c"
extern H CreateDIBSection(H,const void*,U32,void**,H,U32);
extern int StretchBlt(H,int,int,int,int,H,int,int,int,int,U32);
typedef struct {
 H lock;U32 session,epoch;volatile U32 stop;
 CP_CE_FRAME_READER reader;CP_VIDEO_FRAME_META meta;
 U32 valid,validated_at;unsigned char pixels[768000] __attribute__((aligned(4)));
} GM_CARPLAY_VIDEO;
static GM_CARPLAY_VIDEO gm_carplay_video;
static CP_VIDEO_FRAME_META gm_carplay_video_present;static U32 gm_carplay_video_validated;
static unsigned char gm_carplay_video_scratch[768000] __attribute__((aligned(4)));
static H gm_carplay_video_thread,gm_carplay_video_dc,gm_carplay_video_bitmap,gm_carplay_video_old;
static unsigned char*gm_carplay_video_pixels;
static U32 gm_carplay_video_width,gm_carplay_video_height,gm_carplay_video_selected,gm_carplay_video_locked;
static U32 gm_carplay_video_sequence,gm_carplay_video_revision,gm_carplay_video_at,gm_carplay_video_starts,gm_carplay_video_frames,gm_carplay_video_presented;
static void gm_carplay_video_zero(void*p,U32 n){volatile unsigned char*b=p;while(n--)*b++=0;}
static void gm_carplay_video_copy(void*d,const void*s,U32 n){U32 i;for(i=0;i<n/4;i++)((U32*)d)[i]=((const U32*)s)[i];}
static int gm_carplay_video_worker_lock(void){U32 r;for(;;){r=WaitForSingleObject(gm_carplay_video.lock,20);if(!r)return 1;if(r==0x80){gm_carplay_video.stop=1;return 1;}Sleep(2);}}
static void gm_carplay_video_worker_unlock(void){while(!ReleaseMutex(gm_carplay_video.lock))Sleep(20);}
static U32 gm_carplay_video_run(void*unused){CP_VIDEO_FRAME_META meta;U32 r,now;(void)unused;
 while(!gm_carplay_video.stop){
  now=GetTickCount();
  if(!gm_carplay_video.reader.active){
   r=cp_ce_frame_open(&gm_carplay_video.reader,gm_carplay_video.session,gm_carplay_video.epoch,0,now);
   if(r){if(gm_carplay_video.reader.closing)cp_ce_frame_close(&gm_carplay_video.reader);Sleep(100);continue;}
  }
  r=cp_ce_frame_read(&gm_carplay_video.reader,gm_carplay_video_scratch,sizeof gm_carplay_video_scratch,&meta,now);
  if(r!=CP_FRAME_OK&&r!=CP_FRAME_WAIT)break;
  gm_carplay_video_worker_lock();
  if(!gm_carplay_video.stop){
   if(!r){gm_carplay_video_copy(gm_carplay_video.pixels,gm_carplay_video_scratch,meta.pixel_bytes);gm_carplay_video.meta=meta;gm_carplay_video.valid=1;}
   gm_carplay_video.validated_at=gm_carplay_video.reader.validated_at;
  }
  gm_carplay_video_worker_unlock();Sleep(20);
 }
 gm_carplay_video_worker_lock();gm_carplay_video.valid=0;gm_carplay_video.validated_at=0;
 gm_carplay_video_zero(gm_carplay_video.pixels,sizeof gm_carplay_video.pixels);gm_carplay_video_zero(&gm_carplay_video.meta,sizeof gm_carplay_video.meta);gm_carplay_video_worker_unlock();
 while(cp_ce_frame_close(&gm_carplay_video.reader))Sleep(20);
 gm_carplay_video_zero(gm_carplay_video_scratch,sizeof gm_carplay_video_scratch);return 0;
}
/* Retryable UI-thread GDI cleanup. Retain each object on failure. */
static int gm_carplay_video_surface_close(void){
 gm_carplay_video_presented=0;gm_carplay_video_validated=0;gm_carplay_video_zero(&gm_carplay_video_present,sizeof gm_carplay_video_present);
 if(gm_carplay_video_selected){if(!SelectObject(gm_carplay_video_dc,gm_carplay_video_old))return 0;gm_carplay_video_selected=0;gm_carplay_video_old=0;}
 if(gm_carplay_video_pixels)gm_carplay_video_zero(gm_carplay_video_pixels,gm_carplay_video_width*gm_carplay_video_height*2);
 if(gm_carplay_video_bitmap){if(!DeleteObject(gm_carplay_video_bitmap))return 0;gm_carplay_video_bitmap=0;gm_carplay_video_pixels=0;}
 if(gm_carplay_video_dc){if(!DeleteDC(gm_carplay_video_dc))return 0;gm_carplay_video_dc=0;}
 gm_carplay_video_width=gm_carplay_video_height=gm_carplay_video_sequence=gm_carplay_video_revision=0;return 1;
}
static int gm_carplay_video_surface_open(H dc,U32 w,U32 h){U32 info[13]={40,w,0,1|(16u<<16),3,w*h*2,0,0,0,0,0xf800,0x7e0,0x1f};
 if(gm_carplay_video_dc||gm_carplay_video_bitmap||!w||!h||w>800||h>480)return 0;
 info[2]=0-h;gm_carplay_video_width=w;gm_carplay_video_height=h;
 gm_carplay_video_dc=CreateCompatibleDC(dc);if(!gm_carplay_video_dc)goto failed;
 gm_carplay_video_bitmap=CreateDIBSection(dc,info,0,(void**)&gm_carplay_video_pixels,0,0);if(!gm_carplay_video_bitmap||!gm_carplay_video_pixels)goto failed;
 gm_carplay_video_old=SelectObject(gm_carplay_video_dc,gm_carplay_video_bitmap);if(!gm_carplay_video_old)goto failed;
 gm_carplay_video_selected=1;return 1;
failed:gm_carplay_video_surface_close();return 0;
}
static int gm_carplay_video_unlock(void){if(!gm_carplay_video_locked)return 1;if(!ReleaseMutex(gm_carplay_video.lock))return 0;gm_carplay_video_locked=0;return 1;}
static int gm_carplay_video_lock(void){U32 r;if(!gm_carplay_video_unlock())return 0;r=WaitForSingleObject(gm_carplay_video.lock,0);if(r==0||r==0x80){gm_carplay_video_locked=1;if(r==0x80){gm_carplay_video.stop=1;gm_carplay_video_unlock();return 0;}return 1;}return 0;}
static int gm_carplay_video_wanted(void){return gm_carplay_visible&&!gm_carplay_closing&&gm_carplay_ready()&&gm_carplay_view.state==CP_APP_VERIFIED&&gm_carplay_view.usb_epoch;}
static void gm_carplay_video_stop(void){gm_carplay_video.stop=1;gm_carplay_video_surface_close();}
static void gm_carplay_video_poll(void){U32 exit=259;int wanted=gm_carplay_video_wanted();
 if(!gm_carplay_video_unlock())return;
 if(!wanted||(gm_carplay_video_thread&&(gm_carplay_video.session!=gm_carplay_view.session||gm_carplay_video.epoch!=gm_carplay_view.usb_epoch)))gm_carplay_video_stop();
 if(gm_carplay_video_thread&&GetExitCodeThread(gm_carplay_video_thread,&exit)&&exit!=259&&WaitForSingleObject(gm_carplay_video_thread,0)==0){
  if(!CloseHandle(gm_carplay_video_thread))return;gm_carplay_video_thread=0;gm_carplay_video_at=GetTickCount();gm_carplay_video_surface_close();
 }
 if(!gm_carplay_video_thread&&gm_carplay_video.lock){if(!CloseHandle(gm_carplay_video.lock))return;gm_carplay_video.lock=0;}
 if(!wanted||gm_carplay_video_thread||gm_carplay_video.lock||gm_carplay_video_dc||gm_carplay_video_bitmap||(U32)(GetTickCount()-gm_carplay_video_at)<250)return;
 gm_carplay_video.session=gm_carplay_view.session;gm_carplay_video.epoch=gm_carplay_view.usb_epoch;gm_carplay_video.stop=0;
 gm_carplay_video.lock=CreateMutexW(0,0,0);if(!gm_carplay_video.lock)return;
 gm_carplay_video_thread=CreateThread(0,0,gm_carplay_video_run,0,0,0);if(gm_carplay_video_thread)gm_carplay_video_starts++;
}
static int gm_carplay_video_drained(void){return !gm_carplay_video_thread&&!gm_carplay_video.lock&&!gm_carplay_video_dc&&!gm_carplay_video_bitmap&&!gm_carplay_video_locked;}
static int gm_carplay_video_current(U32 now){CP_VIDEO_FRAME_META*m=&gm_carplay_video.meta;
 return gm_carplay_video.valid&&!gm_carplay_video.stop&&now-gm_carplay_video.validated_at<1500&&m->session==gm_carplay_view.session&&m->epoch==gm_carplay_view.usb_epoch&&m->top>=60&&m->left>=0&&m->view_width<=800&&m->left==(int32_t)((800-m->view_width)/2)&&m->view_height<=364&&m->top+m->view_height<=424;
}
/* A contended handoff may reuse the UI-owned image only within its existing
 * validated lease. It cannot extend freshness or change the input identity. */
static int gm_carplay_video_cached_draw(H dc){CP_VIDEO_FRAME_META*m=&gm_carplay_video_present;
 if(!gm_carplay_video_wanted()||!gm_carplay_video_thread||gm_carplay_video.stop||gm_carplay_video_locked||!gm_carplay_video_selected||!gm_carplay_video_pixels||GetTickCount()-gm_carplay_video_validated>=1500||m->session!=gm_carplay_view.session||m->epoch!=gm_carplay_view.usb_epoch||m->revision!=gm_carplay_video_revision||m->sequence!=gm_carplay_video_sequence)return 0;
 if(!StretchBlt(dc,m->left,m->top,m->view_width,m->view_height,gm_carplay_video_dc,0,0,m->width,m->height,0x00cc0020))return 0;gm_carplay_video_presented=1;return 1;
}
static int gm_carplay_video_draw(H dc){CP_VIDEO_FRAME_META meta;U32 validated=0;int valid;
 gm_carplay_video_presented=0;
 if(!gm_carplay_video_wanted()||!gm_carplay_video_thread||!gm_carplay_video.lock||gm_carplay_video.stop)return 0;
 if(!gm_carplay_video_lock())return gm_carplay_video_cached_draw(dc);
 valid=gm_carplay_video_current(GetTickCount());meta=gm_carplay_video.meta;
 if(!gm_carplay_video_unlock())return 0;
 if(!valid){gm_carplay_video_surface_close();return 0;}
 if(gm_carplay_video_width!=meta.width||gm_carplay_video_height!=meta.height){if(!gm_carplay_video_surface_close())return 0;if(!gm_carplay_video_surface_open(dc,meta.width,meta.height))return 0;}
 if(!gm_carplay_video_selected||!gm_carplay_video_pixels)return 0;if(!gm_carplay_video_lock())return gm_carplay_video_cached_draw(dc);
 valid=gm_carplay_video_current(GetTickCount())&&gm_carplay_video.meta.width==meta.width&&gm_carplay_video.meta.height==meta.height;
 if(valid){meta=gm_carplay_video.meta;validated=gm_carplay_video.validated_at;if(meta.sequence!=gm_carplay_video_sequence||meta.revision!=gm_carplay_video_revision){gm_carplay_video_copy(gm_carplay_video_pixels,gm_carplay_video.pixels,meta.pixel_bytes);gm_carplay_video_sequence=meta.sequence;gm_carplay_video_revision=meta.revision;gm_carplay_video_frames++;}}
 if(!gm_carplay_video_unlock()||!valid)return 0;
 if(!StretchBlt(dc,meta.left,meta.top,meta.view_width,meta.view_height,gm_carplay_video_dc,0,0,meta.width,meta.height,0x00cc0020))return 0;
 gm_carplay_video_present=meta;gm_carplay_video_validated=validated;gm_carplay_video_presented=1;return 1;
}
