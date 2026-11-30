'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');

global.window = global;
require('../../web/rendering-feature-matrix.js');
require('../../web/rendering-assets.js');
require('../../web/device-compatibility.js');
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

test('R1 WFS layout preview rejects escaped line breaks', () => {
  assert.equal(preview.isCompatible(baseStyle, 'A\n1'), false);
  assert.equal(preview.buildPath('A\n1', baseStyle,
    { width: 24, height: 20 }), null);
  assert.ok(preview.buildPath('A1', baseStyle,
    { width: 24, height: 20 }));
});

test('drawText creates a bounded SVG path without HTML string injection', () => {
  class FakeNode {
    constructor(name) {
      this.name = name;
      this.attributes = {};
      this.children = [];
      this.style = {};
    }
    setAttribute(key, value) { this.attributes[key] = String(value); }
    append(child) { this.children.push(child); }
  }
  const previousDocument = global.document;
  global.document = {
    createElementNS(namespace, name) {
      assert.equal(namespace, 'http://www.w3.org/2000/svg');
      return new FakeNode(name);
    }
  };
  try {
    const host = { replaceChildren(child) { this.child = child; } };
    assert.equal(preview.drawText(host, 'A', baseStyle,
      { width: 16, height: 16 }), true);
    assert.equal(host.child.name, 'svg');
    assert.equal(host.child.attributes.viewBox, '0 0 16 16');
    assert.equal(host.child.children[0].name, 'path');
    assert.ok(host.child.children[0].attributes.d.length > 0);
    assert.equal(host.child.children[0].attributes.fill, '#ffffff');
  } finally {
    if (previousDocument === undefined) delete global.document;
    else global.document = previousDocument;
  }
});

test('R1 rejects JSON-escaped quote and backslash glyphs without a decode buffer', () => {
  assert.equal(preview.buildPath('"', baseStyle, { width: 16, height: 16 }), null);
  assert.equal(preview.buildPath('\\\\', baseStyle, { width: 16, height: 16 }), null);
});
test('JavaScript R1 framebuffer matches the native and WASM RGB565 golden hash', () => {
  const scene = {
    backgroundColor: '#080808',
    objects: [
      {
        type: 'shape', shape: 'rect', style: { fill: '#ff0000' },
        transform: { x: 8, y: 8, width: 50, height: 24, zIndex: 0 }
      },
      {
        type: 'shape', shape: 'circle', style: { fill: '#00ff00' },
        transform: { x: 28, y: 18, width: 46, height: 46, zIndex: 1 }
      },
      {
        type: 'text', text: 'A1', textStyle: { ...baseStyle, textAlign: 'left', fontSize: 8, fill: '#ffffff' },
        transform: { x: 72, y: 82, width: 80, height: 16, zIndex: 2 }
      },
      {
        type: 'shape', shape: 'rect', style: { fill: '#0000ff' },
        transform: { x: 108, y: 108, width: 12, height: 12, zIndex: 2 }
      }
    ]
  };
  const pixels = preview.renderScene(scene);
  assert.ok(pixels instanceof Uint16Array);
  assert.equal(pixels.length, 240 * 240);
  const bytes = preview.toRgb565LittleEndianBytes(pixels);
  assert.equal(bytes.length, 240 * 240 * 2);
  const hash = crypto.createHash('sha256').update(bytes).digest('hex');
  assert.equal(hash,
    '5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777');
});

test('R1 framebuffer renderer rejects non-R1 objects instead of approximating them', () => {
  const pixels = preview.renderScene({
    backgroundColor: '#080808',
    objects: [{
      type: 'shape', shape: 'rounded-rect', style: { fill: '#ffffff' },
      transform: { x: 0, y: 0, width: 20, height: 20, zIndex: 0 }
    }]
  });
  assert.equal(pixels, null);
});

test('unsupported characters, invalid boxes and oversized text are rejected', () => {
  assert.equal(preview.buildPath('é', baseStyle, { width: 40, height: 20 }), null);
  assert.equal(preview.buildPath('A', baseStyle, { width: 0, height: 20 }), null);
  assert.equal(preview.buildPath('A'.repeat(257), baseStyle,
    { width: 240, height: 32 }), null);
});
