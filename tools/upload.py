#!/usr/bin/env python3
"""UART firmware uploader for the Milestone 6 STM32F103 bootloader."""
import argparse
import os
import struct
import sys
import time
import zlib

import serial
import bootproto as bp

NACK_NAMES = {
    bp.NACK_BAD_CRC:   "BAD_CRC",
    bp.NACK_BAD_LEN:   "BAD_LEN",
    bp.NACK_BAD_TYPE:  "BAD_TYPE",
    bp.NACK_BAD_STATE: "BAD_STATE",
    bp.NACK_BAD_ARG:   "BAD_ARG",
    bp.NACK_FLASH:     "FLASH",
    bp.NACK_BAD_IMAGE: "BAD_IMAGE",
}


def now_ms():
    return int(time.monotonic() * 1000)


def xfer(ser, parser, ftype, seq, payload=b"", timeout_s=1.0, retries=5):
    frame = bp.build_frame(ftype, seq, payload)
    for attempt in range(1, retries + 1):
        ser.write(frame)
        ser.flush()
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            data = ser.read(ser.in_waiting or 1)
            if not data:
                continue
            t = now_ms()
            for b in data:
                ev = parser.feed(b, t)
                if ev is None or ev[0] != "frame":
                    continue
                _, rtype, rseq, rpay = ev
                if rtype == bp.T_ACK and rseq == seq:
                    return rpay
                if rtype == bp.T_NACK and rseq == seq:
                    code = rpay[0] if rpay else -1
                    raise RuntimeError(f"NACK ({NACK_NAMES.get(code, code)}) on type 0x{ftype:02X} seq {seq}")
        if attempt < retries:
            print(f"  timeout on seq {seq}, retry {attempt}/{retries - 1}...")
    raise RuntimeError(f"no ACK for type 0x{ftype:02X} seq {seq}")


def wait_for_boot(ser, parser, wait_s=15.0):
    print("Waiting for bootloader (press Reset on the Blue Pill if needed)...")
    deadline = time.monotonic() + wait_s
    seq = 0
    while time.monotonic() < deadline:
        seq = (seq + 1) & 0xFF
        ser.write(bp.build_frame(bp.T_PING, seq))
        ser.flush()
        step_end = time.monotonic() + 0.15
        while time.monotonic() < step_end:
            data = ser.read(ser.in_waiting or 1)
            if not data:
                continue
            t = now_ms()
            for b in data:
                ev = parser.feed(b, t)
                if ev and ev[0] == "frame" and ev[1] == bp.T_ACK and ev[2] == seq:
                    ver = ev[3][0] if ev[3] else 0
                    print(f"Connected: bootloader protocol v{ver}")
                    return seq
    raise RuntimeError("timed out waiting for bootloader PING response")


def main():
    ap = argparse.ArgumentParser(description="Upload raw app.bin over UART to the STM32 bootloader.")
    ap.add_argument("port", help="Serial port (e.g. COM3)")
    ap.add_argument("firmware", help="Path to raw app.bin")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--abort-after", type=int, default=0,
                    help="Stop after N DATA chunks to simulate an interrupted update")
    ap.add_argument("--bad-crc", action="store_true",
                    help="Send a wrong firmware CRC in BEGIN (test: the bootloader must refuse the image)")
    args = ap.parse_args()

    with open(args.firmware, "rb") as f:
        fw = f.read()
    if len(fw) % 4 != 0:
        fw += b"\xFF" * (4 - (len(fw) % 4))
    fw_size = len(fw)
    fw_crc = zlib.crc32(fw) & 0xFFFFFFFF
    if args.bad_crc:
        fw_crc ^= 1
        print("TEST MODE: sending a wrong CRC on purpose")
    print(f"Firmware: {os.path.basename(args.firmware)} ({fw_size} bytes, crc32 0x{fw_crc:08X})")

    parser = bp.Parser()
    with serial.Serial(args.port, args.baud, timeout=0.05) as ser:
        seq = wait_for_boot(ser, parser)

        seq = (seq + 1) & 0xFF
        print("Sending BEGIN (setting update flag & erasing app pages)...")
        xfer(ser, parser, bp.T_BEGIN, seq, struct.pack("<II", fw_size, fw_crc), timeout_s=3.0)

        chunk_size = 64
        chunks = (fw_size + chunk_size - 1) // chunk_size
        for i in range(chunks):
            off = i * chunk_size
            chunk = fw[off:off + chunk_size]
            seq = (seq + 1) & 0xFF
            xfer(ser, parser, bp.T_DATA, seq, struct.pack("<I", off) + chunk, timeout_s=1.0)
            if (i + 1) % 8 == 0 or (i + 1) == chunks:
                print(f"  sent {min(off + len(chunk), fw_size)}/{fw_size} bytes ({i + 1}/{chunks} chunks)")
            if args.abort_after > 0 and (i + 1) >= args.abort_after:
                print(f"Aborted intentionally after {i + 1} chunks (update flag left set).")
                return 0

        seq = (seq + 1) & 0xFF
        print("Sending FINISH (writing header, verifying CRC32, clearing flag)...")
        xfer(ser, parser, bp.T_FINISH, seq, b"", timeout_s=2.0)
        print("Upload OK! Bootloader verified image, cleared flag, and started app.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as e:
        print(f"ERROR: {e}", file=sys.stderr)
        sys.exit(1)
