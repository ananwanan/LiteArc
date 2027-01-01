#pragma once
#include <ananarchiver/libarchive_reader.h>
#include <archive.h>

namespace ananarchiver::reader_detail {
bool canRewriteArchive(archive* handle);
Result<void> processArchive(const std::filesystem::path& path, ArchiveReadLimits readLimits,
                            std::string_view password, const DeleteRequest* deletion,
                            const RenameRequest* rename, const ExtractionLimits& limits,
                            const ProgressCallback& callback, CancellationToken cancellation);
} // namespace ananarchiver::reader_detail
