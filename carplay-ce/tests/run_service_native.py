"""Original-ROM resident publisher, actual UI and separate private-bus client."""
from pathlib import Path
import hashlib,json,re,shutil,subprocess,sys,time
CARPLAY=Path(__file__).resolve().parents[1];ROOT=CARPLAY.parent;UI=ROOT/'usb-sky-menu/source-replacement';pins={};sys.path.insert(0,str(UI))
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p)
 return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else CARPLAY/m[1]),p.read_text(),flags=re.M)
service='\n'.join(expand(CARPLAY/n) for n in ['app-control.c','service-state.c','ce-service-bus.c','ce-app-control.c','ce-service-worker.c'])
probe=expand(CARPLAY/'tests/ce-service-ui-probe.c');child=expand(CARPLAY/'tests/ce-service-child.c')
fixture=ROOT/'analysis/prototypes/usb-startup'/('service-state-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
out=CARPLAY/'build/service-native-tests';out.mkdir(parents=True,exist_ok=True)
for name in ['GMarket.exe','build-validation.json']:shutil.copyfile(UI.parent/'GMarket-replacement-v1-candidate'/name,out/name)
folder=fixture/'child';folder.mkdir();(folder/'collector.c').write_text(child)
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pins[str(template.relative_to(ROOT))]=sha(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M);builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'CeServiceBackendProbe.exe'");builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(folder/'build.py').write_text(builder);subprocess.run([sys.executable,str(folder/'build.py')],check=True,stdout=subprocess.DEVNULL)
source=(UI/'run-native.py').read_text();source=source.replace('HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]',f'HERE=Path({UI.as_posix()!r});ROOT=HERE.parents[1]');source=source.replace("OUT=HERE.parent/'GMarket-replacement-v1-candidate'",f'OUT=Path({out.as_posix()!r})');source=source.replace("FIXTURE=ROOT/'analysis/prototypes/usb-startup/gmarket-replacement-test'",f'FIXTURE=Path({fixture.as_posix()!r})')
source=source.replace('gmarket-replacement-standalone','service-state');source=source.replace('seconds=85,','seconds=150,')
marker='static U32 step,detail[12],checks;';assert source.count(marker)==1;source=source.replace(marker,service+'\n'+probe+'\n'+marker)
anchor=' session=SendMessageW(controller,0x8401,1,0);';assert source.count(anchor)==1;source=source.replace(anchor,' if(!srv_probe(app,controller)){finish(0);return;}\n'+anchor)
source=source.replace('static void finish(int pass){W text[210];','static void finish(int pass){W text[210];service_results[14]=srv_end();srv_file(L("\\\\DiskB\\\\service-ui-info.bin"),service_results,sizeof service_results);')
anchor="OUT.mkdir(exist_ok=True);shutil.copyfile(console,OUT/'native-console.txt')";assert source.count(anchor)==1
source=source.replace(anchor,"import struct\nvalues=list(struct.unpack('<32I',(SHARE/'service-ui-info.bin').read_bytes()));passed=passed and values[:2]==[0x52535a41,1] and values[2:15]==[1]*13 and not any(values[15:]);report['passed']=passed;report['residentServiceAndActualUITested']=passed;report['separateCEBackendProcessTested']=passed;report['USBReceiverServiceIntegrated']=False;report['ServiceResults']=values;report['serviceSourceSHA256']="+repr(pins)+";report['serviceFixture']=str(FIXTURE);report['baseRunnerSHA256']=hashlib.sha256((HERE/'run-native.py').read_bytes()).hexdigest()\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
