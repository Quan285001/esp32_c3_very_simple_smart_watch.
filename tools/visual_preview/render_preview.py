#!/usr/bin/env python3
"""Build the production C++ renderer, render a diagnostic scene, and emit PNG."""
from __future__ import annotations

import argparse
import pathlib
import struct
import subprocess
import sys
import zlib


def ppm_to_png(source: pathlib.Path, destination: pathlib.Path) -> None:
    data = source.read_bytes()
    header, width, height, maximum, pixels = data.split(b"\n", 4)
    if header != b"P6" or maximum != b"255":
        raise ValueError("expected binary P6 PPM with max value 255")
    width_i, height_i = int(width), int(height)
    if len(pixels) != width_i * height_i * 3:
        raise ValueError("PPM pixel payload has an unexpected length")

    scanlines = b"".join(
        b"\x00" + pixels[row * width_i * 3:(row + 1) * width_i * 3]
        for row in range(height_i)
    )

    def chunk(kind: bytes, payload: bytes) -> bytes:
        return (struct.pack(">I", len(payload)) + kind + payload +
                struct.pack(">I", zlib.crc32(kind + payload) & 0xffffffff))

    png = (b"\x89PNG\r\n\x1a\n" +
           chunk(b"IHDR", struct.pack(">2I5B", width_i, height_i, 8, 2, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(scanlines, 9)) +
           chunk(b"IEND", b""))
    destination.write_bytes(png)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path,
                        default=pathlib.Path("visual-preview.png"))
    parser.add_argument("--build-dir", type=pathlib.Path,
                        default=pathlib.Path("build/visual-preview"))
    args = parser.parse_args()

    root = pathlib.Path(__file__).resolve().parents[2]
    tool_dir = pathlib.Path(__file__).resolve().parent
    build_dir = (root / args.build_dir).resolve()
    output = args.output.resolve()
    build_dir.mkdir(parents=True, exist_ok=True)
    output.parent.mkdir(parents=True, exist_ok=True)

    subprocess.run(["cmake", "-S", str(tool_dir), "-B", str(build_dir)],
                   check=True)
    subprocess.run(["cmake", "--build", str(build_dir), "--config", "Release"],
                   check=True)

    executable = build_dir / ("Release/wfs_render_preview.exe"
                              if sys.platform == "win32"
                              else "wfs_render_preview")
    ppm = build_dir / "visual-preview.ppm"
    subprocess.run([str(executable), str(ppm)], check=True)
    ppm_to_png(ppm, output)
    print(f"PNG written: {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
