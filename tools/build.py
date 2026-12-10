"""Builds the playable game folder from the GOG installer, without running it.

Usage: python tools/build.py [--setup <setup_maui_mallard_in_cold_shadow_*.exe>] [--out game] [--innoextract path]

Unpacks the Inno Setup installer with innoextract (https://constexpr.org/innoextract/: found on PATH, in
scratch/tools/innoextract/ or given with --innoextract) and copies the game: coldshdw.exe, MAUI.SIF, MSS32.DLL
(Miles Sound System), CMPR\\, DIGSNDS\\ and MUSIC\\ (the CD's audio tracks as Ogg Vorbis). Then our WDIR62F.dll and
PMPRO62F.dll (wrapper/build/out/Release, run build.bat first), the default MauiMallardRevived.ini (an existing one
in the output folder is kept: it holds the player's settings) and the readme.

Left out on purpose: GOG's WDIR62F.dll / PMPRO62F.dll / winmm.dll and the Ogg libraries (ours replace them),
WING32.DLL (GOG copied it into Windows\\SysWOW64; our WDIR62F.dll is WinG), and the 16-bit leftovers DISPDIB.DLL,
MSS16.DLL, MSSB16.TSK.
"""
import argparse
import glob
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE_TIMESTAMP = 0x324C2E4C   # the build our DLL knows (main.c)
FILES = ["coldshdw.exe", "MAUI.SIF", "MSS32.DLL"]
DIRS = ["CMPR", "DIGSNDS", "MUSIC"]
OURS = ["WDIR62F.dll", "PMPRO62F.dll"]
INI = "MauiMallardRevived.ini"


def find_innoextract(given):
    for c in [given, shutil.which("innoextract"),
              os.path.join(ROOT, "scratch", "tools", "innoextract", "innoextract.exe")]:
        if c and os.path.isfile(c):
            return c
    sys.exit("innoextract not found: put it on PATH or in scratch/tools/innoextract/, or pass --innoextract")


def find_setup():
    found = glob.glob(os.path.join(ROOT, "orig", "**", "setup_maui_mallard_in_cold_shadow*.exe"), recursive=True)
    return found[0] if found else None


def pe_timestamp(path):
    with open(path, "rb") as f:
        d = f.read(4096)
    pe, = struct.unpack_from("<I", d, 0x3C)
    return struct.unpack_from("<I", d, pe + 8)[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--setup", default=find_setup())
    ap.add_argument("--out", default=os.path.join(ROOT, "game"))
    ap.add_argument("--innoextract")
    a = ap.parse_args()
    if not a.setup or not os.path.isfile(a.setup):
        sys.exit("the GOG installer was not found: pass --setup")

    built = os.path.join(ROOT, "wrapper", "build", "out", "Release")
    for name in OURS:
        if not os.path.isfile(os.path.join(built, name)):
            sys.exit(f"{name} is missing in {built}: run build.bat first")
    tmp = os.path.join(ROOT, "scratch", "build_extract")
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    subprocess.run([find_innoextract(a.innoextract), "--silent", "--extract", "--output-dir", tmp, a.setup], check=True)
    exe = os.path.join(tmp, "coldshdw.exe")
    if not os.path.isfile(exe):
        sys.exit(f"{a.setup} is not the Maui Mallard in Cold Shadow installer")
    if pe_timestamp(exe) != EXE_TIMESTAMP:
        print(f"warning: coldshdw.exe is not the known build (timestamp 0x{pe_timestamp(exe):08x}): "
              "the in-memory fixes stay off")

    os.makedirs(a.out, exist_ok=True)
    for name in FILES:
        src = os.path.join(tmp, name)
        if not os.path.isfile(src):
            sys.exit(f"{name} is missing in the installer")
        shutil.copy2(src, os.path.join(a.out, name))
    for name in DIRS:
        src = os.path.join(tmp, name)
        if not os.path.isdir(src):
            sys.exit(f"{name}\\ is missing in the installer")
        shutil.rmtree(os.path.join(a.out, name), ignore_errors=True)
        shutil.copytree(src, os.path.join(a.out, name))
    for name in OURS:
        shutil.copy2(os.path.join(built, name), a.out)
    if not os.path.exists(os.path.join(a.out, INI)):
        shutil.copy2(os.path.join(ROOT, "wrapper", INI), a.out)
    readme = os.path.join(ROOT, "docs", "README-Revived.txt")
    if os.path.isfile(readme):
        shutil.copy2(readme, a.out)
    shutil.rmtree(tmp, ignore_errors=True)
    print(f"game folder ready: {a.out}")


if __name__ == "__main__":
    main()
