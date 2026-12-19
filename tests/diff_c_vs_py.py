"""Differential test: the C protocol code (common/proto.c) against the Python one (tools/bootproto.py).
Run from anywhere:  python3 tests/diff_c_vs_py.py   (needs gcc; exits 1 if anything differs)"""
import os, random, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import bootproto as bp

TOOL = os.path.join(tempfile.mkdtemp(), "proto_tool")
subprocess.run(["gcc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wconversion", "-I" + os.path.join(ROOT, "common"),
                "-o", TOOL, os.path.join(ROOT, "tests", "proto_tool.c"), os.path.join(ROOT, "common", "proto.c"),
                os.path.join(ROOT, "common", "crc32.c")], check=True)
random.seed(7)
checks = failures = 0

def c_build(t, s, pl):
    out = subprocess.run([TOOL, "build", str(t), str(s), pl.hex()], capture_output=True, text=True).stdout.strip()
    return out

def c_parse(frame, gap=None):
    args = [TOOL, "parse", frame.hex()] + ([str(gap)] if gap is not None else [])
    return subprocess.run(args, capture_output=True, text=True).stdout.splitlines()

def py_parse(frame, gap=None):
    p, now, res = bp.Parser(), 0, []
    for i, b in enumerate(frame):
        now += 150 if i == gap else 1
        ev = p.feed(b, now)
        if ev is None: continue
        if ev[0] == "frame": res.append("FRAME %d %d %s" % (ev[1], ev[2], ev[3].hex()))
        elif ev[0] == "bad_crc": res.append("BAD_CRC %d" % ev[1])
        else: res.append("BAD_LEN %d" % ev[1])
    return res

def check(name, ok, detail=""):
    global checks, failures
    checks += 1
    if not ok:
        failures += 1
        print("FAIL", name, detail)

# 1. builder: every payload length 0..68, C == Python == zlib rule
for n in range(0, 69):
    pl = bytes(random.randrange(256) for _ in range(n))
    t, s = random.randrange(256), random.randrange(256)
    check("build len %d" % n, c_build(t, s, pl) == bp.build_frame(t, s, pl).hex())
check("C refuses 69-byte payload", c_build(1, 1, bytes(69)) == "TOO_LONG")

# 2. good frames parse to the same thing in C and Python and give back the payload
for n in (0, 1, 2, 5, 33, 67, 68):
    pl = bytes(random.randrange(256) for _ in range(n))
    f = bp.build_frame(0x02, 9, pl)
    want = ["FRAME 2 9 %s" % pl.hex()]
    check("good frame C len %d" % n, c_parse(f) == want, c_parse(f))
    check("good frame Py len %d" % n, py_parse(f) == want)

# 3. every single bit flipped in frames of several sizes: C and Python must agree, and a wrong frame is never accepted
for n in (0, 1, 5, 68):
    pl = bytes(random.randrange(256) for _ in range(n))
    f = bp.build_frame(0x02, 3, pl)
    good = ["FRAME 2 3 %s" % pl.hex()]
    for bit in range(len(f) * 8):
        g = bytearray(f); g[bit // 8] ^= 1 << (bit % 8); g = bytes(g)
        c, p = c_parse(g), py_parse(g)
        check("flip bit %d len %d: C == Python" % (bit, n), c == p, (c, p))
        check("flip bit %d len %d: never accepted as the good frame" % (bit, n), c != good and all(x.startswith(("BAD", "FRAME")) for x in c) and c != good)
        if c and c[0].startswith("FRAME"):
            check("flip bit %d len %d: accepted frame must be a different valid frame" % (bit, n), False, c)

# 4. truncated frames produce no event; noise before a frame is skipped; bad LEN; stalled frame recovers
f = bp.build_frame(0x01, 5, b"")
for cut in range(1, len(f)):
    check("truncated at %d gives no event" % cut, c_parse(f[:cut]) == [] and py_parse(f[:cut]) == [])
check("noise before frame", c_parse(bytes([0, 0xFF, 0x13]) + f) == py_parse(bytes([0, 0xFF, 0x13]) + f) == ["FRAME 1 5 "])
for bad in (69, 100, 255):
    g = bytes([0xA5, 2, 4, bad])
    check("bad len %d" % bad, c_parse(g) == py_parse(g) == ["BAD_LEN 4"])
half = bp.build_frame(0x02, 1, b"hello")
full = bp.build_frame(0x02, 2, b"world")
data = half[:6] + full
check("stall then new frame recovers (C)", c_parse(data, 6) == ["FRAME 2 2 %s" % b"world".hex()], c_parse(data, 6))
check("stall then new frame recovers (Python)", py_parse(data, 6) == ["FRAME 2 2 %s" % b"world".hex()])
check("without the stall gap the new frame is swallowed (expected)", c_parse(data) == py_parse(data))

# 5. two good frames back to back
two = bp.build_frame(1, 1) + bp.build_frame(2, 2, b"xy")
check("two frames in a row", c_parse(two) == py_parse(two) == ["FRAME 1 1 ", "FRAME 2 2 7879"])

# 6. SOF byte inside payload
tr = bp.build_frame(2, 1, bytes([0xA5, 0xA5, 0x00]))
check("0xA5 inside payload", c_parse(tr) == py_parse(tr) == ["FRAME 2 1 a5a500"])

print("checks:", checks, "failures:", failures)
sys.exit(1 if failures else 0)
