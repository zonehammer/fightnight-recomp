#!/usr/bin/env python3
"""Take default.xexp out of your Fight Night Champion Title Update #2.

Usage: title_update.py <title update package, or a zip of it> <default.xexp to write>

The package is the file an Xbox 360 downloads (STFS, "LIVE"). XenonRecomp applies
the default.xexp in it to the disc's default.xex. Only Title Update #2 for the
disc the recomp is made from is accepted: the addresses in the code are its own.
"""
import hashlib
import os
import struct
import sys
import zipfile

TITLE_ID, MEDIA_ID, TITLE_UPDATE = 0x45410915, 0x2DC50868, 0x000B0000
XEXP_SHA1 = "f0b4ee711583f7d34c00f246eb71838a4bfc2783"


def packages(path):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            for i in z.infolist():
                if not i.is_dir() and i.file_size < 64 << 20:
                    yield z.read(i)
    else:
        with open(path, "rb") as f:
            yield f.read()


def read_file(b, wanted):
    """One file of an STFS package's root folder."""
    first = (struct.unpack_from(">I", b, 0x340)[0] + 0xFFF) & ~0xFFF
    tables = 1 if b[0x37B] & 1 else 2               # hash tables kept per level
    count, = struct.unpack_from("<H", b, 0x37C)
    block = int.from_bytes(b[0x37E:0x381], "little")

    def offset(n):
        at, base = n, 0xAA
        for _ in range(3):
            at += (n + base) // base * tables
            if n < base:
                break
            base *= 0xAA
        return first + (at << 12)

    def following(n):
        t = offset(n - n % 0xAA) - 0x1000 * tables + n % 0xAA * 0x18
        return int.from_bytes(b[t + 0x15:t + 0x18], "big")

    for _ in range(count):
        table = offset(block)
        block = following(block)
        for e in range(table, table + 0x1000, 0x40):
            if b[e:e + (b[e + 40] & 0x3F)].decode("latin1").lower() != wanted:
                continue
            size, n, out = struct.unpack_from(">I", b, e + 52)[0], int.from_bytes(b[e + 47:e + 50], "little"), bytearray()
            while len(out) < size:
                out += b[offset(n):offset(n) + 0x1000]
                n = n + 1 if b[e + 40] & 0x40 else following(n)
            return bytes(out[:size])
    return None


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1:]
    if not os.path.isfile(src):
        sys.exit(f"{src}: no such file")
    why = "there is no Xbox 360 package in it"
    for b in packages(src):
        if b[:4] not in (b"LIVE", b"PIRS", b"CON ") or len(b) < 0x1000:
            continue
        kind, = struct.unpack_from(">I", b, 0x344)
        media, _, _, title = struct.unpack_from(">4I", b, 0x354)
        if title != TITLE_ID or kind != TITLE_UPDATE:
            why = "it isn't a Fight Night Champion title update"
            continue
        if media != MEDIA_ID:
            why = f"it's for another edition of the disc (media ID {media:08X}, not {MEDIA_ID:08X})"
            continue
        xexp = read_file(b, "default.xexp")
        if not xexp or hashlib.sha1(xexp).hexdigest() != XEXP_SHA1:
            why = "it isn't Title Update #2 (the newer one), which the recomp needs"
            continue
        if os.path.exists(dst) and open(dst, "rb").read() == xexp:
            print(f"Title Update #2: already in {dst}")
            return      # and default_tu2.xex, made from it, stays
        os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(xexp)
        # XenonRecomp makes this from the two; an old one would be used as it is.
        patched = os.path.join(os.path.dirname(os.path.abspath(dst)), "default_tu2.xex")
        if os.path.exists(patched):
            os.remove(patched)
        print(f"Title Update #2: {dst}")
        return
    sys.exit(f"{src} can't be used: {why}.")


if __name__ == "__main__":
    main()
