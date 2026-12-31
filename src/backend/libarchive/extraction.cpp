#include "extraction.h"
#include "entry_metadata.h"
#include "extraction_plan.h"
#include "read_session.h"
#include <algorithm>
#include <ananarchiver/path_security.h>
#include <ananarchiver/unicode.h>
#include <new>
#include <unordered_set>

namespace ananarchiver::reader_detail {
namespace {
bool beneath(const std::filesystem::path& child, const std::filesystem::path& parent) {
    auto childPart = child.begin();
    for (const auto& parentPart : parent) {
        if (childPart == child.end() || outputKey(*childPart) != outputKey(parentPart))
            return false;
        ++childPart;
    }
    return true;
}

Result<std::string> linkText(archive_entry* entry, bool hardlink, std::size_t limit,
                             const std::filesystem::path& archivePath) {
    const char* target =
        hardlink ? archive_entry_hardlink_utf8(entry) : archive_entry_symlink_utf8(entry);
    if (target == nullptr) {
        target = hardlink ? archive_entry_hardlink(entry) : archive_entry_symlink(entry);
    }
    if (target == nullptr) {
        return std::unexpected(makeError(ArchiveErrorCode::InvalidPathEncoding,
                                         "Archive link has no UTF-8 target", archivePath));
    }
    std::size_t size = 0;
    while (size <= limit && target[size] != '\0')
        ++size;
    if (size > limit) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Archive link target exceeds the limit", archivePath));
    }
    if (!isValidUtf8(std::string_view{target, size})) {
        return std::unexpected(makeError(ArchiveErrorCode::InvalidPathEncoding,
                                         "Archive link target is not valid UTF-8", archivePath));
    }
    return std::string{target, size};
}

} // namespace

Result<void> extractArchive(const std::filesystem::path& path, ArchiveReadLimits readLimits,
                            std::string_view password, const ExtractionRequest& request,
                            const ProgressCallback& callback, CancellationToken cancellation) {
    using detail::OutputKind;
    const auto& limits = request.limits;
    if (limits.maxEntries == 0 || limits.maxPathBytes == 0 || limits.maxDepth == 0 ||
        limits.maxMetadataBytes == 0 || limits.maxElapsed <= std::chrono::milliseconds::zero()) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Extraction limits must be finite and positive", path));
    }
    if (request.destination.empty()) {
        return std::unexpected(
            makeError(ArchiveErrorCode::UnsafePath, "Extraction destination is empty", path));
    }
    if (pathToUtf8(request.destination).size() > limits.maxPathBytes) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Extraction destination exceeds the pathname limit",
                                         path));
    }
    const auto startedAt = std::chrono::steady_clock::now();
    const auto maxDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::time_point::max() - startedAt);
    const auto deadline = startedAt + (std::min)(limits.maxElapsed, maxDuration);
    readLimits.maxEntries = (std::min)(readLimits.maxEntries, limits.maxEntries);
    readLimits.maxPathBytes = (std::min)(readLimits.maxPathBytes, limits.maxPathBytes);
    readLimits.maxMetadataBytes = (std::min)(readLimits.maxMetadataBytes, limits.maxMetadataBytes);
    std::uint64_t retainedBytes = 0;
    auto retain = [&](std::uint64_t bytes) -> Result<void> {
        if (retainedBytes > readLimits.maxMetadataBytes ||
            bytes > readLimits.maxMetadataBytes - retainedBytes) {
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Extraction metadata exceeds the memory budget",
                                             path));
        }
        retainedBytes += bytes;
        return {};
    };
    auto interrupted = [&]() -> Result<void> {
        if (cancellation.stop_requested()) {
            return std::unexpected(
                makeError(ArchiveErrorCode::Cancelled, "Archive extraction cancelled", path));
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Archive extraction exceeded the time limit", path));
        }
        return {};
    };
    const auto destinationBytes = static_cast<std::uint64_t>(request.destination.native().size()) *
                                  sizeof(std::filesystem::path::value_type);
    const auto destinationDepth = static_cast<std::uint64_t>(
        std::distance(request.destination.begin(), request.destination.end()));
    if (destinationDepth > limits.maxDepth) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Extraction destination exceeds the depth limit", path));
    }
    auto rootBudget = retain(destinationBytes * (destinationDepth + 3U) + 2048U);
    if (!rootBudget)
        return rootBudget;
    std::unordered_set<std::uint64_t> selected;
    std::unordered_set<std::string> selectedDirectories;
    const auto selectedIndexCount = request.selectedIndices ? request.selectedIndices->size() : 0U;
    if (request.selectedDirectoryPaths.size() > readLimits.maxEntries ||
        selectedIndexCount > readLimits.maxEntries - request.selectedDirectoryPaths.size()) {
        return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Entry and directory selection exceeds the limit", path));
    }
    for (const auto& pathname : request.selectedDirectoryPaths) {
        auto allowed = interrupted();
        if (!allowed)
            return allowed;
        auto directory = secureArchivePath(pathname, readLimits.maxPathBytes, limits.maxDepth);
        if (!directory)
            return std::unexpected(std::move(directory.error()));
        if (directory->empty()) {
            return std::unexpected(makeError(ArchiveErrorCode::UnsafePath,
                                             "Selected directory cannot name the extraction root",
                                             path));
        }
        auto space = retain(static_cast<std::uint64_t>(directory->native().size()) *
                                sizeof(std::filesystem::path::value_type) +
                            static_cast<std::uint64_t>(pathname.size()) + 256U);
        if (!space)
            return space;
        selectedDirectories.insert(outputKey(*directory));
    }
    const bool selectAll = !request.selectedIndices && request.selectedDirectoryPaths.empty();
    if (request.selectedIndices) {
        if (request.selectedIndices->size() > readLimits.maxEntries) {
            return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Entry selection exceeds the limit", path));
        }
        auto budget = retain(static_cast<std::uint64_t>(request.selectedIndices->size()) * 64U);
        if (!budget)
            return budget;
        selected.insert(request.selectedIndices->begin(), request.selectedIndices->end());
        // A metadata-only pass resolves selected directories without relying on
        // header order. This costs a second stream pass for sequential formats,
        // but never retains payloads or a full archive metadata index.
        ReadSession selectionSession;
        auto opened = startSession(selectionSession, path, cancellation, password, deadline);
        if (!opened)
            return opened;
        std::uint64_t count = 0;
        std::uint64_t declaredBytes = 0;
        for (;;) {
            auto allowed = interrupted();
            if (!allowed)
                return allowed;
            archive_entry* entry = nullptr;
            const int status = archive_read_next_header(selectionSession.handle.get(), &entry);
            if (status == ARCHIVE_EOF)
                break;
            if (status != ARCHIVE_OK) {
                return std::unexpected(sessionError(selectionSession, status, path, cancellation));
            }
            if (count >= readLimits.maxEntries) {
                return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                                 "Archive entry count exceeds the limit", path));
            }
            auto metadata = entryMetadata(entry, readLimits, path);
            if (!metadata)
                return std::unexpected(std::move(metadata.error()));
            if (metadata->size > limits.maxEntryBytes || declaredBytes > limits.maxTotalBytes ||
                metadata->size > limits.maxTotalBytes - declaredBytes) {
                return std::unexpected(
                    makeError(ArchiveErrorCode::ResourceLimitExceeded,
                              "Archive declared size exceeds the extraction budget", path));
            }
            declaredBytes += metadata->size;
            if (selected.contains(count) && metadata->type == EntryType::Directory) {
                auto directory =
                    secureArchivePath(metadata->path, readLimits.maxPathBytes, limits.maxDepth);
                if (!directory)
                    return std::unexpected(std::move(directory.error()));
                auto space = retain(static_cast<std::uint64_t>(directory->native().size()) *
                                        sizeof(std::filesystem::path::value_type) +
                                    static_cast<std::uint64_t>(metadata->path.size()) + 256U);
                if (!space)
                    return space;
                selectedDirectories.insert(outputKey(*directory));
            }
            ++count;
            const int skipped = archive_read_data_skip(selectionSession.handle.get());
            if (skipped != ARCHIVE_OK && skipped != ARCHIVE_EOF) {
                return std::unexpected(sessionError(selectionSession, skipped, path, cancellation));
            }
        }
        if (std::any_of(selected.begin(), selected.end(),
                        [count](auto index) { return index >= count; })) {
            return std::unexpected(makeError(ArchiveErrorCode::InvalidArchive,
                                             "Selected entry no longer exists in the archive",
                                             path));
        }
        auto closed = finishSession(selectionSession, path, cancellation);
        if (!closed)
            return closed;
    }
    auto openedOutput = detail::SafeOutput::open(request.destination);
    if (!openedOutput)
        return std::unexpected(std::move(openedOutput.error()));
    auto output = std::move(*openedOutput);
    std::unique_ptr<detail::OutputFile> activeFile;
    auto failed = [&](ArchiveError error) -> Result<void> {
        activeFile.reset();
        auto rolledBack = output->rollback();
        if (!rolledBack) {
            error.code = ArchiveErrorCode::CleanupFailed;
            error.message +=
                "; extraction cleanup could not finish; inspect the remaining-file location";
            error.backendMessage += "; " + rolledBack.error().message;
            error.path = rolledBack.error().path;
        }
        return std::unexpected(std::move(error));
    };
    try {
        ReadSession session;
        auto started = startSession(session, path, cancellation, password, deadline);
        if (!started)
            return failed(std::move(started.error()));
        ExtractionProgress progress;
        progress.totalBytes = request.totalBytes;
        progress.totalEntries = request.totalEntries;
        auto notifyProgress = [&]() -> Result<void> {
            auto allowed = interrupted();
            if (!allowed)
                return allowed;
            if (callback && !callback(progress)) {
                return std::unexpected(
                    makeError(ArchiveErrorCode::Cancelled, "Archive extraction cancelled", path));
            }
            return interrupted();
        };
        ExtractionPlan outputs{*output, request, path, retain, interrupted};
        auto& plan = outputs.plan;
        auto& plannedPaths = outputs.plannedPaths;
        auto& requiredDirectories = outputs.requiredDirectories;
        std::uint64_t count = 0;
        std::uint64_t consumedBytes = 0;
        for (;;) {
            auto allowed = interrupted();
            if (!allowed)
                return failed(std::move(allowed.error()));
            archive_entry* entry = nullptr;
            const int status = archive_read_next_header(session.handle.get(), &entry);
            if (status == ARCHIVE_EOF)
                break;
            if (status != ARCHIVE_OK) {
                return failed(sessionError(session, status, path, cancellation));
            }
            if (detectedFormat(session.handle.get()) == ArchiveFormat::Unknown) {
                return failed(makeError(ArchiveErrorCode::InvalidArchive,
                                        "Input is not a recognized archive", path));
            }
            if (count >= readLimits.maxEntries) {
                return failed(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                        "Archive entry count exceeds the limit", path));
            }
            auto metadata = entryMetadata(entry, readLimits, path);
            if (!metadata)
                return failed(std::move(metadata.error()));
            metadata->index = count++;
            progress.currentFile = metadata->path;
            bool chosen = selectAll || selected.contains(metadata->index);
            std::filesystem::path relative;
            if (chosen || !selectedDirectories.empty()) {
                auto normalized =
                    secureArchivePath(metadata->path, limits.maxPathBytes, limits.maxDepth);
                if (!normalized)
                    return failed(std::move(normalized.error()));
                relative = std::move(*normalized);
                if (!chosen) {
                    chosen = selectedDirectories.contains("");
                    auto prefix =
                        metadata->type == EntryType::Directory ? relative : relative.parent_path();
                    while (!chosen && !prefix.empty()) {
                        chosen = selectedDirectories.contains(outputKey(prefix));
                        prefix = prefix.parent_path();
                    }
                }
            }
            std::optional<PlannedOutput> item;
            bool skip = !chosen;
            const auto originalRelative = relative;
            if (chosen) {
                if (relative.empty() && metadata->type != EntryType::Directory) {
                    return failed(makeError(ArchiveErrorCode::UnsafePath,
                                            "A non-directory entry names the extraction root",
                                            path));
                }
                auto authorized = detail::validateOutputPath(relative);
                if (!authorized)
                    return failed(std::move(authorized.error()));
                if (metadata->type == EntryType::Other) {
                    return failed(makeError(ArchiveErrorCode::UnsupportedOperation,
                                            "Special files cannot be extracted", path));
                }
                const bool isLink =
                    metadata->type == EntryType::Symlink || metadata->type == EntryType::Hardlink;
                skip = isLink && request.links == LinkPolicy::Skip;
                if (!skip) {
                    auto resolved = outputs.resolveDirectoryParents(*metadata, originalRelative);
                    if (!resolved)
                        return failed(std::move(resolved.error()));
                    skip = *resolved;
                    relative = outputs.redirected(originalRelative);
                }
                if (!skip && !relative.empty()) {
                    const auto pathBytes = static_cast<std::uint64_t>(relative.native().size()) *
                                           sizeof(std::filesystem::path::value_type);
                    const auto depth =
                        static_cast<std::uint64_t>(std::distance(relative.begin(), relative.end()));
                    // Includes plan/map strings, staging/backup names, and the
                    // maximum sum of newly-created parent directory paths.
                    const auto journalBytes = pathBytes * (depth + 8U) +
                                              static_cast<std::uint64_t>(metadata->path.size()) +
                                              1024U;
                    auto space = retain(journalBytes);
                    if (!space)
                        return failed(std::move(space.error()));
                    item.emplace(PlannedOutput{*metadata, relative, {}, {}, false});
                    auto existing = output->status(relative);
                    if (!existing)
                        return failed(std::move(existing.error()));
                    if (requiredDirectories.contains(outputKey(relative))) {
                        if (isLink)
                            return failed(makeError(ArchiveErrorCode::UnsafePath,
                                                    "An archive link cannot be an output ancestor",
                                                    path));
                        existing->kind = OutputKind::Directory;
                    }
                    auto duplicate = plannedPaths.find(outputKey(relative));
                    if (duplicate != plannedPaths.end()) {
                        const auto& previous = plan[duplicate->second];
                        if (previous.entry.type == EntryType::Symlink ||
                            previous.entry.type == EntryType::Hardlink || isLink) {
                            return failed(makeError(
                                ArchiveErrorCode::UnsafePath,
                                "Archive link collides with another selected entry", path));
                        }
                        existing->kind = previous.entry.type == EntryType::Directory
                                             ? OutputKind::Directory
                                             : OutputKind::RegularFile;
                        existing->modified = previous.entry.modified;
                    }
                    if (existing->kind != OutputKind::Missing &&
                        !(metadata->type == EntryType::Directory &&
                          existing->kind == OutputKind::Directory)) {
                        auto policy = request.overwrite;
                        if (policy == OverwritePolicy::Ask && request.onConflict) {
                            policy = request.onConflict(
                                ExtractionConflict{*metadata, output->root() / relative});
                            auto continuing = interrupted();
                            if (!continuing)
                                return failed(std::move(continuing.error()));
                        }
                        if (policy == OverwritePolicy::Ask) {
                            return failed(makeError(ArchiveErrorCode::OutputExists,
                                                    "Extraction output already exists",
                                                    output->root() / relative));
                        }
                        if (policy == OverwritePolicy::Skip ||
                            (policy == OverwritePolicy::OverwriteIfNewer &&
                             (!metadata->modified || !existing->modified ||
                              *metadata->modified <= *existing->modified))) {
                            skip = true;
                            item.reset();
                        } else if (policy == OverwritePolicy::Rename) {
                            auto candidate = outputs.availableRename(relative);
                            if (!candidate)
                                return failed(std::move(candidate.error()));
                            item->relative = std::move(*candidate);
                        } else {
                            if (existing->kind == OutputKind::Directory ||
                                metadata->type == EntryType::Directory) {
                                return failed(makeError(ArchiveErrorCode::OutputExists,
                                                        "Cannot replace a directory with a file or "
                                                        "a file with a directory",
                                                        output->root() / relative));
                            }
                            item->replace = true;
                        }
                    }
                    if (item && isLink) {
                        auto text = linkText(entry, metadata->type == EntryType::Hardlink,
                                             limits.maxPathBytes, path);
                        if (!text)
                            return failed(std::move(text.error()));
                        auto target = secureLinkTarget(originalRelative, *text,
                                                       metadata->type == EntryType::Hardlink,
                                                       limits.maxPathBytes, limits.maxDepth);
                        if (!target)
                            return failed(std::move(target.error()));
                        auto authorizedTarget = detail::validateOutputPath(*target);
                        if (!authorizedTarget)
                            return failed(std::move(authorizedTarget.error()));
                        // Reject self/ancestor directory cycles as well as escapes.
                        if (beneath(originalRelative, *target)) {
                            return failed(makeError(ArchiveErrorCode::UnsafePath,
                                                    "Archive link creates an ancestor cycle",
                                                    path));
                        }
                        auto targetSpace =
                            retain(static_cast<std::uint64_t>(target->native().size()) *
                                       sizeof(std::filesystem::path::value_type) +
                                   128U);
                        if (!targetSpace)
                            return failed(std::move(targetSpace.error()));
                        item->linkTarget = std::move(*target);
                    }
                    if (item && metadata->type == EntryType::RegularFile) {
                        auto staged = output->stage();
                        if (!staged)
                            return failed(std::move(staged.error()));
                        item->stagedName = std::move(staged->name);
                        activeFile = std::move(staged->file);
                    }
                }
            }
            auto notified = notifyProgress();
            if (!notified)
                return failed(std::move(notified.error()));
            std::uint64_t entryBytes = 0;
            std::uint64_t logicalEnd = 0;
            std::uint64_t entryBudget = metadata->size;
            if (entryBudget > limits.maxEntryBytes || consumedBytes > limits.maxTotalBytes ||
                entryBudget > limits.maxTotalBytes - consumedBytes) {
                return failed(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                        "Archive expanded size exceeds the extraction budget",
                                        path));
            }
            const bool sparse = archive_entry_sparse_count(entry) > 0;
            for (;;) {
                auto continuing = interrupted();
                if (!continuing)
                    return failed(std::move(continuing.error()));
                const void* block = nullptr;
                std::size_t blockSize = 0;
                la_int64_t offset = 0;
                const int read =
                    archive_read_data_block(session.handle.get(), &block, &blockSize, &offset);
                if (read == ARCHIVE_EOF)
                    break;
                if (read != ARCHIVE_OK) {
                    return failed(sessionError(session, read, path, cancellation));
                }
                if (offset < 0 || static_cast<std::uint64_t>(offset) > limits.maxEntryBytes ||
                    blockSize > limits.maxEntryBytes - static_cast<std::uint64_t>(offset) ||
                    entryBytes > limits.maxEntryBytes ||
                    blockSize > limits.maxEntryBytes - entryBytes) {
                    return failed(makeError(
                        ArchiveErrorCode::ResourceLimitExceeded,
                        "Archive entry expanded size exceeds the extraction budget", path));
                }
                const auto end = static_cast<std::uint64_t>(offset) + blockSize;
                if (static_cast<std::uint64_t>(offset) < logicalEnd ||
                    (metadata->sizeKnown && end > metadata->size)) {
                    return failed(makeError(ArchiveErrorCode::CorruptedArchive,
                                            "Archive entry has inconsistent data offsets or size",
                                            path));
                }
                logicalEnd = end;
                entryBytes += blockSize;
                entryBudget = (std::max)({entryBudget, logicalEnd, entryBytes});
                if (entryBudget > limits.maxTotalBytes - consumedBytes) {
                    return failed(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                            "Archive expanded size exceeds the extraction budget",
                                            path));
                }
                if (activeFile) {
                    auto written = activeFile->write(
                        std::span{static_cast<const std::byte*>(block), blockSize},
                        static_cast<std::uint64_t>(offset));
                    if (!written)
                        return failed(std::move(written.error()));
                }
                if (chosen)
                    progress.processedBytes += blockSize;
                auto updated = notifyProgress();
                if (!updated)
                    return failed(std::move(updated.error()));
            }
            if (metadata->type == EntryType::RegularFile && metadata->sizeKnown && !sparse &&
                logicalEnd != metadata->size) {
                return failed(makeError(ArchiveErrorCode::CorruptedArchive,
                                        "Archive entry ended before its declared size", path));
            }
            consumedBytes += entryBudget;
            if (activeFile) {
                const auto logicalSize = metadata->sizeKnown ? metadata->size : logicalEnd;
                auto finished = activeFile->finish(logicalSize, metadata->modified);
                if (!finished)
                    return failed(std::move(finished.error()));
                activeFile.reset();
            }
            if (item) {
                std::filesystem::path prefix;
                for (const auto& component : item->relative.parent_path()) {
                    prefix /= component;
                    requiredDirectories.insert(outputKey(prefix));
                }
                const auto key = outputKey(item->relative);
                auto duplicate = plannedPaths.find(key);
                if (duplicate != plannedPaths.end()) {
                    plan[duplicate->second] = std::move(*item);
                } else {
                    plannedPaths.emplace(key, plan.size());
                    plan.push_back(std::move(*item));
                }
            }
            if (chosen)
                ++progress.processedEntries;
            auto updated = notifyProgress();
            if (!updated)
                return failed(std::move(updated.error()));
        }
        if (detectedFormat(session.handle.get()) == ArchiveFormat::Unknown) {
            return failed(makeError(ArchiveErrorCode::InvalidArchive,
                                    "Input is not a recognized archive", path));
        }
        auto closed = finishSession(session, path, cancellation);
        if (!closed)
            return failed(std::move(closed.error()));
        // Never create a link until every file payload has passed validation.
        // Parent traversal uses native no-follow handles during each commit.
        for (const auto& item : plan) {
            if (item.entry.type != EntryType::Directory &&
                item.entry.type != EntryType::RegularFile)
                continue;
            auto continuing = notifyProgress();
            if (!continuing)
                return failed(std::move(continuing.error()));
            auto committed = item.entry.type == EntryType::Directory
                                 ? output->directory(item.relative)
                                 : output->install(item.stagedName, item.relative, item.replace);
            if (!committed)
                return failed(std::move(committed.error()));
        }
        for (const auto& item : plan) {
            if (item.entry.type != EntryType::Symlink && item.entry.type != EntryType::Hardlink)
                continue;
            auto continuing = notifyProgress();
            if (!continuing)
                return failed(std::move(continuing.error()));
            const auto targetPath = outputs.redirected(item.linkTarget);
            auto target = output->status(targetPath);
            if (!target)
                return failed(std::move(target.error()));
            if ((request.links == LinkPolicy::Safe && target->kind == OutputKind::Missing) ||
                (item.entry.type == EntryType::Hardlink &&
                 target->kind != OutputKind::RegularFile)) {
                return failed(makeError(ArchiveErrorCode::UnsafePath,
                                        "Archive link target is not an available safe output",
                                        output->root() / targetPath));
            }
            auto committed =
                output->link(item.relative, targetPath, item.entry.type == EntryType::Hardlink,
                             target->kind == OutputKind::Directory, item.replace);
            if (!committed)
                return failed(std::move(committed.error()));
        }
        progress.totalBytes = progress.processedBytes;
        progress.totalEntries = progress.processedEntries;
        auto continuing = notifyProgress();
        if (!continuing)
            return failed(std::move(continuing.error()));
        return output->finish();
    } catch (const std::bad_alloc&) {
        return failed(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                "Not enough memory to extract archive", path));
    } catch (const std::exception&) {
        // Callback exceptions may include arbitrary caller text, including
        // secrets. Deliberately omit what() from the public error diagnostic.
        return failed(makeError(ArchiveErrorCode::BackendError,
                                "Archive extraction or callback failed", path));
    } catch (...) {
        return failed(
            makeError(ArchiveErrorCode::Unknown, "Archive extraction callback failed", path));
    }
}

} // namespace ananarchiver::reader_detail
