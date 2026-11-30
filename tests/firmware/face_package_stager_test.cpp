#include "face_package_stager.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

struct TempDirectory {
    char path[64]{};
    TempDirectory() {
        std::strcpy(path, "/tmp/watch-face-stager-XXXXXX");
        assert(mkdtemp(path) != nullptr);
    }
    ~TempDirectory() {
        const std::string a = std::string(path) + "/A.wfs";
        const std::string b = std::string(path) + "/B.wfs";
        const std::string ap = std::string(path) + "/A.part";
        const std::string bp = std::string(path) + "/B.part";
        (void)unlink(a.c_str());
        (void)unlink(b.c_str());
        (void)unlink(ap.c_str());
        (void)unlink(bp.c_str());
        (void)rmdir(path);
    }
};

bool read_file_equals(const char* path, const char* expected) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::string actual((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    return actual == expected;
}

bool verify_expected(
    const watch::wfs::v1::PackageSource& source, void* context) {
    const char* expected = static_cast<const char*>(context);
    char buffer[64]{};
    if (source.length != std::strlen(expected) ||
        watch::wfs::v1::read_package_source(
            source, 0, reinterpret_cast<uint8_t*>(buffer), source.length) !=
            watch::wfs::v1::PackageSourceError::kOk) {
        return false;
    }
    return std::memcmp(buffer, expected, source.length) == 0;
}

bool reject_package(
    const watch::wfs::v1::PackageSource&, void*) {
    return false;
}

void test_path_resolution() {
    using namespace watch::storage;
    FaceSlotPaths paths{};
    assert(resolve_face_slot_paths("/wfs", false, 0, &paths) ==
           FaceSlotPathError::kOk);
    assert(paths.target_slot == 0);
    assert(std::strcmp(paths.inactive_path, "/wfs/A.wfs") == 0);
    assert(std::strcmp(paths.staging_path, "/wfs/A.part") == 0);
    assert(paths.active_path[0] == '\0');

    assert(resolve_face_slot_paths("/wfs", true, 0, &paths) ==
           FaceSlotPathError::kOk);
    assert(paths.target_slot == 1);
    assert(std::strcmp(paths.active_path, "/wfs/A.wfs") == 0);
    assert(std::strcmp(paths.inactive_path, "/wfs/B.wfs") == 0);
    assert(std::strcmp(paths.staging_path, "/wfs/B.part") == 0);

    assert(resolve_face_slot_paths("/wfs", true, 1, &paths) ==
           FaceSlotPathError::kOk);
    assert(paths.target_slot == 0);
    assert(std::strcmp(paths.active_path, "/wfs/B.wfs") == 0);

    assert(resolve_face_slot_paths("wfs", false, 0, &paths) ==
           FaceSlotPathError::kInvalidMountPath);
    assert(resolve_face_slot_paths("/wfs/../other", false, 0, &paths) ==
           FaceSlotPathError::kInvalidMountPath);
    assert(resolve_face_slot_paths("/wfs//nested", false, 0, &paths) ==
           FaceSlotPathError::kInvalidMountPath);
    assert(resolve_face_slot_paths("/wfs", true, 2, &paths) ==
           FaceSlotPathError::kInvalidActiveSlot);
    assert(resolve_face_slot_paths("/wfs", false, 0, nullptr) ==
           FaceSlotPathError::kNullArgument);
}

void test_stale_staging_recovery_preserves_published_slots() {
    using namespace watch::storage;
    TempDirectory temp;
    const std::string a = std::string(temp.path) + "/A.wfs";
    const std::string b = std::string(temp.path) + "/B.wfs";
    const std::string ap = std::string(temp.path) + "/A.part";
    const std::string bp = std::string(temp.path) + "/B.part";
    { std::ofstream file(a); file << "active-A"; }
    { std::ofstream file(b); file << "published-B"; }
    { std::ofstream file(ap); file << "interrupted-A"; }
    { std::ofstream file(bp); file << "interrupted-B"; }

    assert(recover_stale_face_staging_files(temp.path) ==
           FaceStagingRecoveryError::kOk);
    assert(access(ap.c_str(), F_OK) != 0);
    assert(access(bp.c_str(), F_OK) != 0);
    assert(read_file_equals(a.c_str(), "active-A"));
    assert(read_file_equals(b.c_str(), "published-B"));

    // Repeated recovery is idempotent, including when no .part files remain.
    assert(recover_stale_face_staging_files(temp.path) ==
           FaceStagingRecoveryError::kOk);
    assert(recover_stale_face_staging_files("relative") ==
           FaceStagingRecoveryError::kInvalidMountPath);
}

void test_forged_slot_paths_are_rejected() {
    using namespace watch::storage;
    TempDirectory temp;
    FaceSlotPaths paths{};
    assert(resolve_face_slot_paths(temp.path, true, 0, &paths) ==
           FaceSlotPathError::kOk);

    // A caller must not be able to redirect a slot-B transaction into A.wfs
    // by editing the public path structure after resolution.
    paths.inactive_path[std::strlen(paths.inactive_path) - 5U] = 'A';
    FacePackageStager stager;
    assert(stager.begin(paths, 8U) == FacePackageStagerError::kNullArgument);
    assert(access((std::string(temp.path) + "/A.part").c_str(), F_OK) != 0);
    assert(access((std::string(temp.path) + "/B.part").c_str(), F_OK) != 0);
}

void test_successful_staging_and_publish() {
    using namespace watch::storage;
    TempDirectory temp;
    FaceSlotPaths paths{};
    assert(resolve_face_slot_paths(temp.path, true, 1, &paths) ==
           FaceSlotPathError::kOk);

    // Existing active face is independent of the target slot.
    const std::string active = std::string(temp.path) + "/B.wfs";
    { std::ofstream file(active); file << "old-active"; }

    FacePackageStager stager;
    const char payload[] = "verified-package-bytes";
    assert(stager.begin(paths, sizeof(payload) - 1U) == FacePackageStagerError::kOk);
    assert(stager.is_receiving());
    assert(stager.write_chunk(0, reinterpret_cast<const uint8_t*>(payload), 7) ==
           FacePackageStagerError::kOk);
    assert(stager.write_chunk(7, reinterpret_cast<const uint8_t*>(payload + 7),
                              sizeof(payload) - 1U - 7U) ==
           FacePackageStagerError::kOk);
    assert(stager.verify_and_publish(verify_expected,
                                     const_cast<char*>(payload)) ==
           FacePackageStagerError::kOk);
    assert(!stager.is_receiving());
    assert(read_file_equals(paths.inactive_path, payload));
    assert(read_file_equals(active.c_str(), "old-active"));
    assert(access(paths.staging_path, F_OK) != 0);
}

void test_incomplete_transfer_does_not_publish() {
    using namespace watch::storage;
    TempDirectory temp;
    FaceSlotPaths paths{};
    assert(resolve_face_slot_paths(temp.path, true, 1, &paths) ==
           FaceSlotPathError::kOk);
    const std::string active = std::string(temp.path) + "/B.wfs";
    { std::ofstream file(active); file << "keep-me"; }

    FacePackageStager stager;
    const char payload[] = "incomplete";
    assert(stager.begin(paths, sizeof(payload) - 1U) == FacePackageStagerError::kOk);
    assert(stager.write_chunk(0, reinterpret_cast<const uint8_t*>(payload), 3) ==
           FacePackageStagerError::kOk);
    assert(stager.verify_and_publish(verify_expected,
                                     const_cast<char*>(payload)) ==
           FacePackageStagerError::kFinalizeFailed);
    assert(read_file_equals(active.c_str(), "keep-me"));
    assert(access(paths.inactive_path, F_OK) != 0);
    assert(access(paths.staging_path, F_OK) != 0);
}

void test_verification_failure_does_not_publish() {
    using namespace watch::storage;
    TempDirectory temp;
    FaceSlotPaths paths{};
    assert(resolve_face_slot_paths(temp.path, true, 1, &paths) ==
           FaceSlotPathError::kOk);
    const std::string active = std::string(temp.path) + "/B.wfs";
    { std::ofstream file(active); file << "keep-active"; }
    { std::ofstream file(paths.inactive_path); file << "old-inactive"; }

    FacePackageStager stager;
    const char payload[] = "bad-package";
    assert(stager.begin(paths, sizeof(payload) - 1U) == FacePackageStagerError::kOk);
    assert(stager.write_chunk(0, reinterpret_cast<const uint8_t*>(payload),
                              sizeof(payload) - 1U) ==
           FacePackageStagerError::kOk);
    assert(stager.verify_and_publish(reject_package, nullptr) ==
           FacePackageStagerError::kVerifyFailed);
    assert(read_file_equals(active.c_str(), "keep-active"));
    assert(read_file_equals(paths.inactive_path, "old-inactive"));
    assert(access(paths.staging_path, F_OK) != 0);
}

void test_abort_removes_only_staging_file() {
    using namespace watch::storage;
    TempDirectory temp;
    FaceSlotPaths paths{};
    assert(resolve_face_slot_paths(temp.path, true, 1, &paths) ==
           FaceSlotPathError::kOk);
    const std::string active = std::string(temp.path) + "/B.wfs";
    { std::ofstream file(active); file << "active"; }

    FacePackageStager stager;
    const char payload[] = "partial";
    assert(stager.begin(paths, 100) == FacePackageStagerError::kOk);
    assert(stager.write_chunk(0, reinterpret_cast<const uint8_t*>(payload), 4) ==
           FacePackageStagerError::kOk);
    stager.abort();
    assert(!stager.is_receiving());
    assert(access(paths.staging_path, F_OK) != 0);
    assert(read_file_equals(active.c_str(), "active"));
}

}  // namespace

int main() {
    test_path_resolution();
    test_forged_slot_paths_are_rejected();
    test_stale_staging_recovery_preserves_published_slots();
    test_successful_staging_and_publish();
    test_incomplete_transfer_does_not_publish();
    test_verification_failure_does_not_publish();
    test_abort_removes_only_staging_file();
    std::puts("face_package_stager_test: PASS");
    return 0;
}
