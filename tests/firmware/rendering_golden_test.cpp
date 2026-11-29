#include "rendering_core.h"

#include <openssl/evp.h>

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
std::array<uint8_t, kBitmapFontTableBytes> glyph_table{};

void set_glyph(uint8_t ascii, const std::array<uint8_t, 7>& rows) {
    const size_t offset =
        static_cast<size_t>(ascii - 0x20U) * kBitmapFontRowsPerGlyph;
    for (size_t i = 0; i < rows.size(); ++i) {
        glyph_table[offset + i] = rows[i];
    }
}

RenderObject rectangle(int16_t z, int16_t x, int16_t y,
                       int16_t width, int16_t height, uint16_t color) {
    RenderObject object{};
    object.z_index = z;
    object.type = RenderObjectType::kRectangle;
    object.flags = kRenderObjectVisible;
    object.color_rgb565 = color;
    object.x = x;
    object.y = y;
    object.width = width;
    object.height = height;
    return object;
}

RenderObject circle(int16_t z, int16_t x, int16_t y,
                    int16_t diameter, uint16_t color) {
    RenderObject object{};
    object.z_index = z;
    object.type = RenderObjectType::kCircle;
    object.flags = kRenderObjectVisible;
    object.color_rgb565 = color;
    object.x = x;
    object.y = y;
    object.width = diameter;
    object.height = diameter;
    return object;
}

RenderObject text(int16_t z, int16_t x, int16_t y,
                  int16_t width, int16_t height,
                  uint32_t offset, uint16_t length, uint16_t color) {
    RenderObject object{};
    object.z_index = z;
    object.type = RenderObjectType::kText;
    object.flags = kRenderObjectVisible;
    object.color_rgb565 = color;
    object.x = x;
    object.y = y;
    object.width = width;
    object.height = height;
    object.text_offset = offset;
    object.text_length = length;
    object.text_scale = 1U;
    object.text_alignment = TextAlign::kLeft;
    return object;
}

}  // namespace

int main() {
    set_glyph(static_cast<uint8_t>('A'),
              {0x0eU, 0x11U, 0x11U, 0x1fU, 0x11U, 0x11U, 0x11U});
    set_glyph(static_cast<uint8_t>('1'),
              {0x04U, 0x0cU, 0x04U, 0x04U, 0x04U, 0x04U, 0x0eU});

    static constexpr char kText[] = "A1";
    const RenderObject objects[] = {
        rectangle(0, 8, 8, 50, 24, 0xf800U),
        circle(1, 28, 18, 46, 0x07e0U),
        text(2, 72, 82, 80, 16, 0U, 2U, 0xffffU),
        rectangle(2, 108, 108, 12, 12, 0x001fU),
    };
    const RenderSceneView scene{
        0x0841U, objects, sizeof(objects) / sizeof(objects[0]),
        kText, sizeof(kText) - 1U, glyph_table.data()};
    const TileView tile{
        framebuffer.data(), 0U, 0U,
        kCanvasWidth, kCanvasHeight, kCanvasWidth};

    assert(render_scene_tile(tile, scene) == RenderError::kOk);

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
    static constexpr char kExpectedHash[] =
        "b34a90770d3271c250111b61884eb622f0d0cfb42b15d2f5d6b528641a509020";
    assert(std::strcmp(actual_hash, kExpectedHash) == 0);
    std::printf("R1_FRAMEBUFFER_SHA256=%s\n", actual_hash);
    return 0;
}
