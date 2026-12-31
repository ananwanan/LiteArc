#include "write_capabilities.h"
#include "write_handles.h"
#include "write_operation.h"
#include <algorithm>
#include <array>

namespace ananarchiver::writer_detail {

// Returning WARN from add_filter means libarchive selected an external
// executable. Require OK throughout: codecs must come from the pinned build.
int configureWriter(archive* handle, CompressionFormat format, CompressionMethod method,
                    int level) {
    int status = ARCHIVE_FAILED;
    const char* formatModule = nullptr;
    const char* compression = nullptr;
    const char* filterModule = nullptr;
    switch (format) {
    case CompressionFormat::Zip:
        status = archive_write_set_format_zip(handle);
        formatModule = "zip";
        compression = method == CompressionMethod::Store ? "store" : "deflate";
        break;
    case CompressionFormat::SevenZip:
        status = archive_write_set_format_7zip(handle);
        formatModule = "7zip";
        compression = method == CompressionMethod::Store ? "copy" : "lzma2";
        break;
    case CompressionFormat::Tar:
    case CompressionFormat::TarGzip:
    case CompressionFormat::TarBzip2:
    case CompressionFormat::TarXz:
    case CompressionFormat::TarZstd:
    case CompressionFormat::TarLz4:
        status = archive_write_set_format_pax_restricted(handle);
        break;
    }
    if (status != ARCHIVE_OK)
        return status;
    if (formatModule != nullptr) {
        status = archive_write_set_format_option(handle, formatModule, "compression", compression);
        if (status != ARCHIVE_OK)
            return status;
        if (method != CompressionMethod::Store) {
            const auto value = std::to_string(level);
            status = archive_write_set_format_option(handle, formatModule, "compression-level",
                                                     value.c_str());
            if (status != ARCHIVE_OK)
                return status;
        }
        if (format == CompressionFormat::Zip) {
            status = archive_write_set_format_option(handle, "zip", "hdrcharset", "UTF-8");
            if (status != ARCHIVE_OK)
                return status;
        }
    }
    switch (format) {
    case CompressionFormat::TarGzip:
        status = archive_write_add_filter_gzip(handle);
        filterModule = "gzip";
        break;
    case CompressionFormat::TarBzip2:
        status = archive_write_add_filter_bzip2(handle);
        filterModule = "bzip2";
        break;
    case CompressionFormat::TarXz:
        status = archive_write_add_filter_xz(handle);
        filterModule = "xz";
        break;
    case CompressionFormat::TarZstd:
        status = archive_write_add_filter_zstd(handle);
        filterModule = "zstd";
        break;
    case CompressionFormat::TarLz4:
        status = archive_write_add_filter_lz4(handle);
        filterModule = "lz4";
        break;
    default:
        status = archive_write_add_filter_none(handle);
        break;
    }
    if (status != ARCHIVE_OK)
        return status;
    if (filterModule != nullptr) {
        const auto value = std::to_string(level);
        status = archive_write_set_filter_option(handle, filterModule, "compression-level",
                                                 value.c_str());
        if (status != ARCHIVE_OK)
            return status;
    }
    status = archive_write_set_bytes_per_block(handle, 0);
    if (status != ARCHIVE_OK)
        return status;
    return archive_write_set_bytes_in_last_block(handle, 1);
}

namespace {
bool probe(CompressionFormat format, CompressionMethod method, int level) {
    WriterHandle handle{archive_write_new()};
    return handle && configureWriter(handle.get(), format, method, level) == ARCHIVE_OK;
}

} // namespace

std::vector<ArchiveCapabilities> creationCapabilities() {
    struct Candidate {
        CompressionFormat format;
        const char* name;
        const char* extension;
        CompressionMethod method;
        const char* methodName;
        int minimum;
        int maximum;
        int initial;
    };
    // This adapter deliberately offers the conventional bounded positive
    // zstd level range. Backend option probes remove unsupported levels/codecs.
    // ZIP level zero changes its method to Store, so Deflate starts at one.
    constexpr std::array candidates{
        Candidate{CompressionFormat::Zip, "ZIP", "zip", CompressionMethod::Deflate, "Deflate", 1, 9,
                  6},
        Candidate{CompressionFormat::Zip, "ZIP", "zip", CompressionMethod::Store, "Store", 0, 0, 0},
        Candidate{CompressionFormat::SevenZip, "7z", "7z", CompressionMethod::Lzma2, "LZMA2", 0, 9,
                  6},
        Candidate{CompressionFormat::SevenZip, "7z", "7z", CompressionMethod::Store, "Store", 0, 0,
                  0},
        Candidate{CompressionFormat::Tar, "TAR", "tar", CompressionMethod::Store, "Store", 0, 0, 0},
        Candidate{CompressionFormat::TarGzip, "TAR.GZ", "tar.gz", CompressionMethod::Gzip, "Gzip",
                  0, 9, 6},
        Candidate{CompressionFormat::TarBzip2, "TAR.BZ2", "tar.bz2", CompressionMethod::Bzip2,
                  "Bzip2", 1, 9, 6},
        Candidate{CompressionFormat::TarXz, "TAR.XZ", "tar.xz", CompressionMethod::Xz, "XZ", 0, 9,
                  6},
        Candidate{CompressionFormat::TarZstd, "TAR.ZST", "tar.zst", CompressionMethod::Zstd,
                  "Zstandard", 1, 22, 3},
        Candidate{CompressionFormat::TarLz4, "TAR.LZ4", "tar.lz4", CompressionMethod::Lz4, "LZ4", 1,
                  9, 1}};
    std::vector<ArchiveCapabilities> result;
    for (const auto& candidate : candidates) {
        if (!probe(candidate.format, candidate.method, candidate.initial))
            continue;
        int minimum = candidate.initial;
        int maximum = candidate.initial;
        for (int level = candidate.initial - 1; level >= candidate.minimum; --level) {
            if (!probe(candidate.format, candidate.method, level))
                break;
            minimum = level;
        }
        for (int level = candidate.initial + 1; level <= candidate.maximum; ++level) {
            if (!probe(candidate.format, candidate.method, level))
                break;
            maximum = level;
        }
        auto found = std::find_if(result.begin(), result.end(), [&](const auto& value) {
            return value.format == candidate.format;
        });
        if (found == result.end()) {
            ArchiveCapabilities value;
            value.format = candidate.format;
            value.name = candidate.name;
            value.extension = candidate.extension;
            result.push_back(std::move(value));
            found = std::prev(result.end());
        }
        CompressionMethodCapabilities method;
        method.method = candidate.method;
        method.name = candidate.methodName;
        if (candidate.method != CompressionMethod::Store) {
            method.minLevel = minimum;
            method.maxLevel = maximum;
            method.defaultLevel = candidate.initial;
        }
        found->methods.push_back(std::move(method));
    }
    return result;
}

Result<void> checkRequest(const CompressionRequest& request,
                          const std::vector<ArchiveCapabilities>& capabilities) {
    if (request.password.has_value()) {
        return std::unexpected(error(ArchiveErrorCode::UnsupportedOperation,
                                     "Archive creation encryption is not supported",
                                     request.destination));
    }
    const auto format =
        std::find_if(capabilities.begin(), capabilities.end(),
                     [&](const auto& value) { return value.format == request.format; });
    if (format == capabilities.end()) {
        return std::unexpected(error(ArchiveErrorCode::UnsupportedFormat,
                                     "Archive creation format is not supported",
                                     request.destination));
    }
    const auto method =
        std::find_if(format->methods.begin(), format->methods.end(),
                     [&](const auto& value) { return value.method == request.method; });
    if (method == format->methods.end() ||
        (method->minLevel && request.level < *method->minLevel) ||
        (method->maxLevel && request.level > *method->maxLevel) ||
        (!method->minLevel && request.level != 0)) {
        return std::unexpected(error(ArchiveErrorCode::UnsupportedCompression,
                                     "Compression method or level is not supported",
                                     request.destination));
    }
    if (request.inputPaths.empty()) {
        return std::unexpected(error(ArchiveErrorCode::InvalidArchive,
                                     "At least one compression input is required",
                                     request.destination));
    }
    if (request.destination.empty()) {
        return std::unexpected(error(ArchiveErrorCode::UnsafePath, "Archive destination is empty",
                                     request.destination));
    }
    return {};
}

} // namespace ananarchiver::writer_detail
