const fs = require('node:fs');
const path = require('node:path');
const { buildGoldenPackage } = require('../helpers/wfs-exporter-harness.cjs');

(async () => {
  const root = path.resolve(__dirname, '../..');
  const design = JSON.parse(fs.readFileSync(path.join(root, 'tests/fixtures/wfs-v1-golden-image-design.json'), 'utf8'));
  const imagePixels = [
    255, 0, 0, 255,  0, 255, 0, 255,
    0, 0, 255, 255,  255, 255, 255, 255
  ];
  const options = {
    capabilities: {
      ...JSON.parse(fs.readFileSync(path.join(root, 'tests/fixtures/wfs-v1-capabilities.json'), 'utf8')),
      bw: 240, bh: 240, assets: 4, img: true, el: 't,dc,ac,d,w,s,i,v'
    },
    images: [{ id: 'image_fixture_source', name: '2x2 test pixels', data: 'data:image/raw;base64,fixture' }],
    imagePixels
  };
  const { bytes, metadata } = await buildGoldenPackage(design, options);
  const target = path.join(root, 'tests/fixtures/wfs-v1-golden-image.wfs');
  if (process.argv.includes('--write')) fs.writeFileSync(target, bytes);
  process.stdout.write(JSON.stringify({
    file: 'tests/fixtures/wfs-v1-golden-image.wfs',
    byteLength: bytes.length,
    sha256: require('node:crypto').createHash('sha256').update(bytes).digest('hex'),
    payloadSha256: metadata.payloadSha256,
    base64: bytes.toString('base64')
  }) + '\n');
})().catch(error => { console.error(error); process.exitCode = 1; });
