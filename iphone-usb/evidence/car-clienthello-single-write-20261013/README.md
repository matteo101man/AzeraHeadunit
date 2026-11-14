# New car attempt: single-write ClientHello, receive never completes

The current-visit manifest identifies only generation 1 as current (visit tick 148883). Generations 2–7 remaining on the flash drive are stale. The numbered and latest generation-1 mirror files match. Raw logs and decoded snapshots are preserved here.

Descriptors, configuration 3, GET_MODE 4:4:3:4, mux v2 negotiation, QueryType and StartSession succeed. The phone requires TLS. The capture proves the new send path is running: one complete 84-byte ClientHello is submitted inside one 120-byte mux write at tick 149583; CE reports all 120 bytes completed with USB error zero. The OS random-provider path therefore progressed far enough to build and send ClientHello.

The first TLS receive requests 36 bytes at tick 149585. Pending probes at 150599, 151619, 152628 and 153627 report zero bytes. The detach callback occurs at 154084, 4499 ms after that read was issued. No completed mux ACK, TCP reset, ServerHello or TLS alert is captured after ClientHello. Thus ACK-only packet handling is not exercised by this attempt.

The worker observes detach at 154133. Abort returns false with last-error zero. Cancellation is unresolved at 154635, retaining the transfer and producing USB error 0x2001. Reaping checks, including one at 182184, still report incomplete ownership. The second attach is refused with reason 6/detail 1. SET_MODE is not submitted and the saved mirror fault is 0x212b. No capture configuration or video arrives.

TLS failure detail 1 means the record-header BIO read failed. The decoder's generic `usbmux_connect.usb_error: 0x1` at core stage 104 is that TLS failure code, not the native USB error. The actual native error is 0x2001 in the transfer and cancellation diagnostics.

The real-phone PC test already completed the same TLS core with the saved pairing blob and host certificate. This attempt fails before any server TLS record is delivered to that core. The remaining investigation should examine actual mux OUT delivery/acknowledgment and CE IN transfer completion, and preserve detach timing without assuming whether removal was physical or spontaneous. A completed CE OUT transfer alone does not prove the phone accepted the mux packet. No evidence here establishes a certificate rejection or a TLS parser failure.
