"""Walk [LE32 inflated length][zlib stream] records of a .hafp part sequentially."""
import sys,struct,zlib,os
path=sys.argv[1]; limit=int(sys.argv[2]) if len(sys.argv)>2 else 1<<62
start=int(sys.argv[3],0) if len(sys.argv)>3 else 0
size=os.path.getsize(path); f=open(path,'rb')
pos=start; n=0; comp=0; out=0
f.seek(pos); buf=f.read(1<<20); bpos=pos
def get(p,k):
    global buf,bpos
    if p<bpos or p+k>bpos+len(buf):
        f.seek(p); buf=f.read(max(k,1<<20)); bpos=p
    return buf[p-bpos:p-bpos+k]
while pos+6<=size and n<limit:
    hdr=get(pos,6); ln=struct.unpack('<I',hdr[:4])[0]
    if hdr[4]!=0x78:
        print('chain breaks at',hex(pos),hdr.hex()); break
    d=zlib.decompressobj(); res=b''; p=pos+4
    while not d.eof:
        chunk=get(p,65536)
        if not chunk: break
        res+=d.decompress(chunk); used=len(chunk)-len(d.unused_data); p+=used
    if len(res)!=ln: print('len mismatch',hex(pos),ln,len(res)); break
    if n<int(os.environ.get('SHOW','30')) or n%int(os.environ.get('EVERY','50000'))==0: print(n,hex(pos),p-pos-4,ln,res[:40].hex())
    comp+=p-pos-4; out+=ln; n+=1; pos=(p+3)&~3
print('records',n,'end',hex(pos),'size',hex(size),'compressed',comp,'inflated',out)
