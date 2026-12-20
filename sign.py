"""Sign only a built application. Never distribute a signing key."""
import sys, hashlib, struct
from pathlib import Path
from cryptography.hazmat.primitives import serialization, hashes
from cryptography.hazmat.primitives.asymmetric import ec

def package(data,key,pub):
    if len(data)<1024 or len(data)>0x3f0000 or data[0]!=0xE9 or data[12:14]!=b'\x09\x00':
        raise ValueError('Expected an ESP32-S3 application image')
    if data[80:112].split(b'\0')[0]!=b'hp1020lan':
        raise ValueError('Unexpected project')
    sig=key.sign(data,ec.ECDSA(hashes.SHA256()))
    pub.verify(sig,data,ec.ECDSA(hashes.SHA256()))
    if len(sig)>72: raise ValueError('Expected P-256')
    return struct.pack('<8sI32sB72s11x',b'PB23OTA1',len(data),hashlib.sha256(data).digest(),len(sig),sig)+data
if __name__=='__main__':
    if len(sys.argv)!=4: raise SystemExit('python sign.py PRIVATE_KEY APP.bin RELEASE.ota')
    key=serialization.load_pem_private_key(Path(sys.argv[1]).read_bytes(),password=None)
    pub=serialization.load_pem_public_key((Path(__file__).parent/'main/release.pem').read_bytes())
    Path(sys.argv[3]).write_bytes(package(Path(sys.argv[2]).read_bytes(),key,pub))
