#include "face_install_commit.h"
#include "face_install_coordinator.h"
#include "nvs_flash.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace {
using namespace watch::storage;
constexpr size_t kBlobCapacity = 400;
struct Blob {
    bool exists = false;
    size_t size = 0;
    std::array<uint8_t, kBlobCapacity> bytes{};
};
Blob g_persisted[2];
Blob g_pending[2];
bool g_fail_commit = false;
bool g_commit_failure_persists = true;

int key_index(const char* key) {
    if (key == nullptr) return -1;
    if (std::strcmp(key, "face0") == 0) return 0;
    if (std::strcmp(key, "face1") == 0) return 1;
    return -1;
}
void reset_fake() {
    for (auto& value : g_persisted) value = {};
    for (auto& value : g_pending) value = {};
    g_fail_commit = false;
    g_commit_failure_persists = true;
}
ActiveFaceMetadata make_metadata(uint32_t generation, uint8_t slot,
                                 const char* id, uint8_t seed) {
    ActiveFaceMetadata value{};
    value.generation = generation;
    value.active_slot = slot;
    value.design_id_length = static_cast<uint16_t>(std::strlen(id));
    std::memcpy(value.design_id, id, value.design_id_length);
    for (size_t i = 0; i < kMetadataDigestSize; ++i) {
        value.package_sha256[i] = static_cast<uint8_t>(seed + i);
    }
    return value;
}
bool seed_session_to_generation_7(
    NvsMetadataSession& session,
    MetadataStoreError* store_error) {
    for (uint32_t generation = 0U; generation <= 7U; ++generation) {
        const bool newest = generation == 7U;
        const bool previous = generation == 6U;
        const char* id = newest ? "newest" :
            (previous ? "rollback" : "intermediate");
        const uint8_t slot = (generation & 1U) == 0U ? 1U : 0U;
        const uint8_t digest_seed = newest ? 0x20U :
            (previous ? 0x40U : static_cast<uint8_t>(0x10U + generation));
        const ActiveFaceMetadata record =
            make_metadata(generation, slot, id, digest_seed);
        if (session.save(&record, store_error) !=
            NvsMetadataSessionError::kOk) {
            return false;
        }
    }
    return true;
}
MetadataCandidateSet make_candidates() {
    MetadataCandidateSet set{};
    set.state = MetadataLoadState::kFound;
    set.count = 2U;
    set.records[0] = make_metadata(7U, 0U, "newest", 0x20U);
    set.records[1] = make_metadata(6U, 1U, "rollback", 0x40U);
    return set;
}
BootFaceSelection make_custom_selection(uint32_t generation, uint8_t slot,
                                         const char* id, bool previous) {
    BootFaceSelection selection{};
    selection.filesystem_ready = true;
    selection.source = slot == 0U
        ? BootFaceSource::kCustomSlotA : BootFaceSource::kCustomSlotB;
    selection.reason = previous
        ? BootSelectionReason::kPreviousGenerationReady
        : BootSelectionReason::kCustomFaceReady;
    selection.generation = generation;
    selection.active_slot = slot;
    selection.design_id_length = static_cast<uint16_t>(std::strlen(id));
    std::memcpy(selection.design_id, id, selection.design_id_length);
    const uint8_t digest_seed = std::strcmp(id, "newest") == 0
        ? 0x20U : 0x40U;
    for (size_t i = 0; i < kMetadataDigestSize; ++i) {
        selection.package_sha256[i] = static_cast<uint8_t>(digest_seed + i);
    }
    return selection;
}

class FakeStager final : public FacePackageInstallPort {
public:
    FacePackageStagerError begin(const FaceSlotPaths&, uint64_t) override {
        if (receiving) return FacePackageStagerError::kInvalidState;
        receiving = true;
        verified = false;
        published = false;
        return FacePackageStagerError::kOk;
    }
    FacePackageStagerError write_chunk(
        uint64_t, const uint8_t*, size_t) override {
        return receiving ? FacePackageStagerError::kOk
                         : FacePackageStagerError::kInvalidState;
    }
    FacePackageStagerError verify_staged(
        FacePackageVerifyCallback verify, void* context) override {
        if (!receiving || verify == nullptr) {
            return FacePackageStagerError::kInvalidState;
        }
        const watch::wfs::v1::PackageSource source{};
        if (!verify(source, context)) {
            receiving = false;
            verified = false;
            return FacePackageStagerError::kVerifyFailed;
        }
        receiving = false;
        verified = true;
        return FacePackageStagerError::kOk;
    }
    FacePackageStagerError publish_verified() override {
        if (!verified) return FacePackageStagerError::kInvalidState;
        verified = false;
        published = true;
        return FacePackageStagerError::kOk;
    }
    void abort() override {
        receiving = false;
        verified = false;
        aborted = true;
    }
    bool is_receiving() const override { return receiving; }
    bool is_verified() const override { return verified; }

    bool receiving = false;
    bool verified = false;
    bool published = false;
    bool aborted = false;
};

bool reject_fake_package(
    const watch::wfs::v1::PackageSource&,
    ActiveFaceMetadata*,
    void*) {
    return false;
}

bool verify_fake_package(
    const watch::wfs::v1::PackageSource&,
    ActiveFaceMetadata* output,
    void*) {
    if (output == nullptr) return false;
    *output = make_metadata(0U, 0U, "coordinated-face", 0x70U);
    return true;
}

}  // namespace

extern "C" esp_err_t nvs_flash_init(void) { return ESP_OK; }
extern "C" esp_err_t nvs_flash_erase(void) { return ESP_OK; }
extern "C" esp_err_t nvs_open(const char* name, nvs_open_mode_t,
                              nvs_handle_t* handle) {
    if (name == nullptr || handle == nullptr ||
        std::strcmp(name, "watch_face") != 0) return ESP_FAIL;
    *handle = 1U;
    return ESP_OK;
}
extern "C" void nvs_close(nvs_handle_t) {}
extern "C" esp_err_t nvs_get_blob(nvs_handle_t, const char* key,
                                  void* output, size_t* length) {
    if (length == nullptr) return ESP_FAIL;
    const int index = key_index(key);
    if (index < 0) return ESP_FAIL;
    const Blob& value = g_persisted[index];
    if (!value.exists) return ESP_ERR_NVS_NOT_FOUND;
    if (output == nullptr) { *length = value.size; return ESP_OK; }
    if (*length < value.size) { *length = value.size; return ESP_ERR_NVS_INVALID_LENGTH; }
    if (value.size != 0U) std::memcpy(output, value.bytes.data(), value.size);
    *length = value.size;
    return ESP_OK;
}
extern "C" esp_err_t nvs_set_blob(nvs_handle_t, const char* key,
                                  const void* data, size_t length) {
    const int index = key_index(key);
    if (index < 0 || data == nullptr || length > kBlobCapacity) return ESP_FAIL;
    g_pending[index] = {};
    g_pending[index].exists = true;
    g_pending[index].size = length;
    std::memcpy(g_pending[index].bytes.data(), data, length);
    return ESP_OK;
}
extern "C" esp_err_t nvs_commit(nvs_handle_t) {
    if (!g_fail_commit || g_commit_failure_persists) {
        for (size_t i = 0; i < 2; ++i) {
            if (g_pending[i].exists) {
                g_persisted[i] = g_pending[i];
                g_pending[i] = {};
            }
        }
    }
    return g_fail_commit ? ESP_FAIL : ESP_OK;
}

int main() {
    using namespace watch::storage;

    FaceInstallPlan plan{};
    MetadataCandidateSet empty{};
    empty.state = MetadataLoadState::kEmpty;
    BootFaceSelection empty_boot{};
    empty_boot.filesystem_ready = true;
    empty_boot.source = BootFaceSource::kBuiltInFallback;
    empty_boot.reason = BootSelectionReason::kMetadataEmpty;
    assert(make_face_install_plan(empty_boot, empty, &plan) ==
           FaceInstallPlanError::kOk);
    assert(plan.next_generation == 0U && plan.target_slot == 0U);

    const MetadataCandidateSet candidates = make_candidates();
    const BootFaceSelection newest =
        make_custom_selection(7U, 0U, "newest", false);
    assert(make_face_install_plan(newest, candidates, &plan) ==
           FaceInstallPlanError::kOk);
    assert(plan.next_generation == 8U && plan.target_slot == 1U);

    // The newest metadata record points at a broken package, but the older
    // generation is the face actually booted. The install must overwrite the
    // broken newest slot, not the working rollback slot.
    const BootFaceSelection rollback =
        make_custom_selection(6U, 1U, "rollback", true);
    assert(make_face_install_plan(rollback, candidates, &plan) ==
           FaceInstallPlanError::kOk);
    assert(plan.next_generation == 8U && plan.target_slot == 0U);

    BootFaceSelection fallback{};
    fallback.filesystem_ready = true;
    fallback.source = BootFaceSource::kBuiltInFallback;
    fallback.reason = BootSelectionReason::kFaceFileInvalid;
    assert(make_face_install_plan(fallback, candidates, &plan) ==
           FaceInstallPlanError::kOk);
    assert(plan.next_generation == 8U && plan.target_slot == 0U);

    fallback.reason = BootSelectionReason::kFaceFileIoError;
    assert(make_face_install_plan(fallback, candidates, &plan) ==
           FaceInstallPlanError::kBootStateUncertain);
    BootFaceSelection mismatch = newest;
    mismatch.design_id[0] = 'X';
    assert(make_face_install_plan(mismatch, candidates, &plan) ==
           FaceInstallPlanError::kSelectionMismatch);
    mismatch = newest;
    mismatch.package_sha256[0] ^= 0x01U;
    assert(make_face_install_plan(mismatch, candidates, &plan) ==
           FaceInstallPlanError::kSelectionMismatch);
    mismatch = newest;
    mismatch.filesystem_ready = false;
    assert(make_face_install_plan(mismatch, candidates, &plan) ==
           FaceInstallPlanError::kFilesystemNotReady);
    MetadataCandidateSet malformed_candidates = candidates;
    malformed_candidates.records[1].design_id_length =
        static_cast<uint16_t>(kMetadataDesignIdCapacity + 1U);
    assert(make_face_install_plan(newest, malformed_candidates, &plan) ==
           FaceInstallPlanError::kMetadataInvalid);

    // Commit metadata only after the caller has published and verified the
    // inactive package. The two-copy NVS store advances generation atomically.
    reset_fake();
    NvsMetadataSession session;
    assert(session.begin() == NvsMetadataSessionError::kOk);
    MetadataStoreError store_error{};
    assert(seed_session_to_generation_7(session, &store_error));
    assert(make_face_install_plan(newest, candidates, &plan) ==
           FaceInstallPlanError::kOk);
    const ActiveFaceMetadata verified = make_metadata(0U, 0U, "fresh-face", 0x60U);
    FaceInstallCommitResult commit{};
    assert(commit_published_face_metadata(&session, newest, plan, verified, &commit) ==
           FaceInstallCommitError::kOk);
    assert(commit.committed_metadata.generation == 8U);
    assert(commit.committed_metadata.active_slot == 1U);
    MetadataCandidateSet persisted{};
    assert(session.load_candidates(&persisted, &store_error) ==
           NvsMetadataSessionError::kOk);
    assert(persisted.count == 2U);
    assert(persisted.records[0].generation == 8U);
    assert(persisted.records[0].active_slot == 1U);
    assert(std::strcmp(persisted.records[0].design_id, "fresh-face") == 0);
    // A second install cannot reuse the stale pre-commit boot selection/plan.
    assert(make_face_install_plan(newest, persisted, &plan) ==
           FaceInstallPlanError::kSelectionMismatch);
    assert(commit_published_face_metadata(
               &session, newest, plan, verified, &commit) ==
           FaceInstallCommitError::kPlanInvalid);
    session.end();

    // A failed NVS commit can still have reached flash. The coordinator reports
    // uncertainty and leaves the published package alone; next boot decides
    // from the two metadata copies whether the new generation is authoritative.
    reset_fake();
    NvsMetadataSession uncertain_session;
    assert(uncertain_session.begin() == NvsMetadataSessionError::kOk);
    assert(seed_session_to_generation_7(uncertain_session, &store_error));
    const FaceInstallPlanError uncertain_plan_error =
        make_face_install_plan(newest, candidates, &plan);
    if (uncertain_plan_error != FaceInstallPlanError::kOk) {
        std::fprintf(stderr,
            "uncertain install plan failed: %u, selected generation=%u slot=%u id=%s length=%u\n",
            static_cast<unsigned>(uncertain_plan_error),
            static_cast<unsigned>(newest.generation),
            static_cast<unsigned>(newest.active_slot),
            newest.design_id,
            static_cast<unsigned>(newest.design_id_length));
    }
    assert(uncertain_plan_error == FaceInstallPlanError::kOk);
    g_fail_commit = true;
    assert(commit_published_face_metadata(
               &uncertain_session, newest, plan, verified, &commit) ==
           FaceInstallCommitError::kMetadataSessionFailed);
    assert(commit.session_error == NvsMetadataSessionError::kStoreFailed);
    assert(commit.store_error == MetadataStoreError::kCommitFailed);
    g_fail_commit = false;
    assert(uncertain_session.load_candidates(&persisted, &store_error) ==
           NvsMetadataSessionError::kOk);
    assert(persisted.records[0].generation == 8U);
    assert(persisted.records[0].active_slot == 1U);
    uncertain_session.end();


    // The coordinator joins staging, verification/publication and the NVS
    // commit. A successful install must publish first, then advance metadata.
    reset_fake();
    NvsMetadataSession coordinated_session;
    assert(coordinated_session.begin() == NvsMetadataSessionError::kOk);
    assert(seed_session_to_generation_7(coordinated_session, &store_error));
    FaceSlotPaths paths{};
    paths.target_slot = 1U;
    FakeStager fake_stager;
    FaceInstallCoordinator coordinator;
    FaceInstallCoordinatorResult coordinated = coordinator.begin(
        &fake_stager, &coordinated_session, paths, 1024U, newest, candidates);
    assert(coordinated.error == FaceInstallCoordinatorError::kOk);
    assert(coordinator.is_receiving());
    const uint8_t chunk[] = {0x57U, 0x46U, 0x53U};
    assert(coordinator.write_chunk(0U, chunk, sizeof(chunk)).error ==
           FaceInstallCoordinatorError::kOk);
    coordinated = coordinator.verify(verify_fake_package, nullptr);
    assert(coordinated.error == FaceInstallCoordinatorError::kOk);
    assert(coordinated.package_verified && !coordinated.package_published);
    assert(coordinator.is_verified() && fake_stager.verified);
    assert(!fake_stager.published);
    MetadataCandidateSet before_apply{};
    assert(coordinated_session.load_candidates(&before_apply, &store_error) ==
           NvsMetadataSessionError::kOk);
    assert(before_apply.records[0].generation == 7U);
    coordinated = coordinator.apply();
    assert(coordinated.error == FaceInstallCoordinatorError::kOk);
    assert(coordinated.package_verified && coordinated.package_published);
    assert(fake_stager.published && !coordinator.is_verified());
    assert(coordinated.commit.committed_metadata.generation == 8U);
    assert(coordinated.commit.committed_metadata.active_slot == 1U);
    coordinated_session.end();

    // The coordinator must reject a path targeting the protected active slot
    // before it opens the staging writer.
    reset_fake();
    NvsMetadataSession mismatch_session;
    assert(mismatch_session.begin() == NvsMetadataSessionError::kOk);
    assert(seed_session_to_generation_7(mismatch_session, &store_error));
    paths.target_slot = 0U;
    FakeStager mismatch_stager;
    FaceInstallCoordinator mismatch_coordinator;
    coordinated = mismatch_coordinator.begin(
        &mismatch_stager, &mismatch_session, paths, 1024U, newest, candidates);
    assert(coordinated.error ==
           FaceInstallCoordinatorError::kTargetSlotMismatch);
    assert(!mismatch_stager.receiving);
    mismatch_session.end();

    // A package rejected by the verifier must never be published or activated.
    reset_fake();
    NvsMetadataSession rejected_session;
    assert(rejected_session.begin() == NvsMetadataSessionError::kOk);
    assert(seed_session_to_generation_7(rejected_session, &store_error));
    paths.target_slot = 1U;
    FakeStager rejected_stager;
    FaceInstallCoordinator rejected_coordinator;
    coordinated = rejected_coordinator.begin(
        &rejected_stager, &rejected_session, paths, 1024U, newest, candidates);
    assert(coordinated.error == FaceInstallCoordinatorError::kOk);
    coordinated = rejected_coordinator.finish(reject_fake_package, nullptr);
    assert(coordinated.error == FaceInstallCoordinatorError::kStagerFailed);
    assert(coordinated.stager_error == FacePackageStagerError::kVerifyFailed);
    assert(!coordinated.package_published && !rejected_stager.published);
    MetadataCandidateSet unchanged{};
    assert(rejected_session.load_candidates(&unchanged, &store_error) ==
           NvsMetadataSessionError::kOk);
    assert(unchanged.records[0].generation == 7U);
    assert(unchanged.records[0].active_slot == 0U);
    rejected_session.end();

    // If metadata commit fails after publication, the coordinator must report
    // that the package is already published and must not abort/delete it.
    reset_fake();
    NvsMetadataSession post_publish_session;
    assert(post_publish_session.begin() == NvsMetadataSessionError::kOk);
    assert(seed_session_to_generation_7(post_publish_session, &store_error));
    FakeStager post_publish_stager;
    FaceInstallCoordinator post_publish_coordinator;
    coordinated = post_publish_coordinator.begin(
        &post_publish_stager, &post_publish_session, paths, 1024U,
        newest, candidates);
    assert(coordinated.error == FaceInstallCoordinatorError::kOk);
    g_fail_commit = true;
    coordinated = post_publish_coordinator.finish(verify_fake_package, nullptr);
    assert(coordinated.error ==
           FaceInstallCoordinatorError::kMetadataCommitFailed);
    assert(coordinated.package_published && post_publish_stager.published);
    assert(!post_publish_stager.aborted);
    assert(coordinated.commit.store_error == MetadataStoreError::kCommitFailed);
    g_fail_commit = false;
    post_publish_session.end();

    std::puts("face_install_commit_test: PASS");
    return 0;
}
