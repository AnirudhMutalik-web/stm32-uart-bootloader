#!/usr/bin/env python3
"""Compares our C crc32_update with Python's zlib.crc32 on many inputs."""
import os, random, subprocess, sys, tempfile, zlib

TOOL = sys.argv[1] if len(sys.argv) > 1 else "build/crc32_file"
random.seed(12345)
sizes = [0, 1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 255, 256, 257, 1000, 1024, 4096, 48128]
cases = [(b"123456789", "check string")]
cases += [(bytes(random.getrandbits(8) for _ in range(n)), f"random {n} bytes") for n in sizes]
cases += [(b"\x00" * 1024, "1 KB of zeros"), (b"\xff" * 1024, "1 KB of 0xFF")]

bad = 0
for data, name in cases:
    with tempfile.NamedTemporaryFile(delete=False) as t:
        t.write(data); path = t.name
    want = zlib.crc32(data) & 0xFFFFFFFF
    splits = [None] + ([random.randrange(len(data) + 1)] if data else [])
    for sp in splits:
        cmd = [TOOL, path] + ([str(sp)] if sp is not None else [])
        got = int(subprocess.check_output(cmd).strip(), 16)
        ok = got == want
        bad += (not ok)
        print(("PASS" if ok else "FAIL"), name, ("" if sp is None else f"(split at {sp})"),
              f"got={got:08x} want={want:08x}")
    os.unlink(path)
print("known value: crc32('123456789') =", hex(zlib.crc32(b"123456789")), "(standard check value is 0xcbf43926)")
total = sum(1 + (1 if d else 0) for d, _ in cases)
print(f"{total} checks, {bad} failed")
sys.exit(1 if bad else 0)
