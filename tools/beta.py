# SPDX-License-Identifier: GPL-3.0-only
"""Factory and update images for Beta 4. Use a separate process for each model."""
from pathlib import Path
import os,sys,hashlib,subprocess
from argparse import ArgumentParser
root=Path(__file__).resolve().parents[1]
args=ArgumentParser()
args.add_argument('model',choices=['pro','elite','fm1'])
args.add_argument('--stage',choices=['all','loaders','app','pack'],default='all')
a=args.parse_args()
smk=a.model!='fm1'
a.target='smk37' if smk else 'fm1'
src=root/('smk' if smk else 'fm1')
os.chdir(src)
os.environ['JIELI_DOCKER']='0'
sys.path.insert(0,str(src/'tools'))
import build as b
class Runner:
    @staticmethod
    def run(cmd,**kwargs):
        em=os.getenv('JIELI_EMULATOR')
        return subprocess.run(([em] if em else [])+cmd,**kwargs)
b.subprocess=Runner
b.BOARD=a.target
b.fm1pkg_make.set_board(a.target)
b.PRODUCT='SMK-37 Pro_19877' if smk else 'FM-1_19878'
b.VERSION='0.2.0-R99' if smk else '0.2.0-F30'
b.APP_SLOT=b.fm1pkg_make.APP_SLOT=0x3c000 if smk else 0x72000
b.BOARD_DEFS[b.BOARD]=['-DBOARD_SMK37='+str(int(smk)),*(['-DAMBER_CONTROLLER=1'] if smk else []),'-DKONSEQUENT_BOARD=1','-DAMBER_FIXED_1X=1','-DOBV_EXPERIMENTAL=1']
if a.model=='elite':
    b.PRODUCT="SMK-37 Elite_19877"
    b.BOARD_DEFS[b.BOARD].append('-DSMK_MODEL="SMK-37 Elite"')
os.environ['OBV_DATA_FAMILY']='OBERVAV'
b.OUT=src/"build"/a.model
b.GEN=b.OUT/"gen"
b.LDR=b.OUT/"loader"
b.OUT.mkdir(exist_ok=True,parents=True)
errors=b.mmio_check()
if errors:sys.exit('\n'.join(errors))
print('PASS MMIO',b.PRODUCT,flush=True)
OUT=b.OUT
def wireless_flags(base: Path):
    import shutil
    pin = "1842e0b8ba8210474712ef7a00f8c50e0c84411a"
    bsp_pin = "bf64799aec26bf617eefb67b8515357ba3b5d503"
    for directory, expected in ((base, pin), (base / "bsp", bsp_pin)):
        actual = subprocess.check_output(["git", "-C", str(directory), "rev-parse", "HEAD"], text=True).strip()
        if actual != expected:
            raise SystemExit(f"Wireless MIDI needs {directory.name} at {expected}")
    hal = OUT / "radio-hal"
    hal.mkdir(exist_ok=True)
    chip = base / "bsp/chip"
    for name in ("fm1_ble.h", "fm1_ble_rf.h", "fm1_rf_cal.h", "fm1_rf_regs.h", "fm1_wifi.h", "fm1_clock.h"):
        shutil.copyfile(chip / name, hal / name)
    shutil.copyfile(chip / "ble_rf_tables_v15.h", hal / "ble_rf_tables.h")
    includes = (hal, *(base / name for name in ("include", "device", "lib", "wifi", "bt/ble")))
    return ["-DOBV_WIRELESS_MIDI=1", "-Werror=implicit-function-declaration",
            *(f"-I{path.resolve()}" for path in includes)]


def link():
    b.KONSEQUENT=True
    if smk:
        base=Path(os.environ.get('AMBER_RADIO_BASE',root/'scratch/fm1-base')).resolve()
        b.BOARD_DEFS[b.BOARD]+=wireless_flags(base)
    img,syms,dis,rt=b.build_app()
    if b.PRODUCT.encode() not in img or b.VERSION.encode() not in img:
        sys.exit("Wrong product identity or release string in application")
    if smk:
        if any(x not in img for x in (b'MIDI SETUP',b'K1 <> PRESET     K4 BANK',b'SCALE            HOME',b'AMBER37','AMBER37'.encode('utf-16-le'),b'WIRELESS MIDI')):
            sys.exit('Missing SMK controller or stale bank layout')
    elif any(x in syms for x in ('native_wireless','wifi_txb','fm1_rf_burst_run','mm_poll')):
        sys.exit('Unexpected radio/controller on FM-1')
    (b.OUT/'symbols.txt').write_text(syms)
    errors,notes=b.check(img,syms,dis,rt)
    for note in notes:print(note)
    if errors:sys.exit('\n'.join(errors))
    return img
base_flags=list(b.BOARD_DEFS[b.BOARD])
if a.stage in ('all','app'):
    img=link()
    (OUT/'checked.bin').write_bytes(img)
for kind in ('FACTORY','UPDATE'):
    update=kind=='UPDATE'
    b.LDR=OUT/('loader-'+kind.lower())
    if a.stage in ('all','loaders'):
        b.KONSEQUENT=smk and update
        b.BOARD_DEFS[b.BOARD]=base_flags+(['-DAMBER_UPDATE=1'] if update else [])+(['-DAMBER_ELITE=1'] if a.model=='elite' else [])
        b.build_loader()
    if a.stage=='app':continue
    loader=(b.LDR/'loader.bin').read_bytes()
    for title in (b'AMBER 37', b'MARCUS PADRINI', b'UPDATE MODE', b'WRITING'):
        if title+b'\0' not in loader:
            sys.exit(f'Missing loader text {title!r}')
    if b'SMKSYNTH' in loader or b'thefirmwarehub.com' in loader:sys.exit('Stale loader screen')
    if a.stage=='loaders':continue
    img=(OUT/'checked.bin').read_bytes()
    assert b.PRODUCT.encode() in img and b.VERSION.encode() in img
    ota=(b.LDR/'ota.bin').read_bytes()
    b.fm1pkg_make.SDK=Path(os.environ['AC79_SDK'])
    for rel,sha in b.SDK_SHA256.items():
        if hashlib.sha256(b.fm1pkg_make.sdk_file(rel)).hexdigest()!=sha:sys.exit('SDK mismatch '+rel)
    flash=b.fm1pkg_make.flash_image(img,b.fm1pkg_make.KEY)
    if smk:
        assert len(flash)==0x9D000 and flash[0x41000:]==bytes([255])*0x5c000
        if not update:
            seed=(src/'factory/seed.bin').read_bytes()
            assert len(seed)==40960
            flash=flash[:0x41000]+seed+flash[0x4b000:]
    else:
        assert len(flash)==0x93000 and flash[0x78000:]==bytes([255])*0x1b000
    (OUT/('flash-'+kind+'.bin')).write_bytes(flash)
    pkg=b.fm1pkg_make.ufw(flash,ota,b.PRODUCT)
    out=root/'web'/'downloads'/f'Amber37-Beta4-{a.model}-{kind}.fwsc'
    out.write_bytes(pkg)
    print(out.name,len(pkg),hashlib.sha256(pkg).hexdigest())
