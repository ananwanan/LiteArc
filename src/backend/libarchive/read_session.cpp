#include "read_session.h"
#include <cerrno>
#include <cstdio>
#include <limits>
#include <system_error>
#include <utility>

namespace ananarchiver::reader_detail {

ArchiveError makeError(ArchiveErrorCode code, std::string message,
                       const std::filesystem::path& path) {
    return {code, std::move(message), {}, path};
}

namespace {
la_ssize_t readInput(archive* handle, void* clientData, const void** buffer) {
    auto& input = *static_cast<InputStream*>(clientData);
    if (input.cancellation.stop_requested()) {
        archive_set_error(handle, ECANCELED, "Archive operation cancelled");
        return -1;
    }
    if (input.deadline && std::chrono::steady_clock::now() >= *input.deadline) {
        archive_set_error(handle, ETIMEDOUT, "Archive operation exceeded the time limit");
        return -1;
    }
    input.file.read(input.buffer.data(), static_cast<std::streamsize>(input.buffer.size()));
    if (input.file.bad() || (input.file.fail() && !input.file.eof())) {
        archive_set_error(handle, EIO, "Could not read archive input");
        return -1;
    }
    *buffer = input.buffer.data();
    return static_cast<la_ssize_t>(input.file.gcount());
}

la_int64_t seekInput(archive* handle, void* clientData, la_int64_t offset, int whence) {
    auto& input = *static_cast<InputStream*>(clientData);
    if (input.cancellation.stop_requested()) {
        archive_set_error(handle, ECANCELED, "Archive operation cancelled");
        return ARCHIVE_FATAL;
    }
    if (input.deadline && std::chrono::steady_clock::now() >= *input.deadline) {
        archive_set_error(handle, ETIMEDOUT, "Archive operation exceeded the time limit");
        return ARCHIVE_FATAL;
    }
    input.file.clear();
    la_int64_t base = 0;
    if (whence == SEEK_CUR) {
        const auto position = input.file.tellg();
        if (position == std::streampos{-1}) {
            archive_set_error(handle, EIO, "Could not locate archive input position");
            return ARCHIVE_FATAL;
        }
        base = static_cast<la_int64_t>(position);
    } else if (whence == SEEK_END) {
        base = input.fileSize;
    } else if (whence != SEEK_SET) {
        archive_set_error(handle, EINVAL, "Unsupported archive seek mode");
        return ARCHIVE_FATAL;
    }
    // Check the arithmetic and file bounds before seeking. This also prevents
    // metadata skipping from concealing a payload truncated before enumeration.
    if (base < 0 || base > input.fileSize || offset < -base ||
        (offset > 0 && offset > input.fileSize - base)) {
        archive_set_error(handle, EIO, "Archive seek points outside the input file");
        return ARCHIVE_FATAL;
    }
    const auto target = base + offset;
    input.file.seekg(static_cast<std::streamoff>(target), std::ios::beg);
    if (!input.file) {
        archive_set_error(handle, EIO, "Could not seek archive input");
        return ARCHIVE_FATAL;
    }
    return target;
}

la_int64_t skipInput(archive* handle, void* clientData, la_int64_t requested) {
    if (requested <= 0) {
        return 0;
    }
    auto& input = *static_cast<InputStream*>(clientData);
    const auto current = seekInput(handle, clientData, 0, SEEK_CUR);
    if (current < 0) {
        return -1;
    }
    const auto available = input.fileSize - current;
    const auto skip = requested < available ? requested : available;
    return seekInput(handle, clientData, skip, SEEK_CUR) < 0 ? -1 : skip;
}

} // namespace

ArchiveError backendError(archive* handle, int status, const std::filesystem::path& path,
                          CancellationToken cancellation, std::string_view password) {
    if (cancellation.stop_requested() || archive_errno(handle) == ECANCELED) {
        return makeError(ArchiveErrorCode::Cancelled, "Archive operation cancelled", path);
    }
    ArchiveErrorCode code = status == ARCHIVE_WARN ? ArchiveErrorCode::BackendWarning
                                                   : ArchiveErrorCode::CorruptedArchive;
    const int backendErrno = archive_errno(handle);
    if (backendErrno == EIO) {
        code = ArchiveErrorCode::IoError;
    } else if (backendErrno == ENOMEM || backendErrno == ETIMEDOUT) {
        code = ArchiveErrorCode::ResourceLimitExceeded;
    } else if (backendErrno == EACCES || backendErrno == EPERM) {
        code = ArchiveErrorCode::PermissionDenied;
    }
    std::string detail = archive_error_string(handle) == nullptr
                             ? std::string{}
                             : std::string{archive_error_string(handle)};
    // libarchive has no typed password/codec errors; isolate its diagnostic
    // mapping here so the application never parses backend messages.
    if (detail.find("bad CRC") != std::string::npos ||
        detail.find("bad Authentication code") != std::string::npos) {
        code = ArchiveErrorCode::CorruptedArchive;
    } else if (detail.find("Passphrase") != std::string::npos ||
               detail.find("passphrase") != std::string::npos ||
               detail.find("password") != std::string::npos) {
        code =
            password.empty() ? ArchiveErrorCode::PasswordRequired : ArchiveErrorCode::WrongPassword;
    } else if (detail.find("Unrecognized archive format") != std::string::npos) {
        code = ArchiveErrorCode::InvalidArchive;
    } else if (detail.find("Unsupported") != std::string::npos ||
               detail.find("unsupported") != std::string::npos) {
        code = ArchiveErrorCode::UnsupportedCompression;
    }
    if (!password.empty()) {
        for (auto position = detail.find(password); position != std::string::npos;
             position = detail.find(password, position + 10)) {
            detail.replace(position, password.size(), "[redacted]");
        }
    }
    return {code,
            status == ARCHIVE_WARN ? (code == ArchiveErrorCode::CorruptedArchive
                                          ? "Archive data integrity check failed"
                                          : "Archive metadata warning")
                                   : "Could not read archive",
            std::move(detail), path};
}

ArchiveError sessionError(ReadSession& session, int status, const std::filesystem::path& path,
                          CancellationToken cancellation) {
    if (cancellation.stop_requested()) {
        return makeError(ArchiveErrorCode::Cancelled, "Archive operation cancelled", path);
    }
    if (session.input.deadline && std::chrono::steady_clock::now() >= *session.input.deadline) {
        return makeError(ArchiveErrorCode::ResourceLimitExceeded,
                         "Archive operation exceeded the time limit", path);
    }
    return backendError(session.handle.get(), status, path, cancellation, session.password);
}

Result<void> finishSession(ReadSession& session, const std::filesystem::path& path,
                           CancellationToken cancellation) {
    const int status = archive_read_close(session.handle.get());
    if (status != ARCHIVE_OK) {
        return std::unexpected(sessionError(session, status, path, cancellation));
    }
    return {};
}

Result<void> startSession(ReadSession& session, const std::filesystem::path& path,
                          CancellationToken cancellation, std::string_view password,
                          std::optional<std::chrono::steady_clock::time_point> deadline) {
    if (cancellation.stop_requested()) {
        return std::unexpected(
            makeError(ArchiveErrorCode::Cancelled, "Archive operation cancelled", path));
    }
    std::error_code statusError;
    const auto status = std::filesystem::status(path, statusError);
    if (statusError) {
        const auto code =
            statusError == std::errc::no_such_file_or_directory
                ? ArchiveErrorCode::FileNotFound
                : (statusError == std::errc::permission_denied ? ArchiveErrorCode::PermissionDenied
                                                               : ArchiveErrorCode::IoError);
        return std::unexpected(
            ArchiveError{code, "Could not access archive file", statusError.message(), path});
    }
    if (!std::filesystem::exists(status)) {
        return std::unexpected(
            makeError(ArchiveErrorCode::FileNotFound, "Archive file does not exist", path));
    }
    if (!std::filesystem::is_regular_file(status)) {
        return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                         "Archive input must be a regular file", path));
    }
    const auto fileSize = std::filesystem::file_size(path, statusError);
    if (statusError) {
        return std::unexpected(ArchiveError{ArchiveErrorCode::IoError,
                                            "Could not determine archive size",
                                            statusError.message(), path});
    }
    if (fileSize > static_cast<std::uintmax_t>((std::numeric_limits<la_int64_t>::max)())) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Archive exceeds the supported file size", path));
    }
    session.input.fileSize = static_cast<la_int64_t>(fileSize);
    session.input.cancellation = cancellation;
    session.input.deadline = deadline;
    session.password = password;
    errno = 0;
    session.input.file.open(path, std::ios::binary);
    if (!session.input.file.is_open()) {
        const int openError = errno;
        return std::unexpected(makeError(openError == EACCES || openError == EPERM
                                             ? ArchiveErrorCode::PermissionDenied
                                             : ArchiveErrorCode::IoError,
                                         "Could not open archive input", path));
    }
    if (!session.handle) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Could not allocate archive reader", path));
    }
    if (!session.password.empty()) {
        const int supplied =
            archive_read_add_passphrase(session.handle.get(), session.password.c_str());
        if (supplied != ARCHIVE_OK) {
            return std::unexpected(sessionError(session, supplied, path, cancellation));
        }
    }
    using Configure = int (*)(archive*);
    // Register only filters implemented internally or backed by the project's
    // bundled codecs. support_filter_all also enables unpinned LRZIP/GRZIP/LZOP
    // subprocess helpers, which must not become implicit runtime dependencies.
    for (const Configure configure :
         {archive_read_support_filter_none, archive_read_support_filter_gzip,
          archive_read_support_filter_bzip2, archive_read_support_filter_compress,
          archive_read_support_filter_lzma, archive_read_support_filter_xz,
          archive_read_support_filter_lzip, archive_read_support_filter_zstd,
          archive_read_support_filter_lz4, archive_read_support_filter_uu,
          archive_read_support_filter_rpm, archive_read_support_format_all,
          archive_read_support_format_raw}) {
        const int result = configure(session.handle.get());
        if (result != ARCHIVE_OK) {
            return std::unexpected(sessionError(session, result, path, cancellation));
        }
    }
    const int seekConfigured = archive_read_set_seek_callback(session.handle.get(), seekInput);
    if (seekConfigured != ARCHIVE_OK) {
        return std::unexpected(sessionError(session, seekConfigured, path, cancellation));
    }
    const int result = archive_read_open2(session.handle.get(), &session.input, nullptr, readInput,
                                          skipInput, nullptr);
    if (result != ARCHIVE_OK) {
        return std::unexpected(sessionError(session, result, path, cancellation));
    }
    return {};
}

} // namespace ananarchiver::reader_detail
