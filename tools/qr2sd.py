#!/usr/bin/env python3
"""The text of the QR codes of a mission, as the file that the game reads from the folder TENCHU of a SD card.
    python3 tools/qr2sd.py codes.txt /media/sd/TENCHU     # codes.txt: all of the codes of a mission, in any order"""
import pathlib
import re
import struct
import sys


def unpack(raw):
    """As TrialUnpack(), in trial.c"""
    out, at = bytearray(), 0
    while at < len(raw):
        code, at = raw[at], at + 1
        if code < 128:
            out += raw[at:at + code + 1]
            at += code + 1
        else:
            back, at = raw[at] | raw[at + 1] << 8, at + 2
            if not 0 < back <= len(out):
                raise ValueError('the mission is not right')
            for _ in range((code & 127) + 3):
                out.append(out[-back])
    return bytes(out)


def mission(text):
    found, checks, totals = {}, set(), set()
    for part, parts, check, data in re.findall(r'(?:TENCHU |#)(\d+)/(\d+)[ /]([0-9A-F]{8})[ /]([0-9A-V]+)', text):
        found[int(part)] = data
        checks.add(check)
        totals.add(int(parts))
    if len(checks) != 1 or len(totals) != 1:
        raise ValueError('no codes, or of more than one mission')
    missing = [i for i in range(1, totals.pop() + 1) if i not in found]
    if missing:
        raise ValueError(f'codes that are missing: {missing}')
    bits = ''.join(f'{int(letter, 32):05b}' for i in sorted(found) for letter in found[i])
    raw = bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits) // 8 * 8, 8))
    # up to 4 bits are left over, so there is never a byte too many
    check = 2166136261
    for byte in raw:
        check = (check ^ byte) * 16777619 & 0xFFFFFFFF
    if f'{check:08X}' not in checks:
        raise ValueError('some letter is wrong: scan it again')
    return raw


def vmu_file(raw):
    """As SaveFile(), in main.c, and vmu_pkg_build() of KallistiOS"""
    data = unpack(raw)
    if len(data) != 0x1D3C:
        raise ValueError('the mission is not right')
    icon = bytearray(512)
    for i in range(1024):
        x, y = abs(2 * (i % 32) - 31), abs(2 * (i // 32) - 31)
        icon[i // 2] |= (x * y < 60 and x * x + y * y > 30) << (0 if i & 1 else 4)
    head = struct.pack('<16s32s16s4HI20x16H', b'TENCHU'.ljust(16), b'QR'.ljust(32), b'TENCHU', 1, 0, 0, 0, len(raw), 0xF000, 0xFFFF, *[0] * 14)
    out, crc = bytearray(head + icon + raw), 0
    for byte in out:
        crc ^= byte << 8
        for _ in range(8):
            crc = (crc << 1 ^ (0x1021 if crc & 0x8000 else 0)) & 0xFFFF
    out[0x46:0x48] = struct.pack('<H', crc)
    out += bytes(-len(out) % 512)
    return f'TM{struct.unpack_from("<I", data)[0]:07x}.VMS', bytes(out)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    try:
        name, out = vmu_file(mission(pathlib.Path(sys.argv[1]).read_text()))
    except (ValueError, IndexError) as error:
        sys.exit(f'{sys.argv[1]}: {error}')
    to = pathlib.Path(sys.argv[2])
    to.mkdir(parents=True, exist_ok=True)
    (to / name).write_bytes(out)
    print(to / name)
