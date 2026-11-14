"""Check current evidence identities and preserve a coherent ordinary USB baseline."""
from pathlib import Path
import hashlib,json,sys,zlib,re
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
baseline=ROOT/'usb-sky-menu/AzeraSafeMenu-v1/AzeraScene.dll'
assert digest(baseline)=='e0dfb3bde98e3c5f20f6df94de0f2075aa8733d9b4746b7e1fd6a519d842d649'
assert len(baseline.read_bytes())==314880 and zlib.crc32(baseline.read_bytes())==0x9e8e0fa7
identity=(ROOT/'usb-sky-menu/source-safe-loader/scene-identity.h').read_text()
assert '314880u' in identity and '0x9e8e0fa7u' in identity
pe=pefile.PE(str(baseline))
baseline_report={'file':str(baseline),'bytes':len(baseline.read_bytes()),'sha256':digest(baseline),
    'machine':'ARM/Thumb interworking 0x1c2','subsystem':'Windows CE GUI 9','entry':hex(pe.OPTIONAL_HEADER.ImageBase+pe.OPTIONAL_HEADER.AddressOfEntryPoint),
    'imports':[i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports],
    'highlow_relocations':sum(e.type==3 for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries),
    'provenance':'Preserved pre-bridge baseline restored from disposable native test staging; new candidate is separate.',
    'device_tested':False}
(ROOT/'usb-sky-menu/safe-scene-build-validation.json').write_text(json.dumps(baseline_report,indent=2)+'\n')
manifest=json.loads((ROOT/'analysis/bluetooth-re/manifest.json').read_text())
assert all(digest(ROOT/item['path'])==item['sha256'] for item in manifest['inputs'])
reports={name:json.loads((HERE/(name+'.json')).read_text()) for name in
    ('validation','client-validation','serializer-validation','management-validation','calls-validation','native-validation')}
reports['homebrew-validation']=json.loads((ROOT/'usb-sky-menu/GMarket-v2-candidate/bluetooth-owner-validation.json').read_text())
assert all(r['passed'] for r in reports.values())
assert reports['native-validation']['bridge_sha256']==digest(HERE/'candidate/ABH.dll')
assert reports['validation']['bridge_sha256']==digest(HERE/'candidate/ABH.dll')
native=reports['native-validation'];assert digest(ROOT/native['log'])==native['log_sha256']
scene=ROOT/'usb-sky-menu/GMarket-v2-candidate/AzeraScene.dll'
call_ui=json.loads((scene.parent/'call-ui-validation.json').read_text())
assert call_ui['passed'] and call_ui['scene_sha256']==digest(scene)
assert reports['homebrew-validation']['scene_sha256']==digest(scene)
report={'passed':True,'original_inputs_unchanged':True,'ordinary_usb_baseline_preserved':True,
    'bridge_sha256':digest(HERE/'candidate/ABH.dll'),'owner_candidate_sha256':digest(HERE/'candidate/btNeoP.exe'),
    'homebrew_candidate_sha256':digest(scene),'test_reports':list(reports),
    'new_arm_cases':sum(len(reports[n]['cases']) for n in reports if n!='native-validation')+len(call_ui['cases']),
    'native_checks':len(native['checks']),'deployed':False,'physical_audio_verified':False}
(HERE/'completion.json').write_text(json.dumps(report,indent=2)+'\n')
print(f"{report['new_arm_cases']} new ARM cases + {report['native_checks']} native CE checks passed; baseline and originals preserved")
