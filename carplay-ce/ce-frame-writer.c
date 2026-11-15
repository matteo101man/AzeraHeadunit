/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-frame-writer.h"
extern void*CreateMutexW(void*,int,const uint16_t*);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);
extern void*CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void*MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
extern int CloseHandle(void*);
static uint32_t fw_unlock(CP_CE_FRAME_WRITER*c){if(!c->locked)return 0;if(!ReleaseMutex(c->mutex))return CP_FRAME_WAIT;c->locked=0;return 0;}
static uint32_t fw_lock(CP_CE_FRAME_WRITER*c){uint32_t r;if(c->locked)return c->abandoned?CP_FRAME_STALE:0;r=WaitForSingleObject(c->mutex,0);if(!r||r==0x80){c->locked=1;if(r==0x80){c->abandoned=1;c->active=0;c->closing=1;return CP_FRAME_STALE;}return 0;}return CP_FRAME_WAIT;}
uint32_t cp_ce_frame_writer_close(CP_CE_FRAME_WRITER*c){uint32_t r;if(!c)return CP_FRAME_INVALID;c->active=0;c->closing=1;if(c->view&&c->owner.active){r=fw_lock(c);if(r==CP_FRAME_WAIT)return r;cp_video_frame_stop(&c->owner,c->view);}if(fw_unlock(c))return CP_FRAME_WAIT;if(c->view){if(!UnmapViewOfFile(c->view))return CP_FRAME_WAIT;c->view=0;}if(c->mapping){if(!CloseHandle(c->mapping))return CP_FRAME_WAIT;c->mapping=0;}if(c->mutex){if(!CloseHandle(c->mutex))return CP_FRAME_WAIT;c->mutex=0;}c->closing=c->abandoned=c->publishing=0;return 0;}
uint32_t cp_ce_frame_writer_open(CP_CE_FRAME_WRITER*c,uint32_t session,uint32_t epoch,uint32_t revision,const CP_VIDEO_GEOMETRY*g,uint32_t now){uint32_t r=CP_FRAME_WAIT;if(!c||!session||!epoch||!revision||!g)return CP_FRAME_INVALID;if(c->active||c->closing||c->mutex||c->mapping||c->view)return CP_FRAME_WAIT;c->mutex=CreateMutexW(0,0,CP_VIDEO_FRAME_LOCK);if(!c->mutex)goto fail;c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(*c->view),CP_VIDEO_FRAME_MAP);if(!c->mapping)goto fail;c->view=MapViewOfFile(c->mapping,2,0,0,sizeof(*c->view));if(!c->view)goto fail;r=fw_lock(c);if(r)goto fail;r=cp_video_frame_begin(&c->owner,c->view,session,epoch,revision,g,now);if(r)goto fail;if(fw_unlock(c)){c->closing=1;return CP_FRAME_WAIT;}c->active=1;return 0;
fail:cp_ce_frame_writer_close(c);return r;}
uint32_t cp_ce_frame_writer_publish(CP_CE_FRAME_WRITER*c,const uint8_t*p,uint32_t n,uint32_t now){uint32_t r,u;if(!c||!p)return CP_FRAME_INVALID;if(!c->active||c->closing)return CP_FRAME_STALE;if(c->publishing){if(fw_unlock(c))return CP_FRAME_WAIT;c->publishing=0;return 0;}r=fw_lock(c);if(r){if(r!=CP_FRAME_WAIT)fw_unlock(c);return r;}r=cp_video_frame_publish(&c->owner,c->view,p,n,now);if(!r)c->publishing=1;else if(r==CP_FRAME_STALE||r==CP_FRAME_LIMIT){c->active=0;c->closing=1;}u=fw_unlock(c);if(!u)c->publishing=0;return u?u:r;}
uint32_t cp_ce_frame_writer_beat(CP_CE_FRAME_WRITER*c,uint32_t now){uint32_t r,u;if(!c)return CP_FRAME_INVALID;if(!c->active||c->closing)return CP_FRAME_STALE;if(c->publishing)return CP_FRAME_WAIT;r=fw_lock(c);if(r){if(r!=CP_FRAME_WAIT)fw_unlock(c);return r;}r=cp_video_frame_beat(&c->owner,c->view,now);if(r){c->active=0;c->closing=1;}u=fw_unlock(c);return u?u:r;}
