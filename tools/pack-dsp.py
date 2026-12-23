import os, pathlib, shutil, subprocess, sys, zipfile, plistlib, struct
name, target, version, platform = sys.argv[1:]
root=pathlib.Path("build") / (target+"_artefacts") / "Release"
stage=pathlib.Path("packaged") / (name+"-"+platform)
stage.mkdir(parents=True,exist_ok=True)
formats={"VST3":".vst3","CLAP":".clap"}
if platform=="OSX": formats["AU"]=".component"
for folder,ext in formats.items():
    candidates=list((root/folder).glob("*"+ext))
    if len(candidates)!=1: raise RuntimeError(f"{folder}: expected exactly one plug-in, found {candidates}")
    item=candidates[0]; dest=stage/item.name
    if item.is_dir(): shutil.copytree(item,dest,symlinks=True)
    else: shutil.copy2(item,dest)
    if platform=="OSX":
        info=plistlib.loads((dest/"Contents"/"Info.plist").read_bytes())
        exe=dest/"Contents"/"MacOS"/info["CFBundleExecutable"]
        if not exe.is_file(): raise RuntimeError(f"Missing Mac plugin executable: {exe}")
        subprocess.run(["lipo",str(exe),"-verify_arch","x86_64","arm64"],check=True)
        subprocess.run(["codesign","--force","--deep","-s","-",str(dest)],check=True)
        subprocess.run(["codesign","--verify","--deep","--strict",str(dest)],check=True)
    elif platform=="LINUX":
        exe=next(dest.rglob("*.so")) if dest.is_dir() else dest
        with exe.open("rb") as f: header=f.read(20)
        if header[:5]!=b"\x7fELF\x02" or header[18:20]!=b"\x3e\x00":
            raise RuntimeError(f"Expected x86-64 ELF: {exe}")
        report=subprocess.run(["ldd","-r",str(exe.resolve())],capture_output=True,text=True)
        print(report.stdout, report.stderr)
        if report.returncode or "undefined symbol:" in report.stdout+report.stderr or "not found" in report.stdout+report.stderr:
            raise RuntimeError(f"Plugin has unresolved shared-library symbols: {exe}")
        exports=subprocess.check_output(["nm","-D","--defined-only",str(exe)],text=True)
        symbol="clap_entry" if folder=="CLAP" else "GetPluginFactory"
        if not any(x.split() and x.split()[-1]==symbol for x in exports.splitlines()):
            raise RuntimeError(f"Expected plugin API export {symbol}: {exe}")
    elif platform=="WIN":
        exe=next(dest.rglob("*.vst3")) if dest.is_dir() else dest
        with exe.open("rb") as f:
            if f.read(2)!=b"MZ": raise RuntimeError(f"Expected PE file: {exe}")
            f.seek(0x3c); pe=struct.unpack("<I",f.read(4))[0]; f.seek(pe)
            if f.read(4)!=b"PE\x00\x00" or f.read(2)!=b"\x64\x86": raise RuntimeError(f"Expected x86-64 PE: {exe}")
readme="""SV: Stäng din DAW före installation. Kopiera VST3/CLAP/AU till rätt plugin-mapp.
EN: Close your DAW before installing. Copy the plugin to the matching folder.
macOS: ~/Library/Audio/Plug-Ins/VST3, CLAP, Components
Windows: C:/Program Files/Common Files/VST3 or CLAP
Linux: ~/.vst3 or ~/.clap
Starta om / Rescan in your DAW.
"""
(stage/"INSTALL.txt").write_text(readme,encoding="utf-8")
if platform=="OSX":
    installer='''#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
for f in *.vst3 *.clap *.component; do
    [ -e "$f" ] || continue
    case "$f" in
      *.vst3) dir=VST3;;
      *.clap) dir=CLAP;;
      *.component) dir=Components;;
    esac
    mkdir -p "$HOME/Library/Audio/Plug-Ins/$dir"
    ditto "$f" "$HOME/Library/Audio/Plug-Ins/$dir/$f"
done
echo "Installed. Restart your DAW / Starta om din DAW."
'''
    p=stage/"installera.command";p.write_text(installer);p.chmod(0o755)
zipname=stage.parent/(name+"_"+platform+"_"+version+".zip")
if platform=="OSX":
    subprocess.run(["ditto","-c","-k","--keepParent",str(stage),str(zipname)],check=True)
elif platform=="LINUX":
    subprocess.run(["zip","-q","-r","-y",zipname.name,stage.name],cwd=stage.parent,check=True)
else:
    with zipfile.ZipFile(zipname,"w",zipfile.ZIP_DEFLATED) as z:
        for x in stage.rglob("*"):
            if x.is_file(): z.write(x,x.relative_to(stage.parent))
with zipfile.ZipFile(zipname) as z:
    if z.testzip() is not None: raise RuntimeError("Corrupt archive")
    for ext in formats.values():
        if not any(ext in p for p in z.namelist()): raise RuntimeError("Missing "+ext)
