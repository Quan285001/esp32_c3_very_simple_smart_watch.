#include "wfs1_package_verify.h"

namespace watch::wfs::v1 {

PackageVerifyError verify_package(
    const uint8_t* data,
    size_t length,
    const ManifestLimits& manifest_limits,
    const LayoutLimits& layout_limits,
    Sha256Function sha256,
    void* sha256_context,
    PackageVerifyWorkspace* workspace,
    PackageVerifyView* output,
    PackageVerifyDiagnostics* diagnostics) {
    if (output == nullptr) return PackageVerifyError::kNullOutput;
    *output = PackageVerifyView{};
    if (diagnostics != nullptr) *diagnostics = PackageVerifyDiagnostics{};
    if (workspace == nullptr) return PackageVerifyError::kNullWorkspace;

    PackageVerifyView candidate{};
    PackageError envelope = parse_package(
        data, length, sha256, sha256_context, &candidate.package);
    if (envelope != PackageError::kOk) {
        if (diagnostics != nullptr) {
            diagnostics->failed_stage = PackageVerifyStage::kEnvelope;
            diagnostics->envelope_error = envelope;
        }
        return PackageVerifyError::kEnvelopeFailure;
    }

    const ManifestError manifest = validate_manifest(
        candidate.package, manifest_limits, sha256, sha256_context,
        &workspace->manifest, &candidate.manifest);
    if (manifest != ManifestError::kOk) {
        if (diagnostics != nullptr) {
            diagnostics->failed_stage = PackageVerifyStage::kManifest;
            diagnostics->manifest_error = manifest;
        }
        return PackageVerifyError::kManifestFailure;
    }

    const LayoutError layout = validate_layout(
        candidate.package, candidate.manifest, layout_limits,
        &workspace->layout, &candidate.layout);
    if (layout != LayoutError::kOk) {
        if (diagnostics != nullptr) {
            diagnostics->failed_stage = PackageVerifyStage::kLayout;
            diagnostics->layout_error = layout;
        }
        return PackageVerifyError::kLayoutFailure;
    }

    *output = candidate;
    return PackageVerifyError::kOk;
}

PackageVerifyError verify_package_source(
    const PackageSource& source,
    const ManifestLimits& manifest_limits,
    const LayoutLimits& layout_limits,
    PackageSha256RangeFunction sha256_range,
    void* sha256_context,
    PackageVerifyWorkspace* workspace,
    PackageVerifyView* output,
    PackageVerifyDiagnostics* diagnostics) {
    if (output == nullptr) return PackageVerifyError::kNullOutput;
    *output = PackageVerifyView{};
    if (diagnostics != nullptr) *diagnostics = PackageVerifyDiagnostics{};
    if (workspace == nullptr) return PackageVerifyError::kNullWorkspace;

    PackageVerifyView candidate{};
    const PackageError envelope = parse_package_source(
        source, workspace->stream, sha256_range, sha256_context,
        &candidate.package);
    if (envelope != PackageError::kOk) {
        if (diagnostics != nullptr) {
            diagnostics->failed_stage = PackageVerifyStage::kEnvelope;
            diagnostics->envelope_error = envelope;
        }
        return PackageVerifyError::kEnvelopeFailure;
    }

    const ManifestError manifest = validate_manifest_stream(
        candidate.package, manifest_limits, sha256_range, sha256_context,
        workspace->stream.io_buffer, workspace->stream.io_capacity,
        &workspace->manifest, &candidate.manifest);
    if (manifest != ManifestError::kOk) {
        if (diagnostics != nullptr) {
            diagnostics->failed_stage = PackageVerifyStage::kManifest;
            diagnostics->manifest_error = manifest;
        }
        return PackageVerifyError::kManifestFailure;
    }

    const LayoutError layout = validate_layout(
        candidate.package, candidate.manifest, layout_limits,
        &workspace->layout, &candidate.layout);
    if (layout != LayoutError::kOk) {
        if (diagnostics != nullptr) {
            diagnostics->failed_stage = PackageVerifyStage::kLayout;
            diagnostics->layout_error = layout;
        }
        return PackageVerifyError::kLayoutFailure;
    }

    *output = candidate;
    return PackageVerifyError::kOk;
}

const char* package_verify_error_name(PackageVerifyError error) {
    switch (error) {
        case PackageVerifyError::kOk: return "ok";
        case PackageVerifyError::kNullOutput: return "null_output";
        case PackageVerifyError::kNullWorkspace: return "null_workspace";
        case PackageVerifyError::kEnvelopeFailure: return "envelope_failure";
        case PackageVerifyError::kManifestFailure: return "manifest_failure";
        case PackageVerifyError::kLayoutFailure: return "layout_failure";
    }
    return "unknown";
}

const char* package_verify_stage_name(PackageVerifyStage stage) {
    switch (stage) {
        case PackageVerifyStage::kNone: return "none";
        case PackageVerifyStage::kEnvelope: return "envelope";
        case PackageVerifyStage::kManifest: return "manifest";
        case PackageVerifyStage::kLayout: return "layout";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
