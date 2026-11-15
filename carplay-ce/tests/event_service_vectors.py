"""Typed oracle input and reference-shaped bidirectional event messages."""
import struct,subprocess
def tree(value):
 if isinstance(value,bool):return bytes([0,int(value)])
 if isinstance(value,int):return bytes([1])+struct.pack('>Q',value)
 if isinstance(value,str):p=value.encode();return bytes([3])+struct.pack('>I',len(p))+p
 if isinstance(value,bytes):return bytes([4])+struct.pack('>I',len(value))+value
 if isinstance(value,list):return bytes([5])+struct.pack('>I',len(value))+b''.join(tree(v) for v in value)
 if isinstance(value,dict):return bytes([6])+struct.pack('>I',len(value))+b''.join(struct.pack('>I',len(k.encode()))+k.encode()+tree(v) for k,v in value.items())
 raise TypeError(type(value))
def plist(oracle,value):
 r=subprocess.run([str(oracle)],input=(tree(value).hex()+'\n').encode(),capture_output=True);assert not r.returncode;return bytes.fromhex(r.stdout.decode().strip())
def command(oracle,sequence,value):
 p=plist(oracle,value);return f'POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: {len(p)}\r\nCSeq: {sequence}\r\n\r\n'.encode()+p
