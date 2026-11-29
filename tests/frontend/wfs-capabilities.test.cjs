const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const compatibility = require('../../web/device-compatibility.js');

const canonicalCapabilities = JSON.parse(fs.readFileSync(
  path.join(__dirname, '../fixtures/wfs-v1-capabilities.json'),
  'utf8'
));

function validCapabilities(overrides = {}) {
  return { ...canonicalCapabilities, ...overrides };
}
test('accepts a complete WFS v1 capability response without image support', () => {
  const caps = validCapabilities();
  assert.equal(compatibility.validateCapabilities(caps), caps);
});

test('accepts image support only when all related limits are positive', () => {
  const caps = validCapabilities({
    bw: 240,
    bh: 240,
    assets: 4,
    img: true,
    el: 't,dc,ac,d,w,s,i,v'
  });
  assert.equal(compatibility.validateCapabilities(caps), caps);
});

test('accepts explicit zero capacities when their feature is disabled', () => {
  const caps = validCapabilities({
    upload: false,
    json: 0,
    stage: 0,
    obj: 0,
    assets: 0,
    bw: 0,
    bh: 0,
    img: false,
    el: '',
    wc: 0
  });
  assert.equal(compatibility.validateCapabilities(caps), caps);
});

test('rejects missing, unknown and non-object capability payloads', () => {
  assert.throws(() => compatibility.validateCapabilities(null), TypeError);
  assert.throws(() => compatibility.validateCapabilities([]), TypeError);
  const missing = validCapabilities();
  delete missing.stage;
  assert.throws(() => compatibility.validateCapabilities(missing), /missing: stage/);
  assert.throws(() => compatibility.validateCapabilities(validCapabilities({ surprise: 1 })), /unknown: surprise/);
});

test('rejects wrong versions, types, profile dimensions and invalid ranges', () => {
  const cases = [
    [{ v: 2 }, RangeError],
    [{ upload: 1 }, TypeError],
    [{ img: 'false' }, TypeError],
    [{ cw: 0 }, RangeError],
    [{ ch: 239 }, RangeError],
    [{ cs: 'square' }, RangeError],
    [{ obj: -1 }, RangeError],
    [{ obj: 129 }, RangeError],
    [{ assets: 17 }, RangeError],
    [{ json: -1 }, RangeError],
    [{ stage: 1.5 }, RangeError],
    [{ pid: '' }, TypeError],
    [{ el: 't,unknown' }, RangeError],
    [{ el: 't,t' }, RangeError],
    [{ el: 't, dc' }, RangeError],
    [{ wc: 2 }, RangeError]
  ];
  for (const [override, errorType] of cases) {
    assert.throws(() => compatibility.validateCapabilities(validCapabilities(override)), errorType);
  }
});

test('rejects contradictory image capability fields', () => {
  const cases = [
    { img: true },
    { img: true, bw: 240, bh: 240, assets: 1, el: 't,w' },
    { img: false, el: 't,i' },
    { img: false, bw: 240 },
    { img: false, bh: 240 },
    { img: false, assets: 1 }
  ];
  for (const override of cases) {
    assert.throws(() => compatibility.validateCapabilities(validCapabilities(override)), RangeError);
  }
});

test('rejects contradictory weather and upload fields', () => {
  assert.throws(() => compatibility.validateCapabilities(validCapabilities({ wc: 1, el: 't' })), RangeError);
  assert.throws(() => compatibility.validateCapabilities(validCapabilities({ upload: true, stage: 64 })), RangeError);
  assert.throws(() => compatibility.validateCapabilities(validCapabilities({ upload: true, json: 0 })), RangeError);
  assert.throws(() => compatibility.validateCapabilities(validCapabilities({ upload: false, stage: 65 })), RangeError);
});

test('checked-in JSON Schema matches the strict runtime capability field set', () => {
  const schemaPath = path.join(__dirname, '../../shared/schemas/wfs-v1-capabilities.schema.json');
  const schema = JSON.parse(fs.readFileSync(schemaPath, 'utf8'));
  const expected = [
    'v','upload','pid','cw','ch','cs','bw','bh','obj','assets','json',
    'img','stage','el','wc'
  ];
  assert.equal(schema.additionalProperties, false);
  assert.deepEqual(schema.required, expected);
  assert.deepEqual(Object.keys(schema.properties).sort(), [...expected].sort());
  assert.equal(schema.properties.v.const, 1);
  assert.equal(schema.properties.cw.const, 240);
  assert.equal(schema.properties.ch.const, 240);
  assert.equal(schema.properties.cs.const, 'circle');
  assert.equal(schema.properties.assets.maximum, 65535);
});

function nestedObject(levels) {
  let value = 'leaf';
  for (let index = 0; index < levels; index += 1) {
    value = { child: value };
  }
  return value;
}

test('matches the firmware JSON nesting limit for upload-compatible designs', () => {
  const design = {
    schemaVersion: 1,
    designId: 'depth-test',
    name: 'Depth test',
    deviceProfileId: 'esp32-c3-gc9a01-240',
    canvas: { width: 240, height: 240, shape: 'circle', backgroundColor: '#000000' },
    objects: [],
    metadata: nestedObject(7)
  };

  assert.deepEqual(compatibility.errors(design, validCapabilities(), new Set()), []);

  design.metadata = nestedObject(8);
  assert.match(
    compatibility.errors(design, validCapabilities(), new Set()).join(' '),
    /nesting-depth limit of 8/
  );
});
