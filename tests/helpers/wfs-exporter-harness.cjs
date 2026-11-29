const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const { webcrypto } = require('node:crypto');
const compatibility = require('../../web/device-compatibility.js');

const root = path.resolve(__dirname, '../..');
const appSource = fs.readFileSync(path.join(root, 'web/app.js'), 'utf8');
const schema = JSON.parse(fs.readFileSync(path.join(root, 'shared/schemas/watch-face.schema.json'), 'utf8'));
const capabilities = JSON.parse(fs.readFileSync(path.join(root, 'tests/fixtures/wfs-v1-capabilities.json'), 'utf8'));

function extractFunction(name, isAsync = false) {
  const declaration = (isAsync ? 'async ' : '') + 'function ' + name + '(';
  const start = appSource.indexOf(declaration);
  if (start < 0) throw new Error('Could not find exporter function: ' + name);
  const open = appSource.indexOf('{', start + declaration.length);
  if (open < 0) throw new Error('Missing function body: ' + name);
  let depth = 0, quote = null, lineComment = false, blockComment = false, escaped = false;
  for (let i = open; i < appSource.length; i++) {
    const ch = appSource[i], next = appSource[i + 1];
    if (lineComment) { if (ch === '\n') lineComment = false; continue; }
    if (blockComment) { if (ch === '*' && next === '/') { blockComment = false; i++; } continue; }
    if (quote) {
      if (escaped) { escaped = false; continue; }
      if (ch === '\\') { escaped = true; continue; }
      if (ch === quote) quote = null;
      continue;
    }
    if (ch === '/' && next === '/') { lineComment = true; i++; continue; }
    if (ch === '/' && next === '*') { blockComment = true; i++; continue; }
    if (ch === "'" || ch === '"' || ch === '`') { quote = ch; continue; }
    if (ch === '{') depth++;
    if (ch === '}') { depth--; if (depth === 0) return appSource.slice(start, i + 1); }
  }
  throw new Error('Unterminated function body: ' + name);
}

function createExporterHarness() {
  const state = { schema, wfsCapabilities: capabilities, images: [] };
  const context = {
    state,
    clone: value => JSON.parse(JSON.stringify(value)),
    WFS_FIRMWARE_DISPLAY: Object.freeze({ width: 240, height: 240, centerX: 120, centerY: 120, radius: 120 }),
    WFS_FIRMWARE_PROFILE_ID: 'esp32-c3-gc9a01-240',
    WfsDeviceCompatibility: compatibility,
    crypto: webcrypto,
    TextEncoder, Blob, Uint8Array, DataView, Set, Map, Object, Number, Math, JSON, Error,
    ensureSchemaLoaded: async () => schema
  };
  context.globalThis = context;
  const functions = [
    ['normalizeOpacity', false], ['normalizeHandOpacity', false],
    ['normalizeDesignOpacity', false], ['serializeDesign', false],
    ['resolveSchemaRef', false], ['validateJsonSchema', false],
    ['wfsCrc32', false], ['wfsHex', false],
    ['compositeBottomImageLayers', true], ['buildWfsPackage', true]
  ];
  vm.runInNewContext(functions.map(([name, async]) => extractFunction(name, async)).join('\n'),
    context, { filename: 'web/app.js#WFS1-exporter' });
  return context;
}

async function buildGoldenPackage(design) {
  const result = await createExporterHarness().buildWfsPackage(design);
  return {
    bytes: Buffer.from(await result.blob.arrayBuffer()),
    metadata: {
      payloadSha256: result.payloadSha256,
      packageLength: result.packageLength,
      designId: result.designId,
      hasPreviewOnlyClockForm: result.hasPreviewOnlyClockForm
    }
  };
}
module.exports = { buildGoldenPackage };
