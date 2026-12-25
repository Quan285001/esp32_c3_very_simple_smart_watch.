#!/usr/bin/env python3
"""Build the production C++ renderer, render a diagnostic scene, and emit PNG."""
from __future__ import annotations

import argparse
import pathlib
import shutil
import struct
import subprocess
import sys
import zlib


def ppm_to_png(source: pathlib.Path, destination: pathlib.Path) -> None:
    data = source.read_bytes()
    header, width, height, maximum, pixels = data.split(b"\\n", 4)
    if header != b"P6" or maximum != b"255":
        raise ValueError("expected binary P6 PPM with max value 255")
    width_i, height_i = int(width), int(height)
    if len(pixels) != width_i * height_i * 3:
        raise ValueError("PPM pixel payload has an unexpected length")

    scanlines = b"".join(
        b"\\x00" + pixels[row * width_i * 3:(row + 1) * width_i * 3]
        for row in range(height_i)
    )

    def chunk(kind: bytes, payload: bytes) -> bytes:
        return (struct.pack(">I", len(payload)) + kind + payload +
                struct.pack(">I", zlib.crc32(kind + payload) & 0xffffffff))

    png = (b"\\x89PNG\\r\\n\\x1a\\n" +
           chunk(b"IHDR", struct.pack(">2I5B", width_i, height_i, 8, 2, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(scanlines, 9)) +
           chunk(b"IEND", b""))
    destination.write_bytes(png)


def select_generator(requested: str) -> str:
    if requested != "auto":
        return requested
    if shutil.which("ninja"):
        return "Ninja"
    raise RuntimeError(
        "Ninja was not found in PATH. Open an ESP-IDF-enabled terminal first "
        "by running:\\n"
        "  call D:\\esp32\\Espressif\\frameworks\\esp-idf-v5.3.2\\export.bat\\n"
        "Then verify with 'ninja --version'. Alternatively, pass "
        "--generator \\"Visual Studio 17 2022\\" if that generator is installed."
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path,
                        default=pathlib.Path("visual-preview.png"))
    parser.add_argument("--build-dir", type=pathlib.Path,
                        default=pathlib.Path("build/visual-preview"))
    parser.add_argument("--generator", default="auto",
                        help="CMake generator (default: auto, prefers Ninja)")
    args = parser.parse_args()

    root = pathlib.Path(__file__).resolve().parents[2]
    tool_dir = pathlib.Path(__file__).resolve().parent
    build_dir = (root / args.build_dir).resolve()
    output = args.output.resolve()
    generator = select_generator(args.generator)
    build_dir.mkdir(parents=True, exist_ok=True)
    output.parent.mkdir(parents=True, exist_ok=True)

    # CMake caches the generator. Remove only its generated cache metadata when
    # switching generators; do not delete unrelated build outputs or source files.
    cache = build_dir / "CMakeCache.txt"
    if cache.exists():
        cached_generator = next(
            (line.split("=", 1)[1] for line in cache.read_text(
                encoding="utf-8", errors="replace").splitlines()
             if line.startswith("CMAKE_GENERATOR:INTERNAL=")),
            None,
        )
        if cached_generator and cached_generator != generator:
            cache.unlink()
            cmake_files = build_dir / "CMakeFiles"
            if cmake_files.exists():
                shutil.rmtree(cmake_files)

    print(f"CMake generator: {generator}")
    subprocess.run(["cmake", "-S", str(tool_dir), "-B", str(build_dir),
                    "-G", generator], check=True)
    subprocess.run(["cmake", "--build", str(build_dir), "--config", "Release"],
                   check=True)

    candidates = [
        build_dir / "wfs_render_preview",
        build_dir / "wfs_render_preview.exe",
        build_dir / "Release" / "wfs_render_preview.exe",
        build_dir / "Release" / "wfs_render_preview",
    ]
    executable = next((candidate for candidate in candidates if candidate.is_file()), None)
    if executable is None:
        raise FileNotFoundError(
            "CMake build completed, but wfs_render_preview executable was not found "
            f"under {build_dir}"
        )

    ppm = build_dir / "visual-preview.ppm"
    subprocess.run([str(executable), str(ppm)], check=True)
    ppm_to_png(ppm, output)
    print(f"PNG written: {output}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except RuntimeError as error:
        print(f"ERROR: {error}", file=sys.stderr)
        raise SystemExit(2)
