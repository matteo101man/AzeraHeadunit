# SDK NAT packet execution

Run `python phone-bridge/network/test-napt-packets.py` from the workspace root.
The latest report is `napt-packet-validation.json`; every run preserves its
library, command dependencies and complete before/after packet captures under
`napt-packet-tests/`. The firmware and SDK files are not modified.

The test compiles the firmware's exact ESP-IDF `ip4_napt.c`, `def.c`,
`inet_chksum.c` and real lwIP protocol headers. The small test port supplies host
allocation, timers and interfaces. It uses `NO_SYS=1` and disables statistics;
it does not reproduce FreeRTOS scheduling or execute Xtensa instructions.

Ten test groups cover:

- UDP request/reply translation, unchanged payload and valid IP/UDP checksums.
- Unexpected remote addresses/ports do not translate into the headunit address.
- Colliding internal source ports receive different mapped ports and correct replies.
- Expired mappings do not translate later packets.
- A zero IPv4 UDP checksum stays disabled, including odd payload lengths.
- TCP SYN, SYN/ACK and data translate with valid checksums.
- TCP traffic without a known flow is rejected.
- ICMP echo/reply translates with correct checksums.
- Disabling a DOWN interface clears mappings and stops translation.
- Reusing one internal UDP endpoint replaces its previous remote destination.

The last behavior is an SDK compatibility constraint, not a multi-destination
UDP success claim. Clients that use one UDP socket for several simultaneous
remote endpoints can lose replies from a previous endpoint. No vendor patch is
applied by this test.

Python independently constructs and validates IP/transport checksums and compares
addresses, ports and payloads. The report pins all SDK headers and implementation
sources, the test port, test runner, generated library and firmware build report.
The checkpoint also checks that the tested NAT source equals the source pinned
by the firmware build.

This establishes host execution of the SDK packet translator. It does not
establish complete firmware PPP-to-Wi-Fi forwarding, fragment handling,
chained-buffer handling, sustained load, RF behavior or physical headunit
compatibility. Those remain separate acceptance requirements.
