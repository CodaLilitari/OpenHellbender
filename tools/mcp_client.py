"""A small MCP client on the standard library, for the tests: starts a server,
calls its tools and decodes its pictures."""
import base64
import json
from pathlib import Path
import queue
import struct
import subprocess
import sys
import threading
import time
import zlib


class ToolError(RuntimeError):
    """The tool answered with isError."""


def decode_png(data):
    """(width, height, RGB bytes) of a PNG as tools/ohb_mcp.py writes them; its checksums are checked."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    at, parts, head = 8, [], None
    while at < len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        body = data[at + 8:at + 8 + size]
        assert struct.unpack_from(">I", data, at + 8 + size)[0] == zlib.crc32(kind + body)
        if kind == b"IHDR":
            head = struct.unpack(">2I5B", body)
        elif kind == b"IDAT":
            parts.append(body)
        at += 12 + size
    width, height, *form = head
    rows, row = zlib.decompress(b"".join(parts)), 3 * width + 1
    assert form == [8, 2, 0, 0, 0] and len(rows) == row * height and not any(rows[::row])
    return width, height, b"".join(rows[y * row + 1:(y + 1) * row] for y in range(height))


class Client:
    """One server process. send() and receive() may be used apart, to have several work at once."""

    def __init__(self, *arguments, server=Path(__file__).with_name("ohb_mcp.py")):
        self.child = subprocess.Popen([sys.executable, "-B", str(server), *map(str, arguments)],
                                      stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.lines, self.number, self.answers = queue.Queue(), 0, {}
        threading.Thread(target=self._read, daemon=True).start()
        self.info = self.request("initialize", protocolVersion="2025-11-25", capabilities={},
                                 clientInfo={"name": "ohb-tests", "version": "1"})
        self.write({"jsonrpc": "2.0", "method": "notifications/initialized"})

    def _read(self):
        for line in self.child.stdout:
            self.lines.put(line)
        self.lines.put(b"")

    def write(self, message):
        data = message if isinstance(message, bytes) else json.dumps(message).encode()
        self.child.stdin.write(data + b"\n")
        self.child.stdin.flush()

    def send(self, method, **params):
        self.number += 1
        self.write({"jsonrpc": "2.0", "id": self.number, "method": method, "params": params})
        return self.number

    def receive(self, number, seconds=300):
        """The whole answer to that request; others that come first are kept."""
        deadline = time.monotonic() + seconds
        while number not in self.answers:
            line = self.lines.get(timeout=max(0.0, deadline - time.monotonic()))
            if not line:
                raise RuntimeError("The server has ended")
            answer = json.loads(line)
            assert answer["jsonrpc"] == "2.0"
            self.answers[answer["id"]] = answer
        return self.answers.pop(number)

    def request(self, method, **params):
        answer = self.receive(self.send(method, **params))
        if "error" in answer:
            raise RuntimeError(answer["error"]["message"])
        return answer["result"]

    def start_call(self, tool, **arguments):
        return self.send("tools/call", name=tool, arguments=arguments)

    def finish_call(self, number, *, seconds=300):
        """The tool's blocks: JSON decoded, a picture as (width, height, RGB), other text as it is."""
        answer = self.receive(number, seconds)
        if "error" in answer:
            raise RuntimeError(answer["error"]["message"])
        out = []
        for block in answer["result"]["content"]:
            if block["type"] == "image":
                assert block["mimeType"] == "image/png"
                out.append(decode_png(base64.b64decode(block["data"], validate=True)))
            else:
                text = block["text"]
                out.append(json.loads(text) if text.startswith("{") else text)
        if answer["result"]["isError"]:
            raise ToolError(out[0])
        return out[0] if len(out) == 1 else out

    def call(self, tool, **arguments):
        return self.finish_call(self.start_call(tool, **arguments))

    def close(self):
        """Close its input; a server ends by itself, with 0."""
        self.child.stdin.close()
        try:
            return self.child.wait(timeout=30)
        except subprocess.TimeoutExpired:
            self.child.kill()
            raise
        finally:
            self.child.stdout.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        if self.child.poll() is None:
            self.close()
