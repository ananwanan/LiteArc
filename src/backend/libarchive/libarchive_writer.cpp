#include "ananarchiver/libarchive_writer.h"
#include "../../core/archive/archive_unicode_scope.h"
#include "compression_scan.h"
#include "write_capabilities.h"
#include "write_stream.h"
#include <new>
#include <stdexcept>

namespace ananarchiver {
namespace {
using namespace writer_detail;

class LibArchiveWriter final : public ArchiveWriter {
  public:
    std::vector<ArchiveCapabilities> capabilities() const override {
        auto unicode = detail::ArchiveUnicodeScope::enter();
        if (!unicode)
            return {};
        return creationCapabilities();
    }

    Result<void> create(const CompressionRequest& request,
                        const CompressionProgressCallback& progress,
                        CancellationToken cancellation) override {
        // Keep the transaction outside the exception boundary so failures in
        // allocation/path conversion still receive explicit checked cleanup.
        std::unique_ptr<detail::AtomicArchiveOutput> output;
        auto perform = [&]() -> Result<void> {
            try {
                Operation operation{request, progress, cancellation};
                auto ready = operation.checkpoint();
                if (!ready)
                    return ready;
                auto unicode = detail::ArchiveUnicodeScope::enter();
                if (!unicode)
                    return std::unexpected(std::move(unicode.error()));
                auto valid = checkRequest(request, creationCapabilities());
                if (!valid)
                    return valid;
                auto destination = destinationPath(request.destination);
                if (!destination)
                    return std::unexpected(std::move(destination.error()));
                auto index = scanInputs(operation, *destination);
                if (!index)
                    return std::unexpected(std::move(index.error()));
                auto opened =
                    detail::AtomicArchiveOutput::open(*destination, request.overwriteExisting);
                if (!opened)
                    return std::unexpected(std::move(opened.error()));
                output = std::move(*opened);
                return writeInputs(operation, *index, *output);
            } catch (const std::bad_alloc&) {
                return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Archive creation allocation limit reached",
                                             request.destination));
            } catch (const std::filesystem::filesystem_error& failure) {
                return std::unexpected(
                    filesystemError("Archive creation filesystem operation failed",
                                    request.destination, failure.code()));
            } catch (const std::invalid_argument&) {
                return std::unexpected(error(ArchiveErrorCode::InvalidPathEncoding,
                                             "Compression path is not valid Unicode",
                                             request.destination));
            } catch (...) {
                return std::unexpected(error(ArchiveErrorCode::BackendError,
                                             "Archive creation failed unexpectedly",
                                             request.destination));
            }
        };
        auto created = perform();
        if (!created && output) {
            // A postcommit exception/cleanup failure cannot be described as
            // an uncommitted failed write or cancellation; retain the archive
            // and make its installed state explicit in the diagnostic.
            const bool installed = output->committed();
            try {
                auto cleaned = output->rollback();
                if (!cleaned) {
                    cleaned.error().code = ArchiveErrorCode::CleanupFailed;
                    cleaned.error().message =
                        installed
                            ? "Archive was committed, but temporary cleanup failed"
                            : "Archive creation failed and temporary cleanup could not complete";
                    return cleaned;
                }
            } catch (...) {
                return std::unexpected(error(
                    ArchiveErrorCode::CleanupFailed,
                    installed ? "Archive was committed, but temporary cleanup failed"
                              : "Archive creation failed and temporary cleanup could not complete",
                    request.destination));
            }
            if (installed && created.error().code != ArchiveErrorCode::CleanupFailed) {
                created.error().code = ArchiveErrorCode::CleanupFailed;
                created.error().message =
                    "Archive was committed, but completion diagnostics failed";
            }
        }
        return created;
    }
};

} // namespace

std::unique_ptr<ArchiveWriter> makeLibArchiveWriter() {
    return std::make_unique<LibArchiveWriter>();
}

} // namespace ananarchiver
