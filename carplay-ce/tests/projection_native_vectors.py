"""Explicit synthetic main-display policy, independently encoded by Rust."""
from pathlib import Path
import plistlib,struct,subprocess
from usb_main_touch_vectors import create as touch_create
import info_native_vectors

def profile():
 oracle=Path(__file__).resolve().parents[1]/'build/touch-input-tests/oracle.exe'
 uuid='b7e6c5a0-1111-4000-8000-000000000001'
 r=subprocess.run([str(oracle)],input=f'device 800 480 {uuid}\n'.encode(),capture_output=True);assert not r.returncode
 device=plistlib.loads(bytes.fromhex(r.stdout.decode().strip()))
 return dict(sourceVersion='0.1-lab',features=(1<<7)|(1<<32)|(1<<37)|(1<<38),statusFlags=4,model='AzeraCE',manufacturer='Community',deviceID='AZERA-LAB-ONLY',name='Azera Headunit',bluetoothIDs=[],nightMode=False,rightHandDrive=False,displays=[dict(uuid=uuid,type=110,maxFPS=15,widthPixels=800,heightPixels=480,widthPhysical=154,heightPhysical=86,features=8,cornerMasks=False)],hidDevices=[device],keepAliveLowPower=False,keepAliveSendStatsAsBody=False)

def create(share,rtsp_oracle,plist_oracle):
 old=dict(info_native_vectors.PROFILE);old_tree=info_native_vectors.tree
 def data_tree(value):
  if isinstance(value,bytes):return b'\4'+struct.pack('>I',len(value))+value
  return old_tree(value)
 try:
  info_native_vectors.tree=data_tree
  info_native_vectors.PROFILE.clear();info_native_vectors.PROFILE.update(profile())
  return touch_create(share,rtsp_oracle,plist_oracle)
 finally:
  info_native_vectors.tree=old_tree
  info_native_vectors.PROFILE.clear();info_native_vectors.PROFILE.update(old)
