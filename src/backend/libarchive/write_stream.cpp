#include "write_stream.h"
#include "write_capabilities.h"
#include "write_handles.h"
#include <ananarchiver/unicode.h>
#include <array>
#include <cerrno>
#include <new>

namespace ananarchiver::writer_detail {

namespace {
struct OutputSink {
    detail::AtomicArchiveOutput& output;
    Operation& operation;
    std::optional<ArchiveError> failure;
};

la_ssize_t writeArchive(archive* handle, void* client, const void* data, std::size_t size) {
    auto& sink = *static_cast<OutputSink*>(client);
    try {
        auto checked = sink.operation.checkpoint();
        if (!checked) {
            sink.failure = std::move(checked.error());
            archive_set_error(
                handle, sink.failure->code == ArchiveErrorCode::Cancelled ? ECANCELED : ETIMEDOUT,
                "Archive creation interrupted");
            return -1;
        }
        auto written = sink.output.write(std::span{static_cast<const std::byte*>(data), size});
        if (!written) {
            sink.failure = std::move(written.error());
            archive_set_error(handle, EIO, "Could not write archive output");
            return -1;
        }
        return static_cast<la_ssize_t>(size);
    } catch (const std::bad_alloc&) {
        archive_set_error(handle, ENOMEM, "Archive output allocation failed");
        return -1;
    } catch (...) {
        archive_set_error(handle, EIO, "Archive output callback failed");
        return -1;
    }
}

ArchiveError writerError(archive* handle, int status, OutputSink& sink,
                         const std::filesystem::path& path) {
    if (sink.failure)
        return *sink.failure;
    auto checked = sink.operation.checkpoint();
    if (!checked)
        return std::move(checked.error());
    auto code =
        status == ARCHIVE_WARN ? ArchiveErrorCode::BackendWarning : ArchiveErrorCode::BackendError;
    if (archive_errno(handle) == ENOMEM)
        code = ArchiveErrorCode::ResourceLimitExceeded;
    else if (archive_errno(handle) == ENOSPC)
        code = ArchiveErrorCode::DiskFull;
    else if (archive_errno(handle) == EACCES || archive_errno(handle) == EPERM)
        code = ArchiveErrorCode::PermissionDenied;
    const auto* message = archive_error_string(handle);
    return {code, "Could not create archive",
            message == nullptr ? std::string{} : std::string{message}, path};
}

bool sameMetadata(const detail::CompressionPathInfo& first,
                  const detail::CompressionPathInfo& second) {
    return first.directory == second.directory && first.size == second.size &&
           first.identity == second.identity && first.modified == second.modified &&
           first.permissions == second.permissions;
}

} // namespace

Result<void> writeInputs(Operation& operation, const InputIndex& index,
                         detail::AtomicArchiveOutput& output) {
    OutputSink sink{output, operation, {}};
    WriterHandle handle{archive_write_new()};
    if (!handle)
        return std::unexpected(
            error(ArchiveErrorCode::ResourceLimitExceeded, "Could not allocate archive writer"));
    int status = configureWriter(handle.get(), operation.request.format, operation.request.method,
                                 operation.request.level);
    if (status != ARCHIVE_OK)
        return std::unexpected(
            writerError(handle.get(), status, sink, operation.request.destination));
    status = archive_write_open(handle.get(), &sink, nullptr, writeArchive, nullptr);
    if (status != ARCHIVE_OK)
        return std::unexpected(
            writerError(handle.get(), status, sink, operation.request.destination));
    CompressionProgress progress;
    progress.phase = CompressionPhase::Writing;
    progress.totalBytes = index.bytes;
    progress.totalEntries = index.entries.size();
    auto reported = operation.report(progress);
    if (!reported)
        return reported;
    std::array<std::byte, 128 * 1024> buffer{};
    EntryHandle entry{archive_entry_new()};
    if (!entry)
        return std::unexpected(
            error(ArchiveErrorCode::ResourceLimitExceeded, "Could not allocate archive entry"));
    for (const auto& input : index.entries) {
        progress.currentFile = input.name;
        auto checked = operation.report(progress);
        if (!checked)
            return checked;
        std::unique_ptr<detail::CompressionInputFile> source;
        if (input.info.directory) {
            auto current = detail::inspectCompressionPath(input.source);
            if (!current)
                return std::unexpected(std::move(current.error()));
            if (!sameMetadata(input.info, *current)) {
                return std::unexpected(error(ArchiveErrorCode::IoError,
                                             "Compression directory changed after scanning",
                                             input.source));
            }
        } else {
            auto opened = detail::CompressionInputFile::open(input.source, input.info);
            if (!opened)
                return std::unexpected(std::move(opened.error()));
            source = std::move(*opened);
        }
        archive_entry_clear(entry.get());
        const auto name = input.info.directory ? input.name + '/' : input.name;
#ifdef _WIN32
        // Windows libarchive conversions consume WCS directly; an UTF-8-only
        // entry otherwise falls back through the process ANSI code page.
        const auto wideName = pathFromUtf8(name).native();
        archive_entry_copy_pathname_w(entry.get(), wideName.c_str());
#else
        archive_entry_set_pathname_utf8(entry.get(), name.c_str());
#endif
        archive_entry_set_filetype(entry.get(), input.info.directory ? AE_IFDIR : AE_IFREG);
        archive_entry_set_perm(entry.get(), operation.request.preservePermissions
                                                ? static_cast<int>(input.info.permissions & 07777U)
                                                : (input.info.directory ? 0755 : 0644));
        archive_entry_set_size(entry.get(), static_cast<la_int64_t>(input.info.size));
        if (operation.request.preserveTimestamps) {
            const auto seconds =
                std::chrono::floor<std::chrono::seconds>(input.info.modified.time_since_epoch());
            const auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(
                input.info.modified.time_since_epoch() - seconds);
            archive_entry_set_mtime(entry.get(), static_cast<time_t>(seconds.count()),
                                    static_cast<long>(nanos.count()));
        } else {
            archive_entry_set_mtime(entry.get(), 0, 0);
        }
        status = archive_write_header(handle.get(), entry.get());
        if (status != ARCHIVE_OK)
            return std::unexpected(writerError(handle.get(), status, sink, input.source));
        std::uint64_t readBytes = 0;
        while (source) {
            auto ready = operation.checkpoint();
            if (!ready)
                return ready;
            auto count = source->read(buffer);
            if (!count)
                return std::unexpected(std::move(count.error()));
            if (*count == 0)
                break;
            if (readBytes > input.info.size || *count > input.info.size - readBytes) {
                return std::unexpected(error(ArchiveErrorCode::IoError,
                                             "Compression input grew while being archived",
                                             input.source));
            }
            std::span<const std::byte> pending{buffer.data(), *count};
            while (!pending.empty()) {
                const auto written =
                    archive_write_data(handle.get(), pending.data(), pending.size());
                if (written <= 0 || static_cast<std::size_t>(written) > pending.size()) {
                    return std::unexpected(
                        writerError(handle.get(), ARCHIVE_FATAL, sink, input.source));
                }
                pending = pending.subspan(static_cast<std::size_t>(written));
            }
            readBytes += *count;
            progress.processedBytes += *count;
            auto updated = operation.report(progress);
            if (!updated)
                return updated;
        }
        if (source) {
            if (readBytes != input.info.size) {
                return std::unexpected(error(ArchiveErrorCode::IoError,
                                             "Compression input was truncated while being archived",
                                             input.source));
            }
            auto stable = source->verifyUnchanged();
            if (!stable)
                return stable;
        }
        status = archive_write_finish_entry(handle.get());
        if (status != ARCHIVE_OK)
            return std::unexpected(writerError(handle.get(), status, sink, input.source));
        ++progress.processedEntries;
        auto updated = operation.report(progress);
        if (!updated)
            return updated;
    }
    progress.phase = CompressionPhase::Finalizing;
    progress.currentFile.clear();
    auto finishing = operation.report(progress);
    if (!finishing)
        return finishing;
    status = archive_write_close(handle.get());
    if (status != ARCHIVE_OK)
        return std::unexpected(
            writerError(handle.get(), status, sink, operation.request.destination));
    // Release backend resources (including 7z's internal spool) before staging
    // is closed and committed. A close/free warning aborts the transaction.
    const int released = archive_write_free(handle.release());
    if (released != ARCHIVE_OK) {
        return std::unexpected(error(ArchiveErrorCode::BackendError,
                                     "Could not release completed archive writer",
                                     operation.request.destination));
    }
    auto finished = output.finish();
    if (!finished)
        return finished;
    auto ready = operation.checkpoint();
    if (!ready)
        return ready;
    // Once the atomic commit succeeds, no cancellation callback/checkpoint can
    // reclassify that completed output as a cancelled operation.
    return output.commit(operation.cancellation);
}

} // namespace ananarchiver::writer_detail
