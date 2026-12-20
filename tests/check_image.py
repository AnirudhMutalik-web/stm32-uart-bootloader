#!/usr/bin/env python3
"""Damages app images in many ways and checks that the C image check (build/host/image_tool)
gives the answer the rules say, and agrees with a Python copy of the rules.
Run from the repo folder:  python3 tests/check_image.py   (build image_tool first)"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import mkimage

TOOL = sys.argv[1] if len(sys.argv) > 1 else "build/host/image_tool"
OK, EMPTY, MAGIC, SIZE, RESERVED, CRC, STACK, RESET = range(8)
NAMES = ["ok", "empty", "magic", "size", "reserved", "crc", "stack", "reset"]
FW_ADDR, SIZE_MAX, AREA = 0x08004200, 47616, 512
random.seed(99)
checks = failed = 0
tmp = tempfile.mkdtemp()


def c_check(img):
    path = os.path.join(tmp, "img.bin")
    with open(path, "wb") as f:
        f.write(img)
    out = subprocess.run([TOOL, path], capture_output=True, text=True).stdout.split()
    return int(out[0])


def py_check(img):
    flash = (img + b"\xff" * (AREA + SIZE_MAX))[:AREA + SIZE_MAX]       # flash never written reads 0xFF
    magic, size, crc, rsv = struct.unpack_from("<IIII", flash, 0)
    if magic == 0xFFFFFFFF:
        return EMPTY
    if magic != mkimage.MAGIC:
        return MAGIC
    if size < 64 or size > SIZE_MAX or size % 4:
        return SIZE
    if rsv:
        return RESERVED
    fw = flash[AREA:AREA + size]
    if zlib.crc32(fw) & 0xFFFFFFFF != crc:
        return CRC
    sp, reset = struct.unpack_from("<II", fw, 0)
    if sp <= 0x20000000 or sp > 0x20005000 or sp % 4:
        return STACK
    if not reset & 1:
        return RESET
    target = reset & ~1
    if target < FW_ADDR or target >= FW_ADDR + size:
        return RESET
    return OK


def expect(name, img, want):
    global checks, failed
    checks += 1
    got, ref = c_check(img), py_check(img)
    if got != want or ref != want:
        failed += 1
        print("FAIL %s: C says %s, Python says %s, rules say %s" % (name, NAMES[got], NAMES[ref], NAMES[want]))


def firmware(n, sp=0x20005000, reset=None):
    if reset is None:
        reset = FW_ADDR + 0xEC + 1
    return struct.pack("<II", sp, reset) + bytes(random.getrandbits(8) for _ in range(n - 8))


def set32(img, off, val):
    b = bytearray(img)
    b[off:off + 4] = struct.pack("<I", val & 0xFFFFFFFF)
    return bytes(b)


# 1. good images
good = mkimage.make_image(firmware(840))
expect("good image 840 B", good, OK)
expect("firmware of 838 B is padded and accepted", mkimage.make_image(firmware(838)), OK)
expect("smallest firmware (64 B)", mkimage.make_image(firmware(64, reset=FW_ADDR + 9)), OK)
expect("largest firmware (47616 B)", mkimage.make_image(firmware(47616)), OK)
expect("garbage in the unused header area is ignored", good[:100] + b"\x00\x12" + good[102:], OK)
if os.path.exists("build/app.bin"):
    expect("your real build/app.bin", mkimage.make_image(open("build/app.bin", "rb").read()), OK)

# 2. nothing flashed, or the header never written
expect("all 0xFF (empty flash)", b"", EMPTY)
expect("header erased but firmware present", b"\xff" * 16 + good[16:], EMPTY)

# 3. header damage
for i in range(4):
    expect("magic byte %d wrong" % i, good[:i] + bytes([good[i] ^ 0x40]) + good[i + 1:], MAGIC)
for size in (0, 4, 60, 842, 47620, 0xFFFFFFFE, 0x80000000):
    expect("size field %d" % size, set32(good, 4, size), SIZE)
expect("size field 836 (shorter, old CRC)", set32(good, 4, 836), CRC)
expect("size field 844 (longer, old CRC)", set32(good, 4, 844), CRC)
expect("reserved word = 1", set32(good, 12, 1), RESERVED)
for bit in range(32):
    expect("CRC field bit %d flipped" % bit, set32(good, 8, struct.unpack_from("<I", good, 8)[0] ^ (1 << bit)), CRC)
expect("image cut short (rest of flash reads 0xFF)", good[:AREA + 400], CRC)

# 4. firmware damage: every bit of the first 64 bytes, plus 300 random bits elsewhere
for byte in range(64):
    for bit in range(8):
        b = bytearray(good); b[AREA + byte] ^= 1 << bit
        expect("firmware byte %d bit %d flipped" % (byte, bit), bytes(b), CRC)
for _ in range(300):
    pos = random.randrange(AREA + 64, len(good))
    b = bytearray(good); b[pos] ^= 1 << random.randrange(8)
    expect("random firmware bit at %d flipped" % pos, bytes(b), CRC)

# 5. bad vector table, but with a correct CRC (the CRC alone would not catch these)
for name, sp, want in [("sp = 0", 0, STACK), ("sp = RAM start", 0x20000000, STACK), ("sp one word above RAM", 0x20005004, STACK),
                       ("sp in flash", 0x08004200, STACK), ("sp not 4-byte aligned", 0x20004FFE, STACK),
                       ("sp = top of RAM", 0x20005000, OK), ("sp = lowest allowed", 0x20000004, OK)]:
    expect(name, mkimage.make_image(firmware(840, sp=sp)), want)
for name, reset, want in [("reset address even", FW_ADDR + 0xEC, RESET), ("reset = 0", 0, RESET),
                          ("reset below firmware", 0x08000101, RESET), ("reset = 0xFFFFFFFF", 0xFFFFFFFF, RESET),
                          ("reset just past the end", (FW_ADDR + 840) | 1, RESET),
                          ("reset inside the header area", 0x08004101, RESET),
                          ("reset in last firmware word", (FW_ADDR + 838) | 1, OK), ("reset at firmware start", FW_ADDR | 1, OK)]:
    expect(name, mkimage.make_image(firmware(840, reset=reset)), want)

# 6. random damage: C and Python agree, and only an undamaged image is accepted
for _ in range(400):
    b = bytearray(good)
    for _k in range(random.randrange(1, 4)):
        b[random.randrange(AREA + 120)] = random.getrandbits(8)
    got, ref = c_check(bytes(b)), py_check(bytes(b))
    checks += 1
    if got != ref:
        failed += 1
        print("FAIL random damage: C says %s, Python says %s" % (NAMES[got], NAMES[ref]))
    checks += 1
    if got == OK and bytes(b)[:16] != good[:16] and bytes(b)[AREA:] != good[AREA:]:
        failed += 1
        print("FAIL random damage was accepted")

print("%d checks, %d failed" % (checks, failed))
sys.exit(1 if failed else 0)
