#include "musb_ep0.h"
#include <cstdio>
#include <stdexcept>
using AzeraUsbLab::MusbEp0;
static unsigned checks;
static void check(bool ok){++checks;if(!ok)throw std::runtime_error("model check "+std::to_string(checks));}
static void setup(MusbEp0&m,const std::array<uint8_t,8>&s){for(unsigned i=0;i<8;i+=4)m.Write(0x20,uint32_t(s[i])|uint32_t(s[i+1])<<8|uint32_t(s[i+2])<<16|uint32_t(s[i+3])<<24,4);m.Write(0x102,10,2);check(m.Read(0x102,2)==0);check(m.Read(2,2)&1);}
static std::vector<uint8_t> input(MusbEp0&m){m.Write(0x102,0x20,2);check(m.Read(0x102,2)&1);auto n=m.Read(0x108,2);std::vector<uint8_t>r;for(unsigned i=0;i<n;i++)r.push_back(uint8_t(m.Read(0x20,1)));m.Write(0x102,0,2);check(m.Read(2,2)&1);return r;}
static std::vector<uint8_t> descriptor(MusbEp0&m,uint8_t kind,uint8_t index,uint16_t length){setup(m,{0x80,6,index,kind,0,0,uint8_t(length),uint8_t(length>>8)});std::vector<uint8_t>r;while(r.size()<length){auto p=input(m);r.insert(r.end(),p.begin(),p.end());if(p.size()<64)break;}m.Write(0x102,0x42,2);check(m.Read(2,2)&1);return r;}
int main(){
 MusbEp0 m;bool irq=false;m.irq=[&](bool v){irq=v;};m.Connect(false);check(!irq);m.Write(0xb,0x10,1);check(irq);check(m.Read(0xa,1)==0x10&&!irq);
 m.Write(6,1,2);m.Write(0x60,1,1);check((m.Read(0x60,1)&0x5d)==0x5d);
 auto d=descriptor(m,1,0,64);check(d.size()==18&&d[17]==4&&d[10]==0xaf&&d[11]==0x12);
 setup(m,{0,5,7,0,0,0,0,0});check(m.address==0);m.Write(0x102,0x60,2);check(m.address==7&&m.Read(0x108,2)==0);m.Read(2,2);m.Write(0x102,0,2);
 setup(m,{0xc0,0x52,0,0,4,0,1,0});auto response=input(m);check(response==std::vector<uint8_t>{0}&&m.exposed);m.Write(0x102,0x42,2);m.Read(2,2);
 d=descriptor(m,1,0,18);check(d[17]==6);
 auto c=descriptor(m,2,5,4096);check(c.size()==AzeraUsbLab::config6.size()&&c==AzeraUsbLab::config6&&c[5]==6&&c[4]==4);
 auto qualifier=descriptor(m,6,0,10);check(qualifier.size()==10&&qualifier[8]==6);
 auto fs=descriptor(m,7,5,4096);check(fs.size()==c.size()&&fs[1]==7);for(size_t p=9;p<fs.size();p+=fs[p])if(fs[p+1]==5&&(fs[p+3]&3)==2)check(fs[p+4]==64&&fs[p+5]==0);
 setup(m,{0,9,6,0,0,0,0,0});check(!m.configuration);m.Write(0x102,0x60,2);check(m.configuration==6);m.Read(2,2);m.Write(0x102,0,2);
 m.bulk_loopback=true;m.Write(0x110,512,2);m.Write(0x11a,0x64,1);m.Write(0x88,7,1);m.Write(0x124,512,2);m.Write(0x12c,0x65,1);m.Write(0x94,7,1);
 for(unsigned i=0;i<32;i++)m.Write(0x24,i,1);m.Write(0xe,1,1);m.Write(0x12,1,2);check(!(m.Read(0x112,2)&1));check(m.Read(2,2)&2);
 m.Write(0x126,0x20,2);check(m.Read(0x126,2)&1);check(m.Read(0x128,2)==32);for(unsigned i=0;i<32;i++)check(m.Read(0x28,1)==i);check(m.Read(4,2)&4);m.Write(0x126,0,2);
 m.Write(0x112,1,2);m.Read(2,2);m.Write(0x126,0x20,2);check((m.Read(0x126,2)&1)&&m.Read(0x128,2)==0);check(m.Read(4,2)&4);m.Write(0x126,0,2);
 m.Write(0x126,0x20,2);check((m.Read(0x126,2)&0x21)==0x20);check(!(m.Read(4,2)&4));m.Write(0x126,0x10,2);check(!(m.Read(0x126,2)&0x31));
 m.Write(0x94,8,1);m.Write(0x126,0x20,2);check(m.Read(0x126,2)&0x40);m.Write(0x94,7,1);m.Read(4,2);check(m.bulk_out_packets==2&&m.bulk_in_packets==2&&m.bulk_out_bytes==32&&m.bulk_in_bytes==32);m.Write(0x126,0,2);
 std::array<uint8_t,8192>memory{};for(unsigned i=0;i<2048;i++)memory[i]=uint8_t(i);bool dmairq=false;
 m.dma_irq=[&](bool level){dmairq=level;};
 m.dma_read=[&](uint32_t p,uint8_t*out,uint32_t n){if(p<0x80000000u||uint64_t(p)+n>0x80002000ull)return false;std::copy_n(memory.data()+p-0x80000000u,n,out);return true;};
 m.dma_write=[&](uint32_t p,const uint8_t*in,uint32_t n){if(p<0x80000000u||uint64_t(p)+n>0x80002000ull)return false;std::copy_n(in,n,memory.data()+p-0x80000000u);return true;};
 m.Write(0x112,0x3000,2);m.Write(0x208,0x80000000u,4);m.Write(0x20c,31,4);m.Write(0x204,0x1b,2);
 check(dmairq&&m.Read(0x208,4)==0x8000001fu&&m.Read(0x20c,4)==0&&!(m.Read(0x204,2)&1));check(m.Read(0x112,2)&2);check(m.Read(0x200,1)==1&&!dmairq);
 m.Write(0x112,0x3001,2);m.Read(2,2);m.Write(0x126,0x20,2);check(m.Read(0x128,2)==31);m.Read(4,2);m.Write(0x126,0x2001,2);
 m.Write(0x218,0x80001000u,4);m.Write(0x21c,31,4);m.Write(0x214,0x29,2);check(m.Read(0x21c,4)==0&&m.Read(0x218,4)==0x8000101fu);check(std::equal(memory.begin(),memory.begin()+31,memory.begin()+4096));check(m.Read(0x200,1)==2);m.Write(0x126,0,2);
 m.Write(0x112,0x9400,2);m.Write(0x208,0x80000000u,4);m.Write(0x20c,1025,4);m.Write(0x204,0x1f,2);check(m.Read(0x20c,4)==0&&m.Read(0x208,4)==0x80000401u);check(m.Read(0x112,2)&2);m.Read(0x200,1);m.Write(0x112,0x9401,2);m.Read(2,2);
 unsigned got=0;for(unsigned n:{512u,512u,1u}){m.Write(0x126,0x20,2);check(m.Read(0x128,2)==n);for(unsigned i=0;i<n;i++)check(m.Read(0x28,1)==uint8_t(got++));m.Read(4,2);m.Write(0x126,0,2);}check(got==1025);
 // A DMA buffer can end partway through a packet. RXCOUNT tracks the eight
 // bytes still owned by the FIFO, which CE subsequently reads separately.
 m.Write(0x112,0x9400,2);m.Write(0x208,0x80000000u,4);m.Write(0x20c,1024,4);m.Write(0x204,0x1f,2);m.Read(0x200,1);m.Read(2,2);
 m.Write(0x126,0x20,2);m.Read(4,2);m.Write(0x126,0xe001,2);m.Write(0x218,0x80001000u,4);m.Write(0x21c,1016,4);m.Write(0x214,0x2d,2);
 check(m.Read(0x21c,4)==0&&m.Read(0x128,2)==8);check(m.Read(0x200,1)==2);
 for(unsigned i=0;i<8;i++){check(m.Read(0x28,1)==uint8_t(1016+i));check(m.Read(0x128,2)==7-i);}m.Write(0x126,0x10,2);m.Read(4,2);
 m.Write(0x208,0x90000000u,4);m.Write(0x20c,16,4);m.Write(0x204,0x1b,2);check((m.Read(0x204,2)&0x101)==0x100&&m.Read(0x20c,4)==16);check(m.Read(0x200,1)==1);m.bulk_loopback=false;m.Write(0xe,0,1);
 auto mac=descriptor(m,3,4,255);check(mac.size()==26&&mac[2]=='0'&&mac[4]=='2');
 m.Write(0xe,1,1);m.Write(0x10,512,2);check(m.Read(0x110,2)==512);m.Write(0xe,0,1);check(m.Read(0x100,2)==64);
 m.Write(0x102,0x100,2);check(m.Read(0x102,2)==0);
 m.Write(1,0x28,1);check(m.address==0&&!m.configuration&&m.resets==1);m.Write(1,0x20,1);check(m.Read(1,1)&0x10);
 auto stalls=m.stalls;for(unsigned i=0;i<8;i++)m.Write(0x20,0xff,1);m.Write(0x102,10,2);check(m.Read(0x102,2)&4);check(m.stalls==stalls+1);m.Read(2,2);m.Write(0x102,0,2);
 m.Write(0x112,1,2);check(m.Read(0x112,2)&0x20);check(m.Read(2,2)&2);m.Write(0x116,0x20,2);check(m.Read(0x116,2)&0x40);check(m.Read(4,2)&2);
 m.Disconnect();check(m.Read(0xa,1)&0x20);
 bool refused=false;try{m.Read(0x4ff,4);}catch(const std::runtime_error&){refused=true;}check(refused);
 MusbEp0 n;n.ncm_loopback=n.bulk_loopback=true;n.Connect(true);n.Write(6,1,2);
 setup(n,{0,5,7,0,0,0,0,0});n.Write(0x102,0x60,2);n.Read(2,2);
 setup(n,{0,9,6,0,0,0,0,0});n.Write(0x102,0x60,2);n.Read(2,2);
 setup(n,{1,11,0,0,3,0,0,0});n.Write(0x102,0x60,2);n.Read(2,2);
 setup(n,{0xa1,0x80,0,0,2,0,28,0});auto params=input(n);check(params.size()==28&&params[2]==3&&params[5]==128);n.Write(0x102,0x42,2);n.Read(2,2);
 for(uint8_t req:{uint8_t(0x8a),uint8_t(0x84)}){setup(n,{0x21,req,0,0,2,0,0,0});n.Write(0x102,0x60,2);n.Read(2,2);}check(n.ncm_crc_selected&&n.ncm_format_selected);
 setup(n,{0x21,0x86,0,0,2,0,4,0});n.Write(0x20,16384,4);n.Write(0x102,2,2);check(!n.ncm_input_size&&n.Read(0x102,2)==0);n.Read(2,2);n.Write(0x102,0x60,2);check(n.ncm_input_size==16384);n.Read(2,2);
 setup(n,{1,11,1,0,3,0,0,0});check(n.ncm_alt==0);n.Write(0x102,0x60,2);check(n.ncm_alt==1);n.Read(2,2);
 setup(n,{0x21,0x43,14,0,2,0,0,0});check(!n.ncm_filter);n.Write(0x102,0x60,2);check(n.ncm_filter==14);n.Read(2,2);
 check(n.ncm_link_up);n.Write(0x134,16,2);n.Write(0x13c,0x77,1);n.Write(0x9c,7,1);
 for(unsigned packet=0;packet<3;packet++){n.Write(0x136,0x20,2);check(n.Read(0x138,2)==8);auto lo=n.Read(0x2c,4),hi=n.Read(0x2c,4);
  if(packet==0)check(lo==0x000100a1&&hi==2);else if(packet==1)check(lo==0x00002aa1&&hi==0x00080002);else check(lo==480000000u&&hi==12000000u);
  n.Read(4,2);n.Write(0x136,0,2);
 }
 n.Write(0x136,0x20,2);check((n.Read(0x136,2)&0x21)==0x20&&n.ncm_link_up);n.SetNcmLink(false);check(n.Read(0x138,2)==8&&!n.ncm_link_up);
 check(n.Read(0x2c,4)==0xa1&&n.Read(0x2c,4)==2&&n.ncm_notify_packets==4);n.Read(4,2);n.Write(0x136,0,2);
 n.Write(0x110,512,2);n.Write(0x11a,0x65,1);n.Write(0x88,7,1);n.Write(0x124,512,2);n.Write(0x12c,0x66,1);n.Write(0x94,7,1);
 n.Write(0x24,0x12345678,4);n.Write(0x112,1,2);n.Read(2,2);n.Write(0x126,0x20,2);check(n.Read(0x128,2)==4&&n.Read(0x28,4)==0x12345678);n.Read(4,2);n.Write(0x126,0,2);
 // Exercise the optional network peer through packet registers, including
 // exact 512/1024-byte NTBs whose short terminator is a separate byte.
 n.SetNcmLink(true);n.network_peer=true;
 auto putle=[](std::vector<uint8_t>&v,unsigned at,unsigned value){v[at]=uint8_t(value);v[at+1]=uint8_t(value>>8);};
 auto putbe=[](std::vector<uint8_t>&v,unsigned at,unsigned value){v[at]=uint8_t(value>>8);v[at+1]=uint8_t(value);};
 for(unsigned payload:{17u,440u,952u,1472u}){
  std::vector<uint8_t>block(72+payload);putle(block,0,0x434e);putle(block,2,0x484d);putle(block,4,12);putle(block,8,unsigned(block.size()));putle(block,10,12);putle(block,12,0x434e);putle(block,14,0x304d);putle(block,16,16);putle(block,20,30);putle(block,22,42+payload);
  auto at=30u;block[at]=2;block[at+6]=2;putbe(block,at+12,0x800);block[at+14]=0x45;putbe(block,at+16,28+payload);block[at+22]=64;block[at+23]=17;
  block[at+26]=block[at+30]=198;block[at+27]=block[at+31]=18;block[at+28]=block[at+32]=7;block[at+29]=2;block[at+33]=1;putbe(block,at+34,46711);putbe(block,at+36,45123);putbe(block,at+38,8+payload);
  for(unsigned i=0;i<payload;i++)block[at+42+i]=uint8_t(i+payload);
  uint32_t sum=0;for(unsigned i=at+14;i<at+34;i+=2)sum+=(uint32_t(block[i])<<8)|block[i+1];while(sum>>16)sum=(sum&65535)+(sum>>16);putbe(block,at+24,uint16_t(~sum));
  if(block.size()%512==0)block.push_back(0);
  for(unsigned pos=0;pos<block.size();pos+=512){auto count=std::min<size_t>(512,block.size()-pos);for(unsigned i=0;i<count;i++)n.Write(0x24,block[pos+i],1);n.Write(0x112,1,2);n.Read(2,2);}
  std::vector<uint8_t>response;
  for(unsigned packets=0;packets<4;packets++){n.Write(0x126,0x20,2);auto count=n.Read(0x128,2);check(count<=512);for(unsigned i=0;i<count;i++)response.push_back(uint8_t(n.Read(0x28,1)));n.Read(4,2);n.Write(0x126,0,2);if(count<512)break;}
  check(response.size()==block.size());check(response[at+29]==1&&response[at+33]==2);check(response[at+34]==0xb0&&response[at+35]==0x43);check(response[at+36]==0xb6&&response[at+37]==0x77);
  for(unsigned i=0;i<payload;i++)check(response[at+42+i]==uint8_t(i+payload));
 }
 n.ethernet_passthrough=true;std::vector<uint8_t>forwarded;
 n.ethernet_out=[&](const std::vector<uint8_t>&frame){forwarded=frame;};
 std::vector<uint8_t>request(48);putle(request,0,0x434e);putle(request,2,0x484d);putle(request,4,12);putle(request,8,48);putle(request,10,12);putle(request,12,0x434e);putle(request,14,0x304d);putle(request,16,16);putle(request,20,30);putle(request,22,18);request[42]=0x86;request[43]=0xdd;
 for(auto b:request)n.Write(0x24,b,1);n.Write(0x112,1,2);n.Read(2,2);check(forwarded.size()==18&&forwarded[12]==0x86&&forwarded[13]==0xdd);
 n.Write(0x126,0x20,2);check((n.Read(0x126,2)&0x21)==0x20);check(n.InjectEthernet(forwarded));check(n.Read(0x128,2)==48);
 std::vector<uint8_t>injected;for(unsigned i=0;i<48;i++)injected.push_back(uint8_t(n.Read(0x28,1)));check(std::equal(forwarded.begin(),forwarded.end(),injected.begin()+30));n.Read(4,2);n.Write(0x126,0,2);
 bool invalid=false;try{n.InjectEthernet(std::vector<uint8_t>(13));}catch(const std::runtime_error&){invalid=true;}check(invalid);
 for(unsigned i=0;i<124;i++)check(n.InjectEthernet(forwarded));check(n.InjectEthernet(std::vector<uint8_t>(1514)));check(!n.InjectEthernet(forwarded));
 // A saturated IN queue must not prevent independent host-to-peer OUT traffic.
 forwarded.clear();for(auto b:request)n.Write(0x24,b,1);n.Write(0x112,1,2);n.Read(2,2);check(forwarded.size()==18&&forwarded[12]==0x86);
 n.SetNcmLink(false);check(!n.InjectEthernet(forwarded));
 n.Disconnect();check(!n.ncm_alt&&!n.ncm_input_size&&!n.ncm_filter);
 n.Connect(true);setup(n,{0,9,6,0,0,0,0,0});n.Write(0x102,0x60,2);n.Read(2,2);
 setup(n,{0x21,0x86,0,0,2,0,4,0});n.Write(0x20,1,4);n.Write(0x102,2,2);check(n.Read(0x102,2)&4);check(!n.ncm_input_size);
 // Raw iAP2 bytes traverse independently in each direction, including USB ZLPs.
 MusbEp0 stream;std::vector<std::vector<uint8_t>>packets;stream.bulk_loopback=true;stream.stream_passthrough=true;
 stream.stream_out=[&](const std::vector<uint8_t>&p){packets.push_back(p);};
 check(!stream.InjectStream({1}));stream.Connect(true);check(!stream.InjectStream({1}));
 setup(stream,{0,9,6,0,0,0,0,0});stream.Write(0x102,0x60,2);stream.Read(2,2);
 stream.Write(0x110,512,2);stream.Write(0x11a,0x64,1);stream.Write(0x88,0,1);
 stream.Write(0x124,512,2);stream.Write(0x12c,0x65,1);stream.Write(0x94,0,1);
 stream.Write(0x24,0x5aff,2);stream.Write(0x112,1,2);stream.Read(2,2);
 stream.Write(0x112,1,2);stream.Read(2,2);check(packets.size()==2&&packets[0]==std::vector<uint8_t>({0xff,0x5a})&&packets[1].empty());
 check(stream.InjectStream({9,8,7}));stream.Write(0x126,0x20,2);check(stream.Read(0x128,2)==3&&stream.Read(0x28,2)==0x0809&&stream.Read(0x28,1)==7);stream.Read(4,2);stream.Write(0x126,0,2);
 check(stream.InjectStream({}));stream.Write(0x126,0x20,2);check((stream.Read(0x126,2)&1)&&stream.Read(0x128,2)==0);stream.Read(4,2);stream.Write(0x126,0,2);
 for(unsigned i=0;i<128;i++)check(stream.InjectStream({uint8_t(i)}));check(!stream.InjectStream({1}));
 stream.Write(0x24,42,1);stream.Write(0x112,1,2);stream.Read(2,2);check(packets.size()==3&&packets.back()==std::vector<uint8_t>({42}));
 invalid=false;try{stream.InjectStream(std::vector<uint8_t>(513));}catch(const std::runtime_error&){invalid=true;}check(invalid);
 stream.Disconnect();check(!stream.InjectStream({1}));
 // One composite device: iAP2 04/85 and NCM 05/86 plus notification 87.
 // Routing depends on remote endpoint registers, never packet contents.
 {const auto baseline_checks=checks;MusbEp0 c;c.composite=c.ncm_loopback=c.bulk_loopback=c.network_peer=c.stream_passthrough=c.ethernet_passthrough=true;
 std::vector<std::vector<uint8_t>>iap_out,ether_out;
 c.stream_out=[&](const std::vector<uint8_t>&p){iap_out.push_back(p);};c.ethernet_out=[&](const std::vector<uint8_t>&p){ether_out.push_back(p);};
 c.Connect(true);setup(c,{0,9,6,0,0,0,0,0});c.Write(0x102,0x60,2);c.Read(2,2);
 for(auto [local,remote]:{std::pair<unsigned,unsigned>{1,4},{3,5}}){c.Write(0x100+16*local,512,2);c.Write(0x10a+16*local,0x60|remote,1);c.Write(0x80+8*local,0,1);}
 for(auto [local,remote]:{std::pair<unsigned,unsigned>{2,5},{4,6}}){c.Write(0x104+16*local,512,2);c.Write(0x10c+16*local,0x60|remote,1);c.Write(0x84+8*local,0,1);}
 auto receive=[&](unsigned local,const std::vector<uint8_t>&expected){const unsigned base=0x100+16*local;c.Write(base+6,0x20,2);check(c.Read(base+6,2)&1);check(c.Read(base+8,2)==expected.size());for(auto b:expected)check(c.Read(0x20+4*local,1)==b);c.Read(4,2);c.Write(base+6,0,2);};
 auto send=[&](unsigned local,const std::vector<uint8_t>&p){for(auto b:p)c.Write(0x20+4*local,b,1);c.Write(0x102+16*local,1,2);c.Read(2,2);};
 check(!c.InjectEthernet(forwarded));check(c.InjectStream({0x4e,0x43,0x4d,0x48}));receive(2,{0x4e,0x43,0x4d,0x48});send(1,{0x4e,0x43,0x4d,0x48});check(iap_out.size()==1&&ether_out.empty());
 for(uint8_t req:{uint8_t(0x8a),uint8_t(0x84)}){setup(c,{0x21,req,0,0,2,0,0,0});c.Write(0x102,0x60,2);c.Read(2,2);}
 setup(c,{0x21,0x86,0,0,2,0,4,0});c.Write(0x20,16384,4);c.Write(0x102,2,2);c.Read(2,2);c.Write(0x102,0x60,2);c.Read(2,2);
 setup(c,{1,11,1,0,3,0,0,0});c.Write(0x102,0x60,2);c.Read(2,2);setup(c,{0x21,0x43,14,0,2,0,0,0});c.Write(0x102,0x60,2);c.Read(2,2);check(c.ncm_link_up);
 // Opposite injection order and IN request order cannot cross-deliver.
 for(unsigned round=0;round<32;round++){
  std::vector<uint8_t>eth(18);eth[0]=2;eth[12]=0x86;eth[13]=0xdd;eth[14]=uint8_t(round);
  std::vector<uint8_t>raw={0xff,0x5a,uint8_t(round)};check(c.InjectEthernet(eth));check(c.InjectStream(raw));
  if(round==0){c.Write(0x154,16,2);c.Write(0x15c,0x77,1);c.Write(0xac,0,1);receive(5,{0xa1,0,1,0,2,0,0,0});}
  receive(2,raw);
  c.Write(0x146,0x20,2);check(c.Read(0x148,2)==48);std::vector<uint8_t>ntb;for(unsigned i=0;i<48;i++)ntb.push_back(uint8_t(c.Read(0x30,1)));check(std::equal(eth.begin(),eth.end(),ntb.begin()+30));c.Read(4,2);c.Write(0x146,0,2);
  send(1,raw);send(3,request);check(iap_out.back()==raw&&ether_out.back().size()==18&&ether_out.back()[12]==0x86);
 }
 check(c.InjectStream({}));receive(2,{});
 std::vector<uint8_t>large(1514);large[0]=2;large[12]=0x86;large[13]=0xdd;for(unsigned i=14;i<large.size();i++)large[i]=uint8_t(i*17);
 check(c.InjectEthernet(large));std::vector<uint8_t>large_ntb;
 for(unsigned packet_size:{512u,512u,512u,8u}){check(c.InjectStream({0xff,0x5a}));receive(2,{0xff,0x5a});c.Write(0x146,0x20,2);check(c.Read(0x148,2)==packet_size);for(unsigned i=0;i<packet_size;i++)large_ntb.push_back(uint8_t(c.Read(0x30,1)));c.Read(4,2);c.Write(0x146,0,2);}
 check(large_ntb.size()==1544&&std::equal(large.begin(),large.end(),large_ntb.begin()+30));
 // Fill one mailbox without preventing the other channel or either OUT path.
 for(unsigned i=0;i<128;i++)check(c.InjectStream({uint8_t(i)}));check(!c.InjectStream({1}));check(c.InjectEthernet(forwarded));
 send(1,{7});send(3,request);check(iap_out.back()==std::vector<uint8_t>{7}&&ether_out.back()==forwarded);
 c.SetNcmLink(false);check(!c.InjectEthernet(forwarded));for(unsigned i=0;i<128;i++)receive(2,{uint8_t(i)});
 check(c.InjectStream({42}));receive(2,{42});c.SetNcmLink(true);
 for(unsigned i=0;i<125;i++)check(c.InjectEthernet(forwarded));check(!c.InjectEthernet(forwarded));check(c.InjectStream({43}));receive(2,{43});
 send(1,{9});check(iap_out.back()==std::vector<uint8_t>{9});c.Disconnect();check(!c.InjectStream({1})&&!c.InjectEthernet(forwarded));
 c.Connect(true);setup(c,{0,9,6,0,0,0,0,0});c.Write(0x102,0x60,2);c.Read(2,2);c.Write(0x126,0x20,2);check((c.Read(0x126,2)&0x21)==0x20);check(c.InjectStream({44}));check(c.Read(0x128,2)==1&&c.Read(0x28,1)==44);c.Read(4,2);c.Write(0x126,0,2);
 std::printf("{\"passed\":true,\"checks\":%u,\"baselineChecks\":%u,\"compositeChecks\":%u,\"scope\":\"synthetic composite MUSB register/packet model, no native composite CE driver yet\"}\n",checks,baseline_checks,checks-baseline_checks);
 }
}
