"""Copy exact shared protocol headers into the standalone package source tree.
The app's build checks these against their authoritative bridge sources.
"""
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
for name in ('shared/bridge_protocol.h','shared/file_transfer.h','shared/wifi_control.h','ce/mailbox.h','ce/wifi_mailbox.h','network/service-api.h'):
    source=ROOT/'phone-bridge'/name
    destination=HERE/'runtime/phone-bridge'/name
    if '--check' in sys.argv:
        assert destination.read_bytes()==source.read_bytes(), 'Stale phone wire mirror: '+name
    else:
        destination.parent.mkdir(parents=True,exist_ok=True)
        destination.write_bytes(source.read_bytes())
print('Phone protocol mirrors match authoritative bridge sources')
