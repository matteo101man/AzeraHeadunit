// SPDX-License-Identifier: MIT
// Private host only. No normal-emulator or guest-ROM changes.
#include "omap3530_prcm_stub_block.h"
#include "azera_carplay_musb_ep0.h"
#include "../../jit/guest_cycle_clock.h"
#include "../../jit/arm/arm_cpu.h"
#include "../../core/fatal.h"
#include "../../cpu/emulated_memory.h"
#include <cstdlib>
#include <fstream>
#include <filesystem>
namespace {
class Omap3530Musb : public Omap3530PrcmStubBlock {
public:
 using Omap3530PrcmStubBlock::Omap3530PrcmStubBlock;
 uint32_t MmioBase()const override{return 0x480ab000u;}
 uint32_t MmioSize()const override{return 0x500;}
 void OnReady()override{
  Omap3530PrcmStubBlock::OnReady();clock=&emu_.Get<GuestCycleClock>();
  char*path=nullptr;size_t length=0;if(_dupenv_s(&path,&length,"AZERA_CP_USB_CONTROL")||!path||!*path)emu_.Get<Fatal>().Die("Private USB host requires owned control path");control=path;std::free(path);
  model.irq=[this](bool high){if(high==irq_high)return;irq_high=high;if(high)emu_.Get<IrqController>().AssertIrq(92);else emu_.Get<IrqController>().DeAssertIrq(92);};
  model.dma_irq=[this](bool high){if(high==dma_irq_high)return;dma_irq_high=high;if(high)emu_.Get<IrqController>().AssertIrq(93);else emu_.Get<IrqController>().DeAssertIrq(93);};
  model.dma_read=[this](uint32_t address,uint8_t*out,uint32_t n){auto*p=emu_.Get<EmulatedMemory>().TryTranslateRange(address,n,false);if(!p)return false;std::memcpy(out,p,n);return true;};
  model.dma_write=[this](uint32_t address,const uint8_t*in,uint32_t n){auto*p=emu_.Get<EmulatedMemory>().TryTranslateRange(address,n,true);if(!p)return false;std::memcpy(p,in,n);return true;};
  model.trace=[this](const std::string&s){const bool lifecycle=s.find("NCM synthetic link")!=std::string::npos||s.find("synthetic USB connected")!=std::string::npos||s.find("synthetic USB disconnected")!=std::string::npos;
   if(lifecycle||traces++<256)LOG(Board,"CP_USB_LAB %s\n",s.c_str());};
  model.ethernet_out=[this](const std::vector<uint8_t>&frame){if(!tap_mode)return;
   auto base=std::filesystem::path(control).parent_path();char name[64];sprintf_s(name,"v6-tx-%08x",ether_tx);
   auto tmp=base/(std::string(name)+".tmp"),dest=base/(std::string(name)+".bin");
   {std::ofstream out(tmp,std::ios::binary);out.write(reinterpret_cast<const char*>(frame.data()),frame.size());out.flush();if(!out)emu_.Get<Fatal>().Die("Private Ethernet output failed");}
   std::filesystem::rename(tmp,dest);ether_tx++;LOG(Board,"CP_USB_LAB Ethernet to Linux bytes=%u\n",unsigned(frame.size()));};
  model.stream_out=[this](const std::vector<uint8_t>&packet){if(!iap_mode)return;auto base=std::filesystem::path(control).parent_path();char name[64];sprintf_s(name,"iap-tx-%08x",iap_tx);
   auto tmp=base/(std::string(name)+".tmp"),dest=base/(std::string(name)+".bin");
   {std::ofstream out(tmp,std::ios::binary);if(!packet.empty())out.write(reinterpret_cast<const char*>(packet.data()),packet.size());out.flush();if(!out)emu_.Get<Fatal>().Die("Private iAP2 output failed");}
   std::filesystem::rename(tmp,dest);iap_tx++;LOG(Board,"CP_USB_LAB iAP2 to reference bytes=%u\n",unsigned(packet.size()));};
  event=clock->Add([this]{Poll();Arm();});Arm();LOG(Board,"CP_USB_LAB isolated synthetic Apple peer; awaiting explicit attach\n");
 }
 uint32_t ReadWord(uint32_t a)override{return Read(a,4);}
 uint16_t ReadHalf(uint32_t a)override{return uint16_t(Read(a,2));}
 uint8_t ReadByte(uint32_t a)override{return uint8_t(Read(a,1));}
 void WriteWord(uint32_t a,uint32_t v)override{Write(a,v,4);}
 void WriteHalf(uint32_t a,uint16_t v)override{Write(a,v,2);}
 void WriteByte(uint32_t a,uint8_t v)override{Write(a,v,1);}
 void SaveState(StateWriter&)override{emu_.Get<Fatal>().Die("Private USB fixture snapshots are not implemented");}
 void RestoreState(StateReader&)override{emu_.Get<Fatal>().Die("Private USB fixture snapshots are not implemented");}
protected:
 const char*Label()const override{return "CarPlay MUSB lab";}
 const char*RegisterName(uint32_t)const override{return nullptr;}
private:
 AzeraUsbLab::MusbEp0 model;GuestCycleClock*clock=nullptr;GuestCycleClock::Event*event=nullptr;
 std::string control;uint32_t sequence=0,traces=0,accesses=0,bulk_accesses=0,ether_tx=0,ether_rx=0,iap_tx=0,iap_rx=0;bool irq_high=false,dma_irq_high=false,tap_mode=false,iap_mode=false;
 void Arm(){clock->Arm(event,clock->Cycles()+clock->CpuHz()/20);}
 void Poll(){PollEthernet();PollIap();std::ifstream file(control,std::ios::binary);uint32_t cmd[3]={};if(!file.read(reinterpret_cast<char*>(cmd),sizeof cmd))return;
  if(cmd[0]!=0x43505541u||!cmd[1]||cmd[1]==sequence||cmd[2]<1||cmd[2]>11)return;sequence=cmd[1];
  if(cmd[2]==1)model.Connect(false);else if(cmd[2]==2)model.Disconnect();else if(cmd[2]==6)model.SetNcmLink(false);else if(cmd[2]==8)model.SetNcmLink(true);else {model.composite=cmd[2]==11;tap_mode=cmd[2]==9||model.composite;iap_mode=cmd[2]==10||model.composite;model.stream_passthrough=iap_mode;model.ethernet_passthrough=tap_mode;model.bulk_loopback=cmd[2]>=4;model.ncm_loopback=cmd[2]==5||cmd[2]==7||tap_mode;model.network_peer=cmd[2]==7||tap_mode;model.Connect(true);}
  LOG(Board,"CP_USB_LAB control seq=%u verb=%u\n",sequence,cmd[2]);
 }
 void PollEthernet(){if(!tap_mode)return;auto base=std::filesystem::path(control).parent_path();
  for(unsigned burst=0;burst<8;burst++){char name[64];sprintf_s(name,"v6-rx-%08x.bin",ether_rx);auto path=base/name;std::ifstream in(path,std::ios::binary);
   if(!in)return;std::vector<uint8_t>frame((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());in.close();
   if(!model.InjectEthernet(frame))return;std::filesystem::remove(path);ether_rx++;LOG(Board,"CP_USB_LAB Ethernet from Linux bytes=%u\n",unsigned(frame.size()));
  }
 }
 void PollIap(){if(!iap_mode)return;auto base=std::filesystem::path(control).parent_path();
  for(unsigned burst=0;burst<8;burst++){char name[64];sprintf_s(name,"iap-rx-%08x.bin",iap_rx);auto path=base/name;std::ifstream in(path,std::ios::binary);
   if(!in)return;std::vector<uint8_t>packet((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());in.close();
   if(!model.InjectStream(packet))return;std::filesystem::remove(path);iap_rx++;LOG(Board,"CP_USB_LAB iAP2 from reference bytes=%u\n",unsigned(packet.size()));
  }
 }
 uint32_t Read(uint32_t a,unsigned n){std::lock_guard<std::mutex>lock(mu_);auto off=a-MmioBase();uint32_t v=model.Read(off,n);
  if(accesses++<160||(model.bulk_loopback&&((off>=0x110&&off<0x300)||(off>=0x24&&off<0x40)||(off>=0x10&&off<0x20))&&bulk_accesses++<300))LOG(Board,"CP_USB_LAB read off=%03X size=%u value=%08X pc=%08X\n",off,n,v,emu_.Get<ArmCpu>().State()->gprs[15]);return v;}
 void Write(uint32_t a,uint32_t v,unsigned n){std::lock_guard<std::mutex>lock(mu_);auto off=a-MmioBase();
  if(accesses++<160||(model.bulk_loopback&&((off>=0x110&&off<0x300)||(off>=0x24&&off<0x40)||(off>=0x10&&off<0x20))&&bulk_accesses++<300))LOG(Board,"CP_USB_LAB write off=%03X size=%u value=%08X pc=%08X\n",off,n,v,emu_.Get<ArmCpu>().State()->gprs[15]);model.Write(off,v,n);}
};
}
REGISTER_SERVICE(Omap3530Musb);
