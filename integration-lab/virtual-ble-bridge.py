"""Authenticated virtual ESP32 GATT surface on Android netsim.
The Android Bluetooth stack is real guest code; radio/controller are virtual.
USB/CE storage is represented by the already-tested production C receiver DLL.
Use the separate original-ROM proof for the actual CE filesystem backend.
"""
import argparse, asyncio, collections, ctypes, hashlib, json, os, secrets, struct, time, zlib
from pathlib import Path
from bumble.core import AdvertisingData, UUID
from bumble.device import Device, DeviceConfiguration
from bumble.gatt import Characteristic, CharacteristicValue, Service
from bumble.pairing import PairingConfig, PairingDelegate
from bumble.att import ATT_Error, ATT_INSUFFICIENT_RESOURCES_ERROR, ATT_INVALID_ATTRIBUTE_LENGTH_ERROR
from bumble.transport import open_transport

ROOT=Path('D:/AzeraEmulators/ble-lab');ROOT.mkdir(exist_ok=True)
SERVICE='83F6A100-97A8-4ED7-9DE9-47C8EF236A10'
TX=SERVICE[:-2]+'11';RX=SERVICE[:-2]+'12';ACK=SERVICE[:-2]+'13'
parser=argparse.ArgumentParser();parser.add_argument('--ce-share');args=parser.parse_args()
library=None
if not args.ce_share:
    library=ctypes.CDLL('D:/AzeraEmulators/java-tests/receiver.dll')
    library.AFFrame.argtypes=[ctypes.c_void_p,ctypes.c_void_p];library.AFBytes.restype=ctypes.c_void_p
state={'started':time.time(),'connected':False,'authenticated':False,'encrypted':False,
       'framesFromPhone':0,'framesToPhone':0,'files':[],
       'physicalRadioTested':False,'nativeCEBackend':False,
       'scope':'Android guest BLE/GATT + netsim/Bumble peripheral + actual C receiver with 128 KiB memory storage fixture'}
if args.ce_share:
    state.update(nativeCEBackend=True,scope='Actual Android APK/BLE/GATT -> authenticated netsim/Bumble virtual ESP32 -> bounded 20-byte virtual USB relay -> original-ROM CE mailbox and production inbox/file APIs')
def publish():
    file=ROOT/'state.next.json';file.write_text(json.dumps(state,indent=2)+'\n')
    file.replace(ROOT/'state.json')
publish()

class Display(PairingDelegate):
    def __init__(self):super().__init__(io_capability=self.DISPLAY_OUTPUT_ONLY)
    async def display_number(self,number,digits):
        # A newly generated test peripheral passkey; not a user/account secret.
        (ROOT/'pairing-pin.txt').write_text(f'{number:0{digits}d}')
        print('Virtual bridge pairing PIN ready in D:/AzeraEmulators/ble-lab/pairing-pin.txt',flush=True)

class Bridge:
    def __init__(self):
        self.queue=collections.deque();self.sequence=1;self.last=None;self.last_ack=None;self.receipt_saved=False
        self.native=None
        if args.ce_share:
            from ce_relay import NativeCEBackend
            self.native=NativeCEBackend(args.ce_share)
    def reset(self):
        self.queue.clear();self.sequence=1;self.last=self.last_ack=None;self.receipt_saved=False
        if self.native:self.native.reset()
        else:library.AFReset()
    def security(self,connection):
        secure=bool(connection.authenticated and connection.encryption)
        if secure and not state['authenticated']:
            state.update(authenticated=True,encrypted=True);publish()
            if self.native:self.native.set_ready(True)
        return secure
    def tx(self,connection,value):
        assert self.security(connection),'ATT permissions should enforce authenticated encryption'
        value=bytes(value)
        if len(value)!=20:raise ATT_Error(ATT_INVALID_ATTRIBUTE_LENGTH_ERROR)
        if value==self.last:return
        if self.native:
            if not self.native.put(value):raise ATT_Error(ATT_INSUFFICIENT_RESOURCES_ERROR)
            self.last=value;state['framesFromPhone']+=1;return
        if len(self.queue)>29:raise ATT_Error(ATT_INSUFFICIENT_RESOURCES_ERROR)
        out=ctypes.create_string_buffer(193);frame=ctypes.create_string_buffer(value)
        result=library.AFFrame(frame,out)
        if result<0:raise ATT_Error(ATT_INVALID_ATTRIBUTE_LENGTH_ERROR)
        self.last=value;state['framesFromPhone']+=1
        if result:
            data=out.value
            for offset in range(0,len(data),8):
                part=data[offset:offset+8];flags=(1 if not offset else 0)|(2 if offset+len(part)==len(data) else 0)
                head=bytes([65,90,1,3])+struct.pack('<HBB',self.sequence,len(part),flags)+part.ljust(8,b'\0')
                self.sequence=(self.sequence+1)&65535
                self.queue.append(head+struct.pack('<I',zlib.crc32(head)))
            if data.startswith(b'AZF1 R ') and data.endswith(b'00000000') and library.AFCommitted() and not self.receipt_saved:
                size=library.AFSize();content=ctypes.string_at(library.AFBytes(),size)
                state['files'].append({'size':size,'sha256':hashlib.sha256(content).hexdigest(),'time':time.time(),
                                       'authenticated':bool(connection.authenticated),'encrypted':bool(connection.encryption)})
                self.receipt_saved=True;publish();print('Virtual bridge receiver verified file',size,flush=True)
            elif data.startswith(b'AZF1 A ') and data.endswith(b'00000000'):self.receipt_saved=False
    def rx(self,connection):
        assert self.security(connection)
        if self.native:
            frame,receipt=self.native.peek()
            if receipt:
                receipt.update(authenticated=bool(connection.authenticated),encrypted=bool(connection.encryption))
                state['files'].append(receipt);publish();print('Original CE inbox verified file',receipt['size'],flush=True)
            return frame
        return self.queue[0] if self.queue else bytes(20)
    def ack(self,connection,value):
        assert self.security(connection)
        if len(value)!=2:raise ATT_Error(ATT_INVALID_ATTRIBUTE_LENGTH_ERROR)
        seq=int.from_bytes(value,'little')
        if self.native:
            if not self.native.ack(seq):raise ATT_Error(ATT_INVALID_ATTRIBUTE_LENGTH_ERROR)
            state['framesToPhone']+=1;return
        if self.queue and int.from_bytes(self.queue[0][4:6],'little')==seq:
            self.queue.popleft();self.last_ack=seq;state['framesToPhone']+=1
        elif self.last_ack!=seq:raise ATT_Error(ATT_INVALID_ATTRIBUTE_LENGTH_ERROR)
    def connected(self,connection):
        self.reset();state.update(connected=True,authenticated=False,encrypted=False);publish()
        connection.on('disconnection',self.disconnected)
        print('Android connected to virtual bridge',flush=True)
    def disconnected(self,*args):
        self.reset();state.update(connected=False,authenticated=False,encrypted=False);publish()
        print('Android disconnected from virtual bridge',flush=True)

async def main():
    ini=Path(os.environ['LOCALAPPDATA'])/'Temp/netsim.ini'
    values=dict(line.split('=',1) for line in ini.read_text().splitlines() if '=' in line)
    port=int(values.get('grpc.port',values.get('grpc.backend.port','0')));assert port
    profile=ROOT/'profile.json'
    if not profile.exists():profile.write_text(json.dumps({'name':'Azera Bridge Lab','address':'F0:F1:F2:F3:A3:01','irk':secrets.token_hex(16),'keystore':'JsonKeyStore:'+str(ROOT/'keys.json')}))
    async with await open_transport(f'android-netsim:localhost:{port},name=AzeraBridgeLab') as transport:
        config=DeviceConfiguration.from_file(str(profile))
        device=Device.from_config_with_hci(config,transport.source,transport.sink)
        device.pairing_config_factory=lambda connection:PairingConfig(sc=True,mitm=True,bonding=True,delegate=Display(),identity_address_type=PairingConfig.AddressType.RANDOM)
        bridge=Bridge();device.on('connection',bridge.connected)
        write=Characteristic.WRITEABLE|Characteristic.WRITE_REQUIRES_ENCRYPTION|Characteristic.WRITE_REQUIRES_AUTHENTICATION
        read=Characteristic.READABLE|Characteristic.READ_REQUIRES_ENCRYPTION|Characteristic.READ_REQUIRES_AUTHENTICATION
        device.add_services([Service(SERVICE,[
            Characteristic(TX,Characteristic.Properties.WRITE,write,CharacteristicValue(write=bridge.tx)),
            Characteristic(RX,Characteristic.Properties.READ,read,CharacteristicValue(read=bridge.rx)),
            Characteristic(ACK,Characteristic.Properties.WRITE,write,CharacteristicValue(write=bridge.ack))])])
        advertisement=bytes(AdvertisingData([(AdvertisingData.FLAGS,b'\x06'),
                    (AdvertisingData.COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,UUID(SERVICE).to_bytes())]))
        response=bytes(AdvertisingData([(AdvertisingData.COMPLETE_LOCAL_NAME,b'Azera Bridge Lab')]))
        await device.power_on()
        await device.start_advertising(advertising_data=advertisement,scan_response_data=response,auto_restart=True,
                                       advertising_interval_min=100,advertising_interval_max=100)
        state['advertising']=True;publish();print('Virtual bridge advertising through Android netsim',flush=True)
        async def maintain():
            while True:
                if bridge.native:bridge.native.poll()
                await asyncio.sleep(.02)
        task=asyncio.create_task(maintain())
        try:await transport.source.terminated
        finally:
            task.cancel()
            if bridge.native:bridge.native.set_ready(False)

if __name__=='__main__':asyncio.run(main())
