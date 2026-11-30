(function attachWfsR1Preview(root) {
  'use strict';

  const SVG_NS = 'http://www.w3.org/2000/svg';
  const FONT_ID = 'WFS Mono 5x7 v1';

  function getAssets() {
    return root.WFS_RENDERING_ASSETS?.wfsMono5x7V1 || null;
  }

  function getMetrics() {
    return root.WFS_RENDERING_FEATURES?.text || null;
  }

  function roundHalfAwayFromZero(value) {
    if (!Number.isFinite(value)) return NaN;
    return Math.sign(value) * Math.floor(Math.abs(value) + 0.5);
  }

  function isCompatible(style, text) {
    const font = getAssets();
    const metrics = getMetrics();
    if (!font || !metrics || !style || style.fontFamily !== FONT_ID ||
        font.id !== FONT_ID || font.firstCodepoint !== metrics.firstCodepoint ||
        font.glyphCount !== metrics.glyphCount ||
        font.glyphWidth !== metrics.glyphWidth ||
        font.glyphHeight !== metrics.glyphHeight ||
        font.advance !== metrics.advance ||
        font.lineHeight !== metrics.lineHeight ||
        !Array.isArray(font.rows) ||
        font.rows.length !== metrics.glyphCount * metrics.glyphHeight) {
      return false;
    }
    if (text !== undefined) {
      const source = String(text ?? '');
      if (source.length > 256) return false;
      for (let i = 0; i < source.length; i += 1) {
        const code = source.charCodeAt(i);
        if (code < 0x20 || code > 0x7e ||
            (metrics.jsonEscapePolicy === 'reject-backslash-and-quote' &&
             (code === 0x22 || code === 0x5c))) return false;
      }
    }
    const fontSize = Number(style.fontSize ?? metrics.lineHeight);
    const scale = fontSize / metrics.lineHeight;
    return Number.isInteger(scale) &&
      scale >= metrics.minScale && scale <= metrics.maxScale &&
      Number(style.fontWeight ?? 400) === 400 &&
      Number(style.letterSpacing ?? 0) === 0 &&
      Number(style.scaleX ?? 1) === 1 &&
      Number(style.scaleY ?? 1) === 1 &&
      metrics.alignment.includes(style.textAlign ?? 'left') &&
      /^#[0-9a-f]{6}$/i.test(String(style.fill ?? '#ffffff'));
  }

  function buildPath(text, style, box) {
    if (!isCompatible(style, text) || !box) return null;
    const font = getAssets();
    const metrics = getMetrics();
    const width = roundHalfAwayFromZero(Number(box.width));
    const height = roundHalfAwayFromZero(Number(box.height));
    if (!Number.isInteger(width) || !Number.isInteger(height) ||
        width <= 0 || height <= 0) return null;

    const source = String(text ?? '');
    if (source.length > metrics.maxCharacters) return null;
    for (let i = 0; i < source.length; i += 1) {
      const code = source.charCodeAt(i);
      if (code === 10) continue;
      if (code < metrics.firstCodepoint ||
          code >= metrics.firstCodepoint + metrics.glyphCount) return null;
    }

    const scale = Number(style.fontSize ?? metrics.lineHeight) /
      metrics.lineHeight;
    const advance = metrics.advance * scale;
    const lineHeight = metrics.lineHeight * scale;
    const lines = source.split('\n');
    const blockTop = Math.floor((height - lines.length * lineHeight) / 2);
    const alignment = style.textAlign ?? 'left';
    let path = '';

    lines.forEach((line, lineIndex) => {
      const lineWidth = line.length * advance;
      let lineLeft = 0;
      if (alignment === 'center') {
        lineLeft = Math.floor((width - lineWidth) / 2);
      } else if (alignment === 'right') {
        lineLeft = width - lineWidth;
      }
      const lineTop = blockTop + lineIndex * lineHeight;

      for (let charIndex = 0; charIndex < line.length; charIndex += 1) {
        const code = line.charCodeAt(charIndex);
        const glyphOffset =
          (code - metrics.firstCodepoint) * metrics.glyphHeight;
        const glyphLeft = lineLeft + charIndex * advance;
        for (let row = 0; row < metrics.glyphHeight; row += 1) {
          const bits = font.rows[glyphOffset + row];
          const y = lineTop + row * scale;
          for (let column = 0; column < metrics.glyphWidth; column += 1) {
            if ((bits & (1 << (metrics.glyphWidth - 1 - column))) === 0) continue;
            const x = glyphLeft + column * scale;
            path += 'M' + x + ' ' + y + 'h' + scale + 'v' + scale +
              'h-' + scale + 'Z';
          }
        }
      }
    });

    return Object.freeze({
      width,
      height,
      path,
      fill: String(style.fill ?? '#ffffff').toLowerCase(),
      scale
    });
  }

  function drawText(element, text, style, box) {
    if (!element || typeof document === 'undefined') return false;
    const geometry = buildPath(text, style, box);
    if (!geometry) return false;

    const svg = document.createElementNS(SVG_NS, 'svg');
    svg.setAttribute('viewBox',
      '0 0 ' + geometry.width + ' ' + geometry.height);
    svg.setAttribute('preserveAspectRatio', 'none');
    svg.setAttribute('width', '100%');
    svg.setAttribute('height', '100%');
    svg.setAttribute('aria-hidden', 'true');
    svg.style.cssText =
      'display:block;width:100%;height:100%;overflow:hidden;pointer-events:none';

    const path = document.createElementNS(SVG_NS, 'path');
    path.setAttribute('d', geometry.path);
    path.setAttribute('fill', geometry.fill);
    svg.append(path);
    element.replaceChildren(svg);
    return true;
  }

  function colorToRgb565(value) {
    const match = /^#([0-9a-f]{6})$/i.exec(String(value ?? ''));
    if (!match) return null;
    const rgb = Number.parseInt(match[1], 16);
    const red = (rgb >>> 16) & 0xff;
    const green = (rgb >>> 8) & 0xff;
    const blue = rgb & 0xff;
    return ((red >>> 3) << 11) | ((green >>> 2) << 5) | (blue >>> 3);
  }

  function insideRoundAperture(x, y) {
    if (x < 0 || y < 0 || x >= 240 || y >= 240) return false;
    const dx = x * 2 + 1 - 240;
    const dy = y * 2 + 1 - 240;
    return dx * dx + dy * dy < 240 * 240;
  }

  function initializeFramebuffer(background) {
    const pixels = new Uint16Array(240 * 240);
    for (let y = 0; y < 240; y += 1) {
      for (let x = 0; x < 240; x += 1) {
        pixels[y * 240 + x] = insideRoundAperture(x, y) ? background : 0;
      }
    }
    return pixels;
  }

  function drawFramebufferRectangle(pixels, x, y, width, height, color) {
    const left = Math.max(0, x);
    const top = Math.max(0, y);
    const right = Math.min(240, x + width);
    const bottom = Math.min(240, y + height);
    for (let py = top; py < bottom; py += 1) {
      const row = py * 240;
      for (let px = left; px < right; px += 1) {
        if (insideRoundAperture(px, py)) pixels[row + px] = color;
      }
    }
  }

  function drawFramebufferCircle(pixels, x, y, width, color) {
    const centerXTwice = x * 2 + width;
    const centerYTwice = y * 2 + width;
    const radiusSquared = width * width;
    const left = Math.max(0, x);
    const top = Math.max(0, y);
    const right = Math.min(240, x + width);
    const bottom = Math.min(240, y + width);
    for (let py = top; py < bottom; py += 1) {
      const dy = py * 2 + 1 - centerYTwice;
      const dySquared = dy * dy;
      const row = py * 240;
      for (let px = left; px < right; px += 1) {
        const dx = px * 2 + 1 - centerXTwice;
        if (dx * dx + dySquared < radiusSquared &&
            insideRoundAperture(px, py)) {
          pixels[row + px] = color;
        }
      }
    }
  }

  function drawFramebufferText(pixels, text, style, transform, color) {
    const font = getAssets();
    const metrics = getMetrics();
    const scale = Number(style.fontSize ?? metrics.lineHeight) /
      metrics.lineHeight;
    const advance = metrics.advance * scale;
    const lineHeight = metrics.lineHeight * scale;
    const textWidth = text.length * advance;
    let lineLeft = roundHalfAwayFromZero(Number(transform.x));
    if (style.textAlign === 'center') {
      lineLeft += Math.floor((roundHalfAwayFromZero(Number(transform.width)) -
        textWidth) / 2);
    } else if (style.textAlign === 'right') {
      lineLeft += roundHalfAwayFromZero(Number(transform.width)) - textWidth;
    }
    const top = roundHalfAwayFromZero(Number(transform.y)) +
      Math.floor((roundHalfAwayFromZero(Number(transform.height)) -
        lineHeight) / 2);

    for (let charIndex = 0; charIndex < text.length; charIndex += 1) {
      const code = text.charCodeAt(charIndex);
      const glyphOffset = (code - metrics.firstCodepoint) *
        metrics.glyphHeight;
      const glyphLeft = lineLeft + charIndex * advance;
      for (let row = 0; row < metrics.glyphHeight; row += 1) {
        const bits = font.rows[glyphOffset + row];
        const pyTop = top + row * scale;
        for (let column = 0; column < metrics.glyphWidth; column += 1) {
          if ((bits & (1 << (metrics.glyphWidth - 1 - column))) === 0) continue;
          const pxLeft = glyphLeft + column * scale;
          for (let sy = 0; sy < scale; sy += 1) {
            const py = pyTop + sy;
            if (py < 0 || py >= 240) continue;
            const pixelRow = py * 240;
            for (let sx = 0; sx < scale; sx += 1) {
              const px = pxLeft + sx;
              if (px >= 0 && px < 240 && insideRoundAperture(px, py)) {
                pixels[pixelRow + px] = color;
              }
            }
          }
        }
      }
    }
  }

  function renderScene(scene) {
    const background = colorToRgb565(scene.backgroundColor);
    if (background === null || !Array.isArray(scene.objects) ||
        scene.objects.length > 128) return null;
    const ordered = scene.objects.map((object, index) => ({ object, index }))
      .filter(item => item.object.visible !== false)
      .sort((a, b) =>
        (Number(a.object.transform?.zIndex ?? 0) -
          Number(b.object.transform?.zIndex ?? 0)) ||
        (a.index - b.index));
    const pixels = initializeFramebuffer(background);

    for (const item of ordered) {
      const object = item.object;
      const transform = object.transform || {};
      const x = roundHalfAwayFromZero(Number(transform.x));
      const y = roundHalfAwayFromZero(Number(transform.y));
      const width = roundHalfAwayFromZero(Number(transform.width));
      const height = roundHalfAwayFromZero(Number(transform.height));
      if (![x, y, width, height].every(Number.isInteger) ||
          width <= 0 || height <= 0) return null;

      if (object.type === 'shape') {
        const color = colorToRgb565(object.style?.fill);
        if (color === null) return null;
        if (object.shape === 'rect') {
          drawFramebufferRectangle(pixels, x, y, width, height, color);
        } else if (object.shape === 'circle' && width === height) {
          drawFramebufferCircle(pixels, x, y, width, color);
        } else {
          return null;
        }
      } else if (object.type === 'text') {
        const style = object.textStyle || {};
        if (!isCompatible(style, object.text)) return null;
        const color = colorToRgb565(style.fill);
        if (color === null) return null;
        drawFramebufferText(pixels, String(object.text), style, transform, color);
      } else {
        return null;
      }
    }
    return pixels;
  }

  function framebufferToRgba(pixels) {
    const rgba = new Uint8ClampedArray(pixels.length * 4);
    for (let i = 0; i < pixels.length; i += 1) {
      const value = pixels[i];
      const red = (value >>> 11) & 0x1f;
      const green = (value >>> 5) & 0x3f;
      const blue = value & 0x1f;
      rgba[i * 4] = Math.round(red * 255 / 31);
      rgba[i * 4 + 1] = Math.round(green * 255 / 63);
      rgba[i * 4 + 2] = Math.round(blue * 255 / 31);
      rgba[i * 4 + 3] = 255;
    }
    return rgba;
  }

  function drawDesign(element, design) {
    if (!element || typeof document === 'undefined' || !design ||
        !root.WfsDeviceCompatibility ||
        root.WfsDeviceCompatibility.validateR1Design(design).length !== 0) {
      return false;
    }
    const pixels = renderScene({
      backgroundColor: design.canvas.backgroundColor,
      objects: design.objects
    });
    if (!pixels) return false;

    const canvas = document.createElement('canvas');
    canvas.width = 240;
    canvas.height = 240;
    const context = canvas.getContext('2d');
    if (!context || typeof context.createImageData !== 'function') return false;
    const imageData = context.createImageData(240, 240);
    imageData.data.set(framebufferToRgba(pixels));
    context.imageSmoothingEnabled = false;
    context.putImageData(imageData, 0, 0);
    canvas.className = 'r1-device-framebuffer';
    canvas.setAttribute('aria-hidden', 'true');
    canvas.style.cssText =
      'display:block;width:100%;height:100%;border-radius:inherit;' +
      'image-rendering:pixelated;pointer-events:none';
    element.append(canvas);
    return true;
  }

  function toRgb565LittleEndianBytes(pixels) {
    const bytes = new Uint8Array(pixels.length * 2);
    for (let i = 0; i < pixels.length; i += 1) {
      bytes[i * 2] = pixels[i] & 0xff;
      bytes[i * 2 + 1] = (pixels[i] >>> 8) & 0xff;
    }
    return bytes;
  }

  root.WFSR1Preview = Object.freeze({
    isCompatible,
    buildPath,
    drawText,
    renderScene,
    toRgb565LittleEndianBytes,
    drawDesign
  });
})(globalThis);
