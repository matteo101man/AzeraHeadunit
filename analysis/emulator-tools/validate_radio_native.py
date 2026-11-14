"""Validate real OEM UART transmissions from the bounded v4 native test.

Requires test_azera_boot.py --tag radio-v4-final and its touch schedule. This
validates command delivery, not reception/audio or synthetic tuner state.
"""
from pathlib import Path
import argparse, hashlib, json, re

ROOT=Path(__file__).resolve().parents[2]
TOOLS=ROOT/'analysis/emulator-tools'
parser=argparse.ArgumentParser()
parser.add_argument('--tag',default='radio-v4-final')
parser.add_argument('--dll',type=Path,default=ROOT/'usb-sky-menu/AzeraSkyMenu-v4/MatMessage.dll')
args=parser.parse_args()
tag=args.tag
boot=json.loads((TOOLS/f'azera-{tag}-boot-result.json').read_text())
log=(TOOLS/f'azera-{tag}-boot.log').read_text(errors='replace')
frames=[]
for match in re.finditer(r'\[t\+([\d.]+)s\].*Azera guest Micom outbound frame=(\d+) bytes=([0-9A-F ]+)',log):
    wire=bytes.fromhex(match[3])
    assert wire[0]==0x16 and len(wire)==wire[3]+5
    checksum=0
    for byte in wire[1:-1]: checksum^=byte
    assert checksum==wire[-1]
    frames.append({'seconds':float(match[1]),'sequence':int(match[2]),'device':wire[2],
                   'opcode':wire[4],'payload':wire[5:-1].hex(),'wire':match[3]})
assert not boot['fatalReported'] and boot['freshScreenshot'] and boot['exitCode']==124
dll=args.dll
assert boot['stagedHomebrewSha256']==hashlib.sha256(dll.read_bytes()).hexdigest()
expected=[('FM source',0x81,1,''),('Audio on',0xD0,0xA2,'01'),
          ('Seek up on OEM cached AM band',0x71,0x27,''),('Tune up on OEM cached AM band',0x71,0x24,'00'),
          ('Volume up',0xD0,0xA1,'0002'),('Mute toggle',0xD0,0xA2,'ff'),
          ('Audio off',0xD0,0xA2,'00')]
observed=[]
for name,device,opcode,payload in expected:
    matches=[f for f in frames if f['seconds']>75 and (f['device'],f['opcode'],f['payload'])==(device,opcode,payload)]
    assert matches,name+' did not reach virtual UART'
    observed.append({'control':name,'frames':matches})
report={'method':'Final ARM DLL loaded by original HGAMedia in original CE ROM; touchscreen and original LibComm/UComH/MCU driver UART path',
        'dllSha256':boot['stagedHomebrewSha256'],'bootReport':str(TOOLS/f'azera-{tag}-boot-result.json'),
        'wireLog':str(TOOLS/f'azera-{tag}-boot.log'),'commandDeliveryPassed':True,'observed':observed,
        'seekTuneBand': 'OEM cached AM (0x71); preview supplies radio power/source but no FM band acknowledgement',
        'seekTuneGuardFixtureTests':str(ROOT/'usb-sky-menu/v4-controller-validation.json'),
        'physicalDeviceTested':False,'broadcastReceptionVerified':False,'carSpeakerAudioVerified':False,
        'bluetoothPhoneConnectionVerified':False,'bluetoothMetadataVerified':False,
        'originalRomSha256':boot['romSha256'],'simulatedMicom':True,'mapsReadOnly':boot['readonlyMaps']}
(ROOT/f'desktop-emulator/{tag}-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'dllSha256':report['dllSha256'],'controls':[x['control'] for x in observed]},indent=2))
