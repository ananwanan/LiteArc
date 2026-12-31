#pragma once
#include "../../core/filesystem/compression_io.h"
#include "write_operation.h"

namespace ananarchiver::writer_detail {

struct InputEntry {
    std::filesystem::path source;
    std::string name;
    detail::CompressionPathInfo info;
};
struct InputIndex {
    std::vector<InputEntry> entries;
    std::uint64_t bytes = 0;
};

Result<std::filesystem::path> destinationPath(const std::filesystem::path& requested);
Result<InputIndex> scanInputs(Operation& operation, const std::filesystem::path& destination);

} // namespace ananarchiver::writer_detail
