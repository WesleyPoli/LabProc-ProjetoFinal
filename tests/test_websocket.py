#!/usr/bin/env python3
"""Dependency-free integration test for the embedded HTTP/WebSocket server."""

import argparse
import base64
import hashlib
import json
import os
import socket
import struct
import time

GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def http_get(host: str, port: int, path: str) -> tuple[int, bytes]:
    with socket.create_connection((host, port), timeout=3) as connection:
        request = (
            f"GET {path} HTTP/1.1\r\n"
            f"Host: {host}:{port}\r\n"
            "Connection: close\r\n\r\n"
        )
        connection.sendall(request.encode())
        response = bytearray()
        while True:
            chunk = connection.recv(4096)
            if not chunk:
                break
            response.extend(chunk)
    header, body = bytes(response).split(b"\r\n\r\n", 1)
    status = int(header.split(b" ", 2)[1])
    return status, body


class WebSocketClient:
    def __init__(self, host: str, port: int) -> None:
        self.socket = socket.create_connection((host, port), timeout=3)
        self.buffer = bytearray()
        key = base64.b64encode(os.urandom(16)).decode()
        request = (
            f"GET /ws HTTP/1.1\r\n"
            f"Host: {host}:{port}\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            f"Sec-WebSocket-Key: {key}\r\n"
            "Sec-WebSocket-Version: 13\r\n\r\n"
        )
        self.socket.sendall(request.encode())
        response = self._read_until(b"\r\n\r\n")
        expected = base64.b64encode(hashlib.sha1((key + GUID).encode()).digest())
        assert b"101 Switching Protocols" in response
        assert expected in response

    def _read_until(self, marker: bytes) -> bytes:
        while marker not in self.buffer:
            chunk = self.socket.recv(4096)
            if not chunk:
                raise EOFError("socket closed")
            self.buffer.extend(chunk)
        end = self.buffer.index(marker) + len(marker)
        result = bytes(self.buffer[:end])
        del self.buffer[:end]
        return result

    def _read_exact(self, length: int) -> bytes:
        while len(self.buffer) < length:
            chunk = self.socket.recv(4096)
            if not chunk:
                raise EOFError("socket closed")
            self.buffer.extend(chunk)
        result = bytes(self.buffer[:length])
        del self.buffer[:length]
        return result

    def receive_json(self) -> dict:
        header = self._read_exact(2)
        opcode = header[0] & 0x0F
        length = header[1] & 0x7F
        if length == 126:
            length = struct.unpack("!H", self._read_exact(2))[0]
        elif length == 127:
            length = struct.unpack("!Q", self._read_exact(8))[0]
        payload = self._read_exact(length)
        assert opcode == 1, f"unexpected opcode {opcode}"
        return json.loads(payload)

    def send_json(self, value: dict) -> None:
        payload = json.dumps(value, separators=(",", ":")).encode()
        mask = os.urandom(4)
        frame = bytearray([0x81])
        if len(payload) <= 125:
            frame.append(0x80 | len(payload))
        elif len(payload) <= 65535:
            frame.append(0x80 | 126)
            frame.extend(struct.pack("!H", len(payload)))
        else:
            frame.append(0x80 | 127)
            frame.extend(struct.pack("!Q", len(payload)))
        frame.extend(mask)
        frame.extend(byte ^ mask[index % 4] for index, byte in enumerate(payload))
        self.socket.sendall(frame)

    def close(self) -> None:
        self.socket.close()


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--expect-blocked", action="store_true")
    args = parser.parse_args()

    health_status, health_body = http_get(args.host, args.port, "/health")
    assert health_status == 200, health_status
    health = json.loads(health_body)
    assert health["status"] == "ok", health
    assert health["transport"] == "websocket", health

    page_status, page_body = http_get(args.host, args.port, "/")
    assert page_status == 200, page_status
    assert b"Raspberry RC Control" in page_body

    client = WebSocketClient(args.host, args.port)
    hello = client.receive_json()
    assert hello["type"] == "hello", hello

    client.send_json({"type": "claim"})
    grant = client.receive_json()
    while grant.get("type") == "telemetry":
        grant = client.receive_json()
    assert grant["type"] == "controlGranted", grant

    for sequence in range(1, 9):
        client.send_json({
            "type": "control",
            "sequence": sequence,
            "throttle": 0.55,
            "steering": -0.20,
        })
        time.sleep(0.03)

    deadline = time.time() + 2
    control_seen = False
    while time.time() < deadline:
        message = client.receive_json()
        if (message.get("type") == "telemetry" and message.get("sourceActive")
                and abs(message["requested"]["throttle"] - 0.55) < 0.01):
            if args.expect_blocked:
                assert message["ultrasonic"]["forwardBlocked"] is True
                assert message["bridge"]["leftPwm"] == 0
                assert message["bridge"]["rightPwm"] == 0
                assert abs(message["corrected"]["throttle"]) < 0.001
            else:
                assert message["bridge"]["leftPwm"] > 0
                assert message["bridge"]["rightPwm"] > 0
            control_seen = True
            break
    assert control_seen, "control command was not reflected in telemetry"

    if args.expect_blocked:
        for sequence in range(9, 17):
            client.send_json({
                "type": "control",
                "sequence": sequence,
                "throttle": -0.55,
                "steering": 0.80,
            })
            time.sleep(0.03)

        deadline = time.time() + 2
        reverse_seen = False
        while time.time() < deadline:
            message = client.receive_json()
            if (message.get("type") == "telemetry" and message.get("sourceActive")
                    and message["requested"]["throttle"] < -0.5):
                assert message["ultrasonic"]["forwardBlocked"] is True
                assert message["wheels"]["left"] <= 0.0
                assert message["wheels"]["right"] <= 0.0
                assert (message["bridge"]["leftPwm"] > 0
                        or message["bridge"]["rightPwm"] > 0)
                reverse_seen = True
                break
        assert reverse_seen, "reverse-only behavior was not reflected in telemetry"

    client.send_json({"type": "stop"})
    deadline = time.time() + 2
    stop_seen = False
    while time.time() < deadline:
        message = client.receive_json()
        if (message.get("type") == "telemetry" and not message.get("sourceActive")
                and message["bridge"]["leftPwm"] == 0
                and message["bridge"]["rightPwm"] == 0):
            stop_seen = True
            break
    assert stop_seen, "stop command was not reflected in telemetry"
    client.close()
    mode = "blocked/reverse-only" if args.expect_blocked else "normal"
    print(f"Health, web app, WebSocket {mode} control, telemetry, and stop: PASS")


if __name__ == "__main__":
    main()
