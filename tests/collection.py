# SPDX-License-Identifier: GPL-3.0-only
"""Check the release map, SMK factory seed, full bank and module defaults."""
from pathlib import Path
import csv, re, zlib
root=Path(__file__).resolve().parents[1]
raw=(root/'smk/factory/bank.bin').read_bytes()
seed=(root/'smk/factory/seed.bin').read_bytes()
f9=(root/'fm1/firmware/src/f9_data.inc').read_text()
favs=list(map(int,re.search(r'fav_ids\[8\]=\{([\d,]+)\}',f9)[1].split(',')))
sounds=[bytes(map(int,x.split(','))) for x in re.findall(r'\{\{([\d,]+)\}\}',f9)]
with (root/'web/manual/presets.csv').open(encoding='utf-8-sig') as f:
 rows=list(csv.DictReader(f,delimiter=';'))
assert len(rows)==128 and len(sounds)==65 and len(favs)==len(set(favs))==8
assert favs==[next(j for j,r in enumerate(rows) if r['Favorito']==str(k)) for k in range(1,9)]
for j,r in enumerate(rows):
 assert r['Banco']==f'{chr(65+j//16)}{1+j%16:02d}'
 assert (r['Timbre']=='INIT')==(j>=64)
 program=sounds[min(64,j)]
 assert len(program)==452 and r['CRC32']==f'{zlib.crc32(program):08x}', r
 offset=24+452*(j%8)
 for block,sector in [(raw,j//8),(seed,min(8,j//8))]:
  start=4096*sector+offset
  assert block[start:start+452]==program, r
print('PASS SMK bank and seed / FM-1 defaults / CSV (128 x 452 bytes, 8 favorites)')
