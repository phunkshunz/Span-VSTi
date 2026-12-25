#!/usr/bin/env python3
"""SPAN final format split; only repack verified native binaries, never patch them."""
import copy, hashlib, io, json, os, pathlib, plistlib, re, stat, sys, zipfile
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.utils import ImageReader
from reportlab.pdfgen import canvas
from PIL import Image

VERSION = "2.2.1"
NAME = "SPAN"
VENDOR = "Phunkshunz Audio"
IN = pathlib.Path("downloaded")
OUT = pathlib.Path("final")
OUT.mkdir(exist_ok=True)
PANEL = pathlib.Path("panel/SPAN-native-EN-960x600.png")
LOGO = pathlib.Path("logo.png")
assert PANEL.is_file() and LOGO.is_file(), "Missing genuine panel or official brand logo"
Image.open(PANEL).verify()
Image.open(LOGO).verify()
FORMATS={"OSX":{"VST3":".vst3","CLAP":".clap","AU":".component"},
         "WIN":{"VST3":".vst3","CLAP":".clap"},
         "LINUX":{"VST3":".vst3","CLAP":".clap"}}
EXPECTED_CIDS = {"ABCDEF019182FAEB50686E6B5370616E", "ABCDEF011234ABCD50686E6B5370616E", "ABCDEF01C0DEF00D50686E6B5370616E"}
sha=lambda b:hashlib.sha256(b).hexdigest()
summary=[]
manual_path=OUT/f"{NAME}_{VERSION}_USER_MANUAL.pdf"

def wrap(c, text, x, y, w=480, size=10.4, leading=15.5):
    c.setFont("Helvetica",size); c.setFillColor(colors.HexColor("#2b3234"))
    for paragraph in text.split("\n"):
        line=""
        for word in paragraph.split():
            test=(line+" "+word).strip()
            if line and c.stringWidth(test,"Helvetica",size)>w:
                c.drawString(x,y,line);y-=leading;line=word
            else:line=test
        if line:c.drawString(x,y,line);y-=leading
        y-=5
    return y
def head(c, n, title, kicker="MASKINHALLEN  /  GROOVE INSTRUMENT"):
    w,h=A4
    c.setFillColor(colors.HexColor("#f8f6f0"));c.rect(0,0,w,h,stroke=0,fill=1)
    c.drawImage(str(LOGO),40,h-103,width=160,height=50,mask="auto",preserveAspectRatio=True)
    c.setFillColor(colors.HexColor("#c87931"));c.rect(40,h-122,w-80,3,stroke=0,fill=1)
    c.setFont("Helvetica-Bold",9);c.setFillColor(colors.HexColor("#596060"));c.drawString(40,h-148,kicker)
    c.setFont("Helvetica-Bold",28);c.setFillColor(colors.HexColor("#252b2d"));c.drawString(40,h-181,title)
    c.setFont("Helvetica",9);c.setFillColor(colors.HexColor("#596060"));c.drawString(40,26,f"SPÅN {VERSION}  |  {VENDOR}   •   phunkshunzaudio.se");c.drawRightString(w-40,26,str(n))
    return h-220
def sec(c,y,title,body):
    c.setFillColor(colors.HexColor("#a45d27"));c.setFont("Helvetica-Bold",13);c.drawString(40,y,title)
    return wrap(c,body,40,y-19)-10
c=canvas.Canvas(str(manual_path),pagesize=A4)
c.setTitle(f"SPÅN {VERSION} — English user manual")
c.setAuthor(VENDOR)
y=head(c,1,"SPÅN — Quick start")
y=sec(c,y,"An evolving groove instrument","SPÅN creates gradually changing techno grooves from eight role-based lanes: kick, bass, click, tick, voice, tone, air and ghost. Groove DNA, polymeters and controlled mutation let layers drift in and out. GULD captures the actual stereo output for export.")
y=sec(c,y,"1  Install and activate","Choose the ZIP for your OS and format. Extract the complete folder, close your DAW, then run its installer or copy the named plug-in into the matching folder in README.txt. Mac: Intel and Apple Silicon, macOS 11 or later; ad-hoc signed, not notarized. Windows/Linux: x64. Insert SPAN on an instrument track and activate it with an existing valid key if requested.")
y=sec(c,y,"2  Start the host transport","Choose a factory category and preset. Keep the kick as your anchor; adjust SWING and ARC to shape the groove. Choose a key or scale for bass and tone.")
y=sec(c,y,"3  Make controlled variations","Freeze lanes you like. Use NEXT for a related idea, or targeted dice for a scoped change. BACK traverses recent pattern history; UNDO restores captured parameter and pattern state.")
y=sec(c,y,"4  Capture useful moments","Load your own audio files or folder into the role-based sample bins; choose a source/chop mode. Mark a useful passage in GULD, select a range and export WAV or MIDI.")
assert y>45
c.showPage()
y=head(c,2,"The working panel")
im=Image.open(PANEL);iw,ih=im.size
w=515;hh=min(w*ih/iw,315);w=hh*iw/ih
c.drawImage(str(PANEL),(A4[0]-w)/2,y-hh,width=w,height=hh,mask="auto");y-=hh+20
c.setFillColor(colors.HexColor("#596060"));c.setFont("Helvetica-Oblique",9);c.drawString(40,y,"Actual native editor render, English mode, version "+VERSION+".")
y-=30
y=sec(c,y,"Eight lanes","KICK controls level, tone, length and click. BASS adds drift, density and colour. CLICK, TICK, VOICE, TONE, AIR and GHOST provide further sources and variation. Click a lane name for its workshop: step count, pitch, length, reverse, pan/spread, age and sample assignment where applicable.")
y=sec(c,y,"Groove and arrangement","DNA selects a groove profile; OWN extracts groove from an imported drum loop. SWING scales timing and velocity feel; ARC provides a longer energy curve. GLIDE shapes bass movement; SKIVA adds wow, BAND tape colour, and OUT sets output.")
assert y>45
c.showPage()
y=head(c,3,"Sources and performance")
y=sec(c,y,"Sampling and Radio","LOAD SOUND imports supported audio files or folders; FACTORY restores factory material. Bin counts show available slices and each waveform previews its first slice. RADIO chooses another source at the selected musical interval and CHOP selects how the source is sliced.")
y=sec(c,y,"Ghost and sidechain","GHOST can draw from SPÅN, Ventil/Slingan or the sidechain. ANSWER makes room for sidechain activity; EAT distributes some source material into other bins. MIDI PLAY uses MIDI notes 36–43 to trigger eight lanes; notes 48 upwards play TONE. With MIDI PLAY off, held notes can set the key.")
y=sec(c,y,"GULD history","GULD records stereo output in floating-point sample storage. The existing WAV exporter writes 24-bit files. Select an interval and export WAV or MIDI; MIDI exports lane events, not audio. Bookmarks recall a stored roll; they are not full parameter undo or audio playback. History is temporary and RAM-bound, so export useful moments before restarting.")
y=sec(c,y,"Presets and banks","Use category and previous/next arrows. SAVE/LOAD works with shareable .spanpreset files. BANK exports a named folder of presets to .spanbank. Banks store reference filenames rather than imported audio; Relink missing audio only selects exact, unambiguous local matches. A/B exchanges captured state. Global random keeps key/scale and skips frozen lanes.")
assert y>45
c.showPage()
y=head(c,4,"Workflow and help")
y=sec(c,y,"Hypnotic minimal","Choose a reduced factory groove, leave the kick anchor intact and freeze bass and tick. Use targeted dice on click or ghost and keep density moderate. Capture two or four useful bars in GULD.")
y=sec(c,y,"Found-sound textures","Load your own short percussive, vocal or texture sounds. Choose a suitable chop mode, then set RADIO to a longer interval. Use gentle ARC and odd lane lengths; capture useful moments rather than forcing every mutation into the arrangement.")
y=sec(c,y,"If sound is unexpected","Check activation, DAW transport, lane levels, MUTE and OUT. If a sample is missing, verify its original path and allow chopping to finish. If Ventil is not detected, check the selected channel and that Ventil is active; sidechain routing must be enabled in the host. GULD uses RAM; shorter history reduces memory use.")
y=sec(c,y,"Safe installation and compatibility","Version 2.2.1 retains the prior approved DSP implementation and identities and updates the on-screen version. The full edition retains its separate existing licence. Do not disable operating-system security globally. Installers back up existing same-format plug-ins. Native build, packaging and DSP-regression checks are not a physical DAW listening verdict. Keep a backup before updating a project.")
assert y>45
c.showPage();c.save()

def installer(osname,plug,ext,fmt):
    if osname=="OSX":
        sub={"VST3":"VST3","CLAP":"CLAP","AU":"Components"}[fmt]
        script=f'''#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
src="{plug}"
[ -d "$src" ] || {{ echo "Missing $src"; exit 1; }}
dest="$HOME/Library/Audio/Plug-Ins/{sub}"
backup="$HOME/Library/Application Support/Phunkshunz Audio/Plugin Backups/SPAN-$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$dest"
temp="$(mktemp -d "$dest/.SPAN-install.XXXXXX")"
trap 'rm -rf "$temp"' EXIT
ditto "$src" "$temp/$src"
codesign --verify --deep --strict "$temp/$src"
if [ -e "$dest/$src" ]; then
  mkdir -p "$backup"
  mv "$dest/$src" "$backup/$src"
fi
if ! mv "$temp/$src" "$dest/$src"; then
  [ ! -e "$backup/$src" ] || mv "$backup/$src" "$dest/$src"
  exit 1
fi
echo "Installed $dest/$src. Rescan in the DAW."
'''
        return "installera.command",script,0o100755
    if osname=="LINUX":
        sub={"VST3":".vst3","CLAP":".clap"}[fmt]
        script=f'''#!/bin/sh
set -eu
cd "$(dirname "$0")"
src="{plug}"
[ -e "$src" ] || {{ echo "Missing $src"; exit 1; }}
dest="$HOME/{sub}"
backup="$HOME/.local/share/Phunkshunz Audio/Plugin Backups/SPAN-$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$dest"
temp="$(mktemp -d "$dest/.SPAN-install.XXXXXX")"
trap 'rm -rf "$temp"' EXIT HUP INT TERM
cp -a "$src" "$temp/$src"
if [ -e "$dest/$src" ]; then
  mkdir -p "$backup"
  mv "$dest/$src" "$backup/$src"
fi
if ! mv "$temp/$src" "$dest/$src"; then
  [ ! -e "$backup/$src" ] || mv "$backup/$src" "$dest/$src"
  exit 1
fi
printf '%s\\n' "Installed $dest/$src. Rescan in the DAW."
'''
        return "installera.sh",script,0o100755
    sub={"VST3":"VST3","CLAP":"CLAP"}[fmt]
    script=f'''@echo off
setlocal
cd /d "%~dp0"
set "src={plug}"
set "dest=%CommonProgramFiles%\\{sub}"
set "backup=%LOCALAPPDATA%\\Phunkshunz Audio\\Plugin Backups\\SPAN-%RANDOM%-%RANDOM%"
set "stage=%dest%\\.SPAN-install-%RANDOM%-%RANDOM%"
if not exist "%src%" goto fail
if not exist "%dest%" mkdir "%dest%" || goto fail
mkdir "%stage%" || goto fail
if exist "%src%\\" (
  robocopy "%src%" "%stage%\\%src%" /E /COPY:DAT /R:1 /W:1 >nul
  if errorlevel 8 goto fail
) else (
  copy /Y "%src%" "%stage%\\%src%" >nul || goto fail
)
if exist "%dest%\\%src%" (
  mkdir "%backup%" || goto fail
  move "%dest%\\%src%" "%backup%\\%src%" >nul || goto fail
)
move "%stage%\\%src%" "%dest%\\%src%" >nul || goto rollback
rmdir "%stage%"
echo Installed "%dest%\\%src%". Rescan in your DAW.
pause
exit /b 0
:rollback
if exist "%backup%\\%src%" move "%backup%\\%src%" "%dest%\\%src%"
:fail
echo Install failed. Close the DAW; run as administrator if the destination needs permission.
echo No existing plug-in was deliberately deleted. If present, a backup is at "%backup%".
pause
exit /b 1
'''
    return "installera.bat",script.replace("\n","\r\n"),0o100644

def info(z, name, data, mode=0o100644):
    i=zipfile.ZipInfo(name);i.create_system=3;i.external_attr=mode<<16;i.compress_type=zipfile.ZIP_DEFLATED
    z.writestr(i,data)
for osname,fmts in FORMATS.items():
    srcpath=IN/f"{NAME}_{osname}_{VERSION}.zip"
    with zipfile.ZipFile(srcpath) as source:
        assert source.testzip() is None
        roots={p.split("/")[0] for p in source.namelist()}
        assert len(roots)==1,roots
        root=roots.pop()
        for fmt,ext in fmts.items():
            plug=f"{NAME}{ext}"
            full=root+"/"+plug
            picked=[i for i in source.infolist() if i.filename==full or i.filename.startswith(full+"/")]
            assert picked, (osname,fmt)
            data=[(i,source.read(i)) for i in picked]
            if fmt=="VST3":
                module=next(d.decode("utf-8") for i,d in data if i.filename.endswith("/moduleinfo.json"))
                assert set(re.findall(r'"CID"\s*:\s*"([A-F0-9]+)"',module))==EXPECTED_CIDS
                assert set(re.findall(r'"Vendor"\s*:\s*"([^"]+)"',module))=={VENDOR}
                assert set(re.findall(r'"Version"\s*:\s*"([^"]+)"',module))=={VERSION}
            if osname=="OSX":
                plist=plistlib.loads(next(d for i,d in data if i.filename.endswith("/Info.plist")))
                assert plist["CFBundleIdentifier"]=="com.phunkshunz.span" and plist["CFBundleShortVersionString"]==VERSION
                if fmt=="AU":
                    au=plist["AudioComponents"][0]
                    assert au["manufacturer"]=="Phnk" and au["subtype"]=="Span" and au["name"]==VENDOR+": SPAN",au
                payload=next(d for i,d in data if "/Contents/MacOS/" in i.filename and not i.is_dir())
            elif fmt=="VST3":
                payload=next(d for i,d in data if i.filename.endswith(".so" if osname=="LINUX" else ".vst3") and not i.is_dir())
            else:
                payload=next(d for i,d in data if i.filename==full)
            if fmt=="CLAP":
                assert b"com.phunkshunz.span" in payload and VENDOR.encode() in payload
            folder=f"{NAME}_{osname}_{fmt}_{VERSION}"
            p=OUT/f"{folder}.zip"
            installer_name, script, mode=installer(osname,plug,ext,fmt)
            location={"OSX":"~/Library/Audio/Plug-Ins/"+{"VST3":"VST3","CLAP":"CLAP","AU":"Components"}[fmt],
                      "WIN":"C:\\Program Files\\Common Files\\"+fmt,
                      "LINUX":"~/."+fmt.lower()}[osname]
            readme=f"""{NAME} {VERSION} | {VENDOR}
{osname} / {fmt}
Close your DAW and extract the entire folder.
Run {installer_name} (Windows: administrator only if needed; macOS/Linux: terminal may be used).
Or copy only {plug} to: {location}
Restart your DAW or rescan plug-ins. Use your existing authorized license key if prompted.
Mac builds: universal Intel/Apple Silicon, macOS 11+, ad-hoc signed, not notarized.
Windows/Linux builds: x64. Install only the formats you need.
Do not globally disable operating-system security checks.
Read the included English manual. Product support: https://phunkshunzaudio.se
"""
            with zipfile.ZipFile(p,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as out:
                for i,d in data:
                    new=copy.copy(i);new.filename=folder+i.filename[len(root):]
                    out.writestr(new,d)
                info(out,f"{folder}/{installer_name}",script.encode(),mode)
                info(out,f"{folder}/README.txt",readme.encode())
                info(out,f"{folder}/SPAN_USER_MANUAL.pdf",manual_path.read_bytes())
            with zipfile.ZipFile(p) as out:
                assert out.testzip() is None
                assert {x.split("/")[0] for x in out.namelist()}=={folder}
                for i,d in data:
                    assert out.read(folder+i.filename[len(root):])==d
                assert not any(n.lower().endswith(".zip") for n in out.namelist())
            assert p.stat().st_size<=95_000_000
            summary.append({"file":p.name,"size":p.stat().st_size,"sha256":sha(p.read_bytes()),"plugin_payload_sha256":sha(payload),"source_native_zip_sha256":sha(srcpath.read_bytes()),"format":fmt,"os":osname})
assert len(summary)==7
(OUT/"QA_PACKAGE.json").write_text(json.dumps({"version":VERSION,"vendor":VENDOR,"source":"native CI artifacts from same commit","ui":"native editor snapshot","limits":"No real DAW listening or notarization claimed","verified":{"VST3_CIDs":sorted(EXPECTED_CIDS),"AU":"Phnk/Span","CLAP_ID":"com.phunkshunz.span","ZIP_CRC":True,"plugin_bytes_unchanged":True},"files":summary},indent=2))
title="SPÅN — evolving groove and sample instrument"
description="Eight role-based lanes for kick, bass, click, tick, voice, tone, air and ghost. Shape underground techno with groove DNA, polymeters, controlled drift, selective freeze and mutation. Use factory material or load your own audio into sample bins. Radio changes sources, ARC shapes long arrangements, and GULD retains live stereo output for selection, bookmarks and WAV/MIDI export. Save and exchange presets and banks; imported audio is not bundled."
web=f"""# {title}\n\n{description}\n\n## Compatibility\nmacOS universal Intel / Apple Silicon (VST3, CLAP, AU), Windows x64 (VST3, CLAP), Linux x64 (VST3, CLAP). Mac version is ad-hoc signed, not notarized. Existing valid SPÅN licence required for full version.\n\n## Version {VERSION}\nCorrect installed version displayed; approved instrument engine and identities unchanged. Native build and package validation completed; physical DAW listening remains separate.\n"""
payhip=f"""{title}\n\n{description}\n\nVersion {VERSION}\nSeven independent OS/format ZIPs. Extract the entire folder and follow its README and English manual. Existing purchase licence required. No keys are included.\nMac Intel/Apple Silicon, macOS 11+, ad-hoc signed, not notarized. Windows/Linux x64.\n"""
with zipfile.ZipFile(OUT/f"{NAME}_{VERSION}_ALL_FORMATS.zip","w",zipfile.ZIP_STORED) as allz:
    for s in summary: allz.write(OUT/s["file"],s["file"])
    allz.write(manual_path,manual_path.name)
    allz.write(OUT/"QA_PACKAGE.json","QA_PACKAGE.json")
    photos=sorted(PANEL.parent.glob("SPAN-native-*.png"))
    assert len(photos)==6
    for photo in photos:
        Image.open(photo).verify()
        allz.write(photo,"PAYHIP/"+photo.name)
        allz.write(photo,"WEBB/"+photo.name)
    allz.writestr("PAYHIP/PRODUCT_DESCRIPTION.txt",payhip.encode())
    allz.writestr("WEBB/PRODUCT_DESCRIPTION.md",web.encode())
    allz.writestr("README.txt",("Owner bundle: seven independent customer packages, English manual and PAYHIP/WEBB materials.\nNo licence keys are included. Upload individual customer ZIPs to Payhip, not the owner bundle.\n"+VERSION+"\n").encode())
    allz.write(LOGO,"WEBB/PHUNKSHUNZ_AUDIO_LOGO.png")
with zipfile.ZipFile(OUT/f"{NAME}_{VERSION}_ALL_FORMATS.zip") as allz:
    assert allz.testzip() is None
    assert len([n for n in allz.namelist() if n.endswith(".zip")])==7
print(json.dumps(summary,indent=2))
