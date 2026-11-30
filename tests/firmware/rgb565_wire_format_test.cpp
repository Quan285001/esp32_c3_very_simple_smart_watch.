#include "rgb565_wire_format.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>

using watch::display::Rgb565SerializationError;
using watch::display::serialize_rgb565_tile_msb_first;
using watch::rendering::TileView;

int main() {
    {
        const std::array<uint16_t, 3> pixels = {
            0xf800U, 0x07e0U, 0x001fU,
        };
        std::array<uint8_t, 6> output{};
        const TileView tile{pixels.data(), 0U, 0U, 3U, 1U, 3U};
        assert(serialize_rgb565_tile_msb_first(
                   tile, output.data(), output.size()) ==
               Rgb565SerializationError::kOk);
        assert((output == std::array<uint8_t, 6>{
                              0xf8U, 0x00U, 0x07U, 0xe0U, 0x00U, 0x1fU}));
        assert(pixels[0] == 0xf800U);
        assert(pixels[1] == 0x07e0U);
        assert(pixels[2] == 0x001fU);
    }

    {
        // A non-packed source stride must be honored; output is tightly packed.
        const std::array<uint16_t, 6> pixels = {
            0x1234U, 0x5678U, 0xaaaaU,
            0x9abcU, 0xdef0U, 0xbbbbU,
        };
        std::array<uint8_t, 8> output{};
        const TileView tile{pixels.data(), 16U, 32U, 2U, 2U, 3U};
        assert(serialize_rgb565_tile_msb_first(
                   tile, output.data(), output.size()) ==
               Rgb565SerializationError::kOk);
        assert((output == std::array<uint8_t, 8>{
                              0x12U, 0x34U, 0x56U, 0x78U,
                              0x9aU, 0xbcU, 0xdeU, 0xf0U}));
    }

    {
        std::array<uint16_t, 1> pixels{0xffffU};
        std::array<uint8_t, 1> output{};
        const TileView tile{pixels.data(), 0U, 0U, 1U, 1U, 1U};
        assert(serialize_rgb565_tile_msb_first(
                   tile, output.data(), output.size()) ==
               Rgb565SerializationError::kDestinationTooSmall);
    }

    {
        std::array<uint16_t, 1> pixels{0xffffU};
        std::array<uint8_t, 2> output{};
        const TileView null_source{nullptr, 0U, 0U, 1U, 1U, 1U};
        assert(serialize_rgb565_tile_msb_first(
                   null_source, output.data(), output.size()) ==
               Rgb565SerializationError::kNullSource);
        const TileView tile{pixels.data(), 0U, 0U, 1U, 1U, 1U};
        assert(serialize_rgb565_tile_msb_first(
                   tile, nullptr, output.size()) ==
               Rgb565SerializationError::kNullDestination);
        const TileView zero_width{pixels.data(), 0U, 0U, 0U, 1U, 1U};
        assert(serialize_rgb565_tile_msb_first(
                   zero_width, output.data(), output.size()) ==
               Rgb565SerializationError::kInvalidDimensions);
        const TileView short_stride{pixels.data(), 0U, 0U, 2U, 1U, 1U};
        assert(serialize_rgb565_tile_msb_first(
                   short_stride, output.data(), output.size()) ==
               Rgb565SerializationError::kInvalidStride);
        const TileView overflowing_stride{
            pixels.data(), 0U, 0U, 2U, 2U,
            std::numeric_limits<size_t>::max()};
        assert(serialize_rgb565_tile_msb_first(
                   overflowing_stride, output.data(), output.size()) ==
               Rgb565SerializationError::kInvalidStride);
    }

    return 0;
}
