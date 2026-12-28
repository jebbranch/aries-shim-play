#!/usr/bin/env python3
"""Pack a static `init` ELF into a gzip-compressed newc initramfs for aries.

Layout: /init (0755), /dev dir, /dev/console (5:1), /dev/null (1:3).
The stock 3.4 kernel has CONFIG_DEVTMPFS=n, so /dev/console must be in the
archive or the kernel cannot open an initial console; the rest is mknod'ed by init.
"""

import argparse
import gzip
import io
from pathlib import Path


def newc_entry(ino, name, mode, data=b"", rdev=(0, 0), nlink=1):
    name_bytes = name.encode("ascii") + b"\0"
    fields = [ino, mode, 0, 0, nlink, 0, len(data), 0, 0, rdev[0], rdev[1], len(name_bytes), 0]
    header = b"070701" + b"".join(b"%08x" % f for f in fields)
    out = bytearray(header + name_bytes)
    out += b"\0" * ((4 - len(out) % 4) % 4)
    out += data
    out += b"\0" * ((4 - len(data) % 4) % 4)
    return bytes(out)


def build(init_bytes: bytes) -> bytes:
    out = bytearray()
    ino = 1
    out += newc_entry(ino, "dev", 0o040755, rdev=(0, 0), nlink=2); ino += 1
    out += newc_entry(ino, "dev/input", 0o040755, rdev=(0, 0), nlink=2); ino += 1
    out += newc_entry(ino, "sys", 0o040755, rdev=(0, 0), nlink=2); ino += 1
    out += newc_entry(ino, "dev/console", 0o020600, rdev=(5, 1)); ino += 1
    out += newc_entry(ino, "dev/null", 0o020666, rdev=(1, 3)); ino += 1
    out += newc_entry(ino, "init", 0o100755, data=init_bytes); ino += 1
    out += newc_entry(0, "TRAILER!!!", 0, nlink=1)
    buf = io.BytesIO()
    with gzip.GzipFile(fileobj=buf, mode="wb", compresslevel=9, mtime=0) as gz:
        gz.write(bytes(out))
    return buf.getvalue()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("init", type=Path)
    ap.add_argument("-o", "--output", type=Path, required=True)
    args = ap.parse_args()
    data = build(args.init.read_bytes())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)
    print(f"wrote {args.output} ({len(data)} bytes, init {args.init.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
