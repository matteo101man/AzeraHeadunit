/* Drives the real standalone app through pen input; never assigns UI state. */
#include "app-control.c"
#include "ce-video-surface.c"
extern H FindWindowW(const W*,const W*);
extern int SendMessageW(H,U32,U32,U32);
extern int SetForegroundWindow(H);
extern H GetForegroundWindow(void);
static H ui_frame_mutex,control_mutex,control_mapping,ui_window,ui_controller;
static CP_APP_SHARED*control_view;static CP_APP_CONTROL control_policy;
static CP_CE_VIDEO_SURFACE ui_capture,ui_page;
static U32 ui_info[32]={0x41465a41,1};
static U32 ui_get(U32 field){return (U32)SendMessageW(ui_controller,0x8401,field,0);}
static void ui_beat(void){if(ui_frame_mutex&&owner.active&&WaitForSingleObject(ui_frame_mutex,0)==0){cp_video_frame_beat(&owner,shared,GetTickCount());ReleaseMutex(ui_frame_mutex);}if(control_view&&WaitForSingleObject(control_mutex,0)==0){cp_app_poll(&control_policy,control_view,GetTickCount());ReleaseMutex(control_mutex);}}
static int ui_wait(U32 field,U32 wanted,U32 ms){U32 at=GetTickCount();while(GetTickCount()-at<ms){ui_beat();if(ui_get(field)==wanted)return 1;Sleep(10);}return 0;}
static int ui_tap(U32 x,U32 y){U32 at=GetTickCount();while(GetForegroundWindow()!=ui_window&&GetTickCount()-at<2000){SetForegroundWindow(ui_window);ui_beat();Sleep(10);}if(GetForegroundWindow()!=ui_window)return 0;SendMessageW(ui_window,0x201,1,(y<<16)|x);SendMessageW(ui_window,0x202,0,(y<<16)|x);return 1;}
static int ui_control_begin(void){control_mutex=CreateMutexW(0,0,CP_APP_LOCK);if(!control_mutex)return 0;control_mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*control_view),CP_APP_MAP);if(!control_mapping)return 0;control_view=MapViewOfFile(control_mapping,2,0,0,sizeof(*control_view));if(!control_view)return 0;if(cp_app_begin(&control_policy,900,GetTickCount()))return 0;cp_app_update(&control_policy,CP_APP_VERIFIED,1,71,0,0,1);ui_beat();ui_info[2]=1;return 1;}
static int ui_begin(void){U32 at=GetTickCount();while(GetTickCount()-at<15000){ui_beat();ui_window=FindWindowW(NW("AzeraMenuAppWindow"),0);ui_controller=FindWindowW(NW("GMarketController-v1"),0);if(ui_window&&ui_controller)break;Sleep(10);}if(!ui_window||!ui_controller)return 0;ui_info[3]=1;
 if(!ui_tap(400,448)||!ui_wait(17,2,3000)||!ui_tap(585,273)||!ui_wait(17,20,3000)||!ui_wait(241,1,5000)||!ui_wait(250,1,5000))return 0;
 ui_info[4]=1;return 1;
}
static int ui_ack(U32 frame){W path[100];U32 ack=frame,at=GetTickCount();H dc;
 while(GetTickCount()-at<10000){ui_beat();if(ui_get(252)==frame&&ui_get(251)==1)break;Sleep(10);}if(ui_get(252)!=frame||ui_get(251)!=1)return 0;
 if(!ui_capture.active&&cp_ce_video_open(&ui_capture,ui_window,600,360))return 0;
 dc=GetDC(ui_window);if(!dc)return 0;
 if(!BitBlt(ui_capture.memory,0,0,600,360,dc,100,60,0x00cc0020)){ReleaseDC(ui_window,dc);return 0;}if(frame==6){if(cp_ce_video_open(&ui_page,ui_window,800,480)||!BitBlt(ui_page.memory,0,0,800,480,dc,0,0,0x00cc0020)||!save(NW("\\DiskB\\app-page.bin"),ui_page.pixels,768000)){ReleaseDC(ui_window,dc);return 0;}ui_info[20]=1;}if(!ReleaseDC(ui_window,dc))return 0;
 filename(path,NW("\\DiskB\\app-viewport-"),frame);if(!save(path,ui_capture.pixels,432000))return 0;
 ui_info[5]++;ui_info[6]+=frame;ui_info[7]=ui_get(254);ui_info[8]=ui_get(255);filename(path,NW("\\DiskB\\ui-frame-ack-"),frame);if(!save(path,&ack,4))return 0;
 /* Leave and return while the same static frame is still live. The worker
  * must drain before a new lifetime starts; no frozen old DIB may survive. */
 if(frame==3){if(!ui_tap(95,448)||!ui_wait(17,0,3000)||!ui_wait(256,1,5000)||ui_get(251))return 0;ui_info[9]=1;
  if(!ui_tap(400,448)||!ui_wait(17,2,3000)||!ui_tap(585,273)||!ui_wait(17,20,3000)||!ui_wait(250,1,5000))return 0;ui_info[10]=1;
 }
 return 1;
}
static void ui_finish(void){U32 i;
 if(ui_window&&ui_controller){if(ui_wait(251,0,5000))ui_info[11]=1;ui_info[12]=ui_get(254);ui_info[13]=ui_get(255);if(ui_tap(95,448)&&ui_wait(17,0,3000)&&ui_wait(256,1,5000))ui_info[14]=1;SendMessageW(ui_window,0x10,0,0);}
 for(i=0;i<100;i++){if(!cp_ce_video_close(&ui_capture))break;Sleep(2);}ui_info[15]=!ui_capture.bitmap&&!ui_capture.memory&&!ui_capture.dc&&!ui_capture.pixels;
 if(control_view&&WaitForSingleObject(control_mutex,0)==0){for(i=0;i<sizeof(*control_view);i++)((volatile uint8_t*)control_view)[i]=0;ReleaseMutex(control_mutex);ui_info[16]=1;}
 cp_app_stop(&control_policy);if(control_view)ui_info[17]=UnmapViewOfFile(control_view)!=0;if(control_mapping)ui_info[18]=CloseHandle(control_mapping)!=0;if(control_mutex)ui_info[19]=CloseHandle(control_mutex)!=0;
 for(i=0;i<100;i++){if(!cp_ce_video_close(&ui_page))break;Sleep(2);}ui_info[21]=!ui_page.bitmap&&!ui_page.memory&&!ui_page.dc&&!ui_page.pixels;save(NW("\\DiskB\\frame-app-info.bin"),ui_info,sizeof ui_info);
}
