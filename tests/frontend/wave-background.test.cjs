const test = require('node:test');
const assert = require('node:assert/strict');

// The browser catalog's first module uses window as its global export target.
global.window = globalThis;
const presets = require('../../web/watch-face-catalog.js');
const waterSpec = presets.SPECS.find((spec) => spec.id === 'm11');

test('Elements Water keeps its wave animation without a custom background image', () => {
  const objects = presets.createObjects(waterSpec, 'artwork-asset', {
    hasCustomBackgroundImage: false
  });
  const wave = objects.find((object) => object.type === 'wave');

  assert.ok(wave, 'the exported face should contain its wave layer');
  assert.equal(wave.waveConfig.animate, true);
});

test('Elements Water freezes its wave animation with a custom background image', () => {
  const objects = presets.createObjects(waterSpec, 'artwork-asset', {
    hasCustomBackgroundImage: true
  });
  const wave = objects.find((object) => object.type === 'wave');

  assert.ok(wave, 'the static wave layer remains present');
  assert.equal(wave.waveConfig.animate, false);
  assert.equal(waterSpec.waveConfig.animate, true, 'the shared preset must not be mutated');
});
