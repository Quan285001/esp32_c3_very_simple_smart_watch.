#include "wfs1_package_verify.h"
#include "wfs1_posix_package_source.h"
#include "wfs1_posix_package_writer.h"

#include <openssl/evp.h>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <fcntl.h>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
#include <unistd.h>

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

struct MemoryPackageSource {
    const std::vector<uint8_t>* bytes = nullptr;
    bool fail_reads = false;
    size_t read_calls = 0;
};

bool memory_package_read_at(
    void* context,
    uint64_t offset,
    uint8_t* destination,
    size_t length) {
    auto* memory = static_cast<MemoryPackageSource*>(context);
    ++memory->read_calls;
    if (memory->fail_reads || memory->bytes == nullptr ||
        offset > memory->bytes->size() ||
        static_cast<uint64_t>(length) > memory->bytes->size() - offset) {
        return false;
    }
    std::memcpy(destination,
                memory->bytes->data() + static_cast<size_t>(offset), length);
    return true;
}

PackageRangeHashError openssl_sha256_range(
    const PackageSource& source,
    uint64_t offset,
    size_t length,
    uint8_t digest[32],
    uint8_t* scratch,
    size_t scratch_capacity,
    void*) {
    if (offset > source.length ||
        static_cast<uint64_t>(length) > source.length - offset) {
        return PackageRangeHashError::kInvalidRange;
    }
    if (length != 0 && (scratch == nullptr || scratch_capacity == 0)) {
        return PackageRangeHashError::kScratchTooSmall;
    }
    if (digest == nullptr) return PackageRangeHashError::kHashFailure;
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (context == nullptr) return PackageRangeHashError::kHashFailure;
    bool ok = EVP_DigestInit_ex(context, EVP_sha256(), nullptr) == 1;
    size_t processed = 0;
    PackageRangeHashError result = PackageRangeHashError::kOk;
    while (ok && processed < length) {
        const size_t chunk = (length - processed < scratch_capacity)
                                 ? length - processed
                                 : scratch_capacity;
        if (read_package_source(
                source, offset + processed, scratch, chunk) !=
            PackageSourceError::kOk) {
            result = PackageRangeHashError::kReadFailure;
            ok = false;
            break;
        }
        if (EVP_DigestUpdate(context, scratch, chunk) != 1) {
            result = PackageRangeHashError::kHashFailure;
            ok = false;
            break;
        }
        processed += chunk;
    }
    unsigned int digest_length = 0;
    if (ok && (EVP_DigestFinal_ex(context, digest, &digest_length) != 1 ||
               digest_length != 32)) {
        result = PackageRangeHashError::kHashFailure;
        ok = false;
    }
    EVP_MD_CTX_free(context);
    return ok ? PackageRangeHashError::kOk : result;
}

struct StreamingFixtureWorkspace {
    ManifestAssetView assets[kWfsV1MaximumAssets]{};
    LayoutObjectView objects[kWfsV1MaximumLayoutObjects]{};
    uint8_t manifest[kWfsV1ManifestBufferBytes]{};
    uint8_t layout[kWfsV1LayoutBufferBytes]{};
    uint8_t io[31]{};

    PackageVerifyWorkspace view() {
        return {
            {assets, kWfsV1MaximumAssets},
            {objects, kWfsV1MaximumLayoutObjects},
            {manifest, sizeof(manifest), layout, sizeof(layout), io, sizeof(io)}
        };
    }
};

void refresh_payload_digest_and_header_crc(std::vector<uint8_t>& bytes) {
    uint8_t digest[32]{};
    assert(sha256(bytes.data() + kPackageHeaderSize,
                  bytes.size() - kPackageHeaderSize, digest, nullptr));
    std::memcpy(bytes.data() + 24, digest, sizeof(digest));
    const uint32_t crc = crc32_ieee(bytes.data(), 56);
    bytes[56] = static_cast<uint8_t>(crc);
    bytes[57] = static_cast<uint8_t>(crc >> 8);
    bytes[58] = static_cast<uint8_t>(crc >> 16);
    bytes[59] = static_cast<uint8_t>(crc >> 24);
}

void test_streaming_rejects_uint16_max_asset_count() {
    auto bytes = read_file("tests/fixtures/wfs-v1-golden.wfs");
    // The manifest still declares no assets and the asset-data region is empty.
    // Recompute the package payload digest/header CRC so the verifier reaches
    // manifest semantics instead of stopping at envelope integrity.
    bytes[16] = 0xff;
    bytes[17] = 0xff;
    refresh_payload_digest_and_header_crc(bytes);

    {
        FixtureWorkspace storage{};
        PackageVerifyView output{};
        PackageVerifyDiagnostics diagnostics{};
        assert(verify(bytes, storage, &output, &diagnostics) ==
               PackageVerifyError::kManifestFailure);
        assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
        assert(diagnostics.manifest_error == ManifestError::kAssetCountMismatch);
        assert(output.package.manifest_json == nullptr);
        assert(output.manifest.assets == nullptr);
        assert(output.layout.objects == nullptr);
    }

    {
        MemoryPackageSource memory{&bytes};
        PackageSource source{bytes.size(), memory_package_read_at, &memory};
        StreamingFixtureWorkspace storage{};
        PackageVerifyWorkspace workspace = storage.view();
        PackageVerifyView output{};
        PackageVerifyDiagnostics diagnostics{};
        assert(verify_package_source(
                   source, ManifestLimits{}, LayoutLimits(),
                   openssl_sha256_range, nullptr, &workspace, &output,
                   &diagnostics) == PackageVerifyError::kManifestFailure);
        assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
        assert(diagnostics.manifest_error == ManifestError::kAssetCountMismatch);
        assert(output.package.manifest_json == nullptr);
        assert(output.package.layout_json == nullptr);
        assert(output.manifest.assets == nullptr);
        assert(output.layout.objects == nullptr);
    }
}

void test_streaming_view_is_consumed_while_owners_are_alive() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden-image.wfs");
    MemoryPackageSource memory{&bytes};
    PackageSource source{bytes.size(), memory_package_read_at, &memory};
    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};

    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(),
               openssl_sha256_range, nullptr, &workspace, &output,
               &diagnostics) == PackageVerifyError::kOk);

    // Consume every non-owning layer before bytes, source context or workspace
    // leave scope. The test intentionally never dereferences an expired view.
    assert(output.package.source.context == &memory);
    assert(output.package.manifest_json == storage.manifest);
    assert(output.package.layout_json == storage.layout);
    assert(output.manifest.assets == storage.assets);
    assert(output.layout.objects == storage.objects);
    assert(output.manifest.asset_count == 1);
    assert(output.layout.object_count > 0);
    assert(output.package.manifest_json[0] == '{');
    assert(output.package.layout_json[0] == '{');
    assert(output.manifest.assets[0].asset_id[0] != '\\0');

    uint8_t first_asset_byte = 0;
    assert(read_package_source(
               source, output.package.asset_data_offset,
               &first_asset_byte, 1) == PackageSourceError::kOk);
    assert(first_asset_byte != 0);
}

void test_streaming_verifier_accepts_all_golden_packages() {
    const char* paths[] = {
        "tests/fixtures/wfs-v1-golden.wfs",
        "tests/fixtures/wfs-v1-golden-image.wfs",
        "tests/fixtures/wfs-v1-golden-multi-image.wfs"
    };
    const uint16_t expected_assets[] = {0, 1, 2};
    const size_t expected_asset_bytes[] = {0, 8, 16};

    for (size_t i = 0; i < 3; ++i) {
        const auto bytes = read_file(paths[i]);
        MemoryPackageSource memory{&bytes};
        PackageSource source{bytes.size(), memory_package_read_at, &memory};
        StreamingFixtureWorkspace storage{};
        PackageVerifyWorkspace workspace = storage.view();
        PackageVerifyView output{};
        PackageVerifyDiagnostics diagnostics{};

        assert(verify_package_source(
                   source, ManifestLimits{}, LayoutLimits(),
                   openssl_sha256_range, nullptr, &workspace, &output,
                   &diagnostics) == PackageVerifyError::kOk);
        assert(diagnostics.failed_stage == PackageVerifyStage::kNone);
        assert(output.package.manifest_json == storage.manifest);
        assert(output.package.layout_json == storage.layout);
        assert(output.package.asset_data == nullptr);
        assert(output.package.asset_data_length == expected_asset_bytes[i]);
        assert(output.package.source.context == &memory);
        assert(output.manifest.asset_count == expected_assets[i]);
        assert(output.layout.object_count > 0);
        assert(output.layout.actual_capabilities ==
               output.manifest.required_capabilities);
        assert(memory.read_calls > 1);
    }
}

void test_streaming_verifier_workspace_reuse_and_fail_closed() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden-multi-image.wfs");
    MemoryPackageSource memory{&bytes};
    PackageSource source{bytes.size(), memory_package_read_at, &memory};
    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};

    workspace.manifest.asset_capacity = 1;
    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kManifestFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
    assert(diagnostics.manifest_error == ManifestError::kScratchTooSmall);
    assert(output.package.manifest_json == nullptr);
    assert(storage.assets[0].asset_id[0] == '\0');

    workspace.manifest.asset_capacity = kWfsV1MaximumAssets;
    workspace.layout.object_capacity = 0;
    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kLayoutFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kLayout);
    assert(output.package.manifest_json == nullptr);
    assert(output.manifest.assets == nullptr);
    assert(output.layout.objects == nullptr);

    workspace.layout.object_capacity = kWfsV1MaximumLayoutObjects;
    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kOk);
    assert(diagnostics.failed_stage == PackageVerifyStage::kNone);
    assert(output.manifest.asset_count == 2);
    assert(output.layout.object_count > 0);
}

void test_streaming_verifier_detects_asset_hash_mismatch() {
    auto bytes = read_file("tests/fixtures/wfs-v1-golden-image.wfs");
    bytes.back() ^= 0x01;
    refresh_payload_digest_and_header_crc(bytes);
    MemoryPackageSource memory{&bytes};
    PackageSource source{bytes.size(), memory_package_read_at, &memory};
    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};

    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kManifestFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
    assert(diagnostics.manifest_error == ManifestError::kHashMismatch);
    assert(output.package.manifest_json == nullptr);
}

void test_streaming_verifier_detects_layout_hash_mismatch() {
    auto bytes = read_file("tests/fixtures/wfs-v1-golden.wfs");
    bytes[64 + 277 + 20] ^= 0x01;
    refresh_payload_digest_and_header_crc(bytes);
    MemoryPackageSource memory{&bytes};
    PackageSource source{bytes.size(), memory_package_read_at, &memory};
    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};

    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kManifestFailure);
    assert(diagnostics.failed_stage == PackageVerifyStage::kManifest);
    assert(diagnostics.manifest_error == ManifestError::kHashMismatch);
}

void test_streaming_verifier_reports_source_and_buffer_errors() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden.wfs");
    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};

    MemoryPackageSource failing{&bytes, true};
    PackageSource failing_source{bytes.size(), memory_package_read_at, &failing};
    assert(verify_package_source(
               failing_source, ManifestLimits{}, LayoutLimits(),
               openssl_sha256_range, nullptr, &workspace, &output,
               &diagnostics) == PackageVerifyError::kEnvelopeFailure);
    assert(diagnostics.envelope_error == PackageError::kSourceReadFailure);
    assert(output.package.manifest_json == nullptr);

    workspace = storage.view();
    workspace.stream.manifest_capacity = 1;
    MemoryPackageSource memory{&bytes};
    PackageSource source{bytes.size(), memory_package_read_at, &memory};
    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kEnvelopeFailure);
    assert(diagnostics.envelope_error == PackageError::kManifestBufferTooSmall);
    assert(output.package.manifest_json == nullptr);
}

void test_streaming_verifier_reads_from_posix_vfs_file() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden-multi-image.wfs");
    FILE* file = std::tmpfile();
    assert(file != nullptr);
    assert(std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size());
    assert(std::fflush(file) == 0);

    PosixFdPackageSourceContext file_context{};
    PackageSource source{};
    assert(init_posix_fd_package_source(
               fileno(file), &file_context, &source) == PosixFdSourceError::kOk);
    assert(source.length == bytes.size());

    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};
    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kOk);
    assert(output.manifest.asset_count == 2);
    assert(output.layout.object_count > 0);
    assert(output.package.asset_data == nullptr);
    assert(output.package.asset_data_length == 16);
    std::fclose(file);
}

void test_staged_writer_to_streaming_verifier_integration() {
    const auto bytes = read_file("tests/fixtures/wfs-v1-golden-multi-image.wfs");
    char path[] = "/tmp/wfs-stage-verify-XXXXXX";
    const int write_fd = mkstemp(path);
    assert(write_fd >= 0);

    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(
               write_fd, bytes.size(), &writer) == PosixPackageWriterError::kOk);
    size_t offset = 0;
    constexpr size_t kSimulatedBleChunkBytes = 216;
    while (offset < bytes.size()) {
        const size_t chunk = std::min(
            kSimulatedBleChunkBytes, bytes.size() - offset);
        assert(write_posix_package_chunk(
                   &writer, offset, bytes.data() + offset, chunk) ==
               PosixPackageWriterError::kOk);
        offset += chunk;
    }
    assert(finalize_posix_package_writer(&writer) == PosixPackageWriterError::kOk);
    assert(close(write_fd) == 0);

    const int read_fd = open(path, O_RDONLY);
    assert(read_fd >= 0);
    assert(unlink(path) == 0);
    PosixFdPackageSourceContext file_context{};
    PackageSource source{};
    assert(init_posix_fd_package_source(
               read_fd, &file_context, &source) == PosixFdSourceError::kOk);

    StreamingFixtureWorkspace storage{};
    PackageVerifyWorkspace workspace = storage.view();
    PackageVerifyView output{};
    PackageVerifyDiagnostics diagnostics{};
    assert(verify_package_source(
               source, ManifestLimits{}, LayoutLimits(), openssl_sha256_range,
               nullptr, &workspace, &output, &diagnostics) ==
           PackageVerifyError::kOk);
    assert(output.manifest.asset_count == 2);
    assert(output.layout.object_count > 0);
    assert(output.package.asset_data == nullptr);
    assert(output.package.asset_data_length == 16);
    assert(close(read_fd) == 0);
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
    test_streaming_rejects_uint16_max_asset_count();
    test_streaming_view_is_consumed_while_owners_are_alive();
    test_streaming_verifier_accepts_all_golden_packages();
    test_streaming_verifier_workspace_reuse_and_fail_closed();
    test_streaming_verifier_detects_asset_hash_mismatch();
    test_streaming_verifier_detects_layout_hash_mismatch();
    test_streaming_verifier_reports_source_and_buffer_errors();
    test_streaming_verifier_reads_from_posix_vfs_file();
    test_staged_writer_to_streaming_verifier_integration();
    test_invalid_arguments();
    std::cout << "WFS1 package verify tests: PASS (pipeline order, golden packages, stage failures, workspace reuse, 768 deterministic mutations, streaming package verification)\n";
    return 0;
}
