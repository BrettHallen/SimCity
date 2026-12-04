#!/usr/bin/env python3
"""usage: make_nex.py MAIN.BIN OUT.NEX PAGE:FILE ...   MAIN.BIN runs at A000h (8K pages 5 and 0)"""
import struct, sys
from pathlib import Path
code = Path(sys.argv[1]).read_bytes()
if len(code) > 0xA000 and not any(code[:0xA000]):   # zxbasm writes the image from address 0
    code = code[0xA000:]
assert len(code) <= 16384 - 0x200, "program too long"
pages = {5: code[:8192].ljust(8192, b"\0"), 0: code[8192:].ljust(8192, b"\0")}
for a in sys.argv[3:]:
    p, f = a.split(":", 1)
    data = Path(f).read_bytes()
    for k in range(0, len(data), 8192):
        q = int(p) + k // 8192
        assert q not in pages, f"page {q} twice"
        pages[q] = data[k:k + 8192].ljust(8192, b"\0")
h = bytearray(512)
h[0:8] = b"NextV1.2"
banks = sorted({p // 2 for p in pages})
h[9] = len(banks)
struct.pack_into("<HH", h, 12, 0xDE00, 0xA000)
for b in banks: h[18 + b] = 1
h[135:138] = bytes([3, 1, 5])
out = bytes(h)
for b in [5, 2, 0, 1, 3, 4] + list(range(6, 112)):
    if b in banks:
        out += pages.get(2 * b, bytes(8192)) + pages.get(2 * b + 1, bytes(8192))
Path(sys.argv[2]).write_bytes(out)
print(sys.argv[2], len(out), "bytes")
