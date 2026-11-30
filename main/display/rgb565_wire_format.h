#pragma once

#include "rendering/rendering_core.h"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace watch::display {

constexpr uint16_t kRgb565WireTileMaximumWidth = 32U;
constexpr uint16_t kRgb565WireTileMaximumHeight = 32U;

enum class Rgb565SerializationError : uint8_t {
    kOk = 0,
    kNullSource,
    kNullDestination,
    kInvalidDimensions,
    kInvalidStride,
    kDestinationTooSmall,
};

// Serializes native uint16_t RGB565 pixels into the GC9A01 SPI byte stream:
// high byte first, then low byte. The source tile is never modified.
inline Rgb565SerializationError serialize_rgb565_tile_msb_first(
    const rendering::TileView& tile,
    uint8_t* destination,
    size_t destination_capacity) {
    if (tile.pixels == nullptr) {
        return Rgb565SerializationError::kNullSource;
    }
    if (destination == nullptr) {
        return Rgb565SerializationError::kNullDestination;
    }
    if (tile.width == 0U || tile.height == 0U ||
        tile.width > kRgb565WireTileMaximumWidth ||
        tile.height > kRgb565WireTileMaximumHeight) {
        return Rgb565SerializationError::kInvalidDimensions;
    }
    if (tile.stride < tile.width) {
        return Rgb565SerializationError::kInvalidStride;
    }
    if (tile.height > 1U) {
        const size_t row_count = static_cast<size_t>(tile.height - 1U);
        const size_t last_column = static_cast<size_t>(tile.width - 1U);
        const size_t maximum_offset = std::numeric_limits<size_t>::max();
        if (tile.stride > (maximum_offset - last_column) / row_count) {
            return Rgb565SerializationError::kInvalidStride;
        }
    }

    const size_t required_bytes =
        static_cast<size_t>(tile.width) * tile.height * 2U;
    if (destination_capacity < required_bytes) {
        return Rgb565SerializationError::kDestinationTooSmall;
    }

    for (uint16_t row = 0U; row < tile.height; ++row) {
        const uint16_t* source =
            tile.pixels + static_cast<size_t>(row) * tile.stride;
        for (uint16_t column = 0U; column < tile.width; ++column) {
            const uint16_t pixel = source[column];
            const size_t offset =
                (static_cast<size_t>(row) * tile.width + column) * 2U;
            destination[offset] =
                static_cast<uint8_t>((pixel >> 8U) & 0xffU);
            destination[offset + 1U] =
                static_cast<uint8_t>(pixel & 0xffU);
        }
    }
    return Rgb565SerializationError::kOk;
}

}  // namespace watch::display
