const fs = require('node:fs');
const path = require('node:path');
const { buildGoldenPackage } = require('../helpers/wfs-exporter-harness.cjs');

(async () => {
  const root = path.resolve(__dirname, '../..');
  const design = JSON.parse(fs.readFileSync(path.join(root, 'tests/fixtures/wfs-v1-golden-design.json'), 'utf8'));
  const { bytes, metadata } = await buildGoldenPackage(design);
  const target = path.join(root, 'tests/fixtures/wfs-v1-golden.wfs');
  if (process.argv.includes('--write')) fs.writeFileSync(target, bytes);
  process.stdout.write(JSON.stringify({
    file: 'tests/fixtures/wfs-v1-golden.wfs',
    byteLength: bytes.length,
    sha256: require('node:crypto').createHash('sha256').update(bytes).digest('hex'),
    payloadSha256: metadata.payloadSha256,
    base64: bytes.toString('base64')
  }) + '\n');
})().catch(error => { console.error(error); process.exitCode = 1; });
