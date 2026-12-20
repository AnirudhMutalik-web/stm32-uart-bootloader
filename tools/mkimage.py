#!/usr/bin/env python3
"""Builds an app image: 16-byte header, padding to 512 bytes, then the firmware.
Usage: python3 tools/mkimage.py build/app.bin build/app_image.bin
Flash the result at 0x08004000: the header lands there, the firmware lands at 0x08004200."""
import struct
import sys
import zlib

MAGIC = 0x31495746          # the bytes "FWI1"
HEADER_AREA = 512
SIZE_MIN, SIZE_MAX = 64, 47616


def make_image(firmware):
    fw = bytes(firmware)
    fw += b"\xff" * (-len(fw) % 4)                 # pad to a multiple of 4 with 0xFF
    if not SIZE_MIN <= len(fw) <= SIZE_MAX:
        raise ValueError("firmware size %d is outside %d..%d" % (len(fw), SIZE_MIN, SIZE_MAX))
    header = struct.pack("<IIII", MAGIC, len(fw), zlib.crc32(fw) & 0xFFFFFFFF, 0)
    return header + b"\xff" * (HEADER_AREA - len(header)) + fw


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: mkimage.py firmware.bin image.bin")
    fw = open(sys.argv[1], "rb").read()
    img = make_image(fw)
    open(sys.argv[2], "wb").write(img)
    print("firmware %d bytes, crc32 0x%08X, image %d bytes" % (len(img) - HEADER_AREA, zlib.crc32(img[HEADER_AREA:]) & 0xFFFFFFFF, len(img)))
