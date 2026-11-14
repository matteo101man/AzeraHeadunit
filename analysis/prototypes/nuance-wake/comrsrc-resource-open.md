# Private TTS resource failure evidence

The native private worker reached RSSolo SetParamList and its installed TTSEG component at runtime 40F3644C (module base 40F30000). The component returned 80606003; RSSolo masked it to 80000003, then SpeechPAK propagated 87602003. This identifies the component return but does not yet identify a failed resource filename or establish a missing asset.

COMrsrc DataOpen RVA18E4 copies the supplied ASCII filename (r2) into owned temporary `sb`. Its prefix table RVA C248 maps DATA.FILE: to mode1, DATA.MMAP: to2, DATA.DYNMOD: to3, DATA.MEMORY: to4, DATA.MEMFILE: to5, and DATA.USER: to6. An unprefixed path uses mode2. Helper1C64 removes the recognized prefix with strcpy. Helper1C60 is exactly BX lr: it leaves r0 unchanged and performs no slash normalization.

Mode1 calls COREDLL fopen ordinal521 via stub6354/IAT E030 at1A68 with r0=the stripped path and r1=rb. Return checkpoint1A6C compares FILE against zero. NULL sets80606003 at1A74 (literal1C4C), then cleanup returns that status. Mode2 instead converts to Unicode and calls CreateFileW at1AF8; INVALID_HANDLE_VALUE gives80606004. Thus the observed raw80606003 is consistent with the DATA.FILE branch, but only a guarded runtime filename/return trace proves it is this branch.

Safe next read-only diagnostic: private stage32, helper identity magic, exact module instruction, previously verified RSSolo entry, and resolved COMrsrc module base from real imported h_HandleCheck ordinal target. Capture at18E4 r2 before copying,1A68 r0 before fopen (max256 ASCII bytes),1A6C returnedr0 FILE, and1C30 returnedsl status. Do not alter paths, status, or resource behavior. Original model stream already opened/read successfully at stage3.

Corrected internal native parameter labels: type3 language=American English; type6 voice=SamanthaSlow; type2 numeric sample frequency=22; type16 encoding=vssq5; type17 reduction=dri40s. Earlier static type6/type17 labels were reversed.


## Subsequent native filename proof

Parent's guarded private run captured successful DiskA opens for apdb and ps_us, followed by the original DATA.FILE request for `\DiskA2\ASR_DB\RealSpeakSolov4\speech\components\ps_vf_samanthaslow_dri40s_vssq5_f22.dat`. The exact stripped filename reached fopen and its postcall return was NULL. The original ps_vf header references that DiskA2 path. A hidden-file-inclusive workspace inventory has neither a ps_vf data file nor an ASR_DB tree. This proves the missing supplied voice-font bundle as the current private initialization blocker; it does not prove whether the physical headunit has the file on DiskA2.

SpeechPAK exports contain no rate setter or explicit ASR-only initializer. Empty PPL's NULL prompts branch9FF4→A208 skips both rate setterA168 and TTS getterA1B0; nonNULL prompts reach both unconditionally. Engine constructor8C88 initializes output rate0; output constructor279B0 rejects0 before its supplied Open callback. Passing NULL output callbacks only zeroes callback entries at8D20..8D44 and does not establish an ASR-only mode. No internal vtable call, engine-field mutation, fake resource or bypass status has been implemented.
