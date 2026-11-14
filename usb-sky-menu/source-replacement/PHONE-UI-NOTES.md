# Standalone Phone UI reuse

The standalone app now routes its Phone hub and Bluetooth source tile into the existing recovered Music, Phones, Calls and Contacts client in `ui/scene.c`. This reuses the existing typed owner protocol, bounded dial payload, saved-history reader and call/contact controls. The bottom navigation remains available. It does not start a Bluetooth backend.

`gm_ui_bt_control_ready()` is deliberately false in the standalone build. A window named `AzeraBtOwnerBridge1`, including a legacy or unmanaged endpoint advertising connected/idle/incoming/active states, cannot grant control authority. Playback, source requests, pairing-management and all call mutations remain blocked with an uninitialized-service message. Draft keypad editing is available without placing a call. Held-call switching is explicitly unsupported. Read-only owner state and saved history are distinct from a working phone connection.

The general factory-window lookup guard remains unchanged. `bluetooth_owner_find()` resolves CE `FindWindowW` for the fixed typed owner class/title only. This narrow lookup fixes the earlier accidental application of the factory-window guard to the read-only typed endpoint; it does not bypass the control capability guard.

Owner IPC and saved-file jobs have explicit shutdown/drain behavior. Closing prevents new jobs and retains each handle until GetExitCodeThread reports termination, a zero-time WaitForSingleObject succeeds, and CloseHandle succeeds. Failed exit queries, pending waits and failed handle closes keep the worker undrained. Both window close and the collector's post-message-loop path drain jobs before runtime teardown. No thread is terminated and no pending payload is discarded.

## ARM validation

Run `python usb-sky-menu/source-replacement/validate-phone-ui.py` from the workspace. It compiles the unchanged collector translation unit separately at O0 into `build/phone-ui-tests`; production executables and build reports are untouched. The candidate report is `phone-ui-arm-validation.json`.

Eight test groups execute actual ARM page routing, drawing, keypad/touch handlers, typed read workers, mutation guards and both worker join paths. They cover all four hub routes, the source route, draft/delete without IPC, unmanaged endpoint call/music controls, idle/incoming/active/held states, invalid selected slot/count, timeout, 3000ms read freshness, failed thread resolution/creation and exit/wait/close faults. The report pins every included production source, its producer and the separately compiled ELF. These are CE boundary fixtures; the reported count is groups, not an inflated count of individual assertions.

The native probe/runner and report are a separate root-owned acceptance layer. No native run was performed by this validator. Native endpoint state, real CE thread close behavior, inspected screen captures and source/executable pins must pass independently before packaging. A passing absent/unmanaged-backend test still cannot prove pairing, contacts sync, audio routing or physical calling.

## Controls and remaining integration

Phone hub centres: Pair/saved `(200,108)`, Music `(585,108)`, Contacts `(200,190)`, Calls `(585,190)`. Music/Phones/Calls/Details tabs are at y142. Keypad columns x270/352/434 and rows y244/282/320/358. Call `(560,244)`, Answer `(710,244)`, Hangup `(560,282)`, Contacts `(710,282)`, Mic `(560,320)`, Transfer `(710,320)`, Delete `(560,358)`, plus `(710,358)`. Footer navigation occupies y424..449.

The next backend integration must supply explicit managed standalone authority, actual single-owner transport and fresh original-derived state before enabling mutations. Existing owner guards remain in force; merely discovering an endpoint is insufficient. Backend startup, original coordinator/MCU forwarding, call audio and phonebook synchronisation remain outstanding. Global feature readiness, startup takeover and physical readiness remain false.
