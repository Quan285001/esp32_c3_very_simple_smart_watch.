const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const { buildGoldenPackage } = require('../helpers/wfs-exporter-harness.cjs');

const fixtureDir = path.join(__dirname, '../fixtures');
const design = JSON.parse(fs.readFileSync(path.join(fixtureDir, 'wfs-v1-golden-image-design.json'), 'utf8'));
const golden = fs.readFileSync(path.join(fixtureDir, 'wfs-v1-golden-image.wfs'));
const imagePixels = [
  255, 0, 0, 255,  0, 255, 0, 255,
  0, 0, 255, 255,  255, 255, 255, 255
];
const options = {
  capabilities: {
    ...JSON.parse(fs.readFileSync(path.join(fixtureDir, 'wfs-v1-capabilities.json'), 'utf8')),
    bw: 240, bh: 240, assets: 4, img: true, el: 't,dc,ac,d,w,s,i,v'
  },
  images: [{ id: 'image_fixture_source', name: '2x2 test pixels', data: 'data:image/raw;base64,fixture' }],
  imagePixels
};
const sha256 = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const u16 = (bytes, offset) => bytes.readUInt16LE(offset);
const u32 = (bytes, offset) => bytes.readUInt32LE(offset);

function verifyCrc32(bytes) {
  let crc = 0xffffffff;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc & 1) ? ((crc >>> 1) ^ 0xedb88320) : (crc >>> 1);
  }
  return (crc ^ 0xffffffff) >>> 0;
}

test('the image-bearing WFS1 fixture is reproduced by the actual browser exporter path', async () => {
  const { bytes, metadata } = await buildGoldenPackage(design, options);
  assert.deepEqual(bytes, golden);
  assert.equal(metadata.designId, design.designId);
  assert.equal(metadata.packageLength, golden.length);
  assert.equal(metadata.hasPreviewOnlyClockForm, false);
});

test('image asset digest, byte offset, dimensions and RGB565LE bytes are correct', () => {
  assert.equal(golden.subarray(0, 4).toString('ascii'), 'WFS1');
  assert.equal(u16(golden, 4), 1);
  assert.equal(u16(golden, 6), 64);
  const manifestLength = u32(golden, 8);
  const layoutLength = u32(golden, 12);
  assert.equal(u16(golden, 16), 1);
  const payloadLength = u32(golden, 20);
  const payload = golden.subarray(64);
  assert.equal(golden.length, 64 + payloadLength);
  assert.equal(u32(golden, 56), verifyCrc32(golden.subarray(0, 56)));
  assert.equal(sha256(payload), golden.subarray(24, 56).toString('hex'));

  const manifestStart = 64;
  const layoutStart = manifestStart + manifestLength;
  const assetStart = layoutStart + layoutLength;
  const manifest = JSON.parse(golden.subarray(manifestStart, layoutStart).toString('utf8'));
  const layoutBytes = golden.subarray(layoutStart, assetStart);
  const layout = JSON.parse(layoutBytes.toString('utf8'));
  assert.equal(manifest.layoutSha256, sha256(layoutBytes));
  assert.equal(manifest.assets.length, 1);

  const asset = manifest.assets[0];
  assert.equal(asset.assetId, 'asset_0_2x2');
  assert.equal(asset.mediaType, 'image/rgb565');
  assert.equal(asset.encoding, 'rgb565le');
  assert.equal(asset.width, 2);
  assert.equal(asset.height, 2);
  assert.equal(asset.byteLength, 8);
  assert.equal(asset.offset, 0);
  assert.equal(sha256(golden.subarray(assetStart + asset.offset, assetStart + asset.offset + asset.byteLength)), asset.sha256);

  const rgb565 = Buffer.from([0x00,0xf8, 0xe0,0x07, 0x1f,0x00, 0xff,0xff]);
  assert.deepEqual(golden.subarray(assetStart, assetStart + asset.byteLength), rgb565);
  assert.equal(assetStart + asset.offset + asset.byteLength, golden.length);
  assert.equal(layout.objects[0].assetId, asset.assetId);
});
