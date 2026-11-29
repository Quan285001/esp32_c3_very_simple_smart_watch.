#include "rendering_core.h"

#include <cmath>
#include <limits>

namespace watch::rendering {
namespace {

bool valid_tile(const TileView& tile) {
    if (tile.pixels == nullptr || tile.width == 0U || tile.height == 0U) {
        return false;
    }
    if (tile.stride < tile.width) return false;
    if (tile.height > 1U &&
        tile.stride > std::numeric_limits<size_t>::max() /
                          static_cast<size_t>(tile.height - 1U)) {
        return false;
    }
    const uint32_t right = static_cast<uint32_t>(tile.origin_x) + tile.width;
    const uint32_t bottom = static_cast<uint32_t>(tile.origin_y) + tile.height;
    return right <= kCanvasWidth && bottom <= kCanvasHeight;
}

uint64_t square_magnitude(int64_t value) {
    const uint64_t magnitude = value < 0
        ? static_cast<uint64_t>(-value)
        : static_cast<uint64_t>(value);
    return magnitude * magnitude;
}

int64_t floor_divide_by_two(int64_t value) {
    return value >= 0 ? value / 2 : -((-value + 1) / 2);
}

bool fits_int32(int64_t value) {
    return value >= std::numeric_limits<int32_t>::min() &&
           value <= std::numeric_limits<int32_t>::max();
}

bool glyph_rows_valid(const uint8_t* rows) {
    for (uint8_t row = 0; row < 7U; ++row) {
        if ((rows[row] & 0xe0U) != 0U) return false;
    }
    return true;
}

}  // namespace

bool round_half_away_from_zero(double value, int32_t* output) {
    if (output == nullptr || !std::isfinite(value)) return false;
    const double rounded = std::round(value);
    if (rounded < static_cast<double>(std::numeric_limits<int32_t>::min()) ||
        rounded > static_cast<double>(std::numeric_limits<int32_t>::max())) {
        return false;
    }
    *output = static_cast<int32_t>(rounded);
    return true;
}

uint16_t rgb888_to_rgb565(uint8_t red, uint8_t green, uint8_t blue) {
    return static_cast<uint16_t>(
        (static_cast<uint16_t>(red >> 3U) << 11U) |
        (static_cast<uint16_t>(green >> 2U) << 5U) |
        static_cast<uint16_t>(blue >> 3U));
}

bool pixel_inside_round_aperture(int32_t x, int32_t y) {
    if (x < 0 || y < 0 ||
        x >= static_cast<int32_t>(kCanvasWidth) ||
        y >= static_cast<int32_t>(kCanvasHeight)) {
        return false;
    }
    const int64_t dx_twice = static_cast<int64_t>(x) * 2 + 1 -
                             static_cast<int64_t>(kCanvasWidth);
    const int64_t dy_twice = static_cast<int64_t>(y) * 2 + 1 -
                             static_cast<int64_t>(kCanvasHeight);
    constexpr uint64_t kRadiusTwice = kCanvasWidth;
    return square_magnitude(dx_twice) + square_magnitude(dy_twice) <
           kRadiusTwice * kRadiusTwice;
}

RenderError initialize_tile(const TileView& tile, uint16_t background) {
    if (tile.pixels == nullptr) return RenderError::kNullPixels;
    if (!valid_tile(tile)) return RenderError::kInvalidTile;

    for (uint16_t row = 0; row < tile.height; ++row) {
        uint16_t* destination = tile.pixels +
            static_cast<size_t>(row) * tile.stride;
        const int32_t y = static_cast<int32_t>(tile.origin_y + row);
        for (uint16_t column = 0; column < tile.width; ++column) {
            const int32_t x = static_cast<int32_t>(tile.origin_x + column);
            destination[column] = pixel_inside_round_aperture(x, y)
                ? background
                : 0U;
        }
    }
    return RenderError::kOk;
}

RenderError draw_filled_rectangle(
    const TileView& tile,
    const PixelRect& rectangle,
    uint16_t color) {
    if (tile.pixels == nullptr) return RenderError::kNullPixels;
    if (!valid_tile(tile)) return RenderError::kInvalidTile;
    if (rectangle.width <= 0 || rectangle.height <= 0) {
        return RenderError::kInvalidRectangle;
    }

    const int64_t left = rectangle.x;
    const int64_t top = rectangle.y;
    const int64_t right = left + static_cast<int64_t>(rectangle.width);
    const int64_t bottom = top + static_cast<int64_t>(rectangle.height);
    const int64_t clip_left = left > tile.origin_x ? left : tile.origin_x;
    const int64_t clip_top = top > tile.origin_y ? top : tile.origin_y;
    const int64_t tile_right =
        static_cast<int64_t>(tile.origin_x) + tile.width;
    const int64_t tile_bottom =
        static_cast<int64_t>(tile.origin_y) + tile.height;
    const int64_t clip_right = right < tile_right ? right : tile_right;
    const int64_t clip_bottom = bottom < tile_bottom ? bottom : tile_bottom;

    for (int64_t y = clip_top; y < clip_bottom; ++y) {
        uint16_t* destination = tile.pixels +
            static_cast<size_t>(y - tile.origin_y) * tile.stride;
        for (int64_t x = clip_left; x < clip_right; ++x) {
            if (pixel_inside_round_aperture(
                    static_cast<int32_t>(x), static_cast<int32_t>(y))) {
                destination[static_cast<size_t>(x - tile.origin_x)] = color;
            }
        }
    }
    return RenderError::kOk;
}

RenderError draw_filled_circle(
    const TileView& tile,
    int32_t center_x_twice,
    int32_t center_y_twice,
    int32_t radius_twice,
    uint16_t color) {
    if (tile.pixels == nullptr) return RenderError::kNullPixels;
    if (!valid_tile(tile)) return RenderError::kInvalidTile;
    if (radius_twice <= 0) return RenderError::kInvalidCircle;

    const uint64_t radius_squared =
        static_cast<uint64_t>(radius_twice) *
        static_cast<uint64_t>(radius_twice);
    for (uint16_t row = 0; row < tile.height; ++row) {
        uint16_t* destination = tile.pixels +
            static_cast<size_t>(row) * tile.stride;
        const int64_t y = static_cast<int64_t>(tile.origin_y + row);
        const int64_t dy = y * 2 + 1 - center_y_twice;
        const uint64_t dy_squared = square_magnitude(dy);
        for (uint16_t column = 0; column < tile.width; ++column) {
            const int64_t x = static_cast<int64_t>(tile.origin_x + column);
            const int64_t dx = x * 2 + 1 - center_x_twice;
            if (square_magnitude(dx) + dy_squared >= radius_squared) {
                continue;
            }
            if (pixel_inside_round_aperture(
                    static_cast<int32_t>(x), static_cast<int32_t>(y))) {
                destination[column] = color;
            }
        }
    }
    return RenderError::kOk;
}

RenderError draw_bitmap_glyph_5x7(
    const TileView& tile,
    const uint8_t* glyph_rows,
    int32_t x,
    int32_t y,
    uint8_t scale,
    uint16_t color) {
    if (tile.pixels == nullptr) return RenderError::kNullPixels;
    if (!valid_tile(tile)) return RenderError::kInvalidTile;
    if (glyph_rows == nullptr) return RenderError::kNullGlyph;
    if (scale < 1U || scale > 4U) return RenderError::kInvalidScale;
    if (!glyph_rows_valid(glyph_rows)) return RenderError::kInvalidGlyph;

    for (uint8_t row = 0; row < 7U; ++row) {
        for (uint8_t column = 0; column < 5U; ++column) {
            if ((glyph_rows[row] & (1U << (4U - column))) == 0U) continue;
            const int64_t left = static_cast<int64_t>(x) +
                                 static_cast<int64_t>(column) * scale;
            const int64_t top = static_cast<int64_t>(y) +
                                static_cast<int64_t>(row) * scale;
            const int64_t right = left + scale;
            const int64_t bottom = top + scale;
            const int64_t clip_left =
                left > tile.origin_x ? left : tile.origin_x;
            const int64_t clip_top =
                top > tile.origin_y ? top : tile.origin_y;
            const int64_t tile_right =
                static_cast<int64_t>(tile.origin_x) + tile.width;
            const int64_t tile_bottom =
                static_cast<int64_t>(tile.origin_y) + tile.height;
            const int64_t clip_right =
                right < tile_right ? right : tile_right;
            const int64_t clip_bottom =
                bottom < tile_bottom ? bottom : tile_bottom;
            for (int64_t py = clip_top; py < clip_bottom; ++py) {
                uint16_t* destination = tile.pixels +
                    static_cast<size_t>(py - tile.origin_y) * tile.stride;
                for (int64_t px = clip_left; px < clip_right; ++px) {
                    if (pixel_inside_round_aperture(
                            static_cast<int32_t>(px),
                            static_cast<int32_t>(py))) {
                        destination[static_cast<size_t>(px - tile.origin_x)] =
                            color;
                    }
                }
            }
        }
    }
    return RenderError::kOk;
}

RenderError draw_text_5x7(
    const TileView& tile,
    const uint8_t* glyph_table_rows,
    const char* text,
    size_t text_length,
    const TextBox& layout_box,
    TextAlign alignment,
    uint8_t scale,
    uint16_t color) {
    if (tile.pixels == nullptr) return RenderError::kNullPixels;
    if (!valid_tile(tile)) return RenderError::kInvalidTile;
    if (text_length == 0U) return RenderError::kOk;
    if (text == nullptr) return RenderError::kNullText;
    if (glyph_table_rows == nullptr) return RenderError::kNullGlyphTable;
    if (layout_box.width <= 0 || layout_box.height <= 0) {
        return RenderError::kInvalidTextBox;
    }
    if (alignment != TextAlign::kLeft &&
        alignment != TextAlign::kCenter &&
        alignment != TextAlign::kRight) {
        return RenderError::kInvalidAlignment;
    }
    if (scale < 1U || scale > 4U ||
        text_length > static_cast<size_t>(
            std::numeric_limits<int32_t>::max())) {
        return scale < 1U || scale > 4U
            ? RenderError::kInvalidScale
            : RenderError::kTextTooLarge;
    }

    int64_t line_count = 1;
    int64_t current_line_chars = 0;
    int64_t maximum_line_chars = 0;
    for (size_t i = 0; i < text_length; ++i) {
        const uint8_t character = static_cast<uint8_t>(text[i]);
        if (character == static_cast<uint8_t>('\n')) {
            if (current_line_chars > maximum_line_chars) {
                maximum_line_chars = current_line_chars;
            }
            current_line_chars = 0;
            ++line_count;
            continue;
        }
        if (character < 0x20U || character > 0x7eU) {
            return RenderError::kInvalidText;
        }
        const size_t glyph_offset =
            static_cast<size_t>(character - 0x20U) *
            kBitmapFontRowsPerGlyph;
        if (!glyph_rows_valid(glyph_table_rows + glyph_offset)) {
            return RenderError::kInvalidGlyph;
        }
        ++current_line_chars;
    }
    if (current_line_chars > maximum_line_chars) {
        maximum_line_chars = current_line_chars;
    }

    const int64_t advance = 6 * scale;
    const int64_t line_height = 8 * scale;
    const int64_t block_height = line_count * line_height;
    const int64_t maximum_line_width = maximum_line_chars * advance;
    if (block_height > std::numeric_limits<int32_t>::max() ||
        maximum_line_width > std::numeric_limits<int32_t>::max()) {
        return RenderError::kTextTooLarge;
    }

    const int64_t block_top = static_cast<int64_t>(layout_box.y) +
        floor_divide_by_two(
            static_cast<int64_t>(layout_box.height) - block_height);
    if (!fits_int32(block_top)) return RenderError::kTextTooLarge;

    // Preflight every line origin before touching the tile. This keeps invalid
    // geometry from producing a partially drawn string.
    int64_t line_chars = 0;
    int64_t line_index_for_check = 0;
    for (size_t i = 0; i <= text_length; ++i) {
        if (i < text_length &&
            static_cast<uint8_t>(text[i]) != static_cast<uint8_t>('\n')) {
            ++line_chars;
            continue;
        }
        const int64_t line_width = line_chars * advance;
        int64_t horizontal_offset = 0;
        if (alignment == TextAlign::kCenter) {
            horizontal_offset = floor_divide_by_two(
                static_cast<int64_t>(layout_box.width) - line_width);
        } else if (alignment == TextAlign::kRight) {
            horizontal_offset =
                static_cast<int64_t>(layout_box.width) - line_width;
        }
        const int64_t line_left =
            static_cast<int64_t>(layout_box.x) + horizontal_offset;
        const int64_t line_top =
            block_top + line_index_for_check * line_height;
        if (!fits_int32(line_left) || !fits_int32(line_top)) {
            return RenderError::kTextTooLarge;
        }
        for (int64_t character_index = 0;
             character_index < line_chars; ++character_index) {
            if (!fits_int32(line_left + character_index * advance)) {
                return RenderError::kTextTooLarge;
            }
        }
        line_chars = 0;
        ++line_index_for_check;
    }

    int64_t line_index = 0;
    size_t line_start = 0U;
    for (size_t i = 0; i <= text_length; ++i) {
        if (i < text_length &&
            static_cast<uint8_t>(text[i]) != static_cast<uint8_t>('\n')) {
            continue;
        }
        const size_t line_end = i;
        const int64_t line_width =
            static_cast<int64_t>(line_end - line_start) * advance;
        int64_t horizontal_offset = 0;
        if (alignment == TextAlign::kCenter) {
            horizontal_offset = floor_divide_by_two(
                static_cast<int64_t>(layout_box.width) - line_width);
        } else if (alignment == TextAlign::kRight) {
            horizontal_offset =
                static_cast<int64_t>(layout_box.width) - line_width;
        }
        const int64_t line_left =
            static_cast<int64_t>(layout_box.x) + horizontal_offset;
        const int64_t line_top = block_top + line_index * line_height;
        for (size_t character_index = line_start;
             character_index < line_end; ++character_index) {
            const uint8_t character = static_cast<uint8_t>(text[character_index]);
            const size_t glyph_offset =
                static_cast<size_t>(character - 0x20U) *
                kBitmapFontRowsPerGlyph;
            const int64_t glyph_x = line_left +
                static_cast<int64_t>(character_index - line_start) * advance;
            const int64_t glyph_y = line_top;
            const RenderError result = draw_bitmap_glyph_5x7(
                tile, glyph_table_rows + glyph_offset,
                static_cast<int32_t>(glyph_x), static_cast<int32_t>(glyph_y),
                scale, color);
            if (result != RenderError::kOk) return result;
        }
        ++line_index;
        line_start = i + 1U;
    }
    return RenderError::kOk;
}

const char* render_error_name(RenderError error) {
    switch (error) {
        case RenderError::kOk: return "ok";
        case RenderError::kNullPixels: return "null_pixels";
        case RenderError::kInvalidTile: return "invalid_tile";
        case RenderError::kInvalidRectangle: return "invalid_rectangle";
        case RenderError::kInvalidCircle: return "invalid_circle";
        case RenderError::kNullGlyph: return "null_glyph";
        case RenderError::kInvalidGlyph: return "invalid_glyph";
        case RenderError::kInvalidScale: return "invalid_scale";
        case RenderError::kNullOutput: return "null_output";
        case RenderError::kNullText: return "null_text";
        case RenderError::kNullGlyphTable: return "null_glyph_table";
        case RenderError::kInvalidText: return "invalid_text";
        case RenderError::kInvalidTextBox: return "invalid_text_box";
        case RenderError::kInvalidAlignment: return "invalid_alignment";
        case RenderError::kTextTooLarge: return "text_too_large";
    }
    return "unknown";
}

}  // namespace watch::rendering
