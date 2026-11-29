const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const { webcrypto } = require('node:crypto');
const compatibility = require('../../web/device-compatibility.js');

const root = path.resolve(__dirname, '../..');
const appSource = fs.readFileSync(path.join(root, 'web/app.js'), 'utf8');
const schema = JSON.parse(fs.readFileSync(path.join(root, 'shared/schemas/watch-face.schema.json'), 'utf8'));
const defaultCapabilities = JSON.parse(fs.readFileSync(path.join(root, 'tests/fixtures/wfs-v1-capabilities.json'), 'utf8'));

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

function makeFakeBrowser(imagePixels) {
  class FakeImage {
    constructor() {
      this.naturalWidth = 2;
      this.naturalHeight = 2;
      this.pixels = Uint8ClampedArray.from(imagePixels);
    }
    set src(value) { this.source = value; }
    async decode() {}
  }
  const document = {
    createElement(tag) {
      if (tag !== 'canvas') throw new Error('Unexpected DOM element in exporter test: ' + tag);
      const canvas = { width: 0, height: 0, context: null };
      canvas.getContext = () => {
        if (canvas.context) return canvas.context;
        let pixels = new Uint8ClampedArray(canvas.width * canvas.height * 4);
        const parseColor = value => {
          const match = /^#([0-9a-f]{6})$/i.exec(value || '#000000');
          const n = match ? Number.parseInt(match[1], 16) : 0;
          return [(n >> 16) & 255, (n >> 8) & 255, n & 255, 255];
        };
        canvas.context = {
          fillStyle: '#000000',
          fillRect(x, y, width, height) {
            const color = parseColor(this.fillStyle);
            for (let py = y; py < y + height; py++) for (let px = x; px < x + width; px++) {
              const i = (py * canvas.width + px) * 4;
              pixels.set(color, i);
            }
          },
          drawImage(image, dx, dy, width, height) {
            for (let py = 0; py < height; py++) for (let px = 0; px < width; px++) {
              const sx = Math.min(image.naturalWidth - 1, Math.floor(px * image.naturalWidth / width));
              const sy = Math.min(image.naturalHeight - 1, Math.floor(py * image.naturalHeight / height));
              const src = (sy * image.naturalWidth + sx) * 4;
              const dst = ((dy + py) * canvas.width + dx + px) * 4;
              pixels.set(image.pixels.subarray(src, src + 4), dst);
            }
          },
          getImageData(x, y, width, height) {
            const data = new Uint8ClampedArray(width * height * 4);
            for (let py = 0; py < height; py++) {
              const start = ((y + py) * canvas.width + x) * 4;
              data.set(pixels.subarray(start, start + width * 4), py * width * 4);
            }
            return { data };
          },
          save() {}, restore() {}, beginPath() {}, arc() {}, clip() {}
        };
        return canvas.context;
      };
      return canvas;
    }
  };
  return { Image: FakeImage, document };
}

function createExporterHarness(options = {}) {
  const capabilities = options.capabilities || defaultCapabilities;
  const state = { schema, wfsCapabilities: capabilities, images: options.images || [] };
  const browser = options.imagePixels ? makeFakeBrowser(options.imagePixels) : {};
  const context = {
    state,
    clone: value => JSON.parse(JSON.stringify(value)),
    WFS_FIRMWARE_DISPLAY: Object.freeze({ width: 240, height: 240, centerX: 120, centerY: 120, radius: 120 }),
    WFS_FIRMWARE_PROFILE_ID: 'esp32-c3-gc9a01-240',
    WfsDeviceCompatibility: compatibility,
    crypto: webcrypto,
    TextEncoder, Blob, Uint8Array, Uint8ClampedArray, DataView, Set, Map, Object, Number, Math, JSON, Error,
    ensureSchemaLoaded: async () => schema,
    ...browser
  };
  context.globalThis = context;
  const functions = [
    ['normalizeOpacity', false], ['normalizeHandOpacity', false],
    ['normalizeDesignOpacity', false], ['serializeDesign', false],
    ['resolveSchemaRef', false], ['validateJsonSchema', false],
    ['wfsCrc32', false], ['wfsHex', false],
    ['writeRgb888AsRgb565LE', false], ['convertImageToRgb565', true],
    ['compositeBottomImageLayers', true], ['buildWfsPackage', true]
  ];
  vm.runInNewContext(functions.map(([name, async]) => extractFunction(name, async)).join('\n'),
    context, { filename: 'web/app.js#WFS1-exporter' });
  return context;
}

async function buildGoldenPackage(design, options = {}) {
  const result = await createExporterHarness(options).buildWfsPackage(design);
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
