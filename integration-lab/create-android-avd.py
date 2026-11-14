"""Create this task's small AOSP ATD emulator without overwriting an existing AVD."""
from pathlib import Path
ROOT=Path('D:/AzeraEmulators');SDK=ROOT/'sdk'
image=SDK/'system-images/android-35/aosp_atd/x86_64'
assert (image/'system.img').is_file(),'Finish Android 35 AOSP ATD image installation first'
root=ROOT/'avd';root.mkdir(exist_ok=True)
avd=root/'AzeraPhone.avd';avd.mkdir(exist_ok=True)
config='''AvdId=AzeraPhone
avd.ini.displayname=Azera phone integration
avd.ini.encoding=UTF-8
PlayStore.enabled=false
abi.type=x86_64
disk.dataPartition.size=2048M
fastboot.forceColdBoot=yes
hw.accelerometer=yes
hw.audioInput=no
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
hw.ramSize=1536
hw.sdCard=no
image.sysdir.1=system-images/android-35/aosp_atd/x86_64/
tag.id=aosp_atd
tag.display=AOSP ATD
target=android-35
vm.heapSize=128
'''
for file,text in [(avd/'config.ini',config),(root/'AzeraPhone.ini',f'avd.ini.encoding=UTF-8\npath={avd}\npath.rel=avd/AzeraPhone.avd\ntarget=android-35\n')]:
    if file.exists():assert file.read_text()==text,'Existing AVD differs; inspect before editing '+str(file)
    else:file.write_text(text)
print('Created D:-backed AzeraPhone AVD, 1536 MiB RAM and two virtual CPUs')
