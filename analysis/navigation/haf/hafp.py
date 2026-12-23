"""Helpers: read one inflated record of a .hafp part at a byte offset."""
import struct,zlib,sys
def read_record(f,pos):
    f.seek(pos); hdr=f.read(4); ln=struct.unpack('<I',hdr)[0]
    d=zlib.decompressobj(); res=b''; p=pos+4
    while not d.eof:
        chunk=f.read(65536)
        if not chunk: break
        res+=d.decompress(chunk); p+=len(chunk)-len(d.unused_data)
        if not d.eof: continue
    assert len(res)==ln,(hex(pos),ln,len(res))
    return res,(p+3)&~3
if __name__=='__main__':
    f=open(sys.argv[1],'rb')
    for a in sys.argv[2:]:
        r,_=read_record(f,int(a,0)); f.seek(0)
        print('== record',a,len(r)); sys.stdout.flush()
        import subprocess
        for i in range(0,len(r),16):
            print('%06x: %s'%(i,' '.join(r[i+j:i+j+2].hex() for j in range(0,16,2))))
