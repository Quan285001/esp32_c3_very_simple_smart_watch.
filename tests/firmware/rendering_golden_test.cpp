#include "rendering_core.h"
#include "rendering_golden_scene.h"
#include "wfs1_layout_scene_fixture.h"

#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace watch::rendering;

namespace {

constexpr size_t kPixelCount =
    static_cast<size_t>(kCanvasWidth) * kCanvasHeight;
constexpr size_t kFramebufferBytes = kPixelCount * 2U;

std::array<uint16_t, kPixelCount> framebuffer{};

}  // namespace

int main() {
    const TileView tile{
        framebuffer.data(), 0U, 0U,
        kCanvasWidth, kCanvasHeight, kCanvasWidth};
    assert(test::draw_r1_golden_scene(tile) == RenderError::kOk);

    std::array<uint16_t, kPixelCount> wfs_framebuffer{};
    const TileView wfs_tile{
        wfs_framebuffer.data(), 0U, 0U,
        kCanvasWidth, kCanvasHeight, kCanvasWidth};
    RenderError wfs_render_error = RenderError::kInvalidObjectType;
    assert(test::draw_wfs_r1_golden_scene(wfs_tile, &wfs_render_error) ==
           watch::wfs::v1::LayoutError::kOk);
    assert(wfs_render_error == RenderError::kOk);
    assert(wfs_framebuffer == framebuffer);

    // Re-render the same scene using 64x64 tiles and 240x1 scanlines. The
    // assembled results must be byte-identical to the full host framebuffer.
    std::array<uint16_t, kPixelCount> tiled_framebuffer{};
    std::array<uint16_t, 64U * 64U> tile_pixels{};
    for (uint16_t origin_y = 0U; origin_y < kCanvasHeight; origin_y += 64U) {
        for (uint16_t origin_x = 0U; origin_x < kCanvasWidth; origin_x += 64U) {
            const uint16_t width = static_cast<uint16_t>(
                std::min<uint16_t>(64U, kCanvasWidth - origin_x));
            const uint16_t height = static_cast<uint16_t>(
                std::min<uint16_t>(64U, kCanvasHeight - origin_y));
            const TileView tile_view{
                tile_pixels.data(), origin_x, origin_y, width, height, 64U};
            assert(test::draw_r1_golden_scene(tile_view) == RenderError::kOk);
            for (uint16_t row = 0U; row < height; ++row) {
                std::copy_n(
                    tile_pixels.data() + static_cast<size_t>(row) * 64U,
                    width,
                    tiled_framebuffer.data() +
                        static_cast<size_t>(origin_y + row) * kCanvasWidth +
                        origin_x);
            }
        }
    }
    assert(tiled_framebuffer == framebuffer);

    std::array<uint16_t, kPixelCount> scanline_framebuffer{};
    std::array<uint16_t, kCanvasWidth> scanline_pixels{};
    for (uint16_t y = 0U; y < kCanvasHeight; ++y) {
        const TileView scanline{
            scanline_pixels.data(), 0U, y, kCanvasWidth, 1U, kCanvasWidth};
        assert(test::draw_r1_golden_scene(scanline) == RenderError::kOk);
        std::copy_n(
            scanline_pixels.data(), kCanvasWidth,
            scanline_framebuffer.data() + static_cast<size_t>(y) * kCanvasWidth);
    }
    assert(scanline_framebuffer == framebuffer);

    std::array<uint8_t, kFramebufferBytes> serialized{};
    for (size_t i = 0; i < framebuffer.size(); ++i) {
        serialized[i * 2U] = static_cast<uint8_t>(framebuffer[i] & 0xffU);
        serialized[i * 2U + 1U] =
            static_cast<uint8_t>((framebuffer[i] >> 8U) & 0xffU);
    }

    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digest_length = 0U;
    const int digest_ok = EVP_Digest(
        serialized.data(), serialized.size(), digest.data(), &digest_length,
        EVP_sha256(), nullptr);
    assert(digest_ok == 1 && digest_length == 32U);

    char actual_hash[65]{};
    for (unsigned int i = 0; i < digest_length; ++i) {
        std::snprintf(actual_hash + i * 2U, 3U, "%02x", digest[i]);
    }
    static constexpr char kExpectedHash[] = "5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777";
    assert(std::strcmp(actual_hash, kExpectedHash) == 0);
    std::printf("R1_FRAMEBUFFER_SHA256=%s\\n", actual_hash);
    return 0;
}
