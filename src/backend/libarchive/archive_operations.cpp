#include "archive_operations.h"
#include "../../core/archive/archive_unicode_scope.h"
#include "../../core/filesystem/compression_io.h"
#include "entry_metadata.h"
#include "read_session.h"
#include "write_capabilities.h"
#include "write_handles.h"
#include <algorithm>
#include <ananarchiver/path_security.h>
#include <ananarchiver/unicode.h>
#include <array>
#include <cerrno>
#include <unordered_set>

namespace ananarchiver::reader_detail {
namespace {
struct Sink {
    detail::AtomicArchiveOutput& output;
    CancellationToken stop;
    std::chrono::steady_clock::time_point deadline;
    std::optional<ArchiveError> failure;
};
la_ssize_t writeOutput(archive* handle, void* context, const void* data, std::size_t size) {
    auto& sink = *static_cast<Sink*>(context);
    try {
        if (sink.stop.stop_requested() || std::chrono::steady_clock::now() >= sink.deadline) {
            sink.failure =
                makeError(sink.stop.stop_requested() ? ArchiveErrorCode::Cancelled
                                                     : ArchiveErrorCode::ResourceLimitExceeded,
                          "Archive rewrite interrupted");
        } else {
            auto result = sink.output.write(std::span{static_cast<const std::byte*>(data), size});
            if (result)
                return static_cast<la_ssize_t>(size);
            sink.failure = std::move(result.error());
        }
    } catch (...) {
        archive_set_error(handle, EIO, "Archive rewrite output callback failed");
        return -1;
    }
    archive_set_error(handle, EIO, "Archive rewrite output failed");
    return -1;
}

// Keep the container and its single compression filter. Never convert a
// read-only format, encrypted content, or an unknown filter into plaintext ZIP.
int configureRewrite(archive* source, archive* target) {
    const auto format = archive_format(source) & ARCHIVE_FORMAT_BASE_MASK;
    if (archive_filter_count(source) > 2)
        return ARCHIVE_FAILED;
    const auto filter = archive_filter_code(source, 0);
    if (filter != ARCHIVE_FILTER_NONE && format != ARCHIVE_FORMAT_TAR)
        return ARCHIVE_FAILED;
    // Share capability/configuration logic with creation, including UTF-8 ZIP
    // headers, codec options and the no-external-helper filter policy.
    if (format == ARCHIVE_FORMAT_ZIP)
        return writer_detail::configureWriter(target, CompressionFormat::Zip,
                                              CompressionMethod::Deflate, 6);
    if (format == ARCHIVE_FORMAT_7ZIP)
        return writer_detail::configureWriter(target, CompressionFormat::SevenZip,
                                              CompressionMethod::Lzma2, 6);
    if (format != ARCHIVE_FORMAT_TAR)
        return ARCHIVE_FAILED;
    CompressionFormat outputFormat;
    CompressionMethod method;
    switch (filter) {
    case ARCHIVE_FILTER_NONE:
        outputFormat = CompressionFormat::Tar;
        method = CompressionMethod::Store;
        break;
    case ARCHIVE_FILTER_GZIP:
        outputFormat = CompressionFormat::TarGzip;
        method = CompressionMethod::Gzip;
        break;
    case ARCHIVE_FILTER_BZIP2:
        outputFormat = CompressionFormat::TarBzip2;
        method = CompressionMethod::Bzip2;
        break;
    case ARCHIVE_FILTER_XZ:
        outputFormat = CompressionFormat::TarXz;
        method = CompressionMethod::Xz;
        break;
    case ARCHIVE_FILTER_ZSTD:
        outputFormat = CompressionFormat::TarZstd;
        method = CompressionMethod::Zstd;
        break;
    case ARCHIVE_FILTER_LZ4:
        outputFormat = CompressionFormat::TarLz4;
        method = CompressionMethod::Lz4;
        break;
    default:
        return ARCHIVE_FAILED;
    }
    return writer_detail::configureWriter(target, outputFormat, method, 6);
}
bool unchanged(const detail::CompressionPathInfo& a, const detail::CompressionPathInfo& b) {
    return a.identity == b.identity && a.size == b.size && a.modified == b.modified &&
           a.permissions == b.permissions && a.directory == b.directory;
}
} // namespace

bool canRewriteArchive(archive* handle) {
    writer_detail::WriterHandle writer{archive_write_new()};
    return writer && configureRewrite(handle, writer.get()) == ARCHIVE_OK;
}

Result<void> processArchive(const std::filesystem::path& path, ArchiveReadLimits readLimits,
                            std::string_view password, const DeleteRequest* deletion,
                            const RenameRequest* rename, const ExtractionLimits& limits,
                            const ProgressCallback& callback, CancellationToken cancellation) {
    std::unique_ptr<detail::AtomicArchiveOutput> output;
    auto perform = [&]() -> Result<void> {
        if (path.empty())
            return std::unexpected(
                makeError(ArchiveErrorCode::InvalidArchive, "Open an archive first"));
        if (!limits.maxEntries || !limits.maxPathBytes || !limits.maxDepth ||
            !limits.maxMetadataBytes || limits.maxElapsed <= std::chrono::milliseconds::zero())
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Archive operation requires positive limits", path));
        auto unicode = detail::ArchiveUnicodeScope::enter();
        if (!unicode)
            return std::unexpected(unicode.error());
        const auto now = std::chrono::steady_clock::now();
        const auto deadline =
            now +
            std::min(limits.maxElapsed, std::chrono::duration_cast<std::chrono::milliseconds>(
                                            std::chrono::steady_clock::time_point::max() - now));
        auto checkpoint = [&]() -> Result<void> {
            if (cancellation.stop_requested())
                return std::unexpected(
                    makeError(ArchiveErrorCode::Cancelled, "Archive operation cancelled", path));
            if (std::chrono::steady_clock::now() >= deadline)
                return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                 "Archive operation exceeded the time limit",
                                                 path));
            return {};
        };
        readLimits.maxEntries = std::min(readLimits.maxEntries, limits.maxEntries);
        readLimits.maxPathBytes = std::min(readLimits.maxPathBytes, limits.maxPathBytes);
        readLimits.maxMetadataBytes =
            std::min(readLimits.maxMetadataBytes, limits.maxMetadataBytes);
        std::uint64_t metadataBytes = 0;
        auto retain = [&](std::uint64_t bytes) -> Result<void> {
            if (bytes > readLimits.maxMetadataBytes - metadataBytes)
                return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                 "Archive metadata budget exceeded", path));
            metadataBytes += bytes;
            return {};
        };
        std::unordered_set<std::uint64_t> indices;
        std::unordered_set<std::string> directories;
        DeleteRequest renameSelection;
        const auto* selection = deletion;
        std::string renameFrom, renameTo;
        bool renameDirectory = false;
        struct RenamePath {
            std::string path;
            EntryType type;
        };
        std::vector<RenamePath> renamePaths;
        auto normalized = [&](std::string_view name,
                              bool allowRoot = false) -> Result<std::string> {
            auto safe = secureArchivePath(name, readLimits.maxPathBytes, limits.maxDepth);
            if (!safe)
                return std::unexpected(safe.error());
            if (safe->empty() && !allowRoot)
                return std::unexpected(makeError(ArchiveErrorCode::UnsafePath,
                                                 "Cannot rename the archive root", path));
            auto key = pathToUtf8(*safe);
            std::replace(key.begin(), key.end(), '\\', '/');
            return key;
        };
        auto within = [](std::string_view key, std::string_view root) {
            return key == root ||
                   (key.size() > root.size() && key.starts_with(root) && key[root.size()] == '/');
        };
        if (rename) {
            if (rename->selectedIndex.has_value() == rename->selectedDirectoryPath.has_value())
                return std::unexpected(makeError(ArchiveErrorCode::UnsupportedOperation,
                                                 "Rename requires exactly one selected item",
                                                 path));
            if (rename->newName.empty() || rename->newName == "." || rename->newName == ".." ||
                rename->newName.find_first_of("/\\") != std::string::npos)
                return std::unexpected(makeError(ArchiveErrorCode::UnsafePath,
                                                 "Rename requires a single filename", path));
            auto name = normalized(rename->newName);
            if (!name)
                return std::unexpected(name.error());
            if (*name != rename->newName)
                return std::unexpected(makeError(ArchiveErrorCode::UnsafePath,
                                                 "Rename requires a canonical filename", path));
            if (rename->selectedIndex)
                renameSelection.selectedIndices = {*rename->selectedIndex};
            else {
                auto source = normalized(*rename->selectedDirectoryPath);
                if (!source)
                    return std::unexpected(source.error());
                renameFrom = *source;
                renameDirectory = true;
                renameSelection.selectedDirectoryPaths = {renameFrom};
            }
            renameSelection.expectedSource = rename->expectedSource;
            selection = &renameSelection;
        }
        std::optional<detail::CompressionPathInfo> original;
        std::unique_ptr<detail::CompressionInputFile> sourceLock;
        if (selection) {
            if (selection->selectedIndices.empty() && selection->selectedDirectoryPaths.empty())
                return std::unexpected(makeError(ArchiveErrorCode::UnsupportedOperation,
                                                 "Deletion requires a nonempty selection", path));
            if (selection->selectedIndices.size() > readLimits.maxEntries ||
                selection->selectedDirectoryPaths.size() > readLimits.maxEntries)
                return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                 "Deletion selection exceeds the limit", path));
            auto budget = retain(selection->selectedIndices.size() * 64ULL);
            if (!budget)
                return budget;
            indices.insert(selection->selectedIndices.begin(), selection->selectedIndices.end());
            auto addDirectory = [&](std::string_view name) -> Result<void> {
                auto safe = secureArchivePath(name, readLimits.maxPathBytes, limits.maxDepth);
                if (!safe)
                    return std::unexpected(safe.error());
                if (safe->empty())
                    return std::unexpected(makeError(ArchiveErrorCode::UnsafePath,
                                                     "Cannot select the archive root", path));
                auto key = pathToUtf8(*safe);
                std::replace(key.begin(), key.end(), '\\', '/');
                auto space = retain(key.size() + 128);
                if (!space)
                    return space;
                directories.insert(std::move(key));
                return {};
            };
            for (const auto& name : selection->selectedDirectoryPaths) {
                auto added = addDirectory(name);
                if (!added)
                    return added;
            }
            auto inspected = detail::inspectCompressionPath(path);
            if (!inspected)
                return std::unexpected(inspected.error());
            original = *inspected;
            if (selection->expectedSource) {
                const auto& expected = *selection->expectedSource;
                if (original->identity.device != expected.device ||
                    original->identity.file != expected.file || original->size != expected.size ||
                    original->modified != expected.modified)
                    return std::unexpected(makeError(
                        ArchiveErrorCode::IoError,
                        "Archive changed since indexing; reopen it before editing", path));
            }
            auto locked = detail::CompressionInputFile::open(path, *original);
            if (!locked)
                return std::unexpected(locked.error());
            sourceLock = std::move(*locked);
            // Resolve explicitly selected directory headers before streaming:
            // children can precede their directory entry in the archive.
            ReadSession preflight;
            auto opened = startSession(preflight, path, cancellation, password, deadline);
            if (!opened)
                return opened;
            std::uint64_t count = 0;
            for (;;) {
                auto ready = checkpoint();
                if (!ready)
                    return ready;
                archive_entry* entry = nullptr;
                const auto status = archive_read_next_header(preflight.handle.get(), &entry);
                if (status == ARCHIVE_EOF)
                    break;
                if (status != ARCHIVE_OK)
                    return std::unexpected(sessionError(preflight, status, path, cancellation));
                if (count >= readLimits.maxEntries)
                    return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                     "Archive entry limit exceeded", path));
                if (archive_entry_is_encrypted(entry) > 0)
                    return std::unexpected(makeError(ArchiveErrorCode::UnsupportedOperation,
                                                     "Editing encrypted archives is not supported",
                                                     path));
                auto metadata = entryMetadata(entry, readLimits, path);
                if (!metadata)
                    return std::unexpected(metadata.error());
                if (rename) {
                    if (metadata->type == EntryType::Symlink ||
                        metadata->type == EntryType::Hardlink)
                        return std::unexpected(makeError(
                            ArchiveErrorCode::UnsupportedOperation,
                            "Renaming archives with link dependencies is not supported", path));
                    auto key = normalized(metadata->path, metadata->type == EntryType::Directory);
                    if (!key)
                        return std::unexpected(key.error());
                    auto space = retain(key->size() + sizeof(RenamePath) + 64);
                    if (!space)
                        return space;
                    if (indices.contains(count)) {
                        renameFrom = *key;
                        renameDirectory = metadata->type == EntryType::Directory;
                    }
                    renamePaths.push_back({std::move(*key), metadata->type});
                }
                if (indices.contains(count) && metadata->type == EntryType::Directory) {
                    auto added = addDirectory(metadata->path);
                    if (!added)
                        return added;
                }
                ++count;
                const auto skipped = archive_read_data_skip(preflight.handle.get());
                if (skipped != ARCHIVE_OK && skipped != ARCHIVE_EOF)
                    return std::unexpected(sessionError(preflight, skipped, path, cancellation));
            }
            if (std::any_of(indices.begin(), indices.end(), [count](auto i) { return i >= count; }))
                return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                                 "Deletion selection no longer exists", path));
            auto finished = finishSession(preflight, path, cancellation);
            if (!finished)
                return finished;
            if (rename) {
                if (renameFrom.empty())
                    return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                                     "Rename selection no longer exists", path));
                const auto slash = renameFrom.rfind('/');
                renameTo =
                    (slash == std::string::npos ? std::string{} : renameFrom.substr(0, slash + 1)) +
                    rename->newName;
                auto safeTarget = normalized(renameTo);
                if (!safeTarget)
                    return std::unexpected(safeTarget.error());
                if (renameFrom == renameTo)
                    return std::unexpected(makeError(ArchiveErrorCode::UnsupportedOperation,
                                                     "The new name is unchanged", path));
                bool matched = false;
                for (std::size_t i = 0; i < renamePaths.size(); ++i) {
                    auto ready = checkpoint();
                    if (!ready)
                        return ready;
                    const auto& item = renamePaths[i];
                    if (renameDirectory && item.path == renameFrom &&
                        item.type != EntryType::Directory)
                        return std::unexpected(makeError(
                            ArchiveErrorCode::UnsupportedOperation,
                            "Directory name is also used by a file; rename is ambiguous", path));
                    const bool selected =
                        renameDirectory ? within(item.path, renameFrom) : indices.contains(i);
                    if (selected) {
                        matched = true;
                        auto target = normalized(renameTo + item.path.substr(renameFrom.size()));
                        if (!target)
                            return std::unexpected(target.error());
                    } else if (within(item.path, renameTo) ||
                               (item.type != EntryType::Directory && within(renameTo, item.path))) {
                        return std::unexpected(makeError(ArchiveErrorCode::OutputExists,
                                                         "The new archive name already exists",
                                                         path));
                    }
                }
                if (!matched)
                    return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                                     "Rename selection matched no entries", path));
                // Release the bounded preflight paths before payload streaming.
                std::vector<RenamePath>{}.swap(renamePaths);
            }
        }
        ReadSession session;
        auto opened = startSession(session, path, cancellation, password, deadline);
        if (!opened)
            return opened;
        ExtractionProgress progress;
        auto report = [&]() -> Result<void> {
            auto ready = checkpoint();
            if (!ready)
                return ready;
            if (callback && !callback(progress))
                return std::unexpected(
                    makeError(ArchiveErrorCode::Cancelled, "Archive operation cancelled", path));
            return checkpoint();
        };
        std::optional<Sink> sink;
        writer_detail::WriterHandle writer;
        auto writeError = [&]() {
            if (sink && sink->failure)
                return *sink->failure;
            auto error = backendError(writer.get(), ARCHIVE_FAILED, path, cancellation);
            error.message = "Could not rewrite archive";
            return error;
        };
        std::array<std::byte, 128 * 1024> buffer{};
        std::uint64_t removed = 0;
        for (;;) {
            auto ready = report();
            if (!ready)
                return ready;
            archive_entry* entry = nullptr;
            const auto status = archive_read_next_header(session.handle.get(), &entry);
            if (status != ARCHIVE_OK && status != ARCHIVE_EOF)
                return std::unexpected(sessionError(session, status, path, cancellation));
            if (selection && !writer) {
                writer.reset(archive_write_new());
                if (!writer)
                    return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                     "Could not allocate archive writer", path));
                if (configureRewrite(session.handle.get(), writer.get()) != ARCHIVE_OK)
                    return std::unexpected(makeError(
                        ArchiveErrorCode::UnsupportedOperation,
                        "Editing supports unencrypted ZIP, 7z and TAR with supported filters",
                        path));
                auto staged = detail::AtomicArchiveOutput::open(path, true);
                if (!staged)
                    return std::unexpected(staged.error());
                output = std::move(*staged);
                sink.emplace(Sink{*output, cancellation, deadline, {}});
                if (archive_write_open(writer.get(), &*sink, nullptr, writeOutput, nullptr) !=
                    ARCHIVE_OK)
                    return std::unexpected(writeError());
            }
            if (status == ARCHIVE_EOF)
                break;
            if (progress.processedEntries >= readLimits.maxEntries)
                return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                 "Archive entry limit exceeded", path));
            auto metadata = entryMetadata(entry, readLimits, path);
            if (!metadata)
                return std::unexpected(metadata.error());
            auto space = retain(metadata->path.size() + sizeof(ArchiveEntry));
            if (!space)
                return space;
            if (metadata->size > limits.maxEntryBytes)
                return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                 "Archive entry exceeds the byte limit", path));
            progress.currentFile = metadata->path;
            bool omit = false;
            if (selection) {
                if (archive_entry_is_encrypted(entry) > 0)
                    return std::unexpected(makeError(ArchiveErrorCode::UnsupportedOperation,
                                                     "Encrypted archive rewriting is not supported",
                                                     path));
                auto safe =
                    secureArchivePath(metadata->path, readLimits.maxPathBytes, limits.maxDepth);
                if (!safe)
                    return std::unexpected(safe.error());
                auto key = pathToUtf8(*safe);
                std::replace(key.begin(), key.end(), '\\', '/');
                std::string outputPath = metadata->path;
                if (rename) {
                    if (metadata->type == EntryType::Symlink ||
                        metadata->type == EntryType::Hardlink)
                        return std::unexpected(makeError(
                            ArchiveErrorCode::UnsupportedOperation,
                            "Renaming archives with link dependencies is not supported", path));
                    if (renameDirectory ? within(key, renameFrom)
                                        : indices.contains(progress.processedEntries)) {
                        outputPath = renameTo + key.substr(renameFrom.size());
                        if (metadata->type == EntryType::Directory)
                            outputPath += '/';
                        ++removed; // Number of edited entries, also used to reject unmatched edits.
                    }
                } else {
                    omit = indices.contains(progress.processedEntries);
                    for (;;) {
                        if (directories.contains(key)) {
                            omit = true;
                            break;
                        }
                        const auto slash = key.rfind('/');
                        if (slash == std::string::npos)
                            break;
                        key.resize(slash);
                    }
                }
                if (!omit && metadata->type == EntryType::Hardlink)
                    return std::unexpected(makeError(
                        ArchiveErrorCode::UnsupportedOperation,
                        "Rewriting retained hard links requires dependency resolution", path));
                if (!omit) {
                    writer_detail::EntryHandle copy{archive_entry_clone(entry)};
                    if (!copy)
                        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                         "Could not copy archive metadata", path));
                    archive_entry_set_pathname_utf8(copy.get(), outputPath.c_str());
#ifdef _WIN32
                    // As in archive creation, provide WCS directly. An entry
                    // cloned from ZIP can contain UTF-8 only; the writer would
                    // otherwise try to convert emoji through the ANSI code page.
                    const auto wide = pathFromUtf8(outputPath).native();
                    archive_entry_copy_pathname_w(copy.get(), wide.c_str());
                    if (const auto* target = archive_entry_symlink_utf8(entry)) {
                        const auto link = pathFromUtf8(target).native();
                        archive_entry_copy_symlink_w(copy.get(), link.c_str());
                    }
#endif
                    if (archive_write_header(writer.get(), copy.get()) != ARCHIVE_OK)
                        return std::unexpected(writeError());
                } else
                    ++removed;
            }
            std::uint64_t entryBytes = 0;
            for (;;) {
                auto allowed = checkpoint();
                if (!allowed)
                    return allowed;
                const auto count =
                    archive_read_data(session.handle.get(), buffer.data(), buffer.size());
                if (count < 0)
                    return std::unexpected(
                        sessionError(session, ARCHIVE_FATAL, path, cancellation));
                if (!count)
                    break;
                const auto bytes = static_cast<std::uint64_t>(count);
                if (bytes > limits.maxEntryBytes - entryBytes ||
                    bytes > limits.maxTotalBytes - progress.processedBytes)
                    return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                     "Archive payload exceeds the byte budget",
                                                     path));
                entryBytes += bytes;
                progress.processedBytes += bytes;
                if (writer && !omit) {
                    std::size_t offset = 0;
                    while (offset < static_cast<std::size_t>(count)) {
                        const auto written =
                            archive_write_data(writer.get(), buffer.data() + offset,
                                               static_cast<std::size_t>(count) - offset);
                        if (written <= 0 || static_cast<std::size_t>(written) >
                                                static_cast<std::size_t>(count) - offset)
                            return std::unexpected(writeError());
                        offset += static_cast<std::size_t>(written);
                    }
                }
                auto updated = report();
                if (!updated)
                    return updated;
            }
            if (metadata->type == EntryType::RegularFile && metadata->sizeKnown &&
                entryBytes != metadata->size)
                return std::unexpected(
                    makeError(ArchiveErrorCode::CorruptedArchive,
                              "Archive entry payload size does not match its header", path));
            if (writer && !omit && archive_write_finish_entry(writer.get()) != ARCHIVE_OK)
                return std::unexpected(writeError());
            ++progress.processedEntries;
        }
        if (detectedFormat(session.handle.get()) == ArchiveFormat::Unknown)
            return std::unexpected(
                makeError(ArchiveErrorCode::InvalidArchive, "Unrecognized archive", path));
        auto finished = finishSession(session, path, cancellation);
        if (!finished)
            return finished;
        session.handle.reset();
        session.input.file.close();
        auto reported = report();
        if (!reported)
            return reported;
        if (!selection)
            return {};
        if (!removed)
            return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                             "Edit selection matched no entries", path));
        if (archive_write_close(writer.get()) != ARCHIVE_OK)
            return std::unexpected(writeError());
        if (archive_write_free(writer.release()) != ARCHIVE_OK)
            return std::unexpected(makeError(ArchiveErrorCode::BackendError,
                                             "Could not release archive writer", path));
        auto flushed = output->finish();
        if (!flushed)
            return flushed;
        auto stable = sourceLock->verifyUnchanged();
        if (!stable)
            return stable;
        sourceLock.reset(); // Windows replacement requires the read guard closed.
        auto current = detail::inspectCompressionPath(path);
        if (!current)
            return std::unexpected(current.error());
        if (!unchanged(*original, *current))
            return std::unexpected(makeError(ArchiveErrorCode::IoError,
                                             "Archive changed during rewrite; original retained",
                                             path));
        auto ready = checkpoint();
        if (!ready)
            return ready;
        return output->commit(cancellation);
    };
    Result<void> result;
    try {
        result = perform();
    } catch (const std::bad_alloc&) {
        result = std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                           "Archive operation allocation failed", path));
    } catch (...) {
        result = std::unexpected(makeError(ArchiveErrorCode::BackendError,
                                           "Archive operation failed unexpectedly", path));
    }
    if (!result && output) {
        auto cleanup = output->rollback();
        if (!cleanup) {
            cleanup.error().code = ArchiveErrorCode::CleanupFailed;
            cleanup.error().message = output->committed()
                                          ? "Archive committed; temporary cleanup failed"
                                          : "Original retained; temporary cleanup failed";
            return cleanup;
        }
    }
    return result;
}
} // namespace ananarchiver::reader_detail
