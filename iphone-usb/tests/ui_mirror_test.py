"""Actual compiled ARM UI in screen-capture mode (mode file '4'), with
simulated CE/GDI/registry and a simulated driver mirror mapping."""
from pathlib import Path
import struct,json,hashlib
HERE=Path(__file__).resolve().parent
scope={'__file__':str(HERE/'ui_arm_test.py')}
exec((HERE/'ui_arm_test.py').read_text().split('\nresults=[]\n')[0],scope)
UI=scope['UI'];REGS=scope['REGS'];SP=scope['SP'];PC=scope['PC'];LR=scope['LR'];R0=scope['R0']
MIRROR=0x1000000;HEADER=960
class MirrorUI(UI):
 def __init__(self,**k):
  self.mirror_maps=0;k.setdefault('mode',b'4');self.premapped=False;super().__init__(**k)
 def hook(self,u,a,size,ctx):
  if a!=0x50fff0 and not self.premapped:u.mem_map(MIRROR,0x400000);self.premapped=True
  n=self.shims.get(a)
  if n in ('CreateFileMappingW','MapViewOfFile','CreateFileW'):
   v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<8I',u.mem_read(u.reg_read(SP),32)))
   if n=='CreateFileMappingW' and v[4]>0x300000:self.mirror_maps+=1;self.mirror_size=v[4];self.ret(16);return
   if n=='MapViewOfFile' and v[0]==16:self.ret(MIRROR);return
   if n=='CreateFileW' and v[1]!=0x80000000:
    path=self.wide(v[0])
    if path.endswith('mirror.bin'):self.wpath=path;self.ret(42);return
  super().hook(u,a,size,ctx)
 def ret(self,value):self.u.reg_write(R0,value);self.u.reg_write(PC,self.u.reg_read(LR))
 def driver(self,generation,state,error=0,**fields):
  names='magic size generation state error steps config_count active_config qt_config qt_interface ep_in ep_out enable_count session display_w display_h clear_halt width height codec profile level pings syncs asyns feeds eats rels unknown feed_bytes max_feed start_tick first_feed_tick last_feed_tick end_tick rx_bytes tx_frames capture_used'.split()
  d=dict(magic=0x314d4941,size=self.mirror_size,generation=generation,state=state,error=error);d.update(fields)
  self.u.mem_write(MIRROR,struct.pack('<%dI'%len(names),*[d.get(x,0) for x in names]))
results=[]
def passed(name):results.append({'case':name,'passed':True})
binding='Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default\\AzeraIPhoneLab.v1';policy=binding.rsplit('\\',1)[0]
u=MirrorUI();assert u.registry[policy]['bConfigurationValue']==struct.pack('<I',5) and u.mirror_maps==1 and u.mirror_size<=0x400000
passed('mode 4 writes lab-owned mux configuration policy 3 and maps capture results')
u.stage(2,ep=False);u.refresh();assert u.get(u.mail+24)==4;passed('capture test scheduled without mux endpoints in default configuration')
u.stage(10);u.driver(1,10,enable_count=1);u.refresh();u.event(15)
assert any('screen-capture mode' in s for s,r in u.labels) and any('Logging in as your PC' in s for s,r in u.labels);passed('enable state explains borrowed-trust login')
assert len(u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-mirror.bin'])==HEADER;passed('attempt log saved during enable, before any terminal state')
payload=bytes(range(256))*40
u.stage(12,2);u.driver(2,12,steps=511,qt_config=5,qt_interface=2,enable_count=1,session=1,display_w=1920,display_h=1200,width=1126,height=2436,
  codec=0x61766331,profile=100,level=51,feeds=361,feed_bytes=3000000,first_feed_tick=1000,last_feed_tick=13000,capture_used=len(payload))
u.u.mem_write(MIRROR+HEADER,payload);u.refresh();u.event(15)
saved=u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-mirror.bin'];assert len(saved)==HEADER+len(payload) and saved[HEADER:]==payload
assert '\\DiskA3\\IPhoneLab\\AzeraIPhone-run-00000002-mirror.bin' in u.files;passed('finished capture saved internally with run archive')
text=' '.join(s for s,r in u.labels)
assert 'iPhone screen video received!' in text and '1126x2436 High 51' in text and 'Frames: 361' in text and 'fps x10: 300' in text and 'kbit/s: 2000' in text,text
assert 'smaller screen size' in text;passed('result card shows resolution, profile, frame rate and bitrate')
u.usb=True;u.tick+=3000;u.refresh();assert '\\DiskB\\IPhoneLab\\AzeraIPhone-mirror.bin' in u.copies and '\\DiskB\\IPhoneLab\\AzeraIPhone-run-00000002-mirror.bin' in u.copies
passed('capture exported to flash drive')
u=MirrorUI();u.stage(7,3);u.put(u.mail+16,0x2120);u.driver(3,7,0x2120,qt_config=6);u.refresh()
assert u.registry[policy]['bConfigurationValue']==struct.pack('<I',6);u.event(15);assert any('reconnect' in s for s,r in u.labels);passed('capture config other than 5 retargets lab policy once')
u=MirrorUI();u.stage(7,3);u.put(u.mail+16,0x2120);u.driver(3,7,0x2120,qt_config=4);u.refresh();assert u.registry[policy]['bConfigurationValue']==struct.pack('<I',5);passed('never retargets to the network configuration value')
u=MirrorUI();u.tap(2);u.tap(2);assert 'bConfigurationValue' not in u.registry[policy];passed('removal deletes lab-owned mux policy')
u=MirrorUI(registry={policy:{'bConfigurationValue':struct.pack('<I',4)}});u.stage(2,ep=False);u.refresh();assert u.get(u.mail+24)==0 and u.registry[policy]['bConfigurationValue']==struct.pack('<I',4);passed('foreign policy blocks capture mode unchanged')
u=MirrorUI(registry={policy:{'bConfigurationValue':struct.pack('<I',3)}});u.stage(2,ep=False);u.refresh();assert u.get(u.mail+24)==0 and u.registry[policy]['bConfigurationValue']==struct.pack('<I',3);passed('preexisting unowned policy 3 is left untouched; capture mode not armed')
u=scope['UI']();assert u.registry[policy]['bConfigurationValue']==struct.pack('<I',3);u.stage(2,ep=False);u.refresh();assert u.get(u.mail+24)==0;passed('mode 2 unchanged: config 3 and endpoints still required')
u=MirrorUI();u.registry[policy]['MuxConfigOwned.v1']=struct.pack('<I',1)
v=MirrorUI(registry=u.registry,mode=None);assert v.registry[policy]['bConfigurationValue']==struct.pack('<I',3);passed('lab-owned capture policy returns to config 3 when mode file removed')
u=MirrorUI();u.stage(7,1);u.put(u.mail+16,0x212b);u.driver(1,7,0x212b)
u.put(MIRROR+42*4,2);u.put(MIRROR+43*4,1);u.refresh();u.event(15)
text=' '.join(s for s,r in u.labels)
assert 'mode request not sent' in text and 'usbmux connect failed before login' in text,text
passed('stuck connect names the failure and skipped mode request')
for stage,label in [(2,'open IN pipe'),(3,'open OUT pipe'),(4,'hello write'),(5,'hello read'),(6,'version validation'),(7,'v2 setup write'),(8,'SYN write'),(9,'SYN reply read'),(10,'phone RST/refused'),(11,'SYN reply validation'),(12,'ACK write')]:
 u=MirrorUI();u.stage(7,1);u.driver(1,7,0x2121)
 u.put(MIRROR+42*4,2);u.put(MIRROR+43*4,1);u.put(MIRROR+45*4,stage|0x10000);u.put(MIRROR+46*4,0x2001);u.refresh();u.event(15)
 text=' '.join(s for s,r in u.labels)
 assert 'connect failed: '+label+'  USB 2001' in text,text
passed('screen and saved session distinguish all connect failure stages')
u=MirrorUI();u.stage(10,9);u.driver(9,10);u.usb=True
# Driver archive from a generation the UI never observed, plus a later run.
old='\\DiskA3\\IPhoneLab\\AzeraIPhone-run-00000001-transfers.bin'
late='\\DiskA3\\IPhoneLab\\AzeraIPhone-run-00000009-transfers.bin'
u.files[old]=b'old driver trace';u.files[late]=b'late driver trace'
u.u.mem_write(0x750000,struct.pack('<4I',0x33544941,6160,0,0));u.refresh();u.tap(0)
assert u.files[old]==b'old driver trace' and u.files[late]==b'late driver trace'
assert '\\DiskB\\IPhoneLab\\AzeraIPhone-run-00000001-transfers.bin' in u.copies and '\\DiskB\\IPhoneLab\\AzeraIPhone-run-00000009-transfers.bin' in u.copies,u.copies
passed('exports driver archives missed by UI and generations beyond eight')
u=MirrorUI();u.stage(7,1);u.driver(1,7,0x2121)
u.put(MIRROR+42*4,2);u.put(MIRROR+43*4,2);u.put(MIRROR+45*4,16|0x10000);u.put(MIRROR+46*4,0);u.refresh();u.event(15)
assert any('QueryType failed: reply ACK write  USB 0' in s for s,r in u.labels),u.labels
passed('screen shows QueryType response ACK failure even with error zero')
u=MirrorUI();u.stage(10,1);u.driver(1,10,capture_used=80)
u.u.mem_write(MIRROR+960,b'X'*80);u.refresh();u.tap(0)
assert len(u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-mirror.bin'])==1040
assert u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-mirror.bin'][960:]==b'X'*80
passed('generic mirror preserves full diagnostics during enabling')
for reason,label in [(1,'Phone detached during receive'),(2,'Receive timed out')]:
 u=MirrorUI();u.stage(7,1);u.put(u.mail+16,0x212b);u.driver(1,7,0x212b);u.put(MIRROR+44*4,reason<<16);u.refresh();u.event(15)
 assert any(label in s for s,r in u.labels),u.labels
passed('screen distinguishes receive detach from timeout')
u=MirrorUI();u.stage(7,1);u.driver(1,7,0x212b);u.usb=True
u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-current-runs.bin']=struct.pack('<5I',0x31565249,20,100,99,1)
u.refresh();u.tap(0)
assert '\\DiskB\\IPhoneLab\\AzeraIPhone-current-runs.bin' in u.copies,u.copies
passed('current visit manifest exported with archives')
u=MirrorUI();u.stage(7,1);u.driver(1,7,0x212b);u.put(MIRROR+42*4,8);u.put(MIRROR+45*4,104|0x10000);u.put(MIRROR+46*4,1);u.refresh();u.event(15)
assert any('TLS failed: record header read  code 1' in text for text,r in u.labels),u.labels
passed('screen names TLS handshake stopping stage')
u=MirrorUI();u.stage(10,1);u.driver(1,10);u.put(MIRROR+42*4,7);u.put(MIRROR+44*4,257);u.refresh();u.event(15)
assert any('recognized - TLS required' in text for text,r in u.labels),u.labels
passed('recognized TLS-required status does not claim missing key when pair loaded')
report={'binary_sha256' :hashlib.sha256(scope['scope']['PATH'].read_bytes()).hexdigest(),'hardware_tested':False,'cases':results}
(scope['scope']['ROOT']/'iphone-usb/dist/ui-mirror-test-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
