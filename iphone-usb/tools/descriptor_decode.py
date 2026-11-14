"""Offline decoder for USB descriptors and initial device-side usbmux packets.
No USB devices are opened. Not a driver, proxy or pairing implementation.
"""
import argparse,json,struct
from pathlib import Path

def configuration(data):
    if len(data)<9 or data[0]!=9 or data[1]!=2:raise ValueError('configuration header missing')
    total=struct.unpack_from('<H',data,2)[0]
    if total!=len(data):raise ValueError('configuration total length mismatch')
    result={'configuration_value':data[5],'interfaces':[]};current=None;pos=0
    while pos<len(data):
        if pos+2>len(data):raise ValueError('truncated descriptor header')
        size,kind=data[pos:pos+2]
        if size<2 or pos+size>len(data):raise ValueError('invalid descriptor length')
        item=data[pos:pos+size]
        if kind==4:
            if size<9:raise ValueError('short interface')
            current={'number':item[2],'alternate':item[3],'declared_endpoints':item[4],
                     'class':item[5],'subclass':item[6],'protocol':item[7],'endpoints':[]}
            result['interfaces'].append(current)
        elif kind==5:
            if size<7 or current is None:raise ValueError('short or orphan endpoint')
            current['endpoints'].append({'address':item[2],'direction':'in' if item[2]&128 else 'out',
                'type':item[3]&3,'max_packet':struct.unpack_from('<H',item,4)[0]&0x7ff})
        pos+=size
    for interface in result['interfaces']:
        endpoints=interface['endpoints']
        interface['usbmux_candidate']=(interface['class'],interface['subclass'],interface['protocol'])==(255,254,2) and \
            len(endpoints)==interface['declared_endpoints']==2 and \
            all(e['type']==2 and e['max_packet']>0 for e in endpoints) and \
            {e['direction'] for e in endpoints}=={'in','out'}
    return result

def mux(data,version=1):
    header=8 if version==1 else 16
    if len(data)<header:raise ValueError('short mux header')
    protocol,length=struct.unpack_from('>II',data)
    if length!=len(data) or length>65536:raise ValueError('mux size mismatch or excessive size')
    result={'protocol':protocol,'length':length,'header_version':version}
    if version==2:
        magic,tx,rx=struct.unpack_from('>IHH',data,8)
        if magic!=0xfeedface:raise ValueError('bad v2 magic')
        result.update(tx_sequence=tx,rx_sequence=rx)
    payload=data[header:]
    if protocol==0:
        if len(payload)<12:raise ValueError('short version response')
        major,minor,padding=struct.unpack_from('>III',payload)
        if major not in (1,2):raise ValueError('unsupported negotiated version')
        result.update(major=major,minor=minor,padding=padding)
    elif protocol==2:result['setup_hex']=payload.hex()
    elif protocol==6:
        if len(payload)<20:raise ValueError('short TCP header')
        source,destination,seq,ack,offset,flags,window,checksum,urgent=struct.unpack_from('>HHIIBBHHH',payload)
        tcp_size=(offset>>4)*4
        if tcp_size<20 or tcp_size>len(payload):raise ValueError('invalid TCP data offset')
        result.update(source_port=source,destination_port=destination,sequence=seq,acknowledgment=ack,
                      flags=flags,window_raw=window,payload_bytes=len(payload)-tcp_size)
    else:result['payload_hex']=payload.hex()
    return result

def initial_hello():return struct.pack('>IIIII',0,20,2,0,0)
def test():
    sample=bytes.fromhex('0902200001010080320904000002fffe02000705020200020007058102000200')
    c=configuration(sample);assert c['interfaces'][0]['usbmux_candidate']
    swapped=bytearray(sample);swapped[20],swapped[27]=swapped[27],swapped[20]
    assert configuration(swapped)['interfaces'][0]['usbmux_candidate']
    wrong=bytearray(sample);wrong[14]=0
    assert not configuration(wrong)['interfaces'][0]['usbmux_candidate']
    wrong=bytearray(sample);wrong[21]=3
    assert not configuration(wrong)['interfaces'][0]['usbmux_candidate']
    for bad in [sample[:-1],b'\x09\x02',sample[:9]+b'\0'*23]:
        try:configuration(bad)
        except ValueError:pass
        else:raise AssertionError('accepted malformed descriptor')
    assert initial_hello().hex()=='0000000000000014000000020000000000000000'
    assert mux(initial_hello())['major']==2
    setup=struct.pack('>IIIHHB',2,17,0xfeedface,0,65535,7)
    assert mux(setup,2)['setup_hex']=='07'
    tcp=struct.pack('>IIIHH',6,36,0xfeedface,1,0)+struct.pack('>HHIIBBHHH',1234,62078,1,0,80,2,512,0,0)
    assert mux(tcp,2)['destination_port']==62078
    for bad,v in [(initial_hello()[:-1],1),(b'\0'*16,2),(setup[:8]+b'\0'*9,2)]:
        try:mux(bad,v)
        except ValueError:pass
        else:raise AssertionError('accepted malformed mux packet')
    return {'passed':True,'fixtures':'synthetic; no phone captures','initial_hello_hex':initial_hello().hex(),
            'descriptor':c,'version':mux(initial_hello()),'setup':mux(setup,2),'tcp_syn':mux(tcp,2)}

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('kind',choices=['test','config','mux']);p.add_argument('file',nargs='?');p.add_argument('--version',type=int,choices=[1,2],default=1)
    a=p.parse_args()
    if a.kind=='test':result=test()
    else:
        if not a.file:p.error('a raw binary file is required')
        data=Path(a.file).read_bytes();result=configuration(data) if a.kind=='config' else mux(data,a.version)
    print(json.dumps(result,indent=2))
