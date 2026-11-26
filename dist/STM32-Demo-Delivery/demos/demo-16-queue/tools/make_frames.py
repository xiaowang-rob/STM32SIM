#!/usr/bin/env python3
"""Generate 300 raw 0xAA55 frames for wokwi-cli --interactive.

Usage:
    python3 tools/make_frames.py > frames.txt
    wokwi-cli . --interactive < frames.txt
"""
import sys


def crc16_modbus(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc & 0xFFFF


def main() -> int:
    for seq in range(300):
        payload = seq.to_bytes(4, "little")
        body = bytes([4, 0x01]) + payload
        crc = crc16_modbus(body)
        frame = b"\xaa\x55" + body + crc.to_bytes(2, "little")
        sys.stdout.buffer.write(frame)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
