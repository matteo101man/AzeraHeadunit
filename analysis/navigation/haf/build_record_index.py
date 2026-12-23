"""Build a side index of every hafp record: part, offset, inflated length, first 64 bytes. Output -> argv[2] (keep outside repo)."""
import sys,os,struct,pickle
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from hafp_stats import records
out=[]
for part in (1,2):
    p=os.path.join(sys.argv[1],'NA_LE.hafp%02d'%part)
    for n,pos,r in records(p):
        out.append((part,pos,len(r),r[:64]))
pickle.dump(out,open(sys.argv[2],'wb'))
print(len(out))
