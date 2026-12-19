#!/usr/bin/env python3
"""Prints what the board should print. Usage: python3 tests/expected_crc.py build/app.bin"""
import sys, zlib

app = open(sys.argv[1] if len(sys.argv) > 1 else "build/app.bin", "rb").read()
pattern = bytes((i * 7 + 1) & 0xFF for i in range(1024))
print("A  crc of 123456789      = 0x%08X" % zlib.crc32(b"123456789"))
print("B  crc of pattern 1024 B = 0x%08X" % zlib.crc32(pattern))
print("C  chained (313+711) crc = 0x%08X" % zlib.crc32(pattern[313:], zlib.crc32(pattern[:313])))
print("D  crc of app %d B      = 0x%08X" % (len(app), zlib.crc32(app)))
if len(app) != 840:
    print("WARNING: app.bin is not 840 bytes; board test uses 840")
