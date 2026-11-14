/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private native CE probe. USB function table below is an explicit fixture.
 * No USB driver registration, native HCD access or phone session. */
#include "ce-io.c"
#include "ntb.c"
typedef uint16_t IOW;
#define IW(s) ((const IOW*)L##s)
extern uint32_t GetFileAttributesW(const IOW*);
extern CPIO_HANDLE CreateFileW(const IOW*,uint32_t,uint32_t,void*,uint32_t,uint32_t,CPIO_HANDLE);
extern int WriteFile(CPIO_HANDLE,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(CPIO_HANDLE);
extern int CloseHandle(CPIO_HANDLE);
extern void ExitThread(uint32_t);
static CP_CE_IO io;
static CP_CE_FUNCS fixture;
static uint32_t mode,pending,in_open,out_open,aborted,last_count,wire_ok=1,writes,nonempty,zlps,alt_seen;
static uint8_t frame[1514],block[1600],received[1700];static uint32_t block_size;
static volatile uint32_t results[24]={0x4f495a41u,1};
static CP_NTB_VIEW view;
static const uint8_t ep_in[7]={7,5,0x85,2,0,2,0},ep_out[7]={7,5,4,2,0,2,0};
static CPIO_HANDLE fake_open(CPIO_HANDLE dev,const void*descriptor){const uint8_t*d=descriptor;if(dev!=(CPIO_HANDLE)11||pending)wire_ok=0;
 if(d[2]==0x85){in_open=1;return (CPIO_HANDLE)101;}if(d[2]==4){out_open=1;return (CPIO_HANDLE)102;}wire_ok=0;return 0;}
static int32_t fake_closepipe(CPIO_HANDLE h){if(pending)wire_ok=0;if(h==(CPIO_HANDLE)101){in_open=0;return 1;}if(h==(CPIO_HANDLE)102){out_open=0;return 1;}wire_ok=0;return 0;}
static CPIO_HANDLE fake_bulk(CPIO_HANDLE pipe,void*cb,void*ctx,uint32_t flags,uint32_t n,void*buffer,uint32_t physical){uint32_t i;
 if(pending||cb||ctx||physical)wire_ok=0;pending=1;aborted=0;
 if(pipe==(CPIO_HANDLE)101){if(flags!=0x380||buffer!=io.rx||!in_open)wire_ok=0;last_count=block_size<n?block_size:n;io_copy(buffer,block,last_count);}
 else if(pipe==(CPIO_HANDLE)102){if(flags!=0x100||buffer!=io.tx||!out_open)wire_ok=0;writes++;last_count=n;
  if(n){nonempty++;for(i=0;i<n;i++)if(((uint8_t*)buffer)[i]!=(uint8_t)i)wire_ok=0;}else zlps++;
  if(mode==4&&last_count)last_count--;
 }else wire_ok=0;return (CPIO_HANDLE)401;
}
static CPIO_HANDLE fake_control(CPIO_HANDLE dev,void*cb,void*ctx,uint32_t flags,const CPIO_REQUEST*r,void*buffer,uint32_t physical){
 if(pending||dev!=(CPIO_HANDLE)11||cb||ctx||flags!=0x180||physical||r!=&io.request||buffer!=io.control||r->type!=0xc0||r->request!=0x52||r->value||r->index!=4||r->length!=1)wire_ok=0;
 pending=1;aborted=0;last_count=1;((uint8_t*)buffer)[0]=0;return (CPIO_HANDLE)401;
}
static CPIO_HANDLE fake_alt(CPIO_HANDLE dev,void*cb,void*ctx,uint32_t flags,uint8_t number,uint8_t alt){
 if(pending||dev!=(CPIO_HANDLE)11||cb||ctx||flags!=0x100||number!=3||alt!=1)wire_ok=0;
 alt_seen++;pending=1;aborted=0;last_count=0;return (CPIO_HANDLE)401;
}
static int32_t fake_complete(CPIO_HANDLE h){if(h!=(CPIO_HANDLE)401||!pending)wire_ok=0;return mode==2?0:mode==1?aborted:1;}
static int32_t fake_status(CPIO_HANDLE h,uint32_t*n,uint32_t*error){if(h!=(CPIO_HANDLE)401||!pending)wire_ok=0;*n=last_count;*error=0;return 1;}
static int32_t fake_abort(CPIO_HANDLE h,uint32_t flags){if(h!=(CPIO_HANDLE)401||!pending||flags!=0x100)wire_ok=0;aborted=1;return 1;}
static int32_t fake_close(CPIO_HANDLE h){if(h!=(CPIO_HANDLE)401||!pending)wire_ok=0;if(mode==3)return 0;pending=0;return 1;}
static uint32_t untouched(void){uint32_t i;for(i=0;i<sizeof received;i++)if(received[i]!=0xa5)return 0;return 1;}
static void blank(void){uint32_t i;for(i=0;i<sizeof received;i++)received[i]=0xa5;}
static uint32_t start(uint32_t epoch){return cp_ceio_bind(&io,(CPIO_HANDLE)11,&fixture,epoch)==0&&cp_ceio_open(&io,ep_in,ep_out)==0;}
static void finish(void){CPIO_HANDLE f;uint32_t i,n,snapshot[24];IOW text[128];const IOW*prefix=IW("\xfeffnative CE IO complete - ");const char*notice=cp_ntb_legal_notice();
 for(i=0;i<24;i++)snapshot[i]=results[i];
 f=CreateFileW(IW("\\DiskB\\io-info.bin"),0x40000000u,0,0,2,0x80,0);if(f==(CPIO_HANDLE)(uintptr_t)0xffffffffu)return;
 if(!WriteFile(f,snapshot,sizeof snapshot,&n,0)||n!=sizeof snapshot||!FlushFileBuffers(f)){CloseHandle(f);return;}CloseHandle(f);
 i=0;while(*prefix)text[i++]=*prefix++;while(*notice&&i<127)text[i++]=(IOW)(uint8_t)*notice++;
 f=CreateFileW(IW("\\DiskB\\io-result.txt"),0x40000000u,0,0,2,0x80,0);if(f==(CPIO_HANDLE)(uintptr_t)0xffffffffu)return;
 WriteFile(f,text,i*2,&n,0);FlushFileBuffers(f);CloseHandle(f);
}
void CollectorEntry(void){uint32_t i,n,r,reply;
 if(GetFileAttributesW(IW("\\DiskB\\AZERA-IO-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 fixture.bytes=sizeof fixture;fixture.fn[13]=(void*)fake_control;fixture.fn[15]=(void*)fake_alt;fixture.fn[22]=(void*)fake_open;fixture.fn[25]=(void*)fake_closepipe;fixture.fn[28]=(void*)fake_bulk;fixture.fn[31]=(void*)fake_complete;fixture.fn[32]=(void*)fake_status;fixture.fn[34]=(void*)fake_abort;fixture.fn[35]=(void*)fake_close;
 for(i=0;i<sizeof frame;i++)frame[i]=(uint8_t)i;
 results[2]=cp_ceio_bind(&io,(CPIO_HANDLE)11,&fixture,1)==0&&cp_ceio_expose_carplay(&io,1000,&reply)==0&&reply==0;
 results[3]=cp_ceio_set_alt(&io,3,1,1000)==0&&alt_seen==1;
 results[4]=cp_ceio_open(&io,ep_in,ep_out)==0;
 results[5]=cp_ceio_write(&io,frame,512,1000)==0&&writes==2&&nonempty==1&&zlps==1;
 r=cp_ntb_build(frame,sizeof frame,42,block,sizeof block,&block_size);blank();
 results[6]=!r&&cp_ceio_read(&io,received,sizeof received,1000,&n)==0&&n==block_size&&cp_ntb_parse(received,n,&view)==0&&view.count==1&&view.sequence==42&&view.length[0]==sizeof frame;
 /* Compare the whole borrowed Ethernet frame, not only parser counters. */
 if(results[6])for(i=0;i<sizeof frame;i++)if(received[view.offset[0]+i]!=frame[i])results[6]=0;
 cp_ceio_cancel(&io);blank();results[7]=cp_ceio_read(&io,received,sizeof received,1000,&n)==CPIO_CANCELLED&&n==0&&untouched()&&cp_ceio_close(&io)==0;
 mode=1;if(!start(2))goto done;blank();r=cp_ceio_read(&io,received,sizeof received,10,&n);results[18]=r;results[19]=n;results[20]=untouched();results[21]=io.error;results[22]=pending;results[23]=mode;
 results[8]=r==CPIO_TIMEOUT&&n==0&&untouched();if(cp_ceio_close(&io))goto done;
 mode=2;if(!start(3))goto done;blank();r=cp_ceio_read(&io,received,sizeof received,10,&n);
 results[9]=r==CPIO_RETAINED&&n==0&&untouched()&&cp_ceio_bind(&io,(CPIO_HANDLE)12,&fixture,4)==CPIO_RETAINED&&cp_ceio_close(&io)==CPIO_RETAINED;
 mode=0;results[10]=cp_ceio_reap(&io)==0&&!pending&&!in_open&&!out_open;
 if(!start(4))goto done;mode=3;blank();results[11]=cp_ceio_read(&io,received,sizeof received,1000,&n)==CPIO_RETAINED&&n==0&&untouched();
 mode=0;results[12]=cp_ceio_close(&io)==0&&cp_ceio_bind(&io,(CPIO_HANDLE)11,&fixture,4)==CPIO_INVALID;
 if(!start(5))goto done;mode=4;writes=zlps=0;results[13]=cp_ceio_write(&io,frame,512,1000)==CPIO_IO&&writes==1&&zlps==0&&cp_ceio_close(&io)==0;
 mode=2;if(cp_ceio_bind(&io,(CPIO_HANDLE)11,&fixture,6))goto done;
 results[14]=cp_ceio_expose_carplay(&io,10,&reply)==CPIO_RETAINED&&reply==0xffffffffu;
 mode=0;results[15]=cp_ceio_close(&io)==0&&!pending&&!in_open&&!out_open;
done:
 results[16]=wire_ok;results[17]=sizeof io;finish();ExitThread(0);
}
