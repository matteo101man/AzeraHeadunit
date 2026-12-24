/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "agent.h"
#include "channel.h"
extern void* GetDC(void*);
extern int ReleaseDC(void*,void*);
extern void* CreateCompatibleDC(void*);
extern void* CreateDIBSection(void*,const void*,uint32_t,void**,void*,uint32_t);
extern void* SelectObject(void*,void*);
extern int DeleteObject(void*);
extern int DeleteDC(void*);
extern int BitBlt(void*,int,int,int,int,void*,int,int,uint32_t);
extern int GetSystemMetrics(int);
extern void mouse_event(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
extern void keybd_event(uint8_t,uint8_t,uint32_t,uint32_t);
extern int CreateProcessW(const uint16_t*,const uint16_t*,void*,void*,int,uint32_t,void*,const uint16_t*,void*,void*);
extern int CloseHandle(void*);
extern uint32_t GetLastError(void);
typedef struct {void*process,*thread;uint32_t pid,tid;} PC_PROCINFO;
typedef struct {uint32_t size;int32_t width,height;uint16_t planes,bits;uint32_t compression,bytes;int32_t x,y;uint32_t used,important,masks[3];} PC_BITMAP;
static uint32_t pa_get(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void pa_put(uint8_t*p,uint32_t n){uint32_t i;for(i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
static void pa_copy(void*d,const void*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)((uint8_t*)d)[i]=((const uint8_t*)s)[i];}
static const uint16_t*pa_path(const uint8_t*p,uint32_t n){uint32_t i;if(n<4||n>480||(n&1)||p[n-1]||p[n-2])return 0;for(i=0;i<n-2;i+=2)if(!p[i]&&!p[i+1])return 0;return (const uint16_t*)p;}
static void pa_release(AZPC_AGENT*a){uint32_t i;for(i=0;i<256;i++)if(a->keys[i]){keybd_event((uint8_t)i,0,2,0);a->keys[i]=0;}if(a->buttons&1)mouse_event(4,0,0,0,0);if(a->buttons&2)mouse_event(16,0,0,0,0);a->buttons=0;}
uint32_t azpc_agent_close(AZPC_AGENT*a){uint32_t i;if(!a)return AZPC_INVALID;pa_release(a);a->frame=0;
 if(a->selected){if(!SelectObject(a->memory,a->previous))return AZPC_IO;a->selected=0;a->previous=0;}
 if(a->pixels)for(i=0;i<a->width*a->height*2;i++)a->pixels[i]=0;
 if(a->bitmap){if(!DeleteObject(a->bitmap))return AZPC_IO;a->bitmap=0;a->pixels=0;}
 if(a->memory){if(!DeleteDC(a->memory))return AZPC_IO;a->memory=0;}
 if(a->dc){if(!ReleaseDC(0,a->dc))return AZPC_IO;a->dc=0;}a->width=a->height=0;return azpc_files_close(&a->files);
}
static uint32_t pa_capture(AZPC_AGENT*a){PC_BITMAP b={0};int w=GetSystemMetrics(0),h=GetSystemMetrics(1);a->frame=0;
 if(w<=1||h<=1||w>800||h>480||(w&1))return AZPC_LIMIT;
 if(a->bitmap&&(a->width!=(uint32_t)w||a->height!=(uint32_t)h))return AZPC_BUSY;
 a->width=(uint32_t)w;a->height=(uint32_t)h;
 if(!a->bitmap){b.size=40;b.width=w;b.height=-h;b.planes=1;b.bits=16;b.compression=3;b.bytes=w*h*2;b.masks[0]=0xf800;b.masks[1]=0x7e0;b.masks[2]=31;
  if(!a->dc)a->dc=GetDC(0);if(!a->dc)return AZPC_IO;if(!a->memory)a->memory=CreateCompatibleDC(a->dc);if(!a->memory)return AZPC_IO;
  a->bitmap=CreateDIBSection(a->dc,&b,0,(void**)&a->pixels,0,0);if(!a->bitmap||!a->pixels)return AZPC_IO;
  a->previous=SelectObject(a->memory,a->bitmap);if(!a->previous)return AZPC_IO;a->selected=1;
 }
 if(!a->selected||!BitBlt(a->memory,0,0,w,h,a->dc,0,0,0x00cc0020))return AZPC_IO;a->frame=1;return 0;
}
uint32_t azpc_dispatch(AZPC_AGENT*a,const uint8_t*in,uint32_t n,uint8_t*out,uint32_t*bytes){uint32_t op,id,status=AZPC_INVALID,extra=0,x,y,k,flags,cap,got=0;const uint16_t*path=0;static AZPC_LIST list;
 if(bytes)*bytes=0;if(!a||!in||!out||!bytes||n<8||n>AZPC_FRAME_MAX)return 1;op=pa_get(in);id=pa_get(in+4);if(!id||op&0x80000000u)return 1;
 pa_put(out,op|0x80000000u);pa_put(out+4,id);pa_put(out+8,AZPC_INVALID);pa_put(out+12,0);
 switch(op){
 case AZPC_LIST_DIR:if(n<16||!(path=pa_path(in+12,n-12)))break;status=azpc_files_list(&a->files,path,pa_get(in+8),&list);if(!status){extra=8+list.count*sizeof(AZPC_ENTRY);pa_copy(out+16,&list,extra);}break;
 case AZPC_READ:if(n<24||!(path=pa_path(in+20,n-20)))break;cap=pa_get(in+16);if(!cap||cap>AZPC_FRAME_MAX-16)break;status=azpc_files_read(&a->files,path,(uint64_t)pa_get(in+8)|((uint64_t)pa_get(in+12)<<32),out+16,cap,&got);if(!status)extra=got;break;
 case AZPC_BEGIN:if(n<24||!(path=pa_path(in+20,n-20)))break;status=azpc_upload_begin(&a->files,path,(uint64_t)pa_get(in+8)|((uint64_t)pa_get(in+12)<<32),pa_get(in+16));break;
 case AZPC_WRITE:if(n<12)break;status=azpc_upload_write(&a->files,pa_get(in+8),in+12,n-12);break;
 case AZPC_COMMIT:if(n==12)status=azpc_upload_commit(&a->files,pa_get(in+8));break;
 case AZPC_CANCEL:if(n==8)status=azpc_files_close(&a->files);break;
 case AZPC_CAPTURE:if(n!=8)break;status=pa_capture(a);if(!status){pa_put(out+16,a->width);pa_put(out+20,a->height);pa_put(out+24,a->width*a->height*2);extra=12;}break;
 case AZPC_PIXELS:if(n!=16||!a->frame)break;x=pa_get(in+8);cap=pa_get(in+12);y=a->width*a->height*2;if(x>y||!cap||cap>AZPC_FRAME_MAX-16)break;if(cap>y-x)cap=y-x;pa_copy(out+16,a->pixels+x,cap);extra=cap;status=0;break;
 case AZPC_INPUT:if(n!=24)break;k=pa_get(in+8);flags=pa_get(in+12);x=pa_get(in+16);y=pa_get(in+20);
  if(k==1){if(flags>4||!a->width||x>=a->width||y>=a->height)break;mouse_event(0x8001u,x*65535/(a->width-1),y*65535/(a->height-1),0,0);
   if(flags==1&&!(a->buttons&1)){mouse_event(2,0,0,0,0);a->buttons|=1;}if(flags==2&&a->buttons&1){mouse_event(4,0,0,0,0);a->buttons&=~1u;}
   if(flags==3&&!(a->buttons&2)){mouse_event(8,0,0,0,0);a->buttons|=2;}if(flags==4&&a->buttons&2){mouse_event(16,0,0,0,0);a->buttons&=~2u;}status=0;
  }else if(k==2&&flags<=1&&x>0&&x<256&&y==0){if(flags&&!a->keys[x]){keybd_event((uint8_t)x,0,0,0);a->keys[x]=1;}if(!flags&&a->keys[x]){keybd_event((uint8_t)x,0,2,0);a->keys[x]=0;}status=0;}break;
 case AZPC_RELEASE:if(n==8){pa_release(a);status=0;}break;
 case AZPC_CLOSE:if(n==8)status=azpc_agent_close(a);break;
 case AZPC_EXEC:if(n>=16){uint32_t alen=pa_get(in+8),rlen;const uint16_t*app=0,*arg=0;PC_PROCINFO pi={0};
  if(alen>n-12)break;app=pa_path(in+12,alen);if(!app)break;rlen=n-12-alen;
  if(rlen){arg=pa_path(in+12+alen,rlen);if(!arg)break;}
  if(CreateProcessW(app,arg,0,0,0,0,0,0,0,&pi)){
   if(pi.process)CloseHandle(pi.process);if(pi.thread)CloseHandle(pi.thread);
   pa_put(out+16,pi.pid);pa_put(out+20,pi.tid);extra=8;status=0;
  }else{status=AZPC_IO;a->files.os_error=GetLastError();}
 }break;
 default:break;
 }pa_put(out+8,status);if(status==AZPC_IO)pa_put(out+12,a->files.os_error?a->files.os_error:GetLastError());*bytes=16+extra;return 0;
}
