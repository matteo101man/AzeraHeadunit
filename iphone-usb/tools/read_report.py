"""Decode saved CE snapshot without opening any USB devices."""
from pathlib import Path
import argparse,json,struct,sys
from descriptor_decode import configuration
FIELDS=['magic','size','generation','state','error','heartbeat','command','vid','pid','release','config_count','active_config','interface_number','ep_in','ep_out','mux_version','tx_packets','rx_packets','last_usb_error','last_bytes','nonce','text_bytes']
STATES=['offline','collecting','descriptors','version','connect','reply','confirmed','fault','mux_version_confirmed','phone_service_confirmed','capture_enabling','capture_streaming','capture_done']
def decode_report(data):
    if len(data)!=33104:raise ValueError('wrong snapshot size')
    fields=dict(zip(FIELDS,struct.unpack_from('<22I',data)))
    if fields['magic']!=0x31504941 or fields['size']!=len(data):raise ValueError('snapshot identity/version mismatch')
    if fields['config_count']>8 or fields['text_bytes']>192:raise ValueError('invalid snapshot bounds')
    fields['state_name']=STATES[fields['state']] if fields['state']<len(STATES) else 'unknown'
    fields['text']=data[108:108+fields['text_bytes']].decode('utf-8',errors='replace')
    fields['device_descriptor_hex']=data[88:106].hex();fields['configurations']=[]
    lengths=struct.unpack_from('<8I',data,304)
    for i,n in enumerate(lengths):
        if n>4096:raise ValueError('invalid configuration length')
        if n:
            raw=data[336+i*4096:336+i*4096+n]
            item={'index':i,'raw_hex':raw.hex()}
            try:item['decoded']=configuration(raw)
            except ValueError as e:item['decode_error']=str(e)
            fields['configurations'].append(item)
    return fields
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('report');p.add_argument('--extract-to');a=p.parse_args()
    report=decode_report(Path(a.report).read_bytes())
    if a.extract_to:
        out=Path(a.extract_to);out.mkdir(parents=True,exist_ok=True)
        for c in report['configurations']:(out/f"configuration-{c['index']}.bin").write_bytes(bytes.fromhex(c['raw_hex']))
    print(json.dumps(report,indent=2))
