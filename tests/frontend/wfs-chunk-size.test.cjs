const test = require('node:test');
const assert = require('node:assert/strict');

const compatibility = require('../../web/device-compatibility.js');

test('accepts valid negotiated WFS chunk sizes', () => {
  for (const value of [1, 131, 158, 216]) {
    assert.equal(compatibility.validateChunkSize(value), value);
  }
});

test('rejects invalid negotiated WFS chunk sizes', () => {
  for (const value of [0, -1, 217, 1.5, '216', null, undefined, NaN, Infinity]) {
    assert.throws(() => compatibility.validateChunkSize(value), RangeError);
  }
});
