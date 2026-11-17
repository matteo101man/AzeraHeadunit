/* Reverse camera decisions, separate from CE calls so they can be tested on the PC.
 * gm_cam_step() is called on every UI poll with the current Media state and the
 * latest decoded reverse bit, and returns which LibVideo actions to take. */
#ifndef GM_REAR_CAMERA_POLICY_H
#define GM_REAR_CAMERA_POLICY_H
enum{GM_CAM_DO_LOAD=1,GM_CAM_DO_SHOW=2,GM_CAM_DO_HIDE=4};
typedef struct{int loaded,failed,showing;unsigned retry_at;} GM_CAM_POLICY;
/* media_ready: Media mode registered with UComH (LibComm/LibVideo need it).
 * Loads once when Media becomes ready (so the first reverse is instant); shows
 * on reverse, hides when reverse ends or the Media link goes away. A failed
 * load is retried at most every 30 s. */
static int gm_cam_step(GM_CAM_POLICY*c,int media_ready,int reverse_valid,int reverse,unsigned now){int act=0,want;
 if(media_ready&&!c->loaded&&(!c->failed||(int)(now-c->retry_at)>=0)){c->loaded=1;c->failed=0;act|=GM_CAM_DO_LOAD;}
 want=media_ready&&c->loaded&&reverse_valid&&reverse;
 if(want&&!c->showing){c->showing=1;act|=GM_CAM_DO_SHOW;}
 else if(!want&&c->showing){c->showing=0;act|=GM_CAM_DO_HIDE;}
 return act;}
/* The load failed: forget it, retry in 30 s, never show. */
static void gm_cam_failed(GM_CAM_POLICY*c,unsigned now){c->loaded=0;c->failed=1;c->showing=0;c->retry_at=now+30000u;}
#endif
