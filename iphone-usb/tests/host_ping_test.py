"""Loopback fixture for the host client; does not test iOS or USB."""
from pathlib import Path
import socket,threading,struct,sys,json
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'iphone-usb/tools'))
from host_ping import ping,read_exact
results=[]
for mode in ['valid','nonce','oversize','truncated','utf8']:
    server=socket.socket();server.bind(('127.0.0.1',0));server.listen(1);port=server.getsockname()[1]
    errors=[]
    def fixture():
        try:
            c,_=server.accept()
            with c:
                request=read_exact(c,12);nonce=struct.unpack_from('>I',request,8)[0]
                size=193 if mode=='oversize' else 5
                response=struct.pack('>4sBBHI',b'AZP1',2,0,size,nonce^1 if mode=='nonce' else nonce)+(b'\xff'*5 if mode=='utf8' else b'hello')
                if mode=='truncated':response=response[:7]
                for b in response:
                    try:c.sendall(bytes([b]))
                    except (BrokenPipeError,ConnectionResetError,ConnectionAbortedError):break
        except Exception as e:errors.append(str(e))
        finally:server.close()
    thread=threading.Thread(target=fixture);thread.start()
    try:
        answer=ping(port);assert mode=='valid' and answer=='hello'
    except (RuntimeError,UnicodeDecodeError):assert mode!='valid'
    finally:thread.join(timeout=5)
    assert not thread.is_alive() and not errors,errors
    results.append({'case':mode,'passed':True})
(ROOT/'iphone-usb/dist/host-client-test-results.json').write_text(json.dumps({'iphone_or_usb_tested':False,'cases':results},indent=2))
print('PASS: host client fragmented response, nonce, bounds, truncation and UTF-8 fixtures')
