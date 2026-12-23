/* Head unit file explorer (Settings > Files): browse every drive from the CE
 * root, and copy, move or delete files and folders. Listing and file
 * operations run on one worker thread; the UI thread only reads the result
 * after the worker has finished, so a stalled USB drive never freezes paint.
 * Copy/Move put the selection on a clipboard; "Paste here" runs it into the
 * folder being viewed. Delete needs a second tap to confirm. */
extern int CopyFileW(const W*,const W*,int);
extern int CreateDirectoryW(const W*,void*);
extern int RemoveDirectoryW(const W*);
extern int DeleteFileW(const W*);
extern int MoveFileW(const W*,const W*);
extern int SetFileAttributesW(const W*,U32);
#define GM_FX_MAX 256
#define GM_FX_ROWS 6
typedef struct {W name[96];U32 attr,high,low;} GM_FX_ENTRY;
enum {GM_FX_LIST=1,GM_FX_COPY=2,GM_FX_MOVE=3,GM_FX_DELETE=4};
typedef struct {
 U32 op;W path[260],src[260],dst[260];
 GM_FX_ENTRY entries[GM_FX_MAX];U32 count,limited;
 U32 error,done_files,failed;volatile U32 cancel;
} GM_FX_JOB;
static GM_FX_JOB gm_fx_job;static H gm_fx_thread;
static W gm_fx_path[260];                     /* "" = root of the CE file system */
static GM_FX_ENTRY gm_fx_entries[GM_FX_MAX];static U32 gm_fx_count,gm_fx_limited;
static int gm_fx_selected=-1,gm_fx_top;static U32 gm_fx_confirm_until,gm_fx_closing;
static W gm_fx_clip[260];static U32 gm_fx_clip_move,gm_fx_clip_dir;
static W gm_fx_message[120];static U32 gm_fx_busy_op;
/* 1.9.9: one Files page for every source (Settings > Files and Phone > Files).
 * Tapping the path bar switches source; the Copy/Move clipboard stays while you
 * switch, so a file copied on one source can be pasted on another.
 * Phone = files the phone app sends over the BLE bridge (phone-files.c receiver,
 * started while this source is shown); the phone's own storage is not browsable. */
enum{GM_FX_SRC_ALL,GM_FX_SRC_USB,GM_FX_SRC_PHONE,GM_FX_SRCS};
static int gm_fx_source;
static const W*gm_fx_src_root(int s){return s==GM_FX_SRC_USB?L("\\DiskB"):s==GM_FX_SRC_PHONE?L("\\DiskA3\\GMarketInbox"):L("");}
static const W*gm_fx_src_name(int s){return s==GM_FX_SRC_USB?L("USB flash drive"):s==GM_FX_SRC_PHONE?L("Phone (received files)"):L("Head unit (all drives)");}
static void gm_files_start(void);static void gm_files_stop_receiving(void);static const W*gm_files_status_text(void);   /* phone-files.c */
static int gm_fx_at_root(void){const W*r=gm_fx_src_root(gm_fx_source);U32 i=0;while(r[i]&&gm_fx_path[i]==r[i])i++;return !r[i]&&!gm_fx_path[i];}

/* ---- worker (no UI state) ---- */
static int gm_fx_join(W*out,const W*dir,const W*name){U32 i=0,j=0;
 while(i<258&&dir[i]){out[i]=dir[i];i++;}if(dir[i])return 0;
 out[i++]='\\';while(i<259&&name[j])out[i++]=name[j++];out[i]=0;return !name[j];}
static int gm_fx_dots(const W*n){return n[0]=='.'&&(!n[1]||(n[1]=='.'&&!n[2]));}
static int gm_fx_lower(W c){return c>='A'&&c<='Z'?c+32:c;}
static int gm_fx_before(const GM_FX_ENTRY*a,const GM_FX_ENTRY*b){U32 i;int da=(a->attr&16)!=0,db=(b->attr&16)!=0;
 if(da!=db)return da;for(i=0;i<96;i++){int x=gm_fx_lower(a->name[i]),y=gm_fx_lower(b->name[i]);if(x!=y)return x<y;if(!x)break;}return 0;}
static void gm_fx_list(GM_FX_JOB*j){GM_STORAGE_FIND f;W pattern[260];H h;U32 i,k;
 j->count=j->limited=0;
 if(!gm_fx_join(pattern,j->path,L("*"))){j->error=206;return;}
 h=FindFirstFileW(pattern,&f);
 if(h==(H)0xffffffffu){U32 e=GetLastError();if(e!=2&&e!=18)j->error=e?e:21;return;}
 do{if(j->cancel)break;if(gm_fx_dots(f.name))continue;
  if(j->count>=GM_FX_MAX){j->limited=1;break;}
  {GM_FX_ENTRY*e=&j->entries[j->count];for(i=0;i<95&&f.name[i];i++)e->name[i]=f.name[i];e->name[i]=0;if(f.name[i])continue;
   e->attr=f.attr;e->high=f.high;e->low=f.low;
   /* insertion sort: folders first, then case-insensitive name */
   for(k=j->count;k>0&&gm_fx_before(e,&j->entries[k-1]);k--){GM_FX_ENTRY t=j->entries[k];j->entries[k]=j->entries[k-1];j->entries[k-1]=t;e=&j->entries[k-1];}
   j->count++;}
 }while(FindNextFileW(h,&f));
 FindClose(h);
}
/* Recursive folder copy/delete, bounded depth; counts files and failures. */
static void gm_fx_copy_tree(GM_FX_JOB*j,const W*src,const W*dst,U32 depth){GM_STORAGE_FIND f;W pattern[260],a[260],b[260];H h;
 if(j->cancel||depth>24){j->failed++;return;}
 if(!CreateDirectoryW(dst,0)&&GetLastError()!=183){j->failed++;j->error=GetLastError();return;}
 if(!gm_fx_join(pattern,src,L("*"))){j->failed++;return;}
 h=FindFirstFileW(pattern,&f);if(h==(H)0xffffffffu)return;
 do{if(j->cancel)break;if(gm_fx_dots(f.name))continue;
  if(!gm_fx_join(a,src,f.name)||!gm_fx_join(b,dst,f.name)){j->failed++;continue;}
  if(f.attr&16)gm_fx_copy_tree(j,a,b,depth+1);
  else if(CopyFileW(a,b,1))j->done_files++;else{j->failed++;j->error=GetLastError();}
 }while(FindNextFileW(h,&f));
 FindClose(h);
}
static void gm_fx_delete_tree(GM_FX_JOB*j,const W*path,U32 depth){GM_STORAGE_FIND f;W pattern[260],a[260];H h;
 if(j->cancel||depth>24){j->failed++;return;}
 if(gm_fx_join(pattern,path,L("*"))){h=FindFirstFileW(pattern,&f);
  if(h!=(H)0xffffffffu){do{if(j->cancel)break;if(gm_fx_dots(f.name))continue;if(!gm_fx_join(a,path,f.name)){j->failed++;continue;}
    if(f.attr&16)gm_fx_delete_tree(j,a,depth+1);
    else{if(f.attr&1)SetFileAttributesW(a,f.attr&~1u);if(DeleteFileW(a))j->done_files++;else{j->failed++;j->error=GetLastError();}}
   }while(FindNextFileW(h,&f));FindClose(h);}}
 if(!RemoveDirectoryW(path)){j->failed++;j->error=GetLastError();}
}
static int gm_fx_inside(const W*child,const W*parent){U32 i=0;
 while(parent[i]){if(gm_fx_lower(child[i])!=gm_fx_lower(parent[i]))return 0;i++;}return child[i]==0||child[i]=='\\';}
static U32 gm_fx_run(void*arg){GM_FX_JOB*j=(GM_FX_JOB*)arg;U32 attr;
 j->error=j->done_files=j->failed=0;
 if(j->op==GM_FX_LIST){gm_fx_list(j);return 0;}
 attr=GetFileAttributesW(j->src);if(attr==0xffffffffu){j->error=2;j->failed=1;return 0;}
 if(j->op==GM_FX_DELETE){
  if(attr&16)gm_fx_delete_tree(j,j->src,0);
  else{if(attr&1)SetFileAttributesW(j->src,attr&~1u);if(DeleteFileW(j->src))j->done_files=1;else{j->failed=1;j->error=GetLastError();}}
  return 0;}
 if(GetFileAttributesW(j->dst)!=0xffffffffu){j->error=183;j->failed=1;return 0;}  /* already exists here */
 if((attr&16)&&gm_fx_inside(j->dst,j->src)){j->error=1;j->failed=1;return 0;}  /* into itself */
 if(j->op==GM_FX_MOVE&&MoveFileW(j->src,j->dst)){j->done_files=1;return 0;}
 /* Copy, or a move across drives: copy, then delete the original if nothing failed. */
 if(attr&16)gm_fx_copy_tree(j,j->src,j->dst,0);
 else if(CopyFileW(j->src,j->dst,1))j->done_files=1;else{j->failed=1;j->error=GetLastError();}
 if(j->op==GM_FX_MOVE&&!j->failed&&!j->cancel){U32 copied=j->done_files;
  if(attr&16)gm_fx_delete_tree(j,j->src,0);else if(!DeleteFileW(j->src)){j->failed=1;j->error=GetLastError();}
  j->done_files=copied;}
 return 0;
}

/* ---- UI ---- */
static void gm_fx_say(const W*a,const W*b){W*o=gm_fx_message;U32 n=0;
 while(a&&*a&&n<70){*o++=*a++;n++;}while(b&&*b&&n<118){*o++=*b++;n++;}*o=0;}
static const W*gm_fx_leaf(const W*p){const W*l=p;while(*p){if(*p=='\\')l=p+1;p++;}return l;}
static int gm_fx_start(U32 op){U32 id;
 if(gm_fx_thread)return 0;
 gm_fx_job.op=op;gm_fx_job.cancel=0;gm_fx_busy_op=op;
 gm_fx_thread=CreateThread(0,0,gm_fx_run,&gm_fx_job,0,&id);
 if(!gm_fx_thread){gm_fx_busy_op=0;gm_fx_say(L("Could not start the file worker."),0);return 0;}
 return 1;}
static void gm_fx_refresh(void){U32 i=0;
 if(gm_fx_thread)return;
 while(gm_fx_path[i]&&i<259){gm_fx_job.path[i]=gm_fx_path[i];i++;}gm_fx_job.path[i]=0;
 gm_fx_start(GM_FX_LIST);}
static void gm_fx_set_source(int src){const W*r=gm_fx_src_root(src);U32 k=0;
 if(gm_fx_source==GM_FX_SRC_PHONE&&src!=GM_FX_SRC_PHONE)gm_files_stop_receiving();
 gm_fx_source=src;while(r[k]&&k<259){gm_fx_path[k]=r[k];k++;}gm_fx_path[k]=0;
 if(src==GM_FX_SRC_PHONE){if(GetFileAttributesW(r)==0xffffffffu)CreateDirectoryW(r,0);gm_files_start();}
 gm_fx_selected=-1;gm_fx_top=0;gm_fx_message[0]=0;gm_fx_count=0;gm_fx_refresh();}
static void gm_fx_open_source(int src){gm_fx_closing=0;gm_fx_set_source(src);}
static void gm_fx_open(void){gm_fx_open_source(GM_FX_SRC_ALL);}
static void gm_fx_poll(void){U32 r,op;W n[16];
 if(!gm_fx_thread||WaitForSingleObject(gm_fx_thread,0)!=0)return;
 CloseHandle(gm_fx_thread);gm_fx_thread=0;op=gm_fx_busy_op;gm_fx_busy_op=0;
 if(gm_fx_closing)return;
 if(op==GM_FX_LIST){for(r=0;r<gm_fx_job.count;r++)gm_fx_entries[r]=gm_fx_job.entries[r];gm_fx_count=gm_fx_job.count;gm_fx_limited=gm_fx_job.limited;
  if(gm_fx_selected>=(int)gm_fx_count)gm_fx_selected=-1;if(gm_fx_top>=(int)gm_fx_count)gm_fx_top=0;
  if(gm_fx_job.error){controller_number(n,(int)gm_fx_job.error);gm_fx_say(L("Could not open this folder. Error "),n);gm_ui_sound(GM_SFX_ERROR);}
  return;}
 if(!gm_fx_job.failed){gm_fx_say(op==GM_FX_DELETE?L("Deleted."):op==GM_FX_MOVE?L("Moved."):L("Copied."),0);gm_ui_sound(GM_SFX_DONE);
  if(op==GM_FX_MOVE)gm_fx_clip[0]=0;}
 else if(gm_fx_job.error==183)gm_fx_say(L("Something with that name is already here."),0);
 else if(op!=GM_FX_DELETE&&gm_fx_job.error==1)gm_fx_say(L("Can't put a folder inside itself."),0);
 else{controller_number(n,(int)gm_fx_job.failed);gm_fx_say(L("Finished with problems; items failed: "),n);}
 if(gm_fx_job.failed)gm_ui_sound(GM_SFX_ERROR);
 gm_fx_selected=-1;gm_fx_refresh();}
static void gm_fx_close(void){gm_fx_closing=1;gm_fx_job.cancel=1;if(gm_fx_source==GM_FX_SRC_PHONE)gm_files_stop_receiving();}
static int gm_fx_drained(void){gm_fx_poll();return !gm_fx_thread;}
static void gm_fx_text(H dc,const W*text,int x,int y,int w,int h,int size,U32 color,int bold){H f=font_face(size,bold?700:400,gm_text_hangul(text,-1)),old;RECT r={x,y,x+w,y+h};
 if(!f)return;old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,text,-1,&r,0x24);SelectObject(dc,old);DeleteObject(f);}
static W*gm_fx_size(W*o,U32 high,U32 low){U32 kb;
 if(high||low>=1024u*1024u*1024u){o=controller_number(o,(int)((high<<2)|(low>>30)));return controller_copy(o,L(" GB"));}
 if(low>=1024u*1024u){o=controller_number(o,(int)(low>>20));*o++='.';o=controller_number(o,(int)(((low>>10)&1023)*10/1024));return controller_copy(o,L(" MB"));}
 kb=(low+1023)/1024;o=controller_number(o,(int)kb);return controller_copy(o,L(" KB"));}
static void gm_fx_button(H dc,const W*text,int x,int enabled,int hot){
 shape(dc,1,x,350,140,40,16,hot?rgb(255,236,214):enabled?rgb(227,255,251):rgb(236,240,244),enabled?rgb(72,117,171):rgb(170,180,192),1);
 label(dc,text,x,350,140,40,15,enabled?rgb(29,61,99):rgb(150,160,172),1);}
static void gm_fx_draw(H dc){W line[300],*o;int i,row;U32 now=GetTickCount();int sel=gm_fx_selected>=0&&gm_fx_selected<(int)gm_fx_count;
 /* path bar */
 /* path bar = source switch: "<source> | <folder>"  (tap to switch source) */
 shape(dc,1,24,56,752,32,12,rgb(241,251,255),rgb(72,117,171),1);shape(dc,1,24,56,456,32,12,rgb(227,255,251),rgb(72,117,171),1);
 o=controller_copy(line,gm_fx_src_name(gm_fx_source));
 if(!gm_fx_at_root()&&gm_fx_path[0]){const W*r=gm_fx_src_root(gm_fx_source);U32 k=0;while(r[k])k++;o=controller_copy(o,L("  >  "));controller_copy(o,gm_fx_path+k+(gm_fx_path[k]=='\\'));}
 gm_fx_text(dc,line,36,56,380,32,15,rgb(29,61,99),1);gm_fx_text(dc,L("Switch"),420,56,56,32,12,rgb(72,117,171),1);
 if(gm_fx_thread)gm_fx_text(dc,gm_fx_busy_op==GM_FX_LIST?L("Reading..."):L("Working..."),490,56,280,32,15,rgb(72,117,171),0);
 else if(gm_fx_message[0])gm_fx_text(dc,gm_fx_message,490,56,280,32,13,rgb(72,117,171),0);
 else if(gm_fx_clip[0]){o=controller_copy(line,gm_fx_clip_move?L("Moving: "):L("Copying: "));controller_copy(o,gm_fx_leaf(gm_fx_clip));gm_fx_text(dc,line,490,56,280,32,13,rgb(150,90,20),1);}
 else if(gm_fx_source==GM_FX_SRC_PHONE&&gm_files_status_text())gm_fx_text(dc,gm_files_status_text(),490,56,280,32,13,rgb(72,117,171),0);
 /* list */
 for(row=0;row<GM_FX_ROWS;row++){int y=94+row*42;i=gm_fx_top+row;
  if(i>=(int)gm_fx_count){if(!row&&!gm_fx_thread)label(dc,L("This folder is empty."),24,y,690,40,16,rgb(110,130,150),0);continue;}
  {GM_FX_ENTRY*e=&gm_fx_entries[i];int dir=(e->attr&16)!=0,drive=dir&&!gm_fx_path[0];
   shape(dc,1,24,y,690,40,10,i==gm_fx_selected?rgb(206,232,255):rgb(250,253,255),i==gm_fx_selected?rgb(72,117,171):rgb(200,215,230),1);
   if(drive)gm_aero_icon(dc,GM_AERO_STORAGE,32,y+4,32);
   else if(dir){shape(dc,0,34,y+12,12,6,0,rgb(240,190,70),rgb(200,150,40),1);shape(dc,0,34,y+16,26,16,0,rgb(250,205,90),rgb(200,150,40),1);}
   else{shape(dc,0,38,y+8,20,25,0,rgb(214,232,248),rgb(90,120,160),1);shape(dc,0,42,y+15,12,2,0,rgb(150,165,180),rgb(150,165,180),1);shape(dc,0,42,y+21,12,2,0,rgb(150,165,180),rgb(150,165,180),1);}
   gm_fx_text(dc,e->name,74,y,480,40,16,rgb(29,61,99),dir);
   if(!dir){gm_fx_size(line,e->high,e->low);gm_fx_text(dc,line,580,y,128,40,14,rgb(110,130,150),0);}
   else if(i==gm_fx_selected)gm_fx_text(dc,L("tap to open"),590,y,120,40,13,rgb(72,117,171),0);
   if(!dir&&i==gm_fx_selected&&gm_music_is_audio(e->name))gm_fx_text(dc,L("tap to play"),480,y,100,40,13,rgb(72,117,171),0);}}
 /* scroll */
 shape(dc,1,724,94,52,120,12,rgb(241,251,255),rgb(72,117,171),1);label(dc,L("Up"),724,94,52,120,15,gm_fx_top>0?rgb(29,61,99):rgb(170,180,192),1);
 shape(dc,1,724,222,52,120,12,rgb(241,251,255),rgb(72,117,171),1);label(dc,L("More"),724,222,52,120,15,gm_fx_top+GM_FX_ROWS<(int)gm_fx_count?rgb(29,61,99):rgb(170,180,192),1);
 /* actions */
 gm_fx_button(dc,L("Up a folder"),24,!gm_fx_at_root(),0);
 gm_fx_button(dc,L("Copy"),170,sel&&!gm_fx_thread,0);
 gm_fx_button(dc,L("Move"),316,sel&&!gm_fx_thread,0);
 gm_fx_button(dc,(U32)(now-gm_fx_confirm_until)>0x80000000u?L("Tap to confirm"):L("Delete"),462,sel&&!gm_fx_thread,(U32)(now-gm_fx_confirm_until)>0x80000000u);
 gm_fx_button(dc,gm_fx_clip[0]?L("Paste here"):L("Refresh"),608,!gm_fx_thread&&(gm_fx_clip[0]?gm_fx_path[0]!=0:1),0);
 if(gm_fx_limited)label(dc,L("Showing the first 256 items."),24,394,500,24,13,rgb(110,130,150),0);
}
static void gm_fx_tap(int x,int y){U32 now=GetTickCount();int sel=gm_fx_selected>=0&&gm_fx_selected<(int)gm_fx_count;
 if(x>=724&&x<776&&y>=94&&y<214){if(gm_fx_top>0){gm_fx_top-=GM_FX_ROWS;if(gm_fx_top<0)gm_fx_top=0;gm_ui_sound(GM_SFX_TICK);}return;}
 if(x>=724&&x<776&&y>=222&&y<342){if(gm_fx_top+GM_FX_ROWS<(int)gm_fx_count){gm_fx_top+=GM_FX_ROWS;gm_ui_sound(GM_SFX_TICK);}return;}
 if(x>=24&&x<714&&y>=94&&y<94+GM_FX_ROWS*42){int i=gm_fx_top+(y-94)/42;if(i>=(int)gm_fx_count||gm_fx_thread)return;
  gm_fx_confirm_until=0;gm_fx_message[0]=0;
  if(i==gm_fx_selected&&(gm_fx_entries[i].attr&16)){W next[260];
   if(gm_fx_join(next,gm_fx_path,gm_fx_entries[i].name)){U32 k=0;while(next[k]){gm_fx_path[k]=next[k];k++;}gm_fx_path[k]=0;gm_fx_selected=-1;gm_fx_top=0;gm_ui_sound(GM_SFX_OPEN);gm_fx_refresh();}
   return;}
  if(i==gm_fx_selected&&gm_music_is_audio(gm_fx_entries[i].name)){W song[260];if(gm_fx_join(song,gm_fx_path,gm_fx_entries[i].name))gm_music_play(song);return;}
  gm_fx_selected=i;gm_ui_sound(GM_SFX_TICK);return;}
 if(y>=56&&y<88&&x>=24&&x<480){if(gm_fx_thread)return;gm_fx_set_source((gm_fx_source+1)%GM_FX_SRCS);gm_ui_sound(GM_SFX_SELECT);return;}
 if(y<350||y>=390||gm_fx_thread)return;
 if(x>=24&&x<164){if(!gm_fx_at_root()){U32 k=0,cut=0;while(gm_fx_path[k]){if(gm_fx_path[k]=='\\')cut=k;k++;}gm_fx_path[cut]=0;gm_fx_selected=-1;gm_fx_top=0;gm_fx_message[0]=0;gm_ui_sound(GM_SFX_BACK);gm_fx_refresh();}return;}
 if(x>=170&&x<310&&sel){gm_fx_join(gm_fx_clip,gm_fx_path,gm_fx_entries[gm_fx_selected].name);gm_fx_clip_move=0;gm_fx_clip_dir=(gm_fx_entries[gm_fx_selected].attr&16)!=0;gm_fx_message[0]=0;gm_ui_sound(GM_SFX_SELECT);return;}
 if(x>=316&&x<456&&sel){gm_fx_join(gm_fx_clip,gm_fx_path,gm_fx_entries[gm_fx_selected].name);gm_fx_clip_move=1;gm_fx_clip_dir=(gm_fx_entries[gm_fx_selected].attr&16)!=0;gm_fx_message[0]=0;gm_ui_sound(GM_SFX_SELECT);return;}
 if(x>=462&&x<602&&sel){
  if((U32)(now-gm_fx_confirm_until)>0x80000000u){gm_fx_confirm_until=0;gm_fx_join(gm_fx_job.src,gm_fx_path,gm_fx_entries[gm_fx_selected].name);gm_fx_start(GM_FX_DELETE);}
  else{gm_fx_confirm_until=now+3000;gm_ui_sound(GM_SFX_WARN);}
  return;}
 if(x>=608&&x<748){
  if(!gm_fx_clip[0]){gm_fx_message[0]=0;gm_ui_sound(GM_SFX_TICK);gm_fx_refresh();return;}
  if(!gm_fx_path[0]){gm_fx_say(L("Open a drive or folder first."),0);gm_ui_sound(GM_SFX_ERROR);return;}
  {U32 k=0;while(gm_fx_clip[k]&&k<259){gm_fx_job.src[k]=gm_fx_clip[k];k++;}gm_fx_job.src[k]=0;}
  if(!gm_fx_join(gm_fx_job.dst,gm_fx_path,gm_fx_leaf(gm_fx_clip))){gm_fx_say(L("That path is too long."),0);return;}
  gm_fx_start(gm_fx_clip_move?GM_FX_MOVE:GM_FX_COPY);}
}
