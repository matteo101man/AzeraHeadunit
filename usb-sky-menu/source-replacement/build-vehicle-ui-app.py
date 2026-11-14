"""Build a separate, marker-gated MIM UI fixture; never overwrite deployment app."""
from pathlib import Path
import hashlib,json,re,sys
HERE=Path(__file__).resolve().parent
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
normal=HERE.parent/'GMarket-replacement-v1-candidate/GMarket.exe'
before=digest(normal)
builder=HERE/'build.py'
code=builder.read_text()
code=re.sub(r'^source=SRC/.*$',"source=SRC/'private/vehicle-ui-app.c'",code,flags=re.M)
code=re.sub(r'^BUILD=.*$',"BUILD=SRC/'build/vehicle-ui-app'; BUILD.mkdir(parents=True,exist_ok=True)",code,flags=re.M)
code=re.sub(r'^OUT=.*$',"OUT=BUILD",code,flags=re.M)
sys.argv=[str(builder)]
exec(compile(code,str(builder),'exec'),{'__file__':str(builder),'__name__':'__main__'})
assert digest(normal)==before,'Deployment application changed during private build'
out=HERE/'build/vehicle-ui-app/build-validation.json'
report=json.loads(out.read_text())
report.update(privateFixture=True,transportMarkerRequired=True,normalApplicationUnchanged=True,
 normalApplicationSHA256=before,producerSHA256=digest(Path(__file__)),builderSHA256=digest(builder))
out.write_text(json.dumps(report,indent=2)+'\n')
