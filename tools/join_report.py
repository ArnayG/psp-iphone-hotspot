#!/usr/bin/env python3
"""Show why a device could not join a Wi-Fi network, from a monitor-mode .pcap.

Prints only authentication and association messages. Network names and device
addresses are never shown. Usage: join_report.py recording.pcap
"""
import struct
import sys

NAMES = {0: "assocReq", 1: "assocResp", 2: "reassocReq", 3: "reassocResp",
         10: "disassoc", 11: "auth", 12: "deauth"}
STATUS = {0: "success", 17: "access point is full",
          18: "device lacks a speed the network requires"}


def elements(body):
    i = 0
    while i + 2 <= len(body) and i + 2 + body[i + 1] <= len(body):
        yield body[i], body[i + 2:i + 2 + body[i + 1]]
        i += 2 + body[i + 1]


def rates(body, required_only=False):
    found = [r for kind, data in elements(body) if kind in (1, 50) for r in data]
    return " ".join("%g" % ((r & 127) / 2) for r in found
                    if r & 128 or not required_only) or "none"


def frames(path):
    with open(path, "rb") as f:
        data = f.read()
    order = {b"\xd4\xc3\xb2\xa1": "<", b"\xa1\xb2\xc3\xd4": ">"}.get(data[:4])
    if not order:
        sys.exit("This is not a .pcap file.")
    if struct.unpack(order + "I", data[20:24])[0] != 127:
        sys.exit("This recording has no radio headers. Record in monitor mode.")
    pos, start = 24, None
    while pos + 16 <= len(data):
        sec, usec, size, _ = struct.unpack(order + "4I", data[pos:pos + 16])
        raw = data[pos + 16:pos + 16 + size]
        pos += 16 + size
        if len(raw) < 8:
            continue
        start = sec + usec / 1e6 if start is None else start
        length, present = struct.unpack("<HI", raw[2:8])
        offset, word = 8, present
        while word >> 31:
            word = struct.unpack("<I", raw[offset:offset + 4])[0]
            offset += 4
        flags = 0
        if present & 1:
            offset = (offset + 7) // 8 * 8 + 8
        if present & 2:
            flags = raw[offset]
        if flags & 0x40:  # damaged frame
            continue
        frame = raw[length:-4] if flags & 0x10 else raw[length:]
        if len(frame) >= 24 and not frame[0] & 0x0C:
            yield sec + usec / 1e6 - start, frame


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    beacons, joined, lines = {}, [], []
    for when, f in frames(sys.argv[1]):
        kind, to, sender, ap, body = f[0] >> 4, f[4:10], f[10:16], f[16:22], f[24:]
        if kind in (5, 8):
            beacons.setdefault(ap, body[12:])
        if kind not in NAMES:
            continue
        if ap not in joined:
            joined.append(ap)
        number = joined.index(ap) + 1
        way = "AP%d -> device" % number if sender == ap else "device -> AP%d" % number
        text = ""
        if f[1] & 0x40:
            text = "encrypted"
        elif kind == 11 and len(body) >= 6:
            text = "status %d" % struct.unpack("<H", body[4:6])
        elif kind in (0, 2):
            text = "rates " + rates(body[4 if kind == 0 else 10:])
        elif kind in (1, 3) and len(body) >= 4:
            code = struct.unpack("<H", body[2:4])[0]
            text = "status %d (%s)" % (code, STATUS.get(code, "see IEEE 802.11 status codes"))
        elif len(body) >= 2:
            text = "reason %d" % struct.unpack("<H", body[:2])
        lines.append("%8.3f  %-11s %-15s %s" % (when, NAMES[kind], way, text))
    if not lines:
        sys.exit("No join messages found. Check the channel and record again.")
    for number, ap in enumerate(joined, 1):
        if ap in beacons:
            print("AP%d requires %s Mbps" % (number, rates(beacons[ap], True)))
            print("AP%d supports %s Mbps" % (number, rates(beacons[ap])))
    print("\n".join(lines))


if __name__ == "__main__":
    main()
