#pragma once
#include <ananarchiver/libarchive_writer.h>
#include <chrono>
#include <system_error>
#include <utility>

namespace ananarchiver::writer_detail {

inline ArchiveError error(ArchiveErrorCode code, std::string message,
                          const std::filesystem::path& path = {}) {
    return {code, std::move(message), {}, path};
}

inline ArchiveError filesystemError(std::string message, const std::filesystem::path& path,
                                    const std::error_code& native) {
    auto code = ArchiveErrorCode::IoError;
    if (native == std::errc::permission_denied)
        code = ArchiveErrorCode::PermissionDenied;
    else if (native == std::errc::no_such_file_or_directory)
        code = ArchiveErrorCode::FileNotFound;
    else if (native == std::errc::no_space_on_device)
        code = ArchiveErrorCode::DiskFull;
    return {code, std::move(message), native.message(), path};
}

struct Operation {
    const CompressionRequest& request;
    const CompressionProgressCallback& callback;
    CancellationToken cancellation;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();

    Result<void> checkpoint() const {
        if (cancellation.stop_requested()) {
            return std::unexpected(error(ArchiveErrorCode::Cancelled, "Archive creation cancelled",
                                         request.destination));
        }
        if (std::chrono::steady_clock::now() - started >= request.limits.maxElapsed) {
            return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Archive creation exceeded the time limit",
                                         request.destination));
        }
        return {};
    }

    Result<void> report(const CompressionProgress& progress) const {
        auto current = checkpoint();
        if (!current)
            return current;
        if (callback) {
            bool accepted = false;
            try {
                accepted = callback(progress);
            } catch (...) {
                // Callback exceptions can contain private content/passwords.
                // Never copy arbitrary exception text into a task error.
                return std::unexpected(error(ArchiveErrorCode::BackendError,
                                             "Compression progress callback failed",
                                             request.destination));
            }
            if (!accepted) {
                return std::unexpected(error(ArchiveErrorCode::Cancelled,
                                             "Archive creation cancelled", request.destination));
            }
        }
        return checkpoint();
    }
};

} // namespace ananarchiver::writer_detail
