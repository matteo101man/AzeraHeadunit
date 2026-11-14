"""Execute maintained registry brightness preference on ARM with API fault fixtures."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/brightness-settings-tests';BUILD.mkdir(parents=True,exist_ok=True)
paths=['runtime/brightness-settings.c','runtime/brightness-settings.h','runtime/protocol.h']
source_pins={name:hashlib.sha256((HERE/name).read_bytes()).hexdigest() for name in paths}
harness=r'''
#include "../../runtime/brightness-settings.c"
GM_BRIGHTNESS_SETTINGS state;
GM_U32 config[13],counts[6],bad_contract;
static int equal(const GM_BS_W*a,const GM_BS_W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
int RegOpenKeyExW(GM_BS_H h,const GM_BS_W*p,GM_U32 opt,GM_U32 access,GM_BS_H*out){counts[0]++;if((GM_U32)h!=0x80000001u||!equal(p,GM_BS_L("Software\\GMarketStandalone\\v1"))||opt||access)bad_contract++;if(config[4])return config[4];if(!config[0])return 2;*out=config[11]?0:(GM_BS_H)42;return 0;}
int RegCreateKeyExW(GM_BS_H h,const GM_BS_W*p,GM_U32 reserved,GM_BS_W*cls,GM_U32 opt,GM_U32 access,void*security,GM_BS_H*out,GM_U32*disposition){counts[1]++;if((GM_U32)h!=0x80000001u||!equal(p,GM_BS_L("Software\\GMarketStandalone\\v1"))||reserved||cls||opt||access||security)bad_contract++;if(config[5])return config[5];config[0]=1;*out=config[11]?0:(GM_BS_H)42;*disposition=1;return 0;}
int RegQueryValueExW(GM_BS_H h,const GM_BS_W*n,GM_U32*reserved,GM_U32*type,unsigned char*out,GM_U32*size){counts[2]++;if((GM_U32)h!=42||!equal(n,GM_BS_L("ManualBrightness"))||reserved||*size!=4)bad_contract++;if(config[8])return config[8];*type=config[12]==1?1:config[1];*size=config[12]==2?3:config[2];*(GM_U32*)out=config[12]==3?256:config[10]?config[3]^1:config[3];return 0;}
int RegSetValueExW(GM_BS_H h,const GM_BS_W*n,GM_U32 reserved,GM_U32 type,const unsigned char*data,GM_U32 size){counts[3]++;if((GM_U32)h!=42||!equal(n,GM_BS_L("ManualBrightness"))||reserved||type!=4||size!=4)bad_contract++;if(config[6])return config[6];config[1]=4;config[2]=4;config[3]=*(const GM_U32*)data;return 0;}
int RegFlushKey(GM_BS_H h){counts[4]++;if((GM_U32)h!=42)bad_contract++;return config[7];}
int RegCloseKey(GM_BS_H h){counts[5]++;if((GM_U32)h!=42)bad_contract++;return config[9];}
void Entry(void){}
void Reset(void){GM_U32 i;for(i=0;i<13;i++)config[i]=0;for(i=0;i<6;i++)counts[i]=0;config[1]=4;config[2]=4;config[3]=128;bad_contract=0;gm_brightness_settings_reset(&state);}
void Config(GM_U32 i,GM_U32 v){config[i]=v;}
void Load(void){gm_brightness_settings_load(&state);}
void Cancel(void){gm_brightness_settings_cancel(&state);}
GM_U32 Choose(GM_U32 value){return gm_brightness_settings_choose(&state,value);}
GM_U32 Save(GM_U32 value){return gm_brightness_settings_save(&state,value);}
GM_U32 Value(GM_U32 n){switch(n){case 0:return state.value;case 1:return state.draft;case 2:return state.dirty;case 3:return state.valid;case 4:return state.result;case 5:return state.error;case 6:return state.close_error;case 7:return state.wrote;case 8:return config[3];case 9:return bad_contract;case 16:return state.draft_valid;}return counts[n-10];}
void Nulls(void){gm_brightness_settings_load(0);gm_brightness_settings_reset(0);gm_brightness_settings_cancel(0);gm_brightness_settings_choose(0,0);gm_brightness_settings_save(0,0);}
'''
(BUILD/'harness.c').write_text(harness)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for command in [[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-fshort-wchar','-O1','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],[str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run(command,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 for section in elf.iter_sections():
  if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
def call(name,*args):
 for r,a in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2),args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0
 return cpu.reg_read(UC_ARM_REG_R0)
def val(n):return call('Value',n)
def state():return tuple(val(n) for n in range(10))
def counts():return tuple(val(n) for n in range(10,16))
def reset(**cfg):
 call('Reset')
 for key,value in cfg.items():call('Config',int(key[1:]),value)
cases=[]
def check(name,ok):
 if not ok or val(9):raise AssertionError(name+' state='+str(state())+' counts='+str(counts()))
 cases.append(name)
reset();call('Load');check('missing key unavailable without creation',val(3)==val(16)==0 and val(5)==2 and counts()==(1,0,0,0,0,0))
call('Choose',255);check('editing has no registry writes',val(1)==255 and val(2)==1 and counts()==(1,0,0,0,0,0))
call('Cancel');check('cancel discards draft without saving',val(3)==val(16)==0 and counts()==(2,0,0,0,0,0))
for value in range(256):
 reset(c0=1,c3=value);call('Load');check('load exact byte '+str(value),val(0)==value and val(3)==1 and val(16)==1 and counts()==(1,0,1,0,0,1))
 reset();check('save verified byte '+str(value),call('Save',value)==1 and val(0)==value and val(3)==1 and val(2)==0 and counts()==(0,1,1,1,1,1))
 before=counts();check('unchanged save no write '+str(value),call('Save',value)==1 and counts()==before)
 call('Load');check('process-independent reload byte '+str(value),val(0)==value and val(3)==1 and val(2)==0)
for index,value,label in [(1,1,'wrong type'),(2,0,'zero size'),(2,3,'short size'),(2,8,'oversized size'),(3,256,'range256'),(3,0xffffffff,'range max')]:
 reset(c0=1);call('Config',index,value);call('Load');check('load refuses '+label,val(3)==val(16)==0 and val(5)==13 and counts()==(1,0,1,0,0,1))
for index,error,label in [(4,5,'open'),(8,2,'missing value'),(8,234,'query buffer error'),(9,6,'close')]:
 reset(c0=1);call('Config',index,error);call('Load');check('load error '+label,val(3)==val(16)==0 and val(5)==error and counts()[3]==0)
reset(c0=1,c11=1);call('Load');check('null successful open refused',val(3)==0 and val(5)==6 and counts()[5]==0)
for value in (256,0xffffffff):
 reset(c0=1);call('Load');before=counts();check('invalid save range '+str(value),call('Save',value)==0 and counts()==before and val(0)==128 and val(3)==1 and val(5)==87)
for index,error,label,wrote,closes in [(5,5,'create',0,1),(6,5,'set',0,2),(7,50,'flush',1,2),(8,5,'readback',1,2),(9,6,'close',1,2)]:
 reset(c0=1);call('Load');call('Config',index,error);check('save error '+label,call('Save',255)==0 and val(1)==255 and val(2)==1 and val(5)==error and val(7)==wrote and val(4)==(3 if wrote else 2) and val(3)==(0 if wrote else 1))
 check('save error closes acquired handle '+label,counts()[5]==closes)
reset(c0=1);call('Load');call('Config',10,1);check('mismatched readback unverified',call('Save',255)==0 and val(3)==0 and val(7)==1 and val(5)==13 and val(8)==255)
for malformed in (1,2,3):
 reset(c0=1);call('Load');call('Config',12,malformed);check('malformed readback '+str(malformed),call('Save',255)==0 and val(3)==0 and val(4)==3 and val(5)==13 and counts()[5]==2)
reset(c0=1);call('Load');call('Config',8,5);call('Config',9,6);call('Save',255);check('primary failure preserved alongside close failure',val(5)==5 and val(6)==6 and val(3)==0)
reset(c0=1);call('Load');call('Choose',0);call('Cancel');check('cancel verified draft restores stored preference',val(0)==val(1)==128 and val(2)==0 and counts()[3]==0)
reset(c11=1);check('null created handle refused without invalid close',call('Save',0)==0 and val(5)==6 and counts()==(0,1,0,0,0,0))
reset();call('Nulls');check('null object APIs do not access registry',counts()==(0,0,0,0,0,0))
assert all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==value for name,value in source_pins.items()),'Source changed during validation'
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'sourceFilesSHA256':source_pins,
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Actual ARMv4T registry preference implementation; fixture registry APIs validate exact contracts and fault/cleanup paths. No display-driver or startup calls exist in this module. Original-ROM registry persistence and power-loss durability require independent evidence.',
 'nativeRegistryTested':False,'physicalHardwareTested':False,'automaticHardwareWrite':False}
(HERE.parent/'GMarket-replacement-v1-candidate/brightness-settings-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases)}))
