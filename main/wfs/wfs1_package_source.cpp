#include "wfs1_package_source.h"

namespace watch::wfs::v1 {

PackageSourceError read_package_source(
    const PackageSource& source,
    uint64_t offset,
    uint8_t* destination,
    size_t length) {
    if (length != 0 && destination == nullptr) {
        return PackageSourceError::kNullDestination;
    }
    if (offset > source.length ||
        static_cast<uint64_t>(length) > source.length - offset) {
        return PackageSourceError::kOutOfRange;
    }
    if (length == 0) return PackageSourceError::kOk;
    if (source.read_at == nullptr) {
        return PackageSourceError::kReadUnavailable;
    }
    return source.read_at(source.context, offset, destination, length)
               ? PackageSourceError::kOk
               : PackageSourceError::kReadFailure;
}

const char* package_source_error_name(PackageSourceError error) {
    switch (error) {
        case PackageSourceError::kOk: return "ok";
        case PackageSourceError::kReadUnavailable: return "read_unavailable";
        case PackageSourceError::kNullDestination: return "null_destination";
        case PackageSourceError::kOutOfRange: return "out_of_range";
        case PackageSourceError::kReadFailure: return "read_failure";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
