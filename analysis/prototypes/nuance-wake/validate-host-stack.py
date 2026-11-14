"""Compile the exact optional host-hook body against mocked read-only CERF APIs.
No emulator run. Tests guarding/one-shot/read bounds, not native stack access.
"""
from pathlib import Path
import json, subprocess, hashlib
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
source = ROOT/'analysis/emulator-tools/cerf-source/cerf/tracing/azera_private/nuance_private_stack.cpp'
lines = source.read_text().splitlines()
for line in lines:
    if line.startswith('#include "'):
        assert (source.parent/line.split('"')[1]).is_file(), line
body = '\n'.join(x for x in lines if not x.startswith('#include "'))
body = body.split('\nnamespace {\n/* Opt-in, read-only file-stream diagnosis.')[0]
prelude = r'''
#include <cstdint>
#include <functional>
#include <optional>
#include <map>
#include <vector>
#include <cassert>
#include <cstdio>
#include <cstdlib>
static unsigned logs=0;
#define LOG(...) (++logs)
#define REGISTER_SERVICE(...)
struct TraceContext {
 const uint32_t* regs; mutable std::vector<uint32_t> reads;
 std::map<uint32_t,uint32_t> memory;
 std::optional<uint32_t> ReadVa32(uint32_t address) const {
  reads.push_back(address); auto i=memory.find(address);
  if(i==memory.end()) return {}; return i->second;
 }
 std::optional<uint8_t> ReadVa8(uint32_t address) const {
  auto value=ReadVa32(address);if(!value)return {};return uint8_t(*value);
 }
};
struct TraceManager {std::function<void(const TraceContext&)> handler;
 void OnPc(uint32_t pc,std::function<void(const TraceContext&)> h){assert(pc==0x8402036c);handler=h;}
};
struct CerfEmulator { TraceManager traces;template<class T>T& Get(){return traces;} };
struct Service {CerfEmulator& emu_;explicit Service(CerfEmulator& e):emu_(e){}
 virtual bool ShouldRegister(){return true;}virtual void OnReady(){};};
'''
main = r'''
int main(){
 _putenv_s("AZERA_NUANCE_PRIVATE_STACK_WINDOW","");
 _putenv_s("AZERA_NUANCE_PRIVATE_STACK_ARM","");
 CerfEmulator e; AzeraPrivateNuanceStack off(e);assert(!off.ShouldRegister());
 _putenv_s("AZERA_NUANCE_PRIVATE_STACK_ARM","one-shot");
 _putenv_s("AZERA_NUANCE_PRIVATE_THREAD","85CC8000");
 for(const char* bad:{"", "-4", "+D5BCF838", " D5BCF838", "0x", "100000000", "D5BCF839", "12340000"}){
  _putenv_s("AZERA_NUANCE_PRIVATE_SP",bad);AzeraPrivateNuanceStack h(e);assert(!h.ShouldRegister());
 }
 _putenv_s("AZERA_NUANCE_PRIVATE_SP","D5BCF838");
 AzeraPrivateNuanceStack hook(e);assert(hook.ShouldRegister());hook.OnReady();
 uint32_t regs[16]={}; regs[4]=0x85CC8000;regs[5]=0x20000000;
 TraceContext c{regs};c.memory[0x8402036c]=0xe3a00001;
 c.memory[0x20000000]=0x41;c.memory[0x20000038]=0xd5bcf838;c.memory[0x20000040]=0x8403a258;
 for(unsigned i=0;i<256;i+=4)c.memory[0xd5bcf838+i]=i;
 regs[4]--;e.traces.handler(c);assert(c.reads.empty() && logs==0);regs[4]++;
 for(auto pair:std::vector<std::pair<uint32_t,uint32_t>>{{0x20000000,0x47},{0x20000038,0xd5bcf000},{0x20000040,0x40eb45fc}}){
  auto old=c.memory[pair.first];c.memory[pair.first]=pair.second;e.traces.handler(c);
  assert(logs==0);for(auto a:c.reads)assert(a<0xd5bcf838 || a>=0xd5bcf938);
  c.memory[pair.first]=old;c.reads.clear();
 }
 e.traces.handler(c);assert(logs==65);
 unsigned stackreads=0;for(auto a:c.reads){if(a>=0xd5bcf838&&a<0xd5bcf938)stackreads++;}
 assert(stackreads==64);const auto prior=c.reads.size();e.traces.handler(c);assert(c.reads.size()==prior && logs==65);
 CerfEmulator e2;AzeraPrivateNuanceStack partial(e2);assert(partial.ShouldRegister());partial.OnReady();
 c.reads.clear();c.memory.erase(0xd5bcf83c);logs=0;e2.traces.handler(c);assert(logs==3);
 stackreads=0;for(auto a:c.reads)if(a>=0xd5bcf838&&a<0xd5bcf938)stackreads++;
 assert(stackreads==2);puts("host hook guard, one-shot, 256-byte bound, unreadable stop: PASS");
 _putenv_s("AZERA_NUANCE_PRIVATE_STACK_WINDOW","bad");
 AzeraPrivateNuanceStack badwindow(e);assert(!badwindow.ShouldRegister());
 _putenv_s("AZERA_NUANCE_PRIVATE_STACK_WINDOW","caller");
 CerfEmulator e3;AzeraPrivateNuanceStack caller(e3);assert(caller.ShouldRegister());caller.OnReady();
 c.reads.clear();logs=0;for(unsigned i=0x180;i<0x280;i+=4)c.memory[0xd5bcf838+i]=i;
 e3.traces.handler(c);assert(logs==65);stackreads=0;
 for(auto a:c.reads)if(a>=0xd5bcf838 && a<0xd5bd0000){assert(a>=0xd5bcf9b8 && a<0xd5bcfab8);stackreads++;}
 assert(stackreads==64);puts("explicit caller window +180..27C, still <=256 bytes: PASS");
}
'''
build = HERE/'build';build.mkdir(exist_ok=True)
cpp = build/'host-stack-fixture.cpp';cpp.write_text(prelude+body+main)
exe = build/'host-stack-fixture.exe'
devcmd = Path('C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/Tools/VsDevCmd.bat')
cmd = f'call "{devcmd}" -no_logo -arch=x64 -host_arch=x64 >nul && cl /nologo /std:c++20 /EHsc /W3 /Fe:"{exe}" "{cpp}"'
r = subprocess.run('cmd /d /s /c "'+cmd+'"',cwd=build,capture_output=True,text=True)
assert r.returncode==0,r.stdout+r.stderr
r = subprocess.run([str(exe)],capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
report = {'scope':'Exact host hook body against mocked read-only TraceContext; no CERF execution or native stack proof.',
 'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'passed':True,'result':r.stdout.strip()}
(HERE/'host-stack-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
