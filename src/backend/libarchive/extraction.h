#pragma once
#include <ananarchiver/libarchive_reader.h>
#include <string_view>

namespace ananarchiver::reader_detail {

Result<void> extractArchive(const std::filesystem::path& path, ArchiveReadLimits readLimits,
                            std::string_view password, const ExtractionRequest& request,
                            const ProgressCallback& callback, CancellationToken cancellation);

} // namespace ananarchiver::reader_detail
