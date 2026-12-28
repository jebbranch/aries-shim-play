#!/usr/bin/env python3
"""Extract the stock zImage from a Mi 2S (aries) boot.img (page 2048, header v0)."""

import argparse
import hashlib
import struct
from pathlib import Path

PAGE = 2048


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("boot_img", type=Path)
    ap.add_argument("-o", "--output", type=Path, required=True)
    args = ap.parse_args()
    data = args.boot_img.read_bytes()
    if data[:8] != b"ANDROID!":
        raise SystemExit("not an Android boot image")
    ksize = struct.unpack_from("<I", data, 8)[0]
    rsize = struct.unpack_from("<I", data, 16)[0]
    kernel = data[PAGE:PAGE + ksize]
    rstart = (PAGE + ksize + PAGE - 1) & ~(PAGE - 1)
    ramdisk = data[rstart:rstart + rsize]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(kernel)
    print(f"kernel {len(kernel)} bytes sha256 {hashlib.sha256(kernel).hexdigest()}")
    print(f"ramdisk {len(ramdisk)} bytes sha256 {hashlib.sha256(ramdisk).hexdigest()}")
    print(f"kernel head: {kernel[:4].hex()}  byte@0x38: {kernel[0x38:0x3c]!r}")


if __name__ == "__main__":
    main()
