#!/usr/bin/env python3
"""Parse 0xAA55 frames from a Wokwi serial log.

Usage:
    python3 tools/parse_frames.py serial.log

The parser is a byte-stream state machine: it handles split frames (half
packets), multiple frames in one read (sticky packets), and arbitrary text
before/between frames (the firmware prints a banner at boot).
"""
from __future__ import annotations

import sys
from pathlib import Path

HEADER = (0xAA, 0x55)
MAX_PAYLOAD = 8


def crc16_modbus(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0xA001
            else:
                crc >>= 1
    return crc & 0xFFFF


def parse_stream(data: bytes) -> dict:
    state = 0  # 0=AA 1=55 2=len 3=cmd 4=payload 5=crc_lo 6=crc_hi
    length = 0
    cmd = 0
    payload = bytearray()
    crc_rx = 0

    frames_ok = 0
    crc_err = 0
    frame_err = 0
    lost = 0
    seq_first = None
    seq_last = None
    expected = None

    for byte in data:
        if state == 0:
            if byte == HEADER[0]:
                state = 1
        elif state == 1:
            if byte == HEADER[1]:
                state = 2
            elif byte != HEADER[0]:
                state = 0
        elif state == 2:
            if 1 <= byte <= MAX_PAYLOAD:
                length = byte
                payload.clear()
                state = 3
            else:
                frame_err += 1
                state = 0
        elif state == 3:
            cmd = byte
            state = 4
        elif state == 4:
            payload.append(byte)
            if len(payload) >= length:
                state = 5
        elif state == 5:
            crc_rx = byte
            state = 6
        elif state == 6:
            crc_rx |= byte << 8
            body = bytes([length, cmd]) + bytes(payload)
            if crc16_modbus(body) != crc_rx:
                crc_err += 1
            elif length != 4 or cmd not in (0x01, 0x10):
                frame_err += 1
            else:
                frames_ok += 1
                seq = int.from_bytes(payload, "little")
                if seq_first is None:
                    seq_first = seq
                if expected is not None and seq != expected:
                    lost += (seq - expected) & 0xFFFFFFFF
                expected = (seq + 1) & 0xFFFFFFFF
                seq_last = seq
            state = 0

    return {
        "frames_ok": frames_ok,
        "crc_err": crc_err,
        "frame_err": frame_err,
        "lost": lost,
        "seq_first": seq_first,
        "seq_last": seq_last,
    }


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <serial.log>", file=sys.stderr)
        return 2

    path = Path(sys.argv[1])
    result = parse_stream(path.read_bytes())
    print(
        "frames_ok={frames_ok} crc_err={crc_err} frame_err={frame_err} "
        "lost={lost} seq_first={seq_first} seq_last={seq_last}".format(**result)
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
