# Paired PC maintenance

This is a manually started CE agent plus a PC desktop/file client. It uses an
authenticated encrypted IPv4 TCP connection. It does **not** turn two USB host
ports into a cable link. A working CE/PC network is required (for example, a
bench Ethernet connection, a verified USB function-mode network connection, or
the ESP32 network bridge once physical forwarding has been accepted).

## Setup

1. Install Python 3.10+ and the dependencies in `requirements-ui.txt`. This
   workspace installed PySide6 6.10.0 under `D:\AzeraEmulators\pc-ui`; the client
   finds that directory automatically. Set `AZERA_PC_UI` for another location.
2. Run `Initialize-AzeraPC.ps1 -PcAddress <reachable-PC-IPv4>`. The default
   pairing directory is `%LOCALAPPDATA%\AzeraPC\pairing`. Existing keys are
   preserved. Both generated files are secrets; the console prints paths only.
3. Copy `AzeraPC.exe` and generated `AzeraPC.pair` together into a dedicated
   writable CE folder. The EXE is built by `python pc-access/build-agent.py` at
   `pc-access/build/agent/AzeraPC.exe`. No autorun or registry installation.
4. Run `Start-AzeraPC.ps1 -ListenAddress <same-PC-IPv4>`, then click **Start
   listening**. Allow the chosen private-network connection through the PC
   firewall if needed; this software does not alter firewall rules.
5. Start `AzeraPC.exe` on CE and accept its maintenance-access prompt while
   parked. It connects to the configured PC, mutually authenticates, then serves
   one session. Incorrect keys fail before file, desktop or input commands.

## Files and desktop

- Open `\` to list mounted folders, then double-click a folder or enter a path.
- Drop individual local files into the CE file list to upload. Uploads are
  staged and published only after exact completion. Existing files are refused.
- Select a remote file and Download, or use **Prepare drag out**. Drag out first
  downloads into a private temporary directory, then offers a standard Windows
  file-copy drag. Recursive directory transfer is not implemented.
- Cancel interrupts a transfer between bounded chunks. Connection loss removes
  the owned CE staging file once OS cleanup succeeds. An interrupted PC
  download removes only its own temporary file.
- The desktop panel shows the actual CE display as RGB565, refreshed up to once
  per second when idle. Transfers serialize with refresh. Click it to focus;
  mouse buttons and ordinary Windows virtual keys are forwarded to CE.
- Losing PC focus releases held input. CE releases held keys/buttons again on
  disconnect or its 10-second receive timeout. Connect has a five-second bound.
  The client closes cooperatively; no worker is forcibly terminated.

The stream uses the repository's pinned Monocypher primitives: a fresh nonce
from each endpoint, role-bound HMAC-SHA512 mutual proof with a random 256-bit
pairing key, HKDF-SHA512 directional keys and sequenced ChaCha20-Poly1305
records. It is a project protocol, not TLS or a formal third-party security
certification. It does not provide forward secrecy against later key theft.
Remove both pairing profiles and create new ones to rotate access.

## Evidence and remaining hardware acceptance

- `test-channel.py`: production ARM primitives vs independent Python HKDF/AEAD,
  replay, direction, malformed frame and incorrect-proof rejection.
- `test-native-session.py`: 52 encrypted commands on the original CE ROM;
  independently checked 131,333-byte upload/download, Unicode paths, cancel,
  preservation of existing files, desktop capture and CE input delivery. The
  test transports records through a private mailbox, not native Winsock.
- `test-agent-tcp.py`: the actual CE agent EXE executes as ARM against a real
  localhost PC socket, including partial socket I/O, bounded connect, incorrect
  key and abrupt disconnect. CE OS/GDI/entropy/consent APIs are fixtures.
- `test-desktop.py`: real PC TCP and Qt rendering, file-drop event, download,
  and file/MIME preparation for dragging out, with a synthetic CE peer. An
  actual Windows Explorer drag gesture still needs manual acceptance.

Physical keyboard/mouse enumeration, the user's actual HID devices, the car's
external USB role, physical SSD power/filesystems and end-to-end native CE
Winsock networking are **not passed** by these component tests. The existing
CE HID drivers and synthetic native input are distinct evidence. Do not infer
that an ordinary PC USB-A-to-A cable is supported.
