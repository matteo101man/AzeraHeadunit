"""Companion-app baseline through an existing USB-only iproxy tunnel.
Run iproxy --local 32414:32413 first; this tool never installs or changes drivers.
"""
import argparse,secrets,socket,struct
def read_exact(s,n):
    result=bytearray()
    while len(result)<n:
        data=s.recv(n-len(result))
        if not data:raise RuntimeError('connection closed before complete response')
        result.extend(data)
    return bytes(result)
def ping(port):
    nonce=secrets.randbits(32)
    with socket.create_connection(('127.0.0.1',port),timeout=5) as s:
        s.settimeout(5);s.sendall(struct.pack('>4sBBHI',b'AZP1',1,0,0,nonce))
        magic,kind,reserved,size,reply_nonce=struct.unpack('>4sBBHI',read_exact(s,12))
        if (magic,kind,reserved,reply_nonce)!=(b'AZP1',2,0,nonce) or size>192:raise RuntimeError('invalid or mismatched response')
        text=read_exact(s,size).decode('utf-8');return text
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--port',type=int,default=32414);a=p.parse_args()
    print('Matching companion reply:',ping(a.port))
    print('Host tunnel test only; this does not prove CE USB communication.')
