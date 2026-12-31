#pragma once
#include <ananarchiver/libarchive_reader.h>
#include <archive.h>
#include <archive_entry.h>

namespace ananarchiver::reader_detail {

ArchiveFormat detectedFormat(archive* handle);
Result<ArchiveEntry> entryMetadata(archive_entry* entry, ArchiveReadLimits limits,
                                   const std::filesystem::path& path);

} // namespace ananarchiver::reader_detail
