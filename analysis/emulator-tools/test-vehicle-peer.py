"""Compile/run the actual private UART peer header; does not boot CERF."""
from pathlib import Path
import hashlib,json,subprocess
ROOT=Path(__file__).resolve().parent
BUILD=ROOT/'vehicle-peer-tests';BUILD.mkdir(exist_ok=True)
HEADER=ROOT/'cerf-source/cerf/socs/omap3530/azera_vehicle_peer.h'
source=BUILD/'vehicle-peer-test.cpp'
source.write_text(r'''#include "../cerf-source/cerf/socs/omap3530/azera_vehicle_peer.h"
#include <cassert>
#include <iostream>
int main() {
 unsigned cases=0;AzeraVehicleCommand c;
 for(const char* line:{"1 VEHICLE 0 0","2 VEHICLE 255 255","18446744073709551615 VEHICLE_SHORT 255"}) {assert(AzeraVehicleCommand::Parse(line,0,c));++cases;}
 for(const char* line:{"0 VEHICLE 0 0","-1 VEHICLE 0 0","+1 VEHICLE 0 0","1 VEHICLE -1 0","1 VEHICLE +1 0","1 VEHICLE 256 0","1 VEHICLE 0 256","1 VEHICLE 0","1 VEHICLE 0 0 extra","1 VEHICLE_SHORT 0 0","1 VEHICLE_SHORT","1 UNKNOWN 0 0","18446744073709551616 VEHICLE 0 0","1 VEHICLE 1x 0","1 VEHICLE_RESET extra"}) {assert(!AzeraVehicleCommand::Parse(line,0,c));++cases;}
 assert(!AzeraVehicleCommand::Parse("3 VEHICLE 0 0",3,c));assert(!AzeraVehicleCommand::Parse("2 VEHICLE 0 0",3,c));cases+=2;
 AzeraMicomPreview m;AzeraVehiclePeerState state;
 m.Ack(99);assert(AzeraVehicleCommand::Parse("4 VEHICLE 5 255",3,c));assert(state.Queue(m,c));
 assert(m.rx.size()==12&&m.rx[4]==0x16&&m.rx[6]==0xe0&&m.rx[7]==3&&m.rx[8]==0x95&&m.rx[9]==5&&m.rx[10]==255);
 unsigned char xorbyte=0;for(unsigned i=5;i<11;i++)xorbyte^=m.rx[i];assert(xorbyte==m.rx[11]);++cases;
 assert(AzeraVehicleCommand::Parse("5 VEHICLE_SHORT 4",4,c));assert(state.Queue(m,c));assert(m.rx.size()==19&&state.Valid(m.rx.size()));++cases;
 AzeraVehiclePeerState restored=state;assert(restored.Valid(m.rx.size()));restored.pending[0].remaining=0;assert(!restored.Valid(m.rx.size()));restored=state;restored.pending[1].bytes=9;assert(!restored.Valid(m.rx.size()));cases+=3;
 AzeraVehiclePeerState::Pending completed;
 for(unsigned i=0;i<19;i++){m.Read();bool done=state.Read(completed);assert(done==(i==11||i==18));if(done)assert(completed.sequence==(i==11?4u:5u));assert(state.Valid(m.rx.size()));}
 assert(state.delivered==2&&state.count==0);++cases;
 assert(AzeraVehicleCommand::Parse("6 VEHICLE_RESET",5,c)&&c.reset);assert(!state.Queue(m,c));m.powered=m.announced=true;m.sequence=77;m.Ack(42);assert(state.Reset(m)&&m.rx.empty()&&!m.powered&&!m.announced&&m.sequence==77);m.tx.push_back(0x16);assert(!state.Reset(m));m.tx.clear();cases+=3;
 assert(AzeraVehicleCommand::Parse("7 VEHICLE_SHORT 4",6,c));
 for(unsigned i=0;i<32;i++){c.sequence=100+i;assert(state.Queue(m,c));}auto before=m.rx;assert(!state.Queue(m,c)&&before==m.rx);assert(!state.Reset(m));assert(state.Valid(m.rx.size()));++cases;
 AzeraMicomPreview full;full.rx.resize(506);AzeraVehiclePeerState blocked;assert(!blocked.Queue(full,c)&&full.rx.size()==506&&blocked.count==0);++cases;
 AzeraMicomPreview wrap;wrap.sequence=255;AzeraVehiclePeerState wrapstate;c.truncated=false;assert(wrapstate.Queue(wrap,c));assert(wrap.rx[1]==255&&wrap.sequence==0);assert(wrapstate.Queue(wrap,c));assert(wrap.rx[9]==0&&wrap.sequence==1);++cases;
 std::cout<<cases<<" production header cases passed\n";
}''')
vswhere=Path(r'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe')
vs=subprocess.check_output([str(vswhere),'-latest','-products','*','-requires','Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath'],text=True).strip()
vcvars=Path(vs)/'VC/Auxiliary/Build/vcvars64.bat'
exe=BUILD/'vehicle-peer-test.exe'
batch=BUILD/'run-vehicle-peer-test.cmd'
batch.write_text(f'@echo off\ncall "{vcvars}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /std:c++20 /EHsc /W4 /WX /Od /Fe:"{exe}" /Fo:"{BUILD / "vehicle-peer-test.obj"}" "{source}"\nif errorlevel 1 exit /b 1\n"{exe}"\n')
r=subprocess.run(['cmd','/d','/c',str(batch)],capture_output=True,text=True)
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
print(r.stdout)
report={'passed':True,'scope':'Actual production header parsing, Micom wire queue/checksum, RHR accounting, bounded queue and state invariants; no native CE/UI delivery claim','output':r.stdout,'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'sourceFilesSHA256':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (HEADER,HEADER.with_name('azera_micom_preview.h'))},'nativeCERFBooted':False}
(BUILD/'vehicle-peer-tests-validation.json').write_text(json.dumps(report,indent=2)+'\n')
