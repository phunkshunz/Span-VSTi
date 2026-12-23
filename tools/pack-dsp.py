import os, pathlib, shutil, subprocess, sys, zipfile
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
        exe=dest/"Contents"/"MacOS"/name
        if not exe.exists():
            executables=list((dest/"Contents"/"MacOS").glob("*"))
            if len(executables)!=1: raise RuntimeError("Cannot identify plugin executable")
            exe=executables[0]
        subprocess.run(["lipo","-verify_arch","x86_64","arm64",str(exe)],check=True)
        subprocess.run(["codesign","--force","--deep","-s","-",str(dest)],check=True)
        subprocess.run(["codesign","--verify","--deep","--strict",str(dest)],check=True)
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
