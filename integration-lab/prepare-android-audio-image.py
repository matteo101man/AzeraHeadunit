"""Prepare a separate full AOSP image/AVD; retain the existing ATD fixture.
Official API35 default x86_64 revision2, with repository SHA1 verification.
"""
from pathlib import Path
import hashlib,json,urllib.request,zipfile
ROOT=Path('D:/AzeraEmulators');SDK=ROOT/'sdk'
URL='https://dl.google.com/android/repository/sys-img/android/x86_64-35_r02.zip'
SIZE=782404023;SHA1='2d857d170c0d1b827149565da34b3383e5306f7f'
archive=ROOT/'downloads/android35-default-x86_64-r02.zip';archive.parent.mkdir(exist_ok=True)
if not archive.exists():
 partial=archive.with_suffix('.partial')
 if partial.exists():raise RuntimeError('Existing partial download: inspect/resume its current process instead of starting another')
 with urllib.request.urlopen(URL,timeout=40) as response,partial.open('wb') as output:
  total=0
  while True:
   block=response.read(1024*1024)
   if not block:break
   output.write(block);total+=len(block)
   if total%(64*1024*1024)==0:print('Full AOSP image download',total,'of',SIZE,flush=True)
 assert partial.stat().st_size==SIZE;partial.rename(archive)
def hash_file(path,algorithm):
 h=hashlib.new(algorithm)
 with path.open('rb') as f:
  while block:=f.read(1024*1024):h.update(block)
 return h.hexdigest()
assert archive.stat().st_size==SIZE and hash_file(archive,'sha1')==SHA1
target=SDK/'system-images/android-35/default';target.mkdir(parents=True,exist_ok=True)
if not (target/'x86_64/system.img').is_file():
 with zipfile.ZipFile(archive) as package:
  for entry in package.infolist():assert (target/entry.filename).resolve().is_relative_to(target.resolve())
  package.extractall(target)
image=target/'x86_64';assert (image/'kernel-ranchu').is_file() and (image/'source.properties').is_file()
avd=ROOT/'avd/AzeraPhoneAudio.avd';avd.mkdir(parents=True,exist_ok=True)
config='''AvdId=AzeraPhoneAudio
avd.ini.displayname=Azera full Android audio test
avd.ini.encoding=UTF-8
PlayStore.enabled=false
abi.type=x86_64
disk.dataPartition.size=2048M
fastboot.forceColdBoot=yes
hw.accelerometer=yes
hw.audioInput=yes
hw.audioOutput=yes
hw.battery=yes
hw.camera.back=none
hw.camera.front=none
hw.cpu.arch=x86_64
hw.cpu.ncore=2
hw.gpu.enabled=yes
hw.gpu.mode=swiftshader
hw.keyboard=yes
hw.lcd.density=240
hw.lcd.height=1280
hw.lcd.width=720
hw.mainKeys=no
hw.ramSize=2048
hw.sdCard=no
image.sysdir.1=system-images/android-35/default/x86_64/
tag.id=default
tag.display=Default Android System Image
target=android-35
vm.heapSize=128
'''
if not (avd/'config.ini').exists():(avd/'config.ini').write_text(config)
pointer=ROOT/'avd/AzeraPhoneAudio.ini'
if not pointer.exists():pointer.write_text(f'avd.ini.encoding=UTF-8\npath={avd}\npath.rel=avd/AzeraPhoneAudio.avd\ntarget=android-35\n')
report=dict(prepared=True,officialURL=URL,archive=str(archive),bytes=SIZE,repositorySHA1=SHA1,archiveSHA256=hash_file(archive,'sha256'),
 image=str(image),avd='AzeraPhoneAudio',serial='emulator-5558',ramMiB=2048,cores=2,existingATDModified=False,
 producerSHA256=hash_file(Path(__file__),'sha256'),sourceProperties=(image/'source.properties').read_text())
(ROOT/'audio-image-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
