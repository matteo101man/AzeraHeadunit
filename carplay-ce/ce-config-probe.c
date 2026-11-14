/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private emulator-only probe; no driver registration or USB device reset. */
#include "ce-config.c"
extern CPH LoadDriver(const CPW*);
extern void *GetProcAddressW(CPH,const CPW*);
extern int FreeLibrary(CPH);
extern CPH CreateFileW(const CPW*,uint32_t,uint32_t,void*,uint32_t,uint32_t,CPH);
extern int ReadFile(CPH,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(CPH,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(CPH);
extern int MoveFileW(const CPW*,const CPW*);
extern uint32_t GetLastError(void);
extern void ExitThread(uint32_t);
typedef uint32_t (*SELECT)(const void*,uint8_t*);
static volatile uint32_t results[24]={0x43435a41u,1};
static uint8_t info[32],configs[96];
static void put32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static void put16(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void descriptors(uint32_t release){uint32_t i;static const uint8_t values[3]={4,6,1};cf_zero(info,sizeof info);cf_zero(configs,sizeof configs);
 put32(info,32);info[4]=18;info[5]=1;info[11]=64;put16(info+12,0x05ac);put16(info+14,0x12af);put16(info+16,release);info[21]=3;put32(info+24,(uint32_t)(uintptr_t)configs);put32(info+28,(uint32_t)(uintptr_t)configs);
 for(i=0;i<3;i++){put32(configs+i*32,32);configs[i*32+4]=9;configs[i*32+5]=2;put16(configs+i*32+6,9);configs[i*32+8]=1;configs[i*32+9]=values[i];configs[i*32+11]=0x80;configs[i*32+12]=50;}
}
static void finish(void){CPH f;uint32_t n,i,snapshot[24];const CPW message[]={0xfeff,'P','A','S','S',' ','c','o','n','f','i','g',' ','p','r','o','b','e'};
 for(i=0;i<24;i++)snapshot[i]=results[i];
 f=CreateFileW(CW("\\DiskB\\config-info.bin"),0x40000000u,0,0,2,0x80,0);
 if(f!=(CPH)(uintptr_t)0xffffffffu){WriteFile(f,snapshot,sizeof snapshot,&n,0);FlushFileBuffers(f);CloseHandle(f);}
 f=CreateFileW(CW("\\DiskB\\config-result.tmp"),0x40000000u,0,0,2,0x80,0);
 if(f!=(CPH)(uintptr_t)0xffffffffu){WriteFile(f,message,sizeof message,&n,0);FlushFileBuffers(f);CloseHandle(f);MoveFileW(CW("\\DiskB\\config-result.tmp"),CW("\\DiskB\\config-result.txt"));}ExitThread(0);
}
void CollectorEntry(void){
 CPH f,module=0,key=0;uint32_t n,marker=0,disposition,present,type,length,rc,value;uint8_t data[64],index;CPW target[128],journal[128];SELECT select=0;int touched=0;
 f=CreateFileW(CW("\\DiskB\\AZERA-CP-CONFIG-EMULATOR-ONLY.marker"),0x80000000u,1,0,3,0,0);
 results[17]=f!=(CPH)(uintptr_t)0xffffffffu;results[18]=GetLastError();
 if(f==(CPH)(uintptr_t)0xffffffffu)goto done;
 rc=ReadFile(f,&marker,4,&n,0);results[19]=rc;results[20]=n;results[21]=marker;CloseHandle(f);if(!rc||n!=4||marker!=0x4c424143u)goto done;
 module=LoadDriver(CW("usbd.dll"));results[22]=GetLastError();if(module){select=(SELECT)GetProcAddressW(module,CW("HcdSelectConfiguration"));results[23]=GetLastError();}results[2]=select!=0;
 cf_paths(target,journal,0x12af,0x7ffe);
 if(RegCreateKeyExW((CPH)(uintptr_t)0x80000002u,target,0,0,0,0,0,&key,&disposition))goto done;
 if(cf_read(key,CW("bConfigurationValue"),&present,&type,data,&length,sizeof data)||present)goto done;
 descriptors(0x7ffe);index=0xa5;if(select){results[3]=select(info,&index)==0&&index==0xa5;if(!results[3])goto done;}
 rc=cp_ce_config_enable(0x12af,0x7ffe);touched=1;
 results[4]=rc==0&&cf_read(key,CW("bConfigurationValue"),&present,&type,data,&length,sizeof data)==0&&present&&type==4&&length==4&&data[0]==6&&data[1]==0&&data[2]==0&&data[3]==0;
 if(!results[4])goto done;
 if(select){index=0xa5;results[5]=select(info,&index)==1&&index==1;
 configs[41]=5;index=0xa5;results[6]=select(info,&index)==0&&index==0xa5;configs[41]=6;
 descriptors(0x7ffd);index=0xa5;results[7]=select(info,&index)==0&&index==0xa5;descriptors(0x7ffe);}
 results[8]=cp_ce_config_enable(0x12af,0x7ffe)==0;
 results[9]=cp_ce_config_restore(0x12af,0x7ffe)==0&&cf_read(key,CW("bConfigurationValue"),&present,&type,data,&length,sizeof data)==0&&!present;
 if(!results[9])goto done;
 value=4;if(RegSetValueExW(key,CW("bConfigurationValue"),0,4,&value,4)||RegFlushKey(key))goto done;
 results[10]=cp_ce_config_enable(0x12af,0x7ffe)==0&&cp_ce_config_restore(0x12af,0x7ffe)==0;
 if(select){index=0xa5;results[11]=select(info,&index)==1&&index==0;}
 if(cp_ce_config_enable(0x12af,0x7ffe))goto done;
 value=5;if(RegSetValueExW(key,CW("bConfigurationValue"),0,4,&value,4)||RegFlushKey(key))goto done;
 results[12]=cp_ce_config_restore(0x12af,0x7ffe)==CP_CFG_CONFLICT&&cf_read(key,CW("bConfigurationValue"),&present,&type,data,&length,sizeof data)==0&&data[0]==5;
 value=6;if(RegSetValueExW(key,CW("bConfigurationValue"),0,4,&value,4)||RegFlushKey(key))goto done;
 results[13]=cp_ce_config_restore(0x12af,0x7ffe)==0;
done:
 /* Remove only values created by this isolated probe. Leave recovery intact
  * on a restore failure; it must never be discarded merely to clean a test. */
 if(touched){rc=cp_ce_config_restore(0x12af,0x7ffe);if(!rc&&key){rc=RegDeleteValueW(key,CW("bConfigurationValue"));results[14]=(rc==0||rc==2)&&RegFlushKey(key)==0;}}
 if(key)results[15]=RegCloseKey(key)==0;
 if(module)results[16]=FreeLibrary(module)!=0;
 finish();
}
