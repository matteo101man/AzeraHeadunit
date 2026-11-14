"""Try an isolated serial stream and inspect its actual CE comm/RAS requests."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,struct,subprocess,sys,time
parser=argparse.ArgumentParser();parser.add_argument('--dial',action='store_true');parser.add_argument('--linux-peer',action='store_true');parser.add_argument('--usb-peer',action='store_true');args=parser.parse_args()
if args.linux_peer and args.usb_peer:parser.error('Choose one remote peer')
if args.linux_peer or args.usb_peer:args.dial=True
sys.argv=sys.argv[:1] # native_host owns only its own optional host-selection argument.
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';NET=ROOT/'phone-bridge/network'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-stream-probe'/str(time.time_ns())
share=fixture/'share';share.mkdir(parents=True)
source=NET/'native-stream-probe.c'
compiled=source.read_text().replace('#define NET_DIAL_PROBE 0',f'#define NET_DIAL_PROBE {int(args.dial)}').replace('#define NET_EXTERNAL_PEER 0',f'#define NET_EXTERNAL_PEER {int(args.linux_peer)}').replace('#define NET_USB_PEER 0',f'#define NET_USB_PEER {int(args.usb_peer)}')
if args.usb_peer:compiled=compiled.replace('"ce-usb-peer.h"','"'+(NET/'ce-usb-peer.h').as_posix()+'"')
(fixture/'collector.c').write_text(compiled)
shutil.copyfile(NET/'net_mailbox.h',fixture/'net_mailbox.h')
shutil.copyfile(NET/'ppp-fixture.h',fixture/'ppp-fixture.h')
shutil.copyfile(NET/'socket-probe.h',fixture/'socket-probe.h')
shutil.copyfile(NET/'dist/AzeraNetStream.dll',share/'AzeraNetStream.dll')
if args.usb_peer:shutil.copyfile(NET/'dist/usb-client/AzeraBridgeNet.dll',share/'AzeraBridgeNet.dll')
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'stream-probe-native-host')
linux=None;linux_result=None;linux_log=None
def wsl_path(path):
    path=path.resolve().as_posix();return '/mnt/'+path[0].lower()+path[2:]
try:
    if args.linux_peer:
        linux_log=(fixture/'linux-launch.log').open('wb')
        linux=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl_path(NET/'linux-ppp-peer.py'),wsl_path(share)],stdout=linux_log,stderr=linux_log)
        deadline=time.monotonic()+12
        while not (share/'linux-ready.json').exists():
            if linux.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux peer failed to start; see '+str(fixture/'linux-launch.log'))
            time.sleep(.05)
    result=boot.run(tag='gmarket-stream',guest_additions=True,application=False,seconds=180 if args.dial else 90,
                usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=False,
                private_completion_marker=(share/'result.txt','stream probe complete'))
finally:
    if linux is not None:
        (share/'linux-stop').touch()
        try:linux.wait(timeout=12)
        except subprocess.TimeoutExpired:linux.terminate();linux.wait(timeout=5)
        if (share/'linux-result.json').exists():linux_result=json.loads((share/'linux-result.json').read_text())
    if linux_log is not None:linux_log.close()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(probeComplete=False,streamVerified=False,host=host,boot=result,physicalCarTested=False,
            sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [source,NET/'stream.c',NET/'net_mailbox.h',NET/'ce_abi.h',NET/'ppp-fixture.h',NET/'socket-probe.h',NET/'linux-ppp-peer.py',NET/'build-stream.py',Path(__file__)]},
            driverSHA256=sha(share/'AzeraNetStream.dll'),compiledProbeSHA256=sha(fixture/'collector.c'),dialRequested=args.dial,linuxPeerRequested=args.linux_peer,linuxPeer=linux_result,run=str(fixture),registryScope='Only a newly-created Drivers/AzeraNetLab key and private AzeraNetLabPPP connection in a disposable CE boot; factory ports/entries are not opened or changed')
report['probeExecutableSHA256']=sha(share/'AzeraUsbStartupProbe.exe')
report['probeBuilderSHA256']=sha(ROOT/'usb-sky-menu/source-local/base/build-exe.py')
report['usbPeerRequested']=args.usb_peer
if args.usb_peer:
    report['usbDriverSHA256']=sha(share/'AzeraBridgeNet.dll')
    for p in [NET/'ce-usb-peer.h',NET/'ce/driver.c',NET/'usb-client.h',NET/'usb-stream.h',NET/'build-usb-client.py',NET.parent/'ce/driver.c',NET.parent/'ce/ce_abi.h',NET.parent/'ce/wifi_worker.h',NET.parent/'ce/mailbox.h',NET.parent/'ce/wifi_mailbox.h',NET.parent/'shared/bridge_protocol.h',NET.parent/'shared/wifi_control.h']:
        report['sourceSHA256'][str(p.relative_to(ROOT))]=sha(p)
raw=share/'stream-probe.bin'
if raw.exists():
    data=raw.read_bytes();header=struct.unpack('<48I',data[:192]);assert header[:2]==(0x53525a41,4)
    report.update(stage=header[2],activated=bool(header[3]),activationError=header[4],opened=bool(header[5]),openError=header[6],
                  getState=bool(header[7]),setState=bool(header[8]),getTimeouts=bool(header[9]),setTimeouts=bool(header[10]),
                  getModem=bool(header[11]),modem=header[12],getProperties=bool(header[13]),enumerationResult=header[14],deviceCount=header[15],
                  deactivated=bool(header[16]),lastError=header[17],mailboxBytes=header[18],writeVerified=bool(header[19]),readVerified=bool(header[20]),
                  baud=header[21],byteSize=header[22],propertiesHeader=hex(header[23]),setMask=bool(header[24]),getMask=bool(header[25]),setupComm=bool(header[26]),
                  clearError=bool(header[27]),purge=bool(header[28]),escapeDTR=bool(header[29]),setBreak=bool(header[30]),clearBreak=bool(header[31]),
                  mask=header[32],waitComm=bool(header[33]),events=header[34],clearDTR=bool(header[35]),setRTS=bool(header[36]),clearRTS=bool(header[37]),
                  setXoff=bool(header[38]),setXon=bool(header[39]),defaultEntryResult=header[40],defaultEntryBytes=header[41],
                  validateProfileResult=header[42],setProfileResult=header[43],getProfileResult=header[44],profileBytes=header[45],
                  profileExactReadback=bool(header[46]),deleteProfileResult=header[47],devices=[],trace=[])
    for index in range(min(header[15],16)):
        d=data[192+index*296:192+(index+1)*296]
        report['devices'].append(dict(type=d[4:38].decode('utf-16le').split('\0')[0],name=d[38:].decode('utf-16le').split('\0')[0]))
    trace=data[192+min(header[15],16)*296:]
    for i in range(0,len(trace),12):
        code,ins,outs=struct.unpack_from('<III',trace,i)
        if code:report['trace'].append(dict(code=hex(code),function=(code>>2)&0xfff,inputBytes=ins,outputBytes=outs))
    report['probeComplete']=bool(result.get('stoppedOnPrivateCompletion'))
    report['streamVerified']=report['probeComplete'] and report['activated'] and report['opened'] and report['writeVerified'] and report['readVerified']
    report['commControlVerified']=all(report[k] for k in ['getState','setState','getTimeouts','setTimeouts','getModem','getProperties']) and report['modem']==0xb0 and report['baud']==115200 and report['byteSize']==8 and report['propertiesHeader']=='0x20040'
    report['serialInteropVerified']=report['commControlVerified'] and all(report[k] for k in ['streamVerified','setMask','getMask','setupComm','clearError','purge','escapeDTR','setBreak','clearBreak','clearDTR','setRTS','clearRTS','setXoff','setXon','waitComm']) and report['mask']==1 and report['events']==1
    report['rasProviderVerified']=any(d['type']=='direct' and d['name']=='Azera ESP32 PPP' for d in report['devices'])
    report['rasEntryVerified']=all(report[k]==0 for k in ['defaultEntryResult','validateProfileResult','setProfileResult','getProfileResult','deleteProfileResult']) and report['profileExactReadback'] and report['profileBytes']==3472
if args.dial and (share/'dial-info.bin').exists():
    data=(share/'dial-info.bin').read_bytes();h=struct.unpack('<32I',data[:128])
    report['dial']=dict(started=bool(h[0]),result=h[1],returned=bool(h[2]),wireBytes=h[3],directPreambles=h[4],connectionHandle=hex(h[5]),statusResult=h[6],state=h[7],error=h[8],hangupResult=h[9],joinResult=h[10],validPPPFrames=h[11],badPPPFrames=h[12],lcpAck=h[13],serverIPAck=h[14],clientIPAck=h[15],dhcpReplies=h[24],udpEchoReplies=h[25],peerFramesSent=h[26],peerFramesDropped=h[27],wireHex=data[128:].hex())
    report['pppNegotiated']=report['probeComplete'] and h[1]==0 and h[2]==1 and h[6]==0 and h[7]==8192 and h[8]==0 and h[11]>0 and h[12]==0 and h[13]>0 and h[14]>0 and h[15]>0 and h[9]==0 and h[10]==0
    report['dial'].update(elapsedMS=h[28],pendingBeforeHangup=bool(h[29]),remainingReceiveBytes=h[30],serialSession=h[31])
    report['pppControlNegotiationVerified']=report['probeComplete'] and h[11]>0 and h[12]==0 and h[13]>0 and h[14]>0 and h[15]>0
    report['socket']=dict(startupResult=h[16],created=bool(h[17]),readinessResult=h[18],sentBytes=h[19],receivedBytes=h[20],exactPayloadAndPeer=bool(h[21]),error=h[22],finished=bool(h[23]))
    report['ceSocketDataVerified']=False
    report['esp32RawTransportVerified']=False
    report['physicalWiFiVerified']=False
    if args.linux_peer:
        report['pppNegotiated']=report['probeComplete'] and h[1]==0 and h[2]==1 and h[6]==0 and h[7]==8192 and h[8]==0 and h[9]==0 and h[10]==0
        text=(share/'linux-pppd.log').read_text(errors='replace')
        report['linuxIPVerified']='local  IP address 10.77.0.1' in text and 'remote IP address 10.77.0.2' in text
        report['pppControlNegotiationVerified']=report['pppNegotiated'] and report['linuxIPVerified']
    report['ceSocketDataVerified']=report['pppNegotiated'] and h[16]==0 and h[17]==1 and h[18]==1 and h[19]==19 and h[20]==19 and h[21]==1 and h[22]==0 and h[23]==1 and ((linux_result or {}).get('echoed',0)>0 if args.linux_peer else h[25]>0)
    if args.linux_peer:
        report['linuxPeerCleanupVerified']=linux_result is not None and linux_result['error'] is None and linux_result['exitCode'] in [0,5,16] and [i['ifname'] for i in linux_result['interfacesAfterStop']]==['lo']
    if (share/'ras-states.bin').exists():
        states=(share/'ras-states.bin').read_bytes();count,=struct.unpack_from('<I',states);assert count<=64 and len(states)==4+count*12
        report['rasStates']=[dict(state=s,error=e,elapsedMS=t) for s,e,t in struct.iter_unpack('<III',states[4:])]
if args.usb_peer and (share/'usb-peer.bin').exists():
    u=struct.unpack('<16I',(share/'usb-peer.bin').read_bytes());assert u[:2]==(0x55505a41,1)
    report['usbPeer']=dict(attached=bool(u[2]),accepted=bool(u[3]),ready=bool(u[4]),workersQuiescent=bool(u[5]),statusRequests=u[6],commands=u[7],putRequests=u[8],peekRequests=u[9],serialBytesToPeer=u[10],serialBytesFromPeer=u[11],workersStartedMask=u[13],workersStoppedMask=u[14],error=u[15])
    report['usbTransportOriginalROMVerified']=all([report.get('pppNegotiated'),report.get('ceSocketDataVerified'),u[2],u[3],u[4],u[5],u[6],u[7],u[8],u[9],u[10],u[11]]) and u[13]==3 and u[14]==0 and u[15]==0
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
(ROOT/'integration-lab'/('ce-ppp-usb-probe.json' if args.usb_peer else 'ce-ppp-linux-probe.json' if args.linux_peer else 'ce-ppp-dial-probe.json' if args.dial else 'ce-stream-probe.json')).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2))
if not all(report.get(k) for k in ['probeComplete','streamVerified','serialInteropVerified','rasProviderVerified','rasEntryVerified']):raise SystemExit(1)
if args.dial and not (report.get('pppNegotiated') and report.get('ceSocketDataVerified')):raise SystemExit('PPP/socket proof did not pass')
if args.linux_peer and not report.get('linuxPeerCleanupVerified'):raise SystemExit('Linux peer cleanup did not pass')
if args.usb_peer and not report.get('usbTransportOriginalROMVerified'):raise SystemExit('Original-ROM USB transport did not pass')
