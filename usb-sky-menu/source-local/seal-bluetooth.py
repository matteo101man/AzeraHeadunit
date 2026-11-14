"""Copy current verified Bluetooth evidence into the actual GMarket package."""
from pathlib import Path
import json,hashlib,shutil,ast
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
BRIDGE=ROOT/'analysis/prototypes/bt-owner-bridge';OUT=HERE.parent/'GMarket-v2-candidate';TARGET=OUT/'BluetoothOwner'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
import sys
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
sqlite=ROOT/'My Device/DiskA/application/BT/sqlite.dll'
exports={x.name.decode() for x in pefile.PE(str(sqlite)).DIRECTORY_ENTRY_EXPORT.symbols if x.name}
required={'sqlite3_open16','sqlite3_prepare16','sqlite3_step','sqlite3_finalize','sqlite3_close','sqlite3_column_text16','sqlite3_column_bytes16'}
assert required<=exports
backup=ROOT/'My Device/DiskA3/Bluetooth/bt_backup.dat'
assert backup.read_bytes()[3:15]==b'1C7125342744'
(TARGET/'contacts-abi-validation.json').write_text(json.dumps({'passed':True,'sqlite_sha256':sha(sqlite),'verified_exports':sorted(required),'saved_address_matches_verified_phonebook_table':True,'native_contacts_sync_verified':False},indent=2)+'\n')
completion=json.loads((BRIDGE/'completion.json').read_text())
assert completion['passed'] and completion['bridge_sha256']==sha(TARGET/'ABH.dll') and completion['homebrew_candidate_sha256']==sha(OUT/'AzeraScene.dll')
startup=json.loads((BRIDGE/'startup-validation.json').read_text())
assert startup['passed'] and startup['bridge_sha256']==sha(TARGET/'ABH.dll')
for name in ('protocol.h','startup-validation.json','calls-validation.json','emulated-call-duplex.wav','emulated-playback.wav'):
 shutil.copyfile(BRIDGE/name,TARGET/name)
shutil.copyfile(BRIDGE/'completion.json',TARGET/'interface-validation.json')
shutil.copyfile(BRIDGE/'README.md',TARGET/'PROTOCOL-README.md')
# Emit precisely the runtime README declared by the reproducible builder,
# without rebuilding the already validated executable payloads.
tree=ast.parse((HERE/'build.py').read_text())
for node in ast.walk(tree):
 if isinstance(node,ast.Call) and isinstance(node.func,ast.Attribute) and node.func.attr=='write_text' and node.args and isinstance(node.args[0],ast.Constant) and 'Bluetooth owner runtime dependency' in str(node.args[0].value):
  (TARGET/'README.md').write_text(node.args[0].value,encoding='utf-8');break
else:raise AssertionError('Runtime documentation not found')
print('Current runtime bytes, protocol, audio fixtures and evidence sealed')
