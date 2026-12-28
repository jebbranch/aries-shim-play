#!/usr/bin/env python3
"""Convert PPM frames from the host preview into PNGs."""

import sys
from pathlib import Path

from PIL import Image


def main():
    for name in sys.argv[1:]:
        src = Path(name)
        dst = src.with_suffix(".png")
        Image.open(src).save(dst, optimize=True)
        print(f"{src} -> {dst}")


if __name__ == "__main__":
    main()
