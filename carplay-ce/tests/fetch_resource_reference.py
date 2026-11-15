"""Fetch only the pinned MIT phone resource model and license for JVM tests."""
from pathlib import Path
import hashlib,json,urllib.request
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'analysis/carplay-research/take-reference/phone'
MANIFEST={'repository': 'jjuugk/CarPToCarL', 'commit': '88a2ff6d7e1ce21178861e68cd6f3ce7e19ef353', 'files': {'LICENSE': {'url': 'https://raw.githubusercontent.com/jjuugk/CarPToCarL/88a2ff6d7e1ce21178861e68cd6f3ce7e19ef353/LICENSE', 'sha256': 'e90a5072369904ad3f2703b1886ab1b0e6be69c526a7bcb82f55bccbb04e452e'}, 'app/src/main/java/io/github/shaonialife/carptocar/airplay/AirPlayResourceState.kt': {'url': 'https://raw.githubusercontent.com/jjuugk/CarPToCarL/88a2ff6d7e1ce21178861e68cd6f3ce7e19ef353/app/src/main/java/io/github/shaonialife/carptocar/airplay/AirPlayResourceState.kt', 'sha256': '74bf79585d8faf99305f8d1f0519a991524fc376dd834723a634cab311ca8920'}, 'app/src/test/java/io/github/shaonialife/carptocar/airplay/AirPlayResourceStateTest.kt': {'url': 'https://raw.githubusercontent.com/jjuugk/CarPToCarL/88a2ff6d7e1ce21178861e68cd6f3ce7e19ef353/app/src/test/java/io/github/shaonialife/carptocar/airplay/AirPlayResourceStateTest.kt', 'sha256': '364a4bd22d530d2f64cdf7b362acdf4efc219d429c3a6465d2a0350c8353f9b7'}}}
OUT.mkdir(parents=True,exist_ok=True)
for name,item in MANIFEST['files'].items():
 p=OUT/name
 if not p.exists() or hashlib.sha256(p.read_bytes()).hexdigest()!=item['sha256']:
  b=urllib.request.urlopen(item['url'],timeout=30).read();assert hashlib.sha256(b).hexdigest()==item['sha256'],name
  p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b)
(OUT/'manifest.json').write_text(json.dumps(MANIFEST,indent=2))
print('Pinned MIT phone resource reference matches')
