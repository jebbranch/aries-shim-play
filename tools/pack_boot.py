#!/usr/bin/env python3
"""Pack an aries (Mi 2S) legacy Android boot image v0: 2 KiB pages, base 0x80200000."""

import argparse
import hashlib
import struct
from pathlib import Path

PAGE = 2048
BASE = 0x80200000
KERNEL_OFFSET = 0x00008000
RAMDISK_OFFSET = 0x02000000
TAGS_OFFSET = 0x00000100
HEADER_SIZE = 1632
STOCK_CMDLINE = (
    "console=ttyHSL0,115200,n8 androidboot.hardware=aries lpj=67677 user_debug=31 "
    "msm_rtb.filter=0x3F ehci-hcd.park=3 lge.kcal=0|0|0|x androidboot.selinux=permissive "
    "buildvariant=userdebug"
)


def align(v, page=PAGE):
    return (v + page - 1) & ~(page - 1)


def image_id(parts):
    h = hashlib.sha1()
    for p in parts:
        h.update(p)
        h.update(struct.pack("<I", len(p)))
    return h.digest().ljust(32, b"\0")


def build(kernel: bytes, ramdisk: bytes, cmdline: str, name: str = "aries") -> bytes:
    cmd = cmdline.encode("ascii")
    if len(cmd) > 1535:
        raise ValueError("cmdline too long")
    header = bytearray(b"ANDROID!")
    header += struct.pack(
        "<10I",
        len(kernel), BASE + KERNEL_OFFSET,
        len(ramdisk), BASE + RAMDISK_OFFSET,
        0, 0,
        BASE + TAGS_OFFSET, PAGE,
        0, 0,
    )
    header += name.encode("ascii").ljust(16, b"\0")
    header += cmd[:511].ljust(512, b"\0")
    header += image_id([kernel, ramdisk, b"", b""])
    header += cmd[511:].ljust(1024, b"\0")
    assert len(header) == HEADER_SIZE, len(header)
    img = bytearray(header)
    img += bytes(align(len(img)) - len(img))
    img += kernel
    img += bytes(align(len(img)) - len(img))
    img += ramdisk
    img += bytes(align(len(img)) - len(img))
    return bytes(img)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--kernel", type=Path, required=True)
    ap.add_argument("--ramdisk", type=Path, required=True)
    ap.add_argument("--cmdline", default=STOCK_CMDLINE)
    ap.add_argument("-o", "--output", type=Path, required=True)
    args = ap.parse_args()
    kernel = args.kernel.read_bytes()
    ramdisk = args.ramdisk.read_bytes()
    img = build(kernel, ramdisk, args.cmdline)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(img)
    print(f"wrote {args.output} ({len(img)} bytes) sha256 {hashlib.sha256(img).hexdigest()}")
    print(f"kernel {len(kernel)} ramdisk {len(ramdisk)} cmdline {len(args.cmdline)} chars")


if __name__ == "__main__":
    main()
