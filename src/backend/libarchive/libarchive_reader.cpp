#include "ananarchiver/libarchive_reader.h"
#include "../../core/archive/archive_unicode_scope.h"
#include "entry_metadata.h"
#include "extraction.h"
#include "archive_operations.h"
#include "read_session.h"
#include <new>

namespace ananarchiver {
namespace {
using namespace reader_detail;

class LibArchiveReader final : public ArchiveReader {
  public:
    explicit LibArchiveReader(ArchiveReadLimits limits) : limits_(limits) {}
    ~LibArchiveReader() override { scrubPassword(password_); }

    Result<void> test(const ProgressCallback& callback, CancellationToken cancellation,
                      ExtractionLimits limits) override {
        return processArchive(path_, limits_, password_, nullptr, nullptr, limits, callback,
                              cancellation);
    }
    Result<void> remove(const DeleteRequest& request, const ProgressCallback& callback,
                        CancellationToken cancellation) override {
        return processArchive(path_, limits_, password_, &request, nullptr, request.limits,
                              callback, cancellation);
    }
    Result<void> rename(const RenameRequest& request, const ProgressCallback& callback,
                        CancellationToken cancellation) override {
        return processArchive(path_, limits_, password_, nullptr, &request, request.limits,
                              callback, cancellation);
    }

    Result<ArchiveInfo> open(const std::filesystem::path& file,
                             CancellationToken cancellation) override {
        return open(file, std::string_view{}, cancellation);
    }

    Result<ArchiveInfo> open(const std::filesystem::path& file, std::string_view password,
                             CancellationToken cancellation) override {
        path_.clear();
        scrubPassword(password_);
        try {
            auto unicode = detail::ArchiveUnicodeScope::enter();
            if (!unicode)
                return std::unexpected(std::move(unicode.error()));
            ReadSession session;
            auto started = startSession(session, file, cancellation, password);
            if (!started) {
                return std::unexpected(std::move(started.error()));
            }
            archive_entry* entry = nullptr;
            const int status = archive_read_next_header(session.handle.get(), &entry);
            if (status != ARCHIVE_OK && status != ARCHIVE_EOF) {
                return std::unexpected(backendError(session.handle.get(), status, file,
                                                    cancellation, session.password));
            }
            const auto format = detectedFormat(session.handle.get());
            if (format == ArchiveFormat::Unknown) {
                return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                                 "Input is not a recognized archive", file));
            }
            if (status == ARCHIVE_OK) {
                auto metadata = entryMetadata(entry, limits_, file);
                if (!metadata) {
                    return std::unexpected(std::move(metadata.error()));
                }
            }
            ArchiveInfo info;
            info.path = file;
            info.format = format;
            const char* name = archive_format_name(session.handle.get());
            info.formatName =
                name == nullptr ? std::string{archiveFormatName(format)} : std::string{name};
            if ((archive_format(session.handle.get()) & ARCHIVE_FORMAT_BASE_MASK) ==
                ARCHIVE_FORMAT_RAW) {
                info.formatName = archiveFormatName(format);
            }
            info.encrypted = archive_read_has_encrypted_entries(session.handle.get()) > 0 ||
                             (entry != nullptr && archive_entry_is_encrypted(entry) > 0);
            info.canDelete = !info.encrypted && canRewriteArchive(session.handle.get());
            info.canRename = info.canDelete;
            if (cancellation.stop_requested()) {
                return std::unexpected(
                    makeError(ArchiveErrorCode::Cancelled, "Archive operation cancelled", file));
            }
            auto closed = finishSession(session, file, cancellation);
            if (!closed) {
                return std::unexpected(std::move(closed.error()));
            }
            path_ = file;
            password_ = password;
            return info;
        } catch (const std::bad_alloc&) {
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Not enough memory to read archive metadata", file));
        } catch (const std::exception& error) {
            return std::unexpected(ArchiveError{ArchiveErrorCode::IoError, "Could not open archive",
                                                error.what(), file});
        }
    }

    Result<void> enumerate(const EntryCallback& callback, CancellationToken cancellation) override {
        if (path_.empty()) {
            return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                             "Open an archive before enumerating entries"));
        }
        if (!callback) {
            return std::unexpected(makeError(ArchiveErrorCode::UnsupportedOperation,
                                             "Entry callback must not be empty", path_));
        }
        try {
            auto unicode = detail::ArchiveUnicodeScope::enter();
            if (!unicode)
                return std::unexpected(std::move(unicode.error()));
            ReadSession session;
            auto started = startSession(session, path_, cancellation, password_);
            if (!started) {
                return std::unexpected(std::move(started.error()));
            }
            std::uint64_t count = 0;
            std::uint64_t metadataBytes = 0;
            for (;;) {
                if (cancellation.stop_requested()) {
                    return std::unexpected(makeError(ArchiveErrorCode::Cancelled,
                                                     "Archive operation cancelled", path_));
                }
                archive_entry* entry = nullptr;
                const int status = archive_read_next_header(session.handle.get(), &entry);
                if (status == ARCHIVE_EOF) {
                    if (detectedFormat(session.handle.get()) == ArchiveFormat::Unknown) {
                        return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                                         "Input is not a recognized archive",
                                                         path_));
                    }
                    return finishSession(session, path_, cancellation);
                }
                if (status != ARCHIVE_OK) {
                    return std::unexpected(backendError(session.handle.get(), status, path_,
                                                        cancellation, session.password));
                }
                if (detectedFormat(session.handle.get()) == ArchiveFormat::Unknown) {
                    return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                                     "Input is not a recognized archive", path_));
                }
                if (count >= limits_.maxEntries) {
                    return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                     "Archive entry count exceeds the limit",
                                                     path_));
                }
                ++count;
                auto metadata = entryMetadata(entry, limits_, path_);
                if (!metadata) {
                    return std::unexpected(std::move(metadata.error()));
                }
                metadata->index = count - 1;
                const auto entryBytes = static_cast<std::uint64_t>(sizeof(ArchiveEntry)) +
                                        static_cast<std::uint64_t>(metadata->path.size());
                if (metadataBytes > limits_.maxMetadataBytes ||
                    entryBytes > limits_.maxMetadataBytes - metadataBytes) {
                    return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                     "Archive metadata exceeds the memory budget",
                                                     path_));
                }
                metadataBytes += entryBytes;
                if (!callback(*metadata)) {
                    return std::unexpected(makeError(ArchiveErrorCode::Cancelled,
                                                     "Archive enumeration cancelled", path_));
                }
                if (cancellation.stop_requested()) {
                    return std::unexpected(makeError(ArchiveErrorCode::Cancelled,
                                                     "Archive operation cancelled", path_));
                }
                const int skipped = archive_read_data_skip(session.handle.get());
                if (skipped != ARCHIVE_OK && skipped != ARCHIVE_EOF) {
                    return std::unexpected(backendError(session.handle.get(), skipped, path_,
                                                        cancellation, session.password));
                }
            }
        } catch (const std::bad_alloc&) {
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Not enough memory to enumerate archive", path_));
        } catch (const std::exception& error) {
            return std::unexpected(ArchiveError{ArchiveErrorCode::BackendError,
                                                "Archive enumeration failed", error.what(), path_});
        } catch (...) {
            return std::unexpected(makeError(ArchiveErrorCode::Unknown,
                                             "Archive callback failed with an unknown exception",
                                             path_));
        }
    }

    Result<void> extract(const ExtractionRequest& request, const ProgressCallback& progress,
                         CancellationToken cancellation) override {
        if (path_.empty()) {
            return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                             "Open an archive before extracting entries"));
        }
        try {
            auto unicode = detail::ArchiveUnicodeScope::enter();
            if (!unicode)
                return std::unexpected(std::move(unicode.error()));
            const auto password = request.password ? std::string_view{*request.password}
                                                   : std::string_view{password_};
            return extractArchive(path_, limits_, password, request, progress, cancellation);
        } catch (const std::bad_alloc&) {
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Not enough memory to prepare extraction", path_));
        } catch (const std::exception&) {
            return std::unexpected(makeError(ArchiveErrorCode::IoError,
                                             "Could not prepare archive extraction", path_));
        }
    }

  private:
    ArchiveReadLimits limits_;
    std::filesystem::path path_;
    std::string password_;
};

} // namespace

std::unique_ptr<ArchiveReader> makeLibArchiveReader(ArchiveReadLimits limits) {
    return std::make_unique<LibArchiveReader>(limits);
}

} // namespace ananarchiver
