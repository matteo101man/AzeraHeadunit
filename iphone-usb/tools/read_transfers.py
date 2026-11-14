"""Decode lab transfer evidence; never accesses hardware."""
import argparse,json,struct
from pathlib import Path
def decode(raw):
 if len(raw)!=6160:raise ValueError('Expected 6160-byte transfer snapshot')
 magic,size,count,dropped=struct.unpack_from('<4I',raw)
 if magic!=0x33544941 or size!=len(raw) or count>64:raise ValueError('Invalid trace header')
 names={1:'descriptor',2:'get_configuration',3:'bulk_out',4:'bulk_in'}
 results={0:'completed',1:'issue_failed',2:'status_error',3:'cancelled_after_wait',4:'cancellation_stuck'}
 entries=[]
 for index in range(count):
  at=16+index*96;kind,tick,elapsed,flags,requested,returned,error,result=struct.unpack_from('<8I',raw,at)
  entries.append(dict(kind=names.get(kind,str(kind)),tick=tick,elapsed_ms=elapsed,flags=hex(flags),requested=requested,returned=returned,error=hex(error),result=results.get(result,str(result)),first_bytes_hex=raw[at+32:at+32+min(returned,requested,64)].hex()))
 return dict(count=count,dropped=dropped,entries=entries)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('report',type=Path);args=p.parse_args();print(json.dumps(decode(args.report.read_bytes()),indent=2))
