'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');

global.window = global;
require('../../web/rendering-feature-matrix.js');
require('../../web/rendering-assets.js');
require('../../web/rendering-r1-preview.js');

const preview = global.WFSR1Preview;
const baseStyle = Object.freeze({
  fontFamily: 'WFS Mono 5x7 v1',
  fontSize: 8,
  fontWeight: 400,
  letterSpacing: 0,
  scaleX: 1,
  scaleY: 1,
  textAlign: 'center',
  fill: '#ffffff'
});

test('R1 preview accepts only the canonical bitmap-font style', () => {
  assert.equal(preview.isCompatible(baseStyle), true);
  assert.equal(preview.isCompatible({ ...baseStyle, fontWeight: 600 }), false);
  assert.equal(preview.isCompatible({ ...baseStyle, fontSize: 12 }), false);
  assert.equal(preview.isCompatible({ ...baseStyle, letterSpacing: 1 }), false);
  assert.equal(preview.isCompatible({ ...baseStyle, scaleX: 2 }), false);
  assert.equal(preview.isCompatible({ ...baseStyle, fill: 'red' }), false);
});

test('single-glyph SVG path uses the same R1 centering and bitmap rows', () => {
  const geometry = preview.buildPath('A', baseStyle, { width: 16, height: 16 });
  assert.ok(geometry);
  assert.equal(geometry.width, 16);
  assert.equal(geometry.height, 16);
  assert.equal(geometry.scale, 1);

  const font = global.WFS_RENDERING_ASSETS.wfsMono5x7V1;
  const glyphOffset = (65 - font.firstCodepoint) * font.glyphHeight;
  const firstRow = font.rows[glyphOffset];
  let firstColumn = 0;
  while (firstColumn < font.glyphWidth &&
      (firstRow & (1 << (font.glyphWidth - 1 - firstColumn))) === 0) {
    firstColumn += 1;
  }
  assert.ok(firstColumn < font.glyphWidth);
  assert.ok(geometry.path.startsWith(
    'M' + (5 + firstColumn) + ' 4h1v1h-1Z'));
});

test('multiline layout uses R1 line advance and vertical block centering', () => {
  const geometry = preview.buildPath(
    'A\n1',
    { ...baseStyle, textAlign: 'left' },
    { width: 24, height: 20 }
  );
  assert.ok(geometry);
  assert.ok(geometry.path.includes('M0 2'));
  assert.ok(geometry.path.includes('M0 10') ||
            geometry.path.includes('M1 10') ||
            geometry.path.includes('M2 10'));
});

test('unsupported characters, invalid boxes and oversized text are rejected', () => {
  assert.equal(preview.buildPath('é', baseStyle, { width: 40, height: 20 }), null);
  assert.equal(preview.buildPath('A', baseStyle, { width: 0, height: 20 }), null);
  assert.equal(preview.buildPath('A'.repeat(257), baseStyle,
    { width: 240, height: 32 }), null);
});
