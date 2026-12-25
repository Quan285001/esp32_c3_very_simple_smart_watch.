#include "rendering_core.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using watch::rendering::RenderError;
using watch::rendering::RenderObject;
using watch::rendering::RenderObjectType;
using watch::rendering::RenderSceneView;
using watch::rendering::TextAlign;
using watch::rendering::TileView;

constexpr uint16_t kWidth = watch::rendering::kCanvasWidth;
constexpr uint16_t kHeight = watch::rendering::kCanvasHeight;
constexpr uint16_t kTile = 32U;

bool write_ppm(const char* path,
               const std::array<uint16_t, kWidth * kHeight>& pixels) {
    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr) return false;
    if (std::fprintf(file, "P6\n%u %u\n255\n",
                     static_cast<unsigned>(kWidth),
                     static_cast<unsigned>(kHeight)) < 0) {
        std::fclose(file);
        return false;
    }

    for (uint16_t pixel : pixels) {
        const uint8_t rgb[3] = {
            static_cast<uint8_t>(((pixel >> 11U) & 0x1fU) * 255U / 31U),
            static_cast<uint8_t>(((pixel >> 5U) & 0x3fU) * 255U / 63U),
            static_cast<uint8_t>((pixel & 0x1fU) * 255U / 31U),
        };
        if (std::fwrite(rgb, sizeof(rgb), 1U, file) != 1U) {
            std::fclose(file);
            return false;
        }
    }
    return std::fclose(file) == 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: wfs_render_preview OUTPUT.ppm\n");
        return 2;
    }

    // Deliberately asymmetric labels and markers make X/Y flips obvious.
    static constexpr char kText[] =
        "TOP\0LEFT\0RIGHT\0BOTTOM\0R1 CORE\0";
    constexpr size_t kTextBytes = sizeof(kText) - 1U;
    constexpr TextSpan kLabels[] = {
        {"TOP", 3U}, {"LEFT", 4U}, {"RIGHT", 5U},
        {"BOTTOM", 6U}, {"R1 CORE", 7U},
    };
    static_assert(kTextBytes == 30U, "diagnostic text layout changed");

    constexpr uint16_t kBlack = 0x0000U;
    constexpr uint16_t kWhite = 0xffffU;
    constexpr uint16_t kAmber = 0xfd20U;
    constexpr uint16_t kRed = 0xf800U;
    constexpr uint16_t kGreen = 0x07e0U;
    constexpr uint16_t kBlue = 0x001fU;

    RenderObject objects[9]{};
    objects[0] = RenderObject{0, RenderObjectType::kRectangle, 1, kRed,
                              112, 8, 16, 8};
    objects[1] = RenderObject{0, RenderObjectType::kRectangle, 1, kGreen,
                              8, 112, 8, 16};
    objects[2] = RenderObject{0, RenderObjectType::kRectangle, 1, kBlue,
                              224, 112, 8, 16};
    objects[3] = RenderObject{0, RenderObjectType::kRectangle, 1, kAmber,
                              112, 224, 16, 8};

    const char* text_ptrs[] = {
        kLabels[0].value, kLabels[1].value, kLabels[2].value,
        kLabels[3].value, kLabels[4].value
    };
    const uint16_t text_lengths[] = {3U, 4U, 5U, 6U, 7U};
    const uint16_t text_offsets[] = {0U, 4U, 9U, 15U, 22U};
    static constexpr char kPackedText[] = "TOP\0LEFT\0RIGHT\0BOTTOM\0R1 CORE";
    (void)text_ptrs;

    const int16_t text_x[] = {92, 12, 174, 84, 72};
    const int16_t text_y[] = {24, 112, 112, 192, 112};
    const int16_t text_w[] = {56, 60, 60, 72, 96};
    const int16_t text_h[] = {16, 16, 16, 16, 24};
    for (size_t i = 0; i < 5U; ++i) {
        objects[4U + i] = RenderObject{
            1, RenderObjectType::kText, 1, i == 4U ? kAmber : kWhite,
            text_x[i], text_y[i], text_w[i], text_h[i],
            text_offsets[i], text_lengths[i], 2U, TextAlign::kCenter
        };
    }

    RenderSceneView scene{};
    scene.background_rgb565 = kBlack;
    scene.objects = objects;
    scene.object_count = 9U;
    scene.text_bytes = kPackedText;
    scene.text_bytes_length = sizeof(kPackedText) - 1U;
    scene.glyph_table_rows = watch::rendering::wfs_mono_5x7_v1_glyph_rows();

    std::array<uint16_t, kWidth * kHeight> framebuffer{};
    std::array<uint16_t, kTile * kTile> tile_pixels{};

    for (uint16_t y = 0U; y < kHeight; y += kTile) {
        for (uint16_t x = 0U; x < kWidth; x += kTile) {
            const uint16_t tile_width =
                (kWidth - x) < kTile ? (kWidth - x) : kTile;
            const uint16_t tile_height =
                (kHeight - y) < kTile ? (kHeight - y) : kTile;
            const TileView tile{
                tile_pixels.data(), x, y, tile_width, tile_height, kTile
            };
            const RenderError result =
                watch::rendering::render_scene_tile(tile, scene);
            if (result != RenderError::kOk) {
                std::fprintf(stderr, "render failed at (%u,%u): %s\n",
                             static_cast<unsigned>(x),
                             static_cast<unsigned>(y),
                             watch::rendering::render_error_name(result));
                return 3;
            }
            for (uint16_t row = 0U; row < tile_height; ++row) {
                std::memcpy(
                    framebuffer.data() +
                        static_cast<size_t>(y + row) * kWidth + x,
                    tile_pixels.data() + static_cast<size_t>(row) * kTile,
                    static_cast<size_t>(tile_width) * sizeof(uint16_t));
            }
        }
    }

    if (!write_ppm(argv[1], framebuffer)) {
        std::fprintf(stderr, "failed to write %s\n", argv[1]);
        return 4;
    }
    std::printf("Rendered %ux%u with production rendering_core.cpp; font=%s\n",
                static_cast<unsigned>(kWidth),
                static_cast<unsigned>(kHeight),
                watch::rendering::wfs_mono_5x7_v1_sha256());
    return 0;
}
