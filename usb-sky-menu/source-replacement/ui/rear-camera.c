/* Reverse camera through the factory LibVideo.dll (Media mode only).
 *
 * The factory shows the camera from HGaMedia: LibSystem 0x101c9c sees the
 * E0/95 car-info report with reverse (bit 2) and calls
 * lVideoSetRearviewStatus(2) + lVideoShowRearView(1); LibVideo's worker opens
 * CAM1: and shows a DirectDraw overlay (UpdateOverlay with DDOVER_SHOW 0x400 and
 * no colour key, so it sits above every window). With HGaMedia replaced,
 * G Market loads the same DLL from \DiskA\Application\AV and does the same.
 *
 * While the camera is up G Market paints plain black and ignores touches (the
 * overlay covers the screen); leaving reverse hides the overlay and repaints.
 * Policy (load / show / hide decisions) is in rear-camera-policy.h so it can be
 * tested on the PC. VIDEO-NOTES.md has the LibVideo contract. */
#include "rear-camera-policy.h"
extern void*LoadLibraryW(const unsigned short*);
extern void*GetProcAddressW(void*,const unsigned short*);
typedef int(*GM_CAM_FN1)(int);typedef int(*GM_CAM_FN0)(void);
static GM_CAM_POLICY gm_cam;
static GM_CAM_FN1 gm_cam_init,gm_cam_set_status,gm_cam_show;static GM_CAM_FN0 gm_cam_get_status;
static U32 gm_cam_loads,gm_cam_shows,gm_cam_hides,gm_cam_error;

/* LibVideo's own imports (LibComm, LibBackup, LibMMCodec) live next to it, not on
 * the CE search path: load them by full path first so the loader finds them. */
static int gm_cam_load(void){static const W*deps[]={L("\\DiskA\\Application\\AV\\LibComm.dll"),L("\\DiskA\\Application\\AV\\LibBackup.dll"),L("\\DiskA\\Application\\AV\\LibMMCodec.dll"),0};void*lib;int i;
 for(i=0;deps[i];i++)LoadLibraryW(deps[i]);           /* missing ones simply fail LibVideo's load below */
 lib=LoadLibraryW(L("\\DiskA\\Application\\AV\\LibVideo.dll"));if(!lib){gm_cam_error=1;return 0;}
 gm_cam_init=(GM_CAM_FN1)GetProcAddressW(lib,L("lVideoInit"));gm_cam_set_status=(GM_CAM_FN1)GetProcAddressW(lib,L("lVideoSetRearviewStatus"));
 gm_cam_show=(GM_CAM_FN1)GetProcAddressW(lib,L("lVideoShowRearView"));gm_cam_get_status=(GM_CAM_FN0)GetProcAddressW(lib,L("lVideoGetRearViewStatus"));
 if(!gm_cam_init||!gm_cam_set_status||!gm_cam_show){gm_cam_error=2;return 0;}
 gm_cam_init((int)app);gm_cam_loads++;logline(L("Camera: factory LibVideo.dll loaded and initialised."));return 1;}

/* The load runs on its own thread: LibComm/LibVideo DllMain and lVideoInit have
 * not run on the car outside HGaMedia yet, and if one of them blocks there the
 * UI must keep going (the camera just stays unavailable). 0 idle, 1 loading,
 * 2 loaded, 3 failed. */
static volatile U32 gm_cam_async;
static U32 gm_cam_load_run(void*unused){(void)unused;gm_heartbeat_step_set(0);gm_cam_async=gm_cam_load()?2u:3u;return 0;}
static void gm_cam_poll(U32 now){int act;
 if(gm_cam_async==1)return;                                   /* still loading: the policy waits */
 if(gm_cam_async==3){gm_cam_async=0;gm_cam_failed(&gm_cam,now);logline(L("Camera: LibVideo.dll unavailable; retrying in 30 s."));return;}   /* never show without the DLL */
 act=gm_cam_step(&gm_cam,gm_media_mode&&gm_um_ready(&gm_um),gm_um.reverse_valid,gm_um.reverse,now);
 if((act&GM_CAM_DO_LOAD)&&gm_cam_async!=2){H t;gm_cam_async=1;t=CreateThread(0,0,gm_cam_load_run,0,0,0);
  if(t)CloseHandle(t);else gm_cam_async=3;logline(L("Camera: loading factory LibVideo.dll in the background."));return;}
 if(act&GM_CAM_DO_SHOW){gm_heartbeat_step_set(1);gm_cam_set_status(2);gm_cam_show(1);gm_heartbeat_step_set(0);gm_cam_shows++;logline(L("Camera: reverse - rear view shown."));if(app)InvalidateRect(app,0,0);}
 if(act&GM_CAM_DO_HIDE){gm_heartbeat_step_set(2);gm_cam_show(0);gm_heartbeat_step_set(0);gm_cam_hides++;logline(L("Camera: out of reverse - rear view hidden."));if(app)InvalidateRect(app,0,0);}}

/* Called first in the app window procedure: while the camera is up, paint
 * black under the overlay and swallow touches/keys. */
static int gm_cam_intercept(H h,U32 m){
 if(!gm_cam.showing)return 0;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);if(dc){shape(dc,0,0,0,800,480,0,rgb(0,0,0),rgb(0,0,0),1);EndPaint(h,ps);}return 1;}
 if(m==0x201||m==0x202||m==0x200||m==0x100||m==0x101)return 1;
 return 0;}
