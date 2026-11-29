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

  root.WFSR1Preview = Object.freeze({
    isCompatible,
    buildPath,
    drawText
  });
})(globalThis);
