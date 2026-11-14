"""Compile actual DSS/scan code with fixture service/MMIO infrastructure; no ROM boot."""
from pathlib import Path
import hashlib,json,re,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];CERF=ROOT/'analysis/emulator-tools/cerf-source/cerf'
BUILD=HERE/'build/display-shadow-tests';BUILD.mkdir(parents=True,exist_ok=True)
paths=['core/tick_scale.h','socs/cycle_anchored_counter.h','socs/cycle_anchored_counter.cpp','socs/rated_tick_count.h','socs/rated_tick_count.cpp','socs/raster_scan_clock.h','socs/raster_scan_clock.cpp','socs/raster_scan_peripheral.h','socs/raster_scan_peripheral.cpp','socs/omap3530/omap3530_dss.h','socs/omap3530/omap3530_dss.cpp','lcd/lcd_pixel_expand.h','core/byte_order.h','socs/omap3530/omap3530_dss_renderer.cpp']
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
hashes={p:digest(CERF/p) for p in paths};producer=digest(Path(__file__))
def clean(p):return re.sub(r'^\s*#(?:include|pragma)[^\n]*\n','',(CERF/p).read_text(),flags=re.M)
def remove_function(s,name):
 start=s.index(name);start=s.rfind('\n',0,start)+1;brace=s.index('{',start);depth=1;end=brace+1
 while depth:
  if s[end]=='{':depth+=1
  elif s[end]=='}':depth-=1
  end+=1
 return s[:start]+s[end:]
fixture=r'''
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
#include <mutex>
#include <map>
#include <string>
#include <cstring>
#include <stdexcept>
#include <algorithm>
#include <numeric>
#include <cstdio>
#include <type_traits>
#include <bit>
#define LOG(...) ((void)0)
#define REGISTER_SERVICE(...) 
#define REGISTER_SERVICE_AS(...)
#define CERF_FATAL_RUNTIME_ERROR 1
[[noreturn]]void CerfFatalExit(int){throw std::runtime_error("renderer format");}
struct StateWriter {std::map<std::string,std::vector<uint8_t>> data;void WriteBytes(const char*n,const void*p,size_t s){auto*b=(const uint8_t*)p;data[n]=std::vector<uint8_t>(b,b+s);}template<class T>void Write(const char*n,T v){WriteBytes(n,&v,sizeof v);}};
struct StateReader {StateWriter&source;void ReadBytes(const char*n,void*p,size_t s){const auto&b=source.data.at(n);if(b.size()!=s)throw std::runtime_error("size");memcpy(p,b.data(),s);}template<class T>void Read(const char*n,T&v){ReadBytes(n,&v,sizeof v);}};
struct Fatal {template<class...T>[[noreturn]]void Die(const char*s,T...){throw std::runtime_error(s);}};
struct IrqController {int level=0;void AssertIrq(int){level=1;}void DeAssertIrq(int){level=0;}};
struct HostWindow {int resize_count=0;std::function<void()>on_resize;void OnLcdEnabled(){++resize_count;if(on_resize)on_resize();}};
struct GuestCycleClock {struct Rate{uint64_t num=0,den=1;};struct Event{uint64_t at=0;bool armed=false;std::function<void()>fn;};uint64_t now=0;Rate ClockRate(){return {1000,1};}uint64_t Cycles(){return now;}Event*Add(std::function<void()>fn){auto*p=new Event;p->fn=fn;return p;}void RegisterRateListener(std::function<void()>){ }void Arm(Event*p,uint64_t c){p->at=c;p->armed=true;}void Disarm(Event*p){p->armed=false;}};
struct Omap3530CmDss {bool Dss1FclkEnabled(){return true;}GuestCycleClock::Rate Dss1AlwonFclk(){return {100,1};}};
struct CerfEmulator {template<class T>T&Get(){if constexpr(std::is_constructible_v<T,CerfEmulator&>){static T value(*this);return value;}else{static T value;return value;}}template<class T>T*TryGet(){return &Get<T>();}};
struct Peripheral {CerfEmulator&emu_;Peripheral(CerfEmulator&e):emu_(e){}virtual~Peripheral(){}virtual bool ShouldRegister(){return true;}virtual void OnReady(){}virtual uint32_t MmioBase()const{return 0;}virtual uint32_t MmioSize()const{return 0;}virtual uint32_t ReadWord(uint32_t){return 0;}virtual uint16_t ReadHalf(uint32_t){return 0;}virtual void WriteWord(uint32_t,uint32_t){}virtual void SaveState(StateWriter&){}virtual void RestoreState(StateReader&){}virtual void PostRestore(){}void HaltUnsupportedAccess(const char*,uint32_t,uint32_t){throw std::runtime_error("access");}};
enum class SocId{Omap3530};struct BoardContext{SocId GetSocId(){return SocId::Omap3530;}};
struct EmulatedMemory{uint32_t base=0x90000000;std::vector<uint8_t>data=std::vector<uint8_t>(0x800000);uint8_t*TryTranslateRange(uint64_t p,uint64_t n){if(p<base||n>data.size()||p-base>data.size()-n)return nullptr;return data.data()+size_t(p-base);}uint8_t*TryTranslate(uint32_t p){return TryTranslateRange(p,1);}};
struct LcdContentLatch{bool Latched(){return false;}bool ProbeAndLatch(const uint8_t*p,size_t n){return p&&n;}bool ProbeAndLatch(EmulatedMemory&m,uint32_t p,size_t n){return ProbeAndLatch(m.TryTranslateRange(p,n),n);}};
struct PanelFrameRenderer:Peripheral{using Peripheral::Peripheral;LcdContentLatch latch_;virtual void PresentedSize(uint32_t&,uint32_t&)=0;virtual bool HasFrame()=0;virtual void RenderInto(uint32_t*,uint32_t,uint32_t)=0;};
'''
parts=[fixture]
for p in paths:
 text=clean(p)
 if p.endswith('omap3530_dss.cpp'):
  text=remove_function(text,'bool Omap3530Dss::ShouldRegister()');text=remove_function(text,'void Omap3530Dss::OnReady()')
  text+='\nbool Omap3530Dss::ShouldRegister(){return true;}void Omap3530Dss::OnReady(){}\n'
 if p.endswith('.h'):text=text.replace('private:','public:').replace('protected:','public:')
 parts.append(text)
parts.append(r'''
static int checks;static void check(const char*n,bool ok){if(!ok){fprintf(stderr,"FAILED: %s\n",n);throw std::runtime_error(n);}checks++;}
#ifdef CERF_AZERA_BRIGHTNESS_PEER
int main(){CerfEmulator emu;auto&d=emu.Get<Omap3530Dss>();auto&clock=emu.Get<GuestCycleClock>();d.cm_dss_=&emu.Get<Omap3530CmDss>();d.AttachScanClock();d.ApplyDispcScanResetsLocked();
 const uint32_t base=d.MmioBase()+0x400;
 d.WriteWord(base+0x68,0x100);d.WriteWord(base+0x7c,0x10007);d.WriteWord(base+0x80,0x90000000);d.WriteWord(base+0xa0,0xd);
 d.WriteWord(base+0x40,9);check("initial setup active",d.GetGuestW()==8&&d.GetGuestH()==2&&d.GetFbPa()==0x90000000);
 uint64_t edge=0;d.scan_.EdgeCycle(0,edge);check("initial VFP scheduled",edge==660);
 d.WriteWord(base+0x64,0x05f05f3e);d.WriteWord(base+0x70,0x10004);d.WriteWord(base+0x7c,0x3000f);d.WriteWord(base+0x80,0x91000000);d.WriteWord(base+0xa0,0x11);
 check("pending CPU reads",d.ReadWord(base+0x64)==0x05f05f3e&&d.ReadWord(base+0x70)==0x10004);
 check("no GO leaves active frame renderer unchanged",d.ScanFrameLocked().edge[0]==33&&d.GetGuestW()==8&&d.GetFbPa()==0x90000000&&d.GetGfxFormat()==6);
 clock.now=660;d.ReadWord(base+0x40);check("VFP without GO cannot latch",d.LcdRegisterLocked(0x64)==0&&d.GetGuestW()==8);
 clock.now=700;d.WriteWord(base+0x40,0x29);check("GO pending schedules latch with IRQ disabled",d.event_->armed&&d.event_->at>700&&(d.ReadWord(base+0x40)&0x20));
 d.scan_.EdgeCycle(d.edges_done_,edge);while((d.edges_done_%d.scan_.EdgesPerFrame())!=0){clock.now=edge;d.ReadWord(base+0x40);d.scan_.EdgeCycle(d.edges_done_,edge);}
 clock.now=edge+7;d.ReadWord(base+0x40);
 check("GO clears only after atomic VFP latch",!(d.dispc_[0x40/4]&0x20)&&d.LcdRegisterLocked(0x64)==0x05f05f3e&&d.LcdRegisterLocked(0x70)==0x10004);
 check("renderer frame and graphics latch together",d.GetGuestW()==16&&d.GetGuestH()==4&&d.GetFbPa()==0x91000000&&d.GetGfxFormat()==8);
 uint64_t finish=0;d.scan_.EdgeCycle(d.edges_done_,finish);check("new divisor VFP duration uses exact scheduled cycle",finish==edge+271*40);
 check("late observation retains exact VFP phase",d.scan_.TickInFrame(edge)==5*271);
 StateWriter snapshot;d.SaveState(snapshot);const uint64_t pending_finish=finish;
 d.WriteWord(base+0x64,0x10);d.WriteWord(base+0x40,0x29);StateWriter pending;d.SaveState(pending);
 d.dispc_[0x64/4]=123;d.lcd_active_[0x64/4]=456;StateReader input{pending};d.RestoreState(input);d.PostRestore();
 check("restore keeps distinct pending and active banks",d.dispc_[0x64/4]==0x10&&d.LcdRegisterLocked(0x64)==0x05f05f3e&&(d.dispc_[0x40/4]&0x20));
 check("restore retains GO scheduling and scan position",d.event_->armed&&d.scan_.TickInFrame(clock.now)==5*271);
 /* An invalid pending divisor must not perturb the active scan. It remains
    a genuine unsupported configuration if software later commits it. */
 StateReader again{snapshot};d.RestoreState(again);d.PostRestore();d.WriteWord(base+0x70,0x10001);
 check("invalid pending divisor cannot alter active tick rate",d.LcdRegisterLocked(0x70)==0x10004&&d.UnmodelledLcdLocked()==nullptr);
 d.WriteWord(base+0x40,0x29);bool invalid=false;
 try{d.scan_.EdgeCycle(d.edges_done_,edge);while((d.edges_done_%d.scan_.EdgesPerFrame())!=0){clock.now=edge;d.ReadWord(base+0x40);d.scan_.EdgeCycle(d.edges_done_,edge);}clock.now=edge;d.ReadWord(base+0x40);}catch(const std::runtime_error&){invalid=true;}
 check("unsupported committed divisor still halts",invalid);
 /* Fresh zero-VFP output: pending VFP=0 latches at old VFP boundary,
    generates coincident end once and schedules a full new frame. */
 clock.now=1547;StateReader original{snapshot};d.RestoreState(original);d.PostRestore();clock.now= pending_finish;d.ReadWord(base+0x40);
 d.WriteWord(base+0x68,0);d.WriteWord(base+0x40,0x29);d.scan_.EdgeCycle(d.edges_done_,edge);clock.now=edge+3;d.ReadWord(base+0x40);
 check("zero VFP GO cleared and VSYNC set",!(d.dispc_[0x40/4]&0x20)&&(d.dispc_[0x18/4]&2)&&d.VfpLinesLocked()==0);
 d.scan_.EdgeCycle(d.edges_done_,finish);check("zero VFP rebases next frame without skipped boundary",finish==edge+5*271*40&&finish>clock.now);
 d.WriteWord(base+0x40,8);clock.now=finish;d.ReadWord(base+0x40);check("LCD disable retains end frame stop and FRAMEDONE",!d.ScanActiveLocked()&&(d.dispc_[0x18/4]&1));
 d.WriteWord(base+0x7c,0x1df031f);d.WriteWord(base+0x8c,0x1df031f);d.WriteWord(base+0x88,0);d.WriteWord(base+0xac,1601);d.WriteWord(base+0xb0,1);d.WriteWord(base+0x80,0x90000000);d.WriteWord(base+0xa0,13);d.WriteWord(base+0x40,9);
 auto s=d.GetLcdGraphicsSnapshot();GraphicsSpan span{};check("original DDI stride 3200 and bounded span",GraphicsAddressSpan(s,span)&&span.row_step==3200&&span.pixel_step==2&&span.bytes==1534400&&s.graphics_w==800&&s.graphics_h==480);
 auto&memory=emu.Get<EmulatedMemory>();auto put=[&](size_t p,uint16_t v){memory.data[p]=uint8_t(v);memory.data[p+1]=uint8_t(v>>8);};put(0,0xf800);put(1600,0x07e0);put(3200,0x001f);put(479*3200+799*2,0xffff);
 Omap3530DssRenderer renderer(emu);std::vector<uint32_t> image(800*480);renderer.RenderInto(image.data(),800,480);
 check("production renderer honors doubled stride without padding",image[0]==lcd_pixel::Expand565(0xf800)&&image[800]==lcd_pixel::Expand565(0x001f)&&image.back()==lcd_pixel::Expand565(0xffff));
 auto before=d.GetLcdGraphicsSnapshot();d.WriteWord(base+0xac,1);d.WriteWord(base+0xb0,3);d.WriteWord(base+0x8c,0x20003);d.WriteWord(base+0x88,0x10002);
 check("pending geometry increment writes preserve active snapshot",d.GetLcdGraphicsSnapshot().row_inc==before.row_inc&&d.GetLcdGraphicsSnapshot().graphics_w==800&&d.GetLcdGraphicsSnapshot().x==0);
 d.WriteWord(base+0x40,0x29);d.scan_.EdgeCycle(d.edges_done_,edge);clock.now=edge;d.ReadWord(base+0x40);s=d.GetLcdGraphicsSnapshot();
 check("geometry increments latch together",s.row_inc==1&&s.pixel_inc==3&&s.graphics_w==4&&s.graphics_h==3&&s.x==2&&s.y==1);
 std::fill(memory.data.begin(),memory.data.end(),0);put(0,0xf800);put(4,0x001f);put(14,0x07e0);renderer.RenderInto(image.data(),800,480);
 check("production renderer position and nonunit pixel advance",image[802]==lcd_pixel::Expand565(0xf800)&&image[803]==lcd_pixel::Expand565(0x001f)&&image[1602]==lcd_pixel::Expand565(0x07e0)&&image[0]==0);
 s.framebuffer=0x90000006;s.graphics_w=4;s.graphics_h=2;s.pixel_inc=-3;s.row_inc=1;check("signed reverse pixel span is bounded",GraphicsAddressSpan(s,span)&&span.pixel_step==-2&&span.row_step==-4&&span.begin==0x8ffffffc&&span.origin==10);
 s.framebuffer=2;check("negative address underflow rejected",!GraphicsAddressSpan(s,span));s.framebuffer=0xfffffffe;s.pixel_inc=1;s.row_inc=1;check("positive address overflow rejected",!GraphicsAddressSpan(s,span));s.framebuffer=0x90000000;s.row_inc=0;check("invalid zero increment rejected",!GraphicsAddressSpan(s,span));
 d.WriteWord(base+0x80,0x907fffff);d.WriteWord(base+0x40,0x29);d.scan_.EdgeCycle(d.edges_done_,edge);clock.now=edge;d.ReadWord(base+0x40);check("content probe rejects unbacked framebuffer span",!renderer.HasFrame());renderer.RenderInto(image.data(),800,480);check("unbacked render leaves cleared image",std::all_of(image.begin(),image.end(),[](uint32_t p){return p==0;}));
 /* Original driver enables the reset 1x1 panel, then programs its full size.
    Exercise the real event callback and both MMIO catchup paths; the host
    fixture synchronously reads size to catch accidental mutex reentrancy. */
 d.StopScanLocked();d.ApplyDispcScanResetsLocked();clock.now=0;
 auto&host=emu.Get<HostWindow>();host.resize_count=0;uint32_t host_w=0,host_h=0;bool unlocked=true;
 host.on_resize=[&]{bool free=d.state_mtx_.try_lock();unlocked&=free;if(free){d.state_mtx_.unlock();host_w=d.GetGuestW();host_h=d.GetGuestH();}};
 d.WriteWord(base+0x40,9);check("initial enabled host surface is 1x1",host.resize_count==1&&host_w==1&&host_h==1);
 d.WriteWord(base+0x68,0x100);d.WriteWord(base+0x7c,0x1df031f);
 check("pending size writes do not resize host",host.resize_count==1&&host_w==1&&host_h==1);
 d.WriteWord(base+0x40,0x29);check("GO command does not resize before VFP",host.resize_count==1);
 clock.now=d.event_->at;d.event_->fn();
 check("scheduled GO event resizes late panel to 800x480",host.resize_count==2&&host_w==800&&host_h==480&&!(d.dispc_[0x40/4]&0x20));
 d.WriteWord(base+0x40,0x29);clock.now=d.event_->at;d.event_->fn();check("unchanged GO panel emits no extra resize",host.resize_count==2);
 d.WriteWord(base+0x7c,0x1df027f);d.WriteWord(base+0x40,0x29);clock.now=d.event_->at;d.ReadWord(base+0x40);
 check("MMIO read catchup delivers committed panel resize",host.resize_count==3&&host_w==640&&host_h==480);
 d.WriteWord(base+0x7c,0x1df031f);d.WriteWord(base+0x40,0x29);clock.now=d.event_->at;d.WriteWord(base+0x18,2);
 check("MMIO write catchup delivers committed panel resize",host.resize_count==4&&host_w==800&&host_h==480);
 check("all host resize callbacks run outside DSS mutex",unlocked);
 StateWriter sized;d.SaveState(sized);host_w=1;host_h=1;StateReader sized_input{sized};d.RestoreState(sized_input);d.PostRestore();
 check("restore resynchronizes host from saved active panel",host.resize_count==5&&host_w==800&&host_h==480&&unlocked);
 host.on_resize={};
 printf("%d production DSS/scan checks passed\n",checks);}
#else
int main(){CerfEmulator emu;auto&d=emu.Get<Omap3530Dss>();auto&clock=emu.Get<GuestCycleClock>();d.cm_dss_=&emu.Get<Omap3530CmDss>();d.AttachScanClock();d.ApplyDispcScanResetsLocked();uint32_t base=d.MmioBase()+0x400;
 d.WriteWord(base+0x68,0x100);d.WriteWord(base+0x7c,0x10007);d.WriteWord(base+0x40,9);bool stopped=false;
 try{d.WriteWord(base+0x64,0x05f05f3e);}catch(const std::runtime_error&){stopped=true;}
 check("normal host timing write remains diagnosed",stopped&&d.dispc_[0x64/4]==0);
 d.WriteWord(base+0x40,0x29);clock.now=660;d.ReadWord(base+0x40);check("normal default callback preserves GO clear",!(d.dispc_[0x40/4]&0x20));
 d.dispc_[0x7c/4]=0x1df031f;d.dispc_[0x80/4]=0x90000000;d.dispc_[0xa0/4]=13;d.dispc_[0xac/4]=1601;d.dispc_[0xb0/4]=1;
 auto&memory=emu.Get<EmulatedMemory>();memory.data[1600]=0xe0;memory.data[1601]=7;memory.data[3200]=0x1f;Omap3530DssRenderer renderer(emu);std::vector<uint32_t> image(800*480);renderer.RenderInto(image.data(),800,480);
 check("normal renderer unchanged contiguous rows",image[800]==lcd_pixel::Expand565(0x07e0)&&image[1600]==lcd_pixel::Expand565(0x001f));
 check("normal host retains only existing enable notification",emu.Get<HostWindow>().resize_count==1);
 printf("%d normal host checks passed\n",checks);}
#endif
''')
(BUILD/'check.cpp').write_text('\n'.join(parts))
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
r=subprocess.run([str(zig),'c++','-std=c++20','-O0','-DCERF_AZERA_BRIGHTNESS_PEER=1',str(BUILD/'check.cpp'),'-o',str(BUILD/'check.exe')],capture_output=True,text=True)
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
r=subprocess.run([str(BUILD/'check.exe')],capture_output=True,text=True)
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
count=int(re.search(r'(\d+) production DSS',r.stdout)[1])
private_output=r.stdout
r=subprocess.run([str(zig),'c++','-std=c++20','-O0',str(BUILD/'check.cpp'),'-o',str(BUILD/'normal.exe')],capture_output=True,text=True)
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
r=subprocess.run([str(BUILD/'normal.exe')],capture_output=True,text=True)
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
normal_count=int(re.search(r'(\d+) normal host',r.stdout)[1])
assert all(digest(CERF/p)==h for p,h in hashes.items()),'Source changed during validation'
report={'passed':True,'compiledProductionHostLogic':True,'caseCount':count,'normalHostCaseCount':normal_count,'sourceFilesSHA256':hashes,'producerScriptSHA256':producer,'originalFactoryDisplayDLLSHA256':digest(ROOT/'analysis/firmware/os-extracted/fs/Windows/ddi.dll'),'scope':'Actual DSS, raster timing and renderer code flattened unchanged into host harness with fixture service, clock event/IRQ, state-byte transport, host window, physical-memory range and content latch infrastructure; excludes DSS OnReady/registration. Private shadow/stride/geometry checks plus normal-host isolation checks. No original-ROM DDI boot or physical display proof.','originalRomTested':False,'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/display-shadow-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(private_output+r.stdout);print(json.dumps({k:report[k] for k in ('passed','caseCount','normalHostCaseCount','scope')},indent=2))
