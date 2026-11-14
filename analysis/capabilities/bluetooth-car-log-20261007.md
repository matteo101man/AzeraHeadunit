# Returned Bluetooth diagnostics

Read root USB `E:\\Azera-menu-runtime-00000001.txt` and nine exact760-byte `Azera-bt-*-paired.bin` files. No USB writes or removals performed.

The log contains **zero** `BT source request` entries and16 `Bluetooth module unavailable; request not sent.` entries. It therefore does not demonstrate rejection of C9/01 by MICOM: Homebrew's module guard prevented the request from being sent at all.

At303183ms, the cached factory music status changes to1 and stays1, while the independent module getter remains0. A BT press at341334ms and subsequent presses are rejected by the guard despite that affirmative music connection state. Cached authority is1 until377930ms, then6 until491047ms when it becomes0. The passive observer received no source confirmation. These authority values are retained as observed facts, not reinterpreted as Bluetooth authority32. The parent investigation owns same-process stale cache handling.

The two initial pairing snapshots have CRC32 `6BEBFF6C`. All seven later snapshots have CRC32 `03D6FF01`; saved count remains1. Only offsets13,14,15,3F,50,54,2F6 differ. Names and saved count do not change. These private persistence bytes remain uninterpreted, so the snapshots cannot establish live route or play state. Existing OEM log snapshots report missing path/file: pcom status3/error2; btNeo status3/error3.

Evidence-supported source change: eligibility now accepts original module getter1 **or** original music getter1, without changing phone state or audio authority. It still requires valid idle voice/call state, sound-basic status and controller transport. Success still requires the independently valid OEM Bluetooth authority/music pair; no local cache writes or invented acknowledgments were added. The menu enables Use Bluetooth with the same eligibility predicate.

Opening the Bluetooth menu sets the selected sidebar item3. The controller polling/highlight preservation integration is owned by the parent; selection is presentation state and cannot assert audio routing success.
