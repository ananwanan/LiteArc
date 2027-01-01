#include "entry_metadata.h"
#include "read_session.h"
#include <ananarchiver/unicode.h>

namespace ananarchiver::reader_detail {

ArchiveFormat detectedFormat(archive* handle) {
    switch (archive_format(handle) & ARCHIVE_FORMAT_BASE_MASK) {
    case ARCHIVE_FORMAT_ZIP:
        return ArchiveFormat::Zip;
    case ARCHIVE_FORMAT_7ZIP:
        return ArchiveFormat::SevenZip;
    case ARCHIVE_FORMAT_RAR:
        return ArchiveFormat::Rar;
    case ARCHIVE_FORMAT_RAR_V5:
        return ArchiveFormat::Rar5;
    case ARCHIVE_FORMAT_TAR:
        return ArchiveFormat::Tar;
    case ARCHIVE_FORMAT_CAB:
        return ArchiveFormat::Cab;
    case ARCHIVE_FORMAT_CPIO:
        return ArchiveFormat::Cpio;
    case ARCHIVE_FORMAT_AR:
        return ArchiveFormat::Ar;
    case ARCHIVE_FORMAT_ISO9660:
        return ArchiveFormat::Iso9660;
    case ARCHIVE_FORMAT_LHA:
        return ArchiveFormat::Lha;
    case ARCHIVE_FORMAT_XAR:
        return ArchiveFormat::Xar;
    case ARCHIVE_FORMAT_RAW:
        switch (archive_filter_code(handle, 0)) {
        case ARCHIVE_FILTER_GZIP:
            return ArchiveFormat::Gzip;
        case ARCHIVE_FILTER_BZIP2:
            return ArchiveFormat::Bzip2;
        case ARCHIVE_FILTER_XZ:
            return ArchiveFormat::Xz;
        case ARCHIVE_FILTER_ZSTD:
            return ArchiveFormat::Zstd;
        case ARCHIVE_FILTER_LZ4:
            return ArchiveFormat::Lz4;
        case ARCHIVE_FILTER_NONE:
            return ArchiveFormat::Unknown;
        default:
            return ArchiveFormat::Other;
        }
    case ARCHIVE_FORMAT_EMPTY:
    case 0:
        return ArchiveFormat::Unknown;
    default:
        return ArchiveFormat::Other;
    }
}

namespace {
Result<std::string> entryPath(archive_entry* entry, std::size_t maxPathBytes,
                              const std::filesystem::path& archivePath) {
    const char* pathname = archive_entry_pathname_utf8(entry);
    if (pathname == nullptr) {
        pathname = archive_entry_pathname(entry);
    }
    if (pathname == nullptr) {
        return std::unexpected(makeError(ArchiveErrorCode::InvalidPathEncoding,
                                         "Archive entry has no UTF-8 pathname", archivePath));
    }
    // Bound our scan and allocation independently of backend-owned metadata.
    std::size_t length = 0;
    while (length <= maxPathBytes && pathname[length] != '\0') {
        ++length;
    }
    if (length > maxPathBytes) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Archive entry pathname exceeds the limit", archivePath));
    }
    const std::string_view path{pathname, length};
    if (!isValidUtf8(path)) {
        return std::unexpected(makeError(ArchiveErrorCode::InvalidPathEncoding,
                                         "Archive entry pathname is not valid UTF-8", archivePath));
    }
    return std::string{path};
}

} // namespace

Result<ArchiveEntry> entryMetadata(archive_entry* entry, ArchiveReadLimits limits,
                                   const std::filesystem::path& path) {
    auto name = entryPath(entry, limits.maxPathBytes, path);
    if (!name) {
        return std::unexpected(std::move(name.error()));
    }
    ArchiveEntry result;
    result.path = std::move(*name);
    result.encrypted = archive_entry_is_encrypted(entry) > 0;
    const auto size = archive_entry_size(entry);
    result.sizeKnown = archive_entry_size_is_set(entry) != 0;
    if (result.sizeKnown && size < 0) {
        return std::unexpected(makeError(ArchiveErrorCode::CorruptedArchive,
                                         "Archive entry has a negative size", path));
    }
    result.size = size > 0 ? static_cast<std::uint64_t>(size) : 0;
    if (archive_entry_hardlink(entry) != nullptr) {
        result.type = EntryType::Hardlink;
    } else {
        switch (archive_entry_filetype(entry)) {
        case AE_IFREG:
            result.type = EntryType::RegularFile;
            break;
        case AE_IFDIR:
            result.type = EntryType::Directory;
            break;
        case AE_IFLNK:
            result.type = EntryType::Symlink;
            break;
        default:
            result.type = EntryType::Other;
            break;
        }
    }
    // libarchive does not expose a reliable per-entry compressed size.
    if (archive_entry_mtime_is_set(entry)) {
        using Clock = std::chrono::system_clock;
        using Seconds = std::chrono::seconds;
        const auto seconds = archive_entry_mtime(entry);
        const auto nanos = archive_entry_mtime_nsec(entry);
        const auto minimum = std::chrono::duration_cast<Seconds>(Clock::duration::min()).count();
        const auto maximum = std::chrono::duration_cast<Seconds>(Clock::duration::max()).count();
        if (seconds > minimum && seconds < maximum && nanos >= 0 && nanos < 1'000'000'000) {
            result.modified = Clock::time_point{
                std::chrono::duration_cast<Clock::duration>(Seconds{seconds}) +
                std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds{nanos})};
        }
    }
    return result;
}

} // namespace ananarchiver::reader_detail
