#pragma once
#include <ananarchiver/libarchive_writer.h>
#include <archive.h>

namespace ananarchiver::writer_detail {

int configureWriter(archive* handle, CompressionFormat format, CompressionMethod method, int level);
std::vector<ArchiveCapabilities> creationCapabilities();
Result<void> checkRequest(const CompressionRequest& request,
                          const std::vector<ArchiveCapabilities>& capabilities);

} // namespace ananarchiver::writer_detail
