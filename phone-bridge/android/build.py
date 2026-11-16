"""Build the dependency-free native Android companion with the local SDK/JDK."""
from pathlib import Path
import hashlib,json,subprocess,zipfile,time,os,sys
HERE=Path(__file__).resolve().parent
SDK=Path('D:/AzeraEmulators/sdk');JDK=Path('C:/Program Files/Microsoft/jdk-21.0.12.101-hotspot/bin')
TOOLS=SDK/'build-tools/35.0.1';ANDROID=SDK/'platforms/android-35/android.jar'
BUILD=Path('D:/AzeraEmulators/android-build');BUILD.mkdir(parents=True,exist_ok=True)
compiled=BUILD/('compile-'+str(time.time_ns()));compiled.mkdir()
classes=compiled/'classes';classes.mkdir()
dex=compiled/'dex';dex.mkdir()
sources=list((HERE/'src').rglob('*.java'))
dependencyPath=Path('D:/AzeraEmulators/lyrics-phone-deps/manifest.json')
subprocess.run([sys.executable,str(HERE/'fetch-lyrics-deps.py')],check=True,capture_output=True)
dependencies=json.loads(dependencyPath.read_text())
for p,value in dependencies['extractedSHA256'].items():assert hashlib.sha256(Path(p).read_bytes()).hexdigest()==value,p
assert hashlib.sha256(Path(dependencies['modelZip']).read_bytes()).hexdigest()=='30f26242c4eb449f948e42cb302dd7a686cb29a3423a8367f99ff41780942498'
def run(args):
    result=subprocess.run([str(a) for a in args],capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
    return result.stdout+result.stderr
assert ANDROID.is_file() and (TOOLS/'aapt2.exe').is_file(),'Finish Android SDK package installation first'
run([JDK/'javac.exe','--release','11','-classpath',os.pathsep.join(map(str,[ANDROID,*dependencies['jars']])),'-d',classes,*sources])
run([JDK/'java.exe','-cp',TOOLS/'lib/d8.jar','com.android.tools.r8.D8','--lib',ANDROID,'--min-api','26','--output',dex,*classes.rglob('*.class'),*dependencies['jars']])
unsigned=BUILD/'unsigned.apk';aligned=BUILD/'aligned.apk'
run([TOOLS/'aapt2.exe','link','-o',unsigned,'--manifest',HERE/'AndroidManifest.xml','-I',ANDROID,'--version-code','1','--version-name','0.1'])
with zipfile.ZipFile(unsigned,'a',compression=zipfile.ZIP_DEFLATED) as archive:
    for file in dex.glob('classes*.dex'):archive.write(file,file.name)
    for name,file in dependencies['libraries'].items():archive.write(file,name)
    archive.write(dependencies['modelZip'],'assets/music-model.zip',compress_type=zipfile.ZIP_STORED)
    archive.write(HERE/'THIRD-PARTY-LYRICS.md','assets/third-party-lyrics.txt')
    for file in (HERE/'licenses').glob('*.txt'):archive.write(file,'assets/licenses/'+file.name)
run([TOOLS/'zipalign.exe','-f','4',unsigned,aligned])
key=Path('D:/AzeraEmulators/keys/azera-bridge-debug.jks');key.parent.mkdir(exist_ok=True)
if not key.exists():run([JDK/'keytool.exe','-genkeypair','-noprompt','-keystore',key,'-storepass','android','-keypass','android','-alias','azera','-dname','CN=Azera Bridge Lab','-validity','3650','-keyalg','RSA','-keysize','2048'])
out=HERE/'dist';out.mkdir(exist_ok=True);apk=out/'AzeraBridgeLab.apk'
run([JDK/'java.exe','-jar',TOOLS/'lib/apksigner.jar','sign','--ks',key,'--ks-key-alias','azera','--ks-pass','pass:android','--key-pass','pass:android','--out',apk,aligned])
verification=run([JDK/'java.exe','-jar',TOOLS/'lib/apksigner.jar','verify','--verbose',apk])
report={'built':True,'apk':str(apk),'apkSHA256':hashlib.sha256(apk.read_bytes()).hexdigest(),
        'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        'sourcesSHA256':{str(p.relative_to(HERE)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources+[HERE/'AndroidManifest.xml']},
        'signatureVerification':verification,'minSdk':26,'targetSdk':35,'physicalBluetoothTested':False}
report.update(compiledOfflineDigitalMusicRecognizer=True,lyricsDependencies=dependencies['artifacts'],lyricsModelIncluded=True,microphoneUsedForLyrics=False,actualPhoneTranscriptionTested=False)
(out/'build-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='sourcesSHA256'},indent=2))
