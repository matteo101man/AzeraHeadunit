"""Find hafp records whose inflated body contains given byte strings; print part, offset, header."""
import sys,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from hafp_stats import records
pats=[a.encode() for a in sys.argv[2:]]
for part in (1,2):
    p=os.path.join(sys.argv[1],'NA_LE.hafp%02d'%part)
    for n,pos,r in records(p):
        hit=[q.decode() for q in pats if q in r]
        if hit: print(part,hex(pos),len(r),r[:32].hex(),hit,flush=True)
