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

// Maximum caller-owned scratch arrays for the current WFS v1 limits. This is
// computed from target ABI sizes at compile time; it excludes the package
// input buffer, returned view descriptors, and the caller's task stack.
constexpr size_t kWfsV1MaximumPackageVerifyWorkspaceBytes =
    sizeof(ManifestAssetView) * kWfsV1MaximumAssets +
    sizeof(LayoutObjectView) * kWfsV1MaximumLayoutObjects;

struct PackageVerifyWorkspace {
    ManifestWorkspace manifest{};
    LayoutWorkspace layout{};
};

// All nested views are non-owning. The original package bytes and both
// caller-owned workspace arrays must remain alive while this result is used.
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

const char* package_verify_error_name(PackageVerifyError error);
const char* package_verify_stage_name(PackageVerifyStage stage);

}  // namespace watch::wfs::v1
