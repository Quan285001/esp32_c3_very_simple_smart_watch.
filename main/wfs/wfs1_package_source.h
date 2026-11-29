#pragma once

#include <cstddef>
#include <cstdint>

namespace watch::wfs::v1 {

// A source can be a staging file, a memory buffer (host tests), or another
// random-access store. read_at must fill the entire requested range or fail;
// partial reads must be handled inside the adapter. Backing bytes must remain
// immutable for the entire verification and while any returned view is used;
// the caller must exclude concurrent writers (this interface does not lock).
using PackageReadAtFunction = bool (*)(
    void* context,
    uint64_t offset,
    uint8_t* destination,
    size_t length);

struct PackageSource {
    uint64_t length = 0;
    PackageReadAtFunction read_at = nullptr;
    void* context = nullptr;
};

enum class PackageRangeHashError : uint8_t {
    kOk = 0,
    kInvalidRange,
    kScratchTooSmall,
    kReadFailure,
    kHashFailure,
};

// Hashes a source range incrementally using caller-owned scratch memory.
// The callback must not allocate or retain the scratch buffer.
using PackageSha256RangeFunction = PackageRangeHashError (*)(

    const PackageSource& source,
    uint64_t offset,
    size_t length,
    uint8_t digest[32],
    uint8_t* scratch,
    size_t scratch_capacity,
    void* context);

enum class PackageSourceError : uint8_t {
    kOk = 0,
    kReadUnavailable,
    kNullDestination,
    kOutOfRange,
    kReadFailure,
};

// Bounds-checks before invoking the source callback. A zero-length read is
// successful and does not call read_at. No memory is allocated.
PackageSourceError read_package_source(
    const PackageSource& source,
    uint64_t offset,
    uint8_t* destination,
    size_t length);

const char* package_source_error_name(PackageSourceError error);

}  // namespace watch::wfs::v1
