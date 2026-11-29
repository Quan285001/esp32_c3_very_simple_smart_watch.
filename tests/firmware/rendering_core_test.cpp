#include "rendering_core.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

using namespace watch::rendering;

namespace {

void set_test_glyph(uint8_t* table, uint8_t ascii, const uint8_t rows[7]) {
    const size_t offset = static_cast<size_t>(ascii - 0x20U) * 7U;
    for (size_t row = 0; row < 7U; ++row) table[offset + row] = rows[row];
}

void test_rounding_and_color() {
    int32_t output = 0;
    assert(round_half_away_from_zero(0.5, &output) && output == 1);
    assert(round_half_away_from_zero(-0.5, &output) && output == -1);
    assert(round_half_away_from_zero(1.49, &output) && output == 1);
    assert(round_half_away_from_zero(-1.49, &output) && output == -1);
    assert(!round_half_away_from_zero(std::numeric_limits<double>::infinity(), &output));
    assert(!round_half_away_from_zero(std::numeric_limits<double>::quiet_NaN(), &output));
    assert(!round_half_away_from_zero(1.0, nullptr));
    assert(!round_half_away_from_zero(2147483648.0, &output));

    assert(rgb888_to_rgb565(255, 255, 255) == 0xffffU);
    assert(rgb888_to_rgb565(8, 4, 8) == 0x0821U);
    assert(rgb888_to_rgb565(0, 0, 0) == 0x0000U);
}

void test_aperture_pixel_centers() {
    assert(!pixel_inside_round_aperture(-1, 120));
    assert(!pixel_inside_round_aperture(240, 120));
    assert(!pixel_inside_round_aperture(0, 0));
    assert(pixel_inside_round_aperture(0, 120));
    assert(pixel_inside_round_aperture(120, 120));
    assert(pixel_inside_round_aperture(239, 120));
}

void test_tile_initialization_and_rectangle() {
    uint16_t pixels[16] = {};
    const TileView tile{pixels, 118U, 118U, 4U, 4U, 4U};
    const uint16_t background = 0x1234U;
    assert(initialize_tile(tile, background) == RenderError::kOk);
    assert(pixels[0] == background);
    assert(pixels[15] == background);

    const PixelRect rectangle{119, 119, 2, 2};
    assert(draw_filled_rectangle(tile, rectangle, 0xabcdU) == RenderError::kOk);
    assert(pixels[5] == 0xabcdU);
    assert(pixels[6] == 0xabcdU);
    assert(pixels[9] == 0xabcdU);
    assert(pixels[10] == 0xabcdU);
    assert(pixels[4] == background);
    assert(pixels[7] == background);
}

void test_circle_and_aperture_clipping() {
    uint16_t pixels[16] = {};
    const TileView tile{pixels, 118U, 118U, 4U, 4U, 4U};
    assert(initialize_tile(tile, 0U) == RenderError::kOk);
    // Center (120,120), radius 1.0; four central pixel centers are inside.
    assert(draw_filled_circle(tile, 240, 240, 2, 0xffffU) == RenderError::kOk);
    assert(pixels[5] == 0xffffU);
    assert(pixels[6] == 0xffffU);
    assert(pixels[9] == 0xffffU);
    assert(pixels[10] == 0xffffU);
    assert(pixels[0] == 0U);
    assert(draw_filled_circle(tile, 240, 240, 0, 1U) ==
           RenderError::kInvalidCircle);
}

void test_bitmap_glyph_rasterization() {
    uint16_t pixels[12U * 14U] = {};
    const TileView tile{pixels, 100U, 100U, 12U, 14U, 12U};
    assert(initialize_tile(tile, 0U) == RenderError::kOk);
    const uint8_t glyph[7] = {0x11U, 0U, 0U, 0U, 0U, 0U, 0U};
    assert(draw_bitmap_glyph_5x7(tile, glyph, 100, 100, 2U, 0xffffU) ==
           RenderError::kOk);
    assert(pixels[0] == 0xffffU);
    assert(pixels[1] == 0xffffU);
    assert(pixels[12] == 0xffffU);
    assert(pixels[13] == 0xffffU);
    assert(pixels[8] == 0xffffU);
    assert(pixels[9] == 0xffffU);
    assert(pixels[20] == 0xffffU);
    assert(pixels[21] == 0xffffU);
    assert(pixels[2] == 0U);

    assert(draw_bitmap_glyph_5x7(tile, nullptr, 100, 100, 1U, 1U) ==
           RenderError::kNullGlyph);
    assert(draw_bitmap_glyph_5x7(tile, glyph, 100, 100, 0U, 1U) ==
           RenderError::kInvalidScale);
    const uint8_t invalid_glyph[7] = {0x20U, 0U, 0U, 0U, 0U, 0U, 0U};
    assert(draw_bitmap_glyph_5x7(
               tile, invalid_glyph, 100, 100, 1U, 1U) ==
           RenderError::kInvalidGlyph);
}

void test_text_layout_and_validation() {
    uint8_t glyph_table[kBitmapFontTableBytes] = {};
    const uint8_t letter_a[7] = {
        0x0eU, 0x11U, 0x11U, 0x1fU, 0x11U, 0x11U, 0x11U};
    set_test_glyph(glyph_table, static_cast<uint8_t>('A'), letter_a);

    uint16_t pixels[32U * 24U] = {};
    const TileView tile{pixels, 100U, 100U, 32U, 24U, 32U};
    assert(initialize_tile(tile, 0U) == RenderError::kOk);

    // "AA" is 12 pixels wide and 8 pixels high. Centering in 24x16
    // places it at x=106, y=104. The first A starts with 01110.
    assert(draw_text_5x7(
        tile, glyph_table, "AA", 2U, TextBox{100, 100, 24, 16},
        TextAlign::kCenter, 1U, 0xffffU) == RenderError::kOk);
    assert(pixels[4U * 32U + 7U] == 0xffffU);  // x=107, y=104
    assert(pixels[4U * 32U + 6U] == 0U);       // x=106, y=104
    assert(pixels[4U * 32U + 13U] == 0xffffU); // second glyph starts at x=113
    assert(pixels[4U * 32U + 18U] == 0U);

    // LF creates a second 8-pixel line; the two-line block is vertically
    // centered in 24 pixels with a 4-pixel top offset.
    for (size_t i = 0; i < 32U * 24U; ++i) pixels[i] = 0U;
    assert(draw_text_5x7(
        tile, glyph_table, "A\nA", 3U, TextBox{100, 100, 24, 24},
        TextAlign::kLeft, 1U, 0xffffU) == RenderError::kOk);
    assert(pixels[4U * 32U] == 0U);  // A's top-left is blank.
    assert(pixels[5U * 32U] == 0xffffU);
    assert(pixels[13U * 32U] == 0xffffU);

    // Invalid control characters are rejected before any pixel is written.
    for (size_t i = 0; i < 32U * 24U; ++i) pixels[i] = 0U;
    assert(draw_text_5x7(
        tile, glyph_table, "A\tA", 3U, TextBox{100, 100, 24, 16},
        TextAlign::kLeft, 1U, 0xffffU) == RenderError::kInvalidText);
    for (uint16_t pixel : pixels) assert(pixel == 0U);

    assert(draw_text_5x7(
        tile, glyph_table, nullptr, 1U, TextBox{100, 100, 24, 16},
        TextAlign::kLeft, 1U, 0xffffU) == RenderError::kNullText);
    assert(draw_text_5x7(
        tile, glyph_table, "A", 1U, TextBox{100, 100, 0, 16},
        TextAlign::kLeft, 1U, 0xffffU) == RenderError::kInvalidTextBox);
    assert(draw_text_5x7(
        tile, glyph_table, "A", 1U, TextBox{100, 100, 24, 16},
        static_cast<TextAlign>(99), 1U, 0xffffU) ==
        RenderError::kInvalidAlignment);
    assert(draw_text_5x7(
        tile, nullptr, "A", 1U, TextBox{100, 100, 24, 16},
        TextAlign::kLeft, 1U, 0xffffU) == RenderError::kNullGlyphTable);
}

void test_r1_feature_matrix_constants() {
    assert(std::strcmp(kR1ProfileId, "wfs-r1-240-circle") == 0);
    assert(kCanvasWidth == 240U && kCanvasHeight == 240U);
    assert(kMaximumSceneObjects == 128U);
    assert(kR1FontGlyphCount == 95U && kR1FontGlyphWidth == 5U &&
           kR1FontGlyphHeight == 7U);
    assert(kR1FontAdvance == 6U && kR1FontLineHeight == 8U);
    assert(kR1FontMinScale == 1U && kR1FontMaxScale == 4U);
}

void test_bundled_wfs_mono_font_asset() {
    const uint8_t* rows = wfs_mono_5x7_v1_glyph_rows();
    assert(rows != nullptr);
    assert(std::strcmp(wfs_mono_5x7_v1_sha256(),
        "e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e") == 0);
    const uint8_t expected_a[7] = {0x04U, 0x0aU, 0x11U, 0x11U, 0x1fU, 0x11U, 0x11U};
    const size_t a_offset = static_cast<size_t>('A' - 0x20) * 7U;
    for (size_t i = 0; i < 7U; ++i) assert(rows[a_offset + i] == expected_a[i]);

    uint16_t pixels[16U * 16U] = {};
    const TileView tile{pixels, 112U, 112U, 16U, 16U, 16U};
    assert(initialize_tile(tile, 0U) == RenderError::kOk);
    assert(draw_text_5x7(
        tile, rows, "A", 1U, TextBox{120, 120, 16, 16},
        TextAlign::kLeft, 1U, 0xffffU) == RenderError::kOk);
    assert(pixels[12U * 16U + 10U] == 0xffffU);
}

void test_scene_composition_and_validation() {
    uint16_t pixels[16U * 16U] = {};
    const TileView tile{pixels, 112U, 112U, 16U, 16U, 16U};
    const RenderObject objects[] = {
        {5, RenderObjectType::kRectangle, kRenderObjectVisible,
         0xf800U, 118, 118, 4, 4, 0U, 0U, 1U, TextAlign::kLeft},
        {-1, RenderObjectType::kRectangle, kRenderObjectVisible,
         0x07e0U, 118, 118, 4, 4, 0U, 0U, 1U, TextAlign::kLeft},
        {5, RenderObjectType::kRectangle, kRenderObjectVisible,
         0x001fU, 118, 118, 4, 4, 0U, 0U, 1U, TextAlign::kLeft},
        {0, RenderObjectType::kRectangle, 0U,
         0xffffU, 118, 118, 4, 4, 0U, 0U, 1U, TextAlign::kLeft},
    };
    const RenderSceneView scene{0x1111U, objects, 4U, nullptr, 0U, nullptr};
    assert(render_scene_tile(tile, scene) == RenderError::kOk);
    assert(pixels[8U * 16U + 8U] == 0x001fU); // z=5 tie: later source wins.
    assert(pixels[0] == 0x1111U);             // background remains visible.

    // Invalid geometry is rejected before the destination tile is modified.
    for (uint16_t& pixel : pixels) pixel = 0x7777U;
    RenderObject invalid = objects[0];
    invalid.width = 0;
    const RenderSceneView invalid_scene{0x0000U, &invalid, 1U, nullptr, 0U, nullptr};
    assert(render_scene_tile(tile, invalid_scene) ==
           RenderError::kInvalidObjectGeometry);
    for (uint16_t pixel : pixels) assert(pixel == 0x7777U);

    const RenderSceneView null_objects{0U, nullptr, 1U, nullptr, 0U, nullptr};
    assert(render_scene_tile(tile, null_objects) == RenderError::kNullObjects);

    const RenderSceneView too_many{
        0U, objects, kMaximumSceneObjects + 1U, nullptr, 0U, nullptr};
    assert(render_scene_tile(tile, too_many) == RenderError::kTooManyObjects);

    RenderObject bad_type = objects[0];
    bad_type.type = static_cast<RenderObjectType>(99U);
    const RenderSceneView bad_type_scene{0U, &bad_type, 1U, nullptr, 0U, nullptr};
    assert(render_scene_tile(tile, bad_type_scene) ==
           RenderError::kInvalidObjectType);

    // Text objects resolve a bounded byte range and are prevalidated before
    // the scene clears or draws into the destination tile.
    uint8_t glyph_table[kBitmapFontTableBytes] = {};
    const uint8_t glyph_a[7] = {
        0x0eU, 0x11U, 0x11U, 0x1fU, 0x11U, 0x11U, 0x11U};
    set_test_glyph(glyph_table, static_cast<uint8_t>('A'), glyph_a);
    static constexpr char text_bytes[] = "A";
    RenderObject text_object{};
    text_object.z_index = 1;
    text_object.type = RenderObjectType::kText;
    text_object.flags = kRenderObjectVisible;
    text_object.color_rgb565 = 0xffffU;
    text_object.x = 120;
    text_object.y = 120;
    text_object.width = 16;
    text_object.height = 16;
    text_object.text_offset = 0U;
    text_object.text_length = 1U;
    text_object.text_scale = 1U;
    text_object.text_alignment = TextAlign::kLeft;
    const RenderSceneView text_scene{
        0U, &text_object, 1U, text_bytes, 1U, glyph_table};
    assert(render_scene_tile(tile, text_scene) == RenderError::kOk);
    assert(pixels[12U * 16U + 9U] == 0xffffU);

    for (uint16_t& pixel : pixels) pixel = 0x7777U;
    text_object.text_offset = 1U;
    const RenderSceneView bad_text_ref{
        0U, &text_object, 1U, text_bytes, 1U, glyph_table};
    assert(render_scene_tile(tile, bad_text_ref) ==
           RenderError::kInvalidTextReference);
    for (uint16_t pixel : pixels) assert(pixel == 0x7777U);

    RenderObject bad_flags = objects[0];
    bad_flags.flags = 0x80U;
    const RenderSceneView bad_flags_scene{0U, &bad_flags, 1U, nullptr, 0U, nullptr};
    assert(render_scene_tile(tile, bad_flags_scene) ==
           RenderError::kInvalidObjectFlags);
}

void test_invalid_tiles_and_rectangles() {
    uint16_t pixels[4] = {};
    TileView null_tile{};
    assert(initialize_tile(null_tile, 0U) == RenderError::kNullPixels);

    const TileView bad_stride{pixels, 0U, 0U, 2U, 2U, 1U};
    assert(initialize_tile(bad_stride, 0U) == RenderError::kInvalidTile);

    const TileView outside_canvas{pixels, 239U, 239U, 2U, 2U, 2U};
    assert(initialize_tile(outside_canvas, 0U) == RenderError::kInvalidTile);

    const TileView tile{pixels, 0U, 0U, 2U, 2U, 2U};
    assert(draw_filled_rectangle(tile, PixelRect{0, 0, 0, 2}, 1U) ==
           RenderError::kInvalidRectangle);
    assert(draw_filled_rectangle(tile,
           PixelRect{std::numeric_limits<int32_t>::max(), 0, 10, 1}, 1U) ==
           RenderError::kOk);
}

}  // namespace

int main() {
    test_rounding_and_color();
    test_aperture_pixel_centers();
    test_tile_initialization_and_rectangle();
    test_circle_and_aperture_clipping();
    test_bitmap_glyph_rasterization();
    test_text_layout_and_validation();
    test_scene_composition_and_validation();
    test_r1_feature_matrix_constants();
    test_bundled_wfs_mono_font_asset();
    test_invalid_tiles_and_rectangles();
    return 0;
}
