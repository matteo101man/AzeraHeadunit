# Bluetooth owner runtime dependency

Install / Repair backs up the hash-matched original owner and installs these
bytes at the existing factory startup path, with ABH.dll beside the owner.
The unchanged factory supervisor starts that one owner; no second owner is
launched. Quarantine and Uninstall restore the byte-identical original.
The backup is DiskA3/GMarketRecovery/btNeoP.original-v1.exe. Unknown owners or
proxies and live Bluetooth/supervisor processes are refused. Installation
requires the special CE recovery desktop and writable DiskA storage.
Do not manually launch btNeoP.exe alongside a running factory owner.
Homebrew includes music, pairing/phone selection, dialing, contacts,
answer/hang-up, DTMF, microphone mute and audio transfer. Call dispatch and
contacts/UI workers pass ARM fixture tests. Physical pairing completion,
speaker/microphone audio, durable storage and normal car startup still need
headunit verification. Disconnect/delete and media metadata remain factory
features. The candidate has not been deployed to the car.
