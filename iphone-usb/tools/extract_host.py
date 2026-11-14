"""Copy the PC's iPhone pairing *identity* onto the head unit.

Writes AzeraIPhone.host (HostID + SystemBUID only) and AzeraIPhone.pair
(those labels plus HostCertificate, HostPrivateKey, DeviceCertificate).
Does not copy EscrowBag or RootPrivateKey. The .pair file is the PC's
lockdown private key: keep it on the flash drive, do not commit it.

Reads local Apple Lockdown plists only.
"""
from __future__ import annotations
import argparse,os,plistlib,struct,sys,binascii
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
MAGIC=0x32505A41
def lockdown_dirs():
    dirs=[]
    pd=os.environ.get('PROGRAMDATA','C:\\ProgramData')
    dirs.append(Path(pd)/'Apple'/'Lockdown')
    home=Path.home()
    dirs += [home/'.config'/'libimobiledevice',home/'AppData'/'Roaming'/'Apple Computer'/'Lockdown']
    return dirs
def load_plist(path:Path):
    raw=path.read_bytes()
    if raw.startswith(b'bplist') or raw.startswith(b'<?xml') or raw.startswith(b'<plist'):
        return plistlib.loads(raw)
    raise ValueError('not a plist')
def pem_or_der(blob)->bytes:
    if isinstance(blob,str):blob=blob.encode()
    if not isinstance(blob,(bytes,bytearray)):raise ValueError('expected data')
    text=bytes(blob)
    if b'-----BEGIN' in text:
        inside=text.split(b'-----BEGIN',1)[1].split(b'-----',1)[1]
        inside=inside.split(b'-----END',1)[0]
        return binascii.a2b_base64(b''.join(inside.split()))
    if text[0]==0x30:return bytes(text)
    raise ValueError('not PEM or DER')
def uuidish(s)->str:
    s=str(s).strip()
    if 8<=len(s)<=39 and all(c.isalnum() or c=='-' for c in s):return s
    raise ValueError('not a host identity: '+s)
def pick_record(folder:Path,udid=None):
    recs=[p for p in folder.glob('*.plist') if p.name.lower() not in ('systemconfiguration.plist','version_info.plist')]
    if udid:
        for p in recs:
            if p.stem==udid:return p,load_plist(p)
        raise SystemExit('no pair record for UDID '+udid)
    usable=[]
    for p in recs:
        try:
            d=load_plist(p)
        except Exception:
            continue
        if 'HostID' in d and 'HostCertificate' in d and 'HostPrivateKey' in d:
            usable.append((p,d))
    if not usable:return None,None
    if len(usable)>1:
        print('Several pair records:')
        for p,_ in usable:print(' ',p.name)
        print('Re-run with --udid')
        raise SystemExit(2)
    return usable[0]
def system_buid(folder:Path,record)->str:
    if 'SystemBUID' in record:return uuidish(record['SystemBUID'])
    cfg=folder/'SystemConfiguration.plist'
    if cfg.exists():
        d=load_plist(cfg)
        if 'SystemBUID' in d:return uuidish(d['SystemBUID'])
    raise ValueError('no SystemBUID')
def write_files(host,buid,host_cert,key,dev_cert,dest:Path):
    dest.mkdir(parents=True,exist_ok=True)
    host_txt=f'HostID={host}\nSystemBUID={buid}\n'
    (dest/'AzeraIPhone.host').write_bytes(host_txt.encode('ascii'))
    buf=bytearray()
    buf+=struct.pack('<II',MAGIC,1)
    buf+=host.encode('ascii').ljust(40,b'\0')
    buf+=buid.encode('ascii').ljust(40,b'\0')
    for blob in (host_cert,key,dev_cert):
        buf+=struct.pack('<I',len(blob));buf+=blob
    (dest/'AzeraIPhone.pair').write_bytes(buf)
    print('Wrote',dest/'AzeraIPhone.host','and',dest/'AzeraIPhone.pair')
    print('HostID',host)
    print('SystemBUID',buid)
    print('HostCertificate',len(host_cert),'HostPrivateKey',len(key),'DeviceCertificate',len(dev_cert),'bytes')
    print('Copy both files into DiskA3\\IPhoneLab with the lab binaries. Do not commit AzeraIPhone.pair.')
def extract(folder:Path,dest:Path,udid=None):
    path,record=pick_record(folder,udid)
    if record is None:raise SystemExit('no pairing record in '+str(folder))
    host=uuidish(record['HostID']);buid=system_buid(folder,record)
    write_files(host,buid,pem_or_der(record['HostCertificate']),pem_or_der(record['HostPrivateKey']),pem_or_der(record.get('DeviceCertificate') or record['HostCertificate']),dest)
def fixture(dest:Path):
    """512-bit self-signed RSA pair for desktop tests. Not used in the car."""
    try:
        from cryptography.hazmat.primitives.asymmetric import rsa,padding
        from cryptography.hazmat.primitives import hashes,serialization
        from cryptography.x509.oid import NameOID
        from cryptography import x509
        import datetime
    except ImportError:
        raise SystemExit('pip install cryptography  (only needed for --fixture)')
    key=rsa.generate_private_key(public_exponent=65537,key_size=512)
    name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'AzeraUsbLab-test')])
    cert=x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key()).serial_number(1).not_valid_before(datetime.datetime.utcnow()-datetime.timedelta(days=1)).not_valid_after(datetime.datetime.utcnow()+datetime.timedelta(days=3650)).sign(key,hashes.SHA256())
    key_der=key.private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption())
    cert_der=cert.public_bytes(serialization.Encoding.DER)
    write_files('00112233-4455-6677-8899-aabbccddeeff','ffeeddcc-bbaa-9988-7766-554433221100',cert_der,key_der,cert_der,dest)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--from-dir');ap.add_argument('--udid');ap.add_argument('--out',default=str(ROOT/'dist'));ap.add_argument('--fixture',action='store_true')
    a=ap.parse_args();dest=Path(a.out)
    if a.fixture:fixture(dest);return
    dirs=[Path(a.from_dir)] if a.from_dir else lockdown_dirs()
    last=None
    for d in dirs:
        if not d.is_dir():continue
        try:extract(d,dest,a.udid);return
        except SystemExit as e:raise
        except Exception as e:last=e;print('skip',d,e)
    print('Looked in:');[print(' ',d) for d in dirs]
    print('Pair the iPhone with this PC in iTunes / Apple Devices first, then re-run.')
    if last:raise SystemExit(str(last))
    raise SystemExit('no pairing record found')
if __name__=='__main__':main()
