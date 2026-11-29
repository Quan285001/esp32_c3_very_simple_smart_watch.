#include "rendering_core.h"
#include "rendering_golden_scene.h"

#include <openssl/evp.h>

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>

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

    std::printf("R1_FRAMEBUFFER_SHA256=");
    for (unsigned int i = 0; i < digest_length; ++i) {
        std::printf("%02x", digest[i]);
    }
    std::printf("\n");
    return 0;
}
