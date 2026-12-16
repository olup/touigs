"""Build or verify the signed Waveshare ESP32-S3 Touch LCD 1.54 update."""
from pathlib import Path
import hashlib
import json
import re
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
public = root / 'tools/release-public.pem'
magic = b'TG154S3\x01'
version = int(re.search(r'define TOUIG_RELEASE (0x[0-9a-f]+)', (root/'src/board/update.hpp').read_text())[1], 16)
tag = 'v%d.%d.%d' % (version >> 16, (version >> 8) & 255, version & 255)
key = Path.home()/'.config/touigs/release.pem'

def openssl(*args, data=b''):
    return subprocess.run(['openssl', *args], input=data, capture_output=True, check=True).stdout

def verify(package):
    header = package[:48]
    payload = package[128:]
    model, build, size, digest = struct.unpack('<8sII32s', header)
    length = package[48]
    if (model != magic or build != version or len(payload) != size or not 0 < size <= 0x640000
            or payload[0] != 0xe9 or hashlib.sha256(payload).digest() != digest
            or not 8 <= length <= 72 or any(package[49+length:128])):
        raise ValueError('invalid package')
    with tempfile.NamedTemporaryFile() as signature:
        signature.write(package[49:49+length])
        signature.flush()
        openssl('dgst','-sha256','-verify',public,'-signature',signature.name,data=header)

if __name__ == '__main__':
    if sys.argv[1:] == ['key-header']:
        der = openssl('pkey','-pubin','-in',public,'-outform','DER')
        print('constexpr unsigned char signing_key[] = {' + ','.join(map(str,der)) + '};')
    elif sys.argv[1:] == ['sign']:
        payload = (root/'.pio/build/cactus/firmware.bin').read_bytes()
        marker = ('Touigs-154S3-' + hex(version)).encode() + b'\0'
        if marker not in payload:
            raise ValueError('build the release firmware first')
        header = struct.pack('<8sII32s', magic, version, len(payload), hashlib.sha256(payload).digest())
        signature = openssl('dgst','-sha256','-sign',key,data=header)
        package = (header + bytes([len(signature)]) + signature).ljust(128,b'\0') + payload
        verify(package)
        directory = root/'build/ota'
        directory.mkdir(exist_ok=True,parents=True)
        (directory/'touigs.ota').write_bytes(package)
        info = dict(tag=tag, version=version, size=len(package), sha256=hashlib.sha256(package).hexdigest())
        (directory/'touigs.json').write_text(json.dumps(info) + '\n')
        print(info)
    elif len(sys.argv) == 3 and sys.argv[1] == 'verify':
        verify(Path(sys.argv[2]).read_bytes())
        print(tag, 'OK')
    else:
        sys.exit('usage: release.py key-header | sign | verify FILE')
