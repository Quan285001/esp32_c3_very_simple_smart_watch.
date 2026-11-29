#pragma once

#include "wfs1_layout_validator.h"

namespace watch::wfs::v1 {

enum class PackageVerifyStage : uint8_t {
    kNone = 0,
    kEnvelope,
    kManifest,
    kLayout,
};

enum class PackageVerifyError : uint8_t {
    kOk = 0,
    kNullOutput,
    kNullWorkspace,
    kEnvelopeFailure,
    kManifestFailure,
    kLayoutFailure,
};

constexpr size_t kWfsV1ManifestBufferBytes = 8192;
constexpr size_t kWfsV1LayoutBufferBytes = 16384;
constexpr size_t kWfsV1PackageIoChunkBytes = 512;

// Caller-owned buffers for streaming verification. Image/asset bytes are never
// copied into RAM; only bounded JSON metadata and one I/O chunk are resident.
constexpr size_t kWfsV1MaximumPackageVerifyWorkspaceBytes =
    sizeof(ManifestAssetView) * kWfsV1MaximumAssets +
    sizeof(LayoutObjectView) * kWfsV1MaximumLayoutObjects +
    kWfsV1ManifestBufferBytes + kWfsV1LayoutBufferBytes +
    kWfsV1PackageIoChunkBytes;

struct PackageVerifyWorkspace {
    ManifestWorkspace manifest{};
    LayoutWorkspace layout{};
    PackageStreamWorkspace stream{};
};

// All nested views are non-owning. For verify_package(), the original input
// bytes and caller-owned asset/object arrays must remain alive and immutable
// while this result is used. For verify_package_source(), the PackageSource
// context/backing store, copied manifest/layout buffers and asset/object arrays
// must remain alive and immutable while this result is used. Reusing a workspace,
// closing its source descriptor, or destroying its backing storage invalidates
// the corresponding view. Never retain a view beyond those owner lifetimes.
struct PackageVerifyView {
    PackageView package{};
    ManifestView manifest{};
    LayoutView layout{};
};

struct PackageVerifyDiagnostics {
    PackageVerifyStage failed_stage = PackageVerifyStage::kNone;
    PackageError envelope_error = PackageError::kOk;
    ManifestError manifest_error = ManifestError::kOk;
    LayoutError layout_error = LayoutError::kOk;
};

// Runs the complete read-only validation pipeline in order:
// WFS1 envelope/integrity -> manifest/assets -> layout/object semantics.
// It allocates no memory and never modifies package bytes or storage.
// On every failure, output is cleared and diagnostics identify the exact stage.
PackageVerifyError verify_package(
    const uint8_t* data,
    size_t length,
    const ManifestLimits& manifest_limits,
    const LayoutLimits& layout_limits,
    Sha256Function sha256,
    void* sha256_context,
    PackageVerifyWorkspace* workspace,
    PackageVerifyView* output,
    PackageVerifyDiagnostics* diagnostics = nullptr);


PackageVerifyError verify_package_source(
    const PackageSource& source,
    const ManifestLimits& manifest_limits,
    const LayoutLimits& layout_limits,
    PackageSha256RangeFunction sha256_range,
    void* sha256_context,
    PackageVerifyWorkspace* workspace,
    PackageVerifyView* output,
    PackageVerifyDiagnostics* diagnostics = nullptr);

const char* package_verify_error_name(PackageVerifyError error);
const char* package_verify_stage_name(PackageVerifyStage stage);

}  // namespace watch::wfs::v1
