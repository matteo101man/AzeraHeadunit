# Bluetooth source activation and skipped-song investigation

Read-only review of `E:/Azera-menu-runtime-00000002.txt`, current scene transport code, and original factory binaries. No OEM/cache modification, private callback invocation, app source edit or shared native emulator run.

## Returned car evidence

The app first reports music1 at t77064ms with authority1. Two source requests C9/01 at t78882 and t91876 expire without authority changing. Third request t123639 is followed by authority32/music1 at t128154 and confirmation t128160, about4.5s later. The log does not establish whether the request alone caused the third change, or whether an OEM/phone action intervened. Initial timeout length6s already exceeds the eventual confirmed transition; arbitrarily increasing it cannot establish a missing activation step.

Next requests appear at t198233, t204030 and t207160; previous at t206092. All use C9 02 52 01/00 while authority32/music1. There is no song-title/track-change acknowledgement or module response in the available capture. The text proves attempted request dispatch, not changed songs. Public module=0 remains throughout; that getter is `lSystemGetBTModlStatus` and must not be equated to btNeo's separate private readiness flag.

Only initial paired snapshot appears (t19643, before music connects), saved to DiskB, CRC F568D2E2. Both native logger copies are missing (PCom error2, btNeo error3). Thus current returned records cannot pinpoint an internal profile rejection or phone-level AVRCP failure.

## Exact original previous/next path

Original HGaPcomH `0x126EC` compares C9/function52 at `0x127F4`, routes through `0x12860` → `0x12BA8` with selector0 → `0x120F4`. Selector0 reads object+0x14, the Bluetooth receiver HWND. C9/function01 instead uses selector1 and object+8, the UComH/MICOM destination. Current Homebrew C9/52 packet and PComh target therefore have the correct direction; wrapping it or redirecting it to MICOM would change the established contract.

Original btNeo dispatcher `0x7C68C` calls readiness `0x6893C` before function52. When allowed, `0x77364` maps byte3=0 to operation5 Previous and byte3=1 to operation4 Next, calling playback `0x69770` with r1=0/r3=1.

Factory PhoneMusic control `0x2EE24` maps button0 to the same operation5, button1 to the same operation4; its call at `0x2EEC4` uses identical r1/r3. The original playback function itself emits command0x33 press **and release** pairs: Previous key4 `(4,1)` then `(4,0)`; Next key8 `(8,1)` then `(8,0)`. Homebrew must not emit an extra C9 release or invent long-press values.

## Original rejection guards

- External readiness `0x6893C` obtains type0 through original getter `0x66734` (controller+D14) and requires1; it additionally requires controller+2F94==1 and controller+2A98==0.
- Actual playback `0x69770` independently requires type1/controller+D17==1 and type0/controller+D14==1.
- Operations>=1 require at least one of the selected profile's bytes+0x41/+0x43 nonzero, as read via original profile getter `0x65480`. Both zero lead to return without a playback module command.

Music status1 is produced from D17; it does not prove the other owner-process guards. Their precise live values are absent from the public app getter snapshot. Capability bytes are observed requirements, not fully decoded named AVRCP feature flags. Reading saved persistence can reveal raw values, but cannot declare a profile currently connected or bypass the original guards.

## Executed original ARM proof

`analysis/prototypes/bt-route-proof/execute_skip_route.py` and `original-skip-route.json` execute original PComH dispatch/copy/send selection, original btNeo external dispatch, getter/readiness, profile getter, playback dispatcher and factory UI operation selection. Two original external packets reach selector0 Bluetooth HWND. Four enabled external/UI cases produce identical previous/next command33 pairs. Five rejection cases (D14=0, readiness=0, blocked=1, D17=0, both profile capabilities0) emit no playback command. Cases are explicit synthetic owner fixtures, not measurements recovered from the car. Locks, allocation, HWND delivery and final serial-command endpoint are boundary fixtures; factory UI permission helper is fixture enabled. This is software-path proof, not physical phone proof.

## Concrete safe improvements

Retain the proved C9/52 protocol. Provide immediate button illumination/request text, and log source/music/call/voice state, target HWND plus send completion/error/timeout without calling completion a song change. Dispatch through a bounded worker if the synchronous OEM call can stall the UI; do not accumulate repeat skips or replay timed-out requests. A connected A2DP stream can remain controllable only on the phone if native remote-control/profile readiness is unavailable.

For the next comparison, mark an OEM PhoneMusic Previous/Next action in the same connected session. If native buttons also fail, receiver/profile/phone readiness remains the likely boundary. If native buttons work while identical C9/52 does not, inspect actual PComH Bluetooth receiver registration/live gate values through already supported diagnostics; no private owner-pointer calls or writes are justified by these logs.

## Archived paired-file comparison

The preserved archive `analysis/device-results/car-feedback-20261007-bluetooth-latency` contains ten exact760-byte paired snapshots: nine prior-session files plus current `Azera-bt-000046B8-00000001-paired.bin`. All have saved count1 and persisted slot0. Every snapshot has selected saved profile bytes **+0x41=0, +0x43=0**. If the live selected owner profile matches these persisted bytes, original playback returns before any module key command; this is a concrete supported explanation for no skips. It does not prove those bytes remained zero in RAM during the later connected session.

Layout proof: original loader `0x6EED0` uses exact0x2F8 length and restores persistence beginning controller+0x9C0. Original getter `0x65480` at `0x6549C..0x654CC` copies0x5C bytes from controller+0x9C0+slot*0x5C into the playback stack profile beginning SP+0x14. Playback `0x69828`/`0x69830` loads SP+0x57/+0x55, thus record+0x43/+0x41, and `0x6985C..0x69924` refuses operations>=1 when both zero. These are verified guard bytes, not fully decoded feature names.

Early prior record hash prefix79893b247311, later prior prefix323490f5e8bb; current record matches early. Prior record changes occur only offsets0x13,0x14,0x15,0x3F,0x50,0x54; neither guard byte changes. Whole persistence also changes0x2F6; current versus earliest differs only0x2F6. Current CRC F568D2E2 matches the new runtime's recorded successful copy. Redacted full hashes/raw changed-offset inventory are in `analysis/prototypes/bt-route-proof/car-paired-capability-comparison.json`; no names or device addresses are printed.
