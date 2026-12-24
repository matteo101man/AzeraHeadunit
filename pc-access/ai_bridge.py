"""HTTP + MCP (Claude) + OpenAPI REST (ChatGPT) bridge for AzeraPC.exe.

Wraps the existing encrypted Monocypher Channel/Client in pc-access/ so a phone
using Claude (MCP), ChatGPT (Custom GPT Actions), or a web browser can read,
write, browse, view the screen, and send input to Windows CE over the ESP32-S3
Wi-Fi/USB link.

Usage:
    python pc-access/ai_bridge.py --key "%LOCALAPPDATA%\\AzeraPC\\pairing\\pc-maintenance.key"

Endpoints (default http://0.0.0.0:8765):
    POST /mcp            Streamable HTTP MCP server (JSON-RPC 2.0) for Claude
    GET  /openapi.json   OpenAPI 3.1 schema for ChatGPT Custom GPT Actions
    GET  /api/status     CE connection status
    GET  /api/list       List directory (?path=\\)
    GET  /api/read       Read file (?path=\\DiskA3\\hello.bat&encoding=auto&max_bytes=65536)
    POST /api/write      Write/upload file {"path": "...", "content": "...", "encoding": "utf-8"|"base64"}
    GET  /api/screen     Capture CE desktop as image/png
    POST /api/pointer    Send pointer event {"flags": 1, "x": 100, "y": 100}
    POST /api/key        Send key event {"down": true, "vk": 13}
    POST /api/release    Release held keys/buttons
    POST /api/exec       Launch process {"app": "\\Windows\\cmd.exe", "args": "/c \\DiskA3\\hello.bat"}
    GET  /               Built-in status & quick browser UI
"""
from __future__ import annotations

import argparse
import base64
import json
import os
import socket
import struct
import sys
import tempfile
import threading
import time
import urllib.parse
import zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

from channel import Channel, MAX  # noqa: E402
from client import Client, RemoteError  # noqa: E402

MCP_PROTOCOL_VERSION = "2025-03-26"


def rgb565_to_png(width: int, height: int, raw: bytes) -> bytes:
    """Convert little-endian RGB565 pixels from AzeraPC to a PNG (stdlib only)."""
    expected = width * height * 2
    if len(raw) != expected:
        raise ValueError(f"Expected {expected} RGB565 bytes, got {len(raw)}")

    rows = bytearray()
    for y in range(height):
        rows.append(0)  # PNG filter type 0 (None)
        offset = y * width * 2
        for x in range(width):
            px = raw[offset + x * 2] | (raw[offset + x * 2 + 1] << 8)
            r = ((px >> 11) & 0x1F) * 255 // 31
            g = ((px >> 5) & 0x3F) * 255 // 63
            b = (px & 0x1F) * 255 // 31
            rows.extend((r, g, b))

    def chunk(kind: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(kind + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(rows), level=6)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")


def default_key_path() -> Path:
    local = os.environ.get("LOCALAPPDATA")
    if local:
        return Path(local) / "AzeraPC" / "pairing" / "pc-maintenance.key"
    return Path.home() / ".config" / "AzeraPC" / "pairing" / "pc-maintenance.key"


class CEBridge:
    """Owns the background TCP listener for AzeraPC.exe and serializes Client calls."""

    def __init__(self, key: bytes, listen_host: str = "0.0.0.0", ce_port: int = 38941):
        if len(key) != 32:
            raise ValueError("Pairing key must be 32 bytes")
        self.key = key
        self.listen_host = listen_host
        self.ce_port = ce_port
        self.actual_ce_port = ce_port

        self._lock = threading.Lock()
        self._stop = threading.Event()
        self._client: Client | None = None
        self._peer: str | None = None
        self._connected_at: float | None = None
        self._last_error: str | None = None
        self._thread = threading.Thread(target=self._accept_loop, name="azera-ce-listener", daemon=True)
        self._listener: socket.socket | None = None

    def start(self) -> None:
        self._listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self._listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self._listener.bind((self.listen_host, self.ce_port))
        self.actual_ce_port = self._listener.getsockname()[1]
        self._listener.listen(1)
        self._listener.settimeout(0.3)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        with self._lock:
            self._drop_client_locked()
        if self._listener is not None:
            try:
                self._listener.close()
            except OSError:
                pass
        if self._thread.is_alive():
            self._thread.join(timeout=2.0)

    def _drop_client_locked(self) -> None:
        if self._client is not None:
            try:
                self._client.channel.close()
            except OSError:
                pass
        self._client = None
        self._peer = None
        self._connected_at = None

    def _accept_loop(self) -> None:
        assert self._listener is not None
        while not self._stop.is_set():
            try:
                sock, peer = self._listener.accept()
            except socket.timeout:
                continue
            except OSError:
                if self._stop.is_set():
                    return
                continue

            try:
                chan = Channel(sock, self.key, pc=True)
                client = Client(chan)
            except Exception as exc:
                self._last_error = f"Handshake failed from {peer[0]}: {exc}"
                try:
                    sock.close()
                except OSError:
                    pass
                continue

            with self._lock:
                self._drop_client_locked()
                self._client = client
                self._peer = peer[0]
                self._connected_at = time.time()
                self._last_error = None

    def _with_client(self, fn):
        with self._lock:
            if self._client is None or not self._client.channel.ready:
                self._drop_client_locked()
                raise ConnectionError(
                    f"Headunit not connected yet. Waiting on TCP {self.listen_host}:{self.actual_ce_port} for AzeraPC.exe."
                )
            try:
                return fn(self._client)
            except (OSError, ValueError) as exc:
                if self._client is not None and not self._client.channel.ready:
                    self._last_error = str(exc)
                    self._drop_client_locked()
                raise

    # ---- High-level operations ----

    def status(self) -> dict[str, Any]:
        with self._lock:
            connected = self._client is not None and self._client.channel.ready
            return {
                "connected": connected,
                "peer": self._peer if connected else None,
                "connected_at": self._connected_at if connected else None,
                "listen": f"{self.listen_host}:{self.actual_ce_port}",
                "last_error": self._last_error,
            }

    def list_dir(self, path: str = "\\") -> dict[str, Any]:
        entries = self._with_client(lambda c: c.list(path))
        return {"path": path, "entries": entries}

    def read_file(self, path: str, max_bytes: int = 65536, encoding: str = "auto") -> dict[str, Any]:
        if max_bytes < 1:
            raise ValueError("max_bytes must be >= 1")
        max_bytes = min(max_bytes, 16 * 1024 * 1024)

        def _do(c: Client) -> tuple[bytes, bool]:
            buf = bytearray()
            offset = 0
            truncated = False
            while offset < max_bytes:
                chunk_size = min(MAX - 16, max_bytes - offset)
                data = c.call(2, struct.pack("<QI", offset, chunk_size) + path.encode("utf-16le") + b"\0\0")
                if not data:
                    break
                buf.extend(data)
                offset += len(data)
                if len(data) < chunk_size:
                    break
            else:
                more = c.call(2, struct.pack("<QI", offset, 1) + path.encode("utf-16le") + b"\0\0")
                if more:
                    truncated = True
            return bytes(buf), truncated

        raw, truncated = self._with_client(_do)
        if encoding == "base64":
            return {
                "path": path,
                "size": len(raw),
                "truncated": truncated,
                "encoding": "base64",
                "content": base64.b64encode(raw).decode("ascii"),
            }
        if encoding in ("utf-8", "text"):
            return {
                "path": path,
                "size": len(raw),
                "truncated": truncated,
                "encoding": "utf-8",
                "content": raw.decode("utf-8", errors="replace"),
            }
        # auto
        try:
            text = raw.decode("utf-8")
            if "\x00" in text:
                raise UnicodeDecodeError("utf-8", raw, 0, 1, "contains NUL")
            return {
                "path": path,
                "size": len(raw),
                "truncated": truncated,
                "encoding": "utf-8",
                "content": text,
            }
        except UnicodeDecodeError:
            return {
                "path": path,
                "size": len(raw),
                "truncated": truncated,
                "encoding": "base64",
                "content": base64.b64encode(raw).decode("ascii"),
            }

    def write_file(self, path: str, content: str, encoding: str = "utf-8") -> dict[str, Any]:
        if encoding == "base64":
            data = base64.b64decode(content)
        elif encoding in ("utf-8", "text"):
            data = content.encode("utf-8")
        else:
            raise ValueError("encoding must be 'utf-8' or 'base64'")

        fd, tmp_name = tempfile.mkstemp(prefix="azpc-bridge-")
        try:
            with os.fdopen(fd, "wb") as f:
                f.write(data)
            self._with_client(lambda c: c.upload(tmp_name, path))
        finally:
            try:
                os.unlink(tmp_name)
            except OSError:
                pass
        return {"ok": True, "path": path, "bytes": len(data)}

    def capture_screen(self) -> tuple[int, int, bytes]:
        w, h, rgb565 = self._with_client(lambda c: c.capture())
        return w, h, rgb565_to_png(w, h, rgb565)

    def send_pointer(self, flags: int, x: int, y: int) -> dict[str, Any]:
        self._with_client(lambda c: c.pointer(int(flags), int(x), int(y)))
        return {"ok": True}

    def send_key(self, down: bool, vk: int) -> dict[str, Any]:
        self._with_client(lambda c: c.key(bool(down), int(vk)))
        return {"ok": True}

    def release_input(self) -> dict[str, Any]:
        self._with_client(lambda c: c.release())
        return {"ok": True}

    def exec_process(self, app: str, args: str = "") -> dict[str, Any]:
        res = self._with_client(lambda c: c.exec(app, args))
        return {"ok": True, "app": app, "args": args, **res}


# ---- MCP Tool definitions ----

MCP_TOOLS = [
    {
        "name": "status",
        "description": "Check whether the Azera Windows CE headunit (AzeraPC.exe) is connected.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "list_dir",
        "description": "List files, folders, and mounted drives on the Windows CE headunit. Use '\\' for the root.",
        "inputSchema": {
            "type": "object",
            "properties": {"path": {"type": "string", "default": "\\", "description": "Windows CE path (e.g. '\\' or '\\DiskA3')."}},
            "additionalProperties": False,
        },
    },
    {
        "name": "read_file",
        "description": "Read a file from the Windows CE headunit. Returns UTF-8 text or base64 for binary files.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "path": {"type": "string", "description": "Full Windows CE file path."},
                "max_bytes": {"type": "integer", "default": 65536, "description": "Maximum bytes to read."},
                "encoding": {"type": "string", "enum": ["auto", "utf-8", "base64"], "default": "auto"},
            },
            "required": ["path"],
            "additionalProperties": False,
        },
    },
    {
        "name": "write_file",
        "description": "Write/upload a file to the Windows CE headunit over the encrypted channel (e.g. '\\DiskA3\\hello.bat').",
        "inputSchema": {
            "type": "object",
            "properties": {
                "path": {"type": "string", "description": "Destination path on Windows CE."},
                "content": {"type": "string", "description": "Text or base64-encoded bytes to write."},
                "encoding": {"type": "string", "enum": ["utf-8", "base64"], "default": "utf-8"},
            },
            "required": ["path", "content"],
            "additionalProperties": False,
        },
    },
    {
        "name": "capture_screen",
        "description": "Capture the current Windows CE headunit screen as a PNG image.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "send_pointer",
        "description": "Send a pointer/touch event to Windows CE (flags: 0=move, 1=left down, 2=left up, 3=right down, 4=right up).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "flags": {"type": "integer"},
                "x": {"type": "integer"},
                "y": {"type": "integer"},
            },
            "required": ["flags", "x", "y"],
            "additionalProperties": False,
        },
    },
    {
        "name": "send_key",
        "description": "Send a Windows virtual key press/release to Windows CE.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "down": {"type": "boolean"},
                "vk": {"type": "integer"},
            },
            "required": ["down", "vk"],
            "additionalProperties": False,
        },
    },
    {
        "name": "release_input",
        "description": "Release all held keys and pointer buttons on Windows CE.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "exec",
        "description": "Launch an executable or batch file on Windows CE via CreateProcessW (e.g. app='\\Windows\\cmd.exe', args='/c \\DiskA3\\hello.bat').",
        "inputSchema": {
            "type": "object",
            "properties": {
                "app": {"type": "string", "description": "Full path to executable on Windows CE."},
                "args": {"type": "string", "default": "", "description": "Optional command-line arguments."},
            },
            "required": ["app"],
            "additionalProperties": False,
        },
    },
]


def call_mcp_tool(bridge: CEBridge, name: str, args: dict[str, Any]) -> dict[str, Any]:
    if name == "status":
        res = bridge.status()
        return {"content": [{"type": "text", "text": json.dumps(res, indent=2)}]}
    if name == "list_dir":
        res = bridge.list_dir(args.get("path", "\\"))
        return {"content": [{"type": "text", "text": json.dumps(res, indent=2)}]}
    if name == "read_file":
        res = bridge.read_file(
            args["path"],
            int(args.get("max_bytes", 65536)),
            args.get("encoding", "auto"),
        )
        return {"content": [{"type": "text", "text": json.dumps(res, indent=2)}]}
    if name == "write_file":
        res = bridge.write_file(
            args["path"],
            args["content"],
            args.get("encoding", "utf-8"),
        )
        return {"content": [{"type": "text", "text": json.dumps(res, indent=2)}]}
    if name == "capture_screen":
        w, h, png = bridge.capture_screen()
        return {
            "content": [
                {"type": "text", "text": f"Captured {w}x{h} PNG ({len(png)} bytes)."},
                {"type": "image", "data": base64.b64encode(png).decode("ascii"), "mimeType": "image/png"},
            ]
        }
    if name == "send_pointer":
        res = bridge.send_pointer(args["flags"], args["x"], args["y"])
        return {"content": [{"type": "text", "text": json.dumps(res)}]}
    if name == "send_key":
        res = bridge.send_key(args["down"], args["vk"])
        return {"content": [{"type": "text", "text": json.dumps(res)}]}
    if name == "release_input":
        res = bridge.release_input()
        return {"content": [{"type": "text", "text": json.dumps(res)}]}
    if name == "exec":
        res = bridge.exec_process(args["app"], args.get("args", ""))
        return {"content": [{"type": "text", "text": json.dumps(res)}]}
    raise ValueError(f"Unknown tool: {name}")


def build_openapi_schema(server_url: str) -> dict[str, Any]:
    return {
        "openapi": "3.1.0",
        "info": {
            "title": "Azera Headunit CE Bridge",
            "version": "1.0.0",
            "description": "Read, write, browse, capture screen, and send input to Windows CE via AzeraPC.exe.",
        },
        "servers": [{"url": server_url}],
        "paths": {
            "/api/status": {
                "get": {
                    "operationId": "getStatus",
                    "summary": "Check headunit connection status",
                    "responses": {"200": {"description": "Connection status JSON"}},
                }
            },
            "/api/list": {
                "get": {
                    "operationId": "listDir",
                    "summary": "List directory or drives on Windows CE",
                    "parameters": [
                        {"name": "path", "in": "query", "required": False, "schema": {"type": "string", "default": "\\"}}
                    ],
                    "responses": {"200": {"description": "Directory entries"}},
                }
            },
            "/api/read": {
                "get": {
                    "operationId": "readFile",
                    "summary": "Read a file from Windows CE",
                    "parameters": [
                        {"name": "path", "in": "query", "required": True, "schema": {"type": "string"}},
                        {"name": "max_bytes", "in": "query", "required": False, "schema": {"type": "integer", "default": 65536}},
                        {"name": "encoding", "in": "query", "required": False, "schema": {"type": "string", "enum": ["auto", "utf-8", "base64"], "default": "auto"}},
                    ],
                    "responses": {"200": {"description": "File contents"}},
                }
            },
            "/api/write": {
                "post": {
                    "operationId": "writeFile",
                    "summary": "Write/upload a file to Windows CE",
                    "requestBody": {
                        "required": True,
                        "content": {
                            "application/json": {
                                "schema": {
                                    "type": "object",
                                    "required": ["path", "content"],
                                    "properties": {
                                        "path": {"type": "string"},
                                        "content": {"type": "string"},
                                        "encoding": {"type": "string", "enum": ["utf-8", "base64"], "default": "utf-8"},
                                    },
                                }
                            }
                        },
                    },
                    "responses": {"200": {"description": "Upload result"}},
                }
            },
            "/api/screen": {
                "get": {
                    "operationId": "captureScreen",
                    "summary": "Capture CE screen as PNG",
                    "responses": {"200": {"description": "PNG image", "content": {"image/png": {}}}},
                }
            },
            "/api/pointer": {
                "post": {
                    "operationId": "sendPointer",
                    "summary": "Send pointer/touch event to CE",
                    "requestBody": {
                        "required": True,
                        "content": {
                            "application/json": {
                                "schema": {
                                    "type": "object",
                                    "required": ["flags", "x", "y"],
                                    "properties": {
                                        "flags": {"type": "integer"},
                                        "x": {"type": "integer"},
                                        "y": {"type": "integer"},
                                    },
                                }
                            }
                        },
                    },
                    "responses": {"200": {"description": "OK"}},
                }
            },
            "/api/key": {
                "post": {
                    "operationId": "sendKey",
                    "summary": "Send virtual key event to CE",
                    "requestBody": {
                        "required": True,
                        "content": {
                            "application/json": {
                                "schema": {
                                    "type": "object",
                                    "required": ["down", "vk"],
                                    "properties": {
                                        "down": {"type": "boolean"},
                                        "vk": {"type": "integer"},
                                    },
                                }
                            }
                        },
                    },
                    "responses": {"200": {"description": "OK"}},
                }
            },
            "/api/release": {
                "post": {
                    "operationId": "releaseInput",
                    "summary": "Release held keys and buttons on CE",
                    "responses": {"200": {"description": "OK"}},
                }
            },
            "/api/exec": {
                "post": {
                    "operationId": "execProcess",
                    "summary": "Launch an executable or script on Windows CE via CreateProcessW",
                    "requestBody": {
                        "required": True,
                        "content": {
                            "application/json": {
                                "schema": {
                                    "type": "object",
                                    "required": ["app"],
                                    "properties": {
                                        "app": {"type": "string"},
                                        "args": {"type": "string", "default": ""},
                                    },
                                }
                            }
                        },
                    },
                    "responses": {"200": {"description": "Launched process pid/tid"}},
                }
            },
        },
    }


INDEX_HTML = """<!doctype html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Azera CE Bridge</title>
<style>
  body { font-family: system-ui, sans-serif; max-width: 760px; margin: 24px auto; padding: 0 16px; background: #111; color: #eee; }
  code, pre, textarea, input { font-family: ui-monospace, monospace; }
  input, textarea, button { padding: 8px; border-radius: 6px; border: 1px solid #444; background: #1e1e1e; color: #eee; }
  button { cursor: pointer; background: #2b5; border-color: #2b5; color: #051; font-weight: 600; }
  .row { display: flex; gap: 8px; margin: 8px 0; flex-wrap: wrap; }
  .grow { flex: 1; }
  pre { background: #1a1a1a; padding: 12px; border-radius: 6px; overflow: auto; }
  img { max-width: 100%; border: 1px solid #333; border-radius: 6px; margin-top: 8px; }
</style>
</head>
<body>
  <h2>Azera CE Bridge</h2>
  <p>Endpoints: <code>/mcp</code> (Claude MCP) &middot; <code>/openapi.json</code> (ChatGPT Actions) &middot; <code>/api/*</code></p>
  <div class="row">
    <button onclick="refreshStatus()">Refresh status</button>
    <button onclick="listDir()">List</button>
    <input id="path" class="grow" value="\\" placeholder="\\DiskA3">
  </div>
  <pre id="out">Loading...</pre>
  <h3>Write file</h3>
  <div class="row"><input id="wpath" class="grow" value="\\DiskA3\\hello.bat"></div>
  <textarea id="wcontent" rows="4" style="width:100%">@echo off\r\necho Hello world\r\npause\r\n</textarea>
  <div class="row"><button onclick="writeFile()">Upload file</button></div>
  <h3>Screen</h3>
  <button onclick="grabScreen()">Capture screen</button>
  <div><img id="screen" alt=""></div>
<script>
const out = document.getElementById('out');
async function refreshStatus(){
  const r = await fetch('/api/status');
  out.textContent = JSON.stringify(await r.json(), null, 2);
}
async function listDir(){
  const p = encodeURIComponent(document.getElementById('path').value);
  const r = await fetch('/api/list?path=' + p);
  out.textContent = JSON.stringify(await r.json(), null, 2);
}
async function writeFile(){
  const r = await fetch('/api/write', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({
      path: document.getElementById('wpath').value,
      content: document.getElementById('wcontent').value,
      encoding: 'utf-8'
    })
  });
  out.textContent = JSON.stringify(await r.json(), null, 2);
}
function grabScreen(){
  document.getElementById('screen').src = '/api/screen?t=' + Date.now();
}
refreshStatus();
</script>
</body>
</html>
"""


class BridgeHTTPServer(ThreadingHTTPServer):
    allow_reuse_address = True

    def __init__(self, server_address, bridge: CEBridge, token: str | None = None):
        self.bridge = bridge
        self.token = token
        super().__init__(server_address, BridgeHandler)


class BridgeHandler(BaseHTTPRequestHandler):
    server: BridgeHTTPServer

    def log_message(self, fmt: str, *args: Any) -> None:
        sys.stderr.write(f"[ai_bridge] {self.address_string()} - {fmt % args}\n")

    def _check_auth(self) -> bool:
        expected = self.server.token
        if not expected:
            return True
        auth = self.headers.get("Authorization", "")
        if auth == f"Bearer {expected}":
            return True
        self._send_json(401, {"error": "Unauthorized"})
        return False

    def _send_json(self, code: int, payload: Any) -> None:
        body = json.dumps(payload).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _read_json(self) -> dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0"))
        if length < 0 or length > 20 * 1024 * 1024:
            raise ValueError("Invalid Content-Length")
        raw = self.rfile.read(length) if length else b"{}"
        data = json.loads(raw.decode("utf-8"))
        if not isinstance(data, dict):
            raise ValueError("Expected JSON object")
        return data

    def _handle_error(self, exc: Exception) -> None:
        if isinstance(exc, ConnectionError):
            self._send_json(503, {"error": str(exc)})
        elif isinstance(exc, RemoteError):
            self._send_json(400, {"error": str(exc)})
        elif isinstance(exc, (ValueError, KeyError)):
            self._send_json(400, {"error": str(exc)})
        else:
            self._send_json(500, {"error": f"{type(exc).__name__}: {exc}"})

    def do_GET(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path
        qs = urllib.parse.parse_qs(parsed.query)

        if path == "/":
            body = INDEX_HTML.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if path == "/openapi.json":
            host = self.headers.get("Host") or f"127.0.0.1:{self.server.server_port}"
            scheme = self.headers.get("X-Forwarded-Proto", "http")
            self._send_json(200, build_openapi_schema(f"{scheme}://{host}"))
            return

        if not self._check_auth():
            return

        try:
            if path == "/api/status":
                self._send_json(200, self.server.bridge.status())
            elif path == "/api/list":
                target = qs.get("path", ["\\"])[0]
                self._send_json(200, self.server.bridge.list_dir(target))
            elif path == "/api/read":
                target = qs["path"][0]
                max_bytes = int(qs.get("max_bytes", ["65536"])[0])
                enc = qs.get("encoding", ["auto"])[0]
                self._send_json(200, self.server.bridge.read_file(target, max_bytes, enc))
            elif path == "/api/screen":
                _w, _h, png = self.server.bridge.capture_screen()
                self.send_response(200)
                self.send_header("Content-Type", "image/png")
                self.send_header("Content-Length", str(len(png)))
                self.end_headers()
                self.wfile.write(png)
            else:
                self._send_json(404, {"error": f"Not found: {path}"})
        except Exception as exc:
            self._handle_error(exc)

    def do_POST(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path

        if not self._check_auth():
            return

        try:
            body = self._read_json()
            if path == "/mcp":
                self._handle_mcp(body)
            elif path == "/api/write":
                self._send_json(
                    200,
                    self.server.bridge.write_file(
                        body["path"],
                        body["content"],
                        body.get("encoding", "utf-8"),
                    ),
                )
            elif path == "/api/pointer":
                self._send_json(
                    200,
                    self.server.bridge.send_pointer(body["flags"], body["x"], body["y"]),
                )
            elif path == "/api/key":
                self._send_json(
                    200,
                    self.server.bridge.send_key(body["down"], body["vk"]),
                )
            elif path == "/api/release":
                self._send_json(200, self.server.bridge.release_input())
            elif path == "/api/exec":
                self._send_json(
                    200,
                    self.server.bridge.exec_process(body["app"], body.get("args", "")),
                )
            else:
                self._send_json(404, {"error": f"Not found: {path}"})
        except Exception as exc:
            self._handle_error(exc)

    def _handle_mcp(self, req: dict[str, Any]) -> None:
        method = req.get("method")
        req_id = req.get("id")
        params = req.get("params") or {}

        # Notifications have no id and expect 202 Accepted with empty body.
        if req_id is None:
            self.send_response(202)
            self.end_headers()
            return

        if method == "initialize":
            result = {
                "protocolVersion": params.get("protocolVersion") or MCP_PROTOCOL_VERSION,
                "capabilities": {"tools": {}},
                "serverInfo": {"name": "azera-ce-bridge", "version": "1.0.0"},
            }
            self._send_json(200, {"jsonrpc": "2.0", "id": req_id, "result": result})
            return

        if method == "ping":
            self._send_json(200, {"jsonrpc": "2.0", "id": req_id, "result": {}})
            return

        if method == "tools/list":
            self._send_json(200, {"jsonrpc": "2.0", "id": req_id, "result": {"tools": MCP_TOOLS}})
            return

        if method == "tools/call":
            name = params.get("name", "")
            args = params.get("arguments") or {}
            try:
                result = call_mcp_tool(self.server.bridge, name, args)
                self._send_json(200, {"jsonrpc": "2.0", "id": req_id, "result": result})
            except Exception as exc:
                self._send_json(
                    200,
                    {
                        "jsonrpc": "2.0",
                        "id": req_id,
                        "result": {
                            "content": [{"type": "text", "text": f"Error: {exc}"}],
                            "isError": True,
                        },
                    },
                )
            return

        self._send_json(
            200,
            {
                "jsonrpc": "2.0",
                "id": req_id,
                "error": {"code": -32601, "message": f"Method not found: {method}"},
            },
        )


def main() -> int:
    parser = argparse.ArgumentParser(description="MCP + OpenAPI REST bridge for AzeraPC.exe")
    parser.add_argument("--key", type=Path, default=default_key_path(), help="Path to pc-maintenance.key")
    parser.add_argument("--ce-listen", default="0.0.0.0", help="IP to listen for AzeraPC.exe")
    parser.add_argument("--ce-port", type=int, default=38941, help="TCP port for AzeraPC.exe")
    parser.add_argument("--http-listen", default="0.0.0.0", help="IP for HTTP/MCP server")
    parser.add_argument("--http-port", type=int, default=8765, help="Port for HTTP/MCP server")
    parser.add_argument("--token", default=os.environ.get("AZERA_BRIDGE_TOKEN"), help="Optional Bearer token")
    args = parser.parse_args()

    key = args.key.read_bytes()
    bridge = CEBridge(key, listen_host=args.ce_listen, ce_port=args.ce_port)
    bridge.start()

    httpd = BridgeHTTPServer((args.http_listen, args.http_port), bridge, token=args.token)
    print(f"CE listener:   tcp://{args.ce_listen}:{bridge.actual_ce_port} (waiting for AzeraPC.exe)")
    print(f"HTTP / UI:     http://{args.http_listen}:{httpd.server_port}/")
    print(f"Claude MCP:    http://{args.http_listen}:{httpd.server_port}/mcp")
    print(f"ChatGPT spec:  http://{args.http_listen}:{httpd.server_port}/openapi.json")
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down...")
    finally:
        httpd.server_close()
        bridge.stop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
