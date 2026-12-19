"""Milestone 4 host test: talks to the board running pingtest over a serial port.
Run on Windows (needs bootproto.py in the same folder and:  py -m pip install pyserial):
    py ping_host.py COM3
Close PuTTY and CubeProgrammer first, because only one program can use the port. Exits 0 if every check passes."""
import sys, time
import bootproto as bp

T_PING, T_ECHO, T_ACK, T_NACK = 0x01, 0x02, 0x06, 0x15
NACK_BAD_CRC, NACK_BAD_LEN, NACK_BAD_TYPE = 1, 2, 3
TIMEOUT_S, MAX_TRIES = 0.5, 5


def transact(ser, frame, tries=MAX_TRIES, timeout=TIMEOUT_S):
    """Send one frame, wait for one answer. No answer within the timeout: send the same frame again."""
    for attempt in range(1, tries + 1):
        ser.reset_input_buffer()
        ser.write(frame)
        parser, end = bp.Parser(), time.monotonic() + timeout
        while time.monotonic() < end:
            b = ser.read(1)
            if not b:
                continue
            ev = parser.feed(b[0], int(time.monotonic() * 1000))
            if ev is not None:
                return ev, attempt
    return None, tries


def run(ser):
    results = []

    def check(name, ok, detail=""):
        results.append(ok)
        print(("PASS  " if ok else "FAIL  ") + name + ("" if ok else "   -> " + str(detail)))

    ev, n = transact(ser, bp.build_frame(T_PING, 1))
    check("PING gets an ACK with version 1", ev and ev[0] == "frame" and ev[1] == T_ACK and ev[2] == 1 and ev[3] == bytes([1, 0]), ev)
    print("      (answered after %d try)" % n if ev else "      (no answer: is pingtest running, and is the port free?)")

    for size in (0, 1, 5, 40, 68):
        data = bytes((i * 7 + size) & 0xFF for i in range(size))
        ev, _ = transact(ser, bp.build_frame(T_ECHO, 10 + size, data))
        check("ECHO of %d bytes comes back identical" % size, ev and ev[0] == "frame" and ev[1] == T_ACK and ev[2] == 10 + size and ev[3] == data, ev)

    for seq in (1, 1, 1):
        ev, _ = transact(ser, bp.build_frame(T_PING, seq))
    check("the same frame sent again is answered again", ev and ev[0] == "frame" and ev[1] == T_ACK and ev[2] == 1, ev)

    bad = bytearray(bp.build_frame(T_ECHO, 20, b"damaged"))
    bad[-1] ^= 0x01                                           # one bit wrong in the CRC
    ser.reset_input_buffer(); ser.write(bytes(bad))
    parser, end, ev = bp.Parser(), time.monotonic() + TIMEOUT_S, None
    while time.monotonic() < end and ev is None:
        b = ser.read(1)
        if b: ev = parser.feed(b[0], int(time.monotonic() * 1000))
    check("a damaged frame gets a NACK (bad CRC)", ev and ev[0] == "frame" and ev[1] == T_NACK and ev[3] == bytes([NACK_BAD_CRC]), ev)
    ev, _ = transact(ser, bp.build_frame(T_PING, 2))
    check("the next good frame still works after the damaged one", ev and ev[0] == "frame" and ev[1] == T_ACK and ev[2] == 2, ev)

    ev, _ = transact(ser, bytes([0xA5, T_ECHO, 3, 200]))      # header only, claims a 200-byte payload
    check("an impossible length gets a NACK (bad length)", ev and ev[0] == "frame" and ev[1] == T_NACK and ev[3] == bytes([NACK_BAD_LEN]), ev)

    ev, _ = transact(ser, bp.build_frame(0x55, 4))
    check("an unknown type gets a NACK (bad type)", ev and ev[0] == "frame" and ev[1] == T_NACK and ev[2] == 4 and ev[3] == bytes([NACK_BAD_TYPE]), ev)

    ser.write(bp.build_frame(T_ECHO, 5, b"never finished")[:6])   # half a frame, then silence
    time.sleep(0.2)
    ev, _ = transact(ser, bp.build_frame(T_PING, 6))
    check("a frame that stalls half-way is dropped; the next one works", ev and ev[0] == "frame" and ev[1] == T_ACK and ev[2] == 6, ev)

    print("\n%d of %d checks passed" % (sum(results), len(results)))
    return all(results)


if __name__ == "__main__":
    import serial
    port = sys.argv[1] if len(sys.argv) > 1 else "COM3"
    with serial.Serial(port, 115200, timeout=0.05) as ser:
        sys.exit(0 if run(ser) else 1)
