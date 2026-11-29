#include "rendering_core.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

using namespace watch::rendering;

namespace {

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
    test_invalid_tiles_and_rectangles();
    return 0;
}
