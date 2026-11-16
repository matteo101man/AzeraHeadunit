/* Read-only removable storage browser. No raw disk, registry or format writes.
 * One bounded job owns its buffers until WaitForSingleObject reports terminal.
 * CE may stall inside a filesystem call; never reuse its buffers on timeout. */
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} GM_STORAGE_FIND;
extern H FindFirstFileW(const W*,GM_STORAGE_FIND*);
extern int FindNextFileW(H,GM_STORAGE_FIND*);
extern int FindClose(H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern void SetLastError(U32);
typedef struct {W name[260];U32 attr,high,low;} GM_STORAGE_ENTRY;
typedef struct {
 W path[260];GM_STORAGE_ENTRY entries[64];
 U32 count,error,close_error,limited,preview,bytes;
 unsigned char data[64];
 U32 offset;volatile U32 cancel;H find_handle,file_handle;
} GM_STORAGE_JOB;
static GM_STORAGE_JOB gm_storage_job;
static H gm_storage_thread;
static W gm_storage_path[260]=L"\\DiskB";
static U32 gm_storage_closing,gm_storage_ready,gm_storage_page,gm_storage_pending;
static U32 gm_storage_cleanup_error;
static U32 gm_storage_last_error(U32 fallback){U32 error=GetLastError();return error?error:fallback;}
static int gm_storage_name(const W*name){U32 i;
 if(!name[0]||(name[0]=='.'&&(!name[1]||(name[1]=='.'&&!name[2]))))return 0;
 for(i=0;i<260;i++){W c=name[i];if(!c)return 1;
  if(c<32||c=='\\'||c=='/'||c==':'||c=='*'||c=='?')return 0;}
 return 0;
}
static int gm_storage_join(W*out,const W*path,const W*name){U32 i=0,j=0;
 while(i<258&&path[i]){out[i]=path[i];i++;}if(path[i])return 0;
 out[i++]='\\';while(i<259&&name[j])out[i++]=name[j++];
 out[i]=0;return !name[j];
}
static int gm_storage_release(GM_STORAGE_JOB*j){
 if(j->find_handle){if(FindClose(j->find_handle))j->find_handle=0;else j->close_error=gm_storage_last_error(6);}
 if(j->file_handle){if(CloseHandle(j->file_handle))j->file_handle=0;else j->close_error=gm_storage_last_error(6);}
 return !j->find_handle&&!j->file_handle;
}
static U32 gm_storage_run(void*arg){GM_STORAGE_JOB*j=(GM_STORAGE_JOB*)arg;
 H h;GM_STORAGE_FIND f;W pattern[260];U32 seen=0,k,error;
 j->count=j->error=j->close_error=j->limited=j->bytes=0;
 if(!gm_storage_release(j)||j->preview==2)return 0;
 if(j->cancel){j->error=995;return 0;}
 if(j->preview){
  h=CreateFileW(j->path,0x80000000u,1,0,3,0,0);
  if(h==(H)0xffffffffu){j->error=gm_storage_last_error(21);return 0;}
  j->file_handle=h;
  if(!ReadFile(h,j->data,sizeof j->data,&j->bytes,0))j->error=gm_storage_last_error(21);
  if(j->bytes>sizeof j->data){j->bytes=0;j->error=13;}
  if(j->cancel)j->error=995;gm_storage_release(j);return 0;
 }
 if(!gm_storage_join(pattern,j->path,L("*"))){j->error=206;return 0;}
 h=FindFirstFileW(pattern,&f);
 if(h==(H)0xffffffffu){
  error=gm_storage_last_error(21);
  /* CE's original filesystem returns NO_MORE_FILES for an empty directory.
   * Either empty result must still be checked against the current directory. */
  if(error==2||error==18){U32 attr=GetFileAttributesW(j->path);if(attr!=0xffffffffu&&(attr&16))return 0;}
  j->error=error;return 0;
 }
 j->find_handle=h;
 for(;;){
  if(j->cancel){j->error=995;break;}
  if(gm_storage_name(f.name)&&!(f.attr&0x400u)){
   if(seen>=j->offset){GM_STORAGE_ENTRY*e;
    /* One extra eligible entry proves Next exists without overflowing the batch. */
    if(j->count==64){j->limited=1;break;}
    e=&j->entries[j->count++];
    for(k=0;k<260;k++){e->name[k]=f.name[k];if(!f.name[k])break;}
    e->attr=f.attr;e->high=f.high;e->low=f.low;
   }
   if(seen==0xffffffffu){j->error=534;break;}seen++;
  }
  SetLastError(0);
  if(!FindNextFileW(h,&f)){U32 error=GetLastError();if(error!=18)j->error=error?error:13;break;}
 }
 gm_storage_release(j);return 0;
}
static void gm_storage_start(int preview,const W*path){
 if(gm_storage_thread||(gm_storage_closing&&preview!=2))return;
 controller_copy(gm_storage_job.path,path);gm_storage_job.preview=(U32)preview;
 gm_storage_job.cancel=gm_storage_closing;
 gm_storage_ready=0;gm_storage_pending=0;gm_storage_cleanup_error=0;
 gm_storage_thread=CreateThread(0,0,gm_storage_run,&gm_storage_job,0,0);
 if(gm_storage_thread)gm_storage_pending=1;
 else gm_storage_job.error=GetLastError()?GetLastError():8;
}
static void gm_storage_list(U32 offset,U32 page){
 if(gm_storage_thread||gm_storage_closing)return;
 gm_storage_job.offset=offset;gm_storage_page=page;gm_storage_start(0,gm_storage_path);
}
static void gm_storage_open(void){gm_storage_list(0,0);}
static void gm_storage_poll(void){
 if(!gm_storage_thread){if(gm_storage_closing&&(gm_storage_job.find_handle||gm_storage_job.file_handle))gm_storage_start(2,gm_storage_path);return;}
 if(WaitForSingleObject(gm_storage_thread,0)!=0)return;
 if(!CloseHandle(gm_storage_thread)){gm_storage_cleanup_error=GetLastError();return;}
 gm_storage_thread=0;gm_storage_pending=0;
 gm_storage_ready=!gm_storage_job.error&&!gm_storage_job.close_error&&!gm_storage_closing;
 if(gm_storage_ready&&!gm_storage_job.preview&&gm_storage_page*4>=gm_storage_job.count)gm_storage_page=gm_storage_job.count?(gm_storage_job.count-1)/4:0;
}
static void gm_storage_close(void){gm_storage_closing=1;gm_storage_job.cancel=1;}
static int gm_storage_drained(void){return !gm_storage_thread&&!gm_storage_job.find_handle&&!gm_storage_job.file_handle;}
static void gm_storage_draw(H dc){U32 i;W text[100],*out;
 label(dc,gm_storage_path,30,66,730,32,20,rgb(29,61,99),0);
 if(gm_storage_thread){gm_status_badge(dc,GM_ICON_LOADING,L("Reading drive. Other pages remain available."),372,112,56);return;}
 if(!gm_storage_ready){U32 error=gm_storage_job.error?gm_storage_job.error:gm_storage_job.close_error;out=controller_copy(text,L("Drive unavailable. Error "));controller_number(out,(int)error);gm_status_badge(dc,error==21||error==1167?GM_ICON_DISCONNECTED:GM_ICON_UNAVAILABLE,text,372,112,56);}
 else if(gm_storage_job.preview){
  label(dc,L("File preview: first 64 bytes (hex)"),30,104,730,32,20,rgb(29,61,99),0);
  for(i=0;i<4;i++){U32 k;out=text;
   for(k=i*16;k<(i+1)*16&&k<gm_storage_job.bytes;k++){U32 b=gm_storage_job.data[k];*out++=L("0123456789ABCDEF")[b>>4];*out++=L("0123456789ABCDEF")[b&15];*out++=' ';}
   *out=0;label(dc,text,30,140+(int)i*40,730,38,20,rgb(29,61,99),0);
  }
 }else if(!gm_storage_job.count)label(dc,gm_storage_job.offset?L("No entries at this position. Refresh the folder."):L("This folder is empty."),30,110,730,48,20,rgb(29,61,99),0);
 else for(i=0;i<4;i++){U32 index=gm_storage_page*4+i;GM_STORAGE_ENTRY*e;
  if(index>=gm_storage_job.count)break;e=&gm_storage_job.entries[index];
  gm_puffy_button(dc,30,104+(int)i*56,730,48,1,0);
  label(dc,e->name,42,104+(int)i*56,540,48,20,rgb(29,61,99),0);
  if(e->attr&16)controller_copy(text,L("Folder"));
  else if(e->high)controller_copy(text,L(">= 4 GiB"));
  else if(e->low<1024){out=gm_system_info_unsigned(text,e->low);controller_copy(out,L(" bytes"));}
  else{out=gm_system_info_unsigned(text,e->low/1024);controller_copy(out,L(" KiB"));}
  label(dc,text,590,104+(int)i*56,158,48,18,rgb(29,61,99),0);
 }
 for(i=0;i<4;i++){const W*names[]={L("Up / list"),L("Refresh"),L("Previous"),L("Next")};int x=30+(int)i*186;
  gm_puffy_button(dc,x,340,172,48,1,0);gm_action_caption(dc,names[i],x,340,172,48,1);}
 if(gm_storage_ready&&!gm_storage_job.preview&&gm_storage_job.count){
  out=controller_copy(text,L("Entries "));out=gm_system_info_unsigned(out,gm_storage_job.offset+gm_storage_page*4+1);out=controller_copy(out,L(" - "));
  i=(gm_storage_page+1)*4;if(i>gm_storage_job.count)i=gm_storage_job.count;out=gm_system_info_unsigned(out,gm_storage_job.offset+i);
  controller_copy(out,gm_storage_job.limited?L(". More available with Next."):L(". End of folder."));
 }else controller_copy(text,L("Tap a song to play it. Other files show a preview."));
 label(dc,text,30,392,730,28,16,rgb(29,61,99),0);
}
static int gm_storage_tap(int x,int y){U32 i;W path[260];
 if(gm_storage_thread||gm_storage_closing)return 1;
 if(y>=340&&y<388&&x>=30&&x<760){i=(U32)(x-30)/186;if((x-30)%186>=172)return 1;
  if(i==0){if(!gm_storage_job.preview){U32 n=0;while(gm_storage_path[n])n++;while(n>6&&gm_storage_path[n-1]!='\\')n--;if(n>6)gm_storage_path[n-1]=0;}gm_storage_open();}
  if(i==1)gm_storage_open();
  if(i==2&&gm_storage_ready&&!gm_storage_job.preview){if(gm_storage_page)gm_storage_page--;else if(gm_storage_job.offset>=64)gm_storage_list(gm_storage_job.offset-64,15);}
  if(i==3&&gm_storage_ready&&!gm_storage_job.preview){
   if((gm_storage_page+1)*4<gm_storage_job.count)gm_storage_page++;
   else if(gm_storage_job.limited&&gm_storage_job.offset<=0xffffffffu-64)gm_storage_list(gm_storage_job.offset+64,0);
  }
  return 1;
 }
 if(gm_storage_ready&&!gm_storage_job.preview&&x>=30&&x<760&&y>=104&&y<328&&(y-104)%56<48){
  i=gm_storage_page*4+(U32)(y-104)/56;if(i>=gm_storage_job.count)return 1;
  if(gm_storage_join(path,gm_storage_path,gm_storage_job.entries[i].name)){
   if(gm_storage_job.entries[i].attr&16){controller_copy(gm_storage_path,path);gm_storage_open();}
   else if(gm_music_is_audio(gm_storage_job.entries[i].name))gm_music_play(path);
   else if(!gm_lyrics_select(path))gm_storage_start(1,path);
  }
 }
 return 1;
}
