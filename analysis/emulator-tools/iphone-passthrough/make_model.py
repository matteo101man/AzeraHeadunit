"""Derive the physical-passthrough MUSB model from the synthetic lab model.

The synthetic model in ../carplay-usb/musb_ep0.h is left untouched (other
reports pin it). This writes musb_phys_ep0.h, which adds a `physical` mode:
endpoint-zero requests and bulk/interrupt packets are forwarded to a real USB
device through callbacks supplied by the emulator host.
"""
from pathlib import Path
HERE = Path(__file__).resolve().parent
src = (HERE.parent / 'carplay-usb' / 'musb_ep0.h').read_text(encoding='utf-8')

def sub(old, new, count=1):
    global src
    assert src.count(old) == count, (old, src.count(old))
    src = src.replace(old, new)

sub(' bool network_peer=false;\n', r''' bool network_peer=false;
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
''')
sub(' std::vector<uint8_t>reply;\n', ''' std::vector<uint8_t>reply;
 std::array<std::deque<std::vector<uint8_t>>,16>phys_in;std::array<bool,16>phys_pending{},phys_stalled{};std::array<uint16_t,16>phys_maxp{};
 std::vector<uint8_t>phys_setup,phys_data;bool phys_out_stage=false;
''')
# Clearing control state also drops physical queues (reset/disconnect).
sub('void ClearControl(){for(auto&q:fifo)q.clear();', 'void ClearControl(){for(auto&q:fifo)q.clear();for(auto&q:phys_in)q.clear();phys_pending.fill(false);phys_stalled.fill(false);phys_setup.clear();phys_data.clear();phys_out_stage=false;')
sub('  if(csr)RunEp0();\n', '  if(csr){if(physical)RunEp0Phys();else RunEp0();}\n')
sub(' void SendBulk(unsigned ep){const unsigned base=0x100+ep*16;auto csr=U16(base+2);\n', r''' void SendBulk(unsigned ep){const unsigned base=0x100+ep*16;auto csr=U16(base+2);
  if(physical){
   if(!connected||!phys_out){Set16(base+2,(csr&~1u)|0x20u);regs[2]|=uint8_t(1u<<ep);stalls++;return;}
   const uint8_t remote=regs[base+10]&15;phys_out(remote,std::vector<uint8_t>(fifo[ep].begin(),fifo[ep].end()));phys_out_packets++;
   fifo[ep].clear();Set16(base+2,csr&~3u);regs[2]|=uint8_t(1u<<ep);return;
  }
''')
sub(' void ReceiveBulk(unsigned ep){const unsigned base=0x100+ep*16;auto csr=U16(base+6);\n', r''' void ReceiveBulk(unsigned ep){const unsigned base=0x100+ep*16;auto csr=U16(base+6);
  if(physical){
   const uint8_t remote=regs[base+12]&15;const auto max=U16(base+4)&0x7ffu;
   if(!connected||!max){Set16(base+6,(csr&~0x20u)|0x40u);regs[4]|=uint8_t(1u<<ep);stalls++;return;}
   if(phys_stalled[remote]){phys_stalled[remote]=false;Set16(base+6,(csr&~0x20u)|0x40u);regs[4]|=uint8_t(1u<<ep);stalls++;return;}
   auto&q=phys_in[remote];
   if(q.empty()){if(!phys_pending[remote]&&phys_want){phys_pending[remote]=true;phys_maxp[remote]=uint16_t(max);phys_want(uint8_t(remote|0x80),uint16_t(max));}return;}
   auto packet=std::move(q.front());q.pop_front();if(packet.size()>max)throw std::runtime_error("physical RX packet larger than max");
   fifo[ep].assign(packet.begin(),packet.end());Set16(base+8,uint32_t(packet.size()));Set16(base+6,(csr&~0x20u)|1u);regs[4]|=uint8_t(1u<<ep);phys_in_packets++;return;
  }
''')
sub(' void RunEp0(){const auto csr=U16(0x102);\n', r''' // Physical EP0: SET_ADDRESS stays local (the real device already has an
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
''')
sub('Log("synthetic USB connected")', 'Log(physical?"physical USB connected":"synthetic USB connected")')
sub('Log("synthetic USB disconnected")', 'Log(physical?"physical USB disconnected":"synthetic USB disconnected")')
(HERE / 'musb_phys_ep0.h').write_text(src, encoding='utf-8', newline='\n')
print('wrote', HERE / 'musb_phys_ep0.h')
