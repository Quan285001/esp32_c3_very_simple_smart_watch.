'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');

global.window = global;
require('../../web/rendering-feature-matrix.js');
const compatibility = require('../../web/device-compatibility.js');

const validDesign = () => ({
  schemaVersion: 1,
  designId: 'r1-test',
  name: 'R1 test',
  deviceProfileId: 'esp32-c3-gc9a01-240',
  canvas: {
    width: 240,
    height: 240,
    shape: 'circle',
    backgroundColor: '#080808'
  },
  objects: [
    {
      id: 'rect',
      type: 'shape',
      name: 'Rectangle',
      shape: 'rect',
      style: { fill: '#ff0000' },
      transform: {
        x: 10, y: 12, width: 20, height: 10,
        rotation: 0, opacity: 1, anchor: 'top-left', zIndex: 0
      }
    },
    {
      id: 'label',
      type: 'text',
      name: 'Label',
      text: 'A1',
      textStyle: {
        fontFamily: 'WFS Mono 5x7 v1',
        textAlign: 'left',
        fontWeight: 400,
        fontSize: 8,
        fill: '#ffffff'
      },
      transform: {
        x: 30, y: 40, width: 40, height: 16,
        rotation: 0, opacity: 1, anchor: 'top-left', zIndex: 1
      }
    }
  ]
});

test('R1 compatibility accepts the bounded WFS Mono text and shape subset', () => {
  assert.deepEqual(compatibility.validateR1Design(validDesign()), []);
});

test('R1 compatibility rejects unsupported scene objects and effects', () => {
  const design = validDesign();
  design.objects[0].shape = 'rounded-rect';
  design.objects[1].transform.rotation = 15;
  assert.ok(compatibility.validateR1Design(design).length >= 2);
});

test('R1 compatibility rejects dynamic bindings and unsupported text', () => {
  const design = validDesign();
  design.objects[0].dataBinding = { source: 'battery' };
  design.objects[1].text = 'A\n1';
  assert.ok(compatibility.validateR1Design(design).some(x => x.includes('dynamic')));
  assert.ok(compatibility.validateR1Design(design).some(x => x.includes('single-line')));
});

test('R1 compatibility rejects decoded control characters', () => {
  const design = validDesign();
  design.objects[1].text = 'A\u0001B';
  assert.ok(compatibility.validateR1Design(design).some(x => x.includes('single-line')));
});

test('R1 compatibility rejects quote and backslash characters requiring JSON escapes', () => {
  const design = validDesign();
  design.objects[1].text = 'A"B';
  assert.ok(compatibility.validateR1Design(design).some(x => x.includes('JSON escaping')));
  design.objects[1].text = 'A' + String.fromCharCode(92) + 'B';
  assert.ok(compatibility.validateR1Design(design).some(x => x.includes('JSON escaping')));
});

test('R1 compatibility rejects non-square circles and unsupported font metrics', () => {
  const design = validDesign();
  design.objects[0].shape = 'circle';
  design.objects[0].transform.height = 21;
  design.objects[1].textStyle.fontSize = 12;
  const errors = compatibility.validateR1Design(design);
  assert.ok(errors.some(x => x.includes('circle width and height')));
  assert.ok(errors.some(x => x.includes('WFS Mono')));
});
