"""Sequentially inflate hafp records and collect header statistics."""
import sys,struct,zlib,os,collections
def records(path,start=0,limit=1<<62):
    size=os.path.getsize(path); f=open(path,'rb'); pos=start; n=0
    f.seek(pos); buf=f.read(1<<22); bpos=pos
    while pos+6<=size and n<limit:
        if pos+(1<<20)>bpos+len(buf): f.seek(pos); buf=f.read(1<<22); bpos=pos
        o=pos-bpos; ln=struct.unpack_from('<I',buf,o)[0]
        d=zlib.decompressobj()
        sl=buf[o+4:o+4+(1<<20)]
        try: res=d.decompress(sl)
        except zlib.error as e: raise RuntimeError('bad record at %s %#x'%(path,pos)) from e
        used=len(sl)-len(d.unused_data) if d.eof else None
        assert d.eof and len(res)==ln,(hex(pos))
        yield n,pos,res
        n+=1; pos=(pos+4+used+3)&~3
if __name__=='__main__':
    path=sys.argv[1]; lim=int(sys.argv[2])
    types=collections.Counter(); ex={}
    tsz=collections.Counter()
    for n,pos,r in records(path,0,lim):
        k=(r[0],r[1],r[2],r[3]) if len(r)>=4 else ('short',len(r))
        types[k]+=1; tsz[k]+=len(r)
        ex.setdefault(k,[]).append((pos,r[:48].hex()))
    for k,c in types.most_common():
        print(k,c,tsz[k])
        for e in ex[k][:3]: print('   ',hex(e[0]),e[1])
