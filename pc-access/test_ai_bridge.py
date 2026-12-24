"""End-to-end test for ai_bridge.py using a mock CE peer speaking the real
encrypted Monocypher protocol from channel.py.
"""
from __future__ import annotations

import json
import secrets
import socket
import struct
import sys
import threading
import time
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

from ai_bridge import BridgeHTTPServer, CEBridge  # noqa: E402
from channel import Channel  # noqa: E402


class MockCEPeer:
    """Simulates AzeraPC.exe connecting outbound to CEBridge."""

    def __init__(self, host: str, port: int, key: bytes):
        self.host = host
        self.port = port
        self.key = key
        self.files: dict[str, bytes] = {}
        self.uploads: dict[int, tuple[str, int, bytearray]] = {}
        self.events: list[tuple] = []
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self.thread.start()

    def close(self) -> None:
        self.stop.set()
        self.thread.join(timeout=2.0)

    def _run(self) -> None:
        with socket.create_connection((self.host, self.port), timeout=5) as sock:
            ch = Channel(sock, self.key, pc=False)
            while not self.stop.is_set():
                try:
                    req = ch.receive()
                except Exception:
                    break
                op, seq = struct.unpack_from("<II", req, 0)
                body = req[8:]
                status, err, payload = self._handle(op, body)
                ch.send(struct.pack("<IIII", op | 0x80000000, seq, status, err) + payload)

    def _handle(self, op: int, body: bytes) -> tuple[int, int, bytes]:
        if op == 1:  # LIST_DIR
            _skip = struct.unpack_from("<I", body, 0)[0]
            folder = body[4:].decode("utf-16le").rstrip("\0")
            entries = []
            prefix = folder.rstrip("\\") + "\\"
            for path, data in sorted(self.files.items()):
                if path.startswith(prefix):
                    name = path[len(prefix):]
                    if "\\" not in name:
                        entries.append((0, 0, len(data), name))
            out = bytearray(struct.pack("<II", len(entries), 0))
            for attr, hi, lo, name in entries:
                raw_name = name.encode("utf-16le").ljust(520, b"\0")
                out.extend(struct.pack("<III", attr, hi, lo) + raw_name)
            return 0, 0, bytes(out)

        if op == 2:  # READ
            offset, length = struct.unpack_from("<QI", body, 0)
            path = body[12:].decode("utf-16le").rstrip("\0")
            data = self.files.get(path)
            if data is None:
                return 1, 2, b""
            return 0, 0, data[offset : offset + length]

        if op == 3:  # BEGIN
            expected, token = struct.unpack_from("<QI", body, 0)
            path = body[12:].decode("utf-16le").rstrip("\0")
            self.uploads[token] = (path, expected, bytearray())
            return 0, 0, b""

        if op == 4:  # WRITE
            token = struct.unpack_from("<I", body, 0)[0]
            path, expected, buf = self.uploads[token]
            buf.extend(body[4:])
            return 0, 0, b""

        if op == 5:  # COMMIT
            token = struct.unpack_from("<I", body, 0)[0]
            path, expected, buf = self.uploads.pop(token)
            assert len(buf) == expected
            self.files[path] = bytes(buf)
            return 0, 0, b""

        if op == 6:  # CANCEL
            self.uploads.clear()
            return 0, 0, b""

        if op == 7:  # CAPTURE (tiny 4x2 RGB565 frame)
            return 0, 0, struct.pack("<III", 4, 2, 4 * 2 * 2)

        if op == 8:  # PIXELS
            offset, length = struct.unpack_from("<II", body, 0)
            frame = struct.pack("<H", 0xF800) * 8  # solid red
            return 0, 0, frame[offset : offset + length]

        if op == 9:  # INPUT
            self.events.append(("input",) + struct.unpack("<IIII", body))
            return 0, 0, b""

        if op == 10:  # RELEASE
            self.events.append(("release",))
            return 0, 0, b""

        if op == 11:  # CLOSE
            self.stop.set()
            return 0, 0, b""

        if op == 12:  # EXEC
            alen = struct.unpack_from("<I", body, 0)[0]
            app = body[4 : 4 + alen].decode("utf-16le").rstrip("\0")
            args = body[4 + alen :].decode("utf-16le").rstrip("\0") if len(body) > 4 + alen else ""
            self.events.append(("exec", app, args))
            return 0, 0, struct.pack("<II", 1234, 5678)

        return 1, 50, b""


def http_json(url: str, data: dict | None = None) -> dict:
    req = urllib.request.Request(
        url,
        data=json.dumps(data).encode("utf-8") if data is not None else None,
        headers={"Content-Type": "application/json"} if data is not None else {},
    )
    with urllib.request.urlopen(req, timeout=5) as resp:
        return json.loads(resp.read().decode("utf-8"))


def main() -> None:
    key = secrets.token_bytes(32)
    bridge = CEBridge(key, listen_host="127.0.0.1", ce_port=0)
    bridge.start()
    httpd = BridgeHTTPServer(("127.0.0.1", 0), bridge)
    http_thread = threading.Thread(target=httpd.serve_forever, daemon=True)
    http_thread.start()
    base = f"http://127.0.0.1:{httpd.server_port}"

    peer = MockCEPeer("127.0.0.1", bridge.actual_ce_port, key)
    peer.start()

    try:
        # Wait for handshake
        for _ in range(50):
            if http_json(f"{base}/api/status")["connected"]:
                break
            time.sleep(0.05)
        assert http_json(f"{base}/api/status")["connected"], "Mock CE peer did not connect"

        # 1. MCP initialize & tools/list
        init = http_json(
            f"{base}/mcp",
            {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        )
        assert init["result"]["serverInfo"]["name"] == "azera-ce-bridge"

        tools = http_json(
            f"{base}/mcp",
            {"jsonrpc": "2.0", "id": 2, "method": "tools/list"},
        )
        names = [t["name"] for t in tools["result"]["tools"]]
        assert "write_file" in names and "read_file" in names and "capture_screen" in names

        # 2. MCP write_file hello.bat
        bat = "@echo off\r\necho Hello world\r\npause\r\n"
        wres = http_json(
            f"{base}/mcp",
            {
                "jsonrpc": "2.0",
                "id": 3,
                "method": "tools/call",
                "params": {
                    "name": "write_file",
                    "arguments": {"path": "\\DiskA3\\hello.bat", "content": bat},
                },
            },
        )
        assert json.loads(wres["result"]["content"][0]["text"])["ok"] is True
        assert peer.files["\\DiskA3\\hello.bat"] == bat.encode("utf-8")

        # 3. MCP list_dir
        lres = http_json(
            f"{base}/mcp",
            {
                "jsonrpc": "2.0",
                "id": 4,
                "method": "tools/call",
                "params": {"name": "list_dir", "arguments": {"path": "\\DiskA3"}},
            },
        )
        entries = json.loads(lres["result"]["content"][0]["text"])["entries"]
        assert entries == [{"name": "hello.bat", "size": len(bat), "directory": False}]

        # 4. MCP read_file
        rres = http_json(
            f"{base}/mcp",
            {
                "jsonrpc": "2.0",
                "id": 5,
                "method": "tools/call",
                "params": {"name": "read_file", "arguments": {"path": "\\DiskA3\\hello.bat"}},
            },
        )
        assert json.loads(rres["result"]["content"][0]["text"])["content"] == bat

        # 4b. Overwrite existing file
        bat2 = "@echo off\r\necho Updated!\r\n"
        wres2 = http_json(
            f"{base}/mcp",
            {
                "jsonrpc": "2.0",
                "id": 6,
                "method": "tools/call",
                "params": {
                    "name": "write_file",
                    "arguments": {"path": "\\DiskA3\\hello.bat", "content": bat2},
                },
            },
        )
        assert json.loads(wres2["result"]["content"][0]["text"])["ok"] is True
        assert peer.files["\\DiskA3\\hello.bat"] == bat2.encode("utf-8")

        # 4c. Exec via MCP
        eres = http_json(
            f"{base}/mcp",
            {
                "jsonrpc": "2.0",
                "id": 7,
                "method": "tools/call",
                "params": {
                    "name": "exec",
                    "arguments": {"app": "\\Windows\\cmd.exe", "args": "/c \\DiskA3\\hello.bat"},
                },
            },
        )
        exec_out = json.loads(eres["result"]["content"][0]["text"])
        assert exec_out["pid"] == 1234 and exec_out["tid"] == 5678
        assert ("exec", "\\Windows\\cmd.exe", "/c \\DiskA3\\hello.bat") in peer.events

        # 5. REST /api/screen returns valid PNG
        with urllib.request.urlopen(f"{base}/api/screen", timeout=5) as resp:
            png = resp.read()
        assert png.startswith(b"\x89PNG\r\n\x1a\n")

        # 6. OpenAPI schema reachable
        spec = http_json(f"{base}/openapi.json")
        assert "/api/write" in spec["paths"] and "/api/exec" in spec["paths"]

        print("PASS: MCP + REST + OpenAPI + encrypted CE write/overwrite/list/read/exec/screen all verified.")
    finally:
        peer.close()
        httpd.shutdown()
        httpd.server_close()
        bridge.stop()


if __name__ == "__main__":
    main()
