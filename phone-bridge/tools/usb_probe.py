"""Read-only bench identification. Requires PyUSB plus a working libusb backend."""
import struct
import usb.core
import usb.util
devices=list(usb.core.find(find_all=True,idVendor=0xcafe,idProduct=0x40a3))
if len(devices)!=1:raise SystemExit(f'Expected exactly one lab bridge; found {len(devices)}. No IO performed.')
d=devices[0]
try:
    if (d.bcdDevice,d.bDeviceClass,d.bDeviceSubClass,d.bDeviceProtocol)!=(0x100,255,65,1):
        raise SystemExit('Descriptor mismatch; refusing probe.')
    info=bytes(d.ctrl_transfer(0xc0,0x40,0,0,16,timeout=1000))
    if len(info)!=16 or info[:6]!=b'AZBR\x01\x14':raise SystemExit('Protocol fingerprint mismatch.')
    print({'usb_bridge_recognized':True,'authenticated_phone':bool(info[6]&1),'phone_epoch':struct.unpack_from('<I',info,8)[0]})
    print('Identification only; this does not confirm CE or iPhone end-to-end delivery.')
finally:usb.util.dispose_resources(d)
