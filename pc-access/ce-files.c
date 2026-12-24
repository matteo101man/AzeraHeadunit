#include "ce-files.h"
typedef struct {uint32_t attr,time[6],high,low,oid;uint16_t name[260];} AZPC_FIND;
extern AZPC_H CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,AZPC_H);
extern int CloseHandle(AZPC_H);
extern AZPC_H FindFirstFileW(const uint16_t*,void*);
extern int FindNextFileW(AZPC_H,void*);
extern int FindClose(AZPC_H);
extern uint32_t GetFileAttributesW(const uint16_t*);
extern uint32_t GetLastError(void);
extern void SetLastError(uint32_t);
extern uint32_t SetFilePointer(AZPC_H,int32_t,int32_t*,uint32_t);
extern int ReadFile(AZPC_H,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(AZPC_H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(AZPC_H);
extern int MoveFileW(const uint16_t*,const uint16_t*);
extern int DeleteFileW(const uint16_t*);
static void azpc_zero(void*p,uint32_t n){uint8_t*b=p;uint32_t i;for(i=0;i<n;i++)b[i]=0;}
static uint32_t azpc_len(const uint16_t*p){uint32_t n=0;while(n<260&&p[n])n++;return n;}
static void azpc_copy(uint16_t*d,const uint16_t*s){uint32_t i;for(i=0;i<260;i++){d[i]=s[i];if(!s[i])break;}}
uint32_t azpc_path_valid(const uint16_t*p){uint32_t i,start=1,n;uint16_t c;if(!p||p[0]!='\\'||p[1]=='\\')return 0;n=azpc_len(p);if(!n||n>239)return 0;if(n==1)return 1;if(p[n-1]=='\\')return 0;
 for(i=1;i<=n;i++){c=p[i];if(c=='\\'||!c){if(i==start||p[i-1]=='.'||p[i-1]==' '||(i-start==1&&p[start]=='.')||(i-start==2&&p[start]=='.'&&p[start+1]=='.'))return 0;start=i+1;}
  else if(c<32||c=='/'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return 0;
 }return 1;}
static uint32_t azpc_error(AZPC_FILES*c){c->os_error=GetLastError();return AZPC_IO;}
static int azpc_idle(AZPC_FILES*c){return c&&!c->file&&!c->find&&!c->upload;}
static int azpc_plain_path(const uint16_t*p){uint16_t prefix[260];uint32_t i,n=azpc_len(p),attr;azpc_copy(prefix,p);
 for(i=1;i<=n;i++)if(p[i]=='\\'||!p[i]){prefix[i]=0;attr=GetFileAttributesW(prefix);if(attr!=0xffffffffu&&(attr&0x400u))return 0;prefix[i]=p[i];}return 1;}
uint32_t azpc_files_close(AZPC_FILES*c){if(!c)return AZPC_INVALID;
 if(c->file){if(!CloseHandle(c->file))return azpc_error(c);c->file=0;}
 if(c->find){if(!FindClose(c->find))return azpc_error(c);c->find=0;}
 if(c->upload){if(!DeleteFileW(c->temporary)){uint32_t error=GetLastError();if(error!=2&&error!=3){c->os_error=error;return AZPC_IO;}}}
 azpc_zero(c,sizeof(*c));return 0;}
uint32_t azpc_files_list(AZPC_FILES*c,const uint16_t*p,uint32_t skip,AZPC_LIST*out){AZPC_FIND f;uint16_t pattern[260];uint32_t n,at=0,i,error=18;int next;
 if(out)azpc_zero(out,sizeof(*out));if(!c||!out||!azpc_path_valid(p))return AZPC_INVALID;if(!azpc_idle(c))return AZPC_BUSY;if(skip>1000000)return AZPC_LIMIT;if(!azpc_plain_path(p))return AZPC_INVALID;
 azpc_copy(pattern,p);n=azpc_len(pattern);if(n>1)pattern[n++]='\\';pattern[n++]='*';pattern[n]=0;
 c->os_error=0;c->find=FindFirstFileW(pattern,&f);if(c->find==(AZPC_H)0xffffffffu){c->find=0;error=GetLastError();if(error==18||error==2)return 0;c->os_error=error;return AZPC_IO;}
 do{if(!(f.attr&0x400u)&&!(f.name[0]=='.'&&(!f.name[1]||(f.name[1]=='.'&&!f.name[2])))){
   if(at++>=skip){AZPC_ENTRY*entry;if(out->count==32){out->more=1;break;}entry=&out->entries[out->count++];entry->attributes=f.attr;entry->size_high=f.high;entry->size_low=f.low;for(i=0;i<259&&f.name[i];i++)entry->name[i]=f.name[i];entry->name[i]=0;}
  }next=FindNextFileW(c->find,&f);if(!next)error=GetLastError();
 }while(next);
 if(!FindClose(c->find)){azpc_zero(out,sizeof(*out));return azpc_error(c);}c->find=0;
 if(!out->more&&error!=18){azpc_zero(out,sizeof(*out));c->os_error=error;return AZPC_IO;}return 0;}
uint32_t azpc_files_read(AZPC_FILES*c,const uint16_t*p,uint64_t offset,uint8_t*out,uint32_t cap,uint32_t*bytes){uint32_t got=0,low,error=0;int32_t high=(int32_t)(offset>>32);int ok;
 if(bytes)*bytes=0;if(out&&cap<=32768)azpc_zero(out,cap);if(!c||!out||!bytes||!cap||cap>32768||!azpc_path_valid(p))return AZPC_INVALID;if(!azpc_idle(c))return AZPC_BUSY;if(!azpc_plain_path(p))return AZPC_INVALID;
 c->file=CreateFileW(p,0x80000000u,3,0,3,0,0);if(c->file==(AZPC_H)0xffffffffu){c->file=0;return azpc_error(c);}SetLastError(0);low=SetFilePointer(c->file,(int32_t)offset,&high,0);
 ok=!(low==0xffffffffu&&GetLastError());if(ok)ok=ReadFile(c->file,out,cap,&got,0)&&got<=cap;if(!ok)error=GetLastError();
 if(!CloseHandle(c->file)){azpc_zero(out,cap);return azpc_error(c);}c->file=0;if(!ok){azpc_zero(out,cap);c->os_error=error;return AZPC_IO;}*bytes=got;return 0;}
uint32_t azpc_upload_begin(AZPC_FILES*c,const uint16_t*p,uint64_t expected,uint32_t token){static const uint16_t suffix[]={'.','a','z','p','c','-',0};static const uint16_t ending[]={'.','t','m','p',0};uint32_t n,i,d,attr;
 if(!c||!token||!azpc_path_valid(p)||azpc_len(p)<2)return AZPC_INVALID;if(!azpc_idle(c))return AZPC_BUSY;if(!azpc_plain_path(p))return AZPC_INVALID;
 attr=GetFileAttributesW(p);if(attr!=0xffffffffu&&(attr&0x10u))return AZPC_IO;c->os_error=0;azpc_copy(c->final,p);azpc_copy(c->temporary,p);n=azpc_len(p);for(i=0;suffix[i];i++)c->temporary[n++]=suffix[i];for(i=0;i<8;i++){d=(token>>((7-i)*4))&15;c->temporary[n++]=(uint16_t)(d<10?'0'+d:'a'+d-10);}for(i=0;ending[i];i++)c->temporary[n++]=ending[i];c->temporary[n]=0;
 c->file=CreateFileW(c->temporary,0x40000000u,0,0,1,0,0);if(c->file==(AZPC_H)0xffffffffu){c->file=0;azpc_zero(c->final,sizeof c->final);azpc_zero(c->temporary,sizeof c->temporary);return azpc_error(c);}
 c->upload=1;c->token=token;c->expected=expected;c->written=0;return 0;}
uint32_t azpc_upload_write(AZPC_FILES*c,uint32_t token,const uint8_t*p,uint32_t n){uint32_t got=0;if(!c||!token||c->token!=token||c->upload!=1||!c->file||(!p&&n)||n>32768)return AZPC_INVALID;if(n>c->expected-c->written)return AZPC_LIMIT;if(!n)return 0;
 if(!WriteFile(c->file,p,n,&got,0)||got!=n){c->upload=3;return azpc_error(c);}c->written+=n;return 0;}
uint32_t azpc_upload_commit(AZPC_FILES*c,uint32_t token){if(!c||!token||token!=c->token||!c->upload||c->upload==3)return AZPC_INVALID;if(c->written!=c->expected)return AZPC_LIMIT;
 if(c->upload==1){if(!FlushFileBuffers(c->file))return azpc_error(c);if(!CloseHandle(c->file)){c->upload=3;return azpc_error(c);}c->file=0;c->upload=2;}
 if(GetFileAttributesW(c->final)!=0xffffffffu){if(!DeleteFileW(c->final))return azpc_error(c);}
 if(!MoveFileW(c->temporary,c->final))return azpc_error(c);azpc_zero(c,sizeof(*c));return 0;}
