#!/usr/bin/env python3
"""Genera el corpus semilla de fuzz_save: saves EWSV válidos v1..v6 (tests/fuzz/corpus/save).

Uso: python3 tools/gen_save_corpus.py [directorio_salida]
Formato: ver engine/game/save.hpp. CRC-32 estándar (zlib), igual que map/crc32.hpp.
"""
import os
import struct
import sys
import zlib

BIND_N = 8
# Controles por defecto (n = 8, cada uno: u16 key0, u16 key1, u8 pad0, u8 pad1).
BIND_DEFAULT = bytes.fromhex(
    "0807014100ffff06014400ffff09015700ffff08015300ffff20005a0000054500580002014300540104035200ffffffff"
)


def payload(ver, mapname, ck, flags, vol, active, abilities=0, hero=0, visited=0, elapsed=0.0,
            best_score=0, best_hero=0, best_name=""):
    n = len(active)
    p = bytes([len(mapname)]) + mapname.encode() + struct.pack("<hBfH", ck, flags, vol, n)
    bits = bytearray((n + 7) // 8)
    for i, a in enumerate(active):
        if a:
            bits[i // 8] |= 1 << (i % 8)
    p += bytes(bits)
    if ver >= 2:
        p += BIND_DEFAULT
    if ver >= 3:
        p += struct.pack("<I", abilities)
    if ver >= 4:
        p += bytes([hero])
    if ver >= 5:
        p += struct.pack("<IIf", visited & 0xFFFFFFFF, visited >> 32, elapsed)
    if ver >= 6:
        bn = best_name.encode()
        p += struct.pack("<IBB", best_score, best_hero, len(bn)) + bn
    return p


def save(ver, **kw):
    pl = payload(ver, **kw)
    b = b"EWSV" + struct.pack("<HHI", ver, 0, len(pl)) + pl
    return b + struct.pack("<I", zlib.crc32(b) & 0xFFFFFFFF)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "tests", "fuzz", "corpus", "save")
    os.makedirs(out, exist_ok=True)
    act = [1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0, 1]  # 21 entidades
    seeds = {
        "gen_v1.ewsv": save(1, mapname="slice", ck=-1, flags=0, vol=0.8, active=act),
        "gen_v2.ewsv": save(2, mapname="slice", ck=10, flags=2, vol=0.3, active=act),
        "gen_v3.ewsv": save(3, mapname="slice", ck=10, flags=1, vol=1.0, active=act, abilities=0x3),
        "gen_v4.ewsv": save(4, mapname="slice", ck=3, flags=0, vol=0.5, active=act, abilities=0xF, hero=2),
        "gen_v5.ewsv": save(5, mapname="world", ck=5, flags=0, vol=0.8, active=act * 3,
                            abilities=0xF, hero=1, visited=0x000000FF00FF00F1, elapsed=1234.5),
        "gen_v5_hard.ewsv": save(5, mapname="world", ck=-1, flags=5, vol=0.0, active=[1] * 9,
                                 abilities=0, hero=0, visited=1, elapsed=0.0),
        "gen_v5_vacio.ewsv": save(5, mapname="a", ck=-1, flags=0, vol=0.8, active=[]),
        "gen_v6.ewsv": save(6, mapname="world", ck=5, flags=0, vol=0.8, active=act * 3,
                            abilities=0xF, hero=2, visited=0x000000FF00FF00F1, elapsed=420.5,
                            best_score=9450, best_hero=2, best_name="FEDE"),
    }
    for name, data in seeds.items():
        with open(os.path.join(out, name), "wb") as f:
            f.write(data)
    print(f"{len(seeds)} saves en {os.path.normpath(out)}")


if __name__ == "__main__":
    main()
