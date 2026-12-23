"""Parse the .hafs file header and section table (layout inferred from bytes; see notes)."""
import sys,struct
def parse(path):
    f=open(path,'rb'); h=f.read(0x10000)
    out={'format':h[0:0x40].split(b'\0')[0].decode(),'data':h[0x40:0x70].split(b'\0')[0].decode(),
         'b70':h[0x70:0x74].hex(),'b94':h[0x94:0x98].hex(),'maker':h[0x98:0xb8].split(b'\0')[0].decode()}
    out['hdr_c0']=struct.unpack_from('<9I',h,0xbc)
    p=0x200; secs=[]
    n=out['hdr_c0'][3] if False else None
    while True:
        tag=h[p:p+12]
        if not tag[:4].isalpha(): break
        if not tag[4:12].replace(b'\0',b'').isalnum(): break
        e=dict(at=hex(p),group=tag[:4].decode(),table=tag[4:8].decode(),kind=tag[8:12].decode())
        e['u0c'],e['u10']=struct.unpack_from('<Ii',h,p+12)
        e['fmt']=h[p+0x14:p+0x18].decode('latin1')
        e['bbox_raw']=[hex(v) for v in struct.unpack_from('<4I',h,p+0x18)]
        e['u28'],e['u2c'],e['u30']=struct.unpack_from('<III',h,p+0x28)
        nw=struct.unpack_from('<H',h,p+0x34)[0]
        e['name']=h[p+0x36:p+0x36+2*nw].split(b'\0')[0].decode('latin1')
        p+=0x36+2*nw
        if e['kind']=='FNME':
            off,nw2=struct.unpack_from('<IH',h,p); e['ext_off']=hex(off)
            e['ext_file']=h[p+6:p+6+2*nw2].split(b'\0')[0].decode(); p+=6+2*nw2
        secs.append(e)
    out['sections']=secs
    cnt=struct.unpack_from('<I',h,p)[0]; p+=4; blocks=[]
    for i in range(cnt):
        t=h[p:p+4].decode('latin1'); a,b=struct.unpack_from('<II',h,p+4); blocks.append((t,hex(a),hex(b))); p+=12
    out['blocks']=blocks; out['end']=hex(p)
    return out
if __name__=='__main__':
    import json
    for a in sys.argv[1:]:
        print(a); print(json.dumps(parse(a),indent=1))
