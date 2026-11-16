// SPDX-License-Identifier: MIT
// Private host only: OMAP3530 MUSB register model whose peer is a REAL USB
// device reached through a TCP bridge (WSL + usbipd + libusb helper).
// No guest-ROM changes. Env AZERA_PHYS_USB=host:port selects the bridge.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "omap3530_prcm_stub_block.h"
#include "azera_carplay_musb_ep0.h"
#include "../../jit/guest_cycle_clock.h"
#include "../../jit/arm/arm_cpu.h"
#include "../../core/fatal.h"
#include "../../cpu/emulated_memory.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <thread>
#include <vector>
#pragma comment(lib,"ws2_32.lib")
namespace {
struct BridgeMsg{uint8_t op=0,ep=0,status=0,flags=0;uint32_t id=0;std::vector<uint8_t>data;};
class Bridge{
public:
 bool Open(const std::string&spec){WSADATA w;if(WSAStartup(MAKEWORD(2,2),&w))return false;
  auto colon=spec.rfind(':');host=spec.substr(0,colon);port=spec.substr(colon+1);
  reader=std::thread([this]{Run();});return true;}
 // Synchronous control transfer. Returns false on stall/error/detach/timeout.
 bool Control(const std::vector<uint8_t>&setup,const std::vector<uint8_t>&out,std::vector<uint8_t>&in){
  std::unique_lock<std::mutex>lock(mu);if(!online)return false;const uint32_t id=++next_id;control_done=false;
  std::vector<uint8_t>payload(setup);payload.insert(payload.end(),out.begin(),out.end());
  if(!SendLocked(1,0,id,payload))return false;
  if(!cv.wait_for(lock,std::chrono::milliseconds(6000),[&]{return control_done&&control_id==id;}))return false;
  in=control_data;return control_ok;}
 void Out(uint8_t ep,const std::vector<uint8_t>&data){std::lock_guard<std::mutex>lock(mu);if(online)SendLocked(2,ep,++next_id,data);}
 // Notify the peer of a bus event (op 4 = port reset asserted). Real-USB bridge ignores it.
 void Event(uint8_t op){std::lock_guard<std::mutex>lock(mu);if(online)SendLocked(op,0,++next_id,{});}
 void Want(uint8_t ep,uint16_t max){std::lock_guard<std::mutex>lock(mu);if(online){std::vector<uint8_t>p{uint8_t(max),uint8_t(max>>8)};SendLocked(3,ep,++next_id,p);}}
 std::deque<BridgeMsg>Drain(){std::lock_guard<std::mutex>lock(mu);std::deque<BridgeMsg>out;out.swap(inbox);return out;}
 std::atomic<bool>stop{false};
private:
 std::string host,port;SOCKET s=INVALID_SOCKET;std::thread reader;std::mutex mu;std::condition_variable cv;
 std::deque<BridgeMsg>inbox;uint32_t next_id=0,control_id=0;bool control_done=false,control_ok=false,online=false;std::vector<uint8_t>control_data;
 bool SendLocked(uint8_t op,uint8_t ep,uint32_t id,const std::vector<uint8_t>&p){uint8_t h[12]={op,ep,0,0};std::memcpy(h+4,&id,4);uint32_t n=uint32_t(p.size());std::memcpy(h+8,&n,4);
  if(!SendAll(h,12)||(n&&!SendAll(p.data(),n))){online=false;return false;}return true;}
 bool SendAll(const uint8_t*p,size_t n){while(n){int k=send(s,reinterpret_cast<const char*>(p),int(n),0);if(k<=0)return false;p+=k;n-=size_t(k);}return true;}
 bool RecvAll(uint8_t*p,size_t n){while(n){int k=recv(s,reinterpret_cast<char*>(p),int(n),0);if(k<=0)return false;p+=k;n-=size_t(k);}return true;}
 void Run(){
  while(!stop){
   addrinfo hints{},*res=nullptr;hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;
   if(getaddrinfo(host.c_str(),port.c_str(),&hints,&res)||!res){std::this_thread::sleep_for(std::chrono::milliseconds(500));continue;}
   SOCKET c=socket(res->ai_family,res->ai_socktype,res->ai_protocol);
   if(c==INVALID_SOCKET||connect(c,res->ai_addr,int(res->ai_addrlen))){if(c!=INVALID_SOCKET)closesocket(c);freeaddrinfo(res);std::this_thread::sleep_for(std::chrono::milliseconds(500));continue;}
   freeaddrinfo(res);BOOL nd=TRUE;setsockopt(c,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&nd),sizeof nd);
   {std::lock_guard<std::mutex>lock(mu);s=c;online=true;}
   bool got=false;
   for(;;){uint8_t h[12];if(!RecvAll(h,12))break;got=true;BridgeMsg m;m.op=h[0];m.ep=h[1];m.status=h[2];m.flags=h[3];std::memcpy(&m.id,h+4,4);uint32_t n;std::memcpy(&n,h+8,4);
    if(n>(1u<<20))break;m.data.resize(n);if(n&&!RecvAll(m.data.data(),n))break;
    std::lock_guard<std::mutex>lock(mu);
    if(m.op==1){if(m.id==next_id){control_id=m.id;control_ok=m.status==0;control_data=std::move(m.data);control_done=true;cv.notify_all();}}
    else inbox.push_back(std::move(m));}
   {std::lock_guard<std::mutex>lock(mu);online=false;closesocket(c);s=INVALID_SOCKET;if(got){BridgeMsg gone;gone.op=0x11;inbox.push_back(gone);}control_done=true;control_ok=false;control_id=next_id;cv.notify_all();}
  }
 }
};
class Omap3530Musb : public Omap3530PrcmStubBlock {
public:
 using Omap3530PrcmStubBlock::Omap3530PrcmStubBlock;
 uint32_t MmioBase()const override{return 0x480ab000u;}
 uint32_t MmioSize()const override{return 0x500;}
 void OnReady()override{
  Omap3530PrcmStubBlock::OnReady();clock=&emu_.Get<GuestCycleClock>();
  char*path=nullptr;size_t length=0;std::string spec="127.0.0.1:47123";
  if(!_dupenv_s(&path,&length,"AZERA_PHYS_USB")&&path&&*path)spec=path;std::free(path);
  model.physical=true;
  model.irq=[this](bool high){if(high==irq_high)return;irq_high=high;if(high)emu_.Get<IrqController>().AssertIrq(92);else emu_.Get<IrqController>().DeAssertIrq(92);};
  model.dma_irq=[this](bool high){if(high==dma_irq_high)return;dma_irq_high=high;if(high)emu_.Get<IrqController>().AssertIrq(93);else emu_.Get<IrqController>().DeAssertIrq(93);};
  model.dma_read=[this](uint32_t address,uint8_t*out,uint32_t n){auto*p=emu_.Get<EmulatedMemory>().TryTranslateRange(address,n,false);if(!p)return false;std::memcpy(out,p,n);return true;};
  model.dma_write=[this](uint32_t address,const uint8_t*in,uint32_t n){auto*p=emu_.Get<EmulatedMemory>().TryTranslateRange(address,n,true);if(!p)return false;std::memcpy(p,in,n);return true;};
  model.trace=[this](const std::string&s){if(s.find("port reset asserted")!=std::string::npos)bridge.Event(4);if(traces++<4000)LOG(Board,"PHYS_USB %s\n",s.c_str());};
  model.phys_control=[this](const std::vector<uint8_t>&setup,const std::vector<uint8_t>&out,std::vector<uint8_t>&in){bool ok=bridge.Control(setup,out,in);
   LOG(Board,"PHYS_USB control %02X %02X -> %s bytes=%u\n",setup[0],setup[1],ok?"ok":"STALL/err",unsigned(in.size()));return ok;};
  model.phys_out=[this](uint8_t ep,const std::vector<uint8_t>&d){bridge.Out(ep,d);};
  model.phys_want=[this](uint8_t ep,uint16_t max){bridge.Want(ep,max);};
  if(!bridge.Open(spec))emu_.Get<Fatal>().Die("Physical USB bridge: Winsock init failed");
  event=clock->Add([this]{Poll();Arm();});Arm();LOG(Board,"PHYS_USB physical passthrough MUSB; bridge %s\n",spec.c_str());
 }
 uint32_t ReadWord(uint32_t a)override{return Read(a,4);}
 uint16_t ReadHalf(uint32_t a)override{return uint16_t(Read(a,2));}
 uint8_t ReadByte(uint32_t a)override{return uint8_t(Read(a,1));}
 void WriteWord(uint32_t a,uint32_t v)override{Write(a,v,4);}
 void WriteHalf(uint32_t a,uint16_t v)override{Write(a,v,2);}
 void WriteByte(uint32_t a,uint8_t v)override{Write(a,v,1);}
 void SaveState(StateWriter&)override{emu_.Get<Fatal>().Die("Physical USB passthrough snapshots are not implemented");}
 void RestoreState(StateReader&)override{emu_.Get<Fatal>().Die("Physical USB passthrough snapshots are not implemented");}
protected:
 const char*Label()const override{return "Physical MUSB passthrough";}
 const char*RegisterName(uint32_t)const override{return nullptr;}
private:
 AzeraUsbLab::MusbEp0 model;Bridge bridge;GuestCycleClock*clock=nullptr;GuestCycleClock::Event*event=nullptr;
 uint32_t traces=0;bool irq_high=false,dma_irq_high=false;
 void Arm(){clock->Arm(event,clock->Cycles()+clock->CpuHz()/2000);}
 std::chrono::steady_clock::time_point ready_at=std::chrono::steady_clock::now()+std::chrono::seconds(18);bool pending_attach=false;std::string pending_info;
 void Poll(){auto msgs=bridge.Drain();std::lock_guard<std::mutex>lock(mu_);
  if(pending_attach&&std::chrono::steady_clock::now()>=ready_at){pending_attach=false;if(model.connected)model.Disconnect();model.Connect(false);window=true;window_n=0;last_setups=model.setups;LOG(Board,"PHYS_USB device attached (deferred until CE USB ready) %s\n",pending_info.c_str());}
  for(auto&m:msgs){
   if(m.op==0x10&&std::chrono::steady_clock::now()<ready_at){pending_attach=true;pending_info.assign(m.data.begin(),m.data.end());}
   else if(m.op==0x10){if(model.connected){model.Disconnect();}model.Connect(false);window=true;window_n=0;last_setups=model.setups;LOG(Board,"PHYS_USB device attached %s\n",std::string(m.data.begin(),m.data.end()).c_str());}
   else if(m.op==0x11){pending_attach=false;if(model.connected)model.Disconnect();LOG(Board,"PHYS_USB device detached\n");}
   else if(m.op==3){model.PhysInject(m.ep,m.data,(m.flags&1)!=0,m.status==1);}
   else if(m.op==2&&m.status){LOG(Board,"PHYS_USB OUT ep%u failed status=%u\n",m.ep,m.status);}
  }}
 // Attach-window register trace: from connect until the first EP0 setup.
 bool window=false;uint32_t window_n=0,last_setups=0;
 void Trace(const char*kind,uint32_t off,uint32_t v,unsigned n){
  if(!window)return;if(model.setups!=last_setups){window=false;LOG(Board,"PHYS_TRACE window closed at first setup\n");return;}
  if(off>=0x20&&off<0x40)return; // FIFO data
  if(window_n++>3000)return;auto*st=emu_.Get<ArmCpu>().State();
  LOG(Board,"PHYS_TRACE %s off=%03X size=%u val=%08X pc=%08X lr=%08X\n",kind,off,n,v,st->gprs[15],st->gprs[14]);}
 uint32_t Read(uint32_t a,unsigned n){std::lock_guard<std::mutex>lock(mu_);uint32_t v=model.Read(a-MmioBase(),n);Trace("R",a-MmioBase(),v,n);return v;}
 void Write(uint32_t a,uint32_t v,unsigned n){std::lock_guard<std::mutex>lock(mu_);Trace("W",a-MmioBase(),v,n);model.Write(a-MmioBase(),v,n);}
};
}
REGISTER_SERVICE(Omap3530Musb);
