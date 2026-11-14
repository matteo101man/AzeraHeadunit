"""Create a labelled synthetic USB peer, preserving captured baseline descriptors."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
capture=ROOT/'iphone-usb/evidence/car-after-setup-fix/AzeraIPhone-report.bin';raw=capture.read_bytes()
device=bytearray(raw[88:106]);assert device[:2]==b'\x12\x01' and device[8:10]==b'\xac\x05'
device[10:14]=struct.pack('<HH',0x12af,0x7ffe);device[14:17]=bytes([1,2,3])
configs=[raw[336+i*4096:336+i*4096+struct.unpack_from('<I',raw,304+i*4)[0]] for i in range(4)]
assert all(c[:2]==b'\x09\x02' and len(c)==struct.unpack_from('<H',c,2)[0] for c in configs)
configs.append(configs[2][:5]+b'\x05'+configs[2][6:])
# Synthetic config6: measured baseline config3 with a standard NCM function.
# No claim that these new descriptors were captured from a physical iPhone.
ncm=bytes.fromhex('0904020001020d0000 0524001001 0524060203 0d240f0400000000ea05000000 06241a000111 07058703100009 09040300000a000000 09040301020a000000 07058602000200 07050502000200')
c=bytearray(configs[2]+ncm);c[2:4]=struct.pack('<H',len(c));c[4]=4;c[5]=6;configs.append(bytes(c))
out=['// Synthetic Apple VID USB peer for isolated CE enumeration. No identity/authentication keys.','#pragma once','#include <vector>','#include <cstdint>','namespace AzeraUsbLab {']
for name,data in [('device',bytes(device))]+[(f'config{i+1}',c) for i,c in enumerate(configs)]:out.append('inline const std::vector<uint8_t> '+name+'={'+','.join(str(x) for x in data)+'};')
out.append('inline const std::vector<uint8_t>* configs[]={'+','.join('&config'+str(i+1) for i in range(6))+'};\n}')
target=HERE/'descriptors.h';target.write_text('\n'.join(out)+'\n')
meta=dict(synthetic=True,sourceCaptureSHA256=hashlib.sha256(raw).hexdigest(),producerSHA256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),generatedSHA256=hashlib.sha256(target.read_bytes()).hexdigest(),vid='05AC',pid='12AF',release='7FFE',baselineConfigurationsCopied=4,configuration6Synthesized=True,phoneAuthenticationIdentityIncluded=False)
(HERE/'descriptors.json').write_text(json.dumps(meta,indent=2)+'\n');print(json.dumps(meta,indent=2))
