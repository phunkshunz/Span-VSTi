import sys,pathlib,subprocess,plistlib
p=pathlib.Path("build")
osname=sys.argv[1]
suffix=".exe" if osname=="WIN" else ""
smoke=[x for x in p.rglob("span_format_smoke"+suffix) if x.is_file()]
assert len(smoke)==1,smoke
art=p/"Span_artefacts"/"Release"
for fmt,ext in {"VST3":".vst3","CLAP":".clap",**({"AU":".component"} if osname=="OSX" else {})}.items():
    candidates=[x for x in art.rglob("SPAN"+ext) if x.parent.name!="x86_64-win"]
    assert len(candidates)==1,(fmt,candidates)
    plugin=candidates[0]
    if osname=="OSX":
        plist=plistlib.loads((plugin/"Contents/Info.plist").read_bytes())
        binary=plugin/"Contents/MacOS"/plist["CFBundleExecutable"]
        if fmt=="AU":
            au=plist["AudioComponents"][0]
            assert au["manufacturer"]=="Phnk" and au["subtype"]=="Span" and au["name"]=="Phunkshunz Audio: SPAN"
            fmt="AU:"+au["factoryFunction"]
    elif plugin.is_dir():
        b=[x for x in plugin.rglob("SPAN.vst3" if osname=="WIN" else "SPAN.so") if x.is_file()]
        assert len(b)==1,b
        binary=b[0]
    else: binary=plugin
    subprocess.run([str(smoke[0].resolve()),fmt,str(binary.resolve())],check=True)
