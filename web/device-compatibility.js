(function (root, factory) {
  const api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  if (root) root.WfsDeviceCompatibility = api;
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';

  const TYPE_CAPABILITY = Object.freeze({
    text: ['text', 'text.basic'],
    'digital-clock': ['digital-clock', 'clock.digital'],
    'analog-clock': ['analog-clock', 'clock.analog'],
    date: ['date', 'date.basic'],
    weather: ['weather', 'weather.temperature'],
    shape: ['shape', 'shape.basic'],
    image: ['image', 'image.rgb565'],
    wave: ['wave', 'wave.parametric']
  });
  const SUPPORTED_TYPES = new Set(Object.keys(TYPE_CAPABILITY));
  const ELEMENT_CODES = Object.freeze({
    t: 'text', dc: 'digital-clock', ac: 'analog-clock',
    d: 'date', w: 'weather', s: 'shape', i: 'image', v: 'wave'
  });
  const SAFE_FONTS = new Set(['system-ui', 'sans-serif', 'inherit', 'WFS Mono 5x7 v1']);
  const SUPPORTED_FORMAT_TOKENS = Object.freeze({
    'digital-clock': ['HH', 'mm', 'ss'],
    date: ['YYYY', 'ddd', 'MMM', 'MM', 'DD']
  });

  function hasOwn(object, key) {
    return Object.prototype.hasOwnProperty.call(object || {}, key);
  }

  function finiteNumber(value) {
    return typeof value === 'number' && Number.isFinite(value);
  }

  const MAX_LAYOUT_NESTING_DEPTH = 8;

  function jsonNestingDepth(json) {
    let depth = 0;
    let maximum = 0;
    let inString = false;
    let escaped = false;
    for (let index = 0; index < json.length; index += 1) {
      const character = json[index];
      if (inString) {
        if (escaped) {
          escaped = false;
        } else if (character === '\\') {
          escaped = true;
        } else if (character === '"') {
          inString = false;
        }
        continue;
      }
      if (character === '"') {
        inString = true;
      } else if (character === '{' || character === '[') {
        depth += 1;
        maximum = Math.max(maximum, depth);
      } else if (character === '}' || character === ']') {
        depth -= 1;
      }
    }
    return maximum;
  }

  function unsupportedFormat(format, type) {
    if (typeof format !== 'string') return false;
    const tokens = SUPPORTED_FORMAT_TOKENS[type];
    if (!tokens) return false;
    for (let index = 0; index < format.length;) {
      const token = tokens.find(candidate => format.startsWith(candidate, index));
      if (token) {
        index += token.length;
        continue;
      }
      const character = format[index++];
      if (/[A-Za-z]/.test(character) || character.charCodeAt(0) < 0x20 ||
          character.charCodeAt(0) > 0x7e) return true;
    }
    return false;
  }

  const CAPABILITY_KEYS = Object.freeze([
    'v','upload','pid','cw','ch','cs','bw','bh','obj','assets','json',
    'img','stage','el','wc'
  ]);
  const CAPABILITY_ELEMENT_CODES = new Set(['t','dc','ac','d','w','s','i','v']);

  function validateCapabilities(value) {
    if (!value || typeof value !== 'object' || Array.isArray(value)) {
      throw new TypeError('WFS CAPABILITIES must be a JSON object.');
    }
    const keys = Object.keys(value);
    const missing = CAPABILITY_KEYS.filter(key => !hasOwn(value, key));
    const unknown = keys.filter(key => !CAPABILITY_KEYS.includes(key));
    if (missing.length || unknown.length) {
      const details = [];
      if (missing.length) details.push('missing: ' + missing.join(', '));
      if (unknown.length) details.push('unknown: ' + unknown.join(', '));
      throw new TypeError('Invalid WFS CAPABILITIES fields (' + details.join('; ') + ').');
    }
    if (value.v !== 1) throw new RangeError('Unsupported WFS CAPABILITIES schema version.');
    if (typeof value.upload !== 'boolean' || typeof value.img !== 'boolean') {
      throw new TypeError('WFS upload and image capability flags must be booleans.');
    }
    if (typeof value.pid !== 'string' || !/^[a-z0-9][a-z0-9._-]{0,63}$/i.test(value.pid)) {
      throw new TypeError('WFS device profile ID is invalid.');
    }
    if (value.cw !== 240 || value.ch !== 240 || value.cs !== 'circle') {
      throw new RangeError('WFS v1 currently requires the 240 × 240 circular display profile.');
    }
    for (const key of ['bw','bh']) {
      if (!Number.isInteger(value[key]) || value[key] < 0 || value[key] > 240) {
        throw new RangeError('WFS ' + key + ' must be an integer from 0 to 240.');
      }
    }
    if (!Number.isInteger(value.obj) || value.obj < 0 || value.obj > 128) {
      throw new RangeError('WFS obj must be an integer from 0 to 128.');
    }
    if (!Number.isInteger(value.assets) || value.assets < 0 || value.assets > 65535) {
      throw new RangeError('WFS assets must be an integer from 0 to 65535.');
    }
    for (const key of ['json','stage']) {
      if (!Number.isInteger(value[key]) || value[key] < 0 || value[key] > 0xffffffff) {
        throw new RangeError('WFS ' + key + ' must be an unsigned 32-bit byte count.');
      }
    }
    if (typeof value.el !== 'string') {
      throw new TypeError('WFS el must be a comma-separated element-code string.');
    }
    const elementCodes = value.el === '' ? [] : value.el.split(',');
    if (elementCodes.some(code => !CAPABILITY_ELEMENT_CODES.has(code)) ||
        new Set(elementCodes).size !== elementCodes.length ||
        elementCodes.some(code => code.trim() !== code)) {
      throw new RangeError('WFS el contains an unknown, repeated or non-canonical element code.');
    }
    if (value.wc !== 0 && value.wc !== 1) {
      throw new RangeError('WFS wc must be 0 (condition unsupported) or 1 (condition supported).');
    }
    const hasImageElement = elementCodes.includes('i');
    if (value.img) {
      if (!hasImageElement || value.bw < 1 || value.bh < 1 || value.assets < 1) {
        throw new RangeError('WFS image support requires element i, positive bitmap dimensions and at least one asset slot.');
      }
    } else if (hasImageElement || value.bw !== 0 || value.bh !== 0 || value.assets !== 0) {
      throw new RangeError('When WFS image support is disabled, i, bitmap dimensions and asset slots must all be absent/zero.');
    }
    if (value.wc === 1 && !elementCodes.includes('w')) {
      throw new RangeError('WFS weather-condition support requires the weather element code w.');
    }
    if (value.upload) {
      if (value.stage < 65 || value.json < 1) {
        throw new RangeError('WFS upload requires at least 65 staging bytes and a positive JSON limit.');
      }
    } else if (value.stage !== 0) {
      throw new RangeError('WFS stage must be zero when package upload is disabled.');
    }
    return value;
  }

  function validateChunkSize(value) {
    if (!Number.isInteger(value) || value < 1 || value > 216) {
      throw new RangeError('Device returned an invalid WFS chunk size; expected an integer from 1 to 216 bytes.');
    }
    return value;
  }

  function errors(design, capabilities, availableAssetIds) {
    const result = [];
    const caps = capabilities || {};
    const assetIds = availableAssetIds instanceof Set
      ? availableAssetIds : new Set(availableAssetIds || []);
    const advertisedElements = typeof caps.el === 'string'
      ? new Set(caps.el.split(',').map(value => {
          const code = value.trim();
          return ELEMENT_CODES[code] || code;
        }).filter(Boolean))
      : null;

    if (!design || typeof design !== 'object' || Array.isArray(design)) {
      return ['Design must be a JSON object'];
    }
    if (design.schemaVersion !== 1) result.push('Unsupported Watch Face schema version');
    const expectedProfileId = typeof caps.pid === 'string' && caps.pid
      ? caps.pid : 'esp32-c3-gc9a01-240';
    if (design.deviceProfileId !== expectedProfileId) {
      result.push('Design targets a different device profile');
    }

    const canvas = design.canvas || {};
    const expectedWidth = Number.isInteger(Number(caps.cw)) && Number(caps.cw) > 0
      ? Number(caps.cw) : 240;
    const expectedHeight = Number.isInteger(Number(caps.ch)) && Number(caps.ch) > 0
      ? Number(caps.ch) : 240;
    const expectedShape = typeof caps.cs === 'string' && caps.cs
      ? caps.cs : 'circle';
    if (canvas.width !== expectedWidth || canvas.height !== expectedHeight) {
      result.push('This firmware requires a ' + expectedWidth + ' × ' + expectedHeight + ' logical canvas');
    }
    if (canvas.shape !== expectedShape) {
      result.push('This device profile requires a ' + expectedShape + ' canvas');
    }

    if (!caps.upload) result.push('This firmware does not currently accept face packages');

    const objects = Array.isArray(design.objects) ? design.objects : [];
    const maxObjects = Number.isInteger(caps.obj) && caps.obj >= 0 ? caps.obj : 16;
    if (objects.length > maxObjects) {
      result.push('This firmware supports at most ' + maxObjects + ' objects per face');
    }

    let jsonBytes = 0;
    try {
      const serializedDesign = JSON.stringify(design);
      jsonBytes = new TextEncoder().encode(serializedDesign).length;
      if (jsonNestingDepth(serializedDesign) > MAX_LAYOUT_NESTING_DEPTH) {
        result.push('Design JSON exceeds the firmware nesting-depth limit of ' +
          MAX_LAYOUT_NESTING_DEPTH);
      }
    } catch (_) {
      result.push('Design cannot be serialized as UTF-8 JSON');
    }
    const maxJsonBytes = Number.isInteger(caps.json) && caps.json > 0 ? caps.json : 16384;
    if (jsonBytes > maxJsonBytes) {
      result.push('Design JSON exceeds the device limit of ' + maxJsonBytes + ' bytes');
    }

    for (const object of objects) {
      const name = typeof object?.name === 'string' && object.name
        ? object.name : (object?.id || 'Unnamed object');
      const type = object?.type;
      const transform = object?.transform || {};
      const textStyle = object?.textStyle || {};
      const binding = object?.dataBinding || {};
      const style = object?.style || {};
      const handConfig = object?.handConfig || {};
      const renderHints = object?.renderHints || {};

      if (!SUPPORTED_TYPES.has(type)) {
        result.push(name + ': element ' + String(type) + ' is not supported by this firmware');
        continue;
      }

      // Mirror the firmware parser's element-specific property contract. The
      // JSON schema permits these fields on more than one element type.
      if (hasOwn(object, 'shape') && type !== 'shape') {
        result.push(name + ': shape is only valid on shape elements');
      }
      if (hasOwn(object, 'weatherFields') && type !== 'weather') {
        result.push(name + ': weatherFields is only valid on weather elements');
      }
      if (hasOwn(object, 'showSeconds') && type !== 'digital-clock') {
        result.push(name + ': showSeconds is only valid on digital clocks');
      }
      if (hasOwn(object, 'showAmPm') && type !== 'digital-clock') {
        result.push(name + ': showAmPm is only valid on digital clocks');
      }
      if (hasOwn(object, 'waveConfig') && type !== 'wave') {
        result.push(name + ': waveConfig is only valid on wave elements');
      }
      if (type === 'wave' && (!object.waveConfig || typeof object.waveConfig !== 'object' || Array.isArray(object.waveConfig))) {
        result.push(name + ': wave elements require a waveConfig object');
      }
      if (hasOwn(object, 'children') &&
          (!Array.isArray(object.children) || object.children.length > 0)) {
        result.push(name + ': nested children are not supported by this firmware');
      }
      if (typeof object.text === 'string' &&
          [...object.text].some(character => {
            const code = character.charCodeAt(0);
            return code < 0x20 || code > 0x7e;
          })) {
        result.push(name + ': text must contain printable ASCII characters only');
      }

      const [elementName, capabilityName] = TYPE_CAPABILITY[type];
      if (advertisedElements && !advertisedElements.has(elementName)) {
        result.push(name + ': device does not advertise ' + elementName);
      }
      if (hasOwn(caps, 'img') && type === 'image' && !caps.img) {
        result.push(name + ': RGB565 image assets are not enabled by this firmware');
      }
      if (hasOwn(caps, 'el') && advertisedElements && !advertisedElements.has(elementName)) {
        // The element-level capability is authoritative for this firmware profile.
      }

      for (const key of ['x', 'y', 'width', 'height']) {
        if (!finiteNumber(transform[key])) {
          result.push(name + ': transform.' + key + ' must be a finite number');
        }
      }
      if (finiteNumber(transform.x) && (transform.x < -1024 || transform.x > 2048)) {
        result.push(name + ': x is outside the firmware parser range');
      }
      if (finiteNumber(transform.y) && (transform.y < -1024 || transform.y > 2048)) {
        result.push(name + ': y is outside the firmware parser range');
      }
      if (finiteNumber(transform.width) && (transform.width <= 0 || transform.width > 2048)) {
        result.push(name + ': width is outside the firmware parser range');
      }
      if (finiteNumber(transform.height) && (transform.height <= 0 || transform.height > 2048)) {
        result.push(name + ': height is outside the firmware parser range');
      }
      if (transform.rotation !== undefined && transform.rotation !== 0) {
        result.push(name + ': rotation is not supported yet');
      }
      if (transform.opacity !== undefined &&
          (!finiteNumber(transform.opacity) || transform.opacity < 1 ||
           transform.opacity > 1)) {
        result.push(name + ': opacity must be numeric and fully opaque on this firmware');
      }
      if (transform.anchor !== undefined && transform.anchor !== 'top-left') {
        result.push(name + ': only top-left object anchoring is supported');
      }

      if (type === 'image') {
        if (!caps.img) result.push(name + ': RGB565 image assets are not enabled by this firmware');
        if (!assetIds.has(object.assetId)) result.push(name + ': source image asset is missing from this browser');
        // Original editor dimensions may exceed the display. The upload pipeline
        // crops to the circular visible area and validates the converted bitmap.
      }

      const font = textStyle.fontFamily;
      if (font && !SAFE_FONTS.has(font)) {
        result.push(name + ': font ' + font + ' is not available on the device yet');
      }
      if (textStyle.fontSize !== undefined &&
          (!finiteNumber(textStyle.fontSize) || textStyle.fontSize <= 0 || textStyle.fontSize > 256)) {
        result.push(name + ': font size is outside the device range');
      }
      if (textStyle.fontWeight !== undefined &&
          (!finiteNumber(textStyle.fontWeight) || ![400, 600].includes(textStyle.fontWeight))) {
        result.push(name + ': fontWeight must be numeric; this firmware supports 400 and 600 only');
      }
      if (textStyle.letterSpacing !== undefined &&
          (!finiteNumber(textStyle.letterSpacing) || textStyle.letterSpacing !== 0)) {
        result.push(name + ': letterSpacing must be numeric zero; nonzero spacing is not supported yet');
      }
      if (textStyle.scaleX !== undefined &&
          (!finiteNumber(textStyle.scaleX) || textStyle.scaleX < 0.1 || textStyle.scaleX > 8)) {
        result.push(name + ': horizontal glyph scale must be between 0.1 and 8');
      }
      if (textStyle.scaleY !== undefined &&
          (!finiteNumber(textStyle.scaleY) || textStyle.scaleY < 0.1 || textStyle.scaleY > 8)) {
        result.push(name + ': vertical glyph scale must be between 0.1 and 8');
      }
      if (['fontId', 'width', 'height'].some(key => hasOwn(textStyle, key))) {
        result.push(name + ': custom glyph font metrics are not supported yet');
      }
      const glyphNumericDefaults = [
        ['strokeWidth', 0], ['backgroundRadius', 0], ['opacity', 1],
        ['rotation', 0], ['zIndex', 0]
      ];
      const invalidGlyphNumeric = glyphNumericDefaults.some(([key, expected]) =>
        hasOwn(textStyle, key) &&
        (!finiteNumber(textStyle[key]) || textStyle[key] !== expected));
      if ((textStyle.stroke && textStyle.stroke !== 'none') ||
          invalidGlyphNumeric || textStyle.backgroundColor ||
          (textStyle.backgroundShape && textStyle.backgroundShape !== 'none') ||
          textStyle.visible === false) {
        result.push(name + ': advanced glyph styling is not supported yet');
      }
      if (style.backgroundColor) {
        result.push(name + ': separate shape background fills are not supported by this device');
      }
      if (style.strokeWidth !== undefined &&
          (!finiteNumber(style.strokeWidth) || !Number.isInteger(style.strokeWidth) ||
           style.strokeWidth < 0 || style.strokeWidth > 32)) {
        result.push(name + ': strokeWidth must be an integer from 0 to 32 pixels');
      }
      if (hasOwn(style, 'cornerRadius')) {
        const radius = style.cornerRadius;
        if (!finiteNumber(radius) || !Number.isInteger(radius) || radius < 0 || radius > 255) {
          result.push(name + ': cornerRadius must be an integer from 0 to 255 pixels');
        } else if (radius > 0 && (type !== 'shape' || object.shape !== 'rounded-rect')) {
          result.push(name + ': cornerRadius is rendered only for rounded-rectangle shape elements');
        }
      }
      if (type !== 'shape' && style.fill && !textStyle.fill) {
        result.push(name + ': style.fill is only rendered for shape elements; use textStyle.fill for text color');
      }
      if (type !== 'shape' && style.stroke) {
        result.push(name + ': style.stroke is only rendered for shape elements');
      }

      if (type === 'digital-clock' && binding.source !== 'time') {
        result.push(name + ': digital clock requires the time binding');
      }
      if (type === 'date' && binding.source !== 'date') {
        result.push(name + ': date requires the date binding');
      }
      if (type === 'weather' && binding.source !== 'temperature') {
        result.push(name + ': only temperature weather binding is supported currently');
      }
      if (binding.timezone || binding.fallbackText || binding.visibleWhenMissing === true) {
        result.push(name + ': this data-binding option is not supported by the device');
      }
      if (binding.source && !(
        (type === 'digital-clock' && binding.source === 'time') ||
        (type === 'date' && binding.source === 'date') ||
        (type === 'weather' && binding.source === 'temperature')
      )) {
        result.push(name + ': this data binding is not supported by the device');
      }
      if (binding.format && unsupportedFormat(binding.format, type)) {
        result.push(name + ': data format contains unsupported tokens');
      }
      if (hasOwn(object, 'weatherFields') && !Array.isArray(object.weatherFields)) {
        result.push(name + ': weatherFields must be an array');
      }
      if (Array.isArray(object.weatherFields) &&
          object.weatherFields.some(field => !['temperature', 'condition'].includes(field))) {
        result.push(name + ': only temperature and condition weather fields are supported');
      }
      if (type === 'weather' && Array.isArray(object.weatherFields) &&
          object.weatherFields.includes('condition') && caps.wc !== 1) {
        result.push(name + ': device does not advertise weather-condition rendering');
      }
      if (type === 'shape' && !['rect', 'circle', 'rounded-rect', 'line'].includes(object.shape || 'rect')) {
        result.push(name + ': unsupported shape kind');
      }
      if (Array.isArray(object.glyphOverrides) && object.glyphOverrides.length) {
        result.push(name + ': per-glyph overrides are not supported yet');
      }
      if (object.glyphAtlasAssetId) {
        result.push(name + ': custom glyph atlases are not supported by this firmware build');
      }
      if (object.glyphFallback && object.glyphFallback !== 'compatibility-error') {
        result.push(name + ': selected glyph fallback mode is not supported');
      }
      // Match the firmware parser's fixed wave sampling and timing budgets.
      if (type === 'wave' && object.waveConfig && typeof object.waveConfig === 'object') {
        const wave = object.waveConfig;
        const integerRanges = [['lineCount',2,12,8],['segments',4,24,18],['updateMs',100,1000,160]];
        for (const [key,min,max,fallback] of integerRanges) {
          const value = wave[key] ?? fallback;
          if (!Number.isInteger(value) || value < min || value > max) {
            result.push(name + ': waveConfig.' + key + ' must be an integer from ' + min + ' to ' + max);
          }
        }
        for (const [key,min,max,fallback] of [['speed',0,4,0.8],['amplitude',0,2,0.75],['phase',-6.2832,6.2832,0]]) {
          const value = wave[key] ?? fallback;
          if (!finiteNumber(value) || value < min || value > max) {
            result.push(name + ': waveConfig.' + key + ' is outside the firmware range');
          }
        }
        for (const key of ['color','highlightColor']) {
          if (wave[key] !== undefined && !/^#[0-9a-f]{6}$/i.test(String(wave[key]))) {
            result.push(name + ': waveConfig.' + key + ' must be #RRGGBB');
          }
        }
        if (wave.animate !== undefined && typeof wave.animate !== 'boolean') {
          result.push(name + ': waveConfig.animate must be boolean');
        }
      }
      if (Object.keys(handConfig).length && type !== 'analog-clock') {
        result.push(name + ': handConfig is only valid on analog clocks');
      }
      const handDefaults = {
        hour: {length:48,width:5,tail:4},
        minute: {length:72,width:3,tail:5},
        second: {length:86,width:1.5,tail:18}
      };
      for (const [handName, defaults] of Object.entries(handDefaults)) {
        const hand = handConfig[handName] || {};
        for (const [key, min, max] of [['length',0,100],['width',0.25,16],['tail',0,50]]) {
          const value = hand[key] ?? defaults[key];
          if (!Number.isFinite(Number(value)) || Number(value) < min || Number(value) > max) {
            result.push(name + ': invalid ' + handName + ' hand ' + key + ' (supported range ' + min + '–' + max + ')');
          }
        }
        if (hand.color !== undefined && !/^#[0-9a-f]{6}$/i.test(String(hand.color))) {
          result.push(name + ': ' + handName + ' hand color must be #RRGGBB');
        }
        if (hand.visible !== undefined && typeof hand.visible !== 'boolean') {
          result.push(name + ': ' + handName + ' hand visibility must be boolean');
        }
      }
      if (handConfig.showOuterRing !== undefined && typeof handConfig.showOuterRing !== 'boolean') {
        result.push(name + ': analog outer ring visibility must be boolean');
      }
      if (handConfig.showHourTicks !== undefined && typeof handConfig.showHourTicks !== 'boolean') {
        result.push(name + ': analog hour tick visibility must be boolean');
      }
      if (handConfig.centerColor !== undefined && !/^#[0-9a-f]{6}$/i.test(String(handConfig.centerColor))) {
        result.push(name + ': analog center color must be #RRGGBB');
      }
      if (handConfig.centerRadius !== undefined &&
          (!Number.isFinite(Number(handConfig.centerRadius)) ||
           Number(handConfig.centerRadius) < 0.5 || Number(handConfig.centerRadius) > 12)) {
        result.push(name + ': analog center radius must be between 0.5 and 12 pixels');
      }
      if (renderHints.requiresAntialias === true || renderHints.requiresBitmap === true) {
        result.push(name + ': requested render hint is not supported by the device');
      }
      if (hasOwn(object, 'clockMode') &&
          ((type === 'analog-clock' && object.clockMode !== 'analog') ||
           (type === 'digital-clock' && object.clockMode !== 'digital') ||
           !['analog-clock', 'digital-clock'].includes(type))) {
        result.push(name + ': clock mode does not match the selected clock element');
      }
      if (hasOwn(object, 'showSeconds') && typeof object.showSeconds !== 'boolean') {
        result.push(name + ': showSeconds must be a boolean');
      }
      if (hasOwn(object, 'showAmPm') && typeof object.showAmPm !== 'boolean') {
        result.push(name + ': showAmPm must be a boolean');
      }
      if (object.showAmPm === true && object.timeFormat !== '12h') {
        result.push(name + ': AM/PM can only be enabled in 12-hour mode');
      }
      if (object.showAmPm === false && object.timeFormat === '12h') {
        result.push(name + ': hiding AM/PM in 12-hour mode is not supported yet');
      }
    }

    return [...new Set(result)];
  }

    function validateR1Design(design) {
    const result = [];
    const matrix = globalThis.WFS_RENDERING_FEATURES;
    if (!matrix || matrix.profileId !== 'wfs-r1-240-circle') {
      return ['R1 rendering feature matrix is unavailable or has an unknown profile'];
    }
    const canvas = design && design.canvas ? design.canvas : {};
    const isColor = value => typeof value === 'string' &&
      /^#[0-9a-f]{6}$/i.test(value);
    if (canvas.width !== matrix.canvas.width ||
        canvas.height !== matrix.canvas.height ||
        canvas.shape !== matrix.canvas.shape ||
        !isColor(canvas.backgroundColor)) {
      result.push('canvas: R1 requires a 240×240 circular canvas and opaque #RRGGBB background');
    }

    const objects = Array.isArray(design && design.objects)
      ? design.objects : [];
    if (objects.length > matrix.objects.maximum) {
      result.push('objects: exceeds the R1 object limit of ' + matrix.objects.maximum);
    }
    const roundPixel = value =>
      Math.sign(value) * Math.floor(Math.abs(value) + 0.5);
    const allowedObjectKeys = {
      text: new Set(['id', 'type', 'name', 'visible', 'locked',
        'transform', 'text', 'textStyle']),
      shape: new Set(['id', 'type', 'name', 'visible', 'locked',
        'transform', 'shape', 'style'])
    };
    const allowedTransformKeys = new Set([
      'x', 'y', 'width', 'height', 'rotation', 'opacity', 'anchor', 'zIndex'
    ]);
    const allowedTextStyleKeys = new Set([
      'fontFamily', 'textAlign', 'fontWeight', 'fontSize', 'scaleX', 'scaleY',
      'fill', 'stroke', 'strokeWidth', 'backgroundColor', 'backgroundShape',
      'backgroundRadius', 'opacity', 'rotation', 'letterSpacing', 'visible',
      'zIndex'
    ]);
    const allowedShapeStyleKeys = new Set([
      'fill', 'stroke', 'strokeWidth', 'backgroundColor', 'cornerRadius'
    ]);

    objects.forEach((object, index) => {
      const prefix = 'objects[' + index + ']: ';
      if (!object || typeof object !== 'object') {
        result.push(prefix + 'must be an object');
        return;
      }
      const type = object.type;
      const allowedKeys = allowedObjectKeys[type];
      if (!allowedKeys) {
        result.push(prefix + 'only static text and shape objects are supported');
        return;
      }
      if (Object.keys(object).some(key => !allowedKeys.has(key))) {
        result.push(prefix + 'contains a dynamic or unsupported object property');
      }

      const transform = object.transform || {};
      if (Object.keys(transform).some(key => !allowedTransformKeys.has(key))) {
        result.push(prefix + 'transform contains unsupported properties');
      }
      const x = Number(transform.x);
      const y = Number(transform.y);
      const width = Number(transform.width);
      const height = Number(transform.height);
      const zIndex = Number(transform.zIndex ?? 0);
      if (![x, y, width, height].every(Number.isFinite) ||
          x < -1024 || x > 2048 || y < -1024 || y > 2048 ||
          width <= 0 || width > 2048 || height <= 0 || height > 2048 ||
          !Number.isInteger(zIndex) || zIndex < -32768 || zIndex > 32767 ||
          roundPixel(width) <= 0 || roundPixel(height) <= 0) {
        result.push(prefix + 'transform geometry is outside the R1 integer range');
      }
      if (Number(transform.rotation ?? 0) !== 0 ||
          Number(transform.opacity ?? 1) !== 1 ||
          (transform.anchor ?? 'top-left') !== 'top-left') {
        result.push(prefix + 'requires rotation 0°, opacity 100% and top-left anchor');
      }

      if (type === 'shape') {
        const style = object.style || {};
        if (Object.keys(style).some(key => !allowedShapeStyleKeys.has(key))) {
          result.push(prefix + 'shape style contains unsupported properties');
        }
        if (object.shape !== 'rect' && object.shape !== 'circle') {
          result.push(prefix + 'only filled rectangles and circles are supported');
        }
        if (!isColor(style.fill) ||
            (style.stroke !== undefined) ||
            Number(style.strokeWidth ?? 0) !== 0 ||
            Number(style.cornerRadius ?? 0) !== 0 ||
            (style.backgroundColor !== undefined && style.backgroundColor !== '')) {
          result.push(prefix + 'requires an opaque fill with no stroke or rounded corners');
        }
        if (object.shape === 'circle' &&
            roundPixel(width) !== roundPixel(height)) {
          result.push(prefix + 'circle width and height must round to the same pixel size');
        }
      } else {
        const style = object.textStyle || {};
        if (Object.keys(style).some(key => !allowedTextStyleKeys.has(key))) {
          result.push(prefix + 'text style contains unsupported properties');
        }
        const text = object.text;
        const scale = Number(style.fontSize) / matrix.text.lineHeight;
        const requiresJsonEscape = typeof text === 'string' &&
          matrix.text.jsonEscapePolicy === 'reject-backslash-and-quote' &&
          /["\\\\]/.test(text);
        if (typeof text !== 'string' || text.length > matrix.text.maxCharacters ||
            /[^\x20-\x7e]/.test(text)) {
          result.push(prefix + 'text must be single-line printable ASCII within the R1 length limit');
        } else if (requiresJsonEscape) {
          result.push(prefix + 'text cannot contain quote or backslash characters that require JSON escaping in R1');
        }
        if (style.fontFamily !== matrix.text.fontId ||
            !Number.isInteger(scale) || scale < matrix.text.minScale ||
            scale > matrix.text.maxScale ||
            Number(style.fontWeight ?? 400) !== 400 ||
            Number(style.letterSpacing ?? 0) !== 0 ||
            Number(style.scaleX ?? 1) !== 1 ||
            Number(style.scaleY ?? 1) !== 1 ||
            !matrix.text.alignment.includes(style.textAlign ?? 'left') ||
            !isColor(style.fill)) {
          result.push(prefix + 'text style does not match WFS Mono 5x7 v1 R1 metrics');
        }
        if ((style.stroke !== undefined && style.stroke !== 'none') ||
            Number(style.strokeWidth ?? 0) !== 0 ||
            (style.backgroundColor !== undefined && style.backgroundColor !== '') ||
            (style.backgroundShape !== undefined && style.backgroundShape !== 'none') ||
            Number(style.backgroundRadius ?? 0) !== 0 ||
            Number(style.opacity ?? 1) !== 1 ||
            Number(style.rotation ?? 0) !== 0 ||
            Number(style.zIndex ?? 0) !== 0 ||
            style.visible === false) {
          result.push(prefix + 'text style includes a non-R1 visual effect');
        }
      }
    });
    return [...new Set(result)];
  }

  return Object.freeze({ errors, validateChunkSize, validateCapabilities, validateR1Design });
});
