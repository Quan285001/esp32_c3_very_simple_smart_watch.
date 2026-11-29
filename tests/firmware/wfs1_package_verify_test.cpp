#include "wfs1_package_verify.h"

#include <openssl/evp.h>

#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using namespace watch::wfs::v1;

namespace {

bool sha256(const uint8_t* data, size_t length, uint8_t output[32], void*) {
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (context == nullptr) return false;
    unsigned int output_length = 0;
    const bool ok = EVP_DigestInit_ex(context, EVP_sha256(), nullptr) == 1 &&
                    EVP_DigestUpdate(context, data, length) == 1 &&
                    EVP_DigestFinal_ex(context, output, &output_length) == 1 &&
                    output_length == 32;
    EVP_MD_CTX_free(context);
    return ok;
}

std::vector<uint8_t> read_file(const char* path) {
    std::ifstream input(path, std::ios::binary);
    assert(input.good());
    return std::vector<uint8_t>(
        std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

struct FixtureWorkspace {
    ManifestAssetView assets[kWfsV1MaximumAssets]{};
    LayoutObjectView objects[kWfsV1MaximumLayoutObjects]{};
    PackageVerifyWorkspace view() {
        return {{assets, kWfsV1MaximumAssets},
                {objects, kWfsV1MaximumLayoutObjects}};
    }
};

PackageVerifyError verify(
    const std::vector<uint8_t>& bytes,
    FixtureWorkspace& storage,
    PackageVerifyView* output,
    PackageVerifyDiagnostics* diagnostics = nullptr,
    size_t asset_capacity = kWfsV1MaximumAssets,
    size_t object_capacity = kWfsV1MaximumLayoutObjects) {
    PackageVerifyWorkspace workspace{
        {storage.assets, asset_capacity},
        {storage.objects, object_capacity}
    };
    return verify_package(bytes.data(), bytes.size(), ManifestLimits{},
                          LayoutLimits{}, sha256, nullptr, &workspace,
                          output, diagnostics);
}

void test_all_golden_packages() {
    const char* paths[] = {
        "tests/fixtures/wfs-v1-golden.wfs",
        "tests/fixtures/wfs-v1-golden-image.wfs",
        "tests/fixtures/wfs-v1-golden-multi-image.wfs"
    };
    const uint16_t expected_assets[] = {0, 1, 2};

    for (size_t i = 0; i < 3; ++i) {
        const auto bytes = read_file(paths[i]);
        FixtureWorkspace storage{};
        PackageVerifyView output{};
        PackageVerifyDiagnostics diagnostics{};
        assert(verify(bytes, storage, &output, &diagnostics) == PackageVerifyError::kOk);
        assert(diagnostics.failed_stage == PackageVerifyStage::kNone);
        assert(output.package.manifest_json != nullptr);
        assert(output.manifest.asset_count == expected_assets[i]);
        assert(output.layout.object_count > 0);
        assert(output.layout.actual_capabilities == output.manifest.required_capabilities);
        assert((output.layout.referenced_asset_mask &
                ((expected_assets[i] == 0) ? 0U : ((1U << expected_assets[i]) - 1U))) ==
               ((expected_assets[i] == 0) ? 0U : ((1U << expected_assets[i]) - 1U)));
    }
}

void test_envelope_failure_is_reported_and_output_cleared() {
    std::vector<uint8_t> invalid(64, 0);
    FixtureWorkspace storage{};
    PackageVerifyView output{};
    output.package.manifest_length = 123;
    PackageVerifyDiagnostics diagnostics{};
    assert(verify(invalid, storage, &output, &diagnostics) ==
           PackageVerifyError::kEnvelopeFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kEnvelope);
    assert(diagnostics.envelope_error == PackageError::kBadMagic);
    assert(output.package.manifest_json == nullptr);
    assert(output.manifest.assets == nullptr);
    assert(output.layout.objects == nullptr);
}

void test_manifest_failure_stops_before_layout() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden-multi-image.wfs");
    FixtureWorkspace storage{};
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};
    assert(verify(bytes, storage, &output, &diagnostics, 1,
                  kWfsV1MaximumLayoutObjects) == PackageVerifyError::kManifestFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
    assert(diagnostics.manifest_error == ManifestError::kScratchTooSmall);
    assert(diagnostics.layout_error == LayoutError::kOk);
    assert(output.package.manifest_json == nullptr);
}

void test_layout_failure_stops_after_manifest() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden.wfs");
    FixtureWorkspace storage{};
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};
    assert(verify(bytes, storage, &output, &diagnostics,
                  kWfsV1MaximumAssets, 0) == PackageVerifyError::kLayoutFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kLayout);
    assert(diagnostics.layout_error == LayoutError::kScratchTooSmall);
    assert(output.package.manifest_json == nullptr);
    assert(output.manifest.design_id_json == nullptr);
    assert(output.layout.objects == nullptr);
}

void test_workspace_reuse_after_stage_failures() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden-multi-image.wfs");
    FixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};

    workspace.manifest.asset_capacity = 1;
    assert(verify_package(bytes.data(), bytes.size(), ManifestLimits{}, LayoutLimits{},
                          sha256, nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kManifestFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
    assert(output.package.manifest_json == nullptr);
    assert(storage.assets[0].asset_id[0] == '\0');

    workspace.manifest.asset_capacity = kWfsV1MaximumAssets;
    workspace.layout.object_capacity = 0;
    assert(verify_package(bytes.data(), bytes.size(), ManifestLimits{}, LayoutLimits{},
                          sha256, nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kLayoutFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kLayout);
    assert(output.manifest.design_id_json == nullptr);

    workspace.layout.object_capacity = kWfsV1MaximumLayoutObjects;
    assert(verify_package(bytes.data(), bytes.size(), ManifestLimits{}, LayoutLimits{},
                          sha256, nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kOk);
    assert(diagnostics.failed_stage == PackageVerifyStage::kNone);
    assert(diagnostics.manifest_error == ManifestError::kOk);
    assert(diagnostics.layout_error == LayoutError::kOk);
    assert(output.manifest.asset_count == 2);
    assert(output.layout.object_count > 0);
}

uint32_t next_random(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void test_deterministic_package_mutation_stress() {
    const char* paths[] = {
        "tests/fixtures/wfs-v1-golden.wfs",
        "tests/fixtures/wfs-v1-golden-image.wfs",
        "tests/fixtures/wfs-v1-golden-multi-image.wfs"
    };
    uint32_t random_state = 0x6d2b79f5U;

    for (const char* path : paths) {
        const auto golden = read_file(path);
        FixtureWorkspace storage{};
        PackageVerifyWorkspace workspace = storage.view();

        for (size_t iteration = 0; iteration < 256; ++iteration) {
            std::vector<uint8_t> mutated = golden;
            const uint32_t mode = next_random(random_state) % 4U;

            if (mode == 0U) {
                const size_t new_length =
                    static_cast<size_t>(next_random(random_state)) % (mutated.size() + 1U);
                mutated.resize(new_length);
            } else if (mode == 1U) {
                const size_t index =
                    static_cast<size_t>(next_random(random_state)) % mutated.size();
                const uint8_t bit = static_cast<uint8_t>(
                    1U << (next_random(random_state) % 8U));
                mutated[index] ^= bit;
            } else if (mode == 2U) {
                const size_t index =
                    static_cast<size_t>(next_random(random_state)) % mutated.size();
                mutated[index] ^= static_cast<uint8_t>(
                    next_random(random_state) & 0xffU);
            } else {
                mutated.push_back(static_cast<uint8_t>(
                    next_random(random_state) & 0xffU));
            }

            PackageVerifyView output{};
            PackageVerifyDiagnostics diagnostics{};
            const PackageVerifyError result = verify_package(
                mutated.data(), mutated.size(), ManifestLimits{}, LayoutLimits{},
                sha256, nullptr, &workspace, &output, &diagnostics);

            if (result == PackageVerifyError::kOk) {
                assert(diagnostics.failed_stage == PackageVerifyStage::kNone);
                assert(output.package.manifest_json != nullptr);
                assert(output.manifest.assets != nullptr ||
                       output.manifest.asset_count == 0);
                assert(output.layout.objects != nullptr ||
                       output.layout.object_count == 0);
                assert(output.manifest.asset_count == output.package.asset_count);
                assert(output.layout.actual_capabilities ==
                       output.manifest.required_capabilities);
            } else {
                assert(diagnostics.failed_stage != PackageVerifyStage::kNone);
                assert(output.package.manifest_json == nullptr);
                assert(output.package.layout_json == nullptr);
                assert(output.manifest.design_id_json == nullptr);
                assert(output.manifest.assets == nullptr);
                assert(output.layout.objects == nullptr);
            }
        }
    }
}

void test_invalid_arguments() {
    FixtureWorkspace storage{};
    PackageVerifyView output{};
    PackageVerifyWorkspace workspace = storage.view();
    assert(verify_package(nullptr, 0, ManifestLimits{}, LayoutLimits{}, sha256,
                          nullptr, &workspace, &output) ==
           PackageVerifyError::kEnvelopeFailure);
    assert(verify_package(nullptr, 0, ManifestLimits{}, LayoutLimits{}, sha256,
                          nullptr, nullptr, &output) ==
           PackageVerifyError::kNullWorkspace);
    assert(verify_package(nullptr, 0, ManifestLimits{}, LayoutLimits{}, sha256,
                          nullptr, &workspace, nullptr) ==
           PackageVerifyError::kNullOutput);
}

}  // namespace

int main() {
    test_all_golden_packages();
    test_envelope_failure_is_reported_and_output_cleared();
    test_manifest_failure_stops_before_layout();
    test_layout_failure_stops_after_manifest();
    test_workspace_reuse_after_stage_failures();
    test_deterministic_package_mutation_stress();
    test_invalid_arguments();
    std::cout << "WFS1 package verify tests: PASS (pipeline order, golden packages, stage failures, workspace reuse, 768 deterministic mutations)\n";
    return 0;
}
