"""ARM profile encoding against pinned Rust plist/HID encoders and Python decode."""
from pathlib import Path
import plistlib
HERE=Path(__file__).resolve().parents[1]
base=HERE/'tests/validate_receiver_info.py'
code=base.read_text(encoding="utf-8").split('rng=random.Random',1)[0]
code=code.replace("OUT=HERE/'build/receiver-info-tests'","OUT=HERE/'build/projection-info-tests'")
code=code.replace("expand(HERE/'receiver-info.c')+", "expand(HERE/'receiver-info.c')+'\\n'+expand(HERE/'hid-touch.c')+'\\n'+expand(HERE/'projection-info.c')+")
code=code.replace('CP_RECEIVER_INFO config;\\nuint32_t Seed', 'CP_RECEIVER_INFO config;CP_PROJECTION_INFO profile;\\nuint32_t Encode(void){return cp_projection_info(&build,&config,&profile);}\\nuint32_t NullProfile(void){return cp_projection_info(&build,&config,0);}\\nuint32_t ProfileSize(void){return sizeof profile;}\\nuint32_t Seed')
exec(compile(code,str(base),'exec'))
assert call('ProfileSize')==68
for p in [base,HERE/'projection-info.c',HERE/'projection-info.h',HERE/'hid-touch.c',HERE/'hid-touch.h',HERE/'tests/reference/livi-hid.rs',manifest_path.parent/'native/crates/livi-cp/src/info.rs']:
 pins[str(p.relative_to(ROOT))]=sha(p)
assert sha(manifest_path.parent/'native/crates/livi-cp/src/info.rs')==manifest['files']['native/crates/livi-cp/src/info.rs']['sha256']
hid_meta=HERE/'build/touch-input-tests/validation.json';hid_report=json.loads(hid_meta.read_text());assert hid_report['passed']
hid_oracle=hid_meta.parent/'oracle.exe';assert sha(hid_oracle)==hid_report['sourceSHA256'][str(hid_oracle.relative_to(ROOT))]
pins[str(hid_oracle.relative_to(ROOT))]=sha(hid_oracle);pins[str(hid_meta.relative_to(ROOT))]=sha(hid_meta)
config=symbols['config'];profile=symbols['profile'];rng=random.Random(0x43415053);checks=[]

def seed(enabled=3,backends=15,w=800,h=480,wm=154,hm=86,fps=15,uuid='b7e6c5a0-1111-4000-8000-000000000001',night=0,rhd=0):
 names=['Azera Headunit','AzeraCE','Community','AZERA-LAB','0.1-lab']
 u.mem_write(config,b''.join(s.encode()+bytes(cap-len(s.encode())) for s,cap in zip(names,[96,96,96,96,64]))+struct.pack('<II',night,rhd))
 raw=struct.pack('<7I',enabled,backends,w,h,wm,hm,fps)+uuid.encode()+bytes(37-len(uuid.encode()))+bytes(3);assert len(raw)==68;u.mem_write(profile,raw)
 return names

def encoded(fn='Encode'):
 r=call(fn);out=bytes(u.mem_read(data,word(builder)));return r,out

def tree(v):
 if isinstance(v,bool):return 0,v
 if isinstance(v,int):return 1,v
 if isinstance(v,str):return 3,v
 if isinstance(v,bytes):return 4,v
 if isinstance(v,list):return 5,[tree(x) for x in v]
 return 6,[(k,tree(x)) for k,x in v.items()]

seed(enabled=0,backends=0);r,disabled=encoded();assert r==0 and encoded('NullProfile')==(0,disabled)
assert call('cp_receiver_info',builder,config)==0 and bytes(u.mem_read(data,word(builder)))==disabled
assert plistlib.loads(disabled)['features']==0 and plistlib.loads(disabled)['displays']==[]
checks.append('null/disabled profile exactly preserves the existing control-only bytes')
refs=[];actual=[]
for i in range(160):
 w,h=rng.randint(2,800),rng.randint(2,480);wm,hm=rng.randint(1,2000),rng.randint(1,2000);fps=rng.randint(1,60);touch=i%2;night=i%2;rhd=(i//2)%2;uuid=f'b7e6c5a0-1111-4000-8000-{i:012x}'
 names=seed(enabled=1+touch*2,backends=7+touch*8,w=w,h=h,wm=wm,hm=hm,fps=fps,uuid=uuid,night=night,rhd=rhd)
 display=dict(uuid=uuid,type=110,maxFPS=fps,widthPixels=w,heightPixels=h,widthPhysical=wm,heightPhysical=hm,features=8 if touch else 0,cornerMasks=False)
 devices=[]
 if touch:
  r=subprocess.run([str(hid_oracle)],input=f'device {w} {h} {uuid}\n'.encode(),capture_output=True);assert r.returncode==0;devices=[plistlib.loads(bytes.fromhex(r.stdout.decode().strip()))]
 expected=dict(sourceVersion=names[4],features=(1<<7)|(1<<32)|(1<<37)|(1<<38),statusFlags=4,model=names[1],manufacturer=names[2],deviceID=names[3],name=names[0],bluetoothIDs=[],nightMode=bool(night),rightHandDrive=bool(rhd),displays=[display],hidDevices=devices,keepAliveLowPower=False,keepAliveSendStatsAsBody=False)
 r,out=encoded();assert r==0 and plistlib.loads(out)==expected
 refs.append(wiretree(tree(expected)).hex());actual.append(out)
 assert not any(u.mem_read(builder+16,word(builder+8)*48))
r=subprocess.run([str(OUT/'oracle.exe')],input=('\n'.join(refs)+'\n').encode(),capture_output=True);assert not r.returncode
assert actual==[bytes.fromhex(s) for s in r.stdout.decode().splitlines()]
checks.append('160 main-display and optional-touch profiles match Rust plist bytes and independent Python decode; HID devices match unchanged Rust encoder')
for touch in [0,2]:
 seed(enabled=5|touch,backends=7|(8 if touch else 0));r,out=encoded();assert not r;expected=plistlib.loads(out)
 assert expected['modes']==dict(resources=[dict(resourceID=1,transferType=1,transferPriority=100,takeConstraint=100,borrowConstraint=100,unborrowConstraint=100)]) and not any(k in expected for k in ['audioFormats','audioLatencies'])
 reference=subprocess.run([str(OUT/'oracle.exe')],input=(wiretree(tree(expected)).hex()+'\n').encode(),capture_output=True);assert not reference.returncode and out==bytes.fromhex(reference.stdout.decode().strip())
 assert len(expected['hidDevices'])==bool(touch) and not any(u.mem_read(builder+16,word(builder+8)*48))
checks.append('explicit startup screen-only modes match Rust plist bytes with nice-to-have Take policy and no audio/app-state or implicit default ownership')
bad=[]
for field,values in {0:[2,4,0xffffffff],1:[0,1,3,7,16,0xffffffff],2:[0,1,801,0xffffffff],3:[0,1,481,0xffffffff],4:[0,2001,0xffffffff],5:[0,2001,0xffffffff],6:[0,61,0xffffffff]}.items():
 for value in values:
  seed();u.mem_write(profile+field*4,struct.pack('<I',value));r,out=encoded();assert r==2 and not out,(field,value);assert not any(u.mem_read(builder+16,118800-16));bad.append([field,value])
checks.append('unknown flags, missing required backends and invalid coded/physical/FPS bounds erase old output and temporary references')
for uuid in ['', 'x'*36,'b7e6c5a0_1111-4000-8000-000000000001','g7e6c5a0-1111-4000-8000-000000000001']:
 seed(uuid=uuid);assert encoded()==(2,b'')
seed();u.mem_write(profile+64,b'X');assert encoded()==(2,b'')
checks.append('malformed/nonterminated display UUIDs cannot create a mismatched HID association')
for field in [448,452]:
 seed();u.mem_write(config+field,struct.pack('<I',2));assert encoded()==(2,b'')
for offset in [0,96,192,288,384]:
 seed();u.mem_write(config+offset,b'\0');assert encoded()==(2,b'')
seed();u.mem_write(config,b'\xff');assert encoded()==(2,b'')
seed();u.mem_write(config,b'\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e\0');r,out=encoded();assert not r and plistlib.loads(out)['name']=='日本語'
checks.append('invalid identity/UTF-8/boolean policy erases output; explicit Unicode identity remains valid')
report=dict(passed=True,compiledARM=True,groups=len(checks),referenceComparisons=160,rejectedScalarPolicies=len(bad),contextBytes=68,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),oracleSHA256=sha(OUT/'oracle.exe'),upstreamCommit=manifest['commit'],checks=checks,productionAdvertisingEnabled=False,controlConnectionBindingTested=False,physicalPhoneTested=False,scope='Explicit bounded main-display/optional-touch profile encoder only. No installed startup, control-channel binding, audio, real accessory authentication or physical acceptance.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
