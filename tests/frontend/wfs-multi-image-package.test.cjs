const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const { buildGoldenPackage } = require('../helpers/wfs-exporter-harness.cjs');

const dir = path.join(__dirname, '../fixtures');
const design = JSON.parse(fs.readFileSync(path.join(dir, 'wfs-v1-golden-multi-image-design.json'), 'utf8'));
const golden = fs.readFileSync(path.join(dir, 'wfs-v1-golden-multi-image.wfs'));
const imagePixels = [
  255, 0, 0, 255,  0, 255, 0, 255,
  0, 0, 255, 255,  255, 255, 255, 255
];
const options = {
  capabilities: {
    ...JSON.parse(fs.readFileSync(path.join(dir, 'wfs-v1-capabilities.json'), 'utf8')),
    bw: 240, bh: 240, assets: 4, img: true, el: 't,dc,ac,d,w,s,i,v'
  },
  images: [
    { id: 'source_image_one', name: 'First source', data: 'data:image/raw;base64,first' },
    { id: 'source_image_two', name: 'Second source', data: 'data:image/raw;base64,second' }
  ],
  imagePixels
};
const sha256 = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const u16 = (bytes, offset) => bytes.readUInt16LE(offset);
const u32 = (bytes, offset) => bytes.readUInt32LE(offset);

test('the multiple-image WFS1 fixture is reproduced byte-for-byte by the actual exporter', async () => {
  const { bytes, metadata } = await buildGoldenPackage(design, options);
  assert.deepEqual(bytes, golden);
  assert.equal(metadata.designId, design.designId);
  assert.equal(metadata.packageLength, golden.length);
});

test('multiple image assets use sequential offsets and preserve each RGB565LE byte slice', () => {
  assert.equal(golden.subarray(0, 4).toString('ascii'), 'WFS1');
  assert.equal(u16(golden, 16), 2);
  const manifestLength = u32(golden, 8);
  const layoutLength = u32(golden, 12);
  const manifestStart = 64;
  const layoutStart = manifestStart + manifestLength;
  const assetsStart = layoutStart + layoutLength;
  const manifest = JSON.parse(golden.subarray(manifestStart, layoutStart).toString('utf8'));
  const layout = JSON.parse(golden.subarray(layoutStart, assetsStart).toString('utf8'));
  assert.equal(manifest.assets.length, 2);
  const expectedPixels = Buffer.from([0x00,0xf8, 0xe0,0x07, 0x1f,0x00, 0xff,0xff]);
  for (let i = 0; i < 2; i++) {
    const asset = manifest.assets[i];
    assert.equal(asset.offset, i * 8);
    assert.equal(asset.byteLength, 8);
    assert.equal(asset.width, 2);
    assert.equal(asset.height, 2);
    assert.equal(asset.encoding, 'rgb565le');
    const start = assetsStart + asset.offset;
    const slice = golden.subarray(start, start + asset.byteLength);
    assert.deepEqual(slice, expectedPixels);
    assert.equal(sha256(slice), asset.sha256);
  }
  assert.equal(manifest.assets[0].assetId, layout.objects[1].assetId);
  assert.equal(manifest.assets[1].assetId, layout.objects[2].assetId);
  assert.equal(assetsStart + manifest.assets[1].offset + manifest.assets[1].byteLength, golden.length);
});
