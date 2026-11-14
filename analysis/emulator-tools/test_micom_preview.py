"""Exercise the production UART peer parser, without running vehicle firmware."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parent
header=(root/'cerf-source/cerf/socs/omap3530/azera_micom_preview.h').as_posix()
source=r'''
#include <cassert>
#include <iostream>
#include "HEADER"
std::vector<uint8_t> frame(uint8_t seq,std::initializer_list<uint8_t> data) {
 std::vector<uint8_t> v{0x16,seq,0xE0,static_cast<uint8_t>(data.size())};
 uint8_t c=seq^0xE0^static_cast<uint8_t>(data.size());
 for(auto b:data) { v.push_back(b); c^=b; } v.push_back(c); return v;
}
void send(AzeraMicomPreview& p,const std::vector<uint8_t>& v) { for(auto b:v) p.Write(b); }
int main() {
 AzeraMicomPreview p;
 p.Write(0); assert(p.tx.empty());
 auto ready=frame(7,{3});
 for(size_t i=0;i+1<ready.size();++i) p.Write(ready[i]);
 assert(p.rx.empty()); p.Write(ready.back());
 assert(p.frames==1 && !p.powered);
 assert((p.rx==std::vector<uint8_t>{0x16,7,6,1,
  0x16,0,0xE0,1,0x13,0xF2,
  0x16,1,0xE0,2,0x12,1,0xF0,
  0x16,2,0xE0,1,3,0xE0}));
 while(!p.rx.empty()) p.Read();
 auto bad=frame(8,{3,0x70}); bad.back()^=1; send(p,bad);
 assert(p.bad_checksum==1 && p.rx.empty() && !p.powered);
 send(p,frame(9,{3,0x70})); assert(p.powered && p.frames==2 && p.rx.size()==24);
 assert(p.rx[6]==0xE0 && p.rx[8]==0x12 && p.rx[12]==0xE0 && p.rx[14]==0x14 && p.rx[15]==0x71);
 for(size_t start=4;start<p.rx.size();) {
  size_t n=p.rx[start+3]+5; uint8_t c=0;
  for(size_t j=1;j+1<n;++j) c^=p.rx[start+j];
  assert(c==p.rx[start+n-1]); start+=n;
 }
 while(!p.rx.empty()) p.Read();
 send(p,frame(9,{3,0x70})); assert(p.rx.size()==4); // no duplicate power transition
 p.rx.clear(); send(p,{0x16,0,6,6}); assert(p.rx.empty()); // do not ACK ACK
 send(p,frame(10,{0x16,0x03})); assert(p.rx.size()==4); // delimiter inside payload
 p.rx.clear();
 for(int i=0;i<1000;++i) send(p,frame(static_cast<uint8_t>(i),{0x70}));
 assert(p.rx.size()<=516 && p.tx.empty());
 AzeraMicomPreview controller;
 send(controller,frame(0,{3})); controller.rx.clear();
 send(controller,frame(1,{2}));
 assert(controller.powered && controller.rx.size()==24);
 std::cout << "PASS: framing, fragmented delivery, checksum rejection, ACK, readiness/power sequence, duplicates, bounded queue\n";
}
'''.replace('HEADER',header)
with tempfile.TemporaryDirectory(prefix='azera-micom-test-') as directory:
    d=Path(directory)
    (d/'peer.cpp').write_text(source)
    vcvars=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat')
    (d/'build.bat').write_text(f'@echo off\ncall "{vcvars}" >nul\ncl /nologo /std:c++20 /EHsc /W4 peer.cpp /Fe:peer.exe\n')
    result=subprocess.run(['cmd','/c',str(d/'build.bat')],cwd=d,capture_output=True,text=True)
    if result.returncode: raise RuntimeError(result.stdout+result.stderr)
    subprocess.run([str(d/'peer.exe')],check=True)
