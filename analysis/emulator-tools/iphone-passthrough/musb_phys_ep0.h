// SPDX-License-Identifier: MIT
// Isolated OMAP3530 MUSB host endpoint-zero model, no guest instruction patches.
// Register layout: TI OMAP35x TRM + Linux v6.12 drivers/usb/musb/musb_regs.h.
#pragma once
#include "descriptors.h"
#include <array>
#include <deque>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>
#include <algorithm>
namespace AzeraUsbLab {
class MusbEp0 {
public:
 std::function<void(bool)> irq;
 std::function<void(bool)> dma_irq;
 std::function<bool(uint32_t,uint8_t*,uint32_t)> dma_read;
 std::function<bool(uint32_t,const uint8_t*,uint32_t)> dma_write;
 std::function<void(const std::string&)> trace;
 std::function<void(const std::vector<uint8_t>&)> ethernet_out;
 bool ethernet_passthrough=false;
 std::function<void(const std::vector<uint8_t>&)> stream_out;
 bool stream_passthrough=false;
 bool connected=false,exposed=false;
 uint8_t address=0,configuration=0;
 uint32_t setups=0,statuses=0,stalls=0,resets=0;
 bool bulk_loopback=false;
 bool ncm_loopback=false;
 bool network_peer=false;
 // ---- Physical passthrough (real device behind the emulator host) ----
 bool physical=false;
 std::function<bool(const std::vector<uint8_t>&,const std::vector<uint8_t>&,std::vector<uint8_t>&)> phys_control;
 std::function<void(uint8_t,const std::vector<uint8_t>&)> phys_out;
 std::function<void(uint8_t,uint16_t)> phys_want;
 uint32_t phys_in_packets=0,phys_out_packets=0;
 void PhysInject(uint8_t ep,const std::vector<uint8_t>&data,bool terminated,bool stall){ep&=15;phys_pending[ep]=false;
  if(!connected)return;
  if(stall)phys_stalled[ep]=true;
  else{const size_t max=phys_maxp[ep]?phys_maxp[ep]:512;size_t pos=0;
   while(pos<data.size()){const size_t n=std::min(max,data.size()-pos);phys_in[ep].emplace_back(data.begin()+pos,data.begin()+pos+n);pos+=n;}
   if(terminated&&(data.empty()||data.size()%max==0))phys_in[ep].emplace_back();
  }
  for(unsigned l=1;l<8;l++)if((U16(0x106+l*16)&0x20)&&(regs[0x100+l*16+12]&15)==ep)ReceiveBulk(l);RunDma();Publish();}
 uint32_t ncm_input_size=0;uint8_t ncm_alt=0,ncm_filter=0;
 bool ncm_crc_selected=false,ncm_format_selected=false;
 bool ncm_link_up=false;uint32_t ncm_notify_packets=0;
 uint32_t bulk_out_packets=0,bulk_in_packets=0,bulk_out_bytes=0,bulk_in_bytes=0;
 MusbEp0(){regs[0x100]=64;regs[0x6c]=0x90;regs[0x6d]=1;regs[0x78]=0x77;regs[0x79]=0x0c;regs[0x10f]=0x04;}
 bool InjectEthernet(const std::vector<uint8_t>&frame){if(!NcmReady()||!ncm_link_up)return false;
  if(frame.size()<14||frame.size()>1514)throw std::runtime_error("NCM injected Ethernet bounds");if(bulk_packets.size()>124)return false;
  QueueEthernet(frame);for(unsigned ep=1;ep<8;ep++)if(U16(0x106+ep*16)&0x20)ReceiveBulk(ep);RunDma();Publish();return true;}
 bool InjectStream(const std::vector<uint8_t>&packet){if(!stream_passthrough||!connected||configuration!=6||!bulk_loopback||ncm_loopback)return false;
  if(packet.size()>512)throw std::runtime_error("iAP2 injected packet bounds");if(bulk_packets.size()>=128)return false;
  bulk_packets.push_back(packet);for(unsigned ep=1;ep<8;ep++)if(U16(0x106+ep*16)&0x20)ReceiveBulk(ep);RunDma();Publish();return true;}
 void Connect(bool show_carplay){exposed=show_carplay;connected=true;address=configuration=0;ClearControl();regs[0xa]|=0x10;Log(physical?"physical USB connected":"synthetic USB connected");Publish();}
 void Disconnect(){if(!connected)return;connected=false;ClearControl();regs[0xa]|=0x20;Log(physical?"physical USB disconnected":"synthetic USB disconnected");Publish();}
 void SetNcmLink(bool up){if(!NcmReady()||up==ncm_link_up)return;ncm_link_up=up;
  ncm_notifications.push_back({0xa1,0,uint8_t(up),0,2,0,0,0});
  if(up){ncm_notifications.push_back({0xa1,0x2a,0,0,2,0,8,0});std::vector<uint8_t>rates;
   for(uint32_t rate:{480000000u,12000000u})for(unsigned i=0;i<4;i++)rates.push_back(uint8_t(rate>>(8*i)));ncm_notifications.push_back(rates);
  }else {bulk_packets.clear();network_out.clear();}Log(up?"NCM synthetic link up":"NCM synthetic link down");
  for(unsigned ep=1;ep<8;ep++)if(U16(0x106+ep*16)&0x20)ReceiveBulk(ep);RunDma();Publish();
 }
 uint32_t Read(uint32_t off,unsigned size){Check(off,size);uint32_t v=0;
  if(off>=0x20&&off<0x40){auto ep=(off-0x20)/4;for(unsigned i=0;i<size;i++){uint8_t b=0;if(!fifo[ep].empty()){b=fifo[ep].front();fifo[ep].pop_front();}v|=uint32_t(b)<<(8*i);}if(ep)Set16(0x108+ep*16,uint32_t(fifo[ep].size()));return v;}
  for(unsigned i=0;i<size;i++){auto a=Alias(off+i);uint8_t b=regs[a];
   if(a==0x60)b=(regs[a]&3)|0x1c|(connected?0x40:0);
   if(a==1)b=(b&~0x10)|((connected&&(b&0x20)&&!(b&8))?0x10:0);
   if(a==0x408)b=1;
   v|=uint32_t(b)<<(8*i);
   if(a==2||a==3||a==4||a==5||a==0xa||a==0x200)regs[a]=0;
  }Publish();return v;
 }
 void Write(uint32_t off,uint32_t value,unsigned size){Check(off,size);
  if(off>=0x20&&off<0x40){auto ep=(off-0x20)/4;if(fifo[ep].size()+size>4096)throw std::runtime_error("MUSB lab FIFO overflow");for(unsigned i=0;i<size;i++)fifo[ep].push_back(uint8_t(value>>(8*i)));return;}
  bool csr=false,power=false;
  for(unsigned i=0;i<size;i++){auto a=Alias(off+i);uint8_t b=uint8_t(value>>(8*i));
   if(a==2||a==3||a==4||a==5||a==0xa||a==0x108||a==0x109)continue;
   if(a==0x404){regs[a]=b&~2u;continue;}
   if(a==0x408)continue;
   if(a==1){power=true;const auto before=regs[a];regs[a]=b&~0x10u;if((b&8)&&!(before&8)){resets++;address=configuration=0;ClearControl();Log("MUSB port reset asserted");}continue;}
   regs[a]=b;if(a>=0x102&&a<=0x103)csr=true;
  }
  if(csr){if(physical)RunEp0Phys();else RunEp0();}
  const auto first=Alias(off),last=Alias(off+size-1);
  for(unsigned ep=1;ep<8;ep++){
   const unsigned base=0x100+ep*16;
   if(first<=base+3&&last>=base+2){
    auto txcsr=U16(base+2);if(txcsr&8){fifo[ep].clear();Set16(base+2,txcsr&~0xbu);}
    else if(txcsr&1)SendBulk(ep);
   }
   if(first<=base+7&&last>=base+6){
    auto rxcsr=U16(base+6);if(rxcsr&0x10){fifo[ep].clear();Set16(base+6,rxcsr&~0x31u);Set16(base+8,0);}
    else if(rxcsr&0x20)ReceiveBulk(ep);
   }
  }
  (void)power;RunDma();Publish();
 }
 bool Irq()const{return ((U16(2)&U16(6))|(U16(4)&U16(8))|(regs[0xa]&regs[0xb]))!=0;}
private:
 std::array<uint8_t,0x500>regs{};
 std::array<std::deque<uint8_t>,8>fifo;
 std::deque<std::vector<uint8_t>>bulk_packets;
 std::deque<std::vector<uint8_t>>ncm_notifications;
 std::vector<uint8_t>reply;
 std::array<std::deque<std::vector<uint8_t>>,16>phys_in;std::array<bool,16>phys_pending{},phys_stalled{};std::array<uint16_t,16>phys_maxp{};
 std::vector<uint8_t>phys_setup,phys_data;bool phys_out_stage=false;
 std::vector<uint8_t>network_out;uint16_t network_sequence=0;
 size_t reply_offset=0;
 uint8_t pending_address=0,pending_configuration=0;
 bool set_address=false,set_configuration=false,have_setup=false;
 uint8_t ncm_pending=0,ncm_pending_alt=0;uint32_t ncm_pending_value=0,out_expected=0;
 static uint16_t Le16(const uint8_t*p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
 uint16_t U16(unsigned p)const{return Le16(regs.data()+p);}
 uint32_t U32(unsigned p)const{return U16(p)|uint32_t(U16(p+2))<<16;}
 void Set16(unsigned p,uint32_t v){regs[p]=uint8_t(v);regs[p+1]=uint8_t(v>>8);}
 void Set32(unsigned p,uint32_t v){Set16(p,v);Set16(p+2,v>>16);}
 unsigned Alias(unsigned a)const{if(a>=0x10&&a<0x20)return 0x100+16*(regs[0xe]&7)+(a-0x10);return a;}
 void Check(uint32_t off,unsigned n)const{if((n!=1&&n!=2&&n!=4)||off>regs.size()-n)throw std::runtime_error("MUSB lab register bounds");}
 void Log(const std::string&s){if(trace)trace(s);}
 void Publish(){if(irq)irq(Irq());if(dma_irq)dma_irq(regs[0x200]!=0);}
 void ClearControl(){for(auto&q:fifo)q.clear();for(auto&q:phys_in)q.clear();phys_pending.fill(false);phys_stalled.fill(false);phys_setup.clear();phys_data.clear();phys_out_stage=false;bulk_packets.clear();network_out.clear();reply.clear();reply_offset=0;have_setup=set_address=set_configuration=false;Set16(0x102,0);Set16(0x108,0);
  ncm_pending=0;out_expected=0;ncm_input_size=0;ncm_alt=ncm_filter=0;ncm_crc_selected=ncm_format_selected=false;ncm_link_up=false;ncm_notifications.clear();}
 bool NcmReady()const{return ncm_loopback&&connected&&configuration==6&&ncm_alt==1&&ncm_input_size&&ncm_filter==14&&ncm_crc_selected&&ncm_format_selected;}
 bool BulkAllowed(unsigned ep,bool input)const{const unsigned base=0x100+ep*16;
  auto type=regs[base+(input?12:10)];auto target=regs[0x80+ep*8+(input?4:0)];if(!target)target=regs[0];
  const bool ready=!ncm_loopback||(ncm_alt==1&&ncm_input_size&&ncm_filter==14&&ncm_crc_selected&&ncm_format_selected);
  return connected&&bulk_loopback&&ready&&configuration==6&&target==address&&(type&0x30)==0x20&&(type&15)==(ncm_loopback?(input?6:5):(input?5:4));
 }
 void SendBulk(unsigned ep){const unsigned base=0x100+ep*16;auto csr=U16(base+2);
  if(physical){
   if(!connected||!phys_out){Set16(base+2,(csr&~1u)|0x20u);regs[2]|=uint8_t(1u<<ep);stalls++;return;}
   const uint8_t remote=regs[base+10]&15;phys_out(remote,std::vector<uint8_t>(fifo[ep].begin(),fifo[ep].end()));phys_out_packets++;
   fifo[ep].clear();Set16(base+2,csr&~3u);regs[2]|=uint8_t(1u<<ep);return;
  }
  if(!BulkAllowed(ep,false)){Set16(base+2,(csr&~1u)|0x20u);regs[2]|=uint8_t(1u<<ep);stalls++;return;}
  const auto max=U16(base)&0x7ffu;
  if(!max||fifo[ep].size()>max||(!ethernet_passthrough&&!stream_passthrough&&bulk_packets.size()>=128))throw std::runtime_error("MUSB lab bulk TX bounds");
  if(stream_passthrough){if(!stream_out)throw std::runtime_error("iAP2 stream callback missing");stream_out(std::vector<uint8_t>(fifo[ep].begin(),fifo[ep].end()));}
  else if(network_peer)NetworkOut(std::vector<uint8_t>(fifo[ep].begin(),fifo[ep].end()),max);
  else bulk_packets.emplace_back(fifo[ep].begin(),fifo[ep].end());bulk_out_packets++;bulk_out_bytes+=uint32_t(fifo[ep].size());
  Log("loopback OUT local="+std::to_string(ep)+" remote="+std::to_string(ncm_loopback?5:4)+" bytes="+std::to_string(fifo[ep].size()));fifo[ep].clear();
  Set16(base+2,csr&~3u);regs[2]|=uint8_t(1u<<ep);
  for(unsigned i=1;i<8;i++)if(U16(0x106+i*16)&0x20)ReceiveBulk(i);
 }
 static uint16_t Be16(const uint8_t*p){return uint16_t(p[0])<<8|p[1];}
 static void PutBe16(uint8_t*p,uint16_t v){p[0]=uint8_t(v>>8);p[1]=uint8_t(v);}
 static uint16_t IpChecksum(const uint8_t*p,size_t n){uint32_t sum=0;size_t i=0;for(;i+1<n;i+=2)sum+=Be16(p+i);if(i<n)sum+=uint32_t(p[i])<<8;while(sum>>16)sum=(sum&65535)+(sum>>16);return uint16_t(~sum);}
 void NetworkOut(const std::vector<uint8_t>&packet,unsigned max){
  if(!ncm_link_up)return;
  if(network_out.size()+packet.size()>32768)throw std::runtime_error("NCM network NTB overflow");
  network_out.insert(network_out.end(),packet.begin(),packet.end());if(packet.size()==max)return;
  auto block=std::move(network_out);network_out.clear();if(block.size()<28||Le16(block.data())!=0x434e||Le16(block.data()+2)!=0x484d||Le16(block.data()+4)!=12)throw std::runtime_error("NCM network NTH16");
  const unsigned bytes=Le16(block.data()+8),ndp=Le16(block.data()+10);
  if(bytes>block.size()||bytes<28||block.size()-bytes>1||(block.size()>bytes&&block.back())||ndp<12||ndp>bytes-16)throw std::runtime_error("NCM network NTB length");
  const auto*p=block.data()+ndp;
  if(Le16(p)!=0x434e||Le16(p+2)!=0x304d||Le16(p+4)!=16||Le16(p+6)||Le16(p+12)||Le16(p+14))throw std::runtime_error("NCM network NDP16");
  const unsigned at=Le16(p+8),size=Le16(p+10);if(size<14||size>1514||at<ndp+16||at>bytes||size>bytes-at||(at+14)%4)throw std::runtime_error("NCM network frame bounds");
  std::vector<uint8_t>frame(block.begin()+at,block.begin()+at+size);auto*f=frame.data();const uint8_t mac[6]={2,0x12,0x34,0x56,0x78,0x9a};
  if(ethernet_passthrough){if(!ethernet_out)throw std::runtime_error("NCM Ethernet callback missing");ethernet_out(frame);return;}
  if(Be16(f+12)==0x806&&size>=42&&Be16(f+14)==1&&Be16(f+16)==0x800&&f[18]==6&&f[19]==4&&Be16(f+20)==1&&f[38]==198&&f[39]==18&&f[40]==7&&f[41]==1){
   std::copy_n(f+6,6,f);std::copy_n(mac,6,f+6);PutBe16(f+20,2);std::copy_n(f+22,6,f+32);std::copy_n(f+28,4,f+38);std::copy_n(mac,6,f+22);f[28]=198;f[29]=18;f[30]=7;f[31]=1;frame.resize(42);Log("NCM network ARP reply");
  }else if(Be16(f+12)==0x800&&size>=42&&(f[14]>>4)==4&&f[23]==17){
   auto ihl=(f[14]&15)*4u,total=unsigned(Be16(f+16));
   if(ihl<20||total<ihl+8||total>size-14||Be16(f+20)&0x3fff||IpChecksum(f+14,ihl))throw std::runtime_error("NCM network IPv4 bounds/checksum");
   if(f[30]!=198||f[31]!=18||f[32]!=7||f[33]!=1||Be16(f+14+ihl+2)!=45123)return;
   if(Be16(f+14+ihl+4)!=total-ihl)throw std::runtime_error("NCM network UDP length");
   std::copy_n(f+6,6,f);std::copy_n(mac,6,f+6);for(unsigned i=0;i<4;i++)std::swap(f[26+i],f[30+i]);
   auto port=Be16(f+14+ihl);PutBe16(f+14+ihl,45123);PutBe16(f+14+ihl+2,port);PutBe16(f+14+ihl+6,0);PutBe16(f+24,0);PutBe16(f+24,IpChecksum(f+14,ihl));frame.resize(total+14);Log("NCM network UDP reply bytes="+std::to_string(total-ihl-8));
  }else return;
  QueueEthernet(frame);
 }
 void QueueEthernet(const std::vector<uint8_t>&frame){
  std::vector<uint8_t>response(30+frame.size());auto put=[&](unsigned pos,uint16_t value){response[pos]=uint8_t(value);response[pos+1]=uint8_t(value>>8);};
  put(0,0x434e);put(2,0x484d);put(4,12);put(6,network_sequence++);put(8,uint16_t(response.size()));put(10,12);put(12,0x434e);put(14,0x304d);put(16,16);put(20,30);put(22,uint16_t(frame.size()));std::copy(frame.begin(),frame.end(),response.begin()+30);
  if(response.size()%512==0)response.push_back(0);
  for(size_t pos=0;pos<response.size();pos+=512)bulk_packets.emplace_back(response.begin()+pos,response.begin()+std::min(pos+512,response.size()));
 }
 void ReceiveBulk(unsigned ep){const unsigned base=0x100+ep*16;auto csr=U16(base+6);
  if(physical){
   const uint8_t remote=regs[base+12]&15;const auto max=U16(base+4)&0x7ffu;
   if(!connected||!max){Set16(base+6,(csr&~0x20u)|0x40u);regs[4]|=uint8_t(1u<<ep);stalls++;return;}
   if(phys_stalled[remote]){phys_stalled[remote]=false;Set16(base+6,(csr&~0x20u)|0x40u);regs[4]|=uint8_t(1u<<ep);stalls++;return;}
   auto&q=phys_in[remote];
   if(q.empty()){if(!phys_pending[remote]&&phys_want){phys_pending[remote]=true;phys_maxp[remote]=uint16_t(max);phys_want(uint8_t(remote|0x80),uint16_t(max));}return;}
   auto packet=std::move(q.front());q.pop_front();if(packet.size()>max)throw std::runtime_error("physical RX packet larger than max");
   fifo[ep].assign(packet.begin(),packet.end());Set16(base+8,uint32_t(packet.size()));Set16(base+6,(csr&~0x20u)|1u);regs[4]|=uint8_t(1u<<ep);phys_in_packets++;return;
  }
  if((regs[base+12]&0x30)==0x30){
   auto target=regs[0x80+ep*8+4];if(!target)target=regs[0];
   if(!NcmReady()||target!=address||(regs[base+12]&15)!=7){Set16(base+6,(csr&~0x20u)|0x40u);regs[4]|=uint8_t(1u<<ep);stalls++;return;}
   if(ncm_notifications.empty())return;const auto max=U16(base+4)&0x7ffu;auto packet=std::move(ncm_notifications.front());ncm_notifications.pop_front();
   if(!max||packet.size()>max)throw std::runtime_error("MUSB lab notification RX bounds");fifo[ep].assign(packet.begin(),packet.end());
   Set16(base+8,uint32_t(packet.size()));Set16(base+6,(csr&~0x20u)|1u);regs[4]|=uint8_t(1u<<ep);ncm_notify_packets++;
   Log("NCM interrupt IN local="+std::to_string(ep)+" remote=7 bytes="+std::to_string(packet.size()));return;
  }
  if(!BulkAllowed(ep,true)){Set16(base+6,(csr&~0x20u)|0x40u);regs[4]|=uint8_t(1u<<ep);stalls++;return;}
  if(bulk_packets.empty())return; // NAK: keep pending, never fabricate empty data.
  auto packet=std::move(bulk_packets.front());bulk_packets.pop_front();const auto max=U16(base+4)&0x7ffu;
  if(!max||packet.size()>max)throw std::runtime_error("MUSB lab bulk RX bounds");
  fifo[ep].assign(packet.begin(),packet.end());Set16(base+8,uint32_t(packet.size()));Set16(base+6,(csr&~0x20u)|1u);
  bulk_in_packets++;bulk_in_bytes+=uint32_t(packet.size());regs[4]|=uint8_t(1u<<ep);
  Log("loopback IN local="+std::to_string(ep)+" remote="+std::to_string(ncm_loopback?6:5)+" bytes="+std::to_string(packet.size()));
 }
 // Mentor HSDMA: channel control/address/count at 204/208/20C + channel*10.
 // Mode0 moves one packet; mode1 TX auto-sends full packets and leaves a
 // final short packet for the host's TXPKTRDY command. IRQ is separate (93).
 void RunDma(){for(unsigned ch=0;ch<8;ch++){
  const unsigned c=0x204+16*ch;auto ctrl=U16(c);if(!(ctrl&1))continue;
  unsigned ep=(ctrl>>4)&15;auto address_pa=U32(c+4),count=U32(c+8);const bool tx=(ctrl&2)!=0,mode1=(ctrl&4)!=0;
  if(!ep||ep>=8||count>32768){DmaDone(ch,true);continue;}
  const unsigned base=0x100+ep*16;const uint32_t max=U16(base+(tx?0:4))&0x7ffu;
  if(!max){DmaDone(ch,true);continue;}
  if(!count){DmaDone(ch,false);continue;}
  if(tx){
   if(!(U16(base+2)&0x1000))continue;
   if((!mode1&&count>max)||!dma_read){DmaDone(ch,true);continue;}
   while(count){const auto n=std::min<uint32_t>(count,max);std::vector<uint8_t>packet(n);
    if(!dma_read(address_pa,packet.data(),n)){DmaDone(ch,true);break;}
    if(!fifo[ep].empty())throw std::runtime_error("MUSB lab DMA TX FIFO already occupied");
    fifo[ep].assign(packet.begin(),packet.end());Set16(base+2,U16(base+2)|2);address_pa+=n;count-=n;Set32(c+4,address_pa);Set32(c+8,count);
    if(mode1&&n==max&&(U16(base+2)&0x8000))SendBulk(ep);
    if(!mode1||n<max)break;
   }
   if(!count)DmaDone(ch,false);
  }else{
   if(!(U16(base+6)&0x2000))continue;
   if(!dma_write){DmaDone(ch,true);continue;}
   while(count&&(U16(base+6)&1)){
    const auto packet_size=fifo[ep].size();const auto n=std::min<uint32_t>(count,uint32_t(packet_size));std::vector<uint8_t>packet;packet.reserve(n);
    for(unsigned i=0;i<n;i++)packet.push_back(fifo[ep][i]);
    if(n&&!dma_write(address_pa,packet.data(),n)){DmaDone(ch,true);break;}
    for(unsigned i=0;i<n;i++)fifo[ep].pop_front();Set16(base+8,uint32_t(fifo[ep].size()));address_pa+=n;count-=n;Set32(c+4,address_pa);Set32(c+8,count);
    if(!mode1||packet_size<max||!count){DmaDone(ch,false);break;}
    if(U16(base+6)&0x8000){Set16(base+6,U16(base+6)&~1u);Set16(base+8,0);}
    if(U16(base+6)&0x4000){Set16(base+6,U16(base+6)|0x20);ReceiveBulk(ep);}else break;
   }
  }
 }}
 void DmaDone(unsigned channel,bool error){const unsigned c=0x204+16*channel;auto ctrl=U16(c);Set16(c,(ctrl&~1u)|(error?0x100u:0));if(ctrl&8)regs[0x200]|=uint8_t(1u<<channel);
  Log("DMA complete channel="+std::to_string(channel)+" error="+std::to_string(error)+" remaining="+std::to_string(U32(c+8)));
 }
 void Status(){statuses++;if(set_address)address=pending_address;if(set_configuration){configuration=pending_configuration;Log("synthetic SET_CONFIGURATION="+std::to_string(configuration));}set_address=set_configuration=false;
  if(ncm_pending==0x86)ncm_input_size=ncm_pending_value;
  else if(ncm_pending==11)ncm_alt=ncm_pending_alt;
  else if(ncm_pending==0x8a)ncm_crc_selected=true;
  else if(ncm_pending==0x84)ncm_format_selected=true;
  else if(ncm_pending==0x43){ncm_filter=uint8_t(ncm_pending_value);if(ncm_filter==14)SetNcmLink(true);}
  if(ncm_pending)Log("NCM committed request="+std::to_string(ncm_pending)+" input="+std::to_string(ncm_input_size)+" alt="+std::to_string(ncm_alt)+" filter="+std::to_string(ncm_filter));ncm_pending=0;
 }
 std::vector<uint8_t> String(uint8_t n){
  if(n==0)return {4,3,9,4};
  std::string text=n==1?"Azera USB Lab":n==2?"Synthetic iPhone USB":n==3?"AZERA-CP-USB-LAB":n==4?"02A0B0C0D0E0":"";
  if(text.empty())return {};std::vector<uint8_t>v{uint8_t(2+text.size()*2),3};for(auto c:text){v.push_back(uint8_t(c));v.push_back(0);}return v;
 }
 bool Setup(const std::vector<uint8_t>&s){if(s.size()!=8)return false;const auto type=s[0],req=s[1];auto value=Le16(s.data()+2),index=Le16(s.data()+4),length=Le16(s.data()+6);
  setups++;Log("EP0 setup type="+std::to_string(type)+" request="+std::to_string(req)+" value="+std::to_string(value)+" index="+std::to_string(index)+" length="+std::to_string(length));
  reply.clear();reply_offset=0;have_setup=true;set_address=set_configuration=false;ncm_pending=0;out_expected=0;
  if(length>4096)return false;
  if(type==0x80&&req==6){auto kind=value>>8,n=value&255;
   if(kind==1&&n==0){reply=device;reply[17]=exposed?6:4;}
   else if(kind==2&&n<(exposed?6:4))reply=*configs[n];
   else if(kind==6&&n==0){reply={10,6,0,2,device[4],device[5],device[6],64,uint8_t(exposed?6:4),0};}
   else if(kind==7&&n<(exposed?6:4)){reply=*configs[n];reply[1]=7;for(size_t pos=9;pos<reply.size();){if(reply[pos]<2||pos+reply[pos]>reply.size())return false;if(reply[pos+1]==5&&reply[pos]>=7&&(reply[pos+3]&3)==2){reply[pos+4]=64;reply[pos+5]=0;}pos+=reply[pos];}}
   else if(kind==3)reply=String(uint8_t(n));else return false;
   if(reply.empty())return false;
  }else if(type==0&&req==5&&!index&&!length&&value<=127){pending_address=uint8_t(value);set_address=true;
  }else if(type==0&&req==9&&!index&&!length&&value<=(exposed?6:4)){pending_configuration=uint8_t(value);set_configuration=true;
  }else if(type==0x80&&req==8&&!value&&!index&&length==1){reply={configuration};
  }else if(type==0x80&&req==0&&!value&&length==2){reply={0,0};
  }else if(type==0xc0&&req==0x52&&!value&&index==4&&length==1){exposed=true;reply={0};Log("synthetic CarPlay configs exposed");
  }else if(type==1&&req==11&&configuration==6&&index==3&&value<=1&&!length){ncm_pending=11;ncm_pending_alt=uint8_t(value);
  }else if(type==0x81&&req==10&&index<4&&!value&&length==1){reply={uint8_t(index==3?ncm_alt:0)};
  }else if(ncm_loopback&&configuration==6&&type==0xa1&&req==0x80&&!value&&index==2&&length==28&&ncm_alt==0){
   reply={28,0,3,0,0,128,0,0,4,0,0,0,4,0,0,0,0,128,0,0,4,0,0,0,4,0,0,0};
  }else if(ncm_loopback&&configuration==6&&type==0x21&&index==2){
   if(ncm_alt==0&&!value&&!length&&(req==0x8a||req==0x84))ncm_pending=req;
   else if(ncm_alt==0&&!value&&req==0x86&&length==4){ncm_pending=req;out_expected=4;}
   else if(ncm_alt==1&&req==0x43&&value==14&&!length){ncm_pending=req;ncm_pending_value=value;}
   else return false;
  }else return false;
  if(reply.size()>length)reply.resize(length);return true;
 }
 void Stall(){stalls++;Set16(0x102,4);regs[2]|=1;Log("EP0 STALL");}
 // Physical EP0: SET_ADDRESS stays local (the real device already has an
 // address on the PC side); everything else goes to the real device.
 bool PhysForward(){std::vector<uint8_t>in;if(!phys_control||!phys_control(phys_setup,phys_data,in))return false;
  const auto length=Le16(phys_setup.data()+6);if(in.size()>length)in.resize(length);reply=std::move(in);reply_offset=0;
  if(phys_setup[0]==0&&phys_setup[1]==9){configuration=uint8_t(Le16(phys_setup.data()+2));Log("physical SET_CONFIGURATION="+std::to_string(configuration));}
  return true;}
 void RunEp0Phys(){const auto csr=U16(0x102);
  if(csr&0x100){fifo[0].clear();Set16(0x102,csr&~0x103u);Set16(0x108,0);return;}
  if(!(csr&0x22))return;
  if(!connected){Stall();return;}
  if((csr&0xa)==0xa){phys_setup.assign(fifo[0].begin(),fifo[0].end());fifo[0].clear();phys_data.clear();reply.clear();reply_offset=0;have_setup=true;phys_out_stage=false;set_address=false;
   if(phys_setup.size()!=8){Stall();return;}setups++;
   const auto type=phys_setup[0],req=phys_setup[1];const auto value=Le16(phys_setup.data()+2),length=Le16(phys_setup.data()+6);
   Log("phys EP0 setup type="+std::to_string(type)+" request="+std::to_string(req)+" value="+std::to_string(value)+" index="+std::to_string(Le16(phys_setup.data()+4))+" length="+std::to_string(length));
   if(type==0&&req==5){pending_address=uint8_t(value&127);set_address=true;}
   else if(!(type&0x80)&&length){phys_out_stage=true;}
   else if(!PhysForward()){Stall();return;}
   Set16(0x102,0);regs[2]|=1;return;}
  if(csr&0x20){
   if(!have_setup){Stall();return;}
   if(csr&0x40){ // IN status stage of a no-data or OUT-data request
    if(phys_out_stage){phys_out_stage=false;if(!PhysForward()){Stall();return;}}
    fifo[0].clear();Set16(0x108,0);Set16(0x102,1);regs[2]|=1;Status();return;}
   fifo[0].clear();size_t count=std::min<size_t>(64,reply.size()-reply_offset);
   for(size_t i=0;i<count;i++)fifo[0].push_back(reply[reply_offset++]);
   Set16(0x108,uint32_t(count));Set16(0x102,1);regs[2]|=1;return;}
  if(csr&2){
   if(!(csr&0x40)){ // OUT data packet
    if(!phys_out_stage){Stall();return;}phys_data.insert(phys_data.end(),fifo[0].begin(),fifo[0].end());fifo[0].clear();Set16(0x102,0);regs[2]|=1;return;}
   fifo[0].clear();Status();Set16(0x102,0);regs[2]|=1;return;}
 }
 void RunEp0(){const auto csr=U16(0x102);
  if(csr&0x100){fifo[0].clear();Set16(0x102,csr&~0x103u);Set16(0x108,0);return;}
  if(!(csr&0x22))return;
  if(!connected){Stall();return;}
  if((csr&0xa)==0xa){std::vector<uint8_t>s(fifo[0].begin(),fifo[0].end());fifo[0].clear();if(!Setup(s)){Stall();return;}Set16(0x102,0);regs[2]|=1;return;}
  if(csr&0x20){
   if(!have_setup||out_expected){Stall();return;}
   fifo[0].clear();size_t count=(csr&0x40)?0:std::min<size_t>(64,reply.size()-reply_offset);
   for(size_t i=0;i<count;i++)fifo[0].push_back(reply[reply_offset++]);
   Set16(0x108,uint32_t(count));Set16(0x102,1);regs[2]|=1;if(csr&0x40)Status();return;
  }
  if(csr&2){
   if(!(csr&0x40)&&out_expected==4&&ncm_pending==0x86&&fifo[0].size()==4){
    uint32_t n=0;for(unsigned i=0;i<4;i++){n|=uint32_t(fifo[0].front())<<(8*i);fifo[0].pop_front();}
    if(n<2048||n>32768){Stall();return;}ncm_pending_value=n;out_expected=0;Set16(0x102,0);regs[2]|=1;Log("NCM input-size OUT data="+std::to_string(n));return;
   }
   if(!(csr&0x40)||!fifo[0].empty()||out_expected){Stall();return;}Status();Set16(0x102,0);regs[2]|=1;return;
  }
 }
};
}
