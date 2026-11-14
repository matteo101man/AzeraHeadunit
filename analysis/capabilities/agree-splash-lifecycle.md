# Original Agree/Caution lifecycle evidence

The verified warning is the Navigation Caution screen, class `DMCONTAINER`, title `CAU_000`, owned by `HMA2Navi.exe`. This identification does not establish a separate HGAMedia boot Agree screen. The helper must leave unmatched warning variants untouched.

## Identification

The physical window/process inventory `analysis/device-results/splash-v3-car-20261007/Run00000001/report.txt` records HMA2Navi PID `0x062B0002`, CAU_000 client 800×480, and four direct `DMBUTTONEX` children with client size 179×72. Those snapshots record CAU_000 hidden, so they establish ownership/geometry, not its startup visibility. `analysis/emulator-tools/azera-navigation-controller-agree-screen.png` shows the original visible Caution screen: English, Français, Español and Agree. Agree is the rightmost button around screen point (704,430). Inventory does not contain child screen rectangles; the helper must identify a unique direct child at runtime using its actual rectangle, parent and PID, rather than assuming enumeration order or child title (all four have title `1`).

Literal scans of the original HGAMedia.exe and HGAMedia_lit.gcf found none of IDC_SHOT_HMIAGREE, Agree, AGREE, CAU_000, Caution or Disclaimer in ASCII/UTF-16LE. Original HMA2Navi.exe contains CAU_000 (UTF-16LE file offset 0x2112FA) and AGREE (ASCII offset 0x1F906E). Absence of these literals is not proof that every warning originates in Navigation; external/encoded resources can differ.

## Exact normal action

Original Navigation constructor 0x1F5648 initializes the static message table at 0x232760. Its Agree entry is message 0x111, notification 0x41F, item ID 5, callback 0x6FBB8. IDs 4, 3, 2 invoke language callbacks 0x7023C, 0x70228, 0x70214. ID 2 is not Agree.

HMI.dll dispatch 0x10006080 routes command messages to the base handler 0x100062E4. Its table lookup 0x10005D0C takes message from r2, item ID from wParam/r3, and notification from lParam/stack argument. The native notification is therefore `WM_COMMAND(0x111), wParam=5, lParam=0x41F`. Packing the notification into wParam, BN_CLICKED 0, and BM_CLICK are not this contract.

Acceptance callback 0x6FBB8 first checks Caution object+0x28 (visible state). A hidden screen returns without action. A visible screen calls 0x1C034(context,0,1), 0x1F82C(context,200), and the original handoff functions 0x1AECC/0x1B2F0. It returns zero even when accepted, so command return values do not prove successful handoff. The caller must observe CAU_000 becoming invisible and release its own overlay.

## Preserve original readiness

Direct parent WM_COMMAND bypasses the actual button disabled gate. Caution timer 0x700CC uses timer 0x273D at 500 ms, checks VoiceHandlerClass readiness and a 60-tick fallback, then modifies the native controls via 0x6FCFC/0x6FE60. Public IsWindowEnabled alone cannot prove readiness because the skinned button also has a private disabled flag.

Original ewclass.dll registers DMBUTTONEX at 0x1000358C with WndProc 0x10002E64. The WM_LBUTTONDOWN branch (0x10003024 onward) checks WS_VISIBLE, WS_DISABLED and private flags bit 1 before issuing the original notification. At 0x100030DC–0x100030F8 it gets the actual parent and private item ID, then sends the exact native WM_COMMAND. Private item ID storage does not prove GetDlgItem(5)/GetDlgCtrlID support.

The integration contract is normal mouse down/up on the validated real Agree child: down message 0x201, wParam 1, button-local center; up message 0x202, wParam 0, same center. For 179×72, center is (89,36). Runtime rectangle matching the known Agree point and exact direct parent/PID are required. This preserves OEM readiness without reading or writing remote private fields. No parent command is needed.

## Show/hide and fail-open contract

Original show routine 0x70258 only enters when object+0x28 is zero, prepares controls, and sets the visible flag at 0x70344. Hide 0x6FC08 clears the flag and performs the original Caution hide operation. Do not hide, destroy, minimize or patch the actual OEM screen as part of the splash: its normal action depends on its own visible state. Cover it using only the helper-owned overlay. Revalidate original target/process/foreground and real child before attempting normal acceptance; unexpected foreground, camera/another page, missing controls, failed helper setup or timeout must remove only the helper overlay and allow OEM startup to continue. A four-second animation is not proof that the button is already enabled.

## Validation

`agree-splash-validate.py` executes original ARM instructions from HMA2Navi.exe, HMI.dll and ewclass.dll in isolated Unicorn memory, with OS/context endpoints instrumented. `agree-splash-arm-validation.json` records original SHA-256 values and 10 passing cases: native initialized table/accept route; hidden-screen refusal; rejection of packed notification, BN_CLICKED, wrong ID and wrong notification; real button enabled dispatch; public-disabled, private-disabled and hidden button suppression. No originals were changed.

These tests establish original handler contracts and readiness behavior. They do not establish delivery from the new helper into a live CE process, physical-car acceptance, or that this Navigation warning covers every boot warning variant. Parent owns the native integration run and helper worker owns implementation.
