"""Use the same host/ARM runner for the production USB client state machine."""
from pathlib import Path
here=Path(__file__).resolve().parent
code=(here/'test-usb-stream.py').read_text()
code=code.replace("HERE/'tests'","HERE/'client-tests'").replace("HERE/'usb-stream-test.c'","HERE/'usb-client-test.c'")
code=code.replace('range(7)','range(11)').replace('hostCases=7,compiledARMCases=7','hostCases=11,compiledARMCases=11')
code=code.replace("files=[source,HERE/'usb-stream.h'","files=[source,HERE/'usb-client.h',HERE/'net_mailbox.h',HERE/'test-usb-stream.py',HERE/'usb-stream.h'")
code=code.replace("HERE/'usb-stream-validation.json'","HERE/'usb-client-validation.json'")
code=code.replace("scope='Portable network USB framing, duplicate/reordered/stale/corrupt packets, bounded queues, short-peek ACK pinning, ring wrap, overflow and sequence exhaustion; no physical USB, ESP scheduler or Wi-Fi RF'", "scope='Production CE USB client state machine on host and compiled ARM; C device protocol peer, lost PUT/ACK completion, duplicates, backpressure, corrupt data, reset fencing and session change during completion. USB scheduling and hardware are not exercised.'")
exec(compile(code,str(here/'client-test-runner.py'),'exec'),{'__file__':__file__})
