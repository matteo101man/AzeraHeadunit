"""Compile unmodified pinned Rust packet modules with an independent crypto backend."""
from pathlib import Path
import hashlib,json,subprocess,shutil
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/audio-oracle';OUT.mkdir(parents=True,exist_ok=True)
UP=ROOT/'analysis/carplay-research/audio-reference';manifest_path=HERE/'tests/reference/audio-reference.json';manifest=json.loads(manifest_path.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={str(manifest_path.relative_to(ROOT)):sha(manifest_path)}
for n,v in manifest['files'].items():p=UP/n;assert sha(p)==v['sha256'];pins[str(p.relative_to(ROOT))]=sha(p)
stream=UP/'native/crates/livi-audio/src/stream.rs';packet_source=stream.read_bytes().split(b'\npub mod receiver {',1)[0];assert len(packet_source)<stream.stat().st_size;(OUT/'stream-packets.rs').write_bytes(packet_source)
wrapper=HERE/'tests/audio-oracle.rs';text=wrapper.read_text().replace('@STREAM@',(OUT/'stream-packets.rs').as_posix()).replace('@UPLINK@',(UP/'native/crates/livi-audio/src/uplink.rs').as_posix());(OUT/'oracle.rs').write_text(text)
(OUT/'Cargo.toml').write_text('[package]\nname="azera-audio-oracle"\nversion="0.1.0"\nedition="2024"\n[[bin]]\nname="audio-oracle"\npath="oracle.rs"\n[dependencies]\nchacha20poly1305="=0.10.1"\n')
lock=HERE/'tests/reference/audio-oracle.lock'
if lock.exists():shutil.copyfile(lock,OUT/'Cargo.lock')
for args in [['build','--release'],['test','--release']]:
 cmd=['cargo',*args,'--manifest-path',str(OUT/'Cargo.toml')]+(['--locked'] if lock.exists() else []);r=subprocess.run(cmd,capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')+'\n'+r.stdout.decode(errors='replace')
 tests=r.stdout.decode(errors='replace')
if not lock.exists():shutil.copyfile(OUT/'Cargo.lock',lock)
for p in [wrapper,Path(__file__),lock,OUT/'oracle.rs',OUT/'stream-packets.rs',OUT/'Cargo.toml']:pins[str(p.relative_to(ROOT))]=sha(p)
exe=OUT/'target/release/audio-oracle.exe';report=dict(passed=True,upstreamPacketCodeUnmodified=True,upstreamSocketModuleIncluded=False,upstreamCommit=manifest['commit'],sourceSHA256=pins,executableSHA256=sha(exe),tests=tests,scope='Unchanged Rust stream/uplink packet modules; crypto and host APIs supplied by fixture bindings. No upstream GStreamer, socket, decoder or physical device tested.')
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
