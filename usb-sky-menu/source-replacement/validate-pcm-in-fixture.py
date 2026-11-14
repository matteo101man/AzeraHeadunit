"""Execute the actual host ADC fixture method against guarded memory/faults.
The harness mocks memory mapping and locks, not CE driver or physical input.
"""
from pathlib import Path
import hashlib, json, subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SOURCE = ROOT / 'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_sdma_base.cpp'
BUILD = HERE / 'build/pcm-in-fixture-tests'
BUILD.mkdir(parents=True, exist_ok=True)
fixture_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
producer_hash = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
source = SOURCE.read_text()
begin = source.index('bool Omap3530SdmaBase::AdvanceAzeraMicrophoneFixture() {')
end = source.index('\nbool Omap3530SdmaBase::OfferChannelToSinks', begin)
method = source[begin:end]
harness = r'''
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
namespace std { struct recursive_mutex {};
template<class T> struct lock_guard { lock_guard(T&) {} }; using ::memset; }
struct EmulatedMemory {
    uint8_t bytes[0x4140]; bool writable=true, missing=false;
    uint8_t* TryTranslateRange(uint64_t pa,uint64_t n,bool write) {
        if(missing||!writable||!write||pa!=0x81000000||n!=0x4100) return nullptr;
        return bytes+32;
    }
};
struct Emulator { EmulatedMemory mem;
    template<class T> T& Get() { return mem; }
};
struct Channel { uint32_t ccr=0,csdp=0,cssa=0,cen=0,cfn=0,cicr=0,clnk_ctrl=0,
    cdsa=0,ccen=0,ccfn=0,csac=0,cdac=0,csr=0; bool active=false; };
template<class T> struct Slots { T data[2]{}; size_t size(){return 2;}
    T& operator[](size_t n){return data[n];} };
struct Omap3530SdmaBase {
    std::recursive_mutex state_mu_; Slots<Channel> channels_; Slots<uint8_t> claimed_;
    Emulator emu_; unsigned irqs=0;
    void UpdateIrqLines(){++irqs;}
    bool AdvanceAzeraMicrophoneFixture();
};
'''
harness += method
harness += r'''
static unsigned checks=0;
#define CHECK(x) do { ++checks; if(!(x)){printf("FAIL line %u check %u\n",__LINE__,checks);return 1;} } while(0)
static void reset(Omap3530SdmaBase& s){
    s=Omap3530SdmaBase{}; memset(s.emu_.mem.bytes,0xA5,sizeof s.emu_.mem.bytes);
    Channel& c=s.channels_[0]; c.ccr=0x050840C0; c.csdp=2;c.cssa=0x48074000;
    c.cen=4160;c.cfn=1;c.cicr=0xE;c.clnk_ctrl=0x8000;c.cdsa=0x81000000;
}
static bool same(const Omap3530SdmaBase& s){
    for(auto v:s.emu_.mem.bytes)if(v!=0xA5)return false; return true;
}
static bool guards(const Omap3530SdmaBase& s){
    for(unsigned i=0;i<32;i++)if(s.emu_.mem.bytes[i]!=0xA5||s.emu_.mem.bytes[i+0x4120]!=0xA5)return false;
    return true;
}
int main(){Omap3530SdmaBase s;
    reset(s); CHECK(s.AdvanceAzeraMicrophoneFixture()); CHECK(s.irqs==1);
    CHECK(s.channels_[0].csr==4&&s.channels_[0].cdac==0x81002080&&s.channels_[0].ccen==2080);
    CHECK(guards(s));
    for(unsigned i=0;i<0x4100;i++)CHECK(s.emu_.mem.bytes[32+i]==(i<0x2080?0:0xA5));
    CHECK(!s.AdvanceAzeraMicrophoneFixture()); CHECK(s.irqs==1);
    s.channels_[0].csr=0;CHECK(s.AdvanceAzeraMicrophoneFixture());
    CHECK(s.channels_[0].csr==8&&s.channels_[0].cdac==0x81000000&&s.channels_[0].ccen==0);
    CHECK(guards(s));for(unsigned i=0;i<0x4100;i++)CHECK(s.emu_.mem.bytes[32+i]==0);
    // Unknown/disabled descriptors cannot write bytes or raise interrupts.
    for(unsigned fault=0;fault<14;fault++){
        reset(s); Channel& c=s.channels_[0];
        switch(fault){case 0:c.ccr&=~0x80u;break;case 1:c.ccr^=1;break;
        case 2:c.csdp=1;break;case 3:c.cssa+=8;break;case 4:c.cen--;break;
        case 5:c.cfn=2;break;case 6:c.cicr=8;break;case 7:c.clnk_ctrl=0x8001;break;
        case 8:c.cdsa++;break;case 9:c.cdsa=0xFFFFF000;break;
        case 10:s.claimed_[0]=1;break;case 11:s.emu_.mem.writable=false;break;
        case 12:s.emu_.mem.missing=true;break;case 13:c.csr=8;break;}
        CHECK(!s.AdvanceAzeraMicrophoneFixture());CHECK(same(s));CHECK(s.irqs==0);
    }
    // A stopped channel stays untouched and a new capture begins at half 0.
    reset(s);CHECK(s.AdvanceAzeraMicrophoneFixture());s.channels_[0].ccr&=~0x80u;
    CHECK(!s.AdvanceAzeraMicrophoneFixture());CHECK(s.irqs==1);
    s.channels_[0].ccr|=0x80;s.channels_[0].active=false;s.channels_[0].csr=0;
    CHECK(s.AdvanceAzeraMicrophoneFixture());CHECK(s.channels_[0].csr==4);
    CHECK(guards(s));
    printf("PASS fixture guard checks %u\n",checks);return 0;
}
'''
(BUILD / 'harness.cpp').write_text(harness)
compiler = ROOT / 'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(compiler), 'c++', '-target', 'x86_64-windows-gnu', '-O1',
    str(BUILD / 'harness.cpp'), '-o', str(BUILD / 'guard-test.exe')], check=True)
result = subprocess.run([str(BUILD / 'guard-test.exe')], capture_output=True, text=True, check=True)
assert result.stdout.startswith('PASS fixture guard checks ')
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == fixture_hash
assert hashlib.sha256(Path(__file__).read_bytes()).hexdigest() == producer_hash
report = {'passed': True, 'outcome': result.stdout.strip(),
    'scope': 'Actual host ADC fixture method: exact half boundaries, pending interrupt, disabled/unknown descriptors, memory mapping faults and restart; locks mocked',
    'fixtureSourceSHA256': fixture_hash, 'producerSHA256': producer_hash,
    'descriptorFaultCases': 14, 'stableBytesVerified': True,
    'physicalHardwareTested': False, 'threadSynchronizationTested': False}
(HERE.parent / 'GMarket-replacement-v1-candidate/pcm-in-fixture-guard-validation.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2))
