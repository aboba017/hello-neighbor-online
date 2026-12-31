"""Build the offline Android mod installer. Requires a local signed build."""
from pathlib import Path
import tempfile, zipfile, struct, os, sys
from build import src, dist, expected, raw_start, sdk, bt, jdk, android, run, hashfile

# No original entry payload may be stored in a public release.
new_entries={"AndroidManifest.xml","classes3.dex","lib/arm64-v8a/libhncoop.so",
             "META-INF/MANIFEST.MF","META-INF/HNLAN.RSA","META-INF/HNLAN.SF"}

def recipe(target,destination):
    if hashfile(src)!=expected:raise ValueError("Unexpected base APK")
    result=hashfile(target)
    with zipfile.ZipFile(src) as orig,zipfile.ZipFile(target) as apk,destination.open("wb") as out:
        out.write(struct.pack(">III",0x484e5001,src.stat().st_size,target.stat().st_size))
        out.write(bytes.fromhex(expected+result))
        pos=base=0
        def literal(end):
            nonlocal pos
            if end==pos:return
            if end<pos or end-pos>512*1024:raise ValueError("Unexpected payload size")
            apk.fp.seek(pos)
            out.write(struct.pack(">i",pos-end));out.write(apk.fp.read(end-pos));pos=end
        for info in sorted(apk.infolist(),key=lambda i:i.header_offset):
            if info.filename in new_entries or not info.compress_size:continue
            ref=orig.getinfo(info.filename)
            if (info.compress_size,info.CRC,info.compress_type)!=(ref.compress_size,ref.CRC,ref.compress_type):
                raise ValueError("Build with raw entry preservation enabled")
            offset=raw_start(orig.fp,ref)
            if offset<base:raise ValueError("Not a streaming recipe")
            literal(raw_start(apk.fp,info))
            out.write(struct.pack(">ii",info.compress_size,offset))
            pos+=info.compress_size;base=offset+info.compress_size
        literal(target.stat().st_size)
        out.write(bytes(4))
    if destination.stat().st_size>512*1024:raise ValueError("Unexpected recipe size")
    print("Reconstructed game SHA-256",result,flush=True)

def package(version,target,folder):
    rev={"0.1":1,"0.2":2,"0.3":3,"0.4":4}[version]
    folder.mkdir(exist_ok=True,parents=True)
    release=folder/("HelloNeighbor-LAN-"+version+".apk")
    with tempfile.TemporaryDirectory(dir=sdk) as temp:
        t=Path(temp)
        assets=t/"assets";assets.mkdir()
        plan=assets/"recipe.hnp"
        recipe(target,plan)
        classes=t/"classes";classes.mkdir()
        run(jdk/"javac.exe","-encoding","UTF-8","--release","8","-cp",android,"-d",classes,
            *Path("installer/src").glob("*.java"),"tests/RecipeTest.java")
        run(jdk/"java.exe","-cp",classes,"RecipeTest",plan,src)
        with zipfile.ZipFile(t/"patch.jar","w") as jar:
            for file in (classes/"lan/installer").glob("*.class"):jar.write(file,file.relative_to(classes).as_posix())
        run(jdk/"java.exe","-cp",bt/"lib/d8.jar","com.android.tools.r8.D8","--release","--min-api","26",
            "--lib",android,"--output",t,t/"patch.jar")
        run(bt/"aapt2.exe","compile","--dir","installer/res","-o",t/"res.zip")
        run(bt/"aapt2.exe","link","-o",t/"app.apk","-I",android,"--manifest","installer/AndroidManifest.xml",
            "-A",assets,"--version-name",version,"--version-code",rev,t/"res.zip")
        with zipfile.ZipFile(t/"app.apk","a") as apk:apk.write(t/"classes.dex","classes.dex",zipfile.ZIP_DEFLATED)
        run(bt/"zipalign.exe","-f","4",t/"app.apk",t/"aligned.apk")
        signer=[jdk/"java.exe","-jar",bt/"lib/apksigner.jar"]
        keys=sdk/"local-signing"
        run(*signer,"sign","--ks",keys/"lan648.p12","--ks-pass","file:"+str(keys/"lan648.txt"),"--ks-key-alias","hnlan",
            "--v4-signing-enabled","false","--out",t/"signed.apk",t/"aligned.apk")
        run(*signer,"verify","--verbose",t/"signed.apk")
        run(bt/"zipalign.exe","-c","4",t/"signed.apk")
        with zipfile.ZipFile(t/"signed.apk") as apk:
            if apk.read("assets/recipe.hnp")!=plan.read_bytes() or apk.testzip():raise ValueError("Damaged package")
        os.replace(t/"signed.apk",release)
    print(release,release.stat().st_size,hashfile(release),flush=True)

if __name__=="__main__":
    package(sys.argv[1],Path(sys.argv[2]) if len(sys.argv)>2 else dist,Path("dist/releases"))
