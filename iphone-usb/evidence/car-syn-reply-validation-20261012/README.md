# Incoming mux magic correction (2026-10-12)

All four archived car SYN replies contain 0xFACEFACE, with matching ports, sequence 0, acknowledgement 1, SYN-ACK flags and a nonzero window. They were received as complete 36-byte reads in 0-14 ms with no USB errors. The driver rejected them because its receive parser allowed only 0xFEEDFACE.

The receive parser and reset/refusal detector now accept both 0xFACEFACE (measured phone replies) and 0xFEEDFACE (previous fixtures). The outgoing mux header remains 0xFEEDFACE. Packet lengths, TCP header size, ports, flags, sequence and acknowledgement validation remain in force. Unknown magic values remain rejected.

Core tests verify the exact captured reply, acknowledgement/port rejection, unknown magic rejection, reset recognition, and connected payloads with the observed magic. Actual compiled ARM replay tests feed all four car SYN replies, verify host ACK with sequence/acknowledgement 1/1, then verify an emitted QueryType request against a simulated phone. The test peer's QueryType response is simulated; these tests do not establish live HostID acceptance or TLS.

122 ARM cases and the native core suite passed. Numbered transfer/mirror archives and precise connection diagnostics remain enabled. The updated three binaries have been staged and verified byte-for-byte on E:\IPhoneLab. Original logs and previous payload are saved in iphone-usb/evidence/car-syn-reply-validation-20261012.

Disconnect the phone and reboot the head unit before replacing the pinned DLL. Copy the three binaries from E:\IPhoneLab to \DiskA3\IPhoneLab, keeping the existing mode 4 and pairing files. Launch the internal diagnostic and connect the unlocked phone. After the result, reinsert the flash drive for export. The next expected evidence is a host ACK following the SYN-ACK, QueryType, then StartSession and its result. Save reports even if the next stage fails.
