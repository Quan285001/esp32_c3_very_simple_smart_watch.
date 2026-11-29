const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const { buildGoldenPackage } = require('../helpers/wfs-exporter-harness.cjs');

const fixtureDir = path.join(__dirname, '../fixtures');
const design = JSON.parse(fs.readFileSync(path.join(fixtureDir, 'wfs-v1-golden-design.json'), 'utf8'));
const golden = fs.readFileSync(path.join(fixtureDir, 'wfs-v1-golden.wfs'));
const u16 = (bytes, offset) => bytes.readUInt16LE(offset);
const u32 = (bytes, offset) => bytes.readUInt32LE(offset);
const sha256 = bytes => crypto.createHash('sha256').update(bytes).digest('hex');

// Independent verifier: intentionally does not call the browser exporter's CRC helper.
function verifyCrc32(bytes) {
  let crc = 0xffffffff;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc & 1) ? ((crc >>> 1) ^ 0xedb88320) : (crc >>> 1);
  }
  return (crc ^ 0xffffffff) >>> 0;
}

test('the checked-in WFS1 binary is reproduced byte-for-byte by the real browser exporter', async () => {
  const { bytes, metadata } = await buildGoldenPackage(design);
  assert.deepEqual(bytes, golden);
  assert.equal(metadata.designId, design.designId);
  assert.equal(metadata.packageLength, golden.length);
  assert.equal(metadata.hasPreviewOnlyClockForm, false);
});

test('the WFS1 header, payload lengths, CRC32 and SHA-256 are independently valid', () => {
  assert.ok(golden.length >= 64);
  assert.equal(golden.subarray(0, 4).toString('ascii'), 'WFS1');
  assert.equal(u16(golden, 4), 1);
  assert.equal(u16(golden, 6), 64);
  const manifestLength = u32(golden, 8);
  const layoutLength = u32(golden, 12);
  const assetCount = u16(golden, 16);
  const reserved = u16(golden, 18);
  const payloadLength = u32(golden, 20);
  const payload = golden.subarray(64);
  assert.equal(reserved, 0);
  assert.equal(golden.length, 64 + payloadLength);
  assert.equal(payload.length, payloadLength);
  assert.equal(u32(golden, 56), verifyCrc32(golden.subarray(0, 56)));
  assert.equal(u32(golden, 60), 0);
  assert.equal(sha256(payload), golden.subarray(24, 56).toString('hex'));
  assert.ok(manifestLength > 0 && layoutLength > 0);
  assert.ok(manifestLength + layoutLength <= payloadLength);
  const manifestStart = 64;
  const layoutStart = manifestStart + manifestLength;
  const assetStart = layoutStart + layoutLength;
  const manifest = JSON.parse(golden.subarray(manifestStart, layoutStart).toString('utf8'));
  const layoutBytes = golden.subarray(layoutStart, assetStart);
  const layout = JSON.parse(layoutBytes.toString('utf8'));
  assert.equal(assetCount, manifest.assets.length);
  assert.equal(assetCount, 0);
  assert.equal(assetStart, golden.length, 'baseline fixture intentionally contains no image payload');
  assert.equal(manifest.packageFormatVersion, 1);
  assert.equal(manifest.designId, design.designId);
  assert.equal(manifest.layoutSha256, sha256(layoutBytes));
  assert.equal(layout.designId, design.designId);
  assert.equal(layout.objects.length, 1);
  assert.equal(layout.objects[0].text, 'WFS1 GOLDEN');
});
