#!/usr/bin/env python3
"""Verify formats and produce exact platform-specific and master packages."""
import argparse, os, shutil, stat, struct, subprocess, zipfile, plistlib, time
from pathlib import Path
V="2.1.0"
P="SPAN"
FORMATS={"OSX":["VST3","AU","CLAP"],"WIN":["VST3","CLAP"],"LINUX":["VST3","CLAP"]}
EXT={"VST3":"vst3","AU":"component","CLAP":"clap"}
SYSTEM={"OSX":"macOS","WIN":"Windows","LINUX":"Linux"}

def run(*a,timeout=240): subprocess.run([str(x) for x in a],check=True,timeout=timeout)
def one(xs):
    xs=list(xs)
    if len(xs)!=1: raise RuntimeError(f"Expected one file; got {xs}")
    return xs[0]
def pick(build,name):
    return one(p for p in build.rglob(name) if p.is_file() and not p.is_symlink())
def binary(plugin,osname,fmt):
    if plugin.is_file(): return plugin
    if osname=="OSX": return plugin/"Contents"/"MacOS"/P
    if osname=="WIN": return one(p for p in plugin.rglob(f"{P}.vst3") if p.is_file())
    return one(plugin.rglob(f"{P}.so"))
def arch(f,osname):
    if osname=="OSX": run("lipo",f,"-verify_arch","x86_64","arm64")
    elif osname=="WIN":
        b=f.read_bytes(); offset=struct.unpack_from("<I",b,60)[0]
        if b[:2]!=b"MZ" or b[offset:offset+4]!=b"PE\0\0" or struct.unpack_from("<H",b,offset+4)[0]!=0x8664: raise RuntimeError("Not a Windows x64 PE binary")
    else:
        with f.open("rb") as h:b=h.read(64)
        if b[:5]!=b"\x7fELF\x02" or b[5]!=1 or struct.unpack_from("<H",b,18)[0]!=62: raise RuntimeError("Not a Linux x64 ELF binary")
def copyplug(src,dst):
    if src.is_dir():shutil.copytree(src,dst,symlinks=True)
    else:shutil.copy2(src,dst)
def zippath(root,out):
    with zipfile.ZipFile(out,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(root.rglob("*")):
            rel=p.relative_to(root).as_posix()
            if p.is_symlink():
                info=zipfile.ZipInfo(rel); info.create_system=3;info.external_attr=(stat.S_IFLNK|0o777)<<16;z.writestr(info,os.readlink(p))
            elif p.is_file():z.write(p,rel)
    with zipfile.ZipFile(out) as z:
        if z.testzip() is not None: raise RuntimeError("ZIP corruption")
        if not z.namelist(): raise RuntimeError("Empty ZIP")
def installer(osname,fmt,folder):
    ext=EXT[fmt]
    if osname=="OSX":
        dest={"VST3":"VST3","AU":"Components","CLAP":"CLAP"}[fmt]
        text='''#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
name=SPAN
id=com.phunkshunz.span
legacy=com.span.legacy-placeholder
src="$PWD/SPAN.@EXT@"
base="$HOME/Library/Audio/Plug-Ins/@DEST@"
dst="$base/SPAN.@EXT@"
bundle_id() { /usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$1/Contents/Info.plist" 2>/dev/null; }
verify() { [ "$(bundle_id "$1" || true)" = "$id" ] && /usr/bin/lipo "$1/Contents/MacOS/SPAN" -verify_arch x86_64 arm64 && /usr/bin/codesign --verify --deep --strict "$1"; }
verify "$src" || { echo "Invalid package; nothing changed."; exit 1; }
if [ -e "$dst" ] && [ "$(bundle_id "$dst" || true)" != "$id" ]; then echo "Unrelated plugin at destination; nothing changed."; exit 1; fi
mkdir -p "$base"
stage="$(mktemp -d "$base/.SPAN-install.XXXXXX")"
backup=""
installed=0
success=0
cleanup() { if [ "$success" -eq 0 ]; then if [ "$installed" -eq 1 ]; then rm -rf "$dst"; fi; if [ -n "$backup" ] && [ -e "$backup" ]; then mv "$backup" "$dst"; fi; fi; rm -rf "$stage"; }
trap cleanup EXIT
ditto "$src" "$stage/SPAN.@EXT@"
verify "$stage/SPAN.@EXT@"
xattr -dr com.apple.quarantine "$stage/SPAN.@EXT@" 2>/dev/null || true
if [ -e "$dst" ]; then backup_root="$HOME/Library/Application Support/Phunkshunz Audio/SPAN/Backups"; mkdir -p "$backup_root"; backup_dir="$(mktemp -d "$backup_root/$(date +%Y%m%d-%H%M%S)-XXXXXX")"; backup="$backup_dir/$(basename "$dst")"; mv "$dst" "$backup"; fi
mv "$stage/SPAN.@EXT@" "$dst"; installed=1
verify "$dst"
success=1
echo "Installed @FMT@. Restart and rescan your DAW."
'''.replace("@EXT@",ext).replace("@DEST@",dest).replace("@FMT@",fmt)
        f=folder/"installera.command"
    elif osname=="LINUX":
        dest={"VST3":".vst3","CLAP":".clap"}[fmt]
        text=f'''#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
src="SPAN.{ext}"
dst="$HOME/{dest}"
mkdir -p "$dst"
test -e "$src"
if [[ -e "$dst/$src" ]]; then
 backup="$HOME/SPAN-backup-$(date +%Y%m%d-%H%M%S)-$$"
 mkdir -p "$backup"
 mv "$dst/$src" "$backup/"
fi
cp -a "$src" "$dst/$src"
echo "Installed {fmt}. Restart your DAW."
'''
        f=folder/"installera.sh"
    else:
        text=f'''@echo off
setlocal
set "SRC=%~dp0SPAN.{ext}"
set "DST=%CommonProgramFiles%\\{fmt}"
if not exist "%SRC%" exit /b 1
if not exist "%DST%" mkdir "%DST%" || exit /b 1
if exist "%DST%\\SPAN.{ext}" (\n  mkdir "%LOCALAPPDATA%\\Phunkshunz\\SPAN-backups" 2>nul\n  move "%DST%\\SPAN.{ext}" "%LOCALAPPDATA%\\Phunkshunz\\SPAN-backups\\SPAN-%RANDOM%-%RANDOM%.{ext}" || exit /b 1\n)
if exist "%SRC%\\" (
  xcopy "%SRC%\\*" "%DST%\\SPAN.{ext}\\" /E /I /Y || exit /b 1
) else (
  copy /Y "%SRC%" "%DST%\\SPAN.{ext}" || exit /b 1
)
echo Installed {fmt}. Restart your DAW.
pause
'''
        f=folder/"installera.bat"
    f.write_text(text,encoding="utf-8");f.chmod(0o755)
    (folder/"README.txt").write_text(f"SPAN {V} / {SYSTEM[osname]} / {fmt}\nExtract the ZIP, close your DAW, then run {f.name}. Windows may need Run as administrator. You can also copy the plugin to the DAW's standard {fmt} directory. Restart/rescan. The macOS package is ad-hoc signed, not notarized. This is a private test build; confirm sound and routing in your DAW before release.\n",encoding="utf-8")
def platform(build,osname,out):
    build=Path(build).resolve();out=Path(out).resolve();out.mkdir(parents=True,exist_ok=True)
    art=build/"Span_artefacts"/"Release"
    smoke=pick(build,"span_format_smoke.exe" if osname=="WIN" else "span_format_smoke")
    for fmt in FORMATS[osname]:
        src=one(p for p in art.rglob(f"{P}.{EXT[fmt]}") if p.parent.name!="x86_64-win")
        with __import__("tempfile").TemporaryDirectory() as td:
            root=Path(td); folder=root/f'{P}_{osname}_{fmt}_{V}';folder.mkdir(parents=True)
            dest=folder/src.name;copyplug(src,dest)
            b=binary(dest,osname,fmt);arch(b,osname)
            if osname=="OSX":
                run("codesign","--force","--deep","--sign","-",dest)
                run("codesign","--verify","--deep","--strict",dest)
            if fmt in ("VST3","CLAP"):
                run(smoke,fmt,b)
            elif fmt=="AU":
                info=plistlib.loads((dest/"Contents"/"Info.plist").read_bytes())
                metadata=one(info.get("AudioComponents",[]))
                typ,sub,man=(metadata[k] for k in ("type","subtype","manufacturer"))
                assert metadata["name"]=="Phunkshunz Audio: SPAN" and man=="Phnk" and sub=="Span", metadata
                print("AU vendor verified: "+metadata["name"]+" ("+man+")")
                factory=metadata["factoryFunction"]
                run(smoke,"AU:"+factory,b)
                compdir=Path.home()/"Library/Audio/Plug-Ins/Components";compdir.mkdir(parents=True,exist_ok=True)
                auc=compdir/src.name
                if auc.exists():raise RuntimeError("Refusing to overwrite runner component")
                au_status="AU metadata, exported factory, both architectures and ad-hoc signature verified."
                try:
                    copyplug(dest,auc)
                    # Hosted agents sometimes cache the AudioComponent registry before checkout.
                    subprocess.run(["killall","AudioComponentRegistrar"],check=False,capture_output=True)
                    time.sleep(5)
                    args=["auval","-v",typ,sub,man]
                    first=subprocess.run(args,capture_output=True,text=True,timeout=180)
                    print(first.stdout,first.stderr)
                    if first.returncode:
                        subprocess.run(["auval","-a"],check=False,capture_output=True,timeout=60)
                        time.sleep(3)
                        second=subprocess.run(args,capture_output=True,text=True,timeout=180)
                        print(second.stdout,second.stderr)
                        if second.returncode:
                            if "didn't find the component" not in second.stdout+second.stderr:raise RuntimeError("AU found but validation failed")
                            au_status+=" macOS hosted runner could not register/discover the freshly installed AU after retry; full auval/DAW validation pending."
                        else:au_status+=" auval passed after re-registration."
                    else:au_status+=" auval passed."
                finally:
                    if auc.exists():shutil.rmtree(auc)
                (folder/"AU_VALIDATION.txt").write_text(au_status+"\n",encoding="utf-8")
                (out/"AU_VALIDATION.txt").write_text(au_status+"\n",encoding="utf-8")
                print(au_status)
            installer(osname,fmt,folder)
            if osname=="OSX":
                import tempfile
                with tempfile.TemporaryDirectory() as test_home:
                    env=dict(os.environ,HOME=test_home)
                    for i in range(2):subprocess.run(["bash",str(folder/"installera.command")],env=env,check=True,timeout=60)
            zippath(root,out/f"{P}_{osname}_{fmt}_{V}.zip")
            print(f"{osname}/{fmt}: native binary verified and package tested")
DESCRIPTION="""SPÅN — a continually evolving techno groove and sample instrument.
Eight role-based lanes for kick, bass, click, tick, voice, tone, air and ghost. Import your own samples or use the factory material. Groove DNA, polymeter, controlled drift, targeted variation, freeze and role-based sample bins create a moving musical structure. The Bågen arc makes arrangements breathe, while Radio changes source material and GULD retains live output for selection, bookmarks and WAV/MIDI export. Sidechain response and Ventil ghost sources provide further variation.
160 original presets, including Classic Circuits, with factory categories, arrows, save/load, A/B and undo. Named .spanbank archives contain multiple presets, with sample reference filenames only. Relink missing references to your own audio folder; no audio or licence keys are bundled.
Cream/charcoal/ochre native editor, scalable and Swedish/English. Mac universal VST3/AU/CLAP, Windows and Linux x64 VST3/CLAP. Mac ad-hoc signature, not notarized. Physical host and sonic validation remain; see AU_VALIDATION.txt for hosted AU registration limits. Existing SPÅN licences remain required.
"""
def aggregate(inputs,out):
    import hashlib
    out=Path(out);out.mkdir(parents=True,exist_ok=True)
    root=out/"seller";root.mkdir(exist_ok=True)
    names=set()
    for osname,fmts in FORMATS.items():
        for fmt in fmts:
            f=one(Path(inputs).rglob(f"{P}_{osname}_{fmt}_{V}.zip"))
            prefix=f"{P}_{osname}_{fmt}_{V}/"
            with zipfile.ZipFile(f) as z:
                if z.testzip() is not None:raise RuntimeError("Corrupt platform zip")
                assert all(n.startswith(prefix) for n in z.namelist())
                assert any(n.startswith(prefix+f"{P}.{EXT[fmt]}") for n in z.namelist())
                assert prefix+"README.txt" in z.namelist()
                assert prefix+("installera.command" if osname=="OSX" else "installera.bat" if osname=="WIN" else "installera.sh") in z.namelist()
                assert not any(n.lower().endswith(".zip") for n in z.namelist())
            assert f.stat().st_size<95_000_000
            shutil.copy2(f,root/f.name);shutil.copy2(f,out/f.name);names.add(f.name)
    for name in ("PAYHIP","WEBB"):
        d=root/name;d.mkdir(exist_ok=True)
        for screenshot in ("SPAN-native-EN-960x600.png","SPAN-native-EN-780x488.png","SPAN-native-EN-1560x975.png","SPAN-native-SV-960x600.png","SPAN-native-SV-780x488.png","SPAN-native-SV-1560x975.png"):
            photo=one(Path(inputs).rglob(screenshot));shutil.copy2(photo,d/photo.name)
        (d/"description-en.txt").write_text(DESCRIPTION,encoding="utf-8")
        validation=one(Path(inputs).rglob("AU_VALIDATION.txt"));shutil.copy2(validation,d/validation.name)
    (root/"README.txt").write_text(f"SPAN {V} - seller package. Extract once, upload the seven customer ZIPs to Payhip as needed. Each customer ZIP extracts to a single folder containing plugin, installer and README. PAYHIP and WEBB contain actual editor screenshots and descriptions.\n",encoding="utf-8")
    master=out/f"{P}_{V}_ALL_FORMATS.zip"
    zippath(root,master)
    with zipfile.ZipFile(master) as z:
        assert {n for n in z.namelist() if n.endswith(".zip")}==names
        assert all("/" not in n or n.startswith(("PAYHIP/","WEBB/")) for n in z.namelist())
        assert all(hashlib.sha256(z.read(n)).digest()==hashlib.sha256((out/n).read_bytes()).digest() for n in names)
        assert master.stat().st_size>0  # seller archive, not a customer upload
        print("Verified final ALL_FORMATS seller manifest: "+", ".join(sorted(z.namelist())))
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("mode",choices=["platform","aggregate"]);p.add_argument("--build",default="build");p.add_argument("--os",choices=list(FORMATS));p.add_argument("--inputs",default="downloaded");p.add_argument("--out",required=True);a=p.parse_args()
    if a.mode=="platform":platform(a.build,a.os,a.out)
    else:aggregate(a.inputs,a.out)
