"""Build the marker-gated microphone probe separately from deployment output."""
from pathlib import Path
import hashlib,json,re,sys
HERE=Path(__file__).resolve().parent
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
normal=HERE.parent/'GMarket-replacement-v1-candidate/GMarket.exe';before=digest(normal)
builder=HERE/'build.py';code=builder.read_text()
code=re.sub(r'^source=SRC/.*$',"source=SRC/'private/microphone-test.c'",code,flags=re.M)
code=re.sub(r'^BUILD=.*$',"BUILD=SRC/'build/microphone-native'; BUILD.mkdir(parents=True,exist_ok=True)",code,flags=re.M)
code=re.sub(r'^OUT=.*$',"OUT=BUILD",code,flags=re.M)
sys.argv=[str(builder)]
exec(compile(code,str(builder),'exec'),{'__file__':str(builder),'__name__':'__main__'})
assert digest(normal)==before
out=HERE/'build/microphone-native/build-validation.json';report=json.loads(out.read_text())
report.update(privateFixture=True,normalApplicationUnchanged=True,normalApplicationSHA256=before,
 producerSHA256=digest(Path(__file__)),builderSHA256=digest(builder))
out.write_text(json.dumps(report,indent=2)+'\n')
