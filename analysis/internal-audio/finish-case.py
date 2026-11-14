"""Preserve hashed local evidence for the completed decoder investigation."""
from pathlib import Path
import datetime,hashlib,json,shutil
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
CASE=ROOT/'work/internal-audio-spectrum-20261008';OUT=ROOT/'usb-sky-menu/GMarket-v2-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
package=json.loads((OUT/'package-validation.json').read_text())
assert package['passed'] and package['sceneSHA256']==sha(OUT/'AzeraScene.dll')
assert package['archiveSHA256']==sha(ROOT/'usb-sky-menu/GMarket-v2-candidate.zip')
assert sha(HERE/'candidate/AzeraScene.dll')==package['sceneSHA256']
preview=json.loads((HERE/'spectrum-preview.json').read_text())
assert preview['scene_sha256']==package['sceneSHA256']
shutil.copyfile(OUT/'music-spectrum-validation.json',HERE/'spectrum-validation.json')
files=[('E-001',HERE/'manifest.json','python analysis/internal-audio/inventory.py','Original audio binary inventory', 'WI-002'),
 ('E-002',HERE/'native-abi-validation.json','python analysis/internal-audio/run-native.py','Original CE compatibility', 'WI-003'),
 ('E-003',OUT/'music-spectrum-validation.json','python analysis/internal-audio/validate-spectrum.py --production','Compiled scene spectrum and fault checks', 'WI-004'),
 ('E-004',OUT/'package-validation.json','python usb-sky-menu/source-local/package.py','Current package identities and validation', 'WI-005'),
 ('E-005',HERE/'spectrum-preview.json','python analysis/internal-audio/preview-spectrum.py --production','Generated-song ARM preview', 'WI-004')]
manifest=[]
for ident,source,command,title,wi in files:
 target=CASE/'evidence'/f'{ident}.json';shutil.copyfile(source,target)
 digest=sha(target);manifest.append({'id':ident,'source':str(source.relative_to(ROOT)),'sha256':digest})
 (CASE/'evidence'/f'{ident}.md').write_text(f'''### {ident}
- severity: info
- status: validated
- source_type: command
- source: {source.relative_to(ROOT).as_posix()}
- repro_command: {command}
- artifact_path: evidence/{ident}.json
- content_hash: sha256:{digest}
- linked_workitem: {wi}
- notes: {title}. Offline/lab evidence; physical playback and Bluetooth PCM are unverified.
''')
(CASE/'evidence/manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
for name in ('2026-10-08_reverse-internal-audio-report.md','field-journal.md'):
 shutil.copyfile(HERE/name,CASE/'report'/name)
(CASE/'workitems.md').write_text('''# Work Items

| ID | title | role | status | evidence | outcome |
|---|---|---|---|---|---|
| WI-001 | Establish scope and authorization | lead | done | scope.md | Owner authorized local analysis and implementation |
| WI-002 | Trace decoder and capture paths | cre | done | E-001, E-003 | Original PCM queue found; Input Mux stub confirmed |
| WI-003 | Validate real CE addresses and APIs | cre | done | E-002 | Opaque-handle assumption fixed; native test passes |
| WI-004 | Implement eased jointed strum and looping head nod | cre | done | E-003, E-005 | Current candidate byte-identical to experiment; 15 case families |
| WI-005 | Preserve updated app, validate and package | lead | done | E-004 | 130 packaged case families; native installation and exact ZIP pass |
| WI-006 | Bluetooth/radio PCM coverage | cre | requires_external_evidence | E-001, E-003 | No verified software feed in supplied files; module/headunit PCM path still required |

Decoder investigation and local implementation are complete. Universal music
capture and physical playback are explicitly unresolved. No task goal is
claimed complete for Bluetooth/radio spectrum support.

Coverage: report, hashed evidence, call flow, timeline and anonymized journal
are preserved. Physical installation was not performed.
''')
stamp=datetime.datetime.now().astimezone().isoformat()
with (CASE/'timeline.md').open('a') as f:
 f.write(f'''
## {stamp} | lead/cre/doc | decoder investigation and implementation
- action: Inventory and Ghidra analysis of codec, waveform and McBSP drivers;
  original ARM queue and mixer-setter execution; bounded observer/FFT prototype.
- result: Internal decoder PCM established at the documented boundary;
  microphone Input Mux labels do not create loopback. Bluetooth/radio unresolved.
- native repairs: dependency preload in probe; derive image base from export
  because CE HMODULE is opaque; validate relocated globals and process reads.
- implementation: preserve current Bluetooth/call UI; add decoder spectrum,
  eased jointed stroke, decorative head loop, source/version/format/lifetime checks and foreground gate.
- fixture repairs: foreground explicitly modeled for visible timer assertions;
  no product behavior weakened to satisfy tests.
- validation: 15 spectrum families; existing maintenance/voice/loader/Bluetooth/
  calls; current native install/readback/restore; package SHA/readback verified.
- evidence_ids: E-001, E-002, E-003, E-004, E-005
- next: physical decoder playback timing and verified Bluetooth/radio PCM path.
''')
scope=CASE/'scope.md';scope.write_text(scope.read_text(encoding='utf-8-sig').replace('[ ] out_of_scope reviewed','[x] out_of_scope reviewed').replace('[ ] roles assigned','[x] roles assigned'),encoding='utf-8')
print(json.dumps({'evidence_preserved':True,'scene_sha256':package['sceneSHA256'],'package_sha256':package['archiveSHA256'],'case_families':package['caseFamilies'],'bluetooth_spectrum':False}))
