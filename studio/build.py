"""Recreate the browser assets only. Run with Python 3 and ziglang 0.14.1."""
import base64, csv, json, os, subprocess, sys, tempfile, zlib
from pathlib import Path
here=Path(__file__).resolve().parent
root=here.parents[1]
src=root/'smk/firmware/src'
dsp=src/'konsequent'
def crc(b):
    return f'{zlib.crc32(b):08x}'
bank=(root/'smk/factory/bank.bin').read_bytes()
settings=(root/'smk/factory/settings.bin').read_bytes()
with (here.parent/'manual/presets.csv').open(encoding='utf-8-sig') as f:
    rows=list(csv.reader(f,delimiter=';'))[1:]
assert len(rows)==128
sounds=[]
pads=[None]*8
for i,(_,slot,name,pad,_,expected) in enumerate(rows):
    start=(i//8)*4096+24+i%8*452
    raw=bank[start:start+452]
    assert slot==f'{chr(65+i//16)}{i%16+1:02}' and expected==crc(raw)
    assert name==raw[250:267].split(b'\0')[0].decode('ascii')
    if i>64:
        assert raw==sounds[64] and name=='INIT'
    else:
        sounds.append(raw)
    if pad:
        k=int(pad)-1
        assert i<64 and pads[k] is None
        assert raw[:267]==settings[26+268*k:26+268*k+267] and raw[268:]==settings[2440+k*184:2440+(k+1)*184]
        pads[k]=i
assert None not in pads
def js(b):
    return json.dumps(base64.b64encode(b).decode('ascii'))
with tempfile.TemporaryDirectory() as temp:
    wasm=Path(temp)/'amber.wasm'
    env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=temp+'/global',ZIG_LOCAL_CACHE_DIR=temp+'/local')
    subprocess.run([sys.executable,'-m','ziglang','cc','-target','wasm32-wasi','-mexec-model=reactor',
        '-O3','-ffp-contract=off','-fwrapv','-DAMBER_FIXED_1X=1',f'-I{dsp}',f'-I{src}',f'-I{src.parent}/gen',
        *(dsp/(f+'.c') for f in ('konsequent','params_min','params_data','presets','fx_board')),
        here/'bridge.c','-Wl,--strip-all','-o',wasm],env=env,check=True,cwd=temp)
    (here/'engine.js').write_text('// WebAssembly from the shared DSP. See bridge.c and build.py.\nconst amberWasm='+js(wasm.read_bytes())+'\n')
(here/'factory.js').write_text('// A01–D16 followed by one INIT. Zero-based favorite indices.\nconst amberFactory='+js(b''.join(sounds))+'\nconst amberPads='+json.dumps(pads)+'\n')
