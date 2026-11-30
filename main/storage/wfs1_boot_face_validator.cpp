#include "wfs1_boot_face_validator.h"

#include "wfs1_espidf_sha256.h"
#include "wfs1_posix_package_source.h"
#include "wfs1_package_verify.h"
#include "rendering/wfs_layout_scene_adapter.h"

#include <atomic>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <unistd.h>

namespace watch::storage {
namespace {

// This bounded workspace is static, not allocated on app_main's stack.
// The package source is read-only and its descriptor remains open until all
// non-owning PackageVerifyView references have been checked and discarded.
struct BootVerifierStorage {
    wfs::v1::ManifestAssetView assets[wfs::v1::kWfsV1MaximumAssets]{};
    wfs::v1::LayoutObjectView objects[wfs::v1::kWfsV1MaximumLayoutObjects]{};
    uint8_t manifest[wfs::v1::kWfsV1ManifestBufferBytes]{};
    uint8_t layout[wfs::v1::kWfsV1LayoutBufferBytes]{};
    uint8_t io[wfs::v1::kWfsV1PackageIoChunkBytes]{};
};

static_assert(
    sizeof(BootVerifierStorage) ==
        wfs::v1::kWfsV1MaximumPackageVerifyWorkspaceBytes,
    "Boot verifier static workspace must match the documented bounded RAM budget");

BootVerifierStorage g_storage;
wfs::v1::R1LayoutObjectView g_r1_objects[wfs::v1::kWfsV1MaximumLayoutObjects]{};
rendering::RenderObject g_render_objects[rendering::kMaximumSceneObjects]{};
static_assert(
    sizeof(g_r1_objects) + sizeof(g_render_objects) <= 8U * 1024U,
    "R1 scene projection scratch must stay within the 8 KiB budget");
std::atomic_flag g_in_use = ATOMIC_FLAG_INIT;

bool layout_is_r1_renderable(const wfs::v1::LayoutView& layout) {
    if (layout.object_count > wfs::v1::kWfsV1MaximumLayoutObjects) {
        return false;
    }
    if (layout.object_count > 0U && layout.r1_objects == nullptr) {
        return false;
    }
    for (uint16_t i = 0U; i < layout.object_count; ++i) {
        if (!layout.r1_objects[i].r1_renderable) return false;
    }
    return true;
}

bool matches_metadata(
    const wfs::v1::PackageVerifyView& verified,
    const ActiveFaceMetadata& metadata,
    const uint8_t package_sha256[kMetadataDigestSize]) {
    // Metadata stores the decoded design ID. For this boot comparison we
    // require the manifest's canonical raw JSON string to be exactly that ID
    // surrounded by quotes; escaped/non-canonical forms are not accepted.
    const size_t expected_json_length =
        static_cast<size_t>(metadata.design_id_length) + 2U;
    if (verified.manifest.design_id_json == nullptr ||
        verified.manifest.design_id_json_length != expected_json_length) {
        return false;
    }
    const uint8_t* id = verified.manifest.design_id_json;
    if (id[0] != '"' || id[expected_json_length - 1U] != '"') {
        return false;
    }
    if (metadata.design_id_length != 0U &&
        std::memcmp(id + 1U, metadata.design_id,
                    metadata.design_id_length) != 0) {
        return false;
    }
    return std::memcmp(
        package_sha256, metadata.package_sha256, kMetadataDigestSize) == 0;
}

}  // namespace

bool verify_staged_wfs_package(
    const wfs::v1::PackageSource& source,
    ActiveFaceMetadata* output,
    void* context) {
    const auto* expected =
        static_cast<const WfsStagedPackageExpectedIdentity*>(context);
    if (output == nullptr) return false;
    *output = {};
    if (g_in_use.test_and_set(std::memory_order_acquire)) return false;

    wfs::v1::PackageVerifyWorkspace workspace{};
    workspace.manifest.assets = g_storage.assets;
    workspace.manifest.asset_capacity = wfs::v1::kWfsV1MaximumAssets;
    workspace.layout.objects = g_storage.objects;
    workspace.layout.object_capacity = wfs::v1::kWfsV1MaximumLayoutObjects;
    workspace.layout.r1_objects = g_r1_objects;
    workspace.layout.r1_object_capacity = wfs::v1::kWfsV1MaximumLayoutObjects;
    workspace.layout.r1_objects = g_r1_objects;
    workspace.layout.r1_object_capacity = wfs::v1::kWfsV1MaximumLayoutObjects;
    workspace.stream.manifest_buffer = g_storage.manifest;
    workspace.stream.manifest_capacity = sizeof(g_storage.manifest);
    workspace.stream.layout_buffer = g_storage.layout;
    workspace.stream.layout_capacity = sizeof(g_storage.layout);
    workspace.stream.io_buffer = g_storage.io;
    workspace.stream.io_capacity = sizeof(g_storage.io);

    wfs::v1::PackageVerifyView verified{};
    const wfs::v1::ManifestLimits manifest_limits{};
    const wfs::v1::LayoutLimits layout_limits{};
    const bool package_valid =
        wfs::v1::verify_package_source(
            source, manifest_limits, layout_limits,
            wfs::v1::espidf_sha256_range, nullptr,
            &workspace, &verified, nullptr) ==
                wfs::v1::PackageVerifyError::kOk &&
        layout_is_r1_renderable(verified.layout);

    bool metadata_valid = false;
    if (package_valid &&
        source.length <= static_cast<uint64_t>(
            std::numeric_limits<size_t>::max())) {
        const uint8_t* raw_id = verified.manifest.design_id_json;
        const size_t raw_length = verified.manifest.design_id_json_length;
        if (raw_id != nullptr && raw_length >= 3U &&
            raw_length <= kMetadataDesignIdCapacity + 2U &&
            raw_id[0] == '"' && raw_id[raw_length - 1U] == '"' &&
            std::memchr(raw_id + 1U, '"', raw_length - 2U) == nullptr &&
            std::memchr(raw_id + 1U, '\\', raw_length - 2U) == nullptr) {
            output->design_id_length =
                static_cast<uint16_t>(raw_length - 2U);
            std::memcpy(output->design_id, raw_id + 1U,
                        output->design_id_length);
            output->design_id[output->design_id_length] = '\0';

            metadata_valid =
                wfs::v1::espidf_sha256_range(
                    source, 0U, static_cast<size_t>(source.length),
                    output->package_sha256, g_storage.io,
                    sizeof(g_storage.io), nullptr) ==
                    wfs::v1::PackageRangeHashError::kOk;
            if (metadata_valid && expected != nullptr) {
                metadata_valid = expected->design_id != nullptr &&
                    expected->payload_sha256 != nullptr &&
                    expected->design_id_length == output->design_id_length &&
                    std::memcmp(expected->design_id, output->design_id,
                                output->design_id_length) == 0 &&
                    std::memcmp(expected->payload_sha256,
                                verified.package.payload_sha256,
                                kMetadataDigestSize) == 0;
            }
            if (metadata_valid) {
                uint8_t encoded[kMetadataRecordEncodedSize]{};
                metadata_valid = encode_active_face_metadata(
                    output, encoded, sizeof(encoded)) ==
                        MetadataCodecError::kOk;
            }
        }
    }

    if (!metadata_valid) *output = {};
    g_in_use.clear(std::memory_order_release);
    return metadata_valid;
}

bool verify_littlefs_boot_face(
    const char* path,
    const ActiveFaceMetadata& metadata,
    void* context) {
    (void)context;
    if (path == nullptr || path[0] == '\0' ||
        metadata.design_id_length > kMetadataDesignIdCapacity ||
        metadata.design_id[metadata.design_id_length] != '\0' ||
        g_in_use.test_and_set(std::memory_order_acquire)) {
        return false;
    }

    const int fd = open(path, O_RDONLY);
    if (fd < 0) {
        g_in_use.clear(std::memory_order_release);
        return false;
    }

    wfs::v1::PosixFdPackageSourceContext source_context{};
    wfs::v1::PackageSource source{};
    const auto source_result =
        wfs::v1::init_posix_fd_package_source(fd, &source_context, &source);

    wfs::v1::PackageVerifyWorkspace workspace{};
    workspace.manifest.assets = g_storage.assets;
    workspace.manifest.asset_capacity = wfs::v1::kWfsV1MaximumAssets;
    workspace.layout.objects = g_storage.objects;
    workspace.layout.object_capacity = wfs::v1::kWfsV1MaximumLayoutObjects;
    workspace.stream.manifest_buffer = g_storage.manifest;
    workspace.stream.manifest_capacity = sizeof(g_storage.manifest);
    workspace.stream.layout_buffer = g_storage.layout;
    workspace.stream.layout_capacity = sizeof(g_storage.layout);
    workspace.stream.io_buffer = g_storage.io;
    workspace.stream.io_capacity = sizeof(g_storage.io);

    wfs::v1::PackageVerifyView verified{};
    wfs::v1::PackageVerifyDiagnostics diagnostics{};
    const wfs::v1::ManifestLimits manifest_limits{};
    const wfs::v1::LayoutLimits layout_limits{};
    const bool package_valid =
        source_result == wfs::v1::PosixFdSourceError::kOk &&
        wfs::v1::verify_package_source(
            source, manifest_limits, layout_limits,
            wfs::v1::espidf_sha256_range, nullptr,
            &workspace, &verified, &diagnostics) == wfs::v1::PackageVerifyError::kOk &&
        layout_is_r1_renderable(verified.layout);

    uint8_t package_sha256[kMetadataDigestSize]{};
    const bool package_hash_valid = package_valid &&
        source.length <= static_cast<uint64_t>(
            std::numeric_limits<size_t>::max()) &&
        wfs::v1::espidf_sha256_range(
            source, 0U, static_cast<size_t>(source.length),
            package_sha256, g_storage.io, sizeof(g_storage.io), nullptr) ==
                wfs::v1::PackageRangeHashError::kOk;
    const bool valid = package_hash_valid &&
        matches_metadata(verified, metadata, package_sha256);

    const int close_result = close(fd);
    g_in_use.clear(std::memory_order_release);
    return valid && close_result == 0;
}

bool load_littlefs_boot_scene(
    const char* path,
    const ActiveFaceMetadata& metadata,
    rendering::RenderSceneView* output) {
    if (output == nullptr) return false;
    *output = {};
    if (path == nullptr || path[0] == '\0' ||
        metadata.design_id_length > kMetadataDesignIdCapacity ||
        metadata.design_id[metadata.design_id_length] != '\0' ||
        g_in_use.test_and_set(std::memory_order_acquire)) {
        return false;
    }

    const int fd = open(path, O_RDONLY);
    if (fd < 0) {
        g_in_use.clear(std::memory_order_release);
        return false;
    }

    wfs::v1::PosixFdPackageSourceContext source_context{};
    wfs::v1::PackageSource source{};
    const auto source_result =
        wfs::v1::init_posix_fd_package_source(fd, &source_context, &source);

    wfs::v1::PackageVerifyWorkspace workspace{};
    workspace.manifest.assets = g_storage.assets;
    workspace.manifest.asset_capacity = wfs::v1::kWfsV1MaximumAssets;
    workspace.layout.objects = g_storage.objects;
    workspace.layout.object_capacity = wfs::v1::kWfsV1MaximumLayoutObjects;
    workspace.layout.r1_objects = g_r1_objects;
    workspace.layout.r1_object_capacity = wfs::v1::kWfsV1MaximumLayoutObjects;
    workspace.stream.manifest_buffer = g_storage.manifest;
    workspace.stream.manifest_capacity = sizeof(g_storage.manifest);
    workspace.stream.layout_buffer = g_storage.layout;
    workspace.stream.layout_capacity = sizeof(g_storage.layout);
    workspace.stream.io_buffer = g_storage.io;
    workspace.stream.io_capacity = sizeof(g_storage.io);

    wfs::v1::PackageVerifyView verified{};
    const wfs::v1::ManifestLimits manifest_limits{};
    const wfs::v1::LayoutLimits layout_limits{};
    const bool package_valid =
        source_result == wfs::v1::PosixFdSourceError::kOk &&
        wfs::v1::verify_package_source(
            source, manifest_limits, layout_limits,
            wfs::v1::espidf_sha256_range, nullptr,
            &workspace, &verified, nullptr) == wfs::v1::PackageVerifyError::kOk;

    uint8_t package_sha256[kMetadataDigestSize]{};
    const bool package_hash_valid = package_valid &&
        source.length <= static_cast<uint64_t>(
            std::numeric_limits<size_t>::max()) &&
        wfs::v1::espidf_sha256_range(
            source, 0U, static_cast<size_t>(source.length),
            package_sha256, g_storage.io, sizeof(g_storage.io), nullptr) ==
                wfs::v1::PackageRangeHashError::kOk;

    bool scene_ready = false;
    if (package_hash_valid &&
        matches_metadata(verified, metadata, package_sha256)) {
        scene_ready = rendering::adapt_wfs_layout_to_scene(
            verified.package, verified.layout,
            g_render_objects, rendering::kMaximumSceneObjects, output) ==
                wfs::v1::LayoutError::kOk;
    }

    const int close_result = close(fd);
    if (!scene_ready || close_result != 0) {
        *output = {};
        scene_ready = false;
    }
    g_in_use.clear(std::memory_order_release);
    return scene_ready;
}

}  // namespace watch::storage
