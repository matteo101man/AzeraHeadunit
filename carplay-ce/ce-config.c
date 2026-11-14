/* SPDX-License-Identifier: GPL-3.0-or-later
 * CE-specific adapter. Based on LIVI by Lasse Heitgres
 * (https://github.com/f-io/LIVI); see LICENSE and NOTICE.
 * Original usbd.dll HcdSelectConfiguration C06312C4 reads bConfigurationValue
 * from LoadClients keys during enumeration. No raw SET_CONFIGURATION here.
 */
#include "ce-config.h"
typedef void *CPH;
typedef uint16_t CPW;
#define CW(s) ((const CPW*)L##s)
extern CPH CreateMutexW(void*,int,const CPW*);
extern uint32_t WaitForSingleObject(CPH,uint32_t);
extern int ReleaseMutex(CPH);
extern int CloseHandle(CPH);
extern int RegOpenKeyExW(CPH,const CPW*,uint32_t,uint32_t,CPH*);
extern int RegCreateKeyExW(CPH,const CPW*,uint32_t,CPW*,uint32_t,uint32_t,void*,CPH*,uint32_t*);
extern int RegQueryValueExW(CPH,const CPW*,uint32_t*,uint32_t*,void*,uint32_t*);
extern int RegSetValueExW(CPH,const CPW*,uint32_t,uint32_t,const void*,uint32_t);
extern int RegDeleteValueW(CPH,const CPW*);
extern int RegFlushKey(CPH);
extern int RegCloseKey(CPH);
enum { CF_LIMIT=64, CF_RECORD=96 };
typedef struct {uint32_t magic,version,pid,release,present,type,length,check;uint8_t data[CF_LIMIT];} CFBackup;
_Static_assert(sizeof(CFBackup)==CF_RECORD,"persistent little-endian CE record");
static void cf_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static int cf_equal(const void*a,const void*b,uint32_t n){const uint8_t*x=a,*y=b;while(n--)if(*x++!=*y++)return 0;return 1;}
static uint32_t cf_hash(const CFBackup*b){const uint8_t*p=(const uint8_t*)b;uint32_t n,h=2166136261u;
 for(n=0;n<sizeof(*b);n++)if(n<28||n>=32)h=(h^p[n])*16777619u;return h;}
static CPW*cf_copy(CPW*d,const CPW*s){while(*s)*d++=*s++;*d=0;return d;}
static CPW*cf_decimal(CPW*d,uint32_t v){CPW digits[10];uint32_t n=0;do{digits[n++]=(CPW)('0'+v%10);v/=10;}while(v);while(n)*d++=digits[--n];*d=0;return d;}
static void cf_paths(CPW*target,CPW*journal,uint32_t pid,uint32_t release){CPW*q;
 q=cf_copy(target,CW("Drivers\\USB\\LoadClients\\1452_"));q=cf_decimal(q,pid);*q++='_';q=cf_decimal(q,release);cf_copy(q,CW("\\Default\\Default"));
 q=cf_copy(journal,CW("Drivers\\AzeraCarPlay\\Config\\1452_"));q=cf_decimal(q,pid);*q++='_';cf_decimal(q,release);
}
/* Query absence is distinct from IO failure; oversized existing values are
 * refused before changing either preference or recovery data. */
static uint32_t cf_read(CPH key,const CPW*name,uint32_t*present,uint32_t*type,uint8_t*data,uint32_t*length,uint32_t cap){int rc;
 *present=*type=0;*length=cap;cf_zero(data,cap);
 rc=RegQueryValueExW(key,name,0,type,data,length);
 if(rc==2){*length=*type=0;return CP_CFG_OK;}
 if(rc==234||*length>cap)return CP_CFG_TOO_LARGE;
 if(rc)return CP_CFG_IO;*present=1;return CP_CFG_OK;
}
static int cf_original(const CFBackup*b,uint32_t present,uint32_t type,const uint8_t*data,uint32_t length){
 return present==b->present&&(!present||(type==b->type&&length==b->length&&cf_equal(data,b->data,length)));
}
static uint32_t cf_change(uint32_t pid,uint32_t release,int enable){
 CPH lock=0,target=0,journal=0;CPW target_path[128],journal_path[128];CFBackup backup;
 uint8_t current[CF_LIMIT];uint32_t result=CP_CFG_IO,wait,disposition,present,type,length,jpresent,jtype,jlength,value=6,locked=0,r;
 int rc,have_record=0;CPH machine=(CPH)(uintptr_t)0x80000002u;
 if(pid<0x1290||pid>0x12af||release>65535)return CP_CFG_INVALID;
 lock=CreateMutexW(0,0,CW("AzeraCarPlay-USB-Configuration-v1"));if(!lock)return CP_CFG_IO;
 wait=WaitForSingleObject(lock,100);if(wait!=0&&wait!=0x80){result=CP_CFG_BUSY;goto done;}locked=1;
 cf_paths(target_path,journal_path,pid,release);cf_zero(&backup,sizeof backup);
 rc=RegOpenKeyExW(machine,journal_path,0,0,&journal);
 if(rc!=0&&rc!=2)goto done;
 if(journal){
  r=cf_read(journal,CW("Recovery"),&jpresent,&jtype,(uint8_t*)&backup,&jlength,sizeof backup);
  if(r){result=r==CP_CFG_TOO_LARGE?CP_CFG_BAD_JOURNAL:r;goto done;}
  if(jpresent){
   if(jtype!=3||jlength!=sizeof backup||backup.magic!=0x47464341u||backup.version!=1||backup.pid!=pid||backup.release!=release||backup.present>1||backup.length>CF_LIMIT||(!backup.present&&(backup.type||backup.length))||backup.check!=cf_hash(&backup)){result=CP_CFG_BAD_JOURNAL;goto done;}
   have_record=1;
  }
 }
 /* An untouched restore creates no keys or preferences. */
 if(!enable&&!have_record){result=CP_CFG_OK;goto done;}
 rc=RegOpenKeyExW(machine,target_path,0,0,&target);
 if(rc==2){
  if(!enable&&backup.present){result=CP_CFG_CONFLICT;goto done;}
  if(RegCreateKeyExW(machine,target_path,0,0,0,0,0,&target,&disposition))goto done;
 }else if(rc)goto done;
 result=cf_read(target,CW("bConfigurationValue"),&present,&type,current,&length,sizeof current);if(result)goto done;
 if(have_record){
  /* Accept only the saved original or our exact DWORD. Foreign edits win. */
  if(!cf_original(&backup,present,type,current,length)&&!(present&&type==4&&length==4&&cf_equal(current,&value,4))){result=CP_CFG_CONFLICT;goto done;}
 }else{
  backup.magic=0x47464341u;backup.version=1;backup.pid=pid;backup.release=release;backup.present=present;backup.type=type;backup.length=length;
  for(r=0;r<length;r++)backup.data[r]=current[r];backup.check=cf_hash(&backup);
  if(!journal&&RegCreateKeyExW(machine,journal_path,0,0,0,0,0,&journal,&disposition)){result=CP_CFG_IO;goto done;}
  /* Preserve the pre-change value durably before making any target write. */
  if(RegSetValueExW(journal,CW("Recovery"),0,3,&backup,sizeof backup)){result=CP_CFG_IO;goto done;}
 }
 /* Also flush an existing record: an earlier attempt may have failed at its
  * flush without ever changing the target. A retry must establish durability. */
 if(RegFlushKey(journal)){result=CP_CFG_IO;goto done;}
 if(enable)rc=RegSetValueExW(target,CW("bConfigurationValue"),0,4,&value,4);
 else if(backup.present)rc=RegSetValueExW(target,CW("bConfigurationValue"),0,backup.type,backup.data,backup.length);
 else {rc=RegDeleteValueW(target,CW("bConfigurationValue"));if(rc==2)rc=0;}
 if(rc||RegFlushKey(target)){result=CP_CFG_IO;goto done;}
 result=cf_read(target,CW("bConfigurationValue"),&present,&type,current,&length,sizeof current);if(result)goto done;
 if(enable){if(!(present&&type==4&&length==4&&cf_equal(current,&value,4)))result=CP_CFG_IO;}
 else{
  if(!cf_original(&backup,present,type,current,length)){result=CP_CFG_IO;goto done;}
  /* Delete only our recovery value, never an entire USB registration key. */
  if(RegDeleteValueW(journal,CW("Recovery"))||RegFlushKey(journal))result=CP_CFG_IO;
 }
done:
 if(target&&RegCloseKey(target))result=CP_CFG_IO;
 if(journal&&RegCloseKey(journal))result=CP_CFG_IO;
 if(locked&&!ReleaseMutex(lock))result=CP_CFG_IO;
 if(lock&&!CloseHandle(lock))result=CP_CFG_IO;
 return result;
}
uint32_t cp_ce_config_enable(uint32_t pid,uint32_t release){return cf_change(pid,release,1);}
uint32_t cp_ce_config_restore(uint32_t pid,uint32_t release){return cf_change(pid,release,0);}
