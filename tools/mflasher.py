# SPDX-License-Identifier: GPL-3.0-only
"""Separate, sector-bounded M-Flasher images. Never replace the web loader packages."""
from pathlib import Path
import hashlib, struct, sys
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'smk/tools'))
import fm1pkg_make as pack

def check(ok, reason):
    if not ok:
        raise ValueError(reason)

def build(path, model, product, source_hash):
    raw = path.read_bytes()
    check(hashlib.sha256(raw).hexdigest() == source_hash, 'Unexpected Beta 3 input')
    # Reuse verified release components, including the loader. Reject any other layout.
    image = b''.join(raw[i:i+47] for i in range(0, 960, 48)) + raw[960:]
    parts = []
    for off in (64, 144):
        record = bytearray(image[off:off+80])
        pack.enc(record, 0, 80)
        start, size = struct.unpack_from('<II', record, 8)
        parts.append(image[start:start+size])
    flash, ota = parts
    check(pack.ufw(flash, ota, product) == raw, 'Unexpected container')
    fm = model == 'fm1'
    cap = 0x78000 if fm else 0x41000
    check(len(flash) == (0x93000 if fm else 0x9D000) and
          flash[cap:] == b'\xff' * (len(flash)-cap), 'Not an UPDATE or unexpected trailer')
    # Limit PRCT as well as flash.bin. Keep bytes of all executable files intact.
    table = bytearray(flash[0x4000:cap])
    pack.sfc(table, 0, len(table), 0, pack.KEY)
    area_size = struct.unpack_from('<I', table, 8)[0]
    check(0x120 < area_size < len(table) and
          pack.crc16(table[32:area_size]) == struct.unpack_from('<H',table,2)[0], 'Directory CRC')
    prct = table[128:160]
    check(prct[16:21] == b'PRCT\0' and prct[12] == 0x92 and
          struct.unpack_from('<II', prct, 4) == (0,len(flash)), 'PRCT layout')
    struct.pack_into('<I',table,136,cap)
    struct.pack_into('<H',table,128,pack.crc16(table[130:160]))
    struct.pack_into('<H',table,2,pack.crc16(table[32:area_size]))
    struct.pack_into('<H',table,0,pack.crc16(table[2:32]))
    pack.sfc(table, 0, len(table), 0, pack.KEY)
    short = flash[:0x4000] + table
    check(len(short)==cap and short[0x4120:]==flash[0x4120:cap], 'Application changed')
    check(all(a==b or i in (0,1,2,3,128,129,136,137,138,139)
              for i,(a,b) in enumerate(zip(table,flash[0x4000:cap]))), 'Unexpected change')
    return pack.ufw(short,ota,product)

if __name__ == '__main__':
    downloads = root/'web/downloads'
    manual = downloads/'mflasher'
    manual.mkdir(exist_ok=True)
    hashes = []
    for model, product, sha in [
        ('pro','SMK-37 Pro_19867','25ea0b17bc5a9eec7d5ac19b0a3beb493b5770492a3c2f53c27f49a5df3328fb'),
        ('elite','SMK-37 Elite_19867','c6f1d6bafc9953545e4bd618a45331c13f5ac67ee23fc22a79ce1bbee0c6fb6b'),
        ('fm1','FM-1_19868','0f9212dda4d46b003e0de3582ed8913161dc38b4847358adce8f20cda144c9b4')]:
        stem = f'Amber37-Beta3-{model}'
        data = build(downloads/(stem+'-UPDATE.fwsc'),model,product,sha)
        f = manual/(stem+'-MFLASHER-UPDATE.fwsc')
        f.write_bytes(data)
        hashes.append(hashlib.sha256(data).hexdigest()+'  '+f.name+'\n')
    (manual/'SHA256SUMS').write_text(''.join(hashes))
