#!/usr/bin/env python3
"""Frame format of the UART bootloader (see common/proto.h). Pure Python, no serial port needed."""
import zlib

SOF = 0xA5
PAYLOAD_MAX = 68
GAP_MS = 100

T_PING, T_ECHO = 0x01, 0x02
T_BEGIN, T_DATA, T_FINISH = 0x10, 0x11, 0x12
T_ACK, T_NACK = 0x06, 0x15

NACK_BAD_CRC, NACK_BAD_LEN, NACK_BAD_TYPE = 1, 2, 3
NACK_BAD_STATE, NACK_BAD_ARG, NACK_FLASH, NACK_BAD_IMAGE = 4, 5, 6, 7


def build_frame(ftype, seq, payload=b""):
    """SOF, TYPE, SEQ, LEN, payload, CRC32 (little-endian, over TYPE SEQ LEN payload)."""
    if len(payload) > PAYLOAD_MAX:
        raise ValueError("payload too long")
    body = bytes([ftype & 0xFF, seq & 0xFF, len(payload)]) + bytes(payload)
    return bytes([SOF]) + body + (zlib.crc32(body) & 0xFFFFFFFF).to_bytes(4, "little")


class Parser:
    """Same rules as proto_parser_feed in C. feed() returns None or a tuple:
       ("frame", type, seq, payload) / ("bad_crc", seq) / ("bad_len", seq)."""

    def __init__(self):
        self.state, self.last_ms, self.buf = "sof", 0, bytearray()
        self.type = self.seq = self.len = 0

    def feed(self, b, now_ms):
        if self.state != "sof" and (now_ms - self.last_ms) > GAP_MS:
            self.state = "sof"
        self.last_ms = now_ms
        if self.state == "sof":
            if b == SOF:
                self.state, self.buf = "header", bytearray()
            return None
        if self.state == "header":
            self.buf.append(b)
            if len(self.buf) < 3:
                return None
            self.type, self.seq, self.len = self.buf
            if self.len > PAYLOAD_MAX:
                self.state = "sof"
                return ("bad_len", self.seq)
            self.state = "payload" if self.len else "crc"
            self.buf = bytearray()
            return None
        if self.state == "payload":
            self.buf.append(b)
            if len(self.buf) >= self.len:
                self.payload, self.state, self.buf = bytes(self.buf), "crc", bytearray()
            return None
        # state == "crc"
        self.buf.append(b)
        if len(self.buf) < 4:
            return None
        self.state = "sof"
        payload = getattr(self, "payload", b"") if self.len else b""
        body = bytes([self.type, self.seq, self.len]) + payload
        ok = int.from_bytes(self.buf, "little") == (zlib.crc32(body) & 0xFFFFFFFF)
        return ("frame", self.type, self.seq, payload) if ok else ("bad_crc", self.seq)
