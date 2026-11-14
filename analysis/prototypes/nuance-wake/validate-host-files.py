"""Exact private file hook compiled against read-only page-walk fixtures. No CERF run."""
from pathlib import Path
import hashlib,json,subprocess,re,sys,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
source=ROOT/'analysis/emulator-tools/cerf-source/cerf/tracing/azera_private/nuance_private_stack.cpp'
s=source.read_text()
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
original=pefile.PE(str(next((ROOT/'My Device').rglob('speechpak_hyundai_api.dll')))).get_memory_mapped_image()
status_pairs=re.findall(r'\{0x([0-9A-Fa-f]+)u,0x([0-9A-Fa-f]+)u\}',s)
assert len(status_pairs)==34
rss_original=pefile.PE(str(next((ROOT/'My Device').rglob('rssoloapi.dll')))).get_memory_mapped_image()
assert struct.unpack_from('<I',rss_original,0x3918)[0]==0xE1A0C00D
resource_original=pefile.PE(str(next((ROOT/'My Device').rglob('comrsrc.dll')))).get_memory_mapped_image()
assert struct.unpack_from('<I',resource_original,0x47EC)[0]==0xE92D4030
for index,(address,opcode) in enumerate(status_pairs):assert struct.unpack_from('<I',original if index<23 else rss_original if index<31 else resource_original,int(address,16))[0]==int(opcode,16)
guard=s[s.index('bool ReadHexGuard'):s.index('/* Disposable native Nuance')]
body=s[s.index('namespace {\n/* Opt-in, read-only file-stream diagnosis.'):]
prelude=r'''
#include <cstdint>
#include <functional>
#include <optional>
#include <map>
#include <vector>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <limits>
#include <type_traits>
static unsigned logs=0;
#define LOG(...) (++logs)
#define REGISTER_SERVICE(...)
struct ArmMmuProbe {
 std::map<uint32_t,uint8_t> memory;std::vector<uint32_t> reads;
 uint8_t* PeekVaToHost(uint32_t a){reads.push_back(a);auto i=memory.find(a);return i==memory.end()?nullptr:&i->second;}
 void word(uint32_t a,uint32_t v){for(unsigned i=0;i<4;i++)memory[a+i]=uint8_t(v>>(i*8));}
};
struct TraceContext;
struct TraceManager {std::map<uint32_t,std::function<void(const TraceContext&)>> handlers;
 void OnPc(uint32_t p,std::function<void(const TraceContext&)> h){handlers[p]=h;}};
struct CerfEmulator {ArmMmuProbe probe;TraceManager traces;
 template<class T>T& Get(){if constexpr(std::is_same_v<T,ArmMmuProbe>)return probe;else return traces;}};
struct TraceContext {CerfEmulator& emu;const uint32_t* regs;};
struct Service {CerfEmulator& emu_;explicit Service(CerfEmulator&e):emu_(e){}
 virtual bool ShouldRegister(){return true;}virtual void OnReady(){};};
'''
main=r'''
constexpr uint32_t BASE=0x40EB0000,OBJ=0x20000000,PATH=0x20001000,STACK=0x20002000;
void env(){_putenv_s("AZERA_NUANCE_PRIVATE_FILES_ARM","bounded");_putenv_s("AZERA_NUANCE_PRIVATE_GUARD_VA","15004");_putenv_s("AZERA_NUANCE_PRIVATE_STAGE_VA","15000");_putenv_s("AZERA_NUANCE_PRIVATE_DLL_BASE","40EB0000");}
void fill(CerfEmulator&e,uint32_t file=0){auto&p=e.probe;
 p.word(0x15004,0x4E505250);p.word(0x15008,0x48595256);p.word(0x15000,0x32);
 p.word(BASE+0x21280,0xE92D40F0);p.word(OBJ,BASE+0x5D3B8);p.word(OBJ+8,PATH);p.word(OBJ+12,file);p.word(OBJ+16,2);
 for(unsigned i=0;i<256;i++){p.memory[PATH+i]='A';p.memory[STACK+i]=uint8_t(i);}}
unsigned count(const std::vector<uint32_t>&r,uint32_t b,uint32_t n){unsigned c=0;for(auto a:r)if(a>=b&&a<b+n)c++;return c;}
void no_private_reads(const CerfEmulator&e){assert(count(e.probe.reads,PATH,256)==0&&count(e.probe.reads,STACK,256)==0);}
int main(){
 env();_putenv_s("AZERA_NUANCE_PRIVATE_FILES_ARM","");CerfEmulator off;AzeraPrivateNuanceFiles h0(off);assert(!h0.ShouldRegister());
 for(const char* name:{"AZERA_NUANCE_PRIVATE_GUARD_VA","AZERA_NUANCE_PRIVATE_STAGE_VA","AZERA_NUANCE_PRIVATE_DLL_BASE"})
  for(const char* bad:{"","-4","+15004"," 15004","0x","100000000","15005","00000004"}){env();_putenv_s(name,bad);AzeraPrivateNuanceFiles h(off);assert(!h.ShouldRegister());}
 uint32_t regs[16]={};regs[0]=OBJ;regs[13]=STACK;regs[14]=BASE+0x1F000;
 for(unsigned stage:{3u,0x31u,0x32u}){env();CerfEmulator ok;fill(ok);ok.probe.word(0x15000,stage);AzeraPrivateNuanceFiles ho(ok);assert(ho.ShouldRegister());ho.OnReady();TraceContext co{ok,regs};ok.traces.handlers[BASE+0x21280](co);assert(count(ok.probe.reads,PATH,256)==256);}
 for(auto pair:std::vector<std::pair<uint32_t,uint32_t>>{{0x15004,0},{0x15008,0},{0x15000,4},{BASE+0x21280,0},{OBJ,0}}){
 env();CerfEmulator e;fill(e);e.probe.word(pair.first,pair.second);AzeraPrivateNuanceFiles h(e);assert(h.ShouldRegister());h.OnReady();assert(e.traces.handlers.size()==28);
  TraceContext c{e,regs};e.traces.handlers[BASE+0x21280](c);no_private_reads(e);}
 env();CerfEmulator missing;fill(missing);missing.probe.memory.erase(0x15004);AzeraPrivateNuanceFiles hm(missing);assert(hm.ShouldRegister());hm.OnReady();TraceContext cm{missing,regs};missing.traces.handlers[BASE+0x21280](cm);no_private_reads(missing);
 env();CerfEmulator e;fill(e);AzeraPrivateNuanceFiles h(e);assert(h.ShouldRegister());h.OnReady();TraceContext c{e,regs};
 h.OnReady();e.traces.handlers[BASE+0x21280](c);assert(count(e.probe.reads,PATH,256)==256&&count(e.probe.reads,STACK,256)==256);
 assert(!e.probe.memory.contains(PATH+256)&&!e.probe.memory.contains(STACK+256));
 for(auto a:e.probe.reads)assert(a!=PATH+256&&a!=STACK+256);
 env();CerfEmulator partial;fill(partial);partial.probe.memory.erase(PATH+8);partial.probe.memory.erase(STACK+4);AzeraPrivateNuanceFiles hp(partial);assert(hp.ShouldRegister());hp.OnReady();TraceContext cp{partial,regs};partial.traces.handlers[BASE+0x21280](cp);
 assert(count(partial.probe.reads,PATH,256)==9&&count(partial.probe.reads,STACK,256)==5);
 env();CerfEmulator many;fill(many,0x3333);AzeraPrivateNuanceFiles hx(many);assert(hx.ShouldRegister());hx.OnReady();TraceContext cx{many,regs};
 for(unsigned i=0;i<40;i++)many.traces.handlers[BASE+0x21280](cx);
 assert(count(many.probe.reads,PATH,256)==32*256&&count(many.probe.reads,STACK,256)==0);
 many.probe.reads.clear();many.probe.word(OBJ+12,0);many.traces.handlers[BASE+0x21280](cx);
 assert(count(many.probe.reads,PATH,256)==256&&count(many.probe.reads,STACK,256)==256);
 many.probe.reads.clear();many.traces.handlers[BASE+0x21280](cx);no_private_reads(many);

 const std::vector<std::pair<uint32_t,uint32_t>> checkpoints={{0xA190,0xE1B03000},{0xA1B4,0xE1B03000},{0xA204,0x1A00000E},{0xA224,0xE1B03000},{0x8124,0xE3500000},{0x8144,0xE3500000},{0x8168,0xE1B01000},{0x398CC,0xE1B01000},{0x39900,0xE1B01000},{0x4e2c4,0xe3500000},{0x4e364,0xe3500000},{0x4e3a4,0xe3500000},{0x4e3d0,0xe3500000},{0x4e3f0,0xe3500000},{0x4e41c,0xe3500000},{0x4e448,0xe3500000},{0x4e474,0xe3500000},{0x4e4a4,0xe3500000},{0x4e518,0xe3500000},{0x4e600,0xe3500000},{0x4e838,0xe3500000},{0x4eb74,0xe3500000},{0x4eba4,0xe3500000}};
 env();CerfEmulator results;fill(results);for(auto p:checkpoints)results.probe.word(BASE+p.first,p.second);AzeraPrivateNuanceFiles hr(results);assert(hr.ShouldRegister());hr.OnReady();TraceContext cr{results,regs};
 for(auto fail:std::vector<std::pair<uint32_t,uint32_t>>{{0x15004,0},{0x15008,0},{0x15000,3},{BASE+0xA190,0}}){auto old=uint32_t(0);for(unsigned i=0;i<4;i++)old|=uint32_t(results.probe.memory[fail.first+i])<<(i*8);results.probe.word(fail.first,fail.second);unsigned before=logs;results.traces.handlers[BASE+0xA190](cr);assert(logs==before);no_private_reads(results);results.probe.word(fail.first,old);}
 unsigned before=logs;for(auto p:checkpoints)results.traces.handlers[BASE+p.first](cr);assert(logs==before+23);no_private_reads(results);
 before=logs;for(unsigned i=0;i<40;i++)results.traces.handlers[BASE+0xA190](cr);assert(logs==before+1);no_private_reads(results);
 auto prior=results.probe.reads.size();results.traces.handlers[BASE+0xA190](cr);assert(results.probe.reads.size()==prior);

 const uint32_t RS=0x40660000,PARAM=0x20010000,STRINGS=0x20011000;
 const std::vector<std::pair<uint32_t,uint32_t>> rsanchors={{0x39BC,0xE59FBB38},{0x3C54,0xE1B08000},{0x3C7C,0xE1B08000},{0x3C90,0xE59D7010},{0x4184,0xE12FFF14},{0x4188,0xE3550000},{0x43BC,0xE1A08000},{0x4418,0xE1A08000}};
 for(auto fail:std::vector<std::pair<uint32_t,uint32_t>>{{BASE+0x67100,0},{BASE+0x67100,RS+0x3919},{RS+0x3918,0}}){
  env();CerfEmulator bad;fill(bad);bad.probe.word(BASE+0x4E600,0xE3500000);bad.probe.word(BASE+0x67100,RS+0x3918);bad.probe.word(RS+0x3918,0xE1A0C00D);bad.probe.word(fail.first,fail.second);AzeraPrivateNuanceFiles hb(bad);assert(hb.ShouldRegister());hb.OnReady();TraceContext cb{bad,regs};regs[0]=0;bad.traces.handlers[BASE+0x4E600](cb);assert(bad.traces.handlers.size()==28);no_private_reads(bad);}
 // Demand-unmapped entry can arm watchers but cannot authorize parameter reads.
 env();CerfEmulator unmapped;fill(unmapped);unmapped.probe.word(BASE+0x4E600,0xE3500000);unmapped.probe.word(BASE+0x67100,RS+0x3918);unmapped.probe.word(RS+0x4184,0xE12FFF14);AzeraPrivateNuanceFiles hu(unmapped);assert(hu.ShouldRegister());hu.OnReady();TraceContext cu{unmapped,regs};regs[0]=0;unmapped.traces.handlers[BASE+0x4E600](cu);assert(unmapped.traces.handlers.size()==37);regs[2]=5;regs[3]=PARAM;unmapped.traces.handlers[RS+0x3918](cu);unmapped.traces.handlers[RS+0x4184](cu);assert(count(unmapped.probe.reads,PARAM,60)==0);unmapped.probe.word(RS+0x3918,0);unmapped.traces.handlers[RS+0x3918](cu);unmapped.traces.handlers[RS+0x4184](cu);assert(count(unmapped.probe.reads,PARAM,60)==0);
 env();CerfEmulator rr;fill(rr);rr.probe.word(BASE+0x4E600,0xE3500000);rr.probe.word(BASE+0x67100,RS+0x3918);rr.probe.word(RS+0x3918,0xE1A0C00D);
 for(auto pair:rsanchors)rr.probe.word(RS+pair.first,pair.second);
 unsigned types[5]={3,6,2,0x16,0x17};for(unsigned i=0;i<5;i++){rr.probe.word(PARAM+i*12,types[i]);rr.probe.word(PARAM+i*12+4,i==2?22:256);rr.probe.word(PARAM+i*12+8,i==2?0xDEADBEEF:STRINGS+i*256);if(i!=2)for(unsigned j=0;j<256;j++)rr.probe.memory[STRINGS+i*256+j]='B';}
 AzeraPrivateNuanceFiles hh(rr);assert(hh.ShouldRegister());hh.OnReady();TraceContext rc{rr,regs};regs[0]=0;rr.traces.handlers[BASE+0x4E600](rc);assert(rr.traces.handlers.size()==37);
 // Every RSS checkpoint is inert until the private entry instruction executes.
 regs[2]=5;regs[3]=PARAM;rr.probe.reads.clear();rr.traces.handlers[RS+0x4184](rc);assert(count(rr.probe.reads,PARAM,60)==0);
 for(auto failure:std::vector<std::pair<uint32_t,uint32_t>>{{0x15004,0},{0x15000,3},{RS+0x3918,0}}){uint32_t old=0;for(unsigned i=0;i<4;i++)old|=uint32_t(rr.probe.memory[failure.first+i])<<(8*i);rr.probe.word(failure.first,failure.second);rr.traces.handlers[RS+0x3918](rc);rr.traces.handlers[RS+0x4184](rc);assert(count(rr.probe.reads,PARAM,60)==0);rr.probe.word(failure.first,old);}
 rr.traces.handlers[RS+0x3918](rc);
 for(auto bad:std::vector<std::pair<uint32_t,uint32_t>>{{0x15004,0},{0x15000,3},{RS+0x4184,0}}){uint32_t old=0;for(unsigned i=0;i<4;i++)old|=uint32_t(rr.probe.memory[bad.first+i])<<(8*i);rr.probe.word(bad.first,bad.second);rr.probe.reads.clear();unsigned before=logs;regs[2]=5;regs[3]=PARAM;rr.traces.handlers[RS+0x4184](rc);assert(logs==before&&count(rr.probe.reads,PARAM,60)==0&&count(rr.probe.reads,STRINGS,1280)==0);rr.probe.word(bad.first,old);}
 rr.probe.reads.clear();regs[2]=6;regs[3]=PARAM;rr.traces.handlers[RS+0x4184](rc);assert(count(rr.probe.reads,PARAM,60)==0);
 rr.probe.reads.clear();regs[2]=5;rr.traces.handlers[RS+0x4184](rc);assert(count(rr.probe.reads,PARAM,60)==60&&count(rr.probe.reads,STRINGS,1280)==1024);assert(count(rr.probe.reads,0xDEADBEEF,256)==0);
 for(unsigned i=0;i<5;i++)assert(count(rr.probe.reads,STRINGS+i*256,256)==(i==2?0:256));assert(count(rr.probe.reads,STRINGS+1280,1)==0);
 rr.probe.reads.clear();rr.probe.memory.erase(PARAM+8);rr.traces.handlers[RS+0x4184](rc);assert(count(rr.probe.reads,PARAM,60)==9&&count(rr.probe.reads,STRINGS,1280)==0);rr.probe.word(PARAM+8,STRINGS);
 unsigned before_r=logs;for(unsigned i=0;i<40;i++)rr.traces.handlers[RS+0x4188](rc);assert(logs==before_r+21);
 auto read_before=rr.probe.reads.size();rr.traces.handlers[RS+0x4184](rc);assert(rr.probe.reads.size()==read_before);

 const uint32_t RESOURCE=0x40770000;
 auto resource_setup=[&](CerfEmulator& z){fill(z);z.probe.word(BASE+0x4E600,0xE3500000);z.probe.word(BASE+0x67100,RS+0x3918);z.probe.word(RS+0x3918,0xE1A0C00D);z.probe.word(RS+0x10078,RESOURCE+0x47EC);z.probe.word(RESOURCE+0x47EC,0xE92D4030);z.probe.word(RESOURCE+0x18E4,0xE1A0C00D);z.probe.word(RESOURCE+0x1A68,0xEB001239);z.probe.word(RESOURCE+0x1A6C,0xE3500000);};
 for(auto bad:std::vector<std::pair<uint32_t,uint32_t>>{{RS+0x10078,0},{RS+0x10078,RESOURCE+0x47ED},{RESOURCE+0x47EC,0}}){env();CerfEmulator z;resource_setup(z);z.probe.word(bad.first,bad.second);AzeraPrivateNuanceFiles hz(z);assert(hz.ShouldRegister());hz.OnReady();TraceContext cz{z,regs};regs[0]=0;z.traces.handlers[BASE+0x4E600](cz);assert(z.traces.handlers.size()==37);no_private_reads(z);}
 env();CerfEmulator resource;resource_setup(resource);AzeraPrivateNuanceFiles rh(resource);assert(rh.ShouldRegister());rh.OnReady();TraceContext zr{resource,regs};regs[0]=0;resource.traces.handlers[BASE+0x4E600](zr);assert(resource.traces.handlers.size()==40);
 for(auto bad:std::vector<std::pair<uint32_t,uint32_t>>{{0x15004,0},{0x15008,0},{0x15000,3},{RESOURCE+0x18E4,0}}){uint32_t old=0;for(unsigned i=0;i<4;i++)old|=uint32_t(resource.probe.memory[bad.first+i])<<(8*i);resource.probe.word(bad.first,bad.second);resource.probe.reads.clear();regs[2]=PATH;unsigned previous=logs;resource.traces.handlers[RESOURCE+0x18E4](zr);assert(logs==previous&&count(resource.probe.reads,PATH,256)==0);resource.probe.word(bad.first,old);}
 for(unsigned anchor:{0x18E4u,0x1A68u}){resource.probe.reads.clear();regs[0]=PATH;regs[2]=PATH;resource.traces.handlers[RESOURCE+anchor](zr);assert(count(resource.probe.reads,PATH,256)==256&&count(resource.probe.reads,PATH+256,1)==0);}
 resource.probe.reads.clear();regs[0]=PATH;resource.traces.handlers[RESOURCE+0x1A6C](zr);assert(count(resource.probe.reads,PATH,256)==0);
 for(unsigned pointer:{0u,0xFFFFFF00u}){resource.probe.reads.clear();regs[2]=pointer;resource.traces.handlers[RESOURCE+0x18E4](zr);assert(count(resource.probe.reads,pointer,256)==0);}
 resource.probe.memory.erase(PATH+8);resource.probe.reads.clear();regs[2]=PATH;resource.traces.handlers[RESOURCE+0x18E4](zr);assert(count(resource.probe.reads,PATH,256)==9);
 unsigned resource_before=logs;for(unsigned i=0;i<60;i++)resource.traces.handlers[RESOURCE+0x1A6C](zr);assert(logs==resource_before+42);resource.probe.reads.clear();resource.traces.handlers[RESOURCE+0x18E4](zr);assert(resource.probe.reads.empty());

 assert(!PrivatePeek32(cx,0xFFFFFFFD));
 puts("PASS: exact private file source, malformed env, magic/stage/opcode/vtable guards, unreadable stop, path/stack bounds, failure after capture cap");
}
'''
build=HERE/'build';build.mkdir(exist_ok=True)
cpp=build/'host-files-fixture.cpp';cpp.write_text(prelude+'namespace {\n'+guard+'}\n'+body+main)
exe=build/'host-files-fixture.exe'
devcmd=Path('C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/Tools/VsDevCmd.bat')
cmd=f'call "{devcmd}" -no_logo -arch=x64 -host_arch=x64 >nul && cl /nologo /std:c++20 /EHsc /W3 /Fe:"{exe}" "{cpp}"'
r=subprocess.run('cmd /d /s /c "'+cmd+'"',cwd=build,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
r=subprocess.run([str(exe)],capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
report={'scope':'Exact private file class and PrivatePeek methods, mocked read-only page walker; no CERF/native file capture claim.','source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'passed':True,'result':r.stdout.strip()}
(HERE/'host-files-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
