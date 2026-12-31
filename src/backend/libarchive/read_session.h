#pragma once

#include <ananarchiver/archive_error.h>
#include <ananarchiver/cancellation.h>
#include <ananarchiver/password.h>
#include <archive.h>
#include <array>
#include <chrono>
#include <fstream>
#include <memory>
#include <optional>
#include <string_view>

namespace ananarchiver::reader_detail {

struct ArchiveDeleter {
    void operator()(archive* value) const noexcept {
        if (value != nullptr) {
            archive_read_free(value);
        }
    }
};

using ArchiveHandle = std::unique_ptr<archive, ArchiveDeleter>;

struct InputStream {
    std::ifstream file;
    std::array<char, 64 * 1024> buffer{};
    CancellationToken cancellation;
    la_int64_t fileSize = 0;
    std::optional<std::chrono::steady_clock::time_point> deadline;
};

struct ReadSession {
    // Destruction releases the backend before its callback data and stream.
    InputStream input;
    ArchiveHandle handle{archive_read_new()};
    std::string password;
    ~ReadSession() { scrubPassword(password); }
};

ArchiveError makeError(ArchiveErrorCode code, std::string message,
                       const std::filesystem::path& path = {});
ArchiveError backendError(archive* handle, int status, const std::filesystem::path& path,
                          CancellationToken cancellation, std::string_view password = {});
ArchiveError sessionError(ReadSession& session, int status, const std::filesystem::path& path,
                          CancellationToken cancellation);
Result<void> finishSession(ReadSession& session, const std::filesystem::path& path,
                           CancellationToken cancellation);
Result<void> startSession(ReadSession& session, const std::filesystem::path& path,
                          CancellationToken cancellation, std::string_view password = {},
                          std::optional<std::chrono::steady_clock::time_point> deadline = {});

} // namespace ananarchiver::reader_detail
