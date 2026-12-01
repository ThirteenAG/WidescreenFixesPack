#!/usr/bin/env python3
"""Static check only: toggle IMAGE_FILE_LARGE_ADDRESS_AWARE in memory.
No executable is written, launched or distributed. A flag-only comparison
is not equivalent to running every third-party 4GB patch.
"""
import hashlib
import struct
import sys
from pathlib import Path

EXPECTED = '71a445c90cacc28bca6c4cde3468d65012bafab8bef9e0a9ae8f3d5299b30730'
SITES = {
    0x1bf8ae: '8a 15 f9 7e 64 00',
    0x1bf8c2: 'f6 da 1b d2 83 e2 02',
    0x1bf8f6: '8a 0d f2 7e 64 00 88 4c 24 45',
    0x1e3d80: 'e8 5b 6a 00 00',
    0x1ea858: '8b 4e 08 57 e8 ff f4 ff ff',
    0x1e9d60: '53 56 57 8b f9 8b 47 08',
}

def check(b):
    pe = struct.unpack_from('<I', b, 0x3c)[0]
    assert b[pe:pe+4] == b'PE\0\0'
    machine, sections, stamp = struct.unpack_from('<HHI', b, pe+4)
    opt = pe+24
    assert machine == 0x14c
    assert stamp == 0x72454562
    assert struct.unpack_from('<I', b, opt+56)[0] == 0x2dad76
    table = opt+struct.unpack_from('<H', b, pe+20)[0]
    for rva, sig in SITES.items():
        expected = bytes.fromhex(sig)
        for i in range(sections):
            _, va, size, raw = struct.unpack_from('<IIII', b, table+40*i+8)
            if va <= rva and rva+len(expected) <= va+size:
                offset = raw+rva-va
                assert b[offset:offset+len(expected)] == expected, hex(rva)
                break
        else:
            raise AssertionError(hex(rva))
    return pe+22, struct.unpack_from('<H', b, pe+22)[0]

b = bytearray(Path(sys.argv[1]).read_bytes())
assert hashlib.sha256(b).hexdigest() == EXPECTED, 'Unexpected reference Game.exe'
offset, flags = check(b)
print(f'Reference: SHA256={EXPECTED}; Characteristics=0x{flags:04X}; LAA={bool(flags & 0x20)}')
for enabled in (False, True):
    copy = bytearray(b)
    struct.pack_into('<H', copy, offset, (flags & ~0x20) | (0x20 if enabled else 0))
    check(copy)
    assert copy[:offset] == b[:offset] and copy[offset+2:] == b[offset+2:]
    print(f'PASS: LAA={enabled}; PE identity gate and {len(SITES)} Game.exe code signatures unchanged')
# Test unsigned x86 address encoding, not an actual loader simulation.
for g, l, hook in ((0x00400000, 0x10000000, 0x51000000), (0x00400000, 0x00e10000, 0x51000000), (0x80400000, 0x90000000, 0xf1000000), (0xe0000000, 0x10000000, 0x20000000)):
    source = g + 0x247ef2
    patch = b'\x8b\x0d' + struct.pack('<I', source) + b'\x90'
    assert struct.unpack_from('<I', patch, 2)[0] == source and len(patch) == 7
    at = g + 0x1ea85c
    rel = (hook - (at + 5)) & 0xffffffff
    assert (at + 5 + rel) & 0xffffffff == hook
    operand = struct.pack('<I', l + 0x1c55e5)
    assert struct.unpack('<I', operand)[0] == l + 0x1c55e5
    print(f'PASS: unsigned x86 operands/rel32; Game={g:08X}, LS3DF={l:08X}, hook={hook:08X}')
print('STATIC ONLY: no Windows runtime, no allocation above 2 GiB exercised.')
