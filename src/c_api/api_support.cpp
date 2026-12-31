#include "api_support.h"
#include <ananarchiver/unicode.h>

namespace ananarchiver::c_api {

[[noreturn]] void invalid(const char* message) {
    throw BoundaryFailure{AA_INVALID_ARGUMENT,
                          {ArchiveErrorCode::UnsupportedOperation, message, {}, {}}};
}

std::string_view textInput(aa_string text) {
    if (text.size > AA_MAX_STRING_BYTES || (text.size != 0 && !text.data))
        invalid("UTF-8 input is missing or exceeds the byte limit");
    const auto result = text.size == 0
                            ? std::string_view{}
                            : std::string_view(text.data, static_cast<size_t>(text.size));
    if (result.find('\0') != std::string_view::npos)
        invalid("Embedded NUL bytes are not supported");
    if (!isValidUtf8(result))
        throw BoundaryFailure{
            AA_INVALID_ARGUMENT,
            {ArchiveErrorCode::InvalidPathEncoding, "Input is not valid UTF-8", {}, {}}};
    return result;
}

std::filesystem::path pathInput(aa_string text) {
    const auto utf8 = textInput(text);
    if (utf8.empty())
        invalid("A nonempty UTF-8 path is required");
    return pathFromUtf8(utf8);
}

OverwritePolicy overwriteInput(uint32_t value) {
    switch (value) {
    case AA_OVERWRITE_ASK:
        return OverwritePolicy::Ask;
    case AA_OVERWRITE_REPLACE:
        return OverwritePolicy::Overwrite;
    case AA_OVERWRITE_SKIP:
        return OverwritePolicy::Skip;
    case AA_OVERWRITE_RENAME:
        return OverwritePolicy::Rename;
    case AA_OVERWRITE_IF_NEWER:
        return OverwritePolicy::OverwriteIfNewer;
    default:
        invalid("Unknown overwrite policy");
    }
}

LinkPolicy linkInput(uint32_t value) {
    switch (value) {
    case AA_LINK_SAFE:
        return LinkPolicy::Safe;
    case AA_LINK_PRESERVE:
        return LinkPolicy::Preserve;
    case AA_LINK_SKIP:
        return LinkPolicy::Skip;
    default:
        invalid("Unknown link policy");
    }
}

CompressionFormat formatInput(uint32_t value) {
    switch (value) {
    case AA_FORMAT_ZIP:
        return CompressionFormat::Zip;
    case AA_FORMAT_7Z:
        return CompressionFormat::SevenZip;
    case AA_FORMAT_TAR:
        return CompressionFormat::Tar;
    case AA_FORMAT_TAR_GZIP:
        return CompressionFormat::TarGzip;
    case AA_FORMAT_TAR_BZIP2:
        return CompressionFormat::TarBzip2;
    case AA_FORMAT_TAR_XZ:
        return CompressionFormat::TarXz;
    case AA_FORMAT_TAR_ZSTD:
        return CompressionFormat::TarZstd;
    case AA_FORMAT_TAR_LZ4:
        return CompressionFormat::TarLz4;
    default:
        invalid("Unknown compression format");
    }
}

CompressionMethod methodInput(uint32_t value) {
    switch (value) {
    case AA_METHOD_STORE:
        return CompressionMethod::Store;
    case AA_METHOD_DEFLATE:
        return CompressionMethod::Deflate;
    case AA_METHOD_LZMA2:
        return CompressionMethod::Lzma2;
    case AA_METHOD_GZIP:
        return CompressionMethod::Gzip;
    case AA_METHOD_BZIP2:
        return CompressionMethod::Bzip2;
    case AA_METHOD_XZ:
        return CompressionMethod::Xz;
    case AA_METHOD_ZSTD:
        return CompressionMethod::Zstd;
    case AA_METHOD_LZ4:
        return CompressionMethod::Lz4;
    default:
        invalid("Unknown compression method");
    }
}

aa_status submitted(aa_engine& engine, Result<application::TaskId> result, aa_task_id* task) {
    if (!result) {
        const auto status = result.error().code == ArchiveErrorCode::ResourceLimitExceeded
                                ? AA_RESOURCE_LIMIT
                                : AA_ARCHIVE_ERROR;
        throw BoundaryFailure{status, std::move(result.error())};
    }
    engine.track(*result);
    *task = *result;
    return AA_OK;
}

} // namespace ananarchiver::c_api
