#include "video-frame.c"
#include "ce-frame-reader.c"
CP_VIDEO_FRAME_OWNER owner;CP_VIDEO_FRAME_SHARED mapping;CP_CE_FRAME_READER reader;CP_VIDEO_FRAME_META view;
CP_VIDEO_GEOMETRY geometry={800,480,80,48,640,384};uint8_t input[768000],output[768000];
uint32_t now=1000,session=900,epoch=71,revision=1,previous,capacity=768000,input_bytes=768000,lock_result,release_ok=1,unmap_ok=1,close_ok=1,create_ok=1,map_ok=1,meta[32],locks,releases,unmaps,closes;
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;return create_ok?(void*)1:0;}
uint32_t WaitForSingleObject(void*p,uint32_t ms){(void)p;if(ms)return 0xffffffffu;locks++;return lock_result;}
int ReleaseMutex(void*p){(void)p;releases++;return release_ok;}
void*CreateFileMappingW(void*a,void*b,uint32_t c,uint32_t d,uint32_t e,const uint16_t*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return create_ok?(void*)2:0;}
void*MapViewOfFile(void*a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){(void)a;(void)b;(void)c;(void)d;(void)e;return map_ok?&mapping:0;}
int UnmapViewOfFile(void*p){(void)p;unmaps++;return unmap_ok;}
int CloseHandle(void*p){(void)p;closes++;return close_ok;}
uint32_t Run(uint32_t op){uint32_t i;switch(op){
case 0:cp_video_frame_stop(&owner,&mapping);for(i=0;i<sizeof mapping;i++)((uint8_t*)&mapping)[i]=0;for(i=0;i<sizeof reader;i++)((uint8_t*)&reader)[i]=0;owner.sequence=0;now=1000;session=900;epoch=71;revision=1;previous=0;capacity=768000;input_bytes=768000;geometry=(CP_VIDEO_GEOMETRY){800,480,80,48,640,384};lock_result=locks=releases=unmaps=closes=0;release_ok=unmap_ok=close_ok=create_ok=map_ok=1;return 0;
case 1:return cp_video_frame_begin(&owner,&mapping,session,epoch,revision,&geometry,now);
case 2:return cp_video_frame_publish(&owner,&mapping,input,input_bytes,now);
case 3:return cp_video_frame_beat(&owner,&mapping,now);
case 4:return cp_video_frame_read(&mapping,session,epoch,revision,previous,output,capacity,&view,now);
case 5:return cp_video_frame_valid(&mapping,now);
case 6:cp_video_frame_stop(&owner,&mapping);return 0;
case 7:return cp_ce_frame_open(&reader,session,epoch,revision,now);
case 8:return cp_ce_frame_read(&reader,output,capacity,&view,now);
case 9:return cp_ce_frame_close(&reader);
case 10:meta[0]=owner.active;meta[1]=owner.sequence;meta[2]=mapping.meta.ready;meta[3]=mapping.meta.sequence;meta[4]=mapping.meta.heartbeat;meta[5]=reader.active;meta[6]=reader.closing;meta[7]=reader.locked;meta[8]=reader.abandoned;meta[9]=reader.view!=0;meta[10]=reader.mapping!=0;meta[11]=reader.mutex!=0;meta[12]=reader.sequence;meta[13]=sizeof mapping;meta[14]=sizeof view;meta[15]=sizeof owner;meta[16]=sizeof reader;meta[17]=unmaps;meta[18]=closes;meta[19]=locks;meta[20]=releases;return 0;
case 11:for(i=0;i<sizeof mapping;i++)if(((uint8_t*)&mapping)[i])return 0;return !owner.active&&!owner.session&&!owner.epoch&&!owner.revision;
case 12:owner.sequence=mapping.meta.sequence=0xffffffffu;return 0;
}return 99;}
