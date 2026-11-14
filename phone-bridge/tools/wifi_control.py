"""Opt-in Wi-Fi USB bench client. Never flashes, changes drivers or starts an AP."""
import argparse
import getpass
import secrets
import struct
import zlib

STATUS, COMMAND, AP = 0x44, 0x45, 0x46


def packet(op, ssid=b'', password=b'', command_id=None):
    if op not in (1, 2, 3):
        raise ValueError('Unknown operation')
    if op == 2:
        if not 1 <= len(ssid) <= 32 or b'\0' in ssid:
            raise ValueError('SSID must contain 1..32 non-NUL bytes')
        if not 8 <= len(password) <= 63 or any(x < 32 or x > 126 for x in password):
            raise ValueError('Passphrase must contain 8..63 printable ASCII bytes')
    elif ssid or password:
        raise ValueError('Only JOIN carries credentials')
    command_id = command_id if command_id is not None else secrets.randbelow(0xffffffff) + 1
    if not 1 <= command_id <= 0xffffffff:
        raise ValueError('Command ID must be nonzero uint32')
    data = bytearray(112)
    data[:8] = b'AZWC' + bytes((1, op, len(ssid), len(password)))
    struct.pack_into('<I', data, 8, command_id)
    data[12:12+len(ssid)] = ssid
    data[44:44+len(password)] = password
    struct.pack_into('<I', data, 108, zlib.crc32(data[:108]))
    return bytes(data)


def checked(data, size, magic):
    data = bytes(data)
    if len(data) != size or data[:5] != magic + b'\1':
        raise ValueError('Unsupported or truncated Wi-Fi reply')
    if zlib.crc32(data[:-4]) != struct.unpack_from('<I', data, size-4)[0]:
        raise ValueError('Wi-Fi reply CRC mismatch')
    return data


def status(data):
    p = checked(data, 32, b'AZWS')
    if p[5] > 5 or p[6] > 8 or p[7] > 1 or p[10:12] != b'\0\0':
        raise ValueError('Malformed Wi-Fi status')
    return dict(state=('off','idle','scanning','connecting','online','failed')[p[5]],
                networks=p[6], busy=bool(p[7]), reason=struct.unpack_from('<H',p,8)[0],
                error=struct.unpack_from('<I',p,12)[0], ipv4='.'.join(map(str,p[16:20])),
                command_id=struct.unpack_from('<I',p,20)[0], generation=struct.unpack_from('<I',p,24)[0])


def access_point(data):
    p = checked(data, 48, b'AZWA')
    if p[8] > 32 or p[9:12] != b'\0'*3 or any(p[12+p[8]:44]):
        raise ValueError('Malformed Wi-Fi network')
    return dict(ssid=p[12:12+p[8]].decode('utf-8',errors='replace'),auth=p[5],
                channel=p[6],rssi=struct.unpack_from('b',p,7)[0])


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('operation',choices=['status','scan','join','off'],default='status',nargs='?')
    cli.add_argument('--ssid',help='SSID for an explicit join; password is read privately')
    args=cli.parse_args()
    if args.operation=='join' and not args.ssid:cli.error('join requires --ssid')
    import usb.core
    import usb.util
    devices=list(usb.core.find(find_all=True,idVendor=0xcafe,idProduct=0x40a3))
    if len(devices)!=1:raise SystemExit(f'Expected exactly one lab bridge; found {len(devices)}')
    dev=devices[0]
    try:
        if (dev.bcdDevice,dev.bDeviceClass,dev.bDeviceSubClass,dev.bDeviceProtocol)!=(0x100,255,65,1):
            raise SystemExit('USB descriptor mismatch')
        info=bytes(dev.ctrl_transfer(0xc0,0x40,0,0,16,timeout=1000))
        if len(info)!=16 or info[:6]!=b'AZBR\x01\x14':raise SystemExit('Bridge fingerprint mismatch')
        # Check service/version before prompting for or transmitting credentials.
        print(status(dev.ctrl_transfer(0xc0,STATUS,0,0,32,timeout=1000)))
        if args.operation!='status':
            op={'scan':1,'join':2,'off':3}[args.operation]
            ssid=args.ssid.encode('utf-8') if op==2 else b''
            password=getpass.getpass('Wi-Fi passphrase (RAM only): ').encode('ascii') if op==2 else b''
            data=packet(op,ssid,password)
            if dev.ctrl_transfer(0x40,COMMAND,0,0,data,timeout=1000)!=112:
                raise RuntimeError('Short Wi-Fi command transfer')
            print('Command accepted; query status for completion. A USB ACK is not a network connection.')
        else:
            snapshot=status(dev.ctrl_transfer(0xc0,STATUS,0,0,32,timeout=1000))
            for index in range(snapshot['networks']):
                print(access_point(dev.ctrl_transfer(0xc0,AP,index,0,48,timeout=1000)))
    finally:
        usb.util.dispose_resources(dev)


if __name__=='__main__':main()
