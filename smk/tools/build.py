#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build OberVave (on Felucca / SLOOP's platform): the app, the update loader and an installable .fwsc package.

  tools/build.py [--release X.Y[-suffix]] [--board fm1|smk37] [--model pro|elite|mke]

Outputs in build/: obervave.bin (app), loader/ota.bin (update loader),
obervave.fwsc (package). See README.md for the toolchain and the SDK.

BOARD=smk37 (or --board smk37) builds for the M-Vave SMK-37 (SMK37.md): -DBOARD_SMK37=1 for the app and the loader,
identity SMK-37 Pro_950 (release X.Y: SMK-37 Pro_95Y, as the FM-1's FM-1_95Y), the SMK flash layout (fm1pkg_make.py,
app slot 0x97400), the package build/obervave-smk37.fwsc (obervave-X.Y-smk37.fwsc for a release). MODEL=elite / mke
(or --model) with smk37: the same build under the SMK-37 Elite's or the MKE-P37's model name (identity SMK-37
Elite_95Y / MKE-P37_95Y, the loader's and the update record's name too; -DSMK_MODEL), so M-Vave's updater still takes
that unit's factory package: obervave-smk37-elite.fwsc, -mke.fwsc. The default stays the FM-1, built exactly as before.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.
"""

import argparse
import hashlib
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import fm1pkg_make  # noqa: E402
import lz4blk  # noqa: E402

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
CFLAGS = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function"]
APP_CFLAGS = [os.environ.get("OBV_OPT", "-Os"), *CFLAGS[1:]]   # -Os as Dinghy: with -O2 (unity build, usb.c inside) the
                                    # FM-1's USB-MIDI IN babbled on the device (2026-10-13); OBV_OPT=-O2 to try again
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_9500"               # OberVave: 95XY for X.Y, its own (3.0 was 950, shared). Your fork: pick your own
BOARD = "fm1"                       # fm1 (default) or smk37: BOARD env or --board
BOARD_PREFIX = {"fm1": "FM-1_95", "smk37": "SMK-37 Pro_95"}   # identity: prefix + major + minor (00: a dev build; the loader is ota-FM-1_900 whatever this is)
BOARD_DEFS = {"fm1": [], "smk37": ["-DBOARD_SMK37=1"]}       # the FM-1 build gets no new flag (byte-identical)
# smk37: the keyboard's model name (MODEL env or --model); one hardware, three names. pro adds no flag
MODELS = {"pro": "SMK-37 Pro", "elite": "SMK-37 Elite", "mke": "MKE-P37"}
SMK_DATA_FAMILY = "OBERVAV"         # the SMK store's owner tag (platform.c smk_owner_check): 1..7 of A-Z 0-9
FIRST_INSTALL = False
VOICE_HARDWARE = False
KONSEQUENT = False
VERSION = None                      # APP_VER for release builds


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not (Path(tc) / "pi32v2" / "bin" / "clang").exists():
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain "
                         "(the directory with pi32v2/ and common/; see tools/get_toolchain.sh)")
    return Path(tc).resolve()


def use_docker():
    native = platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if use_docker():
        cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
               "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, f"/opt/jieli/{tool}", *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    with ThreadPoolExecutor(len(cmds)) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    defs = [d for d in BOARD_DEFS[BOARD] if not (FIRST_INSTALL and d == "-DOBV_VOICE_HW=1")]
    if KONSEQUENT:
        defs.append("-DOBV_VOICE_HW=1")
    flags = [*CFLAGS, *defs, "-Ifirmware/hal", "-Ifirmware/src"]
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis)
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- app

def build_app():
    flags = [*APP_CFLAGS, *BOARD_DEFS[BOARD], "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", f'-DFELUCCA_ID="{PRODUCT}"', f'-DAPP_VER="{VERSION or "0.0"}"']
    if BOARD == "smk37":
        fam = os.environ.get("OBV_DATA_FAMILY", SMK_DATA_FAMILY)
        if not re.fullmatch(r"[A-Z0-9]{1,7}", fam):
            raise SystemExit("OBV_DATA_FAMILY: 1..7 of A-Z 0-9")
        flags.append(f'-DOBV_DATA_FAMILY="{fam}"')
    flags += os.environ.get("OBV_DEFS", "").split()   # (a test build: OBV_DEFS=-DFELUCCA_UAC=0 ./build.sh)
    cmds = [("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
            ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
            ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
            ("cc", *flags, "-c", FW / "src" / "obervave.c", "-o", OUT / "obervave.o"),
            # DSP-only speed optimization: never change the USB/main -Os profile.
            ("cc", "-O2", *flags[1:], "-c", FW / "src" / "obv_supersaw.c", "-o", OUT / "obv_supersaw.o")]
    if KONSEQUENT:
        sdk_headers = "/opt/jieli/pi32v2/include" if use_docker() else str(toolchain() / "pi32v2" / "include")
        flags += ["-isystem", sdk_headers]
        source = FW / "src"
        dsp = source / "konsequent"
        cmds = cmds[:3] + [("cc", *flags, "-mcpu=r3", "-c", source / "konsequent_board.c", "-o", OUT / "obervave.o")]
        for stem in ("konsequent", "params_min", "params_data", "presets", "fx_board"):
            cmds.append(("cc", "-O2", *flags[1:], "-mcpu=r3", "-c", dsp / (stem + ".c"), "-o", OUT / (stem + ".o")))
    tc_all(*cmds)
    elf = OUT / "obervave.elf"
    ld = FW / "app.ld"
    if APP_SLOT != 0x8DFBC:          # another board's app slot (SMK-37): the same script, its XIP length
        txt = ld.read_text()
        if txt.count("LENGTH = 0x8DFBC") != 1:
            raise SystemExit("app.ld: the XIP LENGTH line was not found")
        ld = OUT / "app.ld"
        if "-DAMBER_CONTROLLER=1" in BOARD_DEFS[BOARD]:
            txt=txt.replace("LENGTH = 0x6000","LENGTH = 0x5000").replace("ORIGIN = 0x01C08000, LENGTH = 96K","ORIGIN = 0x01C05000, LENGTH = 0x1B000")
        ld.write_text(txt.replace("LENGTH = 0x8DFBC", f"LENGTH = {APP_SLOT:#X}".replace("0X", "0x")))
    objects = [OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / "obervave.o"]
    libraries = []
    if KONSEQUENT:
        objects += [OUT / (stem + ".o") for stem in ("konsequent", "params_min", "params_data", "presets", "fx_board")]
        lib = toolchain() / "pi32v2" / "lib" / "r3"
        # tc() maps workspace paths; toolchain archives use a toolchain-relative location in Docker.
        prefix = "/opt/jieli/pi32v2/lib/r3" if use_docker() else str(lib)
        libraries = ["--start-group", *[f"{prefix}/{name}" for name in ("libm.a", "libcompiler-rt.a")], "--end-group"]
    else:
        objects.append(OUT / "obv_supersaw.o")
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", ld, *objects, *libraries, "-o", elf)
    for sect in ("text.bin", "data.bin", "ramtext.bin", "c1text.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".c1_text", elf, OUT / "c1text.bin"),
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-d", "-j", ".ram_text", elf))
    (OUT / "obervave.dis").write_text(dis)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    # .ram_text and .data follow .text at their load addresses; crt0 copies them by words
    for sect, lname in (("ramtext.bin", "_rt_load"), ("c1text.bin", "_c1t_load"), ("data.bin", "_data_load")):
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if blob:
            if load - APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / "obervave.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


def check(img, syms, dis, rt):
    errors, notes = [], []
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    rt_calls = [ln for ln in rt.splitlines() if re.search(r"\bcall\b", ln)]
    if rt_calls:                    # RAM code runs with the flash off: no calls into XIP
        errors.append(f".ram_text contains calls: {rt_calls[:3]}")
    else:
        notes.append(f".ram_text: {len([ln for ln in rt.splitlines() if LINE.match(ln)])} insns, no calls")
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    ram_start = 0x01C05000 if "-DAMBER_CONTROLLER=1" in BOARD_DEFS[BOARD] else 0x01C08000
    ram = sym("_bss_end") - ram_start
    ram_limit = 0x01C20000 - ram_start
    if "-DAMBER_CONTROLLER=1" in BOARD_DEFS[BOARD]:
        for name, size in (("wifi_txb", 600), ("wifi_rxb", 1036)):
            address = sym(name)
            if address < ram_start or address + size > 0x01C20000:
                errors.append(f"{name} is outside the radio DMA range")
        if not (0x01C68000 == sym("_rt_start") <= sym("fm1_rf_burst_run") < sym("_rt_end") == sym("_c1t_start") < sym("_c1t_end") <= sym("_guard0") == 0x01C74000):
            errors.append("invalid R90 execution region or RF burst address")
        if not (sym("_pool_end") <= sym("_c1_stack_lo") < sym("_c1_stack_hi") <= sym("_rt_start")):
            errors.append("SRAM code overlaps the reserved pool")
    pool = sym("_pool_end") - 0x01C20000
    notes.append(f"image {len(img)} B of {APP_SLOT}; RAM .data+.bss {ram} B of {ram_limit}; pool {pool} B of 344064")
    pool_top = sym("_c1_stack_hi") - 0x01C20000
    notes.append(f"CPU1 stack top {pool_top} B of 344064 pool region")
    if pool_top > 344064: errors.append("CPU1 stacks exceed reserved RAM")
    if pool > 344064: errors.append("pool exceeds reserved RAM")
    if ram > ram_limit:
        errors.append(f"RAM .data+.bss {ram} B exceeds {ram_limit} B")
    return errors, notes


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").glob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


def main():
    global PRODUCT, VERSION, BOARD, APP_SLOT, VOICE_HARDWARE, FIRST_INSTALL, KONSEQUENT
    ap = argparse.ArgumentParser()
    ap.add_argument("--konsequent", action="store_true", help="Build Amber 37 for SMK-37 Pro")
    ap.add_argument("--voice-hardware",action="store_true",help="VD1 SMK37 Pro prototype: isolated private store and bounded app file")
    ap.add_argument("--release", metavar="X.Y", help="release build: identity FM-1_95XY, version string X.Y")
    ap.add_argument("--board", choices=sorted(BOARD_PREFIX), default=None,
                    help="target board: fm1 (default) or smk37 (default: $BOARD, else fm1)")
    ap.add_argument("--model", choices=sorted(MODELS), default=None,
                    help="smk37: the model name, pro (default), elite or mke (default: $MODEL, else pro)")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    ap.add_argument("--experimental-id", metavar="NUMBER",
                    help="SMK-only experimental identity; requires a suffixed --release, shown on the instrument")
    ap.add_argument("--identity", help="Stable SMK-37 Pro identity, mutually exclusive with --experimental-id")
    ap.add_argument("--factory-bank", type=Path, help="Validated curated SMK16P1 seed, for first installation only")
    ap.add_argument("--first-install", action="store_true", help="Stock V016 first install; standard resumable full-area loader")
    a = ap.parse_args()
    if a.identity and a.experimental_id: raise SystemExit("Choose one identity option")
    if a.first_install != bool(a.factory_bank): raise SystemExit("--first-install requires --factory-bank and vice versa")
    FIRST_INSTALL=a.first_install
    KONSEQUENT=a.konsequent
    if KONSEQUENT and (a.board != "smk37" or a.model != "pro" or a.first_install or a.identity or
                       a.voice_hardware or not a.experimental_id or not a.release):
        ap.error("--konsequent requires --board smk37 --model pro --release X.Y.Z-suffix --experimental-id NUMBER")
    if a.identity and not ((a.identity=="19618" and a.release in ("1.0.0","1.0.1","1.0.2","1.0.3") and (a.release!="1.0.0" or FIRST_INSTALL)) or (a.identity=="19634" and a.release=="1.1.0") or (a.identity=="19649" and a.release=="1.2.0") or (a.identity=="19653" and a.release=="1.2.1") or (a.identity=="19655" and a.release=="1.2.2") or (a.identity=="19664" and a.release=="1.3.0")): raise SystemExit("Stable profile: 19618 for 1.0.0-1.0.3; 19634 for 1.1.0; 19649 for 1.2.0; 19653 for 1.2.1; 19655 for 1.2.2")
    if not (a.voice_hardware or KONSEQUENT):
        raise SystemExit("OBERVAVE VOICE: installable builds require the explicit --voice-hardware profile")
    if (a.board or os.environ.get("BOARD"))!="smk37" or (a.model or os.environ.get("MODEL") or "pro").lower() not in ("pro","elite") or not (a.experimental_id or a.identity) or not a.release or (not a.identity and "-" not in a.release):
        raise SystemExit("--voice-hardware requires --board smk37 --model pro --experimental-id NUMBER --release X.Y.Z-suffix")
    VOICE_HARDWARE=not KONSEQUENT
    BOARD = (a.board or os.environ.get("BOARD") or "fm1").lower().replace("-", "")
    if BOARD not in BOARD_PREFIX:
        raise SystemExit(f"BOARD={BOARD}: use fm1 or smk37")
    model = (a.model or os.environ.get("MODEL") or "pro").lower()
    if model not in MODELS or (model != "pro" and BOARD != "smk37"):
        raise SystemExit(f"MODEL={model}: pro, elite or mke, with BOARD=smk37")
    fm1pkg_make.set_board(BOARD)
    APP_SLOT = fm1pkg_make.APP_SLOT
    suffix = "" if BOARD == "fm1" else "-" + BOARD
    PRODUCT = BOARD_PREFIX[BOARD] + "00"
    if model != "pro":              # another model name: identity, loader and update record (fm1_cc.h SMK_MODEL)
        BOARD_DEFS[BOARD] = [*BOARD_DEFS[BOARD], f'-DSMK_MODEL="{MODELS[model]}"']
        BOARD_PREFIX[BOARD] = BOARD_PREFIX[BOARD].replace(MODELS["pro"], MODELS[model])
        PRODUCT = BOARD_PREFIX[BOARD] + "00"
        suffix += "-" + model
    name = f"obervave{suffix}.fwsc"
    if a.release:                   # one digit each: the identity has room for two (X.Y; a .Z only in the text)
        m = re.fullmatch(r"(\d)\.(\d)(\.\d)?(-[A-Za-z0-9]+)?", a.release)
        if not m:
            raise SystemExit(f"--release {a.release}: use X.Y, X.Y.Z or X.Y-suffix, one digit each")
        PRODUCT = BOARD_PREFIX[BOARD] + m[1] + m[2]
        VERSION = m[1] + "." + m[2] + (m[3] or "")
        name = f"obervave-{a.release}{suffix}.fwsc"
    if a.experimental_id is not None:
        if BOARD != "smk37" or not a.release or "-" not in a.release:
            raise SystemExit("--experimental-id requires --board smk37 and a suffixed --release")
        if not re.fullmatch(r"[1-9][0-9]{2,4}", a.experimental_id):
            raise SystemExit("--experimental-id must be a 3 to 5 digit positive identity")
        PRODUCT = MODELS[model] + "_" + a.experimental_id
        if len(PRODUCT) > 20:
            raise SystemExit("experimental identity exceeds the 20-marker package identity")
        VERSION = a.release
        BOARD_DEFS[BOARD] = [*BOARD_DEFS[BOARD], "-DOBV_EXPERIMENTAL=1"]
    if a.identity:
        PRODUCT=MODELS[model]+"_"+a.identity
        VERSION=a.release
    if KONSEQUENT:
        APP_SLOT = fm1pkg_make.APP_SLOT = 0x2B000
        BOARD_DEFS[BOARD] += ["-DKONSEQUENT_BOARD=1", "-DAMBER_FIXED_1X=1"]
        name = f"Amber37-{a.release}-SMK37-Pro.fwsc"
    if VOICE_HARDWARE:
        # The private bank is not part of any boot-file CRC. Keep cfg/table below it.
        APP_SLOT=fm1pkg_make.APP_SLOT=0x50000
        BOARD_DEFS[BOARD]+=["-DOBV_VOICE_HW=1"]
        os.environ["OBV_DATA_FAMILY"]="SMK16P1"
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            if KONSEQUENT:
                raise SystemExit(f"SDK {rel} differs from pinned AC79NN_SDK_V1.2.1")
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    ota = build_loader()
    img, syms, dis, rt = build_app()
    errors, notes = check(img, syms, dis, rt)
    hal_err = mmio_check()
    errors += hal_err
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    flash=fm1pkg_make.flash_image(img,fm1pkg_make.KEY)
    if KONSEQUENT and flash[0x30000:0x55000] != bytes([255])*0x25000:
        raise SystemExit("Amber user bank overlaps boot files")
    if VOICE_HARDWARE or KONSEQUENT:
        # Beyond the encrypted short boot-file area all reserved bytes must be erased.
        if flash[0x55000:0x9D000]!=b"\xff"*0x48000:
            raise SystemExit("private data bank overlaps declared boot files")
    if FIRST_INSTALL:
        seed=a.factory_bank.read_bytes()
        if len(seed)!=0x46000 or seed[:16]!=b"SMK37DATASMK16P1" or seed[0x42000:0x44000]!=b"\xff"*8192: raise SystemExit("Invalid factory seed / unexpected user presets")
        if seed[4096+5*16384:0x41000] != b"\xff"*(11*16384): raise SystemExit("Factory seed may populate only patterns 1-5")
        flash=bytearray(flash);flash[0x57000:0x9d000]=seed;flash=bytes(flash)
    pkg = fm1pkg_make.ufw(flash, ota, PRODUCT)
    (OUT / name).write_bytes(pkg)
    print(f"app      {OUT / 'obervave.bin'}  {len(img)} B")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}" + (f", board {BOARD}" if BOARD != "fm1" else ""))
    return 0


if __name__ == "__main__":
    sys.exit('Amber bench builds require build71.py from the Amber37-R71 directory.')
