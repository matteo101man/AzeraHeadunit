# Experimental explicit PCM route in v8

The previous car log reported successful PlaySound submission without audible output. Recovered factory TTS code provides a different concrete output path: HGAVoiceHandler0x4113C..0x41150 calls `lhs_audiooutOpen` with device1 and sample rate0x55F0 (22000Hz); audioout.dll preserves that explicit device into waveOutOpen. Its format is mono16-bit PCM. Default mapper selection is not equivalent evidence of that physical route.

Factory route control is explicit: HGAVoiceHandler0x31340..0x3136C submits START envelope `D0 02 FD 02`;0x31820..0x3184C submits END `D0 02 FD 03`. UComH delivers native protocol bytes via WM_COPYDATA with dwData0/cbData/packet pointer. Incoming D0 function12 acknowledges START; function13 acknowledges END. UComH destination0x70 is Media, proven by HGAMedia registration0x224D0..0x224FC. Consequently an existing nonconsuming Media observer can inspect the acknowledgements without altering base-handle registrations, draining queues, or replacing a foreign owner.

`source-v8/earcon.c` calls the existing loaded LibComm sender with deviceD0/functionFD/one-byte2 or3, matching the established frame. It dynamically resolves CE multimedia APIs, queries device1 capabilities, and uses WAVE_FORMAT_QUERY before any route request. Microsoft's [Windows CE waveOutOpen documentation](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa452455(v=msdn.10)) confirms that query mode checks format support without opening the device, and CALLBACK_NULL uses no callback target. It copies at most22000 samples of supplied mono16 PCM into its own persistent buffer. Rapid subsequent clicks cannot overwrite a buffer held by the driver.

Conservative readiness is required. Initial navigation ownership is unknown, so no START is submitted until a real OEM END notification establishes an idle route. An observed external START holds earcons. Recognition guard `lSoundGetVUIStatus` is object+0x54, set to1 by FD/FE payload4 and0 by payload5. Call guard `ITMUGetIsBTCall` is LibTMU object+0xBC. Both readiness flags must be1: `lSoundGetBasicStatusReceived` and `lTMUGetReceiveBasicStatus` (TMU object+0x2C). Missing, unknown, or busy caches suppress the optional clip. These flags are latched received-state indications, not a universal freshness guarantee.

After submitting START, the module waits for its observed START acknowledgement before opening/preparing/writing explicit device1 PCM. WAVE_DONE, playback error, timeout, a newly busy voice/call cache, or closing the app terminates playback and submits END only after ACK-derived ownership. Reset/unprepare/close complete local cleanup. A failed waveOutClose retains its handle and disables future buffer reuse until cleanup succeeds. A closed app with START still pending keeps that state: a late START acknowledgement immediately submits END without playing. The observer and its update calls must therefore continue after the app window closes.

ACKs carry no request identifier. A simultaneous external navigation request cannot be distinguished from this request by observing ACK alone. The conservative idle/history and voice/call guards reduce overlap but do not establish a globally exclusive reservation. START timeout causes unknown ownership and does not send a speculative END against a possibly foreign route. A late request that survives beyond timeout, or unloading the DLL while START remains unacknowledged, cannot be guaranteed cleaned up by this observer. This is an experimental integration requiring a physical retest, not proof of audible output or complete arbitration with every factory prompt.

Interfaces:

```c
earcon_init();
earcon_request(const short *pcm, U32 frames); /* copies mono16/22000Hz */
earcon_observe(U32 message, U32 lParam);       /* reads WM_COPYDATA; consumes nothing */
earcon_update(U32 now);
earcon_close();
```

Parent integration must observe before the existing MatM early return and update both from the app timer and continued OEM message observation. `validate-earcon-v8.py` executes the actual module as ARMv4T with explicit API/device and native protocol fixtures. All23 cases pass in `v8-earcon-validation.json`; physical device testing is marked false.
