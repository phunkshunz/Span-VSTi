#!/usr/bin/env python3
"""Actual native VST3-only build artifact. Verify shipped metadata, lifecycle and
MIT SDK license from exact pinned dependency. No keys or release publishing."""
from pathlib import Path
import argparse,hashlib,json,re,subprocess,sys,os,zipfile,stat
ap=argparse.ArgumentParser()
ap.add_argument('--platform',required=True,choices=('OSX','WIN','LINUX'))
ap.add_argument('--build',default='build-mit');ap.add_argument('--name',required=True);ap.add_argument('--version',required=True);ap.add_argument('--word',required=True);ap.add_argument('--base',required=True)
a=ap.parse_args();build=Path(a.build).resolve();name=a.name
def hashfile(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
 return h.hexdigest()
def one(items,label):
 paths=list(items)
 if len(paths)!=1:raise RuntimeError(f'{label}: expected exactly one, got {[str(x) for x in paths]}')
 return paths[0]
bundle=one((p for p in build.rglob(name+'.vst3') if p.is_dir() and (p/'Contents').is_dir()),'actual native bundle')
raw=one(bundle.rglob('moduleinfo.json'),'actual generated moduleinfo.json');rawbytes=raw.read_bytes()
# SDK moduleinfotool has historically permitted trailing commas. Never synthesize
# metadata; parse only actual generated file with a narrowly scoped normalization.
text=rawbytes.decode('utf-8-sig')
try:m=json.loads(text)
except json.JSONDecodeError:m=json.loads(re.sub(r',\s*([}\]])',r'\1',text))
assert m.get('Name')==name and m.get('Version')==a.version and m.get('Factory Info',{}).get('Vendor')=='Phunkshunz Audio',m
word=a.word.upper().removeprefix('0X')
expected={'ABCDEF019182FAEB50686E6B'+word,'ABCDEF011234ABCD50686E6B'+word,'ABCDEF01C0DEF00D50686E6B'+word}
classes=m.get('Classes',[])
assert len(classes)==3 and {c['CID'].upper() for c in classes}==expected,classes
assert all(c.get('SDKVersion')=='VST 3.8.0' and c.get('Version')==a.version and c.get('Vendor')=='Phunkshunz Audio' for c in classes),classes
sdk=build/'_deps'/'juce-src'/'modules'/'juce_audio_processors_headless'/'format_types'/'VST3_SDK'
notice=sdk/'LICENSE.txt'
assert notice.is_file() and hashfile(notice)=='d6115b263faa1cdf8c7372d70889c833dde1cec95252e7ee93e4f7d599ec96ca'
assert 'MIT License' in notice.read_text() and 'Steinberg Media Technologies GmbH' in notice.read_text()
if a.platform=='OSX':
 binary=one((p for p in (bundle/'Contents'/'MacOS').iterdir() if p.is_file()),'Mach-O')
 arches=subprocess.check_output(['lipo','-archs',str(binary)],text=True).split()
 assert set(arches)=={'x86_64','arm64'},arches
 subprocess.run(['codesign','--force','--deep','--sign','-',str(bundle)],check=True,timeout=60)
 subprocess.run(['codesign','--verify','--deep','--strict',str(bundle)],check=True,timeout=60)
elif a.platform=='WIN':
 binary=one((p for p in (bundle/'Contents'/'x86_64-win').glob('*.vst3') if p.is_file()),'PE VST3')
else:
 binary=one((p for p in (bundle/'Contents'/'x86_64-linux').glob('*.so') if p.is_file()),'ELF VST3')
probe=one((p for p in build.rglob('PhzVst3SdkSmoke*') if p.is_file() and p.name in ('PhzVst3SdkSmoke','PhzVst3SdkSmoke.exe')),'actual native smoke executable')
# Must terminate and unload normally; never waive a timeout or nonzero exit.
subprocess.run([str(probe),str(binary)],check=True,timeout=120)
native={'product':name,'version':a.version,'platform':a.platform,'source_base':a.base,'build_commit':os.environ.get('GITHUB_SHA','local-unpublished'),'juce_pin':'e929d107f59a7d14d826236bbe66fcc4ee46fdc8','vst3_sdk':'3.8.0 MIT','sdk_notice_sha256':hashfile(notice),'moduleinfo_sha256':hashfile(raw),'native_binary_sha256':hashfile(binary),'class_ids':sorted(expected),'vendor':'Phunkshunz Audio','actual_native_smoke':'pass, finite 2048 frames and clean process exit','limits':'Licensed production binary, no unlock used; audibility, real customer keys and physical DAW listening not inferred. No AU/CLAP rebuilt.'}
dest=Path('dist-mit');dest.mkdir(exist_ok=True)
stem=f'{name}_{a.version}_{a.platform}_VST3_MIT'
outfile=dest/(stem+'.zip')
def write(z,p,arc):
 if p.is_symlink():
  i=zipfile.ZipInfo(arc);i.create_system=3;i.external_attr=(stat.S_IFLNK|0o777)<<16;z.writestr(i,os.readlink(p))
 elif p.is_dir():z.write(p,arc+'/')
 else:z.write(p,arc)
with zipfile.ZipFile(outfile,'w',zipfile.ZIP_DEFLATED) as z:
 z.write(bundle,stem+'/'+bundle.name+'/')
 for p in sorted(bundle.rglob('*')):write(z,p,stem+'/'+bundle.name+'/'+p.relative_to(bundle).as_posix())
 z.write(notice,stem+'/Steinberg_VST3_SDK_MIT.txt')
 z.writestr(stem+'/QA_MIT_VST3.json',json.dumps(native,indent=2)+'\n')
 z.writestr(stem+'/README_BUILD.txt','Native VST3-only SDK migration artifact. Retain the original product identity and licensing. Includes the copyright/permission notice from the actual MIT SDK used. JUCE is separately licensed; no customer key is included. This is not a published release or installer.\n')
with zipfile.ZipFile(outfile) as z:assert z.testzip() is None
print(outfile,hashfile(outfile))
