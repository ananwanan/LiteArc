#include "compression_scan.h"
#include "../../core/filesystem/safe_output.h"
#include <algorithm>
#include <ananarchiver/path_security.h>
#include <ananarchiver/unicode.h>
#include <archive.h>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace ananarchiver::writer_detail {

namespace {
Result<std::uint64_t> metadataCost(const InputEntry& entry, bool selectionRoot = false) {
    std::uint64_t total =
        sizeof(InputEntry) + (selectionRoot ? sizeof(std::filesystem::path) + 128ULL : 64ULL);
    auto add = [&](std::size_t count, std::uint64_t factor) {
        if (count > ((std::numeric_limits<std::uint64_t>::max)() - total) / factor)
            return false;
        total += static_cast<std::uint64_t>(count) * factor;
        return true;
    };
    const auto nativeWidth =
        sizeof(std::filesystem::path::value_type) * (selectionRoot ? 2ULL : 1ULL);
    if (!add(entry.name.size(), 2) || !add(entry.source.native().size(), nativeWidth)) {
        return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                     "Compression metadata accounting exceeds limits",
                                     entry.source));
    }
    return total;
}

struct IdentityHash {
    std::size_t operator()(const detail::CompressionFileIdentity& value) const noexcept {
        return std::hash<std::uint64_t>{}(value.device) ^
               (std::hash<std::uint64_t>{}(value.file) + 0x9e3779b9U);
    }
};

std::string portableKey(std::string name) {
    for (auto& c : name)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return name;
}

Result<std::filesystem::path> selectedInputPath(const std::filesystem::path& requested) {
    if (requested.empty())
        return std::unexpected(error(ArchiveErrorCode::UnsafePath, "Compression input is empty"));
    if (pathToUtf8(requested).find('\0') != std::string::npos) {
        return std::unexpected(error(ArchiveErrorCode::InvalidPathEncoding,
                                     "Compression input contains an embedded null", requested));
    }
    std::error_code native;
    auto absolute = std::filesystem::absolute(requested, native).lexically_normal();
    if (native)
        return std::unexpected(
            filesystemError("Could not resolve compression input", requested, native));
    absolute = detail::compressionNativePath(absolute);
    while (!detail::compressionFilesystemRoot(absolute) && absolute.filename().empty()) {
        absolute = detail::compressionParentPath(absolute);
    }
    if (detail::compressionFilesystemRoot(absolute) || absolute.filename().empty()) {
        return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                     "Compression input must have a basename", requested));
    }
    // Resolve user-selected ancestor aliases once. All subsequent component
    // walks use native no-follow descriptors/locks against that location.
    auto parent = detail::canonicalCompressionParentPath(detail::compressionParentPath(absolute));
    if (!parent)
        return std::unexpected(std::move(parent.error()));
    return detail::compressionNativePath(*parent / absolute.filename());
}

} // namespace

Result<std::filesystem::path> destinationPath(const std::filesystem::path& requested) {
    if (pathToUtf8(requested).find('\0') != std::string::npos) {
        return std::unexpected(error(ArchiveErrorCode::InvalidPathEncoding,
                                     "Archive destination contains an embedded null", requested));
    }
    std::error_code native;
    auto absolute = std::filesystem::absolute(requested, native).lexically_normal();
    if (native)
        return std::unexpected(
            filesystemError("Could not resolve archive destination", requested, native));
    absolute = detail::compressionNativePath(absolute);
    if (absolute.filename().empty() || absolute.filename() == "." || absolute.filename() == "..") {
        return std::unexpected(
            error(ArchiveErrorCode::UnsafePath, "Archive destination must be a file", requested));
    }
    auto parent = detail::canonicalCompressionParentPath(detail::compressionParentPath(absolute));
    if (!parent)
        return std::unexpected(std::move(parent.error()));
    return detail::compressionNativePath(*parent / absolute.filename());
}

Result<InputIndex> scanInputs(Operation& operation, const std::filesystem::path& destination) {
    CompressionProgress progress;
    auto report = operation.report(progress);
    if (!report)
        return std::unexpected(std::move(report.error()));
    std::optional<detail::CompressionFileIdentity> destinationIdentity;
    auto destinationInfo = detail::inspectCompressionPath(destination);
    if (destinationInfo) {
        const auto& info = destinationInfo;
        if (info->directory)
            return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                         "Archive destination is a directory", destination));
        destinationIdentity = info->identity;
    } else if (destinationInfo.error().code != ArchiveErrorCode::FileNotFound) {
        if (destinationInfo.error().code == ArchiveErrorCode::UnsupportedOperation) {
            return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                         "Archive destination is not a regular file", destination));
        }
        return std::unexpected(std::move(destinationInfo.error()));
    }
    std::vector<InputEntry> roots;
    std::unordered_set<std::filesystem::path> selectedPaths;
    std::uint64_t metadataBytes = 0;
    for (const auto& requested : operation.request.inputPaths) {
        auto current = operation.checkpoint();
        if (!current)
            return std::unexpected(std::move(current.error()));
        auto source = selectedInputPath(requested);
        if (!source)
            return std::unexpected(std::move(source.error()));
        auto canonical = detail::canonicalCompressionInputPath(*source);
        if (!canonical)
            return std::unexpected(std::move(canonical.error()));
        source = std::move(*canonical);
        auto info = detail::inspectCompressionPath(*source);
        if (!info)
            return std::unexpected(std::move(info.error()));
        if (detail::compressionPathContains(destination, *source) ||
            (destinationIdentity && *destinationIdentity == info->identity)) {
            return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                         "Archive destination overlaps a compression input",
                                         requested));
        }
        if (selectedPaths.contains(*source))
            continue;
        InputEntry root{*source, pathToUtf8(source->filename()), *info};
        const auto& limits = operation.request.limits;
        auto safe = secureArchivePath(root.name, limits.maxPathBytes, limits.maxDepth);
        if (!safe) {
            safe.error().path = root.source;
            return std::unexpected(std::move(safe.error()));
        }
        auto cost = metadataCost(root, true);
        if (!cost)
            return std::unexpected(std::move(cost.error()));
        if (roots.size() >= limits.maxEntries || metadataBytes > limits.maxMetadataBytes ||
            *cost > limits.maxMetadataBytes - metadataBytes) {
            return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Compression selections exceed configured metadata limits",
                                         requested));
        }
        metadataBytes += *cost;
        selectedPaths.insert(*source);
        roots.push_back(std::move(root));
        if ((roots.size() & 127U) == 0) {
            progress.currentFile = roots.back().name;
            auto updated = operation.report(progress);
            if (!updated)
                return std::unexpected(std::move(updated.error()));
        }
    }
    std::unordered_set<detail::CompressionFileIdentity, IdentityHash> selectedDirectories;
    for (const auto& root : roots)
        if (root.info.directory)
            selectedDirectories.insert(root.info.identity);
    std::unordered_map<std::filesystem::path, bool> coveredAncestors;
    auto coveredSelection = [&](const InputEntry& root) -> Result<bool> {
        if (selectedDirectories.empty())
            return false;
        std::vector<std::filesystem::path> visited;
        auto ancestor = detail::compressionParentPath(root.source);
        bool covered = false;
        while (!detail::compressionFilesystemRoot(ancestor)) {
            auto ready = operation.checkpoint();
            if (!ready)
                return std::unexpected(std::move(ready.error()));
            const auto known = coveredAncestors.find(ancestor);
            if (known != coveredAncestors.end()) {
                covered = known->second;
                break;
            }
            auto info = detail::inspectCompressionPath(ancestor);
            if (!info)
                return std::unexpected(std::move(info.error()));
            if (!info->directory) {
                return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                             "Compression input ancestor is not a directory",
                                             ancestor));
            }
            // Physical identities handle Windows aliases while also respecting
            // case-sensitive Windows directories used by WSL. Lexical prefix
            // comparison alone could silently drop a distinct Foo/child input.
            const bool selectedParent = selectedDirectories.contains(info->identity);
            const auto units = ancestor.native().size();
            constexpr auto fixed = sizeof(std::filesystem::path) + 128ULL;
            constexpr auto width = sizeof(std::filesystem::path::value_type);
            if (units > ((std::numeric_limits<std::uint64_t>::max)() - fixed) / width) {
                return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                             "Compression ancestor metadata exceeds limits",
                                             ancestor));
            }
            const auto cost = fixed + static_cast<std::uint64_t>(units) * width;
            const auto maximum = operation.request.limits.maxMetadataBytes;
            if (metadataBytes > maximum || cost > maximum - metadataBytes) {
                return std::unexpected(
                    error(ArchiveErrorCode::ResourceLimitExceeded,
                          "Compression ancestor metadata exceeds the memory limit", ancestor));
            }
            metadataBytes += cost;
            visited.push_back(ancestor);
            if (selectedParent) {
                covered = true;
                break;
            }
            ancestor = detail::compressionParentPath(ancestor);
        }
        for (auto& path : visited)
            coveredAncestors.emplace(std::move(path), covered);
        return covered;
    };
    InputIndex index;
    std::unordered_set<std::string> names;
    auto append = [&](InputEntry entry) -> Result<void> {
        const auto& limits = operation.request.limits;
        auto safe = secureArchivePath(entry.name, limits.maxPathBytes, limits.maxDepth);
        if (!safe) {
            safe.error().path = entry.source;
            return std::unexpected(std::move(safe.error()));
        }
        auto allowed = detail::validateOutputPath(*safe);
        if (!allowed) {
            allowed.error().path = entry.source;
            return allowed;
        }
        // A literal backslash in a POSIX filename must not become an archive
        // directory separator when later extracted on another OS.
        if (entry.name.find('\\') != std::string::npos) {
            return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                         "Compression input name contains a nonportable separator",
                                         entry.source));
        }
        if (index.entries.size() >= limits.maxEntries || entry.info.size > limits.maxEntryBytes ||
            entry.info.size >
                static_cast<std::uint64_t>((std::numeric_limits<la_int64_t>::max)()) ||
            index.bytes > limits.maxTotalBytes ||
            entry.info.size > limits.maxTotalBytes - index.bytes) {
            return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Compression input exceeds configured limits",
                                         entry.source));
        }
        auto cost = metadataCost(entry);
        if (!cost)
            return std::unexpected(std::move(cost.error()));
        if (metadataBytes > limits.maxMetadataBytes ||
            *cost > limits.maxMetadataBytes - metadataBytes) {
            return std::unexpected(error(ArchiveErrorCode::ResourceLimitExceeded,
                                         "Compression metadata exceeds the memory limit",
                                         entry.source));
        }
        if (!names.insert(portableKey(entry.name)).second) {
            return std::unexpected(error(ArchiveErrorCode::OutputExists,
                                         "Compression inputs produce duplicate archive paths",
                                         entry.source));
        }
        if (destinationIdentity && entry.info.identity == *destinationIdentity) {
            return std::unexpected(error(ArchiveErrorCode::UnsafePath,
                                         "Archive destination aliases a compression input",
                                         entry.source));
        }
        metadataBytes += *cost;
        index.bytes += entry.info.size;
        progress.currentFile = entry.name;
        progress.processedBytes = 0;
        progress.processedEntries = static_cast<std::uint64_t>(index.entries.size()) + 1;
        index.entries.push_back(std::move(entry));
        return operation.report(progress);
    };
    for (const auto& root : roots) {
        auto covered = coveredSelection(root);
        if (!covered)
            return std::unexpected(std::move(covered.error()));
        if (*covered)
            continue;
        auto added = append(root);
        if (!added)
            return std::unexpected(std::move(added.error()));
        if (!root.info.directory)
            continue;
        auto opened = detail::CompressionDirectoryCursor::open(root.source);
        if (!opened)
            return std::unexpected(std::move(opened.error()));
        std::vector<std::unique_ptr<detail::CompressionDirectoryCursor>> directories;
        directories.push_back(std::move(*opened));
        while (!directories.empty()) {
            auto checked = operation.checkpoint();
            if (!checked)
                return std::unexpected(std::move(checked.error()));
            auto next = directories.back()->next();
            if (!next)
                return std::unexpected(std::move(next.error()));
            if (!*next) {
                directories.pop_back();
                continue;
            }
            const auto& source = **next;
            auto info = detail::inspectCompressionPath(source);
            if (!info)
                return std::unexpected(std::move(info.error()));
            const auto relative = detail::compressionRelativePath(source, root.source);
            if (relative.empty() || relative.has_root_path() ||
                std::any_of(relative.begin(), relative.end(), [](const auto& component) {
                    return component == ".." || component == ".";
                })) {
                return std::unexpected(
                    error(ArchiveErrorCode::UnsafePath,
                          "Compression directory entry is outside its selected root", source));
            }
            std::string name = root.name;
            for (const auto& component : relative) {
                name += '/';
                name += pathToUtf8(component);
            }
            auto child = append(InputEntry{source, std::move(name), *info});
            if (!child)
                return std::unexpected(std::move(child.error()));
            if (info->directory) {
                auto ready = operation.checkpoint();
                if (!ready)
                    return std::unexpected(std::move(ready.error()));
                auto cursor = detail::CompressionDirectoryCursor::open(source);
                if (!cursor)
                    return std::unexpected(std::move(cursor.error()));
                directories.push_back(std::move(*cursor));
            }
        }
    }
    return index;
}

} // namespace ananarchiver::writer_detail
