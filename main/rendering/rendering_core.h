#pragma once

#include <cstddef>
#include <cstdint>
#include "rendering_feature_matrix.h"

namespace watch::rendering {

constexpr uint16_t kCanvasWidth = kR1CanvasWidth;
constexpr uint16_t kCanvasHeight = kR1CanvasHeight;
constexpr size_t kBitmapFontGlyphCount = kR1FontGlyphCount;
constexpr size_t kBitmapFontRowsPerGlyph = kR1FontGlyphHeight;
constexpr size_t kBitmapFontTableBytes =
    kBitmapFontGlyphCount * kBitmapFontRowsPerGlyph;
constexpr size_t kMaximumSceneObjects = kR1MaximumSceneObjects;

struct TileView {
    uint16_t* pixels = nullptr;
    uint16_t origin_x = 0U;
    uint16_t origin_y = 0U;
    uint16_t width = 0U;
    uint16_t height = 0U;
    size_t stride = 0U;  // In uint16_t pixels, not bytes.
};

struct PixelRect {
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
};

struct TextBox {
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
};

enum class TextAlign : uint8_t {
    kLeft = 0,
    kCenter,
    kRight,
};

enum class RenderObjectType : uint8_t {
    kRectangle = 1,
    kCircle = 2,
    kText = 3,
};

constexpr uint8_t kRenderObjectVisible = 1U;

struct RenderObject {
    int16_t z_index = 0;
    RenderObjectType type = RenderObjectType::kRectangle;
    uint8_t flags = kRenderObjectVisible;
    uint16_t color_rgb565 = 0U;
    int16_t x = 0;
    int16_t y = 0;
    int16_t width = 0;
    int16_t height = 0;
    uint32_t text_offset = 0U;
    uint16_t text_length = 0U;
    uint8_t text_scale = 1U;
    TextAlign text_alignment = TextAlign::kLeft;
};

struct RenderSceneView {
    uint16_t background_rgb565 = 0U;
    const RenderObject* objects = nullptr;
    size_t object_count = 0U;
    const char* text_bytes = nullptr;
    size_t text_bytes_length = 0U;
    const uint8_t* glyph_table_rows = nullptr;
};

enum class RenderError : uint8_t {
    kOk = 0,
    kNullPixels,
    kInvalidTile,
    kInvalidRectangle,
    kInvalidCircle,
    kNullGlyph,
    kInvalidGlyph,
    kInvalidScale,
    kNullOutput,
    kNullText,
    kNullGlyphTable,
    kInvalidText,
    kInvalidTextBox,
    kInvalidAlignment,
    kTextTooLarge,
    kNullObjects,
    kTooManyObjects,
    kInvalidObjectType,
    kInvalidObjectFlags,
    kInvalidObjectGeometry,
    kInvalidTextReference,
};

// Rounds half away from zero. Returns false for non-finite or out-of-range
// values; callers must reject those values instead of clamping them.
bool round_half_away_from_zero(double value, int32_t* output);

// R1 color conversion: truncate to the high 5/6/5 bits, without dithering.
uint16_t rgb888_to_rgb565(uint8_t red, uint8_t green, uint8_t blue);

// Pixel-center test for the fixed 240x240 circular display aperture.
bool pixel_inside_round_aperture(int32_t x, int32_t y);

// Initializes one caller-owned tile. Pixels outside the round aperture are
// set to zero; pixels inside receive the opaque RGB565 background.
RenderError initialize_tile(const TileView& tile, uint16_t background);

// Draws an axis-aligned, filled, half-open integer rectangle. Drawing is
// clipped to both the supplied tile and the circular display aperture.
RenderError draw_filled_rectangle(
    const TileView& tile,
    const PixelRect& rectangle,
    uint16_t color);

// Draws a filled circle using doubled integer coordinates. The pixel-center
// coverage rule is dx^2 + dy^2 < radius_twice^2; no floating point is used.
// center_x_twice and center_y_twice represent twice the logical center.
RenderError draw_filled_circle(
    const TileView& tile,
    int32_t center_x_twice,
    int32_t center_y_twice,
    int32_t radius_twice,
    uint16_t color);

// Draws one 5x7 monochrome glyph. Each row uses bit 4 for the leftmost
// pixel; bits 7..5 must be zero. Scale is an integer in [1,4].
RenderError draw_bitmap_glyph_5x7(
    const TileView& tile,
    const uint8_t* glyph_rows,
    int32_t x,
    int32_t y,
    uint8_t scale,
    uint16_t color);

// Draws a printable-ASCII text block using a caller-owned 95*7 byte glyph
// table indexed from U+0020. LF starts a new line. Each line has a 6*scale
// advance and each line has an 8*scale height. The layout box controls
// alignment only; glyph pixels are clipped to tile/canvas/aperture.
RenderError draw_text_5x7(
    const TileView& tile,
    const uint8_t* glyph_table_rows,
    const char* text,
    size_t text_length,
    const TextBox& layout_box,
    TextAlign alignment,
    uint8_t scale,
    uint16_t color);

// Renders a bounded scene in ascending z-index; equal z-index preserves source
// array order. Object records and text/font storage remain caller-owned.
RenderError render_scene_tile(
    const TileView& tile,
    const RenderSceneView& scene);

// Returns the built-in, versioned WFS Mono 5x7 v1 glyph table.
const uint8_t* wfs_mono_5x7_v1_glyph_rows();
const char* wfs_mono_5x7_v1_sha256();

const char* render_error_name(RenderError error);

}  // namespace watch::rendering
