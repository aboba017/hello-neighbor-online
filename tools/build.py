"""Rebuild only the submitted Android 648 release, preserving the two original dexes and UE assets."""
from pathlib import Path
import os, subprocess, shutil, hashlib, zipfile, struct, secrets, sys, tempfile

root=Path(__file__).resolve().parents[1]
os.chdir(root)
sdk=Path(os.environ.get("HN_SDK",Path(os.environ["LOCALAPPDATA"])/"HNCoopSDK"))
jdk=Path(os.environ.get("JAVA_HOME","C:/Program Files/Java/jdk-17"))/"bin"
bt=sdk/"android-15"
ndk=sdk/"android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin"
android=sdk/"android-34/android.jar"
src=Path(os.environ.get("HN_BASE_APK","hello-neighbor-v2-3-55_mod.apk"))
qa="--qa" in sys.argv
dist=Path("build/Coop-qa.apk" if qa else "dist/HelloNeighbor-LAN-2.3.55-arm64.apk")
expected="75d3960fa09ce118d19810871872a20d0023cfe08da012a7f08b4b59a0044e8c"
engine="e32b24c6230256e678e62f0de55c68d1c042021622e63c5662f837c029003348"
pkg="com.tinybuildgames.helloneighbor"
app="local.hncoop.house648"
u32=lambda b,o:struct.unpack_from("<I",b,o)[0]
def put(b,o,i):struct.pack_into("<I",b,o,i)
def hashfile(p):
    with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def run(*cmd):
    subprocess.run([str(x) for x in cmd],check=True)
def manifest(data):
    head=bytearray(data[:8])
    sz=u32(data,12);header=bytearray(data[8:36])
    count,styles,flags,strings,style=struct.unpack_from("<IIIII",header,8)
    assert not (styles or flags or style)
    values=[]
    for i in range(count):
        off=8+strings+u32(data,36+4*i)
        n=struct.unpack_from("<H",data,off)[0]
        assert n<32768
        value=data[off+2:off+2+n*2].decode("utf-16-le")
        if value.startswith(pkg) and value not in (pkg+".DownloaderActivity",pkg+".OBBDownloaderService",pkg+".AlarmReceiver"):
            value=app+value[len(pkg):]
        if value=="com.epicgames.ue4.GameApplication":value="lan.App"
        values.append(value)
    assert "lan.App" in values and app in values
    label=len(values);values.append("Hello Neighbor • LAN")
    wifi=len(values);values.append("android.permission.CHANGE_WIFI_MULTICAST_STATE")
    offsets=bytearray();buf=bytearray()
    for v in values:
        v=v.encode("utf-16-le");offsets+=struct.pack("<I",len(buf))
        buf+=struct.pack("<H",len(v)//2)+v+b"\0\0"
    buf+=b"\0"*(-len(buf)%4)
    put(header,8,len(values));put(header,20,len(header)+len(offsets))
    pool=header+offsets+buf;put(pool,4,len(pool))
    pos=8+sz;nodes=bytearray();extra=None;added=False;labels=0
    while pos<len(data):
        tp,hs,n=struct.unpack_from("<HHI",data,pos)
        node=bytearray(data[pos:pos+n]);pos+=n
        if tp==0x102:
            kind=values[u32(node,20)]
            start,width,total=struct.unpack_from("<HHH",node,24)
            for i in range(total):
                k=hs+start+i*width
                name=values[u32(node,k+4)]
                val=u32(node,k+16)
                if name=="label" and kind in ("application","activity") and val==0x7f0c0028:
                    put(node,k+8,label);node[k+15]=3;put(node,k+16,label);labels+=1
                if name=="name" and kind=="uses-permission" and values[val]=="android.permission.ACCESS_WIFI_STATE":
                    extra=bytearray(node);put(extra,k+8,wifi);put(extra,k+16,wifi)
        nodes+=node
        if tp==0x103 and extra:
            assert values[u32(node,20)]=="uses-permission"
            nodes+=extra+node;extra=None;added=True
    assert labels==3 and added
    out=head+pool+nodes;put(out,4,len(out));return out

def java(tmp):
    classes=tmp/"classes";classes.mkdir()
    run(jdk/"javac.exe","-encoding","UTF-8","--release","8","-cp",android,"-d",classes,
        "tools/stubs/com/epicgames/ue4/GameApplication.java",*Path("src/lan").glob("*.java"))
    with zipfile.ZipFile(tmp/"app.jar","w") as jar:
        for file in (classes/"lan").glob("*.class"):jar.write(file,file.relative_to(classes).as_posix())
    run(jdk/"java.exe","-cp",bt/"lib/d8.jar","com.android.tools.r8.D8","--release","--min-api","26",
        "--lib",android,"--classpath",classes,"--output",tmp,tmp/"app.jar")

def native():
    run(ndk/"clang++.exe","--target=aarch64-linux-android26","-std=c++17","-O2","-shared","-fPIC","-fno-rtti",
        "-fno-exceptions","-fvisibility=hidden","-Wall","-Wextra","-static-libstdc++","-Wl,-z,max-page-size=16384",
        "-Wl,--no-undefined","-Wl,-soname,libhncoop.so","-Wl,--exclude-libs,ALL","-Wl,--strip-all",
        *(["-DHN_QA"] if qa else []),"src/ue/bridge.cpp","build/libUE4.so","-llog","-o","build/libhncoop.so")
def raw_start(fp,info):
    fp.seek(info.header_offset+26)
    name,extra=struct.unpack("<HH",fp.read(4))
    return info.header_offset+30+name+extra

def original_entry(apk,out,info):
    # Keep the original compressed payload byte for byte. The public
    # installer references ranges in the owner's APK instead of shipping them.
    dest=zipfile.ZipInfo(info.filename,info.date_time)
    for k in ("compress_type","compress_size","file_size","CRC"):
        setattr(dest,k,getattr(info,k))
    dest.header_offset=out.fp.tell()
    out.fp.write(dest.FileHeader())
    apk.fp.seek(raw_start(apk.fp,info))
    left=info.compress_size
    while left:
        b=apk.fp.read(min(left,4*1024**2))
        if not b:raise EOFError(info.filename)
        out.fp.write(b);left-=len(b)
    out.start_dir=out.fp.tell()
    out.filelist.append(dest)
    out.NameToInfo[dest.filename]=dest

def assemble(tmp,apk):
    with zipfile.ZipFile(tmp/"mod.apk","w",compression=zipfile.ZIP_DEFLATED,compresslevel=3) as out:
        for info in apk.infolist():
            f=info.filename
            if f in ("META-INF/TESTKEY.SF","META-INF/TESTKEY.RSA","META-INF/MANIFEST.MF"):continue
            if f=="AndroidManifest.xml":
                out.writestr(f,manifest(apk.read(info)));continue
            if f.startswith("assets/dexopt/"):continue # profile refers to the original APK layout
            original_entry(apk,out,info)
        out.write(tmp/"classes.dex","classes3.dex")
        out.write("build/libhncoop.so","lib/arm64-v8a/libhncoop.so")
    run(bt/"zipalign.exe","-f","-P","16","4",tmp/"mod.apk",tmp/"aligned.apk")
def sign(tmp):
    keys=sdk/"local-signing";keys.mkdir(exist_ok=True)
    ks=keys/"lan648.p12";pwd=keys/"lan648.txt"
    if not ks.exists():
        if not pwd.exists():pwd.write_text(secrets.token_urlsafe(36),encoding="ascii")
        run(jdk/"keytool.exe","-genkeypair","-storetype","PKCS12","-keystore",ks,
            "-alias","hnlan","-keyalg","RSA","-keysize","3072","-validity","10000","-storepass:file",pwd,
            "-dname","CN=Hello Neighbor LAN Local Test")
    signer=[jdk/"java.exe","-jar",bt/"lib/apksigner.jar"]
    run(*signer,"sign","--ks",ks,"--ks-pass","file:"+str(pwd),"--ks-key-alias","hnlan",
        "--v4-signing-enabled","false","--out",tmp/"signed.apk",tmp/"aligned.apk")
    run(*signer,"verify","--verbose","--print-certs",tmp/"signed.apk")
    run(bt/"zipalign.exe","-c","-P","16","4",tmp/"signed.apk")
    with zipfile.ZipFile(tmp/"signed.apk") as final,zipfile.ZipFile(src) as orig:
        for f in ("assets/main.obb.png","lib/arm64-v8a/libUE4.so","classes.dex","classes2.dex"):
            assert orig.getinfo(f).CRC==final.getinfo(f).CRC
        assert final.getinfo("assets/main.obb.png").compress_type==0
        assert final.read("classes3.dex").startswith(b"dex\n")
        assert not final.testzip()
    os.replace(tmp/"signed.apk",dist)
    digest=hashfile(dist)
    dist.with_suffix(".apk.sha256").write_text(digest+"  "+dist.name+"\n",encoding="ascii")
    print(dist,dist.stat().st_size,digest)

def build():
    Path("build").mkdir(exist_ok=True);dist.parent.mkdir(exist_ok=True)
    print("Checking source",flush=True)
    if hashfile(src)!=expected:raise RuntimeError("Unexpected APK build")
    with tempfile.TemporaryDirectory(dir=sdk) as stage,zipfile.ZipFile(src) as apk:
        tmp=Path(stage)
        so=Path("build/libUE4.so")
        if not so.exists() or hashfile(so)!=engine:so.write_bytes(apk.read("lib/arm64-v8a/libUE4.so"))
        if hashfile(so)!=engine:raise RuntimeError("Unexpected libUE4.so")
        java(tmp);native()
        print("Packing",flush=True);assemble(tmp,apk)
        print("Signing and testing",flush=True);sign(tmp)
if __name__=="__main__":build()
