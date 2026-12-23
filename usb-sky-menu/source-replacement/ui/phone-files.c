/* Explicitly enabled BLE-bridge inbox. All mailbox/filesystem work is private
 * to one worker. UI gets a copied snapshot; stop waits for the real thread. */
#include "../runtime/phone-bridge/shared/file_transfer.h"
#define W(s) L(s)
#include "../runtime/phone-bridge/ce/mailbox.h"
#undef W
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void* MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern int DeleteFileW(const W*);
extern int MoveFileW(const W*,const W*);
extern int GetDiskFreeSpaceExW(const W*,unsigned long long*,unsigned long long*,unsigned long long*);
typedef struct {U32 link,state,offset,size,result,error,cleanup;char name[65];} GM_FILES_VIEW;
static H gm_files_thread,gm_files_stop,gm_files_guard;
static U32 gm_files_closing,gm_files_cleanup_failed;
static GM_FILES_VIEW gm_files_view,gm_files_published;
typedef struct {H file;W partial[260],final[260];U32 error,cleanup;} GM_FILES_STORE;
static GM_FILES_STORE gm_files_store;
static AFReceiver gm_files_receiver;
static const W*gm_files_root=L("\\DiskA3\\GMarketInbox");
static U32 gm_files_error(void){U32 e=GetLastError();return e?e:21;}
static void gm_files_abort(void*ctx){GM_FILES_STORE*s=(GM_FILES_STORE*)ctx;
 if(s->file!=(H)0xffffffffu){if(!CloseHandle(s->file)){s->cleanup=gm_files_error();return;}s->file=(H)0xffffffffu;}
 if(s->partial[0]){if(!DeleteFileW(s->partial)&&GetLastError()!=2){s->cleanup=gm_files_error();return;}s->partial[0]=0;}
}
static int gm_files_begin(void*ctx,uint32_t id,const char*name,uint32_t size){
 GM_FILES_STORE*s=(GM_FILES_STORE*)ctx;unsigned long long free,total,available;W*end;U32 attr,i;char hex[8];
 if(s->cleanup||s->file!=(H)0xffffffffu)return 0;s->error=0;
 attr=GetFileAttributesW(gm_files_root);
 if(attr==0xffffffffu){
  if(GetLastError()!=2&&GetLastError()!=3){s->error=gm_files_error();return 0;}
  if(!CreateDirectoryW(gm_files_root,0)){s->error=gm_files_error();return 0;}
  attr=GetFileAttributesW(gm_files_root);
 }
 if(attr==0xffffffffu||!(attr&16)||(attr&0x400u)){s->error=5;return 0;}
 if(!GetDiskFreeSpaceExW(gm_files_root,&available,&total,&free)){s->error=gm_files_error();return 0;}
 if(available<(unsigned long long)size+8u*1024u*1024u){s->error=112;return 0;}
 end=controller_copy(s->final,gm_files_root);*end++='\\';for(i=0;name[i];i++)*end++=(W)(unsigned char)name[i];*end=0;
 attr=GetFileAttributesW(s->final);if(attr!=0xffffffffu){s->error=80;return 0;}
 if(GetLastError()!=2&&GetLastError()!=3){s->error=gm_files_error();return 0;}
 end=controller_copy(s->partial,gm_files_root);*end++='\\';af_hex(hex,id);for(i=0;i<8;i++)*end++=(W)hex[i];controller_copy(end,L(".azpart"));
 s->file=CreateFileW(s->partial,0x40000000u,0,0,1,0x80,0);
 if(s->file==(H)0xffffffffu){s->error=gm_files_error();s->partial[0]=0;return 0;}return 1;
}
static int gm_files_write(void*ctx,const uint8_t*bytes,unsigned n){GM_FILES_STORE*s=(GM_FILES_STORE*)ctx;U32 written=0;
 if(s->file==(H)0xffffffffu||!WriteFile(s->file,bytes,n,&written,0)||written!=n){s->error=gm_files_error();return 0;}return 1;
}
static int gm_files_commit(void*ctx){GM_FILES_STORE*s=(GM_FILES_STORE*)ctx;
 if(!FlushFileBuffers(s->file)){s->error=gm_files_error();return 0;}
 if(!CloseHandle(s->file)){s->error=gm_files_error();return 0;}s->file=(H)0xffffffffu;
 if(!MoveFileW(s->partial,s->final)){s->error=gm_files_error();return 0;}s->partial[0]=0;return 1;
}
static void gm_files_publish(U32 link){GM_FILES_VIEW v;U32 i;
 v.link=link;v.state=gm_files_receiver.state;v.offset=gm_files_receiver.offset;v.size=gm_files_receiver.size;
 v.result=gm_files_receiver.result;v.error=gm_files_store.error;v.cleanup=gm_files_store.cleanup;
 for(i=0;i<65;i++)v.name[i]=gm_files_receiver.name[i];
 if(WaitForSingleObject(gm_files_guard,0)==0){gm_files_published=v;ReleaseMutex(gm_files_guard);}
}
static U32 gm_files_run(void*unused){
 H mutex=0,map=0;ABMailbox*m=0;ABAssembler assembler={0};AFOps ops;
 U32 generation=0,epoch=0,link=0,activity=GetTickCount();unsigned pending=0,n=0,i,frames,part,offset;
 char reply[193],message[193];uint8_t frame[20];uint16_t sequence;int complete=0;U32 acquired;
 (void)unused;ab_zero(&gm_files_receiver,sizeof gm_files_receiver);ab_zero(&gm_files_store,sizeof gm_files_store);gm_files_store.file=(H)0xffffffffu;
 ops.context=&gm_files_store;ops.begin=gm_files_begin;ops.write=gm_files_write;ops.commit=gm_files_commit;ops.abort=gm_files_abort;
 mutex=CreateMutexW(0,0,L("AzeraBridgeLab.Lock.v1"));
 map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ABMailbox),L("AzeraBridgeLab.Mail.v1"));
 if(map)m=(ABMailbox*)MapViewOfFile(map,2,0,0,sizeof(ABMailbox));
 if(!mutex||!map||!m){gm_files_store.error=gm_files_error();gm_files_publish(0);goto done;}
 while(WaitForSingleObject(gm_files_stop,100)==258){
  U32 next_generation=generation,next_epoch=epoch,ready=0;complete=0;
  acquired=WaitForSingleObject(mutex,0);
  if(acquired==0||acquired==0x80){
   if(m->magic==AB_MAIL_MAGIC&&m->size==sizeof(*m)){
    next_generation=m->generation;next_epoch=m->phone_epoch;
    ready=m->state==AB_READY&&(U32)(GetTickCount()-m->heartbeat)<2000&&
     m->to_phone.head<AB_QUEUE&&m->from_phone.head<AB_QUEUE&&m->to_phone.count<=AB_QUEUE&&m->from_phone.count<=AB_QUEUE&&
     m->to_phone.has_last<=1&&m->from_phone.has_last<=1;
    if(ready&&next_generation==generation&&next_epoch==epoch){
     if(pending){frames=(pending+7)/8;
      if(m->to_phone.count+frames<=AB_QUEUE){
       sequence=m->to_phone.has_last?(uint16_t)(ab_u16(m->to_phone.last+4)+1):1;offset=0;
       while(offset<pending){part=pending-offset;if(part>8)part=8;
        ab_encode(frame,AB_TEXT,sequence++,(!offset?AB_START:0)|(offset+part==pending?AB_END:0),(const uint8_t*)reply+offset,part);
        if(!ab_push(&m->to_phone,frame)){gm_files_store.error=13;break;}offset+=part;
       }if(offset==pending)pending=0;
      }
     }else for(i=0;i<24;i++){
      if(!ab_peek(&m->from_phone,frame))break;ab_ack(&m->from_phone,ab_u16(frame+4));
      if(ab_assemble(&assembler,frame)==1){n=assembler.used;ab_copy(message,assembler.bytes,n);message[n]=0;complete=1;break;}
     }
    }
   }ReleaseMutex(mutex);
  }else{gm_files_publish(link);continue;}
  if(!ready||next_generation!=generation||next_epoch!=epoch){
   if(link||next_generation!=generation||next_epoch!=epoch){af_disconnect(&gm_files_receiver,&ops);ab_zero(&assembler,sizeof assembler);pending=0;}
   generation=next_generation;epoch=next_epoch;link=ready;gm_files_publish(link);continue;
  }
  link=1;
  if(complete){activity=GetTickCount();
   if(assembler.kind==AB_TEXT&&n>=5&&message[0]=='A'&&message[1]=='Z'&&message[2]=='F'&&message[3]=='1'&&message[4]==' ')
    pending=af_receive(&gm_files_receiver,&ops,1,message,n,reply);
  }
  if(gm_files_receiver.state==AF_RECEIVING&&(U32)(GetTickCount()-activity)>30000){af_disconnect(&gm_files_receiver,&ops);gm_files_store.error=1460;pending=0;}
  gm_files_publish(link);
 }
 af_disconnect(&gm_files_receiver,&ops);gm_files_publish(0);
done:
 if(m&&!UnmapViewOfFile(m))gm_files_store.cleanup=gm_files_error();
 if(map&&!CloseHandle(map))gm_files_store.cleanup=gm_files_error();
 if(mutex&&!CloseHandle(mutex))gm_files_store.cleanup=gm_files_error();
 gm_files_publish(0);return 0;
}
#define GM_FILES_MAX 64
/* ---- Files: read-only browser of the head unit drive (\DiskA3) or the USB
 * stick (\DiskB), folders first; listing runs on its own worker. Receiving
 * from the phone is optional and saves into <drive>\GMarketInbox. ---- */
typedef struct {W path[260];GM_STORAGE_ENTRY e[GM_FILES_MAX];U32 count,error,more;volatile U32 cancel;} GM_FILES_LIST;
static GM_FILES_LIST gm_files_list_job,gm_files_list;static H gm_files_list_thread;
static U32 gm_files_list_at,gm_files_list_page,gm_files_list_valid,gm_files_list_state=0xffffffffu,gm_files_dir_gen=1,gm_files_list_gen;
static W gm_files_dir[260]=L"\\DiskA3";
static int gm_files_on_usb(void){return gm_files_dir[1]=='D'&&gm_files_dir[5]=='B';}
static void gm_files_list_poll(void);
static void gm_files_poll(void){gm_files_list_poll();
 if(gm_files_guard&&WaitForSingleObject(gm_files_guard,0)==0){gm_files_view=gm_files_published;ReleaseMutex(gm_files_guard);}
 if(!gm_files_thread||WaitForSingleObject(gm_files_thread,0)!=0)return;
 if(!CloseHandle(gm_files_thread))return;gm_files_thread=0;
 gm_files_cleanup_failed=gm_files_store.cleanup;
 if(gm_files_stop&&CloseHandle(gm_files_stop))gm_files_stop=0;
 if(gm_files_guard&&CloseHandle(gm_files_guard))gm_files_guard=0;
}
static void gm_files_start(void){
 if(gm_files_thread||gm_files_stop||gm_files_guard||gm_files_closing||gm_files_cleanup_failed)return;
 ab_zero(&gm_files_view,sizeof gm_files_view);ab_zero(&gm_files_published,sizeof gm_files_published);
 gm_files_guard=CreateMutexW(0,0,0);gm_files_stop=CreateEventW(0,1,0,0);
 if(gm_files_guard&&gm_files_stop)gm_files_thread=CreateThread(0,0,gm_files_run,0,0,0);
 if(!gm_files_thread){gm_files_view.error=gm_files_error();
  if(gm_files_stop&&CloseHandle(gm_files_stop))gm_files_stop=0;
  if(gm_files_guard&&CloseHandle(gm_files_guard))gm_files_guard=0;
 }
}
static void gm_files_stop_receiving(void){if(gm_files_stop)gm_event_set(gm_files_stop);}
/* Receiver status line for the unified Files page (file-explorer.c, Phone source). */
static const W*gm_files_status_text(void){int receiving=gm_files_thread!=0;
 return gm_files_view.cleanup?L("Storage cleanup failed. Restart before receiving."):gm_files_view.error?L("Transfer stopped: storage or connection error."):
  gm_files_view.state==AF_RECEIVING?L("Receiving a file..."):gm_files_view.state==AF_COMPLETE?L("File received."):gm_files_view.state==AF_FAILED?L("Transfer cancelled."):
  receiving?(gm_files_view.link?L("Phone connected: send from the app."):L("Waiting for the phone app...")):0;}
static void gm_files_close(void){gm_files_closing=1;gm_files_list_job.cancel=1;gm_files_stop_receiving();}
static int gm_files_drained(void){gm_files_list_poll();return !gm_files_thread&&!gm_files_list_thread;}
static U32 gm_files_list_run(void*arg){GM_FILES_LIST*j=arg;GM_STORAGE_FIND f;H h;U32 dirs=0;j->count=j->error=j->more=0;
 h=FindFirstFileW(j->path,&f);if(h==(H)0xffffffffu){j->error=GetLastError();return 0;}
 do{if(j->cancel)break;if(gm_storage_name(f.name)&&!(f.attr&0x2u)){
   if(j->count>=GM_FILES_MAX){j->more=1;continue;}
   {U32 k,at=j->count++;GM_STORAGE_ENTRY*e;
    if(f.attr&0x10u){for(k=at;k>dirs;k--)j->e[k]=j->e[k-1];at=dirs++;}   /* folders first, in drive order */
    e=&j->e[at];for(k=0;k<259&&f.name[k];k++)e->name[k]=f.name[k];e->name[k]=0;e->attr=f.attr;e->high=f.high;e->low=f.low;}}}while(FindNextFileW(h,&f));
 FindClose(h);return 0;}
static void gm_files_list_poll(void){U32 now=GetTickCount();
 if(gm_files_list_thread){if(WaitForSingleObject(gm_files_list_thread,0)!=0)return;if(!CloseHandle(gm_files_list_thread))return;gm_files_list_thread=0;
  if(!gm_files_list_job.cancel&&gm_files_list_gen==gm_files_dir_gen){gm_files_list=gm_files_list_job;gm_files_list_valid=1;if(gm_files_list_page*8>=gm_files_list.count)gm_files_list_page=0;}}
 if(gm_page!=14||gm_files_closing)return;
 /* Refresh on open, on a new folder, after a transfer finishes, and every 5 s. */
 if(gm_files_list_valid&&gm_files_list_gen==gm_files_dir_gen&&gm_files_list_state==gm_files_view.state&&(U32)(now-gm_files_list_at)<5000)return;
 {U32 k=0;while(gm_files_dir[k]&&k<250){gm_files_list_job.path[k]=gm_files_dir[k];k++;}gm_files_list_job.path[k++]='\\';gm_files_list_job.path[k++]='*';gm_files_list_job.path[k]=0;}
 gm_files_list_job.cancel=0;gm_files_list_gen=gm_files_dir_gen;gm_files_list_state=gm_files_view.state;gm_files_list_at=now;
 gm_files_list_thread=CreateThread(0,0,gm_files_list_run,&gm_files_list_job,0,0);}
static void gm_files_go(const W*dir){U32 k;for(k=0;k<259&&dir[k];k++)gm_files_dir[k]=dir[k];gm_files_dir[k]=0;
 gm_files_dir_gen++;gm_files_list_valid=0;gm_files_list.count=0;gm_files_list_page=0;}
static int gm_files_at_root(void){U32 k,n=0;for(k=1;gm_files_dir[k];k++)if(gm_files_dir[k]=='\\')n++;return n==0;}
static void gm_files_up(void){U32 k,cut=0;W d[260];for(k=1;gm_files_dir[k];k++)if(gm_files_dir[k]=='\\')cut=k;
 if(cut){for(k=0;k<cut;k++)d[k]=gm_files_dir[k];d[cut]=0;gm_files_go(d);}}
static int gm_files_ext(const W*name,const W*list){U32 n=0,dot=0,i;while(name[n]&&n<260){if(name[n]=='.')dot=n;n++;}if(!dot)return 0;
 for(;;){for(i=0;list[i]&&list[i]!=',';i++){W c=name[dot+1+i];if(c>='A'&&c<='Z')c+=32;if(c!=list[i])break;}
  if((!list[i]||list[i]==',')&&!name[dot+1+i])return 1;while(*list&&*list!=',')list++;if(!*list)return 0;list++;}}
static void gm_files_draw(H dc){W text[180],*out;U32 i,first,pages,receiving=gm_files_thread!=0;const W*status;
 /* Top row: which drive, receiving from the phone, and paging. */
 gm_puffy_button(dc,24,62,280,40,1,0);label(dc,gm_files_on_usb()?L("Drive: USB stick"):L("Drive: Head unit"),24,62,280,40,17,rgb(29,61,99),1);
 gm_puffy_button(dc,316,62,280,40,1,receiving);label(dc,receiving?L("Receive from phone: On"):L("Receive from phone: Off"),316,62,280,40,17,rgb(29,61,99),1);
 pages=gm_files_list.count?(gm_files_list.count+7)/8:1;
 if(pages>1){gm_symbol(dc,GM_ICON_PREVIOUS,612,64,36,gm_files_list_page>0);gm_symbol(dc,GM_ICON_NEXT,740,64,36,gm_files_list_page+1<pages);
  out=controller_number(text,(int)gm_files_list_page+1);out=controller_copy(out,L(" / "));controller_number(out,(int)pages);label(dc,text,650,62,88,40,16,rgb(29,61,99),0);}
 status=gm_files_view.cleanup?L("Storage cleanup failed. Restart before receiving."):gm_files_view.error?L("Transfer stopped: storage or connection error."):
  gm_files_view.state==AF_RECEIVING?L("Receiving a file..."):gm_files_view.state==AF_COMPLETE?L("File saved to GMarketInbox."):gm_files_view.state==AF_FAILED?L("Transfer cancelled."):
  receiving?(gm_files_view.link?L("Phone connected. Send a file from the phone app."):L("Waiting for the phone app...")):0;
 if(!gm_files_at_root()){gm_puffy_button(dc,640,104,136,28,1,0);label(dc,L("Up"),640,104,136,28,15,rgb(29,61,99),1);}
 label(dc,status?status:gm_files_dir,24,106,600,22,15,rgb(72,117,171),0);
 if(!gm_files_list.count){const W*msg=!gm_files_list_valid?L("Loading files..."):(gm_files_list.error==0||gm_files_list.error==18)?L("This folder is empty"):
   gm_files_on_usb()?L("No USB stick found"):L("This folder cannot be opened");
  label(dc,msg,60,200,680,40,24,rgb(29,61,99),1);return;}
 first=gm_files_list_page*8;
 for(i=0;i<8&&first+i<gm_files_list.count;i++){GM_STORAGE_ENTRY*e=&gm_files_list.e[first+i];int x=24+(int)(i%4)*188,y=138+(int)(i/4)*134,dir=(e->attr&0x10u)!=0,big;U32 fill,ink;const W*kind;
  if(dir){kind=L("FOLDER");fill=rgb(255,243,196);ink=rgb(176,128,30);}
  else if(gm_files_ext(e->name,L("jpg,jpeg,png,bmp,gif,heic"))){kind=L("PHOTO");fill=rgb(255,231,214);ink=rgb(196,104,52);}
  else if(gm_files_ext(e->name,L("mp3,m4a,aac,wav,wma,flac,lrc"))){kind=L("MUSIC");fill=rgb(226,236,255);ink=rgb(70,100,190);}
  else if(gm_files_ext(e->name,L("mp4,mov,avi,wmv,m4v,mkv"))){kind=L("VIDEO");fill=rgb(240,226,255);ink=rgb(128,82,190);}
  else if(gm_files_ext(e->name,L("pdf,txt,doc,docx,xls,xlsx,ppt,log,xml,ini"))){kind=L("DOC");fill=rgb(222,246,232);ink=rgb(52,140,92);}
  else if(gm_files_ext(e->name,L("exe,dll"))){kind=L("APP");fill=rgb(236,240,244);ink=rgb(100,118,136);}
  else{kind=L("FILE");fill=rgb(236,240,244);ink=rgb(100,118,136);}
  shape(dc,1,x+3,y+4,176,122,20,rgb(190,210,225),rgb(190,210,225),1);shape(dc,1,x,y,176,122,20,fill,ink,2);
  label(dc,kind,x,y+12,176,44,26,ink,1);
  label(dc,e->name,x+8,y+60,160,26,14,rgb(29,61,99),0);
  if(dir)label(dc,L("Tap to open"),x+8,y+88,160,22,13,rgb(100,118,136),0);
  else{big=e->high||e->low>=(10u<<20);out=big?gm_system_info_unsigned(text,(e->high<<12)|(e->low>>20)):gm_system_info_unsigned(text,e->low>>10?e->low>>10:1);
   controller_copy(out,big?L(" MB"):L(" KB"));label(dc,text,x+8,y+88,160,22,13,rgb(100,118,136),0);}
 }
 if(gm_files_list.more&&gm_files_list_page+1==pages)label(dc,L("Only the first 64 items are shown."),24,410,752,20,13,rgb(100,118,136),0);
}
static void gm_files_tap(int x,int y){U32 pages=gm_files_list.count?(gm_files_list.count+7)/8:1;
 if(y>=62&&y<102){
  if(x>=24&&x<304){gm_files_go(gm_files_on_usb()?L("\\DiskA3"):L("\\DiskB"));
   if(!gm_files_thread&&!gm_files_stop&&!gm_files_guard&&!gm_files_cleanup_failed&&!gm_files_closing)
    gm_files_root=gm_files_on_usb()?L("\\DiskB\\GMarketInbox"):L("\\DiskA3\\GMarketInbox");   /* received files follow the drive */
   return;}
  if(x>=316&&x<596){if(gm_files_thread)gm_files_stop_receiving();else gm_files_start();return;}
  if(x>=612&&x<648&&gm_files_list_page>0){gm_files_list_page--;return;}
  if(x>=740&&x<776&&gm_files_list_page+1<pages){gm_files_list_page++;return;}
  return;}
 if(y>=104&&y<132&&x>=640&&x<776&&!gm_files_at_root()){gm_files_up();return;}
 if(y>=138&&y<138+2*134&&x>=24){U32 col=(U32)(x-24)/188,row=(U32)(y-138)/134,idx;
  if(col<4&&(U32)(x-24)%188<176&&(U32)(y-138)%134<122){idx=gm_files_list_page*8+row*4+col;
   if(idx<gm_files_list.count&&(gm_files_list.e[idx].attr&0x10u)){W d[260];if(gm_storage_join(d,gm_files_dir,gm_files_list.e[idx].name))gm_files_go(d);}}}
}
