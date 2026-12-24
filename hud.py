import zlib
from check import HUD, digest
import struct, pathlib


def center(root, table=None):
    table = HUD if table is None else table
    done = {name for name, pair in table.items() if digest(root / name) == pair[1]}
    b = bytearray((root / "guiw10.chu").read_bytes())

    def get(fmt, o):
        return struct.unpack_from("<" + fmt, b, o)

    n, c, w = get("III", 8)

    def panels():
        for i in range(n):
            p = w + 28 * i
            id, x, y, a, h, bg, num, mos, start, flags = get("IhhhhHH8sHH", p)
            yield id, p, x, y, a, h, mos.decode().strip(chr(0)), [
                get("I", c + 8 * j)[0] for j in range(start, start + num)
            ]

    changes = {}

    def mos(data):
        return zlib.decompress(data[12:]) if data[:4] == b"MOSC" else data

    def tiles(d):
        W, H, C, R, T, P = struct.unpack_from("<4HII", d, 8)
        assert (W, C, T, P) == (1920, 30, 64, 24)
        for k in range(C * R):
            size = 64 * min(H - 64 * (k // C), 64)
            o = (
                P
                + 1028 * C * R
                + struct.unpack_from("<I", d, P + 1024 * C * R + 4 * k)[0]
            )
            assert o + size <= len(d)
            yield (d[P + k * 1024 : P + (k + 1) * 1024], d[o : o + size])

    count = 0
    for i, p, x, y, a, h, m, cs in panels():
        if a != 1920:
            assert i in (6, 9)
            struct.pack_into("<h", b, p + 4, x + 448)
        else:
            for o in cs:
                left = get("h", o + 4)[0]
                struct.pack_into("<h", b, o + 4, left + 448)
            f = m + ".mos"
            orig = (root / f).read_bytes()
            d = mos(orig)
            t = list(tiles(d))
            # Center the original 1024 px artwork: 448 px = 7 MOS tiles.
            rotated = [t[k // 30 * 30 + (k % 30 - 7) % 30] for k in range(len(t))]
            offsets = bytearray()
            pixels = bytearray()
            for pal, pix in rotated:
                offsets += struct.pack("<I", len(pixels))
                pixels += pix
            nd = d[:24] + b"".join(v[0] for v in rotated) + offsets + pixels
            assert list(tiles(nd)) == rotated and len(nd) == len(d)
            changes[f] = orig[:12] + zlib.compress(nd) if orig[:4] == b"MOSC" else nd
        count += len(cs)
    changes["guiw10.chu"] = bytes(b)
    if count != 99 or len(changes) != 9:
        raise ValueError("Unexpected HUD layout")
    for f, data in changes.items():
        if f not in done:
            (root / f).write_bytes(data)
    print("Centered", count, "HUD controls")
