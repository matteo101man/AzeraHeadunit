/* Optional verified owner endpoint. Keep requests on a dedicated worker;
 * the normal factory owner has no endpoint and remains fully supported. */
#include "bluetooth-owner-protocol.h"
extern AB_H FindWindowW(const AB_W*,const AB_W*);
extern AB_U32 GetTickCount(void);
extern AB_U32 GetLastError(void);
extern int SendMessageTimeout(AB_H,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32*);
static AB_U32 bt_owner_sequence,bt_owner_operation,bt_owner_started,bt_owner_checked;
static U32 bt_owner_argument,bt_owner_snapshot_at;
static int bt_owner_count,bt_owner_selected,bt_owner_connection,bt_owner_pairing,bt_owner_snapshot_ready;
static U32 bt_owner_id[5];static W bt_owner_names[5][64];
static U32 bt_owner_pin;static int bt_owner_has_pin;
static int bluetooth_saved_name(W*,const unsigned char*);
#define BT_OWNER_PHONES 1000u
#define BT_OWNER_CALL_STATE 1001u
#define BT_OWNER_CONTACTS 1002u
static unsigned char bt_dial_number[40];static W bt_dial_display[40];static U32 bt_dial_identity;
static U32 bt_dial_contact_identity;
static U32 bt_call_state=255,bt_call_mic,bt_call_audio,bt_call_count,bt_call_at;
static int bt_call_ready,bt_contacts_ready,bt_contacts_count,bt_contacts_more;
static U32 bt_contacts_page,bt_contacts_identity,bt_contacts_kind;
static W bt_contacts_names[4][53],bt_contacts_numbers[4][3][34];
static U32 bluetooth_contacts_worker(AB_H);
static H bt_owner_thread;
static int bt_owner_available,bt_owner_slow;
static int (*bt_owner_exit)(H,U32*);
static U32 bluetooth_owner_send(AB_H window,U32 operation,U32 argument){AB_REQUEST request;AB_COPY copy;AB_U32 result=0,now;
 now=GetTickCount();if(now<=bt_owner_sequence)now=bt_owner_sequence+1;if(!now)now=1;bt_owner_sequence=now;
 request.magic=AB_MAGIC;request.version=AB_VERSION;request.bytes=sizeof(request);
 request.sequence=now;request.operation=operation;request.argument=argument;
 copy.tag=AB_COPYDATA;copy.bytes=sizeof(request);copy.data=&request;
 if(!SendMessageTimeout(window,0x4a,0,(U32)&copy,0,250,&result))return 0x80000000u;
 return result;
}
static int bluetooth_owner_read(AB_H window,U32 field,U32*out){U32 result=bluetooth_owner_send(window,AB_STATE,field);
 if((result&0xff000000u)!=AB_VALUE)return 0;*out=result&0xffffffu;return 1;
}
static AB_U32 bluetooth_owner_worker(void *unused){AB_H window;U32 count,selected,connection,pairing,pending,identity,check,chunk,word,i,j;unsigned char name[33];
 (void)unused;window=FindWindowW(AB_CLASS,AB_CLASS);if(!window)return 0;
 if(bt_owner_operation==BT_OWNER_CONTACTS)return bluetooth_contacts_worker(window);
 if(bt_owner_operation==BT_OWNER_CALL_STATE){
  if(!bluetooth_owner_read(window,2,&bt_call_state)||!bluetooth_owner_read(window,19,&bt_call_mic)||!bluetooth_owner_read(window,20,&bt_call_audio)||!bluetooth_owner_read(window,21,&bt_call_count)||!bluetooth_owner_read(window,7,&selected)||selected>=5||!bluetooth_owner_read(window,10+selected,&identity)||!bluetooth_owner_read(window,1,&connection)||connection!=1)return AB_NOT_READY;
  bt_dial_identity=(identity<<3)|selected;return AB_OK;
 }
 if(bt_owner_operation==AB_DIAL){AB_DIAL_REQUEST request;AB_COPY copy;AB_U32 result=0;U32 now=GetTickCount();
  if(now<=bt_owner_sequence)now=bt_owner_sequence+1;if(!now)now=1;bt_owner_sequence=now;
  request.header.magic=AB_MAGIC;request.header.version=AB_VERSION;request.header.bytes=sizeof(request);request.header.sequence=now;request.header.operation=AB_DIAL;request.header.argument=bt_owner_argument;
  for(i=0;i<40;i++)request.number[i]=bt_dial_number[i];copy.tag=AB_DIAL_COPYDATA;copy.bytes=sizeof(request);copy.data=&request;
  if(!SendMessageTimeout(window,0x4a,0,(U32)&copy,0,250,&result))return 0x80000000u;return result;
 }
 if(bt_owner_operation!=BT_OWNER_PHONES)return bluetooth_owner_send(window,bt_owner_operation,bt_owner_argument);
 bt_owner_count=0;
 if(!bluetooth_owner_read(window,8,&count)||count>5||!bluetooth_owner_read(window,7,&selected)||
    !bluetooth_owner_read(window,1,&connection)||!bluetooth_owner_read(window,9,&pairing)||!bluetooth_owner_read(window,16,&pending))return AB_NOT_READY;
 for(i=0;i<count;i++){
  if(!bluetooth_owner_read(window,10+i,&identity))return AB_NOT_READY;
  for(chunk=0;chunk<11;chunk++){
   if(!bluetooth_owner_read(window,100+i*16+chunk,&word))return AB_NOT_READY;
   for(j=0;j<3;j++)name[chunk*3+j]=(unsigned char)(word>>(j*8));
  }
  if(!bluetooth_owner_read(window,10+i,&check)||check!=identity||!bluetooth_saved_name(bt_owner_names[i],name))return AB_NOT_READY;
  bt_owner_id[i]=identity;
 }
 if(!bluetooth_owner_read(window,8,&check)||check!=count)return AB_NOT_READY;
 /* Publish only after all rows remain identity-consistent. */
 bt_owner_count=(int)count;bt_owner_selected=(int)selected;bt_owner_connection=(int)connection;bt_owner_pairing=(int)(pairing||pending);
 bt_owner_has_pin=bluetooth_owner_read(window,18,&bt_owner_pin);
 return AB_OK;
}
static void bluetooth_owner_start(U32 operation){H core;H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*);
 if(bt_owner_thread)return;
 core=GetModuleHandleW(L("coredll.dll"));create=(void*)oemexport(core,L("CreateThread"));
 bt_owner_exit=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_owner_exit){bt_owner_available=0;return;}
 bt_owner_operation=operation;bt_owner_started=GetTickCount();bt_owner_checked=bt_owner_started;bt_owner_slow=0;
 bt_owner_thread=create(0,0,bluetooth_owner_worker,0,0,0);
 if(!bt_owner_thread)bt_owner_available=0;
}
static void bluetooth_owner_poll(void){U32 result=259;
 if(!bt_owner_thread||!bt_owner_exit)return;
 if(!bt_owner_exit(bt_owner_thread,&result)||result==259){
  if(!bt_owner_slow&&GetTickCount()-bt_owner_started>=1000u){bt_owner_slow=1;
   logline(L("BT owner worker still pending; no UI wait, retry or thread termination."));}
  return;
 }
 CloseHandle(bt_owner_thread);bt_owner_thread=0;
 if(bt_owner_operation==AB_PING){bt_owner_available=result==(AB_VALUE|AB_VERSION);return;}
 if(bt_owner_operation==BT_OWNER_PHONES){bt_owner_snapshot_ready=result==AB_OK;bt_owner_snapshot_at=GetTickCount();return;}
 if(bt_owner_operation==BT_OWNER_CALL_STATE){bt_call_ready=result==AB_OK;bt_call_at=GetTickCount();return;}
 if(bt_owner_operation==BT_OWNER_CONTACTS){bt_contacts_ready=result==AB_OK;bt_request_status=result==AB_OK?L("Selected phone saved list loaded. Review before calling."):L("Contacts unavailable or syncing; refresh later.");return;}
 if(result==AB_OK)bt_request_status=L("Factory request accepted; phone response unconfirmed.");
 else if(result==AB_BUSY)bt_request_status=L("Factory Bluetooth is busy with a call or voice.");
 else if(result==AB_DISCONNECTED)bt_request_status=L("Factory phone service is disconnected.");
 else if(result==0x80000000u)bt_request_status=L("Factory request timed out; result unknown. No retry sent.");
 else bt_request_status=L("Factory request unavailable or rejected.");
 if(result==0||result==AB_NOT_READY)bt_owner_available=0;
 logline(bt_request_status);
 if(bt_owner_operation>=AB_ANSWER){bt_call_ready=0;bt_call_at=0;}
}
static void bluetooth_owner_probe(void){bluetooth_owner_poll();
 if(!bt_owner_thread&&GetTickCount()-bt_owner_checked>=3000u)bluetooth_owner_start(AB_PING);
}
static void bluetooth_owner_play(int pause){
 if(!bt_owner_available||bt_owner_thread){bt_request_status=L("Factory playback adapter unavailable or busy.");return;}
 if(!bluetooth_source_active()||!bluetooth_route_idle()){
  bt_request_status=L("Select Bluetooth and end call/voice activity first.");return;
 }
 bt_request_status=pause?L("Requesting factory pause..."):L("Requesting factory play...");
 bt_owner_argument=0;bluetooth_owner_start(pause?AB_PAUSE:AB_PLAY);logline(bt_request_status);
}
static void bluetooth_owner_phones_refresh(void){if(!bt_owner_available||bt_owner_thread)return;
 bt_owner_snapshot_ready=0;bt_owner_argument=0;bluetooth_owner_start(BT_OWNER_PHONES);
}
static void bluetooth_owner_manage(U32 operation,U32 argument){
 if(!bt_owner_available||bt_owner_thread||!bluetooth_route_idle()){bt_request_status=L("Phone controls unavailable or busy.");return;}
 if(operation==AB_CONNECT_SAVED&&(!bt_owner_snapshot_ready||GetTickCount()-bt_owner_snapshot_at>4000u)){bt_request_status=L("Refresh phones before connecting.");return;}
 bt_owner_snapshot_ready=0;bt_owner_argument=argument;bt_request_status=L("Requesting factory phone operation...");bluetooth_owner_start(operation);
}
static void bluetooth_owner_call(U32 operation,U32 argument){
 if(!bt_owner_available||bt_owner_thread||!bt_call_ready||GetTickCount()-bt_call_at>3000u){bt_request_status=L("Phone call state unavailable; refresh first.");return;}
 if(operation==AB_DIAL){int n=0;while(n<40&&bt_dial_number[n])n++;if(n<3||n>32){bt_request_status=L("Enter at least 3 digits; short codes are speed dial in Hyundai.");return;}if(bt_dial_contact_identity&&bt_dial_contact_identity!=bt_dial_identity){bt_request_status=L("Saved entry belongs to a different phone; refresh the list.");return;}argument=bt_dial_identity;}
 bt_owner_argument=argument;bt_request_status=L("Requesting phone call operation...");bluetooth_owner_start(operation);
}
static U32 bluetooth_contacts_worker(AB_H window){

 const W*files[4]={L("\\DiskA3\\Bluetooth\\PBDB.dat"),L("\\DiskA3\\Bluetooth\\RCCALL.dat"),L("\\DiskA3\\Bluetooth\\RCRCV.dat"),L("\\DiskA3\\Bluetooth\\RCMISS.dat")};
 const W*tables[4]={L("PBTABLE_"),L("RCCALLTABLE_"),L("RCRCVTABLE_"),L("RCMISSTABLE_")};
 const W*source,*snapshot=L("\\DiskA3\\GMarketRecovery\\HomebrewContacts.snapshot.dat");
 W journal[260],wal[260];U32 kind=bt_contacts_kind;
 if(kind>3)return AB_NOT_READY;source=files[kind];
 controller_copy(controller_copy(journal,source),L("-journal"));controller_copy(controller_copy(wal,source),L("-wal"));
 H core=GetModuleHandleW(L("coredll.dll")),library=0,file;U32 slot,id,after,word,i,j,high=0,size;int rows=0,result=AB_NOT_READY,rc;void*db=0,*statement=0;W query[256],*p;unsigned char address[13];
 int(*copyfile)(const W*,const W*,int)=(void*)oemexport(core,L("CopyFileW"));
 int(*removefile)(const W*)=(void*)oemexport(core,L("DeleteFileW"));
 U32(*filesize)(H,U32*)=(void*)oemexport(core,L("GetFileSize"));
 H(*load)(const W*)=(void*)oemexport(core,L("LoadLibraryW"));int(*unload)(H)=(void*)oemexport(core,L("FreeLibrary"));
 int(*open)(const W*,void**);int(*prepare)(void*,const W*,int,void**,const W**);int(*step)(void*);int(*finalize)(void*);int(*close)(void*);const W*(*column)(void*,int);int(*bytes)(void*,int);
 bt_contacts_count=0;bt_contacts_more=0;
 if(!copyfile||!removefile||!filesize||!load||!unload||!bluetooth_owner_read(window,7,&slot)||slot>=5||!bluetooth_owner_read(window,10+slot,&id))return result;
 for(i=0;i<4;i++){if(!bluetooth_owner_read(window,200+i,&word))return result;for(j=0;j<3;j++){unsigned char ch=(unsigned char)(word>>(j*8));if(!((ch>='0'&&ch<='9')||(ch>='A'&&ch<='F')||(ch>='a'&&ch<='f')))return result;address[i*3+j]=ch;}}address[12]=0;
 /* Do not copy a database with an active rollback journal. SQLite opens only
  * the disposable private snapshot; it never opens the factory database. */
 if(GetFileAttributesW(journal)!=0xffffffffu||GetFileAttributesW(wal)!=0xffffffffu)return result;
 file=CreateFileW(source,0x80000000u,3,0,3,0x80,0);if(file==(H)0xffffffffu)return result;size=filesize(file,&high);CloseHandle(file);if(high||size<512||size>8388608)return result;
 if(!copyfile(source,snapshot,0))return result;
 if(GetFileAttributesW(journal)!=0xffffffffu||GetFileAttributesW(wal)!=0xffffffffu)goto done;
 library=load(L("\\DiskA\\application\\BT\\sqlite.dll"));if(!library)goto done;
 open=(void*)oemexport(library,L("sqlite3_open16"));prepare=(void*)oemexport(library,L("sqlite3_prepare16"));step=(void*)oemexport(library,L("sqlite3_step"));finalize=(void*)oemexport(library,L("sqlite3_finalize"));close=(void*)oemexport(library,L("sqlite3_close"));column=(void*)oemexport(library,L("sqlite3_column_text16"));bytes=(void*)oemexport(library,L("sqlite3_column_bytes16"));
 if(!open||!prepare||!step||!finalize||!close||!column||!bytes)goto done;
 if(open(snapshot,&db)!=0)goto done;
 
 p=controller_copy(query,kind?L("SELECT COALESCE(NULLIF(NAME,''),PHONE_NUMBER,''),COALESCE(PHONE_NUMBER,''),'','' FROM "):L("SELECT DISPLAY_NAME,MOBILE_PHONE,HOME_PHONE,OFFICE_PHONE FROM "));
 p=controller_copy(p,tables[kind]);for(i=0;i<12;i++)*p++=address[i];
 p=controller_copy(p,kind?L(" ORDER BY OWNER_ID DESC LIMIT 5 OFFSET "):L(" ORDER BY DISPLAY_NAME,ENTRY_ID LIMIT 5 OFFSET "));controller_signed_number(p,(int)(bt_contacts_page*4));
 if(bt_contacts_page>25000||prepare(db,query,-1,&statement,0)!=0)goto done;
 while((rc=step(statement))==100){if(rows==4){bt_contacts_more=1;break;}
  for(i=0;i<4;i++){const W*value=column(statement,(int)i);int length=bytes(statement,(int)i),limit=i?33:52,k;W*out=i?bt_contacts_numbers[rows][i-1]:bt_contacts_names[rows];
   if(!value||length<0||(length&1)||length/2>limit)goto done;
   for(k=0;k<length/2;k++){W ch=value[k];if(ch<32||ch==127||(ch>=0xd800&&ch<=0xdfff))goto done;if(i&&!((ch>='0'&&ch<='9')||(k==0&&ch=='+')||ch==' '||ch=='-'||ch=='('||ch==')'))goto done;out[k]=ch;}out[k]=0;
  }rows++;
 }
 if(rc!=101&&!(rc==100&&rows==4))goto done;
 if(!bluetooth_owner_read(window,7,&after)||after!=slot||!bluetooth_owner_read(window,10+slot,&after)||after!=id)goto done;
 for(i=0;i<4;i++){if(!bluetooth_owner_read(window,200+i,&word))goto done;for(j=0;j<3;j++)if((unsigned char)(word>>(j*8))!=address[i*3+j])goto done;}
 bt_contacts_identity=(id<<3)|slot;bt_contacts_count=rows;result=AB_OK;
done:
 if(statement)finalize(statement);if(db&&close)close(db);if(library)unload(library);removefile(snapshot);return result;
}
