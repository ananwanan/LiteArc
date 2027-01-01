#pragma once

#include "ananarchiver/extraction.h"

namespace ananarchiver {

struct ArchiveSourceVersion {
    std::uint64_t device{}, file{}, size{};
    std::chrono::system_clock::time_point modified;
};

// Explicit selection only: an empty selection never means delete everything.
struct DeleteRequest {
    std::vector<std::uint64_t> selectedIndices;
    std::vector<std::string> selectedDirectoryPaths;
    ExtractionLimits limits;
    // Browser selections belong to the file that was indexed, not merely its name.
    std::optional<ArchiveSourceVersion> expectedSource;
};

// One entry ordinal or one directory path (including implicit directories).
// newName is a single basename; moving entries between directories is separate.
struct RenameRequest {
    std::optional<std::uint64_t> selectedIndex;
    std::optional<std::string> selectedDirectoryPath;
    std::string newName;
    ExtractionLimits limits;
    std::optional<ArchiveSourceVersion> expectedSource;
};

} // namespace ananarchiver
