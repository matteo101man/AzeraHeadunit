"""Exhaustively check production panel hit testing, including dead space."""
from pathlib import Path
import hashlib, json, subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
build = HERE / 'build/touch-layout-tests'
build.mkdir(parents=True, exist_ok=True)
source = build / 'test.c'
source.write_text(r'''
#include "../../ui/touch-layout.h"
int main(void){
 int x,y,i,nav,src;
 for(y=-16;y<496;y++)for(x=-16;x<816;x++){
  nav=src=-1;
  for(i=0;i<5;i++)if(x>=24+152*i&&x<168+152*i&&y>=424&&y<472)nav=i;
  for(i=0;i<8;i++)if(x>=125+380*(i%2)&&x<285+380*(i%2)&&y>=74+82*(i/2)&&y<144+82*(i/2))src=i;
  if(gm_nav_hit(x,y)!=nav)return 1;
  if(gm_source_hit(x,y)!=src)return 2;
 }
 return 0;
}
''')
exe = build / 'touch-layout.exe'
subprocess.run([str(ROOT / 'analysis/collector-tools/ziglang/zig.exe'), 'cc',
                '-O2', str(source), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
report = {'status': 'pass', 'coordinate_pairs': 832 * 512,
          'checks': 2 * 832 * 512, 'nav_target': [144, 48],
          'horizontal_margins': [24, 24],
          'scope': 'Production C hit testing on host; physical touchscreen accuracy unverified',
          'sha256': hashlib.sha256((HERE / 'ui/touch-layout.h').read_bytes()).hexdigest()}
(build / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report))
