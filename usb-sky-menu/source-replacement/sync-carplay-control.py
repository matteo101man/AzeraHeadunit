"""Keep the tiny public CarPlay control plane identical to its core source."""
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
for name in ['app-control.h','app-control.c','screen-control.h','screen-control.c']:
 source=ROOT/'carplay-ce'/name;dest=HERE/'runtime/carplay'/name
 if '--check' in sys.argv:assert dest.read_bytes()==source.read_bytes(),name
 else:dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(source.read_bytes())
print('CarPlay control mirrors match')
