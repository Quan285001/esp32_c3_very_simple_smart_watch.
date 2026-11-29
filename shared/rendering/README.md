# WFS Mono 5x7 v1 asset provenance

Canonical binary: `wfs-mono-5x7-v1.bin` (665 bytes).

Source data: Adafruit ST7565-LCD, `ST7565/glcdfont.c`, whose source header identifies the 5x7 LCD font as public domain:
https://github.com/adafruit/ST7565-LCD/blob/master/ST7565/glcdfont.c

Conversion:
- Select source glyphs for ASCII code points U+0020 through U+007E.
- Source glyphs are five column bytes; source bits 7 through 1 represent the seven vertical pixels.
- Convert to seven row bytes per glyph, with bit 4 as the leftmost pixel and bit 0 as the rightmost pixel.
- Keep exactly 95 glyphs, in ascending ASCII order; no runtime dependency on the Adafruit library is added.

Metrics: 5×7 pixels, 6-pixel advance, 8-pixel line height, integer scale 1–4.

SHA-256: `e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e`.

The binary file is the canonical asset. `scripts/generate_wfs_mono_font.py` deterministically generates the C++ header and browser JavaScript table from it. CI checks that generated files are current.
