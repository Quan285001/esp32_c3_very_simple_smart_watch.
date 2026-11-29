#!/usr/bin/env node
'use strict';

const assert = require('node:assert/strict');
const crypto = require('node:crypto');

const modulePath = process.argv[2];
if (!modulePath) throw new Error('Usage: node verify_rendering_wasm.cjs /path/to/rendering.js');

const createModule = require(modulePath);
(async () => {
  const module = await createModule();
  const pointer = module._render_r1_golden_scene();
  const byteLength = module._render_r1_golden_framebuffer_bytes();
  assert.ok(pointer > 0, 'WASM renderer returned a null framebuffer pointer');
  assert.equal(byteLength, 240 * 240 * 2, 'unexpected RGB565 framebuffer byte length');
  const bytes = Buffer.from(module.HEAPU8.subarray(pointer, pointer + byteLength));
  const digest = crypto.createHash('sha256').update(bytes).digest('hex');
  const expected = '5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777';
  assert.equal(digest, expected, 'native/WASM R1 RGB565 framebuffer differs');
  const wfsPointer = module._render_wfs_r1_golden_scene();
  assert.ok(wfsPointer > 0, 'WFS adapter returned a null framebuffer pointer');
  const wfsBytes = Buffer.from(module.HEAPU8.subarray(wfsPointer, wfsPointer + byteLength));
  const wfsDigest = crypto.createHash('sha256').update(wfsBytes).digest('hex');
  assert.equal(wfsDigest, expected, 'WFS layout-to-scene WASM framebuffer differs');
  assert.deepEqual(wfsBytes, bytes, 'WFS adapter and direct R1 scene differ');
  process.stdout.write('WASM_R1_FRAMEBUFFER_SHA256=' + digest + '\\n');
  process.stdout.write('WASM_WFS_R1_FRAMEBUFFER_SHA256=' + wfsDigest + '\\n');
})();
