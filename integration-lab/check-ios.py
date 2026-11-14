"""Credential-free control-service and UIKit capability probe in the existing VM.
Run inside VPhoneLab; never opens apps, changes account state or captures screens.
"""
import json, sys, time
from pathlib import Path
sys.path.insert(0, '/mnt/d/iOS-research/native-mint')
from vphone_guest import Guest

out = Path('/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-status.json')
guest = Guest()
result = {'physicalUSBTested': False, 'bluetoothRadioTested': False,
          'observed': time.time(),
          'note': 'Guest VM control is separate from the headunit phone transport.'}
try:
    # The installed agent's primary API docs establish this cheap endpoint.
    guest.http('GET', '/v1/health', timeout=12)
    result['controlServiceReachable'] = True
    body = json.dumps({'id': 1, 'method': 'script.eval', 'params': {
        'source': '''
var p=ObjC.classes.NSProcessInfo.processInfo();
function loaded(name){try{return !!ObjC.use(name);}catch(e){return false;}}
({os_version:p.operatingSystemVersionString().toString(),
  cpu_count:Number(p.processorCount()),
  physical_memory_bytes:Number(p.physicalMemory()),
  low_power_mode:!!p.isLowPowerModeEnabled(),
  uikit_loaded:loaded('UIDevice'),
  core_bluetooth_loaded:loaded('CBCentralManager')});
''', 'timeout': 45}}).encode()
    reply = guest.http('POST', '/v1/rpc', body, timeout=55).get('result', {})
    result['controlServiceReachable'] = True
    result['capabilityProbe'] = reply
except Exception as exc:
    result['error'] = type(exc).__name__ + ': ' + str(exc)
history=out.parent/'ios-probes';history.mkdir(exist_ok=True)
(history/(str(time.time_ns())+'.json')).write_text(json.dumps(result,indent=2)+'\n')
out.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result, indent=2))
